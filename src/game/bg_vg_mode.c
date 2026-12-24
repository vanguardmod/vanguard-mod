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
 * bg_vg_mode.c — SDK-free rules of the game-mode framework (v0.18.0):
 * mode-name normalisation, the selection precedence (vg_mode, map
 * settings, legacy switches such as vg_fun_hns), the vote whitelist and
 * the round-info packer shared by qagame and cgame. Only libc, so
 * tests/modes/test_vg_mode.c can pin every rule (C90, -pedantic).
 * Contract and reasons: bg_vg_mode.h and docs/GAME_MODES.md.
 */

#include <stdlib.h>   /* atoi: the bare bot-state value (v0.22.0) */
#include <stdio.h>
#include <string.h>

#include "bg_vg_mode.h"

/* ------------------------------------------------------------------ */
/* Names                                                              */
/* ------------------------------------------------------------------ */

/** ASCII lower case without <ctype.h> (no locale may change it). */
static int vg_mode_lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

/** ASCII case-insensitive equality (Q_stricmp is not SDK-free). */
static int vg_mode_ieq(const char *a, const char *b)
{
	while (*a && *b)
	{
		if (vg_mode_lower((unsigned char)*a) != vg_mode_lower((unsigned char)*b))
		{
			return 0;
		}
		a++;
		b++;
	}
	return *a == *b;
}

int vg_Mode_NormName(const char *in, char *out, int size)
{
	/* The words that mean "the normal game". "0" and "off" because
	 * admins type them for every other fun switch; "normal" and
	 * "default" because that is what a voter calls the stock game. */
	static const char *noneWords[] = { "none", "off", "0", "normal", "default", "objective" };
	const char        *b, *e;
	int               len, i;

	if (out && size > 0)
	{
		out[0] = '\0';
	}
	if (!out || size <= 0)
	{
		return VG_MODE_NAME_BAD;
	}
	if (!in)
	{
		return VG_MODE_NAME_UNSET;
	}
	/* Trim blanks (a .vgfun value or a vote argument may carry them). */
	for (b = in; *b == ' ' || *b == '\t'; b++)
	{
	}
	for (e = b + strlen(b); e > b && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n'); e--)
	{
	}
	len = (int)(e - b);
	if (len == 0)
	{
		return VG_MODE_NAME_UNSET;
	}
	if (len >= VG_MODE_NAME_MAX || len >= size)
	{
		return VG_MODE_NAME_BAD;
	}
	for (i = 0; i < len; i++)
	{
		int c = vg_mode_lower((unsigned char)b[i]);

		/* Only characters that are safe everywhere a mode name goes: a
		 * log line (key=value, no blank), an info-string value (no '\\',
		 * ';', '"'), a translated HUD text (no '^' colour codes) and a
		 * map's .vgfun value (g_vg_funmap_core.c allows A-Z a-z 0-9 . +
		 * -, so no '_': a mode a map cannot name would be a trap). */
		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
		{
			out[0] = '\0';   /* never hand back a half-copied name */
			return VG_MODE_NAME_BAD;
		}
		out[i] = (char)c;
	}
	out[len] = '\0';
	for (i = 0; i < (int)(sizeof(noneWords) / sizeof(noneWords[0])); i++)
	{
		if (!strcmp(out, noneWords[i]))
		{
			out[0] = '\0';
			return VG_MODE_NAME_NONE;
		}
	}
	return VG_MODE_NAME_OK;
}

/* ------------------------------------------------------------------ */
/* Selection                                                          */
/* ------------------------------------------------------------------ */

/** Copy src into out (size >= 1) and report whether it names a mode. */
static int vg_mode_put(char *out, int size, const char *src)
{
	int len = (int)strlen(src);

	if (len >= size)
	{
		out[0] = '\0';
		return 0;
	}
	memcpy(out, src, (size_t)len + 1);
	return out[0] ? 1 : 0;
}

int vg_Mode_Select(const char *mapMode, const char *srvMode, const vg_mode_legacy_t *legacy, int numLegacy,
                   char *out, int size)
{
	char cand[VG_MODE_NAME_MAX];
	int  i, r, decided = 0, mapChose = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0]  = '\0';
	cand[0] = '\0';

	/* 1. The map's own vg_mode: the mapper built the map for that mode
	 *    (or explicitly for the normal game: "vg_mode none"). A bad word
	 *    in a map file counts as not set (the map loader already logged
	 *    it), so the operator's choice still applies. */
	if (mapMode)
	{
		r = vg_Mode_NormName(mapMode, cand, sizeof(cand));
		if (r == VG_MODE_NAME_OK || r == VG_MODE_NAME_NONE)
		{
			decided  = 1;
			mapChose = 1;
		}
		else
		{
			cand[0] = '\0';
		}
	}
	/* 2. A map's legacy switch set to 1 (adlernest_hns.vgfun:
	 *    "vg_fun_hns 1"). Before the operator's vg_mode: a map setting
	 *    beats the operator's server-wide default, exactly like it did
	 *    before the framework existed. */
	for (i = 0; !decided && legacy && i < numLegacy; i++)
	{
		if (legacy[i].mapVal == 1 && legacy[i].mode)
		{
			r = vg_Mode_NormName(legacy[i].mode, cand, sizeof(cand));
			decided = r == VG_MODE_NAME_OK;
		}
	}
	/* 3. The operator's vg_mode ("" = not chosen, go on). */
	if (!decided && srvMode)
	{
		r = vg_Mode_NormName(srvMode, cand, sizeof(cand));
		if (r == VG_MODE_NAME_OK || r == VG_MODE_NAME_NONE)
		{
			decided = 1;
		}
		else
		{
			cand[0] = '\0';
		}
	}
	/* 4. The operator's legacy switches (vg_fun_hns 1 in an old
	 *    server.cfg): first one wins; only one exists so far. */
	for (i = 0; !decided && legacy && i < numLegacy; i++)
	{
		if (legacy[i].srvVal && legacy[i].mode)
		{
			r = vg_Mode_NormName(legacy[i].mode, cand, sizeof(cand));
			decided = r == VG_MODE_NAME_OK;
		}
	}
	if (!decided || !cand[0])
	{
		return 0;   /* 5. the normal game */
	}
	/* Veto: the map switches the chosen mode's legacy cvar off ("no
	 * Hide 'n Seek on this map"), unless the map itself selected the
	 * mode through vg_mode (then the map contradicts itself and its
	 * explicit vg_mode wins). */
	for (i = 0; legacy && i < numLegacy; i++)
	{
		if (legacy[i].mode && legacy[i].mapVal == 0 && vg_mode_ieq(legacy[i].mode, cand) && !mapChose)
		{
			return 0;
		}
	}
	return vg_mode_put(out, size, cand);
}

