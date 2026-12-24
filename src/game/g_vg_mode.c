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
 * g_vg_mode.c — the game-mode framework, qagame side (v0.18.0).
 *
 * Owner decision (2026-12-07): "Fun-modes as plugins — Gun Game, LMS,
 * Zombie, Trickjump, plus custom modes via Lua API". This file is step
 * 1: the registry, the selection (vg_mode), the hook dispatch, the
 * shared round info for cgame, the games.log stats line, !mode and
 * "callvote mode". Hide 'n Seek (g_vg_fun_hns.c) is the first mode.
 *
 * Why the hooks of EVERY registered mode are called
 * --------------------------------------------------
 * A mode that loses the selection still has work to do: Hide 'n Seek
 * ends its round, puts the players back on their old teams and gives
 * Omni-bot its settings back, all inside its own frame over the next
 * frames. Calling only the selected mode's hooks would need a second
 * "winding down" state in the framework that has to mirror each mode's
 * private state machine. Instead every mode's hooks are no-ops while
 * the mode is idle (one integer test, the rule since v0.16.0), and the
 * framework simply calls all of them. Combination rules for the
 * answers (only one mode can be active at a time, but a deselected one
 * may still be finishing while the next one waits for players):
 *   spawnRule          first answer other than VG_MODE_SPAWN_STOCK
 *   damageAllowed      every mode must allow the hit (AND); a FORCE
 *                      answer (no refusal) skips the stock friendly-fire
 *                      gate (Freeze Tag _teamdamage 1)
 *   spawnWeapons       first mode that handled the loadout
 *   canPickupWeapon    AND
 *   teamCommand        AND, in order (each may rewrite *team); one
 *                      VG_MODE_TEAM_PLACED answer = join with force
 *   snapshotVisible    AND
 *   blocksObjectiveEnd OR
 *   damageScale        chained: each mode gets the previous result
 *   maxHealth          chained like damageScale
 *   postMove           every mode is told (no answer)
 *   damageFinal        chained like damageScale (v0.22.0)
 *   botWeapon          chained: each mode gets the previous request
 *                      (v0.22.0, vg_Mode_BotCmdWeapon)
 *   holdDown           OR: any mode keeps the downed player's body
 *                      (Freeze Tag)
 *   reviveRule         first answer other than VG_MODE_REVIVE_STOCK
 *                      (Freeze Tag)
 *   pliers             first mode that answers 1 (Blueprint)
 *   explosion          every mode is told (no answer) (Blueprint)
 *   spawnPoint         first mode that answers 1 (Blueprint)
 *   cursorHint         every mode is told, only when no stock hint was
 *                      set; a later mode sees an earlier one's hint
 *                      (Blueprint)
 *   botQuery           first mode that answers 1 (Blueprint)
 *   intermissionPoint  first mode that answers 1 (Blueprint)
 *   voteCheck          asked of the TARGET mode only (the one a vote /
 *                      !mode switches to): every other mode has no say
 *                      in a switch to it, so the concept's "any refusal
 *                      wins" is that one answer (Blueprint)
 *
 * Cup mode: vg_mode is read through vg_Fun_GetString, which yields ""
 * while vg_fun is 0, and the selection is "none" before anything else
 * is looked at. A cup server can never run a mode, whatever the cvars
 * say (docs/CUP_VS_PUBLIC.md).
 *
 * Clean reset: vg_Mode_Init (every map start and map_restart, from
 * vg_Fun_Init) runs every mode's init, which wipes all its state, and
 * forgets the selection, so the first frame re-selects and logs it. A
 * switch between modes ends the old one through its own frame (it sees
 * it is no longer selected) and tells it via deselected().
 *
 * Clean-room: our own design on top of the VanguardMod fun framework;
 * no code of another mod was looked at.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "g_vg_fun_hns.h"   /* vg_FunHns_ModeDef: the first registered mode */
#include "bg_vg_i18n.h"     /* vg_Tr / vg_TrStr / VG_N_: player texts (docs/I18N.md) */
#include "g_vg_lua.h"       /* v0.21.0: modes written in Lua (vg_LuaMode_Count / _Get) */

/* How often the selection is re-read (ms of level time). Like the Hide
 * 'n Seek settings cache: the vg_Fun_Get* helpers register and read a
 * cvar plus a map-settings lookup per call, and the hooks ask for the
 * selection per client per frame. !mode / a vote refresh at once. */
#define VG_MODE_READ_MS 250

/*
 * The registry. One accessor per mode, in the order !mode lists them.
 * A new mode = one line here (plus its own file); see g_vg_mode.h.
 * An accessor (not the table itself) because each mode keeps its
 * callbacks file-static next to its state.
 */
typedef const vg_mode_def_t *(*vg_mode_accessor_t)(void);

static const vg_mode_accessor_t s_vg_modeTable[] =
{
	vg_FunHns_ModeDef,     /* "hns": Hide 'n Seek (v0.16.0, framework mode since v0.18.0) */
	vg_ModeGungame_Def,    /* "gungame": Gun Game (g_vg_mode_gungame.c)                   */
	vg_ModeZombie_Def,     /* "zombie": Zombie / infection (g_vg_mode_zombie.c)          */
	vg_ModeTrickjump_Def,   /* "trickjump": timed jump courses (g_vg_mode_trickjump.c)    */
	vg_ModeLms_Def,        /* "lms": Last Man Standing (g_vg_mode_lms.c)                  */
	vg_ModeDuel_Def,       /* "duel": 1v1 Duel with a queue (g_vg_mode_duel.c)            */
	vg_ModeOitc_Def,       /* "oitc": One in the Chamber (g_vg_mode_oitc.c, v0.22.0)      */
	vg_ModeJuggernaut_Def, /* "juggernaut": one buffed player, the killer inherits the crown (g_vg_mode_juggernaut.c) */
	vg_ModeFreezeTag_Def,  /* "freezetag": downed = frozen, team mates thaw (g_vg_mode_freezetag.c) */
	vg_ModeBlueprint_Def,  /* "blueprint": a race to build a structure from salvage (g_vg_mode_blueprint.c) */
	vg_ModeTdm_Def,        /* "tdm": Team Deathmatch, kills win the map (g_vg_mode_tdm.c) */
	vg_ModeDm_Def          /* "dm": Deathmatch, everybody against everybody (g_vg_mode_dm.c) */
};

/* The built-in modes: fixed, in table order. */
#define VG_MODE_BUILTIN ((int)(sizeof(s_vg_modeTable) / sizeof(s_vg_modeTable[0])))

/* v0.21.0: every registered mode = the built-in ones, then the modes Lua
 * scripts registered with vg.mode.register (g_vg_lua.c), in the order
 * they were registered. Not a constant any more: scripts load at every
 * map start and on lua_restart. A built-in mode keeps its index for
 * good; Lua indices only move when a script registers or drops a mode,
 * and vg_Mode_RegistryWillChange / _DidChange keep the selection right
 * across such a move. */
