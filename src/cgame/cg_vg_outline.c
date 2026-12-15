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
 * cg_vg_outline.c — the shared zone outlines of the game modes (see
 * cg_vg_outline.h). The beam is exactly the one Trickjump drew since
 * v0.19.0 (RT_RAIL_CORE, railCore shader, width 2), now used by every
 * mode that shows zones.
 */

#include "cg_local.h"
#include "cg_vg_outline.h"
#include "cg_vg_outline_core.h"

void CG_VG_Outline_Edge(const vec3_t a, const vec3_t b, const byte *rgb)
{
	refEntity_t re;

	/* railCore is registered by stock cgame for the rail trails; a
	 * renderer that failed to load it gives 0, then nothing is drawn
	 * (a zero shader would draw the default "missing" texture). */
	if (!cgs.media.railCoreShader)
	{
		return;
	}
	Com_Memset(&re, 0, sizeof(re));
	re.reType        = RT_RAIL_CORE;
	re.customShader  = cgs.media.railCoreShader;
	re.shaderTime    = cg.time / 1000.0f;
	re.frame         = 2;   /* beam width (RB_SurfaceRailCore) */
	re.shaderRGBA[0] = rgb[0];
	re.shaderRGBA[1] = rgb[1];
	re.shaderRGBA[2] = rgb[2];
	re.shaderRGBA[3] = 255;
	VectorCopy(a, re.oldorigin);
	VectorCopy(b, re.origin);
	AxisClear(re.axis);
	trap_R_AddRefEntityToScene(&re);
}

void CG_VG_Outline_Box(const vec3_t mins, const vec3_t maxs, const byte *rgb)
{
	vec3_t c[8];
	int    k, a, b;

	/* The eight corners, then the twelve edges in Trickjump's order
	 * (bottom square, top square, uprights): the same beams as before
	 * the outline code was shared. */
	for (k = 0; k < 8; k++)
	{
		CG_VGOutlineCore_BoxCorner(mins, maxs, k, c[k]);
	}
	for (k = 0; k < 12; k++)
	{
		CG_VGOutlineCore_BoxEdge(k, &a, &b);
		CG_VG_Outline_Edge(c[a], c[b], rgb);
	}
}

void CG_VG_Outline_Cylinder(const vec3_t base, float radius, float height, const byte *rgb)
{
	vec3_t lo0, lo1, hi0, hi1;
	int    i, n;

	if (radius <= 0.f)
	{
		return;
	}
	/* Level of detail from the scene being built (the main view, or a
	 * second view such as the limbo panel's): near rings are round, far
	 * ones cheap. */
	n = CG_VGOutlineCore_RingSegments(Distance(base, cg.refdef_current->vieworg), radius);
	CG_VGOutlineCore_RingPoint(base[0], base[1], base[2], radius, 0, n, lo0);
	CG_VGOutlineCore_RingPoint(base[0], base[1], base[2] + height, radius, 0, n, hi0);
	for (i = 0; i < n; i++)
	{
		/* Point i + 1 closes the ring at i = n - 1 (the core takes it
		 * modulo n, so the last beam ends exactly on point 0). */
		CG_VGOutlineCore_RingPoint(base[0], base[1], base[2], radius, i + 1, n, lo1);
		CG_VG_Outline_Edge(lo0, lo1, rgb);
		if (height > 0.f)
		{
			CG_VGOutlineCore_RingPoint(base[0], base[1], base[2] + height, radius, i + 1, n, hi1);
			CG_VG_Outline_Edge(hi0, hi1, rgb);
			if (CG_VGOutlineCore_IsUpright(i, n, CG_VGOUTLINE_UPRIGHTS))
			{
				CG_VG_Outline_Edge(lo0, hi0, rgb);
			}
			VectorCopy(hi1, hi0);
		}
		VectorCopy(lo1, lo0);
	}
}
