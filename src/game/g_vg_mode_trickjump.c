/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 *
 * VanguardMod is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * VanguardMod is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with VanguardMod. If not, see <https://www.gnu.org/licenses/>.
 */

/*
 * g_vg_mode_trickjump.c — the game mode Trickjump (vg_mode trickjump),
 * qagame side. Owner decision 2026-12-07: "Fun-modes as plugins — Gun
 * Game, LMS, Zombie, Trickjump, ..."; step 5 of the game-mode plan.
 *
 * Rules in one paragraph (long form: docs/GAME_MODES.md "Trickjump")
 * ------------------------------------------------------------------
 * Nobody can hurt anybody (falls and your own explosives only when
 * _falldamage / _selfdamage are 1). A course (start, finish, up to 16
 * numbered checkpoints) is read from trickjump/<map>.vgtj and can be
 * placed in game by admins (/vg_tj_zone). Leaving the start zone starts
 * the timer, the finish stops it; checkpoints give split times against
 * the personal best and the server record. Best times are kept per
 * course in trickjump/<map>.<coursehash>.vgtjr (fs_homepath). /save and
 * /load (slots, cooldowns) are a noclip-free practice; a /load or
 * /tjreset stops a running timer. No objectives, no rounds: the map runs
 * until its timelimit. Spawning is instant, both teams are free.
 *
 * What lives where
 * ----------------
 * bg_vg_trickjump.c   the decisions: settings table, zone file, course
 *                     hash, swept hit test, timer maths, run state
 *                     machine, save slots, record table and file, the
 *                     "vgt" configstring (unit-tested, also in cgame).
 * this file           the glue: settings cache, file I/O, the framework
 *                     hooks, the client commands, teleports, Omni-bot,
 *                     messages and games.log lines.
 * cg_vg_trickjump.c   the HUD (timer, speed meter, splits, records) and
 *                     the zone outlines.
 *
 * Client protocol (server commands, all integers except one name):
 *   vgtjz <zver> <n> { <type> <num> <x1> <y1> <z1> <x2> <y2> <z2> }*n
 *        the zones (answer to the cgame's "vg_tj_sync")
 *   vgtjr <slot> <state> <a> <b> <c> <d> <e>
 *        a player's run, to everybody (spectators follow runs):
 *        0 idle, 1 armed (in the start zone), 2 running (a = start
 *        command time), 3 checkpoint (a = start, b = number, c = split
 *        ms, d = diff to the personal best, e = diff to the server
 *        record), 4 finished (a = time, b = pb diff, c = record diff,
 *        d = VG_TJ_REC_* flags); VG_TJ_NODIFF = nothing to compare
 *   vgtjb <recordMs> <pbMs> "<record holder>"
 *        the server record and the receiver's own best (-1 = none)
 *
 * Idle rule of the framework: every hook below is a no-op (one integer
 * test of s_tj.on) while the mode does not run, so the framework can
 * call it for every registered mode.
 *
 * Clean-room: our own rules, code and file formats. No code, data or
 * design document of another trickjump mod (ETJump or others) was
 * looked at; the zone and record files are our own plain text lines.
 */

#include "g_local.h"
#include "g_vg_botstate.h"   /* crash-safe copy of the saved Omni-bot values, as Zombie / Hide 'n Seek */
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "g_vg_fun_venom.h"   /* vg_FunVenom_Allowed: no Venom loadout without its assets */
#include "bg_vg_trickjump.h"
#include "bg_vg_hns.h"        /* vg_HNS_Loadout: the same loadout words as Hide 'n Seek */
#include "bg_vg_funwar.h"     /* VG_WW_*: the weapon-war modes behind the loadout words */
#include "bg_vg_i18n.h"       /* vg_Tr / vg_TrStr / VG_N_: player texts (docs/I18N.md) */

/* g_vg_admin_bot.c: Omni-bot's minbots / maxbots / balanceteams.
 * -1 Omni-bot not running, 0 running but unreadable, 1 read. */
int vg_AdminBot_ReadCounts(int *minBots, int *maxBots, int *balance);
/* g_vg_admin.c: the wall clock in Unix seconds (the record dates). */
int vg_Admin_Now(void);

/* How often the settings are re-read (ms of level time), the cache every
 * mode uses: vg_Fun_GetInt is a registry walk plus a map-settings lookup
 * and the post-move hook runs once per user command of every player. */
#define VG_TJ_READ_MS     250
/* Omni-bot check interval and the re-kick interval (ms), as Hide 'n Seek. */
#define VG_TJ_BOTS_MS     1000
#define VG_TJ_REKICK_MS   5000
/* A client's "vg_tj_sync" is answered at most this often (ms): the
 * answer is a few server commands, and cgame repeats the request until
 * its zone version matches. */
#define VG_TJ_SYNC_MS     1000
/* The files. A records file of a full table is ~200 KB at most (512
 * lines of up to ~300 characters); the zone file a few hundred bytes. */
#define VG_TJ_DIR         "trickjump"
#define VG_TJ_ZONEFILE_MAX 16384
#define VG_TJ_RECFILE_MAX  (VG_TJ_MAX_RECORDS * 400 + 1024)
/* Feet of a player relative to his origin (the stock player box). */
#define VG_TJ_FEET        -24
/* Margin around a zone spanned with "/vg_tj_zone ... box": the two
 * marked spots are where the ORIGIN stood; a box that ends exactly
 * there could not be touched by a player box standing at its edge. */
#define VG_TJ_BOX_MARGIN  16

/* Per-player state, indexed by client slot; cleared when the slot is
 * freed (vg_TJ_ClientDisconnect) and at every map start. */
typedef struct
{
	vg_tj_run_t   run;
	vg_tj_saves_t saves;
	int           sentState;   /* last state sent in "vgtjr", -1 = none */
	int           lastSync;    /* level time of the last sync answer    */
	int           finishes;    /* finished runs this map                */
	int           haveMark;    /* /vg_tj_zone mark was used             */
	int           mark[3];     /* the marked origin                     */
	int           notStoredTold; /* "not stored" explained once per map */
} vg_tj_client_t;

static struct
{
	int            on;              /* the mode runs (hooks active)           */
	int            loaded;          /* this map's files were read             */
	int            set[VG_TJ_NUM_SETTINGS];
	int            lastRead;
	int            loadoutClass;    /* the loadout word is "class"            */
	int            loadoutWar;      /* else the weapon-war mode (VG_WW_*)     */
	vg_tj_course_t course;
	unsigned int   hash;            /* course hash, 0 = no zones              */
	int            zver;            /* zone version for cgame                 */
	int            zverSeeded;      /* zver got its clock start value         */
	int            runs;            /* runs started this map                  */
	int            finishes;        /* runs finished this map                 */
	int            pbs;             /* personal bests this map                */
	int            records;         /* server records this map                */
	int            bestMs;          /* best time finished this map, -1 none   */
	int            bestSlot;        /* its player, -1                         */
	int            nextBotCheck;
	int            nextRekick;
	char           map[MAX_QPATH];  /* sanitised map name for the file names */
	char           cs[48];          /* packed "vgt"                           */
	vg_tj_client_t cl[MAX_CLIENTS];
} s_tj;

/* The record table of the current course. Separate and static: it is
 * ~130 KB and does not belong into the per-frame state above. */
static vg_tj_table_t s_tjTable;
/* One buffer for reading and writing the files (never both at once). */
static char s_tjFileBuf[VG_TJ_RECFILE_MAX];

/* Omni-bot's settings while Trickjump kicks the bots,
 * "<engaged> <minbots> <maxbots> <balance>", "" = not managing.
 * CVAR_TEMP so it survives a map change but is never written to a
 * config file (the Hide 'n Seek bookkeeping, vg_hns_botstate). */
static vmCvar_t vg_tj_botstate;

/* Every change of vg_tj_botstate goes through here: the value is also
 * mirrored into a file (g_vg_botstate.c), so a server process killed
 * while the mode kept the bots off gives the operator's minbots /
 * maxbots / balance back on its next start instead of losing them. */
static void vg_TJ_SetBotState(const char *value)
{
	trap_Cvar_Set("vg_tj_botstate", value);
	vg_BotState_Save("trickjump", value);
}

/* ------------------------------------------------------------------ */
/* Settings and small helpers                                         */
/* ------------------------------------------------------------------ */