#define VG_MODE_COUNT (VG_MODE_BUILTIN + vg_LuaMode_Count())

/* Framework state. File-static like every fun module's state (no new
 * globals in level, see docs/CODING_STYLE.md); reset in vg_Mode_Init. */
static struct
{
	int  sel;                              /* selected mode index, -1 = normal game        */
	int  announcedSel;                     /* selection the callbacks were told about      */
	int  lastRead;                         /* level time of the last selection read        */
	int  statsLogged;                      /* the intermission stats line was written      */
	char why[16];                          /* where the selection came from (log)          */
	char badName[VG_MODE_NAME_MAX * 2];    /* last unknown vg_mode word warned about       */
	char cs[VG_MODE_NAME_MAX + 128];       /* packed "vgm" of this frame                   */
	int  scriptWinner;                     /* last wm_setwinner: 1 Axis, 2 Allies, 0 none  */
	int  mapVote;                          /* vg_Mode_MapVoteLatch: this mode's map vote   */
} s_vgm;

/*
 * v0.22.0 map clock (bg_vg_mode.h "Map clock"): the effective map
 * timelimit while a mode runs. Own struct (not in s_vgm) only for
 * readability; reset with it in vg_Mode_Init, so a new map, a
 * map_restart and the map_restart at the end of the warmup all start
 * with the map's own clock and no memory of the last map. Nothing of
 * this is ever written to a cvar or a file - there is nothing to
 * restore after a crash.
 */
static struct
{
	vg_mode_clock_t c;          /* the SDK-free state (owned, start, given back)            */
	int             sel;        /* selection the clock last saw, -2 = none seen yet         */
	int             limitMs;    /* effective limit, VG_MODE_CLOCK_USE_CVAR = the cvar       */
	int             logged;     /* limitMs of the last "mapclock" log line, -2 = none       */
	int             warned;     /* fallback warning given for this selection                */
	char            cs[16];     /* "vgt" value, "" = no override                            */
} s_vgclock;

/* The vote cvars. Registered here, not in gameCvarTable, to keep the
 * shared upstream table untouched (merge-friendly). */
static vmCvar_t vg_vote_allow_mode;   /* 1 = "callvote mode" allowed (fun mode only) */
static vmCvar_t vg_vote_modes;        /* modes a vote may pick: "" / "*" = all       */

/* ------------------------------------------------------------------ */
/* Registry                                                           */
/* ------------------------------------------------------------------ */

/** Mode i of the registry (never NULL for 0 <= i < VG_MODE_COUNT). */
static const vg_mode_def_t *vg_Mode_At(int i)
{
	/* Lua modes after the built-in ones (see VG_MODE_COUNT). */
	return i < VG_MODE_BUILTIN ? s_vg_modeTable[i]() : vg_LuaMode_Get(i - VG_MODE_BUILTIN);
}

const vg_mode_def_t *vg_Mode_Find(const char *name)
{
	char norm[VG_MODE_NAME_MAX];
	int  i;

	if (vg_Mode_NormName(name, norm, sizeof(norm)) != VG_MODE_NAME_OK)
	{
		return NULL;
	}
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (!Q_stricmp(vg_Mode_At(i)->name, norm))
		{
			return vg_Mode_At(i);
		}
	}
	return NULL;
}

/** Registry index of a mode, -1 when it is not registered. */
static int vg_Mode_Index(const vg_mode_def_t *m)
{
	int i;

	for (i = 0; m && i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i) == m)
		{
			return i;
		}
	}
	return -1;
}

const char *vg_Mode_DisplayName(const vg_mode_def_t *m)
{
	return (m && m->displayName) ? m->displayName : (m ? m->name : "");
}

/** "hns gungame ..." for usage lines and the vote help. */
static const char *vg_Mode_NameList(void)
{
	static char buf[256];
	int         i;

	buf[0] = '\0';
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		Q_strcat(buf, sizeof(buf), vg_Mode_At(i)->name);
		Q_strcat(buf, sizeof(buf), " ");
	}
	Q_strcat(buf, sizeof(buf), "none");
	return buf;
}

/* ------------------------------------------------------------------ */
/* Cvars, init                                                        */
/* ------------------------------------------------------------------ */

void vg_Mode_RegisterCvars(void)
{
	int i;

	/* vg_mode: archived like every fun setting (the operator's choice
	 * survives a restart). Registered through the fun registry so it
	 * shows in vg_status and follows the cup rule of vg_Fun_GetString. */
	vg_Fun_RegisterCvar(VG_MODE_CVAR, "", CVAR_ARCHIVE);
	/* Votes: allowed by default on fun servers (a cup server refuses
	 * the vote anyway); vg_vote_modes limits which modes may be voted. */
	trap_Cvar_Register(&vg_vote_allow_mode, "vg_vote_allow_mode", "1", CVAR_ARCHIVE);
	trap_Cvar_Register(&vg_vote_modes, "vg_vote_modes", "", CVAR_ARCHIVE);

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->registerCvars)
		{
			vg_Mode_At(i)->registerCvars();
		}
	}
}

/* How long a bot's knife request is left alone after it attacked with
 * the knife (vg_Mode_BotCmdWeapon). Omni-bot presses attack per swing,
 * not continuously: without this hold the request would flip between
 * the knife and the mode's weapon between two swings. The value of
 * Gun Game's fix (vanguard#173), moved here with it in v0.22.0. */
#define VG_MODE_BOT_KNIFEHOLD_MS 1500

/* Per client slot: level time until a knife request is honoured. Its
 * own array (not in s_vgm) because every mode's bot hook shares it;
 * cleared in vg_Mode_Init like s_vgm, since level.time starts again
 * with every map. */
static int s_vg_modeBotKnifeUntil[MAX_CLIENTS];

void vg_Mode_Init(void)
{
	int i;

	/* qagame stays loaded over map changes: nothing of the last map may
	 * survive (the owner's "clean reset" requirement). */
	Com_Memset(&s_vgm, 0, sizeof(s_vgm));
	Com_Memset(s_vg_modeBotKnifeUntil, 0, sizeof(s_vg_modeBotKnifeUntil));
	s_vgm.sel          = -1;
	s_vgm.announcedSel = -1;
	/* Map clock: the map's own timelimit until a mode takes it again. */
	Com_Memset(&s_vgclock, 0, sizeof(s_vgclock));
	vg_Mode_ClockReset(&s_vgclock.c);
	s_vgclock.sel     = -2;
	s_vgclock.limitMs = VG_MODE_CLOCK_USE_CVAR;
	s_vgclock.logged  = -2;
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->init)
		{
			vg_Mode_At(i)->init();
		}
	}
}

/* ------------------------------------------------------------------ */
/* Selection                                                          */
/* ------------------------------------------------------------------ */

