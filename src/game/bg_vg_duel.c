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
 * bg_vg_duel.c — SDK-free 1v1 Duel rules, see bg_vg_duel.h for the why.
 * C90 and only <string.h>: qagame and cgame compile it, and tests/duel/
 * builds it with -std=c90 -pedantic -Werror.
 */

#include <string.h>

#include "bg_vg_duel.h"

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/*
 * Defaults:
 *   - first to 5: a match of 5-9 rounds, a few minutes per pair, so a
 *     queue of 4-6 players gets a turn regularly;
 *   - winner stays: the "king of the hill" everybody knows from 1v1
 *     servers; vg_mode_duel_rotation 1 for strictly fair turns;
 *   - 3 s countdown: enough to see the opponent's name, short enough to
 *     keep the pace;
 *   - 2 minute round clock, after it the healthier one wins: two
 *     careful players cannot stall the queue;
 *   - spawn pair at most 3000 units apart: on the stock maps that keeps
 *     the duelists a short run apart instead of at the two ends of the
 *     map.
 */
static const vg_du_setting_def_t s_vg_du_settings[VG_DU_NUM_SETTINGS] =
{
	{ "vg_mode_duel_wins",      "5",    1, 50    },
	{ "vg_mode_duel_rotation",  "0",    0, 1     },
	{ "vg_mode_duel_countdown", "3",    1, 15    },
	{ "vg_mode_duel_roundtime", "120",  0, 1800  },
	{ "vg_mode_duel_endtime",   "3",    1, 30    },
	{ "vg_mode_duel_matchend",  "6",    2, 60    },
	{ "vg_mode_duel_matches",   "0",    0, 100   },
	{ "vg_mode_duel_spawndist", "3000", 0, 20000 },
	{ "vg_mode_duel_xp_round",  "3",    0, 100   },
	{ "vg_mode_duel_xp_match",  "15",   0, 100   },
	/* v0.22.0 map clock (bg_vg_mode.h "Map clock"): -1 = the map's own
	 * timelimit, the behaviour before; servers opt in to 0 / N. Appended
	 * last so every older index (and the docs order) stays. */
	{ "vg_mode_duel_maptime", "-1", -1, 1440 }
};

const vg_du_setting_def_t *vg_DU_Setting(int i)
{
	return (i >= 0 && i < VG_DU_NUM_SETTINGS) ? &s_vg_du_settings[i] : NULL;
}

