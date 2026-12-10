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
 * cg_vg_zombie.c — the client half of the game mode Zombie (vg_mode
 * zombie, infection; qagame side g_vg_mode_zombie.c):
 *
 *   - the HUD line under the framework's shared mode line (cg_vg_mode.c):
 *       Humans 5 : 3 Zombies     you are a ZOMBIE
 *     plus "LAST HUMAN: <name>" when one is left;
 *   - the round banner in zombie words ("THE ZOMBIES WIN THE ROUND",
 *     "THE HUMANS SURVIVE") instead of the shared team banner;
 *   - the intermission bar in zombie words;
 *   - the zombie tint: a second, multiplied pass of every zombie model
 *     part with a green colour (shader vanguard/zombietint in
 *     etmain/scripts/vanguard_zombie.shader, built from the renderer's
 *     own $whiteimage: no new texture, stock assets only).
 *
 * Everything comes from CS_VG_FUN: "vgm" (phase, round, round wins;
 * bg_vg_mode.c) and "vgz" (zombie team, counts, last human, tint;
 * bg_vg_zombie.c), so no server command is needed and a spectator sees
 * what the followed player sees. All texts through __() (de.po).
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "../game/bg_vg_mode.h"
#include "../game/bg_vg_zombie.h"

/* The tint colour: a pale green multiplied onto the lit model, so the
 * uniform still reads as Axis or Allies (team colours stay) but the
 * skin and cloth look sick. Not a cvar: the server's vg_mode_zombie_tint
 * switches it off, and a client-side colour would let a player make the
 * zombies stand out more than for everybody else. */
#define CG_VG_ZM_TINT_R 140
#define CG_VG_ZM_TINT_G 255
#define CG_VG_ZM_TINT_B 110

/* Per-frame cache of the decoded state: the tint is asked for every
 * model part of every player (body, head, accessories), the configstring
 * is decoded once per frame. */
static struct
{
	int          time;        /* cg.time the cache was filled, -1 = never */
	qboolean     ok;          /* a Zombie round state is present          */
	vg_mode_cs_t mode;
	vg_zm_cs_t   zm;
	qhandle_t    tintShader;
	qboolean     shaderTried;
} s_cg_zm = { -1, qfalse };

/** Fill the cache: qtrue when the selected mode is Zombie with a valid "vgz". */
static qboolean CG_VG_Zombie_State(void)
{
	const char *cs;

	if (s_cg_zm.time == cg.time)
	{
		return s_cg_zm.ok;
	}
	s_cg_zm.time = cg.time;
	s_cg_zm.ok   = qfalse;
	cs           = CG_ConfigString(CS_VG_FUN);
	if (!cs || !cs[0] || atoi(Info_ValueForKey(cs, "vg_fun")) == 0)
	{
		return qfalse;
	}
	if (!vg_Mode_UnpackCS(Info_ValueForKey(cs, VG_MODE_CS_KEY), &s_cg_zm.mode)
	    || Q_stricmp(s_cg_zm.mode.name, VG_ZM_MODE_NAME)
	    || !vg_ZM_UnpackCS(Info_ValueForKey(cs, VG_ZM_CS_KEY), &s_cg_zm.zm))
	{
		return qfalse;
	}
	s_cg_zm.ok = qtrue;
	return qtrue;
}

/** team_t of the zombie team in the cached state. */
static team_t CG_VG_Zombie_TeamT(void)
{
	return s_cg_zm.zm.team == VG_ZM_TEAM_ALLIES ? TEAM_ALLIES : TEAM_AXIS;
}

/** Do zombies exist right now (a round runs or its banner shows)? */
static qboolean CG_VG_Zombie_RolesLive(void)
{
	return s_cg_zm.mode.phase == VG_MODE_PH_PLAY || s_cg_zm.mode.phase == VG_MODE_PH_END;
}

void CG_VG_Zombie_Draw2D(const vg_mode_cs_t *st)
{
	static vec4_t white = { 1.f, 1.f, 1.f, 1.f };
	char          line[200];
	int           me;
	team_t        myTeam;

	if (Q_stricmp(st->name, VG_ZM_MODE_NAME) || !CG_VG_Zombie_State() || !cg.snap)
	{
		return;
	}
	if (st->phase == VG_MODE_PH_PREP)
	{
		/* y 72: one line under the shared mode line (56), like Gun Game. */
		CG_VG_Mode_Center(__("Everybody is human: spread out before patient zero is picked!"), 72, .2f, white);
		return;
	}
	if (st->phase != VG_MODE_PH_PLAY)
	{
		return;
	}
	/* The shown player: yourself, or whom you follow as a spectator. */
	me     = cg.snap->ps.clientNum;
	myTeam = (me >= 0 && me < MAX_CLIENTS && cgs.clientinfo[me].infoValid) ? cgs.clientinfo[me].team : TEAM_SPECTATOR;

	Com_sprintf(line, sizeof(line), "^2%s^7 : ^1%s^7", va(__("Humans %d"), s_cg_zm.zm.humans), va(__("%d Zombies"), s_cg_zm.zm.zombies));
	if (myTeam == CG_VG_Zombie_TeamT())
	{
		Q_strcat(line, sizeof(line), va("     %s", __("you are a ^1ZOMBIE^7: infect them!")));
	}
	else if (myTeam == TEAM_AXIS || myTeam == TEAM_ALLIES)
	{
		Q_strcat(line, sizeof(line), va("     %s", __("you are ^2HUMAN^7: survive!")));
	}
	CG_VG_Mode_Center(line, 72, .2f, white);

	if (s_cg_zm.zm.last >= 0 && s_cg_zm.zm.last < MAX_CLIENTS && cgs.clientinfo[s_cg_zm.zm.last].infoValid)
	{
		static vec4_t red = { 1.f, .3f, .25f, 1.f };

		CG_VG_Mode_Center(va(__("LAST HUMAN: %s"), cgs.clientinfo[s_cg_zm.zm.last].name), 88, .2f, red);
	}
}

