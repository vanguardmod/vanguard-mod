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
 * cg_vg_extras.c - see cg_vg_extras.h.
 *
 * Dynamite timer (vg_fun_dynamite_timer): the server sends the list of
 * dynamites on objectives as one command, "vgdyn", whenever it changes.
 * It carries end times, not seconds, so the clock runs here and one
 * message lasts for the whole fuse.
 *
 * The server's own menu (/servermenu, vg_servermenu.cfg over there): up to
 * nine lines, number keys. The chosen command is only ever sent to the
 * server, like something the player typed, and never run on this machine.
 *
 * Grenade warning, names over the wounded, ammo of a team mate
 * (vg_fun_grenade_warn, _wounded_names, _ammo_view): the server allows the
 * first two and sends the third ("vgam"), the player can switch them off.
 *
 * Watermark (vg_watermark over there): a picture from a pk3 of the server;
 * cg_vgWatermark 0..1 is the player's own say in it.
 */

#include "cg_local.h"
#include "cg_vg_extras.h"
#include "cg_vg_look.h"
#include "cg_vg_arsenal.h"   /* vg_CG_RulesPm */

#define VG_DYN_MAX  6
#define VG_MENU_MAX 9

static struct
{
	int num;
	struct
	{
		int end;           /* server time of the blast, 0 = not told */
		int own;
		char place[40];
	} dyn[VG_DYN_MAX];

	/* the server's own menu */
	int menuNum;
	qboolean menuOpen;
	struct
	{
		char label[48];
		char cmd[96];
	} menu[VG_MENU_MAX];

	/* watermark */
	qhandle_t mark;
	int markAfter, markFade;   /* seconds, 0 = stays */
	int markTime;              /* cg.time it was announced */

	int followSent;            /* cg_vgFollowFireteam the server knows, + 1 */

	int rateOn, rateGood, rateBad, rateOwn;   /* vgrate: the rating of this map */

	int ammoFor, ammoClip, ammoReserve;   /* vgam: slot + 1, 0 = nobody */
} s_ex;

void CG_VG_Extras_Clear(void)
{
	Com_Memset(&s_ex, 0, sizeof(s_ex));
}

void CG_VG_Extras_Init(void)
{
	CG_VG_Extras_Clear();
	/* After a vid_restart the server thinks we still know the watermark. */
	trap_SendClientCommand("vgwm_sync");
}

static void CG_VG_Extras_Dynamite(const char *text)
{
	s_ex.num = 0;
	while (text && text[0] && s_ex.num < VG_DYN_MAX)
	{
		const char *next = strchr(text, '|');
		int        n     = 0, len;

		if (sscanf(text, "%d %d %n", &s_ex.dyn[s_ex.num].end, &s_ex.dyn[s_ex.num].own, &n) != 2 || !n)
		{
			return;
		}
		text += n;
		len   = next ? (int)(next - text) : (int)strlen(text);
		if (len < 0)
		{
			len = 0;
		}
		Q_strncpyz(s_ex.dyn[s_ex.num].place, text, MIN(len + 1, (int)sizeof(s_ex.dyn[0].place)));
		s_ex.num++;
		text = next ? next + 1 : NULL;
	}
}

static void CG_VG_Extras_Menu(void)
{
	int i, n = (trap_Argc() - 1) / 2;

	s_ex.menuNum = MIN(n, VG_MENU_MAX);
	for (i = 0; i < s_ex.menuNum; i++)
	{
		Q_strncpyz(s_ex.menu[i].label, CG_Argv(1 + 2 * i), sizeof(s_ex.menu[i].label));
		Q_strncpyz(s_ex.menu[i].cmd, CG_Argv(2 + 2 * i), sizeof(s_ex.menu[i].cmd));
	}
	if (s_ex.menuNum > 0 && !cg.demoPlayback)
	{
		CG_EventHandling(CGAME_EVENT_VG_SERVERMENU, qfalse);
	}
}

static void CG_VG_Extras_Watermark(void)
{
	const char *path = CG_Argv(1);

	/* Asked for once: a missing file leaves one line in the console, not
	 * one every frame. */
	s_ex.mark      = path[0] ? trap_R_RegisterShaderNoMip(path) : 0;
	s_ex.markAfter = Q_atoi(CG_Argv(2));
	s_ex.markFade  = Q_atoi(CG_Argv(3));
	s_ex.markTime  = cg.time;
}

