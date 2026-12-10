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
 * @file cg_limbopanel.c
 */

#include "cg_local.h"
#include "cg_vg_tripmine.h"   /* VanguardMod: trip mine tag in the engineer loadout */
#include "cg_vg_look.h"       /* VanguardMod: palette of the redesigned screens (stage 3) */

/* VanguardMod menu/UI redesign stage 3: the new drawing functions of the
 * limbo panel (defined in the "VanguardMod limbo look" section at the
 * end of this file; the button table below refers to them). */
static void CG_VgLimbo_Layout(void);
int CG_LimboPanel_RenderCounter_ValueForButton(panel_button_t *button);
static void CG_VgLimbo_Back_Draw(panel_button_t *button);
static void CG_VgLimbo_TopBar_Draw(panel_button_t *button);
static void CG_VgLimbo_PlayerInfo_Draw(panel_button_t *button);
static void CG_VgLimbo_SkillRow(panel_button_t *button);
static void CG_VgLimbo_ArrowDraw(panel_button_t *button);
static void CG_VgLimbo_WeaponOther_Draw(panel_button_t *button);
static qboolean CG_VgLimbo_WeaponOther_KeyDown(panel_button_t *button, int key);
static void CG_VgLimbo_WeaponStats_Draw(panel_button_t *button);
static void CG_VgLimbo_WeaponCard(const rectDef_t *r, int slot, weapon_t weap, qboolean selected, const char *ofTxt, qboolean disabled);
static void CG_VgLimbo_Card(const rectDef_t *r, qboolean selected, qboolean hover);

/* height of one row of the open weapon list (the old list stacked whole
 * cards, which would run off the top of the screen with the new, taller
 * cards) */
#define VG_LB_DROP_H 20.f

#define SOUNDEVENT(sound) trap_S_StartLocalSound(sound, CHAN_LOCAL_SOUND)

#define SOUND_SELECT    SOUNDEVENT(cgs.media.sndLimboSelect)
#define SOUND_FILTER    SOUNDEVENT(cgs.media.sndLimboFilter)
//#define SOUND_CANCEL    SOUNDEVENT(cgs.media.sndLimboCancel)

void CG_DrawBorder(float x, float y, float w, float h, qboolean fill, qboolean drawMouseOver);

const team_t teamOrder[3] =
{
	TEAM_AXIS,
	TEAM_ALLIES,
	TEAM_SPECTATOR,
};

/* ------------------------------------------------------------------ */
/* VanguardMod menu/UI redesign stage 3: the limbo panel's buttons.    */
/* ------------------------------------------------------------------ */
/*
 * The limbo menu got the look of the owner-approved mockup
 * (limbo.png): a top bar like the in-game menus, the command map with
 * its filter column on the left, the objectives with the objective
 * camera under it, and on the right TEAM / CLASS / WEAPON cards, the
 * player block and AUTO SPAWNPOINT / OK / CANCEL.
 *
 * What stayed: every interactive button of the stock panel with its
 * data[] and its key handler (team, class, filter, objective, briefing,
 * spawnpoint, weapon, name edit, OK, CANCEL), every hotkey of
 * CG_LimboPanel_KeyHandling and every rule behind them (team / class
 * limits, weapon restrictions, skills). What went: the pure decorations
 * of the old panel (frame pictures, the text labels, the rolling
 * counters' pictures). The counter buttons below still exist - not
 * drawn any more, they are the arguments of
 * CG_LimboPanel_RenderCounter_ValueForButton, the one function that
 * knows how to compute every number of the panel.
 *
 * Positions: all rects are set at run time by CG_VgLimbo_Layout() in
 * the cgame's widescreen coordinates (0 .. Ccg_WideX(640)), so the panel
 * uses the whole width on 16:9 and still fits 4:3. The initialisers
 * below therefore carry an empty rect. The command map keeps its fixed
 * size CC_2D_W x CC_2D_H: every map icon is transformed with those
 * numbers (cg_commandmap.c), only its position moved.
 */

static panel_button_text_t nameEditFont =
{
	0.2f,                    0.2f,
	{ .91f,                  .89f,  .86f, 1.f },
	0,                       0,
	&cgs.media.limboFont1,
};

static panel_button_text_t spawnLimboFont =
{
	0.15f,                 0.15f,
	{ .91f,                .89f,  .86f, 1.f },
	0,                     0,
	&cgs.media.limboFont2,
};

static panel_button_text_t weaponPanelNameFont =
{
	0.20f,                 0.24f,
	{ 1.0f,                1.0f, 1.0f,  0.4f },
	0,                     0,
	&cgs.media.limboFont1,
};

static panel_button_text_t objectivePanelTxt =
{
	0.145f,                0.145f,
	{ .85f,                .82f, .78f,   1.f },
	0,                     0,
	&cgs.media.limboFont2,
};

/* Generic initialiser of the buttons below: no shader, no text, no
 * font, the given handlers and data[0..1]; the rect is set by
 * CG_VgLimbo_Layout(). */
#define VG_LB_BUTTON(name, d0, d1, keyDown, keyUp, draw) \
		static panel_button_t name = {           \
			NULL,                               \
			NULL,                               \
			{ 0, 0, 0, 0 },                     \
			{ d0, d1, 0, 0, 0, 0, 0, 0 },       \
			NULL,                               \
			keyDown,                            \
			keyUp,                              \
			draw,                               \
			NULL,                               \
			0,                                  \
		}

/* skill medals (campaign / stopwatch) and prestige skill pictures: the
 * row under the skills in the player block */
VG_LB_BUTTON(medalPic0, 0, 0, NULL, NULL, CG_LimboPanel_RenderMedal);
VG_LB_BUTTON(medalPic1, 1, 0, NULL, NULL, CG_LimboPanel_RenderMedal);
VG_LB_BUTTON(medalPic2, 2, 0, NULL, NULL, CG_LimboPanel_RenderMedal);
VG_LB_BUTTON(medalPic3, 3, 0, NULL, NULL, CG_LimboPanel_RenderMedal);
VG_LB_BUTTON(medalPic4, 4, 0, NULL, NULL, CG_LimboPanel_RenderMedal);
VG_LB_BUTTON(medalPic5, 5, 0, NULL, NULL, CG_LimboPanel_RenderMedal);
VG_LB_BUTTON(medalPic6, 6, 0, NULL, NULL, CG_LimboPanel_RenderMedal);

#ifdef FEATURE_PRESTIGE
VG_LB_BUTTON(skillPic0, 0, 0, NULL, NULL, CG_LimboPanel_RenderPrestige);
VG_LB_BUTTON(skillPic1, 1, 0, NULL, NULL, CG_LimboPanel_RenderPrestige);
VG_LB_BUTTON(skillPic2, 2, 0, NULL, NULL, CG_LimboPanel_RenderPrestige);
VG_LB_BUTTON(skillPic3, 3, 0, NULL, NULL, CG_LimboPanel_RenderPrestige);
VG_LB_BUTTON(skillPic4, 4, 0, NULL, NULL, CG_LimboPanel_RenderPrestige);
VG_LB_BUTTON(skillPic5, 5, 0, NULL, NULL, CG_LimboPanel_RenderPrestige);
VG_LB_BUTTON(skillPic6, 6, 0, NULL, NULL, CG_LimboPanel_RenderPrestige);
#endif

/* team cards (data[0] = index into teamOrder) and their player counts
 * (value buttons only: data[0] 1 = team count, data[1] = team) */
