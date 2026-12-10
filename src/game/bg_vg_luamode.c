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
 * bg_vg_luamode.c — SDK-free rules of Lua game modes, see
 * bg_vg_luamode.h for the why. C90, only <string.h>; unit test:
 * tests/lua/test_vg_luamode.c.
 */

#include <string.h>

#include "bg_vg_luamode.h"

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

void vg_LM_Reset(vg_lm_round_t *r)
{
	memset(r, 0, sizeof(*r));
	r->mvp = -1;
}

/** Enter WAIT. */
static int vg_LM_ToWait(vg_lm_round_t *r)
{
	r->phase    = VG_LM_PH_WAIT;
	r->phaseEnd = 0;
	return VG_LM_EV_WAIT;
}

/** Enter PREP (the countdown before the next round). */
static int vg_LM_ToPrep(vg_lm_round_t *r, const vg_lm_in_t *in)
{
	r->phase    = VG_LM_PH_PREP;
	r->phaseEnd = in->now + (in->prepMs > 0 ? in->prepMs : 0);
	return VG_LM_EV_PREP;
}

int vg_LM_EndRound(vg_lm_round_t *r, int now, int endMs, int winner, int mvp)
{
	if (r->phase != VG_LM_PH_PLAY)
	{
		return 0;
	}
	if (winner < VG_LM_WIN_NONE || winner > VG_LM_WIN_PLAYER)
	{
		winner = VG_LM_WIN_NONE;
	}
	/* A player win without a player is no win: the shared HUD would
	 * draw "<nobody> WINS THE ROUND". */
	if (winner == VG_LM_WIN_PLAYER && mvp < 0)
	{
		winner = VG_LM_WIN_DRAW;
	}
	r->phase    = VG_LM_PH_END;
	r->phaseEnd = now + (endMs > 0 ? endMs : 0);
	r->winner   = winner;
	r->mvp      = mvp;
	return 1;
}

int vg_LM_SkipPhase(vg_lm_round_t *r, int now)
{
	if (r->phase == VG_LM_PH_PREP || r->phase == VG_LM_PH_END)
	{
		r->phaseEnd = now;
		return 1;
	}
	return 0;
}

int vg_LM_Step(vg_lm_round_t *r, const vg_lm_in_t *in)
{
	int ev  = 0;
	/* One player is enough for a mode that wants it (a solo trickjump
	 * style mode); 0 would start rounds on an empty server. */
	int min = in->minPlayers < 1 ? 1 : in->minPlayers;

	if (!in->active)
	{
		/* Deselected, warmup, intermission: the round is forgotten, the
		 * counters (round, winner) stay for the intermission banner and
		 * the VG_Mode stats line. */
		if (r->phase != VG_LM_PH_OFF)
		{
			r->phase    = VG_LM_PH_OFF;
			r->phaseEnd = 0;
			ev         |= VG_LM_EV_STOP;
		}
		return ev;
	}

	if (r->phase == VG_LM_PH_OFF)
	{
		if (r->mapEnded)
		{
			/* The round limit ended this map: nothing restarts while the
			 * exit is on its way (the intermission makes us inactive). */
			return 0;
		}
		/* A (re)start is a new game: round 1 again. The counters were
		 * kept after the last STOP only for that run's intermission
		 * banner and stats line; a mode voted in again on the same map
		 * (rig, v0.21.0) went on with "round 2" otherwise. */
		r->round        = 0;
		r->winner       = VG_LM_WIN_NONE;
		r->mvp          = -1;
		r->timeoutAsked = 0;
		ev             |= VG_LM_EV_BEGIN;
		ev             |= vg_LM_ToWait(r);
	}

	switch (r->phase)
	{
	case VG_LM_PH_WAIT:
		if (in->players >= min)
		{
			ev |= vg_LM_ToPrep(r, in);
		}
		break;
	case VG_LM_PH_PREP:
		if (in->players < min)
		{
			ev |= vg_LM_ToWait(r);
		}
		else if (in->now >= r->phaseEnd)
		{
			r->phase        = VG_LM_PH_PLAY;
			r->phaseEnd     = in->playMs > 0 ? in->now + in->playMs : 0;   /* 0 = open clock */
			r->round++;
			r->winner       = VG_LM_WIN_NONE;
			r->mvp          = -1;
			r->timeoutAsked = 0;
			ev             |= VG_LM_EV_ROUND_START;
		}
		break;
	case VG_LM_PH_PLAY:
		if (in->players < min)
		{
			/* Everybody else left: the round is void, nobody wins it. */
			vg_LM_EndRound(r, in->now, in->endMs, VG_LM_WIN_NONE, -1);
			ev |= VG_LM_EV_ABORT;
		}
		else if (r->phaseEnd > 0 && in->now >= r->phaseEnd && !r->timeoutAsked)
		{
			/* Once per round: the glue asks the script (on_round_timeout)
			 * and ends the round with its answer. */
			r->timeoutAsked = 1;
			ev             |= VG_LM_EV_TIMEOUT;
		}
		break;
	case VG_LM_PH_END:
		if (in->now < r->phaseEnd)
		{
			break;
		}
		/* "Rounds started", like the shared HUD's "round N of M": a void
		 * round was still started. */
		if (in->maxRounds > 0 && r->round >= in->maxRounds)
		{
			r->mapEnded = 1;
			r->phase    = VG_LM_PH_OFF;
			r->phaseEnd = 0;
			ev         |= VG_LM_EV_MAPEND;
		}
		else if (in->players >= min)
		{
			ev |= vg_LM_ToPrep(r, in);
		}
		else
		{
			ev |= vg_LM_ToWait(r);
		}
		break;
	default:
		break;
	}
	return ev;
}

