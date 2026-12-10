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
 * bg_vg_zombie.c — SDK-free Zombie (infection) rules, see bg_vg_zombie.h
 * for the why. C90 and only <string.h>: qagame and cgame compile it,
 * and tests/zombie/ builds it with -std=c90 -pedantic -Werror.
 */

#include <string.h>

#include "bg_vg_zombie.h"

int vg_ZM_OtherTeam(int team)
{
	return team == VG_ZM_TEAM_ALLIES ? VG_ZM_TEAM_AXIS : VG_ZM_TEAM_ALLIES;
}

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/*
 * Every number of the mode as a cvar (owner rule: "every number a
 * cvar"). Names, defaults and clamps live in this one table, so the
 * registration (g_vg_mode_zombie.c), the reads, the unit test and the
 * docs cannot drift apart. Why these defaults (checked with bots on
 * oasis / radar, see the PR notes):
 *   health 250   a zombie must survive the run across a stock map into
 *                SMG fire: 100 HP zombies never reach a defended spot.
 *   speed 125,   faster and higher than a human so a chase ends, but
 *   jump 130     not so fast that aiming at them becomes luck.
 *   damage 35    the stock knife does 10 per stab: 10 stabs to infect a
 *                100 HP human would make the zombies harmless. 35 = three
 *                hits; a backstab keeps its stock (higher) damage.
 *   respawn 3    zombies are the many; a short delay keeps the pressure
 *                without spawn-camping right back into the fight.
 *   infectdelay 2  a medic can still save a downed human, but a human
 *                cannot lie there for the whole round.
 *   roundtime 180, rounds 5, preptime 10: a map of ~20 minutes with
 *                time to spread out before patient zero is picked.
 * The cup default does not matter (a cup server never runs a mode).
 */
static const vg_zm_setting_def_t s_vg_zm_settings[VG_ZM_NUM_SETTINGS] =
{
	{ "vg_mode_zombie_first",        "1",   1,  16   },
	{ "vg_mode_zombie_firstpct",     "10",  0,  90   },
	{ "vg_mode_zombie_team",         "1",   1,  2    },
	{ "vg_mode_zombie_health",       "250", 50, 999  },
	{ "vg_mode_zombie_speed",        "125", 50, 250  },
	{ "vg_mode_zombie_jump",         "130", 50, 300  },
	{ "vg_mode_zombie_damage",       "35",  0,  200  },
	{ "vg_mode_zombie_respawn",      "3",   0,  30   },
	{ "vg_mode_zombie_infectdelay",  "2",   0,  10   },
	{ "vg_mode_zombie_roundtime",    "180", 30, 1800 },
	{ "vg_mode_zombie_rounds",       "5",   0,  100  },
	{ "vg_mode_zombie_preptime",     "10",  3,  60   },
	{ "vg_mode_zombie_endtime",      "6",   3,  60   },
	{ "vg_mode_zombie_minplayers",   "2",   2,  64   },
	{ "vg_mode_zombie_tint",         "1",   0,  1    },
	{ "vg_mode_zombie_xp_survive",   "15",  0,  100  },
	{ "vg_mode_zombie_xp_infect",    "5",   0,  100  },
	{ "vg_mode_zombie_xp_zombiewin", "3",   0,  100  },
	/* v0.22.0 map clock (bg_vg_mode.h "Map clock"): -1 = the map's own
	 * timelimit, the behaviour before; servers opt in to 0 / N. Appended
	 * last so every older index (and the docs order) stays. */
	{ "vg_mode_zombie_maptime", "-1", -1, 1440 }
};

const vg_zm_setting_def_t *vg_ZM_Setting(int i)
{
	return (i >= 0 && i < VG_ZM_NUM_SETTINGS) ? &s_vg_zm_settings[i] : NULL;
}

