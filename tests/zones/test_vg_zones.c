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


/* Unit test of bg_vg_zones.c. */

#include <stdio.h>
#include <string.h>

#include "bg_vg_zones.h"

static int s_n, s_bad;

static void num(int got, int want, const char *what)
{
	s_n++;
	if (got != want)
	{
		s_bad++;
		printf("FAIL %s: %d, want %d\n", what, got, want);
	}
}

int main(void)
{
	static const char *const bad[] = { "", "1", "1 2 3 4", "1 2 3 0 5", "1 2 3 4 -5", "1 2 3 4 5x", "1 2 3 4 5;6", "a" };
	vg_dz_t d[VG_DZ_MAX], e[VG_DZ_MAX + 1];
	char    buf[900];
	int     i;

	d[0].x = 100;
	d[0].y = -200;
	d[0].z = 50;
	d[0].radius = 300;
	d[0].end = 0;
	num(vg_DZ_Inside(&d[0], 100, -200, 50, 0), 1, "middle");
	num(vg_DZ_Inside(&d[0], 400, -200, 50, 0), 1, "edge");
	num(vg_DZ_Inside(&d[0], 401, -200, 50, 0), 0, "outside");
	num(vg_DZ_Inside(&d[0], 320, 20, 50, 0), 0, "a circle, not a square");
	num(vg_DZ_Inside(&d[0], 401, -200, 50, 1), 1, "leaving takes more");
	num(vg_DZ_Inside(&d[0], 465, -200, 50, 1), 0, "gone");
	num(vg_DZ_Inside(&d[0], 100, -200, -251, 0), 0, "tunnel below");
	num(vg_DZ_Inside(&d[0], 100, -200, 351, 0), 0, "bridge above");

	/* the longest message there can be fits a server command */
	for (i = 0; i < VG_DZ_MAX; i++)
	{
		d[i].x = -65535;
		d[i].y = -65535 + i;
		d[i].z = -65535;
		d[i].radius = 2000;
		d[i].end = 2000000000 + i;
	}
	num(vg_DZ_Pack(buf, sizeof(buf), d, VG_DZ_MAX), 1, "pack");
	num((int)strlen(buf) < 900, 1, "short enough");
	num(vg_DZ_Unpack(buf, e, VG_DZ_MAX), VG_DZ_MAX, "unpack");
	num(memcmp(d, e, sizeof(d)), 0, "same");
	num(vg_DZ_Unpack(buf, e, 3), 3, "limit kept");
	num(vg_DZ_Pack(buf, 40, d, VG_DZ_MAX), 0, "no room");
	num(buf[0], 0, "and empty then");
	num(vg_DZ_Pack(buf, sizeof(buf), d, 0), 1, "none");
	num(vg_DZ_Unpack(buf, e, VG_DZ_MAX), 0, "none back");
	for (i = 0; i < (int)(sizeof(bad) / sizeof(bad[0])); i++)
	{
		num(vg_DZ_Unpack(bad[i], e, VG_DZ_MAX), 0, bad[i]);
	}
	num(vg_DZ_Unpack(NULL, e, VG_DZ_MAX), 0, "NULL");

	printf("zones: %d checks, %d failed\n", s_n, s_bad);
	return s_bad != 0;
}