VG_LB_BUTTON(teamCounter0, 1, 0, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(teamCounter1, 1, 1, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(teamCounter2, 1, 2, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(teamButton0, 0, 0, CG_LimboPanel_TeamButton_KeyDown, NULL, CG_LimboPanel_RenderTeamButton);
VG_LB_BUTTON(teamButton1, 1, 0, CG_LimboPanel_TeamButton_KeyDown, NULL, CG_LimboPanel_RenderTeamButton);
VG_LB_BUTTON(teamButton2, 2, 0, CG_LimboPanel_TeamButton_KeyDown, NULL, CG_LimboPanel_RenderTeamButton);

/* class cards (data[1] = class) and their counts (data[0] 0 = class
 * count, data[1] = class) */
VG_LB_BUTTON(classCounter0, 0, 0, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(classCounter1, 0, 1, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(classCounter2, 0, 2, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(classCounter3, 0, 3, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(classCounter4, 0, 4, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(classButton0, 0, 0, CG_LimboPanel_ClassButton_KeyDown, NULL, CG_LimboPanel_RenderClassButton);
VG_LB_BUTTON(classButton1, 0, 1, CG_LimboPanel_ClassButton_KeyDown, NULL, CG_LimboPanel_RenderClassButton);
VG_LB_BUTTON(classButton2, 0, 2, CG_LimboPanel_ClassButton_KeyDown, NULL, CG_LimboPanel_RenderClassButton);
VG_LB_BUTTON(classButton3, 0, 3, CG_LimboPanel_ClassButton_KeyDown, NULL, CG_LimboPanel_RenderClassButton);
VG_LB_BUTTON(classButton4, 0, 4, CG_LimboPanel_ClassButton_KeyDown, NULL, CG_LimboPanel_RenderClassButton);

/* command map filters (data[0] = CC_FILTER bit), the column left of
 * the map */
VG_LB_BUTTON(filterButton0, 0, 0, CG_LimboPanel_Filter_KeyDown, NULL, CG_LimboPanel_Filter_Draw);
VG_LB_BUTTON(filterButton1, 1, 0, CG_LimboPanel_Filter_KeyDown, NULL, CG_LimboPanel_Filter_Draw);
VG_LB_BUTTON(filterButton2, 2, 0, CG_LimboPanel_Filter_KeyDown, NULL, CG_LimboPanel_Filter_Draw);
VG_LB_BUTTON(filterButton3, 3, 0, CG_LimboPanel_Filter_KeyDown, NULL, CG_LimboPanel_Filter_Draw);
VG_LB_BUTTON(filterButton4, 4, 0, CG_LimboPanel_Filter_KeyDown, NULL, CG_LimboPanel_Filter_Draw);
VG_LB_BUTTON(filterButton5, 5, 0, CG_LimboPanel_Filter_KeyDown, NULL, CG_LimboPanel_Filter_Draw);
VG_LB_BUTTON(filterButton6, 6, 0, CG_LimboPanel_Filter_KeyDown, NULL, CG_LimboPanel_Filter_Draw);
VG_LB_BUTTON(filterButton7, 7, 0, CG_LimboPanel_Filter_KeyDown, NULL, CG_LimboPanel_Filter_Draw);
VG_LB_BUTTON(filterButton8, 8, 0, CG_LimboPanel_Filter_KeyDown, NULL, CG_LimboPanel_Filter_Draw);

/* player block: head, XP (value), the three skills of the class (the
 * counter data[0] 4 = skill level, data[1] = position; drawn as a row
 * by CG_VgLimbo_SkillRow) and their icons */
VG_LB_BUTTON(playerLimboHead, 0, 0, NULL, NULL, CG_LimboPanel_RenderHead);
VG_LB_BUTTON(playerXPCounter, 2, 0, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(playerSkillCounter0, 4, 0, NULL, NULL, CG_VgLimbo_SkillRow);
VG_LB_BUTTON(playerSkillCounter1, 4, 1, NULL, NULL, CG_VgLimbo_SkillRow);
VG_LB_BUTTON(playerSkillCounter2, 4, 2, NULL, NULL, CG_VgLimbo_SkillRow);
VG_LB_BUTTON(playerSkillIcon0, 0, 0, NULL, NULL, CG_LimboPanel_RenderSkillIcon);
VG_LB_BUTTON(playerSkillIcon1, 1, 0, NULL, NULL, CG_LimboPanel_RenderSkillIcon);
VG_LB_BUTTON(playerSkillIcon2, 2, 0, NULL, NULL, CG_LimboPanel_RenderSkillIcon);

#ifdef FEATURE_PRESTIGE
static panel_button_t playerPrestigeText =
{
	NULL,
	NULL,
	{ 0,                        0,    0,  0 },
	{ 0,                        0,    0,  0, 0, 0, 0, 0},
	&spawnLimboFont,            // font
	NULL,                       // keyDown
	NULL,                       // keyUp
	CG_LimboPanel_Prestige_Draw,
	NULL,
	0
};

VG_LB_BUTTON(playerPrestigeIcon, 2, 0, NULL, NULL, CG_LimboPanel_RenderPrestigeIcon);
#endif

/* AUTO SPAWNPOINT (the label is drawn by its draw function) */
VG_LB_BUTTON(spawnPointButton, 0, 0, CG_LimboPanel_SpawnPointButton_KeyDown, NULL, CG_LimboPanel_SpawnPointButton_Draw);

/* mission time (data[0] 5: data[1] 0 = seconds, 1 = minutes) and
 * reinforcement time (data[0] 3): value buttons of the top bar */
VG_LB_BUTTON(mapTimeCounter, 5, 0, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(mapTimeCounter2, 5, 1, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(respawnCounter, 3, 0, NULL, NULL, CG_LimboPanel_RenderCounter);

/* The weapon card of the SELECTED slot (cgs.ccSelectedWeaponSlot):
 * click opens the list of the other weapons of that slot above it, the
 * key handler and the 1-9 accelerators read its data[] exactly as
 * before. CG_VgLimbo_Frame() moves it onto the primary or the secondary
 * card every frame. */
VG_LB_BUTTON(weaponPanel, 0, 0, CG_LimboPanel_WeaponPanel_KeyDown, CG_LimboPanel_WeaponPanel_KeyUp, CG_LimboPanel_WeaponPanel);

/* The slot switches of the old panel (the "1" / "2" lights). Not drawn
 * any more - the card of the other slot does their job (vgWeaponOther)
 * - but TAB in CG_LimboPanel_KeyHandling still presses them. */
VG_LB_BUTTON(weaponLight1, SECONDARY_SLOT, 0, CG_LimboPanel_WeaponLights_KeyDown, NULL, CG_LimboPanel_WeaponLights);
VG_LB_BUTTON(weaponLight2, PRIMARY_SLOT, 0, CG_LimboPanel_WeaponLights_KeyDown, NULL, CG_LimboPanel_WeaponLights);

/* VanguardMod: the card of the slot that is NOT selected; a click
 * selects that slot (like the old "1" / "2" lights). */
VG_LB_BUTTON(vgWeaponOther, 0, 0, CG_VgLimbo_WeaponOther_KeyDown, NULL, CG_VgLimbo_WeaponOther_Draw);

/* weapon stats of the selected weapon (data[0] 6: shots, hits, acc) */
VG_LB_BUTTON(weaponStatsShotsCounter, 6, 0, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(weaponStatsHitsCounter, 6, 1, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(weaponStatsAccCounter, 6, 2, NULL, NULL, CG_LimboPanel_RenderCounter);
VG_LB_BUTTON(vgWeaponStats, 0, 0, NULL, NULL, CG_VgLimbo_WeaponStats_Draw);

/* the command map (fixed size, see above) */
VG_LB_BUTTON(commandmapPanel, 0, 0, NULL, NULL, CG_LimboPanel_RenderCommandMap);

/* objectives: the text (with the head line and the "n of m" counter),
 * previous (data[7] 1) / next (data[7] 0) and the radio briefing */
static panel_button_t objectivePanelText =
{
	NULL,
	NULL,
	{ 0,                              0,   0,   0 },
	{ 0,                              0,   0,   0, 0, 0, 0, 0},
	&objectivePanelTxt,               // font
	NULL,                             // keyDown
	NULL,                             // keyUp
	CG_LimboPanel_RenderObjectiveText,
	NULL,
	0
};

static panel_button_t objectivePanelButtonUp =
{
	NULL,
	"<",
	{ 0,                         0,  0,  0 },
	{ 0,                         0,  0,  0, 0, 0, 0, 1},
	NULL,                        // font
	CG_LimboPanel_ObjectiveText_KeyDown,// keyDown
	NULL,                        // keyUp
	CG_VgLimbo_ArrowDraw,
	NULL,
	0
};

static panel_button_t objectivePanelButtonDown =
{
	NULL,
	">",
	{ 0,                         0,  0,  0 },
	{ 0,                         0,  0,  0, 0, 0, 0, 0},
	NULL,                        // font
	CG_LimboPanel_ObjectiveText_KeyDown,// keyDown
	NULL,                        // keyUp
	CG_VgLimbo_ArrowDraw,
	NULL,
	0
};

VG_LB_BUTTON(briefingButton, 0, 0, CG_LimboPanel_BriefingButton_KeyDown, NULL, CG_LimboPanel_BriefingButton_Draw);

/* OK (data[0] 1 = primary look) and CANCEL */
VG_LB_BUTTON(okButton, 1, 0, CG_LimboPanel_OkButton_KeyDown, NULL, CG_LimboPanel_Border_Draw);
VG_LB_BUTTON(cancelButton, 0, 0, CG_LimboPanel_CancelButton_KeyDown, NULL, CG_LimboPanel_Border_Draw);

/* the player name: an edit field on the cvar "limboname" */
static panel_button_t nameEdit =
{
	NULL,
	"limboname",
	{ 0,                         0,        0,   0 },
	{ 0,                         0,        0,   0, 0, 0, 0, 0},
	&nameEditFont,               // font
	BG_PanelButton_EditClick,    // keyDown
	NULL,                        // keyUp
	BG_PanelButton_RenderEdit,
	CG_LimboPanel_NameEditFinish,
	0
};

/* VanguardMod decorations: the backdrop with the panels and section
 * heads (first, under everything), the top bar, the player block. */
VG_LB_BUTTON(vgLimboBack, 0, 0, NULL, NULL, CG_VgLimbo_Back_Draw);
VG_LB_BUTTON(vgLimboTopBar, 0, 0, NULL, NULL, CG_VgLimbo_TopBar_Draw);
VG_LB_BUTTON(vgPlayerInfo, 0, 0, NULL, NULL, CG_VgLimbo_PlayerInfo_Draw);

// NOTE: the "+" / "-" zoom buttons of the command map were taken out
// upstream already (they messed up the minimap icons).

static panel_button_t *limboPanelButtons[] =
{
	/* backdrop first: everything else is drawn on it */
	&vgLimboBack,
	&vgLimboTopBar,

	&commandmapPanel,
	&filterButton0,           &filterButton1,             &filterButton2,         &filterButton3, &filterButton4,
	&filterButton5,           &filterButton6,             &filterButton7,         &filterButton8,

	&objectivePanelText,
	&objectivePanelButtonUp,  &objectivePanelButtonDown,
	&briefingButton,

	&teamButton0,             &teamButton1,               &teamButton2,
	&classButton0,            &classButton1,              &classButton2,          &classButton3,  &classButton4,

	&vgWeaponOther,
	&vgWeaponStats,

	&vgPlayerInfo,
	&playerLimboHead,
	&nameEdit,
	&playerSkillIcon0,        &playerSkillIcon1,          &playerSkillIcon2,
	&playerSkillCounter0,     &playerSkillCounter1,       &playerSkillCounter2,
	&medalPic0,               &medalPic1,                 &medalPic2,             &medalPic3,     &medalPic4,    &medalPic5,  &medalPic6,
#ifdef FEATURE_PRESTIGE
	&skillPic0,               &skillPic1,                 &skillPic2,             &skillPic3,     &skillPic4,    &skillPic5,  &skillPic6,
	&playerPrestigeText,      &playerPrestigeIcon,
#endif

	&spawnPointButton,
	&okButton,
	&cancelButton,

	/* last: its weapon list opens upwards over the class cards */
	&weaponPanel,

	NULL,
};

/**
 * @brief CG_LimboPanel_SpawnPointButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_SpawnPointButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		SOUND_SELECT;

		trap_SendClientCommand("setspawnpt 0");
		cgs.ccSelectedSpawnPoint = 0;

		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_BriefingButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_BriefingButton_KeyDown(panel_button_t *button, int key)
{
	if (cg_gameType.integer == GT_WOLF_LMS)
	{
		return qfalse;
	}

	if (key == K_MOUSE1)
	{
		SOUND_SELECT;

		if (cg.limboEndCinematicTime > cg.time)
		{
			trap_S_StopStreamingSound(-1);
			cg.limboEndCinematicTime = 0;

			return qtrue;
		}

		cg.limboEndCinematicTime = cg.time + CG_SoundPlaySoundScript(va("news_%s", cgs.rawmapname), NULL, -1, qfalse);

		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_SpawnPointButton_Draw
 * @param[in] button
 */
void CG_LimboPanel_SpawnPointButton_Draw(panel_button_t *button)
{
	/* VanguardMod stage 3: a card with a status dot (red = the server
	 * picks the spawnpoint, setspawnpt 0) and the label; the click is
	 * still CG_LimboPanel_SpawnPointButton_KeyDown. A spawnpoint picked
	 * on the map switches the dot off, as the old light did. */
	qboolean on    = CG_LimboPanel_GetSpawnPoint() == 0 ? qtrue : qfalse;
	float    d     = button->rect.h * .42f;
	vec4_t   dotOff = { .25f, .23f, .21f, 1.f };

	CG_VgLimbo_Card(&button->rect, qfalse, BG_CursorInRect(&button->rect));
	CG_FillRect(button->rect.x + 7, button->rect.y + (button->rect.h - d) * .5f, d, d, on ? vg_lookRed : dotOff);
	CG_VgLook_Text(button->rect.x + 7 + d + 6, button->rect.y + button->rect.h * .5f + 2.5f, __("AUTO SPAWNPOINT"), .13f,
	               on ? vg_lookText : vg_lookMuted, ITEM_ALIGN_LEFT, button->rect.w - d - 20, .5f, &cgs.media.limboFont2);
}

/**
 * @brief CG_LimboPanel_BriefingButton_Draw
 * @param[in] button
 */
void CG_LimboPanel_BriefingButton_Draw(panel_button_t *button)
{
	if (cg_gameType.integer == GT_WOLF_LMS)
	{
		return;
	}

	if (cg.limboEndCinematicTime > cg.time)
	{
		CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, BG_CursorInRect(&button->rect) ? cgs.media.limboBriefingButtonStopOn : cgs.media.limboBriefingButtonStopOff);
	}
	else
	{
		CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, BG_CursorInRect(&button->rect) ? cgs.media.limboBriefingButtonOn : cgs.media.limboBriefingButtonOff);
	}
}

/**
 * @brief CG_LimboPanel_NameEditFinish
 * @param button
 */
void CG_LimboPanel_NameEditFinish(panel_button_t *button)
{
	char buffer[MAX_EDITFIELD];

	trap_Cvar_VariableStringBuffer(button->text, buffer, MAX_EDITFIELD);
	trap_Cvar_Set("name", buffer);

	BG_PanelButtons_SetFocusButton(NULL);
}

/**
 * @brief CG_LimboPanel_CancelButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_CancelButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		//SOUND_CANCEL;
		SOUND_SELECT;

		if (cgs.limboLoadoutModified)
		{
			trap_SendClientCommand("rs");

			cgs.limboLoadoutSelected = qfalse;
		}

		CG_EventHandling(CGAME_EVENT_NONE, qfalse);

		return qtrue;
	}
	return qfalse;
}

/**
 * @brief CG_LimboPanel_PlusButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_PlusButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		SOUND_SELECT;

		cgs.ccZoomFactor /= 0.75f;

		if (cgs.ccZoomFactor > 1.f)
		{
			cgs.ccZoomFactor = 1.f;
		}

		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_MinusButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_MinusButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		SOUND_SELECT;

		cgs.ccZoomFactor *= 0.75f;

		if (cgs.ccZoomFactor < (0.75f * 0.75f * 0.75f * 0.75f * 0.75f))
		{
			cgs.ccZoomFactor = (0.75f * 0.75f * 0.75f * 0.75f * 0.75f);
		}

		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_SendSetupMsg
 * @param[in] forceteam
 */
void CG_LimboPanel_SendSetupMsg(qboolean forceteam)
{
	weapon_t   weap1, weap2;
	const char *str;
	team_t     team;

	if (forceteam)
	{
		team = CG_LimboPanel_GetTeam();
	}
	else
	{
		team = cgs.clientinfo[cg.clientNum].team;
	}

	// if the secondary weapon wasn't manually set, we set the default weapon
	// for it once again - this is specifically for the edge case that a soldier
	// with the smg soldier skill switches to a heavywep - for that case, once
	// the class switch happens, where SetDefaultWeapon is called first, the
	// default primary slot is the SMG itself, that thus won't also be selected
	// as the secondary weapon - doing it again here shortly before sending the
	// team command however, makes sure that when a user never even switched to
	// the secondary weapon slot, we SetDefaultWeapon again and as e.g. the
	// heavywep would be already set in primary and the call successfully would
	// return the SMG et voila
	if (!cgs.ccManuallySetSecondaryWeapon)
	{
		CG_LimboPanel_SetDefaultWeapon(SECONDARY_SLOT);
	}

	if (team == TEAM_SPECTATOR)
	{
		if (forceteam)
		{
			if (cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR)
			{
				trap_SendClientCommand("team s 0 0 0");
			}
			CG_EventHandling(CGAME_EVENT_NONE, qfalse);
		}
		return;
	}

	weap1 = cgs.ccSelectedPrimaryWeapon;
	weap2 = cgs.ccSelectedSecondaryWeapon;

	// TODO: handle all case ?
	switch (team)
	{
	case TEAM_AXIS:
		str = "r";
		break;
	case TEAM_ALLIES:
		str = "b";
		break;
	default:
		str = NULL;     // don't go spec
		break;
	}

	// if this happens, we're dazed and confused, abort
	if (!str)
	{
		return;
	}

	trap_SendClientCommand(va("team %s %i %i %i", str, CG_LimboPanel_GetClass(), weap1, weap2));

	if (forceteam)
	{
		CG_EventHandling(CGAME_EVENT_NONE, qfalse);
	}

	// print center message
	switch (CG_LimboPanel_GetTeam())
	{
	case TEAM_AXIS:
		str = "Axis";
		break;
	case TEAM_ALLIES:
		str = "Allied";
		break;
	default:     // default
		str = "unknown";
		break;
	}

	if (BG_IsSkillAvailable(cgs.clientinfo[cg.clientNum].skill, SK_HEAVY_WEAPONS, SK_SOLDIER_SMG) && cgs.clientinfo[cg.clientNum].cls == PC_SOLDIER && !Q_stricmp(GetWeaponTableData(weap1)->desc, GetWeaponTableData(weap2)->desc))
	{
		CG_PriorityCenterPrint(va(CG_TranslateString("You will spawn as an %s %s with a %s."), str, BG_ClassnameForNumber(CG_LimboPanel_GetClass()), GetWeaponTableData(weap1)->desc), -1);
	}
	else
	{
		if (GetWeaponTableData(weap2)->attributes & WEAPON_ATTRIBUT_AKIMBO)
		{
			CG_PriorityCenterPrint(va(CG_TranslateString("You will spawn as an %s %s with a %s and %s."), str, BG_ClassnameForNumber(CG_LimboPanel_GetClass()), GetWeaponTableData(weap1)->desc, GetWeaponTableData(weap2)->desc), -1);
		}
		else
		{
			CG_PriorityCenterPrint(va(CG_TranslateString("You will spawn as an %s %s with a %s and a %s."), str, BG_ClassnameForNumber(CG_LimboPanel_GetClass()), GetWeaponTableData(weap1)->desc, GetWeaponTableData(weap2)->desc), -1);
		}
	}

	cgs.limboLoadoutSelected = qtrue;
	cgs.limboLoadoutModified = qtrue;
}

/**
 * @brief CG_LimboPanel_OkButton_KeyDown
 * @param button - unused
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_OkButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		SOUND_SELECT;

		CG_LimboPanel_SendSetupMsg(qtrue);

		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_TeamButton_KeyDown
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_TeamButton_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		SOUND_SELECT;

		if (cgs.ccSelectedTeam != button->data[0] && !CG_LimboPanel_TeamIsDisabled(teamOrder[button->data[0]]))
		{
			int oldmax  = CG_LimboPanel_GetMaxObjectives();
			int oldteam = cgs.ccSelectedTeam;

			cgs.ccSelectedTeam = button->data[0];

			if (cgs.ccSelectedObjective == oldmax)
			{
				cgs.ccSelectedObjective = CG_LimboPanel_GetMaxObjectives();
			}

			if (teamOrder[button->data[0]] != TEAM_SPECTATOR && CG_LimboPanel_ClassIsDisabled(teamOrder[button->data[0]], CG_LimboPanel_GetClass()))
			{
				cgs.ccSelectedClass = CG_LimboPanel_FindFreeClass(teamOrder[button->data[0]]);
			}

			// reset weapon to default when selecting spectator team
			if (teamOrder[oldteam] == TEAM_SPECTATOR || teamOrder[button->data[0]] == TEAM_SPECTATOR)
			{
				CG_LimboPanel_SetDefaultWeapon(PRIMARY_SLOT);
				CG_LimboPanel_SetDefaultWeapon(SECONDARY_SLOT);
			}
			else
			{
				weapon_t weap;

				weap = CG_LimboPanel_GetSelectedWeapon(PRIMARY_SLOT);

				// get equivalent primary weapon on team swap
				if (!weap)
				{
					CG_LimboPanel_SetDefaultWeapon(PRIMARY_SLOT);
				}
				else if (GetWeaponTableData(weap)->weapEquiv)
				{
					CG_LimboPanel_SetSelectedWeaponNum(PRIMARY_SLOT, GetWeaponTableData(weap)->weapEquiv);
				}

				weap = CG_LimboPanel_GetSelectedWeapon(SECONDARY_SLOT);

				// get equivalent secondary weapon on team swap
				if (!weap)
				{
					CG_LimboPanel_SetDefaultWeapon(SECONDARY_SLOT);
				}
				else if (GetWeaponTableData(weap)->weapEquiv)
				{
					CG_LimboPanel_SetSelectedWeaponNum(SECONDARY_SLOT, GetWeaponTableData(weap)->weapEquiv);
				}
			}

			CG_LimboPanel_RequestWeaponStats();

			cgs.ccManuallySetSecondaryWeapon = qfalse;
			cgs.limboLoadoutModified         = qtrue;
		}

		return qtrue;
	}

	return qfalse;
}


/**
 * @brief CG_LimboPanel_RenderTeamButton
 * @param[in] button
 */
void CG_LimboPanel_RenderTeamButton(panel_button_t *button)
{
	/* VanguardMod stage 3: a team card - hotkey (1/2/3, see
	 * CG_LimboPanel_KeyHandling) top left, player count top right in the
	 * team colour, the stock team flag in the middle and the team name.
	 * A team that cannot be joined (full, locked, not allowed) is drawn
	 * dim, as the red tint of the old button did. */
	static vec4_t dimmed = { 1.f, 1.f, 1.f, .3f };
	panel_button_t *counter[3] = { &teamCounter0, &teamCounter1, &teamCounter2 };
	const char     *name;
	float          *colour;
	qhandle_t      flag;
	qboolean       disabled, selected;
	float          fh, fw;
	int            idx = button->data[0];

	if (idx < 0 || idx > 2)
	{
		return;
	}
	disabled = CG_LimboPanel_TeamIsDisabled(teamOrder[idx]);
	selected = CG_LimboPanel_GetTeam() == teamOrder[idx] ? qtrue : qfalse;

	switch (idx)
	{
	case 0:
		flag   = cgs.media.limboTeamButtonAxis;
		name   = __("AXIS");
		colour = vg_lookAxis;
		break;
	case 1:
		flag   = cgs.media.limboTeamButtonAllies;
		name   = __("ALLIES");
		colour = vg_lookAllies;
		break;
	default:
		flag   = cgs.media.limboTeamButtonSpec;
		name   = __("SPECTATOR");
		colour = vg_lookText;
		break;
	}

	CG_VgLimbo_Card(&button->rect, selected, !disabled && BG_CursorInRect(&button->rect));
	CG_VgLook_Text(button->rect.x + 4, button->rect.y + 7, va("%d", idx + 1), .11f, vg_lookDim, ITEM_ALIGN_LEFT, 0, 0, &cgs.media.limboFont2);
	CG_VgLook_Text(button->rect.x + button->rect.w - 5, button->rect.y + 11, va("%02d", CG_LimboPanel_RenderCounter_ValueForButton(counter[idx])),
	               .2f, colour, ITEM_ALIGN_RIGHT, 0, 0, &cgs.media.limboFont2);

	/* the flag picture of the stock button keeps its 3:2 shape */
	fh = button->rect.h * .42f;
	fw = fh * 1.55f;
	if (fw > button->rect.w - 12)
	{
		fw = button->rect.w - 12;
		fh = fw / 1.55f;
	}
	/* the stock button art: its frame (lit for the chosen team), then
	 * the flag, which is drawn for that frame */
	trap_R_SetColor(disabled ? dimmed : NULL);
	CG_DrawPic(button->rect.x + (button->rect.w - fw) * .5f, button->rect.y + button->rect.h * .14f, fw, fh, cgs.media.limboTeamButtonBack_off);
	if (selected)
	{
		CG_DrawPic(button->rect.x + (button->rect.w - fw) * .5f, button->rect.y + button->rect.h * .14f, fw, fh, cgs.media.limboTeamButtonBack_on);
	}
	CG_DrawPic(button->rect.x + (button->rect.w - fw) * .5f, button->rect.y + button->rect.h * .14f, fw, fh, flag);
	trap_R_SetColor(NULL);

	CG_VgLook_Text(button->rect.x + button->rect.w * .5f, button->rect.y + button->rect.h - 7, name, .16f,
	               disabled ? vg_lookDim : vg_lookText, ITEM_ALIGN_CENTER, button->rect.w - 8, 1.2f, &cgs.media.limboFont1);
}

/**
 * @brief CG_LimboPanel_ClassButton_KeyDown
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_ClassButton_KeyDown(panel_button_t *button, int key)
{
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		return qfalse;
	}


	if (CG_LimboPanel_ClassIsDisabled(CG_LimboPanel_GetTeam(), button->data[1]))
	{
		return qfalse;
	}

	if (key == K_MOUSE1)
	{
		SOUND_SELECT;

		if (cgs.ccSelectedClass != button->data[1])
		{
			cgs.ccSelectedClass = button->data[1];

			CG_LimboPanel_SetDefaultWeapon(PRIMARY_SLOT);
			CG_LimboPanel_SetDefaultWeapon(SECONDARY_SLOT);

			CG_LimboPanel_RequestWeaponStats();

			// NOTE : It used to be the case that by default selecting a class
			// automatically makes it take effect - this however means that you
			// can't look up via limbo menu e.g. if a Soldier weapon is
			// currently available without also switching to the Soldier class.
			//
			// This is by default now taken out, but can be re-enabled via
			// 'cg_limboClassClickConfirm'.
			if (cg_limboClassClickConfirm.integer)
			{
				cgs.ccManuallySetSecondaryWeapon = qfalse;
				CG_LimboPanel_SendSetupMsg(qfalse);
			}
		}

		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_ClassBar_Draw
 * @param[in] button
 */
void CG_LimboPanel_ClassBar_Draw(panel_button_t *button)
{
	const char *text = NULL;
	char       buffer[64];
	float      w;

	if (BG_CursorInRect(&medalPic0.rect))
	{
		text = GetSkillTableData(SK_BATTLE_SENSE)->skillNames;
	}
	else if (BG_CursorInRect(&medalPic1.rect))
	{
		text = GetSkillTableData(SK_EXPLOSIVES_AND_CONSTRUCTION)->skillNames;
	}
	else if (BG_CursorInRect(&medalPic2.rect))
	{
		text = GetSkillTableData(SK_FIRST_AID)->skillNames;
	}
	else if (BG_CursorInRect(&medalPic3.rect))
	{
		text = GetSkillTableData(SK_SIGNALS)->skillNames;
	}
	else if (BG_CursorInRect(&medalPic4.rect))
	{
		text = GetSkillTableData(SK_LIGHT_WEAPONS)->skillNames;
	}
	else if (BG_CursorInRect(&medalPic5.rect))
	{
		text = GetSkillTableData(SK_HEAVY_WEAPONS)->skillNames;
	}
	else if (BG_CursorInRect(&medalPic6.rect))
	{
		text = GetSkillTableData(SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS)->skillNames;
	}
	else if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		text = "JOIN A TEAM";
	}
	else if (BG_CursorInRect(&classButton0.rect))
	{
		text = BG_ClassnameForNumber(PC_SOLDIER);
	}
	else if (BG_CursorInRect(&classButton1.rect))
	{
		text = BG_ClassnameForNumber(PC_MEDIC);
	}
	else if (BG_CursorInRect(&classButton2.rect))
	{
		text = BG_ClassnameForNumber(PC_ENGINEER);
	}
	else if (BG_CursorInRect(&classButton3.rect))
	{
		text = BG_ClassnameForNumber(PC_FIELDOPS);
	}
	else if (BG_CursorInRect(&classButton4.rect))
	{
		text = BG_ClassnameForNumber(PC_COVERTOPS);
	}

	if (!text)
	{
		text = BG_ClassnameForNumber(CG_LimboPanel_GetClass());
	}

	Q_strncpyz(buffer, text, sizeof(buffer));
	Q_strupr(buffer);

	w = CG_Text_Width_Ext(buffer, button->font->scalex, 0, button->font->font);
	CG_Text_Paint_Ext(button->rect.x + (button->rect.w - w) * 0.5f, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, CG_TranslateString(buffer), 0, 0, button->font->style, button->font->font);
}

static vec4_t clrRenderClassButton  = { 1.f, 1.f, 1.f, 0.4f };
static vec4_t clrRenderClassButton2 = { 1.f, 1.f, 1.f, 0.75f };
static vec4_t clrRenderClassButton3 = { 1.f, 1.f, 1.f, 0.6f };
static vec4_t clrRenderClassButton4 = { 1.f, 0.f, 0.f, 0.5f };

/**
 * @brief CG_LimboPanel_RenderClassButton
 * @param[in] button
 */
static void CG_LimboPanel_RenderClassIcon(panel_button_t *button)
{
	int   i;
	float s0, t0, s1, t1;
	float x, y, w, h;

	CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButton2Back_off);

	if (CG_LimboPanel_GetTeam() != TEAM_SPECTATOR)
	{
		if (button->data[1] == CG_LimboPanel_GetClass())
		{
			CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButton2Back_on);
		}
		else if (BG_CursorInRect(&button->rect))
		{
			trap_R_SetColor(clrRenderClassButton);
			CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButton2Back_on);
			trap_R_SetColor(NULL);
		}
	}

	for (i = 1; i < NUM_SKILL_LEVELS; i++)
	{
		if (!BG_IsSkillAvailable(cgs.clientinfo[cg.clientNum].skill, BG_ClassSkillForClass(button->data[1]), i))
		{
			continue;
		}

		if (i == 1 || i == 2)
		{
			s0 = 0.5f;
			s1 = 1.0f;
		}
		else
		{
			s0 = 0.0f;
			s1 = 0.5f;
		}
		if (i == 2 || i == 3)
		{
			t0 = 0.5f;
			t1 = 1.0f;
		}
		else
		{
			t0 = 0.0f;
			t1 = 0.5f;
		}

		x = button->rect.x + button->rect.w * s0;
		y = button->rect.y + button->rect.h * t0;
		w = button->rect.w * 0.5f;
		h = button->rect.h * 0.5f;

		CG_AdjustFrom640(&x, &y, &w, &h);

		if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
		{
			trap_R_DrawStretchPic(x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_off);
		}
		else
		{
			if (button->data[1] == CG_LimboPanel_GetClass())
			{
				trap_R_DrawStretchPic(x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_on);
			}
			else if (BG_CursorInRect(&button->rect))
			{
				trap_R_SetColor(clrRenderClassButton3);
				trap_R_DrawStretchPic(x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_on);
				trap_R_SetColor(NULL);
			}
			else
			{
				trap_R_DrawStretchPic(x, y, w, h, s0, t0, s1, t1, cgs.media.limboClassButton2Wedge_off);
			}
		}
	}


	if (CG_LimboPanel_GetTeam() != TEAM_SPECTATOR && button->data[1] == CG_LimboPanel_GetClass())
	{
		CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButtons2[button->data[1]]);
	}
	else
	{
		if (CG_LimboPanel_GetTeam() != TEAM_SPECTATOR && CG_LimboPanel_ClassIsDisabled(CG_LimboPanel_GetTeam(), button->data[1]))
		{
			trap_R_SetColor(clrRenderClassButton4);
			CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButtons2[button->data[1]]);
		}
		else
		{
			trap_R_SetColor(clrRenderClassButton2);
			CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboClassButtons2[button->data[1]]);
		}
		trap_R_SetColor(NULL);
	}
}

/**
 * @brief CG_LimboPanel_RenderClassButton
 * @param[in] button
 * @details VanguardMod stage 3: a class card - hotkey letter (s, m, e,
 * f, c: CG_LimboPanel_KeyHandling) top left, the number of players of
 * this class in the team top right, the stock round class icon with its
 * skill wedges (CG_LimboPanel_RenderClassIcon, unchanged, drawn into a
 * square in the middle of the card) and the class name. A class over
 * its limit is drawn dim, like the red icon of the old panel.
 */
void CG_LimboPanel_RenderClassButton(panel_button_t *button)
{
	static const char *keys[NUM_PLAYER_CLASSES] = { "S", "M", "E", "F", "C" };
	panel_button_t    *counter[NUM_PLAYER_CLASSES] = { &classCounter0, &classCounter1, &classCounter2, &classCounter3, &classCounter4 };
	rectDef_t         card = button->rect;
	char              name[64];
	qboolean          spec     = CG_LimboPanel_GetTeam() == TEAM_SPECTATOR ? qtrue : qfalse;
	qboolean          disabled = !spec && CG_LimboPanel_ClassIsDisabled(CG_LimboPanel_GetTeam(), button->data[1]) ? qtrue : qfalse;
	qboolean          selected = !spec && button->data[1] == CG_LimboPanel_GetClass() ? qtrue : qfalse;
	float             size;
	int               cls = button->data[1];

	if (cls < 0 || cls >= NUM_PLAYER_CLASSES)
	{
		return;
	}

	CG_VgLimbo_Card(&card, selected, !spec && !disabled && BG_CursorInRect(&card));
	CG_VgLook_Text(card.x + 4, card.y + 7, keys[cls], .11f, vg_lookDim, ITEM_ALIGN_LEFT, 0, 0, &cgs.media.limboFont2);
	CG_VgLook_Text(card.x + card.w - 4, card.y + 10, va("%02d", CG_LimboPanel_RenderCounter_ValueForButton(counter[cls])),
	               .17f, vg_lookMuted, ITEM_ALIGN_RIGHT, 0, 0, &cgs.media.limboFont2);

	/* the icon square: as big as the card allows under the counter and
	 * above the name */
	size = card.h - 30;
	if (size > card.w - 10)
	{
		size = card.w - 10;
	}
	button->rect.x = card.x + (card.w - size) * .5f;
	button->rect.y = card.y + 12;
	button->rect.w = size;
	button->rect.h = size;
	CG_LimboPanel_RenderClassIcon(button);
	button->rect = card;

	Q_strncpyz(name, BG_ClassnameForNumber(cls), sizeof(name));
	Q_strupr(name);
	CG_VgLook_Text(card.x + card.w * .5f, card.y + card.h - 6, CG_TranslateString(name), .14f,
	               disabled ? vg_lookDim : vg_lookText, ITEM_ALIGN_CENTER, card.w - 6, 1.f, &cgs.media.limboFont1);
}

/**
 * @brief CG_LimboPanel_GetMaxObjectives
 * @return
 */
int CG_LimboPanel_GetMaxObjectives(void)
{
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		return 0;
	}

	return Q_atoi(Info_ValueForKey(CG_ConfigString(CS_MULTI_INFO), "o")); // numobjectives
}

/**
 * @brief CG_LimboPanel_ObjectiveText_KeyDown
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_ObjectiveText_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		int max = CG_LimboPanel_GetMaxObjectives();

		SOUND_SELECT;

		if (button->data[7] == 0)
		{
			if (++cgs.ccSelectedObjective > max)
			{
				cgs.ccSelectedObjective = 0;
			}
		}
		else
		{
			if (--cgs.ccSelectedObjective < 0)
			{
				cgs.ccSelectedObjective = max;
			}
		}

		CG_LimboPanel_RequestObjective();

		return qtrue;
	}

	return qfalse;
}

void CG_LimboPanel_RenderObjectiveText(panel_button_t *button)
{
	const char *cs;
	char       *info, *s, *p;
	float      y, bottom;
	char       buffer[1024];
	int        status = 0;

	if (cg_gameType.integer == GT_WOLF_LMS)
	{
		//cs = CG_ConfigString( CS_MULTI_MAPDESC );
		//Q_strncpyz( buffer, cs, sizeof(buffer) );

		Q_strncpyz(buffer, cg.objMapDescription_Neutral, sizeof(buffer));
	}
	else
	{
		if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
		{
			//cs = CG_ConfigString( CS_MULTI_MAPDESC3 );
			//Q_strncpyz( buffer, cs, sizeof(buffer) );

			Q_strncpyz(buffer, cg.objMapDescription_Neutral, sizeof(buffer));
		}
		else
		{
			if (cgs.ccSelectedObjective != CG_LimboPanel_GetMaxObjectives())
			{
				cs = CG_ConfigString(CS_MULTI_OBJECTIVE);

				if (CG_LimboPanel_GetTeam() == TEAM_AXIS)
				{
					//info = Info_ValueForKey( cs, "axis_desc" );
					info   = cg.objDescription_Axis[cgs.ccSelectedObjective];
					status = Q_atoi(Info_ValueForKey(cs, va("x%i", cgs.ccSelectedObjective + 1)));
				}
				else
				{
					//info = Info_ValueForKey( cs, "allied_desc" );
					info   = cg.objDescription_Allied[cgs.ccSelectedObjective];
					status = Q_atoi(Info_ValueForKey(cs, va("a%i", cgs.ccSelectedObjective + 1)));
				}

				if (!(info && *info))
				{
					info = "No Information Supplied";
				}

				Q_strncpyz(buffer, info, sizeof(buffer));
			}
			else
			{
				if (CG_LimboPanel_GetTeam() == TEAM_AXIS)
				{
					Q_strncpyz(buffer, cg.objMapDescription_Axis, sizeof(buffer));
				}
				else
				{
					Q_strncpyz(buffer, cg.objMapDescription_Allied, sizeof(buffer));
				}
			}
		}
	}

	/* VanguardMod stage 3: the objectives box of the mockup - head line
	 * "OBJECTIVES" with the "n of m" counter between the previous / next
	 * arrows (objectivePanelButtonUp / Down) and the radio briefing
	 * button, light text on the dark card; the "completed" / "failed"
	 * stamps stay. Lines that do not fit the box are not drawn (the old
	 * paper card let them run out of its frame). */
	CG_VgLook_Label(button->rect.x, button->rect.y + 9, __("OBJECTIVES"), .12f, vg_lookMuted, ITEM_ALIGN_LEFT);

	if (cg_gameType.integer != GT_WOLF_LMS && CG_LimboPanel_GetTeam() != TEAM_SPECTATOR)
	{
		const char *ofTxt;

		if (cgs.ccSelectedObjective == CG_LimboPanel_GetMaxObjectives())
		{
			ofTxt = va(__("%d of %d"), 1, CG_LimboPanel_GetMaxObjectives() + 1);
		}
		else
		{
			ofTxt = va(__("%d of %d"), cgs.ccSelectedObjective + 2, CG_LimboPanel_GetMaxObjectives() + 1);
		}

		/* centred between the two arrows at the right end of the head */
		CG_VgLook_Text(button->rect.x + button->rect.w - 22, button->rect.y + 9, ofTxt, .12f, vg_lookMuted, ITEM_ALIGN_CENTER, 0, 0, &cgs.media.limboFont2);
	}

	while ((s = strchr(buffer, '*')))
	{
		*s = '\n';
	}

	CG_FitTextToWidth_Ext(buffer, button->font->scalex, button->rect.w - 4, sizeof(buffer), &cgs.media.limboFont2);

	y      = button->rect.y + 21;
	bottom = button->rect.y + button->rect.h;

	s = p = buffer;
	while (*p && y <= bottom)
	{
		if (*p == '\n')
		{
			*p++ = '\0';
			CG_Text_Paint_Ext(button->rect.x, y, button->font->scalex, button->font->scaley, button->font->colour, s, 0, 0, 0, &cgs.media.limboFont2);
			y += 7.5f;
			s  = p;
		}
		else
		{
			p++;
		}
	}

	if (status == 1 || status == 2)
	{
		/* the stamp over the right half of the text, like on the old card */
		CG_DrawPic(button->rect.x + button->rect.w * .45f, button->rect.y + 14, button->rect.w * .4f, button->rect.h - 16, cgs.media.ccStamps[status - 1]);
	}
}

/**
 * @brief CG_LimboPanel_RenderObjectiveBack
 * @param[in] button
 */
void CG_LimboPanel_RenderObjectiveBack(panel_button_t *button)
{
	CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboObjectiveBack[TEAM_SPECTATOR - TEAM_AXIS]);
}

/**
 * @brief CG_LimboPanel_RenderCommandMap
 * @param[in] button
 */
void CG_LimboPanel_RenderCommandMap(panel_button_t *button)
{
	CG_DrawMap(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.ccFilter, NULL, qtrue, 1.f, qtrue, qtrue);
	CG_CommandMap_DrawHighlightText();
}

/**
 * @brief CG_LimboPanel_RenderLight_GetValue
 * @param[in] button
 * @return
 */
qboolean CG_LimboPanel_RenderLight_GetValue(panel_button_t *button)
{
	switch (button->data[0])
	{
	case 0:
		return (CG_LimboPanel_GetClass() == button->data[1]) ? qtrue : qfalse;
	case 1:
		return (CG_LimboPanel_GetTeam() == teamOrder[button->data[1]]) ? qtrue : qfalse;
	default:
		break;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_RenderLight
 * @param[in] button
 * @todo Need cleanup
 */
void CG_LimboPanel_RenderLight(panel_button_t *button)
{
	if (CG_LimboPanel_RenderLight_GetValue(button))
	{
//      if( !button->data[2] || (button->data[2] - cg.time < 0) ) {
		button->data[3] = button->data[3] ^ 1;
//          if( button->data[3] ) {
//              button->data[2] = cg.time + rand() % 200;
//          } else {
//              button->data[2] = cg.time + rand() % 1000;
//          }
//      }

		CG_DrawPic(button->rect.x - 4, button->rect.y - 2, button->rect.w + 4, button->rect.h + 4, button->data[3] ? cgs.media.limboLight_on2 : cgs.media.limboLight_on);
	}
	else
	{
		CG_DrawPic(button->rect.x - 4, button->rect.y - 2, button->rect.w + 4, button->rect.h + 4, cgs.media.limboLight_off);
	}
}

/**
 * @brief CG_DrawPlayerHead
 * @param[in] rect
 * @param[in] character
 * @param[in] headcharacter
 * @param[in] yaw
 * @param[in] pitch
 * @param[in] drawHat
 * @param[in] animation
 * @param[in] painSkin
 * @param[in] rank
 * @param[in] spectator - unused
 * @param[in] team
 */
void CG_DrawPlayerHead(rectDef_t *rect, bg_character_t *character, bg_character_t *headcharacter, float yaw, float pitch, qboolean drawHat, hudHeadAnimNumber_t animation, qhandle_t painSkin, int rank, qboolean spectator, int team)
{
	float       len;
	vec3_t      origin;
	vec3_t      mins, maxs, angles;
	float       x, y, w, h;
	refdef_t    refdef;
	refEntity_t head, hat, mrank;

	if (!character)
	{
		return;
	}

	trap_R_SaveViewParms();

	x = rect->x;
	y = rect->y;
	w = rect->w;
	h = rect->h;

	CG_AdjustFrom640(&x, &y, &w, &h);

	Com_Memset(&refdef, 0, sizeof(refdef));

	refdef.rdflags = RDF_NOWORLDMODEL;
	AxisClear(refdef.viewaxis);

	refdef.fov_x = 8;
	refdef.fov_y = 10;

	refdef.x      = x;
	refdef.y      = y;
	refdef.width  = w;
	refdef.height = h;

	refdef.time = cg.time;

	trap_R_ClearScene();

	// offset the origin y and z to center the head
	trap_R_ModelBounds(character->hudhead, mins, maxs);

	origin[2] = -0.7f * (mins[2] + maxs[2]);
	origin[1] = 0.5f * (mins[1] + maxs[1]);

	// calculate distance so the head nearly fills the box
	// assume heads are taller than wide
	len       = 3.5f * (maxs[2] - mins[2]);
	origin[0] = len / tan(20 / 2);   // 0.268;  // len / tan( fov/2 )

	angles[PITCH] = pitch;
	angles[YAW]   = yaw;
	angles[ROLL]  = 0;

	Com_Memset(&head, 0, sizeof(head));
	AnglesToAxis(angles, head.axis);
	VectorCopy(origin, head.origin);
	head.hModel     = headcharacter->hudhead;
	head.customSkin = headcharacter->hudheadskin;
	head.renderfx   = RF_NOSHADOW | RF_FORCENOLOD;      // no stencil shadows

	// light the model with the current lightgrid
	//VectorCopy( cg.refdef.vieworg, head.lightingOrigin );
	if (!cg.showGameView)
	{
		head.renderfx |= /*RF_LIGHTING_ORIGIN |*/ RF_MINLIGHT;
	}

	CG_HudHeadAnimation(headcharacter, &cg.predictedPlayerEntity.pe.hudhead, &head.oldframe, &head.frame, &head.backlerp, animation);

	if (drawHat)
	{
		Com_Memset(&hat, 0, sizeof(hat));
		hat.hModel     = character->accModels[ACC_HAT];
		hat.customSkin = character->accSkins[ACC_HAT];
		hat.renderfx   = RF_NOSHADOW | RF_FORCENOLOD;   // no stencil shadows

		// light the model with the current lightgrid
		//VectorCopy( cg.refdef.vieworg, hat.lightingOrigin );
		if (!cg.showGameView)
		{
			hat.renderfx |= /*RF_LIGHTING_ORIGIN |*/ RF_MINLIGHT;
		}

		CG_PositionEntityOnTag(&hat, &head, "tag_mouth", 0, NULL);

		if (rank)
		{
			Com_Memset(&mrank, 0, sizeof(mrank));

			mrank.hModel       = character->accModels[ACC_RANK];
			mrank.customShader = rankicons[rank][team == TEAM_AXIS ? 1 : 0][1].shader;
			mrank.renderfx     = RF_NOSHADOW | RF_FORCENOLOD;   // no stencil shadows

			CG_PositionEntityOnTag(&mrank, &head, "tag_mouth", 0, NULL);
		}
	}

	head.shaderRGBA[0] = 255;
	head.shaderRGBA[1] = 255;
	head.shaderRGBA[2] = 255;
	head.shaderRGBA[3] = 255;

	hat.shaderRGBA[0] = 255;
	hat.shaderRGBA[1] = 255;
	hat.shaderRGBA[2] = 255;
	hat.shaderRGBA[3] = 255;

	mrank.shaderRGBA[0] = 255;
	mrank.shaderRGBA[1] = 255;
	mrank.shaderRGBA[2] = 255;
	mrank.shaderRGBA[3] = 255;

	trap_R_AddRefEntityToScene(&head);

	if (painSkin)
	{
		head.customShader = 0;
		head.customSkin   = painSkin;
		trap_R_AddRefEntityToScene(&head);
	}

	if (drawHat)
	{
		trap_R_AddRefEntityToScene(&hat);

		if (rank)
		{
			trap_R_AddRefEntityToScene(&mrank);
		}
	}
	trap_R_RenderScene(&refdef);

// render to texture api example
// draws the player head on one of the fueldump textures.
#ifdef TEST_API_RENDERTOTEXTURE
	{
		static int texid = 0;

		if (!texid)
		{
			texid = trap_R_GetTextureId("textures/stone/mxsnow3.tga");
		}
		trap_R_RenderToTexture(texid, 0, 0, 256, 256);
	}
#endif

	trap_R_RestoreViewParms();
}

/**
 * @brief CG_LimboPanel_RenderHead
 * @param[in] button
 */
void CG_LimboPanel_RenderHead(panel_button_t *button)
{
	vec4_t clrBackRenderHead = { 0.05f, 0.05f, 0.05f, 1.f };

	if (CG_LimboPanel_GetTeam() != TEAM_SPECTATOR)
	{
		CG_FillRect(button->rect.x, button->rect.y, button->rect.w, button->rect.h, clrBackRenderHead);
		CG_DrawPlayerHead(&button->rect, CG_LimboPanel_GetCharacter(), CG_LimboPanel_GetCharacter(), 180, 0, qtrue, HD_IDLE4, 0, cgs.clientinfo[cg.clientNum].rank, qfalse, CG_LimboPanel_GetTeam());
	}
	else
	{
		// TODO:
		//CG_FillRect( button->rect.x, button->rect.y, button->rect.w, button->rect.h, colorBlack );
		//CG_DrawPlayerHead( &button->rect, BG_GetCharacter( TEAM_ALLIES, PC_SOLDIER ), BG_GetCharacter( TEAM_ALLIES, PC_SOLDIER ), 180, 0, qtrue, HD_IDLE4, 0, 0, qtrue );

		if (cgs.clientinfo[cg.clientNum].shoutcaster)
		{
			CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboShoutcaster);
		}
		else
		{
			CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboSpectator);
		}
	}

	/* VanguardMod stage 3: a 1 px frame in the panel colour instead of
	 * the old metal surround pictures */
	CG_DrawRect_FixedBorder(button->rect.x, button->rect.y, button->rect.w, button->rect.h, 1, vg_lookBorder);
}

/**
 * @brief CG_LimboPanel_Filter_KeyDown
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_Filter_KeyDown(panel_button_t *button, int key)
{
	if (key == K_MOUSE1)
	{
		SOUND_FILTER;

		cgs.ccFilter ^= (1 << button->data[0]);
		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_Filter_Draw
 * @param[in] button
 */
void CG_LimboPanel_Filter_Draw(panel_button_t *button)
{
	/* VanguardMod stage 3: the filter column left of the map - a dark
	 * tile with the stock filter icon; a filter that hides its icons
	 * (bit set in cgs.ccFilter) is drawn dim, the tile under the mouse
	 * gets a light frame. */
	static vec4_t dimmed = { 1.f, 1.f, 1.f, .28f };
	qboolean      hidden = (cgs.ccFilter & (1 << button->data[0])) ? qtrue : qfalse;

	CG_FillRect(button->rect.x, button->rect.y, button->rect.w, button->rect.h, vg_lookCardDark);
	CG_DrawRect_FixedBorder(button->rect.x, button->rect.y, button->rect.w, button->rect.h, 1,
	                        BG_CursorInRect(&button->rect) ? vg_lookMuted : vg_lookBorder);
	trap_R_SetColor(hidden ? dimmed : NULL);
	CG_DrawPic(button->rect.x + 2, button->rect.y + 2, button->rect.w - 4, button->rect.h - 4, cgs.media.ccFilterPics[button->data[0]]);
	trap_R_SetColor(NULL);
}

/**
 * @brief CG_LimboPanel_RenderSkillIcon
 * @param[in] button
 */
void CG_LimboPanel_RenderSkillIcon(panel_button_t *button)
{
	qhandle_t shader;

	if (cg_gameType.integer == GT_WOLF_LMS /*|| CG_LimboPanel_GetTeam() == TEAM_SPECTATOR*/)
	{
		return;
	}

	switch (button->data[0])
	{
	case 0:
		shader = cgs.media.limboSkillsBS;
		break;
	case 1:
		shader = cgs.media.limboSkillsLW;
		break;
	case 2:
		shader = cgs.media.limboClassButtons[CG_LimboPanel_GetClass()];
		break;
	default:
		return;
	}

	CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, shader);
}

