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
 * bg_vg_gungame.c — SDK-free Gun Game rules, see bg_vg_gungame.h for
 * the why. C90 and only <string.h>: qagame and cgame compile it, and
 * tests/gungame/ builds it with -std=c90 -pedantic -Werror.
 */

#include <string.h>

#include "bg_vg_gungame.h"
#include "bg_vg_mode.h"    /* vg_Mode_BotWeapon: the shared bot weapon rule (v0.22.0) */
#include "bg_vg_i18n.h"   /* VG_N_: marks the display names for the .pot */

/* ------------------------------------------------------------------ */
/* Weapon table                                                       */
/* ------------------------------------------------------------------ */

/*
 * One row per abstract id, in vg_ggw_t order (index = id):
 *   word     the ladder / log word
 *   display  the player-visible name (a msgid; proper names such as
 *            "MP40" are the same in every language, but they go through
 *            the catalogue anyway so a translator may adapt them)
 *   axis / allies
 *            the exact id each team gets; equal to the row itself for
 *            the exact weapons
 */
typedef struct
{
	const char *word;
	const char *display;
	int        axis;
	int        allies;
} vg_ggw_row_t;

static const vg_ggw_row_t s_vg_ggw[VG_GGW_COUNT] =
{
	{ "knife",       VG_N_("Knife"),             VG_GGW_KNIFE,          VG_GGW_KNIFE          },
	{ "luger",       VG_N_("Luger"),             VG_GGW_LUGER,          VG_GGW_LUGER          },
	{ "colt",        VG_N_("Colt"),              VG_GGW_COLT,           VG_GGW_COLT           },
	{ "akimbo-luger", VG_N_("Akimbo Lugers"),    VG_GGW_AKIMBO_LUGER,   VG_GGW_AKIMBO_LUGER   },
	{ "akimbo-colt", VG_N_("Akimbo Colts"),      VG_GGW_AKIMBO_COLT,    VG_GGW_AKIMBO_COLT    },
	{ "mp40",        VG_N_("MP40"),              VG_GGW_MP40,           VG_GGW_MP40           },
	{ "thompson",    VG_N_("Thompson"),          VG_GGW_THOMPSON,       VG_GGW_THOMPSON       },
	{ "sten",        VG_N_("Sten"),              VG_GGW_STEN,           VG_GGW_STEN           },
	{ "mp34",        VG_N_("MP34"),              VG_GGW_MP34,           VG_GGW_MP34           },
	{ "fg42",        VG_N_("FG42"),              VG_GGW_FG42,           VG_GGW_FG42           },
	{ "kar98",       VG_N_("Kar98"),             VG_GGW_KAR98,          VG_GGW_KAR98          },
	{ "carbine",     VG_N_("M1 Garand"),         VG_GGW_CARBINE,        VG_GGW_CARBINE        },
	{ "k43",         VG_N_("K43 sniper"),        VG_GGW_K43,            VG_GGW_K43            },
	{ "garand",      VG_N_("Garand sniper"),     VG_GGW_GARAND,         VG_GGW_GARAND         },
	{ "mg42",        VG_N_("MG42"),              VG_GGW_MG42,           VG_GGW_MG42           },
	{ "browning",    VG_N_("Browning"),          VG_GGW_BROWNING,       VG_GGW_BROWNING       },
	{ "panzerfaust", VG_N_("Panzerfaust"),       VG_GGW_PANZERFAUST,    VG_GGW_PANZERFAUST    },
	{ "bazooka",     VG_N_("Bazooka"),           VG_GGW_BAZOOKA,        VG_GGW_BAZOOKA        },
	{ "flamer",      VG_N_("Flamethrower"),      VG_GGW_FLAMER,         VG_GGW_FLAMER         },
	{ "gpg40",       VG_N_("GPG40 rifle grenade"), VG_GGW_GPG40,        VG_GGW_GPG40          },
	{ "m7",          VG_N_("M7 rifle grenade"),  VG_GGW_M7,             VG_GGW_M7             },
	{ "",            VG_N_("Grenade"),           VG_GGW_GRENADE_AXIS,   VG_GGW_GRENADE_AXIS   },
	{ "",            VG_N_("Grenade"),           VG_GGW_GRENADE_ALLIES, VG_GGW_GRENADE_ALLIES },
	/* team words */
	{ "pistol",      VG_N_("Pistol"),            VG_GGW_LUGER,          VG_GGW_COLT           },
	{ "akimbo",      VG_N_("Akimbo pistols"),    VG_GGW_AKIMBO_LUGER,   VG_GGW_AKIMBO_COLT    },
	{ "smg",         VG_N_("SMG"),               VG_GGW_MP40,           VG_GGW_THOMPSON       },
	{ "rifle",       VG_N_("Rifle"),             VG_GGW_KAR98,          VG_GGW_CARBINE        },
	{ "sniper",      VG_N_("Sniper rifle"),      VG_GGW_K43,            VG_GGW_GARAND         },
	{ "mg",          VG_N_("Machine gun"),       VG_GGW_MG42,           VG_GGW_BROWNING       },
	{ "panzer",      VG_N_("Rocket launcher"),   VG_GGW_PANZERFAUST,    VG_GGW_BAZOOKA        },
	{ "riflenade",   VG_N_("Rifle grenade"),     VG_GGW_GPG40,          VG_GGW_M7             },
	{ "grenade",     VG_N_("Grenade"),           VG_GGW_GRENADE_AXIS,   VG_GGW_GRENADE_ALLIES }
};

