/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * bg_vg_cup.c — knife round and map veto rules (v0.24.0). Why the
 * rules are what they are: bg_vg_cup.h. Game glue: g_vg_cup.c; HUD:
 * src/cgame/cg_vg_cup.c; tests: tests/cup/test_vg_cup.c.
 *
 * No SDK header and no libc string functions with locale behaviour:
 * the ASCII helpers below behave the same in qagame, cgame and the
 * standalone test on every platform.
 */

#include "bg_vg_cup.h"

/* ------------------------------------------------------------------ */
/* ASCII helpers                                                      */
/* ------------------------------------------------------------------ */

static int vg_cup_lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

/** Case-insensitive equality of two strings. */
static int vg_cup_ieq(const char *a, const char *b)
{
	while (*a && *b)
	{
		if (vg_cup_lower((unsigned char)*a) != vg_cup_lower((unsigned char)*b))
		{
			return 0;
		}
		a++;
		b++;
	}
	return *a == *b;
}

/** Case-insensitive "does hay contain needle" (needle non-empty). */
static int vg_cup_icontains(const char *hay, const char *needle)
{
	const char *h, *n;

	for (; *hay; hay++)
	{
		for (h = hay, n = needle; *h && *n && vg_cup_lower((unsigned char)*h) == vg_cup_lower((unsigned char)*n); h++, n++)
		{
		}
		if (!*n)
		{
			return 1;
		}
	}
	return 0;
}

/** Bounded copy, always terminated (size > 0). */
static void vg_cup_copy(char *out, const char *in, int size)
{
	int i;

	for (i = 0; i < size - 1 && in[i]; i++)
	{
		out[i] = in[i];
	}
	out[i] = '\0';
}

/** Append text at *pos into out (size), keeps it terminated; 0 if cut. */
static int vg_cup_put(char *out, int size, int *pos, const char *text)
{
	while (*text)
	{
		if (*pos >= size - 1)
		{
			out[size - 1] = '\0';
			return 0;
		}
		out[(*pos)++] = *text++;
	}
	out[*pos] = '\0';
	return 1;
}

/** Append a small non-negative number. */
static int vg_cup_putnum(char *out, int size, int *pos, int n)
{
	char buf[12];
	int  i = 11;

	buf[i] = '\0';
	if (n < 0)
	{
		n = 0;
	}
	do
	{
		buf[--i] = (char)('0' + n % 10);
		n       /= 10;
	}
	while (n && i > 0);
	return vg_cup_put(out, size, pos, buf + i);
}

/**
 * A map name is what the engine accepts after "maps/" and before ".bsp"
 * in practice: letters, digits, '_', '-', '.'. Anything else (spaces
 * are separators anyway; ':', ',', '|' would break the packed form; ';'
 * and '"' would break the nextmap command) is refused.
 */
static int vg_cup_mapchar(int c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
	       || c == '_' || c == '-' || c == '.';
}