qboolean CG_VG_Extras_ServerCommand(const char *cmd)
{
	if (!Q_stricmp(cmd, "vgam"))
	{
		s_ex.ammoFor     = Q_atoi(CG_Argv(1)) + 1;
		s_ex.ammoClip    = Q_atoi(CG_Argv(2));
		s_ex.ammoReserve = Q_atoi(CG_Argv(3));
		return qtrue;
	}
	if (!Q_stricmp(cmd, "vgdyn"))
	{
		CG_VG_Extras_Dynamite(CG_Argv(1));
		return qtrue;
	}
	if (!Q_stricmp(cmd, "vgsm"))
	{
		CG_VG_Extras_Menu();
		return qtrue;
	}
	if (!Q_stricmp(cmd, "vgrate"))
	{
		s_ex.rateOn   = 1;
		s_ex.rateGood = Q_atoi(CG_Argv(1));
		s_ex.rateBad  = Q_atoi(CG_Argv(2));
		s_ex.rateOwn  = Q_atoi(CG_Argv(3));
		return qtrue;
	}
	if (!Q_stricmp(cmd, "vgwm"))
	{
		CG_VG_Extras_Watermark();
		return qtrue;
	}
	return qfalse;
}

/* The question of vg_maps_rate, at the place of the votes and with their
 * keys (CG_DrawVote). Only in warmup, NULL = nothing to ask. */
const char *CG_VG_Extras_RateText(const char *yes, const char *no)
{
	const char *own;

	if (!s_ex.rateOn || cg.demoPlayback || (cgs.gamestate != GS_WARMUP && cgs.gamestate != GS_WARMUP_COUNTDOWN
	                                        && cgs.gamestate != GS_WAITING_FOR_PLAYERS))
	{
		return NULL;
	}
	if (!s_ex.rateOwn)
	{
		/* "(???)" = the vote keys are not bound */
		own = strchr(yes, '?') || strchr(no, '?') ? __("Type !rate good or !rate bad")
		      : va(__("Press '%s' for GOOD, or '%s' for BAD"), yes, no);
	}
	else
	{
		own = s_ex.rateOwn > 0 ? __("You like it. Thank you!") : __("You do not like it. Thank you!");
	}
	return va("%s\n^*%s   ^2%s %d   ^1%s %d", __("Do you like this map?"), own, __("GOOD"),
	          s_ex.rateGood, __("BAD"), s_ex.rateBad);
}

/** @brief A picture in the direction of every live grenade near enough. */
static void CG_VG_Extras_DrawGrenades(void)
{
	const playerState_t *ps    = &cg.snap->ps;
	float               range = (float)vg_CG_RulesPm()->grenadeWarn;
	int                 i;

	if (range <= 0.f || !cg_vgGrenadeWarning.integer || ps->pm_type != PM_NORMAL || ps->stats[STAT_HEALTH] <= 0)
	{
		return;
	}
	for (i = 0; i < cg.snap->numEntities; i++)
	{
		const entityState_t *es = &cg.snap->entities[i];
		const centity_t     *cent;
		const weaponInfo_t  *wi;
		vec3_t              d;
		vec4_t              c = { 1.f, .25f, .2f, 0.f };
		float               dist, yaw, x, y, size;

		if (es->eType != ET_MISSILE || !IS_VALID_WEAPON(es->weapon)
		    || !((GetWeaponTableData(es->weapon)->type & (WEAPON_TYPE_GRENADE | WEAPON_TYPE_RIFLENADE)) || es->weapon == WP_VG_BUNDLE))
		{
			continue;
		}
		/* The one he has just thrown is no surprise while it flies. */
		if (es->clientNum == cg.clientNum && es->pos.trType != TR_STATIONARY)
		{
			continue;
		}
		cent = &cg_entities[es->number];
		VectorSubtract(cent->lerpOrigin, cg.refdef_current->vieworg, d);
		dist = VectorLength(d);
		if (dist > range)
		{
			continue;
		}
		wi = &cg_weapons[es->weapon];
		if (!wi->weaponIcon[0])
		{
			continue;
		}
		/* Up = in front, right = to his right. */
		yaw  = DEG2RAD(AngleNormalize180(cg.refdefViewAngles[YAW] - RAD2DEG(atan2(d[1], d[0]))));
		size = 14.f + 8.f * (1.f - dist / range);
		x    = Ccg_WideX(SCREEN_WIDTH) * .5f + (float)sin(yaw) * 72.f - size * .5f;
		y    = SCREEN_HEIGHT * .5f - (float)cos(yaw) * 72.f - size * .5f;
		c[3] = .65f + .35f * (float)sin(cg.time / 70.0);
		trap_R_SetColor(c);
		CG_DrawPic(x, y, size, size, wi->weaponIcon[0]);
		trap_R_SetColor(NULL);
	}
}

