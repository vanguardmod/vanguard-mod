/*
 * Wolfenstein: Enemy Territory GPL Source Code
 * Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company.
 *
 * ET: Legacy
 * Copyright (C) 2012-2024 ET:Legacy team <mail@etlegacy.com>
 *
 * This file is part of ET: Legacy - http://www.etlegacy.com
 *
 * ET: Legacy is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * ET: Legacy is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with ET: Legacy. If not, see <http://www.gnu.org/licenses/>.
 *
 * In addition, Wolfenstein: Enemy Territory GPL Source Code is also
 * subject to certain additional terms. You should have received a copy
 * of these additional terms immediately following the terms and conditions
 * of the GNU General Public License which accompanied the source code.
 * If not, please request a copy in writing from id Software at the address below.
 *
 * id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.
 */
/**
 * @file cg_scoreboard.c
 * @brief Draw the scoreboard on top of the game screen
 */

#include "cg_local.h"
#include "cg_vg_dogtags.h"   /* VanguardMod: dog tag scoreboard column (v0.15.0) */
#include "cg_vg_blueprint.h"        /* VanguardMod: Blueprint columns (built / hauled / sabotages) */
#include "cg_vg_blueprint_core.h"   /* VanguardMod: Blueprint column fit, built stages text */
#include "cg_vg_look.h"      /* VanguardMod: look of the redesigned screens (stage 3) */
#include "../game/bg_vg_mode.h"   /* VanguardMod: game mode line in the header */
#include "../game/bg_vg_blueprint.h"   /* VanguardMod: VG_BP_MODE_NAME (Blueprint says "race" in the header) */

char *Binding_FromName(const char *cvar);

/* VanguardMod stage 3: the stock colours SB_bg / SB_bg2 / SB_border /
 * SB_text, the INFO_* column widths and WM_DrawObjectives (the old
 * header and the big winner flags of the intermission) are gone - the
 * redesigned scoreboard below draws with the cg_vg_look.h palette, and
 * the winner is shown in the debriefing's top bar. */
#define FONT_HEADER         &cgs.media.limboFont1
#define FONT_TEXT           &cgs.media.limboFont2

/**
 * @brief Draw a client country flag
 *
 * @details All flags are stored in one single image where they are aligned
 * into a grid of 16x16 fields. Each flag has an id number starting
 * with 0 at the top left corner and ending with 255 in the bottom right
 * corner. Client's flag id is stored in the "uci" field of configstrings.
 *
 * @ingroup GeoIP
 * @param[in] x
 * @param[in] y
 * @param[in] fade
 * @param[in] clientNum
 * @return
 */
qboolean CG_DrawFlag(float x, float y, float fade, int clientNum)
{
	int client_flag = Q_atoi(Info_ValueForKey(CG_ConfigString(clientNum + CS_PLAYERS), "u"));  // uci

	if (client_flag < MAX_COUNTRY_NUM)
	{
		const int flag_size = 32;  // dimensions of a single flag
		const int all_flags = 512; // dimensions of the picture containing all flags

		float alpha[4] = { 1.f, 1.f, 1.f, fade };
		float x1       = (float)((client_flag * flag_size) % all_flags);
		float y1       = (float)(floor((client_flag * flag_size) / all_flags) * flag_size);
		float x2       = x1 + flag_size;
		float y2       = y1 + flag_size;

		trap_R_SetColor(alpha);

		CG_DrawPicST(x, y, 14, 14, x1 / all_flags, y1 / all_flags, x2 / all_flags, y2 / all_flags, cgs.media.countryFlags);

		trap_R_SetColor(NULL);
		return qtrue;
	}
	return qfalse;
}

/**
 * @brief SkillNumForClass
 * @param[in] classNum
 * @return
 */
int SkillNumForClass(int classNum)
{
	switch (classNum)
	{
	case PC_SOLDIER:
		return SK_HEAVY_WEAPONS;
	case PC_MEDIC:
		return SK_FIRST_AID;
	case PC_ENGINEER:
		return SK_EXPLOSIVES_AND_CONSTRUCTION;
	case PC_FIELDOPS:
		return SK_SIGNALS;
	case PC_COVERTOPS:
		return SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS;
	default:
		return SK_BATTLE_SENSE;
	}
}

/**
 * @brief Real printable charater count
 * @param[in] str
 * @return
 */
int CG_drawStrlen(const char *str)
{
	int cnt = 0;

	while (*str)
	{
		if (Q_IsColorString(str))
		{
			str += 2;
		}
		else
		{
			cnt++;
			str++;
		}
	}
	return(cnt);
}

static qboolean WM_DrawClientScore_Flag(int x, int y, float fade, const clientInfo_t *ci, const score_t *score, int *maxchars)
{
	if (score->ping == -1 || score->ping == 999 || !cg_countryflags.integer)
	{
		return qfalse;
	}

	return CG_DrawFlag(x - 3, y - 11, fade, ci->clientNum);
}

static qboolean WM_DrawClientScore_Authenticated(int x, int y, const clientInfo_t *ci, float fade)
{
#ifdef LEGACY_AUTH
	float alpha[4] = { 1.f, 1.f, 1.f, fade };

	if (!ci->authId)
	{
		return qfalse;
	}

	trap_R_SetColor(alpha);

	// authenticated icon
	CG_DrawPic(x - 1, y - 9, 10, 10, cgs.media.authenticatedShader);

	trap_R_SetColor(NULL);

	return qtrue;
#else
	return qfalse;
#endif
}

static int WM_DrawClientScore_PlayerIcons(int x, int y, const clientInfo_t *ci, const score_t *score)
{
	int drawnIcons = 0;

	// ready icon
	if ((score->scoreflags & 1) && cgs.gamestate != GS_PLAYING)
	{
		CG_DrawPic(x - 1, y - 9, 10, 10, cgs.media.readyShader);
		x += 12;
		drawnIcons++;
	}

	// objective icon
	if (ci->powerups & ((1 << PW_REDFLAG) | (1 << PW_BLUEFLAG)) && cgs.gamestate != GS_INTERMISSION)
	{
		CG_DrawPic(x - 1, y - 9, 10, 10, cgs.media.objectiveShader);
		x += 12;
		drawnIcons++;
	}
	// disguise
	else if (cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR && ci->team == cgs.clientinfo[cg.clientNum].team
	         && (ci->powerups & (1 << PW_OPS_DISGUISED)) && cgs.gamestate != GS_INTERMISSION)
	{
		CG_DrawPic(x - 1, y - 9, 10, 10, ci->team == TEAM_AXIS ? cgs.media.alliedUniformShader : cgs.media.axisUniformShader);
		x += 12;
		drawnIcons++;
	}
	// invulnerability
	else if (cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR && ci->team == cgs.clientinfo[cg.clientNum].team
	         && cgs.clientinfo[score->client].health > 0 && (ci->powerups & (1 << PW_INVULNERABLE)) && cgs.gamestate != GS_INTERMISSION)
	{
		CG_DrawPic(x - 1, y - 9, 10, 10, cgs.media.spawnInvincibleShader);
		x += 12;
		drawnIcons++;
	}

	// skull icon
	if (score->respawnsLeft == -2 || (cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR && ci->team == cgs.clientinfo[cg.clientNum].team && cgs.clientinfo[score->client].health == -1))
	{
		CG_DrawPic(x - 1, y - 9, 10, 10, cgs.media.scoreEliminatedShader);
		x += 12;
		drawnIcons++;
	}
	else if (cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR && ci->team == cgs.clientinfo[cg.clientNum].team
	         && cgs.clientinfo[score->client].health == 0 && cgs.gamestate != GS_INTERMISSION)
	{
		CG_DrawPic(x - 1, y - 9, 10, 10, cgs.media.medicIcon);
		x += 12;
		drawnIcons++;
	}

	return drawnIcons;
}