static int vg_TJ_Get(int i)
{
	if (!s_tj.lastRead || level.time - s_tj.lastRead >= VG_TJ_READ_MS || level.time < s_tj.lastRead)
	{
		char word[32];
		int  k, mode = VG_WW_NONE, kind;

		for (k = 0; k < VG_TJ_NUM_SETTINGS; k++)
		{
			const vg_tj_setting_def_t *d = vg_TJ_Setting(k);

			s_tj.set[k] = vg_TJ_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		/* The loadout word, the Hide 'n Seek words: "class" = the stock
		 * class loadout, "knife" (default), "pistol", ... = that weapon
		 * war's loadout. A typo falls back to the knife: a typo must not
		 * hand out the full class loadout with its explosives. */
		vg_Fun_GetString(VG_TJ_CVAR_LOADOUT, VG_TJ_DEF_LOADOUT, word, sizeof(word));
		kind = vg_HNS_Loadout(word, VG_WW_KNIFE, &mode, NULL);
		if (kind != VG_HNS_LO_WAR || mode == VG_WW_NONE)
		{
			s_tj.loadoutClass = 1;
			s_tj.loadoutWar   = VG_WW_NONE;
		}
		else
		{
			s_tj.loadoutClass = 0;
			s_tj.loadoutWar   = (mode == VG_WW_VENOM && !vg_FunVenom_Allowed()) ? VG_WW_KNIFE : mode;
		}
		s_tj.lastRead = level.time ? level.time : 1;
	}
	return s_tj.set[i];
}

static void vg_TJ_RegisterCvars(void)
{
	int i;

	/* Every number from the one table in bg_vg_trickjump.c. Through the
	 * fun registry: archived, shown by vg_status, cup servers read the
	 * cup default, and a map's .vgfun can set them (whitelist in
	 * g_vg_funmap_core.c). */
	for (i = 0; i < VG_TJ_NUM_SETTINGS; i++)
	{
		const vg_tj_setting_def_t *d = vg_TJ_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	vg_Fun_RegisterCvar(VG_TJ_CVAR_LOADOUT, VG_TJ_DEF_LOADOUT, CVAR_ARCHIVE);
	trap_Cvar_Register(&vg_tj_botstate, "vg_tj_botstate", "", CVAR_TEMP);
	/* A fresh server process after a kill mid-mode: take the saved
	 * Omni-bot values back from the state file (g_vg_botstate.c). */
	vg_BotState_Recover("trickjump", "vg_tj_botstate", vg_tj_botstate.string);
}

static void vg_TJ_Init(void)
{
	int i;

	/* qagame stays loaded over a map change: every map (and every
	 * map_restart) starts clean; the files are read again when the mode
	 * begins. */
	Com_Memset(&s_tj, 0, sizeof(s_tj));
	vg_TJ_TableClear(&s_tjTable, 0);
	s_tj.bestMs   = -1;
	s_tj.bestSlot = -1;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_TJ_RunReset(&s_tj.cl[i].run);
		s_tj.cl[i].sentState = -1;
	}
}

/** 1 Axis, 2 Allies, 0 otherwise (spectators, connecting). */
static int vg_TJ_Team(const gentity_t *e)
{
	if (!e->inuse || !e->client || e->client->pers.connected != CON_CONNECTED)
	{
		return 0;
	}
	if (e->client->sess.sessionTeam == TEAM_AXIS)
	{
		return 1;
	}
	return e->client->sess.sessionTeam == TEAM_ALLIES ? 2 : 0;
}

static int vg_TJ_Alive(const gentity_t *e)
{
	return e->client && e->health > 0 && !(e->client->ps.pm_flags & PMF_LIMBO) && e->client->ps.pm_type == PM_NORMAL;
}

static int vg_TJ_IsBot(const gentity_t *e)
{
	return (e->r.svFlags & SVF_BOT) ? 1 : 0;
}

/** Should Trickjump run now? Warmup included (a jump server often sits
 *  in warmup); not in the intermission, not on a cup server. */
static int vg_TJ_ShouldRun(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_TJ_MODE_NAME) && !level.intermissiontime
	       && g_gamestate.integer != GS_INTERMISSION;
}

/** "m:ss.mmm" into a rotating buffer (two at a time in one message). */
static const char *vg_TJ_Time(int ms)
{
	static char buf[4][24];
	static int  idx;
	char        *b = buf[idx++ & 3];

	if (!vg_TJ_FormatTime(ms, b, 24))
	{
		Q_strncpyz(b, "?", 24);
	}
	return b;
}

/** "+0.123" / "-1.000" into a rotating buffer, "" without a diff. */
static const char *vg_TJ_Diff(int ms)
{
	static char buf[4][24];
	static int  idx;
	char        *b = buf[idx++ & 3];

	vg_TJ_FormatDiff(ms, b, 24);
	return b;
}

/** The map name as a safe file name part: [a-z0-9_.-], lower case. */
static void vg_TJ_SetMapName(void)
{
	int i;

	Q_strncpyz(s_tj.map, level.rawmapname, sizeof(s_tj.map));
	for (i = 0; s_tj.map[i]; i++)
	{
		char ch = (char)tolower((unsigned char)s_tj.map[i]);

		s_tj.map[i] = ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '.') ? ch : '_';
	}
	if (!s_tj.map[0])
	{
		Q_strncpyz(s_tj.map, "unknown", sizeof(s_tj.map));
	}
}

static const char *vg_TJ_ZonePath(void)
{
	return va("%s/%s.vgtj", VG_TJ_DIR, s_tj.map);
}

static const char *vg_TJ_RecPath(void)
{
	char hex[9];

	vg_TJ_HashHex(s_tj.hash, hex);
	return va("%s/%s.%s.vgtjr", VG_TJ_DIR, s_tj.map, hex);
}

/* ------------------------------------------------------------------ */
/* Files                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Read a whole file through the engine's file system (fs_homepath
 *        first, then the pk3s: a mapper can ship trickjump/<map>.vgtj in
 *        his map pk3). Into s_tjFileBuf, NUL-terminated.
 * @return length, -1 when missing, -2 when larger than max
 */
static int vg_TJ_ReadFile(const char *name, int max)
{
	fileHandle_t f;
	int          len = trap_FS_FOpenFile(name, &f, FS_READ);

	if (len < 0 || !f)
	{
		return -1;
	}
	if (len >= max || len >= (int)sizeof(s_tjFileBuf))
	{
		trap_FS_FCloseFile(f);
		return -2;
	}
	trap_FS_Read(s_tjFileBuf, len, f);
	trap_FS_FCloseFile(f);
	s_tjFileBuf[len] = '\0';
	return len;
}

/**
 * @brief Replace a file atomically: write "<name>.tmp", then rename it
 *        over the old one (the admin system's pattern): a full disk or
 *        a crash in the middle leaves the old file intact.
 */
static qboolean vg_TJ_WriteFile(const char *name, const char *text, int len)
{
	fileHandle_t f;
	char         path[MAX_QPATH], tmp[MAX_QPATH];
	int          wrote;

	Q_strncpyz(path, name, sizeof(path));
	Com_sprintf(tmp, sizeof(tmp), "%s.tmp", path);
	if (trap_FS_FOpenFile(tmp, &f, FS_WRITE) < 0 || !f)
	{
		G_Printf("^1Trickjump: could not write %s (no permission?)\n", tmp);
		return qfalse;
	}
	wrote = trap_FS_Write(text, len, f);
	trap_FS_FCloseFile(f);
	if (wrote != len)
	{
		G_Printf("^1Trickjump: could not write %s (disk full?)\n", tmp);
		return qfalse;
	}
	trap_FS_Rename(tmp, path);
	return qtrue;
}

/** Load the record table of the current course hash. */
static void vg_TJ_LoadRecords(void)
{
	int bad = 0, foreign = 0, len;

	vg_TJ_TableClear(&s_tjTable, s_tj.hash);
	if (!s_tj.hash)
	{
		return;   /* no zones: nothing can have records */
	}
	len = vg_TJ_ReadFile(vg_TJ_RecPath(), VG_TJ_RECFILE_MAX);
	if (len == -2)
	{
		G_LogPrintf("VG_Trickjump: records file %s too large, ignored\n", vg_TJ_RecPath());
		return;
	}
	if (len < 0)
	{
		return;   /* a fresh course: no file yet */
	}
	vg_TJ_RecParse(s_tjFileBuf, &s_tjTable, &bad, &foreign);
	if (foreign || bad)
	{
		/* Cannot normally happen (the file name carries the hash); a
		 * hand-edited file is reported, never "repaired" in place. */
		G_LogPrintf("VG_Trickjump: records file %s: foreign=%d bad=%d lines\n", vg_TJ_RecPath(), foreign, bad);
	}
}

/** Write the record table (after every personal best). */
static void vg_TJ_SaveRecords(void)
{
	char line[512];
	int  n = 0, l, i;

	if (!s_tj.hash)
	{
		return;
	}
	l = vg_TJ_RecHeader(&s_tjTable, line, sizeof(line));
	if (l <= 0)
	{
		return;
	}
	memcpy(s_tjFileBuf, line, (size_t)l);
	n = l;
	for (i = 0; i < s_tjTable.n; i++)
	{
		l = vg_TJ_RecLine(&s_tjTable, i, line, sizeof(line));
		if (l <= 0 || n + l >= (int)sizeof(s_tjFileBuf))
		{
			break;
		}
		memcpy(s_tjFileBuf + n, line, (size_t)l);
		n += l;
	}
	s_tjFileBuf[n] = '\0';
	vg_TJ_WriteFile(vg_TJ_RecPath(), s_tjFileBuf, n);
}

/** Write the zone file (after every /vg_tj_zone change). */
static qboolean vg_TJ_SaveZones(void)
{
	char line[256];
	int  n, l, i;

	Com_sprintf(s_tjFileBuf, sizeof(s_tjFileBuf),
	            "// VanguardMod Trickjump zones for %s (vgtj 1)\n"
	            "// start|finish x1 y1 z1 x2 y2 z2  /  cp <n> x1 y1 z1 x2 y2 z2  (two opposite corners)\n",
	            s_tj.map);
	n = (int)strlen(s_tjFileBuf);
	for (i = 0; i < s_tj.course.n; i++)
	{
		l = vg_TJ_ZoneLine(&s_tj.course, i, line, sizeof(line));
		if (l > 0 && n + l < (int)sizeof(s_tjFileBuf))
		{
			memcpy(s_tjFileBuf + n, line, (size_t)l);
			n += l;
		}
	}
	s_tjFileBuf[n] = '\0';
	return vg_TJ_WriteFile(vg_TJ_ZonePath(), s_tjFileBuf, n);
}

