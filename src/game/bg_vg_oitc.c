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
 * bg_vg_oitc.c — SDK-free One in the Chamber rules, see bg_vg_oitc.h
 * for the why. C90 and only <string.h>: qagame and cgame compile it,
 * and tests/oitc/ builds it with -std=c90 -pedantic -Werror. The round
 * machine itself is Last Man Standing's (bg_vg_lms.c), not repeated
 * here.
 */

#include <string.h>

#include "bg_vg_oitc.h"

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/*
 * Defaults, chosen for a public server with 6-20 players and bots:
 *   - 3 lives: the Lua example's value; one life is Last Man Standing
 *     with pistols, three give a missed shot a second chance;
 *   - 2 s respawn: long enough to see who got you, short enough that a
 *     life lost early does not mean a minute of waiting;
 *   - hurry-up after 180 s (LMS: 90 s with ONE life): three lives per
 *     player need about twice as long, and a hurry-up that comes too
 *     early would decide rounds instead of the bullets;
 *   - a 5 minute round clock as the last safety net, then the
 *     lives/kills ranking (vg_OITC_TimeWinner) decides;
 *   - 1 bullet, 1 back per kill: the name of the mode;
 *   - knife on with stock damage: the Lua example's rule, the answer to
 *     an empty chamber;
 *   - 8 s countdown, 6 s banner, 5 rounds: the same as LMS, so a server
 *     that rotates the modes feels the same.
 */
static const vg_oitc_setting_def_t s_vg_oitc_settings[VG_OITC_NUM_SETTINGS] =
{
	{ "vg_mode_oitc_lives",       "3",   1, 9    },   /* 9: one digit per slot in "vgo" */
	{ "vg_mode_oitc_respawn",     "2",   0, 30   },
	{ "vg_mode_oitc_roundtime",   "300", 0, 3600 },
	{ "vg_mode_oitc_hurryup",     "180", 0, 1800 },
	{ "vg_mode_oitc_hurrydamage", "3",   1, 50   },
	{ "vg_mode_oitc_hurrytick",   "1",   1, 10   },
	{ "vg_mode_oitc_rounds",      "5",   0, 100  },
	{ "vg_mode_oitc_preptime",    "8",   3, 60   },
	{ "vg_mode_oitc_endtime",     "6",   3, 60   },
	{ "vg_mode_oitc_minplayers",  "2",   2, 64   },
	{ "vg_mode_oitc_bullets",     "1",   1, 8    },   /* 8: the stock pistols' magazine */
	{ "vg_mode_oitc_refund",      "1",   0, 8    },
	{ "vg_mode_oitc_knife",       "1",   0, 2    },
	{ "vg_mode_oitc_headshot",    "0",   0, 1    },
	{ "vg_mode_oitc_xp_kill",     "2",   0, 100  },
	{ "vg_mode_oitc_xp_win",      "10",  0, 100  },
	/* v0.22.0 map clock (bg_vg_mode.h "Map clock"): -1 = the map's own
	 * timelimit, the behaviour before; servers opt in to 0 / N. Appended
	 * last so every older index (and the docs order) stays. */
	{ "vg_mode_oitc_maptime", "-1", -1, 1440 }
};

const vg_oitc_setting_def_t *vg_OITC_Setting(int i)
{
	return (i >= 0 && i < VG_OITC_NUM_SETTINGS) ? &s_vg_oitc_settings[i] : NULL;
}