/* Extra spellings an operator is likely to type. Kept apart from the
 * table so every id has exactly one canonical log word. */
static const struct
{
	const char *word;
	int        id;
} s_vg_ggw_alias[] =
{
	{ "flamethrower", VG_GGW_FLAMER      },
	{ "akimbos",      VG_GGW_AKIMBO      },
	{ "grenades",     VG_GGW_GRENADE     },
	{ "nade",         VG_GGW_GRENADE     },
	{ "rifle-grenade", VG_GGW_RIFLENADE  },
	{ "kabar",        VG_GGW_KNIFE       }
};

/** ASCII lower case without <ctype.h> (locale-free, C90). */
static char vg_GG_Lower(char c)
{
	return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

/** Case-insensitive equality of two NUL-terminated words. */
static int vg_GG_Same(const char *a, const char *b)
{
	while (*a && *b)
	{
		if (vg_GG_Lower(*a) != vg_GG_Lower(*b))
		{
			return 0;
		}
		a++;
		b++;
	}
	return *a == *b;
}

int vg_GG_WeaponByName(const char *name)
{
	int i;

	if (!name || !name[0])
	{
		return -1;
	}
	for (i = 0; i < VG_GGW_COUNT; i++)
	{
		/* The two grenade rows have no word: "grenade" is the team word. */
		if (s_vg_ggw[i].word[0] && vg_GG_Same(name, s_vg_ggw[i].word))
		{
			return i;
		}
	}
	for (i = 0; i < (int)(sizeof(s_vg_ggw_alias) / sizeof(s_vg_ggw_alias[0])); i++)
	{
		if (vg_GG_Same(name, s_vg_ggw_alias[i].word))
		{
			return s_vg_ggw_alias[i].id;
		}
	}
	return -1;
}

const char *vg_GG_WeaponWord(int id)
{
	if (id < 0 || id >= VG_GGW_COUNT)
	{
		return "?";
	}
	/* The exact grenades are only ever reached through "grenade". */
	return s_vg_ggw[id].word[0] ? s_vg_ggw[id].word : "grenade";
}

const char *vg_GG_WeaponDisplay(int id)
{
	return (id >= 0 && id < VG_GGW_COUNT) ? s_vg_ggw[id].display : "?";
}

int vg_GG_Resolve(int id, int team)
{
	if (id < 0 || id >= VG_GGW_COUNT)
	{
		return -1;
	}
	return team == 2 ? s_vg_ggw[id].allies : s_vg_ggw[id].axis;
}

int vg_GG_IsKnife(int id)
{
	return vg_GG_Resolve(id, 1) == VG_GGW_KNIFE;
}

/* ------------------------------------------------------------------ */
/* Ladder                                                             */
/* ------------------------------------------------------------------ */

/** Separators of a ladder string (see vg_GG_ParseLadder for '+'). */
static int vg_GG_IsSep(char c)
{
	return c == ' ' || c == '\t' || c == ',' || c == '+' || c == ';' || c == '\n' || c == '\r';
}

/** Append a word to the "bad" list without overflowing it. */
static void vg_GG_AddBad(char *bad, int badSize, const char *word)
{
	int have, need;

	if (!bad || badSize <= 0)
	{
		return;
	}
	have = (int)strlen(bad);
	need = (int)strlen(word) + (have ? 1 : 0);
	if (have + need >= badSize)
	{
		return;   /* the log line names the first ones; enough to find the typo */
	}
	if (have)
	{
		bad[have++] = ' ';
	}
	strcpy(bad + have, word);
}

int vg_GG_ParseLadder(const char *in, vg_gg_ladder_t *out, char *bad, int badSize, int *overflow)
{
	char word[32];
	int  unknown = 0, len, id;

	out->n = 0;
	if (bad && badSize > 0)
	{
		bad[0] = '\0';
	}
	if (overflow)
	{
		*overflow = 0;
	}
	if (!in)
	{
		return 0;
	}
	while (*in)
	{
		while (*in && vg_GG_IsSep(*in))
		{
			in++;
		}
		if (!*in)
		{
			break;
		}
		len = 0;
		while (*in && !vg_GG_IsSep(*in))
		{
			/* A word longer than any weapon name is unknown anyway; keep
			 * its start for the warning and skip the rest. */
			if (len < (int)sizeof(word) - 1)
			{
				word[len++] = *in;
			}
			in++;
		}
		word[len] = '\0';
		id = vg_GG_WeaponByName(word);
		if (id < 0)
		{
			unknown++;
			vg_GG_AddBad(bad, badSize, word);
			continue;
		}
		if (out->n >= VG_GG_MAX_STEPS)
		{
			if (overflow)
			{
				*overflow = 1;
			}
			continue;
		}
		out->w[out->n++] = (unsigned char)id;
	}
	return unknown;
}

void vg_GG_LadderWords(const vg_gg_ladder_t *l, char *out, int size)
{
	int i, have, need;

	if (!out || size <= 0)
	{
		return;
	}
	out[0] = '\0';
	for (i = 0; l && i < l->n; i++)
	{
		const char *w = vg_GG_WeaponWord(l->w[i]);

		have = (int)strlen(out);
		need = (int)strlen(w) + (i ? 1 : 0);
		if (have + need >= size)
		{
			return;
		}
		if (i)
		{
			out[have++] = ',';
		}
		strcpy(out + have, w);
	}
}

/* ------------------------------------------------------------------ */
/* Bots                                                               */
/* ------------------------------------------------------------------ */

int vg_GG_BotWeapon(int wanted, int wantedKnife, int step, int stepKnife, int stepReady, int knifeFight)
{
	/* The rule moved into the framework core in v0.22.0 (vg_Mode_BotWeapon,
	 * bg_vg_mode.c) so One in the Chamber's bots use the same fix. Gun
	 * Game passes no knife (0): an empty step weapon keeps whatever the
	 * bot asked for until the _ammoregen refill, exactly as before. */
	return vg_Mode_BotWeapon(wanted, wantedKnife, step, stepKnife, stepReady, knifeFight, 0);
}

/* ------------------------------------------------------------------ */
/* Kills and steps                                                    */
/* ------------------------------------------------------------------ */

int vg_GG_KillsNeeded(const vg_gg_rules_t *r, int steps, int step)
{
	int k = r->killsPerStep < 1 ? 1 : r->killsPerStep;

	/* The last step is the one decisive kill (the knife in the default
	 * ladder): with "3 kills per step" a knife finale would otherwise
	 * drag on and the race would be decided by who survives longest. */
	return step >= steps - 1 ? 1 : k;
}

/** Move a player one step down (never below the first); 1 when the step changed. */
static int vg_GG_Down(vg_gg_pl_t *p)
{
	p->kills = 0;
	if (p->step > 0)
	{
		p->step--;
		return 1;
	}
	return 0;
}

int vg_GG_Kill(const vg_gg_rules_t *r, int steps, vg_gg_pl_t *killer, vg_gg_pl_t *victim, int kind)
{
	int last, f = 0;

	if (!r || !killer || steps < 1)
	{
		return 0;
	}
	/* A ladder that got shorter mid-round (the operator changed it):
	 * clamp first so every rule below sees a valid step. */
	if (killer->step >= steps)
	{
		killer->step  = steps - 1;
		killer->kills = 0;
	}
	if (killer->step < 0)
	{
		killer->step = 0;
	}
	last = steps - 1;

	switch (kind)
	{
	case VG_GG_K_STEP:
		killer->kills++;
		if (killer->kills < vg_GG_KillsNeeded(r, steps, killer->step))
		{
			return VG_GG_F_KILL;
		}
		if (killer->step >= last)
		{
			/* Finished the last step: the race is won. The state stays on
			 * the last step (the HUD shows "16/16" on the banner). */
			killer->kills = 0;
			return VG_GG_F_WIN;
		}
		killer->step++;
		killer->kills = 0;
		f             = VG_GG_F_UP;
		if (killer->step == last)
		{
			f |= VG_GG_F_LAST;
		}
		return f;

	case VG_GG_K_KNIFE:
		if (!r->knifeSteal)
		{
			return 0;
		}
		/* The victim always pays (if he has a step to lose) ... */
		if (victim && vg_GG_Down(victim))
		{
			f |= VG_GG_F_STOLEN;
		}
		/* ... the killer gains a whole step, except on the last one:
		 * the finale must be won with the last step's own weapon, a
		 * knife kill there must not "skip" it. */
		if (killer->step < last)
		{
			killer->step++;
			killer->kills = 0;
			f            |= VG_GG_F_UP;
			if (killer->step == last)
			{
				f |= VG_GG_F_LAST;
			}
		}
		return f;

	case VG_GG_K_SUICIDE:
	case VG_GG_K_TEAMKILL:
		if (!r->suicideDemote)
		{
			return 0;
		}
		return vg_GG_Down(killer) ? VG_GG_F_DOWN : 0;

	default:
		return 0;
	}
}

int vg_GG_Leader(const vg_gg_pl_t *pl, const int *active, int n, int *tied)
{
	int i, best = -1;

	if (tied)
	{
		*tied = 0;
	}
	for (i = 0; i < n; i++)
	{
		if (!active[i])
		{
			continue;
		}
		if (best < 0 || pl[i].step > pl[best].step
		    || (pl[i].step == pl[best].step && pl[i].kills > pl[best].kills))
		{
			best = i;
			if (tied)
			{
				*tied = 0;
			}
		}
		else if (pl[i].step == pl[best].step && pl[i].kills == pl[best].kills && tied)
		{
			*tied = 1;
		}
	}
	return best;
}

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

void vg_GG_Reset(vg_gg_round_t *r)
{
	memset(r, 0, sizeof(*r));
	r->phase  = VG_GG_PH_OFF;
	r->winner = -1;
}

/** Enter the countdown before a round. */
static int vg_GG_ToPrep(vg_gg_round_t *r, const vg_gg_in_t *in)
{
	r->phase    = VG_GG_PH_PREP;
	r->phaseEnd = in->now + (in->prepMs > 0 ? in->prepMs : 0);
	return VG_GG_EV_PREP;
}

static int vg_GG_ToWait(vg_gg_round_t *r)
{
	r->phase    = VG_GG_PH_WAIT;
	r->phaseEnd = 0;
	return VG_GG_EV_WAIT;
}

int vg_GG_EndNow(vg_gg_round_t *r, int now, int endMs, int winner, int reason)
{
	if (r->phase != VG_GG_PH_PLAY)
	{
		return 0;
	}
	r->phase    = VG_GG_PH_END;
	r->phaseEnd = now + (endMs > 0 ? endMs : 0);
	r->winner   = winner;
	r->reason   = reason;
	return VG_GG_EV_ROUND_END;
}

int vg_GG_Step(vg_gg_round_t *r, const vg_gg_in_t *in)
{
	int ev  = 0;
	int min = in->minPlayers < 1 ? 1 : in->minPlayers;

	if (!in->active)
	{
		/* Deselected, warmup, intermission: forget the race (the round
		 * counter and the map-end flag stay for this map). */
		if (r->phase != VG_GG_PH_OFF)
		{
			r->phase    = VG_GG_PH_OFF;
			r->phaseEnd = 0;
			ev         |= VG_GG_EV_STOP;
		}
		return ev;
	}

	if (r->phase == VG_GG_PH_OFF)
	{
		ev |= VG_GG_EV_BEGIN;
		ev |= vg_GG_ToWait(r);
	}

	switch (r->phase)
	{
	case VG_GG_PH_WAIT:
		if (in->players >= min)
		{
			ev |= vg_GG_ToPrep(r, in);
		}
		break;
	case VG_GG_PH_PREP:
		if (in->players < min)
		{
			ev |= vg_GG_ToWait(r);
		}
		else if (in->now >= r->phaseEnd)
		{
			r->phase    = VG_GG_PH_PLAY;
			r->phaseEnd = 0;
			r->round++;
			r->winner = -1;
			r->reason = VG_GG_R_NONE;
			ev       |= VG_GG_EV_ROUND_START;
		}
		break;
	case VG_GG_PH_PLAY:
		if (in->finisher >= 0)
		{
			ev |= vg_GG_EndNow(r, in->now, in->endMs, in->finisher, VG_GG_R_LADDER);
		}
		else if (in->players < min)
		{
			/* Too few players to race (everyone else left): the round is
			 * void, nobody wins it. */
			ev |= vg_GG_EndNow(r, in->now, in->endMs, -1, VG_GG_R_ABORT);
		}
		break;
	case VG_GG_PH_END:
		if (in->now < r->phaseEnd || r->mapEnded)
		{
			break;
		}
		/* Only a round with a result counts toward the round limit
		 * check; an aborted round was still started, so the counter is
		 * "rounds started" like the framework's "round N of M". */
		if (in->maxRounds > 0 && r->round >= in->maxRounds)
		{
			r->mapEnded = 1;
			ev         |= VG_GG_EV_MAPEND;
		}
		else if (in->players >= min)
		{
			ev |= vg_GG_ToPrep(r, in);
		}
		else
		{
			ev |= vg_GG_ToWait(r);
		}
		break;
	default:
		break;
	}
	return ev;
}

/* ------------------------------------------------------------------ */
/* Configstring                                                       */
/* ------------------------------------------------------------------ */

static const char s_vg_gg_b36[] = "0123456789abcdefghijklmnopqrstuvwxyz";

/** Value of a base-36 digit, -1 for anything else. */
static int vg_GG_B36(char c)
{
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	if (c >= 'a' && c <= 'z')
	{
		return c - 'a' + 10;
	}
	return -1;
}

int vg_GG_PackCS(char *out, int size, const vg_gg_cs_t *s)
{
	int  i, n = 0;
	char num[8];
	int  lead;

	if (!out || size <= 0 || !s || s->ladder.n < 1 || s->ladder.n > VG_GG_MAX_STEPS
	    || s->numSlots < 0 || s->numSlots > VG_GG_MAX_SLOTS)
	{
		return 0;
	}
	/* ladder + ' ' + leader (max "-1"/"63") + ' ' + steps + NUL */
	if (size < s->ladder.n + 1 + 3 + 1 + s->numSlots + 1)
	{
		out[0] = '\0';
		return 0;
	}
	for (i = 0; i < s->ladder.n; i++)
	{
		if (s->ladder.w[i] >= VG_GGW_COUNT)
		{
			out[0] = '\0';
			return 0;
		}
		out[n++] = s_vg_gg_b36[s->ladder.w[i]];
	}
	out[n++] = ' ';
	lead     = (s->leader >= 0 && s->leader < VG_GG_MAX_SLOTS) ? s->leader : -1;
	if (lead < 0)
	{
		strcpy(num, "-1");
	}
	else if (lead < 10)
	{
		num[0] = (char)('0' + lead);
		num[1] = '\0';
	}
	else
	{
		num[0] = (char)('0' + lead / 10);
		num[1] = (char)('0' + lead % 10);
		num[2] = '\0';
	}
	strcpy(out + n, num);
	n       += (int)strlen(num);
	out[n++] = ' ';
	for (i = 0; i < s->numSlots; i++)
	{
		int st = s->step[i];

		out[n++] = (st < 0 || st >= s->ladder.n) ? '-' : s_vg_gg_b36[st];
	}
	/* No slots at all would end the value in a blank, which the info
	 * string keeps but a reader might trim: mark it. */
	if (s->numSlots == 0)
	{
		out[n++] = '-';
	}
	out[n] = '\0';
	return n;
}

int vg_GG_UnpackCS(const char *in, vg_gg_cs_t *s)
{
	const char *p;
	int        i, v, lead = 0, neg = 0, digits = 0;

	memset(s, 0, sizeof(*s));
	s->leader = -1;
	if (!in || !in[0])
	{
		return 0;
	}
	/* ladder */
	for (p = in; *p && *p != ' '; p++)
	{
		v = vg_GG_B36(*p);
		if (v < 0 || v >= VG_GGW_COUNT || s->ladder.n >= VG_GG_MAX_STEPS)
		{
			goto bad;
		}
		s->ladder.w[s->ladder.n++] = (unsigned char)v;
	}
	if (*p != ' ' || s->ladder.n < 1)
	{
		goto bad;
	}
	p++;
	/* leader */
	if (*p == '-')
	{
		neg = 1;
		p++;
	}
	while (*p >= '0' && *p <= '9' && digits < 3)
	{
		lead = lead * 10 + (*p - '0');
		p++;
		digits++;
	}
	if (!digits || *p != ' ')
	{
		goto bad;
	}
	if (neg)
	{
		if (lead != 1)
		{
			goto bad;
		}
		s->leader = -1;
	}
	else
	{
		if (lead >= VG_GG_MAX_SLOTS)
		{
			goto bad;
		}
		s->leader = lead;
	}
	p++;
	/* steps */
	for (i = 0; *p; p++, i++)
	{
		if (i >= VG_GG_MAX_SLOTS)
		{
			goto bad;
		}
		if (*p == '-')
		{
			s->step[i] = -1;
			continue;
		}
		v = vg_GG_B36(*p);
		if (v < 0 || v >= s->ladder.n)
		{
			goto bad;
		}
		s->step[i] = (signed char)v;
	}
	s->numSlots = i;
	return 1;

bad:
	memset(s, 0, sizeof(*s));
	s->leader = -1;
	return 0;
}

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/*
 * Every number of the mode as a cvar (owner rule: "every number a
 * cvar"). Names, defaults and clamps live in this one table so the
 * registration, the reads and the docs cannot drift apart. The
 * defaults are the "classic" Gun Game; the cup default does not matter
 * (a cup server never runs a mode).
 */
static const vg_gg_setting_def_t s_vg_gg_settings[VG_GG_NUM_SETTINGS] =
{
	{ "vg_mode_gungame_killsperstep",  "1", 1,  10  },
	{ "vg_mode_gungame_knifesteal",    "1", 0,  1   },
	{ "vg_mode_gungame_suicidedemote", "1", 0,  1   },
	{ "vg_mode_gungame_spawnprotect",  "2", 0,  10  },
	{ "vg_mode_gungame_refill",        "1", 0,  1   },
	{ "vg_mode_gungame_ammoregen",     "3", 0,  60  },
	{ "vg_mode_gungame_freecharge",    "1", 0,  1   },
	{ "vg_mode_gungame_classtools",    "0", 0,  1   },
	{ "vg_mode_gungame_teamwin",       "1", 0,  1   },
	{ "vg_mode_gungame_rounds",        "1", 0,  100 },
	{ "vg_mode_gungame_respawn",       "2", -1, 30  },
	{ "vg_mode_gungame_preptime",      "5", 0,  60  },
	{ "vg_mode_gungame_endtime",       "6", 3,  60  },
	{ "vg_mode_gungame_minplayers",    "2", 1,  64  },
	/* v0.22.0 map clock (bg_vg_mode.h "Map clock"): -1 = the map's own
	 * timelimit, the behaviour before; servers opt in to 0 / N. Appended
	 * last so every older index (and the docs order) stays. */
	{ "vg_mode_gungame_maptime", "-1", -1, 1440 }
};

const vg_gg_setting_def_t *vg_GG_Setting(int i)
{
	return (i >= 0 && i < VG_GG_NUM_SETTINGS) ? &s_vg_gg_settings[i] : NULL;
}

int vg_GG_Clamp(int i, int value)
{
	const vg_gg_setting_def_t *d = vg_GG_Setting(i);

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
