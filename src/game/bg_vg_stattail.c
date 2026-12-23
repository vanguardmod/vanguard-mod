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


/* bg_vg_stattail.c - see bg_vg_stattail.h. */

#include <stdio.h>
#include <string.h>
#include "bg_vg_stattail.h"

void vg_StatTail_Build(char out[VG_STAIL_MAX], const char *name, const int *v, int n)
{
	int i, len;

	len = sprintf(out, " %.5s", name);
	for (i = 0; i < n && i < VG_STAIL_VALUES; i++)
	{
		len += sprintf(out + len, " %d", v[i] < 0 ? 0 : (v[i] > 999999 ? 999999 : v[i]));
	}
}

int vg_StatTail_Parse(const char *(*argv)(int idx), int idx, const char *name, int *v, int n)
{
	const char *a = argv(idx);
	int        i, at;

	for (i = 0; i < n; i++)
	{
		v[i] = 0;
	}
	if (!a || strcmp(a, name))
	{
		return 0;
	}
	for (i = 0; i < n; i++)
	{
		a  = argv(idx + 1 + i);
		at = 0;
		if (!a || sscanf(a, "%6d%n", &v[i], &at) != 1 || a[at] || v[i] < 0)
		{
			for (i = 0; i < n; i++)
			{
				v[i] = 0;      /* no half tail */
			}
			return 0;
		}
	}
	return 1;
}
