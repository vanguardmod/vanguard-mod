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
 * bg_vg_tdm.c - rules of the game mode Team Deathmatch, see bg_vg_tdm.h.
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_tdm.h"

static const vg_tdm_setting_def_t s_tdm[VG_TDM_NUM_SETTINGS] =
{
	{ "vg_mode_tdm_type",      "2",   1,  3    },
	/* At least 1: 0 would win the map before the first kill. */
	{ "vg_mode_tdm_score",     "100", 1,  9999 },
	{ "vg_mode_tdm_objective", "20",  0,  1000 },
	{ "vg_mode_tdm_negative",  "1",   0,  1    },
	{ "vg_mode_tdm_selfkill",  "1",   0,  1    },
	{ "vg_mode_tdm_mapvote",   "0",   0,  1    },
	{ "vg_mode_tdm_maptime",   "-1",  -1, 1440 }
};

const vg_tdm_setting_def_t *vg_TDM_Setting(int i)
{
	return (i >= 0 && i < VG_TDM_NUM_SETTINGS) ? &s_tdm[i] : NULL;
}

int vg_TDM_Clamp(int i, int value)
{
	const vg_tdm_setting_def_t *d = vg_TDM_Setting(i);

	if (!d)
	{
		return 0;
	}
	return value < d->min ? d->min : (value > d->max ? d->max : value);
}

int vg_TDM_Death(int victimTeam, int killerTeam, int self, int negative, int *points)
{
	*points = 0;
	if (victimTeam != 1 && victimTeam != 2)
	{
		return 0;
	}
	if (self || killerTeam == victimTeam)
	{
		/* The point goes away from the own team instead of to the enemy:
		 * otherwise a player could feed the other side. */
		if (!negative)
		{
			return 0;
		}
		*points = -1;
		return victimTeam;
	}
	if (killerTeam != 1 && killerTeam != 2)
	{
		return 0;   /* the map or an admin killed him: nobody's point */
	}
	*points = 1;
	return killerTeam;
}

int vg_TDM_TargetCounts(int type, int clockMs)
{
	return type != VG_TDM_TYPE_TIME || clockMs <= 0;
}

int vg_TDM_TargetWinner(int axis, int allies, int target)
{
	if (target <= 0 || (axis < target && allies < target) || axis == allies)
	{
		return VG_TDM_WIN_NONE;
	}
	return axis > allies ? VG_TDM_WIN_AXIS : VG_TDM_WIN_ALLIES;
}

int vg_TDM_Leader(int axis, int allies)
{
	return axis == allies ? VG_TDM_WIN_DRAW : (axis > allies ? VG_TDM_WIN_AXIS : VG_TDM_WIN_ALLIES);
}

int vg_TDM_MapClock(int type, int target, int maptime, int *roundLimit)
{
	if (type == VG_TDM_TYPE_SCORE)
	{
		*roundLimit = target;
		return 0;
	}
	*roundLimit = type == VG_TDM_TYPE_BOTH ? target : 0;
	return maptime;
}

static int vg_TDM_CSValid(const vg_tdm_cs_t *s)
{
	return s->axis >= -VG_TDM_SCORE_MAX && s->axis <= VG_TDM_SCORE_MAX
	       && s->allies >= -VG_TDM_SCORE_MAX && s->allies <= VG_TDM_SCORE_MAX
	       && s->target >= 0 && s->target <= VG_TDM_SCORE_MAX;
}

int vg_TDM_PackCS(char *out, int size, const vg_tdm_cs_t *s)
{
	char tmp[64];

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || !vg_TDM_CSValid(s))
	{
		return 0;
	}
	/* The range check above keeps this far below 64 characters. */
	sprintf(tmp, "%d %d %d", s->axis, s->allies, s->target);
	if ((int)strlen(tmp) >= size)
	{
		return 0;
	}
	strcpy(out, tmp);
	return (int)strlen(out);
}

int vg_TDM_UnpackCS(const char *in, vg_tdm_cs_t *s)
{
	int  n = 0;
	char end;

	memset(s, 0, sizeof(*s));
	/* Length first: with a bounded string the %d below cannot overflow far
	 * enough to matter, and the range check rejects the rest. */
	if (!in || !in[0] || strlen(in) > 24
	    || sscanf(in, "%6d %6d %6d%n%c", &s->axis, &s->allies, &s->target, &n, &end) != 3
	    || !vg_TDM_CSValid(s))
	{
		memset(s, 0, sizeof(*s));
		return 0;
	}
	return 1;
}
