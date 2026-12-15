/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * bg_vg_juggernaut.c — SDK-free Juggernaut rules. See bg_vg_juggernaut.h
 * for the mode in one paragraph and why these live here. Pure arithmetic
 * and string packing only: no trap_* calls, no entities, so the unit test
 * (tests/juggernaut/) and both qagame and cgame share one copy. C90, only
 * <string.h>.
 */

#include <string.h>

#include "bg_vg_juggernaut.h"

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/* WHY every number is a cvar: owner rule "max configurable". The ranges
 * keep a match sane whatever the admin types; the defaults are a
 * ready-to-play public-server Juggernaut (tanky, hits hard, a little
 * faster, race to 100). Order fixed: older indices never move, maptime
 * is appended last (see the enum). */
static const vg_jug_setting_def_t s_vg_jug_settings[VG_JUG_NUM_SETTINGS] =
{
	{ "vg_mode_jug_health",     "250", 50, 5000   },
	{ "vg_mode_jug_dmg_taken",  "70",  5,  100    },
	{ "vg_mode_jug_dmg_dealt",  "150", 25, 1000   },
	{ "vg_mode_jug_speed",      "110", 50, 250    },
	{ "vg_mode_jug_score_sec",  "1",   0,  100    },
	{ "vg_mode_jug_score_kill", "2",   0,  100    },
	{ "vg_mode_jug_bounty",     "5",   0,  100    },
	{ "vg_mode_jug_winscore",   "100", 0,  100000 },
	{ "vg_mode_jug_startdelay", "5",   0,  60     },
	{ "vg_mode_jug_minplayers", "2",   2,  64     },
	/* Map clock (bg_vg_mode.h "Map clock"): -1 = the map's own timelimit,
	 * the stock behaviour; servers opt in to 0 / N. Appended last. */
	{ "vg_mode_jug_maptime",    "-1",  -1, 1440   }
};

const vg_jug_setting_def_t *vg_Jug_Setting(int i)
{
	return (i >= 0 && i < VG_JUG_NUM_SETTINGS) ? &s_vg_jug_settings[i] : NULL;
}

int vg_Jug_Clamp(int i, int value)
{
	const vg_jug_setting_def_t *d = vg_Jug_Setting(i);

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
/* Weapon                                                             */
/* ------------------------------------------------------------------ */

/** ASCII lower case (no <ctype.h>: its result depends on the locale). */
static int vg_Jug_Lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

/** Does the trimmed, case-folded word equal want (lower case)? */
static int vg_Jug_WordIs(const char *word, const char *want)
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
		if (vg_Jug_Lower((unsigned char)*p++) != *want++)
		{
			return 0;
		}
	}
	return 1;
}

int vg_Jug_WeaponWord(const char *word)
{
	if (!word)
	{
		return VG_JUG_W_FLAMER;
	}
	if (vg_Jug_WordIs(word, "stock"))
	{
		return VG_JUG_W_STOCK;
	}
	if (vg_Jug_WordIs(word, "flamer"))
	{
		return VG_JUG_W_FLAMER;
	}
	if (vg_Jug_WordIs(word, "mg") || vg_Jug_WordIs(word, "mg42"))
	{
		return VG_JUG_W_MG;
	}
	if (vg_Jug_WordIs(word, "panzer"))
	{
		return VG_JUG_W_PANZER;
	}
	if (vg_Jug_WordIs(word, "venom"))
	{
		return VG_JUG_W_VENOM;
	}
	/* "", and any typo: the default heavy weapon, never "no weapon". */
	return VG_JUG_W_FLAMER;
}

const char *vg_Jug_WeaponName(int w)
{
	switch (w)
	{
	case VG_JUG_W_STOCK:  return "stock";
	case VG_JUG_W_MG:     return "mg";
	case VG_JUG_W_PANZER: return "panzer";
	case VG_JUG_W_VENOM:  return "venom";
	default:              return "flamer";
	}
}

/* ------------------------------------------------------------------ */
/* Buff arithmetic                                                    */
/* ------------------------------------------------------------------ */

int vg_Jug_MaxHealth(int isJuggernaut, int stockMax, int jugHealthCfg)
{
	return isJuggernaut ? jugHealthCfg : stockMax;
}