/* ------------------------------------------------------------------ */
/* Texts, names, log fields                                           */
/* ------------------------------------------------------------------ */

int vg_LM_CleanText(const char *in, char *out, int size)
{
	int n = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	for (; in && *in && n < size - 1; in++)
	{
		unsigned char c = (unsigned char)*in;

		if (c < 0x20 || c == 0x7f)
		{
			/* Newlines would end a console line early; the segment
			 * framing bytes would let a script forge translation
			 * segments. Both become a blank. */
			c = ' ';
		}
		else if (c == '"')
		{
			/* A '"' would end the quoted server-command argument. */
			c = '\'';
		}
		out[n++] = (char)c;
	}
	out[n] = '\0';
	return n;
}

int vg_LM_LogValue(const char *in, char *out, int size)
{
	int i, n = vg_LM_CleanText(in, out, size);

	for (i = 0; i < n; i++)
	{
		if (out[i] == ' ')
		{
			out[i] = '_';
		}
	}
	return n;
}

/** Characters a stats field may carry (see vg_LM_LogFields). */
static int vg_LM_FieldChar(int c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
	       || c == '_' || c == '.' || c == ':' || c == ',' || c == '=' || c == '+' || c == '-';
}

int vg_LM_LogFields(const char *in, char *out, int size)
{
	int n = 0, blank = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	for (; in && *in && n < size - 1; in++)
	{
		int c = (unsigned char)*in;

		if (vg_LM_FieldChar(c))
		{
			if (blank && n > 0 && n < size - 2)
			{
				out[n++] = ' ';
			}
			blank    = 0;
			out[n++] = (char)c;
		}
		else
		{
			/* Everything else separates fields; runs collapse to one
			 * blank and leading / trailing blanks vanish. */
			blank = 1;
		}
	}
	out[n] = '\0';
	return n;
}

int vg_LM_CvarNameOk(const char *name)
{
	int plen = (int)strlen(VG_LM_CVAR_PREFIX), n;

	if (!name || strncmp(name, VG_LM_CVAR_PREFIX, (size_t)plen) != 0)
	{
		return 0;
	}
	n = (int)strlen(name);
	if (n <= plen || n >= VG_LM_CVAR_MAX)
	{
		return 0;
	}
	for (name += plen; *name; name++)
	{
		if (!((*name >= 'a' && *name <= 'z') || (*name >= '0' && *name <= '9') || *name == '_'))
		{
			return 0;
		}
	}
	return 1;
}

int vg_LM_AutoCvar(const char *mode, const char *what, char *out, int size)
{
	int n = 0, i;
	const char *parts[3];

	if (!out || size <= 0)
	{
		return 0;
	}
	parts[0] = VG_LM_CVAR_PREFIX;
	parts[1] = mode ? mode : "";
	parts[2] = what ? what : "";
	out[0]   = '\0';
	for (i = 0; i < 3; i++)
	{
		const char *p = parts[i];

		if (i == 2)
		{
			if (n >= size - 1)
			{
				return 0;
			}
			out[n++] = '_';
		}
		for (; *p; p++)
		{
			if (n >= size - 1)
			{
				out[0] = '\0';
				return 0;
			}
			out[n++] = (*p == '-') ? '_' : *p;
		}
	}
	out[n] = '\0';
	if (!vg_LM_CvarNameOk(out))
	{
		out[0] = '\0';
		return 0;
	}
	return 1;
}

/** ASCII case-insensitive compare (no locale, no SDK). 0 when equal. */
static int vg_LM_Stricmp(const char *a, const char *b)
{
	int ca, cb;

	do
	{
		ca = (unsigned char)*a++;
		cb = (unsigned char)*b++;
		if (ca >= 'A' && ca <= 'Z')
		{
			ca += 'a' - 'A';
		}
		if (cb >= 'A' && cb <= 'Z')
		{
			cb += 'a' - 'A';
		}
	}
	while (ca == cb && ca);
	return ca - cb;
}

int vg_LM_ParseWinner(const char *word)
{
	if (!word)
	{
		return -1;
	}
	if (!vg_LM_Stricmp(word, "axis"))
	{
		return VG_LM_WIN_AXIS;
	}
	if (!vg_LM_Stricmp(word, "allies"))
	{
		return VG_LM_WIN_ALLIES;
	}
	if (!vg_LM_Stricmp(word, "draw"))
	{
		return VG_LM_WIN_DRAW;
	}
	if (!vg_LM_Stricmp(word, "none"))
	{
		return VG_LM_WIN_NONE;
	}
	return -1;
}

/* ------------------------------------------------------------------ */
/* on_think performance guard                                         */
/* ------------------------------------------------------------------ */

int vg_LM_GuardThink(vg_lm_guard_t *g, int ms, int now)
{
	if (ms < VG_LM_THINK_SLOW_MS)
	{
		/* One fast frame resets the run: a script that is slow only now
		 * and then (a big round start) is not punished. */
		g->slowRun = 0;
		return VG_LM_GUARD_OK;
	}
	g->slowRun++;
	if (g->slowRun >= VG_LM_THINK_KILL_RUN)
	{
		return VG_LM_GUARD_DISABLE;
	}
	if (!g->warned || now - g->lastWarn >= VG_LM_THINK_WARN_MS || now < g->lastWarn)
	{
		g->warned   = 1;
		g->lastWarn = now;
		return VG_LM_GUARD_WARN;
	}
	return VG_LM_GUARD_OK;
}
