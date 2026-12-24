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
 * cg_vg_kinds.c - client side of the weapon kinds (bg_vg_kinds.h): the keys.
 *
 * Which kinds there are and which one is chosen comes with the playerState.
 * A key press sends the wish ("vgkind"); until the answer is back the wish
 * counts here, so that quick presses go on from it and not from the past.
 *
 * Two ways, each with a switch for the player: the alt weapon key
 * (cg_vgKindAlt) and the weapon's number key again (cg_vgKindKey). With
 * both off /vg_nextkind still does it. While the server offers no kinds the
 * mask is 0 and every key does what it always did.
 */

#include "cg_local.h"
#include "cg_vg_kinds.h"

/* How long to believe the own wish: two round trips on a bad line. */
#define VG_KD_WISH_MS  600

static struct
{
	int wish[VG_KS_COUNT];
	int wishTime[VG_KS_COUNT];   /* 0 = none */
	int time;
} s_kd;

/* cg_weapons.c, not in cg_local.h. */
qboolean CG_CheckCanSwitch(void);

int CG_VG_KindSlot(int weapon)
{
	return weapon == WP_LANDMINE ? VG_KS_MINE : (weapon == WP_SMOKE_BOMB ? VG_KS_SMOKE : -1);
}

static int CG_VG_KindStat(void)
{
	return cg.snap ? cg.snap->ps.stats[STAT_VG_KINDS] : 0;
}

int CG_VG_KindMask(vg_kindSlot_t slot)
{
	return vg_KD_Mask(CG_VG_KindStat(), slot);
}

int CG_VG_Kind(vg_kindSlot_t slot)
{
	int age = cg.time - s_kd.wishTime[slot];

	if (s_kd.wishTime[slot] && age >= 0 && age < VG_KD_WISH_MS && (CG_VG_KindMask(slot) & (1 << s_kd.wish[slot])))
	{
		return s_kd.wish[slot];
	}
	return vg_KD_Get(CG_VG_KindStat(), slot);
}

const char *CG_VG_KindName(vg_kindSlot_t slot, int kind)
{
	if (slot == VG_KS_SMOKE)
	{
		return kind == VG_KD_SMOKE_GAS ? __("Gas grenade") : __("Smoke grenade");
	}
	switch (kind)
	{
	case VG_KD_MINE_BOUNCE: return __("Bouncing mine");
	case VG_KD_MINE_GAS:    return __("Gas mine");
	case VG_KD_MINE_TRIP:   return __("Trip mine");
	default:                return __("Landmine");
	}
}

int CG_VG_KindTime(void)
{
	return s_kd.time;
}

void CG_VG_Kinds_Want(vg_kindSlot_t slot, int kind)
{
	s_kd.wish[slot]     = kind;
	s_kd.wishTime[slot] = cg.time;
	s_kd.time           = cg.time;
	trap_SendClientCommand(va("vgkind %d %d", (int)slot, kind));
}

/** Another weapon on this key that he could take? */
static int CG_VG_Kinds_Others(int bank, int weapon)
{
	int i;

	for (i = 0; i < MAX_WEAPS_IN_BANK_MP; i++)
	{
		weapon_t w = CG_WeaponInBank(bank, i);

		if (w && w != weapon && CG_WeaponSelectable(w, qfalse))
		{
			return 1;
		}
	}
	return 0;
}

qboolean CG_VG_Kinds_Bank(int bank)
{
	int slot = CG_VG_KindSlot(cg.weaponSelect), cur = 0, next = 0;

	if (slot < 0 || !CG_WeaponIndex(cg.weaponSelect, &cur, NULL) || cur != bank)
	{
		return qfalse;
	}
	if (vg_KD_Press(CG_VG_KindMask((vg_kindSlot_t)slot), CG_VG_Kind((vg_kindSlot_t)slot), cg_vgKindKey.integer,
	                CG_VG_Kinds_Others(bank, cg.weaponSelect), &next) != VG_KP_KIND)
	{
		return qfalse;
	}
	CG_VG_Kinds_Want((vg_kindSlot_t)slot, next);
	return qtrue;
}

void CG_VG_Kinds_Restart(int weapon)
{
	int slot = CG_VG_KindSlot(weapon), first;

	if (slot < 0 || !cg_vgKindKey.integer || !CG_VG_KindMask((vg_kindSlot_t)slot))
	{
		return;
	}
	first = vg_KD_Valid(CG_VG_KindMask((vg_kindSlot_t)slot), 0);
	if (first != CG_VG_Kind((vg_kindSlot_t)slot))
	{
		CG_VG_Kinds_Want((vg_kindSlot_t)slot, first);
	}
}

static qboolean CG_VG_Kinds_Cycle(int weapon)
{
	int slot = CG_VG_KindSlot(weapon), next;

	if (slot < 0 || (next = vg_KD_Next(CG_VG_KindMask((vg_kindSlot_t)slot), CG_VG_Kind((vg_kindSlot_t)slot), 1)) < 0)
	{
		return qfalse;
	}
	CG_VG_Kinds_Want((vg_kindSlot_t)slot, next);
	return qtrue;
}

qboolean CG_VG_Kinds_Alt(void)
{
	return cg_vgKindAlt.integer ? CG_VG_Kinds_Cycle(cg.weaponSelect) : qfalse;
}

void CG_VG_NextKind_f(void)
{
	if (!CG_CheckCanSwitch())
	{
		return;
	}
	/* The weapon in his hand, else the one he carries. */
	if (CG_VG_Kinds_Cycle(cg.weaponSelect))
	{
		return;
	}
	if (!CG_VG_Kinds_Cycle(WP_LANDMINE))
	{
		CG_VG_Kinds_Cycle(WP_SMOKE_BOMB);
	}
}

void CG_VG_Kinds_Clear(void)
{
	Com_Memset(&s_kd, 0, sizeof(s_kd));
}