/** Compute the selection from the cvars and map settings (bg_vg_mode.c rules). */
static int vg_Mode_Compute(char *why, int whySize)
{
	vg_mode_legacy_t    legacy[VG_MODE_BUILTIN];   /* only built-in modes have legacy switches */
	char                mapMode[64], srvMode[64], val[32], name[VG_MODE_NAME_MAX];
	const vg_mode_def_t *m;
	int                 i, n = 0, haveMap;

	Q_strncpyz(why, "none", whySize);
	/* Cup mode (vg_fun 0): never a mode. */
	if (!vg_Fun_IsActive())
	{
		return -1;
	}
	haveMap = vg_FunMap_Lookup(VG_MODE_CVAR, mapMode, sizeof(mapMode)) ? 1 : 0;
	trap_Cvar_VariableStringBuffer(VG_MODE_CVAR, srvMode, sizeof(srvMode));
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		m = vg_Mode_At(i);
		if (!m->legacyCvar || n >= VG_MODE_BUILTIN)
		{
			continue;
		}
		legacy[n].mode   = m->name;
		legacy[n].mapVal = vg_FunMap_Lookup(m->legacyCvar, val, sizeof(val)) ? (Q_atoi(val) ? 1 : 0) : -1;
		legacy[n].srvVal = trap_Cvar_VariableIntegerValue(m->legacyCvar) ? 1 : 0;
		n++;
	}
	if (!vg_Mode_Select(haveMap ? mapMode : NULL, srvMode, legacy, n, name, sizeof(name)))
	{
		return -1;
	}
	/* For the log only: which door it came through. */
	if (haveMap)
	{
		Q_strncpyz(why, "map", whySize);
	}
	else if (srvMode[0])
	{
		Q_strncpyz(why, "cvar", whySize);
	}
	else
	{
		Q_strncpyz(why, "legacy", whySize);
	}
	for (i = 0; i < n; i++)
	{
		if (legacy[i].mapVal == 1 && !Q_stricmp(legacy[i].mode, name) && !haveMap)
		{
			Q_strncpyz(why, "map-legacy", whySize);
		}
	}

	m = vg_Mode_Find(name);
	if (!m)
	{
		/* A typo in vg_mode (or a mode of a newer VanguardMod): warn once
		 * per word and play the normal game rather than guess. */
		if (Q_stricmp(s_vgm.badName, name))
		{
			Q_strncpyz(s_vgm.badName, name, sizeof(s_vgm.badName));
			G_LogPrintf("VG_Mode: unknown mode \"%s\" (known: %s), playing the normal game\n", name, vg_Mode_NameList());
		}
		return -1;
	}
	if ((m->flags & VG_MODE_F_NO_LMS) && g_gametype.integer == GT_WOLF_LMS)
	{
		/* Last Man Standing has rounds of its own that end when a team
		 * is dead; two round systems on one map cannot both decide. */
		if (Q_stricmp(s_vgm.badName, name))
		{
			Q_strncpyz(s_vgm.badName, name, sizeof(s_vgm.badName));
			G_LogPrintf("VG_Mode: mode \"%s\" does not run in Last Man Standing, playing the normal game\n", name);
		}
		return -1;
	}
	s_vgm.badName[0] = '\0';
	return vg_Mode_Index(m);
}

void vg_Mode_Refresh(void)
{
	static int lastAllow = -1, lastFun = -1;

	/* The vote cvars are read here (every VG_MODE_READ_MS): registered
	 * vmCvars only follow an rcon / config change after
	 * trap_Cvar_Update, which nothing called, so "vg_vote_allow_mode 0"
	 * at run time did not stop mode votes. When the allow switch or the
	 * cup switch changes, the voteFlags serverinfo is rebuilt so the
	 * vote menu greys / un-greys the GAME MODE rows (CV_SVF_MODE). */
	trap_Cvar_Update(&vg_vote_allow_mode);
	trap_Cvar_Update(&vg_vote_modes);
	if (vg_vote_allow_mode.integer != lastAllow || vg_fun.integer != lastFun)
	{
		lastAllow = vg_vote_allow_mode.integer;
		lastFun   = vg_fun.integer;
		G_voteFlags();
	}

	s_vgm.sel      = vg_Mode_Compute(s_vgm.why, sizeof(s_vgm.why));
	s_vgm.lastRead = level.time ? level.time : 1;
}

const vg_mode_def_t *vg_Mode_Selected(void)
{
	if (!s_vgm.lastRead || level.time - s_vgm.lastRead >= VG_MODE_READ_MS || level.time < s_vgm.lastRead)
	{
		vg_Mode_Refresh();
	}
	return s_vgm.sel >= 0 ? vg_Mode_At(s_vgm.sel) : NULL;
}

int vg_Mode_IsSelected(const char *name)
{
	const vg_mode_def_t *m = vg_Mode_Selected();

	return (m && name && !Q_stricmp(m->name, name)) ? 1 : 0;
}