/*
 * VanguardMod v0.25.0-dev2: the medals of a row as icons.
 *
 * Stock ET wrote one coloured letter per medal LEVEL (B E F S L H C =
 * battle sense, engineering, first aid, signals, light weapons, heavy
 * weapons, covert ops), so three light-weapons medals read "LLL" and a
 * full row turned into a letter soup nobody could decode (owner,
 * 2026-12-13). Now every skill with medals gets ONE icon - the skill's
 * medal picture the limbo panel and the debriefing already use - with
 * the medal count as a small number (CG_VgLook_Medal, cg_vg_look.c).
 * One function for both places the team cards are drawn: the in-game
 * scoreboard and the debriefing's SCOREBOARD tab (CG_VgScoreboard_DrawTeams).
 *
 * WM_VgMedalsWidth is the room the icons need, so WM_VgPlayerRow can
 * keep it free next to the name; WM_VgDrawMedals draws them from x on
 * and stops before maxX, so a medal never runs into the number columns
 * (the column widths stay as they were).
 */
static float WM_VgMedalsWidth(const clientInfo_t *ci, float size)
{
	float w = 0.f;
	int   i;

	for (i = 0; i < SK_NUM_SKILLS; i++)
	{
		w += CG_VgLook_MedalWidth(size, ci->medals[i]);
	}
	return w;
}

static void WM_VgDrawMedals(float x, float top, float size, float maxX, const clientInfo_t *ci, float fade)
{
	int i;

	for (i = 0; i < SK_NUM_SKILLS; i++)
	{
		if (ci->medals[i] < 1)
		{
			continue;
		}
		if (x + CG_VgLook_MedalWidth(size, ci->medals[i]) > maxX)
		{
			break;   /* no room left in the name column */
		}
		x += CG_VgLook_Medal(x, top, size, i, ci->medals[i], fade);
	}
}

static void WM_DrawClientScore_Score(int x, int y, float scaleX, float scaleY, const score_t *score)
{
#ifdef FEATURE_RATING
	if (cgs.skillRating && cg_scoreboard.integer == SCOREBOARD_SR)
	{
		CG_Text_Paint_RightAligned_Ext(x, y, scaleX, scaleY, colorWhite, va("^7%5.2f", (double) Com_RoundFloatWithNDecimal(score->rating, 2)), 0, 0, ITEM_TEXTSTYLE_SHADOWED, FONT_TEXT);
	}
	else
#endif
#ifdef FEATURE_PRESTIGE
	if (cgs.prestige && cg_scoreboard.integer == SCOREBOARD_PR)
	{
		CG_Text_Paint_RightAligned_Ext(x, y, scaleX, scaleY, colorWhite, va("^7%6i", score->prestige), 0, 0, ITEM_TEXTSTYLE_SHADOWED, FONT_TEXT);
	}
	else
#endif
	{
		CG_Text_Paint_RightAligned_Ext(x, y, scaleX, scaleY, colorWhite, Com_ScaleNumberPerThousand((float) score->score, 2, 4), 0, 0, ITEM_TEXTSTYLE_SHADOWED, FONT_TEXT);
	}
}

static void WM_DrawClientScore_Ping(int x, int y, float scaleX, float scaleY, const score_t *score)
{
	if (score->ping == -1)
	{
		CG_Text_Paint_RightAligned_Ext(x, y, scaleX, scaleY, colorRed, "^1CONN^7", 0, 0, ITEM_TEXTSTYLE_SHADOWED, FONT_TEXT);
	}
	else if (score->scoreflags & 2)
	{
		CG_Text_Paint_RightAligned_Ext(x, y, scaleX, scaleY, colorYellow, " BOT", 0, 0, ITEM_TEXTSTYLE_SHADOWED, FONT_TEXT);
	}
	else
	{
		CG_Text_Paint_RightAligned_Ext(x, y, scaleX, scaleY, colorWhite, va("%4i", score->ping), 0, 0, ITEM_TEXTSTYLE_SHADOWED, FONT_TEXT);
	}
}

static void WM_DrawClientScore_LivesLeft(int x, int y, float scaleX, float scaleY, const score_t *score, qboolean livesleft)
{
	if (cg_gameType.integer == GT_WOLF_LMS || !livesleft)
	{
		return;
	}

	if (score->respawnsLeft >= 0)
	{
		CG_Text_Paint_RightAligned_Ext(x, y, scaleX, scaleY, colorWhite, va("%2i", score->respawnsLeft), 0, 0, ITEM_TEXTSTYLE_SHADOWED, FONT_TEXT);
	}
	else
	{
		CG_Text_Paint_RightAligned_Ext(x, y, scaleX, scaleY, colorWhite, " -", 0, 0, ITEM_TEXTSTYLE_SHADOWED, FONT_TEXT);
	}
}

/**
 * @brief WM_TimeToString
 * @param[in] msec
 * @return
 */
const char *WM_TimeToString(float msec)
{
	int mins, seconds, tens;

	seconds  = (int)(msec / 1000);
	mins     = seconds / 60;
	seconds -= mins * 60;
	tens     = seconds / 10;
	seconds -= tens * 10;

	return va("%i:%i%i", mins, tens, seconds);
}

/**
 * @brief WM_DrawInfoLine - the stopwatch result of the intermission
 * ("CLOCK IS NOW SET TO ...", "... BEAT THE CLOCK BY ...").
 * @param[in] x left edge of the card (VanguardMod: was unused)
 * @param[in] y
 * @param[in] w width of the card (VanguardMod)
 * @param fade - unused
 * @return y below the card
 */