int vg_ZM_Clamp(int i, int value)
{
	const vg_zm_setting_def_t *d = vg_ZM_Setting(i);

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
/* Patient zero                                                       */
/* ------------------------------------------------------------------ */

int vg_ZM_FirstCount(int players, int first, int pct)
{
	int n;

	if (players < 2)
	{
		return 0;
	}
	n = first;
	/* The percent only ever adds zombies (a big server gets more than
	 * one patient zero), it never lowers the operator's count. */
	if (pct > 0 && players * pct / 100 > n)
	{
		n = players * pct / 100;
	}
	if (n < 1)
	{
		n = 1;
	}
	/* One human must be left, or the round would be won before it began. */
	if (n > players - 1)
	{
		n = players - 1;
	}
	return n;
}

/** Does candidate a come before b (fewer times first, then the lower tiebreak)? */
static int vg_ZM_CandBefore(const vg_zm_cand_t *a, const vg_zm_cand_t *b)
{
	if (a->timesFirst != b->timesFirst)
	{
		return a->timesFirst < b->timesFirst;
	}
	if (a->tiebreak != b->tiebreak)
	{
		return a->tiebreak < b->tiebreak;
	}
	return a->slot < b->slot;   /* fully deterministic for the test */
}

int vg_ZM_PickFirst(const vg_zm_cand_t *c, int n, int want, int *out)
{
	unsigned char used[VG_ZM_MAX_SLOTS];
	int           k, i, got = 0;

	if (!c || !out || n <= 0 || want < 1)
	{
		return 0;
	}
	if (n > VG_ZM_MAX_SLOTS)
	{
		n = VG_ZM_MAX_SLOTS;
	}
	memset(used, 0, sizeof(used));
	/* A selection by repeated minimum: n is at most 64 and this runs
	 * once per round, so clarity beats a sort. */
	for (k = 0; k < want && k < n; k++)
	{
		int best = -1;

		for (i = 0; i < n; i++)
		{
			if (!used[i] && (best < 0 || vg_ZM_CandBefore(&c[i], &c[best])))
			{
				best = i;
			}
		}
		if (best < 0)
		{
			break;
		}
		used[best] = 1;
		out[got++] = c[best].slot;
	}
	return got;
}

/* ------------------------------------------------------------------ */
/* Movement                                                           */
/* ------------------------------------------------------------------ */

int vg_ZM_JumpVelocity(int stockVelocity, int pct)
{
	int v = stockVelocity * pct / 100;

	return v < 1 ? 1 : v;
}

int vg_ZM_ScaleSpeed(int speed, int pct)
{
	return speed * pct / 100;
}

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

void vg_ZM_Reset(vg_zm_round_t *r)
{
	memset(r, 0, sizeof(*r));
	r->phase  = VG_ZM_PH_OFF;
	r->winner = VG_ZM_WIN_NONE;
}

static int vg_ZM_ToPrep(vg_zm_round_t *r, const vg_zm_in_t *in)
{
	r->phase    = VG_ZM_PH_PREP;
	r->phaseEnd = in->now + (in->prepMs > 0 ? in->prepMs : 0);
	return VG_ZM_EV_PREP;
}

static int vg_ZM_ToWait(vg_zm_round_t *r)
{
	r->phase    = VG_ZM_PH_WAIT;
	r->phaseEnd = 0;
	return VG_ZM_EV_WAIT;
}

int vg_ZM_EndNow(vg_zm_round_t *r, int now, int endMs, int winner, int reason)
{
	if (r->phase != VG_ZM_PH_PLAY)
	{
		return 0;
	}
	r->phase    = VG_ZM_PH_END;
	r->phaseEnd = now + (endMs > 0 ? endMs : 0);
	r->winner   = winner;
	r->reason   = reason;
	return VG_ZM_EV_ROUND_END;
}

int vg_ZM_Step(vg_zm_round_t *r, const vg_zm_in_t *in)
{
	int ev  = 0;
	int min = in->minPlayers < 2 ? 2 : in->minPlayers;

	if (!in->active)
	{
		/* Deselected, warmup, intermission: the round is forgotten (the
		 * round counter and the map-end flag stay for this map). The
		 * glue puts everybody back on his old team on STOP. */
		if (r->phase != VG_ZM_PH_OFF)
		{
			r->phase    = VG_ZM_PH_OFF;
			r->phaseEnd = 0;
			ev         |= VG_ZM_EV_STOP;
		}
		return ev;
	}

	if (r->phase == VG_ZM_PH_OFF)
	{
		ev |= VG_ZM_EV_BEGIN;
		ev |= vg_ZM_ToWait(r);
	}

	switch (r->phase)
	{
	case VG_ZM_PH_WAIT:
		if (in->players >= min)
		{
			ev |= vg_ZM_ToPrep(r, in);
		}
		break;
	case VG_ZM_PH_PREP:
		if (in->players < min)
		{
			ev |= vg_ZM_ToWait(r);
		}
		else if (in->now >= r->phaseEnd)
		{
			r->phase     = VG_ZM_PH_PLAY;
			r->phaseEnd  = in->playMs > 0 ? in->now + in->playMs : 0;   /* 0 = open clock */
			r->round++;
			r->winner    = VG_ZM_WIN_NONE;
			r->reason    = VG_ZM_R_NONE;
			r->lastHuman = 0;
			r->maxHumans = 0;
			/* The counts of this frame were taken before the pick: no
			 * REPICK until the moves had time to show up. */
			r->repickAt  = in->now + VG_ZM_REPICK_MS;
			ev          |= VG_ZM_EV_ROUND_START;
		}
		break;
	case VG_ZM_PH_PLAY:
		if (in->humans > r->maxHumans)
		{
			r->maxHumans = in->humans;
		}
		if (in->players < min)
		{
			/* Everyone else left: the round is void, nobody wins it. */
			ev |= vg_ZM_EndNow(r, in->now, in->endMs, VG_ZM_WIN_NONE, VG_ZM_R_ABORT);
		}
		else if (in->humans <= 0)
		{
			/* The last human turned. Without any zombie either (both
			 * sides left in one frame) there is nobody to credit. */
			ev |= vg_ZM_EndNow(r, in->now, in->endMs, in->zombies > 0 ? VG_ZM_WIN_ZOMBIES : VG_ZM_WIN_NONE,
			                   in->zombies > 0 ? VG_ZM_R_ALLINFECTED : VG_ZM_R_ABORT);
		}
		else if (r->phaseEnd > 0 && in->now >= r->phaseEnd)
		{
			ev |= vg_ZM_EndNow(r, in->now, in->endMs, VG_ZM_WIN_HUMANS, VG_ZM_R_TIME);
		}
		else
		{
			if (in->zombies <= 0 && in->now >= r->repickAt)
			{
				/* Every zombie left the game or the team: the round goes
				 * on with a new patient zero instead of a free win. */
				r->repickAt = in->now + VG_ZM_REPICK_MS;
				ev         |= VG_ZM_EV_REPICK;
			}
			if (in->humans == 1 && !r->lastHuman && r->maxHumans >= 2)
			{
				/* Only when there was someone to lose: a 1-human round
				 * starts with its "last human" already. */
				r->lastHuman = 1;
				ev          |= VG_ZM_EV_LASTHUMAN;
			}
		}
		break;
	case VG_ZM_PH_END:
		if (in->now < r->phaseEnd || r->mapEnded)
		{
			break;
		}
		/* "Rounds started" like the framework's "round N of M": an
		 * aborted round was still started. */
		if (in->maxRounds > 0 && r->round >= in->maxRounds)
		{
			r->mapEnded = 1;
			ev         |= VG_ZM_EV_MAPEND;
		}
		else if (in->players >= min)
		{
			ev |= vg_ZM_ToPrep(r, in);
		}
		else
		{
			ev |= vg_ZM_ToWait(r);
		}
		break;
	default:
		break;
	}
	return ev;
}

const char *vg_ZM_WinWord(int winner)
{
	switch (winner)
	{
	case VG_ZM_WIN_ZOMBIES: return "zombies";
	case VG_ZM_WIN_HUMANS:  return "humans";
	default:                return "none";
	}
}

const char *vg_ZM_ReasonWord(int reason)
{
	switch (reason)
	{
	case VG_ZM_R_ALLINFECTED: return "allinfected";
	case VG_ZM_R_TIME:        return "time";
	case VG_ZM_R_MAPTIME:     return "maptime";
	case VG_ZM_R_ABORT:       return "abort";
	default:                  return "none";
	}
}

/* ------------------------------------------------------------------ */
/* Configstring                                                       */
/* ------------------------------------------------------------------ */

/** Append a decimal integer (may be negative) to out at *n; 0 when it does not fit. */
static int vg_ZM_PutInt(char *out, int size, int *n, int v)
{
	char tmp[12];
	int  len = 0, neg = v < 0, i;
	unsigned int u = neg ? (unsigned int)(-(v + 1)) + 1u : (unsigned int)v;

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

int vg_ZM_PackCS(char *out, int size, const vg_zm_cs_t *s)
{
	int vals[7], i, n = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || (s->team != VG_ZM_TEAM_AXIS && s->team != VG_ZM_TEAM_ALLIES)
	    || s->humans < 0 || s->humans > VG_ZM_MAX_SLOTS || s->zombies < 0 || s->zombies > VG_ZM_MAX_SLOTS
	    || s->total < 0 || s->total > VG_ZM_MAX_SLOTS || s->last < -1 || s->last >= VG_ZM_MAX_SLOTS
	    || s->jump < 0 || s->jump > 9999 || (s->tint != 0 && s->tint != 1))
	{
		return 0;
	}
	vals[0] = s->team;
	vals[1] = s->humans;
	vals[2] = s->zombies;
	vals[3] = s->total;
	vals[4] = s->last;
	vals[5] = s->jump;
	vals[6] = s->tint;
	for (i = 0; i < 7; i++)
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
		if (!vg_ZM_PutInt(out, size, &n, vals[i]))
		{
			out[0] = '\0';
			return 0;
		}
	}
	return n;
}

