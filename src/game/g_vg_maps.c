/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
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
 * g_vg_maps.c - which maps are played: switched on or off, by date, with
 * numbers and ratings (vg_maps, !maps, the MAPS page of the admin menu).
 *
 *   vg_maps           0 = off, nothing here runs and the server behaves as
 *                     without this file. 1 = numbers and maplist.txt, and
 *                     only active maps in the map vote and in /callvote map
 *   vg_maps_rotation  1 = the next map is the active one that has waited
 *                     longest, instead of the "nextmap" of the config
 *   vg_maps_rate      1 = players are asked in warmup whether they like
 *                     the map (vote keys or !rate)
 *
 * Files, in the mod folder: vg_maps.txt (switches and numbers),
 * vg_mapratings.txt (who rated what, by hashed GUID, so that everybody
 * counts once) and maplist.txt, the list for people. The tables and
 * decisions are in g_vg_maps_core.c (tests/maps).
 */

#include "g_vg_admin_local.h"
#include "g_vg_house.h"
#include "g_vg_house_core.h"
#include "g_vg_maps.h"
#include "g_vg_maps_core.h"
#include "g_vg_mode.h"

#define VG_MAPS_FILE    "vg_maps.txt"
#define VG_RATINGS_FILE "vg_mapratings.txt"
#define VG_MAPLIST_FILE "maplist.txt"
#define VG_MAPS_SAMPLE  10000   /* ms between two counts of the players     */
#define VG_MAPS_MINPLAY 30      /* samples (5 minutes) after which a map
                                 * counts although it was left early        */
#define VG_MAPS_CHUNK   800     /* characters of rows in one server command */

FILE *vg_Admin_OpenOwnFile(const char *name);   /* g_vg_admin_custom.c: not out of a pk3 */

static vg_maps_table_t s_maps;
static vg_ratings_t    s_ratings;

static struct
{
	qboolean loaded;
	int      cur;                    /* index of the running map, -1      */
	int      order[VG_MAPS_MAX];     /* installed maps by name            */
	int      num;
	int      today;                  /* 20261224, local time              */
	int      nextSecond, nextSample;
	int      samples, sum;           /* players of this map               */
	qboolean counted;
	qboolean ratingsDirty;
	int      sent[MAX_CLIENTS];      /* rating line he has, 0 = none      */
	int      nextReq[MAX_CLIENTS];
} s_mp;

static int vg_mp_on(const char *cvar)
{
	/* Read directly: !maps changes them and answers in the same frame. */
	return trap_Cvar_VariableIntegerValue(cvar) != 0;
}

static qboolean vg_mp_ready(void)
{
	return s_mp.loaded && vg_mp_on("vg_maps") ? qtrue : qfalse;
}

