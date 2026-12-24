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
 * cg_vg_weaponlist.c - small list of the carried weapons at the edge of the
 * screen: one narrow row per number key with the pictures of the weapons on
 * it. For the mine or smoke grenade in the hand the row shows its kinds
 * (bg_vg_kinds.h) instead, the chosen one marked.
 *
 * cg_vgWeaponList (VG_WLM_*): -1 = after a number key or a change of the
 * kind, but only on servers that offer kinds, because there a player has to
 * see what he chose; 0 = never; 1 = the same on every server; 2 = after
 * every change of the weapon (wheel, pickup, empty gun); 3 = always.
 *
 * cg_vgWeaponListNames and cg_vgWeaponListAmmo need a row for each weapon,
 * so with one of them the weapons on a key stand below each other.
 *
 * Place: on the left between the fireteam list (above) and the messages
 * (below), or on the right under the compass. When the room is too small it
 * is drawn smaller rather than over something else.
 */

#include "cg_local.h"
#include "cg_vg_kinds.h"
#include "cg_vg_look.h"

#define VG_WL_ROW     11.0f   /* height of a row                       */
#define VG_WL_KEY      9.0f   /* room for the number                   */
#define VG_WL_ICON     9.0f   /* height; a long gun is twice as wide   */
#define VG_WL_GAP      2.0f
#define VG_WL_NAME    52.0f
#define VG_WL_AMMO    22.0f
#define VG_WL_ROWS    16
#define VG_WL_ICONS    5      /* in one row                            */

typedef struct
{
	qhandle_t pic;
	float width;          /* in icon heights */
	int chosen;
} vg_wlIcon_t;

typedef struct
{
	int bank;
	int weapon;           /* row of the weapon tables, for name and ammunition */
	int chosen;
	int num;
	vg_wlIcon_t icon[VG_WL_ICONS];
	char name[32];        /* a copy: translated texts share a few buffers */
	int ammo, reserve;    /* -1 = nothing to say            */
} vg_wlRow_t;

/* Our own pictures of the kinds (assets-source/kindicons/make.py): the
 * weapons themselves share theirs. Order: vg_kindSlot_t, kind. */
static qhandle_t   s_wlKind[VG_KS_COUNT][4];
static const char *s_wlKindPic[VG_KS_COUNT][4] =
{
	{ "icons/vg_kind_landmine", "icons/vg_kind_bounce", "icons/vg_kind_gasmine", "icons/vg_kind_trip" },
	{ "icons/vg_kind_smoke",    "icons/vg_kind_gas",    NULL,                    NULL                 },
};

/* cg.time of the last press of a number key, 0 = none on this map */
static int s_wlKeyTime;

void CG_VG_WeaponList_Init(void)
{
	int i, k;

	s_wlKeyTime = 0;
	for (i = 0; i < VG_KS_COUNT; i++)
	{
		for (k = 0; k < 4; k++)
		{
			s_wlKind[i][k] = s_wlKindPic[i][k] ? trap_R_RegisterShaderNoMip(s_wlKindPic[i][k]) : 0;
		}
	}
}

void CG_VG_WeaponList_Key(void)
{
	s_wlKeyTime = cg.time;
}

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

static void CG_VG_WL_AddIcon(vg_wlRow_t *r, qhandle_t pic, float width, int chosen)
{
	if (pic && r->num < VG_WL_ICONS)
	{
		r->icon[r->num].pic    = pic;
		r->icon[r->num].width  = width;
		r->icon[r->num].chosen = chosen;
		r->num++;
	}
}

