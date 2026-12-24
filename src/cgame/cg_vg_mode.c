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
 * cg_vg_mode.c — the shared mode HUD of the game-mode framework
 * (v0.18.0), see cg_vg_mode.h. Everything is drawn from "vgm" in
 * CS_VG_FUN; the server is the only authority on what runs, cgame only
 * shows it. Texts: __() from the mod catalogue (assets/locale/de.po).
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "cg_vg_freezetag.h"   /* Freeze Tag: team line and banner sub-line */
#include "cg_vg_blueprint.h"   /* Blueprint: the intermission bar names how the last race was won */
#include "cg_vg_mode_core.h"   /* CG_VGModeCore_DodgeX: mode lines clear of the expanded command map */
#include "../game/bg_vg_mode.h"
#include "../game/bg_vg_i18n.h"   /* vg_TrHasSegment: Lua mode texts (v0.21.0) */

/**
 * @brief The round info of the selected mode, qfalse without one (cup
 *        server, normal game, key missing or malformed).
 */
static qboolean CG_VG_Mode_Info(vg_mode_cs_t *st)
{
	const char *cs = CG_ConfigString(CS_VG_FUN);

	if (!cs || !cs[0] || atoi(Info_ValueForKey(cs, "vg_fun")) == 0)
	{
		return qfalse;
	}
	return vg_Mode_UnpackCS(Info_ValueForKey(cs, VG_MODE_CS_KEY), st) ? qtrue : qfalse;
}

qboolean CG_VG_Mode_FreeForAll(void)
{
	vg_mode_cs_t st;

	/* Read on every obituary only (rare): no cache needed. The server
	 * decides (vg_Mode_FreeForAll); cgame only mirrors it, so the
	 * message always matches what the server counted. */
	return (CG_VG_Mode_Info(&st) && (st.flags & VG_MODE_CSF_FFA)) ? qtrue : qfalse;
}

/*
 * v0.21.0: what the server sent for a game mode written in Lua
 * ("vgml", src/game/g_vg_lua.c): the mode it belongs to, its title and
 * up to three HUD lines. Raw as received (they may hold vg_Tr
 * segments, bilingual texts), decoded when drawn, so a runtime
 * /cl_lang switch shows at once. The server sends only changes and
 * resends everything on ClientBegin and on "vgml_sync".
 */
#define CG_VGML_LINES 3
static struct
{
	char mode[VG_MODE_NAME_MAX];
	char title[256];
	char line[CG_VGML_LINES][256];
} s_cg_vgml;

qboolean CG_VG_MapVote(void)
{
	const char *cs;

	if (cgs.gametype == GT_WOLF_MAPVOTE)
	{
		return qtrue;
	}
	cs = CG_ConfigString(CS_VG_FUN);
	return cs[0] && Info_ValueForKey(cs, VG_MODE_MAPVOTE_CS_KEY)[0] == '1';
}

void CG_VG_Mode_LuaInit(void)
{
	Com_Memset(&s_cg_vgml, 0, sizeof(s_cg_vgml));
	trap_SendClientCommand("vgml_sync");
}

qboolean CG_VG_Mode_ServerCommand(const char *cmd)
{
	const char *a;
	int        n;

	if (Q_stricmp(cmd, "vgml"))
	{
		return qfalse;
	}
	a = CG_Argv(1);
	if (!Q_stricmp(a, "c"))
	{
		/* No Lua mode selected any more. */
		Com_Memset(&s_cg_vgml, 0, sizeof(s_cg_vgml));
	}
	else if (!Q_stricmp(a, "t"))
	{
		/* vgml t <mode> "<title>": the name is a mode word ([a-z0-9-],
		 * checked by the server), compared with "vgm" before use. */
		Q_strncpyz(s_cg_vgml.mode, CG_Argv(2), sizeof(s_cg_vgml.mode));
		Q_strncpyz(s_cg_vgml.title, CG_Argv(3), sizeof(s_cg_vgml.title));
	}
	else
	{
		n = Q_atoi(a);
		if (n >= 1 && n <= CG_VGML_LINES)
		{
			Q_strncpyz(s_cg_vgml.line[n - 1], CG_Argv(2), sizeof(s_cg_vgml.line[0]));
		}
	}
	return qtrue;
}