static int vg_mp_today(void)
{
	qtime_t t;

	trap_RealTime(&t);
	return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

/* ------------------------------------------------------------------ */
/* Files                                                               */
/* ------------------------------------------------------------------ */

/* Temp file and rename, as the admin database: a full disk or a crash
 * leaves the old file intact. line() gives one line, "" to leave it out. */
static qboolean vg_mp_write(const char *name, int count, void (*line)(int i, char *out, int size))
{
	fileHandle_t f;
	int          i;
	qboolean     ok = qtrue;
	char         buf[512], tmp[MAX_QPATH];

	Com_sprintf(tmp, sizeof(tmp), "%s.tmp", name);
	if (trap_FS_FOpenFile(tmp, &f, FS_WRITE) < 0 || !f)
	{
		G_Printf("^3vg_maps: could not write %s\n", name);
		return qfalse;
	}
	for (i = 0; i < count && ok; i++)
	{
		int len;

		line(i, buf, sizeof(buf));
		len = (int)strlen(buf);
		if (len)
		{
			ok = trap_FS_Write(buf, len, f) == len ? qtrue : qfalse;
		}
	}
	trap_FS_FCloseFile(f);
	if (!ok)
	{
		G_Printf("^3vg_maps: could not write %s (disk full?)\n", name);
		return qfalse;
	}
	trap_FS_Rename(tmp, name);
	return qtrue;
}

static void vg_mp_dataLine(int i, char *out, int size)
{
	char line[VG_MAPS_LINE];

	if (!i)
	{
		Q_strncpyz(out, "# vg_maps 1: name on pinned from until played last added start players good bad\n", size);
		return;
	}
	vg_Maps_FormatLine(&s_maps.m[i - 1], line);
	Q_strncpyz(out, line, size);
}

static void vg_mp_ratingLine(int i, char *out, int size)
{
	Com_sprintf(out, size, "%08x %s %d\n", s_ratings.r[i].id, s_maps.m[s_ratings.r[i].map].name, s_ratings.r[i].vote);
}

/* The list for people: English like every file of the server. */
static void vg_mp_listLine(int i, char *out, int size)
{
	const vg_map_t *m;
	char           last[16], added[16], from[16], until[16], when[40], good[8], today[16];

	if (!i)
	{
		vg_Maps_FormatDate(s_mp.today, today, sizeof(today));
		Com_sprintf(out, size, "Maps on this server: %d (%s)\n\n%-32s %-3s %7s %-11s %7s %5s %7s  %-24s %s\n", s_mp.num, today,
		            "Map", "On", "Played", "Last played", "Players", "Good", "Ratings", "When", "Added");
		return;
	}
	m = &s_maps.m[s_mp.order[i - 1]];
	vg_Maps_FormatDate(m->last, last, sizeof(last));
	vg_Maps_FormatDate(m->added, added, sizeof(added));
	vg_Maps_FormatDate(m->from, from, sizeof(from));
	vg_Maps_FormatDate(m->until, until, sizeof(until));
	Com_sprintf(when, sizeof(when), "%s%s%s", m->from ? from : "always", m->from ? " to " : "", until);
	Com_sprintf(good, sizeof(good), vg_Maps_Percent(m) < 0 ? "-" : "%d%%", vg_Maps_Percent(m));
	Com_sprintf(out, size, "%-32s %-3s %7d %-11s %7d %5s %7d  %-24s %s\n", m->name, m->on ? "yes" : "no", m->played,
	            last[0] ? last : "never", vg_Maps_Average(m), good, m->good + m->bad, when, added);
}

static qboolean vg_mp_save(void)
{
	qboolean ok = vg_mp_write(VG_MAPS_FILE, s_maps.num + 1, vg_mp_dataLine);

	if (s_mp.ratingsDirty && vg_mp_write(VG_RATINGS_FILE, s_ratings.num, vg_mp_ratingLine))
	{
		s_mp.ratingsDirty = qfalse;
	}
	return vg_mp_write(VG_MAPLIST_FILE, s_mp.num + 1, vg_mp_listLine) && ok ? qtrue : qfalse;
}

static int QDECL vg_mp_cmpOrder(const void *a, const void *b)
{
	return Q_stricmp(s_maps.m[*(const int *)a].name, s_maps.m[*(const int *)b].name);
}

static void vg_mp_load(void)
{
	static char buf[65536];
	char        line[256], *p = buf;
	FILE        *in;
	int         i, n;

	Com_Memset(&s_maps, 0, sizeof(s_maps));
	Com_Memset(&s_ratings, 0, sizeof(s_ratings));
	if ((in = vg_Admin_OpenOwnFile(VG_MAPS_FILE)))
	{
		while (fgets(line, sizeof(line), in))
		{
			if (line[0] != '#' && !vg_Maps_ParseLine(&s_maps, line) && line[0] > ' ')
			{
				G_Printf("^3vg_maps: %s: not usable: %.60s\n", VG_MAPS_FILE, line);
			}
		}
		fclose(in);
	}
	if ((in = vg_Admin_OpenOwnFile(VG_RATINGS_FILE)))
	{
		while (fgets(line, sizeof(line), in))
		{
			vg_Maps_ParseRating(&s_maps, &s_ratings, line);
		}
		fclose(in);
	}
	n = trap_FS_GetFileList("maps", ".bsp", buf, sizeof(buf));
	for (i = 0; i < n && p < buf + sizeof(buf) - 1; i++)
	{
		int len = (int)strlen(p);

		if (len > 4)
		{
			p[len - 4] = '\0';
			if (vg_Maps_Seen(&s_maps, p, s_mp.today) < 0)
			{
				G_Printf("^3vg_maps: this map name cannot be used: %s\n", p);
			}
		}
		p += len + 1;
	}
	for (i = 0, s_mp.num = 0; i < s_maps.num; i++)
	{
		if (s_maps.m[i].here)
		{
			s_mp.order[s_mp.num++] = i;
		}
	}
	qsort(s_mp.order, s_mp.num, sizeof(s_mp.order[0]), vg_mp_cmpOrder);
	s_mp.cur    = vg_Maps_Find(&s_maps, level.rawmapname);
	s_mp.loaded = qtrue;
}

/* ------------------------------------------------------------------ */
/* The next map                                                        */
/* ------------------------------------------------------------------ */

/* The normal game and the map vote. A campaign, stopwatch and last man
 * standing have an order of their own, and so has a map veto. */
static qboolean vg_mp_ownOrder(void)
{
	char series[8];

	trap_Cvar_VariableStringBuffer("vg_veto_series", series, sizeof(series));
	return vg_mp_ready() && vg_mp_on("vg_maps_rotation") && !series[0]
	       && (g_gametype.integer == GT_WOLF || g_gametype.integer == GT_WOLF_MAPVOTE) ? qtrue : qfalse;
}

/* Through the cvar "nextmap", so that /callvote nextmap, !nextmap, the
 * banners and the end of the map all follow without a change. What the
 * config had there is kept in vg_maps_oldnext and comes back when the
 * order is switched off. The two cvars live as long as the server, the
 * variables of this file only as long as the map. */
static void vg_mp_nextMap(void)
{
	char have[MAX_CVAR_VALUE_STRING], mine[MAX_CVAR_VALUE_STRING], old[MAX_CVAR_VALUE_STRING], want[MAX_CVAR_VALUE_STRING];
	int  next = vg_mp_ownOrder() ? vg_Maps_Next(&s_maps, s_mp.cur, s_mp.today) : -1;

	trap_Cvar_VariableStringBuffer("nextmap", have, sizeof(have));
	trap_Cvar_VariableStringBuffer("vg_maps_next", mine, sizeof(mine));
	if (next < 0)
	{
		if (mine[0])
		{
			trap_Cvar_VariableStringBuffer("vg_maps_oldnext", old, sizeof(old));
			if (old[0] && !strcmp(have, mine))
			{
				trap_Cvar_Set("nextmap", old);
			}
			trap_Cvar_Set("vg_maps_next", "");
		}
		return;
	}
	Com_sprintf(want, sizeof(want), "map %s", s_maps.m[next].name);
	if (!strcmp(have, want) && !strcmp(mine, want))
	{
		return;
	}
	/* "map_restart 0" is what the engine leaves after every load. */
	if (have[0] && strcmp(have, mine) && strcmp(have, "map_restart 0"))
	{
		trap_Cvar_Set("vg_maps_oldnext", have);
	}
	trap_Cvar_Set("vg_maps_next", want);
	trap_Cvar_Set("nextmap", want);
}

qboolean vg_Maps_Blocked(const char *name)
{
	int i;

	if (!vg_mp_ready() || (i = vg_Maps_Find(&s_maps, name)) < 0)
	{
		return qfalse;
	}
	return vg_Maps_Active(&s_maps.m[i], s_mp.today) ? qfalse : qtrue;
}

qboolean vg_Maps_VoteAlways(const char *name)
{
	int i;

	if (vg_HS_InList(vg_House_Text(VG_HS_MAPVOTE_INCLUDE), name))
	{
		return qtrue;
	}
	return vg_mp_ready() && (i = vg_Maps_Find(&s_maps, name)) >= 0 && s_maps.m[i].pin
	       && vg_Maps_Active(&s_maps.m[i], s_mp.today) ? qtrue : qfalse;
}

int vg_Maps_VoteFiles(char *buf, int size)
{
	int out[64], i, n, at = 0;

	if (!vg_mp_ready())
	{
		return 0;
	}
	n = vg_Maps_VoteList(&s_maps, s_mp.cur, s_mp.today, MAX(g_minMapAge.integer, 0), rand, out, ARRAY_LEN(out));
	for (i = 0; i < n; i++)
	{
		int len = (int)strlen(s_maps.m[out[i]].name) + 5;

		if (at + len > size)
		{
			break;
		}
		Com_sprintf(buf + at, len, "%s.bsp", s_maps.m[out[i]].name);
		at += len;
	}
	return i;
}

/* ------------------------------------------------------------------ */
/* Numbers                                                             */
/* ------------------------------------------------------------------ */

static void vg_mp_sample(void)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		if (level.clients[i].pers.connected == CON_CONNECTED && !(g_entities[i].r.svFlags & SVF_BOT)
		    && (level.clients[i].sess.sessionTeam == TEAM_AXIS || level.clients[i].sess.sessionTeam == TEAM_ALLIES))
		{
			s_mp.sum++;
		}
	}
	s_mp.samples++;
}

