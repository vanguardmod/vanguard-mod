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
 * test_vg_kinds.c - see run_tests.sh.
 */

#include <math.h>
#include <stdio.h>

#include "bg_vg_kinds.h"

static int s_checks, s_failed;

static void check(int ok, const char *what, int line)
{
	s_checks++;
	if (!ok)
	{
		s_failed++;
		printf("FAILED line %d: %s\n", line, what);
	}
}
#define CHECK(x) check((x) != 0, #x, __LINE__)

#define M(k) (1 << (k))

static void test_pack(void)
{
	int mm, sm, m, s, l;

	/* A cup server and a server without kinds send 0. */
	CHECK(vg_KD_Pack(0, 0, 0, 0, 0) == 0);
	CHECK(vg_KD_Pack(M(VG_KD_MINE_STOCK), 3, M(VG_KD_SMOKE_STOCK), 1, 5) == 0);

	for (mm = 0; mm < 16; mm++)
	{
		for (sm = 0; sm < 4; sm++)
		{
			for (m = -1; m < 5; m++)
			{
				for (s = -1; s < 3; s++)
				{
					for (l = -1; l < 34; l += 7)
					{
						int st = vg_KD_Pack(mm, m, sm, s, l);

						/* Signed 16 bit on the network: never negative. */
						CHECK(st >= 0 && st < 0x8000);
						CHECK(vg_KD_Mask(st, VG_KS_MINE) == (mm == 1 ? 0 : mm));
						CHECK(vg_KD_Mask(st, VG_KS_SMOKE) == (sm == 1 ? 0 : sm));
						CHECK(vg_KD_Get(st, VG_KS_MINE) == (mm == 1 ? 0 : vg_KD_Valid(mm, m)));
						CHECK(vg_KD_Get(st, VG_KS_SMOKE) == (sm == 1 ? 0 : vg_KD_Valid(sm, s)));
						CHECK(vg_KD_TripLeft(st) == ((mm & 8) ? (l < 0 ? 0 : (l > 31 ? 31 : l)) : 0));
					}
				}
			}
		}
	}
}

static void test_valid_next(void)
{
	CHECK(vg_KD_Valid(0xf, 2) == 2);
	CHECK(vg_KD_Valid(0x9, 2) == 0);
	CHECK(vg_KD_Valid(0x8, 0) == 3);   /* trip mines only: no landmine to fall back on */
	CHECK(vg_KD_Valid(0, 3) == 0);
	CHECK(vg_KD_Count(0) == 0 && vg_KD_Count(0xb) == 3);

	CHECK(vg_KD_Next(0xf, 0, 0) == 1);
	CHECK(vg_KD_Next(0x9, 0, 0) == 3);
	CHECK(vg_KD_Next(0x9, 3, 0) == -1);
	CHECK(vg_KD_Next(0x9, 3, 1) == 0);
	CHECK(vg_KD_Next(0x8, 3, 1) == -1);
	CHECK(vg_KD_Next(0, 0, 1) == -1);
}

static void test_press(void)
{
	int next = -5, cur = 0, i;

	/* No kinds, or switched off by the player: the key is the old one. */
	CHECK(vg_KD_Press(0, 0, 1, 0, &next) == VG_KP_STOCK && next == -5);
	CHECK(vg_KD_Press(0x8, 3, 1, 1, &next) == VG_KP_STOCK);
	CHECK(vg_KD_Press(0xf, 0, 0, 0, &next) == VG_KP_STOCK);

	/* landmine, bouncing, gas, trip mine, and round again */
	for (i = 1; i <= 8; i++)
	{
		CHECK(vg_KD_Press(0xf, cur, 1, 0, &next) == VG_KP_KIND);
		cur = next;
		CHECK(cur == i % 4);
	}
	/* With the adrenaline on the same key the last kind leads there. */
	CHECK(vg_KD_Press(0xf, 2, 1, 1, &next) == VG_KP_KIND && next == 3);
	CHECK(vg_KD_Press(0xf, 3, 1, 1, &next) == VG_KP_OTHER);
	/* smoke <-> gas */
	CHECK(vg_KD_Press(0x3, 0, 1, 0, &next) == VG_KP_KIND && next == 1);
	CHECK(vg_KD_Press(0x3, 1, 1, 0, &next) == VG_KP_KIND && next == 0);
}

