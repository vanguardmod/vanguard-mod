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
 * bg_vg_freezetag.c — SDK-free Freeze Tag rules, see bg_vg_freezetag.h
 * for the why. C90 and only <string.h>: qagame and cgame compile it,
 * and tests/freezetag/ builds it with -std=c90 -pedantic -Werror. The
 * round machine itself is Last Man Standing's (bg_vg_lms.c), not
 * repeated here.
 */

#include <string.h>

#include "bg_vg_freezetag.h"
#include "bg_vg_lms.h"

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/*
 * Defaults = the concept's recommended defaults, approved by the owner
 * on 2026-12-13 (full-reset rounds, auto-thaw 90 s, sudden death 60 s,
 * syringe boost +50 %, objectives off). Why the numbers:
 *   - 3 s / 100 units thaw: between the classic 2 s / 100 u and the
 *     ~3 s of later games; ET moves slower than Quake, so the longer end;
 *   - +50 % per extra thawer, max 3, 33 %/s decay: a team push is
 *     rewarded, a short step away does not lose the whole bar;
 *   - auto-thaw 90 s: nobody is a hostage for a whole round;
 *   - 300 s round, last 60 s sudden death, clock winner = more standing:
 *     every round ends, and the better team wins a clock end;
 *   - best of 9 (first to 5), 8 s countdown, 6 s banner: in line with
 *     LMS / OITC, so a server that rotates the modes feels the same;
 *   - XP thaw 3 / win 10 / survive 5: in line with LMS (2 / 10 / 5);
 *   - mines off (the cheapest thaw-bait trap), strikes on (visible).
 * Ranges: the cvar table of the concept. thawtime >= 250 also keeps
 * vg_FT_Full away from 0 (no division by zero anywhere).
 */
static const vg_ft_setting_def_t s_vg_ft_settings[VG_FT_NUM_SETTINGS] =
{
	/* Rounds and map. */
	{ "vg_mode_ft_rounds",       "9",     0, 100   },
	{ "vg_mode_ft_wins",         "5",     0, 100   },
	{ "vg_mode_ft_roundtime",    "300",   0, 3600  },
	{ "vg_mode_ft_suddendeath",  "60",    0, 600   },
	{ "vg_mode_ft_timewin",      "1",     0, 1     },
	{ "vg_mode_ft_preptime",     "8",     3, 60    },
	{ "vg_mode_ft_endtime",      "6",     3, 60    },
	{ "vg_mode_ft_minplayers",   "2",     2, 64    },
	/* Map clock (bg_vg_mode.h "Map clock"): -1 = the map's own
	 * timelimit, the framework convention; admins opt in to 0 / N. */
	{ "vg_mode_ft_maptime",      "-1",   -1, 1440  },
	/* Thawing. */
	{ "vg_mode_ft_thawtime",     "3000",  250, 30000 },
	{ "vg_mode_ft_thawradius",   "100",   32,  512   },
	{ "vg_mode_ft_thawsight",    "1",     0,   1     },
	{ "vg_mode_ft_thawstack",    "50",    0,   200   },
	{ "vg_mode_ft_thawmax",      "3",     1,   8     },
	{ "vg_mode_ft_thawdecay",    "33",    0,   500   },
	{ "vg_mode_ft_autothaw",     "90",    0,   600   },
	{ "vg_mode_ft_thawhealth",   "100",   1,   100   },
	{ "vg_mode_ft_thawprotect",  "2",     0,   10    },
	{ "vg_mode_ft_thawspot",     "0",     0,   1     },
	{ "vg_mode_ft_syringe",      "2",     0,   2     },
	{ "vg_mode_ft_syringeboost", "50",    1,   100   },
	/* Frozen players. */
	{ "vg_mode_ft_hazard",       "0",     0,   1     },
	{ "vg_mode_ft_hazarddelay",  "3",     0,   30    },
	{ "vg_mode_ft_frozenview",   "1",     0,   2     },
	{ "vg_mode_ft_latejoin",     "0",     0,   1     },
	/* Combat, loadout, XP, look. */
	{ "vg_mode_ft_mines",        "0",     0,   1     },
	{ "vg_mode_ft_airstrikes",   "1",     0,   1     },
	{ "vg_mode_ft_teamdamage",   "-1",   -1,   1     },
	{ "vg_mode_ft_cleanup",      "1",     0,   1     },
	{ "vg_mode_ft_xp_thaw",      "3",     0,   100   },
	{ "vg_mode_ft_xp_win",       "10",    0,   100   },
	{ "vg_mode_ft_xp_survive",   "5",     0,   100   },
	{ "vg_mode_ft_tint",         "1",     0,   1     },
	{ "vg_mode_ft_markers",      "1",     0,   1     }
};

