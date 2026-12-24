/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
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
 * bg_vg_dm.c - rules of the game mode Deathmatch, see bg_vg_dm.h.
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_dm.h"

static const vg_dm_setting_def_t s_dm[VG_DM_NUM_SETTINGS] =
{
	{ "vg_mode_dm_score",    "30", 0,  9999 },
	{ "vg_mode_dm_negative", "1",  0,  1    },
	{ "vg_mode_dm_respawn",  "3",  -1, 60   },
	{ "vg_mode_dm_selfkill", "1",  0,  1    },
	{ "vg_mode_dm_mapvote",  "0",  0,  1    },
	{ "vg_mode_dm_maptime",  "-1", -1, 1440 }
};

const vg_dm_setting_def_t *vg_DM_Setting(int i)
{
	return (i >= 0 && i < VG_DM_NUM_SETTINGS) ? &s_dm[i] : NULL;
}

int vg_DM_Clamp(int i, int value)
{
	const vg_dm_setting_def_t *d = vg_DM_Setting(i);

	if (!d)
	{
		return 0;
	}
	return value < d->min ? d->min : (value > d->max ? d->max : value);
}

int vg_DM_Leader(const int *kills, const unsigned char *plays, int n, int *second)
{
	int i, best = -1, tie = 0, other = 0, any = 0;

	for (i = 0; i < n; i++)
	{
		if (!plays[i])
		{
			continue;
		}
		if (best < 0 || kills[i] > kills[best])
		{
			if (best >= 0)
			{
				other = kills[best];
				any   = 1;
			}
			best = i;
			tie  = 0;
			continue;
		}
		tie |= kills[i] == kills[best];
		if (!any || kills[i] > other)
		{
			other = kills[i];
			any   = 1;
		}
	}
	*second = any ? other : 0;
	return tie ? -1 : best;
}

int vg_DM_Place(const int *kills, const unsigned char *plays, int n, int slot)
{
	int i, place = 1;

	for (i = 0; i < n; i++)
	{
		if (plays[i] && i != slot && kills[i] > kills[slot])
		{
			place++;
		}
	}
	return place;
}

static int vg_DM_CSValid(const vg_dm_cs_t *s)
{
	return s->target >= 0 && s->target <= VG_DM_KILLS_MAX && s->slot >= -1 && s->slot < 64
	       && s->kills >= -VG_DM_KILLS_MAX && s->kills <= VG_DM_KILLS_MAX;
}

int vg_DM_PackCS(char *out, int size, const vg_dm_cs_t *s)
{
	char tmp[64];

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || !vg_DM_CSValid(s))
	{
		return 0;
	}
	sprintf(tmp, "%d %d %d", s->target, s->slot, s->kills);
	if ((int)strlen(tmp) >= size)
	{
		return 0;
	}
	strcpy(out, tmp);
	return (int)strlen(out);
}

int vg_DM_UnpackCS(const char *in, vg_dm_cs_t *s)
{
	int  n = 0;
	char end;

	memset(s, 0, sizeof(*s));
	/* Length first, as in vg_TDM_UnpackCS. */
	if (!in || !in[0] || strlen(in) > 20
	    || sscanf(in, "%5d %3d %6d%n%c", &s->target, &s->slot, &s->kills, &n, &end) != 3
	    || !vg_DM_CSValid(s))
	{
		memset(s, 0, sizeof(*s));
		s->slot = -1;
		return 0;
	}
	return 1;
}