/* ------------------------------------------------------------------ */
/* Messages to cgame                                                  */
/* ------------------------------------------------------------------ */

/** A player's run state to everybody (the player and his spectators). */
static void vg_TJ_SendRun(int slot, int state, int a, int b, int c, int d, int e)
{
	s_tj.cl[slot].sentState = state;
	trap_SendServerCommand(-1, va("vgtjr %d %d %d %d %d %d %d", slot, state, a, b, c, d, e));
}

/** The zone list to one client. */
static void vg_TJ_SendZones(int slot)
{
	char buf[MAX_STRING_CHARS];
	int  i;

	/* 18 zones of 8 numbers are ~850 characters, below the engine's
	 * 1022 byte limit of a server command. */
	Com_sprintf(buf, sizeof(buf), "vgtjz %d %d", s_tj.zver, s_tj.course.n);
	for (i = 0; i < s_tj.course.n; i++)
	{
		const vg_tj_zone_t *z = &s_tj.course.z[i];

		Q_strcat(buf, sizeof(buf), va(" %d %d %d %d %d %d %d %d", z->type, z->num, z->mins[0], z->mins[1], z->mins[2],
		                              z->maxs[0], z->maxs[1], z->maxs[2]));
	}
	trap_SendServerCommand(slot, buf);
}

/** The server record and the player's own best to one client. */
static void vg_TJ_SendBest(int slot)
{
	int i = vg_TJ_RecFind(&s_tjTable, vg_Admin_SlotId(slot));

	trap_SendServerCommand(slot, va("vgtjb %d %d \"%s\"", s_tjTable.n > 0 ? s_tjTable.r[0].ms : -1,
	                                i >= 0 ? s_tjTable.r[i].ms : -1, s_tjTable.n > 0 ? s_tjTable.r[0].name : ""));
}

static void vg_TJ_SendBestAll(void)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		if (g_entities[i].inuse && g_entities[i].client && g_entities[i].client->pers.connected == CON_CONNECTED
		    && !vg_TJ_IsBot(&g_entities[i]))
		{
			vg_TJ_SendBest(i);
		}
	}
}

/** Stop a player's run (death, /load, team change, zone change). */
static void vg_TJ_StopRun(int slot)
{
	vg_TJ_RunReset(&s_tj.cl[slot].run);
	if (s_tj.cl[slot].sentState > 0)
	{
		vg_TJ_SendRun(slot, VG_TJ_RUN_IDLE, 0, 0, 0, 0, 0);
	}
}

/* ------------------------------------------------------------------ */
/* The course                                                         */
/* ------------------------------------------------------------------ */

/** The course changed (loaded, edited): hash, records, runs, cgame. */
static void vg_TJ_CourseChanged(void)
{
	int i;

	s_tj.hash = vg_TJ_CourseHash(&s_tj.course);
	/* zver only has to differ from what cgame holds; it wraps inside the
	 * five digits the configstring allows. The first value of a qagame
	 * instance comes from the engine clock, not 0: cgame survives a
	 * map_restart (the warm-up end does one) while qagame starts over,
	 * so a counter from 0 would repeat the number cgame already holds
	 * and a course edited in the file meanwhile (or a records file
	 * deleted by the admin) would never be asked for again. */
	if (!s_tj.zverSeeded)
	{
		s_tj.zverSeeded = 1;
		s_tj.zver       = (int)((unsigned int)trap_Milliseconds() % 100000u);
	}
	s_tj.zver = (s_tj.zver + 1) % 100000;
	vg_TJ_LoadRecords();
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_TJ_StopRun(i);
	}
	vg_TJ_SendBestAll();
}

/** Read this map's zone file (also "/vg_tj_zone reload"). */
static void vg_TJ_LoadZones(void)
{
	int  bad = 0, len;
	char hex[9];

	vg_TJ_CourseClear(&s_tj.course);
	len = vg_TJ_ReadFile(vg_TJ_ZonePath(), VG_TJ_ZONEFILE_MAX);
	if (len >= 0)
	{
		vg_TJ_CourseParse(s_tjFileBuf, &s_tj.course, &bad);
	}
	vg_TJ_CourseChanged();
	vg_TJ_HashHex(s_tj.hash, hex);
	G_LogPrintf("VG_Trickjump: zones map=%s file=%s zones=%d cps=%d ready=%d course=%s bad=%d records=%d\n", s_tj.map,
	            len >= 0 ? "yes" : (len == -2 ? "toolarge" : "no"), s_tj.course.n, vg_TJ_CourseCpCount(&s_tj.course),
	            vg_TJ_CourseReady(&s_tj.course), hex, bad, s_tjTable.n);
}

/* ------------------------------------------------------------------ */
/* Omni-bot                                                           */
/* ------------------------------------------------------------------ */

/*
 * Omni-bot has no idea of a trickjump course: its bots would only run
 * their map goals through the jumpers (they cannot hurt anybody here,
 * but they block jumps and spectator views). The owner's plan: bots off
 * in this mode by default. vg_mode_trickjump_bots 0 kicks them and
 * switches minbots / maxbots off while the mode runs (else Omni-bot
 * refills within seconds); everything comes back when the mode ends.
 * The same bookkeeping as Hide 'n Seek's "vg_fun_hns_bots 0". The
 * console lines are fixed words and integers, never player text.
 */
static void vg_TJ_ManageBots(void)
{
	int  want, engaged = -1, mn = -2, mx = -2, bal = -2, i, anyBot = 0;
	char buf[64];

	if (level.time < s_tj.nextBotCheck)
	{
		return;
	}
	s_tj.nextBotCheck = level.time + VG_TJ_BOTS_MS;

	/* 0 = kick (managing), -1 = not managing. */
	want = (vg_Fun_IsActive() && vg_Mode_IsSelected(VG_TJ_MODE_NAME) && !vg_TJ_Get(VG_TJ_BOTS)) ? 0 : -1;

	trap_Cvar_Update(&vg_tj_botstate);
	Q_strncpyz(buf, vg_tj_botstate.string, sizeof(buf));
	if (buf[0] && sscanf(buf, "%d %d %d %d", &engaged, &mn, &mx, &bal) != 4)
	{
		engaged = -1;
		vg_TJ_SetBotState("");
	}

	if (engaged >= 0 && engaged != want)
	{
		/* Restore what Omni-bot had before (unknown values stay). */
		/* maxbots BEFORE minbots (v0.22.0): Omni-bot refuses a minbots
		 * above the current maxbots, and while the bots are kicked
		 * maxbots is -1 - minbots first stayed at -1 for good (seen on
		 * the release rig after Trickjump: no bots came back). */
		if (mx >= -1)
		{
			trap_SendConsoleCommand(EXEC_APPEND, va("bot maxbots %d\n", mx));
		}
		if (mn >= -1)
		{
			trap_SendConsoleCommand(EXEC_APPEND, va("bot minbots %d\n", mn));
		}
		if (bal >= 0)
		{
			trap_SendConsoleCommand(EXEC_APPEND, va("bot balanceteams %d\n", bal));
		}
		/* v0.22.0: a mode that starts in the same moment (a direct
		 * "!mode hns") must save these values, not the -1 / -1 / 0
		 * Omni-bot still reports until the commands run
		 * (g_vg_botstate.c hand-over note). */
		vg_BotState_NoteRestore(mn, mx, bal);
		G_LogPrintf("VG_Trickjump: bots restore minbots=%d maxbots=%d balance=%d%s%s\n", mn, mx, bal,
		            (mn < -1 || mx < -1) ? " (unknown values left as they are)" : "",
		            bal == VG_BOTSTATE_BAL_HANDED ? " (balance handed over to the next mode)" : "");
		vg_TJ_SetBotState("");
		engaged = -1;
	}

	if (want >= 0 && engaged < 0)
	{
		int        r = vg_AdminBot_ReadCounts(&mn, &mx, &bal), taken;
		const char *from = "";

		if (r < 0)
		{
			return;   /* Omni-bot not running: nothing to manage */
		}
		if (r == 0)
		{
			mn  = -2;
			mx  = -2;
			bal = -2;
		}
		/* v0.22.0: a direct switch from another mode that manages
		 * Omni-bot (Hide 'n Seek, Duel, Zombie, One in the Chamber) -
		 * take over the operator's values it still holds instead of
		 * the ones it set (g_vg_botstate.c hand-over note). Trickjump
		 * kicks the bots itself (takerKicks 1). */
		taken = vg_BotState_TakeOverCounts("vg_tj_botstate", 1, &mn, &mx, &bal, &from);
		vg_TJ_SetBotState(va("%d %d %d %d", want, mn, mx, bal));
		trap_SendConsoleCommand(EXEC_APPEND, "bot balanceteams 0\nbot minbots -1\nbot maxbots -1\nbot kickall\n");
		G_LogPrintf("VG_Trickjump: bots off saved minbots=%d maxbots=%d balance=%d%s%s\n", mn, mx, bal,
		            taken ? (from[0] ? " (taken over from " : " (restored by the previous mode a moment ago") : "",
		            taken ? (from[0] ? va("%s)", from) : ")") : "");
		s_tj.nextRekick = level.time + VG_TJ_REKICK_MS;
		return;
	}

	if (want == 0 && engaged == 0)
	{
		static int lastLevel = -1;

		/* Managed since an earlier map: Omni-bot has read its file again
		 * and would fill the server up with bots (vg_BotState_NewLevel). */
		if (vg_BotState_NewLevel(&lastLevel))
		{
			trap_SendConsoleCommand(EXEC_APPEND, "bot balanceteams 0\nbot minbots -1\nbot maxbots -1\nbot kickall\n");
			s_tj.nextRekick = level.time + VG_TJ_REKICK_MS;
			return;
		}
	}

	if (want == 0 && engaged == 0 && level.time >= s_tj.nextRekick)
	{
		/* An admin's "!bot add" (or an old omni-bot.cfg) brought a bot
		 * back: out again. */
		for (i = 0; i < level.maxclients; i++)
		{
			if (g_entities[i].inuse && g_entities[i].client && vg_TJ_IsBot(&g_entities[i]))
			{
				anyBot = 1;
				break;
			}
		}
		if (anyBot)
		{
			trap_SendConsoleCommand(EXEC_APPEND, "bot kickall\n");
			s_tj.nextRekick = level.time + VG_TJ_REKICK_MS;
		}
	}
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

static void vg_TJ_OnBegin(void)
{
	char hex[9];

	if (!s_tj.loaded)
	{
		/* Once per map: the zones (and with them the records of their
		 * course). A mode switch back and forth keeps them. */
		s_tj.loaded = 1;
		vg_TJ_SetMapName();
		vg_TJ_LoadZones();
	}
	vg_TJ_HashHex(s_tj.hash, hex);
	G_LogPrintf("VG_Trickjump: begin map=%s zones=%d cps=%d ready=%d course=%s records=%d\n", s_tj.map, s_tj.course.n,
	            vg_TJ_CourseCpCount(&s_tj.course), vg_TJ_CourseReady(&s_tj.course), hex, s_tjTable.n);
	trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^5Trickjump^7 is on: no damage, /save and /load, timed runs")));
	if (!vg_TJ_CourseReady(&s_tj.course))
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 this map has no course yet (an admin places one with /vg_tj_zone)")));
	}
	vg_TJ_SendBestAll();
}

