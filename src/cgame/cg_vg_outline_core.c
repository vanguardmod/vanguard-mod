/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * cg_vg_outline_core.c — SDK-free geometry of the shared zone outlines.
 * Why and what: see cg_vg_outline_core.h. Pinned by tests/blueprint_cg/.
 */

#include <math.h>

#include "cg_vg_outline_core.h"

/* The twelve edges of a box as corner pairs (corner bits: 1 x, 2 y,
 * 4 z). The order is the one Trickjump drew them in since v0.19.0:
 * bottom square, top square, the four uprights. */
static const int s_boxEdges[12][2] =
{
	{ 0, 1 }, { 1, 3 }, { 3, 2 }, { 2, 0 },
	{ 4, 5 }, { 5, 7 }, { 7, 6 }, { 6, 4 },
	{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
};

void CG_VGOutlineCore_BoxCorner(const float mins[3], const float maxs[3], int k, float out[3])
{
	out[0] = (k & 1) ? maxs[0] : mins[0];
	out[1] = (k & 2) ? maxs[1] : mins[1];
	out[2] = (k & 4) ? maxs[2] : mins[2];
}

void CG_VGOutlineCore_BoxEdge(int e, int *a, int *b)
{
	if (e < 0 || e >= 12)
	{
		e = 0;
	}
	*a = s_boxEdges[e][0];
	*b = s_boxEdges[e][1];
}

void CG_VGOutlineCore_RingPoint(float cx, float cy, float z, float radius, int i, int n, float out[3])
{
	double a;

	if (n < 3)
	{
		n = 3;
	}
	/* Modulo first, so the closing point i == n is bit-identical to
	 * point 0 (no hairline gap where the ring closes: both ends of the
	 * last edge come from the same sin/cos call). A negative i wraps
	 * the same way. */
	i %= n;
	if (i < 0)
	{
		i += n;
	}
	a      = 6.283185307179586 * (double)i / (double)n;
	out[0] = cx + (float)(cos(a) * (double)radius);
	out[1] = cy + (float)(sin(a) * (double)radius);
	out[2] = z;
}

int CG_VGOutlineCore_RingSegments(float dist, float radius)
{
	int n;

	if (dist < 0.f)
	{
		dist = -dist;   /* a distance is a length; tolerate a sign slip */
	}
	if (dist < CG_VGOUTLINE_DIST_NEAR)
	{
		n = CG_VGOUTLINE_SEG_NEAR;
	}
	else if (dist < CG_VGOUTLINE_DIST_MID)
	{
		n = CG_VGOUTLINE_SEG_MID;
	}
	else
	{
		/* Far away the ring is small on screen: the budget wins, also
		 * for a big zone. */
		return CG_VGOUTLINE_SEG_FAR;
	}
	/* A big zone (a 1024-unit Foundry) has long chords: a third more
	 * segments keep the ring round where the player can see it well. */
	if (radius > 512.f)
	{
		n += n / 3;
	}
	if (n < CG_VGOUTLINE_SEG_MIN)
	{
		n = CG_VGOUTLINE_SEG_MIN;
	}
	if (n > CG_VGOUTLINE_SEG_MAX)
	{
		n = CG_VGOUTLINE_SEG_MAX;
	}
	return n;
}

int CG_VGOutlineCore_IsUpright(int i, int n, int uprights)
{
	int step;

	if (n < 1 || uprights < 1 || i < 0 || i >= n)
	{
		return 0;
	}
	if (uprights > n)
	{
		uprights = n;
	}
	step = n / uprights;
	/* step >= 1 because uprights <= n. Only the first `uprights`
	 * multiples count, so 4 uprights on a 13-point ring stay 4 (13/4 = 3:
	 * points 0, 3, 6, 9 and not 12). */
	return (i % step == 0 && i / step < uprights) ? 1 : 0;
}