static void test_gas(void)
{
	int t, last = 0;

	for (t = 0; t < VG_GAS_GROW_MS; t += 50)
	{
		int r = vg_GAS_Radius(t, 200, 10000);

		CHECK(r >= 16 && r >= last && r <= 200);
		last = r;
	}
	CHECK(vg_GAS_Radius(-5, 200, 10000) == 16);
	CHECK(vg_GAS_Radius(VG_GAS_GROW_MS, 200, 10000) == 200);
	CHECK(vg_GAS_Radius(VG_GAS_GROW_MS + 9999, 200, 10000) == 200);
	CHECK(vg_GAS_Radius(VG_GAS_GROW_MS + 10000, 200, 10000) == -1);
	CHECK(vg_GAS_Radius(VG_GAS_GROW_MS + 10000 + VG_GAS_FADE_MS, 200, 10000) == 0);

	/* cgame draws nothing up to 16, and -1 means fading. */
	CHECK(vg_GAS_DrawRadius(-1) == -1 && vg_GAS_DrawRadius(0) == 0);
	for (t = 16; t <= 800; t++)
	{
		int   d    = vg_GAS_DrawRadius(t);
		float seen = d * 0.5f + (16.0f + 1.25f * d * 0.5f) * 0.5f;

		CHECK(d > 16);
		CHECK(t < 32 || fabs(seen - (float)t) < 2.5);
	}
}

static void test_jump(void)
{
	int h;

	for (h = 8; h <= 256; h += 8)
	{
		float v = vg_KD_JumpSpeed((float)h, 800.0f), s = vg_KD_JumpTime((float)h, 800.0f) / 1000.0f;

		CHECK(fabs(v * s - 400.0f * s * s - h) < 1.0);
	}
	CHECK(vg_KD_JumpSpeed(0.0f, 800.0f) == 0.0f && vg_KD_JumpTime(-3.0f, 800.0f) == 0);
}

static void test_list(void)
{
	/* The default: only a key press, only on a server with kinds. */
	CHECK(vg_KD_ListAlpha(VG_WLM_KINDS, 0, 100, 100, 1500) == 0.0f);
	CHECK(vg_KD_ListAlpha(VG_WLM_KINDS, 1, 100, 100, 1500) == 1.0f);
	CHECK(vg_KD_ListAlpha(VG_WLM_KINDS, 1, -1, 100, 1500) == 0.0f);
	CHECK(vg_KD_ListAlpha(VG_WLM_KINDS, 1, 9000, 100, 1500) == 0.0f);
	CHECK(vg_KD_ListAlpha(VG_WLM_NEVER, 1, 0, 0, 1500) == 0.0f);
	CHECK(vg_KD_ListAlpha(VG_WLM_KEY, 0, 0, -1, 1500) == 1.0f);
	CHECK(vg_KD_ListAlpha(VG_WLM_KEY, 1, -1, 0, 1500) == 0.0f);
	/* Every change: whichever was last. */
	CHECK(vg_KD_ListAlpha(VG_WLM_CHANGE, 0, -1, 0, 1500) == 1.0f);
	CHECK(vg_KD_ListAlpha(VG_WLM_CHANGE, 0, 9000, 10, 1500) == 1.0f);
	CHECK(vg_KD_ListAlpha(VG_WLM_CHANGE, 0, 10, 9000, 1500) == 1.0f);
	CHECK(vg_KD_ListAlpha(VG_WLM_CHANGE, 0, 9000, 9000, 1500) == 0.0f);
	CHECK(vg_KD_ListAlpha(VG_WLM_ALWAYS, 0, -1, -1, 1500) == 1.0f);
	/* It fades at the end and is gone after the set time. */
	CHECK(vg_KD_ListAlpha(VG_WLM_KEY, 0, 1500 - VG_WL_FADE_MS, -1, 1500) == 1.0f);
	CHECK(fabs(vg_KD_ListAlpha(VG_WLM_KEY, 0, 1500 - VG_WL_FADE_MS / 2, -1, 1500) - 0.5) < 0.01);
	CHECK(vg_KD_ListAlpha(VG_WLM_KEY, 0, 1500, -1, 1500) == 0.0f);
}

int main(void)
{
	test_pack();
	test_valid_next();
	test_press();
	test_gas();
	test_jump();
	test_list();
	printf("vg_kinds: %d checks, %d failed\n", s_checks, s_failed);
	return s_failed ? 1 : 0;
}
