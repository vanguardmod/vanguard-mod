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
 * cg_vg_weaponlist.c - list of the carried weapons at the edge of the
 * screen: number key, picture, name, ammunition, and under a mine or smoke
 * grenade its kinds (bg_vg_kinds.h) with the chosen one marked.
 *
 * cg_vgWeaponList: -1 = shown for a moment after a change, but only on
 * servers that offer kinds, because there a player has to see what he
 * chose; 0 = never, 1 = for a moment on every server, 2 = always.
 *
 * Place: on the left between the fireteam list (above) and the messages
 * (below), or on the right under the compass. When the room is too small it
 * is drawn smaller rather than over something else.
 */

#include "cg_local.h"
#include "cg_vg_kinds.h"
#include "cg_vg_look.h"

#define VG_WL_ROW     12.0f   /* height of a weapon    */
#define VG_WL_SUB      8.5f   /* height of a kind      */
#define VG_WL_KEY      9.0f
#define VG_WL_ICON    12.0f   /* height; twice as wide */
#define VG_WL_MAX     24

typedef struct
{
	int bank;             /* 0 = a kind of the weapon above */
	int weapon;           /* row of the weapon tables       */
	int chosen;
	char name[32];        /* a copy: translated texts share a few buffers */
	int ammo, reserve;    /* -1 = nothing to say            */
} vg_wlRow_t;

/** Names for what has none in the statistics. */
static const char *CG_VG_WL_Name(int w)
{
	int ws;

	switch (w)
	{
	case WP_MEDIC_SYRINGE:    return __("Syringe");
	case WP_MEDIC_ADRENALINE: return __("Adrenaline");
	case WP_MEDKIT:           return __("Health pack");
	case WP_AMMO:             return __("Ammo pack");
	case WP_PLIERS:           return __("Pliers");
	case WP_BINOCULARS:       return __("Binoculars");
	case WP_SMOKE_MARKER:     return __("Airstrike");
	case WP_SMOKE_BOMB:       return __("Smoke grenade");
	case WP_LANDMINE:         return __("Landmine");
	case WP_SATCHEL:
	case WP_SATCHEL_DET:      return __("Satchel");
	case WP_VENOM:            return "Venom";
	case WP_VG_BUNDLE:        return __("Bundle grenade");
	case WP_VG_MOLOTOV:       return __("Molotov");
	default:                  break;
	}
	ws = (int)GetWeaponTableData(w)->indexWeaponStat;
	return ws < WS_MAX ? __(aWeaponInfo[ws].pszName) : "";
}

static void CG_VG_WL_Ammo(vg_wlRow_t *r)
{
	const playerState_t *ps = &cg.snap->ps;
	int                 w   = r->weapon;

	r->ammo = r->reserve = -1;
	if (w == WP_VG_TRIPMINE)
	{
		r->ammo = vg_KD_TripLeft(ps->stats[STAT_VG_KINDS]);
		return;
	}
	/* The landmine's number is the team's, not his. */
	if (!GetWeaponTableData(w)->useAmmo || w == WP_LANDMINE)
	{
		return;
	}
	r->ammo = ps->ammoclip[GetWeaponTableData(w)->clipIndex];
	if (GetWeaponTableData(w)->useClip)
	{
		r->reserve = ps->ammo[GetWeaponTableData(w)->ammoIndex];
		if (GetWeaponTableData(w)->akimboSideArm)
		{
			r->ammo += ps->ammoclip[GetWeaponTableData(GetWeaponTableData(w)->akimboSideArm)->clipIndex];
		}
	}
	else
	{
		r->ammo += ps->ammo[GetWeaponTableData(w)->ammoIndex];
	}
}