/* A round on an empty server or with bots alone says nothing about the map. */
static void vg_mp_count(void)
{
	vg_map_t *m;

	if (s_mp.counted || s_mp.cur < 0 || !s_mp.sum)
	{
		return;
	}
	s_mp.counted = qtrue;
	m            = &s_maps.m[s_mp.cur];
	m->played++;
	m->last     = s_mp.today;
	m->players += (int)(10.0f * s_mp.sum / s_mp.samples + 0.5f);
}

void vg_Maps_MapEnd(void)
{
	if (vg_mp_ready() && g_gamestate.integer == GS_PLAYING)
	{
		s_mp.today = vg_mp_today();
		vg_mp_count();
		vg_mp_save();
	}
}

void vg_Maps_Shutdown(void)
{
	if (!vg_mp_ready())
	{
		return;
	}
	/* Left by a vote or an admin after a while: it was played as well. */
	if (!s_mp.counted && s_mp.samples >= VG_MAPS_MINPLAY)
	{
		vg_mp_count();
		if (s_mp.counted)
		{
			vg_mp_save();
			return;
		}
	}
	/* The end of the warmup restarts the game: keep the ratings. */
	if (s_mp.ratingsDirty)
	{
		vg_mp_save();
	}
}

/* ------------------------------------------------------------------ */
/* Ratings                                                             */
/* ------------------------------------------------------------------ */