void vg_Mode_LegacySwitch(const char *modeName, int on)
{
	char cur[64], norm[VG_MODE_NAME_MAX];
	int  r;

	trap_Cvar_VariableStringBuffer(VG_MODE_CVAR, cur, sizeof(cur));
	r = vg_Mode_NormName(cur, norm, sizeof(norm));
	if (on)
	{
		/* "on" must win over a vg_mode that names another mode or
		 * "none" (otherwise "!hns on" would do nothing): select it by
		 * name. With vg_mode "" the legacy cvar alone does it, and
		 * vg_mode stays empty as before the framework. */
		if (r != VG_MODE_NAME_UNSET && Q_stricmp(norm, modeName))
		{
			trap_Cvar_Set(VG_MODE_CVAR, modeName);
		}
	}
	else if (r == VG_MODE_NAME_OK && !Q_stricmp(norm, modeName))
	{
		/* "off" after "!mode hns": the mode was selected by vg_mode, so
		 * switching only the legacy cvar off would leave it running. */
		trap_Cvar_Set(VG_MODE_CVAR, "");
	}
	vg_Mode_Refresh();
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

/** The shared round info of the selected mode into s_vgm.cs ("" = none). */
static void vg_Mode_BuildCS(void)
{
	const vg_mode_def_t *m = s_vgm.sel >= 0 ? vg_Mode_At(s_vgm.sel) : NULL;
	vg_mode_cs_t        cs;

	s_vgm.cs[0] = '\0';
	if (!m)
	{
		return;
	}
	Com_Memset(&cs, 0, sizeof(cs));
	cs.mvp = -1;
	if (m->roundInfo)
	{
		m->roundInfo(&cs);
	}
	/* The framework owns name and the HUD flag; a mode cannot claim to
	 * be another one. */
	Q_strncpyz(cs.name, m->name, sizeof(cs.name));
	cs.flags = (m->flags & VG_MODE_F_OWNHUD) ? VG_MODE_CSF_OWNHUD : 0;
	/* The obituary is drawn by cgame, which compares the two players'
	 * teams itself: tell it that team mates are rivals now, or every
	 * free-for-all kill of a same-team player still reads "You killed
	 * teammate" in red although the server counted a normal kill. */
	if (vg_Mode_FreeForAll())
	{
		cs.flags |= VG_MODE_CSF_FFA;
	}
	vg_Mode_PackCS(s_vgm.cs, sizeof(s_vgm.cs), &cs);
}

/**
 * @brief Start of the intermission: the stats line for games.log and
 *        the map result announcement, once per map.
 *
 *   VG_Mode: mode=<name> rounds=<n> axiswins=<n> allieswins=<n> winner=<axis|allies|draw|player|none>[ <mode fields>]
 *
 * A NEW line instead of a field on VG_Match: the stats shipper
 * (server-tools stats-shipper) matches VG_Match with an anchored
 * pattern, so an extra field would make every older shipper drop the
 * winner. Readers that do not know VG_Mode skip it. Written only when a
 * mode is selected, so a normal map's log is unchanged.
 */
static void vg_Mode_LogStats(void)
{
	const vg_mode_def_t *m = s_vgm.sel >= 0 ? vg_Mode_At(s_vgm.sel) : NULL;
	vg_mode_cs_t        cs;
	char                extra[256];
	int                 w;

	if (!m)
	{
		return;
	}
	Com_Memset(&cs, 0, sizeof(cs));
	cs.mvp = -1;
	if (m->roundInfo)
	{
		m->roundInfo(&cs);
	}
	extra[0] = '\0';
	if (m->statsFields)
	{
		m->statsFields(extra, sizeof(extra));
	}
	w = cs.round > 0 ? vg_Mode_MapWinner(cs.axisWins, cs.alliesWins) : VG_MODE_WIN_NONE;
	/* A mode that scores players, not teams (Gun Game with
	 * vg_mode_gungame_teamwin 0): no team round wins at all, but a
	 * winning player in mvp. "draw" would be wrong there; the mode's own
	 * fields name the player (winnerclient=). */
	if (w == VG_MODE_WIN_DRAW && cs.axisWins == 0 && cs.alliesWins == 0 && cs.winner == VG_MODE_WIN_PLAYER
	    && cs.mvp >= 0 && cs.mvp < MAX_CLIENTS)
	{
		w = VG_MODE_WIN_PLAYER;
	}
	G_LogPrintf("VG_Mode: mode=%s rounds=%d axiswins=%d allieswins=%d winner=%s%s%s\n", m->name, cs.round,
	            cs.axisWins, cs.alliesWins, vg_Mode_WinWord(w), extra[0] ? " " : "", extra);
	if (m->flags & VG_MODE_F_OWNRESULT)
	{
		return;
	}
	/* The announcement for the players (the intermission banner in
	 * cgame shows the same from "vgm"). Only when rounds were played: a
	 * mode that waited for players all map long has no result. */
	if (w == VG_MODE_WIN_AXIS || w == VG_MODE_WIN_ALLIES)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3%s:^7 %s win the map, round wins %d : %d",
		                                                      vg_TrStr(vg_Mode_DisplayName(m)),
		                                                      w == VG_MODE_WIN_AXIS ? vg_TrStr(VG_N_("the Axis")) : vg_TrStr(VG_N_("the Allies")),
		                                                      cs.axisWins, cs.alliesWins)));
	}
	else if (w == VG_MODE_WIN_PLAYER)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3%s:^7 %s^7 wins the map",
		                                                      vg_TrStr(vg_Mode_DisplayName(m)),
		                                                      g_entities[cs.mvp].client ? g_entities[cs.mvp].client->pers.netname : "?")));
	}
	else if (w == VG_MODE_WIN_DRAW)
	{
		/* "tied", not "draw": on a tie the mode leaves the map's own
		 * winner in place (Hide 'n Seek, vg_HNS_SetMapWinner), so the
		 * stock debriefing may still name a team; we only report the
		 * round wins. */
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3%s:^7 round wins tied, %d : %d",
		                                                      vg_TrStr(vg_Mode_DisplayName(m)), cs.axisWins, cs.alliesWins)));
	}
}

/**
 * @brief Tell the people who can fix it that "maptime 0" cannot apply:
 *        the server console / log, and every connected player with the
 *        admin permission "mode" (the one !mode needs) or a referee.
 *        Once per selection (s_vgclock.warned), not every frame. At map
 *        start nobody is connected yet - the console and the log line
 *        are what the operator sees then; after a !mode / vote the
 *        admin who did it is in the game and gets the line too.
 */
static void vg_Mode_ClockWarn(const vg_mode_def_t *m)
{
	int i;

	G_LogPrintf("VG_Mode: maptime 0 needs a round limit, mode=%s has none - using the map's timelimit\n", m->name);
	G_Printf("^3WARNING:^7 game mode %s: maptime 0 (no map clock) needs a round limit, it has none - "
	         "the map's timelimit stays, or the map would never end\n", m->name);
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		if (!e->inuse || !e->client || e->client->pers.connected != CON_CONNECTED || (e->r.svFlags & SVF_BOT))
		{
			continue;
		}
		if (vg_Admin_SlotHasPerm(i, "mode") || e->client->sess.referee)
		{
			trap_SendServerCommand(i, va("print \"%s\n\"",
			                             vg_Tr("^3%s:^7 no map clock (maptime 0) needs a round limit - the map's timelimit stays",
			                                   vg_TrStr(vg_Mode_DisplayName(m)))));
		}
	}
}

/**
 * @brief The map clock (v0.22.0), once per frame after the selection:
 *        ask the selected mode for its map-time setting and round
 *        limit, run the SDK-free rule (vg_Mode_ClockStep) and publish
 *        the result for CheckExitRules (vg_Mode_MapTimelimit) and cgame
 *        ("vgt"). Frozen from the intermission on: the map is over, and
 *        a clock that jumped there would only confuse the scoreboard.
 */
