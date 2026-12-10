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
 * @file cg_fireteams.c
 */

#include "cg_local.h"
#include "cg_vg_look.h"   /* VanguardMod: look of the redesigned menus (stage 3) */

/* VanguardMod menu/UI redesign stage 3 (mockup fireteam.png): the
 * fireteam menu (mp_fireteammsg) is a dark card with a red top line, the
 * title and one entry per row with its key in a key cap - the same look
 * as the quick chat menus of the ui (etmain/ui/wm_*.menu). The card
 * grows with the number of entries (CG_Fireteams_MenuText_Draw measures
 * them first). Every key, list and action is unchanged; the old frame
 * pictures (top border, back, title bar buttons) went. */
#define VG_FT_X       10.f    /* left edge of the card (the old frame's)  */
#define VG_FT_Y       129.f   /* top of the card                          */
#define VG_FT_W       204.f
#define VG_FT_TOP     22.f    /* title area                               */
#define VG_FT_STEP    15.f    /* one entry                                */
#define VG_FT_CAP     11.f    /* key cap                                  */

panel_button_text_t fireteamTitleFont =
{
	0.16f,                    0.16f,
	{ .91f,                   .89f, .86f,  1.f },
	0,                        0,
	&cgs.media.limboFont1,
};

panel_button_text_t fireteamFont =
{
	0.16f,                   0.16f,
	{ .91f,                  .89f,.86f,    1.f },
	0,                       0,
	&cgs.media.limboFont1,
};

/* the title (MESSAGE, FIRETEAMS, JOIN, ...): drawn by
 * CG_Fireteams_MenuText_Draw on its card, not by the button loop */
panel_button_t fireteamTopBorderInnerText =
{
	NULL,
	NULL,
	{ VG_FT_X + 8,                  VG_FT_Y + 14,  VG_FT_W - 16, 12 },
	{ 0,                            0,    0,   0, 0, 0, 0, 0},
	&fireteamTitleFont,             // font
	NULL,                           // keyDown
	NULL,                           // keyUp
	CG_Fireteams_MenuTitleText_Draw,
	NULL,
	0
};

/* the entries: rect.y is the baseline of the first entry, rect.h the
 * step from entry to entry, rect.x the left edge of the key cap */
panel_button_t fireteamMenuItemText =
{
	NULL,
	NULL,
	{ VG_FT_X + 8,             VG_FT_Y + VG_FT_TOP + 9,  VG_FT_W - 16, VG_FT_STEP },
	{ 0,                       0,    0,   0, 0, 0, 0, 0},
	&fireteamFont,             // font
	NULL,                      // keyDown
	NULL,                      // keyUp
	CG_Fireteams_MenuText_Draw,
	NULL,
	0
};


panel_button_t *fireteamButtons[] =
{
	&fireteamMenuItemText,

	NULL
};

/* measuring pass of CG_Fireteams_MenuText_Draw: entries are counted,
 * not drawn (vg_ftLastY = baseline of the last entry) */
static qboolean vg_ftMeasure;
static float    vg_ftLastY;

/**
 * @brief One entry of the fireteam menu: "1. Create" / "C. Create" is
 * drawn as a key cap with "1" / "C" and the text "Create".
 * @param[in] button  fireteamMenuItemText (font, left edge)
 * @param[in] y       baseline of the entry
 * @param[in] str     the stock entry text "<key>. <text>"
 */
static void CG_Fireteams_VgEntry(panel_button_t *button, float y, const char *str)
{
	char key[2];

	if (vg_ftMeasure)
	{
		vg_ftLastY = y;
		return;
	}
	if (str[0] && str[1] == '.' && str[2] == ' ')
	{
		key[0] = str[0];
		key[1] = '\0';
		CG_VgLook_KeyCap(button->rect.x, y - 9.f, VG_FT_CAP, key);
		str += 3;
	}
	CG_Text_Paint_Ext(button->rect.x + VG_FT_CAP + 6, y, button->font->scalex, button->font->scaley, button->font->colour, str, 0, 0,
	                  button->font->style, button->font->font);
}

const char *ftMenuRootStrings[] =
{
	"Soldier",
	"Medic",
	"Engineer",
	"Field Ops",
	"Covert Ops",
	"General",
	"Attack",
	"Fall Back",
	NULL
};

const char *ftMenuRootStringsMsg[] =
{
	"",
	"",
	"",
	"",
	"",
	"",
	"FTAttack",
	"FTFallBack",
	NULL
};

const char *ftMenuRootStringsAlphachars[] =
{
	"S",
	"M",
	"E",
	"F",
	"C",
	"G",
	"A",
	"B",
	NULL
};

const char *ftMenuSoldierStrings[] =
{
	"Cover Me",
	"Covering Fire",
	"Mortar",
	NULL
};

