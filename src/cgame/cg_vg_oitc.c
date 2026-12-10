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
 * cg_vg_oitc.c — the client half of the game mode One in the Chamber
 * (vg_mode oitc, v0.22.0; qagame side g_vg_mode_oitc.c):
 *
 *   - the round HUD instead of the framework's shared line:
 *       ONE IN THE CHAMBER  round 2 of 5  5 of 8 left  1:23
 *       Lives 2   Bullets 1   Kills 3
 *       HURRY UP: -3 health every 1 s
 *     The second line is the player's own (or, for a spectator, the
 *     followed player's) state: the number that matters in this mode,
 *     and the Lua example could only show it as a plain text line;
 *   - the round banner ("<name> WINS THE ROUND", DRAW, CANCELLED);
 *   - the intermission bar (the map leader).
 *
 * Everything comes from CS_VG_FUN: "vgm" (phase, round, clock; shared,
 * bg_vg_mode.c) and "vgo" (counts, hurry-up, rules, per-slot lives and
 * kills; bg_vg_oitc.c); the bullets from the snapshot's ammo. All texts
 * through __() (assets/locale/de.po). Texts shared with Last Man
 * Standing use its msgids, so they are translated once.
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "../game/bg_vg_mode.h"
#include "../game/bg_vg_oitc.h"

/** The "vgo" state when the shown mode is One in the Chamber, qfalse otherwise. */
static qboolean CG_VG_Oitc_State(const vg_mode_cs_t *st, vg_oitc_cs_t *out)
{
	const char *cs;

	if (!st || Q_stricmp(st->name, VG_OITC_MODE_NAME))
	{
		return qfalse;
	}
	cs = CG_ConfigString(CS_VG_FUN);
	return (cs && cs[0] && vg_OITC_UnpackCS(Info_ValueForKey(cs, VG_OITC_CS_KEY), out)) ? qtrue : qfalse;
}

/** A player's name from the client info, NULL for an unknown slot. */
static const char *CG_VG_Oitc_Name(int slot)
{
	return (slot >= 0 && slot < MAX_CLIENTS && cgs.clientinfo[slot].infoValid) ? cgs.clientinfo[slot].name : NULL;
}

/**
 * Bullets in the viewed player's pistol, -1 when he has none. The mode
 * hands out the Luger or the Colt (vg_mode_oitc_weapon); the silenced
 * twins share their clip, so the two clips are all there is to read.
 */
static int CG_VG_Oitc_Bullets(void)
{
	const playerState_t *ps = &cg.snap->ps;

	if (COM_BitCheck(ps->weapons, WP_LUGER) || COM_BitCheck(ps->weapons, WP_SILENCER))
	{
		return ps->ammoclip[GetWeaponTableData(WP_LUGER)->clipIndex];
	}
	if (COM_BitCheck(ps->weapons, WP_COLT) || COM_BitCheck(ps->weapons, WP_SILENCED_COLT))
	{
		return ps->ammoclip[GetWeaponTableData(WP_COLT)->clipIndex];
	}
	return -1;
}

/** The countdown's rule line, built from the server's rule bits. */
static const char *CG_VG_Oitc_RuleLine(int rules)
{
	const char *hit, *back;

	hit  = (rules & VG_OITC_CSF_HEADSHOT) ? __("One bullet: only a pistol head hit kills") : __("One bullet: a pistol hit kills");
	back = (rules & VG_OITC_CSF_NOREFUND) ? __("no bullet back for a kill") : __("a kill gives the bullet back");
	if (rules & VG_OITC_CSF_KNIFEKILLS)
	{
		return va("%s - %s - %s", hit, back, __("the knife kills with one hit too"));
	}
	if (rules & VG_OITC_CSF_NOKNIFE)
	{
		return va("%s - %s - %s", hit, back, __("no knife"));
	}
	return va("%s - %s", hit, back);
}

