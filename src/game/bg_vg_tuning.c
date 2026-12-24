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
 * bg_vg_tuning.c - see bg_vg_tuning.h.
 */

#include <stddef.h>

#include "bg_vg_tuning.h"

static const vg_dmgGroupDef_t vg_tu_groups[VG_DG_COUNT] =
{
	{ "vg_fun_dmg_knife",     NULL,                      VG_RF_KNIVES   },
	{ "vg_fun_dmg_sten",      NULL,                      VG_RF_GUNS     },
	{ "vg_fun_dmg_fg42",      NULL,                      VG_RF_GUNS     },
	{ "vg_fun_dmg_fg42scope", NULL,                      VG_RF_GUNS     },
	{ "vg_fun_dmg_pistol",    NULL,                      VG_RF_GUNS     },
	{ "vg_fun_dmg_smg",       NULL,                      VG_RF_GUNS     },
	{ "vg_fun_dmg_mg",        NULL,                      VG_RF_GUNS     },
	{ "vg_fun_dmg_emplaced",  NULL,                      VG_RF_GUNS     },
	{ "vg_fun_dmg_rifle",     NULL,                      VG_RF_GUNS     },
	{ "vg_fun_dmg_sniper",    NULL,                      VG_RF_GUNS     },
	{ "vg_fun_dmg_flamer",    NULL,                      VG_RF_FLAMER   },
	{ "vg_fun_dmg_grenade",   "vg_fun_radius_grenade",   VG_RF_GRENADES },
	{ "vg_fun_dmg_riflenade", "vg_fun_radius_riflenade", VG_RF_GRENADES },
	{ "vg_fun_dmg_landmine",  "vg_fun_radius_landmine",  VG_RF_MINES    },
	{ "vg_fun_dmg_satchel",   "vg_fun_radius_satchel",   VG_RF_SATCHEL  },
	{ "vg_fun_dmg_panzer",    "vg_fun_radius_panzer",    VG_RF_PANZER   },
	{ "vg_fun_dmg_mortar",    "vg_fun_radius_mortar",    VG_RF_MORTAR   },
	{ "vg_fun_dmg_dynamite",  "vg_fun_radius_dynamite",  VG_RF_DYNAMITE },
	{ "vg_fun_dmg_airstrike", "vg_fun_radius_airstrike", VG_RF_SUPPORT  },
	{ "vg_fun_dmg_artillery", "vg_fun_radius_artillery", VG_RF_SUPPORT  }
};

const vg_dmgGroupDef_t *vg_TU_Group(int group)
{
	return (group >= 0 && group < VG_DG_COUNT) ? &vg_tu_groups[group] : NULL;
}

int vg_TU_ClampSetting(int v)
{
	if (v < 0)
	{
		return VG_TU_STOCK;
	}
	return v > VG_TU_MAX ? VG_TU_MAX : v;
}

int vg_TU_Scale(int damage, int stock, int custom)
{
	int r;

	if (damage <= 0 || stock <= 0 || custom < 0 || custom == stock)
	{
		return damage;
	}
	r = (int)((float)damage * (float)custom / (float)stock + 0.5f);
	/* A weapon that still does damage never rounds down to "no hit". */
	return (r < 1 && custom > 0) ? 1 : r;
}

float vg_TU_Radius(float radius, int stock, int custom)
{
	if (stock <= 0 || custom < 0 || custom == stock)
	{
		return radius;
	}
	radius = radius * (float)custom / (float)stock;
	return radius < 1.0f ? 1.0f : radius;   /* the callers divide by it */
}

int vg_TU_Headshot(int body, int stockHead, int min, float ratio, int stockMin)
{
	int r;

	if (min <= 0 && ratio <= 0.0f)
	{
		return stockHead;
	}
	r = ratio > 0.0f ? (int)((float)body * ratio) : stockHead;
	if (min <= 0)
	{
		min = stockMin;
	}
	return r < min ? min : r;
}

int vg_TU_Reflect(int damage, float factor)
{
	int r;

	if (damage <= 0 || factor <= 0.0f)
	{
		return 0;
	}
	r = (int)((float)damage * factor + 0.5f);
	return r < 1 ? 1 : r;
}

int vg_TU_StaminaGain(int time, int msec, int rate, int percent)
{
	int from, perSecond;

	if (msec <= 0 || percent <= 0 || rate <= 0)
	{
		return 0;
	}
	/* Position inside a second: small numbers, so nothing overflows
	 * however long the server has been running. A whole second always
	 * adds up to exactly perSecond. */
	perSecond = rate * percent / 100;
	from      = (time - msec) % 1000;
	if (from < 0)
	{
		from += 1000;
	}
	return (from + msec) * perSecond / 1000 - from * perSecond / 1000;
}

int vg_TU_HitLevel(int damage)
{
	int l;

	if (damage <= 0)
	{
		return 0;
	}
	l = (damage + 9) / 10;
	return l > 15 ? 15 : l;
}

int vg_TU_HitVolume(int level)
{
	int v;

	if (level <= 0)
	{
		return 127;
	}
	/* An SMG body hit (18 HP) is clearly softer than normal, 50 HP is
	 * about normal, 100 HP and more is loud. */
	v = 57 + level * 14;
	return v > 200 ? 200 : v;
}