const char *ftMenuSoldierStringsAlphachars[] =
{
	"C",
	"F",
	"M",
	NULL
};

const char *ftMenuSoldierStringsMsg[] =
{
	"FTCoverMe",
	"FTCoveringFire",
	"FTMortar",
	NULL
};

const char *ftMenuMedicStrings[] =
{
	"Heal Squad",
	"Heal Me",
	"Revive Team Mate",
	"Revive Me",
	NULL
};

const char *ftMenuMedicStringsAlphachars[] =
{
	"H",
	"M",
	"R",
	"E",
	NULL
};

const char *ftMenuMedicStringsMsg[] =
{
	"FTHealSquad",
	"FTHealMe",
	"FTReviveTeamMate",
	"FTReviveMe",
	NULL
};


const char *ftMenuEngineerStrings[] =
{
	"Destroy Objective",
	"Repair Objective",
	"Construct Objective",
	"Disarm Dynamite",
	"Deploy Landmines",
	"Disarm Landmines",
	NULL
};

const char *ftMenuEngineerStringsAlphachars[] =
{
	"D",
	"R",
	"C",
	"A",
	"L",
	"M",
	NULL
};

const char *ftMenuEngineerStringsMsg[] =
{
	"FTDestroyObjective",
	"FTRepairObjective",
	"FTConstructObjective",
	"FTDisarmDynamite",
	"FTDeployLandmines",
	"FTDisarmLandmines",
	NULL
};

const char *ftMenuFieldOpsStrings[] =
{
	"Call Air-Strike",
	"Call Artillery",
	"Resupply Squad",
	"Resupply Me",
	NULL
};

const char *ftMenuFieldOpsStringsAlphachars[] =
{
	"A",
	"T",
	"R",
	"S",
	NULL
};

const char *ftMenuFieldOpsStringsMsg[] =
{
	"FTCallAirStrike",
	"FTCallArtillery",
	"FTResupplySquad",
	"FTResupplyMe",
	NULL
};

const char *ftMenuCovertOpsStrings[] =
{
	"Explore Area",
	"Destroy Objective",
	"Infiltrate",
	"Go Undercover",
	"Provide Sniper Cover",
	NULL
};

const char *ftMenuCovertOpsStringsAlphachars[] =
{
	"E",
	"D",
	"I",
	"U",
	"S",
	NULL
};

const char *ftMenuCovertOpsStringsMsg[] =
{
	"FTExploreArea",
	"FTSatchelObjective",
	"FTInfiltrate",
	"FTGoUndercover",
	"FTProvideSniperCover",
	NULL
};

const char **ftMenuStrings[] =
{
	ftMenuSoldierStrings,
	ftMenuMedicStrings,
	ftMenuEngineerStrings,
	ftMenuFieldOpsStrings,
	ftMenuCovertOpsStrings,
};

const char **ftMenuStringsAlphachars[] =
{
	ftMenuSoldierStringsAlphachars,
	ftMenuMedicStringsAlphachars,
	ftMenuEngineerStringsAlphachars,
	ftMenuFieldOpsStringsAlphachars,
	ftMenuCovertOpsStringsAlphachars,
};

const char **ftMenuStringsMsg[] =
{
	ftMenuSoldierStringsMsg,
	ftMenuMedicStringsMsg,
	ftMenuEngineerStringsMsg,
	ftMenuFieldOpsStringsMsg,
	ftMenuCovertOpsStringsMsg,
};

void CG_Fireteams_MenuTitleText_Draw(panel_button_t *button)
{
	switch (cgs.ftMenuMode)
	{
	case 0:
		CG_Text_Paint_Ext(button->rect.x, button->rect.y + button->data[0], button->font->scalex, button->font->scaley, button->font->colour, CG_TranslateString("MESSAGE"), 0, 0, button->font->style, button->font->font);
		break;
	case 1:
		CG_Text_Paint_Ext(button->rect.x, button->rect.y + button->data[0], button->font->scalex, button->font->scaley, button->font->colour, CG_TranslateString("FIRETEAMS"), 0, 0, button->font->style, button->font->font);
		break;
	case 2:
		CG_Text_Paint_Ext(button->rect.x, button->rect.y + button->data[0], button->font->scalex, button->font->scaley, button->font->colour, CG_TranslateString("JOIN"), 0, 0, button->font->style, button->font->font);
		break;
	case 3:
		CG_Text_Paint_Ext(button->rect.x, button->rect.y + button->data[0], button->font->scalex, button->font->scaley, button->font->colour, CG_TranslateString("PROPOSE"), 0, 0, button->font->style, button->font->font);
		break;
	case 4:
		switch (cgs.ftMenuPos)
		{
		case 2:
			CG_Text_Paint_Ext(button->rect.x, button->rect.y + button->data[0], button->font->scalex, button->font->scaley, button->font->colour, CG_TranslateString("INVITE"), 0, 0, button->font->style, button->font->font);
			break;
		case 3:
			CG_Text_Paint_Ext(button->rect.x, button->rect.y + button->data[0], button->font->scalex, button->font->scaley, button->font->colour, CG_TranslateString("KICK"), 0, 0, button->font->style, button->font->font);
			break;
		case 4:
			CG_Text_Paint_Ext(button->rect.x, button->rect.y + button->data[0], button->font->scalex, button->font->scaley, button->font->colour, CG_TranslateString("WARN"), 0, 0, button->font->style, button->font->font);
			break;
		case 6:
			CG_Text_Paint_Ext(button->rect.x, button->rect.y + button->data[0], button->font->scalex, button->font->scaley, button->font->colour, CG_TranslateString("SET ADMIN"), 0, 0, button->font->style, button->font->font);
			break;
		}
		break;
	default:
		CG_Printf("WARNING CG_Fireteams_MenuTitleText_Draw: Unknown ftMenuMode");
		break;
	}
}