qboolean CG_VG_Zombie_DrawBanner(const vg_mode_cs_t *st, int left, qboolean last)
{
	static vec4_t red   = { 1.f, .3f, .25f, 1.f };
	static vec4_t green = { .45f, 1.f, .45f, 1.f };
	team_t        winTeam;
	int           zw, hw;

	if (Q_stricmp(st->name, VG_ZM_MODE_NAME) || !CG_VG_Zombie_State())
	{
		return qfalse;
	}
	if (st->winner != VG_MODE_WIN_AXIS && st->winner != VG_MODE_WIN_ALLIES)
	{
		return qfalse;   /* a cancelled round: the shared "ROUND CANCELLED" */
	}
	winTeam = st->winner == VG_MODE_WIN_AXIS ? TEAM_AXIS : TEAM_ALLIES;
	zw      = s_cg_zm.zm.team == VG_ZM_TEAM_AXIS ? st->axisWins : st->alliesWins;
	hw      = s_cg_zm.zm.team == VG_ZM_TEAM_AXIS ? st->alliesWins : st->axisWins;
	if (winTeam == CG_VG_Zombie_TeamT())
	{
		CG_VG_Mode_DrawBannerEx(__("THE ZOMBIES WIN THE ROUND"), .45f, red, va(__("round wins zombies %d : %d humans"), zw, hw), left, last);
	}
	else
	{
		CG_VG_Mode_DrawBannerEx(__("THE HUMANS SURVIVE"), .45f, green,
		                        va("%s   %s", va(__("%d of %d survived"), s_cg_zm.zm.humans, s_cg_zm.zm.total),
		                           va(__("round wins zombies %d : %d humans"), zw, hw)), left, last);
	}
	return qtrue;
}

const char *CG_VG_Zombie_MapLine(const vg_mode_cs_t *st, float *bg)
{
	int zw, hw;

	if (Q_stricmp(st->name, VG_ZM_MODE_NAME) || !CG_VG_Zombie_State())
	{
		return NULL;
	}
	zw = s_cg_zm.zm.team == VG_ZM_TEAM_AXIS ? st->axisWins : st->alliesWins;
	hw = s_cg_zm.zm.team == VG_ZM_TEAM_AXIS ? st->alliesWins : st->axisWins;
	if (zw > hw)
	{
		bg[0] = .25f;
		return va("^3%s:^7 %s  ^1%d^7 : ^2%d", __("Zombie"), __("the zombies win the map"), zw, hw);
	}
	if (hw > zw)
	{
		bg[1] = .2f;
		return va("^3%s:^7 %s  ^1%d^7 : ^2%d", __("Zombie"), __("the humans win the map"), zw, hw);
	}
	bg[0] = .15f;
	bg[1] = .13f;
	return va("^3%s:^7 %s  ^1%d^7 : ^2%d", __("Zombie"), __("round wins tied"), zw, hw);
}

void CG_VG_Zombie_Tint(refEntity_t *ent, int team, const entityState_t *es)
{
	refEntity_t tint;

	/* Only living players' models (body, head, accessories); corpses and
	 * other entities go through the same function with other types. */
	if (!es || es->eType != ET_PLAYER || es->number < 0 || es->number >= MAX_CLIENTS)
	{
		return;
	}
	if (!CG_VG_Zombie_State() || !s_cg_zm.zm.tint || !CG_VG_Zombie_RolesLive() || team != (int)CG_VG_Zombie_TeamT())
	{
		return;
	}
	if (!s_cg_zm.shaderTried)
	{
		/* Registered on first use: a server without Zombie never loads it. */
		s_cg_zm.shaderTried = qtrue;
		s_cg_zm.tintShader  = trap_R_RegisterShader("vanguard/zombietint");
	}
	if (!s_cg_zm.tintShader)
	{
		return;
	}
	/* A copy: the caller's refEntity goes on to its own effect passes. */
	tint               = *ent;
	tint.customShader  = s_cg_zm.tintShader;
	tint.shaderRGBA[0] = CG_VG_ZM_TINT_R;
	tint.shaderRGBA[1] = CG_VG_ZM_TINT_G;
	tint.shaderRGBA[2] = CG_VG_ZM_TINT_B;
	tint.shaderRGBA[3] = 255;
	trap_R_AddRefEntityToScene(&tint);
}