int vg_OITC_Clamp(int i, int value)
{
	const vg_oitc_setting_def_t *d = vg_OITC_Setting(i);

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
/* Loadout                                                            */
/* ------------------------------------------------------------------ */

/** ASCII lower case (no <ctype.h>: its result depends on the locale). */
static int vg_OITC_Lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

/** Does the trimmed, case-folded word equal want (lower case)? */
static int vg_OITC_WordIs(const char *word, const char *want)
{
	const char *p = word;
	size_t     len;

	while (*p == ' ' || *p == '\t')
	{
		p++;
	}
	len = strlen(p);
	while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t'))
	{
		len--;
	}
	if (len != strlen(want))
	{
		return 0;
	}
	while (len--)
	{
		if (vg_OITC_Lower((unsigned char)*p++) != *want++)
		{
			return 0;
		}
	}
	return 1;
}

int vg_OITC_WeaponWord(const char *word)
{
	if (!word)
	{
		return VG_OITC_W_TEAM;
	}
	if (vg_OITC_WordIs(word, "luger"))
	{
		return VG_OITC_W_LUGER;
	}
	if (vg_OITC_WordIs(word, "colt"))
	{
		return VG_OITC_W_COLT;
	}
	/* "pistol", "", and any typo: the team pistols. */
	return VG_OITC_W_TEAM;
}

const char *vg_OITC_WeaponName(int w)
{
	switch (w)
	{
	case VG_OITC_W_LUGER: return "luger";
	case VG_OITC_W_COLT:  return "colt";
	default:              return "pistol";
	}
}

int vg_OITC_PistolFor(int w, int team)
{
	if (w == VG_OITC_W_LUGER || w == VG_OITC_W_COLT)
	{
		return w;
	}
	/* The stock look: the Allies carry the Colt, everybody else the
	 * Luger (also a value that is no team at all, so the caller always
	 * gets a pistol). */
	return team == 2 ? VG_OITC_W_COLT : VG_OITC_W_LUGER;
}

int vg_OITC_Refund(int clip, int refund, int maxClip)
{
	int c;

	if (clip < 0)
	{
		clip = 0;
	}
	if (refund <= 0 || maxClip <= 0 || clip >= maxClip)
	{
		return clip;
	}
	c = clip + refund;
	return c > maxClip ? maxClip : c;
}

/* ------------------------------------------------------------------ */
/* Hits                                                               */
/* ------------------------------------------------------------------ */

int vg_OITC_HitTake(int kind, int take, int health, int isHead, int headOnly, int knifeMode)
{
	int kill = health > take ? health : take;   /* enough to bring health to 0 */

	if (kind == VG_OITC_HIT_PISTOL)
	{
		if (headOnly && !isHead)
		{
			return 0;   /* headshot-only: a body hit is a miss */
		}
		return kill;
	}
	if (kind == VG_OITC_HIT_KNIFE && knifeMode == VG_OITC_KNIFE_KILLS)
	{
		return kill;
	}
	return take;
}

/* ------------------------------------------------------------------ */
/* Round winner when the clock runs out                               */
/* ------------------------------------------------------------------ */

int vg_OITC_TimeWinner(const vg_oitc_rank_t *p, int n)
{
	int i, best = -1, tie = 0;

	for (i = 0; p && i < n; i++)
	{
		if (best < 0 || p[i].lives > p[best].lives || (p[i].lives == p[best].lives && p[i].kills > p[best].kills))
		{
			best = i;
			tie  = 0;
		}
		else if (p[i].lives == p[best].lives && p[i].kills == p[best].kills)
		{
			tie = 1;
		}
	}
	return (best < 0 || tie) ? -1 : p[best].slot;
}

/* ------------------------------------------------------------------ */
/* Configstring                                                       */
/* ------------------------------------------------------------------ */

#define VG_OITC_CS_N 8   /* the integers before the two slot strings */

/** Append a decimal integer (may be negative) to out at *n; 0 when it does not fit. */
static int vg_OITC_PutInt(char *out, int size, int *n, int v)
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

/** The kills digit: base 36, capped. */
static char vg_OITC_KillChar(int k)
{
	if (k > VG_OITC_CS_MAXKILLS)
	{
		k = VG_OITC_CS_MAXKILLS;
	}
	return (char)(k < 10 ? '0' + k : 'a' + (k - 10));
}

/** The range rule shared by pack and unpack: 1 when every field is sane. */
static int vg_OITC_CSValid(const vg_oitc_cs_t *s)
{
	int i;

	if (!(s->left >= 0 && s->left <= VG_OITC_MAX_SLOTS
	      && s->total >= 0 && s->total <= VG_OITC_MAX_SLOTS
	      && (s->hurry == 0 || s->hurry == 1)
	      && s->dmg >= 0 && s->dmg <= 999
	      && s->tick >= 0 && s->tick <= 999
	      && s->lives >= 0 && s->lives <= 9
	      && s->winner >= -1 && s->winner < VG_OITC_MAX_SLOTS
	      && s->rules >= 0 && s->rules <= VG_OITC_CSF_ALL
	      && s->n >= 0 && s->n <= VG_OITC_MAX_SLOTS))
	{
		return 0;
	}
	for (i = 0; i < s->n; i++)
	{
		/* Lives fit one digit; kills are capped by the packer, so any
		 * value >= -1 is fine there. */
		if (s->lv[i] < -1 || s->lv[i] > 9 || s->kl[i] < -1)
		{
			return 0;
		}
	}
	return 1;
}

int vg_OITC_PackCS(char *out, int size, const vg_oitc_cs_t *s)
{
	int vals[VG_OITC_CS_N], i, n = 0, slots;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || !vg_OITC_CSValid(s))
	{
		return 0;
	}
	vals[0] = s->left;
	vals[1] = s->total;
	vals[2] = s->hurry;
	vals[3] = s->dmg;
	vals[4] = s->tick;
	vals[5] = s->lives;
	vals[6] = s->winner;
	vals[7] = s->rules;
	for (i = 0; i < VG_OITC_CS_N; i++)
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
		if (!vg_OITC_PutInt(out, size, &n, vals[i]))
		{
			out[0] = '\0';
			return 0;
		}
	}
	/* The two slot strings, at least one character each (a lone '-'
	 * when nobody is in a round), so the unpacker always sees ten
	 * fields. */
	slots = s->n > 0 ? s->n : 1;
	if (n + 2 * (slots + 1) + 1 > size)
	{
		out[0] = '\0';
		return 0;
	}
	out[n++] = ' ';
	for (i = 0; i < slots; i++)
	{
		out[n++] = (i < s->n && s->lv[i] >= 0) ? (char)('0' + s->lv[i]) : VG_OITC_CS_NOTIN;
	}
	out[n++] = ' ';
	for (i = 0; i < slots; i++)
	{
		out[n++] = (i < s->n && s->kl[i] >= 0) ? vg_OITC_KillChar(s->kl[i]) : VG_OITC_CS_NOTIN;
	}
	out[n] = '\0';
	return n;
}