int vg_Jug_DamageTaken(int take, int pct)
{
	int v;

	if (take <= 0)
	{
		return take;
	}
	v = take * pct / 100;
	/* The Juggernaut must stay killable whatever the admin sets. */
	return v < 1 ? 1 : v;
}

int vg_Jug_DamageDealt(int take, int pct)
{
	int v;

	if (take <= 0)
	{
		return take;
	}
	v = take * pct / 100;
	return v < 1 ? 1 : v;
}

int vg_Jug_SpeedScale(int base, int pct)
{
	return base * pct / 100;
}

int vg_Jug_ScoreForHeldMs(int heldMs, int perSec)
{
	if (heldMs <= 0 || perSec <= 0)
	{
		return 0;
	}
	/* Whole seconds only; the glue keeps heldMs % 1000 for the next tick. */
	return perSec * (heldMs / 1000);
}

int vg_Jug_IsWin(int score, int winScore)
{
	return (winScore > 0 && score >= winScore) ? 1 : 0;
}

int vg_Jug_WinnerByScore(const int *scores, int n)
{
	int i, best = -1, tie = 0;

	for (i = 0; scores && i < n; i++)
	{
		if (scores[i] < 0)
		{
			continue;   /* not playing */
		}
		if (best < 0 || scores[i] > scores[best])
		{
			best = i;
			tie  = 0;
		}
		else if (scores[i] == scores[best])
		{
			tie = 1;
		}
	}
	return (best < 0 || tie) ? -1 : best;
}

/* ------------------------------------------------------------------ */
/* Configstring ("vgj")                                               */
/* ------------------------------------------------------------------ */

#define VG_JUG_CS_N 6   /* the integers of the packed state */

/** Append a decimal integer (may be negative) to out at *n; 0 when it does not fit. */
static int vg_Jug_PutInt(char *out, int size, int *n, int v)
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
static int vg_Jug_CSValid(const vg_jug_cs_t *s)
{
	return s->jug >= -1 && s->jug < VG_JUG_MAX_SLOTS
	       && s->jugScore >= 0 && s->jugScore <= 999999
	       && s->winScore >= 0 && s->winScore <= 100000
	       && s->weapon >= 0 && s->weapon < VG_JUG_W_NUM
	       && s->leader >= -1 && s->leader < VG_JUG_MAX_SLOTS
	       && s->leaderScore >= 0 && s->leaderScore <= 999999;
}

int vg_Jug_PackCS(char *out, int size, const vg_jug_cs_t *s)
{
	int vals[VG_JUG_CS_N], i, n = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || !vg_Jug_CSValid(s))
	{
		return 0;
	}
	vals[0] = s->jug;
	vals[1] = s->jugScore;
	vals[2] = s->winScore;
	vals[3] = s->weapon;
	vals[4] = s->leader;
	vals[5] = s->leaderScore;
	for (i = 0; i < VG_JUG_CS_N; i++)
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
		if (!vg_Jug_PutInt(out, size, &n, vals[i]))
		{
			out[0] = '\0';
			return 0;
		}
	}
	return n;
}

int vg_Jug_UnpackCS(const char *in, vg_jug_cs_t *s)
{
	int        vals[VG_JUG_CS_N], i;
	const char *p = in;

	memset(s, 0, sizeof(*s));
	s->jug    = -1;
	s->leader = -1;
	if (!in || !in[0])
	{
		return 0;
	}
	for (i = 0; i < VG_JUG_CS_N; i++)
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
			if (++digits > 6)
			{
				goto bad;   /* no field has more than 6 digits */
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
	if (*p != '\0')
	{
		goto bad;   /* trailing garbage */
	}
	s->jug         = vals[0];
	s->jugScore    = vals[1];
	s->winScore    = vals[2];
	s->weapon      = vals[3];
	s->leader      = vals[4];
	s->leaderScore = vals[5];
	if (!vg_Jug_CSValid(s))
	{
		goto bad;
	}
	return 1;

bad:
	memset(s, 0, sizeof(*s));
	s->jug    = -1;
	s->leader = -1;
	return 0;
}
