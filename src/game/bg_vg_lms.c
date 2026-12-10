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
 * bg_vg_lms.c — SDK-free Last Man Standing rules, see bg_vg_lms.h for
 * the why. C90 and only <string.h>: qagame and cgame compile it, and
 * tests/lms/ builds it with -std=c90 -pedantic -Werror.
 */

#include <string.h>

#include "bg_vg_lms.h"

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/*
 * Defaults, chosen for a public server with 6-20 players and bots:
 *   - free-for-all with one life: the name of the mode;
 *   - 10 s revive window in the team variant: long enough for a medic
 *     to reach a mate, short enough that a downed body does not hold
 *     the round open (and only while a mate stands, vg_LMS_OnDown);
 *   - hurry-up after 90 s, 2 health per second: a full-health camper
 *     lasts 50 s more, so a round takes at most about 2.5 minutes;
 *   - a 5 minute round clock as the last safety net (e.g. hurry-up
 *     switched off and two bots that never meet);
 *   - 8 s countdown: time to pick a class in the limbo menu.
 */
static const vg_lms_setting_def_t s_vg_lms_settings[VG_LMS_NUM_SETTINGS] =
{
	{ "vg_mode_lms_teams",       "0",   0, 1    },
	{ "vg_mode_lms_lives",       "1",   1, 10   },
	{ "vg_mode_lms_respawn",     "3",   0, 30   },
	{ "vg_mode_lms_revivetime",  "10",  0, 60   },
	{ "vg_mode_lms_roundtime",   "300", 0, 3600 },
	{ "vg_mode_lms_hurryup",     "90",  0, 1800 },
	{ "vg_mode_lms_hurrydamage", "3",   1, 50   },
	{ "vg_mode_lms_hurrytick",   "1",   1, 10   },
	{ "vg_mode_lms_rounds",      "5",   0, 100  },
	{ "vg_mode_lms_preptime",    "8",   3, 60   },
	{ "vg_mode_lms_endtime",     "6",   3, 60   },
	{ "vg_mode_lms_minplayers",  "2",   2, 64   },
	{ "vg_mode_lms_xp_kill",     "2",   0, 100  },
	{ "vg_mode_lms_xp_survive",  "5",   0, 100  },
	{ "vg_mode_lms_xp_win",      "10",  0, 100  },
	/* v0.22.0 map clock (bg_vg_mode.h "Map clock"): -1 = the map's own
	 * timelimit, the behaviour before; servers opt in to 0 / N. Appended
	 * last so every older index (and the docs order) stays. */
	{ "vg_mode_lms_maptime", "-1", -1, 1440 }
};

const vg_lms_setting_def_t *vg_LMS_Setting(int i)
{
	return (i >= 0 && i < VG_LMS_NUM_SETTINGS) ? &s_vg_lms_settings[i] : NULL;
}

int vg_LMS_Clamp(int i, int value)
{
	const vg_lms_setting_def_t *d = vg_LMS_Setting(i);

	if (!d)
	{
		return 0;
	}
	if (value < d->min)
	{
		return d->min;
	}
	if (value > d->max)
	{
		return d->max;
	}
	return value;
}

/* ------------------------------------------------------------------ */
/* Who is still in the round                                          */
/* ------------------------------------------------------------------ */

int vg_LMS_LoseLife(int livesLeft)
{
	return livesLeft > 0 ? VG_LMS_ST_WAITING : VG_LMS_ST_OUT;
}

int vg_LMS_OnDown(int teams, int reviveSecs, int mateStanding, int livesLeft)
{
	/* A revive only makes sense where a medic may want to give one: in
	 * the team variant, with the window switched on and somebody of the
	 * own team still on his feet. */
	if (teams && reviveSecs > 0 && mateStanding)
	{
		return VG_LMS_ST_DOWNED;
	}
	return vg_LMS_LoseLife(livesLeft);
}

int vg_LMS_Counts(int st)
{
	/* DOWNED and WAITING still count: the downed one can be revived, the
	 * waiting one comes back with his next life. */
	return st == VG_LMS_ST_STANDING || st == VG_LMS_ST_DOWNED || st == VG_LMS_ST_WAITING;
}

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

void vg_LMS_Reset(vg_lms_round_t *r)
{
	memset(r, 0, sizeof(*r));
	r->phase  = VG_LMS_PH_OFF;
	r->winner = VG_LMS_WIN_NONE;
}