static void vg_TJ_OnStop(void)
{
	int i;

	G_LogPrintf("VG_Trickjump: stop runs=%d finishes=%d pbs=%d records=%d\n", s_tj.runs, s_tj.finishes, s_tj.pbs, s_tj.records);
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_TJ_StopRun(i);
		vg_TJ_SavesClear(&s_tj.cl[i].saves);
	}
	/* During play the players get the normal game's loadout back (a
	 * fresh spawn where they stand would be a teleport; ClientSpawn picks
	 * a spawn point), the Zombie way. At the map's end nothing moves. */
	if (g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];

			if (vg_TJ_Team(e) && vg_TJ_Alive(e))
			{
				ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
			}
		}
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^5Trickjump^7 is over: normal game rules again")));
	}
}

/** The packed "vgt" for cgame (HUD, markers, stamina prediction). */
static void vg_TJ_BuildCS(void)
{
	vg_tj_cs_t cs;

	s_tj.cs[0] = '\0';
	if (!s_tj.on)
	{
		return;
	}
	Com_Memset(&cs, 0, sizeof(cs));
	cs.zver    = s_tj.zver;
	cs.ready   = vg_TJ_CourseReady(&s_tj.course);
	cs.ncps    = vg_TJ_CourseCpCount(&s_tj.course);
	cs.markers = vg_TJ_Get(VG_TJ_MARKERS) ? 1 : 0;
	cs.stamina = vg_TJ_Get(VG_TJ_STAMINA) ? 1 : 0;
	cs.ghost   = vg_TJ_Get(VG_TJ_GHOST) ? 1 : 0;
	if (!vg_TJ_PackCS(s_tj.cs, sizeof(s_tj.cs), &cs))
	{
		s_tj.cs[0] = '\0';
	}
}

static void vg_TJ_Frame(void)
{
	int want, i;

	vg_TJ_ManageBots();

	want = vg_TJ_ShouldRun();
	if (want && !s_tj.on)
	{
		s_tj.on = 1;
		vg_TJ_OnBegin();
	}
	else if (!want && s_tj.on)
	{
		s_tj.on = 0;
		vg_TJ_OnStop();
	}
	if (s_tj.on)
	{
		/* A run stops when its player is no longer a living team player
		 * (went to the spectators, limbo): the post-move hook only sees
		 * players who move. */
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];

			if (s_tj.cl[i].run.state != VG_TJ_RUN_IDLE && (!vg_TJ_Team(e) || !vg_TJ_Alive(e)))
			{
				vg_TJ_StopRun(i);
			}
		}
	}
	vg_TJ_BuildCS();
}

/* ------------------------------------------------------------------ */
/* Runs                                                               */
/* ------------------------------------------------------------------ */

/** The diff of a split against a record's split of the same checkpoint. */
static int vg_TJ_SplitDiff(int recIndex, int cp, int split)
{
	const vg_tj_rec_t *r;

	if (recIndex < 0 || recIndex >= s_tjTable.n || cp < 1 || cp > VG_TJ_MAX_CPS)
	{
		return VG_TJ_NODIFF;
	}
	r = &s_tjTable.r[recIndex];
	if (cp > r->ncp || r->cp[cp - 1] < 0)
	{
		return VG_TJ_NODIFF;
	}
	return split - r->cp[cp - 1];
}

/** The highest checkpoint number of the course (the record's ncp). */
static int vg_TJ_TopCp(void)
{
	int m = vg_TJ_CourseCpMask(&s_tj.course), n = 0;

	while (m)
	{
		n++;
		m = (int)((unsigned int)m >> 1);
	}
	return n;
}

/** A finished run: records, messages, the log line. */
static void vg_TJ_OnFinish(gentity_t *ent, int slot, int ms)
{
	vg_tj_client_t *c = &s_tj.cl[slot];
	const char     *id = vg_Admin_SlotId(slot);
	int            cheats = trap_Cvar_VariableIntegerValue("sv_cheats");
	int            prevPb = VG_TJ_NOTIME, prevSr = VG_TJ_NOTIME, rank = 0, flags = 0, pbDiff, srDiff, ncp;
	int            mine;

	ncp = vg_TJ_TopCp();
	s_tj.finishes++;
	c->finishes++;
	if (s_tj.bestMs < 0 || ms < s_tj.bestMs)
	{
		s_tj.bestMs   = ms;
		s_tj.bestSlot = slot;
	}
	/* The old values first (they are what the diffs compare with). */
	mine   = vg_TJ_RecFind(&s_tjTable, id);
	prevPb = mine >= 0 ? s_tjTable.r[mine].ms : VG_TJ_NOTIME;
	prevSr = s_tjTable.n > 0 ? s_tjTable.r[0].ms : VG_TJ_NOTIME;
	if (!cheats && id[0])
	{
		/* sv_cheats 1 allows setviewpos, noclip toggles, give: no time
		 * of such a server is a record. No id (bots, clients without a
		 * cl_guid): nothing to keep the time under. */
		flags = vg_TJ_RecSubmit(&s_tjTable, id, ent->client->pers.netname, ms, vg_Admin_Now(), ncp, c->run.cpTime,
		                        &prevPb, &prevSr, &rank);
	}
	pbDiff = prevPb != VG_TJ_NOTIME ? ms - prevPb : VG_TJ_NODIFF;
	srDiff = prevSr != VG_TJ_NOTIME ? ms - prevSr : VG_TJ_NODIFF;
	if (flags & VG_TJ_REC_STORED)
	{
		vg_TJ_SaveRecords();
	}
	if (flags & VG_TJ_REC_PB)
	{
		s_tj.pbs++;
	}
	if (flags & VG_TJ_REC_SERVER)
	{
		s_tj.records++;
	}
	vg_TJ_SendRun(slot, 4, ms, pbDiff, srDiff, flags, 0);

	G_LogPrintf("VG_Trickjump: run client=%d time=%d cps=%d pb=%d record=%d rank=%d prevpb=%d prevrecord=%d stored=%d\n",
	            slot, ms, vg_TJ_CourseCpCount(&s_tj.course), (flags & VG_TJ_REC_PB) ? 1 : 0, (flags & VG_TJ_REC_SERVER) ? 1 : 0,
	            rank, prevPb, prevSr, (flags & VG_TJ_REC_STORED) ? 1 : 0);
	if (flags & VG_TJ_REC_SERVER)
	{
		G_LogPrintf("VG_Trickjump: record client=%d time=%d prev=%d\n", slot, ms, prevSr);
	}

	/* Messages. A server record goes to everybody (announce >= 1), a
	 * personal best to the player, every finish to everybody with
	 * announce 2. The HUD shows the time and the diffs anyway. */
	if ((flags & VG_TJ_REC_SERVER) && vg_TJ_Get(VG_TJ_ANNOUNCE) >= 1)
	{
		if (prevSr != VG_TJ_NOTIME)
		{
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 %s^7 set a new server record: ^2%s^7 (%s)",
			                                                      ent->client->pers.netname, vg_TJ_Time(ms), vg_TJ_Diff(srDiff))));
		}
		else
		{
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 %s^7 set the first record of this course: ^2%s",
			                                                      ent->client->pers.netname, vg_TJ_Time(ms))));
		}
		/* The banner for everybody else: the runner's own HUD already
		 * shows "NEW SERVER RECORD" with the time (cg_vg_trickjump.c),
		 * a centre print on top would cover its record line. */
		{
			int k;

			for (k = 0; k < level.maxclients; k++)
			{
				if (k != slot && g_entities[k].inuse && g_entities[k].client && g_entities[k].client->pers.connected == CON_CONNECTED
				    && !vg_TJ_IsBot(&g_entities[k]))
				{
					trap_SendServerCommand(k, va("cp \"%s\" 1", vg_Tr("^2NEW SERVER RECORD^7 by %s^7: %s", ent->client->pers.netname, vg_TJ_Time(ms))));
				}
			}
		}
	}
	else if (flags & VG_TJ_REC_PB)
	{
		if (prevPb != VG_TJ_NOTIME)
		{
			trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 new personal best: ^2%s^7 (%s), rank %d",
			                                                        vg_TJ_Time(ms), vg_TJ_Diff(pbDiff), rank)));
		}
		else
		{
			trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 first finish: ^2%s^7, rank %d", vg_TJ_Time(ms), rank)));
		}
		if (vg_TJ_Get(VG_TJ_ANNOUNCE) >= 2)
		{
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 %s^7 finished in %s", ent->client->pers.netname, vg_TJ_Time(ms))));
		}
	}
	else
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 finished in %s (personal best %s)", vg_TJ_Time(ms),
		                                                        prevPb != VG_TJ_NOTIME ? vg_TJ_Time(prevPb) : "-")));
		if (vg_TJ_Get(VG_TJ_ANNOUNCE) >= 2)
		{
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 %s^7 finished in %s", ent->client->pers.netname, vg_TJ_Time(ms))));
		}
		if ((cheats || !id[0]) && !c->notStoredTold && !vg_TJ_IsBot(ent))
		{
			c->notStoredTold = 1;
			trap_SendServerCommand(slot, va("print \"%s\n\"", cheats
			                                ? vg_Tr("^5Trickjump:^7 sv_cheats is on, times are not stored on this server")
			                                : vg_Tr("^5Trickjump:^7 your client has no valid cl_guid, your times are not stored")));
		}
	}
	if (flags & VG_TJ_REC_SERVER)
	{
		vg_TJ_SendBestAll();
	}
	else if (flags & VG_TJ_REC_PB)
	{
		vg_TJ_SendBest(slot);
	}
}

