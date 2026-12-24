/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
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
 * cg_vg_dm.c - client half of the game mode Deathmatch (vg_mode dm, server
 * side g_vg_mode_dm.c): the line under the top edge and the result in the
 * intermission. Target and leader come from CS_VG_FUN key "vgdm"
 * (bg_vg_dm.c), the own kills and place with the command "vgdm", because
 * they are nobody else's business and change with every kill.
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "../game/bg_vg_dm.h"

static struct
{
	int kills, place;   /* place 0 = nothing told yet */
} s_cgdm;

qboolean CG_VG_Dm_ServerCommand(const char *cmd)
{
	if (Q_stricmp(cmd, "vgdm"))
	{
		return qfalse;
	}
	s_cgdm.kills = Q_atoi(CG_Argv(1));
	s_cgdm.place = trap_Argc() > 2 ? Q_atoi(CG_Argv(2)) : 0;
	return qtrue;
}

static qboolean CG_VG_Dm_State(const vg_mode_cs_t *st, vg_dm_cs_t *out)
{
	if (!st || Q_stricmp(st->name, VG_DM_MODE_NAME))
	{
		return qfalse;
	}
	return vg_DM_UnpackCS(Info_ValueForKey(CG_ConfigString(CS_VG_FUN), VG_DM_CS_KEY), out) ? qtrue : qfalse;
}

static const char *CG_VG_Dm_Name(int slot)
{
	return (slot >= 0 && slot < MAX_CLIENTS && cgs.clientinfo[slot].infoValid) ? cgs.clientinfo[slot].name : NULL;
}

qboolean CG_VG_Dm_Draw2D(const vg_mode_cs_t *st)
{
	static vec4_t white = { 1.f, 1.f, 1.f, 1.f };
	vg_dm_cs_t    s;
	const char    *who, *line;

	if (Q_stricmp(st->name, VG_DM_MODE_NAME))
	{
		return qfalse;
	}
	if (cg_vgDmHud.integer <= 0 || st->phase != VG_MODE_PH_PLAY || !CG_VG_Dm_State(st, &s))
	{
		return qtrue;
	}
	who  = CG_VG_Dm_Name(s.slot);
	line = s.target ? va(__("^3DEATHMATCH^7  to %d kills"), s.target) : __("^3DEATHMATCH");
	CG_VG_Mode_Center(who ? va("%s  -  %s", line, va(__("%s^7 leads with %d"), who, s.kills)) : line, 56, .2f, white);
	/* Not for somebody who only watches: the number is his own. */
	if (s_cgdm.place > 0 && cg.snap && cg.snap->ps.clientNum == cg.clientNum && cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR)
	{
		CG_VG_Mode_Center(va(__("Your kills: %d   Place %d"), s_cgdm.kills, s_cgdm.place), 72, .2f, white);
	}
	return qtrue;
}

const char *CG_VG_Dm_MapLine(const vg_mode_cs_t *st, float *bg)
{
	vg_dm_cs_t s;
	const char *who;

	if (!CG_VG_Dm_State(st, &s))
	{
		return NULL;
	}
	bg[0] = .15f;
	bg[1] = .13f;
	who   = CG_VG_Dm_Name(s.slot);
	return who ? va("^3%s:^7 %s (%d)", __("Deathmatch"), va(__("%s^7 wins the map"), who), s.kills)
	       : va("^3%s:^7 %s", __("Deathmatch"), __("no single winner on this map"));
}