int vg_OITC_UnpackCS(const char *in, vg_oitc_cs_t *s)
{
	int        vals[VG_OITC_CS_N], i, len;
	const char *p = in, *lv, *kl;

	memset(s, 0, sizeof(*s));
	s->winner = -1;
	if (!in || !in[0])
	{
		return 0;
	}
	for (i = 0; i < VG_OITC_CS_N; i++)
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
	/* lv: up to the next blank; kl: the rest, of the same length. */
	if (*p != ' ')
	{
		goto bad;
	}
	lv  = ++p;
	len = 0;
	while (*p && *p != ' ')
	{
		p++;
		len++;
	}
	if (*p != ' ' || len < 1 || len > VG_OITC_MAX_SLOTS)
	{
		goto bad;
	}
	kl = ++p;
	if ((int)strlen(kl) != len)
	{
		goto bad;
	}
	for (i = 0; i < len; i++)
	{
		char a = lv[i], b = kl[i];

		if (a == VG_OITC_CS_NOTIN)
		{
			s->lv[i] = -1;
		}
		else if (a >= '0' && a <= '9')
		{
			s->lv[i] = a - '0';
		}
		else
		{
			goto bad;
		}
		if (b == VG_OITC_CS_NOTIN)
		{
			s->kl[i] = -1;
		}
		else if (b >= '0' && b <= '9')
		{
			s->kl[i] = b - '0';
		}
		else if (b >= 'a' && b <= 'z')
		{
			s->kl[i] = b - 'a' + 10;
		}
		else
		{
			goto bad;
		}
	}
	s->n      = len;
	s->left   = vals[0];
	s->total  = vals[1];
	s->hurry  = vals[2];
	s->dmg    = vals[3];
	s->tick   = vals[4];
	s->lives  = vals[5];
	s->winner = vals[6];
	s->rules  = vals[7];
	if (!vg_OITC_CSValid(s))
	{
		goto bad;
	}
	return 1;

bad:
	memset(s, 0, sizeof(*s));
	s->winner = -1;
	return 0;
}

int vg_OITC_CSLives(const vg_oitc_cs_t *s, int slot)
{
	return (s && slot >= 0 && slot < s->n) ? s->lv[slot] : -1;
}

int vg_OITC_CSKills(const vg_oitc_cs_t *s, int slot)
{
	return (s && slot >= 0 && slot < s->n) ? s->kl[slot] : -1;
}
