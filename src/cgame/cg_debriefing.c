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
 * @file cg_debriefing.c
 */

#include "cg_local.h"
#include "cg_vg_look.h"   /* VanguardMod: look of the redesigned debriefing (stage 3) */
#include "cg_vg_mode.h"  /* VanguardMod: CG_VG_Mode_MapTied - tie headline of round modes (backlog fix batch 1) */

/* VanguardMod menu/UI redesign stage 3: the stock debriefing panels keep
 * their 640x480 layout, but the whole block moves - right of the new
 * PANELS rail (wide screens) and down below the new top bar. Every place
 * that used CG_VgDb_OffX() to centre the block now uses CG_VgDb_OffX(),
 * every hard-coded y of the panels gets vg_dbDY (set once in
 * CG_ChatPanel_Setup, like the stock x shift). See the VanguardMod
 * section at the end of this file. */
float CG_VgDb_OffX(void);
qboolean CG_VgDb_Wide(void);
void CG_VgDb_AwardCards(panel_button_t *button);
void CG_VgDb_RailButton_Draw(panel_button_t *button);
static void CG_VgDb_ShiftY(panel_button_t **buttons);
static void CG_VgDb_Layout(void);
static void CG_VgDb_TopBar(void);
static float vg_dbDY;

team_t CG_Debriefing_FindWinningTeam(void);
team_t CG_Debriefing_FindOveralWinningTeam(void);
team_t CG_Debriefing_FindWinningTeamForPos(int pos);

int QDECL CG_SortPlayersByXP(const void *a, const void *b);

static panel_button_text_t debriefPlayerHeadingSmallerFont =
{
	0.2f,                  0.2f,
	{ 0.6f,                0.6f,0.6f,    1.f },
	0,                     0,
	&cgs.media.limboFont2,
};

#define DB_RANK_X           213 + 4
#define DB_NAME_X           DB_RANK_X + 28
#define DB_TIME_X           DB_NAME_X + 136
#define DB_KILLS_X          DB_TIME_X + 30
#define DB_KILL_ASSISTS_X   DB_KILLS_X + 24
#define DB_DEATHS_X         DB_KILL_ASSISTS_X + 24
#define DB_GIBS_X           DB_DEATHS_X + 24
#define DB_SELFKILLS_X      DB_GIBS_X + 24
#define DB_TEAMKILLS_X      DB_SELFKILLS_X + 24
#define DB_TEAMGIBS_X       DB_TEAMKILLS_X + 24
#define DB_XP_X             DB_TEAMGIBS_X + 24
#define DH_HEADING_Y        60

#define DB_CHAT_PANEL_X 10.f
#define DB_CHAT_PANEL_Y (SCREEN_HEIGHT - 122.f)
#define DB_CHAT_PANEL_WIDTH 492.f
#define DB_CHAT_PANEL_HEIGHT 112.f

#define DB_BUTTONS_PANEL_X (DB_CHAT_PANEL_X + DB_CHAT_PANEL_WIDTH + 4.f)
#define DB_BUTTONS_PANEL_Y DB_CHAT_PANEL_Y
#define DB_BUTTONS_PANEL_Y2 DB_BUTTONS_PANEL_Y + 16.f
#define DB_BUTTONS_PANEL_WIDTH (SCREEN_WIDTH - DB_BUTTONS_PANEL_X - 10)
#define DB_BUTTONS_PANEL_HEIGHT DB_CHAT_PANEL_HEIGHT
#define DB_BUTTON_NUMBER 5
#define DB_BUTTON_WIDTH_MARGIN_X 4.f
#define DB_BUTTON_HEIGHT_MARGIN_Y 2.f
#define DB_BUTTON_WIDTH (DB_BUTTONS_PANEL_WIDTH - DB_BUTTON_WIDTH_MARGIN_X * 2.f)
#define DB_BUTTON_HEIGHT ((DB_BUTTONS_PANEL_HEIGHT - 18.f - DB_BUTTON_HEIGHT_MARGIN_Y * (DB_BUTTON_NUMBER + 1)) / DB_BUTTON_NUMBER)

/* VanguardMod (fix in v0.19.0): the weapon stats headers ("Weapon Stats",
 * "Name", "Shots", "Hits", "Kills") were painted by
 * BG_PanelButtonsRender_Text, which shows button->text as written - the
 * German STATISTIK page read "Weapon Stats". This renderer translates
 * the text first (German in assets/locale/de.po, upstream overrides). */
static void CG_Debriefing_RenderTextTr(panel_button_t *button);

/* VanguardMod (v0.25.0-dev3, German STATISTIK tab overlaps): the weapon
 * table's Shots / Hits / Kills headers sat at fixed x 78 / 118 / 148,
 * left-aligned, 40 / 30 units apart - "Schuesse" and "Treffer" are wider
 * than that and ran into each other and into "Kills". The three headers
 * now share one column layout with the numbers below them
 * (CG_VgDb_WeaponCols): every column is as wide as its translated header
 * (or four digits), right-aligned, packed against the list's right edge.
 * button->data[0] says which column a header is (0 Shots, 1 Hits,
 * 2 Kills); the rect x of these three buttons is no longer used. */
static void CG_VgDb_WeaponHeader_Draw(panel_button_t *button);

static panel_button_t debriefPlayerWeaponStatsHeader =
{
	NULL,
	"Weapon Stats",
	{ 18,                      248,0, 0 },
	{ 0,                       0,  0, 0, 0, 0, 0, 0},
	&debriefPlayerHeadingSmallerFont,// font
	NULL,                      // keyDown
	NULL,                      // keyUp
	CG_Debriefing_RenderTextTr,
	NULL,
	0
};

static panel_button_t debriefPlayerWeaponStatsNameHeader =
{
	NULL,
	"Name",
	{ 18,                      262,0, 0 },
	{ 0,                       0,  0, 0, 0, 0, 0, 0},
	&debriefPlayerHeadingSmallerFont,// font
	NULL,                      // keyDown
	NULL,                      // keyUp
	CG_Debriefing_RenderTextTr,
	NULL,
	0
};

static panel_button_t debriefPlayerWeaponStatsShotsHeader =
{
	NULL,
	"Shots",
	{ 78,                      262,0, 0 },
	{ 0,                       0,  0, 0, 0, 0, 0, 0},   /* data[0]: column (CG_VgDb_WeaponHeader_Draw) */
	&debriefPlayerHeadingSmallerFont,// font
	NULL,                      // keyDown
	NULL,                      // keyUp
	CG_VgDb_WeaponHeader_Draw,   /* VanguardMod v0.25.0-dev3: shared columns */
	NULL,
	0
};

static panel_button_t debriefPlayerWeaponStatsHitsHeader =
{
	NULL,
	"Hits",
	{ 118,                     262, 0, 0 },
	{ 1,                       0,   0, 0, 0, 0, 0, 0},   /* data[0]: column (CG_VgDb_WeaponHeader_Draw) */
	&debriefPlayerHeadingSmallerFont,// font
	NULL,                      // keyDown
	NULL,                      // keyUp
	CG_VgDb_WeaponHeader_Draw,   /* VanguardMod v0.25.0-dev3: shared columns */
	NULL,
	0
};

static panel_button_t debriefPlayerWeaponStatsKillsHeader =
{
	NULL,
	"Kills",
	{ 148,                     262,0, 0 },
	{ 2,                       0,  0, 0, 0, 0, 0, 0},   /* data[0]: column (CG_VgDb_WeaponHeader_Draw) */
	&debriefPlayerHeadingSmallerFont,// font
	NULL,                      // keyDown
	NULL,                      // keyUp
	CG_VgDb_WeaponHeader_Draw,   /* VanguardMod v0.25.0-dev3: shared columns */
	NULL,
	0
};

static panel_button_t debriefPlayerWeaponStatsList =
{
	NULL,
	NULL,
	{ 18,                               262,  168, 80 },
	{ 0,                                0,    0,   0, 0, 0, 0, 0},
	&debriefPlayerHeadingSmallerFont,   // font
	NULL,                               // keyDown
	NULL,                               // keyUp
	CG_DebriefingPlayerWeaponStats_Draw,
	NULL,
	0
};

static panel_button_t debriefPlayerWeaponStatsListScroll =
{
	NULL,
	NULL,
	{ 18 + 168,                  256,        16, 96 },
	{ 1,                         0,          0,  0, 0, 0, 0, 0},
	NULL,                        // font
	CG_Debriefing_Scrollbar_KeyDown,// keyDown
	CG_Debriefing_Scrollbar_KeyUp,// keyUp
	CG_Debriefing_Scrollbar_Draw,
	NULL,
	0
};

static panel_button_t debriefMissionTitleWindow =
{
	NULL,
	NULL,
	{ 10,                        30,  198, 326 },
	{ 0,                         0,   0,   0, 0, 0, 0, 0},
	NULL,                        // font
	NULL,                        // keyDown
	NULL,                        // keyUp
	CG_PanelButtonsRender_Window,
	NULL,
	0
};

static panel_button_t debriefMissionImage =
{
	NULL,
	NULL,
	{ 16,                      46,  186, 161 },
	{ 0,                       0,   0,   0, 0, 0, 0, 0},
	NULL,                      // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	CG_Debriefing_Mission_Draw,
	NULL,
	0
};

static panel_button_t debriefMissionMaps =
{
	NULL,
	NULL,
	{ 12,                   210,  194, 60 },
	{ 0,                    0,    0,   0, 0, 0, 0, 0},
	NULL,                   // font
	CG_Debriefing_Maps_KeyDown,// keyDown
	NULL,                   // keyUp
	CG_Debriefing_Maps_Draw,
	NULL,
	0
};

static panel_button_t debriefMissionAwardsWindow =
{
	NULL,
	_("ROLL OF HONOR"),
	{ 213,                       30, 417, 240 },
	{ ITEM_ALIGN_CENTER,         0,  0,   0, 0, 0, 0, 0},
	NULL,                        // font
	NULL,                        // keyDown
	NULL,                        // keyUp
	CG_PanelButtonsRender_Window,
	NULL,
	0
};

static panel_button_t debriefMissionAwardsList =
{
	NULL,
	NULL,
	{ 215,                    44,   413, 220 },
	{ ITEM_ALIGN_CENTER,      0,    0,   0, 0, 0, 0, 0},
	NULL,                     // font
	NULL,                     // keyDown
	NULL,                     // keyUp
	CG_VgDb_AwardCards,   /* VanguardMod stage 3: cards instead of the scrolled list */
	NULL,
	0
};

static panel_button_t debriefMissionStatsWindow =
{
	NULL,
	_("MISSION STATS"),
	{ 213,                       280 - 6,417, 70 + 12 },
	{ 0,                         0,  0,   0, 0, 0, 0, 0},
	NULL,                        // font
	NULL,                        // keyDown
	NULL,                        // keyUp
	CG_PanelButtonsRender_Window,
	NULL,
	0
};

static panel_button_t debriefMissionStatsHeaders =
{
	NULL,
	NULL,
	{ 219,                              298,   405, 16 },
	{ 0,                                0,     0,   0, 0, 0, 0, 0},
	NULL,                               // font
	NULL,                               // keyDown
	NULL,                               // keyUp
	CG_Debriefing_TeamSkillHeaders_Draw,
	NULL,
	0
};

static panel_button_t debriefMissionStatsWinner =
{
	NULL,
	NULL,
	{ 219,                         314,   405, 16 },
	{ 0,                           0,     0,   0, 0, 0, 0, 0},
	NULL,                          // font
	NULL,                          // keyDown
	NULL,                          // keyUp
	CG_Debriefing_TeamSkillXP_Draw,
	NULL,
	0
};

static panel_button_t debriefMissionStatsLoser =
{
	NULL,
	NULL,
	{ 219,                         330,   405, 16 },
	{ 1,                           0,     0,   0, 0, 0, 0, 0},
	NULL,                          // font
	NULL,                          // keyDown
	NULL,                          // keyUp
	CG_Debriefing_TeamSkillXP_Draw,
	NULL,
	0
};

static panel_button_t debriefPlayerListWindow =
{
	NULL,
	_("PLAYERS"),
	{ 213,                       30, 417, 326 },
	{ 0,                         0,  0,   0, 0, 0, 0, 0},
	NULL,                        // font
	NULL,                        // keyDown
	NULL,                        // keyUp
	CG_PanelButtonsRender_Window,
	NULL,
	0
};

static panel_button_text_t debriefPlayerListFont =
{
	0.2f,                  0.2f,
	{ 0.6f,                0.6f,0.6f,    1.f },
	0,                     0,
	&cgs.media.limboFont2,
};