int vg_DU_Clamp(int i, int value)
{
	const vg_du_setting_def_t *d = vg_DU_Setting(i);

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
/* Queue                                                              */
/* ------------------------------------------------------------------ */

void vg_DU_QClear(vg_du_queue_t *q)
{
	memset(q, 0, sizeof(*q));
}

int vg_DU_QPos(const vg_du_queue_t *q, int slot)
{
	int i;

	for (i = 0; i < q->n; i++)
	{
		if (q->slot[i] == slot)
		{
			return i + 1;
		}
	}
	return 0;
}

int vg_DU_QAdd(vg_du_queue_t *q, int slot)
{
	int pos;

	if (slot < 0 || slot >= VG_DU_MAX_SLOTS)
	{
		return 0;
	}
	/* Idempotent: Omni-bot repeats a refused "team" command, and every
	 * repeat must not push the bot further back (or twice into the queue). */
	pos = vg_DU_QPos(q, slot);
	if (pos)
	{
		return pos;
	}
	if (q->n >= VG_DU_MAX_SLOTS)
	{
		return 0;
	}
	q->slot[q->n++] = slot;
	return q->n;
}

int vg_DU_QRemove(vg_du_queue_t *q, int slot)
{
	int pos = vg_DU_QPos(q, slot), i;

	if (!pos)
	{
		return 0;
	}
	for (i = pos - 1; i < q->n - 1; i++)
	{
		q->slot[i] = q->slot[i + 1];
	}
	q->n--;
	return 1;
}

int vg_DU_QPop(vg_du_queue_t *q)
{
	int s;

	if (q->n <= 0)
	{
		return -1;
	}
	s = q->slot[0];
	vg_DU_QRemove(q, s);
	return s;
}

/* ------------------------------------------------------------------ */
/* Pair and match                                                     */
/* ------------------------------------------------------------------ */

int vg_DU_FillPair(vg_du_pair_t *p, vg_du_queue_t *q)
{
	int filled = 0;

	if (p->a < 0 && q->n > 0)
	{
		p->a  = vg_DU_QPop(q);
		p->sa = 0;
		p->sb = 0;   /* a new opponent: the stayer starts at 0 as well */
		filled++;
	}
	if (p->b < 0 && q->n > 0)
	{
		p->b  = vg_DU_QPop(q);
		p->sa = 0;
		p->sb = 0;
		filled++;
	}
	return filled;
}

int vg_DU_RoundWin(vg_du_pair_t *p, int slot, int wins)
{
	if (wins < 1)
	{
		wins = 1;
	}
	if (slot >= 0 && slot == p->a)
	{
		p->sa++;
		return p->sa >= wins ? 1 : 0;
	}
	if (slot >= 0 && slot == p->b)
	{
		p->sb++;
		return p->sb >= wins ? 1 : 0;
	}
	return -1;
}

void vg_DU_Rotate(vg_du_pair_t *p, vg_du_queue_t *q, int winner, int rotation, int loserGone)
{
	int loser;

	p->sa = 0;
	p->sb = 0;
	if (winner < 0 || (winner != p->a && winner != p->b))
	{
		/* No winner (both left, aborted): whoever is still in the pair
		 * stays and gets a new opponent. */
		return;
	}
	loser = winner == p->a ? p->b : p->a;
	if (q->n <= 0)
	{
		/* Nobody waiting: the same two play the next match. A loser who
		 * left the game is simply gone. */
		if (loserGone)
		{
			if (loser == p->a)
			{
				p->a = -1;
			}
			else
			{
				p->b = -1;
			}
		}
		return;
	}
	if (rotation == VG_DU_ROT_BOTH)
	{
		/* Both to the back, the winner first: he gets the earlier turn
		 * of the two, a small reward that keeps the rotation fair. */
		vg_DU_QAdd(q, winner);
		if (!loserGone && loser >= 0)
		{
			vg_DU_QAdd(q, loser);
		}
		p->a = -1;
		p->b = -1;
		return;
	}
	/* Winner stays on his side, the loser queues up again. */
	if (!loserGone && loser >= 0)
	{
		vg_DU_QAdd(q, loser);
	}
	if (loser == p->a)
	{
		p->a = -1;
	}
	else
	{
		p->b = -1;
	}
}

int vg_DU_TimeWinner(int healthA, int maxA, int healthB, int maxB)
{
	long pa, pb;

	if (maxA <= 0)
	{
		maxA = 100;
	}
	if (maxB <= 0)
	{
		maxB = 100;
	}
	if (healthA < 0)
	{
		healthA = 0;
	}
	if (healthB < 0)
	{
		healthB = 0;
	}
	/* Cross-multiplied: no rounding, no floats (C90, both modules). */
	pa = (long)healthA * (long)maxB;
	pb = (long)healthB * (long)maxA;
	if (pa > pb)
	{
		return 1;
	}
	if (pb > pa)
	{
		return 2;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Spawn points                                                       */
/* ------------------------------------------------------------------ */

/** Parse one float in C90 without strtod's locale (no ',' decimals): [-]d[.d]. */
static int vg_DU_ParseFloat(const char **pp, float *out)
{
	const char *p   = *pp;
	int        neg  = 0, digits = 0;
	float      v    = 0.f, frac = 0.1f;

	if (*p == '-')
	{
		neg = 1;
		p++;
	}
	while (*p >= '0' && *p <= '9')
	{
		if (++digits > 7)
		{
			return 0;   /* world coordinates are below 1 000 000 */
		}
		v = v * 10.f + (float)(*p - '0');
		p++;
	}
	if (*p == '.')
	{
		p++;
		while (*p >= '0' && *p <= '9')
		{
			v    += frac * (float)(*p - '0');
			frac *= 0.1f;
			digits++;
			p++;
		}
	}
	if (!digits)
	{
		return 0;
	}
	*out = neg ? -v : v;
	*pp  = p;
	return 1;
}

int vg_DU_ParseSpawn(const char *s, float *out)
{
	const char *p = s;
	int        n  = 0;

	if (!s || !out)
	{
		return 0;
	}
	out[0] = out[1] = out[2] = out[3] = 0.f;
	while (*p && n < 4)
	{
		while (*p == ' ' || *p == '\t' || *p == ',' || *p == '+')
		{
			p++;
		}
		if (!*p)
		{
			break;
		}
		if (!vg_DU_ParseFloat(&p, &out[n]))
		{
			return 0;
		}
		n++;
		if (*p && *p != ' ' && *p != '\t' && *p != ',' && *p != '+')
		{
			return 0;
		}
	}
	while (*p == ' ' || *p == '\t')
	{
		p++;
	}
	/* x y z are needed; yaw is optional; nothing may follow. */
	return (n >= 3 && !*p) ? 1 : 0;
}

int vg_DU_PickSpawnPair(const float *ax, int nax, const float *al, int nal, float maxDist, int *outA, int *outB)
{
	int   i, j, haveIn = 0, haveAny = 0, inA = 0, inB = 0, anyA = 0, anyB = 0;
	float bestInD = 0.f, closeD = 0.f, lim2 = maxDist * maxDist;
	float min2 = VG_DU_MIN_SPAWN_DIST * VG_DU_MIN_SPAWN_DIST;

	if (!ax || !al || nax <= 0 || nal <= 0 || !outA || !outB)
	{
		return 0;
	}
	/* Squared distances: the order is the same and no sqrt is needed. */
	for (i = 0; i < nax; i++)
	{
		for (j = 0; j < nal; j++)
		{
			float dx = ax[i * 3] - al[j * 3];
			float dy = ax[i * 3 + 1] - al[j * 3 + 1];
			float dz = ax[i * 3 + 2] - al[j * 3 + 2];
			float d  = dx * dx + dy * dy + dz * dz;

			if (d < min2)
			{
				continue;   /* the same point or the same spawn area */
			}
			if (maxDist <= 0.f || d <= lim2)
			{
				if (!haveIn || d > bestInD)
				{
					haveIn  = 1;
					bestInD = d;
					inA     = i;
					inB     = j;
				}
			}
			if (!haveAny || d < closeD)
			{
				haveAny = 1;
				closeD  = d;
				anyA    = i;
				anyB    = j;
			}
		}
	}
	if (!haveAny)
	{
		return 0;
	}
	*outA = haveIn ? inA : anyA;
	*outB = haveIn ? inB : anyB;
	return haveIn ? 2 : 1;
}

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

void vg_DU_Reset(vg_du_round_t *r)
{
	memset(r, 0, sizeof(*r));
	r->phase = VG_DU_PH_OFF;
}

int vg_DU_EndRound(vg_du_round_t *r, int now, int bannerMs, int result, int reason, int matchOver)
{
	if (r->phase != VG_DU_PH_PLAY && r->phase != VG_DU_PH_PREP)
	{
		return 0;
	}
	r->phase     = VG_DU_PH_END;
	r->phaseEnd  = now + (bannerMs > 0 ? bannerMs : 0);
	r->result    = result;
	r->reason    = reason;
	r->matchOver = matchOver ? 1 : 0;
	if (r->matchOver)
	{
		r->matches++;
	}
	return VG_DU_EV_ROUND_END;
}

int vg_DU_Step(vg_du_round_t *r, const vg_du_in_t *in)
{
	int ev = 0;

	if (!in->active)
	{
		if (r->phase != VG_DU_PH_OFF)
		{
			r->phase    = VG_DU_PH_OFF;
			r->phaseEnd = 0;
			ev         |= VG_DU_EV_STOP;
		}
		return ev;
	}
	if (r->phase == VG_DU_PH_OFF)
	{
		r->phase    = VG_DU_PH_WAIT;
		r->phaseEnd = 0;
		ev         |= VG_DU_EV_BEGIN | VG_DU_EV_WAIT;
	}

	switch (r->phase)
	{
	case VG_DU_PH_WAIT:
		if (in->ready)
		{
			/* A new pair (or the same two after a match): round 1 of a
			 * new match. */
			r->phase     = VG_DU_PH_PREP;
			r->phaseEnd  = in->now + (in->prepMs > 0 ? in->prepMs : 0);
			r->round     = 0;
			r->matchOver = 0;
			ev          |= VG_DU_EV_PREP;
		}
		break;
	case VG_DU_PH_PREP:
		if (!in->ready)
		{
			/* A duelist left in the countdown (the glue already ended
			 * the match by forfeit when the other one is still there). */
			r->phase    = VG_DU_PH_WAIT;
			r->phaseEnd = 0;
			ev         |= VG_DU_EV_WAIT;
		}
		else if (in->now >= r->phaseEnd)
		{
			r->phase    = VG_DU_PH_PLAY;
			r->phaseEnd = in->playMs > 0 ? in->now + in->playMs : 0;
			r->round++;
			r->rounds++;
			r->result   = VG_DU_RES_NONE;
			r->reason   = VG_DU_R_NONE;
			ev         |= VG_DU_EV_ROUND_START;
		}
		break;
	case VG_DU_PH_PLAY:
		/* Kills, forfeits and the clock are decided by the glue (it knows
		 * health and who left) through vg_DU_EndRound; a pair that fell
		 * apart without that is cancelled here as the last resort. */
		if (!in->ready)
		{
			ev |= vg_DU_EndRound(r, in->now, in->endMs, VG_DU_RES_NONE, VG_DU_R_ABORT, 1);
		}
		break;
	case VG_DU_PH_END:
		if (in->now < r->phaseEnd || r->mapEnded)
		{
			break;
		}
		if (r->matchOver)
		{
			if (in->maxMatches > 0 && r->matches >= in->maxMatches)
			{
				r->mapEnded = 1;
				ev         |= VG_DU_EV_MAPEND;
				break;
			}
			/* The glue rotates on NEXT; WAIT starts the next match as soon
			 * as the new pair is complete (usually the next frame). */
			r->phase     = VG_DU_PH_WAIT;
			r->phaseEnd  = 0;
			r->matchOver = 0;
			ev          |= VG_DU_EV_NEXT | VG_DU_EV_WAIT;
		}
		else if (in->ready)
		{
			r->phase    = VG_DU_PH_PREP;
			r->phaseEnd = in->now + (in->prepMs > 0 ? in->prepMs : 0);
			ev         |= VG_DU_EV_PREP;
		}
		else
		{
			r->phase    = VG_DU_PH_WAIT;
			r->phaseEnd = 0;
			ev         |= VG_DU_EV_WAIT;
		}
		break;
	default:
		break;
	}
	return ev;
}

const char *vg_DU_ResultWord(int result)
{
	switch (result)
	{
	case VG_DU_RES_A:    return "a";
	case VG_DU_RES_B:    return "b";
	case VG_DU_RES_DRAW: return "draw";
	default:             return "none";
	}
}

const char *vg_DU_ReasonWord(int reason)
{
	switch (reason)
	{
	case VG_DU_R_KILL:    return "kill";
	case VG_DU_R_TIME:    return "time";
	case VG_DU_R_FORFEIT: return "forfeit";
	case VG_DU_R_MAPTIME: return "maptime";
	case VG_DU_R_ABORT:   return "abort";
	default:              return "none";
	}
}

/* ------------------------------------------------------------------ */
/* Configstring                                                       */
/* ------------------------------------------------------------------ */

#define VG_DU_CS_INTS 7

/** Append a decimal integer (may be negative) to out at *n; 0 when it does not fit. */
static int vg_DU_PutInt(char *out, int size, int *n, int v)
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

static int vg_DU_CSValid(const vg_du_cs_t *s)
{
	int i;

	if (s->a < -1 || s->a >= VG_DU_MAX_SLOTS || s->b < -1 || s->b >= VG_DU_MAX_SLOTS
	    || s->sa < 0 || s->sa > 99 || s->sb < 0 || s->sb > 99 || s->wins < 1 || s->wins > 99
	    || (s->over != 0 && s->over != 1) || s->qlen < 0 || s->qlen > VG_DU_MAX_SLOTS
	    || s->qn < 0 || s->qn > VG_DU_CS_QUEUE || s->qn > s->qlen)
	{
		return 0;
	}
	for (i = 0; i < s->qn; i++)
	{
		if (s->q[i] < 0 || s->q[i] >= VG_DU_MAX_SLOTS)
		{
			return 0;
		}
	}
	return 1;
}

int vg_DU_PackCS(char *out, int size, const vg_du_cs_t *s)
{
	static const char hex[] = "0123456789abcdef";
	int               vals[VG_DU_CS_INTS], i, n = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || !vg_DU_CSValid(s))
	{
		return 0;
	}
	vals[0] = s->a;
	vals[1] = s->b;
	vals[2] = s->sa;
	vals[3] = s->sb;
	vals[4] = s->wins;
	vals[5] = s->over;
	vals[6] = s->qlen;
	for (i = 0; i < VG_DU_CS_INTS; i++)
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
		if (!vg_DU_PutInt(out, size, &n, vals[i]))
		{
			out[0] = '\0';
			return 0;
		}
	}
	/* The queue: " -" or " " + 2 hex digits per slot. */
	if (n + 2 + (s->qn > 0 ? s->qn * 2 : 1) >= size)
	{
		out[0] = '\0';
		return 0;
	}
	out[n++] = ' ';
	if (s->qn <= 0)
	{
		out[n++] = '-';
	}
	for (i = 0; i < s->qn; i++)
	{
		out[n++] = hex[(s->q[i] >> 4) & 15];
		out[n++] = hex[s->q[i] & 15];
	}
	out[n] = '\0';
	return n;
}

/** One lower-case hex digit, -1 for anything else. */
static int vg_DU_Hex(char c)
{
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	if (c >= 'a' && c <= 'f')
	{
		return c - 'a' + 10;
	}
	return -1;
}

int vg_DU_UnpackCS(const char *in, vg_du_cs_t *s)
{
	int        vals[VG_DU_CS_INTS], i;
	const char *p = in;

	memset(s, 0, sizeof(*s));
	s->a    = -1;
	s->b    = -1;
	s->wins = 1;
	if (!in || !in[0])
	{
		return 0;
	}
	for (i = 0; i < VG_DU_CS_INTS; i++)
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
			if (++digits > 3)
			{
				goto bad;   /* no field has more than 3 digits */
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
	if (*p != ' ')
	{
		goto bad;
	}
	p++;
	s->a    = vals[0];
	s->b    = vals[1];
	s->sa   = vals[2];
	s->sb   = vals[3];
	s->wins = vals[4];
	s->over = vals[5];
	s->qlen = vals[6];
	s->qn   = 0;
	if (p[0] == '-' && !p[1])
	{
		p++;
	}
	else
	{
		while (*p)
		{
			int hi = vg_DU_Hex(p[0]), lo = hi >= 0 ? vg_DU_Hex(p[1]) : -1;

			if (hi < 0 || lo < 0 || s->qn >= VG_DU_CS_QUEUE)
			{
				goto bad;
			}
			s->q[s->qn++] = hi * 16 + lo;
			p            += 2;
		}
		if (!s->qn)
		{
			goto bad;   /* an empty queue is "-", never "" */
		}
	}
	if (!vg_DU_CSValid(s))
	{
		goto bad;
	}
	return 1;

bad:
	memset(s, 0, sizeof(*s));
	s->a    = -1;
	s->b    = -1;
	s->wins = 1;
	return 0;
}

int vg_DU_CSQueuePos(const vg_du_cs_t *s, int slot)
{
	int i;

	for (i = 0; i < s->qn; i++)
	{
		if (s->q[i] == slot)
		{
			return i + 1;
		}
	}
	return s->qlen > s->qn ? -1 : 0;
}
