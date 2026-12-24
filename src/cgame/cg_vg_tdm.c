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
 * cg_vg_tdm.c - client half of the game mode Team Deathmatch (vg_mode
 * tdm, server side g_vg_mode_tdm.c): the score line under the top edge and
 * the result in the intermission. Everything comes from CS_VG_FUN key
 * "vgtd" (bg_vg_tdm.c). The stock HUD clock already shows the time left.
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "../game/bg_vg_tdm.h"

static qboolean CG_VG_Tdm_State(const vg_mode_cs_t *st, vg_tdm_cs_t *out)
{
	if (!st || Q_stricmp(st->name, VG_TDM_MODE_NAME))
	{
		return qfalse;
	}
	return vg_TDM_UnpackCS(Info_ValueForKey(CG_ConfigString(CS_VG_FUN), VG_TDM_CS_KEY), out) ? qtrue : qfalse;
}

qboolean CG_VG_Tdm_Draw2D(const vg_mode_cs_t *st)
{
	static vec4_t white = { 1.f, 1.f, 1.f, 1.f };
	vg_tdm_cs_t   s;

	if (Q_stricmp(st->name, VG_TDM_MODE_NAME))
	{
		return qfalse;
	}
	/* The mode is this one, so the shared round line must not appear, also
	 * when there is nothing to show. */
	if (cg_vgTdmHud.integer <= 0 || st->phase != VG_MODE_PH_PLAY || !CG_VG_Tdm_State(st, &s))
	{
		return qtrue;
	}
	if (s.target)
	{
		CG_VG_Mode_Center(va(__("^3TEAM DEATHMATCH^7  ^1Axis %d^7 : ^$%d Allies^7  to %d"), s.axis, s.allies, s.target), 56, .2f, white);
	}
	else
	{
		CG_VG_Mode_Center(va(__("^3TEAM DEATHMATCH^7  ^1Axis %d^7 : ^$%d Allies"), s.axis, s.allies), 56, .2f, white);
	}
	return qtrue;
}

const char *CG_VG_Tdm_MapLine(const vg_mode_cs_t *st, float *bg)
{
	vg_tdm_cs_t s;
	const char  *who;

	if (!CG_VG_Tdm_State(st, &s))
	{
		return NULL;
	}
	switch (st->winner)
	{
	case VG_MODE_WIN_AXIS:
		who   = __("the Axis win the map");
		bg[0] = .25f;
		break;
	case VG_MODE_WIN_ALLIES:
		who   = __("the Allies win the map");
		bg[2] = .25f;
		break;
	default:
		who   = __("a draw");
		bg[0] = .15f;
		bg[1] = .13f;
		break;
	}
	return va("^3%s:^7 %s  ^1%d^7 : ^$%d", __("Team Deathmatch"), who, s.axis, s.allies);
}