static panel_button_t debriefHeadingRank =
{
	NULL,
	"Rank",
	{ DB_RANK_X,               DH_HEADING_Y,       0, 0 },
	{ 0,                       0,                  0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t debriefHeadingName =
{
	NULL,
	"Name",
	{ DB_NAME_X,               DH_HEADING_Y,       0, 0 },
	{ 0,                       0,                  0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t debriefHeadingTime =
{
	NULL,
	"Time",
	{ DB_TIME_X,               DH_HEADING_Y,       0, 0 },
	{ 0,                       0,                  0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t debriefHeadingKills =
{
	NULL,
	"Kll",
	{ DB_KILLS_X,              DH_HEADING_Y,         0, 0 },
	{ 0,                       0,                    0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t debriefHeadingKillsAssists =
{
	NULL,
	"Ast",
	{ DB_KILL_ASSISTS_X,       DH_HEADING_Y,                0, 0 },
	{ 0,                       0,                           0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t debriefHeadingDeaths =
{
	NULL,
	"Dth",
	{ DB_DEATHS_X,             DH_HEADING_Y,          0, 0 },
	{ 0,                       0,                     0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t debriefHeadingGibs =
{
	NULL,
	"Gib",
	{ DB_GIBS_X,               DH_HEADING_Y,        0, 0 },
	{ 0,                       0,                   0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t debriefHeadingSelfKills =
{
	NULL,
	"SK",
	{ DB_SELFKILLS_X,          DH_HEADING_Y,              0, 0 },
	{ 0,                       0,                         0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t debriefHeadingTeamKills =
{
	NULL,
	"TK",
	{ DB_TEAMKILLS_X,          DH_HEADING_Y,              0, 0 },
	{ 0,                       0,                         0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t debriefHeadingTeamGibs =
{
	NULL,
	"TG",
	{ DB_TEAMGIBS_X,           DH_HEADING_Y,             0, 0 },
	{ 0,                       0,                        0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t debriefHeadingXP =
{
	NULL,
	"XP",
	{ DB_XP_X,                 DH_HEADING_Y,       0, 0 },
	{ 0,                       0,                  0, 0, 0, 0, 0, 0},
	&debriefPlayerListFont,    // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	CG_DebriefingXPHeader_Draw,
	NULL,
	0
};

static panel_button_t debriefPlayerList =
{
	NULL,
	NULL,
	{ DB_RANK_X,                 DH_HEADING_Y,         SCREEN_WIDTH - 10 - 8 - 16 - DB_RANK_X - 16, 292 },
	{ 0,                         0,                    0,                                           0, 0, 0, 0, 0},
	&debriefPlayerListFont,      // font
	CG_DebriefingPlayerList_KeyDown,// keyDown
	NULL,                        // keyUp
	CG_DebriefingPlayerList_Draw,
	NULL,
	0
};

static panel_button_t debriefPlayerListScroll =
{
	NULL,
	NULL,
	{ SCREEN_WIDTH - 10 - 8 - 16,DH_HEADING_Y,                          16, 292 },
	{ 0,                         0,                                     0,  0, 0, 0, 0, 0},
	NULL,                        // font
	CG_Debriefing_Scrollbar_KeyDown,// keyDown
	CG_Debriefing_Scrollbar_KeyUp,// keyUp
	CG_Debriefing_Scrollbar_Draw,
	NULL,
	0
};

static panel_button_text_t debriefPlayerInfoFont =
{
	0.2f,                  0.2f,
	{ 0.6f,                0.6f,0.6f,    1.f },
	0,                     0,
	&cgs.media.limboFont2,
};

static panel_button_t debriefPlayerInfoWindow =
{
	NULL,
	_("PLAYER STATS"),
	{ 10,                        30, 198, 326 },
	{ 0,                         0,  0,   0, 0, 0, 0, 0},
	NULL,                        // font
	NULL,                        // keyDown
	NULL,                        // keyUp
	CG_PanelButtonsRender_Window,
	NULL,
	0
};

static panel_button_t debriefPlayerInfoName =
{
	NULL,
	NULL,
	{ 14,                         56,  0, 0 },
	{ 0,                          0,   0, 0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,       // font
	NULL,                         // keyDown
	NULL,                         // keyUp
	CG_Debriefing_PlayerName_Draw,
	NULL,
	0
};

static panel_button_t debriefPlayerInfoRank =
{
	NULL,
	NULL,
	{ 66,                         70,  0, 0 },
	{ 0,                          0,   0, 0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,       // font
	NULL,                         // keyDown
	NULL,                         // keyUp
	CG_Debriefing_PlayerRank_Draw,
	NULL,
	0
};

static panel_button_t debriefPlayerInfoMedals =
{
	NULL,
	NULL,
	{ 66,                           84,  0, 0 },
	{ 0,                            0,   0, 0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,         // font
	NULL,                           // keyDown
	NULL,                           // keyUp
	CG_Debriefing_PlayerMedals_Draw,
	NULL,
	0
};

static panel_button_t debriefPlayerInfoTime =
{
	NULL,
	NULL,
	{ 66,                         98,  0, 0 },
	{ 0,                          0,   0, 0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,       // font
	NULL,                         // keyDown
	NULL,                         // keyUp
	CG_Debriefing_PlayerTime_Draw,
	NULL,
	0
};

static panel_button_t debriefPlayerInfoXP =
{
	NULL,
	NULL,
	{ 66,                       112,  0, 0 },
	{ 0,                        0,    0, 0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,     // font
	NULL,                       // keyDown
	NULL,                       // keyUp
	CG_Debriefing_PlayerXP_Draw,
	NULL,
	0
};

#ifdef FEATURE_RATING
static panel_button_t debriefPlayerInfoSR =
{
	NULL,
	NULL,
	{ 134,                      112,   0, 0 },
	{ 0,                        0,     0, 0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,     // font
	NULL,                       // keyDown
	NULL,                       // keyUp
	CG_Debriefing_PlayerSR_Draw,
	NULL,
	0
};
#endif

static panel_button_t debriefPlayerInfoACC =
{
	NULL,
	NULL,
	{ 66,                        126,  0, 0 },
	{ 0,                         0,    0, 0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,      // font
	NULL,                        // keyDown
	NULL,                        // keyUp
	CG_Debriefing_PlayerACC_Draw,
	NULL,
	0
};

static panel_button_t debriefPlayerInfoHS =
{
	NULL,
	NULL,
	{ 134,                      126,   0, 0 },
	{ 0,                        0,     0, 0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,     // font
	NULL,                       // keyDown
	NULL,                       // keyUp
	CG_Debriefing_PlayerHS_Draw,
	NULL,
	0
};

#ifdef FEATURE_PRESTIGE
static panel_button_t debriefPlayerInfoPrestige =
{
	NULL,
	NULL,
	{ 170,                            142,   0, 0 },
	{ 0,                              0,     0, 0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,           // font
	NULL,                             // keyDown
	NULL,                             // keyUp
	CG_Debriefing_PlayerPrestige_Draw,
	NULL,
	0
};

static panel_button_t debriefPlayerPrestigeButton =
{
	NULL,
	"^3COLLECT POINT",
	{ 110,                            152,88, 16 },
	{ 0,                              0,  0,  0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,           // font
	CG_Debriefing_PrestigeButton_KeyDown,// keyDown
	NULL,                             // keyUp
	CG_Debriefing_PrestigeButton_Draw,
	NULL,
	0
};
#endif

static panel_button_t debriefPlayerInfoHitRegions =
{
	NULL,
	NULL,
	{ 146,                              170,   0, 0 },
	{ 0,                                0,     0, 0, 0, 0, 0, 0},
	&debriefPlayerInfoFont,             // font
	NULL,                               // keyDown
	NULL,                               // keyUp
	CG_Debriefing_PlayerHitRegions_Draw,
	NULL,
	0
};

#define PLAYERHEADER_SKILLS(number)           \
		static panel_button_t debriefPlayerInfoSkills ## number = {      \
			NULL,                                       \
			NULL,                                       \
			{ 24,                            136 + (number * 14), 12, 12 }, \
			{ number,                        0,                   0,  0, 0, 0, 0, 0},  \
			&debriefPlayerInfoFont,          /* font     */  \
			NULL,                            /* keyDown  */  \
			NULL,                            /* keyUp    */  \
			CG_Debriefing_PlayerSkills_Draw,            \
			NULL,                                       \
			0,                                       \
		}

PLAYERHEADER_SKILLS(0);
PLAYERHEADER_SKILLS(1);
PLAYERHEADER_SKILLS(2);
PLAYERHEADER_SKILLS(3);
PLAYERHEADER_SKILLS(4);
PLAYERHEADER_SKILLS(5);
PLAYERHEADER_SKILLS(6);

static panel_button_t *debriefPanelButtons[] =
{
	&debriefPlayerListWindow,           &debriefPlayerList,                    &debriefPlayerListScroll,
	&debriefHeadingRank,                &debriefHeadingName,
	&debriefHeadingTime,                &debriefHeadingXP,                     &debriefHeadingKills,                &debriefHeadingKillsAssists,
	&debriefHeadingDeaths,              &debriefHeadingGibs,                   &debriefHeadingSelfKills,            &debriefHeadingTeamKills, &debriefHeadingTeamGibs,
	&debriefPlayerInfoWindow,           &debriefPlayerInfoName,                &debriefPlayerInfoRank,              &debriefPlayerInfoMedals,
	&debriefPlayerInfoTime,             &debriefPlayerInfoXP,
#ifdef FEATURE_RATING
	&debriefPlayerInfoSR,
#endif
	&debriefPlayerInfoACC,              &debriefPlayerInfoHS,
	&debriefPlayerInfoSkills0,
	&debriefPlayerInfoSkills1,
	&debriefPlayerInfoSkills2,
	&debriefPlayerInfoSkills3,
	&debriefPlayerInfoSkills4,
	&debriefPlayerInfoSkills5,
	&debriefPlayerInfoSkills6,
#ifdef FEATURE_PRESTIGE
	&debriefPlayerInfoPrestige,
	&debriefPlayerPrestigeButton,
#endif
	&debriefPlayerInfoHitRegions,
	&debriefPlayerWeaponStatsHeader,    &debriefPlayerWeaponStatsNameHeader,   &debriefPlayerWeaponStatsShotsHeader,
	&debriefPlayerWeaponStatsHitsHeader,&debriefPlayerWeaponStatsKillsHeader,
	&debriefPlayerWeaponStatsList,      &debriefPlayerWeaponStatsListScroll,

	NULL
};


static panel_button_t *teamDebriefPanelButtons[] =
{
	&debriefMissionTitleWindow, &debriefMissionAwardsWindow,     &debriefMissionImage,
	&debriefMissionMaps,        &debriefMissionAwardsList,
	&debriefMissionStatsWindow, &debriefMissionStatsWinner, &debriefMissionStatsLoser,       &debriefMissionStatsHeaders,
	NULL
};

static panel_button_text_t chatPanelButtonFont =
{
	0.20f,                 0.20f,
	{ 1.f,                 1.f,              1.f,0.8f },
	0,                     ITEM_ALIGN_CENTER,
	&cgs.media.limboFont2,
};

static panel_button_t chatPanelWindow =
{
	NULL,
	"CHAT",
	{ DB_CHAT_PANEL_X,           DB_CHAT_PANEL_Y,             DB_CHAT_PANEL_WIDTH, DB_CHAT_PANEL_HEIGHT },
	{ 0,                         0,                           0,                   0, 0, 0, 0, 0        },
	NULL,                        // font
	NULL,                        // keyDown
	NULL,                        // keyUp
	CG_PanelButtonsRender_Window,
	NULL,
	0
};

static panel_button_t chatPanelText =
{
	NULL,
	NULL,
	{ DB_CHAT_PANEL_X + 4,     SCREEN_HEIGHT - 33,                   DB_CHAT_PANEL_WIDTH - 28, TEAMCHAT_INTERMISSION_CHAR_HEIGHT },
	{ 0,                       0,                                    0,                        0, 0, 0, 0, 0                     },
	NULL,                      // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	CG_Debriefing_ChatBox_Draw,
	NULL,
	0
};

static panel_button_t chatPanelQCButton =
{
	NULL,
	_("QUICK CHAT"),
	{ SCREEN_WIDTH - 10 - 60 - 4 - 60 - 4 - 80 - 4,SCREEN_HEIGHT - 30,                                    80, 16 },
	{ 0,                         0,                                                     0,  0, 0, 0, 0, 0},
	NULL,                        // font
	CG_Debriefing_QCButton_KeyDown,// keyDown
	NULL,                        // keyUp
	CG_PanelButtonsRender_Button,
	NULL,
	0
};

static panel_button_t chatPanelReadyButton =
{
	NULL,
	_("READY"),
	{ SCREEN_WIDTH - 10 - 60 - 4 - 60 - 4 - 80 - 4 - 80 - 4,SCREEN_HEIGHT - 30,                                                  80, 16 },
	{ 0,                           0,                                                                   0,  0, 0, 0, 0, 0},
	NULL,                          // font
	CG_Debriefing_ReadyButton_KeyDown,// keyDown
	NULL,                          // keyUp
	CG_Debriefing_ReadyButton_Draw,
	NULL,
	0
};

static panel_button_t chatTypeButton =
{
	NULL,
	NULL,
	{ 10 + 4,                     SCREEN_HEIGHT - 30,      80, 16 },
	{ 0,                          0,                       0,  0, 0, 0, 0, 0},
	NULL,                         // font
	CG_Debriefing_ChatButton_KeyDown,// keyDown
	NULL,                         // keyUp
	CG_Debriefing_ChatButton_Draw,
	NULL,
	0
};

static panel_button_t charPanelEditSurround =
{
	NULL,
	NULL,
	{ 10 + 4 + 80 + 4,           SCREEN_HEIGHT - 30,               232, 16 },
	{ 0,                         0,                                0,   0, 0, 0, 0, 0},
	NULL,                        // font
	NULL,                        // keyDown
	NULL,                        // keyUp
	CG_PanelButtonsRender_Button,
	NULL,
	0
};

static panel_button_t charPanelEdit =
{
	NULL,
	"chattext",
	{ 10 + 4 + 80 + 4 + 8,       SCREEN_HEIGHT - 34,             216, 16 },
	{ 0,                         0,                              0,   0, 0, 0, 0, 0},
	&chatPanelButtonFont,        // font
	NULL,                        /*BG_PanelButton_EditClick,*/ // keyDown
	NULL,                        // keyUp
	CG_Debriefing_ChatEdit_Draw,
	CG_Debriefing_ChatEditFinish,
	0
};

static panel_button_t buttonPanelWindow =
{
	NULL,
	"PANELS",
	{ DB_BUTTONS_PANEL_X,        DB_BUTTONS_PANEL_Y,              DB_BUTTONS_PANEL_WIDTH, DB_BUTTONS_PANEL_HEIGHT },
	{ 0,                         0,                               0,                      0, 0, 0, 0, 0           },
	NULL,                        // font
	NULL,                        // keyDown
	NULL,                        // keyUp
	CG_PanelButtonsRender_Window,
	NULL,
	0
};

static panel_button_t buttonsPanelScoreboard =
{
	NULL,
	_("SCOREBOARD"),
	{ DB_BUTTONS_PANEL_X + DB_BUTTON_WIDTH_MARGIN_X,DB_BUTTONS_PANEL_Y2 + DB_BUTTON_HEIGHT_MARGIN_Y,                                     DB_BUTTON_WIDTH, DB_BUTTON_HEIGHT },
	{ 0,                          0,                                                                                   0,               0, 0, 0, 0, 0    },
	NULL,                         // font
	CG_Debriefing_PanelButton_KeyDown,// keyDown
	NULL,                         // keyUp
	CG_VgDb_RailButton_Draw,   /* VanguardMod stage 3: rail entry */
	NULL,
	0
};

static panel_button_t buttonsPanelAwards =
{
	NULL,
	_("AWARDS"),
	{ DB_BUTTONS_PANEL_X + DB_BUTTON_WIDTH_MARGIN_X,DB_BUTTONS_PANEL_Y2 + DB_BUTTON_HEIGHT + DB_BUTTON_HEIGHT_MARGIN_Y * 2,                                         DB_BUTTON_WIDTH, DB_BUTTON_HEIGHT },
	{ 0,                          0,                                                                                                              0,               1, 0, 0, 0, 0    },
	NULL,                         // font
	CG_Debriefing_PanelButton_KeyDown,// keyDown
	NULL,                         // keyUp
	CG_VgDb_RailButton_Draw,   /* VanguardMod stage 3: rail entry */
	NULL,
	0
};

static panel_button_t buttonsPanelStats =
{
	NULL,
	_("STATS"),
	{ DB_BUTTONS_PANEL_X + DB_BUTTON_WIDTH_MARGIN_X,DB_BUTTONS_PANEL_Y2 + DB_BUTTON_HEIGHT * 2 + DB_BUTTON_HEIGHT_MARGIN_Y * 3,                                          DB_BUTTON_WIDTH, DB_BUTTON_HEIGHT },
	{ 0,                          0,                                                                                                                   0,               2, 0, 0, 0, 0    },
	NULL,                         // font
	CG_Debriefing_PanelButton_KeyDown,// keyDown
	NULL,                         // keyUp
	CG_VgDb_RailButton_Draw,   /* VanguardMod stage 3: rail entry */
	NULL,
	0
};

static panel_button_t buttonsPanelMapVote =
{
	NULL,
	_("MAP VOTE"),   /* VanguardMod stage 3: names the panel (mockup); the panel's own button sends the vote */
	{ DB_BUTTONS_PANEL_X + DB_BUTTON_WIDTH_MARGIN_X,DB_BUTTONS_PANEL_Y2 + DB_BUTTON_HEIGHT * 3 + DB_BUTTON_HEIGHT_MARGIN_Y * 4,                                       DB_BUTTON_WIDTH, DB_BUTTON_HEIGHT },
	{ 0,                          0,                                                                                                                0,               3, 0, 0, 0, 0    },
	NULL,                         // font
	CG_Debriefing_PanelButton_KeyDown,// keyDown
	NULL,                         // keyUp
	CG_Debriefing_VoteButton_Draw,
	NULL,
	0
};

static panel_button_t buttonsNextButton =
{
	NULL,
	_("NEXT"),
	{ DB_BUTTONS_PANEL_X + DB_BUTTON_WIDTH_MARGIN_X,DB_BUTTONS_PANEL_Y2 + DB_BUTTON_HEIGHT * 4 + DB_BUTTON_HEIGHT_MARGIN_Y * 5,                                           DB_BUTTON_WIDTH, DB_BUTTON_HEIGHT },
	{ 0,                          0,                                                                                                                    0,               0, 0, 0, 0, 0    },
	NULL,                         // font
	CG_Debriefing_NextButton_KeyDown,// keyDown
	NULL,                         // keyUp
	CG_Debriefing_NextButton_Draw,
	NULL,
	0
};

// MAPVOTE
#define DB_MAPNAME_X     15
#define DB_MAPVOTE_X     (DB_MAPNAME_X + 220)
#define DB_MAPHISTORIC_X (DB_MAPVOTE_X + 70)
#define DB_MAPVOTE_Y     (56 + 10)
#define DB_MAPVOTE_X2    (620 - 180 - 20)
#define DB_MAPVOTE_Y2    (286 + 30 - 160)

static scrollText_t descriptionScroll;

/**
 * @brief CG_MapVoteList_ToggleVote
 * @param[in] mapIndex
 */
static void CG_MapVoteList_ToggleVote(int mapIndex)
{
	if (cg.snap->ps.eFlags & EF_VOTED)
	{
		return;
	}

	if (!cgs.dbMapMultiVote)
	{
		if (cgs.dbMapVotedFor[0] == mapIndex)
		{
			cgs.dbMapVotedFor[0] = -1;
		}
		else if (cgs.dbMapVotedFor[0] == -1)
		{
			cgs.dbMapVotedFor[0] = mapIndex;
		}
	}
	else
	{
		int i;
		int emptyIndex = -1;

		for (i = 0; i < 3; i++)
		{
			if (cgs.dbMapVotedFor[i] == -1 && emptyIndex == -1)
			{
				emptyIndex = i;
				continue;
			}

			if (cgs.dbMapVotedFor[i] == mapIndex)
			{
				cgs.dbMapVotedFor[i] = -1;
				return;
			}
		}

		if (emptyIndex != -1)
		{
			cgs.dbMapVotedFor[emptyIndex] = mapIndex;
		}
	}
}

#define CHECKBOX_SIZE 10

/**
 * @brief CG_MapVoteList_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_MapVoteList_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		int pos = ((cgs.cursorY - DB_MAPVOTE_Y - vg_dbDY - 2) / 12) + cgs.dbMapVoteListOffset;   /* VanguardMod: + vg_dbDY */

		if (pos < 0 || pos >= cgs.dbNumMaps)
		{
			return qfalse;
		}

		// 2 differents way to toogle vote :
		// on selected line, click toogle the vote for the selected map
		// on checkbox selection
		if (pos == cgs.dbSelectedMap ||
		    (Ccg_WideX(cgs.cursorX) >= DB_MAPNAME_X + CG_VgDb_OffX() + 12
		     && Ccg_WideX(cgs.cursorX) <= DB_MAPNAME_X + CG_VgDb_OffX() + 12 + CHECKBOX_SIZE))
		{
			CG_MapVoteList_ToggleVote(pos);
		}
		else
		{
			fileHandle_t f;

			cgs.dbSelectedMap     = pos;
			cgs.dbSelectedMapTime = cg.time;

			// First check if the corresponding map is downloaded to prevent warning about missing levelshot
			if (trap_FS_FOpenFile(va("maps/%s.bsp", cgs.dbMaps[pos]), &f, FS_READ) > 0)
			{
				cgs.dbSelectedMapLevelShots = trap_R_RegisterShaderNoMip(va("levelshots/%s.tga", cgs.dbMaps[pos]));
			}
			else // client doesn't have the map, use default levelshot
			{
				cgs.dbSelectedMapLevelShots = trap_R_RegisterShaderNoMip("levelshots/unknownmap");
			}

			trap_FS_FCloseFile(f);

			descriptionScroll.init = 0;
			Q_strncpyz(descriptionScroll.text, cgs.dbMapDescription[pos], sizeof(descriptionScroll.text));
			descriptionScroll.length = strlen(descriptionScroll.text);
		}

		return qtrue;
	}
	return qfalse;
}

#define NEW_MAP_PLAYED_COUNT_THRESOLD 3
vec4_t clrTxtBck = { 0.6f, 0.6f, 0.6f, 1.0f };

/**
 * @brief CG_MapVoteList_Draw
 * @param[in] button
 */
void CG_MapVoteList_Draw(panel_button_t *button)
{
	int   i;
	float y = button->rect.y + 12;

	// display map number if server is configured
	// to reset XP after certain number of maps
	if (cgs.mapVoteMapY > 0)
	{
		const char *s;
		float      w;

		s = va("Map %d of %d", cgs.mapVoteMapX + 1, cgs.mapVoteMapY);
		w = CG_Text_Width_Ext(s, button->font->scalex, 0, button->font->font);
		CG_Text_Paint_Ext(DB_MAPNAME_X + 10 + CG_VgDb_OffX() + DB_MAPVOTE_X * 0.5f - w * 0.5f, DB_MAPVOTE_Y + vg_dbDY,
		                  button->font->scalex, button->font->scaley, button->font->colour,
		                  s, 0, 0, 0, button->font->font);
	}

	for (i = 0; i + cgs.dbMapVoteListOffset < cgs.dbNumMaps && i < 16; i++)
	{
		int    j       = 0;
		vec4_t *colour = &button->font->colour;

		if (strlen(cgs.dbMaps[i + cgs.dbMapVoteListOffset]) < 1)
		{
			break;
		}

		if (cgs.dbMapMinAge)
		{
			float  frac = cgs.dbMapsHistoryList[i + cgs.dbMapVoteListOffset] / (cgs.dbMapsHistoryCount / (float)cgs.dbMapMinAge);
			vec4_t color;

			// transition color from red (0%), yellow (50%), green (100%) depending of popularity
			if (frac <= 0.5f)
			{
				// red to yellow
				Vector4Set(color, 1.f, 1.f * (frac * 2.f), 0, 0.85f);
			}
			else
			{
				// yellow to green
				Vector4Set(color, 1.f / ((frac - 0.5f) * 2.f), 1.f, 0, 0.85f);
			}

			if (i + cgs.dbMapVoteListOffset == cgs.dbMapLastPlayed)
			{
				// last played map in list
				CG_Text_Paint_Ext(DB_MAPHISTORIC_X + CG_VgDb_OffX() - 30, y, button->font->scalex,
				                  button->font->scaley, colorYellow,
				                  "LAST",
				                  0, 30, 0, button->font->font);
			}
			else if (cgs.dbMapTimesPlayed[i + cgs.dbMapVoteListOffset] <= NEW_MAP_PLAYED_COUNT_THRESOLD)
			{
				// new maps or played less than defined thresold
				CG_Text_Paint_Ext(DB_MAPHISTORIC_X + CG_VgDb_OffX() - 25, y, button->font->scalex,
				                  button->font->scaley, colorCyan,
				                  "NEW",
				                  0, 30, 0, button->font->font);
			}

			// display popularity bar
			CG_FilledBar(DB_MAPHISTORIC_X + CG_VgDb_OffX(), y - 8, 60, 10, color, NULL,
			             NULL, NULL, frac, 0.f,
			             BAR_BGSPACING_X0Y0, -1);
		}

		if (cgs.dbSelectedMap == i + cgs.dbMapVoteListOffset)
		{
			float x2 = DB_MAPVOTE_X2 + CG_VgDb_OffX();
			float y2 = DB_MAPVOTE_Y + vg_dbDY + 4;   /* VanguardMod: + vg_dbDY */

			// highlight selected map line from list
			CG_FillRect(button->rect.x, y - 10, 240, 12, (vec4_t) { 1.f, 1.f, 1.f, 0.3f });

			// display the photograph image + the layout image..
			if (cgs.dbSelectedMapLevelShots)
			{
				static vec4_t acolor = { 1.0f, 1.0f, 1.0f, 1.0f };
				int           diff;

				// display the photograph image only..
				// ..and make it fade in nicely.
				diff      = cg.time - cgs.dbSelectedMapTime;
				acolor[3] = (diff > 1000) ? 1.0f : (float)diff / 1000.f;

				trap_R_SetColor(acolor);
				CG_DrawPic(x2, DB_MAPVOTE_Y2 + vg_dbDY, 190, 177.0f / 233.0f * 190, cgs.dbSelectedMapLevelShots);
				trap_R_SetColor(NULL);
			}

			// display map description
			CG_DrawVerticalScrollingString(&(rectDef_t) { x2 - 5, DB_MAPVOTE_Y2 + vg_dbDY + 10 + (177.0f / 233.0f * 190), 190, 40 },
			                               *colour, button->font->scalex, 100, 1, &descriptionScroll, button->font->font);

			CG_Text_Paint_Ext(x2, y2, button->font->scalex,
			                  button->font->scaley, *colour,
			                  va(CG_TranslateString("Last Played  : %s"),
			                     (cgs.dbMapLastPlayedList[i + cgs.dbMapVoteListOffset] == -1 ? CG_TranslateString("Never") : va(CG_TranslateString("%d maps ago"),
			                                                                                                                    cgs.dbMapLastPlayedList[i + cgs.dbMapVoteListOffset]))),
			                  0, 0, 0, button->font->font);
			y2 += 12;
			CG_Text_Paint_Ext(x2, y2, button->font->scalex,
			                  button->font->scaley, *colour,
			                  va(CG_TranslateString("Times Played : %d"), cgs.dbMapTimesPlayed[i + cgs.dbMapVoteListOffset]),
			                  0, 0, 0, button->font->font);
#ifdef FEATURE_RATING
			if (cgs.skillRating)
			{
				team_t team = cgs.dbMapBias[i + cgs.dbMapVoteListOffset] > 0.5f ? TEAM_AXIS : TEAM_ALLIES;

				y2 += 12;
				CG_Text_Paint_Ext(x2, y2, button->font->scalex,
				                  button->font->scaley, *colour,
				                  va("%s %s%s", CG_TranslateString("Map Bias     :"),
				                     cgs.dbMapBias[i + cgs.dbMapVoteListOffset] == 0.5f ? "" : (team == TEAM_AXIS) ? "^1Axis " : "^dAllies ",
				                     CG_FormatMapBias(cgs.dbMapBias[i + cgs.dbMapVoteListOffset], team)),
				                  0, 0, 0, button->font->font);
			}
#endif
			y2 += 12;
			CG_Text_Paint_Ext(x2, y2, button->font->scalex,
			                  button->font->scaley, *colour,
			                  CG_TranslateString("History :"),
			                  0, 0, 0, button->font->font);

			y2 += 4;

			CG_Text_Paint_Ext(x2, y2 + 2, button->font->scalex * 0.5f,
			                  button->font->scaley * 0.5f, *colour,
			                  va("%3d", j),
			                  0, 0, 0, button->font->font);

			x2 += 10;

			// draw history graph
			for (j = 0; j < cgs.dbMapsHistoryCount; j++)
			{
				if (x2 >= DB_MAPVOTE_X2 + CG_VgDb_OffX() + 190)
				{
					x2 = DB_MAPVOTE_X2 + CG_VgDb_OffX();

					CG_Text_Paint_Ext(x2, y2 + 6, button->font->scalex * 0.5f,
					                  button->font->scaley * 0.5f, *colour,
					                  va("%3d", j),
					                  0, 0, 0, button->font->font);
					x2 += 10;
					y2 += 3 + 1;
				}

				// highlight selected map by using different color
				CG_FillRect(x2, y2, 3, 3, cgs.dbSelectedMap == cgs.dbMapsHistory[cgs.dbMapsHistoryCount - j - 1] ? colorGreen : colorMdGrey);

				x2 += 3 + 1;
			}

			trap_R_SetColor(NULL);
		}

		// draw checkbox border
		CG_DrawRect_FixedBorder(DB_MAPNAME_X + 12 + CG_VgDb_OffX(), y - CHECKBOX_SIZE + 1, CHECKBOX_SIZE, CHECKBOX_SIZE, 2, colorMdGrey);

		// draw check box tick depending of selected maps for vote
		for (j = 0; j < 3; j++)
		{
			if (cgs.dbMapVotedFor[j] == i + cgs.dbMapVoteListOffset)
			{
				CG_DrawPic(DB_MAPNAME_X + 12 + CG_VgDb_OffX() + 2, y - CHECKBOX_SIZE + 3, CHECKBOX_SIZE - 3, CHECKBOX_SIZE - 3, cgs.media.readyShader);
				break;
			}
		}

		// draw map name in the list
		CG_Text_Paint_Ext(DB_MAPNAME_X + 12 + CG_VgDb_OffX() + CHECKBOX_SIZE + 2, y - 1, button->font->scalex,
		                  button->font->scaley, *colour,
		                  cgs.dbMapDispName[i + cgs.dbMapVoteListOffset],
		                  0, 30, 0, button->font->font);

		// show vote results once the votes have been casted
		if (cg.snap->ps.eFlags & EF_VOTED)
		{
			// add gradient color to identify three most voted maps
			for (j = 0; j < 3; j++)
			{
				if (cgs.dbSortedVotedMapsByTotal[j].totalVotes <= 0)
				{
					continue;
				}

				if (cgs.dbSortedVotedMapsByTotal[j].mapID == (i + cgs.dbMapVoteListOffset))
				{
					switch (j)
					{
					case 0: colour = &colorGreen; break;
					case 1: colour = &colorMdGreen; break;
					case 2: colour = &colorDkGreen; break;
					default: break;
					}

					break;
				}
			}

			CG_Text_Paint_Ext(DB_MAPVOTE_X + CG_VgDb_OffX() - 20, y - 1, button->font->scalex,
			                  button->font->scaley, *colour,
			                  va("%3d%% (%d)", cgs.dbMapVotesSum > 0 ? 100 * cgs.dbMapVotes[i + cgs.dbMapVoteListOffset] / cgs.dbMapVotesSum : 0,
			                     cgs.dbMapVotes[i + cgs.dbMapVoteListOffset]),
			                  0, 0, 0, button->font->font);
		}

		y += 12;
	}
}

/**
 * @brief CG_MapVote_VoteSend_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_MapVote_VoteSend_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		if (!cg.snap)
		{
			return qfalse;
		}

		if (!cgs.dbMapMultiVote)
		{
			if (cgs.dbMapVotedFor[0] != -1)
			{
				trap_SendClientCommand(va("mapvote %d", cgs.dbMapID[cgs.dbMapVotedFor[0]]));
				return qtrue;
			}
		}
		else
		{
			int      i;
			int      votedMapID[3];
			qboolean mapVoted = qfalse;

			for (i = 0; i < 3; i++)
			{
				if (cgs.dbMapVotedFor[i] != -1)
				{
					votedMapID[i] = cgs.dbMapID[cgs.dbMapVotedFor[i]];
					mapVoted      = qtrue;
				}
				else
				{
					votedMapID[i] = -1;
				}
			}

			if (mapVoted)
			{
				trap_SendClientCommand(va("mapvote %d %d %d", votedMapID[0], votedMapID[1], votedMapID[2]));

				return qtrue;
			}
		}
	}

	return qfalse;
}

/**
 * @brief CG_MapVote_VoteSend_Draw
 * @param[in] button
 */
void CG_MapVote_VoteSend_Draw(panel_button_t *button)
{
	char *text;
	int  textWidth;
	int  usedVotes = 0;
	int  maxVotes;

	if (!cg.snap)
	{
		return;
	}

	if (!cgs.dbMapMultiVote)
	{
		maxVotes  = 1;
		usedVotes = cgs.dbMapVotedFor[0] != -1;
	}
	else
	{
		int i;

		// TODO: provide a cvar for vote numbers ?
		maxVotes = 3;

		for (i = 0; i < 3; i++)
		{
			if (cgs.dbMapVotedFor[i] != -1)
			{
				usedVotes++;
			}
		}
	}

	if (!(cg.snap->ps.eFlags & EF_VOTED))
	{
		if (usedVotes)
		{
			CG_PanelButtonsRender_Button_Ext(&button->rect, button->text);
		}
	}
	else
	{
		text = "^2VOTED!";

		textWidth = CG_Text_Width_Ext(text, .20f, 0, &cgs.media.limboFont2);

		CG_Text_Paint_Ext(button->rect.x + (button->rect.w - textWidth) * 0.5,
		                  button->rect.y + button->rect.h,
		                  .20f, .20f, clrTxtBck,
		                  text,
		                  0, 0, 0, &cgs.media.limboFont2);
	}

	// draw numbers of map selected for vote
	CG_Text_Paint_Ext(button->rect.x,
	                  button->rect.y + button->rect.h + 12,
	                  .20f, .20f, clrTxtBck,
	                  va("^3%i/%i maps selected", usedVotes, maxVotes),
	                  0, 0, 0, &cgs.media.limboFont2);

	text = va("^3Participation: %3.f%% (%i/%i)",
	          (cgs.dbMapVoterCount * 100.f) / cgs.dbMapPlayerCount,
	          cgs.dbMapVoterCount, cgs.dbMapPlayerCount);

	textWidth = CG_Text_Width_Ext(text, .20f, 0, &cgs.media.limboFont2);

	CG_Text_Paint_Ext(button->rect.x + (button->rect.w - textWidth),
	                  button->rect.y + button->rect.h + 12,
	                  .20f, .20f, clrTxtBck,
	                  text,
	                  0, 0, 0, &cgs.media.limboFont2);

}

static panel_button_t mapVoteWindow =
{
	NULL,
	_("MAP VOTE"),
	{ 10,                        30, 620, 326 },
	{ 0,                         0,  0,   0, 0, 0, 0, 0},
	NULL,                        // font
	NULL,                        // keyDown
	NULL,                        // keyUp
	CG_PanelButtonsRender_Window,
	NULL,
	0
};

static panel_button_text_t mapVoteFont =
{
	0.2f,                  0.2f,
	{ 0.6f,                0.6f,0.6f,    1.f },
	0,                     0,
	&cgs.media.limboFont2,
};

static panel_button_t mapVoteHeadingName =
{
	NULL,
	"Name",
	{ DB_MAPNAME_X + 10,       DB_MAPVOTE_Y,               0, 0 },
	{ 0,                       0,                          0, 0, 0, 0, 0, 0},
	&mapVoteFont,              // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t mapVoteHeadingVotes =
{
	NULL,
	"Votes",
	{ DB_MAPVOTE_X,            DB_MAPVOTE_Y,         0, 0 },
	{ 0,                       0,                    0, 0, 0, 0, 0, 0},
	&mapVoteFont,              // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t mapVoteHeadingPopularity =
{
	NULL,
	"Popularity",
	{ DB_MAPHISTORIC_X,        DB_MAPVOTE_Y,        0, 0 },
	{ 0,                       0,                   0, 0, 0, 0, 0, 0},
	&mapVoteFont,              // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	BG_PanelButtonsRender_Text,
	NULL,
	0
};

static panel_button_t mapVoteNamesList =
{
	NULL,
	NULL,
	{ DB_MAPNAME_X + 10,DB_MAPVOTE_Y,                 250, 16 * 15 },
	{ 0,                0,                            0,   0, 0, 0, 0, 0},
	&mapVoteFont,       // font
	CG_MapVoteList_KeyDown,// keyDown
	NULL,               // keyUp
	CG_MapVoteList_Draw,
	NULL,
	0
};

static panel_button_t mapVoteNamesListScroll =
{
	NULL,
	NULL,
	{ DB_MAPVOTE_X2 - 24 - 16,   DB_MAPVOTE_Y + 2,                       16, 16 * 15 },
	{ 3,                         0,                                      0,  0, 0, 0, 0, 0},
	NULL,                        // font
	CG_Debriefing_Scrollbar_KeyDown,// keyDown
	CG_Debriefing_Scrollbar_KeyUp,// keyUp
	CG_Debriefing_Scrollbar_Draw,
	NULL,
	0
};

static panel_button_t mapVoteSend =
{
	NULL,
	"^3SEND VOTE",
	{ DB_MAPNAME_X + 10,     DB_MAPVOTE_Y + 8 + 16 * 15,        DB_MAPVOTE_X2 - 40 + 2 - 10, 16 },
	{ 0,                     0,                                 0,                           0, 0, 0, 0, 0},
	NULL,                    // font
	CG_MapVote_VoteSend_KeyDown,// keyDown
	NULL,                    // keyUp
	CG_MapVote_VoteSend_Draw,
	NULL,
	0
};

static panel_button_t mapVoteBorder1 =
{
	NULL,
	NULL,
	{ DB_MAPVOTE_X2 - 10,     DB_MAPVOTE_Y - 12,                  620 - DB_MAPVOTE_X2 + 10, DB_MAPVOTE_Y2 - DB_MAPVOTE_Y - 4 },
	{ 1,                      255,                                255,                      255, 40, 1, 0, 0                 },
	NULL,                     // font
	NULL,                     // keyDown
	NULL,                     // keyUp
	BG_PanelButtonsRender_Img,
	NULL,
	0
};

static panel_button_t mapVoteBorder2 =
{
	NULL,
	NULL,
	{ DB_MAPVOTE_X2 - 10,     DB_MAPVOTE_Y2 - 10 + 2,                  620 - DB_MAPVOTE_X2 + 10, 370 - DB_MAPVOTE_Y2 - 2 - 10 },
	{ 1,                      255,                                     255,                      255, 40, 1, 0, 0             },
	NULL,                     // font
	NULL,                     // keyDown
	NULL,                     // keyUp
	BG_PanelButtonsRender_Img,
	NULL,
	0
};

static panel_button_t mapVoteBorder3 =
{
	NULL,
	NULL,
	{ 20,                     DB_MAPVOTE_Y - 12,  DB_MAPVOTE_X2 - 40 + 2, 370 - DB_MAPVOTE_Y - 10 + 2 },
	{ 1,                      255,                255,                    255, 40, 1, 0, 0            },
	NULL,                     // font
	NULL,                     // keyDown
	NULL,                     // keyUp
	BG_PanelButtonsRender_Img,
	NULL,
	0
};
// MAPVOTE END

/**
 * @brief CG_Debriefing_ChatEdit_Draw
 * @param[in] button
 */
void CG_Debriefing_ChatEdit_Draw(panel_button_t *button)
{
	int    offset = -1;
	char   buffer[MAX_EDITFIELD + 1];
	vec4_t *color;

	trap_Cvar_VariableStringBuffer(button->text, buffer, sizeof(buffer));

	do
	{
		offset++;
		if (buffer[offset] == '\0')
		{
			break;
		}
	}
	while (CG_Text_Width_Ext(buffer + offset, button->font->scalex, 0, button->font->font) > button->rect.w);

	switch (cgs.dbChatMode)
	{
	case 0:
		color = &colorWhite;
		break;
	case 1:
		color = &colorCyan;
		break;
	case 2:
		color = &colorYellow;
		break;
	default:
		color = &button->font->colour;
		break;
	}

	CG_Text_PaintWithCursor_Ext(button->rect.x, button->rect.y + button->rect.h, button->font->scalex, *color, buffer + (button->data[2] <= offset ? button->data[2] : offset), button->data[2] <= offset ? 0 : button->data[2] - offset, trap_Key_GetOverstrikeMode() ? "_" : "|", offset ? Q_UTF8_Strlen(buffer + offset) : 0, button->font->style, button->font->font);
}

/**
 * @brief CG_Debriefing_ChatBox_Draw
 * @param[in] button
 */
void CG_Debriefing_ChatBox_Draw(panel_button_t *button)
{
	if (cgs.teamLastChatPos != cgs.teamChatPos)
	{
		vec4_t hcolor;
		/* VanguardMod v0.25.0-dev2: 8.5 instead of 9 units per line, so
		 * one more line fits under the content on 4:3 / 16:10 (see
		 * below); the .2 text and the flags still fit inside a line. */
		float  lineHeight = 8.5f;
		int    i, first;
		int    chatWidth  = button->rect.w;
		int    chatHeight = button->rect.h;

		/* VanguardMod v0.25.0-dev2 (owner report, AWARDS tab): the chat
		 * lines grow upwards from just above the bottom button row
		 * (CG_VgDb_Layout), up to 8 lines (TEAMCHAT_INTERMISSION_CHAR_
		 * HEIGHT). Since the stage 3 redesign moved the panels down under
		 * the top bar (vg_dbDY), 8 lines reach up into the content: on the
		 * AWARDS tab they covered the Allies / Axis rows of MISSION STATS,
		 * on the other tabs the lowest rows of the panels. Only as many of
		 * the NEWEST lines are drawn as fit between the content's bottom
		 * edge (CG_VgDebriefing_ContentRect, the same rect on every tab)
		 * and the button row, with 2 units of air: 5 lines on 16:9 and
		 * wider, 4 on 4:3 and 16:10 (the tab row there pushes the content
		 * 14 units lower). Older lines are not lost: the console and the
		 * next map's chat still have them. */
		{
			float cx, cy, cw, ch;
			int   fit;

			CG_VgDebriefing_ContentRect(&cx, &cy, &cw, &ch);
			fit = (int)((button->rect.y - (cy + ch) - 2.f) / lineHeight);
			if (fit < 1)
			{
				fit = 1;   /* never hide the newest line completely */
			}
			first = cgs.teamChatPos - fit;
			if (first < cgs.teamLastChatPos)
			{
				first = cgs.teamLastChatPos;
			}
		}

		for (i = cgs.teamLastChatPos; i < cgs.teamChatPos; i++)
		{
			CG_Text_Width_Ext(cgs.teamChatMsgs[i % chatHeight], 0.2f, 0, &cgs.media.limboFont2);
		}

		for (i = cgs.teamChatPos - 1; i >= first; i--)
		{
			if (cg.snap->ps.persistant[PERS_TEAM] == TEAM_AXIS)
			{
				hcolor[0] = 1;
				hcolor[1] = 0;
				hcolor[2] = 0;
			}
			else if (cg.snap->ps.persistant[PERS_TEAM] == TEAM_ALLIES)
			{
				hcolor[0] = 0;
				hcolor[1] = 0;
				hcolor[2] = 1;
			}
			else
			{
				hcolor[0] = 0;
				hcolor[1] = 1;
				hcolor[2] = 0;
			}

			hcolor[3] = 0.33f;

			trap_R_SetColor(hcolor);
			CG_DrawPic(button->rect.x, button->rect.y - (cgs.teamChatPos - i) * lineHeight, chatWidth, lineHeight, cgs.media.teamStatusBar);

			trap_R_SetColor(NULL);

			if (cgs.teamChatMsgTeams[i % chatHeight] == TEAM_AXIS)
			{
				CG_DrawPic(button->rect.x, button->rect.y - (cgs.teamChatPos - i - 1) * lineHeight - 8, 12, 10, cgs.media.axisFlag);
			}
			else if (cgs.teamChatMsgTeams[i % chatHeight] == TEAM_ALLIES)
			{
				CG_DrawPic(button->rect.x, button->rect.y - (cgs.teamChatPos - i - 1) * lineHeight - 8, 12, 10, cgs.media.alliedFlag);
			}

			CG_Text_Paint_Ext(button->rect.x + 12, button->rect.y - (cgs.teamChatPos - i - 1) * lineHeight, 0.2f, 0.2f, colorWhite, cgs.teamChatMsgs[i % chatHeight], 0, 0, 0, &cgs.media.limboFont2);
		}
	}
}

static panel_button_t *chatPanelButtons[] =
{
	&chatPanelWindow,       &chatPanelText,
	/*&chatPanelNextButton,   &chatPanelVoteButton, &chatPanelVoteNowButton,*/
	&chatPanelQCButton,     &chatTypeButton,&chatPanelReadyButton,
	&charPanelEditSurround, &charPanelEdit,
	NULL
};

static panel_button_t *buttonsPanel[] =
{
	&buttonPanelWindow,
	&buttonsPanelScoreboard,&buttonsPanelAwards,  &buttonsPanelStats, &buttonsPanelMapVote, &buttonsNextButton,
	NULL
};

static panel_button_t *mapVoteButtons[] =
{
	&mapVoteWindow,    &mapVoteHeadingName, &mapVoteHeadingVotes, &mapVoteHeadingPopularity,
	&mapVoteBorder1,         &mapVoteBorder2,   &mapVoteBorder3,
	&mapVoteNamesListScroll, &mapVoteNamesList, &mapVoteSend,
	NULL
};

/**
 * @brief CG_ChatPanel_Setup
 */
void CG_ChatPanel_Setup(void)
{
	BG_PanelButtonsSetup(buttonsPanel);
	BG_PanelButtonsSetup(chatPanelButtons);
	BG_PanelButtonsSetup(teamDebriefPanelButtons);
	BG_PanelButtonsSetup(debriefPanelButtons);
	// MAPVOTE TODO: only active for gametype 6 ?
	BG_PanelButtonsSetup(mapVoteButtons);

	/* VanguardMod stage 3: the content panels move as one block (x right
	 * of the rail or centred, y below the top bar), see CG_VgDb_OffX.
	 * The rail (buttonsPanel) and the bottom row (chatPanelButtons) get
	 * their rects every frame in CG_VgDb_Layout instead. The stock
	 * debriefTitleWindow, which sat in several lists and needed a
	 * correction here, is gone (the top bar shows the winner). */
	vg_dbDY = CG_VgDb_Wide() ? 36.f : 50.f;
	C_PanelButtonsSetup(teamDebriefPanelButtons, CG_VgDb_OffX());
	C_PanelButtonsSetup(debriefPanelButtons, CG_VgDb_OffX());
	C_PanelButtonsSetup(mapVoteButtons, CG_VgDb_OffX());
	CG_VgDb_ShiftY(teamDebriefPanelButtons);
	CG_VgDb_ShiftY(debriefPanelButtons);
	CG_VgDb_ShiftY(mapVoteButtons);
}

/**
 * @brief CG_Debriefing_Startup
 */
void CG_Debriefing_Startup(void)
{
	const char *s, *buf;

	cgs.dbShowing                   = qtrue;
	cgs.dbAccuraciesReceived        = qfalse;
	cgs.dbWeaponStatsReceived       = qfalse;
	cgs.dbPlayerKillsDeathsReceived = qfalse;
	cgs.dbPlayerTimeReceived        = qfalse;
#ifdef FEATURE_RATING
	cgs.dbSkillRatingReceived = qfalse;
#endif
#ifdef FEATURE_PRESTIGE
	cgs.dbPrestigeReceived = qfalse;
#endif
	cgs.dbLastScoreReceived = qfalse;

	cgs.dbLastRequestTime = 0;
	cgs.dbSelectedClient  = cg.clientNum;

	// mapvote
	cgs.dbSelectedMap           = -1;
	cgs.dbSelectedMapLevelShots = 0;
	cgs.dbMapLastPlayed         = -1;
	cgs.dbMapListReceived       = qfalse;
	cgs.dbMapHistoryReceived    = qfalse;
	cgs.dbVoteTallyReceived     = qfalse;
	cgs.dbMapVotedFor[0]        = -1;
	cgs.dbMapVotedFor[1]        = -1;
	cgs.dbMapVotedFor[2]        = -1;
	cgs.dbMapVoterCount         = -1;
	cgs.dbMapPlayerCount        = -1;

	cgs.dbAwardsParsed = qfalse;

	// display results first
	cgs.dbMode = 0;

	s   = CG_ConfigString(CS_MULTI_MAPWINNER);
	buf = Info_ValueForKey(s, "w");

	trap_Cvar_Set("chattext", "");

	if (Q_atoi(buf) != -1)
	{
		if (Q_atoi(buf))
		{
			trap_S_StartLocalSound(trap_S_RegisterSound("sound/music/allies_win.wav", qfalse), CHAN_LOCAL_SOUND);
		}
		else
		{
			trap_S_StartLocalSound(trap_S_RegisterSound("sound/music/axis_win.wav", qfalse), CHAN_LOCAL_SOUND);
		}
	}

	if (cgs.clientinfo[cg.clientNum].shoutcaster)
	{
		CG_ToggleShoutcasterMode(0);
	}
}

/**
 * @brief CG_Debriefing_Shutdown
 */
void CG_Debriefing_Shutdown(void)
{
	cgs.dbShowing = qfalse;

	if (!cg.demoPlayback)
	{
		if (cgs.clientinfo[cg.clientNum].shoutcaster)
		{
			CG_ToggleShoutcasterMode(1);
		}
		else
		{
			trap_Key_SetCatcher(trap_Key_GetCatcher() & ~KEYCATCH_CGAME);
		}
	}
}

/**
 * @brief CG_Debriefing_InfoRequests
 *
 * @note debriefing server commands are parsed in CG_ServerCommand() - CG_Debriefing_ServerCommand() has been removed
 */
void CG_Debriefing_InfoRequests(void)
{
	if (cgs.dbLastRequestTime && (cg.time - cgs.dbLastRequestTime) < 1000)
	{
		return;
	}
	cgs.dbLastRequestTime = cg.time;

	if (!cgs.dbMapListReceived && cgs.gametype == GT_WOLF_MAPVOTE)
	{
		trap_SendClientCommand("immaplist");
		return;
	}

	if (!cgs.dbMapHistoryReceived && cgs.gametype == GT_WOLF_MAPVOTE)
	{
		trap_SendClientCommand("immaphistory");
		return;
	}

	if (!cgs.dbVoteTallyReceived && cgs.gametype == GT_WOLF_MAPVOTE)
	{
		trap_SendClientCommand("imvotetally");
		return;
	}

	if (!cgs.dbPlayerTimeReceived)
	{
		trap_SendClientCommand("impt");
		return;
	}

#ifdef FEATURE_RATING
	if (!cgs.dbSkillRatingReceived && cgs.skillRating)
	{
		trap_SendClientCommand("imsr");
		return;
	}
#endif

#ifdef FEATURE_PRESTIGE
	if (!cgs.dbPrestigeReceived && cgs.prestige)
	{
		trap_SendClientCommand("impr");
		return;
	}
#endif

	if (!cgs.dbPlayerKillsDeathsReceived)
	{
		trap_SendClientCommand("impkd");
		return;
	}

	if (!cgs.dbAccuraciesReceived)
	{
		trap_SendClientCommand("imwa");
		return;
	}

	if (!cgs.dbWeaponStatsReceived)
	{
		trap_SendClientCommand(va("imws %i", cgs.dbSelectedClient));
		return;
	}

	// if nothing else is pending, ask for scores
	if (!cgs.dbLastScoreReceived)
	{
		trap_SendClientCommand("score");
	}
}

/**
 * @brief CG_Debriefing_Draw
 * @return
 */
qboolean CG_Debriefing_Draw(void)
{
	int i;

	if (!cgs.dbShowing)
	{
		CG_Debriefing_Startup();
	}

	CG_Debriefing_InfoRequests();

	if (trap_Key_GetCatcher() & KEYCATCH_UI)
	{
		return qtrue;
	}

	if (!trap_Key_GetCatcher())
	{
		trap_Key_SetCatcher(KEYCATCH_CGAME);
	}

	// build award list asap to avoid empty name if awarded players disconnect early
	if (!cgs.dbAwardsParsed)
	{
		CG_Debriefing_ParseAwards();
	}

	/* VanguardMod stage 3: rail / bottom row rects, backdrop and top bar
	 * of the redesigned debriefing, under the panels */
	CG_VgDb_Layout();
	CG_VgDb_TopBar();

	switch (cgs.dbMode)
	{
	case 0: // player list
		CG_DrawScoreboard();
		break;
	case 1: // awards
		BG_PanelButtonsRender(teamDebriefPanelButtons);
		break;
	case 2: // campaign
		for (i = 0 ; i < cgs.maxclients; i++)
		{
			cgs.dbSortedClients[i] = i;
		}

		qsort(cgs.dbSortedClients, cgs.maxclients, sizeof(int), CG_SortPlayersByXP);

		BG_PanelButtonsRender(debriefPanelButtons);
		break;
	case 3: // mapvote
		BG_PanelButtonsRender(mapVoteButtons);
		break;
	}

	BG_PanelButtonsRender(chatPanelButtons);
	BG_PanelButtonsRender(buttonsPanel);
	CG_DrawCursor(cgDC.cursorx, cgDC.cursory);

	return qtrue;
}

/**
 * @brief CG_DebriefingPlayerList_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_DebriefingPlayerList_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		int pos = ((cgs.cursorY - DH_HEADING_Y - vg_dbDY) / 12) + cgs.dbPlayerListOffset;   /* VanguardMod: + vg_dbDY */

		if (pos < 0 || pos >= cgs.maxclients)
		{
			return qfalse;
		}

		pos = cgs.dbSortedClients[pos];

		if (!cgs.clientinfo[pos].infoValid)
		{
			return qfalse;
		}

		CG_Debrieing_SetSelectedClient(pos);

		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_Debriefing_GetNextWeaponStat
 * @param[in] pos
 * @return
 */
int CG_Debriefing_GetNextWeaponStat(int pos)
{
	int i;

	for (i = pos + 1; i < WS_MAX; i++)
	{
		if (cgs.dbWeaponStats[i].numShots)
		{
			return i;
		}
	}

	return -1;
}

/**
 * @brief Panel text, translated (see the declaration at the top).
 */
static void CG_Debriefing_RenderTextTr(panel_button_t *button)
{
	BG_PanelButtonsRender_TextExt(button, CG_TranslateString(button->text));
}

/*
 * VanguardMod (v0.25.0-dev3): the weapon table's column layout, shared by
 * the three headers and the numbers (see the declaration at the top).
 *
 * right[i] is the right edge of column i (0 Shots, 1 Hits, 2 Kills),
 * *scale the text scale for the headers. Columns are packed from the
 * list's right edge (the scrollbar starts there) to the left; each one
 * is as wide as the wider of its translated header and "8888" (no
 * player fires 10000 rounds of one weapon in a map), plus a gap. If the
 * three columns would leave the weapon names less room than the "Name"
 * header needs, the header scale shrinks until they fit - with English
 * and German they fit at the stock scale, the shrink only guards a
 * future language with longer words. Everything is in the stock
 * 640-unit panel space, the same at 4:3, 16:10 and 16:9 (the layout
 * only moves the panels, CG_VgDb_Layout).
 */
#define VG_DB_WCOL_GAP 5.f

static const char *vg_dbWeaponHeads[3] = { "Shots", "Hits", "Kills" };

static void CG_VgDb_WeaponCols(float right[3], float *scale)
{
	const panel_button_t *list   = &debriefPlayerWeaponStatsList;
	fontHelper_t         *font   = list->font->font;
	float                s       = list->font->scalex;
	float                digits  = CG_Text_Width_Ext_Float("8888", s, 0, font);
	float                minName = CG_Text_Width_Ext_Float(va("%s ", CG_TranslateString("Name")), s, 0, font);
	float                avail   = list->rect.w - 2.f - minName;
	float                w[3], total = 0.f;
	int                  i;

	for (i = 0; i < 3; i++)
	{
		w[i]   = CG_Text_Width_Ext_Float(CG_TranslateString(vg_dbWeaponHeads[i]), s, 0, font);
		w[i]   = w[i] > digits ? w[i] : digits;
		total += w[i] + (i ? VG_DB_WCOL_GAP : 0.f);
	}
	if (total > avail && total > 0.f)
	{
		/* shrink the headers (not the digits: they stay readable) */
		float f = avail / total;

		s *= f;
		for (i = 0; i < 3; i++)
		{
			w[i] *= f;
		}
	}
	right[2] = list->rect.x + list->rect.w - 2.f;
	right[1] = right[2] - w[2] - VG_DB_WCOL_GAP;
	right[0] = right[1] - w[1] - VG_DB_WCOL_GAP;
	if (scale)
	{
		*scale = s;
	}
}

/**
 * @brief One of the Shots / Hits / Kills headers, translated and
 *        right-aligned over its column (CG_VgDb_WeaponCols).
 */
static void CG_VgDb_WeaponHeader_Draw(panel_button_t *button)
{
	float       right[3], scale, w;
	int         col  = button->data[0];
	const char *text;

	if (col < 0 || col > 2)
	{
		return;
	}
	CG_VgDb_WeaponCols(right, &scale);
	text = CG_TranslateString(vg_dbWeaponHeads[col]);
	w    = CG_Text_Width_Ext_Float(text, scale, 0, button->font->font);
	CG_Text_Paint_Ext(right[col] - w, button->rect.y, scale, scale, button->font->colour, text, 0, 0, 0, button->font->font);
}

/**
 * @brief Paint a number right-aligned at x (weapon table columns).
 */
static void CG_VgDb_PaintRight(panel_button_t *button, float x, float y, int value)
{
	const char *num = va("%i", value);
	float       w   = CG_Text_Width_Ext_Float(num, button->font->scalex, 0, button->font->font);

	CG_Text_Paint_Ext(x - w, y, button->font->scalex, button->font->scaley, button->font->colour, num, 0, 0, 0, button->font->font);
}

/**
 * @brief CG_DebriefingPlayerWeaponStats_Draw
 * @param[in] button
 */
void CG_DebriefingPlayerWeaponStats_Draw(panel_button_t *button)
{
	int   i;
	float y = button->rect.y + 12;
	int   pos;
	float right[3];

	if (!cgs.dbWeaponStatsReceived)
	{
		return;
	}

	pos = CG_Debriefing_GetNextWeaponStat(-1);
	for (i = cgs.dbWeaponListOffset; i > 0 && pos != -1; i--)
	{
		pos = CG_Debriefing_GetNextWeaponStat(pos);
	}

	/* VanguardMod v0.25.0-dev3: the numbers right-aligned under their
	 * headers (CG_VgDb_WeaponCols) instead of at fixed x +62/+102/+132,
	 * so they stay under the translated headers in every language. */
	CG_VgDb_WeaponCols(right, NULL);
	for (i = 0; i < 7 && pos != -1; i++, pos = CG_Debriefing_GetNextWeaponStat(pos))
	{
		CG_Text_Paint_Ext(button->rect.x, y, button->font->scalex, button->font->scaley, button->font->colour, aWeaponInfo[pos].pszName, 0, 0, 0, button->font->font);
		CG_VgDb_PaintRight(button, right[0], y, cgs.dbWeaponStats[pos].numShots);
		CG_VgDb_PaintRight(button, right[1], y, cgs.dbWeaponStats[pos].numHits);
		// syringe doesn't have kill stats
		if (pos != WS_SYRINGE)
		{
			CG_VgDb_PaintRight(button, right[2], y, cgs.dbWeaponStats[pos].numKills);
		}

		y += 12;
	}
}

/**
 * @brief CG_Debriefing_TimeToString
 * @param[in] msec
 * @return
 */
const char *CG_Debriefing_TimeToString(float msec)
{
	int mins, seconds, tens;

	seconds  = msec / 1000;
	mins     = seconds / 60;
	seconds -= mins * 60;
	tens     = seconds / 10;
	seconds -= tens * 10;

	return va("%i:%i%i", mins, tens, seconds);
}

/**
 * @brief CG_DebriefingTitle_Draw
 * @param[in] button
 *
 * @note Unused
 */
void CG_DebriefingTitle_Draw(panel_button_t *button)
{
	const char *s, *buf;
	float      x, w;

	if (cg_gameType.integer == GT_WOLF_STOPWATCH)
	{
		int defender, winner;

		s        = CG_ConfigString(CS_MULTI_INFO);
		defender = Q_atoi(Info_ValueForKey(s, "d")); // defender

		s      = CG_ConfigString(CS_MULTI_MAPWINNER);
		winner = Q_atoi(Info_ValueForKey(s, "w"));

		if (cgs.currentRound)
		{
			// first round
			s = va(CG_TranslateString("CLOCK IS NOW SET TO ^7%s^9!"), CG_Debriefing_TimeToString(cgs.nextTimeLimit * 60000.f)); // 60.f * 1000.f
		}
		else
		{
			// second round
			if (!defender)
			{
				if (winner != defender)
				{
					s = "ALLIES SUCCESSFULLY BEAT THE CLOCK!";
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
					s = "AXIS SUCCESSFULLY BEAT THE CLOCK!";
				}
				else
				{
					s = "AXIS COULDN'T BEAT THE CLOCK!";
				}
			}
		}
	}
	else
	{
		s   = CG_ConfigString(CS_MULTI_MAPWINNER);
		buf = Info_ValueForKey(s, "w");

		if (atoi(buf) == -1)
		{
			// neutral
			s = "It's a TIE!";
		}
		else if (atoi(buf))
		{
			// allies
			s = "Allies Win!";
		}
		else
		{
			// axis
			s = "Axis Win!";
		}
	}

	//w = CG_Text_Width_Ext(s, button->font->scalex, 0, button->font->font);
	x = button->rect.x + 4; // + ((button->rect.w - w) * 0.5f);

	CG_Text_Paint_Ext(x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, s, 0, 0, 0, button->font->font);

	s = va("%i seconds to next map", MAX(60 - (cg.time - cgs.intermissionStartTime) / 1000, 0));
	w = CG_Text_Width_Ext(s, button->font->scalex, 0, button->font->font);
	x = button->rect.x + button->rect.w - w - 4;

	CG_Text_Paint_Ext(x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, s, 0, 0, 0, button->font->font);
}

/**
 * @brief CG_DebriefingXPHeader_Draw
 * @param[in] button
 */
void CG_DebriefingXPHeader_Draw(panel_button_t *button)
{
	if (cgs.gametype == GT_WOLF_LMS)
	{
		BG_PanelButtonsRender_TextExt(button, "Score");
	}
	else
	{
		BG_PanelButtonsRender_TextExt(button, "XP");
	}
}

static vec4_t clrSelectedClient = { 1.f, 1.f, 1.f, 0.3f };

/**
 * @brief CG_DebriefingPlayerList_Draw
 * @param[in] button
 */
void CG_DebriefingPlayerList_Draw(panel_button_t *button)
{
	int          i, j;
	float        y      = button->rect.y + 12;
	score_t      *score = NULL;
	clientInfo_t *ci;

	for (i = 0; i + cgs.dbPlayerListOffset < cgs.maxclients && i < 24; i++)
	{
		ci = &cgs.clientinfo[cgs.dbSortedClients[i + cgs.dbPlayerListOffset]];

		if (!ci->infoValid)
		{
			break;
		}

		for (j = 0; j < cgs.maxclients; j++)
		{
			if (cg.scores[j].client == cgs.dbSortedClients[i + cgs.dbPlayerListOffset])
			{
				score = &cg.scores[j];
				break;
			}
		}
		if (j == cgs.maxclients)
		{
			continue;
		}

		if (cgs.dbSelectedClient == cgs.dbSortedClients[i + cgs.dbPlayerListOffset])
		{
			CG_FillRect(button->rect.x, y - 10, SCREEN_WIDTH - 10 - 8 - 16 - button->rect.x + CG_VgDb_OffX(), 12, clrSelectedClient);
		}

		CG_Text_Paint_Ext(DB_RANK_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, CG_Debriefing_RankNameForClientInfo(ci), 0, 0, 0, button->font->font);

		CG_Text_Paint_Ext(DB_NAME_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, colorWhite, ci->name, 0, 23, 0, button->font->font);

		CG_Text_Paint_Ext(DB_TIME_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", score ? score->time : 0), 0, 0, 0, button->font->font);

		CG_Text_Paint_Ext(DB_XP_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", ci->score), 0, 0, 0, button->font->font);

		if (cgs.dbPlayerKillsDeathsReceived)
		{
			CG_Text_Paint_Ext(DB_KILLS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", ci->kills), 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_KILL_ASSISTS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", ci->killsAssists), 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_DEATHS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", ci->deaths), 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_GIBS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", ci->gibs), 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_SELFKILLS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", ci->selfKills), 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_TEAMKILLS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", ci->teamKills), 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_TEAMGIBS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", ci->teamGibs), 0, 0, 0, button->font->font);
		}
		else
		{
			CG_Text_Paint_Ext(DB_KILLS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, "-", 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_KILL_ASSISTS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, "-", 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_DEATHS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, "-", 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_GIBS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, "-", 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_SELFKILLS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, "-", 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_TEAMKILLS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, "-", 0, 0, 0, button->font->font);
			CG_Text_Paint_Ext(DB_TEAMGIBS_X + CG_VgDb_OffX(), y, button->font->scalex, button->font->scaley, button->font->colour, "-", 0, 0, 0, button->font->font);
		}

		y += 12;
	}
}

/**
 * @brief CG_SortPlayersByXP
 * @param[in] a
 * @param[in] b
 * @return
 */
int QDECL CG_SortPlayersByXP(const void *a, const void *b)
{
	const int ca = *(const int *)a;
	const int cb = *(const int *)b;

	if (!cgs.clientinfo[cb].infoValid)
	{
		return -1;
	}
	if (!cgs.clientinfo[ca].infoValid)
	{
		return 1;
	}

	if (cgs.clientinfo[cb].score > cgs.clientinfo[ca].score)
	{
		return 1;
	}
	if (cgs.clientinfo[ca].score > cgs.clientinfo[cb].score)
	{
		return -1;
	}

	return 0;
}

/**
 * @brief CG_Debriefing_FullRankNameForClientInfo
 * @param[in] ci
 * @return
 */
const char *CG_Debriefing_FullRankNameForClientInfo(clientInfo_t *ci)
{
	if (ci->team != TEAM_AXIS && ci->team != TEAM_ALLIES)
	{
		/* VanguardMod (fix in v0.19.0): translated - the German debriefing
		 * header read "XP 0 · Spectator" */
		return CG_TranslateString((ci->shoutcaster) ? "Shoutcaster" : "Spectator");
	}

	return GetRankTableData(ci->team, ci->rank)->names;
}

/**
 * @brief CG_Debriefing_RankNameForClientInfo
 * @param[in] ci
 * @return
 */
const char *CG_Debriefing_RankNameForClientInfo(clientInfo_t *ci)
{
	if (ci->team != TEAM_AXIS && ci->team != TEAM_ALLIES)
	{
		return (ci->shoutcaster) ? "Shc" : "Spc";
	}

	return GetRankTableData(ci->team, ci->rank)->miniNames;
}

/**
 * @brief CG_Debriefing_ParseWeaponAccuracies
 */
void CG_Debriefing_ParseWeaponAccuracies(void)
{
	int i;

	for (i = 0; i < cgs.maxclients; i++)
	{
		cgs.clientinfo[i].totalWeapAcc   = Q_atof(CG_Argv(i * 2 + 1));
		cgs.clientinfo[i].totalWeapHSpct = Q_atof(CG_Argv(i * 2 + 2));
	}
	cgs.dbAccuraciesReceived = qtrue;
}

/**
 * @brief CG_Debriefing_ParsePlayerTime
 */
void CG_Debriefing_ParsePlayerTime(void)
{
	int i;

	for (i = 0; i < cgs.maxclients; i++)
	{
		cgs.clientinfo[i].timeAxis   = Q_atoi(CG_Argv(i * 3 + 1));
		cgs.clientinfo[i].timeAllies = Q_atoi(CG_Argv(i * 3 + 2));
		cgs.clientinfo[i].timePlayed = Q_atoi(CG_Argv(i * 3 + 3));
	}
	cgs.dbPlayerTimeReceived = qtrue;
}

#ifdef FEATURE_RATING
/**
 * @brief CG_Debriefing_ParseSkillRating
 */
void CG_Debriefing_ParseSkillRating(void)
{
	int i;

	for (i = 0; i < cgs.maxclients; i++)
	{
		cgs.clientinfo[i].rating      = atof(CG_Argv(i * 2 + 1));
		cgs.clientinfo[i].deltaRating = atof(CG_Argv(i * 2 + 2));
	}
	cgs.dbSkillRatingReceived = qtrue;
}
#endif

#ifdef FEATURE_PRESTIGE
/**
 * @brief CG_Debriefing_ParsePrestige
 */
void CG_Debriefing_ParsePrestige(void)
{
	int i;

	for (i = 0; i < cgs.maxclients; i++)
	{
		cgs.clientinfo[i].prestige = Q_atoi(CG_Argv(i + 1));
	}
	cgs.dbPrestigeReceived = qtrue;
}
#endif

/**
 * @brief CG_Debriefing_ParsePlayerKillsDeaths
 */
void CG_Debriefing_ParsePlayerKillsDeaths(qboolean secondPart)
{
	int i, j, max;

	if (secondPart)
	{
		i   = cgs.maxclients / 2;
		max = cgs.maxclients;
	}
	else
	{
		i   = 0;
		max = cgs.maxclients / 2;
	}

	for (j = 0; i < max; i++, j++)
	{
		cgs.clientinfo[i].kills        = Q_atoi(CG_Argv((j * 7) + 1));
		cgs.clientinfo[i].killsAssists = Q_atoi(CG_Argv((j * 7) + 2));
		cgs.clientinfo[i].deaths       = Q_atoi(CG_Argv((j * 7) + 3));
		cgs.clientinfo[i].gibs         = Q_atoi(CG_Argv((j * 7) + 4));
		cgs.clientinfo[i].selfKills    = Q_atoi(CG_Argv((j * 7) + 5));
		cgs.clientinfo[i].teamKills    = Q_atoi(CG_Argv((j * 7) + 6));
		cgs.clientinfo[i].teamGibs     = Q_atoi(CG_Argv((j * 7) + 7));
	}
	cgs.dbPlayerKillsDeathsReceived = qtrue;
}

/**
 * @brief CG_Debriefing_ParseWeaponStats
 */
void CG_Debriefing_ParseWeaponStats(void)
{
	int i;

	cgs.dbHitRegions[HR_HEAD] = Q_atoi(CG_Argv(1));
	cgs.dbHitRegions[HR_ARMS] = Q_atoi(CG_Argv(2));
	cgs.dbHitRegions[HR_BODY] = Q_atoi(CG_Argv(3));
	cgs.dbHitRegions[HR_LEGS] = Q_atoi(CG_Argv(4));

	for (i = 0; i < WS_MAX; i++)
	{
		cgs.dbWeaponStats[i].numShots = Q_atoi(CG_Argv((i * 3) + 5));
		cgs.dbWeaponStats[i].numHits  = Q_atoi(CG_Argv((i * 3) + 6));
		cgs.dbWeaponStats[i].numKills = Q_atoi(CG_Argv((i * 3) + 7));
	}

	cgs.dbWeaponStatsReceived = qtrue;
}

/**
 * @brief CG_Debriefing_ParseAwards
 */
void CG_Debriefing_ParseAwards(void)
{
	int        i   = 0;
	char       *cs = (char *)CG_ConfigString(CS_ENDGAME_STATS);
	const char *token;
	char       *s, *val;
	size_t     size, len, lenVal;
	int        clientNum;
	float      value;
	char       buffer[sizeof(cgs.dbAwardNamesBuffer)];

	Q_strncpyz(buffer, cs, sizeof(cgs.dbAwardNamesBuffer));
	cs = buffer;

	s    = cgs.dbAwardNamesBuffer;
	size = sizeof(cgs.dbAwardNamesBuffer);

	for (i = 0; i < NUM_ENDGAME_AWARDS; i++)
	{
		// clientNum
		token     = COM_Parse(&cs);
		clientNum = Q_atoi(token);

		if (clientNum >= 0 && clientNum < MAX_CLIENTS)
		{
			Q_strncpyz(s, va("%s", cgs.clientinfo[clientNum].name), size);
		}
		else
		{
			Q_strncpyz(s, "", size);
		}

		len = strlen(s);

		// value
		token = COM_Parse(&cs);
		value = Q_atof(token);
		/* VanguardMod Blueprint: "Master Builder" counts per-mille stage
		 * shares (1000 = one whole stage); shown as stages, "(2.70)". */
		if (i == VG_AWARD_BP_BUILDER)
		{
			value /= 1000.f;
		}

		if (value > 0)
		{
			val = (value == (int)(value)) ? va("^7 (%i)", (int)(value)) : va("^7 (%.2f)", value);

			lenVal = strlen(val);

			// 32 is the max chars that can fit before name overlaps with scroll bar
			if (len + lenVal > 32)
			{
				Q_TruncateStr(s, 32 - lenVal);
			}

			Q_strcat(s, size, val);
		}

		// award
		cgs.dbAwardNames[i] = s;

		len   = strlen(s);
		size -= len + 1;
		s    += len + 1;

		// team
		token               = COM_Parse(&cs);
		cgs.dbAwardTeams[i] = (team_t)atoi(token);
	}

	cgs.dbAwardsParsed = qtrue;
}

/**
 * @brief CG_Debriefing_ScrollGetMax
 * @param[in] button
 * @return
 */
int CG_Debriefing_ScrollGetMax(panel_button_t *button)
{
	switch (button->data[0])
	{
	case 0:     // player list
		return 24;
	case 1:     // weapon stats
		return 7;
	case 2:     // campaign
		return 7;
	case 3:     // mapvote
		return 17;
	case 4:     // awards
		return NUMSHOW_ENDGAME_AWARDS;
	}
	return 0;
}

/**
 * @brief CG_Debriefing_ScrollGetCount
 * @param[in] button
 * @return
 */
int CG_Debriefing_ScrollGetCount(panel_button_t *button)
{
	int i, cnt = 0;

	switch (button->data[0])
	{
	case 0:    // player list
		for (i = 0; i < cgs.maxclients; i++)
		{
			if (!cgs.clientinfo[cgs.dbSortedClients[i]].infoValid)
			{
				return i;
			}
		}
		return cgs.maxclients;
	case 1:    // weapon stats
	{
		if (!cgs.dbWeaponStatsReceived)
		{
			return 0;
		}
		for (i = 0; i < WS_MAX; i++)
		{
			if (cgs.dbWeaponStats[i].numShots)
			{
				cnt++;
			}
		}
		return cnt;
	}
	case 2:    // campaign
		if (cgs.campaignInfoLoaded)
		{
			return cgs.campaignData.mapCount;
		}
		return 0;
	case 3:    // mapvote
		return cgs.dbNumMaps;
	case 4:    // awards
		if (!cgs.dbAwardsParsed)
		{
			CG_Debriefing_ParseAwards();
		}
		for (i = 0; i < NUM_ENDGAME_AWARDS; i++)
		{
			if (cgs.dbAwardTeams[i] != TEAM_FREE)
			{
				cnt++;
			}
		}
		return cnt;
	}
	return 0;
}

/**
 * @brief CG_Debriefing_ScrollGetOffset
 * @param[in] button
 * @return
 */
int CG_Debriefing_ScrollGetOffset(panel_button_t *button)
{
	switch (button->data[0])
	{
	case 0:    // player list
		return cgs.dbPlayerListOffset;
	case 1:    // weapon stats
		return cgs.dbWeaponListOffset;
	case 2:    // campaign
		return cgs.tdbMapListOffset;
	case 3:    // mapvote
		return cgs.dbMapVoteListOffset;
	case 4:    // awards
		return cgs.dbAwardsListOffset;
	}
	return 0;
}

/**
 * @brief CG_Debriefing_ScrollSetOffset
 * @param[in] button
 * @param[in] ofs
 */
void CG_Debriefing_ScrollSetOffset(panel_button_t *button, int ofs)
{
	switch (button->data[0])
	{
	case 0:
		cgs.dbPlayerListOffset = ofs;
		return;
	case 1:
		cgs.dbWeaponListOffset = ofs;
		return;
	case 2:
		cgs.tdbMapListOffset = ofs;
		return;
	case 3:
		cgs.dbMapVoteListOffset = ofs;
		return;
	case 4:
		cgs.dbAwardsListOffset = ofs;
		return;
	}
}

/**
 * @brief CG_Debriefing_ScrollGetBarRect
 * @param[in] button
 * @param[in,out] r
 */
void CG_Debriefing_ScrollGetBarRect(panel_button_t *button, rectDef_t *r)
{
	int max    = CG_Debriefing_ScrollGetMax(button);
	int cnt    = CG_Debriefing_ScrollGetCount(button);
	int offset = CG_Debriefing_ScrollGetOffset(button);

	if (cnt > max)
	{
		float h = button->rect.h;

		r->h = h * (max / (float)cnt);
		r->y = button->rect.y + (offset / (float)(cnt - max)) * (h - r->h);
	}
	else
	{
		r->h = button->rect.h;
		r->y = button->rect.y;
	}

	r->x = button->rect.x;
	r->w = button->rect.w;
}
/**
 * @brief CG_Debriefing_ScrollCheckOffset
 * @param[in] button
 * @return
 */
static qboolean CG_Debriefing_ScrollCheckOffset(panel_button_t *button)
{
	int max    = CG_Debriefing_ScrollGetMax(button);
	int cnt    = CG_Debriefing_ScrollGetCount(button);
	int offset = CG_Debriefing_ScrollGetOffset(button);
	int maxofs = MAX(0, cnt - max);

	if (maxofs == 0)
	{
		return qfalse;
	}

	if (offset > maxofs)
	{
		CG_Debriefing_ScrollSetOffset(button, maxofs);
	}
	else if (offset < 0)
	{
		CG_Debriefing_ScrollSetOffset(button, 0);
	}

	return qtrue;
}

/**
 * @brief CG_Debriefing_MouseEvent
 * @param[in] x
 * @param[in] y
 */
void CG_Debriefing_MouseEvent(int x, int y)
{
	panel_button_t *button;

	switch (cgs.dbMode)
	{
	case 1: // awards
	case 2: // campaign
	case 3: // mapvote
		button = BG_PanelButtons_GetFocusButton();
		if (button && button->onDraw == CG_Debriefing_Scrollbar_Draw)
		{
			rectDef_t r;
			int       count, cnt;

			cnt = CG_Debriefing_ScrollGetCount(button);
			CG_Debriefing_ScrollGetBarRect(button, &r);

			button->data[1] += y;

			count = (cnt * button->data[1] * 0.5f) / r.h;
			if (count)
			{
				int ofs = CG_Debriefing_ScrollGetOffset(button);

				CG_Debriefing_ScrollSetOffset(button, ofs + count);
				CG_Debriefing_ScrollCheckOffset(button);
				ofs = CG_Debriefing_ScrollGetOffset(button) - ofs;

				if (ofs == count)
				{
					button->data[1] -= ofs * (r.h / (float)cnt);
				}
			}

			CG_Debriefing_ScrollGetBarRect(button, &r);
			cgs.cursorY = r.y + button->data[2];

			return;
		}
		break;
	default:
		break;
	}

	cgs.cursorX += x;
	cgs.cursorX  = Com_Clamp(0, SCREEN_WIDTH_SAFE, cgs.cursorX);

	cgs.cursorY += y;
	cgs.cursorY  = Com_Clamp(0, SCREEN_HEIGHT_SAFE, cgs.cursorY);
}

/**
 * @brief CG_Debriefing_Scrollbar_Draw
 * @param[in] button
 */
void CG_Debriefing_Scrollbar_Draw(panel_button_t *button)
{
	vec4_t    clr1 = { .16f, .2f, .17f, .8f };
	vec4_t    clr2 = { 0.f, 0.f, 0.f, .6f };
	rectDef_t r;

	// don't draw the scrollbar if there not possible offset
	if (!CG_Debriefing_ScrollCheckOffset(button))
	{
		return;
	}

	CG_FillRect(button->rect.x, button->rect.y, button->rect.w, button->rect.h, clr2);
	CG_DrawRect_FixedBorder(button->rect.x, button->rect.y, button->rect.w, button->rect.h, 1, colorMdGrey);

	CG_Debriefing_ScrollGetBarRect(button, &r);

	CG_FillRect(r.x, r.y, r.w, r.h, clr1);
	CG_DrawRect_FixedBorder(r.x, r.y, r.w, r.h, 1, colorMdGrey);
}

/**
 * @brief CG_Debriefing_Scrollbar_KeyDown
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_Debriefing_Scrollbar_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		rectDef_t r;
		CG_Debriefing_ScrollGetBarRect(button, &r);
		if (BG_CursorInRect(&r))
		{
			BG_PanelButtons_SetFocusButton(button);
			button->data[1] = 0;
			button->data[2] = cgs.cursorY - r.y;
		}
	}

	return qfalse;
}

/**
 * @brief CG_Debriefing_Scrollbar_KeyUp
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_Debriefing_Scrollbar_KeyUp(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		if (BG_PanelButtons_GetFocusButton() == button)
		{
			BG_PanelButtons_SetFocusButton(NULL);
		}
	}
	return qfalse;
}

/**
 * @brief CG_Debriefing_KeyEvent
 * @param[in] key
 * @param[in] down
 */
void CG_Debriefing_KeyEvent(int key, qboolean down)
{
	switch (cgs.dbMode)
	{
	case 0:  // players list
		break;
	case 1:  // awards
		if (BG_PanelButtonsKeyEvent(key, down, teamDebriefPanelButtons))
		{
			return;
		}
		break;
	case 2:  // campaign
		if (BG_PanelButtonsKeyEvent(key, down, debriefPanelButtons))
		{
			return;
		}
		break;
	case 3: // mapvote
		if (BG_PanelButtonsKeyEvent(key, down, mapVoteButtons))
		{
			return;
		}
		break;
	}

	if (BG_PanelButtonsKeyEvent(key, down, chatPanelButtons))
	{
		return;
	}

	if (BG_PanelButtonsKeyEvent(key, down, buttonsPanel))
	{
		return;
	}

	if (!BG_PanelButtons_GetFocusButton() && down && key != K_MOUSE1)
	{
		BG_PanelButtons_SetFocusButton(&charPanelEdit);
		BG_PanelButton_EditClick(&charPanelEdit, key);
		BG_PanelButtons_SetFocusButton(NULL);
	}
}

/**
 * @brief CG_Debriefing_PlayerSkills_Draw
 * @param[in] button
 */
void CG_Debriefing_PlayerSkills_Draw(panel_button_t *button)
{
	clientInfo_t *ci;
	int          i;
	float        x;

	ci = CG_Debriefing_GetSelectedClientInfo();

	x = button->rect.x;
	CG_DrawPic(x, button->rect.y, button->rect.w, button->rect.h, cgs.media.skillPics[button->data[0]]);

	x += button->rect.w + 8;

	for (i = 1; i < NUM_SKILL_LEVELS; ++i)
	{
		vec4_t clr;

		if (GetSkillTableData(button->data[0])->skillLevels[i] < 0)
		{
			Vector4Set(clr, 1.f, 0.f, 0.f, 0.2f);
		}
		else if (ci->skill[button->data[0]] >= i)
		{
			Vector4Set(clr, 1.f, 1.f, 1.f, 1.0f);
		}
		else
		{
			Vector4Set(clr, 1.f, 1.f, 1.f, 0.2f);
		}

		trap_R_SetColor(clr);
		CG_DrawPicST(x, button->rect.y, button->rect.w, button->rect.h, 0, 0, 1.f, 0.5f, cgs.media.limboStar_roll);

		x += button->rect.w + 2;
	}

	trap_R_SetColor(NULL);
}

static qhandle_t img;
static qhandle_t imgH;
static qhandle_t imgA;
static qhandle_t imgB;
static qhandle_t imgL;

/**
 * @brief
 */
/**
 * @brief VanguardMod (v0.25.0-dev3): one hit-region label (already
 *        translated), right-aligned so it ends one space before its
 *        value - the colons line up whatever the word lengths (see the
 *        comment in CG_Debriefing_PlayerHitRegions_Draw).
 */
static void CG_VgDb_RegionLabel(panel_button_t *button, const char *text, int row, float fit)
{
	float tw = CG_Text_Width_Ext_Float(va("%s ", text), button->font->scalex * fit, 0, button->font->font);

	CG_Text_Paint_Ext(button->rect.x - tw, button->rect.y + row * 12, button->font->scalex * fit, button->font->scaley * fit, button->font->colour, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
}

/*
 * VanguardMod (v0.25.0-dev3, rig check of the German STATISTIK tab at
 * 16:10): the right-aligned region labels grow to the LEFT, and the
 * widest German one ("Koerper:") ended about 2 units right of the skill
 * stars beside it - it read as one word with the last star. The labels
 * (and the heading, which starts where they start) now keep
 * VG_DB_REGION_GAP units clear of the stars' right edge and are painted
 * a little smaller when they would not (German: a few percent; English
 * fits at full size). The star column's right edge is computed from the
 * skill buttons exactly as CG_Debriefing_PlayerSkills_Draw lays them
 * out (icon, 8 units, then the stars w + 2 apart), so it follows the
 * panel when the layout moves it.
 */
#define VG_DB_REGION_GAP 6.f

static float CG_VgDb_SkillStarsRight(void)
{
	const rectDef_t *r = &debriefPlayerInfoSkills0.rect;

	return r->x + r->w + 8.f + (NUM_SKILL_LEVELS - 1) * (r->w + 2.f) - 2.f;
}

void CG_Debriefing_PlayerHitRegions_Draw(panel_button_t *button)
{
	int    totalHits = cgs.dbHitRegions[HR_HEAD] + cgs.dbHitRegions[HR_ARMS] + cgs.dbHitRegions[HR_BODY] + cgs.dbHitRegions[HR_LEGS];
	float  hitsHead  = (totalHits && cgs.dbHitRegions[HR_HEAD]) ? (cgs.dbHitRegions[HR_HEAD] / (float)totalHits) : 0.0f;
	float  hitsArms  = (totalHits && cgs.dbHitRegions[HR_ARMS]) ? (cgs.dbHitRegions[HR_ARMS] / (float)totalHits) : 0.0f;
	float  hitsBody  = (totalHits && cgs.dbHitRegions[HR_BODY]) ? (cgs.dbHitRegions[HR_BODY] / (float)totalHits) : 0.0f;
	float  hitsLegs  = (totalHits && cgs.dbHitRegions[HR_LEGS]) ? (cgs.dbHitRegions[HR_LEGS] / (float)totalHits) : 0.0f;
	float  alphaH    = hitsHead > 0.f ? (hitsHead * 0.8f) + 0.2f : 0.0f;
	float  alphaA    = hitsArms > 0.f ? (hitsArms * 0.8f) + 0.2f : 0.0f;
	float  alphaB    = hitsBody > 0.f ? (hitsBody * 0.8f) + 0.2f : 0.0f;
	float  alphaL    = hitsLegs > 0.f ? (hitsLegs * 0.8f) + 0.2f : 0.0f;
	float  w;
	float  fit;   /* VanguardMod v0.25.0-dev3: label scale, <= 1 (see CG_VgDb_SkillStarsRight) */
	vec4_t colorH, colorA, colorB, colorL;

	/* VanguardMod (v0.25.0-dev3, German STATISTIK tab): the hit-region
	 * texts were painted untranslated ("Region Hits:", "Head:" ... on the
	 * German tab). They are translated now; each label is right-aligned
	 * to the value by its own translated width (CG_VgDb_RegionLabel;
	 * upstream measured the English word), and the heading starts where
	 * the widest label starts (w), as before. */
	{
		const char *labels[4];
		int        li;

		labels[0] = __("Head:");
		labels[1] = __("Arms:");
		labels[2] = __("Body:");
		labels[3] = __("Legs:");
		w         = 0.f;
		for (li = 0; li < 4; li++)
		{
			float lw = CG_Text_Width_Ext_Float(va("%s ", labels[li]), button->font->scalex, 0, button->font->font);

			w = lw > w ? lw : w;
		}
		/* keep clear of the skill stars (see CG_VgDb_SkillStarsRight) */
		{
			float room = button->rect.x - (CG_VgDb_SkillStarsRight() + VG_DB_REGION_GAP);

			fit = 1.f;
			if (w > room && w > 0.f && room > 0.f)
			{
				fit = room / w;
				w   = room;
			}
		}
	}

	// register hitregions only once (when required)
	if (img == 0)
	{
		img = trap_R_RegisterShaderNoMip("gfx/misc/hitregions.tga");
	}
	if (imgH == 0)
	{
		imgH = trap_R_RegisterShaderNoMip("gfx/misc/hitregion_head.tga");
	}
	if (imgA == 0)
	{
		imgA = trap_R_RegisterShaderNoMip("gfx/misc/hitregion_arms.tga");
	}
	if (imgB == 0)
	{
		imgB = trap_R_RegisterShaderNoMip("gfx/misc/hitregion_body.tga");
	}
	if (imgL == 0)
	{
		imgL = trap_R_RegisterShaderNoMip("gfx/misc/hitregion_legs.tga");
	}

	CG_Text_Paint_Ext(button->rect.x - w, button->rect.y + 8, button->font->scalex * fit, button->font->scaley * fit, button->font->colour, __("Region Hits:"), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);

	CG_VgDb_RegionLabel(button, __("Head:"), 2, fit);
	CG_Text_Paint_Ext(button->rect.x, button->rect.y + 2 * 12, button->font->scalex, button->font->scaley, button->font->colour, va("%2.0f%%", hitsHead * 100), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);

	CG_VgDb_RegionLabel(button, __("Arms:"), 3, fit);
	CG_Text_Paint_Ext(button->rect.x, button->rect.y + 3 * 12, button->font->scalex, button->font->scaley, button->font->colour, va("%2.0f%%", hitsArms * 100), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);

	CG_VgDb_RegionLabel(button, __("Body:"), 4, fit);
	CG_Text_Paint_Ext(button->rect.x, button->rect.y + 4 * 12, button->font->scalex, button->font->scaley, button->font->colour, va("%2.0f%%", hitsBody * 100), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);

	CG_VgDb_RegionLabel(button, __("Legs:"), 5, fit);
	CG_Text_Paint_Ext(button->rect.x, button->rect.y + 5 * 12, button->font->scalex, button->font->scaley, button->font->colour, va("%2.0f%%", hitsLegs * 100), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);

	// draw the image of a puppet, indicating red++ colors for higher hit-ratios per region
	CG_DrawPic(button->rect.x + 4, button->rect.y + 12, 54, 54, img);

	if (alphaH)
	{
		Vector4Set(colorH, 1.0f, 0.f, 0.f, alphaH);
		trap_R_SetColor(colorH);
		CG_DrawPic(button->rect.x + 4, button->rect.y + 12, 54, 54, imgH);
		trap_R_SetColor(NULL);
	}

	if (alphaA)
	{
		Vector4Set(colorA, 1.0f, 0.f, 0.f, alphaA);
		trap_R_SetColor(colorA);
		CG_DrawPic(button->rect.x + 4, button->rect.y + 12, 54, 54, imgA);
		trap_R_SetColor(NULL);
	}

	if (alphaB)
	{
		Vector4Set(colorB, 1.0f, 0.f, 0.f, alphaB);
		trap_R_SetColor(colorB);
		CG_DrawPic(button->rect.x + 4, button->rect.y + 12, 54, 54, imgB);
		trap_R_SetColor(NULL);
	}

	if (alphaL)
	{
		Vector4Set(colorL, 1.0f, 0.f, 0.f, alphaL);
		trap_R_SetColor(colorL);
		CG_DrawPic(button->rect.x + 4, button->rect.y + 12, 54, 54, imgL);
		trap_R_SetColor(NULL);
	}
}

/*
 * VanguardMod (v0.25.0-dev3, German STATISTIK tab): the PLAYER STATS
 * labels ("Rank:", "Medals:", "Time:", "XP:", "SR:", "ACC:", "HS:",
 * "Prestige:") are right-aligned so that they end one space before the
 * value at button->rect.x. Upstream measured the ENGLISH text
 * ("Medals: ") but painted the translated one, so "Medaillen:" was
 * longer than the gap and ran into the medal icons. The width is now
 * that of the text actually painted. A label that would still cross
 * minX (the panel's inner edge, or the value of the column to its left)
 * is painted smaller instead of overlapping (a long German label such
 * as "Medaillen:" may lose a few percent of its size, it never covers
 * a value again). Same units at 4:3, 16:10 and 16:9: the panels only
 * move (CG_VgDb_Layout), so one rule fits all three.
 */
static void CG_VgDb_InfoLabel(panel_button_t *button, const char *msgid, float minX)
{
	const char *text   = CG_TranslateString(msgid);
	float      scalex  = button->font->scalex;
	float      scaley  = button->font->scaley;
	float      w       = CG_Text_Width_Ext_Float(va("%s ", text), scalex, 0, button->font->font);
	float      room    = button->rect.x - minX;

	if (w > room && w > 0.f && room > 0.f)
	{
		scalex *= room / w;
		scaley *= room / w;
		w       = room;
	}
	CG_Text_Paint_Ext(button->rect.x - w, button->rect.y, scalex, scaley, button->font->colour, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
}

/* Left edge for the left label column: the PLAYER STATS window's
 * inner edge (its rect moves with the layout like the labels). */
#define VG_DB_INFO_MINX_LEFT   (debriefPlayerInfoWindow.rect.x + 2.f)
/* Left edge for the labels of the middle column (SR, HS): right of
 * the widest left-column value ("100.00%" at ACC). */
#define VG_DB_INFO_MINX_MID    (debriefPlayerInfoACC.rect.x + 40.f)

#ifdef FEATURE_PRESTIGE
/**
 * @brief CG_Debriefing_PlayerPrestige_Draw
 * @param[in] button
 */
void CG_Debriefing_PlayerPrestige_Draw(panel_button_t *button)
{
	clientInfo_t *ci;

	if (!cgs.prestige || cgs.gametype == GT_WOLF_STOPWATCH || cgs.gametype == GT_WOLF_LMS || cgs.gametype == GT_WOLF_CAMPAIGN)
	{
		return;
	}

	ci = CG_Debriefing_GetSelectedClientInfo();
	/* VanguardMod v0.25.0-dev3: measured label (CG_VgDb_InfoLabel);
	 * left of it are only the skill stars (they end ~64 units left). */
	CG_VgDb_InfoLabel(button, "Prestige:", button->rect.x - 64.f);
	CG_Text_Paint_Ext(button->rect.x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, va("^2%i", ci->prestige), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
}

#endif

/**
 * @brief CG_Debriefing_PlayerACC_Draw
 * @param[in] button
 */
void CG_Debriefing_PlayerACC_Draw(panel_button_t *button)
{
	clientInfo_t *ci;

	ci = CG_Debriefing_GetSelectedClientInfo();
	CG_VgDb_InfoLabel(button, "ACC:", VG_DB_INFO_MINX_LEFT);   /* VanguardMod v0.25.0-dev3: measured label */
	CG_Text_Paint_Ext(button->rect.x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, va("%.2f%%", ci->totalWeapAcc), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
}

/**
 * @brief CG_Debriefing_PlayerHS_Draw
 * @param[in] button
 */
void CG_Debriefing_PlayerHS_Draw(panel_button_t *button)
{
	clientInfo_t *ci;

	ci = CG_Debriefing_GetSelectedClientInfo();
	CG_VgDb_InfoLabel(button, "HS:", VG_DB_INFO_MINX_MID);   /* VanguardMod v0.25.0-dev3: measured label */
	CG_Text_Paint_Ext(button->rect.x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, va("%.2f%%", ci->totalWeapHSpct), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
}

/**
 * @brief CG_Debriefing_PlayerXP_Draw
 * @param[in] button
 */
void CG_Debriefing_PlayerXP_Draw(panel_button_t *button)
{
	clientInfo_t *ci;

	ci = CG_Debriefing_GetSelectedClientInfo();
	CG_VgDb_InfoLabel(button, "XP:", VG_DB_INFO_MINX_LEFT);   /* VanguardMod v0.25.0-dev3: measured label */

	CG_Text_Paint_Ext(button->rect.x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", ci->score), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
}

#ifdef FEATURE_RATING
/**
 * @brief CG_Debriefing_PlayerSR_Draw
 * @param[in] button
 */
void CG_Debriefing_PlayerSR_Draw(panel_button_t *button)
{
	if (cgs.skillRating && cgs.gametype != GT_WOLF_STOPWATCH && cgs.gametype != GT_WOLF_LMS)
	{
		clientInfo_t *ci;

		ci = CG_Debriefing_GetSelectedClientInfo();
		CG_VgDb_InfoLabel(button, "SR:", VG_DB_INFO_MINX_MID);   /* VanguardMod v0.25.0-dev3: measured label */

		CG_Text_Paint_Ext(button->rect.x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, va("%.2f ^5%+.2f^9", Com_RoundFloatWithNDecimal(ci->rating, 2), ci->deltaRating), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
	}
}
#endif

/**
 * @brief CG_Debriefing_PlayerTime_Draw
 * @param[in] button
 */
void CG_Debriefing_PlayerTime_Draw(panel_button_t *button)
{
	clientInfo_t *ci;
	score_t      *score = NULL;
	int          i;

	ci = CG_Debriefing_GetSelectedClientInfo();

	for (i = 0; i < cgs.maxclients; i++)
	{
		if (cg.scores[i].client == cgs.dbSelectedClient)
		{
			score = &cg.scores[i];
			break;
		}
	}
	if (!score)
	{
		return;
	}

	CG_VgDb_InfoLabel(button, "Time:", VG_DB_INFO_MINX_LEFT);   /* VanguardMod v0.25.0-dev3: measured label */

	/* VanguardMod v0.25.0-dev3: "played" is translated ("gespielt"); the
	 * German tab showed the English word. The format stays a literal (the
	 * word goes in as %s), so no translation can inject a conversion. */
	CG_Text_Paint_Ext(button->rect.x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, va("%i^9/^1%i^9/^$%i^9  %.0f%% %s", score->time, ci->timeAxis / 60000, ci->timeAllies / 60000, (ci->timeAxis + ci->timeAllies) > 0 ? 100.f * ci->timePlayed / (ci->timeAxis + ci->timeAllies) : 0, __("played")), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
}

/**
 * @brief CG_Debriefing_PlayerMedals_Draw
 * @param[in] button
 */
void CG_Debriefing_PlayerMedals_Draw(panel_button_t *button)
{
	clientInfo_t *ci;
	float        x;
	int          i;

	ci = CG_Debriefing_GetSelectedClientInfo();
	CG_VgDb_InfoLabel(button, "Medals:", VG_DB_INFO_MINX_LEFT);   /* VanguardMod v0.25.0-dev3: measured label */

	x = button->rect.x;
	for (i = 0; i < SK_NUM_SKILLS; i++)
	{
		if (ci->medals[i])
		{
			CG_DrawPic(x, button->rect.y - 10, 16, 16, cgs.media.medals[i]);

			x += 16 + 2;
		}
	}
}

/**
 * @brief CG_Debriefing_PlayerRank_Draw
 * @param[in] button
 */
void CG_Debriefing_PlayerRank_Draw(panel_button_t *button)
{
	clientInfo_t *ci;

	ci = CG_Debriefing_GetSelectedClientInfo();
	CG_VgDb_InfoLabel(button, "Rank:", VG_DB_INFO_MINX_LEFT);   /* VanguardMod v0.25.0-dev3: measured label */

	if (ci->rank > 0 && ci->team != TEAM_SPECTATOR)
	{
		CG_DrawPic(button->rect.x, button->rect.y - 12, 16, 16, rankicons[ci->rank][ci->team == TEAM_AXIS ? 1 : 0][0].shader);
		CG_Text_Paint_Ext(button->rect.x + 18, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, CG_Debriefing_FullRankNameForClientInfo(ci), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
	}
	else
	{
		CG_Text_Paint_Ext(button->rect.x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, CG_Debriefing_FullRankNameForClientInfo(ci), 0, 0, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
	}
}

/**
 * @brief CG_Debriefing_PlayerName_Draw
 * @param[in] button
 */
void CG_Debriefing_PlayerName_Draw(panel_button_t *button)
{
	clientInfo_t *ci;

	ci = CG_Debriefing_GetSelectedClientInfo();

	switch (ci->team)
	{
	case TEAM_AXIS:
		CG_DrawPic(button->rect.x, button->rect.y - 9, 18, 12, cgs.media.axisFlag);
		break;
	case TEAM_ALLIES:
		CG_DrawPic(button->rect.x, button->rect.y - 9, 18, 12, cgs.media.alliedFlag);
		break;
	case TEAM_SPECTATOR: // fall through
	default:
		CG_DrawPic(button->rect.x, button->rect.y - 9, 18, 12, cgs.media.limboTeamButtonBack_on);
		CG_DrawPic(button->rect.x, button->rect.y - 9, 18, 12, cgs.media.limboTeamButtonSpec);
		break;
	}

	if (ci->team == TEAM_AXIS || ci->team == TEAM_ALLIES)
	{
		CG_DrawPic(button->rect.x, button->rect.y - 9, 18, 12, ci->team == TEAM_AXIS ? cgs.media.axisFlag : cgs.media.alliedFlag);
	}
	CG_Text_Paint_Ext(button->rect.x + 22, button->rect.y, button->font->scalex, button->font->scaley, colorWhite, ci->name, 0, 27, ITEM_TEXTSTYLE_SHADOWED, button->font->font);
}

/**
 * @brief CG_Debriefing_GetSelectedClientInfo
 * @return
 */
clientInfo_t *CG_Debriefing_GetSelectedClientInfo(void)
{
	clientInfo_t *ci;

	if (cgs.dbSelectedClient < 0 || cgs.dbSelectedClient >= cgs.maxclients)
	{
		CG_Debrieing_SetSelectedClient(cg.clientNum);
	}

	ci = &cgs.clientinfo[cgs.dbSelectedClient];
	if (!ci->infoValid)
	{
		CG_Debrieing_SetSelectedClient(cg.clientNum);
		ci = &cgs.clientinfo[cgs.dbSelectedClient];
	}

	return ci;
}

/**
 * @brief CG_Debrieing_SetSelectedClient
 * @param[in] clientNum
 */
void CG_Debrieing_SetSelectedClient(int clientNum)
{
	if (clientNum < 0 || clientNum >= cgs.maxclients)
	{
		return;
	}

	if (clientNum != cgs.dbSelectedClient)
	{
		cgs.dbSelectedClient      = clientNum;
		cgs.dbWeaponStatsReceived = qfalse;
	}
}

/**
 * @brief CG_Debriefing_ChatButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_Debriefing_ChatButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		cgs.dbChatMode = (cgs.dbChatMode + 1) % 3;

		if (cgs.dbChatMode > 0)
		{
			if (cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR)
			{
				cgs.dbChatMode = 0;
			}

			if (cgs.dbChatMode > 1)
			{
				if (!CG_IsOnFireteam(cg.clientNum))
				{
					cgs.dbChatMode = 0;
				}
			}
		}

		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_Debriefing_ReadyButton_Draw
 * @param[in] button
 */
void CG_Debriefing_ReadyButton_Draw(panel_button_t *button)
{
	int timeleft = MAX(60 - (cg.time - cgs.intermissionStartTime) / 1000, 0);
	/* VanguardMod stage 3: "READY" translated on its own (the stock
	 * string with the time in it is no msgid) */
	button->text = va("%s (%i:%02i)", __("READY"), timeleft / 60, timeleft % 60);

	if (!cg.snap)
	{
		return;
	}

	// keep on showing the timer when already pressed, or while being
	// on game type map voting
	if (cg.snap->ps.eFlags & EF_READY || cgs.gametype == GT_WOLF_MAPVOTE)
	{
		button->text = va("(%i:%02i)", timeleft / 60, timeleft % 60);
	}

	/* VanguardMod stage 3: READY is the primary (red) button of the
	 * mockup while it can still be pressed */
	if (!(cg.snap->ps.eFlags & EF_READY) && cgs.gametype != GT_WOLF_MAPVOTE && !BG_CursorInRect(&button->rect))
	{
		CG_FillRect(button->rect.x, button->rect.y, button->rect.w, button->rect.h, vg_lookRedFill);
		CG_DrawRect_FixedBorder(button->rect.x, button->rect.y, button->rect.w, button->rect.h, 1, vg_lookRed);
		CG_VgLook_Text(button->rect.x + button->rect.w * .5f, button->rect.y + button->rect.h * .5f + 3.5f,
		               va("%s (%i:%02i)", __("READY"), timeleft / 60, timeleft % 60), .16f, colorWhite,
		               ITEM_ALIGN_CENTER, button->rect.w - 6.f, 1.2f, &cgs.media.limboFont1);
		return;
	}

	CG_PanelButtonsRender_Button(button);
}

/**
 * @brief CG_Debriefing_ChatButton_Draw
 * @param[in] button
 */
void CG_Debriefing_ChatButton_Draw(panel_button_t *button)
{
	const char *str;

	switch (cgs.dbChatMode)
	{
	case 1:
		str = (__("^5TO TEAM"));
		break;
	case 2:
		str = (__("^3TO FIRETEAM"));
		break;
	default:
		str = (__("^2TO GLOBAL"));
		break;
	}

	CG_PanelButtonsRender_Button_Ext(&button->rect, str);
}

void CG_QuickMessage_f(void);

/**
 * @brief CG_Debriefing_ReadyButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_Debriefing_ReadyButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		if (!cg.snap)
		{
			return qfalse;
		}

		if (cg.snap->ps.eFlags & EF_READY)
		{
			return qfalse;
		}

		// disable the ready button so players don't interrupt intermission
		if (cgs.gametype == GT_WOLF_MAPVOTE)
		{
			return qfalse;
		}

		trap_SendClientCommand("imready");

		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_Debriefing_QCButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_Debriefing_QCButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		CG_QuickMessage_f();
		return qtrue;
	}
	return qfalse;
}

/**
 * @brief CG_Debriefing_NextButton_KeyDown
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_Debriefing_PanelButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		// ignore map vote button selection if we are not in map vote game type
		if (button == &buttonsPanelMapVote && cgs.gametype != GT_WOLF_MAPVOTE)
		{
			return qfalse;
		}

		cgs.dbMode = button->data[3];

		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_Debriefing_NextButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_Debriefing_NextButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		cgs.dbMode = (cgs.dbMode + 1) % 4;

		if (cgs.gametype != GT_WOLF_MAPVOTE && cgs.dbMode == 3)
		{
			cgs.dbMode = 0;
		}

		return qtrue;
	}

	return qfalse;
}

#ifdef FEATURE_PRESTIGE

static qboolean prestigeButtonConfirmation = qfalse;

/**
 * @brief CG_Debriefing_PrestigeButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_Debriefing_PrestigeButton_KeyDown(panel_button_t *button, int key)
{
	int i, j, skillMax, cnt = 0;

	if (key == K_MOUSE1)
	{
		if (!cg.snap)
		{
			return qfalse;
		}

		// count the number of maxed out skills
		for (i = 0; i < SK_NUM_SKILLS; i++)
		{
			skillMax = 0;

			// check skill max level
			for (j = NUM_SKILL_LEVELS - 1; j >= 0; j--)
			{
				if (GetSkillTableData(i)->skillLevels[j] >= 0)
				{
					skillMax = j;
					break;
				}
			}

			if (cgs.clientinfo[cg.clientNum].skill[i] >= skillMax)
			{
				cnt++;
			}
		}

		if (cnt < SK_NUM_SKILLS)
		{
			return qfalse;
		}

		// on first clic on the button, display confirmation message
		// then accept collecting on second clic
		if (!prestigeButtonConfirmation)
		{
			prestigeButtonConfirmation = qtrue;
			return qfalse;
		}

		trap_SendClientCommand("imcollectpr");

		// refresh data
		cgs.dbPrestigeReceived = qfalse;

		// refresh value display immediately to hide delayed effect
		cgs.clientinfo[cg.clientNum].prestige += 1;

		// reset skills client side only to keep current XPs value display
		// server sync will happen at next map
		for (i = 0; i < SK_NUM_SKILLS; i++)
		{
			cgs.clientinfo[cg.clientNum].skill[i] = 0;
		}

		return qtrue;
	}

	return qfalse;
}
#endif

/**
 * @brief CG_Debriefing_VoteButton_Draw
 * @param[in] button
 */
void CG_Debriefing_VoteButton_Draw(panel_button_t *button)
{
	qboolean hilight;
	float    w;

	if (cgs.gametype != GT_WOLF_MAPVOTE)
	{
		return;
	}

	if (!(cg.snap->ps.eFlags & EF_VOTED))
	{
		vec4_t clrBdr = { 0.1f, 0.1f, 0.1f, 0.5f };
		vec4_t clrBck = { 0.3f, 0.3f, 0.3f, 0.4f };

		vec4_t clrBck_hi = { 0.5f, 0.5f, 0.5f, 0.4f };
		vec4_t clrTxt_hi = { 0.9f, 0.9f, 0.f, 1.f };

		clrBck[0] = Q_fabs(sin(cg.time / (float)BLINK_DIVISOR));
		clrBck[3] = Q_fabs(cos(cg.time / (float)BLINK_DIVISOR));

		hilight = BG_CursorInRect(&button->rect);

		w = CG_Text_Width_Ext(button->text, 0.2f, 0, &cgs.media.limboFont2);

		CG_FillRect(button->rect.x, button->rect.y, button->rect.w, button->rect.h, hilight ? clrBck_hi : clrBck);
		CG_DrawRect_FixedBorder(button->rect.x, button->rect.y, button->rect.w, button->rect.h, 1, clrBdr);

		CG_Text_Paint_Ext(button->rect.x + ((button->rect.w + 2) - w) * 0.5f, button->rect.y + 11, 0.19f, 0.19f, hilight ? clrTxt_hi : colorYellow, button->text, 0, 0, 0, &cgs.media.limboFont2);
	}
	else
	{
		CG_PanelButtonsRender_Button_Ext(&button->rect, "MAP VOTE");
	}
}

/**
 * @brief CG_Debriefing_NextButton_Draw
 * @param[in] button
 */
void CG_Debriefing_NextButton_Draw(panel_button_t *button)
{
	CG_PanelButtonsRender_Button(button);
}

#ifdef FEATURE_PRESTIGE
/**
 * @brief CG_Debriefing_PrestigeButton_Draw
 * @param[in] button
 */
void CG_Debriefing_PrestigeButton_Draw(panel_button_t *button)
{
	int i, j, cnt = 0, skillMax;

	if (cgs.gametype == GT_WOLF_CAMPAIGN || cgs.gametype == GT_WOLF_STOPWATCH || cgs.gametype == GT_WOLF_LMS)
	{
		return;
	}

	if (!cgs.prestige)
	{
		return;
	}

	if (cgs.dbSelectedClient != cg.clientNum)
	{
		return;
	}

	// count the number of maxed out skills
	for (i = 0; i < SK_NUM_SKILLS; i++)
	{
		skillMax = 0;

		// check skill max level
		for (j = NUM_SKILL_LEVELS - 1; j >= 0; j--)
		{
			if (GetSkillTableData(i)->skillLevels[j] >= 0)
			{
				skillMax = j;
				break;
			}
		}

		if (cgs.clientinfo[cg.clientNum].skill[i] >= skillMax)
		{
			cnt++;
		}
	}

	if (cnt < SK_NUM_SKILLS)
	{
		return;
	}

	CG_PanelButtonsRender_Button(button);

	// draw the note only if we focus the button
	if (BG_CursorInRect(&button->rect))
	{
		float  h;
		char   *text;
		vec4_t *color;
		vec4_t clrBdr = { 0.5f, 0.5f, 0.5f, 0.5f };
		vec4_t clrBck = { 0.0f, 0.0f, 0.0f, 0.8f };

		h = CG_Text_Height_Ext("A", button->font->scalex, 0, button->font->font);

		// on first clic on the button, display confirmation message
		// then accept collecting on second clic
		if (prestigeButtonConfirmation)
		{
			CG_FillRect(button->rect.x + button->rect.w + 18, button->rect.y - h * 2, button->rect.w * 1.6f, h * 5, clrBck);
			CG_DrawRect_FixedBorder(button->rect.x + button->rect.w + 18, button->rect.y - h * 2, button->rect.w * 1.6f, h * 5, 1, clrBdr);

			text  = "Are you sure?\nClick again to confirm.";
			color = &colorYellow;
		}
		else
		{
			CG_FillRect(button->rect.x + button->rect.w + 18, button->rect.y - h * 2, button->rect.w * 1.6f, h * 11, clrBck);
			CG_DrawRect_FixedBorder(button->rect.x + button->rect.w + 18, button->rect.y - h * 2, button->rect.w * 1.6f, h * 11, 1, clrBdr);

			text  = "You may now collect\na prestige point.\n\nCollection resets\nskill levels.";
			color = &button->font->colour;
		}

		CG_DrawMultilineText(button->rect.x + button->rect.w + 20, button->rect.y, button->rect.w, button->font->scalex, button->font->scaley, *color,
		                     CG_TranslateString(text),
		                     2 * h, 0, 0, ITEM_TEXTSTYLE_SHADOWED, ITEM_ALIGN_LEFT, button->font->font);
	}
	else
	{
		prestigeButtonConfirmation = qfalse;
	}
}
#endif

/**
 * @brief CG_Debriefing_ChatEditFinish
 * @param[in] button
 */
void CG_Debriefing_ChatEditFinish(panel_button_t *button)
{
	char buffer[MAX_EDITFIELD];
	trap_Cvar_VariableStringBuffer(button->text, buffer, MAX_EDITFIELD);

	Q_EscapeUnicodeInPlace(buffer, MAX_EDITFIELD);

	switch (cgs.dbChatMode)
	{
	case 0:
		trap_SendClientCommand(va("say %s", buffer));
		break;
	case 1:
		trap_SendClientCommand(va("say_team %s", buffer));
		break;
	case 2:
		trap_SendClientCommand(va("say_buddy %s", buffer));
		break;
	}

	button->data[2] = 0;

	trap_Cvar_Set(button->text, "");
}

/**
 * @brief CG_Debriefing_CalcCampaignProgress
 * @return
 *
 * @note Unused
 */
float CG_Debriefing_CalcCampaignProgress(void)
{
	int i;

	if (!cgs.campaignInfoLoaded)
	{
		return 0;
	}

	for (i = 0; i < cgs.campaignData.mapCount; i++)
	{
		if (!Q_stricmp(cgs.campaignData.mapnames[i], cgs.rawmapname))
		{
			return (i + 1) / (float)cgs.campaignData.mapCount;
		}
	}

	return 0;
}

/**
 * @brief CG_TeamDebriefing_CalcXP
 * @param[in] team
 * @param[in] mapindex
 * @param[in] skillindex
 * @return
 */
int CG_TeamDebriefing_CalcXP(team_t team, int mapindex, int skillindex)
{
	int j, cnt = 0;

	if (cg_gameType.integer == GT_WOLF_CAMPAIGN)
	{
		int i;

		for (i = 0; i < cgs.campaignData.mapCount; i++)
		{
			if (mapindex != -1 && i != mapindex)
			{
				continue;
			}

			for (j = 0; j < SK_NUM_SKILLS; j++)
			{
				if (skillindex != -1 && j != skillindex)
				{
					continue;
				}

				cnt += team == TEAM_AXIS ? cgs.tdbAxisMapsXP[j][i] : cgs.tdbAlliedMapsXP[j][i];
			}
		}
	}
	else if (cg_gameType.integer == GT_WOLF || cg_gameType.integer == GT_WOLF_STOPWATCH || cg_gameType.integer == GT_WOLF_MAPVOTE)
	{
		for (j = 0; j < SK_NUM_SKILLS; j++)
		{
			if (skillindex != -1 && j != skillindex)
			{
				continue;
			}

			cnt += team == TEAM_AXIS ? cgs.tdbAxisMapsXP[j][0] : cgs.tdbAlliedMapsXP[j][0];
		}
	}

	return cnt;
}

/**
 * @brief CG_TeamDebriefingTeamSkillXP_Draw
 * @param[in] button
 */
void CG_TeamDebriefingTeamSkillXP_Draw(panel_button_t *button)
{
	team_t team = button->data[0] == 0 ? TEAM_AXIS : TEAM_ALLIES;
	int    xp;

	if (button->data[1] == SK_NUM_SKILLS)
	{
		xp = CG_TeamDebriefing_CalcXP(team, cgs.tdbSelectedMap - 1, -1);
	}
	else
	{
		xp = CG_TeamDebriefing_CalcXP(team, cgs.tdbSelectedMap - 1, button->data[1]);
	}

	CG_Text_Paint_Ext(button->rect.x, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, va("%i", xp), 0, 0, 0, button->font->font);
}

/**
 * @brief CG_PanelButtonsRender_Button_Ext
 * @param[in] r
 * @param[in] text
 */
void CG_PanelButtonsRender_Button_Ext(rectDef_t *r, const char *text)
{
	/* VanguardMod stage 3: the button of the redesigned menus (vg_shell.h
	 * VG_BUTTON): dark face, 1 px border, red face under the mouse,
	 * letter-spaced capitals, translated (the debriefing's button texts
	 * are upstream msgids; the stock code drew them untranslated). */
	qboolean hilight = BG_CursorInRect(r);

	CG_FillRect(r->x, r->y, r->w, r->h, hilight ? vg_lookRedFill : vg_lookCard);
	CG_DrawRect_FixedBorder(r->x, r->y, r->w, r->h, 1, hilight ? vg_lookRed : vg_lookBorder);

	if (text)
	{
		CG_VgLook_Text(r->x + r->w * .5f, r->y + r->h * .5f + 3.5f, CG_TranslateString(text), .16f, hilight ? colorWhite : vg_lookText,
		               ITEM_ALIGN_CENTER, r->w - 6.f, 1.2f, &cgs.media.limboFont1);
	}
}

/**
 * @brief CG_PanelButtonsRender_Button
 * @param[in] button
 */
void CG_PanelButtonsRender_Button(panel_button_t *button)
{
	CG_PanelButtonsRender_Button_Ext(&button->rect, button->text);
}

/**
 * @brief CG_PanelButtonsRender_Window_Ext
 * @param[in] r
 * @param[in] text
 * @param[in] align
 * @param[in] innerheight
 * @param[in] fontscale
 * @param[in] yofs
 */
void CG_PanelButtonsRender_Window_Ext(rectDef_t *r, const char *text, int align, int innerheight, float fontscale, int yofs)
{
	/* VanguardMod stage 3: a card of the redesigned menus with its title
	 * as a small-caps section label (mockup "ROLL OF HONOR") instead of
	 * the stock green title bar. innerheight / fontscale / yofs keep
	 * their meaning for the label's place (the content below it was laid
	 * out for the stock title bar, so the label stays in that band). A
	 * zero-size window draws nothing (the hidden PANELS window). */
	float x;

	if (r->w <= 0.f || r->h <= 0.f)
	{
		return;
	}
	CG_VgLook_Panel(r->x, r->y, r->w, r->h, NULL);
	(void)fontscale;

	if (text)
	{
		text = CG_TranslateString(text);
		if (align == ITEM_ALIGN_CENTER)
		{
			x = r->x + r->w * .5f;
		}
		else if (align == ITEM_ALIGN_RIGHT)
		{
			x = r->x + r->w - 8.f;
		}
		else
		{
			x = r->x + 8.f;
		}
		CG_VgLook_Label(x, r->y + yofs, text, .11f, vg_lookMuted, align == ITEM_ALIGN_CENTER || align == ITEM_ALIGN_RIGHT ? align : ITEM_ALIGN_LEFT);
		CG_VgLook_Line(r->x + 1.f, r->y + 2.f + innerheight, r->w - 2.f);
	}
}

/**
 * @brief CG_PanelButtonsRender_Window
 * @param[in] button
 */
void CG_PanelButtonsRender_Window(panel_button_t *button)
{
	CG_PanelButtonsRender_Window_Ext(&button->rect, button->text, button->data[0], 12, 0.19f, 11);
}

/**
 * @brief CG_Debriefing_WinStringForTeam
 * @param[in] team
 * @return
 */
const char *CG_Debriefing_WinStringForTeam(team_t team)
{
	switch (team)
	{
	case TEAM_ALLIES:
		return (CG_TranslateString("ALLIES WIN!"));
	case TEAM_AXIS:
		return (CG_TranslateString("AXIS WIN!"));
	default:
		return (CG_TranslateString("IT'S A TIE!"));
	}
}

/**
 * @brief CG_Debriefing_MissionTitle_Draw
 * @param[in] button
 */
void CG_Debriefing_MissionTitle_Draw(panel_button_t *button)
{
	const char *s;
	float      x, w;
	int        secs;

	if (cg_gameType.integer == GT_WOLF_STOPWATCH)
	{
		int defender, winner;

		s        = CG_ConfigString(CS_MULTI_INFO);
		defender = Q_atoi(Info_ValueForKey(s, "d")); // defender

		s      = CG_ConfigString(CS_MULTI_MAPWINNER);
		winner = Q_atoi(Info_ValueForKey(s, "w"));

		if (cgs.currentRound)
		{
			// first round
			s = va(CG_TranslateString("CLOCK IS NOW SET TO ^7%s^9!"), CG_Debriefing_TimeToString(cgs.nextTimeLimit * 60000.f)); // 60.f * 1000.f
		}
		else
		{
			// second round
			if (!defender)
			{
				if (winner != defender)
				{
					s = CG_TranslateString("ALLIES SUCCESSFULLY BEAT THE CLOCK!");
				}
				else
				{
					s = CG_TranslateString("ALLIES COULDN'T BEAT THE CLOCK!");
				}
			}
			else
			{
				if (winner != defender)
				{
					s = CG_TranslateString("AXIS SUCCESSFULLY BEAT THE CLOCK!");
				}
				else
				{
					s = CG_TranslateString("AXIS COULDN'T BEAT THE CLOCK!");
				}
			}
		}
		CG_PanelButtonsRender_Window_Ext(&button->rect, s, 0, 18, 0.25f, 16);
	}
	else if (cg_gameType.integer == GT_WOLF_CAMPAIGN)
	{
		CG_PanelButtonsRender_Window_Ext(&button->rect, CG_Debriefing_WinStringForTeam(CG_Debriefing_FindWinningTeamForMap()), 0, 18, 0.25f, 16);

		s = va(CG_TranslateString("CAMPAIGN STATUS: %s"), CG_Debriefing_WinStringForTeam(CG_Debriefing_FindOveralWinningTeam()));
		w = CG_Text_Width_Ext(s, 0.25f, 0, &cgs.media.limboFont1);
		CG_Text_Paint_Ext(button->rect.x + (button->rect.w - w) * 0.5f, button->rect.y + 16, 0.25f, 0.25f, clrTxtBck, s, 0, 0, 0, &cgs.media.limboFont1);
	}
	else if (cg_gameType.integer == GT_WOLF_MAPVOTE)
	{
		CG_PanelButtonsRender_Window_Ext(&button->rect, CG_Debriefing_WinStringForTeam(CG_Debriefing_FindWinningTeamForMap()), 0, 18, 0.25f, 16);

		if (cg.snap->ps.eFlags & EF_VOTED)
		{
			s = va("^2%s", CG_TranslateString("VOTED"));
		}
		else
		{
			s = va("^3%s", CG_TranslateString("VOTE NOW"));
		}
		w = CG_Text_Width_Ext(s, 0.25f, 0, &cgs.media.limboFont1);
		CG_Text_Paint_Ext(button->rect.x + (button->rect.w - w) * 0.5f, button->rect.y + 16, 0.25f, 0.25f, clrTxtBck, s, 0, 0, 0, &cgs.media.limboFont1);
	}
	else
	{
		CG_PanelButtonsRender_Window_Ext(&button->rect, CG_Debriefing_WinStringForTeam(CG_Debriefing_FindOveralWinningTeam()), 0, 18, 0.25f, 16);
	}

	secs = MAX(60 - (cg.time - cgs.intermissionStartTime) / 1000, 0);

	s = va("%s%i ^9%s", secs < 4 ? "^1" : "^2", secs, secs > 1 ? CG_TranslateString("SECS TO NEXT MAP") : CG_TranslateString("SEC TO NEXT MAP"));

	w = CG_Text_Width_Ext(s, 0.25f, 0, &cgs.media.limboFont1);
	x = button->rect.x + button->rect.w - w - 4;

	CG_Text_Paint_Ext(x, button->rect.y + 16, 0.25f, 0.25f, clrTxtBck, s, 0, 0, 0, &cgs.media.limboFont1);
}

const char *awardNames[NUM_ENDGAME_AWARDS] =
{
#ifdef FEATURE_PRESTIGE
	"Most Prestigious Player",
#endif
	"Highest Ranking Officer",
#ifdef FEATURE_RATING
	"Highest Skill Rating",
#endif
	"Highest Experience Points",
	"Most Highly Decorated",
	"Highest Fragger",
	"Most Assists",
	"Highest Battle Sense",
	"Best Engineer",
	"Best Medic",
	"Best Field Ops",
	"Highest Light Weapons",
	"Best Soldier",
	"Best Covert Ops",
	"Highest Accuracy",
	"Highest Headshots Percentage",
	"Best Survivor",
	"Most Damage Given",
	"Most Gibs",
	"Most Selfkills",
	"Most Deaths",
	"I Ain't Got No Friends Award",
	"Welcome Newbie! Award",
	/* VanguardMod v0.15.0: most dog tags collected (fun feature
	 * vg_fun_dogtags), see NUM_ENDGAME_AWARDS in cg_local.h. Marked with
	 * _() so tools/vg_i18n_extract.py puts it into our catalogue; the
	 * draw code below translates every name with CG_TranslateString. */
	_("Soul Collector"),
	/* Game mode Blueprint (cg_vg_blueprint.c, bg_vg_blueprint.h): the
	 * most built stage shares, the most delivered salvage, the most
	 * successful sabotages of the map; VG_NUM_BP_AWARDS in cg_local.h. */
	_("Master Builder"),
	_("Pack Mule"),
	_("Saboteur"),
};

/**
 * @brief CG_Debriefing_Awards_Draw
 * @param[in] button
 */
void CG_Debriefing_Awards_Draw(panel_button_t *button)
{
	int   i, j;
	float y = button->rect.y + 1;

	// fallback - should be done already
	if (!cgs.dbAwardsParsed)
	{
		CG_Debriefing_ParseAwards();
	}

	for (i = 0, j = 0; i < NUM_ENDGAME_AWARDS && j < NUMSHOW_ENDGAME_AWARDS; ++i)
	{
		if (i + cgs.dbAwardsListOffset >= NUM_ENDGAME_AWARDS)
		{
			break;
		}

		if (cgs.dbAwardTeams[i + cgs.dbAwardsListOffset] == TEAM_FREE)
		{
			continue;
		}

		switch (cgs.dbAwardTeams[i + cgs.dbAwardsListOffset])
		{
		case TEAM_AXIS:
			CG_DrawPic(button->rect.x + 6, y + 2, 18, 12, cgs.media.axisFlag);
			break;
		case TEAM_ALLIES:
			CG_DrawPic(button->rect.x + 6, y + 2, 18, 12, cgs.media.alliedFlag);
			break;
		case TEAM_SPECTATOR: // fall through
		default:
			CG_DrawPic(button->rect.x + 6, y + 2, 18, 12, cgs.media.limboTeamButtonBack_on);
			CG_DrawPic(button->rect.x + 6, y + 2, 18, 12, cgs.media.limboTeamButtonSpec); // TEAM_FREE shouldn't occur
			break;
		}

		CG_Text_Paint_Ext(button->rect.x + 28, y + 11, 0.19f, 0.19f, clrTxtBck, CG_TranslateString(awardNames[i + cgs.dbAwardsListOffset]), 0, 0, 0, &cgs.media.limboFont2);
		CG_Text_Paint_Ext(button->rect.x + 28 + 180, y + 11, 0.19f, 0.19f, clrTxtBck, va("^7%s", cgs.dbAwardNames[i + cgs.dbAwardsListOffset]), 0, 0, 0, &cgs.media.limboFont2);
		y += 16;

		++j;
	}
}

/**
 * @brief CG_Debriefing_Maps_Draw
 * @param[in] button
 */
void CG_Debriefing_Maps_Draw(panel_button_t *button)
{
	vec4_t clrBck = { 0.3f, 0.3f, 0.3f, 0.4f };

	if (cg_gameType.integer == GT_WOLF_CAMPAIGN)
	{
		float      y, w;
		int        i;
		const char *str;

		if (!cgs.campaignInfoLoaded)
		{
			return;
		}

		if (cgs.tdbSelectedMap == 0)
		{
			CG_FillRect(button->rect.x + 2, button->rect.y + 2, button->rect.w - 4, 12, clrBck);
		}
		CG_Text_Paint_Ext(button->rect.x + 4, button->rect.y + 11, 0.19f, 0.19f, clrTxtBck, va(CG_TranslateString("Campaign: %s"), cgs.campaignData.campaignName), 0, 0, 0, &cgs.media.limboFont2);

		y = button->rect.y + 14;
		for (i = 0; i < cgs.campaignData.mapCount; i++)
		{
			if (cgs.tdbSelectedMap == i + 1)
			{
				CG_FillRect(button->rect.x + 2, y + 2, button->rect.w - 4, 12, clrBck);
			}

			CG_Text_Paint_Ext(button->rect.x + 8, y + 11, 0.19f, 0.19f, clrTxtBck, va("%s", cgs.campaignData.arenas[i].longname), 0, 0, 0, &cgs.media.limboFont2);

			if (i <= cgs.currentCampaignMap)
			{
				str = CG_Debriefing_WinStringForTeam(CG_Debriefing_FindWinningTeamForPos(i + 1));

				w = CG_Text_Width_Ext(str, 0.2f, 0, &cgs.media.limboFont2);
				CG_Text_Paint_Ext(button->rect.x + button->rect.w - w - 8, y + 11, 0.19f, 0.19f, clrTxtBck, str, 0, 0, 0, &cgs.media.limboFont2);
			}

			y += 13;
		}
	}
}

/**
 * @brief CG_Debriefing_Mission_Draw
 * @param[in] button
 */
void CG_Debriefing_Mission_Draw(panel_button_t *button)
{
	static qhandle_t pinAxis = 0, pinAllied = 0, pinNeutral = 0;

	if (!pinAxis)
	{
		pinAxis = trap_R_RegisterShaderNoMip("gfx/loading/pin_axis");
	}

	if (!pinAllied)
	{
		pinAllied = trap_R_RegisterShaderNoMip("gfx/loading/pin_allied");
	}

	if (!pinNeutral)
	{
		pinNeutral = trap_R_RegisterShaderNoMip("gfx/loading/pin_neutral");
	}

	if (cg_gameType.integer == GT_WOLF_CAMPAIGN)
	{
		if (!cgs.campaignInfoLoaded)
		{
			return;
		}

		if (cgs.campaignData.mapTC[0][0] != 0.f && cgs.campaignData.mapTC[1][0] != 0.f)
		{
			float  x, y, w;
			vec4_t colourFadedBlack = { 0.f, 0.f, 0.f, 0.4f };
			int    i;

			CG_DrawPicST(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.campaignData.mapTC[0][0] / 1024.f, cgs.campaignData.mapTC[0][1] / 1024.f, cgs.campaignData.mapTC[1][0] / 1024.f, cgs.campaignData.mapTC[1][1] / 1024.f, trap_R_RegisterShaderNoMip("gfx/loading/camp_map"));

			for (i = cgs.campaignData.mapCount - 1; i >= 0; i--)
			{
				x = button->rect.x + ((cgs.campaignData.arenas[i].mappos[0] - cgs.campaignData.mapTC[0][0]) / 650.f * button->rect.w);
				y = button->rect.y + ((cgs.campaignData.arenas[i].mappos[1] - cgs.campaignData.mapTC[0][1]) / 650.f * button->rect.h);

				w = CG_Text_Width_Ext(cgs.campaignData.arenas[i].longname, 0.2f, 0, &cgs.media.limboFont2);

				// Pin half width is 12
				// Pin left margin is 3
				// Pin right margin is 0
				// Text margin is 2
				if (x + 14 + w > button->rect.x + button->rect.w)
				{
					// x - pinhwidth (12) - pin left margin (3) - w - text margin (2) => x - w - 17
					CG_FillRect(x - w - 17 + 1, y - 6 + 1, 17 + w, 12, colourFadedBlack);
					CG_FillRect(x - w - 17, y - 6, 17 + w, 12, colorBlack);
				}
				else
				{
					// Width = pinhwidth (12) + pin right margin (0) + w + text margin (2) = 14 + w
					CG_FillRect(x + 1, y - 6 + 1, 14 + w, 12, colourFadedBlack);
					CG_FillRect(x, y - 6, 14 + w, 12, colorBlack);
				}

				switch (CG_Debriefing_FindWinningTeamForPos(i + 1))
				{
				case TEAM_AXIS:
					CG_DrawPic(x - 12, y - 12, 24, 24, pinAxis);
					break;
				case TEAM_ALLIES:
					CG_DrawPic(x - 12, y - 12, 24, 24, pinAllied);
					break;
				default:
					CG_DrawPic(x - 12, y - 12, 24, 24, pinNeutral);
					break;
				}

				if (x + 14 + w > button->rect.x + button->rect.w)
				{
					CG_Text_Paint_Ext(x - w - 15, y + 3, 0.2f, 0.2f, colorWhite, cgs.campaignData.arenas[i].longname, 0, 0, 0, &cgs.media.limboFont2);
				}
				else
				{
					CG_Text_Paint_Ext(x + 12, y + 3, 0.2f, 0.2f, colorWhite, cgs.campaignData.arenas[i].longname, 0, 0, 0, &cgs.media.limboFont2);
				}
			}

			if (cgs.tdbSelectedMap)
			{
				x = button->rect.x + ((cgs.campaignData.arenas[cgs.tdbSelectedMap - 1].mappos[0] - cgs.campaignData.mapTC[0][0]) / 650.f * button->rect.w);
				y = button->rect.y + ((cgs.campaignData.arenas[cgs.tdbSelectedMap - 1].mappos[1] - cgs.campaignData.mapTC[0][1]) / 650.f * button->rect.h);

				switch (CG_Debriefing_FindWinningTeamForPos(cgs.tdbSelectedMap))
				{
				case TEAM_AXIS:
					CG_DrawPic(x - 12, y - 12, 24, 24, pinAxis);
					break;
				case TEAM_ALLIES:
					CG_DrawPic(x - 12, y - 12, 24, 24, pinAllied);
					break;
				default:
					CG_DrawPic(x - 12, y - 12, 24, 24, pinNeutral);
					break;
				}
			}
		}
		else
		{
			CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, trap_R_RegisterShaderNoMip("menu/art/unknownmap"));
		}
		return;
	}

	if (!cgs.arenaInfoLoaded)
	{
		return;
	}

	if (cgs.arenaData.mappos[0] != 0.f && cgs.arenaData.mappos[1] != 0.f)
	{
		float            x, y, w;
		vec2_t           tl, br;
		vec4_t           colourFadedBlack = { 0.f, 0.f, 0.f, 0.4f };
		static qhandle_t campMap          = 0;

		tl[0] = cgs.arenaData.mappos[0] - .5f * 650.f;
		if (tl[0] < 0)
		{
			tl[0] = 0;
		}
		br[0] = tl[0] + 650.f;
		if (br[0] > 1024.f)
		{
			br[0] = 1024.f;
			tl[0] = br[0] - 650.f;
		}

		tl[1] = cgs.arenaData.mappos[1] - .5f * 650.f;
		if (tl[1] < 0)
		{
			tl[1] = 0;
		}
		br[1] = tl[1] + 650.f;
		if (br[1] > 1024.f)
		{
			br[1] = 1024.f;
			tl[1] = br[1] - 650.f;
		}

		if (!campMap)
		{
			campMap = trap_R_RegisterShaderNoMip("gfx/loading/camp_map");
		}

		CG_DrawPicST(button->rect.x, button->rect.y, button->rect.w, button->rect.h, tl[0] / 1024.f, tl[1] / 1024.f, br[0] / 1024.f, br[1] / 1024.f, campMap);

		x = button->rect.x + ((cgs.arenaData.mappos[0] - tl[0]) / 650.f * button->rect.w);
		y = button->rect.y + ((cgs.arenaData.mappos[1] - tl[1]) / 650.f * button->rect.h);

		w = CG_Text_Width_Ext(cgs.arenaData.longname, 0.2f, 0, &cgs.media.limboFont2);

		// Pin half width is 12
		// Pin left margin is 3
		// Pin right margin is 0
		// Text margin is 2
		if (x + 14 + w > button->rect.x + button->rect.w)
		{
			// x - pinhwidth (12) - pin left margin (3) - w - text margin (2) => x - w - 17
			CG_FillRect(x - w - 17 + 1, y - 6 + 1, 17 + w, 12, colourFadedBlack);
			CG_FillRect(x - w - 17, y - 6, 17 + w, 12, colorBlack);
		}
		else
		{
			// Width = pinhwidth (12) + pin right margin (0) + w + text margin (2) = 14 + w
			CG_FillRect(x + 1, y - 6 + 1, 14 + w, 12, colourFadedBlack);
			CG_FillRect(x, y - 6, 14 + w, 12, colorBlack);
		}

		switch (CG_Debriefing_FindWinningTeam())
		{
		case TEAM_AXIS:
			CG_DrawPic(x - 12, y - 12, 24, 24, pinAxis);
			break;
		case TEAM_ALLIES:
			CG_DrawPic(x - 12, y - 12, 24, 24, pinAllied);
			break;
		default:
			CG_DrawPic(x - 12, y - 12, 24, 24, pinNeutral);
			break;
		}

		if (x + 14 + w > button->rect.x + button->rect.w)
		{
			CG_Text_Paint_Ext(x - w - 15, y + 3, 0.2f, 0.2f, colorWhite, cgs.arenaData.longname, 0, 0, 0, &cgs.media.limboFont2);
		}
		else
		{
			CG_Text_Paint_Ext(x + 12, y + 3, 0.2f, 0.2f, colorWhite, cgs.arenaData.longname, 0, 0, 0, &cgs.media.limboFont2);
		}
	}
	else
	{
		CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, trap_R_RegisterShaderNoMip("menu/art/unknownmap"));
	}
}

/**
 * @brief CG_Debriefing_FindWinningTeamForMap
 * @return
 */
team_t CG_Debriefing_FindWinningTeamForMap(void)
{
	const char *s   = CG_ConfigString(CS_MULTI_MAPWINNER);
	const char *buf = Info_ValueForKey(s, "w");

	/* VanguardMod: tied round wins of a round mode are a tie, although
	 * the configstring keeps the map's own winner (CG_VG_Mode_MapTied in
	 * cg_vg_mode.c; the stock mission title panels use this too). */
	if (atoi(buf) == -1 || CG_VG_Mode_MapTied())
	{
	}
	else if (atoi(buf))
	{
		return TEAM_ALLIES;
	}
	else
	{
		return TEAM_AXIS;
	}

	return TEAM_FREE;
}

/**
 * @brief CG_Debriefing_FindWinningTeamForPos
 * @param pos
 * @return
 */
team_t CG_Debriefing_FindWinningTeamForPos(int pos)
{
	if (cg_gameType.integer == GT_WOLF_CAMPAIGN)
	{
		if (pos == 0)
		{
//          if( cgs.campaignData.mapCount == cgs.currentCampaignMap ) {
			int i;
			int axiswins = 0, alliedwins = 0;

			for (i = 0; i < cgs.campaignData.mapCount; i++)
			{
				if (cg.teamWonRounds[1] & (1 << i))
				{
					axiswins++;
				}
				else if (cg.teamWonRounds[0]  & (1 << i))
				{
					alliedwins++;
				}
			}

			if (axiswins > alliedwins)
			{
				return TEAM_AXIS;
			}
			else if (alliedwins > axiswins)
			{
				return TEAM_ALLIES;
			}
			/*          } else {
			                const char* s = CG_ConfigString( CS_MULTI_MAPWINNER );
			                const char* buf = Info_ValueForKey( s, "w" );

			                if( Q_atoi( buf ) == -1 ) {
			                } else if( Q_atoi( buf ) ) {
			                    return TEAM_ALLIES;
			                } else {
			                    return TEAM_AXIS;
			                }
			            }*/
		}
		else
		{
			if (cg.teamWonRounds[1] & (1 << (pos - 1)))
			{
				return TEAM_AXIS;
			}
			else if (cg.teamWonRounds[0]  & (1 << (pos - 1)))
			{
				return TEAM_ALLIES;
			}
		}
	}
	else if (cg_gameType.integer == GT_WOLF || cg_gameType.integer == GT_WOLF_LMS || cg_gameType.integer == GT_WOLF_MAPVOTE)
	{
		const char *s   = CG_ConfigString(CS_MULTI_MAPWINNER);
		const char *buf = Info_ValueForKey(s, "w");

		if (atoi(buf) == -1)
		{
		}
		else if (atoi(buf))
		{
			return TEAM_ALLIES;
		}
		else
		{
			return TEAM_AXIS;
		}
	}
	else if (cg_gameType.integer == GT_WOLF_STOPWATCH)
	{
		int        defender, winner;
		const char *s;

		s        = CG_ConfigString(CS_MULTI_INFO);
		defender = Q_atoi(Info_ValueForKey(s, "d")); // defender

		s      = CG_ConfigString(CS_MULTI_MAPWINNER);
		winner = Q_atoi(Info_ValueForKey(s, "w"));

		if (!cgs.currentRound)
		{
			// second round
			if (!defender)
			{
				if (winner != defender)
				{
					return TEAM_ALLIES;
				}
				else
				{
					return TEAM_AXIS;
				}
			}
			else
			{
				if (winner != defender)
				{
					return TEAM_AXIS;
				}
				else
				{
					return TEAM_ALLIES;
				}
			}
		}
	}

	return TEAM_FREE;
}

/**
 * @brief CG_Debriefing_FindOveralWinningTeam
 * @return
 */
team_t CG_Debriefing_FindOveralWinningTeam(void)
{
	return CG_Debriefing_FindWinningTeamForPos(0);
}

/**
 * @brief CG_Debriefing_FindWinningTeam
 * @return
 */
team_t CG_Debriefing_FindWinningTeam(void)
{
	if (cg_gameType.integer == GT_WOLF_CAMPAIGN)
	{
		return CG_Debriefing_FindWinningTeamForPos(cgs.tdbSelectedMap);
	}

	return CG_Debriefing_FindOveralWinningTeam();
}

/**
 * @brief CG_Debriefing_Maps_KeyDown
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_Debriefing_Maps_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		if (cg_gameType.integer == GT_WOLF_CAMPAIGN)
		{
			int pos = ((cgs.cursorY - button->rect.y) / 14) + cgs.tdbMapListOffset;

			if (pos < 0 || pos > cgs.currentCampaignMap + 1)
			{
				return qfalse;
			}

			cgs.tdbSelectedMap = pos;
		}

		return qtrue;
	}

	return qfalse;
}

const int skillPositions[SK_NUM_SKILLS + 1] =
{
	0,
	55,
	110,
	150,
	200,
	250,
	290,
	330,
};

/**
 * @brief CG_Debriefing_TeamSkillHeaders_Draw
 * @param[in] button
 */
void CG_Debriefing_TeamSkillHeaders_Draw(panel_button_t *button)
{
	if (cg_gameType.integer == GT_WOLF_LMS)
	{
		return;
	}

	{
		int i;

		for (i = 0; i <= SK_NUM_SKILLS; i++)
		{
			if (i == SK_NUM_SKILLS)
			{
				const char *str = "Total";
				float      w    = CG_Text_Width_Ext(str, 0.175f, 0, &cgs.media.limboFont2);

				CG_Text_Paint_Ext(button->rect.x + 55 + skillPositions[i] - (w * 0.5f), button->rect.y + 5, 0.2f, 0.2f, clrTxtBck, str, 0, 0, 0, &cgs.media.limboFont2);
			}
			else
			{
				CG_DrawPic(button->rect.x + 50 + skillPositions[i], button->rect.y - 8, 20, 20, cgs.media.skillPics[i]);
			}
		}
	}
}

/**
 * @brief CG_Debriefing_TeamSkillXP_Draw
 * @param[in] button
 */
void CG_Debriefing_TeamSkillXP_Draw(panel_button_t *button)
{
	team_t winner = CG_Debriefing_FindOveralWinningTeam();
	team_t team;
	float  scale;
	int    xp, i;

	if (cg_gameType.integer == GT_WOLF_LMS)
	{
		return;
	}

	if (button->data[0])
	{
		team = winner == TEAM_AXIS ? TEAM_ALLIES : TEAM_AXIS;
	}
	else
	{
		team = winner == TEAM_AXIS ? TEAM_AXIS : TEAM_ALLIES;
	}

	if (team == winner)
	{
		scale = 0.225f;
	}
	else
	{
		scale = 0.175f;
	}

	switch (team)
	{
	case TEAM_AXIS:
		CG_Text_Paint_Ext(button->rect.x, button->rect.y + 11, scale, scale, clrTxtBck, "Axis", 0, 0, 0, &cgs.media.limboFont2);
		break;
	default:
		CG_Text_Paint_Ext(button->rect.x, button->rect.y + 11, scale, scale, clrTxtBck, "Allies", 0, 0, 0, &cgs.media.limboFont2);
		break;
	}

	for (i = 0; i <= SK_NUM_SKILLS; i++)
	{
		float      w;
		const char *str;

		if (i == SK_NUM_SKILLS)
		{
			xp = CG_TeamDebriefing_CalcXP(team, cgs.tdbSelectedMap - 1, -1);
		}
		else
		{
			xp = CG_TeamDebriefing_CalcXP(team, cgs.tdbSelectedMap - 1, i);
		}

		str = va("%i", xp);

		w = CG_Text_Width_Ext(str, scale, 0, &cgs.media.limboFont2);

		CG_Text_Paint_Ext(button->rect.x + 60 + skillPositions[i] - (w * 0.5f), button->rect.y + 11, scale, scale, clrTxtBck, str, 0, 0, 0, &cgs.media.limboFont2);
	}
}

/**
 * @brief CG_parseMapVoteListInfo
 */
void CG_parseMapVoteListInfo()
{
	int i;
	int numArgs =
#ifdef FEATURE_RATING
		cgs.skillRating ? 5 :
#endif
		4;

	cgs.dbNumMaps = (trap_Argc() - 2) / numArgs;

	if (atoi(CG_Argv(1)))
	{
		cgs.dbMapMultiVote = qtrue;
	}

	for (i = 0; i < cgs.dbNumMaps; i++)
	{
		char *s;

		Q_strncpyz(cgs.dbMaps[i], CG_Argv((i * numArgs) + 2),
		           sizeof(cgs.dbMaps[0]));
		cgs.dbMapVotes[i]          = 0;
		cgs.dbMapID[i]             = Q_atoi(CG_Argv((i * numArgs) + 3));
		cgs.dbMapLastPlayedList[i] = Q_atoi(CG_Argv((i * numArgs) + 4));
		cgs.dbMapTimesPlayed[i]    = Q_atoi(CG_Argv((i * numArgs) + 5));

#ifdef FEATURE_RATING
		if (cgs.skillRating)
		{
			cgs.dbMapBias[i] = Q_atof(CG_Argv((i * numArgs) + 6));
		}
#endif

		if (CG_FindArenaInfo(va("scripts/%s.arena", cgs.dbMaps[i]),
		                     cgs.dbMaps[i], &cgs.arenaData))
		{
			Q_strncpyz(cgs.dbMapDispName[i],
			           cgs.arenaData.longname,
			           sizeof(cgs.dbMapDispName[i]));

			Q_strncpyz(cgs.dbMapDescription[i],
			           cgs.arenaData.description,
			           sizeof(cgs.dbMapDescription[i]));

			while ((s = strchr(cgs.dbMapDescription[i], '*')))
			{
				*s = '\n';
			}

			BG_FitTextToWidth_Ext(cgs.dbMapDescription[i], mapVoteNamesList.font->scalex, 620 - DB_MAPVOTE_X2, sizeof(cgs.dbMapDescription[i]), mapVoteNamesList.font->font);
		}
		else
		{
			Q_strncpyz(cgs.dbMapDispName[i],
			           cgs.dbMaps[i],
			           sizeof(cgs.dbMapDispName[i]));

			Q_strncpyz(cgs.dbMapDescription[i],
			           "No description available",
			           sizeof(cgs.dbMapDescription[i]));
		}

		if ((cgs.dbMapLastPlayed == -1 || cgs.dbMapLastPlayedList[cgs.dbMapLastPlayed] > cgs.dbMapLastPlayedList[i])
		    && cgs.dbMapLastPlayedList[i] > 0)
		{
			cgs.dbMapLastPlayed = i;
		}
	}

	CG_LocateArena();

	cgs.dbMapListReceived = qtrue;

	return;
}

/**
 * @brief CG_parseMapVoteHistory
 */
void CG_parseMapVoteHistory()
{
	unsigned int i;

	memset(cgs.dbMapsHistory, -1, sizeof(cgs.dbMapsHistory));
	memset(cgs.dbMapsHistoryList, 0, sizeof(cgs.dbMapsHistoryList));

	cgs.dbMapsHistoryCount = trap_Argc() - 1;

	for (i = 0; i < cgs.dbMapsHistoryCount && i < MAX_HISTORY_MAPS; i++)
	{
		cgs.dbMapsHistory[i] = Q_atoi(CG_Argv(i + 1));

		if (cgs.dbMapsHistory[i] != -1 && cgs.dbMapsHistory[i] < cgs.dbNumMaps)
		{
			++(cgs.dbMapsHistoryList[cgs.dbMapsHistory[i]]);
		}
	}

	cgs.dbMapHistoryReceived = qtrue;
}

/**
 * @brief CG_parseMapVoteTally
 */
void CG_parseMapVoteTally()
{
	int i, j, numMaps;

	cgs.dbMapVotesSum = 0;
	Com_Memset(cgs.dbSortedVotedMapsByTotal, -1, sizeof(cgs.dbSortedVotedMapsByTotal));

	cgs.dbMapVoterCount  = Q_atoi(CG_Argv(1));
	cgs.dbMapPlayerCount = Q_atoi(CG_Argv(2));
	cgs.dbMapMinAge      = Q_atoi(CG_Argv(3));

	numMaps = (trap_Argc() - 4);
	for (i = 0; i < numMaps; i++)
	{
		cgs.dbMapVotes[i]  = Q_atoi(CG_Argv(i + 4));
		cgs.dbMapVotesSum += cgs.dbMapVotes[i];

		// sort voted maps by total votes accumulated
		for (j = 0; j < MAX_VOTE_MAPS; j++)
		{
			if (cgs.dbSortedVotedMapsByTotal[j].totalVotes < cgs.dbMapVotes[i])
			{
				if (j != MAX_VOTE_MAPS - 1 && cgs.dbSortedVotedMapsByTotal[j].totalVotes != -1)
				{
					memmove(&cgs.dbSortedVotedMapsByTotal[j + 1], &cgs.dbSortedVotedMapsByTotal[j], sizeof(sortedVotedMapByTotal_s) * (MAX_VOTE_MAPS - j - 1));
				}

				cgs.dbSortedVotedMapsByTotal[j].mapID      = i;
				cgs.dbSortedVotedMapsByTotal[j].totalVotes = cgs.dbMapVotes[i];
				break;
			}
		}
	}

	cgs.dbVoteTallyReceived = qtrue;

	return;
}

/*
 * ===================================================================
 * VanguardMod menu/UI redesign stage 3 (owner-approved mockup
 * "awards", 2026-12-07): the debriefing in the look of the redesigned
 * menus.
 *
 *   - top bar: DEBRIEFING with the panel and map as crumb, the winner
 *     big in the middle (team colour) with mission time and the time to
 *     the next map, the player with XP and rank on the right;
 *   - PANELS rail on the left (SCOREBOARD, AWARDS, STATS, MAP VOTE) on
 *     wide screens; on narrower ones (4:3, 5:4, 16:10) the same entries
 *     are a tab row under the top bar, because the stock 640-unit panels
 *     need the full width there;
 *   - content: the stock panels (moved as one block, CG_VgDb_OffX /
 *     vg_dbDY) in the card look, the awards as cards (CG_VgDb_AwardCards),
 *     the scoreboard as the redesigned team cards (cg_scoreboard.c);
 *   - bottom: the chat lines and one button row: chat target, chat
 *     input, QUICK CHAT, READY (red), NEXT.
 * Every stock button keeps its key handler; only rects and looks change.
 * Between the top bar and the content is a free strip for the game
 * mode's map result (cg_vg_mode.c asks CG_VgDebriefing_ModeBarY).
 * ===================================================================
 */

#define VG_DB_RAIL_X    16.f
#define VG_DB_RAIL_W    133.f   /* 300 px in the 1080p mockup */
#define VG_DB_CX        171.f   /* content left edge on wide screens (384 px) */
#define VG_DB_PANEL_W   620.f   /* the stock panels span x 10..630 */
#define VG_DB_ROW_Y     448.f   /* bottom button row */
#define VG_DB_ROW_H     18.f

/**
 * @brief Wide layout (rail on the left) when the stock 620-unit panels
 * still fit right of the rail - 16:9 and wider.
 */
qboolean CG_VgDb_Wide(void)
{
	return (Ccg_WideX(SCREEN_WIDTH) - 16.f - VG_DB_CX >= VG_DB_PANEL_W) ? qtrue : qfalse;
}

/**
 * @brief Where x = 0 of the stock 640-unit panel layout lands: centred
 * in the content column right of the rail, or centred on the screen
 * (the stock cgs.wideXoffset) on narrower screens.
 */
float CG_VgDb_OffX(void)
{
	if (CG_VgDb_Wide())
	{
		return VG_DB_CX + (Ccg_WideX(SCREEN_WIDTH) - 16.f - VG_DB_CX - VG_DB_PANEL_W) * .5f - 10.f;
	}
	return cgs.wideXoffset;
}

/**
 * @brief Move a panel list down by vg_dbDY (once, at setup - the y twin
 * of C_PanelButtonsSetup's x shift).
 */
static void CG_VgDb_ShiftY(panel_button_t **buttons)
{
	for ( ; *buttons; buttons++)
	{
		(*buttons)->rect.y += vg_dbDY;
	}
}

void CG_VgDebriefing_ContentRect(float *x, float *y, float *w, float *h)
{
	/* the stock panels' area (x 10..630, y 30..356) after the shift; on
	 * wide screens the scoreboard uses the whole column */
	if (CG_VgDb_Wide())
	{
		*x = VG_DB_CX;
		*w = Ccg_WideX(SCREEN_WIDTH) - 16.f - VG_DB_CX;
	}
	else
	{
		*x = CG_VgDb_OffX() + 10.f;
		*w = VG_DB_PANEL_W;
	}
	*y = 30.f + vg_dbDY;
	*h = 326.f;
}

float CG_VgDebriefing_ModeBarY(void)
{
	/* baseline of the game mode's result bar (its box spans y-13..y+5):
	 * the strip between the top bar (or the tab row) and the content */
	return CG_VgDb_Wide() ? 57.f : 73.f;
}

/**
 * @brief Rects of the rail / tab row and of the bottom row, every frame
 * (they depend on the screen width only, but setting them here keeps
 * them right after a vid_restart without touching the setup order).
 */
static void CG_VgDb_Layout(void)
{
	panel_button_t *rail[4];
	float          W    = Ccg_WideX(SCREEN_WIDTH);
	float          left = CG_VgDb_Wide() ? VG_DB_CX : CG_VgDb_OffX() + 10.f;
	float          right = W - 16.f;
	float          x;
	int            i;

	rail[0] = &buttonsPanelScoreboard;
	rail[1] = &buttonsPanelAwards;
	rail[2] = &buttonsPanelStats;
	rail[3] = &buttonsPanelMapVote;

	/* the stock PANELS window is not drawn (zero size) */
	buttonPanelWindow.rect.w = buttonPanelWindow.rect.h = 0.f;
	for (i = 0; i < 4; i++)
	{
		if (CG_VgDb_Wide())
		{
			rail[i]->rect.x = VG_DB_RAIL_X;
			rail[i]->rect.y = 69.f + i * 25.f;
			rail[i]->rect.w = VG_DB_RAIL_W;
			rail[i]->rect.h = 22.f;
		}
		else
		{
			/* four equal tabs over the panels' width (German names
			 * like AUSZEICHNUNGEN need the room) */
			rail[i]->rect.x = left + i * 155.f;
			rail[i]->rect.y = 44.f;
			rail[i]->rect.w = 151.f;
			rail[i]->rect.h = 15.f;
		}
	}

	/* bottom row, left to right: chat target, chat input, QUICK CHAT,
	 * READY, NEXT (mockup: CHAT, QUICK CHAT ... VOTE NOW, READY, NEXT) */
	chatPanelWindow.rect.w = chatPanelWindow.rect.h = 0.f;
	x                      = left;
	chatTypeButton.rect.x  = x;
	chatTypeButton.rect.y  = VG_DB_ROW_Y;
	chatTypeButton.rect.w  = 72.f;
	chatTypeButton.rect.h  = VG_DB_ROW_H;
	x                     += 76.f;

	buttonsNextButton.rect.w = 60.f;
	buttonsNextButton.rect.h = VG_DB_ROW_H;
	buttonsNextButton.rect.x = right - 60.f;
	buttonsNextButton.rect.y = VG_DB_ROW_Y;

	chatPanelReadyButton.rect.w = 96.f;
	chatPanelReadyButton.rect.h = VG_DB_ROW_H;
	chatPanelReadyButton.rect.x = buttonsNextButton.rect.x - 4.f - 96.f;
	chatPanelReadyButton.rect.y = VG_DB_ROW_Y;

	chatPanelQCButton.rect.w = 80.f;
	chatPanelQCButton.rect.h = VG_DB_ROW_H;
	chatPanelQCButton.rect.x = chatPanelReadyButton.rect.x - 4.f - 80.f;
	chatPanelQCButton.rect.y = VG_DB_ROW_Y;

	charPanelEditSurround.rect.x = x;
	charPanelEditSurround.rect.y = VG_DB_ROW_Y;
	charPanelEditSurround.rect.w = chatPanelQCButton.rect.x - 4.f - x;
	charPanelEditSurround.rect.h = VG_DB_ROW_H;
	charPanelEdit.rect.x         = x + 6.f;
	charPanelEdit.rect.y         = VG_DB_ROW_Y - 2.f;
	charPanelEdit.rect.w         = charPanelEditSurround.rect.w - 12.f;
	charPanelEdit.rect.h         = 16.f;

	/* chat lines grow upwards from just above the button row */
	chatPanelText.rect.x = left;
	chatPanelText.rect.y = VG_DB_ROW_Y - 6.f;
	chatPanelText.rect.w = right - left;
}

/**
 * @brief A rail entry / tab: the rail look of vg_shell.h (dark face,
 * red gradient-like face and bright edge when active or hovered).
 */
void CG_VgDb_RailButton_Draw(panel_button_t *button)
{
	qboolean active  = (cgs.dbMode == button->data[3]) ? qtrue : qfalse;
	qboolean hilight = BG_CursorInRect(&button->rect);
	float    scale   = CG_VgDb_Wide() ? .19f : .15f;   /* fits AUSZEICHNUNGEN in the 133-unit rail */

	CG_FillRect(button->rect.x, button->rect.y, button->rect.w, button->rect.h, active ? vg_lookRedFill : vg_lookCard);
	if (active || hilight)
	{
		CG_FillRect(button->rect.x, button->rect.y, 1.5f, button->rect.h, vg_lookRed);
	}
	CG_VgLook_Text(button->rect.x + (CG_VgDb_Wide() ? 13.f : button->rect.w * .5f), button->rect.y + button->rect.h * .5f + scale * 22.f,
	               CG_TranslateString(button->text), scale, (active || hilight) ? colorWhite : vg_lookText,
	               CG_VgDb_Wide() ? ITEM_ALIGN_LEFT : ITEM_ALIGN_CENTER, button->rect.w - 18.f, 1.4f, &cgs.media.limboFont1);
}

/**
 * @brief The top bar: title + crumb, winner + timer, player.
 */
static void CG_VgDb_TopBar(void)
{
	static qhandle_t logo;
	float            W   = Ccg_WideX(SCREEN_WIDTH);
	const char       *panel, *s;
	clientInfo_t     *ci = &cgs.clientinfo[cg.clientNum];
	const float      *wc;
	int              winner, secs;

	if (!logo)
	{
		logo = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/logo_small");
	}
	/* the game stays visible behind, dimmed (like the in-game menus) */
	CG_FillRect(0, 0, W, SCREEN_HEIGHT, vg_lookShade);
	CG_FillRect(0, 0, W, 40.f, vg_lookCard);
	CG_FillRect(0, 40.f, W, .6f, vg_lookRed);
	CG_DrawPic(14.f, 5.f, 30.f, 30.f, logo);

	switch (cgs.dbMode)
	{
	case 1:
		panel = __("AWARDS");
		break;
	case 2:
		panel = __("STATS");
		break;
	case 3:
		panel = __("MAP VOTE");
		break;
	default:
		panel = __("SCOREBOARD");
		break;
	}
	/* left block ends where the centred winner text (W * .38 wide) may
	 * start, so it shrinks on 4:3 instead of running under it */
	CG_VgLook_Text(52.f, 21.f, __("DEBRIEFING"), .26f, vg_lookText, ITEM_ALIGN_LEFT, W * .31f - 58.f, 2.f, &cgs.media.limboFont1);
	CG_VgLook_Text(53.f, 31.f, va("%s ^1//^9 %s", panel, cgs.arenaInfoLoaded ? cgs.arenaData.longname : cgs.rawmapname), .12f,
	               vg_lookMuted, ITEM_ALIGN_LEFT, W * .31f - 59.f, 1.f, &cgs.media.limboFont2);

	/* winner: CS_MULTI_MAPWINNER "w" = -1 tie, 0 Axis, 1 Allies */
	winner = Q_atoi(Info_ValueForKey(CG_ConfigString(CS_MULTI_MAPWINNER), "w"));
	/* A round mode with tied round wins (Hide 'n Seek, Zombie, Gun Game)
	 * leaves the map's own winner in the configstring on purpose ("w" -1
	 * would hang the map exit, CG_VG_Mode_MapTied): show the tie here so
	 * the headline does not contradict the mode line ("round wins tied"). */
	if (winner == -1 || CG_VG_Mode_MapTied())
	{
		s  = CG_Debriefing_WinStringForTeam(TEAM_FREE);
		wc = vg_lookBot;
	}
	else if (winner)
	{
		s  = CG_Debriefing_WinStringForTeam(TEAM_ALLIES);
		wc = vg_lookAllies;
	}
	else
	{
		s  = CG_Debriefing_WinStringForTeam(TEAM_AXIS);
		wc = vg_lookAxis;
	}
	CG_VgLook_Text(W * .5f, 22.f, s, .34f, wc, ITEM_ALIGN_CENTER, W * .38f, 3.f, &cgs.media.limboFont1);
	secs = MAX(60 - (cg.time - cgs.intermissionStartTime) / 1000, 0);
	s    = va("%s %d:%02d  ·  %s %d:%02d", __("mission time"), (int)(cgs.timelimit * 60.f) / 60, (int)(cgs.timelimit * 60.f) % 60,
	          __("next map in"), secs / 60, secs % 60);
	if (cgs.timelimit <= 0.f)
	{
		s = va("%s %d:%02d", __("next map in"), secs / 60, secs % 60);
	}
	CG_VgLook_Text(W * .5f, 33.f, s, .12f, vg_lookMuted, ITEM_ALIGN_CENTER, W * .38f, .6f, &cgs.media.limboFont2);

	/* player block (mockup: PLAYER / name / "XP 47 · Private" / avatar
	 * box with the initial, like the in-game top bar) */
	CG_FillRect(W - 14.f - 24.f, 8.f, 24.f, 24.f, vg_lookCardDark);
	CG_DrawRect_FixedBorder(W - 14.f - 24.f, 8.f, 24.f, 24.f, 1, vg_lookBorder);
	s = va("%c", toupper((unsigned char)(Q_CleanStr(va("%s", ci->name))[0] ? Q_CleanStr(va("%s", ci->name))[0] : 'V')));
	CG_VgLook_Text(W - 14.f - 12.f, 25.f, s, .26f, vg_lookMuted, ITEM_ALIGN_CENTER, 0.f, 0.f, &cgs.media.limboFont1);
	CG_VgLook_Label(W - 44.f, 11.f, __("PLAYER"), .09f, vg_lookDim, ITEM_ALIGN_RIGHT);
	CG_VgLook_Text(W - 44.f, 23.f, ci->name, .19f, vg_lookText, ITEM_ALIGN_RIGHT, W * .2f, 0.f, &cgs.media.limboFont1);
	CG_VgLook_Text(W - 44.f, 32.f, va("XP %i  ·  %s", ci->score, CG_Debriefing_FullRankNameForClientInfo(ci)), .11f, vg_lookMuted,
	               ITEM_ALIGN_RIGHT, W * .2f, .8f, &cgs.media.limboFont2);

	/* section label of the rail (wide layout) */
	if (CG_VgDb_Wide())
	{
		CG_VgLook_Label(VG_DB_RAIL_X, 61.f, __("PANELS"), .1f, vg_lookMuted, ITEM_ALIGN_LEFT);
	}
}

/**
 * @brief Roll of honor as cards (mockup): a flag of the winner's team,
 * the award in small caps, the winner's name and the value big on the
 * right. Two columns in the stock awards area; the cards get lower when
 * many awards are given (up to NUM_ENDGAME_AWARDS), so no scrolling is
 * needed (the stock list scrolled 14 lines).
 */
void CG_VgDb_AwardCards(panel_button_t *button)
{
	const int cols = 2;
	float     gap  = 5.f;
	float     cw   = (button->rect.w - gap * (cols - 1)) / cols;
	float     ch;
	int       i, n = 0, k = 0;

	if (!cgs.dbAwardsParsed)
	{
		CG_Debriefing_ParseAwards();
	}
	for (i = 0; i < NUM_ENDGAME_AWARDS; i++)
	{
		if (cgs.dbAwardTeams[i] != TEAM_FREE)
		{
			n++;
		}
	}
	if (!n)
	{
		return;
	}
	ch = (button->rect.h - gap * ((n + cols - 1) / cols - 1)) / ((n + cols - 1) / cols);
	if (ch > 40.f)
	{
		ch = 40.f;
	}

	for (i = 0; i < NUM_ENDGAME_AWARDS; i++)
	{
		char       name[MAX_QPATH * 2];
		const char *value = "";
		char       *p;
		float      x, y, sc = ch < 26.f ? ch / 26.f : 1.f;

		if (cgs.dbAwardTeams[i] == TEAM_FREE)
		{
			continue;
		}
		x = button->rect.x + (k % cols) * (cw + gap);
		y = button->rect.y + (k / cols) * (ch + gap);
		k++;

		/* "name^7 (12)": the value the parser appended goes to the right */
		Q_strncpyz(name, cgs.dbAwardNames[i] ? cgs.dbAwardNames[i] : "", sizeof(name));
		p = strstr(name, "^7 (");
		if (p && name[strlen(name) - 1] == ')')
		{
			name[strlen(name) - 1] = '\0';
			value                  = va("%s", p + 4);
			*p                     = '\0';
		}

		CG_VgLook_Panel(x, y, cw, ch, NULL);
		switch (cgs.dbAwardTeams[i])
		{
		case TEAM_AXIS:
			CG_DrawPic(x + 7.f, y + ch * .5f - 6.f * sc, 18.f * sc, 12.f * sc, cgs.media.axisFlag);
			break;
		case TEAM_ALLIES:
			CG_DrawPic(x + 7.f, y + ch * .5f - 6.f * sc, 18.f * sc, 12.f * sc, cgs.media.alliedFlag);
			break;
		default:
			CG_DrawPic(x + 7.f, y + ch * .5f - 6.f * sc, 18.f * sc, 12.f * sc, cgs.media.limboTeamButtonSpec);
			break;
		}
		CG_VgLook_Text(x + 31.f, y + ch * .5f - 2.f * sc, CG_TranslateString(awardNames[i]), .11f * sc, vg_lookMuted, ITEM_ALIGN_LEFT,
		               cw - 80.f, .6f * sc, &cgs.media.limboFont2);
		CG_VgLook_Text(x + 31.f, y + ch * .5f + 8.f * sc, name, .17f * sc, vg_lookText, ITEM_ALIGN_LEFT, cw - 80.f, 0.f,
		               &cgs.media.limboFont1);
		if (value[0])
		{
			CG_VgLook_Text(x + cw - 9.f, y + ch * .5f + 5.f * sc, value, .22f * sc, vg_lookLabel, ITEM_ALIGN_RIGHT, 50.f, 0.f,
			               &cgs.media.limboFont2);
		}
	}
}

/**
 * @brief "vg_dbpanel <scoreboard|awards|stats|mapvote|0-3>": switch the
 * debriefing panel without the mouse (binds, keyboard players, and the
 * test rig, which must not click into the game). Same rule as the rail:
 * the map vote panel only exists on map-voting servers. Outside the
 * intermission it does nothing.
 */
void CG_VgDebriefing_Panel_f(void)
{
	const char *arg = CG_Argv(1);
	int        mode;

	if (!cg.snap || cg.snap->ps.pm_type != PM_INTERMISSION)
	{
		return;
	}
	if (!Q_stricmp(arg, "scoreboard"))
	{
		mode = 0;
	}
	else if (!Q_stricmp(arg, "awards"))
	{
		mode = 1;
	}
	else if (!Q_stricmp(arg, "stats"))
	{
		mode = 2;
	}
	else if (!Q_stricmp(arg, "mapvote"))
	{
		mode = 3;
	}
	else if (arg[0] >= '0' && arg[0] <= '3' && !arg[1])
	{
		mode = arg[0] - '0';
	}
	else
	{
		CG_Printf("%s\n", __("usage: vg_dbpanel <scoreboard|awards|stats|mapvote>"));
		return;
	}
	if (mode == 3 && cgs.gametype != GT_WOLF_MAPVOTE)
	{
		return;
	}
	cgs.dbMode = mode;
}