static float WM_DrawInfoLine(float x, float y, float w, float fade)
{
	int        defender, winner;
	const char *s;

	if (cg.snap->ps.pm_type != PM_INTERMISSION)
	{
		return y;
	}

	s        = CG_ConfigString(CS_MULTI_INFO);
	defender = Q_atoi(Info_ValueForKey(s, "d")); // defender

	s      = CG_ConfigString(CS_MULTI_MAPWINNER);
	winner = Q_atoi(Info_ValueForKey(s, "w"));

	if (cgs.currentRound)
	{
		// first round
		/* __() not CG_TranslateString: VanguardMod strings of the scoreboard
		 * must reach vanguard.pot (the extractor reads __()), upstream has no
		 * German for them (stage 3 fix: MAP BIAS etc. were English in DE) */
		s = va(__("CLOCK IS NOW SET TO ^7%s^9!"), WM_TimeToString(cgs.nextTimeLimit * 60000.f)); // 60.f * 1000.f
	}
	else
	{
		// second round
		if (!defender)
		{
			if (winner != defender)
			{
				s = va("ALLIES SUCCESSFULLY BEAT THE CLOCK BY ^3%s^9!", WM_TimeToString(cgs.timelimit * 60000.f - cgs.nextTimeLimit * 60000.f));
			}
			else
			{
				s = "ALLIES COULDN'T BEAT THE CLOCK!";
			}
		}
		else
		{
			if (winner != defender)
			{
				s = va("AXIS SUCCESSFULLY BEAT THE CLOCK BY ^3%s^9!", WM_TimeToString(cgs.timelimit * 60000.f - cgs.nextTimeLimit * 60000.f));
			}
			else
			{
				s = "AXIS COULDN'T BEAT THE CLOCK!";
			}
		}

		s = CG_TranslateString(s);
	}

	/* VanguardMod stage 3: a card over the team cards of the debriefing
	 * (was a grey box at a fixed spot of the old intermission screen) */
	CG_VgLook_Panel(x, y, w, 20.f, vg_lookRed);
	CG_VgLook_Text(x + w * .5f, y + 14.f, s, .2f, vg_lookText, ITEM_ALIGN_CENTER, w - 20.f, 0.f, FONT_HEADER);
	(void)fade;

	return y + 28.f;
}

/**
 * @brief CG_FormatMapBias
 * @param[in] mapProb
 * @param[in] team
 * @return
 */
char *CG_FormatMapBias(float mapProb, team_t team)
{
	char  *suffix;
	float mapBias = 100.f * ((team == TEAM_AXIS) ? (mapProb - 0.5f) : (0.5f - mapProb));

	if (mapBias > 0.f)
	{
		suffix = va("^2+");
	}
	else if (mapBias < 0.f)
	{
		suffix = va("^1");
	}
	else
	{
		suffix = va("^3");
	}

	return va("%s%.1f%%", suffix, (double)mapBias);
}

/*
 * ===================================================================
 * VanguardMod menu/UI redesign stage 3 (owner-approved mockup
 * "scoreboard", 2026-12-07): the scoreboard in the look of the
 * redesigned menus (palette and helpers: cg_vg_look.c).
 *
 * Layout (in game, virtual 640x480 widened to the aspect):
 *   - a header card: MISSION TIME (left), the map with config, server
 *     and game mode (centre), REINFORCE TIME / warm-up countdown
 *     (right);
 *   - one card per team side by side: team name, players and average
 *     ping (or round score / win probability / prestige), the team score
 *     big on the right, column heads and one row per player;
 *   - a footer card: the spectators by name and a legend.
 * During the intermission the same team cards are drawn into the
 * content area of the redesigned debriefing (cg_debriefing.c, tab
 * SCOREBOARD): CG_VgScoreboard_DrawTeams with the debriefing's rect.
 *
 * What the stock scoreboard showed is all still there: country flag,
 * auth / ready / objective / disguise / invulnerable / dead / wounded
 * icons, name and medals, class and rank, the dog tag column (fun mode,
 * v0.15.0), XP or LMS score or skill rating or prestige (double-TAB
 * switches, cg_scoreboard), ping / BOT / CONN, lives left, spectators
 * and shoutcasters with their ping, the LMS first blood, the stopwatch
 * round, the campaign / map vote position, the config name, warm-up and
 * waiting-for-players states. The rows shrink (down to the old "mini"
 * size) when a team has more players than fit.
 * ===================================================================
 */

/* mockup measures in virtual units (1080p mockup px / 2.25) */
#define VG_SB_MAXW          729.f   /* content width of the mockup (1640 px) */
#define VG_SB_HEAD_Y        27.f
#define VG_SB_HEAD_H        48.f
#define VG_SB_TEAMS_Y       87.f
#define VG_SB_TEAMHEAD_H    44.f
#define VG_SB_COLHEAD_H     14.f
#define VG_SB_ROW_H         19.5f   /* 44 px */
#define VG_SB_ROW_MIN       9.f     /* the stock "mini" rows were 12 at the old scale */
#define VG_SB_GAP           24.f    /* between the team cards ("VS") */
#define VG_SB_FOOT_H        26.f
#define VG_SB_MINROWS       8       /* the cards keep the mockup's height with few players */

/**
 * @brief Copy a palette colour with the scoreboard fade applied.
 */
static float *WM_VgFade(const float *src, float fade)
{
	static vec4_t ring[8];
	static int    idx;
	float         *c = ring[idx++ & 7];

	Vector4Copy(src, c);
	c[3] *= fade;
	return c;
}

/**
 * @brief Does the server limit lives (g_maxlives / g_alliedmaxlives /
 * g_axismaxlives)? Then the rows get the lives column (as before).
 */
static qboolean WM_VgLivesLeft(void)
{
	const char *buffer = CG_ConfigString(CS_SERVERINFO);

	return (Q_atoi(Info_ValueForKey(buffer, "g_maxlives")) ||
	        Q_atoi(Info_ValueForKey(buffer, "g_alliedmaxlives")) ||
	        Q_atoi(Info_ValueForKey(buffer, "g_axismaxlives"))) ? qtrue : qfalse;
}

/**
 * @brief Players, average ping and its spread per team, spectators. The
 * stock WM_TeamScoreboard counted these while drawing; other code reads
 * cg.teamPlayers (the debriefing, the old winner flags), so they are
 * still filled every frame the scoreboard is drawn.
 */
static void WM_VgCountTeams(void)
{
	int i, t;

	for (t = 0; t < TEAM_NUM_TEAMS; t++)
	{
		cg.teamPlayers[t]  = 0;
		cg.teamPingMean[t] = 0.f;
		cg.teamPingSd[t]   = 0.f;
	}
	for (i = 0; i < cg.numScores; i++)
	{
		t = cgs.clientinfo[cg.scores[i].client].team;
		cg.teamPlayers[t]++;
		cg.teamPingMean[t] += cg.scores[i].ping;
	}
	for (t = TEAM_AXIS; t <= TEAM_ALLIES; t++)
	{
		if (!cg.teamPlayers[t])
		{
			continue;
		}
		cg.teamPingMean[t] /= cg.teamPlayers[t];
		for (i = 0; i < cg.numScores; i++)
		{
			if (cgs.clientinfo[cg.scores[i].client].team == t)
			{
				cg.teamPingSd[t] += pow(cg.scores[i].ping - cg.teamPingMean[t], 2);
			}
		}
		cg.teamPingSd[t] = sqrtf(cg.teamPingSd[t] / cg.teamPlayers[t]);
	}
}