/** Decode a stored Lua text (segments, language) into the rotating buffer. */
static const char *CG_VG_Mode_LuaText(const char *raw)
{
	static char buf[2][256];
	static int  n;

	n = (n + 1) & 1;
	/* CG_LocalizeServerCommand renders vg_Tr segments in the player's
	 * cl_lang (bilingual {lang} segments included) into its own static
	 * buffer; copied, because the next call reuses it. */
	Q_strncpyz(buf[n], vg_TrHasSegment(raw) ? CG_LocalizeServerCommand(raw) : raw, sizeof(buf[n]));
	return buf[n];
}

/** Is the Lua data for the mode in st (and not left over from another)? */
static qboolean CG_VG_Mode_LuaFor(const vg_mode_cs_t *st)
{
	return s_cg_vgml.mode[0] && !Q_stricmp(s_cg_vgml.mode, st->name) ? qtrue : qfalse;
}

/** The Lua mode's HUD lines, from y down (14 units apart). */
static void CG_VG_Mode_DrawLuaLines(const vg_mode_cs_t *st, float y)
{
	int i;

	if (!CG_VG_Mode_LuaFor(st))
	{
		return;
	}
	for (i = 0; i < CG_VGML_LINES; i++)
	{
		if (s_cg_vgml.line[i][0])
		{
			CG_VG_Mode_Center(CG_VG_Mode_LuaText(s_cg_vgml.line[i]), y, .2f, colorWhite);
			y += 14.f;
		}
	}
}

/**
 * @brief The translated display name: the built-in msgid through __(),
 *        the title a Lua mode sent (v0.21.0), else the bare (safe,
 *        [a-z0-9-]) mode name in upper case.
 */
static const char *CG_VG_Mode_Name(const vg_mode_cs_t *st)
{
	static char buf[VG_MODE_NAME_MAX];
	const char  *msgid = vg_Mode_BuiltinDisplayName(st->name);
	int         i;

	if (msgid)
	{
		return __(msgid);
	}
	if (CG_VG_Mode_LuaFor(st) && s_cg_vgml.title[0])
	{
		return CG_VG_Mode_LuaText(s_cg_vgml.title);
	}
	for (i = 0; st->name[i] && i < VG_MODE_NAME_MAX - 1; i++)
	{
		buf[i] = (char)toupper((unsigned char)st->name[i]);
	}
	buf[i] = '\0';
	return buf;
}

float CG_VG_Mode_CenterX(float width, float top, float bottom)
{
	float left, mapTop, mapBottom;
	int   up = CG_ExpandedAutoMapRect(&left, &mapTop, &mapBottom) ? 1 : 0;

	/* The screen's middle, or the free strip left of the expanded
	 * command map when the text would run into it (cg_vg_mode_core.c;
	 * Freeze Tag rig QA on 005fc25). Unchanged whenever the map is
	 * closed, so every mode's HUD looks as before then. */
	return CG_VGModeCore_DodgeX(Ccg_WideX(SCREEN_WIDTH) / 2.f, width, top, bottom,
	                            up, up ? left : 0.f, up ? mapTop : 0.f, up ? mapBottom : 0.f);
}

void CG_VG_Mode_Center(const char *text, float y, float scale, vec4_t color)
{
	/* The exact drawing Hide 'n Seek used since v0.16.0 (it now calls
	 * this), so its HUD looks the same pixel for pixel while the
	 * command map is closed. y is the baseline: the text reaches its
	 * height above it, and a little below for the shadow and the
	 * descenders (2 units), the box the map test needs. */
	float w = CG_Text_Width_Ext(text, scale, 0, &cgs.media.limboFont1);
	float h = CG_Text_Height_Ext(text, scale, 0, &cgs.media.limboFont1);

	CG_Text_Paint_Ext(CG_VG_Mode_CenterX(w, y - h, y + 2.f) - w / 2.f, y, scale, scale, color, text, 0, 0,
	                  ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1);
}

void CG_VG_Mode_DrawBanner(const char *title, float titleScale, vec4_t titleColor, const char *sub, int nextSecs)
{
	CG_VG_Mode_DrawBannerEx(title, titleScale, titleColor, sub, nextSecs, qfalse);
}

void CG_VG_Mode_DrawBannerEx(const char *title, float titleScale, vec4_t titleColor, const char *sub, int nextSecs, qboolean lastRound)
{
	static vec4_t white = { 1.f, 1.f, 1.f, 1.f };

	/* Layout of Hide 'n Seek's v0.16.0 round banner: title at 120, the
	 * detail line at 152, the countdown at 176 (below the stock
	 * centre-print area, above the crosshair). */
	CG_VG_Mode_Center(title, 120, titleScale, titleColor);
	if (sub && sub[0])
	{
		CG_VG_Mode_Center(sub, 152, .25f, white);
	}
	if (nextSecs > 0 && nextSecs < 3600)
	{
		/* After the last round (a mode with a round limit, Gun Game's
		 * default "first win ends the map") no next round follows: the
		 * countdown runs to the intermission instead. */
		CG_VG_Mode_Center(lastRound ? va(__("map ends in %d"), nextSecs) : va(__("next round in %d"), nextSecs), 176, .2f, white);
	}
}

