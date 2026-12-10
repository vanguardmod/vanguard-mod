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
 * cg_vg_lms.c — the client half of the game mode Last Man Standing
 * (vg_mode lms; qagame side g_vg_mode_lms.c):
 *
 *   - the round HUD instead of the framework's shared line, because the
 *     interesting number is "who is still standing", not a team score:
 *       LAST MAN STANDING  round 2 of 5  5 of 8 left  1:23
 *       HURRY UP: -2 health every 1 s
 *   - the round banner ("<name> IS THE LAST MAN STANDING", the team
 *     banner in the team variant, DRAW when nobody is left);
 *   - the intermission bar in free-for-all (the map leader).
 *
 * Everything comes from CS_VG_FUN: "vgm" (phase, round, clock, round
 * wins; bg_vg_mode.c) and "vgl" (counts, hurry-up, lives, winner;
 * bg_vg_lms.c). No server command is needed and a spectator sees what
 * everybody sees. All texts through __() (assets/locale/de.po).
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "../game/bg_vg_mode.h"
#include "../game/bg_vg_lms.h"

/** The "vgl" state when the shown mode is LMS, qfalse otherwise. */
static qboolean CG_VG_Lms_State(const vg_mode_cs_t *st, vg_lms_cs_t *out)
{
	const char *cs;

	if (!st || Q_stricmp(st->name, VG_LMS_MODE_NAME))
	{
		return qfalse;
	}
	cs = CG_ConfigString(CS_VG_FUN);
	return (cs && cs[0] && vg_LMS_UnpackCS(Info_ValueForKey(cs, VG_LMS_CS_KEY), out)) ? qtrue : qfalse;
}

/** A player's name from the client info, NULL for an unknown slot. */
static const char *CG_VG_Lms_Name(int slot)
{
	return (slot >= 0 && slot < MAX_CLIENTS && cgs.clientinfo[slot].infoValid) ? cgs.clientinfo[slot].name : NULL;
}

qboolean CG_VG_Lms_Draw2D(const vg_mode_cs_t *st, int left, qboolean last)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t red    = { 1.f, .3f, .25f, 1.f };
	static vec4_t blue   = { .45f, .65f, 1.f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	vg_lms_cs_t   l;
	const char    *name, *round, *who;

	if (!CG_VG_Lms_State(st, &l))
	{
		return qfalse;
	}
	name  = __("Last Man Standing");
	round = st->maxRounds > 0 ? va(__("round %d of %d"), st->round, st->maxRounds) : va(__("round %d"), st->round);

	switch (st->phase)
	{
	case VG_MODE_PH_WAIT:
		CG_VG_Mode_Center(va("^3%s^7  %s", name, __("waiting for players")), 56, .2f, white);
		break;
	case VG_MODE_PH_PREP:
		/* y 56 is the shared mode line, 72 the mode's own line below it
		 * (the layout every mode uses). */
		CG_VG_Mode_Center(va("^3%s^7  %s", name, va(__("round %d starts in %d"), st->round + 1, left)), 56, .2f, white);
		CG_VG_Mode_Center(l.teams ? __("The last team with a player standing wins the round")
		                  : __("Every man for himself: be the last one standing"), 72, .2f, white);
		break;
	case VG_MODE_PH_PLAY:
		if (l.teams)
		{
			/* "LAST MAN STANDING  round 2 of 5  left: Axis 3 : 2 Allies  1:23" */
			CG_VG_Mode_Center(va("^3%s^7  %s  %s%s", name, round, va(__("left: Axis %d : %d Allies"), l.axis, l.allies),
			                     left ? va("  %d:%02d", left / 60, left % 60) : ""), 56, .2f, white);
		}
		else
		{
			CG_VG_Mode_Center(va("^3%s^7  %s  ^2%s^7%s", name, round, va(__("%d of %d left"), l.left, l.total),
			                     left ? va("  %d:%02d", left / 60, left % 60) : ""), 56, .2f, white);
		}
		if (l.hurry)
		{
			CG_VG_Mode_Center(va(__("HURRY UP: -%d health every %d s"), l.dmg, l.tick), 72, .2f, red);
		}
		else if (l.lives > 1)
		{
			CG_VG_Mode_Center(va(__("%d lives per round"), l.lives), 72, .2f, white);
		}
		/* A player who lost his last life watches from limbo (the stock
		 * limbo camera): tell him why he does not respawn. */
		if (cg.snap && (cg.snap->ps.pm_flags & PMF_LIMBO) && l.lives <= 1
		    && (cgs.clientinfo[cg.clientNum].team == TEAM_AXIS || cgs.clientinfo[cg.clientNum].team == TEAM_ALLIES))
		{
			CG_VG_Mode_Center(__("You are out: you spectate until the round ends"), 88, .2f, yellow);
		}
		break;
	case VG_MODE_PH_END:
		who = CG_VG_Lms_Name(l.winner);
		if (st->winner == VG_MODE_WIN_PLAYER && who)
		{
			CG_VG_Mode_DrawBannerEx(va(__("%s^7 IS THE LAST MAN STANDING"), who), .4f, yellow, NULL, left, last);
		}
		else if (st->winner == VG_MODE_WIN_AXIS)
		{
			CG_VG_Mode_DrawBannerEx(__("THE AXIS WIN THE ROUND"), .45f, red, va(__("round wins Axis %d : %d Allies"), st->axisWins, st->alliesWins), left, last);
		}
		else if (st->winner == VG_MODE_WIN_ALLIES)
		{
			CG_VG_Mode_DrawBannerEx(__("THE ALLIES WIN THE ROUND"), .45f, blue, va(__("round wins Axis %d : %d Allies"), st->axisWins, st->alliesWins), left, last);
		}
		else if (st->winner == VG_MODE_WIN_DRAW)
		{
			CG_VG_Mode_DrawBannerEx(__("DRAW"), .45f, yellow, __("nobody was the last one standing"), left, last);
		}
		else
		{
			CG_VG_Mode_DrawBannerEx(__("ROUND CANCELLED"), .4f, yellow, NULL, left, last);
		}
		break;
	default:
		break;
	}
	return qtrue;
}

const char *CG_VG_Lms_MapLine(const vg_mode_cs_t *st, float *bg)
{
	vg_lms_cs_t l;
	const char  *who;

	/* The team variant has round wins per team: the shared team line
	 * says it best (NULL = fall through to it). */
	if (!CG_VG_Lms_State(st, &l) || l.teams)
	{
		return NULL;
	}
	bg[0] = .15f;
	bg[1] = .13f;
	who   = CG_VG_Lms_Name(l.winner);
	if (who)
	{
		return va("^3%s:^7 %s", __("Last Man Standing"), va(__("%s^7 wins the map"), who));
	}
	return va("^3%s:^7 %s", __("Last Man Standing"), __("no single winner on this map"));
}