static void vg_TJ_PostMove(gentity_t *ent, const float *oldOrigin, int oldTime)
{
	gclient_t      *client;
	vg_tj_client_t *c;
	vg_tj_step_t   st;
	float          p0[3], p1[3], mins[3], maxs[3];
	int            slot, ev, k, mine;

	if (!s_tj.on || !ent || !ent->client)
	{
		return;
	}
	client = ent->client;
	slot   = (int)(ent - g_entities);
	c      = &s_tj.cl[slot];
	if (client->noclip || !vg_TJ_Alive(ent) || !vg_TJ_Team(ent) || !vg_TJ_CourseReady(&s_tj.course))
	{
		/* Noclip (sv_cheats) flies through any course: no run. */
		if (c->run.state != VG_TJ_RUN_IDLE)
		{
			vg_TJ_StopRun(slot);
		}
		return;
	}
	for (k = 0; k < 3; k++)
	{
		p0[k]   = oldOrigin[k];
		p1[k]   = client->ps.origin[k];
		mins[k] = ent->r.mins[k];
		maxs[k] = ent->r.maxs[k];
	}
	ev = vg_TJ_RunStep(&c->run, &s_tj.course, p0, p1, mins, maxs, oldTime, client->ps.commandTime,
	                   vg_TJ_Get(VG_TJ_CPORDER), vg_TJ_Get(VG_TJ_CPREQUIRED), &st);
	if (!ev)
	{
		return;
	}
	if (ev & VG_TJ_EV_START)
	{
		s_tj.runs++;
		vg_TJ_SendRun(slot, VG_TJ_RUN_RUNNING, c->run.start, 0, 0, 0, 0);
	}
	else if (ev & VG_TJ_EV_ARMED)
	{
		vg_TJ_SendRun(slot, VG_TJ_RUN_ARMED, 0, 0, 0, 0, 0);
	}
	else if (ev & VG_TJ_EV_IDLE)
	{
		vg_TJ_SendRun(slot, VG_TJ_RUN_IDLE, 0, 0, 0, 0, 0);
	}
	if (ev & VG_TJ_EV_CP)
	{
		mine = vg_TJ_RecFind(&s_tjTable, vg_Admin_SlotId(slot));
		for (k = 0; k < st.ncps; k++)
		{
			vg_TJ_SendRun(slot, 3, c->run.start, st.cpNum[k], st.cpSplit[k], vg_TJ_SplitDiff(mine, st.cpNum[k], st.cpSplit[k]),
			              vg_TJ_SplitDiff(s_tjTable.n > 0 ? 0 : -1, st.cpNum[k], st.cpSplit[k]));
		}
	}
	if (ev & VG_TJ_EV_MISSED)
	{
		char list[64];

		list[0] = '\0';
		for (k = 1; k <= VG_TJ_MAX_CPS; k++)
		{
			if (st.missing & (1 << (k - 1)))
			{
				Q_strcat(list, sizeof(list), va(list[0] ? ", %d" : "%d", k));
			}
		}
		if (!vg_TJ_IsBot(ent))
		{
			trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^5Trickjump:^7 checkpoints missing: %s", list)));
		}
	}
	if (ev & VG_TJ_EV_FINISH)
	{
		vg_TJ_OnFinish(ent, slot, st.finishMs);
	}
}

/* ------------------------------------------------------------------ */
/* Gameplay hooks                                                     */
/* ------------------------------------------------------------------ */

static int vg_TJ_SpawnRule(gentity_t *ent)
{
	/* Instant respawn: a jumper who fell (fall damage on) or used /kill
	 * wants back at once, not in the next reinforcement wave. */
	if (!s_tj.on || !ent->client || !vg_TJ_Team(ent))
	{
		return VG_MODE_SPAWN_STOCK;
	}
	return VG_MODE_SPAWN_NOW;
}

static void vg_TJ_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	(void)attacker;
	(void)meansOfDeath;
	if (!s_tj.on || !self->client)
	{
		return;
	}
	vg_TJ_StopRun((int)(self - g_entities));
}

static void vg_TJ_ClientDisconnect(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	/* Nothing of a former occupant of the slot survives (saves, marks). */
	if (s_tj.cl[clientNum].sentState > 0)
	{
		vg_TJ_SendRun(clientNum, VG_TJ_RUN_IDLE, 0, 0, 0, 0, 0);
	}
	Com_Memset(&s_tj.cl[clientNum], 0, sizeof(s_tj.cl[clientNum]));
	vg_TJ_RunReset(&s_tj.cl[clientNum].run);
	s_tj.cl[clientNum].sentState = -1;
	if (s_tj.bestSlot == clientNum)
	{
		s_tj.bestSlot = -1;
	}
}

static int vg_TJ_DamageAllowed(gentity_t *targ, gentity_t *attacker)
{
	/* The owner's "players can't hurt each other": no hit of a player on
	 * another player, whatever g_friendlyFire says (and no knockback:
	 * G_Damage returns before it). Self damage and the world (falls,
	 * map hazards) go on to vg_TJ_DamageScale. */
	if (!s_tj.on || !targ || !attacker || targ == attacker || !targ->client || !attacker->client)
	{
		return 1;
	}
	return 0;
}

static int vg_TJ_DamageScale(gentity_t *targ, gentity_t *attacker, int mod, int take)
{
	/* Falls and your own explosives deal no damage unless the operator
	 * wants them (_falldamage / _selfdamage). The take is zeroed here,
	 * AFTER the knockback was computed, so a rocket or grenade jump
	 * still pushes (with a class loadout) but does not hurt. The map's
	 * own hazards (trigger_hurt, crushers, water) stay: a death pit has
	 * to reset a jumper. */
	if (!s_tj.on || !targ || !targ->client)
	{
		return take;
	}
	if (mod == MOD_FALLING && !vg_TJ_Get(VG_TJ_FALLDAMAGE))
	{
		return 0;
	}
	if (attacker == targ && !vg_TJ_Get(VG_TJ_SELFDAMAGE))
	{
		return 0;
	}
	return take;
}

static int vg_TJ_SpawnWeapons(gclient_t *client)
{
	if (!s_tj.on || !client)
	{
		return 0;
	}
	(void)vg_TJ_Get(0);   /* refresh the loadout cache */
	if (s_tj.loadoutClass)
	{
		return 0;   /* "class": the stock loadout (no damage anyway) */
	}
	/* SetWolfSpawnWeapons gave the class knife and nothing else yet;
	 * returning 1 skips the grenades, guns and class items. The knife
	 * war's loadout is exactly the knife (no class tools: no medic packs
	 * or ammo to throw around a jump course); other words keep the class
	 * tools like Zombie's human loadout. */
	if (!vg_FunWeaponWar_GiveMode(client, s_tj.loadoutWar, s_tj.loadoutWar == VG_WW_KNIFE ? qfalse : qtrue))
	{
		return 0;
	}
	if (s_tj.loadoutWar == VG_WW_KNIFE)
	{
		client->ps.weapon = COM_BitCheck(client->ps.weapons, WP_KNIFE_KABAR) ? WP_KNIFE_KABAR : WP_KNIFE;
	}
	return 1;
}