/**
 * @brief The long name of the map being played (campaign aware).
 */
static const char *WM_VgMapName(void)
{
	if (cgs.gametype == GT_WOLF_CAMPAIGN)
	{
		return cgs.campaignInfoLoaded ? cgs.campaignData.arenas[cgs.currentCampaignMap].longname : cgs.campaignData.mapnames[cgs.currentCampaignMap];
	}
	return cgs.arenaInfoLoaded ? cgs.arenaData.longname : cgs.rawmapname;
}

/**
 * @brief "mm:ss" of a millisecond count (negative = 0).
 */
static const char *WM_VgClock(int msec)
{
	int s = msec > 0 ? msec / 1000 : 0;

	return va("%d:%02d", s / 60, s % 60);
}

/**
 * @brief The game mode line of the header (VanguardMod game modes,
 * docs/GAME_MODES.md): "HIDE 'N SEEK  round 2 of 5  Axis 1 : 0 Allies",
 * read from the same CS_VG_FUN key the mode HUD reads (cg_vg_mode.c),
 * through the shared unpacker in bg_vg_mode.h. NULL on a normal map.
 */
static const char *WM_VgModeLine(void)
{
	const char   *cs = CG_ConfigString(CS_VG_FUN);
	const char   *name;
	vg_mode_cs_t st;

	if (!cs || !cs[0] || Q_atoi(Info_ValueForKey(cs, "vg_fun")) == 0 ||
	    !vg_Mode_UnpackCS(Info_ValueForKey(cs, VG_MODE_CS_KEY), &st) || !st.name[0])
	{
		return NULL;
	}
	name = vg_Mode_BuiltinDisplayName(st.name);
	name = name ? __(name) : st.name;
	if (st.round <= 0)
	{
		return name;
	}
	/* Blueprint counts races, not rounds (its HUD, chat, log and docs
	 * say "race"); every other mode keeps "round". */
	if (!Q_stricmp(st.name, VG_BP_MODE_NAME))
	{
		return va("%s  %s  %s", name,
		          st.maxRounds > 0 ? va(__("race %d of %d"), st.round, st.maxRounds) : va(__("race %d"), st.round),
		          va(__("Axis %d : %d Allies"), st.axisWins, st.alliesWins));
	}
	return va("%s  %s  %s", name,
	          st.maxRounds > 0 ? va(__("round %d of %d"), st.round, st.maxRounds) : va(__("round %d"), st.round),
	          va(__("Axis %d : %d Allies"), st.axisWins, st.alliesWins));
}

/**
 * @brief The header card: mission time, map, reinforcement / warm-up.
 */
static void WM_VgHeader(float x, float y, float w, float fade)
{
	const char *s, *t = NULL, *mode;
	float      *big   = WM_VgFade(vg_lookText, fade);
	float      *muted = WM_VgFade(vg_lookMuted, fade);
	float      cx     = x + w * .5f, rx = x + w - 15.f;
	int        msec, total;

	CG_VgLook_Panel(x, y, w, VG_SB_HEAD_H, NULL);

	/* --- left: mission time (the stock states, same order) --- */
	total = (int)(cgs.timelimit * 60000.f);
	msec  = cgs.timelimit > 0.f ? total - (cg.time - cgs.levelStartTime) : 0;
	CG_VgLook_Label(x + 15.f, y + 12.f, __("MISSION TIME"), .11f, muted, ITEM_ALIGN_LEFT);
	if (cgs.gamestate == GS_PLAYING && msec < 0 && cgs.timelimit > 0.f)
	{
		s   = __("SUDDEN DEATH");
		big = WM_VgFade(vg_lookRed, fade);
	}
	else if (cgs.gamestate == GS_WAITING_FOR_PLAYERS)
	{
		s = __("GAME STOPPED");
	}
	else if (cgs.gamestate == GS_WARMUP || cgs.gamestate == GS_WARMUP_COUNTDOWN)
	{
		/* VanguardMod v0.22.0: no map clock (timelimit 0, or a game mode
		 * switched it off) has no "time at start" to show: "--:--"
		 * instead of a misleading 0:00. */
		s = cgs.timelimit > 0.f ? WM_VgClock(total) : "--:--";
	}
	else if (cgs.timelimit <= 0.f)
	{
		/* VanguardMod v0.22.0: without a map clock the countdown above
		 * was always 0:00. Show the time played instead, the same rule as
		 * the HUD round clock and the ESC menu clock (bg_vg_mode.c
		 * vg_Mode_RoundClockSecs), and no "/ total". */
		s = WM_VgClock(vg_Mode_RoundClockSecs(0, cg.time - cgs.levelStartTime, NULL) * 1000);
	}
	else
	{
		s = WM_VgClock(msec);
		t = va("/ %s", WM_VgClock(total));
	}
	msec = (int)CG_VgLook_Text(x + 15.f, y + 36.f, s, .36f, big, ITEM_ALIGN_LEFT, w * .3f, 0.f, &cgs.media.limboFont2);
	if (t)
	{
		CG_VgLook_Text(x + 15.f + msec + 8.f, y + 36.f, t, .2f, muted, ITEM_ALIGN_LEFT, 0.f, 0.f, &cgs.media.limboFont2);
	}

	/* --- centre: round / map position, map name, config and server --- */
	switch (cgs.gametype)
	{
	case GT_WOLF_STOPWATCH:
		s = va("%s %i", CG_TranslateString("STOPWATCH ROUND"), cgs.currentRound + 1);
		break;
	case GT_WOLF_LMS:
		s = va("%s %i  %s %i-%i", CG_TranslateString("ROUND"), cgs.currentRound + 1, CG_TranslateString("SCORE"), cg.teamWonRounds[1], cg.teamWonRounds[0]);
		break;
	case GT_WOLF_CAMPAIGN:
		s = va(CG_TranslateString("MAP %i of %i"), cgs.currentCampaignMap + 1, cgs.campaignData.mapCount);
		break;
	case GT_WOLF_MAPVOTE:
		s = cgs.mapVoteMapY ? va(CG_TranslateString("MAP %i of %i"), cgs.mapVoteMapX + 1, cgs.mapVoteMapY) : __("MAP");
		break;
	default:
		s = __("MAP");
		break;
	}
	CG_VgLook_Label(cx, y + 12.f, s, .11f, muted, ITEM_ALIGN_CENTER);
	CG_VgLook_Text(cx, y + 27.f, WM_VgMapName(), .25f, WM_VgFade(vg_lookText, fade), ITEM_ALIGN_CENTER, w * .4f, .6f, &cgs.media.limboFont1);
	/* config and server name: "Config: Legacy Public · VanguardMod | FUN" */
	s = Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "sv_hostname");
	if (CG_ConfigString(CS_CONFIGNAME)[0])
	{
		s = va("%s ^7%s^9  ·  %s", CG_TranslateString("Config:"), CG_ConfigString(CS_CONFIGNAME), s);
	}
	CG_VgLook_Text(cx, y + 37.f, s, .13f, muted, ITEM_ALIGN_CENTER, w * .4f, 0.f, &cgs.media.limboFont2);
	mode = WM_VgModeLine();
	if (mode)
	{
		CG_VgLook_Text(cx, y + 45.f, mode, .12f, WM_VgFade(vg_lookBot, fade), ITEM_ALIGN_CENTER, w * .4f, 0.f, &cgs.media.limboFont2);
	}

	/* --- right: warm-up countdown, waiting, or reinforcement --- */
	if (cg.warmup)
	{
		int sec = (cg.warmup - cg.time) / 1000;

		CG_VgLook_Label(rx, y + 12.f, __("MATCH BEGINS IN"), .11f, muted, ITEM_ALIGN_RIGHT);
		CG_VgLook_Text(rx, y + 36.f, sec > 0 ? va("%i", sec) : __("NOW"), .36f,
		               WM_VgFade(sec < 4 ? vg_lookRed : vg_lookOk, fade), ITEM_ALIGN_RIGHT, 0.f, 0.f, &cgs.media.limboFont2);
	}
	else if ((cgs.gamestate == GS_WARMUP && !cg.warmup) || cgs.gamestate == GS_WAITING_FOR_PLAYERS)
	{
		CG_VgLook_Label(rx, y + 12.f, __("WAITING ON"), .11f, muted, ITEM_ALIGN_RIGHT);
		CG_VgLook_Text(rx, y + 36.f, va("%i %s", cgs.minclients, cgs.minclients == 1 ? CG_TranslateString("PLAYER") : CG_TranslateString("PLAYERS")),
		               .25f, WM_VgFade(vg_lookOk, fade), ITEM_ALIGN_RIGHT, 0.f, 0.f, &cgs.media.limboFont2);
	}
	else if (cgs.gametype != GT_WOLF_LMS)
	{
		team_t team = cgs.clientinfo[cg.snap->ps.clientNum].team;

		msec = (team == TEAM_AXIS || team == TEAM_ALLIES) ? CG_GetReinfTime(qfalse) * 1000 : 0;
		if (msec)
		{
			/* team colour; red in the last two seconds while dead (the
			 * stock "^1" warning) */
			const float *c = team == TEAM_AXIS ? vg_lookAxis : vg_lookAllies;

			if (msec <= 2000 && cgs.clientinfo[cg.clientNum].health == 0 && !(cg.snap->ps.pm_flags & PMF_FOLLOW))
			{
				c = vg_lookRed;
			}
			CG_VgLook_Label(rx, y + 12.f, __("REINFORCE TIME"), .11f, muted, ITEM_ALIGN_RIGHT);
			CG_VgLook_Text(rx, y + 36.f, va("%i", msec / 1000), .36f, WM_VgFade(c, fade), ITEM_ALIGN_RIGHT, 0.f, 0.f, &cgs.media.limboFont2);
		}
	}
}