int vg_Mode_ListAllows(const char *list, const char *name)
{
	const char *p;
	char       word[VG_MODE_NAME_MAX];
	int        n;

	if (!name || !name[0])
	{
		return 0;
	}
	if (!list)
	{
		return 1;
	}
	/* Blank list or a lone "*": every registered mode may be voted. */
	for (p = list; *p == ' ' || *p == '\t'; p++)
	{
	}
	if (!*p || (p[0] == '*' && (p[1] == '\0' || p[1] == ' ')))
	{
		return 1;
	}
	p = list;
	while (*p)
	{
		while (*p == ' ' || *p == ',' || *p == '\t')
		{
			p++;
		}
		n = 0;
		while (*p && *p != ' ' && *p != ',' && *p != '\t')
		{
			if (n < VG_MODE_NAME_MAX - 1)
			{
				word[n++] = *p;
			}
			p++;
		}
		word[n] = '\0';
		if (n && (vg_mode_ieq(word, name) || !strcmp(word, "*")))
		{
			return 1;
		}
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Round info                                                         */
/* ------------------------------------------------------------------ */

int vg_Mode_PackCS(char *out, int size, const vg_mode_cs_t *s)
{
	char buf[VG_MODE_NAME_MAX + 160];
	char name[VG_MODE_NAME_MAX];
	int  len;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || vg_Mode_NormName(s->name, name, sizeof(name)) != VG_MODE_NAME_OK)
	{
		return 0;
	}
	/* Name first, then ten integers. sprintf into a buffer that always
	 * fits (name <= 23 chars + 10 ints of <= 11 chars), then copy: C90
	 * has no snprintf on every toolchain we build with. */
	sprintf(buf, "%s %d %d %d %d %d %d %d %d %d", name, s->flags, s->phase, s->round, s->maxRounds,
	        s->phaseEnd, s->winner, s->axisWins, s->alliesWins, s->mvp);
	len = (int)strlen(buf);
	if (len >= size)
	{
		return 0;
	}
	memcpy(out, buf, (size_t)len + 1);
	return len;
}

int vg_Mode_UnpackCS(const char *in, vg_mode_cs_t *s)
{
	vg_mode_cs_t t;
	char         name[VG_MODE_NAME_MAX];
	const char   *p;
	int          n, i;

	memset(s, 0, sizeof(*s));
	if (!in || !in[0])
	{
		return 0;
	}
	/* The name: up to the first blank, validated like any typed name. */
	for (p = in, i = 0; *p && *p != ' '; p++, i++)
	{
		if (i >= VG_MODE_NAME_MAX - 1)
		{
			return 0;
		}
		name[i] = *p;
	}
	name[i] = '\0';
	memset(&t, 0, sizeof(t));
	if (vg_Mode_NormName(name, t.name, sizeof(t.name)) != VG_MODE_NAME_OK || strcmp(name, t.name))
	{
		return 0;
	}
	/* The rest: digits, blanks and minus signs only (an mvp of -1). */
	for (; *p; p++)
	{
		if (!((*p >= '0' && *p <= '9') || *p == ' ' || *p == '-'))
		{
			return 0;
		}
	}
	p = in + strlen(name);
	n = sscanf(p, "%d %d %d %d %d %d %d %d %d", &t.flags, &t.phase, &t.round, &t.maxRounds, &t.phaseEnd,
	           &t.winner, &t.axisWins, &t.alliesWins, &t.mvp);
	if (n != 9)
	{
		return 0;
	}
	if (t.flags < 0 || t.flags > 0xffff || t.phase < 0 || t.phase >= VG_MODE_PH_COUNT
	    || t.round < 0 || t.round > 100000 || t.maxRounds < 0 || t.maxRounds > 100000
	    || t.phaseEnd < 0 || t.winner < VG_MODE_WIN_NONE || t.winner > VG_MODE_WIN_PLAYER
	    || t.axisWins < 0 || t.axisWins > 100000 || t.alliesWins < 0 || t.alliesWins > 100000
	    || t.mvp < -1 || t.mvp > 1023)
	{
		return 0;
	}
	*s = t;
	return 1;
}

/** Parse exactly four blank-separated integers (the HnS bot state). */
static int vg_Mode_BotState4(const char *in, int v[4])
{
	char tail[2];

	if (!in)
	{
		return 0;
	}
	/* The %1s catches trailing garbage: only our own format counts. */
	return sscanf(in, "%d %d %d %d %1s", &v[0], &v[1], &v[2], &v[3], tail) == 4;
}

int vg_Mode_BotStateCounts(const char *value, int *want, int *minBots, int *maxBots, int *balance)
{
	int v[4];

	if (!vg_Mode_BotState4(value, v))
	{
		return 0;
	}
	*want    = v[0];
	*minBots = v[1];
	*maxBots = v[2];
	*balance = v[3];
	return 1;
}

int vg_Mode_BotStateBalance(const char *value, int hnsFormat)
{
	int v[4];

	if (!value || !value[0])
	{
		return VG_BOTSTATE_BAL_UNKNOWN;
	}
	if (!hnsFormat)
	{
		/* The plain modes write the value with "%d" (-1 = unknown). */
		v[0] = atoi(value);
		return v[0] >= -1 ? v[0] : VG_BOTSTATE_BAL_UNKNOWN;
	}
	if (!vg_Mode_BotState4(value, v))
	{
		return VG_BOTSTATE_BAL_UNKNOWN;
	}
	/* HnS writes -2 for "Omni-bot unreadable" and -3 after a hand-over:
	 * neither is a value the next mode could restore. -1 is not an HnS
	 * value (it never saves -1 as balance), treat it like unknown too. */
	return v[3] >= 0 ? v[3] : VG_BOTSTATE_BAL_UNKNOWN;
}

int vg_Mode_BotStateDropBalance(const char *in, char *out, int size)
{
	int  v[4];
	char buf[64];

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!vg_Mode_BotState4(in, v))
	{
		return 0;
	}
	sprintf(buf, "%d %d %d %d", v[0], v[1], v[2], VG_BOTSTATE_BAL_HANDED);
	if ((int)strlen(buf) >= size)
	{
		return 0;
	}
	strcpy(out, buf);
	return 1;
}

