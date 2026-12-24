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
 * bg_vg_tdm.h - rules of the game mode Team Deathmatch (vg_mode tdm).
 *
 * Every enemy killed is a point for the killer's team. What ends the map
 * is a setting: the clock, the target score, or whichever comes first.
 * No engine types in here, so tests/tdm can check the rules with a plain
 * C compiler. The entities are the business of g_vg_mode_tdm.c, the HUD
 * line of cg_vg_tdm.c.
 *
 * Our own rules and code; no other mod's source was looked at.
 */

#ifndef VANGUARD_GAME_BG_VG_TDM_H
#define VANGUARD_GAME_BG_VG_TDM_H

#define VG_TDM_MODE_NAME "tdm"
#define VG_TDM_CS_KEY    "vgtd"    /* CS_VG_FUN: the score, see vg_TDM_PackCS */

/* vg_mode_tdm_type */
#define VG_TDM_TYPE_TIME  1        /* the clock ends the map                  */
#define VG_TDM_TYPE_BOTH  2        /* target score or clock, whichever first  */
#define VG_TDM_TYPE_SCORE 3        /* the target score ends the map           */

typedef enum
{
	VG_TDM_TYPE = 0,
	VG_TDM_SCORE,                  /* target score                            */
	VG_TDM_OBJECTIVE,              /* points for the map objective, 0 = none  */
	VG_TDM_NEGATIVE,               /* 1 = selfkills and teamkills cost a point */
	VG_TDM_SELFKILL,               /* 0 = /kill is refused                    */
	VG_TDM_MAPVOTE,                /* 1 = vote for the next map at the end    */
	VG_TDM_MAPTIME,                /* map clock, bg_vg_mode.h "Map clock"     */
	VG_TDM_NUM_SETTINGS
} vg_tdm_setting_t;

typedef struct
{
	const char *cvar;
	const char *def;
	int min, max;
} vg_tdm_setting_def_t;

const vg_tdm_setting_def_t *vg_TDM_Setting(int i);
int vg_TDM_Clamp(int i, int value);

/* Winner values: the numbers of VG_MODE_WIN_* (bg_vg_mode.h). */
#define VG_TDM_WIN_NONE   0
#define VG_TDM_WIN_AXIS   1
#define VG_TDM_WIN_ALLIES 2
#define VG_TDM_WIN_DRAW   3

/**
 * @brief What a death does to the score.
 * @param victimTeam 1 Axis, 2 Allies
 * @param killerTeam 1 / 2, 0 = nobody (world, lava, admin command)
 * @param self       the victim killed himself
 * @param negative   vg_mode_tdm_negative
 * @param points     out: +1, -1 or 0
 * @return the team the points belong to, 0 when points is 0
 */
int vg_TDM_Death(int victimTeam, int killerTeam, int self, int negative, int *points);

/** @brief Does the target score count? (clockMs 0 = the map has no clock:
 *         then it counts for the time-only type too, or the map would
 *         never end.) */
int vg_TDM_TargetCounts(int type, int clockMs);

/** @brief A team at or above the target wins; both there and level = not yet. */
int vg_TDM_TargetWinner(int axis, int allies, int target);

/** @brief Who leads: VG_TDM_WIN_AXIS / _ALLIES / _DRAW. */
int vg_TDM_Leader(int axis, int allies);

/**
 * @brief The setting for the framework's map clock. The score-only type
 *        always plays without a clock.
 * @param roundLimit out: what else ends the map (the target), 0 = nothing
 */
int vg_TDM_MapClock(int type, int target, int maptime, int *roundLimit);

/** The score as cgame gets it. target 0 = the target does not count. */
typedef struct
{
	int axis, allies, target;
} vg_tdm_cs_t;

#define VG_TDM_SCORE_MAX 99999     /* both ways, keeps the packed string short */

int vg_TDM_PackCS(char *out, int size, const vg_tdm_cs_t *s);
/** @brief 0 and all zero for anything malformed. */
int vg_TDM_UnpackCS(const char *in, vg_tdm_cs_t *s);

#endif /* VANGUARD_GAME_BG_VG_TDM_H */