/** @brief A medic reads who lies there. */
static void CG_VG_Extras_DrawWounded(void)
{
	const playerState_t *ps = &cg.snap->ps;
	int                 i;

	if (!vg_CG_RulesPm()->woundedNames || !cg_vgWoundedNames.integer || ps->pm_type != PM_NORMAL || ps->stats[STAT_HEALTH] <= 0
	    || ps->stats[STAT_PLAYER_CLASS] != PC_MEDIC)
	{
		return;
	}
	for (i = 0; i < cg.snap->numEntities; i++)
	{
		const entityState_t *es = &cg.snap->entities[i];
		vec3_t              at;
		vec4_t              c;
		trace_t             tr;
		float               x, y, dist, scale;

		if (es->eType != ET_PLAYER || es->number >= MAX_CLIENTS || es->number == cg.clientNum || !(es->eFlags & EF_DEAD)
		    || !cgs.clientinfo[es->number].infoValid || (int)cgs.clientinfo[es->number].team != ps->persistant[PERS_TEAM])
		{
			continue;
		}
		VectorCopy(cg_entities[es->number].lerpOrigin, at);
		at[2] += 12.f;
		dist   = VectorDistance(at, cg.refdef_current->vieworg);
		if (dist > 1500.f || !CG_WorldCoordToScreenCoordFloat(at, &x, &y))
		{
			continue;
		}
		/* Not through walls. */
		CG_Trace(&tr, cg.refdef_current->vieworg, NULL, NULL, at, cg.clientNum, CONTENTS_SOLID);
		if (tr.fraction < 1.f)
		{
			continue;
		}
		scale = .22f - .08f * dist / 1500.f;
		Vector4Copy(vg_lookText, c);
		c[3] = dist > 1100.f ? (1500.f - dist) / 400.f : 1.f;
		CG_VgLook_Text(x, y, cgs.clientinfo[es->number].name, scale, c, ITEM_ALIGN_CENTER, 0.f, 0.f, &cgs.media.limboFont2);
	}
}

/** @brief Under the name of the team mate he aims at: magazine / reserve. */
static void CG_VG_Extras_DrawAmmo(void)
{
	const hudStucture_t *hud = CG_GetActiveHUD();

	if (!s_ex.ammoFor || cg.crosshairEntNum != s_ex.ammoFor - 1 || cg.time - cg.crosshairEntTime > 300)
	{
		return;
	}
	CG_VgLook_Text(hud->crosshairtext.location.x + hud->crosshairtext.location.w * .5f, hud->crosshairtext.location.y - 4.f,
	               va(__("Ammo: %d / %d"), s_ex.ammoClip, s_ex.ammoReserve), .16f,
	               s_ex.ammoClip + s_ex.ammoReserve > 0 ? vg_lookText : vg_lookRed, ITEM_ALIGN_CENTER, 0.f, 0.f, &cgs.media.limboFont2);
}

static void CG_VG_Extras_DrawDynamite(void)
{
	static const vec4_t own   = { 1.f, .82f, .35f, 1.f };
	static const vec4_t enemy = { 1.f, .35f, .3f, 1.f };
	float               y     = 64.f;
	int                 i;

	if (!cg_vgDynamite.integer || !s_ex.num || cgs.gamestate != GS_PLAYING)
	{
		return;
	}
	for (i = 0; i < s_ex.num; i++)
	{
		int        left = s_ex.dyn[i].end - cg.time;
		const char *place, *text;

		if (s_ex.dyn[i].end && left <= 0)
		{
			continue;   /* gone off; the server's next list says so too */
		}
		place = s_ex.dyn[i].place[0] ? CG_TranslateString(s_ex.dyn[i].place) : "";
		if (s_ex.dyn[i].end)
		{
			text = va("%s %d%s%s", __("Dynamite"), (left + 999) / 1000, place[0] ? "  " : "", place);
		}
		else
		{
			text = va("%s%s%s", s_ex.dyn[i].own ? __("Dynamite") : __("Enemy dynamite"), place[0] ? "  " : "", place);
		}
		CG_VgLook_Text(Ccg_WideX(SCREEN_WIDTH) * .5f, y, text, .2f, s_ex.dyn[i].own ? own : enemy, ITEM_ALIGN_CENTER, 260.f, 0.f,
		               &cgs.media.limboFont2);
		y += 12.f;
	}
	CG_VgLook_Reserve(Ccg_WideX(SCREEN_WIDTH) * .5f - 130.f, 52.f, 260.f, y - 60.f);
}

void CG_VG_ServerMenu_Show(qboolean on)
{
	s_ex.menuOpen = on;
}

qboolean CG_VG_ServerMenu_Open(void)
{
	return s_ex.menuOpen;
}