static void vg_Mode_ClockFrame(void)
{
	const vg_mode_def_t *m = s_vgm.sel >= 0 ? vg_Mode_At(s_vgm.sel) : NULL;
	int                 maptime = VG_MODE_MAPTIME_KEEP, rounds = 0, kind, elapsed, mapMs;

	if (level.intermissiontime || level.intermissionQueued || g_gamestate.integer == GS_INTERMISSION)
	{
		return;
	}
	elapsed = level.timeCurrent - level.startTime;
	if (s_vgclock.sel != s_vgm.sel)
	{
		/* A new selection: its "N minutes" start now, and a new mode
		 * may warn again. */
		s_vgclock.sel    = s_vgm.sel;
		s_vgclock.warned = 0;
		vg_Mode_ClockSelect(&s_vgclock.c, elapsed);
	}
	/* Stopwatch and the stock Last Man Standing gametype use the
	 * timelimit as their round clock (Stopwatch even rewrites it for the
	 * second half): a mode never touches it there. */
	if (m && m->mapClock && g_gametype.integer != GT_WOLF_STOPWATCH && g_gametype.integer != GT_WOLF_LMS)
	{
		maptime = m->mapClock(&rounds);
	}
	kind = vg_Mode_MapClockKind(maptime, rounds);
	if (kind == VG_MODE_CLOCK_FALLBACK && !s_vgclock.warned && m)
	{
		s_vgclock.warned = 1;
		vg_Mode_ClockWarn(m);
	}
	else if (kind != VG_MODE_CLOCK_FALLBACK)
	{
		/* Fixed (a round limit set, or maptime changed): a later unsafe
		 * combination warns again. */
		s_vgclock.warned = 0;
	}
	/* The cvar is validated (0 .. INT_MAX / 60000) by CheckExitRules;
	 * clamp here as well so the product cannot overflow before that. */
	mapMs = (g_timelimit.value > 0.f && g_timelimit.value < 35000.f) ? (int)(g_timelimit.value * 60000.f) : 0;
	s_vgclock.limitMs = vg_Mode_ClockStep(&s_vgclock.c, kind, maptime, mapMs, elapsed);

	if (s_vgclock.limitMs == VG_MODE_CLOCK_USE_CVAR)
	{
		s_vgclock.cs[0] = '\0';
	}
	else
	{
		Com_sprintf(s_vgclock.cs, sizeof(s_vgclock.cs), "%d", s_vgclock.limitMs);
	}
	if (s_vgclock.logged != s_vgclock.limitMs)
	{
		/* One line per change, for operators and the rig tests:
		 * limit=map (the cvar), off (no clock) or <seconds>s since the
		 * level start. */
		s_vgclock.logged = s_vgclock.limitMs;
		if (s_vgclock.limitMs == VG_MODE_CLOCK_USE_CVAR)
		{
			G_LogPrintf("VG_Mode: mapclock mode=%s maptime=%d limit=map\n", m ? m->name : "none", maptime);
		}
		else if (s_vgclock.limitMs == 0)
		{
			G_LogPrintf("VG_Mode: mapclock mode=%s maptime=%d limit=off\n", m ? m->name : "none", maptime);
		}
		else
		{
			G_LogPrintf("VG_Mode: mapclock mode=%s maptime=%d limit=%ds\n", m ? m->name : "none", maptime,
			            s_vgclock.limitMs / 1000);
		}
	}
}

float vg_Mode_MapTimelimit(void)
{
	/* Before the first frame of a map (and in Stopwatch / LMS, where the
	 * clock frame never overrides) this is simply the cvar. */
	if (s_vgclock.limitMs == VG_MODE_CLOCK_USE_CVAR)
	{
		return g_timelimit.value;
	}
	return (float)s_vgclock.limitMs / 60000.f;
}

void vg_Mode_Frame(void)
{
	int i, prev;

	/* 1. Selection (re-read at most every VG_MODE_READ_MS). */
	(void)vg_Mode_Selected();
	prev = s_vgm.announcedSel;
	if (s_vgm.sel != prev)
	{
		/* One log line per change: what ran, what runs now, and through
		 * which door it came (cvar, map, map-legacy, legacy). */
		G_LogPrintf("VG_Mode: select mode=%s prev=%s source=%s\n",
		            s_vgm.sel >= 0 ? vg_Mode_At(s_vgm.sel)->name : "none",
		            prev >= 0 ? vg_Mode_At(prev)->name : "none", s_vgm.why);
		s_vgm.announcedSel = s_vgm.sel;
		/* CS_VG_MODE (bg_public.h) belongs to the selected mode only:
		 * empty it on every change, so a cgame never draws the last
		 * mode's state under the next mode (or the normal game). The
		 * new mode writes it again from its own frame (step 2 below,
		 * the same frame). The engine skips the send when the slot is
		 * empty already. */
		trap_SetConfigstring(CS_VG_MODE, "");
		if (prev >= 0 && vg_Mode_At(prev)->deselected)
		{
			vg_Mode_At(prev)->deselected();
		}
		if (s_vgm.sel >= 0 && vg_Mode_At(s_vgm.sel)->selected)
		{
			vg_Mode_At(s_vgm.sel)->selected();
		}
	}

	/* 2. Every mode's frame (idle modes return at once, see the file
	 *    comment: a deselected mode finishes its round here). */
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->frame)
		{
			vg_Mode_At(i)->frame();
		}
	}

	/* 3. Intermission: the stats line, once per map (a map_restart from
	 *    the intermission runs vg_Mode_Init, which clears the flag). */
	if (level.intermissiontime && !s_vgm.statsLogged)
	{
		s_vgm.statsLogged = 1;
		vg_Mode_LogStats();
	}

	/* 4. The map clock (v0.22.0): after the mode frames, so a round limit
	 *    or setting the mode just read counts in this frame already. */
	vg_Mode_ClockFrame();

	/* 5. The shared round info for cgame, after the frames so it shows
	 *    this frame's phase. Published by vg_Fun_UpdateConfigstring. */
	vg_Mode_BuildCS();
}

/* ------------------------------------------------------------------ */
/* Hooks                                                              */
/* ------------------------------------------------------------------ */

void vg_Mode_PreMove(gentity_t *ent, usercmd_t *ucmd)
{
	int i;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->preMove)
		{
			vg_Mode_At(i)->preMove(ent, ucmd);
		}
	}
}

int vg_Mode_SpawnRule(gentity_t *ent)
{
	int i, r;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->spawnRule)
		{
			r = vg_Mode_At(i)->spawnRule(ent);
			if (r != VG_MODE_SPAWN_STOCK)
			{
				return r;
			}
		}
	}
	return VG_MODE_SPAWN_STOCK;
}

void vg_Mode_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	int i;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->playerDie)
		{
			vg_Mode_At(i)->playerDie(self, attacker, meansOfDeath);
		}
	}
}

void vg_Mode_ClientDisconnect(int clientNum)
{
	int i;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->clientDisconnect)
		{
			vg_Mode_At(i)->clientDisconnect(clientNum);
		}
	}
}

int vg_Mode_DamageAllowed(gentity_t *targ, gentity_t *attacker)
{
	int i, r, force = 0;

	/* Any refusal wins (AND, as before). FORCE (Freeze Tag's
	 * _teamdamage 1) is remembered and returned only when nobody
	 * refused; an older hook's 1 is plain OK. */
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (!vg_Mode_At(i)->damageAllowed)
		{
			continue;
		}
		r = vg_Mode_At(i)->damageAllowed(targ, attacker);
		if (r == VG_MODE_DAMAGE_REFUSE)
		{
			return VG_MODE_DAMAGE_REFUSE;
		}
		if (r == VG_MODE_DAMAGE_FORCE)
		{
			force = 1;
		}
	}
	return force ? VG_MODE_DAMAGE_FORCE : VG_MODE_DAMAGE_OK;
}

int vg_Mode_HoldDown(gentity_t *ent, int why)
{
	int i;

	/* Any mode may hold (OR). Cheap on a normal server: every idle hook
	 * is one integer test, and the stock sites only ask for a downed
	 * player. */
	if (!ent || !ent->client)
	{
		return 0;
	}
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->holdDown && vg_Mode_At(i)->holdDown(ent, why))
		{
			return 1;
		}
	}
	return 0;
}

