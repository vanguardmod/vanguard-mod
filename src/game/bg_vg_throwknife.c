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


/* bg_vg_throwknife.c - see bg_vg_throwknife.h. */

#include <math.h>
#include "bg_vg_throwknife.h"

static int vg_tk_clamp(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

int vg_TK_ClampCount(int n)
{
	return vg_tk_clamp(n, 0, VG_TK_COUNT_MAX);
}

int vg_TK_Charge(int heldMs, int chargeTime)
{
	chargeTime = vg_tk_clamp(chargeTime, 0, VG_TK_CHARGE_MAX);
	if (chargeTime == 0 || heldMs >= chargeTime)
	{
		return VG_TK_FULL;
	}
	if (heldMs <= 0)
	{
		return 0;
	}
	/* Even growth: the bar on the HUD shows exactly what the throw gets. */
	return heldMs * VG_TK_FULL / chargeTime;
}

/** tap permille at charge 0, all of max at full charge, a line between. */
static int vg_tk_scale(int max, int tap, int charge)
{
	charge = vg_tk_clamp(charge, 0, VG_TK_FULL);
	return max * (tap + (VG_TK_FULL - tap) * charge / VG_TK_FULL) / VG_TK_FULL;
}

int vg_TK_Speed(int maxSpeed, int charge)
{
	return vg_tk_scale(maxSpeed, VG_TK_TAP_SPEED, charge);
}

int vg_TK_Damage(int maxDamage, int charge)
{
	int d = vg_tk_scale(maxDamage, VG_TK_TAP_DAMAGE, charge);

	return d < 1 ? 1 : d;
}

float vg_TK_Spin(float speed)
{
	float spin = speed * 0.6f;

	/* Above ~1100 deg/s the blade flickers instead of tumbling; below
	 * 200 it hangs in the air. */
	return spin < 200.0f ? 200.0f : (spin > 1100.0f ? 1100.0f : spin);
}

int vg_TK_Bounce(const float in[3], const float normal[3], int contacts, float out[3])
{
	float into = in[0] * normal[0] + in[1] * normal[1] + in[2] * normal[2];
	float speed = 0.0f;
	int   i;

	if (into > 0.0f)
	{
		into = 0.0f;   /* already leaving the surface: nothing to reflect */
	}
	for (i = 0; i < 3; i++)
	{
		/* Along the surface it slides on and loses less than head-on:
		 * a flat hit skips, a square hit drops. */
		float along = in[i] - into * normal[i];

		out[i] = along * 0.55f - into * normal[i] * 0.38f;
		speed += out[i] * out[i];
	}
	speed = (float)sqrt((double)speed);

	if (contacts >= VG_TK_MAX_BOUNCES || (normal[2] >= VG_TK_FLOOR_NORMAL_Z && speed < VG_TK_REST_SPEED))
	{
		out[0] = out[1] = out[2] = 0.0f;
		return 1;
	}
	return 0;
}

/** Smooth 0..1 (no jerk at either end). */
static float vg_tk_ease(float t)
{
	t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
	return t * t * (3.0f - 2.0f * t);
}

void vg_TK_HandPose(float wind, int sinceMs, float move[3], float turn[3])
{
	/* Phases after a throw (ms): the arm whips forward, sinks out of view
	 * empty, and comes up with the next knife. */
	const float whip = 110.0f, sink = 250.0f, up = (float)VG_TK_THROW_MS;
	float       w = vg_tk_ease(wind), t = (float)sinceMs, k;
	int         i;

	for (i = 0; i < 3; i++)
	{
		move[i] = turn[i] = 0.0f;
	}
	if (sinceMs >= 0 && t < up)
	{
		if (t < whip)
		{
			k       = vg_tk_ease(t / whip);
			move[0] = -3.0f + 8.0f * k;
			move[2] = 2.5f - 5.0f * k;
			turn[0] = -24.0f + 40.0f * k;
		}
		else if (t < sink)
		{
			k       = vg_tk_ease((t - whip) / (sink - whip));
			move[0] = 5.0f - 5.0f * k;
			move[2] = -2.5f - 11.5f * k;
			turn[0] = 16.0f + 14.0f * k;
		}
		else
		{
			k       = 1.0f - vg_tk_ease((t - sink) / (up - sink));
			move[2] = -14.0f * k;
			turn[0] = 30.0f * k;
		}
		return;
	}
	/* Winding up: back, up and to the outside, blade over the shoulder. */
	move[0] = -3.0f * w;
	move[1] = -1.0f * w;
	move[2] = 2.5f * w;
	turn[0] = -24.0f * w;
	turn[2] = 10.0f * w;
}

int vg_TK_Metres(int units)
{
	return (units + 20) / 40;
}