int vg_LMS_Decide(int teams, int left, int leftAxis, int leftAllies)
{
	if (teams)
	{
		if (leftAxis <= 0 && leftAllies <= 0)
		{
			return VG_LMS_WIN_DRAW;   /* both teams fell in the same frame */
		}
		if (leftAxis <= 0)
		{
			return VG_LMS_WIN_ALLIES;
		}
		if (leftAllies <= 0)
		{
			return VG_LMS_WIN_AXIS;
		}
		return VG_LMS_WIN_NONE;
	}
	if (left <= 0)
	{
		return VG_LMS_WIN_DRAW;   /* the last two killed each other */
	}
	return left == 1 ? VG_LMS_WIN_PLAYER : VG_LMS_WIN_NONE;
}

int vg_LMS_TimeWinner(int teams, int leftAxis, int leftAllies)
{
	if (!teams)
	{
		/* Several players survived: none of them was the last man, and
		 * "most health" would reward the one who hid the longest. */
		return VG_LMS_WIN_DRAW;
	}
	if (leftAxis > leftAllies)
	{
		return VG_LMS_WIN_AXIS;
	}
	if (leftAllies > leftAxis)
	{
		return VG_LMS_WIN_ALLIES;
	}
	return VG_LMS_WIN_DRAW;
}

static int vg_LMS_ToPrep(vg_lms_round_t *r, const vg_lms_in_t *in)
{
	r->phase    = VG_LMS_PH_PREP;
	r->phaseEnd = in->now + (in->prepMs > 0 ? in->prepMs : 0);
	return VG_LMS_EV_PREP;
}

static int vg_LMS_ToWait(vg_lms_round_t *r)
{
	r->phase    = VG_LMS_PH_WAIT;
	r->phaseEnd = 0;
	return VG_LMS_EV_WAIT;
}

int vg_LMS_EndNow(vg_lms_round_t *r, int now, int endMs, int winner, int reason)
{
	if (r->phase != VG_LMS_PH_PLAY)
	{
		return 0;
	}
	r->phase    = VG_LMS_PH_END;
	r->phaseEnd = now + (endMs > 0 ? endMs : 0);
	r->winner   = winner;
	r->reason   = reason;
	r->hurry    = 0;
	return VG_LMS_EV_ROUND_END;
}

/** Start the hurry-up now (both the clock and the showdown use it). */
static int vg_LMS_StartHurry(vg_lms_round_t *r, const vg_lms_in_t *in)
{
	if (r->hurry)
	{
		return 0;
	}
	r->hurry      = 1;
	r->hurryStart = in->now;
	/* The first tick one interval later: the announcement comes first,
	 * so nobody loses health without having been told why. */
	r->nextTick = in->now + (in->tickMs > 0 ? in->tickMs : 1000);
	return VG_LMS_EV_HURRY;
}

int vg_LMS_HurryDamage(const vg_lms_round_t *r, int base, int now)
{
	int d;

	if (!r || !r->hurry)
	{
		return 0;
	}
	d = base < 1 ? 1 : base;
	if (now > r->hurryStart)
	{
		d += (now - r->hurryStart) / VG_LMS_HURRY_STEP_MS;
	}
	return d > VG_LMS_HURRY_MAX_DMG ? VG_LMS_HURRY_MAX_DMG : d;
}