/** Collect the rows. @param single  a row for each weapon, not for each key */
static int CG_VG_WL_Collect(vg_wlRow_t *row, int single)
{
	int bank, i, k, n = 0;

	for (bank = 1; bank < MAX_WEAP_BANKS_MP; bank++)
	{
		int seen[MAX_WEAPS_IN_BANK_MP], num = 0;

		for (i = 0; i < MAX_WEAPS_IN_BANK_MP; i++)
		{
			int              w = CG_WeaponInBank(bank, i), slot, mask, chosen;
			vg_wlRow_t       *r;
			const weaponInfo_t *wi;

			if (!w || !CG_WeaponSelectable(w, qfalse))
			{
				continue;
			}
			/* The same gun with and without silencer or launcher: once. */
			for (k = 0; k < num && (int)GetWeaponTableData(w)->weapAlts != seen[k]; k++)
			{
			}
			if (k < num)
			{
				continue;
			}
			if (!num || single)
			{
				if (n >= VG_WL_ROWS)
				{
					return n;
				}
				Com_Memset(&row[n], 0, sizeof(row[n]));
				row[n].bank = bank;
				row[n].ammo = row[n].reserve = -1;
				n++;
			}
			seen[num++] = w;
			r           = &row[n - 1];
			slot        = CG_VG_KindSlot(w);
			mask        = slot >= 0 ? CG_VG_KindMask((vg_kindSlot_t)slot) : 0;
			chosen      = w == cg.weaponSelect || ((int)GetWeaponTableData(w)->weapAlts == cg.weaponSelect && cg.weaponSelect);
			r->chosen  |= chosen;

			if (single)
			{
				r->weapon = (mask && w == WP_LANDMINE && CG_VG_Kind(VG_KS_MINE) == VG_KD_MINE_TRIP) ? WP_VG_TRIPMINE : w;
				Q_strncpyz(r->name, mask ? CG_VG_KindName((vg_kindSlot_t)slot, CG_VG_Kind((vg_kindSlot_t)slot)) : CG_VG_WL_Name(w), sizeof(r->name));
				CG_VG_WL_Ammo(r);
			}
			/* The kinds of the weapon in the hand, or of one in the pocket
			 * when /vg_nextkind has just changed it there. */
			if (vg_KD_Count(mask) > 1 && (chosen || (CG_VG_KindTime() > s_wlKeyTime && CG_VG_KindSlot(cg.weaponSelect) < 0)))
			{
				for (k = 0; k < 4; k++)
				{
					if (mask & (1 << k))
					{
						CG_VG_WL_AddIcon(r, s_wlKind[slot][k], 1.0f, k == CG_VG_Kind((vg_kindSlot_t)slot));
					}
				}
				continue;
			}
			wi = &cg_weapons[w];
			/* The plain white picture of the fireteam list; the one for the
			 * weapon in the hand is dark and unreadable at this size. */
			CG_VG_WL_AddIcon(r, wi->weaponIcon[0] ? wi->weaponIcon[0] : wi->weaponIcon[1], MAX(wi->weaponIconScale, 1), chosen);
		}
	}
	return n;
}

/** Width of the row at size 1. */
static float CG_VG_WL_Width(const vg_wlRow_t *r)
{
	float w = VG_WL_KEY + VG_WL_GAP;
	int   i;

	for (i = 0; i < r->num; i++)
	{
		w += r->icon[i].width * VG_WL_ICON + VG_WL_GAP;
	}
	return w;
}

