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
 * test_vg_throwknife.c - unit tests of src/game/bg_vg_throwknife.c: charge,
 * speed and damage of a throw, the bounce (loses speed, comes to rest,
 * never gets stuck) and the hand animation (no jumps between phases).
 */

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "bg_vg_stattail.h"
#include "bg_vg_throwknife.h"

static int s_run, s_fail;

static void check(int ok, const char *what)
{
	s_run++;
	if (!ok)
	{
		s_fail++;
		printf("FAIL %s\n", what);
	}
}

static float len(const float v[3])
{
	return (float)sqrt((double)(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]));
}

static const char *s_argv[8];
static const char *arg(int i)
{
	return i >= 0 && i < 8 && s_argv[i] ? s_argv[i] : "";
}

/* build, split like the engine does, parse */
static int tail_trip(const int *in, int *out)
{
	static char buf[VG_STAIL_MAX];
	int         n = 1;
	char        *p;

	vg_StatTail_Build(buf, VG_TK_WS_TAIL, in, 4);
	s_argv[0] = "gstats";
	for (p = strtok(buf, " "); p && n < 8; p = strtok(NULL, " "))
	{
		s_argv[n++] = p;
	}
	return n == 6 && vg_StatTail_Parse(arg, 1, VG_TK_WS_TAIL, out, 4);
}

int main(void)
{
	static const float floorN[3] = { 0.0f, 0.0f, 1.0f }, wallN[3] = { -1.0f, 0.0f, 0.0f };
	float v[3], out[3], move[3], turn[3], last[6];
	int   i, j, ok, contacts;

	/* charge: 0 .. full, never beyond, admin typos are harmless */
	check(vg_TK_Charge(0, 600) == 0 && vg_TK_Charge(-5, 600) == 0, "tap has no charge");
	check(vg_TK_Charge(300, 600) == 500, "half");
	check(vg_TK_Charge(600, 600) == VG_TK_FULL && vg_TK_Charge(99999, 600) == VG_TK_FULL, "full and beyond");
	check(vg_TK_Charge(0, 0) == VG_TK_FULL && vg_TK_Charge(0, -7) == VG_TK_FULL, "charge time 0 = always full");
	check(vg_TK_Charge(VG_TK_CHARGE_MAX, 1000000) == VG_TK_FULL, "charge time clamped");
	for (ok = 1, i = 1; i <= 700; i++)
	{
		ok &= vg_TK_Charge(i, 600) >= vg_TK_Charge(i - 1, 600);
	}
	check(ok, "charge never falls");

	/* speed / damage */
	check(vg_TK_Speed(1800, VG_TK_FULL) == 1800 && vg_TK_Speed(1800, 0) == 810, "speed ends");
	check(vg_TK_Damage(50, VG_TK_FULL) == 50 && vg_TK_Damage(50, 0) == 25, "damage ends");
	check(vg_TK_Damage(1, 0) == 1, "damage at least 1");
	check(vg_TK_Speed(3000, 5000) == 3000 && vg_TK_Speed(3000, -1) == 1350, "charge clamped");
	check(vg_TK_Damage(500, VG_TK_FULL) == 500, "largest damage does not overflow");
	check(vg_TK_Spin(0.0f) >= 200.0f && vg_TK_Spin(9999.0f) <= 1100.0f, "spin limits");

	/* wall: comes back, slower */
	v[0] = 1000.0f; v[1] = 300.0f; v[2] = -50.0f;
	check(vg_TK_Bounce(v, wallN, 0, out) == 0 && out[0] < 0.0f && out[1] > 0.0f && len(out) < len(v), "wall bounce");
	/* leaving the surface already: not pushed back into it */
	v[0] = -100.0f; v[1] = v[2] = 0.0f;
	check(vg_TK_Bounce(v, wallN, 0, out) == 0 && out[0] < 0.0f, "leaving stays leaving");
	/* slow on a wall: must fall on, not stick */
	v[0] = 10.0f;
	check(vg_TK_Bounce(v, wallN, 0, out) == 0, "no rest on a wall");
	check(vg_TK_Bounce(v, wallN, VG_TK_MAX_BOUNCES, out) == 1 && len(out) == 0.0f, "wedged knife rests");

	/* a full throw into the floor always comes to rest by itself */
	v[0] = 1500.0f; v[1] = 0.0f; v[2] = -900.0f;
	for (contacts = 0; !vg_TK_Bounce(v, floorN, contacts, out); contacts++)
	{
		v[0] = out[0]; v[1] = out[1]; v[2] = -out[2];
	}
	check(contacts >= 2 && contacts < VG_TK_MAX_BOUNCES, "floor: some bounces, then rest");

	/* hand: nothing at rest, no jump anywhere, back home at the end */
	vg_TK_HandPose(0.0f, -1, move, turn);
	check(len(move) == 0.0f && len(turn) == 0.0f, "hand at rest");
	vg_TK_HandPose(1.0f, -1, last, last + 3);
	for (ok = 1, i = 0; i <= VG_TK_THROW_MS; i++)
	{
		vg_TK_HandPose(0.0f, i, move, turn);
		for (j = 0; j < 3; j++)
		{
			ok     &= fabs((double)(move[j] - last[j])) < 1.1 && (j == 2 || fabs((double)(turn[j] - last[j + 3])) < 2.5);
			last[j] = move[j];
			last[j + 3] = turn[j];
		}
	}
	check(ok, "hand moves without a jump");
	check(len(move) < 0.01f && len(turn) < 0.01f, "hand is back in time");

	/* statistics tail */
	{
		static const int a[4] = { 12, 5, 2, 1480 }, big[4] = { 2000000000, 0, -4, 999999 };
		int              v[4];

		check(tail_trip(a, v) && !memcmp(a, v, sizeof(a)), "tail round trip");
		check(tail_trip(big, v) && v[0] == 999999 && v[2] == 0 && v[3] == 999999, "tail clamped");
		check(!vg_StatTail_Parse(arg, 0, VG_TK_WS_TAIL, v, 4) && v[0] == 0, "no tail");
		check(!vg_StatTail_Parse(arg, 1, VG_PO_WS_TAIL, v, 3), "another tail");
		s_argv[4] = "x";
		check(!vg_StatTail_Parse(arg, 1, VG_TK_WS_TAIL, v, 4) && v[0] == 0 && v[1] == 0, "broken tail");
		check(vg_TK_Metres(0) == 0 && vg_TK_Metres(400) == 10, "metres");
		check(vg_TK_ClampCount(-1) == 0 && vg_TK_ClampCount(5) == 5 && vg_TK_ClampCount(99) == VG_TK_COUNT_MAX, "count limits");
	}

	printf("throwknife: %d checks, %d failed\n", s_run, s_fail);
	return s_fail ? 1 : 0;
}