int vg_LMS_Step(vg_lms_round_t *r, const vg_lms_in_t *in)
{
	int ev  = 0;
	int min = in->minPlayers < 2 ? 2 : in->minPlayers;
	int w;

	if (!in->active)
	{
		/* Deselected, warmup, intermission: the round is forgotten (the
		 * round counter and the map-end flag stay for this map). */
		if (r->phase != VG_LMS_PH_OFF)
		{
			r->phase    = VG_LMS_PH_OFF;
			r->phaseEnd = 0;
			r->hurry    = 0;
			ev         |= VG_LMS_EV_STOP;
		}
		return ev;
	}

	if (r->phase == VG_LMS_PH_OFF)
	{
		ev |= VG_LMS_EV_BEGIN;
		ev |= vg_LMS_ToWait(r);
	}

	switch (r->phase)
	{
	case VG_LMS_PH_WAIT:
		if (in->players >= min)
		{
			ev |= vg_LMS_ToPrep(r, in);
		}
		break;
	case VG_LMS_PH_PREP:
		if (in->players < min)
		{
			ev |= vg_LMS_ToWait(r);
		}
		else if (in->now >= r->phaseEnd)
		{
			r->phase      = VG_LMS_PH_PLAY;
			r->phaseEnd   = in->playMs > 0 ? in->now + in->playMs : 0;   /* 0 = open clock */
			r->roundStart = in->now;
			r->round++;
			r->winner     = VG_LMS_WIN_NONE;
			r->reason     = VG_LMS_R_NONE;
			r->hurry      = 0;
			r->showdown   = 0;
			r->hurryAt    = in->hurryMs > 0 ? in->now + in->hurryMs : 0;
			ev           |= VG_LMS_EV_ROUND_START;
		}
		break;
	case VG_LMS_PH_PLAY:
		/* ROUND_START handed out the lives in the same frame the counts
		 * were taken (before it): the first frame of a round never
		 * decides it, or a round would end before anybody spawned. */
		if (in->now == r->roundStart)
		{
			break;
		}
		if (in->players < min && in->left <= 1)
		{
			/* Everyone else left the game: the round is void. */
			ev |= vg_LMS_EndNow(r, in->now, in->endMs, VG_LMS_WIN_NONE, VG_LMS_R_ABORT);
			break;
		}
		w = vg_LMS_Decide(in->teams, in->left, in->leftAxis, in->leftAllies);
		if (w != VG_LMS_WIN_NONE)
		{
			ev |= vg_LMS_EndNow(r, in->now, in->endMs, w, w == VG_LMS_WIN_DRAW ? VG_LMS_R_WIPED : VG_LMS_R_LASTMAN);
			break;
		}
		if (r->phaseEnd > 0 && in->now >= r->phaseEnd)
		{
			ev |= vg_LMS_EndNow(r, in->now, in->endMs, vg_LMS_TimeWinner(in->teams, in->leftAxis, in->leftAllies),
			                    VG_LMS_R_TIME);
			break;
		}
		/* Free-for-all showdown: everybody still in the round is on one
		 * team. Written when bots never attacked team mates; since the
		 * fix in v0.24.0 they do (GEN_MSG_ISALLIED), but the rule
		 * stays as a safety net: the hurry-up decides it - starting now,
		 * whatever its clock says (even when the clock is off: a round
		 * of two bots that never meet would only end with the round
		 * clock). */
		if (!in->teams && !r->showdown && in->left >= 2 && (in->leftAxis == 0 || in->leftAllies == 0))
		{
			r->showdown = 1;
			ev         |= VG_LMS_EV_SHOWDOWN;
			ev         |= vg_LMS_StartHurry(r, in);
		}
		if (!r->hurry && r->hurryAt > 0 && in->now >= r->hurryAt)
		{
			ev |= vg_LMS_StartHurry(r, in);
		}
		if (r->hurry && !(ev & VG_LMS_EV_HURRY) && in->now >= r->nextTick)
		{
			r->nextTick = in->now + (in->tickMs > 0 ? in->tickMs : 1000);
			ev         |= VG_LMS_EV_TICK;
		}
		break;
	case VG_LMS_PH_END:
		if (in->now < r->phaseEnd || r->mapEnded)
		{
			break;
		}
		/* "Rounds started", like the framework's "round N of M": an
		 * aborted round was still started. */
		if (in->maxRounds > 0 && r->round >= in->maxRounds)
		{
			r->mapEnded = 1;
			ev         |= VG_LMS_EV_MAPEND;
		}
		else if (in->players >= min)
		{
			ev |= vg_LMS_ToPrep(r, in);
		}
		else
		{
			ev |= vg_LMS_ToWait(r);
		}
		break;
	default:
		break;
	}
	return ev;
}

const char *vg_LMS_WinWord(int winner)
{
	switch (winner)
	{
	case VG_LMS_WIN_AXIS:   return "axis";
	case VG_LMS_WIN_ALLIES: return "allies";
	case VG_LMS_WIN_PLAYER: return "player";
	case VG_LMS_WIN_DRAW:   return "draw";
	default:                return "none";
	}
}

const char *vg_LMS_ReasonWord(int reason)
{
	switch (reason)
	{
	case VG_LMS_R_LASTMAN: return "lastman";
	case VG_LMS_R_WIPED:   return "wiped";
	case VG_LMS_R_TIME:    return "time";
	case VG_LMS_R_MAPTIME: return "maptime";
	case VG_LMS_R_ABORT:   return "abort";
	default:               return "none";
	}
}