const char *ftOffMenuList[] =
{
	"Apply",
	"Create",
	NULL,
};

const char *ftOffMenuListAlphachars[] =
{
	"A",
	"C",
	NULL,
};

const char *ftOnMenuList[] =
{
	"Propose",
	"Leave",
	NULL,
};

const char *ftOnMenuListAlphachars[] =
{
	"P",
	"L",
	NULL,
};

const char *ftLeaderMenuList[] =
{
	"Disband",
	"Leave",
	"Invite",
	"Kick",
	"Warn",
	"Change privacy",
	"Change admin",
	NULL,
};

const char *ftLeaderMenuListAlphachars[] =
{
	"D",
	"L",
	"I",
	"K",
	"W",
	"P",
	"A",
	NULL,
};

/**
 * @brief CG_CountFireteamsByTeam
 * @param[in] t
 * @return
 */
int CG_CountFireteamsByTeam(team_t t)
{
	int cnt = 0;
	int i;

	if (t != TEAM_AXIS && t != TEAM_ALLIES)
	{
		return 0;
	}

	for (i = 0; i < MAX_FIRETEAMS; i++)
	{
		if (!cg.fireTeams[i].inuse)
		{
			continue;
		}

		if (cgs.clientinfo[cg.fireTeams[i].leader].team != t)
		{
			continue;
		}

		cnt++;
	}

	return cnt;
}

/**
 * @brief CG_DrawFireteamsByTeam
 * @param[in] button
 * @param[in] t
 */
void CG_DrawFireteamsByTeam(panel_button_t *button, team_t t)
{
	float      y = button->rect.y;
	const char *str;
	int        i;

	if (t != TEAM_AXIS && t != TEAM_ALLIES)
	{
		return;
	}

	for (i = 0; i < MAX_FIRETEAMS; i++)
	{
		if (!cg.fireTeams[i].inuse)
		{
			continue;
		}

		if (cgs.clientinfo[cg.fireTeams[i].leader].team != t)
		{
			continue;
		}

		if (cg_quickMessageAlt.integer)
		{
			str = va("%i. %s", (cg.fireTeams[i].ident + 1) % 10, t == TEAM_AXIS ? bg_fireteamNamesAxis[cg.fireTeams[i].ident] : bg_fireteamNamesAllies[cg.fireTeams[i].ident]);
		}
		else
		{
			str = va("%c. %s", 'A' + cg.fireTeams[i].ident, t == TEAM_AXIS ? bg_fireteamNamesAxis[cg.fireTeams[i].ident] : bg_fireteamNamesAllies[cg.fireTeams[i].ident]);
		}

		CG_Fireteams_VgEntry(button, y, str);

		y += button->rect.h;
	}
}

/**
 * @brief CG_CountPlayersSF
 * @return
 */
int CG_CountPlayersSF(void)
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

		if (cgs.clientinfo[i].team != cgs.clientinfo[cg.clientNum].team)
		{
			continue;
		}

		if (CG_IsOnFireteam(i) != CG_IsOnFireteam(cg.clientNum))
		{
			continue;
		}

		cnt++;
	}

	return cnt;
}

/**
 * @brief CG_CountPlayersNF
 * @return
 */
int CG_CountPlayersNF(void)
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

		if (cgs.clientinfo[i].team != cgs.clientinfo[cg.clientNum].team)
		{
			continue;
		}

		if (CG_IsOnFireteam(i))
		{
			continue;
		}

		cnt++;
	}

	return cnt;
}

/**
 * @brief CG_PlayerSFFromPos
 * @param[in] pos
 * @param[in,out] pageofs
 * @return
 */