int vg_Mode_FfaDecide(int staticFfa, int hookAnswer)
{
	/* The flag is the mode's fixed nature (One in the Chamber is always
	 * free-for-all); the hook only matters for a mode whose answer
	 * depends on a setting (LMS _teams). */
	if (staticFfa)
	{
		return 1;
	}
	return hookAnswer > 0 ? 1 : 0;
}

int vg_Mode_TeamKill(int sameTeam, int ffa, int swap)
{
	if (!sameTeam)
	{
		return 0;
	}
	/* Only team mates can swap places (stock ET), so the obituary keeps
	 * "You swapped places with X" in every mode. */
	return (swap || !ffa) ? 1 : 0;
}

int vg_Mode_MapWinner(int axisWins, int alliesWins)
{
	if (axisWins > alliesWins)
	{
		return VG_MODE_WIN_AXIS;
	}
	if (alliesWins > axisWins)
	{
		return VG_MODE_WIN_ALLIES;
	}
	return VG_MODE_WIN_DRAW;
}

const char *vg_Mode_BuiltinDisplayName(const char *name)
{
	/* One row per built-in mode. The msgids are the same strings the
	 * server's mode tables use (VG_N_ there), so de.po has each once.
	 * Plain literals here: this file is SDK-free and has no VG_N_; the
	 * extractor picks the strings up from the server side. */
	static const char *const table[][2] =
	{
		{ "hns", "Hide 'n Seek" },
		{ "gungame", "Gun Game" },  /* g_vg_mode_gungame.c */
		{ "zombie", "Zombie" },     /* g_vg_mode_zombie.c  */
		{ "trickjump", "Trickjump" }, /* g_vg_mode_trickjump.c */
		{ "lms", "Last Man Standing" },   /* g_vg_mode_lms.c  */
		{ "duel", "1v1 Duel" },           /* g_vg_mode_duel.c */
		{ "oitc", "One in the Chamber" }, /* g_vg_mode_oitc.c (v0.22.0) */
		{ "juggernaut", "Juggernaut" },   /* g_vg_mode_juggernaut.c     */
		{ "tdm", "Team Deathmatch" },     /* g_vg_mode_tdm.c            */
		{ "dm", "Deathmatch" },           /* g_vg_mode_dm.c             */
		{ "freezetag", "Freeze Tag" },    /* g_vg_mode_freezetag.c      */
		{ "blueprint", "Blueprint" }      /* g_vg_mode_blueprint.c      */
	};
	int i;

	for (i = 0; name && i < (int)(sizeof(table) / sizeof(table[0])); i++)
	{
		if (vg_mode_ieq(name, table[i][0]))
		{
			return table[i][1];
		}
	}
	return NULL;
}

