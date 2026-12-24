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
 * bg_vg_zones.c - fun mode danger zones, shared part, see bg_vg_zones.h.
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_zones.h"

int vg_DZ_Inside(const vg_dz_t *d, float x, float y, float z, int wasIn)
{
	float r  = (float)(d->radius + (wasIn ? VG_DZ_LEAVE : 0));
	float dx = x - (float)d->x, dy = y - (float)d->y, dz = z - (float)d->z;

	return dx * dx + dy * dy <= r * r && dz <= r && dz >= -r;
}

int vg_DZ_Pack(char *out, int size, const vg_dz_t *d, int num)
{
	char one[96];
	int  i, len = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	for (i = 0; i < num; i++)
	{
		int n;

		sprintf(one, "%s%d %d %d %d %d", i ? ";" : "", d[i].x, d[i].y, d[i].z, d[i].radius, d[i].end);
		n = (int)strlen(one);
		if (len + n >= size)
		{
			out[0] = '\0';
			return 0;
		}
		strcpy(out + len, one);
		len += n;
	}
	return 1;
}

int vg_DZ_Unpack(const char *in, vg_dz_t *d, int max)
{
	int n = 0;

	while (in && *in && n < max)
	{
		int used = 0;

		if (sscanf(in, "%d %d %d %d %d%n", &d[n].x, &d[n].y, &d[n].z, &d[n].radius, &d[n].end, &used) != 5
		    || d[n].radius <= 0 || d[n].end < 0 || (in[used] && in[used] != ';'))
		{
			return 0;   /* never draw half of a broken message */
		}
		n++;
		in += used;
		if (*in == ';')
		{
			in++;
		}
	}
	return n;
}
