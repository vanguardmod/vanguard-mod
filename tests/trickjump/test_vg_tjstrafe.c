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
 * test_vg_tjstrafe.c - the strafe bar's angles (cg_vg_tjstrafe.c) against
 * the game's own rule: the step PM_Accelerate makes is simulated here for
 * every view angle, and the bar must point at the real best one.
 */

#include <math.h>
#include <stdio.h>
#include "cg_vg_tjstrafe.h"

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

/* Speed after one air step when the view is turned by turn degrees. */
static double step(const vg_tjs_in_t *in, double turn)
{
	double yaw = (in->yaw + turn) / 57.29577951308232;
	double wx  = cos(yaw) * in->fwd + sin(yaw) * in->right, wy = sin(yaw) * in->fwd - cos(yaw) * in->right;
	double len = sqrt(wx * wx + wy * wy), wish = vg_TJS_WishSpeed(in->fwd, in->right, in->up, in->speed);
	double add, acc = wish * in->dt;

	wx /= len;
	wy /= len;
	add = wish - (in->vx * wx + in->vy * wy);
	if (add <= 0.0)
	{
		add = 0.0;
	}
	add = acc < add ? acc : add;
	return sqrt((in->vx + add * wx) * (in->vx + add * wx) + (in->vy + add * wy) * (in->vy + add * wy));
}

int main(void)
{
	static const int   moves[8][2] = { { 1, 1 }, { 1, -1 }, { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 1 }, { -1, -1 }, { -1, 0 } };
	static const float speeds[4]   = { 260.0f, 352.0f, 600.0f, 1400.0f };
	vg_tjs_in_t        in;
	vg_tjs_out_t       out;
	int                m, v, y, bad = 0, badEdge = 0, badEnd = 0, n = 0;
	double             t;

	in.speed = 320.0f * 1.1f;
	in.dt    = 0.008f;
	in.up    = 0;
	for (m = 0; m < 8; m++)
	{
		for (v = 0; v < 4; v++)
		{
			for (y = -170; y < 180; y += 35)
			{
				double flight = 40.0 / 57.29577951308232, best = 0.0, v0 = speeds[v];

				in.vx    = (float)(v0 * cos(flight));
				in.vy    = (float)(v0 * sin(flight));
				in.yaw   = (float)y;
				in.fwd   = moves[m][0] * 127;
				in.right = moves[m][1] * 127;
				if (!vg_TJS_Angles(&in, &out))
				{
					bad++;
					continue;
				}
				n++;
				for (t = -180.0; t < 180.0; t += 0.05)
				{
					double s = step(&in, t);

					best = s > best ? s : best;
				}
				bad     += step(&in, out.best) < best - 0.002;
				/* outside the bar nothing is won */
				if (v0 > in.speed)
				{
					double inside = out.edge + (out.best - out.edge > 180.0f ? -1.0 : (out.best - out.edge < -180.0f ? 1.0 : (out.best > out.edge ? 1.0 : -1.0))) * 0.5;

					badEdge += fabs(step(&in, out.edge) - v0) > 0.002 || step(&in, inside) <= v0;
				}
				badEnd += fabs(step(&in, out.end) - v0) > 0.01;
			}
		}
	}
	check(n == 8 * 4 * 10, "every case has an answer");
	check(bad == 0, "best is the real best");
	check(badEdge == 0, "edge is where the gain starts");
	check(badEnd == 0, "end is where the gain ends");

	/* A / D choose the side */
	in.yaw = 0.0f; in.vx = 500.0f; in.vy = 0.0f; in.fwd = 127; in.right = 127;
	check(vg_TJS_Angles(&in, &out) && out.best < 0.0f && out.best > -60.0f, "W+D turns right");
	in.right = -127;
	check(vg_TJS_Angles(&in, &out) && out.best > 0.0f && out.best < 60.0f, "W+A turns left");

	/* nothing to show */
	in.fwd = in.right = 0;
	check(!vg_TJS_Angles(&in, &out), "no key");
	in.fwd = 127; in.vx = 20.0f;
	check(!vg_TJS_Angles(&in, &out), "too slow");

	check(vg_TJS_WishSpeed(127, 0, 0, 352.0f) > 351.9f && vg_TJS_WishSpeed(127, 127, 0, 352.0f) > 351.9f, "full wish speed");
	check(vg_TJS_WishSpeed(127, 127, 127, 352.0f) < 300.0f && vg_TJS_WishSpeed(0, 0, 127, 352.0f) == 0.0f, "held jump costs speed");

	check(vg_TJS_ScreenX(0.0f, 90.0f) == 0.0f && fabs(vg_TJS_ScreenX(45.0f, 90.0f) + 1.0) < 0.001
	      && fabs(vg_TJS_ScreenX(-45.0f, 90.0f) - 1.0) < 0.001, "screen edges");
	check(vg_TJS_ScreenX(170.0f, 90.0f) == -1.0f && vg_TJS_ScreenX(-95.0f, 90.0f) == 1.0f, "behind us = the edge");

	printf("tjstrafe: %d checks, %d failed\n", s_run, s_fail);
	return s_fail ? 1 : 0;
}
