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
 * cg_vg_tjhud.c - three helpers for trickjumpers, each with a switch:
 *
 *   cg_vgTjKeys    the keys being pressed (1 Trickjump, 2 every mode, there
 *                  only one's own), cg_vgTjKeysX / Y move them
 *   cg_vgTjStrafe  the strafe bar: where to turn to for the most speed
 *   cg_vgTjJumps   the speed at each of the last jumps
 *
 * All of it also works for the player one follows: his keys come in
 * stats[STAT_PS_FLAGS] (bg_pmove.c, vg_pm_trickjump_step).
 *
 * Trickjump mods have such displays; what they show was taken from public
 * feature lists, the code and the calculation (cg_vg_tjstrafe.c) are ours.
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "cg_vg_tjhud.h"
#include "cg_vg_tjstrafe.h"
#include "../game/bg_vg_trickjump.h"

extern pmove_t cg_pmove;   /* cg_predict.c: the fixed step, if any */

#define TJH_JUMPS 8

static struct
{
	int client;              /* whose list this is                      */
	int runId;
	int teleport;            /* his EF_TELEPORT_BIT                     */
	qboolean onGround;
	int speed[TJH_JUMPS];    /* newest last                             */
	int num;                 /* in the list                             */
	int total;               /* since the list started                  */
	int max;
} s_tjh = { -1, 0, 0, qtrue, { 0 }, 0, 0, 0 };

static vec4_t s_dim   = { 0.f, 0.f, 0.f, .45f };
static vec4_t s_on    = { 1.f, .8f, .2f, .9f };
static vec4_t s_white = { 1.f, 1.f, 1.f, .9f };
static vec4_t s_black = { 0.f, 0.f, 0.f, 1.f };

/** The keys of the running user command as STAT_VG_KEY_* bits. */
static int CG_TJH_OwnKeys(usercmd_t *cmd)
{
	int k = 0;

	trap_GetUserCmd(trap_GetCurrentCmdNumber(), cmd);
	k |= cmd->forwardmove > 0 ? STAT_VG_KEY_FORWARD : 0;
	k |= cmd->forwardmove < 0 ? STAT_VG_KEY_BACK : 0;
	k |= cmd->rightmove < 0 ? STAT_VG_KEY_LEFT : 0;
	k |= cmd->rightmove > 0 ? STAT_VG_KEY_RIGHT : 0;
	k |= cmd->upmove > 0 ? STAT_VG_KEY_JUMP : 0;
	k |= cmd->upmove < 0 ? STAT_VG_KEY_CROUCH : 0;
	k |= (cmd->buttons & BUTTON_SPRINT) ? STAT_VG_KEY_SPRINT : 0;
	return k;
}

static void CG_TJH_Key(float x, float y, float w, const char *text, qboolean down)
{
	const float h = 16.f;

	CG_FillRect(x, y, w, h, down ? s_on : s_dim);
	CG_Text_Paint_Centred_Ext(x + w * .5f, y + h - 4.5f, .17f, .17f, down ? s_black : s_white, text, 0, 0, 0, &cgs.media.limboFont1);
}

/** W over A S D, jump and crouch beside W, sprint below. */
static void CG_TJH_Keys(int k)
{
	float x = Ccg_WideX(SCREEN_WIDTH) * .5f + cg_vgTjKeysX.value;
	float y = cg_vgTjKeysY.value;

	CG_TJH_Key(x, y, 28.f, __("JUMP"), (k & STAT_VG_KEY_JUMP) ? qtrue : qfalse);
	CG_TJH_Key(x + 30.f, y, 28.f, "W", (k & STAT_VG_KEY_FORWARD) ? qtrue : qfalse);
	CG_TJH_Key(x + 60.f, y, 28.f, __("DUCK"), (k & STAT_VG_KEY_CROUCH) ? qtrue : qfalse);
	CG_TJH_Key(x, y + 18.f, 28.f, "A", (k & STAT_VG_KEY_LEFT) ? qtrue : qfalse);
	CG_TJH_Key(x + 30.f, y + 18.f, 28.f, "S", (k & STAT_VG_KEY_BACK) ? qtrue : qfalse);
	CG_TJH_Key(x + 60.f, y + 18.f, 28.f, "D", (k & STAT_VG_KEY_RIGHT) ? qtrue : qfalse);
	CG_TJH_Key(x, y + 36.f, 88.f, __("SPRINT"), (k & STAT_VG_KEY_SPRINT) ? qtrue : qfalse);
}

void CG_VgTjHud_KeysEverywhere(void)
{
	usercmd_t cmd;

	if (cg_vgTjKeys.integer < 2 || !cg.snap || cg.demoPlayback || (cg.snap->ps.pm_flags & PMF_FOLLOW)
	    || cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR)
	{
		return;
	}
	CG_TJH_Keys(CG_TJH_OwnKeys(&cmd));
}

/** The bar: grey = speed grows, gold = grows most; the mark is the view. */
static void CG_TJH_Strafe(const playerState_t *ps, qboolean own, int k)
{
	static vec4_t gain = { .3f, .9f, .4f, .55f };
	vg_tjs_in_t   in;
	vg_tjs_out_t  out;
	float         mid = Ccg_WideX(SCREEN_WIDTH) * .5f, y = 268.f, h = 5.f;
	float         a, b, c, l;
	qboolean      sprint = (k & STAT_VG_KEY_SPRINT) ? qtrue : qfalse;

	/* Strafing is about the air; on the ground friction decides. */
	if (ps->groundEntityNum != ENTITYNUM_NONE || ps->pm_type != PM_NORMAL)
	{
		return;
	}
	in.vx    = ps->velocity[0];
	in.vy    = ps->velocity[1];
	in.yaw   = ps->viewangles[YAW];
	in.fwd   = (k & STAT_VG_KEY_FORWARD) ? 127 : ((k & STAT_VG_KEY_BACK) ? -127 : 0);
	in.right = (k & STAT_VG_KEY_RIGHT) ? 127 : ((k & STAT_VG_KEY_LEFT) ? -127 : 0);
	in.up    = (k & STAT_VG_KEY_JUMP) ? 127 : ((k & STAT_VG_KEY_CROUCH) ? -127 : 0);
	/* The same choice as PM_CmdScale. */
	if (sprint && ps->stats[STAT_SPRINTTIME] > 50)
	{
		in.speed = ps->speed * ps->sprintSpeedScale;
	}
	else
	{
		in.speed = ps->speed * ps->runSpeedScale;
	}
	/* One movement step: the fixed one, or the length of our frame. For
	 * somebody we follow it is unknown; 125 fps is the usual choice. */
	in.dt = cg_pmove.pmove_fixed ? cg_pmove.pmove_msec * .001f : (own ? cg.frametime * .001f : .008f);
	in.dt = in.dt < .003f ? .003f : (in.dt > .033f ? .033f : in.dt);

	if (!vg_TJS_Angles(&in, &out))
	{
		return;
	}
	a = vg_TJS_ScreenX(out.edge, cg.refdef_current->fov_x) * mid + mid;
	b = vg_TJS_ScreenX(out.best, cg.refdef_current->fov_x) * mid + mid;
	c = vg_TJS_ScreenX(out.end, cg.refdef_current->fov_x) * mid + mid;
	l = MIN(a, c);
	CG_FillRect(l, y, MAX(a, c) - l, h, gain);
	CG_FillRect(b - 3.f, y - 1.f, 6.f, h + 2.f, s_on);
	CG_FillRect(mid - .5f, y - 3.f, 1.f, h + 6.f, s_white);
}

/** Notice every take-off of the shown player and list its speed. */
static void CG_TJH_Track(const playerState_t *ps, int runId)
{
	qboolean ground   = ps->groundEntityNum != ENTITYNUM_NONE ? qtrue : qfalse;
	int      teleport = ps->eFlags & EF_TELEPORT_BIT;
	int      speed    = (int)(sqrt(ps->velocity[0] * ps->velocity[0] + ps->velocity[1] * ps->velocity[1]) + .5);
	int      i;

	/* Another player, /load or /tjreset, a new run: from the beginning. */
	if (s_tjh.client != ps->clientNum || s_tjh.teleport != teleport || s_tjh.runId != runId)
	{
		s_tjh.client   = ps->clientNum;
		s_tjh.teleport = teleport;
		s_tjh.runId    = runId;
		s_tjh.num      = s_tjh.total = s_tjh.max = 0;
		s_tjh.onGround = ground;
	}
	s_tjh.max = MAX(s_tjh.max, speed);
	/* Going up: walking off an edge is no jump. */
	if (s_tjh.onGround && !ground && ps->velocity[2] > 50.f)
	{
		if (s_tjh.num == TJH_JUMPS)
		{
			for (i = 1; i < TJH_JUMPS; i++)
			{
				s_tjh.speed[i - 1] = s_tjh.speed[i];
			}
			s_tjh.num--;
		}
		s_tjh.speed[s_tjh.num++] = speed;
		s_tjh.total++;
	}
	s_tjh.onGround = ground;
}

static void CG_TJH_Jumps(void)
{
	static vec4_t faster = { .45f, 1.f, .45f, .95f }, slower = { 1.f, .45f, .4f, .95f };
	float         x = Ccg_WideX(SCREEN_WIDTH) * .5f - 150.f, y = 296.f;
	int           i;

	for (i = 0; i < s_tjh.num; i++)
	{
		vec_t *col = s_white;

		if (i)
		{
			col = s_tjh.speed[i] > s_tjh.speed[i - 1] ? faster : (s_tjh.speed[i] < s_tjh.speed[i - 1] ? slower : s_white);
		}
		CG_Text_Paint_Ext(x, y + i * 11.f, .19f, .19f, col, va("%d.  %d", s_tjh.total - s_tjh.num + i + 1, s_tjh.speed[i]), 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1);
	}
}

int CG_VgTjHud_MaxSpeed(void)
{
	return s_tjh.max;
}

void CG_VgTjHud_Draw(const playerState_t *ps, qboolean own, int runId)
{
	usercmd_t cmd;
	int       k = (own && !cg.demoPlayback) ? CG_TJH_OwnKeys(&cmd) : ps->stats[STAT_PS_FLAGS];

	CG_TJH_Track(ps, runId);
	if (cg_vgTjStrafe.integer && !cg.renderingThirdPerson)
	{
		CG_TJH_Strafe(ps, own, k);
	}
	if (cg_vgTjJumps.integer)
	{
		CG_TJH_Jumps();
	}
	/* 2 is drawn by CG_VgTjHud_KeysEverywhere, but only for oneself. */
	if (cg_vgTjKeys.integer == 1 || (cg_vgTjKeys.integer > 1 && (!own || cg.demoPlayback)))
	{
		CG_TJH_Keys(k);
	}
}

qboolean CG_VgTjHud_HidePlayer(const centity_t *cent)
{
	vec3_t d;

	if (cent->currentState.number == cg.snap->ps.clientNum || cent->currentState.eType != ET_PLAYER
	    || (cent->currentState.eFlags & EF_DEAD)
	    || !vg_TJ_PmGhost(Info_ValueForKey(CG_ConfigString(CS_VG_FUN), VG_TJ_CS_KEY)))
	{
		return qfalse;
	}
	VectorSubtract(cent->lerpOrigin, cg.refdef_current->vieworg, d);
	return (d[0] * d[0] + d[1] * d[1] < 40.f * 40.f && fabs(d[2]) < 90.f) ? qtrue : qfalse;
}