int vg_ZM_UnpackCS(const char *in, vg_zm_cs_t *s)
{
	int        vals[7], i;
	const char *p = in;

	memset(s, 0, sizeof(*s));
	s->last = -1;
	if (!in || !in[0])
	{
		return 0;
	}
	for (i = 0; i < 7; i++)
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
	s->team    = vals[0];
	s->humans  = vals[1];
	s->zombies = vals[2];
	s->total   = vals[3];
	s->last    = vals[4];
	s->jump    = vals[5];
	s->tint    = vals[6];
	if ((s->team != VG_ZM_TEAM_AXIS && s->team != VG_ZM_TEAM_ALLIES)
	    || s->humans < 0 || s->humans > VG_ZM_MAX_SLOTS || s->zombies < 0 || s->zombies > VG_ZM_MAX_SLOTS
	    || s->total < 0 || s->total > VG_ZM_MAX_SLOTS || s->last < -1 || s->last >= VG_ZM_MAX_SLOTS
	    || s->jump < 0 || (s->tint != 0 && s->tint != 1))
	{
		goto bad;
	}
	return 1;

bad:
	memset(s, 0, sizeof(*s));
	s->last = -1;
	return 0;
}

int vg_ZM_PmJump(const char *packed, int team)
{
	vg_zm_cs_t s;

	if (!vg_ZM_UnpackCS(packed, &s) || s.jump <= 0 || team != s.team)
	{
		return 0;
	}
	return s.jump;
}