/* VanguardMod game mode Blueprint: width of one of its scoreboard
 * columns ("2.7", "12", a 4-letter head) and the room the name keeps
 * before the columns give way to the single BP column (rig-checked at
 * 4:3, CONCEPT 2.9 "Scoreboard"). */
#define VG_SB_BP_COL_W     28.f
#define VG_SB_BP_MIN_NAME  100.f

/**
 * @brief Column positions of a team card (right-aligned columns are
 * measured from the card's right edge, so wide cards keep the numbers
 * at the right like the mockup).
 */
typedef struct
{
	float icons;   /* class + rank icons */
	float name;    /* left edge of the name (flags/status icons start here) */
	float tags;    /* right edge of the dog tag column, 0 = no column */
	/* Game mode Blueprint: right edges of its columns. bpN = 3: built,
	 * hauled, sabotages (bp[0..2]); 1: the round score only (bp[0]);
	 * 0: none (mode off, or the card too narrow). */
	float bp[3];
	int   bpN;
	float nameEnd; /* where the name (and its medals) must end */
	float score;   /* right edge of XP / score / SR / prestige */
	float ping;    /* right edge of the ping */
	float lives;   /* right edge of the lives column, 0 = none */
} vg_sbCols_t;

static void WM_VgColumns(float x, float w, qboolean livesleft, vg_sbCols_t *c)
{
	float r = x + w - 10.f;

	c->icons = x + 8.f;
	c->name  = x + 40.f;
	if (cgs.gametype != GT_WOLF_LMS && livesleft)
	{
		c->lives = r;
		r       -= 22.f;
	}
	else
	{
		c->lives = 0.f;
	}
	c->ping  = r;
	r       -= 40.f;
	c->score = r;
	r       -= 48.f;
	c->tags  = CG_VgDT_ColumnWidth() ? r : 0.f;
	/* The name ends before the first number column (the old rule). */
	c->nameEnd = c->tags ? c->tags - 26.f : c->score - 40.f;
	c->bpN     = 0;
	/* Game mode Blueprint: BLT HAUL SAB left of the dog tags / score
	 * when the name keeps enough room, else one BP column (the round
	 * score; the three numbers are in the +stats window then). The fit
	 * rule is CG_VGBpCore_ScoreColumns (unit-tested). */
	if (CG_VG_BP_ScoreOn())
	{
		float next = c->tags ? c->tags - 30.f : c->score - 48.f;   /* right edge of the next free column */
		int   k;

		c->bpN = CG_VGBpCore_ScoreColumns(next - c->name, VG_SB_BP_COL_W, VG_SB_BP_MIN_NAME);
		for (k = 0; k < c->bpN; k++)
		{
			c->bp[c->bpN - 1 - k] = next - k * VG_SB_BP_COL_W;
		}
		if (c->bpN > 0)
		{
			c->nameEnd = c->bp[0] - VG_SB_BP_COL_W + 4.f;
		}
	}
}

/**
 * @brief One player row. y = top of the row, h = row height.
 */