const vg_ft_setting_def_t *vg_FT_Setting(int i)
{
	return (i >= 0 && i < VG_FT_NUM_SETTINGS) ? &s_vg_ft_settings[i] : NULL;
}

int vg_FT_Clamp(int i, int value)
{
	const vg_ft_setting_def_t *d = vg_FT_Setting(i);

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
/* Player states                                                      */
/* ------------------------------------------------------------------ */

char vg_FT_StateChar(int st)
{
	switch (st)
	{
	case VG_FT_ST_ALIVE:  return VG_FT_CH_ALIVE;
	case VG_FT_ST_FROZEN: return VG_FT_CH_FROZEN;
	case VG_FT_ST_OUT:    return VG_FT_CH_OUT;
	default:              return VG_FT_CH_NONE;
	}
}

int vg_FT_CharState(int c)
{
	switch (c)
	{
	case VG_FT_CH_NONE:   return VG_FT_ST_NONE;
	case VG_FT_CH_ALIVE:  return VG_FT_ST_ALIVE;
	case VG_FT_CH_FROZEN: return VG_FT_ST_FROZEN;
	case VG_FT_CH_OUT:    return VG_FT_ST_OUT;
	default:              return -1;
	}
}

const char *vg_FT_HowWord(int how)
{
	switch (how)
	{
	case VG_FT_HOW_TEAM:    return "team";
	case VG_FT_HOW_SYRINGE: return "syringe";
	case VG_FT_HOW_AUTO:    return "auto";
	case VG_FT_HOW_HAZARD:  return "hazard";
	case VG_FT_HOW_ADMIN:   return "admin";
	default:                return "none";
	}
}

/* ------------------------------------------------------------------ */
/* Thaw maths                                                         */
/* ------------------------------------------------------------------ */

int vg_FT_Full(int thawtime)
{
	/* Clamped here too, so a caller that passes a raw cvar value can
	 * never get a 0 (division) or an overflowing bar. */
	return vg_FT_Clamp(VG_FT_THAWTIME, thawtime) * 100;
}

int vg_FT_ThawFactor(int n, int stack, int thawmax)
{
	if (n <= 0)
	{
		return 0;
	}
	thawmax = vg_FT_Clamp(VG_FT_THAWMAX, thawmax);
	stack   = vg_FT_Clamp(VG_FT_THAWSTACK, stack);
	if (n > thawmax)
	{
		n = thawmax;
	}
	return 100 + (n - 1) * stack;
}

int vg_FT_ThawStep(int p, int dtMs, int n, int thawtime, int stack, int thawmax, int decay)
{
	int full = vg_FT_Full(thawtime);
	int tt   = full / 100;   /* the clamped thaw time */

	if (dtMs < 0)
	{
		dtMs = 0;
	}
	if (dtMs > VG_FT_MAX_DT)
	{
		dtMs = VG_FT_MAX_DT;   /* a hitch must not jump the bar */
	}
	if (n > 0)
	{
		p += dtMs * vg_FT_ThawFactor(n, stack, thawmax);
	}
	else
	{
		decay = vg_FT_Clamp(VG_FT_THAWDECAY, decay);
		/* decay % of FULL per second = decay/100 * tt*100 / 1000 per ms
		 * = decay * tt / 1000 per ms; ordered so every product stays
		 * small: (dt * decay) <= 125 000, * (tt / 100) <= 300. The
		 * division by 10 last keeps the precision (tt is a multiple of
		 * nothing in particular, so tt % 100 is lost: at most 0.99 % of
		 * a second's decay, invisible on a bar). */
		p -= (dtMs * decay) * (tt / 100) / 10;
	}
	if (p < 0)
	{
		p = 0;
	}
	if (p > full)
	{
		p = full;   /* also re-clamps after thawtime changed mid-round */
	}
	return p;
}

int vg_FT_ThawDone(int p, int thawtime)
{
	return p >= vg_FT_Full(thawtime);
}

int vg_FT_ThawShown(int p, int thawtime)
{
	int full = vg_FT_Full(thawtime);

	if (p <= 0)
	{
		return 0;
	}
	if (p >= full)
	{
		return VG_FT_SHOWN_FULL;
	}
	/* p * 1000 / full = p * 10 / thawtime; p < 3 000 000 so p * 10 fits. */
	return p * 10 / (full / 100);
}

int vg_FT_Syringe(int syringe, int sudden, int *p, int thawtime, int boost)
{
	int full = vg_FT_Full(thawtime);

	if (!p)
	{
		return VG_FT_SYR_REFUSE;
	}
	/* Sudden death: nothing thaws any more, the jab included. */
	if (sudden || syringe <= VG_FT_SYRINGE_OFF || syringe > VG_FT_SYRINGE_BOOST)
	{
		return VG_FT_SYR_REFUSE;
	}
	if (syringe == VG_FT_SYRINGE_INSTANT)
	{
		*p = full;
		return VG_FT_SYR_THAW;
	}
	boost = vg_FT_Clamp(VG_FT_SYRINGEBOOST, boost);
	if (*p < 0)
	{
		*p = 0;
	}
	/* boost % of FULL = (thawtime * 100) * boost / 100 = thawtime * boost. */
	*p += (full / 100) * boost;
	if (*p >= full)
	{
		*p = full;
		return VG_FT_SYR_THAW;
	}
	return VG_FT_SYR_BOOST;
}

/* ------------------------------------------------------------------ */
/* Timing                                                             */
/* ------------------------------------------------------------------ */

int vg_FT_SuddenDeathAt(int roundStart, int roundtimeS, int suddendeathS)
{
	int at;

	roundtimeS   = vg_FT_Clamp(VG_FT_ROUNDTIME, roundtimeS);
	suddendeathS = vg_FT_Clamp(VG_FT_SUDDENDEATH, suddendeathS);
	if (roundtimeS <= 0 || suddendeathS <= 0)
	{
		return 0;   /* no round clock, or no sudden death: never */
	}
	if (suddendeathS >= roundtimeS)
	{
		at = roundStart;   /* the whole round is sudden death */
	}
	else
	{
		at = roundStart + (roundtimeS - suddendeathS) * 1000;
	}
	return at > 0 ? at : 1;   /* 0 means "none" in the configstring */
}

int vg_FT_InSuddenDeath(int sdAt, int now)
{
	return sdAt > 0 && now >= sdAt;
}

int vg_FT_AutoThawDue(int frozenAt, int now, int autothawS, int sudden)
{
	autothawS = vg_FT_Clamp(VG_FT_AUTOTHAW, autothawS);
	if (autothawS <= 0 || sudden)
	{
		return 0;
	}
	return now - frozenAt >= autothawS * 1000;
}

int vg_FT_AutoThawLeft(int frozenAt, int now, int autothawS, int sudden)
{
	int left;

	autothawS = vg_FT_Clamp(VG_FT_AUTOTHAW, autothawS);
	if (autothawS <= 0 || sudden)
	{
		return 0;
	}
	left = frozenAt + autothawS * 1000 - now;
	if (left <= 0)
	{
		return 0;
	}
	return (left + 999) / 1000;   /* rounded up: "0:01" until it fires */
}

int vg_FT_HazardDue(int hazardAt, int now, int delayS)
{
	delayS = vg_FT_Clamp(VG_FT_HAZARDDELAY, delayS);
	return hazardAt > 0 && now - hazardAt >= delayS * 1000;
}

/* ------------------------------------------------------------------ */
/* Round and map decisions                                            */
/* ------------------------------------------------------------------ */

int vg_FT_TimeWinner(int timewin, int axisStanding, int alliesStanding)
{
	if (!timewin)
	{
		return VG_LMS_WIN_DRAW;
	}
	/* The team variant's clock rule is exactly "more players left wins,
	 * equal = draw": reuse it, do not copy it. */
	return vg_LMS_TimeWinner(1, axisStanding, alliesStanding);
}

int vg_FT_WinsReached(int wins, int axisWins, int alliesWins)
{
	return wins > 0 && (axisWins >= wins || alliesWins >= wins);
}

int vg_FT_MaxRounds(int rounds, int wins, int axisWins, int alliesWins, int round)
{
	if (vg_FT_WinsReached(wins, axisWins, alliesWins) && round > 0)
	{
		/* vg_LMS_Step emits MAPEND after END once round >= maxRounds. */
		return round;
	}
	return rounds > 0 ? rounds : 0;
}

int vg_FT_ClampLethal(int health, int take, int gibHealth)
{
	if (take <= 0 || health <= 0)
	{
		return take;   /* no damage, or not a standing player: not ours */
	}
	/* Leaves a body anyway: neither the gib line nor the stock "more
	 * than 190 at once" gib rule (g_combat.c, applied after the health
	 * is taken, whatever the health was): the stock value stays. */
	if (take <= VG_FT_STOCK_GIB_TAKE && health - take > gibHealth)
	{
		return take;
	}
	/* A hit that would gib: exactly lethal, health ends at 0 (a body,
	 * frozen). Never more than 190, so a player with more health than
	 * that (a fun feature's bonus) survives it with the rest. */
	return health < VG_FT_STOCK_GIB_TAKE ? health : VG_FT_STOCK_GIB_TAKE;
}

/* ------------------------------------------------------------------ */
/* playerState helpers                                                */
/* ------------------------------------------------------------------ */

int vg_FT_StatFrozen(int shown)
{
	if (shown < 0)
	{
		return 0;
	}
	return shown > VG_FT_SHOWN_FULL ? VG_FT_SHOWN_FULL : shown;
}

int vg_FT_StatThawer(int shown)
{
	return -vg_FT_StatFrozen(shown);
}

int vg_FT_AuxThawTarget(int slot)
{
	return (slot >= 0 && slot < VG_FT_MAX_SLOTS) ? slot + 1 : 0;
}

int vg_FT_AuxTargetSlot(int aux)
{
	return (aux >= 1 && aux <= VG_FT_MAX_SLOTS) ? aux - 1 : -1;
}

/* ------------------------------------------------------------------ */
/* Configstring                                                       */
/* ------------------------------------------------------------------ */

#define VG_FT_CS_N 7   /* the integers before the slot string */

const char *vg_FT_ReasonWord(int reason)
{
	switch (reason)
	{
	case VG_FT_R_FROZEN:  return "frozen";
	case VG_FT_R_WIPED:   return "wiped";
	case VG_FT_R_TIME:    return "time";
	case VG_FT_R_MAPTIME: return "maptime";
	case VG_FT_R_ABORT:   return "abort";
	default:              return "none";
	}
}

/** Append a non-negative decimal integer to out at *n; 0 when it does not fit. */
static int vg_FT_PutInt(char *out, int size, int *n, int v)
{
	char tmp[12];
	int  len = 0, i;

	if (v < 0)
	{
		return 0;   /* every field of "vgf" is >= 0 */
	}
	do
	{
		tmp[len++] = (char)('0' + v % 10);
		v         /= 10;
	}
	while (v && len < 11);
	if (*n + len + 1 >= size)
	{
		return 0;
	}
	for (i = len - 1; i >= 0; i--)
	{
		out[(*n)++] = tmp[i];
	}
	out[*n] = '\0';
	return 1;
}

/** The range rule shared by pack and unpack: 1 when every field is sane. */
static int vg_FT_CSValid(const vg_ft_cs_t *s)
{
	int i;

	if (!(s->axisStanding >= 0 && s->axisStanding <= s->axisTotal && s->axisTotal <= VG_FT_MAX_SLOTS
	      && s->alliesStanding >= 0 && s->alliesStanding <= s->alliesTotal && s->alliesTotal <= VG_FT_MAX_SLOTS
	      && s->suddenDeathAt >= 0
	      && s->flags >= 0 && s->flags <= VG_FT_CSF_ALL
	      && VG_FT_CSF_SYRINGE(s->flags) <= VG_FT_SYRINGE_BOOST
	      && VG_FT_CSF_VIEW(s->flags) <= 2
	      && s->reason >= VG_FT_R_NONE && s->reason <= VG_FT_R_ABORT
	      && s->n >= 0 && s->n <= VG_FT_MAX_SLOTS))
	{
		return 0;
	}
	for (i = 0; i < s->n; i++)
	{
		if (s->st[i] < VG_FT_ST_NONE || s->st[i] > VG_FT_ST_OUT)
		{
			return 0;
		}
	}
	return 1;
}

int vg_FT_PackCS(char *out, int size, const vg_ft_cs_t *s)
{
	int vals[VG_FT_CS_N], i, n = 0, slots;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || !vg_FT_CSValid(s))
	{
		return 0;
	}
	vals[0] = s->axisStanding;
	vals[1] = s->axisTotal;
	vals[2] = s->alliesStanding;
	vals[3] = s->alliesTotal;
	vals[4] = s->suddenDeathAt;
	vals[5] = s->flags;
	vals[6] = s->reason;
	for (i = 0; i < VG_FT_CS_N; i++)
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
		if (!vg_FT_PutInt(out, size, &n, vals[i]))
		{
			out[0] = '\0';
			return 0;
		}
	}
	/* The slot string, at least one character (a lone '-' when nobody
	 * is in a round), so the unpacker always sees eight fields. */
	slots = s->n > 0 ? s->n : 1;
	if (n + 1 + slots + 1 > size)
	{
		out[0] = '\0';
		return 0;
	}
	out[n++] = ' ';
	for (i = 0; i < slots; i++)
	{
		out[n++] = i < s->n ? vg_FT_StateChar(s->st[i]) : VG_FT_CH_NONE;
	}
	out[n] = '\0';
	return n;
}

