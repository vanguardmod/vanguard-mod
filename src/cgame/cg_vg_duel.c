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
 * cg_vg_duel.c — the client half of the game mode 1v1 Duel (vg_mode
 * duel; qagame side g_vg_mode_duel.c):
 *
 *   - the HUD instead of the framework's shared line: the two names and
 *     the match score, "first to N", the round clock, and below it the
 *     own place: in the duel, number N in the queue, or how to join;
 *   - the countdown banner ("<a> vs <b>", "FIGHT in 3"), the round and
 *     the match banners;
 *   - the intermission bar (the player with the most duels won).
 *
 * Everything comes from CS_VG_FUN: "vgm" (phase, clock; bg_vg_mode.c)
 * and "vgd" (pair, score, queue; bg_vg_duel.c). The queue position is
 * computed here from the sent queue, so no per-player server command is
 * needed. All texts through __() (assets/locale/de.po).
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "../game/bg_vg_mode.h"
#include "../game/bg_vg_duel.h"

/** The "vgd" state when the shown mode is Duel, qfalse otherwise. */
static qboolean CG_VG_Duel_State(const vg_mode_cs_t *st, vg_du_cs_t *out)
{
	const char *cs;

	if (!st || Q_stricmp(st->name, VG_DU_MODE_NAME))
	{
		return qfalse;
	}
	cs = CG_ConfigString(CS_VG_FUN);
	return (cs && cs[0] && vg_DU_UnpackCS(Info_ValueForKey(cs, VG_DU_CS_KEY), out)) ? qtrue : qfalse;
}

static const char *CG_VG_Duel_Name(int slot)
{
	return (slot >= 0 && slot < MAX_CLIENTS && cgs.clientinfo[slot].infoValid) ? cgs.clientinfo[slot].name : "?";
}

/** The own line: in the duel, the queue place, or how to join. */
static void CG_VG_Duel_OwnLine(const vg_du_cs_t *d, float y)
{
	static vec4_t white = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t gold  = { 1.f, .85f, .2f, 1.f };
	int           me    = cg.clientNum, pos;
	char          line[256];

	if (me == d->a || me == d->b)
	{
		CG_VG_Mode_Center(__("you are in the duel"), y, .2f, gold);
		return;
	}
	pos = vg_DU_CSQueuePos(d, me);
	if (pos > 0)
	{
		Q_strncpyz(line, va(__("you are number %d in the queue"), pos), sizeof(line));
	}
	else if (pos < 0)
	{
		/* Behind the part of the queue the configstring carries (or not
		 * queued at all on a crowded server): /duel tells the exact place. */
		Q_strncpyz(line, va(__("%d waiting - /duel shows your place in the queue"), d->qlen), sizeof(line));
	}
	else
	{
		Q_strncpyz(line, __("/duel to join the queue"), sizeof(line));
	}
	if (d->qn > 0 && d->q[0] != me)
	{
		Q_strcat(line, sizeof(line), va("     %s", va(__("next: %s"), CG_VG_Duel_Name(d->q[0]))));
	}
	CG_VG_Mode_Center(line, y, .2f, white);
}

qboolean CG_VG_Duel_Draw2D(const vg_mode_cs_t *st, int left)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	vg_du_cs_t    d;
	const char    *name;
	int           winner;

	if (!CG_VG_Duel_State(st, &d))
	{
		return qfalse;
	}
	name = __("1v1 Duel");

	switch (st->phase)
	{
	case VG_MODE_PH_WAIT:
		CG_VG_Mode_Center(va("^3%s^7  %s", name, __("waiting for a second player")), 56, .2f, white);
		CG_VG_Duel_OwnLine(&d, 72);
		break;
	case VG_MODE_PH_PREP:
	case VG_MODE_PH_PLAY:
		/* "1V1 DUEL  Alice  2 : 1  Bob  first to 5  1:23" (names keep
		 * their own colours, ^7 resets after each). */
		CG_VG_Mode_Center(va("^3%s^7  %s^7  ^3%d : %d^7  %s^7  %s%s", name, CG_VG_Duel_Name(d.a), d.sa, d.sb,
		                     CG_VG_Duel_Name(d.b), va(__("first to %d"), d.wins),
		                     (st->phase == VG_MODE_PH_PLAY && left) ? va("  %d:%02d", left / 60, left % 60) : ""),
		                  56, .2f, white);
		CG_VG_Duel_OwnLine(&d, 72);
		if (st->phase == VG_MODE_PH_PREP)
		{
			/* The countdown in the banner area: who meets whom, and when. */
			CG_VG_Mode_Center(va("%s^7  vs  %s", CG_VG_Duel_Name(d.a), CG_VG_Duel_Name(d.b)), 120, .35f, white);
			if (left > 0)
			{
				CG_VG_Mode_Center(va(__("FIGHT in %d"), left), 156, .3f, yellow);
			}
		}
		break;
	case VG_MODE_PH_END:
		winner = st->mvp;
		if (d.over && winner >= 0)
		{
			CG_VG_Mode_DrawBanner(va(__("%s^7 WINS THE DUEL"), CG_VG_Duel_Name(winner)), .4f, yellow,
			                      va("%s^7  %d : %d  %s", CG_VG_Duel_Name(d.a), d.sa, d.sb, CG_VG_Duel_Name(d.b)), 0);
			if (left > 0)
			{
				CG_VG_Mode_Center(va(__("next duel in %d"), left), 176, .2f, white);
			}
		}
		else if (st->winner == VG_MODE_WIN_PLAYER && winner >= 0)
		{
			CG_VG_Mode_DrawBanner(va(__("%s^7 WINS THE ROUND"), CG_VG_Duel_Name(winner)), .4f, yellow,
			                      va("%s^7  %d : %d  %s", CG_VG_Duel_Name(d.a), d.sa, d.sb, CG_VG_Duel_Name(d.b)), left);
		}
		else if (st->winner == VG_MODE_WIN_DRAW)
		{
			CG_VG_Mode_DrawBanner(__("DRAW"), .45f, yellow, NULL, left);
		}
		else
		{
			CG_VG_Mode_DrawBanner(__("ROUND CANCELLED"), .4f, yellow, NULL, left);
		}
		break;
	default:
		break;
	}
	return qtrue;
}

const char *CG_VG_Duel_MapLine(const vg_mode_cs_t *st, float *bg)
{
	vg_du_cs_t d;

	if (!CG_VG_Duel_State(st, &d))
	{
		return NULL;
	}
	bg[0] = .15f;
	bg[1] = .13f;
	/* At the intermission "a" carries the player with the most duels
	 * won (g_vg_mode_duel.c vg_DU_BuildCS), -1 = none finished. */
	if (d.a >= 0 && d.a < MAX_CLIENTS && cgs.clientinfo[d.a].infoValid)
	{
		return va("^3%s:^7 %s", __("1v1 Duel"), va(__("%s^7 wins the map"), CG_VG_Duel_Name(d.a)));
	}
	return va("^3%s:^7 %s", __("1v1 Duel"), __("no duel was finished on this map"));
}