static void WM_VgPlayerRow(float y, float h, const vg_sbCols_t *c, float x, float w, score_t *score, float fade, qboolean livesleft)
{
	clientInfo_t *ci   = &cgs.clientinfo[score->client];
	float        scale = .2f * h / VG_SB_ROW_H;
	float        base  = y + h * .5f + scale * 17.f;   /* text baseline, centred in the row */
	float        ic    = h - 6.f > 13.f ? 13.f : h - 6.f;
	float        nx    = c->name;
	float        nameW;
	int          maxchars = 0, icons;

	if (scale < .12f)
	{
		scale = .12f;
	}
	if (ic < 6.f)
	{
		ic = 6.f;
	}

	/* the own row: red band with a bright left edge (mockup) */
	if (score->client == cg.snap->ps.clientNum)
	{
		CG_FillRect(x + 1.f, y, w - 2.f, h, WM_VgFade(vg_lookRedFill, fade));
		CG_FillRect(x + 1.f, y, 1.5f, h, WM_VgFade(vg_lookRed, fade));
	}
	CG_VgLook_Line(x + 1.f, y + h - .5f, w - 2.f);

	/* class and rank: only for the own team, spectators and the
	 * intermission (the stock rule, multiview merges included) */
	if (cg.snap->ps.persistant[PERS_TEAM] == ci->team || cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR ||
	    cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR || cg.snap->ps.pm_type == PM_INTERMISSION
#ifdef FEATURE_MULTIVIEW
	    || CG_mvMergedClientLocate(score->client)
#endif
	    )
	{
		trap_R_SetColor(WM_VgFade(colorWhite, fade));
		CG_DrawPic(c->icons, y + (h - ic) * .5f, ic, ic, cgs.media.skillPics[SkillNumForClass(ci->cls)]);
		if (ci->rank > 0)
		{
			CG_DrawPic(c->icons + ic + 2.f, y + (h - ic) * .5f, ic, ic, rankicons[ci->rank][ci->team == TEAM_AXIS ? 1 : 0][0].shader);
		}
		trap_R_SetColor(NULL);
	}

	/* flag, auth and status icons (the stock helpers draw 10-14 unit
	 * icons relative to a text baseline, y - 9 / y - 11) */
	if (WM_DrawClientScore_Flag(nx, base, fade, ci, score, &maxchars))
	{
		nx += 15.f;
	}
	if (WM_DrawClientScore_Authenticated((int)nx, (int)base, ci, fade))
	{
		nx += 12.f;
	}
	icons = WM_DrawClientScore_PlayerIcons((int)nx, (int)base, ci, score);
	nx   += icons * 12.f;

	/* name (shrinks / cuts before the first number column), then the
	 * medals right after it as before. v0.25.0-dev2: the medals are
	 * icons (WM_VgDrawMedals) and their room is kept free first, so a
	 * long name shrinks instead of pushing them out; the name keeps at
	 * least 55 % of the column (very long names and many medals: the
	 * last medals are left out, never the name). */
	{
		float colEnd = c->nameEnd;
		float avail  = colEnd - nx;
		float medalS = ic;
		float medalW = WM_VgMedalsWidth(ci, medalS);
		float nameMax;

		nameMax = avail - (medalW > 0.f ? medalW + 6.f : 0.f);
		if (nameMax < avail * .55f)
		{
			nameMax = avail * .55f;
		}
		nameW = CG_VgLook_Text(nx, base, ci->name, scale, WM_VgFade(vg_lookText, fade), ITEM_ALIGN_LEFT, nameMax, 0.f, &cgs.media.limboFont1);
		if (medalW > 0.f)
		{
			WM_VgDrawMedals(nx + nameW + 6.f, y + (h - medalS) * .5f, medalS, colEnd, ci, fade);
		}
	}

	if (c->tags)
	{
		CG_VgLook_Text(c->tags, base, va("%i", CG_VgDT_Collected(score->client)), scale, WM_VgFade(vg_lookBot, fade),
		               ITEM_ALIGN_RIGHT, 0.f, 0.f, &cgs.media.limboFont2);
	}
	if (c->bpN > 0)
	{
		/* Game mode Blueprint ("vgbps", map totals). */
		int  built, hauled, sab, rs;
		char txt[16];

		CG_VG_BP_ScoreOf(score->client, &built, &hauled, &sab, &rs);
		if (c->bpN == 3)
		{
			CG_VGBpCore_BuiltText(built, txt, sizeof(txt));
			CG_VgLook_Text(c->bp[0], base, txt, scale, WM_VgFade(vg_lookBot, fade), ITEM_ALIGN_RIGHT, 0.f, 0.f, &cgs.media.limboFont2);
			CG_VgLook_Text(c->bp[1], base, va("%i", hauled), scale, WM_VgFade(vg_lookText, fade), ITEM_ALIGN_RIGHT, 0.f, 0.f,
			               &cgs.media.limboFont2);
			CG_VgLook_Text(c->bp[2], base, va("%i", sab), scale, WM_VgFade(vg_lookText, fade), ITEM_ALIGN_RIGHT, 0.f, 0.f,
			               &cgs.media.limboFont2);
		}
		else
		{
			CG_VgLook_Text(c->bp[0], base, va("%i", rs), scale, WM_VgFade(vg_lookBot, fade), ITEM_ALIGN_RIGHT, 0.f, 0.f,
			               &cgs.media.limboFont2);
		}
	}
	WM_DrawClientScore_Score((int)c->score, (int)base, scale, scale, score);
	WM_DrawClientScore_Ping((int)c->ping, (int)base, scale, scale, score);
	if (c->lives)
	{
		WM_DrawClientScore_LivesLeft((int)c->lives, (int)base, scale, scale, score, livesleft);
	}
}

/**
 * @brief One team card: header, column heads, rows. Returns nothing;
 * rows that do not fit are left out (the card height is chosen so that
 * they fit, see CG_VgScoreboard_DrawTeams).
 */