#ifdef FEATURE_PRESTIGE
/**
 * @brief CG_LimboPanel_Prestige_Draw
 * @param[in] button
 */
void CG_LimboPanel_Prestige_Draw(panel_button_t *button)
{
	const char *text = NULL;
	float      w;

	if (cg_gameType.integer == GT_WOLF_STOPWATCH || cg_gameType.integer == GT_WOLF_LMS || cg_gameType.integer == GT_WOLF_CAMPAIGN)
	{
		return;
	}

	if (!cgs.prestige)
	{
		return;
	}

	if (cgs.clientinfo[cg.clientNum].shoutcaster)
	{
		return;
	}

	text = va("%3i", cgs.clientinfo[cg.clientNum].prestige);

	w = CG_Text_Width_Ext(text, button->font->scalex, 0, button->font->font);
	CG_Text_Paint_Ext(button->rect.x + (button->rect.w - w) * 0.5f, button->rect.y, button->font->scalex, button->font->scaley, button->font->colour, CG_TranslateString(text), 0, 0, button->font->style, button->font->font);
}

/**
 * @brief CG_LimboPanel_RenderPrestigeIcon
 * @param[in] button
 */
void CG_LimboPanel_RenderPrestigeIcon(panel_button_t *button)
{
	int i, j, skillMax, cnt = 0;

	if (cg_gameType.integer == GT_WOLF_STOPWATCH || cg_gameType.integer == GT_WOLF_LMS || cg_gameType.integer == GT_WOLF_CAMPAIGN)
	{
		return;
	}

	if (!cgs.prestige)
	{
		return;
	}

	if (cgs.clientinfo[cg.clientNum].shoutcaster)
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
		CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.prestigePics[0]);
	}
	else
	{
		trap_R_SetColor(colorYellow);
		CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.prestigePics[2]);
		trap_R_SetColor(NULL);
	}
}
#endif