qboolean CG_VG_Oitc_Draw2D(const vg_mode_cs_t *st, int left, qboolean last)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t red    = { 1.f, .3f, .25f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	vg_oitc_cs_t  o;
	const char    *name, *round, *who;
	int           me, own, lives, kills, bullets;

	if (!CG_VG_Oitc_State(st, &o))
	{
		return qfalse;
	}
	name  = __("One in the Chamber");
	round = st->maxRounds > 0 ? va(__("round %d of %d"), st->round, st->maxRounds) : va(__("round %d"), st->round);
	me    = cg.snap ? cg.snap->ps.clientNum : -1;

	switch (st->phase)
	{
	case VG_MODE_PH_WAIT:
		CG_VG_Mode_Center(va("^3%s^7  %s", name, __("waiting for players")), 56, .2f, white);
		break;
	case VG_MODE_PH_PREP:
		/* y 56 is the shared mode line, 72 the mode's own line below it
		 * (the layout every mode uses). */
		CG_VG_Mode_Center(va("^3%s^7  %s", name, va(__("round %d starts in %d"), st->round + 1, left)), 56, .2f, white);
		CG_VG_Mode_Center(CG_VG_Oitc_RuleLine(o.rules), 72, .2f, white);
		break;
	case VG_MODE_PH_PLAY:
		CG_VG_Mode_Center(va("^3%s^7  %s  ^2%s^7%s", name, round, va(__("%d of %d left"), o.left, o.total),
		                     left ? va("  %d:%02d", left / 60, left % 60) : ""), 56, .2f, white);
		lives = vg_OITC_CSLives(&o, me);
		kills = vg_OITC_CSKills(&o, me);
		if (lives >= 0 && cg.snap)
		{
			/* The viewed player's own numbers (a spectator following
			 * somebody sees that player's). Bullets only while he holds a
			 * pistol: in limbo the snapshot has no loadout. */
			bullets = (cg.snap->ps.pm_flags & PMF_LIMBO) ? -1 : CG_VG_Oitc_Bullets();
			CG_VG_Mode_Center(bullets >= 0 ? va(__("Lives %d   Bullets %d   Kills %d"), lives, bullets, kills)
			                  : va(__("Lives %d   Kills %d"), lives, kills), 72, .2f, bullets == 0 ? yellow : white);
		}
		if (o.hurry)
		{
			/* The same msgid as Last Man Standing. */
			CG_VG_Mode_Center(va(__("HURRY UP: -%d health every %d s"), o.dmg, o.tick), 88, .2f, red);
		}
		/* In limbo the snapshot is the followed player's (the stock limbo
		 * camera follows a team mate), so these two lines look at the
		 * client's OWN slot, cg.clientNum, not at "me" (the rig showed
		 * neither line while following a bot):
		 *   0 lives: lost his last life, or was in the round and left
		 *            it (a team change counts as out) - spectates;
		 *   no entry ('-'): joined a team while the round runs - the
		 *            server keeps him in limbo until the next countdown,
		 *            and the stock "Deploying in N seconds" never comes
		 *            true. */
		own = vg_OITC_CSLives(&o, cg.clientNum);
		if (cg.snap && (cg.snap->ps.pm_flags & PMF_LIMBO)
		    && (cgs.clientinfo[cg.clientNum].team == TEAM_AXIS || cgs.clientinfo[cg.clientNum].team == TEAM_ALLIES))
		{
			if (own == 0)
			{
				CG_VG_Mode_Center(__("You are out: you spectate until the round ends"), o.hurry ? 104 : 88, .2f, yellow);
			}
			else if (own < 0)
			{
				CG_VG_Mode_Center(__("You join the next round"), o.hurry ? 104 : 88, .2f, yellow);
			}
		}
		break;
	case VG_MODE_PH_END:
		who = CG_VG_Oitc_Name(o.winner);
		if (st->winner == VG_MODE_WIN_PLAYER && who)
		{
			CG_VG_Mode_DrawBannerEx(va(__("%s^7 WINS THE ROUND"), who), .4f, yellow, NULL, left, last);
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

const char *CG_VG_Oitc_MapLine(const vg_mode_cs_t *st, float *bg)
{
	vg_oitc_cs_t o;
	const char   *who;

	if (!CG_VG_Oitc_State(st, &o))
	{
		return NULL;
	}
	bg[0] = .15f;
	bg[1] = .13f;
	who   = CG_VG_Oitc_Name(o.winner);
	if (who)
	{
		return va("^3%s:^7 %s", __("One in the Chamber"), va(__("%s^7 wins the map"), who));
	}
	return va("^3%s:^7 %s", __("One in the Chamber"), __("no single winner on this map"));
}