void CG_VG_WeaponList_Draw(void)
{
	playerState_t *ps   = &cg.snap->ps;
	int           names = cg_vgWeaponListNames.integer, ammo = cg_vgWeaponListAmmo.integer, n, i, k;
	vg_wlRow_t    row[VG_WL_ROWS];
	float         size, w = 0.0f, h, x, y, top, bottom, alpha;
	vec4_t        c;
	hudStucture_t *hud = CG_GetActiveHUD();

	if (cg.demoPlayback || ps->pm_type != PM_NORMAL || ps->stats[STAT_HEALTH] <= 0
	    || (ps->pm_flags & (PMF_FOLLOW | PMF_LIMBO)) || ps->persistant[PERS_TEAM] == TEAM_SPECTATOR
	    || BG_PlayerMounted(ps->eFlags) || cg.zoomedBinoc || cg.zoomed)
	{
		return;
	}
	i     = MAX(s_wlKeyTime, CG_VG_KindTime());
	alpha = vg_KD_ListAlpha(cg_vgWeaponList.integer, Q_atoi(Info_ValueForKey(CG_ConfigString(CS_VG_FUN), "vgkd")),
	                        i ? cg.time - i : -1, cg.weaponSelectTime ? cg.time - cg.weaponSelectTime : -1,
	                        MAX(cg_vgWeaponListTime.integer, VG_WL_FADE_MS));
	if (alpha <= 0.0f || !(n = CG_VG_WL_Collect(row, names || ammo)))
	{
		return;
	}

	for (i = 0; i < n; i++)
	{
		w = MAX(w, CG_VG_WL_Width(&row[i]));
	}
	w   += (names ? VG_WL_NAME : 0.0f) + (ammo ? VG_WL_AMMO : 0.0f);
	h    = n * VG_WL_ROW;
	size = Com_Clamp(0.5f, 2.0f, cg_vgWeaponListSize.value);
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

	for (i = 0; i < n; i++, y += VG_WL_ROW * size)
	{
		const vg_wlRow_t *r    = &row[i];
		int              right = cg_vgWeaponListSide.integer;
		float            tx, kx, rw, iy = y + (VG_WL_ROW - VG_WL_ICON) * 0.5f * size, base = y + 8.0f * size;

		/* No wider than what is in it, so little of the view is covered. On
		 * the right the numbers stand at the edge, the pictures left of
		 * them; with texts it is a table and looks the same on both sides. */
		rw = (names || ammo ? w : CG_VG_WL_Width(r)) * size;
		if (names || ammo)
		{
			right = 0;
		}
		kx = right ? x + (w - VG_WL_KEY) * size : x;
		tx = right ? x + w * size - rw + VG_WL_GAP * size : x + (VG_WL_KEY + VG_WL_GAP) * size;
		Vector4Set(c, 0.0f, 0.0f, 0.0f, (r->chosen ? 0.55f : 0.30f) * alpha);
		CG_FillRect(right ? x + w * size - rw : x, y, rw, VG_WL_ROW * size - 0.5f, c);
		if (r->chosen)
		{
			Vector4Copy(vg_lookRed, c);
			c[3] *= alpha;
			CG_FillRect(right ? x + (w - 1.2f) * size : x, y, 1.2f * size, VG_WL_ROW * size - 0.5f, c);
		}
		Vector4Copy(r->chosen ? colorWhite : vg_lookLabel, c);
		c[3] *= alpha;
		CG_VgLook_Text(kx + (right ? 3.5f : 5.5f) * size, base, va("%d", r->bank), 0.14f * size, c, ITEM_ALIGN_CENTER, 0.0f, 0.0f, &cgs.media.limboFont2);

		for (k = 0; k < r->num; k++)
		{
			float iw = r->icon[k].width * VG_WL_ICON * size;

			if (r->icon[k].chosen && r->num > 1)
			{
				/* Which of several it is: a light field and a red line. */
				Vector4Set(c, 1.0f, 1.0f, 1.0f, 0.22f * alpha);
				CG_FillRect(tx - 0.7f * size, y, iw + 1.4f * size, VG_WL_ROW * size - 0.5f, c);
				Vector4Copy(vg_lookRed, c);
				c[3] *= alpha;
				CG_FillRect(tx - 0.7f * size, y + (VG_WL_ROW - 1.0f) * size - 0.5f, iw + 1.4f * size, 1.0f * size, c);
			}
			Vector4Set(c, 1.0f, 1.0f, 1.0f, alpha * (r->icon[k].chosen ? 1.0f : 0.85f));
			trap_R_SetColor(c);
			CG_DrawPic(tx, iy, iw, VG_WL_ICON * size, r->icon[k].pic);
			trap_R_SetColor(NULL);
			tx += iw + VG_WL_GAP * size;
		}
		Vector4Copy(r->chosen ? colorWhite : vg_lookLabel, c);
		c[3] *= alpha;
		if (names)
		{
			CG_VgLook_Text(x + (w - (ammo ? VG_WL_AMMO : 0.0f) - VG_WL_NAME) * size, base, r->name, 0.13f * size, c, ITEM_ALIGN_LEFT, (VG_WL_NAME - 2.0f) * size, 0.0f, &cgs.media.limboFont2);
		}
		if (ammo && r->ammo >= 0)
		{
			CG_VgLook_Text(x + (w - 2.0f) * size, base, r->reserve >= 0 ? va("%d/%d", r->ammo, r->reserve) : va("%d", r->ammo),
			               0.12f * size, c, ITEM_ALIGN_RIGHT, 0.0f, 0.0f, &cgs.media.limboFont2);
		}
	}
}