const char *vg_Mode_WinWord(int winner)
{
	switch (winner)
	{
	case VG_MODE_WIN_AXIS:   return "axis";
	case VG_MODE_WIN_ALLIES: return "allies";
	case VG_MODE_WIN_DRAW:   return "draw";
	case VG_MODE_WIN_PLAYER: return "player";
	default:                 return "none";
	}
}

int vg_Mode_RoundClockSecs(int timelimitMs, int elapsedMs, int *countUp)
{
	/* see bg_vg_mode.h: never negative, count up without a timelimit */
	if (elapsedMs < 0)
	{
		elapsedMs = 0;
	}
	if (countUp)
	{
		*countUp = timelimitMs > 0 ? 0 : 1;
	}
	if (timelimitMs <= 0)
	{
		return elapsedMs / 1000;
	}
	if (elapsedMs >= timelimitMs)
	{
		return 0;
	}
	/* whole seconds left, like the stock clock (msec / 1000) */
	return (timelimitMs - elapsedMs) / 1000;
}

int vg_Mode_BotWeapon(int wanted, int wantedKnife, int main, int mainKnife, int mainReady, int knifeFight, int knife)
{
	/* see bg_vg_mode.h. A knife fight is always the bot's own choice. */
	if (knifeFight || main <= 0 || mainKnife)
	{
		return wanted;
	}
	if (mainReady)
	{
		/* Only the knife request is replaced: that is the "nothing
		 * better to hold" fallback of the stock knife script. With an
		 * enemy in reach Omni-bot asks for a ready weapon itself. */
		return wantedKnife ? main : wanted;
	}
	/* The main weapon is empty: a request for it would only make the
	 * bot click an empty gun (One in the Chamber has no reserve to
	 * reload from). Hand him the knife when the mode names one. */
	return (wanted == main && knife > 0) ? knife : wanted;
}