static int vg_TJ_CanPickupWeapon(gentity_t *ent)
{
	/* A fixed loadout stays fixed (nothing lies around anyway without
	 * deaths); the stock loadout picks up as usual. */
	if (!s_tj.on || !ent || !ent->client)
	{
		return 1;
	}
	(void)vg_TJ_Get(0);
	return s_tj.loadoutClass ? 1 : 0;
}

static int vg_TJ_TeamCommand(gentity_t *ent, int *team)
{
	/* Team free (owner plan): both teams, any size. PLACED skips the
	 * stock g_teamForceBalance check, which would otherwise refuse the
	 * fuller team although teams mean nothing here. */
	if (!s_tj.on || !ent->client || (*team != TEAM_AXIS && *team != TEAM_ALLIES))
	{
		return VG_MODE_TEAM_OK;
	}
	return VG_MODE_TEAM_PLACED;
}

static int vg_TJ_BlocksObjectiveEnd(void)
{
	/* No objectives: a jumper who stumbles over a flag or a constructible
	 * must not end the map. It runs until its timelimit. */
	return s_tj.on;
}

/* ------------------------------------------------------------------ */
/* Teleports (/load, /tjreset)                                        */
/* ------------------------------------------------------------------ */

/** Is the spot free of other players (the box of ent placed there)? */
static int vg_TJ_SpotFree(gentity_t *ent, const vec3_t origin)
{
	trace_t tr;

	trap_Trace(&tr, origin, ent->r.mins, ent->r.maxs, origin, ent->s.number, CONTENTS_BODY);
	return !(tr.startsolid && tr.entityNum >= 0 && tr.entityNum < MAX_CLIENTS);
}

/**
 * @brief Put a player at a spot: velocity zero, optional view angles,
 *        crouching when saved so. The teleport bit tells cgame not to
 *        interpolate (no smear across the map). No telefrag: the caller
 *        checked that the spot is free of players.
 */
static void vg_TJ_Teleport(gentity_t *ent, const vec3_t origin, const vec3_t angles, int ducked)
{
	gclient_t *cl = ent->client;

	VectorCopy(origin, cl->ps.origin);
	VectorClear(cl->ps.velocity);
	cl->ps.eFlags   ^= EF_TELEPORT_BIT;
	cl->ps.eFlags   &= ~(EF_PRONE | EF_PRONE_MOVING);
	cl->ps.pm_time   = 0;
	cl->ps.pm_flags &= ~(PMF_TIME_LAND | PMF_TIME_KNOCKBACK | PMF_TIME_WATERJUMP);
	if (ducked)
	{
		/* Saved crouching under a low ceiling: standing up there would
		 * stick in it; pmove stands up by itself where there is room. */
		cl->ps.pm_flags |= PMF_DUCKED;
	}
	if (angles)
	{
		SetClientViewAngle(ent, angles);
	}
	BG_PlayerStateToEntityState(&cl->ps, &ent->s, level.time, qtrue);
	VectorCopy(cl->ps.origin, ent->r.currentOrigin);
	trap_LinkEntity(ent);
}

/** Common checks of /save, /load, /tjreset; 1 = go on. */
static int vg_TJ_CmdCheck(gentity_t *ent, int needAlive)
{
	if (!ent || !ent->client)
	{
		return 0;
	}
	if (!s_tj.on)
	{
		trap_SendServerCommand((int)(ent - g_entities), va("print \"%s\n\"", vg_Tr("Trickjump is not running on this server.")));
		return 0;
	}
	if (needAlive && (!vg_TJ_Team(ent) || !vg_TJ_Alive(ent)))
	{
		trap_SendServerCommand((int)(ent - g_entities), va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 only for living players on a team.")));
		return 0;
	}
	return 1;
}

/** The slot argument (1-based), 0 when none was given, -1 when garbage. */
static int vg_TJ_SlotArg(void)
{
	char arg[16];
	int  i;

	if (trap_Argc() < 2)
	{
		return 0;
	}
	trap_Argv(1, arg, sizeof(arg));
	for (i = 0; arg[i]; i++)
	{
		if (arg[i] < '0' || arg[i] > '9' || i > 3)
		{
			return -1;
		}
	}
	return i ? Q_atoi(arg) : 0;
}

/** Explain a refused /save or /load. */
static void vg_TJ_SlotReply(int slot, int r, int wait, int slots)
{
	switch (r)
	{
	case VG_TJ_SL_OFF:
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 /save and /load are off on this server.")));
		break;
	case VG_TJ_SL_BADSLOT:
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 use a slot from 1 to %d.", slots)));
		break;
	case VG_TJ_SL_COOLDOWN:
		trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^5Trickjump:^7 wait %d.%d s", wait / 1000, (wait % 1000) / 100)));
		break;
	case VG_TJ_SL_AIR:
		trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^5Trickjump:^7 you can only save on the ground.")));
		break;
	case VG_TJ_SL_EMPTY:
		trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^5Trickjump:^7 nothing saved in that slot yet.")));
		break;
	default:
		break;
	}
}

void vg_ModeTrickjump_SaveCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	gclient_t *cl;
	int       slot, arg, r, wait = 0, slots;
	float     o[3], a[3];

	(void)dwCommand;
	(void)value;
	if (!vg_TJ_CmdCheck(ent, 1))
	{
		return;
	}
	cl    = ent->client;
	slot  = (int)(ent - g_entities);
	arg   = vg_TJ_SlotArg();
	slots = vg_TJ_Get(VG_TJ_SAVESLOTS);
	VectorCopy(cl->ps.origin, o);
	VectorCopy(cl->ps.viewangles, a);
	r = vg_TJ_Save(&s_tj.cl[slot].saves, arg < 0 ? -1 : arg, slots, level.time, vg_TJ_Get(VG_TJ_SAVECOOLDOWN),
	               cl->ps.groundEntityNum != ENTITYNUM_NONE, vg_TJ_Get(VG_TJ_SAVEGROUND),
	               o, a, (cl->ps.pm_flags & PMF_DUCKED) || (cl->ps.eFlags & EF_PRONE), &wait);
	if (r != VG_TJ_SL_OK)
	{
		vg_TJ_SlotReply(slot, r, wait, slots);
		return;
	}
	trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^5Trickjump:^7 position saved (slot %d)", arg > 0 ? arg : 1)));
}

void vg_ModeTrickjump_LoadCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	vg_tj_slot_t sp;
	int          slot, arg, r, wait = 0, slots, running;
	vec3_t       o, a;

	(void)dwCommand;
	(void)value;
	if (!vg_TJ_CmdCheck(ent, 1))
	{
		return;
	}
	slot  = (int)(ent - g_entities);
	arg   = vg_TJ_SlotArg();
	slots = vg_TJ_Get(VG_TJ_SAVESLOTS);
	r     = vg_TJ_Load(&s_tj.cl[slot].saves, arg < 0 ? -1 : arg, slots, level.time, vg_TJ_Get(VG_TJ_LOADCOOLDOWN), &sp, &wait);
	if (r != VG_TJ_SL_OK)
	{
		vg_TJ_SlotReply(slot, r, wait, slots);
		return;
	}
	VectorCopy(sp.origin, o);
	VectorCopy(sp.angles, a);
	if (!vg_TJ_SpotFree(ent, o))
	{
		/* Another jumper stands on the spot: a teleport would stick
		 * both players into each other. The cooldown is not spent. */
		s_tj.cl[slot].saves.lastLoad = 0;
		trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^5Trickjump:^7 somebody is standing on that spot.")));
		return;
	}
	/* A /load always stops a running timer: a practised jump must never
	 * become part of a timed run. */
	running = s_tj.cl[slot].run.state == VG_TJ_RUN_RUNNING;
	vg_TJ_StopRun(slot);
	vg_TJ_Teleport(ent, o, a, sp.ducked);
	if (running)
	{
		trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^5Trickjump:^7 run stopped (/load)")));
	}
}