int CG_PlayerSFFromPos(int pos, int *pageofs)
{
	int x, i;

	if (!CG_IsOnFireteam(cg.clientNum))
	{
		*pageofs = 0;
		return -1;
	}

	x = CG_CountPlayersSF();
	if (x < ((*pageofs) * 8))
	{
		*pageofs = 0;
	}

	x = 0;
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

		if (cgs.clientinfo[i].team != cgs.clientinfo[cg.clientNum].team)
		{
			continue;
		}

		if (CG_IsOnFireteam(i) != CG_IsOnFireteam(cg.clientNum))
		{
			continue;
		}

		if (x >= ((*pageofs) * 8) && x < ((*pageofs + 1) * 8))
		{
			int ofs = x - ((*pageofs) * 8);

			if (pos == ofs)
			{
				return i;
			}
		}

		x++;
	}

	return -1;
}

/**
 * @brief CG_PlayerNFFromPos
 * @param[in] pos
 * @param[in,out] pageofs
 * @return
 */
int CG_PlayerNFFromPos(int pos, int *pageofs)
{
	int x, i;

	if (!CG_IsOnFireteam(cg.clientNum))
	{
		*pageofs = 0;
		return -1;
	}

	x = CG_CountPlayersNF();
	if (x < ((*pageofs) * 8))
	{
		*pageofs = 0;
	}

	x = 0;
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

		if (cgs.clientinfo[i].team != cgs.clientinfo[cg.clientNum].team)
		{
			continue;
		}

		if (CG_IsOnFireteam(i))
		{
			continue;
		}

		if (x >= ((*pageofs) * 8) && x < ((*pageofs + 1) * 8))
		{
			int ofs = x - ((*pageofs) * 8);

			if (pos == ofs)
			{
				return i;
			}
		}

		x++;
	}

	return -1;
}

/**
 * @brief CG_DrawPlayerSF
 * @param[in] button
 * @param[in] pageofs
 */
void CG_DrawPlayerSF(panel_button_t *button, int *pageofs)
{
	float      y = button->rect.y;
	const char *str;
	int        i, x;

	for (i = 0; i < 8; i++)
	{
		x = CG_PlayerSFFromPos(i, pageofs);
		if (x == -1)
		{
			break;
		}

		if (cg_quickMessageAlt.integer)
		{
			str = va("%i. %s", (i + 1) % 10, cgs.clientinfo[x].name);
		}
		else
		{
			str = va("%c. %s", 'A' + i, cgs.clientinfo[x].name);
		}

		CG_Fireteams_VgEntry(button, y, str);

		y += button->rect.h;
	}

	if (*pageofs)
	{
		if (cg_quickMessageAlt.integer)
		{
			str = va("%i. %s", (8 + 1) % 10, CG_TranslateString("Previous"));
		}
		else
		{
			str = va("%c. %s", 'P', CG_TranslateString("Previous"));
		}
		CG_Fireteams_VgEntry(button, y, str);


		y += button->rect.h;
	}

	if (CG_CountPlayersSF() > (*pageofs + 1) * 8)
	{
		if (cg_quickMessageAlt.integer)
		{
			str = va("%i. %s", (9 + 1) % 10, CG_TranslateString("Next"));
		}
		else
		{
			str = va("%c. %s", 'N', CG_TranslateString("Next"));
		}
		CG_Fireteams_VgEntry(button, y, str);


		//y += button->rect.h;
	}
}

/**
 * @brief CG_DrawPlayerNF
 * @param[in] button
 * @param[in] pageofs
 */
void CG_DrawPlayerNF(panel_button_t *button, int *pageofs)
{
	float      y = button->rect.y;
	const char *str;
	int        i, x;

	for (i = 0; i < 8; i++)
	{
		x = CG_PlayerNFFromPos(i, pageofs);
		if (x == -1)
		{
			break;
		}

		if (cg_quickMessageAlt.integer)
		{
			str = va("%i. %s", (i + 1) % 10, cgs.clientinfo[x].name);
		}
		else
		{
			str = va("%c. %s", 'A' + i, cgs.clientinfo[x].name);
		}

		CG_Fireteams_VgEntry(button, y, str);

		y += button->rect.h;
	}

	if (*pageofs)
	{
		if (cg_quickMessageAlt.integer)
		{
			str = va("%i. %s", (8 + 1) % 10, CG_TranslateString("Previous"));
		}
		else
		{
			str = va("%c. %s", 'P', CG_TranslateString("Previous"));
		}
		CG_Fireteams_VgEntry(button, y, str);


		y += button->rect.h;
	}

	if (CG_CountPlayersNF() > (*pageofs + 1) * 8)
	{
		if (cg_quickMessageAlt.integer)
		{
			str = va("%i. %s", (9 + 1) % 10, CG_TranslateString("Next"));
		}
		else
		{
			str = va("%c. %s", 'N', CG_TranslateString("Next"));
		}
		CG_Fireteams_VgEntry(button, y, str);


		//y += button->rect.h;
	}
}