/** Collect the lines; the height at size 1 comes back in *h. */
static int CG_VG_WL_Collect(vg_wlRow_t *row, float *h)
{
	int bank, i, k, n = 0, first;

	*h = 0.0f;
	for (bank = 1; bank < MAX_WEAP_BANKS_MP; bank++)
	{
		for (i = 0, first = n; i < MAX_WEAPS_IN_BANK_MP; i++)
		{
			int w = CG_WeaponInBank(bank, i), slot, mask;

			if (!w || n >= VG_WL_MAX || !CG_WeaponSelectable(w, qfalse))
			{
				continue;
			}
			/* The same gun with and without silencer or launcher: once. */
			for (k = first; k < n && (int)GetWeaponTableData(w)->weapAlts != row[k].weapon; k++)
			{
			}
			if (k < n)
			{
				continue;
			}
			slot = CG_VG_KindSlot(w);
			mask = slot >= 0 ? CG_VG_KindMask((vg_kindSlot_t)slot) : 0;

			row[n].bank   = bank;
			row[n].weapon = (mask && w == WP_LANDMINE && CG_VG_Kind(VG_KS_MINE) == VG_KD_MINE_TRIP) ? WP_VG_TRIPMINE : w;
			row[n].chosen = w == cg.weaponSelect || ((int)GetWeaponTableData(w)->weapAlts == cg.weaponSelect && cg.weaponSelect);
			Q_strncpyz(row[n].name, mask ? CG_VG_KindName((vg_kindSlot_t)slot, CG_VG_Kind((vg_kindSlot_t)slot)) : CG_VG_WL_Name(w), sizeof(row[n].name));
			CG_VG_WL_Ammo(&row[n]);
			n++;
			*h += VG_WL_ROW;

			for (k = 0; vg_KD_Count(mask) > 1 && k < 4 && n < VG_WL_MAX; k++)
			{
				if (mask & (1 << k))
				{
					row[n].bank   = 0;
					row[n].weapon = w;
					row[n].chosen = k == CG_VG_Kind((vg_kindSlot_t)slot);
					Q_strncpyz(row[n].name, CG_VG_KindName((vg_kindSlot_t)slot, k), sizeof(row[n].name));
					row[n].ammo   = row[n].reserve = -1;
					n++;
					*h += VG_WL_SUB;
				}
			}
		}
	}
	return n;
}