/** Seconds until phaseEnd (rounded up), 0 when open or over. */
static int CG_VG_Mode_SecsLeft(const vg_mode_cs_t *st)
{
	int ms = st->phaseEnd - cg.time;

	return (st->phaseEnd > 0 && ms > 0) ? (ms + 999) / 1000 : 0;
}

void CG_VG_Mode_Draw2D(void)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t red    = { 1.f, .3f, .25f, 1.f };
	static vec4_t blue   = { .45f, .65f, 1.f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	vg_mode_cs_t  st;
	const char    *round, *name;
	int           left;
	qboolean      last;

	if (cg_vgModeHud.integer <= 0 || !CG_VG_Mode_Info(&st))
	{
		return;
	}
	if (st.flags & VG_MODE_CSF_OWNHUD)
	{
		/* Hide 'n Seek draws its own line and banner (cg_vg_hns.c). A
		 * Lua mode with own_hud = true has only its own lines, at the
		 * place of the shared line (v0.21.0). */
		CG_VG_Mode_DrawLuaLines(&st, 56);
		return;
	}
	name  = CG_VG_Mode_Name(&st);
	left  = CG_VG_Mode_SecsLeft(&st);
	last  = (st.maxRounds > 0 && st.round >= st.maxRounds) ? qtrue : qfalse;
	round = st.maxRounds > 0 ? va(__("round %d of %d"), st.round, st.maxRounds) : va(__("round %d"), st.round);

	/* Last Man Standing and 1v1 Duel draw their whole HUD themselves:
	 * the number that matters there is who is still standing / the
	 * duel score, not a team score, and the duel has its own countdown
	 * and match banner (cg_vg_lms.c, cg_vg_duel.c; each returns qfalse
	 * at once for every other mode). One in the Chamber (v0.22.0) too:
	 * lives, bullets and kills of the own player (cg_vg_oitc.c). */
	if (CG_VG_Lms_Draw2D(&st, left, last) || CG_VG_Duel_Draw2D(&st, left) || CG_VG_Oitc_Draw2D(&st, left, last)
	    || CG_VG_Jug_Draw2D(&st, left) || CG_VG_Tdm_Draw2D(&st) || CG_VG_Dm_Draw2D(&st))
	{
		return;
	}

	switch (st.phase)
	{
	case VG_MODE_PH_WAIT:
		CG_VG_Mode_Center(va("^3%s^7  %s", name, __("waiting for players")), 56, .2f, white);
		break;
	case VG_MODE_PH_PREP:
		CG_VG_Mode_Center(va("^3%s^7  %s", name, va(__("round %d starts in %d"), st.round + 1, left)), 56, .2f, white);
		break;
	case VG_MODE_PH_PLAY:
		/* "GUNGAME  round 3 of 10  Axis 2 : 1 Allies  1:23" */
		CG_VG_Mode_Center(va("^3%s^7  %s  %s%s", name, round, va(__("Axis %d : %d Allies"), st.axisWins, st.alliesWins),
		                     left ? va("  %d:%02d", left / 60, left % 60) : ""), 56, .2f, white);
		break;
	case VG_MODE_PH_END:
		/* Zombie names the winner in its own words (zombies / humans
		 * instead of Axis / Allies); Freeze Tag adds why the round
		 * ended ("all Allies frozen") to the round wins. Every other
		 * mode falls through. */
		if (CG_VG_Zombie_DrawBanner(&st, left, last) || CG_VG_FT_DrawBanner(&st, left, last))
		{
			break;
		}
		if (st.winner == VG_MODE_WIN_AXIS)
		{
			CG_VG_Mode_DrawBannerEx(__("THE AXIS WIN THE ROUND"), .45f, red, va(__("round wins Axis %d : %d Allies"), st.axisWins, st.alliesWins), left, last);
		}
		else if (st.winner == VG_MODE_WIN_ALLIES)
		{
			CG_VG_Mode_DrawBannerEx(__("THE ALLIES WIN THE ROUND"), .45f, blue, va(__("round wins Axis %d : %d Allies"), st.axisWins, st.alliesWins), left, last);
		}
		else if (st.winner == VG_MODE_WIN_PLAYER && st.mvp >= 0 && st.mvp < MAX_CLIENTS && cgs.clientinfo[st.mvp].infoValid)
		{
			CG_VG_Mode_DrawBannerEx(va(__("%s^7 WINS THE ROUND"), cgs.clientinfo[st.mvp].name), .4f, yellow, NULL, left, last);
		}
		else if (st.winner == VG_MODE_WIN_DRAW)
		{
			CG_VG_Mode_DrawBannerEx(__("DRAW"), .45f, yellow, NULL, left, last);
		}
		else
		{
			CG_VG_Mode_DrawBannerEx(__("ROUND CANCELLED"), .4f, yellow, NULL, left, last);
		}
		break;
	default:
		break;
	}
	/* The mode's own line under the shared one (Gun Game: step, weapon,
	 * leader). Each mode's function returns at once for other modes. */
	if (st.phase == VG_MODE_PH_PLAY || st.phase == VG_MODE_PH_PREP || st.phase == VG_MODE_PH_WAIT)
	{
		CG_VG_Gungame_Draw2D(&st);
		CG_VG_Zombie_Draw2D(&st);
		/* Freeze Tag: who is still standing per team, sudden death. */
		CG_VG_FT_DrawTeamLine(&st);
	}
	/* A Lua mode's own lines (vg.hud.set) under the shared one, in every
	 * phase: a script may show the round result or its rules there. */
	CG_VG_Mode_DrawLuaLines(&st, 72);
}