/**
 * @brief CG_Fireteams_MenuText_Draw
 * @param[in] button
 */
static void CG_Fireteams_MenuText_Entries(panel_button_t *button)
{
	float y = button->rect.y;
	int   i;

	switch (cgs.ftMenuMode)
	{
	case 0:
		if (cgs.ftMenuPos == -1)
		{
			for (i = 0; ftMenuRootStrings[i]; i++)
			{
				const char *str;

				if (i < 5)
				{
					if (!CG_FireteamHasClass(i, qtrue))
					{
						continue;
					}
				}

				if (cg_quickMessageAlt.integer)
				{
					str = va("%i. %s", (i + 1) % 10, CG_TranslateString(ftMenuRootStrings[i]));
				}
				else
				{
					str = va("%s. %s", ftMenuRootStringsAlphachars[i], CG_TranslateString(ftMenuRootStrings[i]));
				}

				CG_Fireteams_VgEntry(button, y, str);

				y += button->rect.h;
			}
		}
		else
		{
			if (cgs.ftMenuPos < 0 || cgs.ftMenuPos > 4)
			{
				return;
			}
			else
			{
				const char **strings = ftMenuStrings[cgs.ftMenuPos];

				for (i = 0; strings[i]; i++)
				{
					const char *str;

					if (cg_quickMessageAlt.integer)
					{
						str = va("%i. %s", (i + 1) % 10, strings[i]);
					}
					else
					{
						str = va("%s. %s", (ftMenuStringsAlphachars[cgs.ftMenuPos])[i], strings[i]);
					}

					CG_Fireteams_VgEntry(button, y, str);

					y += button->rect.h;
				}
			}
		}
		break;
	case 1:
		if (!CG_IsOnFireteam(cg.clientNum))
		{
			for (i = 0; ftOffMenuList[i]; i++)
			{
				const char *str;

				if (i == 0 && !CG_CountFireteamsByTeam(cgs.clientinfo[cg.clientNum].team))
				{
					continue;
				}

				if (cg_quickMessageAlt.integer)
				{
					str = va("%i. %s", (i + 1) % 10, CG_TranslateString(ftOffMenuList[i]));
				}
				else
				{
					str = va("%s. %s", ftOffMenuListAlphachars[i], CG_TranslateString(ftOffMenuList[i]));
				}

				CG_Fireteams_VgEntry(button, y, str);

				y += button->rect.h;
			}
		}
		else
		{
			if (!CG_IsFireTeamLeader(cg.clientNum))
			{
				for (i = 0; ftOnMenuList[i]; i++)
				{
					const char *str;

					if (i == 0 && !CG_CountPlayersNF())
					{
						continue;
					}

					if (cg_quickMessageAlt.integer)
					{
						str = va("%i. %s", (i + 1) % 10, CG_TranslateString(ftOnMenuList[i]));
					}
					else
					{
						str = va("%s. %s", ftOnMenuListAlphachars[i], CG_TranslateString(ftOnMenuList[i]));
					}

					CG_Fireteams_VgEntry(button, y, str);

					y += button->rect.h;
				}
			}
			else
			{
				for (i = 0; ftLeaderMenuList[i]; i++)
				{
					const char *str;

					if (i == 2 && !CG_CountPlayersNF())
					{
						continue;
					}

					if ((i == 3 || i == 4 || i == 6) && !CG_CountPlayersSF())
					{
						continue;
					}

					if (cg_quickMessageAlt.integer)
					{
						str = va("%i. %s", (i + 1) % 10, CG_TranslateString(ftLeaderMenuList[i]));
					}
					else
					{
						str = va("%s. %s", ftLeaderMenuListAlphachars[i], CG_TranslateString(ftLeaderMenuList[i]));
					}

					CG_Fireteams_VgEntry(button, y, str);

					y += button->rect.h;
				}
			}
		}
		break;

	case 2:
		if (!CG_CountFireteamsByTeam(cgs.clientinfo[cg.clientNum].team) || CG_IsOnFireteam(cg.clientNum))
		{
			cgs.ftMenuMode = 1;
			break;
		}

		CG_DrawFireteamsByTeam(button, cgs.clientinfo[cg.clientNum].team);
		break;

	case 3:
		if (!CG_CountPlayersNF())
		{
			cgs.ftMenuMode = 1;
			break;
		}

		CG_DrawPlayerNF(button, &cgs.ftMenuModeEx);
		break;

	case 4:
		switch (cgs.ftMenuPos)
		{
		case 2:
			if (!CG_CountPlayersNF())
			{
				cgs.ftMenuMode = 1;
				break;
			}

			CG_DrawPlayerNF(button, &cgs.ftMenuModeEx);
			break;
		case 3:
		case 4:
			if (!CG_CountPlayersSF())
			{
				cgs.ftMenuMode = 1;
				break;
			}

			CG_DrawPlayerSF(button, &cgs.ftMenuModeEx);
			break;
		case 6:
			if (!CG_CountPlayersSF())
			{
				cgs.ftMenuMode = 1;
				break;
			}

			CG_DrawPlayerSF(button, &cgs.ftMenuModeEx);
			break;
		}
		break;
	}
}

