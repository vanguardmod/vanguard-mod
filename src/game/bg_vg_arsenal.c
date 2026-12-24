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
 * bg_vg_arsenal.c - see bg_vg_arsenal.h.
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_arsenal.h"

static int vg_ar_clamp(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

void vg_PP_Default(vg_ppsh_t *p)
{
	/* 35 rounds: the box magazine of the later models. The drum would
	 * be twice the magazine of every other sub-machine gun; who wants it
	 * sets vg_fun_ppsh_clip 71. */
	p->classes = 0;
	p->teams   = VG_PP_TEAM_AXIS | VG_PP_TEAM_ALLIES;
	p->clip    = 35;
	p->ammo    = 70;
	p->rate    = 140;
}

void vg_PP_Clamp(vg_ppsh_t *p)
{
	p->classes = p->classes < 0 ? 0 : (p->classes & VG_PP_CLASSES_ALL);
	p->teams   = p->teams < 0 ? 0 : (p->teams & (VG_PP_TEAM_AXIS | VG_PP_TEAM_ALLIES));
	p->clip    = vg_ar_clamp(p->clip, 5, 100);
	p->ammo    = vg_ar_clamp(p->ammo, 0, 500);
	/* Below one server frame a weapon cannot fire faster anyway. */
	p->rate    = vg_ar_clamp(p->rate, 50, 1000);
}

int vg_PP_Pack(char *out, int size, const vg_ppsh_t *p)
{
	char b[64];

	sprintf(b, "%d %d %d %d %d", p->classes, p->teams, p->clip, p->ammo, p->rate);
	if ((int)strlen(b) >= size)
	{
		if (size > 0)
		{
			out[0] = '\0';
		}
		return 0;
	}
	strcpy(out, b);
	return 1;
}

void vg_PP_Unpack(const char *in, vg_ppsh_t *p)
{
	if (!in || sscanf(in, "%d %d %d %d %d", &p->classes, &p->teams, &p->clip, &p->ammo, &p->rate) != 5)
	{
		vg_PP_Default(p);
		return;
	}
	vg_PP_Clamp(p);
}

int vg_PP_ClassHas(const vg_ppsh_t *p, int team, int cls)
{
	if (cls < 0 || cls > 4 || team < 0 || team > 1)
	{
		return 0;
	}
	return ((p->classes & (1 << cls)) && (p->teams & (team ? VG_PP_TEAM_ALLIES : VG_PP_TEAM_AXIS))) ? 1 : 0;
}

int vg_PP_MaxAmmo(const vg_ppsh_t *p)
{
	return p->ammo > 3 * p->clip ? p->ammo : 3 * p->clip;
}

void vg_SG_Default(vg_shotgun_t *p)
{
	p->classes = 0;
	p->teams   = VG_PP_TEAM_AXIS | VG_PP_TEAM_ALLIES;
	p->clip    = 5;
	p->ammo    = 15;
	p->rate    = 900;
	p->reload  = 550;
}

void vg_SG_Clamp(vg_shotgun_t *p)
{
	p->classes = p->classes < 0 ? 0 : (p->classes & VG_PP_CLASSES_ALL);
	p->teams   = p->teams < 0 ? 0 : (p->teams & (VG_PP_TEAM_AXIS | VG_PP_TEAM_ALLIES));
	p->clip    = vg_ar_clamp(p->clip, 1, 20);
	p->ammo    = vg_ar_clamp(p->ammo, 0, 200);
	/* Every shot is up to 16 bullets: faster than this would be a hose. */
	p->rate    = vg_ar_clamp(p->rate, 200, 5000);
	p->reload  = vg_ar_clamp(p->reload, 100, 5000);
}

int vg_SG_Pack(char *out, int size, const vg_shotgun_t *p)
{
	char b[64];

	sprintf(b, "%d %d %d %d %d %d", p->classes, p->teams, p->clip, p->ammo, p->rate, p->reload);
	if ((int)strlen(b) >= size)
	{
		if (size > 0)
		{
			out[0] = '\0';
		}
		return 0;
	}
	strcpy(out, b);
	return 1;
}

void vg_SG_Unpack(const char *in, vg_shotgun_t *p)
{
	if (!in || sscanf(in, "%d %d %d %d %d %d", &p->classes, &p->teams, &p->clip, &p->ammo, &p->rate, &p->reload) != 6)
	{
		vg_SG_Default(p);
		return;
	}
	vg_SG_Clamp(p);
}

int vg_SG_ClassHas(const vg_shotgun_t *p, int team, int cls)
{
	if (cls < 0 || cls > 4 || team < 0 || team > 1)
	{
		return 0;
	}
	return ((p->classes & (1 << cls)) && (p->teams & (team ? VG_PP_TEAM_ALLIES : VG_PP_TEAM_AXIS))) ? 1 : 0;
}

int vg_SG_MaxAmmo(const vg_shotgun_t *p)
{
	return p->ammo > 3 * p->clip ? p->ammo : 3 * p->clip;
}

int vg_MT_Tick(int perSecond)
{
	int d = (perSecond * VG_MT_TICK_MS + 500) / 1000;

	return (perSecond > 0 && d < 1) ? 1 : d;
}

int vg_MT_Reaches(float dx, float dy, float dz, float radius)
{
	/* From a little below (stairs, a prone player's low origin) up to
	 * someone who jumps through the flames. */
	return (dx * dx + dy * dy <= radius * radius && dz >= -24.0f && dz <= 80.0f) ? 1 : 0;
}

int vg_BN_Earned(int classes, int cls, int engineer, int needEngineer, int heavy, int needHeavy)
{
	return (cls >= 0 && cls <= 4 && (classes & (1 << cls))
	        && engineer >= needEngineer && heavy >= needHeavy) ? 1 : 0;
}

int vg_BN_Arrives(int have, int max, int next, int now)
{
	return (have < max && next > 0 && now >= next) ? 1 : 0;
}

vg_bnTarget_t vg_BN_Target(int isClient, int isVehicle, int hasGun)
{
	if (isClient)
	{
		return VG_BN_PLAYER;
	}
	if (isVehicle)
	{
		return hasGun ? VG_BN_TANK : VG_BN_VEHICLE;
	}
	return VG_BN_OTHER;
}

int vg_BN_Damage(int damage, int stock, int custom)
{
	int r;

	if (damage <= 0 || stock <= 0 || custom < 0 || custom == stock)
	{
		return damage;
	}
	r = (int)((float)damage * (float)custom / (float)stock + 0.5f);
	/* Whoever is reached at all is hurt, unless it is switched off. */
	return (r < 1 && custom > 0) ? 1 : r;
}