/**
 * @brief Is the map result of the selected round mode a tie?
 *
 * WHY (backlog fix batch 1): on equal round wins Hide 'n Seek, Zombie
 * and Gun Game leave CS_MULTI_MAPWINNER alone (vg_HNS_SetMapWinner,
 * vg_ZM_SetMapWinner, Gun Game's end): writing "w" -1 would make
 * ETLegacy's ScoreIsTied() hold the timelimit exit forever, so the map
 * would never end. The configstring therefore still holds the map's own
 * winner (usually the defending team, e.g. "AXIS WIN!"), while the mode
 * line under it says "round wins tied" - a contradiction on the same
 * screen. The fix stays on the client: the server keeps its winner (no
 * change to the exit logic at all), only the debriefing headline reads
 * the mode's round wins from the "vgm" info and shows the stock tie
 * text instead.
 *
 * Not a tie: no mode, no round played (the mode waited for players; the
 * map's own result is the only one), or Gun Game with player scoring
 * (no team round wins, a winning player in mvp - the map line names
 * him, the headline keeps the map's own text like before).
 */
qboolean CG_VG_Mode_MapTied(void)
{
	vg_mode_cs_t st;

	if (!CG_VG_Mode_Info(&st) || st.round <= 0)
	{
		return qfalse;
	}
	if (st.axisWins != st.alliesWins)
	{
		return qfalse;
	}
	if (st.axisWins == 0 && CG_VG_Gungame_WinnerName(&st))
	{
		return qfalse;
	}
	return qtrue;
}