/* 0 = no GUID (a bot): he cannot be counted once, so not at all. */
static unsigned int vg_mp_playerId(int slot)
{
	unsigned int id = 0;

	return sscanf(vg_Admin_SlotId(slot), "%8x", &id) == 1 ? id : 0;
}

static qboolean vg_mp_warmup(void)
{
	return g_gamestate.integer == GS_WARMUP || g_gamestate.integer == GS_WARMUP_COUNTDOWN
	       || g_gamestate.integer == GS_WAITING_FOR_PLAYERS ? qtrue : qfalse;
}

static qboolean vg_mp_rating(void)
{
	return vg_mp_ready() && vg_mp_on("vg_maps_rate") && s_mp.cur >= 0 ? qtrue : qfalse;
}

/* "vgrate <good> <bad> <own>" (cg_vg_extras.c) to everybody whose line is
 * not up to date: a new player, a new rating. */
static void vg_mp_sendRatings(void)
{
	const vg_map_t *m = &s_maps.m[s_mp.cur];
	int            i;

	for (i = 0; i < level.maxclients; i++)
	{
		unsigned int id;
		int          own, line;

		if (level.clients[i].pers.connected != CON_CONNECTED)
		{
			s_mp.sent[i] = 0;
			continue;
		}
		if ((g_entities[i].r.svFlags & SVF_BOT) || !(id = vg_mp_playerId(i)))
		{
			continue;
		}
		own  = vg_Maps_RatingOf(&s_ratings, id, s_mp.cur);
		line = 1 + own + 1 + 3 * (m->good + 20000 * (m->bad % 20000));
		if (line != s_mp.sent[i])
		{
			s_mp.sent[i] = line;
			trap_SendServerCommand(i, va("vgrate %d %d %d", m->good, m->bad, own));
		}
	}
}

void vg_Maps_Resync(int slot)
{
	s_mp.sent[slot] = 0;
}

static int vg_mp_rate(int slot, int vote)
{
	unsigned int id = vg_mp_playerId(slot);

	if (!id)
	{
		return -1;
	}
	if (vg_Maps_Rate(&s_maps, &s_ratings, id, s_mp.cur, vote))
	{
		s_mp.ratingsDirty = qtrue;
	}
	return 0;
}

qboolean vg_Maps_VoteKey(gentity_t *ent, qboolean yes)
{
	int slot = (int)(ent - g_entities);

	if (!vg_mp_rating() || !vg_mp_warmup() || vg_mp_rate(slot, yes ? 1 : -1) < 0)
	{
		return qfalse;
	}
	/* His own line at once, the others within a second. */
	vg_mp_sendRatings();
	return qtrue;
}