/* ------------------------------------------------------------------ */
/* Configstring                                                       */
/* ------------------------------------------------------------------ */

#define VG_LMS_CS_N 10

/** Append a decimal integer (may be negative) to out at *n; 0 when it does not fit. */
static int vg_LMS_PutInt(char *out, int size, int *n, int v)
{
	char         tmp[12];
	int          len = 0, neg = v < 0, i;
	unsigned int u   = neg ? (unsigned int)(-(v + 1)) + 1u : (unsigned int)v;

	do
	{
		tmp[len++] = (char)('0' + (int)(u % 10u));
		u         /= 10u;
	}
	while (u && len < 11);
	if (*n + neg + len + 1 >= size)
	{
		return 0;
	}
	if (neg)
	{
		out[(*n)++] = '-';
	}
	for (i = len - 1; i >= 0; i--)
	{
		out[(*n)++] = tmp[i];
	}
	out[*n] = '\0';
	return 1;
}

/** The range rule shared by pack and unpack: 1 when every field is sane. */
static int vg_LMS_CSValid(const vg_lms_cs_t *s)
{
	return (s->teams == 0 || s->teams == 1)
	       && s->left >= 0 && s->left <= VG_LMS_MAX_SLOTS
	       && s->total >= 0 && s->total <= VG_LMS_MAX_SLOTS
	       && s->axis >= 0 && s->axis <= VG_LMS_MAX_SLOTS
	       && s->allies >= 0 && s->allies <= VG_LMS_MAX_SLOTS
	       && (s->hurry == 0 || s->hurry == 1)
	       && s->dmg >= 0 && s->dmg <= 999
	       && s->tick >= 0 && s->tick <= 999
	       && s->lives >= 0 && s->lives <= 99
	       && s->winner >= -1 && s->winner < VG_LMS_MAX_SLOTS;
}

int vg_LMS_PackCS(char *out, int size, const vg_lms_cs_t *s)
{
	int vals[VG_LMS_CS_N], i, n = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || !vg_LMS_CSValid(s))
	{
		return 0;
	}
	vals[0] = s->teams;
	vals[1] = s->left;
	vals[2] = s->total;
	vals[3] = s->axis;
	vals[4] = s->allies;
	vals[5] = s->hurry;
	vals[6] = s->dmg;
	vals[7] = s->tick;
	vals[8] = s->lives;
	vals[9] = s->winner;
	for (i = 0; i < VG_LMS_CS_N; i++)
	{
		if (i > 0)
		{
			if (n + 2 >= size)
			{
				out[0] = '\0';
				return 0;
			}
			out[n++] = ' ';
			out[n]   = '\0';
		}
		if (!vg_LMS_PutInt(out, size, &n, vals[i]))
		{
			out[0] = '\0';
			return 0;
		}
	}
	return n;
}

int vg_LMS_UnpackCS(const char *in, vg_lms_cs_t *s)
{
	int        vals[VG_LMS_CS_N], i;
	const char *p = in;

	memset(s, 0, sizeof(*s));
	s->winner = -1;
	if (!in || !in[0])
	{
		return 0;
	}
	for (i = 0; i < VG_LMS_CS_N; i++)
	{
		int neg = 0, digits = 0, v = 0;

		if (i > 0)
		{
			if (*p != ' ')
			{
				goto bad;
			}
			p++;
		}
		if (*p == '-')
		{
			neg = 1;
			p++;
		}
		while (*p >= '0' && *p <= '9')
		{
			if (++digits > 4)
			{
				goto bad;   /* no field has more than 4 digits */
			}
			v = v * 10 + (*p - '0');
			p++;
		}
		if (!digits)
		{
			goto bad;
		}
		vals[i] = neg ? -v : v;
	}
	if (*p)
	{
		goto bad;
	}
	s->teams  = vals[0];
	s->left   = vals[1];
	s->total  = vals[2];
	s->axis   = vals[3];
	s->allies = vals[4];
	s->hurry  = vals[5];
	s->dmg    = vals[6];
	s->tick   = vals[7];
	s->lives  = vals[8];
	s->winner = vals[9];
	if (!vg_LMS_CSValid(s))
	{
		goto bad;
	}
	return 1;

bad:
	memset(s, 0, sizeof(*s));
	s->winner = -1;
	return 0;
}