/**
 * @brief CG_LimboPanel_WeaponLights_KeyDown
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_WeaponLights_KeyDown(panel_button_t *button, int key)
{
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		return qfalse;
	}

	if (key == K_MOUSE1)
	{
		SOUND_SELECT;

		cgs.ccSelectedWeaponSlot = button->data[0];

		if (cgs.ccSelectedWeaponSlot == 0)
		{
			cgs.ccManuallySetSecondaryWeapon = qtrue;
		}

		CG_LimboPanel_RequestWeaponStats();
		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_WeaponLights
 * @param[in] button
 */
void CG_LimboPanel_WeaponLights(panel_button_t *button)
{
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboWeaponNumber_off);
	}
	else
	{
		CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, button->data[0] == cgs.ccSelectedWeaponSlot ? cgs.media.limboWeaponNumber_on : cgs.media.limboWeaponNumber_off);
	}
}

/**
 * @brief CG_LimboPanel_WeaponPanel_KeyDown
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_WeaponPanel_KeyDown(panel_button_t *button, int key)
{
	button->data[7] = 0;

	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		return qfalse;
	}

	if (key == K_MOUSE1)
	{
		SOUND_SELECT;

		BG_PanelButtons_SetFocusButton(button);
		return qtrue;
	}

	return qfalse;
}

/**
 * @brief Select 'weaponIndex'th weapon button when weapon panel is being shown.
 * @param[in] button
 * @param[in] weaponIndex
 */
static void CG_LimboPanel_WeaponPanel_SelectButton(panel_button_t *button, int weaponIndex)
{

	CG_LimboPanel_SetSelectedWeaponNum(cgs.ccSelectedWeaponSlot, (weapon_t)button->data[weaponIndex]);

	if (!CG_LimboPanel_IsValidSelectedWeapon(SECONDARY_SLOT))
	{
		CG_LimboPanel_SetDefaultWeapon(SECONDARY_SLOT);
	}

	CG_LimboPanel_RequestWeaponStats();
}

/**
 * @brief CG_LimboPanel_WeaponPanel_KeyUp
 * @param[in] button
 * @param[in] key
 * @return
 */
qboolean CG_LimboPanel_WeaponPanel_KeyUp(panel_button_t *button, int key)
{
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		return qfalse;
	}

	if (key == K_MOUSE1)
	{
		if (BG_PanelButtons_GetFocusButton() == button)
		{
			rectDef_t rect;
			int       cnt;

			/* VanguardMod stage 3: the list rows are VG_LB_DROP_H high
			 * (not a whole card) and stacked upwards from the card -
			 * the same geometry CG_LimboPanel_WeaponPanel draws */
			Com_Memcpy(&rect, &button->rect, sizeof(rect));
			rect.h  = VG_LB_DROP_H;
			rect.y -= rect.h;   // skip first (0) weap

			for (cnt = 1; button->data[cnt] != 0; cnt++, rect.y -= rect.h)
			{
				if (!BG_CursorInRect(&rect))
				{
					continue;
				}

				CG_LimboPanel_WeaponPanel_SelectButton(button, cnt);

				break;
			}

			BG_PanelButtons_SetFocusButton(NULL);

			return qtrue;
		}
	}

	return qfalse;
}


/**
 * @brief CG_LimboPanel_WeaponPanel_DrawWeapon
 * @param[in] rect
 * @param[in] weap
 * @param[in] highlight
 * @param[in] ofTxt
 * @param[in] disabled
 */
void CG_LimboPanel_WeaponPanel_DrawWeapon(rectDef_t *rect, weapon_t weap, qboolean highlight, const char *ofTxt, qboolean disabled)
{
	/* VanguardMod stage 3: one row of the open weapon list (the card of
	 * the selected weapon is CG_VgLimbo_WeaponCard): name, "n of m" and
	 * a small weapon picture; the row under the mouse is lit. A weapon
	 * the server does not hand out at the moment (limit reached) keeps
	 * the stock "out of stock" overlay. */
	static vec4_t oos = { 1.f, 1.f, 1.f, .6f };
	float         iw, ih, ix;
	qboolean      hover = highlight && BG_CursorInRect(rect) ? qtrue : qfalse;
	char          name[64];
	static vec4_t opaque = { .055f, .047f, .04f, 1.f };

	/* the list opens over the cards above it: an opaque base first, the
	 * card faces are translucent */
	CG_FillRect(rect->x, rect->y, rect->w, rect->h, opaque);
	CG_VgLimbo_Card(rect, hover, qfalse);
	Q_strncpyz(name, GetWeaponTableData(weap)->desc, sizeof(name));
	Q_strupr(name);
	CG_VgLook_Text(rect->x + 6, rect->y + rect->h * .5f + 3, name, .15f, hover ? colorWhite : vg_lookText, ITEM_ALIGN_LEFT,
	               rect->w * .5f, .8f, &cgs.media.limboFont1);
	if (ofTxt)
	{
		CG_VgLook_Text(rect->x + rect->w - 4, rect->y + rect->h * .5f + 2.5f, ofTxt, .11f, vg_lookMuted, ITEM_ALIGN_RIGHT, 0, 0, &cgs.media.limboFont2);
	}

	/* picture: the stock card art (140 x 42 units) scaled into the row */
	ih = rect->h - 4;
	iw = ih * 140.f / 42.f;
	ix = rect->x + rect->w * .55f;
	CG_DrawPicST(ix, rect->y + 2, cg_weapons[weap].weaponCardScale[0] * iw, cg_weapons[weap].weaponCardScale[1] * ih,
	             cg_weapons[weap].weaponCardPointS[0], cg_weapons[weap].weaponCardPointT[0],
	             cg_weapons[weap].weaponCardPointS[1], cg_weapons[weap].weaponCardPointT[1],
	             cg_weapons[weap].weaponCardIcon);
	if (disabled)
	{
		trap_R_SetColor(oos);
		CG_DrawPic(ix, rect->y + 2, iw, ih, cgs.media.limboWeaponCardOOS);
		trap_R_SetColor(NULL);
	}
}

static vec4_t clrBackBorder  = { 0.1f, 0.1f, 0.1f, 1.f };
static vec4_t clrBackBorder2 = { 0.2f, 0.2f, 0.2f, 1.f };

#define BRDRSIZE 4

/**
 * @brief CG_DrawBorder
 * @param[in] x
 * @param[in] y
 * @param[in] w
 * @param[in] h
 * @param[in] fill
 * @param[in] drawMouseOver
 */
void CG_DrawBorder(float x, float y, float w, float h, qboolean fill, qboolean drawMouseOver)
{
	// top / bottom
	CG_DrawPic(x, y - BRDRSIZE, w, BRDRSIZE, cgs.media.limboWeaponCardSurroundH);
	CG_DrawPicST(x, y + h, w, BRDRSIZE, 0.f, 1.f, 1.f, 0.f, cgs.media.limboWeaponCardSurroundH);

	CG_DrawPic(x - BRDRSIZE, y, BRDRSIZE, h, cgs.media.limboWeaponCardSurroundV);
	CG_DrawPicST(x + w, y, BRDRSIZE, h, 1.f, 0.f, 0.f, 1.f, cgs.media.limboWeaponCardSurroundV);

	CG_DrawPicST(x - BRDRSIZE, y - BRDRSIZE, BRDRSIZE, BRDRSIZE, 0.f, 0.f, 1.f, 1.f, cgs.media.limboWeaponCardSurroundC);
	CG_DrawPicST(x + w, y - BRDRSIZE, BRDRSIZE, BRDRSIZE, 1.f, 0.f, 0.f, 1.f, cgs.media.limboWeaponCardSurroundC);
	CG_DrawPicST(x + w, y + h, BRDRSIZE, BRDRSIZE, 1.f, 1.f, 0.f, 0.f, cgs.media.limboWeaponCardSurroundC);
	CG_DrawPicST(x - BRDRSIZE, y + h, BRDRSIZE, BRDRSIZE, 0.f, 1.f, 1.f, 0.f, cgs.media.limboWeaponCardSurroundC);

	if (fill)
	{
		if (drawMouseOver)
		{
			rectDef_t rect;

			rect.x = x;
			rect.y = y;
			rect.w = w;
			rect.h = h;

			if (BG_CursorInRect(&rect))
			{
				CG_FillRect(x, y, w, h, clrBackBorder2);
			}
			else
			{
				CG_FillRect(x, y, w, h, clrBackBorder);
			}
		}
		else
		{
			CG_FillRect(x, y, w, h, clrBackBorder);
		}
	}
}

/**
 * @brief CG_LimboPanel_Border_Draw
 * @param[in] button
 */
void CG_LimboPanel_Border_Draw(panel_button_t *button)
{
	/* VanguardMod stage 3: the OK / CANCEL buttons of the mockup. OK
	 * (data[0] 1) is the red primary button, CANCEL a dark outlined one;
	 * both light up under the mouse. The texts are drawn here (the old
	 * panel had extra text buttons on top). */
	static vec4_t okFace  = { .52f, .09f, .09f, .95f };
	static vec4_t okHover = { .64f, .12f, .12f, 1.f };
	static vec4_t okLine  = { .72f, .11f, .11f, 1.f };
	qboolean      hover   = BG_CursorInRect(&button->rect);
	qboolean      primary = button->data[0] ? qtrue : qfalse;

	if (primary)
	{
		CG_FillRect(button->rect.x, button->rect.y, button->rect.w, button->rect.h, hover ? okHover : okFace);
		CG_DrawRect_FixedBorder(button->rect.x, button->rect.y, button->rect.w, button->rect.h, 1, okLine);
	}
	else
	{
		CG_VgLimbo_Card(&button->rect, qfalse, hover);
	}
	CG_VgLook_Text(button->rect.x + button->rect.w * .5f, button->rect.y + button->rect.h * .5f + (primary ? 4.5f : 3.f),
	               primary ? __("OK") : __("CANCEL"), primary ? .24f : .15f, hover ? colorWhite : vg_lookText,
	               ITEM_ALIGN_CENTER, button->rect.w - 8, primary ? 3.f : 1.6f, &cgs.media.limboFont1);
}


/**
 * @brief For a given weapon, return with it's weapon_t if it's a selectable
 * weapon option in the weapon panel, otherwise WP_NONE.
 * @param[in] classInfo
 * @param[in] weapon
 */
static weapon_t CG_LimboPanel_WeaponPanel_GetSelectableWeaponOption(bg_playerclass_t *classInfo, int weapon)
{
	if (cgs.ccSelectedWeaponSlot == PRIMARY_SLOT)
	{
		// is player had the minimum level required to use this weapon
		if (!BG_IsSkillAvailable(cgs.clientinfo[cg.clientNum].skill, classInfo->classPrimaryWeapons[weapon].skill, classInfo->classPrimaryWeapons[weapon].minSkillLevel))
		{
			return WP_NONE;
		}

		return classInfo->classPrimaryWeapons[weapon].weapon;
	}
	else
	{
		// is player had the minimum level required to use this weapon
		if (!BG_IsSkillAvailable(cgs.clientinfo[cg.clientNum].skill, classInfo->classSecondaryWeapons[weapon].skill, classInfo->classSecondaryWeapons[weapon].minSkillLevel))
		{
			return WP_NONE;
		}

		// if player handling a similar weapon in primary slot, don't show it
		if (classInfo->classSecondaryWeapons[weapon].weapon == cgs.ccSelectedPrimaryWeapon)
		{
			return WP_NONE;
		}

		return classInfo->classSecondaryWeapons[weapon].weapon;
	}
}

/**
 * @brief CG_LimboPanel_WeaponPanel
 * @param[in] button
 */