void vg_admin_cmdRate(vg_admin_ctx_t *ctx)
{
	const char     *what = ctx->args.argc > 1 ? ctx->args.argv[1] : "";
	const vg_map_t *m;

	if (!vg_mp_rating())
	{
		vg_Admin_Reply(ctx, "^3!rate:^7 maps are not rated on this server (vg_maps, vg_maps_rate)");
		return;
	}
	m = &s_maps.m[s_mp.cur];
	if (!Q_stricmp(what, "good") || !Q_stricmp(what, "bad"))
	{
		if (vg_Admin_IsConsole(ctx) || vg_mp_rate(ctx->clientNum, !Q_stricmp(what, "good") ? 1 : -1) < 0)
		{
			vg_Admin_Reply(ctx, "^3!rate:^7 only a player with an ET key can rate");
			return;
		}
	}
	else if (what[0])
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !rate <good|bad>");
		return;
	}
	if (vg_Maps_Percent(m) < 0)
	{
		vg_Admin_Reply(ctx, "^3!rate:^7 nobody has rated %s yet: !rate good or !rate bad", m->name);
	}
	else
	{
		vg_Admin_Reply(ctx, "^3!rate:^7 %s: ^2%d percent^7 like it (%d ratings)", m->name, vg_Maps_Percent(m), m->good + m->bad);
	}
}

/* ------------------------------------------------------------------ */
/* Admin menu                                                          */
/* ------------------------------------------------------------------ */

int vg_Maps_GuiSend(int slot, int row)
{
	char out[VG_MAPS_CHUNK + VG_MAPS_ROW], text[VG_MAPS_ROW], next[64];
	int  first = row;

	if (row < 0)
	{
		vg_Banner_NextMapNow(next, sizeof(next));
		trap_SendServerCommand(slot, va("vgadm_maph %d %d %d %d %d %s", vg_mp_on("vg_maps"), vg_mp_on("vg_maps_rotation"),
		                                vg_mp_on("vg_maps_rate"), s_mp.loaded ? s_mp.num : 0, s_mp.today,
		                                vg_Maps_ValidName(next) ? next : "-"));
		return s_mp.loaded && s_mp.num ? 0 : -1;
	}
	out[0] = '\0';
	while (row < s_mp.num && strlen(out) < VG_MAPS_CHUNK - VG_MAPS_ROW)
	{
		vg_Maps_FormatRow(&s_maps.m[s_mp.order[row++]], text, sizeof(text));
		Q_strcat(out, sizeof(out), " ");
		Q_strcat(out, sizeof(out), text);
	}
	trap_SendServerCommand(slot, va("vgadm_mapr %d%s", first, out));
	return row < s_mp.num ? row : -1;
}

void vg_Maps_ClientRequest(gentity_t *ent)
{
	int slot = (int)(ent - g_entities);

	if (!vg_AdminDB_LevelHasPerm(vg_Admin_DB(), vg_Admin_SlotLevel(slot), VG_PERM_MAP))
	{
		return;     /* silently: the page says so itself */
	}
	/* level.time starts again on every map. */
	if (level.time < s_mp.nextReq[slot] && s_mp.nextReq[slot] - level.time <= 1000)
	{
		return;
	}
	s_mp.nextReq[slot] = level.time + 1000;
	vg_AdminGui_QueueMaps(slot);
}

/* ------------------------------------------------------------------ */
/* !maps                                                               */
/* ------------------------------------------------------------------ */

/* Switch the maps of a list ("oasis,radar" or with blanks) one way:
 * 'e'nable, 'd'isable, 'p'in, 'u'npin. */
static void vg_mp_change(vg_admin_ctx_t *ctx, char what, const char *list, int *changed)
{
	char name[VG_MAPS_NAME + 1];

	while (*list)
	{
		int n = 0, i;

		while (*list == ' ' || *list == ',')
		{
			list++;
		}
		while (*list && *list != ' ' && *list != ',')
		{
			if (n < (int)sizeof(name) - 1)
			{
				name[n++] = *list;
			}
			list++;
		}
		name[n] = '\0';
		if (!n)
		{
			continue;
		}
		i = vg_Maps_Find(&s_maps, name);
		if (i < 0 || !s_maps.m[i].here)
		{
			char clean[64];

			vg_Admin_Sanitize(name, clean, sizeof(clean));
			vg_Admin_Reply(ctx, "^3!maps:^7 there is no map %s here", clean);
			continue;
		}
		if (what == 'e' || what == 'd')
		{
			*changed       += s_maps.m[i].on != (what == 'e');
			s_maps.m[i].on  = what == 'e';
		}
		else
		{
			*changed        += s_maps.m[i].pin != (what == 'p');
			s_maps.m[i].pin  = what == 'p';
		}
	}
}