/**
 * @brief CG_Fireteams_MenuText_Draw
 * @param[in] button
 * @details VanguardMod stage 3: measure the entries (a dry run of the
 * stock list code, which also does its mode fall-backs), draw the card
 * for that many rows with the red line, the title and the line under
 * it, then the entries.
 */
void CG_Fireteams_MenuText_Draw(panel_button_t *button)
{
	float bottom;

	vg_ftMeasure = qtrue;
	vg_ftLastY   = button->rect.y - button->rect.h;   /* no entry: an empty row */
	CG_Fireteams_MenuText_Entries(button);
	vg_ftMeasure = qfalse;

	bottom = vg_ftLastY + 7.f;
	if (bottom < VG_FT_Y + VG_FT_TOP + VG_FT_STEP)
	{
		bottom = VG_FT_Y + VG_FT_TOP + VG_FT_STEP;
	}
	CG_VgLook_Panel(VG_FT_X, VG_FT_Y, VG_FT_W, bottom - VG_FT_Y, vg_lookRed);
	CG_FillRect(VG_FT_X, VG_FT_Y + VG_FT_TOP - 4, VG_FT_W, .5f, vg_lookBorder);
	CG_Fireteams_MenuTitleText_Draw(&fireteamTopBorderInnerText);

	CG_Fireteams_MenuText_Entries(button);
}

/**
 * @brief CG_Fireteams_Setup
 */
void CG_Fireteams_Setup(void)
{
	BG_PanelButtonsSetup(fireteamButtons);
}

/**
 * @brief CG_Fireteams_KeyHandling
 * @param[in] key
 * @param[in] down
 */
void CG_Fireteams_KeyHandling(int key, qboolean down)
{
	if (down)
	{
		CG_FireteamCheckExecKey(key, qtrue);
	}
}

/**
 * @brief CG_Fireteams_Draw
 */
void CG_Fireteams_Draw(void)
{
	BG_PanelButtonsRender(fireteamButtons);
}

/**
 * @brief CG_QuickFireteamMessage_f
 */
void CG_QuickFireteamMessage_f(void);

/**
 * @brief CG_FireteamCheckExecKey
 * @param[in] key
 * @param[in] doaction
 * @return
 */