void CG_LimboPanel_WeaponPanel(panel_button_t *button)
{
	bg_playerclass_t *classInfo;
	weapon_t         weap;
	int              i, x, cnt = 0, totalCnt;
	rectDef_t        rect;

	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		/* VanguardMod stage 3: no loadout as spectator / shoutcaster -
		 * a plain card with the role, like the old blank card */
		CG_VgLimbo_Card(&button->rect, qfalse, qfalse);
		CG_VgLook_Text(button->rect.x + 10, button->rect.y + button->rect.h * .5f + 4,
		               cgs.clientinfo[cg.clientNum].shoutcaster ? __("SHOUTCASTER") : __("SPECTATOR"), .2f, vg_lookMuted,
		               ITEM_ALIGN_LEFT, button->rect.w - 20, 1.5f, &cgs.media.limboFont1);
		return;
	}

	classInfo = CG_LimboPanel_GetPlayerClass();
	if (!classInfo)
	{
		return;
	}

	weap     = CG_LimboPanel_GetSelectedWeapon(cgs.ccSelectedWeaponSlot);
	totalCnt = CG_LimboPanel_WeaponCount(cgs.ccSelectedWeaponSlot);

	/* the open list: rows of VG_LB_DROP_H stacked upwards from the card
	 * (CG_LimboPanel_WeaponPanel_KeyUp uses the same geometry) */
	Com_Memcpy(&rect, &button->rect, sizeof(rect));
	rect.h  = VG_LB_DROP_H;
	rect.y -= rect.h;

	Com_Memset(button->data, 0, sizeof(button->data));

	for (i = 0, x = 1; i < MAX_WEAPS_PER_CLASS; i++)
	{
		weapon_t cycleWeap = CG_LimboPanel_WeaponPanel_GetSelectableWeaponOption(classInfo, i);
		if (cycleWeap != WP_NONE)
		{
			++cnt;

			if (cycleWeap == weap)
			{
				CG_VgLimbo_WeaponCard(&button->rect, cgs.ccSelectedWeaponSlot, weap, qtrue,
				                      totalCnt > 1 ? va(__("%d of %d"), cnt, totalCnt) : NULL, CG_LimboPanel_RealWeaponIsDisabled(weap));
				button->data[0] = weap;
			}
			else if (BG_PanelButtons_GetFocusButton() == button)
			{
				CG_LimboPanel_WeaponPanel_DrawWeapon(&rect, cycleWeap, qtrue, va(__("%d of %d"), cnt, totalCnt), CG_LimboPanel_RealWeaponIsDisabled(cycleWeap));

				button->data[x] = cycleWeap;

				rect.y -= rect.h;
				x++;
			}
		}
	}

	/* the open list gets one frame around all its rows */
	if (BG_PanelButtons_GetFocusButton() == button && totalCnt > 1)
	{
		CG_DrawRect_FixedBorder(button->rect.x, button->rect.y - (totalCnt - 1) * VG_LB_DROP_H, button->rect.w,
		                        (totalCnt - 1) * VG_LB_DROP_H, 1, vg_lookMuted);
	}
	else if (totalCnt > 1 && BG_CursorInRect(&button->rect))
	{
		/* a click opens the list: say so where the old card had its arrow */
		CG_DrawRect_FixedBorder(button->rect.x, button->rect.y, button->rect.w, button->rect.h, 1, vg_lookText);
	}
}

/**
 * @brief CG_LimboPanel_RenderCounterNumber
 * @param[in] x
 * @param[in] y
 * @param[in] w
 * @param[in] h
 * @param[in] number
 * @param[in] shaderBack
 * @param[in] shaderRoll
 * @param[in] numbuttons
 */
void CG_LimboPanel_RenderCounterNumber(float x, float y, float w, float h, float number, qhandle_t shaderBack, qhandle_t shaderRoll, int numbuttons)
{
	float numberS = (((numbuttons - 1) - number) + 0) * (1.f / numbuttons);
	float numberE = (((numbuttons - 1) - number) + 1) * (1.f / numbuttons);

	CG_AdjustFrom640(&x, &y, &w, &h);
	trap_R_DrawStretchPic(x, y, w, h, 0, 0, 1, 1, shaderBack);
	trap_R_DrawStretchPic(x, y, w, h, 0, numberS, 1, numberE, shaderRoll);
}

/**
 * @brief CG_LimboPanel_ClassSkillForPosition
 * @param[in] position
 * @return
 */
skillType_t CG_LimboPanel_ClassSkillForPosition(int position)
{
	switch (position)
	{
	case 0:
		return SK_BATTLE_SENSE;
	case 1:
		return SK_LIGHT_WEAPONS;
	case 2:
	default:
		return BG_ClassSkillForClass(CG_LimboPanel_GetClass());;
	}
}

/**
 * @brief CG_LimboPanel_RenderCounter_ValueForButton
 * @param[in] button
 * @return
 */
int CG_LimboPanel_RenderCounter_ValueForButton(panel_button_t *button)
{
	int i, count = 0;

	switch (button->data[0])
	{
	case 0:     // class counts
		if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR || CG_LimboPanel_GetRealTeam() != CG_LimboPanel_GetTeam())
		{
			return 0;     // dont give class counts unless we are on that team (or spec)
		}
		for (i = 0; i < MAX_CLIENTS; i++)
		{
			if (!cgs.clientinfo[i].infoValid)
			{
				continue;
			}
			if (cgs.clientinfo[i].team != CG_LimboPanel_GetTeam() || cgs.clientinfo[i].cls != button->data[1])
			{
				continue;
			}

			count++;
		}
		return count;
	case 1:     // team counts
		for (i = 0; i < MAX_CLIENTS; i++)
		{
			if (!cgs.clientinfo[i].infoValid)
			{
				continue;
			}

			if (cgs.clientinfo[i].team != teamOrder[button->data[1]])
			{
				continue;
			}

			count++;
		}
		return count;
	case 2:     // xp
		return cg.xp;
	case 3:     // respawn time
		if (cgs.gamestate != GS_PLAYING)
		{
			if (cg.warmup)
			{
				return (cg.warmup - cg.time) / 1000;
			}

			return 0;
		}
		if (cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR)
		{
			return 0;
		}
		return CG_GetReinfTime(qtrue);
	case 4:     // skills
		return (1 << cgs.clientinfo[cg.clientNum].skill[CG_LimboPanel_ClassSkillForPosition(button->data[1])]) - 1;
	case 5:     // clock
		if (cgs.gamestate != GS_PLAYING)
		{
			count = cgs.timelimit * 60;
			switch (button->data[1])
			{
			case 0:         // secs
				return count % 60;
			case 1:         // mins
				return count / 60;
			default:
				break;
			}
			return 0;
		}
		if (cgs.timelimit == 0.f)
		{
			return 0;
		}
		count = ((cgs.timelimit * 60000) - (cg.time - cgs.levelStartTime)) / 1000; // 60 * 1000
		switch (button->data[1])
		{
		case 0:         // secs
			return count % 60;
		case 1:         // mins
			return count / 60;
		default:
			break;
		}
		return 0;
	case 6:     // stats
		switch (button->data[1])
		{
		case 0:
			return cgs.ccWeaponShots;
		case 1:
			return cgs.ccWeaponHits;
		case 2:
			return cgs.ccWeaponShots != 0 ? 100 * cgs.ccWeaponHits / cgs.ccWeaponShots : 0;
		default:
			break;
		}
		return 0;
	default:
		break;
	}

	return 0;
}

/**
 * @brief CG_LimboPanel_RenderCounter_RollTimeForButton
 * @param[in] button
 * @param[in] value
 * @return
 */
static float CG_LimboPanel_RenderCounter_RollTimeForButton(panel_button_t *button, int value)
{
	switch (button->data[0])
	{
	case 0:     // class counts
	case 1:     // team counts
	case 2:     // xp
	{
		const float diff = abs(button->data[3] - value);
		if (diff > 0)
		{
			return 100.f / (diff / 1.5);
		}
		return 100.f;
	}
	case 4:     // skills
		return 1000.f;
	case 6:     // stats
	{
		const int diff = abs(button->data[3] - value);
		if (diff < 5)
		{
			return (diff == 0 ? 1000.f : 200.f / diff);
		}

		return 50.f;
	}
	case 3:     // respawn time
	case 5:     // clock
		return 50.f;
	default:
		break;
	}

	return 1000.f;
}

/**
 * @brief CG_LimboPanel_RenderCounter_MaxChangeForButton
 * @param[in] button
 * @return
 */
int CG_LimboPanel_RenderCounter_MaxChangeForButton(panel_button_t *button)
{
	switch (button->data[0])
	{
	case 2:     // xp
	case 6:     // stats
		return 5;
	default:
		break;
	}

	return 1;
}

/**
 * @brief CG_LimboPanel_RenderCounter_NumRollers
 * @param[in] button
 * @return
 */
int CG_LimboPanel_RenderCounter_NumRollers(panel_button_t *button)
{
	switch (button->data[0])
	{
	case 0:     // class counts
	case 1:     // team counts
	case 5:     // clock
	case 3:     // respawn time
		return 2;
	case 4:     // skills
		if (cg_gameType.integer == GT_WOLF_LMS /*|| CG_LimboPanel_GetTeam() == TEAM_SPECTATOR*/)
		{
			return 0;
		}
		return 4;
	case 6:     // stats
		switch (button->data[1])
		{
		case 0:
		case 1:
			return 4;
		case 2:
			return 3;
		default:
			break;
		}
		break;
	case 2:     // xp
		if (cg_gameType.integer == GT_WOLF_LMS)
		{
			return 0;
		}
		return 4;
	default:
		break;
	}

	return 0;
}

/**
 * @brief CG_LimboPanel_RenderCounter_CountsDown
 * @param[in] button
 * @return
 */
qboolean CG_LimboPanel_RenderCounter_CountsDown(panel_button_t *button)
{
	switch (button->data[0])
	{
	case 4:     // skill
	case 2:     // xp
		return qfalse;
	default:
		break;
	}

	return qtrue;
}

/**
 * @brief CG_LimboPanel_RenderCounter_CountsUp
 * @param[in] button
 * @return
 */
qboolean CG_LimboPanel_RenderCounter_CountsUp(panel_button_t *button)
{
	switch (button->data[0])
	{
	case 4:     // skill
	case 3:     // respawn time
	case 5:     // clock
		return qfalse;
	default:
		break;
	}

	return qtrue;
}

/**
 * @brief CG_LimboPanel_RenderCounter_StartSet
 * @param[in] button
 * @return
 */