static void vg_mp_changed(vg_admin_ctx_t *ctx, int changed)
{
	int i, active = 0;

	for (i = 0; i < s_maps.num; i++)
	{
		active += vg_Maps_Active(&s_maps.m[i], s_mp.today);
	}
	if (changed && !vg_mp_save())
	{
		vg_Admin_Reply(ctx, "^3!maps:^7 changed, but the file could not be written (see the server console)");
	}
	vg_Admin_Reply(ctx, "^3!maps:^7 %d changes saved, %d of %d maps are played now", changed, active, s_mp.num);
	if (active < 2)
	{
		vg_Admin_Reply(ctx, "^3!maps:^7 fewer than two maps are left: the server goes on with the order of its config");
	}
	vg_mp_nextMap();
}

static void vg_mp_dateCmd(vg_admin_ctx_t *ctx)
{
	const char *a = ctx->args.argc > 3 ? ctx->args.argv[3] : "", *b = ctx->args.argc > 4 ? ctx->args.argv[4] : "";
	int        i, from = 0, until = 0;
	char       d1[16], d2[16];

	i = ctx->args.argc > 2 ? vg_Maps_Find(&s_maps, ctx->args.argv[2]) : -1;
	if (i >= 0 && Q_stricmp(a, "always"))
	{
		from  = vg_Maps_ParseDate(a);
		until = vg_Maps_ParseDate(b);
		if (!from || !until)
		{
			i = -1;
		}
	}
	if (i < 0 || !vg_Maps_ValidWindow(from, until))
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !maps date <map> <from> <until> or !maps date <map> always");
		vg_Admin_Reply(ctx, "  12-01 01-06 = every year, 2026-12-01 2027-01-06 = once");
		return;
	}
	s_maps.m[i].from  = from;
	s_maps.m[i].until = until;
	if (from)
	{
		vg_Maps_FormatDate(from, d1, sizeof(d1));
		vg_Maps_FormatDate(until, d2, sizeof(d2));
		vg_Admin_Reply(ctx, "^3!maps:^7 %s is played from %s to %s", s_maps.m[i].name, d1, d2);
	}
	else
	{
		vg_Admin_Reply(ctx, "^3!maps:^7 %s is played all year", s_maps.m[i].name);
	}
	vg_mp_changed(ctx, 1);
}

static void vg_mp_switch(vg_admin_ctx_t *ctx, const char *cvar, const char *word)
{
	if (Q_stricmp(word, "on") && Q_stricmp(word, "off"))
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !maps [rotation|rate] <on|off>");
		return;
	}
	/* CVAR_ARCHIVE: stays after a restart unless server.cfg sets it. */
	trap_Cvar_Set(cvar, !Q_stricmp(word, "on") ? "1" : "0");
	if (!s_mp.loaded && vg_mp_on("vg_maps"))
	{
		vg_Maps_Init();
	}
	vg_mp_nextMap();
	vg_Admin_Reply(ctx, "^3!maps:^7 %s is now %s", cvar, vg_mp_on(cvar) ? "1" : "0");
}