void vg_ModeTrickjump_ResetCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	vg_tj_saves_t *sv;
	int           slot, i, cd;
	vec3_t        o;

	(void)dwCommand;
	(void)value;
	if (!vg_TJ_CmdCheck(ent, 1))
	{
		return;
	}
	slot = (int)(ent - g_entities);
	sv   = &s_tj.cl[slot].saves;
	cd   = vg_TJ_Get(VG_TJ_LOADCOOLDOWN);
	/* The load cooldown: /tjreset is a teleport like /load. */
	if (sv->lastLoad && level.time >= sv->lastLoad && level.time - sv->lastLoad < cd)
	{
		vg_TJ_SlotReply(slot, VG_TJ_SL_COOLDOWN, cd - (level.time - sv->lastLoad), 0);
		return;
	}
	sv->lastLoad = level.time ? level.time : 1;
	vg_TJ_StopRun(slot);
	i = vg_TJ_CourseFind(&s_tj.course, VG_TJ_ZONE_START, 0);
	if (i < 0)
	{
		/* No start zone: a fresh spawn instead. */
		ClientSpawn(ent, qfalse, qfalse, qtrue, qtrue);
		return;
	}
	/* The middle of the start zone's floor: feet on the zone's bottom
	 * (an admin's zone starts at the feet of whoever placed it). */
	o[0] = (s_tj.course.z[i].mins[0] + s_tj.course.z[i].maxs[0]) * .5f;
	o[1] = (s_tj.course.z[i].mins[1] + s_tj.course.z[i].maxs[1]) * .5f;
	o[2] = (float)(s_tj.course.z[i].mins[2] - VG_TJ_FEET + 1);
	if (!vg_TJ_SpotFree(ent, o))
	{
		sv->lastLoad = 0;
		trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^5Trickjump:^7 somebody is standing on that spot.")));
		return;
	}
	vg_TJ_Teleport(ent, o, NULL, 0);
}

void vg_ModeTrickjump_TopCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	char hex[9], arg[16];
	int  slot, n, i, mine;

	(void)dwCommand;
	(void)value;
	if (!ent || !ent->client)
	{
		return;
	}
	slot = (int)(ent - g_entities);
	if (!s_tj.loaded || !s_tj.hash)
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 no course on this map.")));
		return;
	}
	n = vg_TJ_Get(VG_TJ_TOPLIST);
	if (trap_Argc() >= 2)
	{
		trap_Argv(1, arg, sizeof(arg));
		if (Q_atoi(arg) > 0)
		{
			n = vg_TJ_Clamp(VG_TJ_TOPLIST, Q_atoi(arg));
		}
	}
	vg_TJ_HashHex(s_tj.hash, hex);
	trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump^7 top %d on %s (course %s, players: %d):", n, s_tj.map, hex, s_tjTable.n)));
	if (!s_tjTable.n)
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 no finished runs yet.")));
		return;
	}
	/* Table rows: numbers and names only, no sentence (docs/I18N.md: not
	 * translated). One print per line keeps every command far below the
	 * engine's 1022 bytes. */
	for (i = 0; i < n && i < s_tjTable.n; i++)
	{
		trap_SendServerCommand(slot, va("print \"^3%3d.^7 %s  %s^7\n\"", i + 1, vg_TJ_Time(s_tjTable.r[i].ms), s_tjTable.r[i].name));
	}
	mine = vg_TJ_RecFind(&s_tjTable, vg_Admin_SlotId(slot));
	if (mine >= n)
	{
		trap_SendServerCommand(slot, va("print \"^3%3d.^7 %s  %s^7\n\"", mine + 1, vg_TJ_Time(s_tjTable.r[mine].ms), s_tjTable.r[mine].name));
	}
}

void vg_ModeTrickjump_SyncCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	int slot, i;

	(void)dwCommand;
	(void)value;
	if (!ent || !ent->client || !s_tj.on)
	{
		return;   /* cgame only asks while the "vgt" key is there */
	}
	slot = (int)(ent - g_entities);
	if (s_tj.cl[slot].lastSync && level.time >= s_tj.cl[slot].lastSync && level.time - s_tj.cl[slot].lastSync < VG_TJ_SYNC_MS)
	{
		return;   /* cgame asks again if it still lacks the zones */
	}
	s_tj.cl[slot].lastSync = level.time ? level.time : 1;
	vg_TJ_SendZones(slot);
	vg_TJ_SendBest(slot);
	/* The runs in progress, so a fresh spectator sees the timer of the
	 * player he follows at once. */
	for (i = 0; i < level.maxclients; i++)
	{
		const vg_tj_run_t *r = &s_tj.cl[i].run;

		if (r->state == VG_TJ_RUN_RUNNING)
		{
			trap_SendServerCommand(slot, va("vgtjr %d %d %d 0 0 0 0", i, VG_TJ_RUN_RUNNING, r->start));
		}
		else if (r->state == VG_TJ_RUN_ARMED)
		{
			trap_SendServerCommand(slot, va("vgtjr %d %d 0 0 0 0 0", i, VG_TJ_RUN_ARMED));
		}
	}
}

/* ------------------------------------------------------------------ */
/* /vg_tj_zone (admins)                                               */
/* ------------------------------------------------------------------ */

static void vg_TJ_ZoneUsage(int slot)
{
	/* Command syntax stays English (docs/I18N.md). */
	trap_SendServerCommand(slot, "print \"^3usage:^7 /vg_tj_zone start|finish [size] | cp <n> [size] | <start|finish|cp n> box | mark | del <start|finish|cp n|all> | list | reload\n\"");
}

/** "start" / "finish" / "cp <n>" at argument index *ai; type or -1. */
static int vg_TJ_ZoneArg(int *ai, int *num)
{
	char word[16];

	trap_Argv(*ai, word, sizeof(word));
	(*ai)++;
	*num = 0;
	if (!Q_stricmp(word, "start"))
	{
		return VG_TJ_ZONE_START;
	}
	if (!Q_stricmp(word, "finish") || !Q_stricmp(word, "end"))
	{
		return VG_TJ_ZONE_FINISH;
	}
	if (!Q_stricmp(word, "cp") || !Q_stricmp(word, "checkpoint"))
	{
		trap_Argv(*ai, word, sizeof(word));
		(*ai)++;
		*num = Q_atoi(word);
		return (*num >= 1 && *num <= VG_TJ_MAX_CPS) ? VG_TJ_ZONE_CP : -1;
	}
	return -1;
}

/** "start", "finish" or "cp 3" for messages (not translated: a keyword). */
static const char *vg_TJ_ZoneName(int type, int num)
{
	return type == VG_TJ_ZONE_CP ? va("cp %d", num) : vg_TJ_ZoneWord(type);
}

void vg_ModeTrickjump_ZoneCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	char word[16];
	int  slot, ai = 1, type, num, a[3], b[3], size, height, k, feet;

	(void)dwCommand;
	(void)value;
	if (!ent || !ent->client)
	{
		return;
	}
	slot = (int)(ent - g_entities);
	/* The admin permission "mode" (letter g, the one !mode needs): who
	 * may switch the game mode may also build its course. Referees too. */
	if (!vg_Admin_SlotHasPerm(slot, "mode") && !ent->client->sess.referee)
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 placing zones needs the admin permission \"mode\".")));
		return;
	}
	if (!s_tj.on)
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("Trickjump is not running on this server.")));
		return;
	}
	if (trap_Argc() < 2)
	{
		vg_TJ_ZoneUsage(slot);
		return;
	}
	trap_Argv(1, word, sizeof(word));
	feet = (int)floor(ent->client->ps.origin[2] + VG_TJ_FEET);

	if (!Q_stricmp(word, "list"))
	{
		char line[128];

		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 zones on %s: %d", s_tj.map, s_tj.course.n)));
		for (k = 0; k < s_tj.course.n; k++)
		{
			if (vg_TJ_ZoneLine(&s_tj.course, k, line, sizeof(line)) > 0)
			{
				trap_SendServerCommand(slot, va("print \"  %s\"", line));
			}
		}
		return;
	}
	if (!Q_stricmp(word, "mark"))
	{
		s_tj.cl[slot].haveMark = 1;
		s_tj.cl[slot].mark[0]  = (int)floor(ent->client->ps.origin[0] + .5f);
		s_tj.cl[slot].mark[1]  = (int)floor(ent->client->ps.origin[1] + .5f);
		s_tj.cl[slot].mark[2]  = feet;
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 corner marked at %d %d %d. Walk to the opposite corner and use /vg_tj_zone <zone> box.",
		                                                        s_tj.cl[slot].mark[0], s_tj.cl[slot].mark[1], s_tj.cl[slot].mark[2])));
		return;
	}
	if (!Q_stricmp(word, "reload"))
	{
		vg_TJ_LoadZones();
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 zones reloaded: %d.", s_tj.course.n)));
		return;
	}
	if (!Q_stricmp(word, "del") || !Q_stricmp(word, "delete"))
	{
		ai = 2;
		trap_Argv(2, word, sizeof(word));
		if (!Q_stricmp(word, "all"))
		{
			vg_TJ_CourseClear(&s_tj.course);
			type = -2;
			num  = 0;
		}
		else
		{
			type = vg_TJ_ZoneArg(&ai, &num);
			if (type < 0 || !vg_TJ_CourseDel(&s_tj.course, type, num))
			{
				trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 no such zone.")));
				return;
			}
		}
		vg_TJ_CourseChanged();
		vg_TJ_SaveZones();
		G_LogPrintf("VG_Trickjump: zone client=%d del=%s zones=%d\n", slot, type == -2 ? "all" : vg_TJ_ZoneName(type, num), s_tj.course.n);
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 zone removed, %d left. The course changed: records start fresh for it.", s_tj.course.n)));
		return;
	}

	/* Place a zone. */
	type = vg_TJ_ZoneArg(&ai, &num);
	if (type < 0)
	{
		vg_TJ_ZoneUsage(slot);
		return;
	}
	height = vg_TJ_Get(VG_TJ_ZONEHEIGHT);
	trap_Argv(ai, word, sizeof(word));
	if (!Q_stricmp(word, "box"))
	{
		/* Spanned by the mark and where the admin stands now. */
		if (!s_tj.cl[slot].haveMark)
		{
			trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 use /vg_tj_zone mark at one corner first.")));
			return;
		}
		for (k = 0; k < 2; k++)
		{
			int here = (int)floor(ent->client->ps.origin[k] + .5f);

			a[k] = MIN(here, s_tj.cl[slot].mark[k]) - VG_TJ_BOX_MARGIN;
			b[k] = MAX(here, s_tj.cl[slot].mark[k]) + VG_TJ_BOX_MARGIN;
		}
		a[2] = MIN(feet, s_tj.cl[slot].mark[2]);
		b[2] = MAX(feet, s_tj.cl[slot].mark[2]) + height;
	}
	else
	{
		/* A box around the admin: _zonesize to each side (or the size
		 * given), from his feet up by _zoneheight. */
		size = word[0] ? Q_atoi(word) : vg_TJ_Get(VG_TJ_ZONESIZE);
		size = vg_TJ_Clamp(VG_TJ_ZONESIZE, size);
		for (k = 0; k < 2; k++)
		{
			int here = (int)floor(ent->client->ps.origin[k] + .5f);

			a[k] = here - size;
			b[k] = here + size;
		}
		a[2] = feet;
		b[2] = feet + height;
	}
	if (!vg_TJ_CourseSet(&s_tj.course, type, num, a, b))
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 that zone cannot be placed here.")));
		return;
	}
	vg_TJ_CourseChanged();
	if (!vg_TJ_SaveZones())
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 the zone file could not be written (see the server console).")));
	}
	G_LogPrintf("VG_Trickjump: zone client=%d set=%s mins=%d,%d,%d maxs=%d,%d,%d zones=%d\n", slot, vg_TJ_ZoneName(type, num),
	            a[0], a[1], a[2], b[0], b[1], b[2], s_tj.course.n);
	trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Trickjump:^7 zone %s placed (%d zones, course %s). Records start fresh for a changed course.",
	                                                        vg_TJ_ZoneName(type, num), s_tj.course.n,
	                                                        vg_TJ_CourseReady(&s_tj.course) ? vg_TrStr(VG_N_("ready")) : vg_TrStr(VG_N_("needs a start and a finish")))));
}