int vg_Mode_ReviveRule(gentity_t *medic, gentity_t *target)
{
	int i, r;

	/* The first opinion decides, like spawnRule: two modes never run at
	 * once, and an idle mode always answers STOCK. */
	if (!medic || !target || !medic->client || !target->client)
	{
		return VG_MODE_REVIVE_STOCK;
	}
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->reviveRule)
		{
			r = vg_Mode_At(i)->reviveRule(medic, target);
			if (r != VG_MODE_REVIVE_STOCK)
			{
				return r;
			}
		}
	}
	return VG_MODE_REVIVE_STOCK;
}

/*
 * The seven Blueprint hooks. Each loop costs one NULL test per mode on a
 * normal server (every older mode lists NULL for them) and one integer
 * test in an idle Blueprint, so the stock paths they sit in (pliers,
 * every missile explosion, every spawn, every cursor-hint frame) stay as
 * cheap as before.
 */

int vg_Mode_Pliers(gentity_t *ent)
{
	int i;

	/* First "used it" wins, like spawnRule: two modes never run at
	 * once, and an idle mode always answers 0. */
	if (!ent || !ent->client)
	{
		return 0;
	}
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->pliers && vg_Mode_At(i)->pliers(ent))
		{
			return 1;
		}
	}
	return 0;
}

void vg_Mode_Explosion(gentity_t *missile, gentity_t *attacker, const float *origin, int mod)
{
	int i;

	/* Every mode is told: an explosion is a fact, not a question. */
	if (!missile || !origin)
	{
		return;
	}
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->explosion)
		{
			vg_Mode_At(i)->explosion(missile, attacker, origin, mod);
		}
	}
}

int vg_Mode_SpawnPoint(gentity_t *ent, float *origin, float *angles)
{
	int i;

	if (!ent || !ent->client || !origin || !angles)
	{
		return 0;
	}
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->spawnPoint && vg_Mode_At(i)->spawnPoint(ent, origin, angles))
		{
			return 1;
		}
	}
	return 0;
}

void vg_Mode_CursorHint(gentity_t *ent, int *hint, int *val)
{
	int i;

	/* Every mode is told; the caller only asks while no stock hint is
	 * set, so a mode never hides a mine, dynamite or a revive hint. */
	if (!ent || !ent->client || !hint || !val)
	{
		return;
	}
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->cursorHint)
		{
			vg_Mode_At(i)->cursorHint(ent, hint, val);
		}
	}
}

int vg_Mode_BotQuery(int what, gentity_t *bot, gentity_t *target, int *answer)
{
	int i;

	if (!answer)
	{
		return 0;
	}
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->botQuery && vg_Mode_At(i)->botQuery(what, bot, target, answer))
		{
			return 1;
		}
	}
	return 0;
}

int vg_Mode_IntermissionPoint(float *origin, float *angles)
{
	int i;

	if (!origin || !angles)
	{
		return 0;
	}
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->intermissionPoint && vg_Mode_At(i)->intermissionPoint(origin, angles))
		{
			return 1;
		}
	}
	return 0;
}

int vg_Mode_CheckSwitch(const vg_mode_def_t *m, char *why, int size)
{
	if (why && size > 0)
	{
		why[0] = '\0';
	}
	/* The normal game, or a mode without an opinion: always allowed. */
	if (!m || !m->voteCheck || !why || size <= 0)
	{
		return 1;
	}
	return m->voteCheck(why, size) ? 1 : 0;
}

int vg_Mode_DamageScale(gentity_t *targ, gentity_t *attacker, int mod, int take)
{
	int i;

	/* Chained, not "first answer": an idle mode returns take unchanged,
	 * so only the running mode changes anything, and a future mode that
	 * only scales some hits composes with another one for free. */
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->damageScale)
		{
			take = vg_Mode_At(i)->damageScale(targ, attacker, mod, take);
		}
	}
	return take;
}

int vg_Mode_MaxHealth(gclient_t *client, int stockMax)
{
	int i, m = stockMax;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->maxHealth)
		{
			m = vg_Mode_At(i)->maxHealth(client, m);
		}
	}
	return m;
}

int vg_Mode_DamageFinal(gentity_t *targ, gentity_t *attacker, int mod, int take, int isHead)
{
	int i;

	/* Chained like vg_Mode_DamageScale: idle modes pass take through. */
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->damageFinal)
		{
			take = vg_Mode_At(i)->damageFinal(targ, attacker, mod, take, isHead);
		}
	}
	return take;
}

int vg_Mode_BotCmdWeapon(gentity_t *ent, int wanted, int attack)
{
	int i, slot, fight;

	if (!ent || !ent->client)
	{
		return wanted;
	}
	slot = (int)(ent - g_entities);
	if (slot < 0 || slot >= MAX_CLIENTS)
	{
		return wanted;
	}
	/* A knife request WITH attack is a knife fight against a close
	 * enemy, not the idle fallback: honour knife requests for a moment. */
	if (attack && (wanted == WP_KNIFE || wanted == WP_KNIFE_KABAR))
	{
		s_vg_modeBotKnifeUntil[slot] = level.time + VG_MODE_BOT_KNIFEHOLD_MS;
	}
	fight = level.time < s_vg_modeBotKnifeUntil[slot] ? 1 : 0;
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->botWeapon)
		{
			wanted = vg_Mode_At(i)->botWeapon(ent, wanted, fight);
		}
	}
	return wanted;
}

void vg_Mode_PostMove(gentity_t *ent, const float *oldOrigin, int oldTime)
{
	int i;

	/* Called once per user command of every player: an idle mode's hook
	 * is one integer test (the framework rule), so this costs nothing on
	 * a normal map. */
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->postMove)
		{
			vg_Mode_At(i)->postMove(ent, oldOrigin, oldTime);
		}
	}
}

int vg_Mode_SpawnWeapons(gclient_t *client)
{
	int i;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->spawnWeapons && vg_Mode_At(i)->spawnWeapons(client))
		{
			return 1;
		}
	}
	return 0;
}

int vg_Mode_CanPickupWeapon(gentity_t *ent)
{
	int i;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->canPickupWeapon && !vg_Mode_At(i)->canPickupWeapon(ent))
		{
			return 0;
		}
	}
	return 1;
}

int vg_Mode_TeamCommand(gentity_t *ent, int *team)
{
	int i, r, placed = 0;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (!vg_Mode_At(i)->teamCommand)
		{
			continue;
		}
		r = vg_Mode_At(i)->teamCommand(ent, team);
		if (r == VG_MODE_TEAM_REFUSE)
		{
			return VG_MODE_TEAM_REFUSE;
		}
		if (r == VG_MODE_TEAM_PLACED)
		{
			placed = 1;
		}
	}
	return placed ? VG_MODE_TEAM_PLACED : VG_MODE_TEAM_OK;
}