int vg_FT_UnpackCS(const char *in, vg_ft_cs_t *s)
{
	int        vals[VG_FT_CS_N], i, len;
	const char *p = in;

	if (!s)
	{
		return 0;
	}
	memset(s, 0, sizeof(*s));
	if (!in || !in[0])
	{
		return 0;
	}
	for (i = 0; i < VG_FT_CS_N; i++)
	{
		int digits = 0, v = 0;

		if (i > 0)
		{
			if (*p != ' ')
			{
				goto bad;
			}
			p++;
		}
		while (*p >= '0' && *p <= '9')
		{
			/* sdAt is a level time (up to 10 digits); 9 digits keep v
			 * below 2^31 and still cover 11.5 days of map time. */
			if (++digits > 9)
			{
				goto bad;
			}
			v = v * 10 + (*p - '0');
			p++;
		}
		if (!digits)
		{
			goto bad;   /* also rejects a '-' sign: no field is negative */
		}
		vals[i] = v;
	}
	if (*p != ' ')
	{
		goto bad;
	}
	p++;
	len = (int)strlen(p);
	if (len < 1 || len > VG_FT_MAX_SLOTS)
	{
		goto bad;
	}
	for (i = 0; i < len; i++)
	{
		int st = vg_FT_CharState((unsigned char)p[i]);

		if (st < 0)
		{
			goto bad;
		}
		s->st[i] = st;
	}
	s->n              = len;
	s->axisStanding   = vals[0];
	s->axisTotal      = vals[1];
	s->alliesStanding = vals[2];
	s->alliesTotal    = vals[3];
	s->suddenDeathAt  = vals[4];
	s->flags          = vals[5];
	s->reason         = vals[6];
	if (!vg_FT_CSValid(s))
	{
		goto bad;
	}
	return 1;

bad:
	memset(s, 0, sizeof(*s));
	return 0;
}

int vg_FT_CSState(const vg_ft_cs_t *s, int slot)
{
	return (s && slot >= 0 && slot < s->n) ? s->st[slot] : VG_FT_ST_NONE;
}
