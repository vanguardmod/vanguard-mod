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
 * cg_vg_arsenal.c - client side of PPSh, bundle grenade, shotgun and
 * Molotov cocktail (bg_vg_arsenal.h).
 *
 * The mod ships no models of its own for them yet. vg_ppsh.weap uses the
 * stock Sten, vg_bundle.weap the stock stick grenade, vg_shotgun.weap the
 * K43, vg_molotov.weap the smoke marker. A pk3 with finished models brings
 * weapons/vg_ppsh_own.weap (vg_bundle_own.weap, vg_shotgun_own.weap,
 * vg_molotov_own.weap) along with its files, and that one is loaded
 * instead: a new model may have other parts and tags, so the description
 * has to come with it. The file is looked for first, so a missing one
 * leaves no warning in the console.
 */

#include "cg_local.h"
#include "cg_vg_arsenal.h"
#include "../game/bg_vg_arsenal_table.h"
#include "../game/bg_vg_rules.h"

/* The small play rules pmove predicts with (bg_vg_rules.h). Filled by
 * vg_CG_ArsenalConfig before the first predicted frame. */
static vg_rulesPm_t s_rules = { 100, 0, 100, 0, 0, 1, 100, 12, 0, 0 };

void vg_CG_ArsenalConfig(void)
{
	vg_ppsh_t    p;
	vg_shotgun_t sg;

	/* No key (cup, off, other server) = switched off. */
	vg_PP_Unpack(Info_ValueForKey(CG_ConfigString(CS_VG_FUN), VG_PP_CS_KEY), &p);
	vg_RL_PmUnpack(Info_ValueForKey(CG_ConfigString(CS_VG_FUN), VG_RL_CS_KEY), &s_rules);
	bg_vgGunShowsHim = s_rules.gunShowsHim ? qtrue : qfalse;
	vg_SG_Unpack(Info_ValueForKey(CG_ConfigString(CS_VG_FUN), VG_SG_CS_KEY), &sg);
	vg_BG_ClassWeaponsApply(s_rules.smgChoice, &p, &sg);
}

const vg_rulesPm_t *vg_CG_RulesPm(void)
{
	return &s_rules;
}

const char *vg_CG_ArsenalWeapFile(const char *name)
{
	fileHandle_t f;
	const char   *own = va("weapons/%s_own.weap", name);
	int          len  = trap_FS_FOpenFile(own, &f, FS_READ);

	if (len >= 0)
	{
		trap_FS_FCloseFile(f);
	}
	return len > 0 ? own : va("weapons/%s.weap", name);
}