void CG_VG_Mode_DrawIntermission(void)
{
	static vec4_t red    = { 1.f, .3f, .25f, 1.f };
	static vec4_t blue   = { .45f, .65f, 1.f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	vec4_t        bg     = { 0.f, 0.f, 0.f, .6f };
	vg_mode_cs_t  st;
	const char    *line, *who;
	float         w, scale = .2f, y = CG_VgDebriefing_ModeBarY();   /* menu redesign stage 3: the free strip of the debriefing */

	/* Trickjump plays no rounds: its bar names the course record. */
	if (cg_vgModeHud.integer > 0 && (line = CG_VG_Trickjump_MapLine()) != NULL)
	{
		bg[2] = .25f;
		w     = CG_Text_Width_Ext(line, scale, 0, &cgs.media.limboFont1);
		CG_FillRect(Ccg_WideX(SCREEN_WIDTH) / 2.f - w / 2.f - 10.f, y - 13.f, w + 20.f, 18.f, bg);
		CG_VG_Mode_Center(line, y, scale, colorWhite);
		return;
	}
	/* Only when the mode played at least one round: a mode that waited
	 * for players all map long has no result to show. */
	if (cg_vgModeHud.integer <= 0 || !CG_VG_Mode_Info(&st) || st.round <= 0)
	{
		return;
	}
	/* Gun Game names the player who won the (last) round: with team
	 * scoring after the team result, with player scoring (no team round
	 * wins at all) as the result itself. */
	/* Zombie speaks of zombies and humans, not of Axis and Allies (the
	 * zombie team is an operator setting). */
	line = CG_VG_Zombie_MapLine(&st, bg);
	/* Last Man Standing (free-for-all) and 1v1 Duel name the player who
	 * won the map; LMS's team variant falls through to the team line. */
	if (!line)
	{
		line = CG_VG_Lms_MapLine(&st, bg);
	}
	if (!line)
	{
		line = CG_VG_Duel_MapLine(&st, bg);
	}
	/* One in the Chamber (v0.22.0): the player with the most round wins. */
	if (!line)
	{
		line = CG_VG_Oitc_MapLine(&st, bg);
	}
	/* Juggernaut: the player with the highest score wins the map. */
	if (!line)
	{
		line = CG_VG_Jug_MapLine(&st, bg);
	}
	if (!line)
	{
		line = CG_VG_Tdm_MapLine(&st, bg);
	}
	if (!line)
	{
		line = CG_VG_Dm_MapLine(&st, bg);
	}
	/* Blueprint: the race wins, then how the last race was decided
	 * ("- powered on at 14:32", "- 4 : 3 stages at the time limit"). */
	if (!line)
	{
		line = CG_VG_BP_MapLine(&st, bg);
	}
	if (line)
	{
		w = CG_Text_Width_Ext(line, scale, 0, &cgs.media.limboFont1);
		CG_FillRect(Ccg_WideX(SCREEN_WIDTH) / 2.f - w / 2.f - 10.f, y - 13.f, w + 20.f, 18.f, bg);
		CG_VG_Mode_Center(line, y, scale, colorWhite);
		return;
	}
	who = CG_VG_Gungame_WinnerName(&st);
	if (who && st.axisWins == 0 && st.alliesWins == 0)
	{
		line  = va("^3%s:^7 %s", CG_VG_Mode_Name(&st), va(__("%s^7 wins the map"), who));
		bg[0] = yellow[0] * .15f;
		bg[1] = yellow[1] * .15f;
		w     = CG_Text_Width_Ext(line, scale, 0, &cgs.media.limboFont1);
		CG_FillRect(Ccg_WideX(SCREEN_WIDTH) / 2.f - w / 2.f - 10.f, y - 13.f, w + 20.f, 18.f, bg);
		CG_VG_Mode_Center(line, y, scale, colorWhite);
		return;
	}
	switch (vg_Mode_MapWinner(st.axisWins, st.alliesWins))
	{
	case VG_MODE_WIN_AXIS:
		line = va("^3%s:^7 %s  ^1%d^7 : ^4%d", CG_VG_Mode_Name(&st), __("the Axis win the map"), st.axisWins, st.alliesWins);
		bg[0] = red[0] * .25f;
		break;
	case VG_MODE_WIN_ALLIES:
		line = va("^3%s:^7 %s  ^1%d^7 : ^4%d", CG_VG_Mode_Name(&st), __("the Allies win the map"), st.axisWins, st.alliesWins);
		bg[2] = blue[2] * .25f;
		break;
	default:
		/* A tie: the mode keeps the map's own winner in the configstring
		 * (see CG_VG_Mode_MapTied), the debriefing headline shows "IT'S A
		 * TIE!" from the round wins; this line gives the score. */
		line = va("^3%s:^7 %s  ^1%d^7 : ^4%d", CG_VG_Mode_Name(&st), __("round wins tied"), st.axisWins, st.alliesWins);
		bg[0] = yellow[0] * .15f;
		bg[1] = yellow[1] * .15f;
		break;
	}
	if (who)
	{
		/* Own buffer: va() rotates a few static buffers, and line is one. */
		static char full[256];

		Com_sprintf(full, sizeof(full), "%s  ^7(%s^7)", line, who);
		line = full;
	}
	/* A slim bar in the strip the redesigned debriefing keeps free
	 * between its top bar and its panels (menu redesign stage 3,
	 * CG_VgDebriefing_ModeBarY in cg_debriefing.c; it was y 160, the gap
	 * between the stock "<TEAM> WIN!" flags and the team lists), so it
	 * covers nothing of the intermission screen. */
	w = CG_Text_Width_Ext(line, scale, 0, &cgs.media.limboFont1);
	CG_FillRect(Ccg_WideX(SCREEN_WIDTH) / 2.f - w / 2.f - 10.f, y - 13.f, w + 20.f, 18.f, bg);
	CG_VG_Mode_Center(line, y, scale, colorWhite);
}
