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
 * cg_vg_fire.c - the Molotov cocktail as it burns (g_vg_fun_molotov.c).
 *
 * No own pictures: the flames are the flamethrower's (flamethrowerFire1..45
 * from the game's pak0, one run of a burning puff), many small ones spread
 * over the floor, each at its own point of that run.
 *
 * s.effect1Time = radius of the fire, s.time = when it broke out. All
 * places come from the entity number, so every client sees the same fire
 * and nothing has to be stored.
 */

#include "cg_local.h"
#include "cg_vg_kinds.h"

#define VG_FI_FRAMES  45
#define VG_FI_RUN_MS  900    /* one puff from first to last picture */

static struct
{
	qhandle_t   frame[VG_FI_FRAMES];
	sfxHandle_t breaking, burning;
	int         seen[MAX_GENTITIES];   /* s.time of the fire already heard */
} s_fi;

void CG_VG_FireInit(void)
{
	int i;

	Com_Memset(&s_fi, 0, sizeof(s_fi));
	for (i = 0; i < VG_FI_FRAMES; i++)
	{
		s_fi.frame[i] = trap_R_RegisterShader(va("flamethrowerFire%d", i + 1));
	}
	s_fi.breaking = trap_S_RegisterSound("sound/weapons/impact/glass5.wav", qfalse);
	s_fi.burning  = trap_S_RegisterSound("sound/weapons/flamethrower/flame_burn.wav", qfalse);
}

/** One flame: a picture that faces the viewer. */
static void CG_VG_Flame(const vec3_t at, float radius, int phase, float alpha)
{
	refEntity_t re;
	int         f = (phase % VG_FI_RUN_MS) * VG_FI_FRAMES / VG_FI_RUN_MS;

	Com_Memset(&re, 0, sizeof(re));
	re.reType        = RT_SPRITE;
	re.radius        = radius * alpha;   /* the pictures only add light: small = faint */
	re.customShader  = s_fi.frame[f];
	re.shaderRGBA[0] = re.shaderRGBA[1] = re.shaderRGBA[2] = re.shaderRGBA[3] = 255;
	re.renderfx      = RF_NOSHADOW;
	VectorCopy(at, re.origin);
	VectorCopy(at, re.oldorigin);
	trap_R_AddRefEntityToScene(&re);
}

qboolean CG_VG_Fire(centity_t *cent)
{
	const entityState_t *s    = &cent->currentState;
	float               size  = (float)s->effect1Time, light;
	int                 age   = cg.time - s->time, n, i;
	unsigned int        seed  = (unsigned int)s->number * 7919u + 17u;
	float               alpha = age < 300 ? MAX(age, 0) / 300.0f : 1.0f;

	if (!s->effect1Time)
	{
		/* The bottle on its way, its rag alight. */
		CG_VG_Flame(cent->lerpOrigin, 9.0f, cg.time, 1.0f);
		return qfalse;
	}
	if (s_fi.seen[s->number] != s->time)
	{
		s_fi.seen[s->number] = s->time;
		if (age < 1000)
		{
			trap_S_StartSound(cent->lerpOrigin, s->number, CHAN_AUTO, s_fi.breaking);
		}
	}
	trap_S_AddLoopingSound(cent->lerpOrigin, vec3_origin, s_fi.burning, 255, 0);

	light = 0.8f + 0.2f * (float)sin(cg.time * 0.013f + s->number);
	trap_R_AddLightToScene(cent->lerpOrigin, size * 2.2f, light * alpha, 1.0f, 0.55f, 0.15f, 0, 0);

	/* One flame per ~900 square units of floor, enough to look closed. */
	n = (int)Com_Clamp(8, 48, size * size / 350.0f);
	for (i = 0; i < n; i++)
	{
		vec3_t p;
		float  a, d, up;
		int    phase;

		seed  = seed * 1664525u + 1013904223u;
		a     = (float)((seed >> 8) & 0xffff) * (2.0f * (float)M_PI / 65536.0f);
		seed  = seed * 1664525u + 1013904223u;
		d     = (float)sqrt((double)((seed >> 8) & 0xffff) / 65536.0) * size;   /* sqrt: even over the area */
		phase = cg.time + (int)((seed >> 4) & 0x3ff);
		up    = (float)(phase % VG_FI_RUN_MS) / VG_FI_RUN_MS;   /* it rises while it burns down */

		VectorSet(p, cent->lerpOrigin[0] + d * (float)cos(a), cent->lerpOrigin[1] + d * (float)sin(a),
		          cent->lerpOrigin[2] + 6.0f + 26.0f * up);
		CG_VG_Flame(p, 12.0f + 10.0f * (1.0f - d / (size + 1.0f)) + 6.0f * up, phase, alpha);
	}
	return qtrue;
}