int vg_Mode_SnapshotVisible(int entityNum, int clientNum)
{
	int i;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->snapshotVisible && !vg_Mode_At(i)->snapshotVisible(entityNum, clientNum))
		{
			return 0;
		}
	}
	return 1;
}

int vg_Mode_FreeForAll(void)
{
	const vg_mode_def_t *m = s_vgm.sel >= 0 ? vg_Mode_At(s_vgm.sel) : NULL;

	/* Only the selected mode is asked (unlike the other hooks, which go
	 * to every registered mode): a winding-down mode must not keep
	 * turning team mates into rivals in the normal game that follows. */
	if (!m)
	{
		return 0;
	}
	/* Hook asked only without the flag (it may read cvars). */
	if (m->flags & VG_MODE_F_FFA)
	{
		return vg_Mode_FfaDecide(1, -1);
	}
	return vg_Mode_FfaDecide(0, m->freeForAll ? (m->freeForAll() != 0) : -1);
}

int vg_Mode_SameTeamCombat(gentity_t *a, gentity_t *b)
{
	/* OnSameTeam first: it is the cheap common "no" for enemies and the
	 * world, so the mode is only asked for a real same-team pair. */
	if (!OnSameTeam(a, b))
	{
		return 0;
	}
	return vg_Mode_TeamKill(1, vg_Mode_FreeForAll(), 0);
}

int vg_Mode_FfaTeammate(gentity_t *a, gentity_t *b)
{
	/* OnSameTeam is the cheap "no" for enemies, the world and
	 * non-clients; a == b (own rocket) keeps its event: a bot's reaction
	 * to its own splash is not a team-mate reaction. */
	if (a == b || !OnSameTeam(a, b))
	{
		return 0;
	}
	return vg_Mode_FreeForAll() ? 1 : 0;
}

int vg_Mode_BlocksObjectiveEnd(void)
{
	int i;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->blocksObjectiveEnd && vg_Mode_At(i)->blocksObjectiveEnd())
		{
			return 1;
		}
	}
	return 0;
}

void vg_Mode_Timelimit(void)
{
	int i;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->timelimit)
		{
			vg_Mode_At(i)->timelimit();
		}
	}
	/* The timelimit hook may have closed a round: republish at once so
	 * the intermission banner shows the final round wins. */
	vg_Mode_BuildCS();
}

void vg_Mode_ScriptWinner(int num)
{
	s_vgm.scriptWinner = (num == 0 || num == 1) ? num + 1 : 0;
}

void vg_Mode_ObjectiveDone(void)
{
	const vg_mode_def_t *m = vg_Mode_Selected();

	if (m && m->objective && s_vgm.scriptWinner)
	{
		m->objective(s_vgm.scriptWinner);
	}
}

int vg_Mode_SelfkillOk(gentity_t *ent)
{
	int i;

	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->selfkillOk && !vg_Mode_At(i)->selfkillOk(ent))
		{
			return 0;
		}
	}
	return 1;
}

int vg_Mode_MapVoteOn(void)
{
	return g_gametype.integer == GT_WOLF_MAPVOTE || s_vgm.mapVote;
}

void vg_Mode_MapVoteLatch(void)
{
	const vg_mode_def_t *m = vg_Mode_Selected();

	/* Only the plain objective gametype: a campaign and Stopwatch decide
	 * themselves what comes next. */
	s_vgm.mapVote = g_gametype.integer == GT_WOLF && m && m->mapVote && m->mapVote();
	if (s_vgm.mapVote)
	{
		/* what G_InitGame does in the gametype map voting */
		level.mapVotePlayersCount = CG_ParseMapVotePlayersCountConfig();
	}
}

void vg_Mode_AppendConfigstring(char *info, int size)
{
	int i;

	/* "vgmp": cgame shows the map vote page (CG_VG_MapVote). */
	if (s_vgm.mapVote)
	{
		Info_SetValueForKey(info, VG_MODE_MAPVOTE_CS_KEY, "1");
	}

	/* "vgm": the shared round info, only while a mode is selected, so a
	 * normal fun server sends nothing extra (MAX_INFO_STRING is tight). */
	if (s_vgm.cs[0])
	{
		Info_SetValueForKey(info, VG_MODE_CS_KEY, s_vgm.cs);
	}
	/* v0.22.0 "vgt": the effective map limit, only while a mode
	 * overrides the map's timelimit (also after the mode ended: the map
	 * clock then counts from the moment it was given back). Absent =
	 * cgame uses the serverinfo timelimit as always. */
	if (s_vgclock.cs[0])
	{
		Info_SetValueForKey(info, VG_MODE_CLOCK_CS_KEY, s_vgclock.cs);
	}
	/* Then each mode's private keys (Hide 'n Seek: "vgh"). */
	for (i = 0; i < VG_MODE_COUNT; i++)
	{
		if (vg_Mode_At(i)->appendConfigstring)
		{
			vg_Mode_At(i)->appendConfigstring(info, size);
		}
	}
}

void vg_Mode_AddInfo(char *buf, int size)
{
	const vg_mode_def_t *m = vg_Mode_Selected();

	if (m && m->addInfo)
	{
		m->addInfo(buf, size);
	}
}

/* ------------------------------------------------------------------ */
/* callvote mode                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief A vote reply: the translatable segment to a player (cgame
 *        renders it in his language), plain English to the server
 *        console (a referee command from rcon has no client to decode
 *        the segment bytes).
 */
static void vg_Mode_RefPrint(gentity_t *ent, const char *text)
{
	if (ent)
	{
		G_refPrintf(ent, "%s", text);
	}
	else
	{
		G_refPrintf(NULL, "%s", vg_TrEnglish(text));
	}
}

/**
 * @brief Switch to the voted / commanded mode: vg_mode = name (or ""
 *        and every legacy switch off for "none"), then re-read.
 * @return 1 when the effective selection is what was asked for, 0 when a
 *         map setting keeps another one (the caller says so)
 */
static int vg_Mode_Apply(const char *norm)
{
	const vg_mode_def_t *want = norm[0] ? vg_Mode_Find(norm) : NULL;
	int                 i;

	if (want)
	{
		trap_Cvar_Set(VG_MODE_CVAR, want->name);
	}
	else
	{
		/* "none": the empty vg_mode plus every legacy switch off, so no
		 * old vg_fun_hns 1 in the config brings a mode back. */
		trap_Cvar_Set(VG_MODE_CVAR, "");
		for (i = 0; i < VG_MODE_COUNT; i++)
		{
			if (vg_Mode_At(i)->legacyCvar)
			{
				trap_Cvar_Set(vg_Mode_At(i)->legacyCvar, "0");
			}
		}
	}
	vg_Mode_Refresh();
	return vg_Mode_Selected() == want;
}