qboolean CG_LimboPanel_RenderCounter_StartSet(panel_button_t *button)
{
	switch (button->data[0])
	{
	case 3:     // respawn time
	case 5:     // clock
		return qtrue;
	default:
		break;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_RenderMedal
 * @param[in] button
 */
void CG_LimboPanel_RenderMedal(panel_button_t *button)
{
	if (cg_gameType.integer == GT_WOLF || cg_gameType.integer == GT_WOLF_MAPVOTE)
	{
		return;
	}

	CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.medal_back);
	if (cgs.clientinfo[cg.clientNum].medals[button->data[0]])
	{
		CG_DrawPic(button->rect.x - 2, button->rect.y, button->rect.w + 4, button->rect.h, cgs.media.medals[button->data[0]]);
	}
}

#ifdef FEATURE_PRESTIGE
/**
 * @brief CG_LimboPanel_RenderPrestige
 * @param[in] button
 */
void CG_LimboPanel_RenderPrestige(panel_button_t *button)
{
	qhandle_t shader;
	vec4_t    color = { 1.0f, 1.0f, 1.0f, 0.4f };
	int       i, skillMax = 0;

	if (cgs.gametype == GT_WOLF_CAMPAIGN || cgs.gametype == GT_WOLF_STOPWATCH || cgs.gametype == GT_WOLF_LMS)
	{
		return;
	}

	if (!cgs.prestige)
	{
		return;
	}

	switch (button->data[0])
	{
	case 0:
		shader = cgs.media.limboSkillsBS;
		break;
	case 1:
		shader = cgs.media.limboClassButtons[PC_ENGINEER];
		break;
	case 2:
		shader = cgs.media.limboClassButtons[PC_MEDIC];
		break;
	case 3:
		shader = cgs.media.limboClassButtons[PC_FIELDOPS];
		break;
	case 4:
		shader = cgs.media.limboSkillsLW;
		break;
	case 5:
		shader = cgs.media.limboClassButtons[PC_SOLDIER];
		break;
	case 6:
		shader = cgs.media.limboClassButtons[PC_COVERTOPS];
		break;
	default:
		return;
	}

	CG_DrawPic(button->rect.x, button->rect.y, button->rect.w, button->rect.h, cgs.media.limboObjectiveBack[2]);

	// check skill max level
	for (i = NUM_SKILL_LEVELS - 1; i >= 0; i--)
	{
		if (GetSkillTableData(button->data[0])->skillLevels[i] >= 0)
		{
			skillMax = i;
			break;
		}
	}

	if (cgs.clientinfo[cg.clientNum].skill[button->data[0]] >= skillMax)
	{
		trap_R_SetColor(color);
		CG_DrawPic(button->rect.x + 2, button->rect.y + 4, button->rect.w - 4, button->rect.h - 8, shader);
		trap_R_SetColor(NULL);
		CG_DrawPic(button->rect.x + 2, button->rect.y + 4, button->rect.w - 4, button->rect.h - 8, cgs.media.ccStamps[0]);
	}
	else
	{
		color[3] = 0.5f;
		trap_R_SetColor(color);
		CG_DrawPic(button->rect.x + 2, button->rect.y + 4, button->rect.w - 4, button->rect.h - 8, shader);
		trap_R_SetColor(NULL);
	}
}
#endif

/**
 * @brief CG_LimboPanel_RenderCounter_IsReversed
 * @param[in] button
 * @return
 */
qboolean CG_LimboPanel_RenderCounter_IsReversed(panel_button_t *button)
{
	switch (button->data[0])
	{
	case 4:     // skill
		return qtrue;
	default:
		break;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_RenderCounter_GetShaders
 * @param[in] button
 * @param[in] shaderBack
 * @param[in] shaderRoll
 * @param[in] numimages
 */
void CG_LimboPanel_RenderCounter_GetShaders(panel_button_t *button, qhandle_t *shaderBack, qhandle_t *shaderRoll, int *numimages)
{
	switch (button->data[0])
	{
	case 4:     // skills
		*shaderBack = cgs.media.limboStar_back;
		*shaderRoll = cgs.media.limboStar_roll;
		*numimages  = 2;
		return;
	default:
		*shaderBack = cgs.media.limboNumber_back;
		*shaderRoll = cgs.media.limboNumber_roll;
		*numimages  = 10;
		return;
	}
}

/**
 * @brief CG_LimboPanelRenderText_NoLMS
 * @param[in] button
 */
void CG_LimboPanelRenderText_NoLMS(panel_button_t *button)
{
	if (cg_gameType.integer == GT_WOLF_LMS)
	{
		return;
	}

	BG_PanelButtonsRender_Text(button);
}

/**
 * @brief CG_LimboPanelRenderText_SkillsText
 * @param[in] button
 */
void CG_LimboPanelRenderText_SkillsText(panel_button_t *button)
{
	if (cg_gameType.integer == GT_WOLF_LMS /*|| CG_LimboPanel_GetTeam() == TEAM_SPECTATOR*/)
	{
		return;
	}

	BG_PanelButtonsRender_Text(button);
}

#define MAX_ROLLERS 8
#define COUNTER_ROLLTOTAL (cg.time - button->data[4])
static const vec4_t clrSkillCounterDisable = { 1.f, 0.f, 0.f, 1.f };
/**
 * @brief CG_LimboPanel_RenderCounter
 * @param[in] button
 * @note This function is mental, i love it :)
 */
void CG_LimboPanel_RenderCounter(panel_button_t *button)
{
	float     x, w;
	float     count[MAX_ROLLERS];
	int       i, j;
	qhandle_t shaderBack;
	qhandle_t shaderRoll;
	int       numimages;
	float     counter_rolltime;
	int       num, value;

	value            = CG_LimboPanel_RenderCounter_ValueForButton(button);
	counter_rolltime = CG_LimboPanel_RenderCounter_RollTimeForButton(button, value);
	num              = CG_LimboPanel_RenderCounter_NumRollers(button);

	if (num > MAX_ROLLERS)
	{
		num = MAX_ROLLERS;
	}

	CG_LimboPanel_RenderCounter_GetShaders(button, &shaderBack, &shaderRoll, &numimages);

	if (COUNTER_ROLLTOTAL < counter_rolltime)
	{
		// we're rolling
		float frac = (COUNTER_ROLLTOTAL / counter_rolltime);
		int   valueOld, valueNew;

		for (i = 0, j = 1; i < num; i++, j *= numimages)
		{
			valueOld = (button->data[3] / j) % numimages;
			valueNew = (button->data[5] / j) % numimages;

			if (valueNew == valueOld)
			{
				count[i] = valueOld;
			}
			else if ((valueNew > valueOld) != (button->data[5] > button->data[3]))
			{
				// we're flipping around so....
				if (button->data[5] > button->data[3])
				{
					count[i] = valueOld + frac;
				}
				else
				{
					count[i] = valueOld - frac;
				}
			}
			else
			{
				// normal flip
				count[i] = valueOld + ((valueNew - valueOld) * frac);
			}
		}
	}
	else
	{
		if (button->data[3] != button->data[5])
		{
			button->data[3] = button->data[5];
		}
		else if (value != button->data[3])
		{
			int maxchange = abs(value - button->data[3]);

			if (maxchange > CG_LimboPanel_RenderCounter_MaxChangeForButton(button))
			{
				maxchange = CG_LimboPanel_RenderCounter_MaxChangeForButton(button);
			}

			if (value > button->data[3])
			{
				if (CG_LimboPanel_RenderCounter_CountsUp(button))
				{
					button->data[5] = button->data[3] + maxchange;
				}
				else
				{
					//button->data[3] =
					button->data[5] = value;
				}
			}
			else
			{
				if (CG_LimboPanel_RenderCounter_CountsDown(button))
				{
					button->data[5] = button->data[3] - maxchange;
				}
				else
				{
					//button->data[3] =
					button->data[5] = value;
				}
			}
			button->data[4] = cg.time;
		}

		for (i = 0, j = 1; i < num; i++, j *= numimages)
		{
			count[i] = (button->data[3] / j);
		}
	}

	x = button->rect.x;

	if (num > 1)
	{
		w = button->rect.w / (float)num;
	}
	else
	{
		w = button->rect.w;
	}

	if (CG_LimboPanel_RenderCounter_IsReversed(button))
	{
		// only skill counter enter here ... until CG_LimboPanel_RenderCounter_IsReversed is modify
		skillType_t skill;

		skill = CG_LimboPanel_ClassSkillForPosition(button->data[1]);

		for (i = 0; i < num; i++)
		{
			if (GetSkillTableData(skill)->skillLevels[i + 1] < 0)
			{
				trap_R_SetColor(clrSkillCounterDisable);
				count[i] = 0; // force to hide the star and don't play the roll
			}
			else
			{
				trap_R_SetColor(NULL);
			}

			CG_LimboPanel_RenderCounterNumber(x, button->rect.y, w, button->rect.h, count[i], shaderBack, shaderRoll, numimages);

			x += w + button->data[6];
		}
	}
	else
	{
		for (i = num - 1; i >= 0; i--)
		{
			CG_LimboPanel_RenderCounterNumber(x, button->rect.y, w, button->rect.h, count[i], shaderBack, shaderRoll, numimages);

			x += w + button->data[6];
		}
	}

	trap_R_SetColor(NULL);

	if (button->data[0] == 0 || button->data[0] == 1)
	{
		CG_DrawPic(button->rect.x - 2, button->rect.y - 2, button->rect.w * 1.4f, button->rect.h + 7, cgs.media.limboCounterBorder);
	}
}

/**
 * @brief CG_LimboPanel_SelectLoadout
 */
void CG_LimboPanel_SelectLoadout(void)
{
	const clientInfo_t *ci = &cgs.clientinfo[cg.clientNum];
	int                i;

	// if loadout is already set, no need to do anything
	if (cgs.limboLoadoutSelected)
	{
		return;
	}

	// check selected team before selecting weapon to ensure it is properly set after next map / map restart
	// and to check if the selected weapon is still valid and linked to the correct team
	for (i = 0; i < 3; i++)
	{
		if (teamOrder[i] == ci->team)
		{
			cgs.ccSelectedTeam = i;
		}
	}

	if (ci->team != TEAM_SPECTATOR)
	{
		cgs.ccSelectedClass = ci->cls;
	}

	CG_LimboPanel_SetSelectedWeaponNum(PRIMARY_SLOT, (weapon_t)cgs.clientinfo[cg.clientNum].latchedweapon);

	if (!CG_LimboPanel_IsValidSelectedWeapon(PRIMARY_SLOT) || CG_LimboPanel_RealWeaponIsDisabled(cgs.ccSelectedPrimaryWeapon))
	{
		CG_LimboPanel_SetDefaultWeapon(PRIMARY_SLOT);
	}

	if (!CG_LimboPanel_IsValidSelectedWeapon(SECONDARY_SLOT))
	{
		CG_LimboPanel_SetDefaultWeapon(SECONDARY_SLOT);
	}
}

/**
 * @brief CG_LimboPanel_Setup
 */
void CG_LimboPanel_Setup(void)
{
	panel_button_t *button;
	panel_button_t **buttons = limboPanelButtons;
	char           buffer[256];

	cgs.limboLoadoutModified = qfalse;

	trap_Cvar_VariableStringBuffer("name", buffer, 256);
	trap_Cvar_Set("limboname", buffer);

	// refresh resolved spawnpoint, unless we're on intermission or spectating
	if (cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR && cg.snap->ps.pm_type != PM_INTERMISSION)
	{
		trap_SendClientCommand("getspawnpt");
	}

	if (cgs.ccLayers)
	{
		cgs.ccSelectedLayer = CG_CurLayerForZ((int)cg.predictedPlayerEntity.lerpOrigin[2]);
	}

	// clear focus button in case limbo was abruptly closed via K_ESCAPE,
	// otherwise breaks key handling
	if (BG_PanelButtons_GetFocusButton() != NULL)
	{
		BG_PanelButtons_SetFocusButton(NULL);
	}

	for ( ; *buttons; buttons++)
	{
		button = (*buttons);

		if (button->onDraw == CG_LimboPanel_RenderCounter)
		{
			if (CG_LimboPanel_RenderCounter_StartSet(button))
			{
				button->data[3] = button->data[5] = CG_LimboPanel_RenderCounter_ValueForButton(button);
				button->data[4] = 0;
			}
		}
	}

	CG_LimboPanel_SelectLoadout();

	cgs.ccRequestedObjective = cgs.ccSelectedObjective = CG_LimboPanel_GetMaxObjectives();
	CG_LimboPanel_RequestObjective();

	cgs.ccSelectedObjective  = CG_LimboPanel_GetMaxObjectives();
	cgs.ccSelectedWeaponSlot = PRIMARY_SLOT;

	CG_LimboPanel_RequestWeaponStats();
}

/**
 * @brief CG_LimboPanel_Init
 */
void CG_LimboPanel_Init(void)
{
	BG_PanelButtonsSetup(limboPanelButtons);
	/* VanguardMod stage 3: every rect is placed for the actual screen
	 * width by CG_VgLimbo_Layout (the old 640-wide panel was centred
	 * with C_PanelButtonsSetup(..., cgs.wideXoffset)). */
	CG_VgLimbo_Layout();
}

/**
 * @brief CG_LimboPanel_Draw
 * @return
 */
qboolean CG_LimboPanel_Draw(void)
{
	static panel_button_t *lastHighlight;
	panel_button_t        *hilight;

	hilight = BG_PanelButtonsGetHighlightButton(limboPanelButtons);
	if (hilight && hilight != lastHighlight)
	{
		lastHighlight = hilight;
	}

	BG_PanelButtonsRender(limboPanelButtons);

	/* VanguardMod stage 3: the radio tower over the objective camera
	 * while the briefing plays - after the panel now, because the
	 * backdrop is the first button and would cover it */
	if (cg.limboEndCinematicTime > cg.time)
	{
		rectDef_t cam;

		CG_LimboPanel_VgCamRect(&cam);
		CG_DrawPic(cam.x + (cam.w - cam.h) * .5f, cam.y, cam.h, cam.h, cgs.media.limboRadioBroadcast);
	}

	trap_R_SetColor(NULL);
	CG_DrawCursor(cgDC.cursorx, cgDC.cursory);

	if (cgs.ccRequestedObjective != -1)
	{
		if (cg.time - cgs.ccLastObjectiveRequestTime > 1000)
		{
			if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
			{
				if (cgs.ccCurrentCamObjective != -1 || cgs.ccPortalEnt != -1)
				{
					CG_LimboPanel_RequestObjective();
				}
			}
			else
			{
				if ((cgs.ccRequestedObjective == cgs.ccSelectedObjective && (cgs.ccCurrentCamObjective != cgs.ccRequestedObjective || cgs.ccPortalEnt != -1)))
				{
					if (!(cgs.ccRequestedObjective == CG_LimboPanel_GetMaxObjectives() && cgs.ccCurrentCamObjective == -1 && cgs.ccPortalEnt == -1))
					{
						CG_LimboPanel_RequestObjective();
					}
				}
			}
		}
	}

	return qtrue;
}

/**
 * @brief CG_LimboPanel_KeyHandling
 * @param[in] key
 * @param[in] down
 */
void CG_LimboPanel_KeyHandling(int key, qboolean down)
{
	int b1, b2;

	if (BG_PanelButtonsKeyEvent(key, down, limboPanelButtons))
	{
		return;
	}

	if (down)
	{
		// close limbo menu if 'openlimbomenu' key is pressed again
		cgDC.getKeysForBinding("openlimbomenu", &b1, &b2);
		if ((b1 != -1 && b1 == key) || (b2 != -1 && b2 == key))
		{
			CG_EventHandling(CGAME_EVENT_NONE, qfalse);
			return;
		}

		// accelerator keys when the weapon panel is open
		if (BG_PanelButtons_GetFocusButton() == &weaponPanel)
		{
			int selectedWeapon = 0;

			switch (key)
			{
			// 1-9 keys select the weapon indexed counting downwards from
			// the top
			case '1':
				selectedWeapon = 1;
				break;
			case '2':
				selectedWeapon = 2;
				break;
			case '3':
				selectedWeapon = 3;
				break;
			case '4':
				selectedWeapon = 4;
				break;
			case '5':
				selectedWeapon = 5;
				break;
			case '6':
				selectedWeapon = 6;
				break;
			case '7':
				selectedWeapon = 7;
				break;
			case '8':
				selectedWeapon = 8;
				break;
			case '9':
				selectedWeapon = 9;
				break;
			case '0':
				selectedWeapon = 10;
				break;
			// space cancels the weapon panel without selecting any weapon
			case K_SPACE:
				BG_PanelButtons_SetFocusButton(NULL);
				return;
				break;
			}

			if (selectedWeapon != 0)
			{
				bg_playerclass_t *classInfo;
				int              i, cnt = 0;

				classInfo = CG_LimboPanel_GetPlayerClass();
				if (!classInfo)
				{
					return;
				}

				for (i = 0; i < MAX_WEAPS_PER_CLASS; i++)
				{
					weapon_t weap = CG_LimboPanel_WeaponPanel_GetSelectableWeaponOption(classInfo, i);
					if (weap != WP_NONE)
					{
						++cnt;

						if (cnt == selectedWeapon)
						{
							for (i = 0; i < 8; ++i)
							{
								if (weaponPanel.data[i] == weap)
								{
									CG_LimboPanel_WeaponPanel_SelectButton(&weaponPanel, i);
									BG_PanelButtons_SetFocusButton(NULL);
								}
							}
						}
					}

				}
			}

			return;
		}

		// remaining accelerator keys
		switch (key)
		{
		// select teams
		case '1':
			CG_LimboPanel_TeamButton_KeyDown(&teamButton0, K_MOUSE1);
			break;
		case '2':
			CG_LimboPanel_TeamButton_KeyDown(&teamButton1, K_MOUSE1);
			break;
		case '3':
			CG_LimboPanel_TeamButton_KeyDown(&teamButton2, K_MOUSE1);
			break;
		// select class
		case 'e':  // engineer
			CG_LimboPanel_ClassButton_KeyDown(&classButton2, K_MOUSE1);
			break;
		case 'c':  // covops
			CG_LimboPanel_ClassButton_KeyDown(&classButton4, K_MOUSE1);
			break;
		case 'f':  // fieldops
			CG_LimboPanel_ClassButton_KeyDown(&classButton3, K_MOUSE1);
			break;
		case 'm':  // medic
			CG_LimboPanel_ClassButton_KeyDown(&classButton1, K_MOUSE1);
			break;
		case 's':  // soldier
			CG_LimboPanel_ClassButton_KeyDown(&classButton0, K_MOUSE1);
			break;
		// toggle between primary and secondary weaponpanel view
		case K_TAB:
			if (cgs.ccSelectedWeaponSlot == 0)
			{
				CG_LimboPanel_WeaponLights_KeyDown(&weaponLight2, K_MOUSE1);
			}
			else
			{
				CG_LimboPanel_WeaponLights_KeyDown(&weaponLight1, K_MOUSE1);
			}
			break;
		// open the weapon panel if there is a selection to be made
		case K_SPACE:
		{
			bg_playerclass_t *classInfo;
			int              i;
			qboolean         foundWeaponOption = qfalse;
			weapon_t         weapInfo;
			weapon_t         selectedWeapon;
			classInfo = CG_LimboPanel_GetPlayerClass();

			if (classInfo)
			{
				// find a selectable weapon option before actually opening up weapon
				// panel
				selectedWeapon = CG_LimboPanel_GetSelectedWeapon(cgs.ccSelectedWeaponSlot);
				for (i = 0; i < MAX_WEAPS_PER_CLASS; i++)
				{
					weapInfo = CG_LimboPanel_WeaponPanel_GetSelectableWeaponOption(classInfo, i);
					if (weapInfo != WP_NONE && weapInfo != selectedWeapon)
					{
						foundWeaponOption = qtrue;
						break;
					}
				}

				if (foundWeaponOption)
				{
					CG_LimboPanel_WeaponPanel_KeyDown(&weaponPanel, K_MOUSE1);
				}
			}
		}
		break;
		// confirm the current limbo selection
		case K_ENTER:
		case 'y':
		case 'z':
			CG_LimboPanel_OkButton_KeyDown(&okButton, K_MOUSE1);
			break;
		default:
			break;
		}
	}


	if (down && key)
	{
		if (CG_CommandCentreSpawnPointClick())
		{
			SOUND_SELECT;
			return;
		}
	}
}

// Utility funcs

/**
 * @brief CG_LimboPanel_GetSpawnPoint
 * @return
 */
int CG_LimboPanel_GetSpawnPoint(void)
{
	return cgs.ccSelectedSpawnPoint;
}

/**
 * @brief CG_LimboPanel_GetTeam
 * @return
 */
team_t CG_LimboPanel_GetTeam(void)
{
	return teamOrder[cgs.ccSelectedTeam];
}

/**
 * @brief CG_LimboPanel_GetRealTeam
 * @return
 */
team_t CG_LimboPanel_GetRealTeam(void)
{
	return cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR ? CG_LimboPanel_GetTeam() : cgs.clientinfo[cg.clientNum].team;
}

/**
 * @brief CG_LimboPanel_GetClass
 * @return
 */
int CG_LimboPanel_GetClass(void)
{
	return cgs.ccSelectedClass;
}

/**
 * @brief CG_LimboPanel_GetCharacter
 * @return
 */
bg_character_t *CG_LimboPanel_GetCharacter(void)
{
	return BG_GetCharacter(CG_LimboPanel_GetTeam(), CG_LimboPanel_GetClass());
}

/**
 * @brief CG_LimboPanel_GetPlayerClass
 * @return
 */
bg_playerclass_t *CG_LimboPanel_GetPlayerClass(void)
{
	return BG_GetPlayerClassInfo(CG_LimboPanel_GetTeam(), CG_LimboPanel_GetClass());
}

/**
 * @brief CG_LimboPanel_WeaponCount
 * @param[in] slotNumber primary or secondary slot weapon
 * @return
 */
int CG_LimboPanel_WeaponCount(int slotNumber)
{
	bg_playerclass_t *classInfo = CG_LimboPanel_GetPlayerClass();
	int              cnt = 0, i;

	if (slotNumber == PRIMARY_SLOT)
	{
		for (i = 0; i < MAX_WEAPS_PER_CLASS; i++)
		{
			// is player had the minimum level required to use this weapon
			if (!BG_IsSkillAvailable(cgs.clientinfo[cg.clientNum].skill, classInfo->classPrimaryWeapons[i].skill, classInfo->classPrimaryWeapons[i].minSkillLevel))
			{
				continue;
			}

			if (!classInfo->classPrimaryWeapons[i].weapon)
			{
				break;
			}

			cnt++;
		}
	}
	else
	{
		for (i = 0; i < MAX_WEAPS_PER_CLASS; i++)
		{
			if (!classInfo->classSecondaryWeapons[i].weapon)
			{
				break;
			}

			// is player had the minimum level required to use this weapon
			if (!BG_IsSkillAvailable(cgs.clientinfo[cg.clientNum].skill, classInfo->classSecondaryWeapons[i].skill, classInfo->classSecondaryWeapons[i].minSkillLevel))
			{
				continue;
			}

			// if player handling a similar weapon in primary slot, don't show it
			if (classInfo->classSecondaryWeapons[i].weapon == cgs.ccSelectedPrimaryWeapon)
			{
				continue;
			}

			cnt++;
		}
	}

	return cnt;
}

/**
 * @brief CG_LimboPanel_IsValidSelectedWeapon
 * @param[in] slot
 * @return
 */
qboolean CG_LimboPanel_IsValidSelectedWeapon(int slot)
{
	bg_playerclass_t *classInfo;
	int              i;
	weapon_t         weap;

	classInfo = CG_LimboPanel_GetPlayerClass();
	weap      = CG_LimboPanel_GetSelectedWeapon(slot);

	if (slot == PRIMARY_SLOT)
	{
		for (i = 0; i < MAX_WEAPS_PER_CLASS; i++)
		{
			if (!classInfo->classPrimaryWeapons[i].weapon)
			{
				break;
			}

			if (classInfo->classPrimaryWeapons[i].weapon == weap)
			{
				// is player had the minimum level required to use this weapon
				if (!BG_IsSkillAvailable(cgs.clientinfo[cg.clientNum].skill, classInfo->classPrimaryWeapons[i].skill, classInfo->classPrimaryWeapons[i].minSkillLevel))
				{
					break;
				}

				return qtrue;
			}
		}
	}

	for (i = 0; i < MAX_WEAPS_PER_CLASS; i++)
	{
		if (!classInfo->classSecondaryWeapons[i].weapon)
		{
			break;
		}

		if (classInfo->classSecondaryWeapons[i].weapon == weap)
		{
			// is player had the minimum level required to use this weapon
			if (!BG_IsSkillAvailable(cgs.clientinfo[cg.clientNum].skill, classInfo->classSecondaryWeapons[i].skill, classInfo->classSecondaryWeapons[i].minSkillLevel))
			{
				break;
			}

			// if player handling a similar weapon in primary slot, don't show it
			if (classInfo->classSecondaryWeapons[i].weapon == cgs.ccSelectedPrimaryWeapon)
			{
				break;
			}

			return qtrue;
		}
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_SetSelectedDefaultWeapon
 * @param[in] slot
 */
void CG_LimboPanel_SetDefaultWeapon(int slot)
{
	bg_playerclass_t *classInfo;

	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		return;
	}

	classInfo = CG_LimboPanel_GetPlayerClass();
	if (!classInfo)
	{
		return;
	}

	if (slot == PRIMARY_SLOT)
	{
		cgs.ccSelectedPrimaryWeapon = classInfo->classPrimaryWeapons[0].weapon;
	}
	else
	{
		cgs.ccSelectedSecondaryWeapon = BG_GetBestSecondaryWeapon(CG_LimboPanel_GetClass(), CG_LimboPanel_GetTeam(), cgs.ccSelectedPrimaryWeapon, cgs.clientinfo[cg.clientNum].skill);
	}
}

/**
 * @brief CG_LimboPanel_GetSelectedWeapon
 * @return
 */
weapon_t CG_LimboPanel_GetSelectedWeapon(int slot)
{
	if (slot == PRIMARY_SLOT)
	{
		if (CG_LimboPanel_RealWeaponIsDisabled(cgs.ccSelectedPrimaryWeapon))
		{
			CG_LimboPanel_SetDefaultWeapon(PRIMARY_SLOT);
		}

		return cgs.ccSelectedPrimaryWeapon;
	}

	return cgs.ccSelectedSecondaryWeapon;
}

/**
 * @brief CG_LimboPanel_RequestWeaponStats
 */
void CG_LimboPanel_RequestWeaponStats(void)
{
	extWeaponStats_t weapStat;
	weapon_t         weapon;

	weapon   = CG_LimboPanel_GetSelectedWeapon(cgs.ccSelectedWeaponSlot);
	weapStat = GetWeaponTableData(weapon)->indexWeaponStat;

	if (weapStat == WS_MAX)
	{
		// FIXME: Bleh?
		return;
	}

	trap_SendClientCommand(va("ws %i", weapStat));
}

/**
 * @brief CG_LimboPanel_RequestObjective
 */
void CG_LimboPanel_RequestObjective(void)
{
	int max;

	max = CG_LimboPanel_GetMaxObjectives();

	if (cgs.ccSelectedObjective != max && CG_LimboPanel_GetTeam() != TEAM_SPECTATOR)
	{
		trap_SendClientCommand(va("obj %i", cgs.ccSelectedObjective));
	}
	else
	{
		trap_SendClientCommand(va("obj %i", -1));
	}
	cgs.ccRequestedObjective       = cgs.ccSelectedObjective;
	cgs.ccLastObjectiveRequestTime = cg.time;
}

/**
 * @brief CG_LimboPanel_SetSelectedWeaponNum
 * @param[in] number
 */
void CG_LimboPanel_SetSelectedWeaponNum(int slot, weapon_t weapon)
{
	if (slot == PRIMARY_SLOT)
	{
		if (!CG_LimboPanel_RealWeaponIsDisabled(weapon))
		{
			cgs.ccSelectedPrimaryWeapon = weapon;
		}
	}
	else
	{
		cgs.ccSelectedSecondaryWeapon = weapon;
	}
}

/**
 * @brief CG_LimboPanel_TeamCount
 * @param[in] weap weapon_t or -1
 * @return
 */
int CG_LimboPanel_TeamCount(int weap)
{
	int i, cnt;

	if (weap == -1)     // we aint checking for a weapon, so always include ourselves
	{
		cnt = 1;
	}
	else     // we ARE checking for a weapon, so ignore ourselves
	{
		cnt = 0;
	}

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (i == cg.clientNum)
		{
			continue;
		}

		if (!cgs.clientinfo[i].infoValid)
		{
			continue;
		}

		if (cgs.clientinfo[i].team != CG_LimboPanel_GetTeam())
		{
			continue;
		}

		if (weap != -1)
		{
			if (cgs.clientinfo[i].weapon != weap && cgs.clientinfo[i].latchedweapon != weap)
			{
				continue;
			}
		}

		cnt++;
	}

	return cnt;
}

/**
 * @brief CG_LimboPanel_MaxCount
 * @param[in] playerCount
 * @param[in] variableString
 * @return
 */
int CG_LimboPanel_MaxCount(int playerCount, const char *variableString)
{
	int maxCount;

	maxCount = ExtractInt(variableString);
	if (maxCount == -1)
	{
		return MAX_CLIENTS;
	}
	if (strstr(variableString, ".-"))
	{
		maxCount = floor(maxCount * playerCount * 0.01f);
	}
	else if (strstr(variableString, "."))
	{
		maxCount = ceil(maxCount * playerCount * 0.01f);
	}

	return maxCount;
}

/**
 * @brief Checks for heavy and rifle weapons
 * @param[in] weapon
 * @return
 * @note FIXME: this function needs some rework: count picked up opposite team weapons too
 *       see G_IsWeaponDisabled
 *       check: CG_LimboPanel_RealWeaponIsDisabled probably doesn't have to check for alt weapons
 *       they can't be selected
 */
qboolean CG_LimboPanel_RealWeaponIsDisabled(weapon_t weapon)
{
	int        count, wcount;
	const char *maxCount;

	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		return qtrue;
	}

	// never restrict normal weapons
	if (!(GetWeaponTableData(weapon)->skillBased == SK_HEAVY_WEAPONS || (GetWeaponTableData(GetWeaponTableData(weapon)->weapAlts)->type & WEAPON_TYPE_RIFLENADE)))
	{
		return qfalse;
	}

	count  = CG_LimboPanel_TeamCount(-1);
	wcount = CG_LimboPanel_TeamCount(weapon);

	// heavy weapon restriction
	if (GetWeaponTableData(weapon)->skillBased == SK_HEAVY_WEAPONS)
	{
		if (wcount >= ceil(count * cgs.weaponRestrictions))
		{
			return qtrue;
		}
	}

	if (GetWeaponTableData(weapon)->type & WEAPON_TYPE_PANZER)
	{
		maxCount = cg.maxRockets;
	}
	else if (GetWeaponTableData(weapon)->type & WEAPON_TYPE_MORTAR)
	{
		maxCount = cg.maxMortars;
	}
	else if (GetWeaponTableData(weapon)->type & WEAPON_TYPE_MG)
	{
		maxCount = cg.maxMachineguns;
	}
	else if (GetWeaponTableData(GetWeaponTableData(weapon)->weapAlts)->type & WEAPON_TYPE_RIFLENADE)
	{
		maxCount = cg.maxRiflegrenades;
	}
	else if (weapon == WP_FLAMETHROWER)
	{
		maxCount = cg.maxFlamers;
	}
	else
	{
		return qfalse;
	}

	if (GetWeaponTableData(weapon)->weapAlts)
	{
		// add alt weapons
		wcount += CG_LimboPanel_TeamCount(GetWeaponTableData(weapon)->weapAlts);
	}

	if (wcount >= CG_LimboPanel_MaxCount(count, maxCount))
	{
		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_ClassCount
 * @param[in] checkTeam
 * @param[in] classIndex
 * @return
 */
int CG_LimboPanel_ClassCount(team_t checkTeam, int classIndex)
{
	int i, cnt = 0;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (i == cg.clientNum)
		{
			continue;
		}

		if (!cgs.clientinfo[i].infoValid)
		{
			continue;
		}

		if (cgs.clientinfo[i].team != checkTeam)
		{
			continue;
		}

		if (cgs.clientinfo[i].cls != classIndex && cgs.clientinfo[i].latchedcls != classIndex)
		{
			continue;
		}

		cnt++;
	}

	return cnt;
}

/**
 * @brief CG_LimboPanel_ClassIsDisabled
 * @param[in] selectedTeam
 * @param[in] classIndex
 * @return
 */
qboolean CG_LimboPanel_ClassIsDisabled(team_t selectedTeam, int classIndex)
{
	bg_playerclass_t *classinfo;
	team_t           playerTeam;
	int              classCount, playerCount;

	if (selectedTeam == TEAM_SPECTATOR)
	{
		return qtrue;
	}

	if (classIndex < PC_SOLDIER || classIndex > PC_COVERTOPS)
	{
		return qfalse;
	}

	playerTeam = CG_LimboPanel_GetRealTeam();
	classinfo  = CG_LimboPanel_GetPlayerClass();

	if (classinfo->classNum == classIndex && playerTeam == selectedTeam && cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR)
	{
		return qfalse;
	}

	classCount  = CG_LimboPanel_ClassCount(selectedTeam, classIndex);
	playerCount = CG_LimboPanel_TeamCount(-1);

	if (classCount >= CG_LimboPanel_MaxCount(playerCount, cg.maxPlayerClasses[classIndex]))
	{
		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_TeamIsFull
 * @param[in] checkTeam
 * @return
 */
qboolean CG_LimboPanel_TeamIsFull(team_t checkTeam)
{
	int i, cnt = 0;

	if (checkTeam == TEAM_SPECTATOR)
	{
		return qfalse;
	}

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (i == cg.clientNum)
		{
			continue;
		}

		if (!cgs.clientinfo[i].infoValid)
		{
			continue;
		}

		if (cgs.clientinfo[i].team != checkTeam)
		{
			continue;
		}

		cnt++;
	}

	if (cg.maxPlayers > 0 && cg.maxPlayers <= cnt && cgs.clientinfo[cg.clientNum].team != checkTeam)
	{
		return qtrue;
	}

	return qfalse;
}

/**
 * @brief CG_LimboPanel_TeamIsDisabled
 * @param[in] checkTeam
 * @return
 */
qboolean CG_LimboPanel_TeamIsDisabled(team_t checkTeam)
{
	if (checkTeam == TEAM_SPECTATOR)
	{
		return qfalse;
	}

	if (cgs.clientinfo[cg.clientNum].shoutcaster)
	{
		return qtrue;
	}

	if (CG_LimboPanel_TeamIsFull(checkTeam))
	{
		return qtrue;
	}

	if (CG_LimboPanel_FindFreeClass(checkTeam) != -1)
	{
		return qfalse;
	}

	return qtrue;
}

/**
 * @brief CG_LimboPanel_FindFreeClass
 * @param[in] checkTeam
 * @return
 */
int CG_LimboPanel_FindFreeClass(team_t checkTeam)
{
	int i;

	for (i = PC_SOLDIER; i < NUM_PLAYER_CLASSES; i++)
	{
		if (!CG_LimboPanel_ClassIsDisabled(checkTeam, i))
		{
			return i;
		}
	}

	return -1;
}

/* ================================================================== */
/* VanguardMod limbo look (menu/UI redesign stage 3)                    */
/* ================================================================== */
/*
 * Layout and the drawing of the parts that are new in the redesign.
 * Mockup: limbo.png / limbo-de.png (1920x1080). Coordinates are the
 * cgame's virtual units: 480 high, Ccg_WideX(640) wide (853 at 16:9,
 * 640 at 4:3); 2.25 mockup pixels per unit at 1080p.
 *
 * Left: the filter column and the command map (fixed CC_2D_W x CC_2D_H,
 * see the button table), under it the objectives box with the objective
 * camera (the 3D view of cg_view.c, which asks CG_LimboPanel_VgCamRect
 * where to render). Right: TEAM, CLASS and WEAPON cards, the stats of
 * the selected weapon, the player block and AUTO SPAWNPOINT / OK /
 * CANCEL. Everything right of the map scales with the width, so 4:3
 * gets narrower cards and the texts shrink to fit (CG_VgLook_Text).
 */

#define VG_LB_TOP_H     38.f    /* top bar (mockup 90 px)                     */
#define VG_LB_MAP_X     40.f    /* map left edge: the filter column is 8..34  */
#define VG_LB_MAP_Y     46.f    /* map top: under the top bar                 */
#define VG_LB_GAP       5.f     /* gap between cards                          */

static struct
{
	float W;                /* screen width in virtual units            */
	float rx, rw;           /* right column: left edge and width        */
	rectDef_t cam;          /* objective camera (3D view)               */
	rectDef_t obj;          /* objectives box                           */
	rectDef_t map;          /* map panel (filters + map)                */
	rectDef_t prim, sec;    /* weapon cards: primary, secondary slot    */
	rectDef_t player;       /* player block                             */
} vg_lb;

static void CG_VgLimbo_SetRect(panel_button_t *b, float x, float y, float w, float h)
{
	b->rect.x = x;
	b->rect.y = y;
	b->rect.w = w;
	b->rect.h = h;
}

/**
 * @brief Place every button of the limbo panel for the current screen
 * width. Called from CG_LimboPanel_Init (cgame start, so after every
 * vid_restart / resolution change, which restarts the cgame).
 */
static void CG_VgLimbo_Layout(void)
{
	panel_button_t *filters[9] = { &filterButton0, &filterButton1, &filterButton2, &filterButton3, &filterButton4,
		                           &filterButton5, &filterButton6, &filterButton7, &filterButton8 };
	panel_button_t *teams[3]   = { &teamButton0, &teamButton1, &teamButton2 };
	panel_button_t *classes[5] = { &classButton0, &classButton1, &classButton2, &classButton3, &classButton4 };
	panel_button_t *medals[7]  = { &medalPic0, &medalPic1, &medalPic2, &medalPic3, &medalPic4, &medalPic5, &medalPic6 };
#ifdef FEATURE_PRESTIGE
	panel_button_t *skillPics[7] = { &skillPic0, &skillPic1, &skillPic2, &skillPic3, &skillPic4, &skillPic5, &skillPic6 };
#endif
	panel_button_t *skillRows[3]  = { &playerSkillCounter0, &playerSkillCounter1, &playerSkillCounter2 };
	panel_button_t *skillIcons[3] = { &playerSkillIcon0, &playerSkillIcon1, &playerSkillIcon2 };
	float          x, w, bx, by, bw, cx, cw;
	int            i;

	vg_lb.W  = Ccg_WideX(SCREEN_WIDTH);
	vg_lb.rx = VG_LB_MAP_X + CC_2D_W + 12;
	vg_lb.rw = vg_lb.W - 8 - vg_lb.rx;

	/* left: map panel with the filter column (9 tiles along the map) */
	vg_lb.map.x = 4;
	vg_lb.map.y = VG_LB_MAP_Y - 4;
	vg_lb.map.w = VG_LB_MAP_X + CC_2D_W + 4 - 4;
	vg_lb.map.h = CC_2D_H + 8;
	for (i = 0; i < 9; i++)
	{
		CG_VgLimbo_SetRect(filters[i], 8, VG_LB_MAP_Y + i * (CC_2D_H / 9.f) + 6.5f, 26, 26);
	}
	CG_VgLimbo_SetRect(&commandmapPanel, VG_LB_MAP_X, VG_LB_MAP_Y, CC_2D_W, CC_2D_H);

	/* objectives box under the map: camera (4:3) left, text right */
	vg_lb.obj.x = 4;
	vg_lb.obj.y = vg_lb.map.y + vg_lb.map.h + 4;
	vg_lb.obj.w = vg_lb.map.w;
	vg_lb.obj.h = 476 - vg_lb.obj.y;
	vg_lb.cam.h = vg_lb.obj.h - 8;
	vg_lb.cam.w = vg_lb.cam.h * 4.f / 3.f;
	vg_lb.cam.x = vg_lb.obj.x + 4;
	vg_lb.cam.y = vg_lb.obj.y + 4;
	x           = vg_lb.cam.x + vg_lb.cam.w + 8;
	w           = vg_lb.obj.x + vg_lb.obj.w - 6 - x;
	CG_VgLimbo_SetRect(&objectivePanelText, x, vg_lb.obj.y + 4, w, vg_lb.obj.h - 6);
	CG_VgLimbo_SetRect(&objectivePanelButtonUp, x + w - 44, vg_lb.obj.y + 3, 10, 10);
	CG_VgLimbo_SetRect(&objectivePanelButtonDown, x + w - 10, vg_lb.obj.y + 3, 10, 10);
	CG_VgLimbo_SetRect(&briefingButton, x + w - 62, vg_lb.obj.y + 2, 12, 12);

	/* right column */
	x = vg_lb.rx;
	w = (vg_lb.rw - 2 * VG_LB_GAP) / 3.f;
	for (i = 0; i < 3; i++)
	{
		CG_VgLimbo_SetRect(teams[i], x + i * (w + VG_LB_GAP), 52, w, 68);
	}
	w = (vg_lb.rw - 4 * VG_LB_GAP) / 5.f;
	for (i = 0; i < 5; i++)
	{
		CG_VgLimbo_SetRect(classes[i], x + i * (w + VG_LB_GAP), 137, w, 82);
	}

	/* weapon cards: primary 60 %, secondary the rest; CG_VgLimbo_Back_Draw
	 * puts weaponPanel / vgWeaponOther on them by the selected slot */
	vg_lb.prim.x = x;
	vg_lb.prim.y = 237;
	vg_lb.prim.w = vg_lb.rw * .6f;
	vg_lb.prim.h = 62;
	vg_lb.sec    = vg_lb.prim;
	vg_lb.sec.x  = x + vg_lb.prim.w + VG_LB_GAP;
	vg_lb.sec.w  = vg_lb.rw - vg_lb.prim.w - VG_LB_GAP;
	weaponPanel.rect   = vg_lb.prim;
	vgWeaponOther.rect = vg_lb.sec;
	CG_VgLimbo_SetRect(&vgWeaponStats, x, 304, vg_lb.rw, 18);

	/* player block (left) and spawnpoint / OK / CANCEL (right) */
	bw            = vg_lb.rw * .64f;
	bx            = x;
	by            = 329;
	vg_lb.player.x = bx;
	vg_lb.player.y = by;
	vg_lb.player.w = bw;
	vg_lb.player.h = 106;
	CG_VgLimbo_SetRect(&vgPlayerInfo, bx, by, bw, 106);
	CG_VgLimbo_SetRect(&playerLimboHead, bx + 6, by + 7, 46, 56);
	CG_VgLimbo_SetRect(&nameEdit, bx + 58, by + 6, bw - 58 - 44, 11);
	/* the stock edit field scrolls (drops the first letters) when the
	 * name is wider than its rect; the player card is narrow on 4:3, so
	 * the font gets smaller there instead (coordinator fix after the
	 * 4:3 check: "VGTester" showed as "GTester") */
	nameEditFont.scalex = nameEditFont.scaley = (bw - 58 - 44 < 120.f) ? .16f : .2f;
	for (i = 0; i < 3; i++)
	{
		CG_VgLimbo_SetRect(skillIcons[i], bx + 58, by + 34 + i * 10, 8, 8);
		CG_VgLimbo_SetRect(skillRows[i], bx + 70, by + 34 + i * 10, bw - 70 - 6, 8);
	}
	/* medals (campaign / stopwatch) and the prestige skill pictures share
	 * one row, as they shared one place in the old panel */
	w = (bw - 58 - 6) / 7.f;
	if (w > 20)
	{
		w = 20;
	}
	for (i = 0; i < 7; i++)
	{
		CG_VgLimbo_SetRect(medals[i], bx + 58 + i * w, by + 72, w - 3, w);
#ifdef FEATURE_PRESTIGE
		CG_VgLimbo_SetRect(skillPics[i], bx + 58 + i * w, by + 72, w - 3, w);
#endif
	}
#ifdef FEATURE_PRESTIGE
	CG_VgLimbo_SetRect(&playerPrestigeIcon, bx + bw - 18, by + 21, 12, 12);
	CG_VgLimbo_SetRect(&playerPrestigeText, bx + bw - 44, by + 30, 24, 10);
#endif

	cx = bx + bw + VG_LB_GAP;
	cw = vg_lb.rw - bw - VG_LB_GAP;
	CG_VgLimbo_SetRect(&spawnPointButton, cx, by, cw, 18);
	CG_VgLimbo_SetRect(&okButton, cx, by + 23, cw, 40);
	CG_VgLimbo_SetRect(&cancelButton, cx, by + 68, cw, 19);

	/* VanguardMod decorations that cover the whole screen */
	CG_VgLimbo_SetRect(&vgLimboBack, 0, 0, vg_lb.W, SCREEN_HEIGHT);
	CG_VgLimbo_SetRect(&vgLimboTopBar, 0, 0, vg_lb.W, VG_LB_TOP_H);
}

void CG_LimboPanel_VgCamRect(rectDef_t *r)
{
	/* cg_view.c renders the objective camera here (CG_CalcVrect); before
	 * the first layout (cgame start) the rect is empty, so lay out once */
	if (vg_lb.W <= 0.f)
	{
		CG_VgLimbo_Layout();
	}
	*r = vg_lb.cam;
}

void CG_LimboPanel_VgMapOrigin(float *x, float *y)
{
	/* where the command map sits, for the spawnpoint click of
	 * cg_commandmap.c (its points are transformed for CC_2D_X / CC_2D_Y) */
	if (vg_lb.W <= 0.f)
	{
		CG_VgLimbo_Layout();
	}
	*x = commandmapPanel.rect.x;
	*y = commandmapPanel.rect.y;
}

/**
 * @brief A card of the mockup: dark face with a 1 px border; selected =
 * red face with a red border (the chosen team / class / weapon slot);
 * hover = a lighter border.
 */
static void CG_VgLimbo_Card(const rectDef_t *r, qboolean selected, qboolean hover)
{
	static vec4_t selFace  = { .40f, .075f, .075f, .82f };
	static vec4_t selLine  = { .72f, .11f, .11f, 1.f };
	static vec4_t hovFace  = { .10f, .085f, .075f, .92f };

	if (selected)
	{
		CG_FillRect(r->x, r->y, r->w, r->h, selFace);
		CG_DrawRect_FixedBorder(r->x, r->y, r->w, r->h, 1, selLine);
		return;
	}
	CG_FillRect(r->x, r->y, r->w, r->h, hover ? hovFace : vg_lookCard);
	CG_DrawRect_FixedBorder(r->x, r->y, r->w, r->h, 1, hover ? vg_lookMuted : vg_lookBorder);
}

/**
 * @brief Backdrop: the whole screen dark except the objective camera
 * (the 3D view is rendered before the 2D panel, cg_view.c), the panels
 * of the map and the objectives and the section heads of the right
 * column. Also moves the weapon buttons onto the cards of their slots.
 */
static void CG_VgLimbo_Back_Draw(panel_button_t *button)
{
	static vec4_t back = { .039f, .035f, .031f, 1.f };   /* mockup --bg #0a0908 */
	rectDef_t     *c   = &vg_lb.cam;

	/* the backdrop around the camera rect, in four pieces */
	CG_FillRect(0, 0, vg_lb.W, c->y, back);
	CG_FillRect(0, c->y + c->h, vg_lb.W, SCREEN_HEIGHT - c->y - c->h, back);
	CG_FillRect(0, c->y, c->x, c->h, back);
	CG_FillRect(c->x + c->w, c->y, vg_lb.W - c->x - c->w, c->h, back);
	if (!cg.showGameView)
	{
		CG_FillRect(c->x, c->y, c->w, c->h, back);
	}

	CG_VgLook_Panel(vg_lb.map.x, vg_lb.map.y, vg_lb.map.w, vg_lb.map.h, NULL);
	CG_VgLook_Panel(vg_lb.obj.x, vg_lb.obj.y, vg_lb.obj.w, vg_lb.obj.h, NULL);
	CG_DrawRect_FixedBorder(c->x, c->y, c->w, c->h, 1, vg_lookBorder);
	/* the map name over the bottom of the camera picture */
	CG_VgLook_Text(c->x + 4, c->y + c->h - 4, cgs.rawmapname, .13f, vg_lookText, ITEM_ALIGN_LEFT, c->w - 8, .6f, &cgs.media.limboFont2);

	CG_VgLook_Label(vg_lb.rx, 48, __("TEAM"), .12f, vg_lookMuted, ITEM_ALIGN_LEFT);
	CG_VgLook_Label(vg_lb.rx, 133, __("CLASS"), .12f, vg_lookMuted, ITEM_ALIGN_LEFT);
	CG_VgLook_Label(vg_lb.rx, 233, __("WEAPON"), .12f, vg_lookMuted, ITEM_ALIGN_LEFT);

	/* the selected slot's card is the interactive weapon panel, the
	 * other card switches the slot (CG_VgLimbo_WeaponOther_KeyDown) */
	if (cgs.ccSelectedWeaponSlot == PRIMARY_SLOT)
	{
		weaponPanel.rect   = vg_lb.prim;
		vgWeaponOther.rect = vg_lb.sec;
	}
	else
	{
		weaponPanel.rect   = vg_lb.sec;
		vgWeaponOther.rect = vg_lb.prim;
	}
}

/**
 * @brief Top bar: emblem, LIMBO, crumb (COMMAND MAP // server), mission
 * time and reinforcement time in the middle, the player on the right
 * (name, team and class, an initial in the avatar box like the in-game
 * menus' player block).
 */
static void CG_VgLimbo_TopBar_Draw(panel_button_t *button)
{
	static vec4_t   bar  = { .055f, .047f, .04f, .94f };
	static qhandle_t logo;
	char            host[MAX_QPATH], name[MAX_QPATH], cls[64], initial[2];
	const char      *team, *clock;
	float           *teamColour, mx = vg_lb.W * .5f;
	int             secs, mins, reinf;

	if (!logo)
	{
		logo = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/logo_small");
	}

	CG_FillRect(0, 0, vg_lb.W, VG_LB_TOP_H, bar);
	CG_FillRect(0, VG_LB_TOP_H, vg_lb.W, .6f, vg_lookRed);
	if (logo)
	{
		CG_DrawPic(14, 4, 30, 30, logo);
	}
	CG_VgLook_Text(52, 22, __("LIMBO"), .3f, vg_lookText, ITEM_ALIGN_LEFT, 0, 2.f, &cgs.media.limboFont1);

	Q_strncpyz(host, Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "sv_hostname"), sizeof(host));
	Q_CleanStr(host);
	CG_VgLook_Text(53, 31, va("%s ^1//^9 %s", __("COMMAND MAP"), host), .12f, vg_lookMuted, ITEM_ALIGN_LEFT,
	               mx - 110 - 53, 1.2f, &cgs.media.limboFont2);

	/* mission time (the clock of the stock panel: time left of the
	 * time limit, the full limit before the match starts) */
	if (cgs.timelimit == 0.f)
	{
		clock = "--:--";
	}
	else
	{
		secs  = CG_LimboPanel_RenderCounter_ValueForButton(&mapTimeCounter);
		mins  = CG_LimboPanel_RenderCounter_ValueForButton(&mapTimeCounter2);
		clock = va("%02d:%02d", mins < 0 ? 0 : mins, secs < 0 ? 0 : secs);
	}
	CG_VgLook_Label(mx - 60, 9, __("MISSION TIME"), .1f, vg_lookMuted, ITEM_ALIGN_CENTER);
	CG_VgLook_Text(mx - 60, 30, clock, .34f, vg_lookText, ITEM_ALIGN_CENTER, 0, 1.f, &cgs.media.limboFont2);
	reinf = CG_LimboPanel_RenderCounter_ValueForButton(&respawnCounter);
	CG_VgLook_Label(mx + 25, 9, __("REINFORCEMENTS"), .1f, vg_lookRed, ITEM_ALIGN_CENTER);
	CG_VgLook_Text(mx + 25, 30, va("%02d", reinf < 0 ? 0 : reinf), .34f, vg_lookRed, ITEM_ALIGN_CENTER, 0, 1.f, &cgs.media.limboFont2);

	/* player */
	Q_strncpyz(name, cgs.clientinfo[cg.clientNum].name, sizeof(name));
	Q_CleanStr(name);
	initial[0] = name[0] ? (char)toupper((unsigned char)name[0]) : 'V';
	initial[1] = '\0';
	switch (CG_LimboPanel_GetTeam())
	{
	case TEAM_AXIS:
		team       = __("AXIS");
		teamColour = vg_lookAxis;
		break;
	case TEAM_ALLIES:
		team       = __("ALLIES");
		teamColour = vg_lookAllies;
		break;
	default:
		team       = __("SPECTATOR");
		teamColour = vg_lookMuted;
		break;
	}
	Q_strncpyz(cls, BG_ClassnameForNumber(CG_LimboPanel_GetClass()), sizeof(cls));
	Q_strupr(cls);

	CG_FillRect(vg_lb.W - 14 - 30, 4, 30, 30, vg_lookCardDark);
	CG_DrawRect_FixedBorder(vg_lb.W - 14 - 30, 4, 30, 30, 1, vg_lookDim);
	CG_VgLook_Text(vg_lb.W - 14 - 15, 25, initial, .3f, vg_lookMuted, ITEM_ALIGN_CENTER, 0, 0, &cgs.media.limboFont1);
	CG_VgLook_Label(vg_lb.W - 50, 10, __("PLAYER SETUP"), .09f, vg_lookDim, ITEM_ALIGN_RIGHT);
	CG_VgLook_Text(vg_lb.W - 50, 23, name, .21f, colorWhite, ITEM_ALIGN_RIGHT, 140, 0, &cgs.media.limboFont1);
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		CG_VgLook_Label(vg_lb.W - 50, 31, team, .1f, teamColour, ITEM_ALIGN_RIGHT);
	}
	else
	{
		float wc = CG_VgLook_Label(vg_lb.W - 50, 31, CG_TranslateString(cls), .1f, vg_lookMuted, ITEM_ALIGN_RIGHT);

		CG_VgLook_Label(vg_lb.W - 50 - wc - 3, 31, va("%s ^9-", team), .1f, teamColour, ITEM_ALIGN_RIGHT);
	}
}

/**
 * @brief Player block: panel, XP and the SKILLS head (head, name, skill
 * rows, medals and prestige are their own buttons on top of it).
 */
static void CG_VgLimbo_PlayerInfo_Draw(panel_button_t *button)
{
	float x = button->rect.x, y = button->rect.y, w = button->rect.w;

	CG_VgLimbo_Card(&button->rect, qfalse, qfalse);
	if (cg_gameType.integer != GT_WOLF_LMS)
	{
		/* XP in the top right (LMS has no XP, the stock panel hid it too) */
		float wv = CG_VgLook_Text(x + w - 6, y + 15, va("%d", CG_LimboPanel_RenderCounter_ValueForButton(&playerXPCounter)), .22f,
		                          vg_lookText, ITEM_ALIGN_RIGHT, 0, 0, &cgs.media.limboFont2);

		CG_VgLook_Label(x + w - 6 - wv - 3, y + 15, __("XP"), .11f, vg_lookMuted, ITEM_ALIGN_RIGHT);
		CG_VgLook_Label(x + 58, 28 + y, __("SKILLS"), .1f, vg_lookMuted, ITEM_ALIGN_LEFT);
	}
	/* the name field: a faint line under it says "click to edit" */
	CG_FillRect(nameEdit.rect.x, nameEdit.rect.y + nameEdit.rect.h + 2, nameEdit.rect.w, .5f,
	            BG_CursorInRect(&nameEdit.rect) || BG_PanelButtons_GetFocusButton() == &nameEdit ? vg_lookMuted : vg_lookLine);
}

/**
 * @brief One skill row of the player block: the skill's name and four
 * level boxes (filled = reached). A level the server switched off
 * (skillLevels < 0) gets a red box, as the old counter showed it red.
 */
static void CG_VgLimbo_SkillRow(panel_button_t *button)
{
	static vec4_t off  = { .22f, .20f, .18f, 1.f };
	static vec4_t dead = { .55f, .12f, .12f, 1.f };
	skillType_t   skill;
	int           i, level;
	float         bw = 6, bh = 4, x;

	if (cg_gameType.integer == GT_WOLF_LMS)
	{
		return;
	}
	skill = CG_LimboPanel_ClassSkillForPosition(button->data[1]);
	level = cgs.clientinfo[cg.clientNum].skill[skill];

	CG_VgLook_Text(button->rect.x, button->rect.y + 6.5f, CG_TranslateString(GetSkillTableData(skill)->skillNames), .13f, vg_lookLabel,
	               ITEM_ALIGN_LEFT, button->rect.w - 4 * (bw + 2) - 6, 0, &cgs.media.limboFont2);
	x = button->rect.x + button->rect.w - 4 * (bw + 2);
	for (i = 0; i < NUM_SKILL_LEVELS - 1; i++, x += bw + 2)
	{
		if (GetSkillTableData(skill)->skillLevels[i + 1] < 0)
		{
			CG_FillRect(x, button->rect.y + 2, bw, bh, dead);
		}
		else
		{
			CG_FillRect(x, button->rect.y + 2, bw, bh, level > i ? vg_lookText : off);
		}
	}
}

/**
 * @brief The previous / next arrow of the objectives (the button's text
 * is "<" or ">"); lit under the mouse. Hidden where the stock panel had
 * nothing to page (LMS, spectators see the map description only).
 */
static void CG_VgLimbo_ArrowDraw(panel_button_t *button)
{
	if (cg_gameType.integer == GT_WOLF_LMS || CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		return;
	}
	CG_VgLook_Text(button->rect.x + button->rect.w * .5f, button->rect.y + button->rect.h - 2, button->text, .18f,
	               BG_CursorInRect(&button->rect) ? colorWhite : vg_lookMuted, ITEM_ALIGN_CENTER, 0, 0, &cgs.media.limboFont2);
}

/**
 * @brief The weapon card of the mockup: slot line ("PRIMARY - SLOT 2"),
 * the weapon name, "< n of m >" when there is a choice, and the stock
 * weapon card picture on the right. The trip mine tag of the fun mode
 * (cg_vg_tripmine.c) is drawn on the primary card's picture.
 */
static void CG_VgLimbo_WeaponCard(const rectDef_t *r, int slot, weapon_t weap, qboolean selected, const char *ofTxt, qboolean disabled)
{
	static vec4_t oos = { 1.f, 1.f, 1.f, .6f };
	rectDef_t     img;
	char          name[64];
	float         iw, ih;

	CG_VgLimbo_Card(r, selected, qfalse);
	CG_VgLook_Label(r->x + 8, r->y + 12, slot == PRIMARY_SLOT ? va(__("PRIMARY - SLOT %d"), 2) : va(__("SECONDARY - SLOT %d"), 1),
	                .105f, selected ? vg_lookRedSoft : vg_lookMuted, ITEM_ALIGN_LEFT);
	if (weap <= WP_NONE || weap >= WP_NUM_WEAPONS)
	{
		return;
	}

	/* picture box on the right: the stock card art is 140 x 42 units
	 * (weaponCardScale / weaponCardPoint* are made for that box) */
	img.h = r->h - 16;
	img.w = img.h * 140.f / 42.f;
	/* at most half the card - and only 36 % of a narrow card (the
	 * secondary card on 4:3 is ~86 units wide; with half of it for the
	 * picture even "LUGER" was cut; coordinator fix after the 4:3 check) */
	if (img.w > r->w * (r->w < 120.f ? .36f : .5f))
	{
		img.w = r->w * (r->w < 120.f ? .36f : .5f);
		img.h = img.w * 42.f / 140.f;
	}
	img.x = r->x + r->w - img.w - 6;
	img.y = r->y + (r->h - img.h) * .5f;

	Q_strncpyz(name, GetWeaponTableData(weap)->desc, sizeof(name));
	Q_strupr(name);
	CG_VgLook_Text(r->x + 8, r->y + r->h * .5f + 5, name, .22f, colorWhite, ITEM_ALIGN_LEFT, img.x - r->x - 14, 1.2f, &cgs.media.limboFont1);
	if (ofTxt)
	{
		CG_VgLook_Text(r->x + 8, r->y + r->h - 8, va("<  %s  >", ofTxt), .12f, selected ? vg_lookRedSoft : vg_lookMuted, ITEM_ALIGN_LEFT, 0, .5f,
		               &cgs.media.limboFont2);
	}

	CG_DrawPic(img.x, img.y, img.w, img.h, cgs.media.limboWeaponCard);
	iw = cg_weapons[weap].weaponCardScale[0] * img.w;
	ih = cg_weapons[weap].weaponCardScale[1] * img.h;
	CG_DrawPicST(img.x, img.y, iw, ih,
	             cg_weapons[weap].weaponCardPointS[0], cg_weapons[weap].weaponCardPointT[0],
	             cg_weapons[weap].weaponCardPointS[1], cg_weapons[weap].weaponCardPointT[1],
	             cg_weapons[weap].weaponCardIcon);
	if (disabled)
	{
		trap_R_SetColor(oos);
		CG_DrawPic(img.x, img.y + (img.h - 14) * .5f, img.w, 14, cgs.media.limboWeaponCardOOS);
		trap_R_SetColor(NULL);
	}
	if (slot == PRIMARY_SLOT)
	{
		/* VanguardMod: the fun-mode trip mine belongs to the engineer's
		 * loadout while the server hands it out; the tag sits in the
		 * picture's lower left corner (cg_vg_tripmine.c explains why a tag
		 * and not a third slot). Draws nothing on cup servers, with trip
		 * mines off or for other classes. */
		vg_CG_TripmineLimboDraw(&img);
	}
}

/**
 * @brief The card of the slot that is not selected: same look, not red;
 * a click selects that slot. Empty for spectators.
 */
static void CG_VgLimbo_WeaponOther_Draw(panel_button_t *button)
{
	int      slot = cgs.ccSelectedWeaponSlot == PRIMARY_SLOT ? SECONDARY_SLOT : PRIMARY_SLOT;
	weapon_t weap;

	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		CG_VgLimbo_Card(&button->rect, qfalse, qfalse);
		return;
	}
	weap = CG_LimboPanel_GetSelectedWeapon(slot);
	CG_VgLimbo_WeaponCard(&button->rect, slot, weap, qfalse, NULL, CG_LimboPanel_RealWeaponIsDisabled(weap));
	if (BG_CursorInRect(&button->rect))
	{
		CG_DrawRect_FixedBorder(button->rect.x, button->rect.y, button->rect.w, button->rect.h, 1, vg_lookMuted);
	}
}

static qboolean CG_VgLimbo_WeaponOther_KeyDown(panel_button_t *button, int key)
{
	/* the old "1" / "2" slot lights: weaponLight1 = secondary,
	 * weaponLight2 = primary (TAB still presses them, KeyHandling) */
	return CG_LimboPanel_WeaponLights_KeyDown(cgs.ccSelectedWeaponSlot == PRIMARY_SLOT ? &weaponLight1 : &weaponLight2, key);
}

/**
 * @brief Stats strip under the weapon cards: shots, hits and accuracy of
 * the selected weapon this map (the server's answer to the stats request
 * of CG_LimboPanel_RequestWeaponStats, as on the old panel).
 */
static void CG_VgLimbo_WeaponStats_Draw(panel_button_t *button)
{
	char     name[64];
	weapon_t weap;
	float    x, y = button->rect.y + button->rect.h * .5f + 2.5f, step;

	CG_VgLimbo_Card(&button->rect, qfalse, qfalse);
	if (CG_LimboPanel_GetTeam() == TEAM_SPECTATOR)
	{
		return;
	}
	weap = CG_LimboPanel_GetSelectedWeapon(cgs.ccSelectedWeaponSlot);
	if (weap > WP_NONE && weap < WP_NUM_WEAPONS)
	{
		Q_strncpyz(name, GetWeaponTableData(weap)->desc, sizeof(name));
		Q_strupr(name);
		CG_VgLook_Label(button->rect.x + 8, y, name, .11f, vg_lookMuted, ITEM_ALIGN_LEFT);
	}
	step = button->rect.w * .17f;
	x    = button->rect.x + button->rect.w - 3 * step;
	CG_VgLook_Label(x, y, __("SHOTS"), .11f, vg_lookDim, ITEM_ALIGN_LEFT);
	CG_VgLook_Text(x + step - 8, y, va("%d", CG_LimboPanel_RenderCounter_ValueForButton(&weaponStatsShotsCounter)), .14f, vg_lookText,
	               ITEM_ALIGN_RIGHT, 0, 0, &cgs.media.limboFont2);
	x += step;
	CG_VgLook_Label(x, y, __("HITS"), .11f, vg_lookDim, ITEM_ALIGN_LEFT);
	CG_VgLook_Text(x + step - 8, y, va("%d", CG_LimboPanel_RenderCounter_ValueForButton(&weaponStatsHitsCounter)), .14f, vg_lookText,
	               ITEM_ALIGN_RIGHT, 0, 0, &cgs.media.limboFont2);
	x += step;
	CG_VgLook_Label(x, y, __("ACC"), .11f, vg_lookDim, ITEM_ALIGN_LEFT);
	CG_VgLook_Text(x + step - 8, y, va("%d%%", CG_LimboPanel_RenderCounter_ValueForButton(&weaponStatsAccCounter)), .14f, vg_lookText,
	               ITEM_ALIGN_RIGHT, 0, 0, &cgs.media.limboFont2);
}
