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
 * cg_vg_juggernaut.c — the client half of the game mode Juggernaut
 * (vg_mode juggernaut; qagame side g_vg_mode_juggernaut.c). A small,
 * functional banner instead of the framework's shared round line (the
 * mode has no rounds and no team score, so "round 2 of 5  Axis 1 : 0
 * Allies" would say nothing):
 *
 *   JUGGERNAUT  >> <name> <<  flamethrower  42 / 100
 *   leader <name> 55
 *
 * Everything comes from CS_VG_FUN: "vgm" (phase, clock; shared,
 * bg_vg_mode.c) and "vgj" (the current Juggernaut, his score, the win
 * score, the heavy weapon and the leader; bg_vg_juggernaut.c). All texts
 * through __() (assets/locale/de.po).
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "../game/bg_vg_mode.h"
#include "../game/bg_vg_juggernaut.h"

/** The "vgj" state when the shown mode is Juggernaut, qfalse otherwise. */
static qboolean CG_VG_Jug_State(const vg_mode_cs_t *st, vg_jug_cs_t *out)
{
	const char *cs;

	if (!st || Q_stricmp(st->name, VG_JUG_MODE_NAME))
	{
		return qfalse;
	}
	cs = CG_ConfigString(CS_VG_FUN);
	return (cs && cs[0] && vg_Jug_UnpackCS(Info_ValueForKey(cs, VG_JUG_CS_KEY), out)) ? qtrue : qfalse;
}

/** A player's name from the client info, NULL for an unknown slot. */
static const char *CG_VG_Jug_Name(int slot)
{
	return (slot >= 0 && slot < MAX_CLIENTS && cgs.clientinfo[slot].infoValid) ? cgs.clientinfo[slot].name : NULL;
}

/** The player-visible, translatable name of the Juggernaut's heavy weapon. */
static const char *CG_VG_Jug_Weapon(int w)
{
	switch (w)
	{
	case VG_JUG_W_STOCK:  return __("standard loadout");
	case VG_JUG_W_MG:     return __("machine gun");
	case VG_JUG_W_PANZER: return __("panzer");
	case VG_JUG_W_VENOM:  return __("Venom gun");
	default:              return __("flamethrower");
	}
}

/** The score part: "42 / 100" with a cap, or just "42" without one (0). */
static const char *CG_VG_Jug_Score(const vg_jug_cs_t *o)
{
	return o->winScore > 0 ? va("%d / %d", o->jugScore, o->winScore) : va("%d", o->jugScore);
}

qboolean CG_VG_Jug_Draw2D(const vg_mode_cs_t *st, int left)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	vg_jug_cs_t   o;
	const char    *name, *lead;

	if (!CG_VG_Jug_State(st, &o))
	{
		return qfalse;
	}

	if (st->phase == VG_MODE_PH_WAIT || o.jug < 0)
	{
		CG_VG_Mode_Center(va("^3%s^7  %s", __("JUGGERNAUT"), __("waiting for players")), 56, .2f, white);
		return qtrue;
	}

	/* y 56 is the shared mode line, 72 the mode's own line below it (the
	 * layout every mode uses). The Juggernaut's name is flanked so the
	 * crown reads at a glance; the clock (when the map has one) trails. */
	name = CG_VG_Jug_Name(o.jug);
	CG_VG_Mode_Center(va("^3%s^7  ^1>>^7 %s^7 ^1<<^7  %s  ^3%s^7%s", __("JUGGERNAUT"), name ? name : "?",
	                     CG_VG_Jug_Weapon(o.weapon), CG_VG_Jug_Score(&o),
	                     left ? va("  %d:%02d", left / 60, left % 60) : ""), 56, .2f, yellow);

	/* The leader line, only when someone other than the Juggernaut is
	 * ahead (otherwise the top line already shows the leading score). */
	if (o.leader >= 0 && o.leader != o.jug && (lead = CG_VG_Jug_Name(o.leader)) != NULL)
	{
		CG_VG_Mode_Center(va(__("leader %s^7 %d"), lead, o.leaderScore), 72, .2f, white);
	}
	return qtrue;
}

const char *CG_VG_Jug_MapLine(const vg_mode_cs_t *st, float *bg)
{
	vg_jug_cs_t o;
	const char  *who;

	if (!CG_VG_Jug_State(st, &o))
	{
		return NULL;
	}
	bg[0] = .18f;
	bg[1] = .14f;
	/* The map leader (the highest score) is the winner; a tie / nobody
	 * crowned is "no single winner". */
	who = CG_VG_Jug_Name(o.leader);
	if (who)
	{
		return va("^3%s:^7 %s", __("Juggernaut"), va(__("%s^7 wins the map with %d"), who, o.leaderScore));
	}
	return va("^3%s:^7 %s", __("Juggernaut"), __("no single winner on this map"));
}
