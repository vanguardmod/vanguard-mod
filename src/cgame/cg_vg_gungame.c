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
 * cg_vg_gungame.c — the Gun Game HUD line (vg_mode gungame), drawn
 * under the framework's shared mode line (cg_vg_mode.c):
 *
 *   Step 5/16  FG42  next: Garand sniper     Leader: Name 12/16
 *
 * Everything comes from the "vgg" key of CS_VG_FUN (ladder, leader,
 * every slot's step; bg_vg_gungame.c packs and unpacks it), so the
 * line needs no server command of its own and a spectator following a
 * player sees that player's step. The weapon names are resolved for
 * the shown player's team ("smg" = MP40 for the Axis) and translated
 * with __() (assets/locale/de.po).
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "../game/bg_vg_mode.h"
#include "../game/bg_vg_gungame.h"

/** The unpacked "vgg", qfalse when Gun Game sends none (or garbage). */
static qboolean CG_VG_Gungame_Info(vg_gg_cs_t *gg)
{
	const char *cs = CG_ConfigString(CS_VG_FUN);

	if (!cs || !cs[0])
	{
		return qfalse;
	}
	return vg_GG_UnpackCS(Info_ValueForKey(cs, VG_GG_CS_KEY), gg) ? qtrue : qfalse;
}

/** Team number (1 Axis, 2 Allies) of a client for the weapon variant. */
static int CG_VG_Gungame_Team(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS || !cgs.clientinfo[clientNum].infoValid)
	{
		return 0;
	}
	return cgs.clientinfo[clientNum].team == TEAM_ALLIES ? 2 : (cgs.clientinfo[clientNum].team == TEAM_AXIS ? 1 : 0);
}

/** Translated display name of a ladder step for a team. */
static const char *CG_VG_Gungame_Weapon(const vg_gg_cs_t *gg, int step, int team)
{
	if (step < 0 || step >= gg->ladder.n)
	{
		return "";
	}
	return __(vg_GG_WeaponDisplay(vg_GG_Resolve(gg->ladder.w[step], team)));
}

void CG_VG_Gungame_Draw2D(const vg_mode_cs_t *st)
{
	static vec4_t white = { 1.f, 1.f, 1.f, 1.f };
	vg_gg_cs_t    gg;
	int           me, step, team;
	char          mine[160], lead[96];

	if (Q_stricmp(st->name, VG_GG_MODE_NAME) || !CG_VG_Gungame_Info(&gg) || !cg.snap)
	{
		return;
	}
	/* The shown player: yourself, or whom you follow as a spectator. */
	me   = cg.snap->ps.clientNum;
	step = (me >= 0 && me < gg.numSlots) ? gg.step[me] : -1;
	team = CG_VG_Gungame_Team(me);

	mine[0] = '\0';
	if (step >= 0)
	{
		Q_strncpyz(mine, va("^3%s^7  %s", va(__("Step %d/%d"), step + 1, gg.ladder.n), CG_VG_Gungame_Weapon(&gg, step, team)),
		           sizeof(mine));
		if (step + 1 < gg.ladder.n)
		{
			/* Plain white: the line sits on the sky on most maps, where
			 * a grey "next" was hard to read (checked on oasis). */
			Q_strcat(mine, sizeof(mine), va("  %s", va(__("next: %s"), CG_VG_Gungame_Weapon(&gg, step + 1, team))));
		}
		else
		{
			Q_strcat(mine, sizeof(mine), va("  ^1%s^7", __("LAST STEP")));
		}
	}
	lead[0] = '\0';
	/* No leader while everybody still stands on step 1 (the server picks
	 * the first of a tie, which would name a random player). */
	if (gg.leader >= 0 && gg.leader < gg.numSlots && gg.step[gg.leader] > 0 && cgs.clientinfo[gg.leader].infoValid)
	{
		Q_strncpyz(lead, va(__("Leader: %s^7 %d/%d"), cgs.clientinfo[gg.leader].name, gg.step[gg.leader] + 1, gg.ladder.n),
		           sizeof(lead));
	}
	if (!mine[0] && !lead[0])
	{
		return;
	}
	/* y 72: one line under the shared mode line (56), above the stock
	 * centre-print area; the round banner (120+) stays free. */
	CG_VG_Mode_Center(va("%s%s%s", mine, (mine[0] && lead[0]) ? "     " : "", lead), 72, .2f, white);
}

const char *CG_VG_Gungame_WinnerName(const vg_mode_cs_t *st)
{
	if (Q_stricmp(st->name, VG_GG_MODE_NAME) || st->mvp < 0 || st->mvp >= MAX_CLIENTS || !cgs.clientinfo[st->mvp].infoValid)
	{
		return NULL;
	}
	return cgs.clientinfo[st->mvp].name;
}