int vg_Mode_Vote(gentity_t *ent, unsigned int dwVoteIndex, char *arg, char *arg2, int fRefereeCmd)
{
	char                norm[VG_MODE_NAME_MAX];
	const vg_mode_def_t *m;
	int                 r;

	(void)dwVoteIndex;
	(void)fRefereeCmd;

	if (arg)
	{
		/* Vote request: every check before the vote starts, so a vote
		 * that could not change anything never bothers the players. */
		if (!vg_fun.integer)
		{
			vg_Mode_RefPrint(ent, vg_Tr("Game modes are off on this server (cup mode, vg_fun 0)."));
			return G_INVALID;
		}
		if (!vg_vote_allow_mode.integer && ent && !ent->client->sess.referee)
		{
			vg_Mode_RefPrint(ent, vg_Tr("Sorry, voting for a game mode is disabled on this server."));
			return G_INVALID;
		}
		if (!arg2 || !arg2[0] || !Q_stricmp(arg2, "?"))
		{
			m = vg_Mode_Selected();
			vg_Mode_RefPrint(ent, vg_Tr("Usage: callvote mode <%s>", vg_Mode_NameList()));
			vg_Mode_RefPrint(ent, vg_Tr("Current game mode: %s", m ? vg_TrStr(vg_Mode_DisplayName(m)) : vg_TrStr(VG_N_("normal game"))));
			return G_INVALID;
		}
		r = vg_Mode_NormName(arg2, norm, sizeof(norm));
		m = (r == VG_MODE_NAME_OK) ? vg_Mode_Find(norm) : NULL;
		if (r == VG_MODE_NAME_BAD || r == VG_MODE_NAME_UNSET || (r == VG_MODE_NAME_OK && !m))
		{
			vg_Mode_RefPrint(ent, vg_Tr("Unknown game mode \"%s\" (use: %s)", r == VG_MODE_NAME_OK ? norm : "?", vg_Mode_NameList()));
			return G_INVALID;
		}
		if (m && !vg_Mode_ListAllows(vg_vote_modes.string, m->name) && ent && !ent->client->sess.referee)
		{
			vg_Mode_RefPrint(ent, vg_Tr("This server does not allow voting for %s.", vg_TrStr(vg_Mode_DisplayName(m))));
			return G_INVALID;
		}
		if (m && (m->flags & VG_MODE_F_NO_LMS) && g_gametype.integer == GT_WOLF_LMS)
		{
			vg_Mode_RefPrint(ent, vg_Tr("%s does not run in Last Man Standing.", vg_TrStr(vg_Mode_DisplayName(m))));
			return G_INVALID;
		}
		if (vg_Mode_Selected() == m)
		{
			vg_Mode_RefPrint(ent, vg_Tr("That game mode is already running."));
			return G_INVALID;
		}
		/* The target mode's own check (voteCheck, added with Blueprint:
		 * "this map has no build sites"). Asked before the vote starts,
		 * like every check above: a vote for a mode that cannot run on
		 * this map would only waste everybody's time. The reason is a
		 * vg_Tr text; vg_Mode_RefPrint renders it per player. */
		{
			char why[MAX_STRING_CHARS];

			if (!vg_Mode_CheckSwitch(m, why, sizeof(why)))
			{
				vg_Mode_RefPrint(ent, why);
				return G_INVALID;
			}
		}
		/* vote_value = the canonical word the pass action applies; arg2
		 * is what the vote screen shows next to "Game mode". */
		Com_sprintf(level.voteInfo.vote_value, VOTE_MAXSTRING, "%s", m ? m->name : "none");
		Com_sprintf(arg2, VOTE_MAXSTRING, "%s", m ? m->name : "none");
		return G_OK;
	}

	/* The vote passed. */
	r = vg_Mode_NormName(level.voteInfo.vote_value, norm, sizeof(norm));
	if (r != VG_MODE_NAME_OK && r != VG_MODE_NAME_NONE)
	{
		return G_INVALID;
	}
	if (!vg_Mode_Apply(norm))
	{
		/* A map setting (worldspawn / .vgfun) keeps its mode: the cvar is
		 * set and applies from the next map on. */
		AP(va("cpm \"%s\n\"", vg_Tr("^3Game mode:^7 this map's settings keep the current mode; the vote applies from the next map")));
	}
	else
	{
		m = vg_Mode_Selected();
		AP(va("cpm \"%s\n\"", vg_Tr("^3Game mode:^7 %s", m ? vg_TrStr(vg_Mode_DisplayName(m)) : vg_TrStr(VG_N_("normal game")))));
	}
	G_LogPrintf("VG_Mode: vote passed mode=%s\n", norm[0] ? norm : "none");
	return G_OK;
}

/* ------------------------------------------------------------------ */
/* !mode (admin), see g_vg_fun_warcmds.c for the command itself        */
/* ------------------------------------------------------------------ */

/**
 * @brief For !mode: switch to name ("" = none). Returns 1 on success, 0
 *        when a map setting keeps another mode. The caller did every
 *        permission / cup / name check.
 */
int vg_Mode_AdminApply(const char *norm)
{
	return vg_Mode_Apply(norm);
}

/** @brief For !mode: the registry, so the command can list it. */
int vg_Mode_Count(void)
{
	return VG_MODE_COUNT;
}

const vg_mode_def_t *vg_Mode_Get(int i)
{
	return (i >= 0 && i < VG_MODE_COUNT) ? vg_Mode_At(i) : NULL;
}

const char *vg_Mode_Source(void)
{
	(void)vg_Mode_Selected();
	return s_vgm.why;
}

/* ------------------------------------------------------------------ */
/* Registry changes (Lua modes, v0.21.0)                              */
/* ------------------------------------------------------------------ */

/* The modes behind the two remembered indices, saved by
 * vg_Mode_RegistryWillChange. Pointers stay valid across the change:
 * every Lua mode lives in a fixed slot of g_vg_lua.c. */
static const vg_mode_def_t *s_vgm_pendSel;
static const vg_mode_def_t *s_vgm_pendAnn;

void vg_Mode_RegistryWillChange(void)
{
	/* The framework remembers the selection as an index (sel,
	 * announcedSel); a Lua mode registered or dropped in between would
	 * shift the Lua part of the registry. Out-of-range indices (state of
	 * an earlier map) count as "none". */
	s_vgm_pendSel = (s_vgm.sel >= 0 && s_vgm.sel < VG_MODE_COUNT) ? vg_Mode_At(s_vgm.sel) : NULL;
	s_vgm_pendAnn = (s_vgm.announcedSel >= 0 && s_vgm.announcedSel < VG_MODE_COUNT) ? vg_Mode_At(s_vgm.announcedSel) : NULL;
}

void vg_Mode_RegistryDidChange(void)
{
	/* A mode that is gone becomes -1; the next read then finds vg_mode
	 * naming an unknown mode, logs it once and plays the normal game.
	 * The Lua side has already stopped the mode it dropped. */
	s_vgm.sel          = vg_Mode_Index(s_vgm_pendSel);
	s_vgm.announcedSel = vg_Mode_Index(s_vgm_pendAnn);
	s_vgm.lastRead     = 0;   /* re-read the selection on the next query */
	s_vgm_pendSel      = NULL;
	s_vgm_pendAnn      = NULL;
}