qboolean CG_FireteamCheckExecKey(int key, qboolean doaction)
{
	if (key == K_ESCAPE)
	{
		return qtrue;
	}

	if ((key & K_CHAR_FLAG))
	{
		return qfalse;
	}

	key &= ~K_CHAR_FLAG;

	switch (cgs.ftMenuMode)
	{
	case 0:
		if (cgs.ftMenuPos == -1)
		{
			if (cg_quickMessageAlt.integer)
			{
				if (key >= '0' && key <= '9')
				{
					int i = ((key - '0') + 9) % 10;

					if (i < 5)
					{
						if (!CG_FireteamHasClass(i, qtrue))
						{
							return qfalse;
						}
					}

					if (i > 7)
					{
						return qfalse;
					}

					if (doaction)
					{
						if (i < 5)
						{
							cgs.ftMenuPos = i;
						}
						else if (i == 5)
						{
							CG_QuickFireteamMessage_f();
						}
						else
						{
							trap_SendClientCommand(va("vsay_buddy -1 %s %s", CG_BuildSelectedFirteamString(), ftMenuRootStringsMsg[i]));
							CG_EventHandling(CGAME_EVENT_NONE, qfalse);
						}
					}

					return qtrue;
				}
			}
			else
			{
				if (key >= 'a' && key <= 'z')
				{
					int i;

					for (i = 0; ftMenuRootStrings[i]; i++)
					{
						if (key == tolower(*ftMenuRootStringsAlphachars[i]))
						{
							if (i < 5)
							{
								if (!CG_FireteamHasClass(i, qtrue))
								{
									return qfalse;
								}
							}

							if (doaction)
							{
								if (i < 5)
								{
									cgs.ftMenuPos = i;
								}
								else if (i == 5)
								{
									CG_QuickFireteamMessage_f();
								}
								else
								{
									trap_SendClientCommand(va("vsay_buddy -1 %s %s", CG_BuildSelectedFirteamString(), ftMenuRootStringsMsg[i]));
									CG_EventHandling(CGAME_EVENT_NONE, qfalse);
								}
							}
							return qtrue;
						}
					}
				}
			}
		}
		else
		{
			if (cgs.ftMenuPos < 0 || cgs.ftMenuPos > 4)
			{
				return qfalse;
			}

			if (cg_quickMessageAlt.integer)
			{
				if (key >= '0' && key <= '9')
				{
					int i = ((key - '0') + 9) % 10;
					int x;

					const char **strings = ftMenuStrings[cgs.ftMenuPos];

					for (x = 0; strings[x]; x++)
					{
						if (x == i)
						{
							if (doaction)
							{
								trap_SendClientCommand(va("vsay_buddy %i %s %s", cgs.ftMenuPos, CG_BuildSelectedFirteamString(), (ftMenuStringsMsg[cgs.ftMenuPos])[i]));
								CG_EventHandling(CGAME_EVENT_NONE, qfalse);
							}

							return qtrue;
						}
					}
				}
			}
			else
			{
				const char **strings = ftMenuStrings[cgs.ftMenuPos];

				if (key >= 'a' && key <= 'z')
				{
					int i;

					for (i = 0; strings[i]; i++)
					{
						if (key == tolower(*ftMenuStringsAlphachars[cgs.ftMenuPos][i]))
						{

							if (doaction)
							{

								trap_SendClientCommand(va("vsay_buddy %i %s %s", cgs.ftMenuPos, CG_BuildSelectedFirteamString(), (ftMenuStringsMsg[cgs.ftMenuPos])[i]));
								CG_EventHandling(CGAME_EVENT_NONE, qfalse);
							}
							return qtrue;
						}
					}
				}
			}
		}
		break;
	case 1:
	{
		int i = -1;

		if (cg_quickMessageAlt.integer)
		{
			if (key >= '0' && key <= '9')
			{
				i = ((key - '0') + 9) % 10;
			}
		}
		else
		{
			const char **strings;

			if (!CG_IsOnFireteam(cg.clientNum))
			{
				strings = ftOffMenuListAlphachars;
			}
			else
			{
				if (!CG_IsFireTeamLeader(cg.clientNum))
				{
					strings = ftOnMenuListAlphachars;
				}
				else
				{
					strings = ftLeaderMenuListAlphachars;
				}
			}

			if (key >= 'a' && key <= 'z')
			{
				int x;

				for (x = 0; strings[x]; x++)
				{
					if (key == tolower(*strings[x]))
					{
						i = x;
						break;
					}
				}
			}
		}

		if (i == -1)
		{
			break;
		}

		if (!CG_IsOnFireteam(cg.clientNum))
		{
			if (i >= 2)
			{
				break;
			}

			if (i == 0 && !CG_CountFireteamsByTeam(cgs.clientinfo[cg.clientNum].team))
			{
				return qfalse;
			}

			if (doaction)
			{
				if (i == 1)
				{
					trap_SendConsoleCommand("fireteam create\n");
					CG_EventHandling(CGAME_EVENT_NONE, qfalse);
				}
				else
				{
					cgs.ftMenuMode   = 2;
					cgs.ftMenuModeEx = 0;
					cgs.ftMenuPos    = i;
				}
			}
		}
		else
		{
			if (!CG_IsFireTeamLeader(cg.clientNum))
			{
				if (i >= 2)
				{
					break;
				}

				if (i == 0 && !CG_CountPlayersNF())
				{
					break;
				}

				if (doaction)
				{
					if (i == 1)
					{
						trap_SendConsoleCommand("fireteam leave\n");
						CG_EventHandling(CGAME_EVENT_NONE, qfalse);
					}
					else
					{
						cgs.ftMenuMode   = 3;
						cgs.ftMenuModeEx = 0;
						cgs.ftMenuPos    = i;
					}
				}
			}
			else
			{
				if (i >= 7)
				{
					break;
				}

				if (i == 2 && !CG_CountPlayersNF())
				{
					break;
				}

				if ((i == 3 || i == 4) && !CG_CountPlayersSF())
				{
					break;
				}

				if (doaction)
				{
					if (i == 0)
					{
						trap_SendConsoleCommand("fireteam disband\n");
						CG_EventHandling(CGAME_EVENT_NONE, qfalse);
					}
					else if (i == 1)
					{
						trap_SendConsoleCommand("fireteam leave\n");
						CG_EventHandling(CGAME_EVENT_NONE, qfalse);
					}
					else if (i == 5)
					{
						trap_SendConsoleCommand("fireteam privacy\n");
						CG_EventHandling(CGAME_EVENT_NONE, qfalse);
					}
					else
					{
						cgs.ftMenuMode   = 4;
						cgs.ftMenuModeEx = 0;
						cgs.ftMenuPos    = i;
					}
				}
			}
		}
		return qtrue;
	}
	case 2:
	{
		int i;

		for (i = 0; i < MAX_FIRETEAMS; i++)
		{
			if (!cg.fireTeams[i].inuse)
			{
				continue;
			}

			if (cgs.clientinfo[cg.fireTeams[i].leader].team != cgs.clientinfo[cg.clientNum].team)
			{
				continue;
			}

			if (cg_quickMessageAlt.integer)
			{
				if (key >= '0' && key <= '9')
				{
					if (((key - '0') + 9) % 10 == cg.fireTeams[i].ident)
					{
						if (doaction)
						{
							trap_SendConsoleCommand(va("fireteam apply %i", i + 1));
							CG_EventHandling(CGAME_EVENT_NONE, qfalse);
						}
						return qtrue;
					}
				}
			}
			else
			{
				if (key >= 'a' && key <= 'z')
				{
					if (key - 'a' == cg.fireTeams[i].ident)
					{
						if (doaction)
						{
							trap_SendConsoleCommand(va("fireteam apply %i", i + 1));
							CG_EventHandling(CGAME_EVENT_NONE, qfalse);
						}
						return qtrue;
					}
				}
			}
		}
	}
	break;
	case 3:
	{
		int i = -1, x;

		if (cg_quickMessageAlt.integer)
		{
			if (key >= '0' && key <= '9')
			{
				i = ((key - '0') + 9) % 10;
			}
		}
		else
		{
			if (key >= 'a' && key <= 'g')
			{
				i = key - 'a';
			}

			if (key == 'n')
			{
				i = 9;
			}

			if (key == 'p')
			{
				i = 0;
			}
		}

		if (i == -1)
		{
			break;
		}

		if (CG_CountPlayersNF() > (cgs.ftMenuModeEx + 1) * 8)
		{
			if (i == 0)
			{
				cgs.ftMenuModeEx++;
			}
		}
		if (cgs.ftMenuModeEx)
		{
			if (i == 9)
			{
				cgs.ftMenuModeEx--;
			}
		}
		x = CG_PlayerNFFromPos(i, &cgs.ftMenuModeEx);
		if (x != -1)
		{
			if (doaction)
			{
				trap_SendConsoleCommand(va("fireteam propose %i", x + 1));
				CG_EventHandling(CGAME_EVENT_NONE, qfalse);
			}

			return qtrue;
		}
		break;
	}
	case 4:
	{
		int i = -1, x;

		if (cg_quickMessageAlt.integer)
		{
			if (key >= '0' && key <= '9')
			{
				i = ((key - '0') + 9) % 10;
			}
		}
		else
		{
			if (key >= 'a' && key <= 'g')
			{
				i = key - 'a';
			}

			if (key == 'n')
			{
				i = 9;
			}

			if (key == 'p')
			{
				i = 8;
			}
		}

		if (i == -1)
		{
			break;
		}

		switch (cgs.ftMenuPos)
		{
		case 2:
			if (CG_CountPlayersNF() > (cgs.ftMenuModeEx + 1) * 8)
			{
				if (i == 9)
				{
					if (doaction)
					{
						cgs.ftMenuModeEx++;
					}

					return qtrue;
				}
			}
			if (cgs.ftMenuModeEx)
			{
				if (i == 8)
				{
					if (doaction)
					{
						cgs.ftMenuModeEx--;
					}

					return qtrue;
				}
			}
			x = CG_PlayerNFFromPos(i, &cgs.ftMenuModeEx);
			if (x != -1)
			{
				if (doaction)
				{
					trap_SendConsoleCommand(va("fireteam invite %i", x + 1));
					CG_EventHandling(CGAME_EVENT_NONE, qfalse);
				}

				return qtrue;
			}
			break;
		case 3:
		case 4:
		case 6:
			if (CG_CountPlayersSF() > (cgs.ftMenuModeEx + 1) * 8)
			{
				if (i == 0)
				{
					cgs.ftMenuModeEx++;
				}
			}
			if (cgs.ftMenuModeEx)
			{
				if (i == 9)
				{
					cgs.ftMenuModeEx--;
				}
			}
			x = CG_PlayerSFFromPos(i, &cgs.ftMenuModeEx);
			if (x != -1)
			{
				if (doaction)
				{
					switch (cgs.ftMenuPos)
					{
					case 6:
						trap_SendConsoleCommand(va("fireteam admin %i", x + 1));
						CG_EventHandling(CGAME_EVENT_NONE, qfalse);
						break;
					case 4:
						trap_SendConsoleCommand(va("fireteam warn %i", x + 1));
						CG_EventHandling(CGAME_EVENT_NONE, qfalse);
						break;
					case 3:
						trap_SendConsoleCommand(va("fireteam kick %i", x + 1));
						CG_EventHandling(CGAME_EVENT_NONE, qfalse);
						break;
					}
				}

				return qtrue;
			}
			break;
		}
	}
	break;
	}

	return qfalse;
}