/* ------------------------------------------------------------------ */
/* Map clock (v0.22.0), see bg_vg_mode.h                              */
/* ------------------------------------------------------------------ */

int vg_Mode_MapClockKind(int maptime, int roundLimit)
{
	if (maptime < VG_MODE_MAPTIME_OFF)
	{
		/* -1 and every other negative value: an operator typo like -5
		 * must not switch the clock off; keeping the map's own clock is
		 * the safe reading. */
		return VG_MODE_CLOCK_MAP;
	}
	if (maptime == VG_MODE_MAPTIME_OFF)
	{
		/* No map clock is only safe when the mode ends the map itself. */
		return roundLimit > 0 ? VG_MODE_CLOCK_OFF : VG_MODE_CLOCK_FALLBACK;
	}
	return VG_MODE_CLOCK_MINUTES;
}

void vg_Mode_ClockReset(vg_mode_clock_t *c)
{
	c->owned       = 0;
	c->startMs     = 0;
	c->givenBackMs = -1;
}

void vg_Mode_ClockSelect(vg_mode_clock_t *c, int elapsedMs)
{
	/* Warmup / a level time before the start count as the start. */
	c->startMs = elapsedMs > 0 ? elapsedMs : 0;
}

/** a + b without int overflow (the map limit can be huge: timelimit is
 *  validated only against INT_MAX / 60000 by CheckExitRules). */
static int vg_Mode_ClockAdd(int a, int b)
{
	return (a > 0 && b > 0x7fffffff - a) ? 0x7fffffff : a + b;
}

int vg_Mode_ClockStep(vg_mode_clock_t *c, int kind, int maptime, int mapLimitMs, int elapsedMs)
{
	int owns = (kind == VG_MODE_CLOCK_OFF || kind == VG_MODE_CLOCK_MINUTES) ? 1 : 0;

	if (elapsedMs < 0)
	{
		elapsedMs = 0;
	}
	if (c->owned && !owns)
	{
		/* The mode gave the clock back just now: the map clock restarts
		 * from here (see bg_vg_mode.h). */
		c->givenBackMs = elapsedMs;
	}
	c->owned = owns;

	if (kind == VG_MODE_CLOCK_OFF)
	{
		return 0;
	}
	if (kind == VG_MODE_CLOCK_MINUTES)
	{
		if (maptime > VG_MODE_MAPTIME_MAX)
		{
			maptime = VG_MODE_MAPTIME_MAX;
		}
		return vg_Mode_ClockAdd(c->startMs, maptime * 60000);
	}
	/* MAP / FALLBACK: the map's own clock. Untouched (the cvar applies,
	 * live) until a mode owned the clock on this map; afterwards counted
	 * from the moment it was given back. A map without a timelimit has
	 * no clock either way. */
	if (c->givenBackMs < 0)
	{
		return VG_MODE_CLOCK_USE_CVAR;
	}
	if (mapLimitMs <= 0)
	{
		return 0;
	}
	return vg_Mode_ClockAdd(c->givenBackMs, mapLimitMs);
}

float vg_Mode_ClockMinutes(const char *csValue, float serverMinutes)
{
	const char *p;
	long       ms = 0;

	if (!csValue || !csValue[0])
	{
		return serverMinutes;
	}
	for (p = csValue; *p; p++)
	{
		if (*p < '0' || *p > '9' || ms > (0x7fffffffL - (*p - '0')) / 10)
		{
			return serverMinutes;   /* malformed: keep the real clock */
		}
		ms = ms * 10 + (*p - '0');
	}
	return (float)ms / 60000.f;
}