static void WM_VgTeamCard(float x, float y, float w, float h, team_t team, float rowH, qboolean livesleft, float fade)
{
	const float *tc   = team == TEAM_AXIS ? vg_lookAxis : vg_lookAllies;
	float       *muted = WM_VgFade(vg_lookMuted, fade);
	const char  *sub, *big;
	vg_sbCols_t c;
	float       ry, hy;
	int         i, n = cg.teamPlayers[team];

	CG_VgLook_Panel(x, y, w, h, WM_VgFade(tc, fade));

	/* --- header: name, players + detail, team score --- */
	CG_VgLook_Text(x + 11.f, y + 20.f, team == TEAM_AXIS ? CG_TranslateString("AXIS") : CG_TranslateString("ALLIES"), .3f,
	               WM_VgFade(tc, fade), ITEM_ALIGN_LEFT, w * .55f, 2.f, &cgs.media.limboFont1);
	sub = va("%d %s", n, n == 1 ? CG_TranslateString("PLAYER") : CG_TranslateString("PLAYERS"));
	big = va("%d", cg.teamScores[team - 1]);
	if (cg_gameType.integer == GT_WOLF_LMS)
	{
		if ((team_t)cg.teamFirstBlood == team)
		{
			sub = va("%s  ·  ^3%s", sub, CG_TranslateString("FIRST BLOOD"));
		}
	}
#ifdef FEATURE_RATING
	else if (cgs.skillRating && cg_scoreboard.integer == SCOREBOARD_SR)
	{
		/* skill rating view: the win probability is the big number, the
		 * map bias goes to the detail line */
		big = va("%.1f%%", team == TEAM_AXIS ? (double)cg.axisProb : (double)cg.alliesProb);
		if (cgs.mapProb != 0.f)
		{
			sub = va("%s  ·  %s %s", sub, __("MAP BIAS"), CG_FormatMapBias(cgs.mapProb, team));
		}
	}
#endif
#ifdef FEATURE_PRESTIGE
	else if (cgs.prestige && cg_scoreboard.integer == SCOREBOARD_PR)
	{
		sub = va("%s  ·  %s", sub, __("PRESTIGE"));
	}
#endif
	else
	{
		sub = va("%s  ·  %s %.0f±%.0fms", sub, __("AVG PING"), (double)cg.teamPingMean[team], (double)cg.teamPingSd[team]);
	}
	CG_VgLook_Text(x + 11.f, y + 32.f, sub, .12f, muted, ITEM_ALIGN_LEFT, w * .65f, .8f, &cgs.media.limboFont2);
	CG_VgLook_Text(x + w - 11.f, y + 31.f, big, .42f, WM_VgFade(tc, fade), ITEM_ALIGN_RIGHT, w * .3f, 0.f, &cgs.media.limboFont2);
	CG_VgLook_Line(x + 1.f, y + VG_SB_TEAMHEAD_H, w - 2.f);

	/* --- column heads --- */
	WM_VgColumns(x, w, livesleft, &c);
	hy = y + VG_SB_TEAMHEAD_H + 9.5f;
	CG_VgLook_Label(c.name, hy, CG_TranslateString("Name"), .09f, muted, ITEM_ALIGN_LEFT);
	if (c.tags)
	{
		/* VanguardMod v0.15.0 dog tag column (fun mode) */
		CG_VgLook_Label(c.tags, hy, __("Tags"), .09f, muted, ITEM_ALIGN_RIGHT);
	}
	/* VanguardMod game mode Blueprint: built stages, hauled salvage,
	 * sabotages; or the round score alone on a narrow card. */
	if (c.bpN == 3)
	{
		CG_VgLook_Label(c.bp[0], hy, __("BLT"), .09f, muted, ITEM_ALIGN_RIGHT);
		CG_VgLook_Label(c.bp[1], hy, __("HAUL"), .09f, muted, ITEM_ALIGN_RIGHT);
		CG_VgLook_Label(c.bp[2], hy, __("SAB"), .09f, muted, ITEM_ALIGN_RIGHT);
	}
	else if (c.bpN == 1)
	{
		CG_VgLook_Label(c.bp[0], hy, __("BP"), .09f, muted, ITEM_ALIGN_RIGHT);
	}
	if (cgs.gametype == GT_WOLF_LMS)
	{
		CG_VgLook_Label(c.score, hy, CG_TranslateString("Score"), .09f, muted, ITEM_ALIGN_RIGHT);
	}
#ifdef FEATURE_RATING
	else if (cgs.skillRating && cg_scoreboard.integer == SCOREBOARD_SR)
	{
		CG_VgLook_Label(c.score, hy, "SR", .09f, muted, ITEM_ALIGN_RIGHT);
	}
#endif
#ifdef FEATURE_PRESTIGE
	else if (cgs.prestige && cg_scoreboard.integer == SCOREBOARD_PR)
	{
		CG_DrawPic(c.score - 9.f, hy - 7.5f, 9.f, 9.f, cgs.media.prestigePics[0]);
	}
#endif
	else
	{
		CG_VgLook_Label(c.score, hy, CG_TranslateString("XP"), .09f, muted, ITEM_ALIGN_RIGHT);
	}
	CG_VgLook_Label(c.ping, hy, CG_TranslateString("Ping"), .09f, muted, ITEM_ALIGN_RIGHT);
	if (c.lives)
	{
		CG_DrawPicST(c.lives - 10.f, hy - 8.f, 10.f, 10.f, 0.f, 0.f, 0.5f, 1.f, team == TEAM_ALLIES ? cgs.media.hudAlliedHelmet : cgs.media.hudAxisHelmet);
	}
	CG_VgLook_Line(x + 1.f, y + VG_SB_TEAMHEAD_H + VG_SB_COLHEAD_H, w - 2.f);

	/* --- rows (in the score order of cg.scores, as before) --- */
	ry = y + VG_SB_TEAMHEAD_H + VG_SB_COLHEAD_H;
	for (i = 0; i < cg.numScores; i++)
	{
		if (cgs.clientinfo[cg.scores[i].client].team != team)
		{
			continue;
		}
		if (ry + rowH > y + h + .5f)
		{
			break;
		}
		WM_VgPlayerRow(ry, rowH, &c, x, w, &cg.scores[i], fade, livesleft);
		ry += rowH;
	}
	/* the empty rows of the mockup: faint separators down to the end */
	while (ry + rowH <= y + h + .5f)
	{
		CG_VgLook_Line(x + 1.f, ry + rowH - .5f, w - 2.f);
		ry += rowH;
	}
}

/**
 * @brief The spectator footer: names (shoutcasters and connecting
 * players marked, ping after the name), legend on the right.
 */
static void WM_VgSpectators(float x, float y, float w, float fade)
{
	char       line[1024];
	const char *legend;
	float      lw;
	int        i, n = 0;

	CG_VgLook_Panel(x, y, w, VG_SB_FOOT_H, NULL);
	lw = CG_VgLook_Label(x + 11.f, y + 16.f, CG_TranslateString("SPECTATORS"), .1f, WM_VgFade(vg_lookMuted, fade), ITEM_ALIGN_LEFT);

	line[0] = '\0';
	for (i = 0; i < cg.numScores; i++)
	{
		clientInfo_t *ci = &cgs.clientinfo[cg.scores[i].client];

		if (ci->team != TEAM_SPECTATOR)
		{
			continue;
		}
		Q_strcat(line, sizeof(line), va("%s%s^7", n ? "^9  ·  ^7" : "", ci->name));
		if (cg.scores[i].ping == -1)
		{
			Q_strcat(line, sizeof(line), va(" ^3(%s)", CG_TranslateString("CONNECTING")));
		}
		else
		{
			if (ci->shoutcaster)
			{
				Q_strcat(line, sizeof(line), va(" ^3(%s)", __("SHOUTCASTER")));
			}
			Q_strcat(line, sizeof(line), va(" ^9%ims", cg.scores[i].ping));
		}
		n++;
	}

	/* legend (mockup): what the columns mean; BOT in its colour */
	legend = va("%s  ·  %s  ·  %s  ·  ^3BOT^9 = %s", __("class icon"), CG_TranslateString("XP"), CG_TranslateString("Ping"), __("Omni-bot"));
	lw     = x + 11.f + lw + 12.f;
	CG_VgLook_Text(lw, y + 16.5f, n ? line : __("none"), .15f, WM_VgFade(vg_lookText, fade), ITEM_ALIGN_LEFT,
	               x + w * .64f - lw, 0.f, &cgs.media.limboFont2);
	CG_VgLook_Text(x + w - 11.f, y + 16.5f, legend, .13f, WM_VgFade(vg_lookMuted, fade), ITEM_ALIGN_RIGHT, w * .33f, 0.f, &cgs.media.limboFont2);
}