/* ------------------------------------------------------------------ */
/* Presentation, admin, stats                                         */
/* ------------------------------------------------------------------ */

static void vg_TJ_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_tj.cs[0])
	{
		Info_SetValueForKey(info, VG_TJ_CS_KEY, s_tj.cs);
	}
}

static void vg_TJ_RoundInfo(vg_mode_cs_t *out)
{
	/* No rounds: "play" while it runs, round 0 (the framework then
	 * writes no winner and cgame no intermission result). */
	out->phase     = s_tj.on ? VG_MODE_PH_PLAY : VG_MODE_PH_IDLE;
	out->round     = 0;
	out->maxRounds = 0;
	out->phaseEnd  = 0;
	out->winner    = VG_MODE_WIN_NONE;
	out->mvp       = -1;
}

static void vg_TJ_AddInfo(char *buf, int size)
{
	if (!s_tj.on && !vg_Mode_IsSelected(VG_TJ_MODE_NAME))
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, ", ");
	}
	if (vg_TJ_CourseReady(&s_tj.course))
	{
		Q_strcat(buf, size, vg_Tr("Trickjump (checkpoints: %d, save slots: %d)", vg_TJ_CourseCpCount(&s_tj.course),
		                          vg_TJ_Get(VG_TJ_SAVESLOTS)));
	}
	else
	{
		Q_strcat(buf, size, vg_Tr("Trickjump (no course yet, save slots: %d)", vg_TJ_Get(VG_TJ_SAVESLOTS)));
	}
}

static const char *vg_TJ_StatusLine(int i)
{
	char hex[9];

	switch (i)
	{
	case 0:
		vg_TJ_HashHex(s_tj.hash, hex);
		/* "label: number" instead of "%d zones": vg_Tr has no plural
		 * forms, and "1 zones" reads wrong in both languages. */
		return vg_Tr("Trickjump: %s, zones: %d (checkpoints: %d), course %s, records: %d, best %s",
		             s_tj.on ? vg_TrStr(VG_N_("running")) : vg_TrStr(VG_N_("off")), s_tj.course.n,
		             vg_TJ_CourseCpCount(&s_tj.course), hex, s_tjTable.n, s_tjTable.n ? vg_TJ_Time(s_tjTable.r[0].ms) : "-");
	case 1:
		return vg_Tr("this map: %d runs started, %d finished, %d personal bests, %d server records",
		             s_tj.runs, s_tj.finishes, s_tj.pbs, s_tj.records);
	default:
		return NULL;
	}
}

static int vg_TJ_RestartRound(void)
{
	int i;

	/* !mode restart: every running timer stops (everybody starts fresh
	 * from the start zone); saves stay. */
	if (!s_tj.on)
	{
		return 0;
	}
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_TJ_StopRun(i);
	}
	trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^5Trickjump:^7 all runs were reset by an admin")));
	return 1;
}

/** The mode's own fields of the VG_Mode games.log line. */
static void vg_TJ_StatsFields(char *buf, int size)
{
	char hex[9];

	vg_TJ_HashHex(s_tj.hash, hex);
	Com_sprintf(buf, size, "course=%s runs=%d finishes=%d pbs=%d records=%d best=%d bestclient=%d", hex, s_tj.runs,
	            s_tj.finishes, s_tj.pbs, s_tj.records, s_tj.bestMs, s_tj.bestSlot);
}

/**
 * @brief bg_pmove.c (qagame branch): unlimited sprint from the value
 *        this frame publishes in CS_VG_FUN (same decoder as cgame).
 */
int vg_ModeTrickjump_PmNoFatigue(void)
{
	return s_tj.cs[0] ? vg_TJ_PmNoFatigue(s_tj.cs) : 0;
}

/** @brief The same for "players do not block each other". */
int vg_ModeTrickjump_PmGhost(void)
{
	return s_tj.cs[0] ? vg_TJ_PmGhost(s_tj.cs) : 0;
}

/**
 * @brief 1 while the mode runs, i.e. while its "vgt" key is published
 *        (the same test cgame can make). Used by the fun-mode movement
 *        options (g_vg_funmove.c): air control and crouch slide are off
 *        in Trickjump so course records stay comparable with stock
 *        movement (owner rule "records must be fair").
 */
int vg_ModeTrickjump_Running(void)
{
	return s_tj.cs[0] ? 1 : 0;
}

/**
 * @brief Map clock (v0.22.0, framework hook mapClock): the map-time
 *        setting vg_mode_trickjump_maptime. Trickjump has no rounds that could end
 *        the map, so its round limit is always 0: "-1" (default) keeps
 *        the map's timelimit, N gives a jump session N minutes, and 0
 *        would never end the map - the framework falls back to the
 *        map's timelimit and warns the operator (g_vg_mode.c).
 */
static int vg_TJ_MapClock(int *roundLimit)
{
	*roundLimit = 0;
	return vg_TJ_Get(VG_TJ_MAPTIME);
}

/*
 * Trickjump in the framework's table. No legacy switch (new with the
 * framework), its own HUD (timer and speed instead of the shared round
 * line), not in Last Man Standing (its rounds end when a team is dead,
 * which never happens without damage).
 */
static const vg_mode_def_t s_vg_tjMode =
{
	VG_TJ_MODE_NAME,                  /* name: vg_mode trickjump, !mode trickjump, callvote mode trickjump */
	VG_N_("Trickjump"),               /* displayName                                                */
	NULL,                             /* legacyCvar: none                                           */
	VG_MODE_F_NO_LMS | VG_MODE_F_OWNHUD,
	vg_TJ_RegisterCvars,
	vg_TJ_Init,
	vg_TJ_Frame,
	NULL,                             /* selected: the frame begins it                              */
	NULL,                             /* deselected: the frame stops it                             */
	NULL,                             /* preMove: stamina is predicted in bg_pmove.c ("vgt")        */
	vg_TJ_SpawnRule,
	vg_TJ_PlayerDie,
	vg_TJ_ClientDisconnect,
	vg_TJ_DamageAllowed,
	vg_TJ_SpawnWeapons,
	vg_TJ_CanPickupWeapon,
	vg_TJ_TeamCommand,
	NULL,                             /* snapshotVisible: everybody sees everybody                 */
	vg_TJ_BlocksObjectiveEnd,
	NULL,                             /* timelimit: the map simply ends                             */
	vg_TJ_AppendConfigstring,
	vg_TJ_RoundInfo,
	vg_TJ_AddInfo,
	vg_TJ_StatusLine,
	vg_TJ_RestartRound,
	vg_TJ_StatsFields,
	vg_TJ_DamageScale,
	NULL,                             /* maxHealth: stock                                           */
	vg_TJ_PostMove,
	NULL,                             /* damageFinal: stock damage after the hit region (v0.22.0)     */
	NULL,                             /* botWeapon: Omni-bot's own weapon choice (v0.22.0)            */
	NULL,                             /* freeForAll: the VG_MODE_F_* flags decide (v0.22.0)          */
	vg_TJ_MapClock        /* mapClock: map time while the mode runs (v0.22.0)        */
};

const vg_mode_def_t *vg_ModeTrickjump_Def(void)
{
	return &s_vg_tjMode;
}