void CG_VG_WeaponList_Draw(void)
{
	playerState_t  *ps  = &cg.snap->ps;
	int            mode = cg_vgWeaponList.integer, ms = MAX(cg_vgWeaponListTime.integer, 200), age, n, i;
	vg_wlRow_t     row[VG_WL_MAX];
	float          size, w, h, x, y, top, bottom, alpha = 1.0f;
	vec4_t         c, back;
	hudStucture_t  *hud = CG_GetActiveHUD();

	if (mode < 0)
	{
		mode = atoi(Info_ValueForKey(CG_ConfigString(CS_VG_FUN), "vgkd")) ? 1 : 0;
	}
	if (!mode || cg.demoPlayback || ps->pm_type != PM_NORMAL || ps->stats[STAT_HEALTH] <= 0
	    || (ps->pm_flags & (PMF_FOLLOW | PMF_LIMBO)) || ps->persistant[PERS_TEAM] == TEAM_SPECTATOR
	    || BG_PlayerMounted(ps->eFlags) || cg.zoomedBinoc || cg.zoomed)
	{
		return;
	}
	if (mode == 1)
	{
		age = cg.time - MAX(cg.weaponSelectTime, CG_VG_KindTime());
		if (age < 0 || age >= ms)
		{
			return;
		}
		alpha = ms - age < 200 ? (ms - age) / 200.0f : 1.0f;
	}
	n = CG_VG_WL_Collect(row, &h);
	if (!n)
	{
		return;
	}

	size = Com_Clamp(0.5f, 2.0f, cg_vgWeaponListSize.value);
	w    = cg_vgWeaponListNames.integer ? 128.0f : 74.0f;
	if (cg_vgWeaponListSide.integer)
	{
		top    = 140.0f;   /* compass */
		bottom = 330.0f;
	}
	else
	{
		top    = 20.0f;
		bottom = 380.0f;
		if (hud->popupmessages.visible && hud->popupmessages.location.x < 6.0f + w * size)
		{
			bottom = MIN(bottom, hud->popupmessages.location.y - 4.0f);
		}
		/* Clear of the fireteam list and of questions and votes. */
		CG_VgLook_Gap(6.0f, w * size, h * size + 8.0f, &top, &bottom);
		top    += 4.0f;
		bottom -= 4.0f;
	}
	/* Smaller rather than over something else. */
	if (h * size > bottom - top)
	{
		size = MAX((bottom - top) / h, 0.6f);
	}
	x = (cg_vgWeaponListSide.integer ? Ccg_WideX(SCREEN_WIDTH) - 6.0f - w * size : 6.0f) + cg_vgWeaponListX.value;
	y = bottom - h * size + cg_vgWeaponListY.value;
	if (!cg_vgWeaponListSide.integer && y < top - 1.0f && cg_vgWeaponListY.value == 0.0f)
	{
		CG_VgLook_Place(&x, &y, w * size, h * size);   /* not even that: next to it */
	}

	for (i = 0; i < n; i++)
	{
		const vg_wlRow_t *r = &row[i];
		float            rh = (r->bank ? VG_WL_ROW : VG_WL_SUB) * size, tx;

		Vector4Set(back, 0.0f, 0.0f, 0.0f, (r->chosen && r->bank ? 0.72f : 0.50f) * alpha);
		CG_FillRect(x, y, w * size, rh, back);
		Vector4Copy(r->chosen ? colorWhite : vg_lookLabel, c);
		c[3] *= alpha;
		if (r->bank)
		{
			const weaponInfo_t *wi   = &cg_weapons[r->weapon];
			qhandle_t          icon  = r->chosen && wi->weaponIcon[1] ? wi->weaponIcon[1] : wi->weaponIcon[0];
			float              iconH = VG_WL_ICON * size - 1.0f, iconW = iconH * MAX(wi->weaponIconScale, 1);
			vec4_t             white;

			CG_VgLook_Text(x + 5.0f * size, y + 8.8f * size, va("%d", r->bank), 0.15f * size, c, ITEM_ALIGN_CENTER, 0.0f, 0.0f, &cgs.media.limboFont2);
			if (r->chosen)
			{
				vec4_t mark;

				Vector4Copy(vg_lookRed, mark);
				mark[3] *= alpha;
				CG_FillRect(x, y, 1.5f * size, rh, mark);
			}
			tx = x + (VG_WL_KEY + 2.0f * VG_WL_ICON + 4.0f) * size;
			if (icon)
			{
				Vector4Set(white, 1.0f, 1.0f, 1.0f, alpha * (r->chosen ? 1.0f : 0.85f));
				trap_R_SetColor(white);
				CG_DrawPic(tx - 3.0f * size - iconW, y + 0.5f, iconW, iconH, icon);
				trap_R_SetColor(NULL);
			}
			if (cg_vgWeaponListNames.integer)
			{
				CG_VgLook_Text(tx, y + 8.8f * size, r->name, 0.15f * size, c, ITEM_ALIGN_LEFT, 58.0f * size, 0.0f, &cgs.media.limboFont2);
			}
			if (r->ammo >= 0)
			{
				CG_VgLook_Text(x + (w - 3.0f) * size, y + 8.8f * size, r->reserve >= 0 ? va("%d/%d", r->ammo, r->reserve) : va("%d", r->ammo),
				               0.14f * size, c, ITEM_ALIGN_RIGHT, 0.0f, 0.0f, &cgs.media.limboFont2);
			}
		}
		else
		{
			tx = x + (cg_vgWeaponListNames.integer ? VG_WL_KEY + 2.0f * VG_WL_ICON + 4.0f : 12.0f) * size;
			CG_VgLook_Text(tx, y + 6.5f * size, va("%s %s", r->chosen ? ">" : "-", r->name), 0.125f * size, c, ITEM_ALIGN_LEFT,
			               (x + w * size) - tx - 2.0f, 0.0f, &cgs.media.limboFont2);
		}
		y += rh;
	}
}
