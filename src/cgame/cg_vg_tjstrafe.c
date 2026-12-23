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


/* cg_vg_tjstrafe.c - see cg_vg_tjstrafe.h. */

#include <math.h>
#include "cg_vg_tjstrafe.h"

#define VG_TJS_DEG 57.29577951308232

static float vg_tjs_norm(float a)
{
	a = (float)fmod((double)a, 360.0);
	return a > 180.0f ? a - 360.0f : (a < -180.0f ? a + 360.0f : a);
}

static float vg_tjs_acos(float c)
{
	return (float)(VG_TJS_DEG * acos((double)(c < -1.0f ? -1.0f : (c > 1.0f ? 1.0f : c))));
}

float vg_TJS_WishSpeed(int fwd, int right, int up, float speed)
{
	int    f = fwd < 0 ? -fwd : fwd, r = right < 0 ? -right : right, u = up < 0 ? -up : up;
	int    max = f > r ? f : r;
	double total;

	max   = u > max ? u : max;
	total = sqrt((double)(f * f + r * r + u * u));
	/* A held jump key takes its share, as in the game: that is why good
	 * strafing means letting go of it in the air. */
	return total > 0.0 ? (float)(speed * max * sqrt((double)(f * f + r * r)) / (127.0 * total)) : 0.0f;
}

int vg_TJS_Angles(const vg_tjs_in_t *in, vg_tjs_out_t *out)
{
	float v    = (float)sqrt((double)(in->vx * in->vx + in->vy * in->vy));
	float wish = vg_TJS_WishSpeed(in->fwd, in->right, in->up, in->speed);
	float add  = wish * in->dt;
	float keys, flight, side, base;

	if (wish <= 0.0f || v < wish * 0.5f || v < 50.0f)
	{
		return 0;
	}
	/* Direction of the keys seen from the view, left positive. */
	keys   = (float)(VG_TJS_DEG * atan2((double)-in->right, (double)in->fwd));
	flight = (float)(VG_TJS_DEG * atan2((double)in->vy, (double)in->vx));

	/* Which side of the flight the keys are meant to pull to: the side of
	 * the A / D key (the other way round when running backwards), and with
	 * W or S alone the side they are on right now. */
	if (in->right && in->fwd >= 0)
	{
		side = in->right > 0 ? -1.0f : 1.0f;
	}
	else if (in->right)
	{
		side = in->right > 0 ? 1.0f : -1.0f;
	}
	else
	{
		side = vg_tjs_norm(in->yaw + keys - flight) >= 0.0f ? 1.0f : -1.0f;
	}

	base      = flight - keys - in->yaw;
	out->edge = vg_tjs_norm(base + side * vg_tjs_acos(wish / v));
	out->best = vg_tjs_norm(base + side * vg_tjs_acos((wish - add) / v));
	/* |v + a|^2 = |v|^2 at cos = -a / 2v: beyond it the flight is braked. */
	out->end  = vg_tjs_norm(base + side * vg_tjs_acos(-add / (2.0f * v)));
	return 1;
}

float vg_TJS_ScreenX(float degrees, float fovx)
{
	double half = tan((double)fovx / 2.0 / VG_TJS_DEG), x;

	if (degrees > 80.0f)
	{
		return -1.0f;
	}
	if (degrees < -80.0f)
	{
		return 1.0f;
	}
	x = -tan((double)degrees / VG_TJS_DEG) / half;
	return x < -1.0 ? -1.0f : (x > 1.0 ? 1.0f : (float)x);
}
