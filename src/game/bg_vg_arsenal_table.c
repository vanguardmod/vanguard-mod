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
 * bg_vg_arsenal_table.c - puts the PPSh settings into the shared tables.
 *
 * Why the tables: limbo menu, spawn, pick-up, drop and the setclass
 * commands all read the list of primary weapons in bg_playerClasses, and
 * pmove, reload, HUD and Bullet_Fire all read the weapon table. One extra
 * row in the class list (each list has room for three more) makes the
 * weapon selectable everywhere without touching any of that code. While
 * vg_fun_ppsh is 0 the row does not exist and the lists are exactly the
 * stock ones - the same in cup mode.
 *
 * Runs in qagame (settings from the cvars) and in cgame (from CS_VG_FUN),
 * each on its own copy of the tables.
 */

#ifdef CGAMEDLL
#include "../cgame/cg_local.h"
#else
#include "../qcommon/q_shared.h"
#include "bg_public.h"
#endif

#include "bg_vg_arsenal_table.h"

void vg_BG_PpshApply(const vg_ppsh_t *p)
{
	weaponTable_t *wt = &weaponTable[WP_VG_PPSH];
	int           team, cls, i;

	wt->maxClip      = p->clip;
	wt->maxAmmo      = vg_PP_MaxAmmo(p);
	wt->nextShotTime = p->rate;

	for (team = 0; team < 2; team++)
	{
		for (cls = PC_SOLDIER; cls < NUM_PLAYER_CLASSES; cls++)
		{
			bg_weaponclass_t *row = bg_playerClasses[team][cls].classPrimaryWeapons;

			/* First free place, or the one from the last call: it is
			 * always the last entry, so the stock numbering of the
			 * weapons ("setclass s 3") stays. */
			for (i = 0; i < MAX_WEAPS_PER_CLASS; i++)
			{
				if (!row[i].weapon || row[i].weapon == WP_VG_PPSH)
				{
					break;
				}
			}
			if (i == MAX_WEAPS_PER_CLASS)
			{
				continue;
			}
			Com_Memset(&row[i], 0, sizeof(row[i]));
			if (vg_PP_ClassHas(p, team, cls))
			{
				row[i].weapon       = WP_VG_PPSH;
				row[i].skill        = SK_LIGHT_WEAPONS;
				row[i].startingAmmo = p->ammo;
				row[i].startingClip = p->clip;
			}
		}
	}
}

/** Take the shotgun out of a class list; it is always the last entry. */
static void vg_BG_ShotgunDrop(bg_weaponclass_t *row)
{
	int i;

	for (i = 0; i < MAX_WEAPS_PER_CLASS && row[i].weapon; i++)
	{
		if (row[i].weapon == WP_VG_SHOTGUN)
		{
			Com_Memset(&row[i], 0, sizeof(row[i]));
			return;
		}
	}
}

void vg_BG_ClassWeaponsApply(int bothSmgs, const vg_ppsh_t *ppsh, const vg_shotgun_t *sg)
{
	weaponTable_t *wt = &weaponTable[WP_VG_SHOTGUN];
	int           team, cls, i;

	wt->maxClip      = sg->clip;
	wt->maxAmmo      = vg_SG_MaxAmmo(sg);
	wt->nextShotTime = sg->rate;
	wt->reloadTime   = sg->reload;

	/* The two functions below count on being the last ones in the lists. */
	for (team = 0; team < 2; team++)
	{
		for (cls = PC_SOLDIER; cls < NUM_PLAYER_CLASSES; cls++)
		{
			vg_BG_ShotgunDrop(bg_playerClasses[team][cls].classPrimaryWeapons);
		}
	}
	vg_BG_SmgApply(bothSmgs);
	vg_BG_PpshApply(ppsh);
	for (team = 0; team < 2; team++)
	{
		for (cls = PC_SOLDIER; cls < NUM_PLAYER_CLASSES; cls++)
		{
			bg_weaponclass_t *row = bg_playerClasses[team][cls].classPrimaryWeapons;

			for (i = 0; i < MAX_WEAPS_PER_CLASS && row[i].weapon; i++)
			{
			}
			if (i < MAX_WEAPS_PER_CLASS && vg_SG_ClassHas(sg, team, cls))
			{
				row[i].weapon       = WP_VG_SHOTGUN;
				row[i].skill        = SK_LIGHT_WEAPONS;
				row[i].startingAmmo = sg->ammo;
				row[i].startingClip = sg->clip;
			}
		}
	}
}

void vg_BG_SmgApply(int on)
{
	int team, cls, i;

	for (team = 0; team < 2; team++)
	{
		weapon_t own   = team == 0 ? WP_MP40 : WP_THOMPSON;
		weapon_t other = team == 0 ? WP_THOMPSON : WP_MP40;

		for (cls = PC_SOLDIER; cls < NUM_PLAYER_CLASSES; cls++)
		{
			bg_weaponclass_t *row = bg_playerClasses[team][cls].classPrimaryWeapons;
			int              has  = -1, n = 0, add = -1;

			for (i = 0; i < MAX_WEAPS_PER_CLASS && row[i].weapon; i++)
			{
				if (row[i].weapon == own)
				{
					has = i;
				}
				else if (row[i].weapon == other)
				{
					add = i;
				}
				n = i + 1;
			}
			if (on && has >= 0 && add < 0 && n < MAX_WEAPS_PER_CLASS - 1)
			{
				/* Behind the stock weapons (their numbers stay), before
				 * the PPSh, which vg_BG_PpshApply looks for next. */
				if (n > 0 && row[n - 1].weapon == WP_VG_PPSH)
				{
					row[n] = row[n - 1];
					n--;
				}
				row[n]        = row[has];
				row[n].weapon = other;
			}
			else if (!on && add >= 0)
			{
				/* Close the gap; the rest behind it can only be the PPSh. */
				for (i = add; i < MAX_WEAPS_PER_CLASS - 1; i++)
				{
					row[i] = row[i + 1];
				}
				Com_Memset(&row[MAX_WEAPS_PER_CLASS - 1], 0, sizeof(row[0]));
			}
		}
	}
}