/**
 * @brief Row height for the bigger team in a card of height cardH.
 */
static float WM_VgRowHeight(float cardH)
{
	int   rows = cg.teamPlayers[TEAM_AXIS] > cg.teamPlayers[TEAM_ALLIES] ? cg.teamPlayers[TEAM_AXIS] : cg.teamPlayers[TEAM_ALLIES];
	float rowH = (cardH - VG_SB_TEAMHEAD_H - VG_SB_COLHEAD_H) / (rows > VG_SB_MINROWS ? rows : VG_SB_MINROWS);

	return rowH > VG_SB_ROW_H ? VG_SB_ROW_H : (rowH < VG_SB_ROW_MIN ? VG_SB_ROW_MIN : rowH);
}

void CG_VgScoreboard_DrawTeams(float x, float y, float w, float h, float fade)
{
	qboolean livesleft = WM_VgLivesLeft();
	float    cw        = (w - VG_SB_GAP) * .5f;
	float    rowH;

	WM_VgCountTeams();
	rowH = WM_VgRowHeight(h);
	/* the cards end after the last row that fits (no half rows) */
	h = VG_SB_TEAMHEAD_H + VG_SB_COLHEAD_H + rowH * (int)((h - VG_SB_TEAMHEAD_H - VG_SB_COLHEAD_H) / rowH + .01f);
	WM_VgTeamCard(x, y, cw, h, TEAM_AXIS, rowH, livesleft, fade);
	WM_VgTeamCard(x + cw + VG_SB_GAP, y, cw, h, TEAM_ALLIES, rowH, livesleft, fade);
	CG_VgLook_Label(x + w * .5f, y + 26.f, __("VS"), .13f, WM_VgFade(vg_lookDim, fade), ITEM_ALIGN_CENTER);
}

/**
 * @brief Draw the in-game scoreboard (+scores, and the player list of
 * the debriefing, cgs.dbMode 0).
 * @return qfalse when nothing was drawn (the HUD is drawn instead)
 */
qboolean CG_DrawScoreboard(void)
{
	float fade, x, w, rowsH, footY;
	int   rows;

	// don't draw anything if the menu or console is up
	if (cg_paused.integer)
	{
		return qfalse;
	}

	// don't draw scoreboard during death while warmup up
	// also for pesky scoreboards in demos
	if ((cg.warmup || (cg.demoPlayback && cg.snap->ps.pm_type != PM_INTERMISSION)) && !cg.showScores)
	{
		return qfalse;
	}

	if (cg.showScores || cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{
		fade = 1.0f;
	}
	else
	{
		float *fadeColor = CG_FadeColor(cg.scoreFadeTime, FADE_TIME);

		if (!fadeColor)
		{
			return qfalse;
		}
		fade = fadeColor[3];
	}

	/* VanguardMod: during the intermission the redesigned debriefing
	 * draws the team cards into its own content area (and the winner in
	 * its top bar), see CG_Debriefing_Draw. */
	if (cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{
		float cx, cy, cw, ch;

		CG_VgDebriefing_ContentRect(&cx, &cy, &cw, &ch);
		CG_VgScoreboard_DrawIntermission(cx, cy, cw, ch, fade);
		return qtrue;
	}

	// keep drawing crossair
	CG_DrawCrosshair(&CG_GetActiveHUD()->crosshair);

	/* the mockup's content width, centred; narrower screens (4:3) use
	 * all but a small margin */
	w = Ccg_WideX(SCREEN_WIDTH) - 28.f;
	if (w > VG_SB_MAXW)
	{
		w = VG_SB_MAXW;
	}
	x = (Ccg_WideX(SCREEN_WIDTH) - w) * .5f;

	WM_VgHeader(x, VG_SB_HEAD_Y, w, fade);

	/* team cards: the mockup height (8 rows), taller when a team has
	 * more players, down to the footer's lowest position */
	WM_VgCountTeams();
	rows  = cg.teamPlayers[TEAM_AXIS] > cg.teamPlayers[TEAM_ALLIES] ? cg.teamPlayers[TEAM_AXIS] : cg.teamPlayers[TEAM_ALLIES];
	rowsH = (rows > VG_SB_MINROWS ? rows : VG_SB_MINROWS) * VG_SB_ROW_H;
	footY = VG_SB_TEAMS_Y + VG_SB_TEAMHEAD_H + VG_SB_COLHEAD_H + rowsH + 20.f;
	if (footY > 420.f)
	{
		footY = 420.f;
	}
	CG_VgScoreboard_DrawTeams(x, VG_SB_TEAMS_Y, w, footY - 20.f - VG_SB_TEAMS_Y, fade);
	WM_VgSpectators(x, footY, w, fade);

#if defined(FEATURE_RATING) || defined(FEATURE_PRESTIGE)
	/* the double-TAB hint of the stock scoreboard, under the footer.
	 * Written with __() (same lookup as CG_TranslateString) so the
	 * extractor puts the strings into vanguard.pot: the upstream German
	 * catalogue has them empty, the hint showed English in German
	 * (listed in assets/locale/upstream_overrides.txt). */
	if (cgs.gamestate != GS_INTERMISSION &&
	    (
#if defined(FEATURE_RATING)
			cgs.skillRating
#endif
#if defined(FEATURE_RATING) && defined(FEATURE_PRESTIGE)
			||
#endif
#if defined(FEATURE_PRESTIGE)
			cgs.prestige
#endif
	    ))
	{
		const char *s2 = Binding_FromName("+scores"), *s3;

		if (!Q_stricmp(s2, "(+scores)"))
		{
			s2 = "TAB";
		}
#ifdef FEATURE_RATING
		if (cgs.skillRating && cg_scoreboard.integer == SCOREBOARD_SR) // Skill Rating
		{
			s3 = __("Skill Rating view");
		}
		else
#endif
#ifdef FEATURE_PRESTIGE
		if (cgs.prestige && cg_scoreboard.integer == SCOREBOARD_PR)
		{
			s3 = __("Prestige view");
		}
		else
#endif
		{
			s3 = __("XP view");
		}
		CG_VgLook_Text(Ccg_WideX(SCREEN_WIDTH) * .5f, footY + VG_SB_FOOT_H + 14.f,
		               va(__("%s - Press double-%s quickly to switch scoreboard"), s3, s2), .14f,
		               WM_VgFade(vg_lookMuted, fade), ITEM_ALIGN_CENTER, w, 0.f, &cgs.media.limboFont2);
	}
#endif

	return qtrue;
}

void CG_VgScoreboard_DrawIntermission(float x, float y, float w, float h, float fade)
{
	/* the stopwatch line keeps its place above the team cards */
	if (cgs.gametype == GT_WOLF_STOPWATCH)
	{
		float y2 = WM_DrawInfoLine(x, y, w, fade);

		h -= y2 - y;
		y  = y2;
	}
	CG_VgScoreboard_DrawTeams(x, y, w, h, fade);
}