qboolean CG_VG_ServerMenu_Key(int key, qboolean doaction)
{
	int i;

	if (key == K_ESCAPE)
	{
		if (doaction)
		{
			CG_EventHandling(CGAME_EVENT_NONE, qfalse);
		}
		return qtrue;
	}
	if ((key & K_CHAR_FLAG) || key < '1' || key > '9' || key - '1' >= s_ex.menuNum)
	{
		return qfalse;
	}
	if (doaction)
	{
		i = key - '1';
		CG_EventHandling(CGAME_EVENT_NONE, qfalse);
		trap_SendClientCommand(s_ex.menu[i].cmd);
	}
	return qtrue;
}

static void CG_VG_Extras_DrawMenu(void)
{
	float x = 12.f, y = 130.f, w = 200.f;
	int   i;

	if (!s_ex.menuOpen)
	{
		return;
	}
	CG_VgLook_Panel(x, y, w, 28.f + 14.f * s_ex.menuNum, vg_lookRed);
	CG_VgLook_Label(x + 8.f, y + 14.f, __("SERVER MENU"), .18f, vg_lookMuted, ITEM_ALIGN_LEFT);
	for (i = 0; i < s_ex.menuNum; i++)
	{
		CG_VgLook_KeyCap(x + 8.f, y + 20.f + 14.f * i, 11.f, va("%d", i + 1));
		CG_VgLook_Text(x + 25.f, y + 29.f + 14.f * i, s_ex.menu[i].label, .18f, vg_lookText, ITEM_ALIGN_LEFT, w - 33.f, 0.f,
		               &cgs.media.limboFont2);
	}
}

static void CG_VG_Extras_DrawWatermark(void)
{
	vec4_t color = { 1.f, 1.f, 1.f, 1.f };
	int    t     = cg.time - s_ex.markTime;

	if (!s_ex.mark || cg_vgWatermark.value <= 0.f)
	{
		return;
	}
	color[3] = MIN(cg_vgWatermark.value, 1.f);
	if (s_ex.markAfter > 0 && t > s_ex.markAfter * 1000)
	{
		if (t >= (s_ex.markAfter + s_ex.markFade) * 1000)
		{
			return;
		}
		color[3] *= 1.f - (t - s_ex.markAfter * 1000) / (s_ex.markFade * 1000.f);
	}
	trap_R_SetColor(color);
	CG_DrawPic(Ccg_WideX(SCREEN_WIDTH) - 74.f, 362.f, 64.f, 32.f, s_ex.mark);
	trap_R_SetColor(NULL);
}

/** @brief cg_vgStance: crouched / prone as a word next to the health. */
static void CG_VG_Extras_DrawStance(void)
{
	playerState_t *ps = &cg.predictedPlayerState;

	if (!cg_vgStance.integer || ps->pm_type != PM_NORMAL || ps->stats[STAT_HEALTH] <= 0)
	{
		return;
	}
	if (ps->eFlags & (EF_PRONE | EF_PRONE_MOVING))
	{
		CG_VgLook_Text(64.f, 384.f, __("PRONE"), .16f, vg_lookText, ITEM_ALIGN_CENTER, 0.f, 0.f, &cgs.media.limboFont2);
	}
	else if (ps->pm_flags & PMF_DUCKED)
	{
		CG_VgLook_Text(64.f, 384.f, __("CROUCHED"), .16f, vg_lookText, ITEM_ALIGN_CENTER, 0.f, 0.f, &cgs.media.limboFont2);
	}
}

/** @brief Tell the server whom he wants to watch from limbo. */
static void CG_VG_Extras_SendFollow(void)
{
	int v = (int)Com_Clamp(0, 2, cg_vgFollowFireteam.integer);

	/* The stock value is what a server assumes anyway. */
	if (cg.demoPlayback || s_ex.followSent == v + 1 || (!v && !s_ex.followSent))
	{
		return;
	}
	s_ex.followSent = v + 1;
	trap_SendClientCommand(va("vgft %d", v));
}

qboolean CG_VG_EffectVisible(vec3_t at)
{
	float d = cg_vgEffectDistance.value;

	return (d <= 0.f || !cg.snap || VectorDistanceSquared(at, cg.refdef_current->vieworg) <= d * d) ? qtrue : qfalse;
}

void CG_VG_Extras_Draw2D(void)
{
	CG_VG_Extras_SendFollow();
	CG_VG_Extras_DrawWatermark();
	CG_VG_Extras_DrawDynamite();
	CG_VG_Extras_DrawGrenades();
	CG_VG_Extras_DrawWounded();
	CG_VG_Extras_DrawAmmo();
	CG_VG_Extras_DrawStance();
	CG_VG_Extras_DrawMenu();
}