void vg_admin_cmdMaps(vg_admin_ctx_t *ctx)
{
	const char *sub = ctx->args.argc > 1 ? ctx->args.argv[1] : "", *arg = ctx->args.argc > 2 ? ctx->args.argv[2] : "";
	int        changed = 0, i;

	if (!Q_stricmp(sub, "on") || !Q_stricmp(sub, "off"))
	{
		vg_mp_switch(ctx, "vg_maps", sub);
	}
	else if (!Q_stricmp(sub, "rotation"))
	{
		vg_mp_switch(ctx, "vg_maps_rotation", arg);
	}
	else if (!Q_stricmp(sub, "rate"))
	{
		vg_mp_switch(ctx, "vg_maps_rate", arg);
	}
	else if (!vg_mp_ready())
	{
		vg_Admin_Reply(ctx, "^3!maps:^7 off on this server, switch it on with !maps on");
		return;
	}
	else if (!sub[0])
	{
		int  active = 0;
		char next[64];

		for (i = 0; i < s_maps.num; i++)
		{
			active += vg_Maps_Active(&s_maps.m[i], s_mp.today);
		}
		vg_Banner_NextMapNow(next, sizeof(next));
		vg_Admin_Reply(ctx, "^3!maps:^7 %d of %d maps are played now, next: %s", active, s_mp.num, next[0] ? next : "?");
		vg_Admin_Reply(ctx, "^3usage:^7 !maps <enable|disable|pin|unpin> <maps>, !maps date <map> <from> <until>, !maps [rotation|rate] <on|off>, !maps write");
		return;
	}
	else if (!Q_stricmp(sub, "enable") || !Q_stricmp(sub, "disable") || !Q_stricmp(sub, "pin") || !Q_stricmp(sub, "unpin"))
	{
		vg_mp_change(ctx, (char)tolower(sub[0]), vg_Admin_ArgsRest(&ctx->args, 2), &changed);
		vg_mp_changed(ctx, changed);
	}
	else if (!Q_stricmp(sub, "set"))
	{
		/* SAVE of the menu page: "enable=a,b disable=c pin=d unpin=e" in
		 * one command, because of the rate limit. */
		for (i = 2; i < ctx->args.argc; i++)
		{
			char       list[VG_ADMIN_LINE_MAX];
			const char *p = strchr(ctx->args.argv[i], '=');
			char       *end;

			if (!p || !strchr("edpu", ctx->args.argv[i][0]))
			{
				continue;
			}
			/* From the line: an argument is cut at 255 characters. */
			Q_strncpyz(list, vg_Admin_ArgsRest(&ctx->args, i) + (p + 1 - ctx->args.argv[i]), sizeof(list));
			if ((end = strchr(list, ' ')))
			{
				*end = '\0';
			}
			vg_mp_change(ctx, ctx->args.argv[i][0], list, &changed);
		}
		vg_mp_changed(ctx, changed);
	}
	else if (!Q_stricmp(sub, "date"))
	{
		vg_mp_dateCmd(ctx);
	}
	else if (!Q_stricmp(sub, "write"))
	{
		if (vg_mp_save())
		{
			vg_Admin_Reply(ctx, "^3!maps:^7 %s was written to the mod folder of the server", VG_MAPLIST_FILE);
		}
		else
		{
			vg_Admin_Reply(ctx, "^3!maps:^7 the file could not be written (see the server console)");
		}
	}
	else
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !maps <enable|disable|pin|unpin> <maps>, !maps date <map> <from> <until>, !maps [rotation|rate] <on|off>, !maps write");
		return;
	}
	vg_Admin_Log(ctx, "ok", -1, vg_Admin_ArgsRest(&ctx->args, 1));
	if (!vg_Admin_IsConsole(ctx) && vg_Admin_PanelClient(ctx->clientNum))
	{
		vg_AdminGui_QueueMaps(ctx->clientNum);
	}
}

/* ------------------------------------------------------------------ */
/* Start and frame                                                     */
/* ------------------------------------------------------------------ */

void vg_Maps_Init(void)
{
	Com_Memset(&s_mp, 0, sizeof(s_mp));
	s_mp.cur   = -1;
	s_mp.today = vg_mp_today();
	if (!vg_mp_on("vg_maps"))
	{
		return;
	}
	vg_mp_load();
	if (s_mp.cur >= 0)
	{
		vg_Maps_Started(&s_maps, s_mp.cur);
	}
	vg_mp_save();
	G_Printf("vg_maps: %d maps\n", s_mp.num);
}

void vg_Maps_Frame(void)
{
	/* A smaller level.time means a new map has started. */
	if (level.time < s_mp.nextSecond && s_mp.nextSecond - level.time <= 1000)
	{
		return;
	}
	s_mp.nextSecond = level.time + 1000;
	/* Switched on in the console. Switched off: nextmap goes back. */
	if (!s_mp.loaded && vg_mp_on("vg_maps"))
	{
		vg_Maps_Init();
		s_mp.nextSecond = level.time + 1000;
	}
	if (!s_mp.loaded)
	{
		return;
	}
	s_mp.today = vg_mp_today();
	vg_mp_nextMap();
	if (!vg_mp_on("vg_maps"))
	{
		return;
	}
	if (g_gamestate.integer == GS_PLAYING && level.time >= s_mp.nextSample)
	{
		s_mp.nextSample = level.time + VG_MAPS_SAMPLE;
		vg_mp_sample();
	}
	if (vg_mp_rating() && vg_mp_warmup())
	{
		vg_mp_sendRatings();
	}
}
