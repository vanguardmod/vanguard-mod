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
 * test_vg_tuning.c - unit tests of src/game/bg_vg_tuning.c.
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_tuning.h"

static int s_fail, s_count;

static void check(int ok, const char *what)
{
	s_count++;
	if (!ok)
	{
		s_fail++;
		printf("FAIL: %s\n", what);
	}
}

/* Stamina gained in `seconds` at a fixed frame length. */
static int gain(int msec, int seconds, int start, int rate, int percent)
{
	int t = start, sum = 0, end = start + seconds * 1000;

	while (t < end)
	{
		int step = t + msec > end ? end - t : msec;

		t   += step;
		sum += vg_TU_StaminaGain(t, step, rate, percent);
	}
	return sum;
}

int main(void)
{
	int i, j;

	/* table */
	for (i = 0; i < VG_DG_COUNT; i++)
	{
		const vg_dmgGroupDef_t *g = vg_TU_Group(i);

		check(g && !strncmp(g->dmgCvar, "vg_fun_dmg_", 11), "group has a damage cvar");
		check(g && g->reflectBit > 0 && (g->reflectBit & ~VG_RF_ALL) == 0, "group has a reflect bit");
		check(g && (g->radiusCvar != NULL) == (i >= VG_DG_GRENADE), "exactly the explosives have a radius");
		for (j = 0; j < i; j++)
		{
			check(strcmp(g->dmgCvar, vg_TU_Group(j)->dmgCvar) != 0, "damage cvar names are unique");
		}
	}
	check(!vg_TU_Group(-1) && !vg_TU_Group(VG_DG_COUNT), "out of range");
	check(!strcmp(vg_TU_Group(VG_DG_SMG)->dmgCvar, "vg_fun_dmg_smg"), "enum and table agree (smg)");
	check(!strcmp(vg_TU_Group(VG_DG_PANZER)->radiusCvar, "vg_fun_radius_panzer"), "enum and table agree (panzer)");
	check(!strcmp(vg_TU_Group(VG_DG_ARTILLERY)->dmgCvar, "vg_fun_dmg_artillery"), "enum and table agree (artillery)");

	/* settings */
	check(vg_TU_ClampSetting(-1) == VG_TU_STOCK && vg_TU_ClampSetting(-50) == VG_TU_STOCK, "below 0 = stock");
	check(vg_TU_ClampSetting(0) == 0 && vg_TU_ClampSetting(99999) == VG_TU_MAX, "0 is a value, top is clamped");

	/* damage */
	check(vg_TU_Scale(18, 18, VG_TU_STOCK) == 18, "stock setting");
	check(vg_TU_Scale(18, 18, 18) == 18, "same as stock");
	check(vg_TU_Scale(18, 18, 25) == 25 && vg_TU_Scale(18, 18, 9) == 9, "a full hit does exactly the setting");
	check(vg_TU_Scale(20, 10, 15) == 30, "the covert ops' double stab stays double");
	check(vg_TU_Scale(125, 250, 100) == 50, "half way out of a blast stays half");
	check(vg_TU_Scale(1, 250, 10) == 1, "a hit never rounds away");
	check(vg_TU_Scale(18, 18, 0) == 0, "0 = no damage");
	check(vg_TU_Scale(18, 0, 50) == 18 && vg_TU_Scale(0, 18, 50) == 0, "nothing to scale");

	/* radius */
	check(vg_TU_Radius(300.0f, 300, VG_TU_STOCK) == 300.0f, "stock radius");
	check(vg_TU_Radius(300.0f, 300, 600) == 600.0f && vg_TU_Radius(150.0f, 300, 600) == 300.0f, "radius in proportion");
	check(vg_TU_Radius(300.0f, 300, 0) == 1.0f, "radius never 0 (callers divide by it)");

	/* headshots: legacy detection has a minimum of 50, the hit regions none */
	check(vg_TU_Headshot(18, 50, 0, 0.0f, 50) == 50 && vg_TU_Headshot(18, 36, 0, 0.0f, 0) == 36, "stock headshots");
	check(vg_TU_Headshot(18, 50, 80, 0.0f, 50) == 80, "own minimum");
	check(vg_TU_Headshot(50, 100, 80, 0.0f, 50) == 100, "own minimum only lifts weak hits");
	check(vg_TU_Headshot(50, 100, 0, 3.0f, 50) == 150, "own multiplier");
	check(vg_TU_Headshot(18, 50, 0, 1.0f, 50) == 50, "own multiplier keeps the stock minimum");
	check(vg_TU_Headshot(18, 50, 1, 1.0f, 50) == 18, "both set");

	/* reflection */
	check(vg_TU_Reflect(18, 0.0f) == 0 && vg_TU_Reflect(0, 1.0f) == 0, "nothing comes back");
	check(vg_TU_Reflect(18, 1.0f) == 18 && vg_TU_Reflect(18, 0.5f) == 9, "full and half");
	check(vg_TU_Reflect(1, 0.1f) == 1, "at least 1");

	/* stamina: the same total at every frame rate and server time */
	check(gain(8, 10, 0, 500, 100) == 5000, "125 fps, stock speed");
	check(gain(3, 10, 0, 500, 100) == 5000 && gain(3, 10, 0, 500, 10) == 500, "333 fps, also at 10 %");
	check(gain(50, 10, 1234, 800, 200) == 16000, "20 fps, double");
	check(gain(8, 10, 2000000000, 500, 1000) == 50000, "after 23 days");
	check(vg_TU_StaminaGain(1000, 8, 500, 0) == 0 && vg_TU_StaminaGain(1000, 0, 500, 100) == 0, "no gain");
	for (i = 0; i < 3000; i++)
	{
		check(vg_TU_StaminaGain(i, 7, 500, 30) >= 0, "never negative");
	}

	/* hit sound */
	check(vg_TU_HitLevel(0) == 0 && vg_TU_HitLevel(1) == 1 && vg_TU_HitLevel(10) == 1
	      && vg_TU_HitLevel(11) == 2 && vg_TU_HitLevel(5000) == 15, "levels");
	for (i = 0; i <= 15; i++)
	{
		int parm = 3 | (i << 2);

		check(parm < 256 && VG_HIT_TYPE(parm) == 3 && VG_HIT_LEVEL(parm) == i, "type and level fit into one byte");
		check(i < 2 || vg_TU_HitVolume(i) >= vg_TU_HitVolume(i - 1), "more damage is never softer");
		check(vg_TU_HitVolume(i) > 0 && vg_TU_HitVolume(i) <= 255, "volume range of the engine");
	}
	check(VG_HIT_TYPE(2) == 2 && VG_HIT_LEVEL(2) == 0 && vg_TU_HitVolume(0) == 127, "stock event = stock volume");

	printf("%d checks, %d failed\n", s_count, s_fail);
	return s_fail ? 1 : 0;
}
