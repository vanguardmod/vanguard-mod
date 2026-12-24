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
 * g_vg_house_core.h - SDK-free core of the house rules of a server
 * (g_vg_house.c): the texts operators write in cvars and files, and the
 * decisions that follow from them. tests/house pins them.
 *
 * Clean-room note: other ET mods have settings like these. Only the ideas
 * and their public server manuals were used, no foreign code.
 */

#ifndef VANGUARD_GAME_G_VG_HOUSE_CORE_H
#define VANGUARD_GAME_G_VG_HOUSE_CORE_H

/**
 * @brief Seconds until a vote may be called (vg_vote_block).
 * @param list     "nextmap=300 map=600 *=60": seconds from the start of the
 *                 map; * for every vote that is not named
 * @param vote     name of the vote
 * @param elapsed  seconds since the map started
 * @return 0 = it may be called now
 */
int vg_HS_VoteBlocked(const char *list, const char *vote, int elapsed);

/**
 * @brief Time as operators write it: "90", "15m", "3h", "2d", "1w".
 * @return seconds, -1 = not a time
 */
int vg_HS_Seconds(const char *text);

/**
 * @brief XP from which a player is warned of the reset (vg_xp_warn).
 * @param max   XP of the reset
 * @param warn  "90%" of it, "950" XP, "-75" below it; "0" = never
 * @return XP, 0 = no warning
 */
int vg_HS_XpWarn(int max, const char *warn);

/**
 * @brief Too many hits on team mates (vg_teamhits_kick)?
 * @param team,all  weighted hits
 * @param minAll    hits before it counts at all
 * @param percent   limit, 0 = off
 */
int vg_HS_TeamHits(float team, float all, int minAll, int percent);

/** @brief Is this word one of the list's (blanks or commas between them)? Upper / lower case is the same. */
int vg_HS_InList(const char *list, const char *word);

/* ---- settings by number of players (vg_playercfg) ---- */

typedef struct
{
	int players;       /* for this many players */
	int active;        /* the block we are in applies */
	int inBlock;
	int line;
	int errors;
	char firstError[96];
} vg_playercfg_t;

void vg_HS_CfgBegin(vg_playercfg_t *c, int players);
/**
 * @brief One line of the file.
 * @return 1 = run it on the server console now
 */
int vg_HS_CfgLine(vg_playercfg_t *c, const char *line);

/* ---- the server's own menu (vg_servermenu.cfg) ---- */

#define VG_SM_MAX   9      /* the number keys 1 .. 9 */
#define VG_SM_LABEL 48
#define VG_SM_CMD   96

typedef struct
{
	char label[VG_SM_LABEL];
	char cmd[VG_SM_CMD];
} vg_smItem_t;

/**
 * @brief "label | command" into an entry.
 * @return 1, or 0 for an empty line, a comment or something unusable
 *
 * The command goes from the player to the server as if he had typed it
 * (cgame never runs it itself): one command, no ; or line end, no quotes,
 * $ or %, and one the server knows (vg_HS_MenuCmdOk).
 */
int vg_HS_MenuLine(const char *line, vg_smItem_t *item);
/** @brief May a server put this command into a player's menu? */
int vg_HS_MenuCmdOk(const char *cmd);

/** @brief Fewer than min characters that can be seen (colours do not count)? */
int vg_HS_NameShort(const char *name, int min);

/**
 * @brief Replace [x] in a chat line.
 * @param value  text for a letter, or NULL = no shortcut, leave it as it is
 */
void vg_HS_Shortcuts(char *text, int size, const char *(*value)(void *ctx, char letter), void *ctx);

/** Who gets the charge of a landmine that is taken back (vg_mine_charge). */
int vg_HS_MineCharge(int rule, int sameMan);

#endif /* VANGUARD_GAME_G_VG_HOUSE_CORE_H */