int vg_Cup_OtherTeam(int team)
{
	if (team == VG_CUP_AXIS)
	{
		return VG_CUP_ALLIES;
	}
	if (team == VG_CUP_ALLIES)
	{
		return VG_CUP_AXIS;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Knife round                                                        */
/* ------------------------------------------------------------------ */

/* Words of the side choice. Several spellings per choice: players type
 * what they are used to, and a refused "/side defense" in the middle of
 * a cup costs the choice timer. */
static const struct
{
	const char *word;
	int side;
} vg_cup_sides[] =
{
	{ "stay",    VG_SIDE_STAY    },
	{ "keep",    VG_SIDE_STAY    },
	{ "swap",    VG_SIDE_SWAP    },
	{ "switch",  VG_SIDE_SWAP    },
	{ "axis",    VG_SIDE_AXIS    },
	{ "allies",  VG_SIDE_ALLIES  },
	{ "attack",  VG_SIDE_ATTACK  },
	{ "offense", VG_SIDE_ATTACK  },
	{ "offence", VG_SIDE_ATTACK  },
	{ "defence", VG_SIDE_DEFENCE },
	{ "defense", VG_SIDE_DEFENCE },
	{ "defend",  VG_SIDE_DEFENCE },
	{ 0,         0               }
};

int vg_Knife_ParseSide(const char *word)
{
	int i;

	if (!word)
	{
		return VG_SIDE_INVALID;
	}
	for (i = 0; vg_cup_sides[i].word; i++)
	{
		if (vg_cup_ieq(word, vg_cup_sides[i].word))
		{
			return vg_cup_sides[i].side;
		}
	}
	return VG_SIDE_INVALID;
}

const char *vg_Knife_SideName(int side)
{
	switch (side)
	{
	case VG_SIDE_SWAP:
		return "swap";
	case VG_SIDE_AXIS:
		return "axis";
	case VG_SIDE_ALLIES:
		return "allies";
	case VG_SIDE_ATTACK:
		return "attack";
	case VG_SIDE_DEFENCE:
		return "defence";
	default:
		return "stay";
	}
}

int vg_Knife_NeedSwap(int side, int winner, int defender)
{
	int want;   /* the team the winner wants to be on */

	if (winner != VG_CUP_AXIS && winner != VG_CUP_ALLIES)
	{
		return -1;
	}
	switch (side)
	{
	case VG_SIDE_STAY:
		return 0;
	case VG_SIDE_SWAP:
		return 1;
	case VG_SIDE_AXIS:
		want = VG_CUP_AXIS;
		break;
	case VG_SIDE_ALLIES:
		want = VG_CUP_ALLIES;
		break;
	case VG_SIDE_ATTACK:
	case VG_SIDE_DEFENCE:
		/* Attack/defence only means something on a map whose script
		 * named a defender (wm_set_defending_team); on others the caller
		 * keeps the teams and tells the players. */
		if (defender != VG_CUP_AXIS && defender != VG_CUP_ALLIES)
		{
			return -1;
		}
		want = (side == VG_SIDE_DEFENCE) ? defender : vg_Cup_OtherTeam(defender);
		break;
	default:
		return -1;
	}
	return want != winner;
}

int vg_Knife_Winner(int aliveAxis, int aliveAllies, int hpAxis, int hpAllies, int coin)
{
	if (aliveAxis != aliveAllies)
	{
		return aliveAxis > aliveAllies ? VG_CUP_AXIS : VG_CUP_ALLIES;
	}
	/* Equal numbers: only when the time ran out or both last players
	 * died in the same frame (then both sums are 0 and the coin
	 * decides). Health left is the fairest measure of who was winning. */
	if (hpAxis != hpAllies)
	{
		return hpAxis > hpAllies ? VG_CUP_AXIS : VG_CUP_ALLIES;
	}
	if (coin < 0)
	{
		coin = -coin;
	}
	return (coin & 1) ? VG_CUP_AXIS : VG_CUP_ALLIES;
}

/* ------------------------------------------------------------------ */
/* Map veto                                                           */
/* ------------------------------------------------------------------ */

int vg_Veto_Steps(const char *format, int numMaps, char *steps, int size)
{
	int n = 0, i;

	if (!format || numMaps < 2 || numMaps > VG_VETO_MAX_MAPS)
	{
		return numMaps < 2 ? VG_VETO_ERR_FEW : VG_VETO_ERR_FORMAT;
	}

	/* "boN": N maps are played. */
	if ((format[0] == 'b' || format[0] == 'B') && (format[1] == 'o' || format[1] == 'O')
	    && format[2] >= '1' && format[2] <= '9' && !format[3])
	{
		int maps = format[2] - '0';
		int bans, first, picks;

		/* An even N has no decider (the series could end in a tie and
		 * the last map would be no team's pick): refused on purpose. */
		if (!(maps & 1))
		{
			return VG_VETO_ERR_FORMAT;
		}
		if (numMaps < maps)
		{
			return VG_VETO_ERR_FEW;
		}
		bans  = numMaps - maps;
		picks = maps - 1;
		/* The classic layout: two opening bans (one per team) take the
		 * maps each team fears most, then the picks, then the remaining
		 * bans narrow the rest down to the decider. With fewer bans
		 * than two, the bans that exist come first. */
		first = bans < 2 ? bans : 2;
		if (bans + picks > size)
		{
			return VG_VETO_ERR_FORMAT;
		}
		for (i = 0; i < first; i++)
		{
			steps[n++] = VG_VETO_BAN;
		}
		for (i = 0; i < picks; i++)
		{
			steps[n++] = VG_VETO_PICK;
		}
		for (i = first; i < bans; i++)
		{
			steps[n++] = VG_VETO_BAN;
		}
		return n;
	}

	/* Explicit sequence of b / p. */
	for (i = 0; format[i]; i++)
	{
		int c = vg_cup_lower((unsigned char)format[i]);

		if (c == ' ' || c == '-' || c == ',')
		{
			continue;
		}
		if (c != VG_VETO_BAN && c != VG_VETO_PICK)
		{
			return VG_VETO_ERR_FORMAT;
		}
		if (n >= size)
		{
			return VG_VETO_ERR_FORMAT;
		}
		steps[n++] = (char)c;
	}
	/* Exactly one map must stay for the decider: a shorter sequence
	 * would leave several maps with nobody to choose between them, a
	 * longer one would run out of maps. */
	if (n == 0)
	{
		return VG_VETO_ERR_FORMAT;
	}
	if (n != numMaps - 1)
	{
		return n > numMaps - 1 ? VG_VETO_ERR_FEW : VG_VETO_ERR_FORMAT;
	}
	return n;
}

/** Empty the veto (numMaps 0 = "no veto"). */
static void vg_veto_clear(vg_veto_t *v)
{
	int i;

	v->numMaps   = 0;
	v->numSteps  = 0;
	v->step      = 0;
	v->firstTeam = VG_CUP_AXIS;
	v->maxMaps   = 0;
	for (i = 0; i < VG_VETO_MAX_MAPS; i++)
	{
		v->maps[i][0] = '\0';
		v->status[i]  = VG_VETO_FREE;
		v->by[i]      = 0;
		v->order[i]   = 0;
		v->steps[i]   = 0;
	}
}

/** After the last step: the one free map is the decider. */
static void vg_veto_finish(vg_veto_t *v)
{
	int i;

	if (v->step < v->numSteps)
	{
		return;
	}
	for (i = 0; i < v->numMaps; i++)
	{
		if (v->status[i] == VG_VETO_FREE)
		{
			v->status[i] = VG_VETO_DECIDER;
			v->order[i]  = v->numSteps + 1;
		}
	}
}

int vg_Veto_Init(vg_veto_t *v, const char *pool, const char *format, int firstTeam)
{
	int i, n;

	vg_veto_clear(v);
	if (!pool)
	{
		return VG_VETO_ERR_POOL;
	}

	/* Parse the pool: names separated by spaces/commas/tabs. */
	while (*pool)
	{
		char name[VG_VETO_MAP_LEN];
		int  len = 0, dup = 0;

		while (*pool == ' ' || *pool == ',' || *pool == '\t' || *pool == '\n' || *pool == '\r')
		{
			pool++;
		}
		if (!*pool)
		{
			break;
		}
		while (*pool && *pool != ' ' && *pool != ',' && *pool != '\t' && *pool != '\n' && *pool != '\r')
		{
			if (!vg_cup_mapchar((unsigned char)*pool) || len >= VG_VETO_MAP_LEN - 1)
			{
				vg_veto_clear(v);
				return VG_VETO_ERR_POOL;
			}
			name[len++] = *pool++;
		}
		name[len] = '\0';
		for (i = 0; i < v->numMaps; i++)
		{
			if (vg_cup_ieq(v->maps[i], name))
			{
				dup = 1;
			}
		}
		if (dup)
		{
			continue;
		}
		if (v->numMaps >= VG_VETO_MAX_MAPS)
		{
			vg_veto_clear(v);
			return VG_VETO_ERR_POOL;
		}
		vg_cup_copy(v->maps[v->numMaps++], name, VG_VETO_MAP_LEN);
	}
	if (v->numMaps < 2)
	{
		vg_veto_clear(v);
		return VG_VETO_ERR_POOL;
	}

	n = vg_Veto_Steps(format, v->numMaps, v->steps, VG_VETO_MAX_MAPS);
	if (n < 0)
	{
		vg_veto_clear(v);
		return n;
	}
	v->numSteps  = n;
	v->firstTeam = (firstTeam == VG_CUP_ALLIES) ? VG_CUP_ALLIES : VG_CUP_AXIS;
	v->maxMaps   = 1;
	for (i = 0; i < n; i++)
	{
		if (v->steps[i] == VG_VETO_PICK)
		{
			v->maxMaps++;
		}
	}
	vg_veto_finish(v);
	return VG_VETO_OK;
}

int vg_Veto_Done(const vg_veto_t *v)
{
	return v->numMaps > 0 && v->step >= v->numSteps;
}

int vg_Veto_Team(const vg_veto_t *v)
{
	if (v->numMaps <= 0 || vg_Veto_Done(v))
	{
		return 0;
	}
	/* Strict alternation from the first team. */
	return (v->step & 1) ? vg_Cup_OtherTeam(v->firstTeam) : v->firstTeam;
}

int vg_Veto_Action(const vg_veto_t *v)
{
	if (v->numMaps <= 0 || vg_Veto_Done(v))
	{
		return 0;
	}
	return v->steps[v->step];
}

int vg_Veto_FreeCount(const vg_veto_t *v)
{
	int i, n = 0;

	for (i = 0; i < v->numMaps; i++)
	{
		if (v->status[i] == VG_VETO_FREE)
		{
			n++;
		}
	}
	return n;
}

int vg_Veto_Find(const vg_veto_t *v, const char *text)
{
	int i, found = VG_VETO_ERR_NONE;

	if (!text || !text[0])
	{
		return VG_VETO_ERR_NONE;
	}
	for (i = 0; i < v->numMaps; i++)
	{
		if (vg_cup_ieq(v->maps[i], text))
		{
			return i;
		}
	}
	/* Part of a name: "gold" for sw_goldrush_te. Must be unique, a
	 * guess between two maps would ban the wrong one. A part that is
	 * unique among the FREE maps wins over a match on a taken one, so
	 * "supply" still finds the free etl_supply_v6 after supplydepot2
	 * was banned. */
	{
		int freeFound = VG_VETO_ERR_NONE;

		for (i = 0; i < v->numMaps; i++)
		{
			if (!vg_cup_icontains(v->maps[i], text))
			{
				continue;
			}
			found = (found == VG_VETO_ERR_NONE) ? i : VG_VETO_ERR_AMBIG;
			if (v->status[i] == VG_VETO_FREE)
			{
				freeFound = (freeFound == VG_VETO_ERR_NONE) ? i : VG_VETO_ERR_AMBIG;
			}
		}
		if (found == VG_VETO_ERR_AMBIG && freeFound >= 0)
		{
			return freeFound;
		}
	}
	return found;
}

int vg_Veto_Act(vg_veto_t *v, int team, int idx)
{
	if (v->numMaps <= 0 || vg_Veto_Done(v))
	{
		return VG_VETO_ERR_DONE;
	}
	if (team != vg_Veto_Team(v))
	{
		return VG_VETO_ERR_TURN;
	}
	if (idx < 0 || idx >= v->numMaps)
	{
		return VG_VETO_ERR_RANGE;
	}
	if (v->status[idx] != VG_VETO_FREE)
	{
		return VG_VETO_ERR_TAKEN;
	}
	v->status[idx] = (v->steps[v->step] == VG_VETO_PICK) ? VG_VETO_PICKED : VG_VETO_BANNED;
	v->by[idx]     = team;
	v->order[idx]  = v->step + 1;
	v->step++;
	vg_veto_finish(v);
	return VG_VETO_OK;
}

int vg_Veto_AutoIndex(const vg_veto_t *v, int rnd)
{
	int i, n = vg_Veto_FreeCount(v);

	if (vg_Veto_Done(v) || n <= 0)
	{
		return -1;
	}
	if (rnd < 0)
	{
		rnd = -rnd;
	}
	rnd %= n;
	for (i = 0; i < v->numMaps; i++)
	{
		if (v->status[i] == VG_VETO_FREE && rnd-- == 0)
		{
			return i;
		}
	}
	return -1;
}

int vg_Veto_Result(const vg_veto_t *v, char *out, int size)
{
	int pos = 0, count = 0, o, i;

	if (size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!vg_Veto_Done(v))
	{
		return 0;
	}
	/* Picks in the order they were made (order = step number), the
	 * decider (order numSteps + 1) last. */
	for (o = 1; o <= v->numSteps + 1; o++)
	{
		for (i = 0; i < v->numMaps; i++)
		{
			if (v->order[i] == o && (v->status[i] == VG_VETO_PICKED || v->status[i] == VG_VETO_DECIDER))
			{
				if (count)
				{
					vg_cup_put(out, size, &pos, " ");
				}
				vg_cup_put(out, size, &pos, v->maps[i]);
				count++;
			}
		}
	}
	return count;
}

int vg_Veto_Pack(const vg_veto_t *v, char *out, int size)
{
	int pos = 0, i, ok = 1;

	if (size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (v->numMaps <= 0)
	{
		return 1;
	}
	ok &= vg_cup_putnum(out, size, &pos, v->firstTeam);
	ok &= vg_cup_put(out, size, &pos, "|");
	ok &= vg_cup_putnum(out, size, &pos, v->step);
	ok &= vg_cup_put(out, size, &pos, "|");
	ok &= vg_cup_putnum(out, size, &pos, v->maxMaps);
	ok &= vg_cup_put(out, size, &pos, "|");
	for (i = 0; i < v->numSteps; i++)
	{
		char s[2];

		s[0] = v->steps[i];
		s[1] = '\0';
		ok  &= vg_cup_put(out, size, &pos, s);
	}
	ok &= vg_cup_put(out, size, &pos, "|");
	for (i = 0; i < v->numMaps; i++)
	{
		if (i)
		{
			ok &= vg_cup_put(out, size, &pos, ",");
		}
		ok &= vg_cup_put(out, size, &pos, v->maps[i]);
		ok &= vg_cup_put(out, size, &pos, ":");
		ok &= vg_cup_putnum(out, size, &pos, v->status[i]);
		ok &= vg_cup_put(out, size, &pos, ":");
		ok &= vg_cup_putnum(out, size, &pos, v->by[i]);
		ok &= vg_cup_put(out, size, &pos, ":");
		ok &= vg_cup_putnum(out, size, &pos, v->order[i]);
	}
	/* A cut string would unpack as a different veto: report it, the
	 * caller then keeps the veto only in memory. */
	if (!ok)
	{
		out[0] = '\0';
	}
	return ok;
}

/** Read a non-negative number at *p; -1 if there is none. */
static int vg_veto_num(const char **p)
{
	int n = 0, any = 0;

	while (**p >= '0' && **p <= '9')
	{
		if (n > 100000)
		{
			return -1;
		}
		n = n * 10 + (**p - '0');
		(*p)++;
		any = 1;
	}
	return any ? n : -1;
}

/** Expect character c at *p and step over it. */
static int vg_veto_expect(const char **p, char c)
{
	if (**p != c)
	{
		return 0;
	}
	(*p)++;
	return 1;
}

int vg_Veto_Unpack(const char *in, vg_veto_t *v)
{
	const char *p = in;
	int        i, picks = 0, taken = 0, deciders = 0, seen[VG_VETO_MAX_MAPS + 2];

	vg_veto_clear(v);
	if (!in || !in[0])
	{
		return 0;
	}
	v->firstTeam = vg_veto_num(&p);
	if (!vg_veto_expect(&p, '|'))
	{
		goto bad;
	}
	v->step = vg_veto_num(&p);
	if (!vg_veto_expect(&p, '|'))
	{
		goto bad;
	}
	v->maxMaps = vg_veto_num(&p);
	if (!vg_veto_expect(&p, '|'))
	{
		goto bad;
	}
	while (*p == VG_VETO_BAN || *p == VG_VETO_PICK)
	{
		if (v->numSteps >= VG_VETO_MAX_MAPS)
		{
			goto bad;
		}
		v->steps[v->numSteps++] = *p++;
	}
	if (!vg_veto_expect(&p, '|'))
	{
		goto bad;
	}
	while (*p)
	{
		int len = 0;

		if (v->numMaps >= VG_VETO_MAX_MAPS)
		{
			goto bad;
		}
		while (*p && *p != ':')
		{
			if (!vg_cup_mapchar((unsigned char)*p) || len >= VG_VETO_MAP_LEN - 1)
			{
				goto bad;
			}
			v->maps[v->numMaps][len++] = *p++;
		}
		v->maps[v->numMaps][len] = '\0';
		if (!len || !vg_veto_expect(&p, ':'))
		{
			goto bad;
		}
		v->status[v->numMaps] = vg_veto_num(&p);
		if (!vg_veto_expect(&p, ':'))
		{
			goto bad;
		}
		v->by[v->numMaps] = vg_veto_num(&p);
		if (!vg_veto_expect(&p, ':'))
		{
			goto bad;
		}
		v->order[v->numMaps] = vg_veto_num(&p);
		v->numMaps++;
		if (*p == ',')
		{
			/* a comma promises another map: "a:0:0:0," is cut */
			p++;
			if (!*p)
			{
				goto bad;
			}
		}
		else if (*p)
		{
			goto bad;
		}
	}

	/* Consistency: the same rules vg_Veto_Act keeps. Anything else came
	 * from a hand-edited cvar and is refused as a whole. */
	if ((v->firstTeam != VG_CUP_AXIS && v->firstTeam != VG_CUP_ALLIES)
	    || v->numMaps < 2 || v->numSteps != v->numMaps - 1
	    || v->step < 0 || v->step > v->numSteps)
	{
		goto bad;
	}
	for (i = 0; i < VG_VETO_MAX_MAPS + 2; i++)
	{
		seen[i] = 0;
	}
	for (i = 0; i < v->numSteps; i++)
	{
		if (v->steps[i] == VG_VETO_PICK)
		{
			picks++;
		}
	}
	if (v->maxMaps != picks + 1)
	{
		goto bad;
	}
	for (i = 0; i < v->numMaps; i++)
	{
		int s = v->status[i], o = v->order[i];

		if (s < VG_VETO_FREE || s > VG_VETO_DECIDER || o < 0 || o > v->numSteps + 1)
		{
			goto bad;
		}
		if (s == VG_VETO_FREE)
		{
			if (o || v->by[i])
			{
				goto bad;
			}
			continue;
		}
		if (s == VG_VETO_DECIDER)
		{
			if (o != v->numSteps + 1 || v->by[i])
			{
				goto bad;
			}
			deciders++;
			continue;
		}
		/* banned / picked: by the team of that step, with that step's kind */
		if (o < 1 || o > v->step || seen[o]
		    || v->by[i] != ((o - 1) & 1 ? vg_Cup_OtherTeam(v->firstTeam) : v->firstTeam)
		    || (s == VG_VETO_PICKED) != (v->steps[o - 1] == VG_VETO_PICK))
		{
			goto bad;
		}
		seen[o] = 1;
		taken++;
	}
	if (taken != v->step || deciders != (v->step == v->numSteps ? 1 : 0))
	{
		goto bad;
	}
	return 1;

bad:
	vg_veto_clear(v);
	return 0;
}

/* ------------------------------------------------------------------ */
/* Series                                                             */
/* ------------------------------------------------------------------ */

int vg_Veto_SeriesCount(const char *series)
{
	int n = 0, in = 0;

	if (!series)
	{
		return 0;
	}
	for (; *series; series++)
	{
		if (*series == ' ')
		{
			in = 0;
		}
		else if (!in)
		{
			in = 1;
			n++;
		}
	}
	return n;
}

int vg_Veto_SeriesMap(const char *series, int n, char *out, int size)
{
	int idx = -1, in = 0, len = 0;

	if (size > 0)
	{
		out[0] = '\0';
	}
	if (!series || n < 0 || size <= 0)
	{
		return 0;
	}
	for (; *series; series++)
	{
		if (*series == ' ')
		{
			if (in && idx == n)
			{
				break;
			}
			in = 0;
			continue;
		}
		if (!in)
		{
			in = 1;
			idx++;
		}
		if (idx == n && len < size - 1)
		{
			out[len++] = *series;
		}
	}
	out[len] = '\0';
	return idx >= n && len > 0;
}

int vg_Veto_SeriesFind(const char *series, const char *map)
{
	char name[VG_VETO_MAP_LEN];
	int  i, n = vg_Veto_SeriesCount(series);

	if (!map || !map[0])
	{
		return -1;
	}
	for (i = 0; i < n; i++)
	{
		if (vg_Veto_SeriesMap(series, i, name, sizeof(name)) && vg_cup_ieq(name, map))
		{
			return i;
		}
	}
	return -1;
}
