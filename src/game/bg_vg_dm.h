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
 * bg_vg_dm.h - rules of the game mode Deathmatch (vg_mode dm): everybody
 * against everybody, whoever reaches the target first wins the map.
 *
 * No engine types in here, so tests/dm can check the rules with a plain C
 * compiler. Entities: g_vg_mode_dm.c, HUD: src/cgame/cg_vg_dm.c.
 *
 * Our own rules and code; no other mod's source was looked at.
 */

#ifndef VANGUARD_GAME_BG_VG_DM_H
#define VANGUARD_GAME_BG_VG_DM_H

#define VG_DM_MODE_NAME "dm"
#define VG_DM_CS_KEY    "vgdm"     /* CS_VG_FUN: target and leader, vg_DM_PackCS */

typedef enum
{
	VG_DM_SCORE = 0,               /* kills that win the map, 0 = only the clock  */
	VG_DM_NEGATIVE,                /* 1 = a selfkill costs a kill                 */
	VG_DM_RESPAWN,                 /* seconds until the next life, -1 = the waves */
	VG_DM_SELFKILL,                /* 0 = /kill is refused                        */
	VG_DM_MAPVOTE,                 /* 1 = vote for the next map at the end        */
	VG_DM_MAPTIME,                 /* map clock, bg_vg_mode.h "Map clock"         */
	VG_DM_NUM_SETTINGS
} vg_dm_setting_t;

typedef struct
{
	const char *cvar;
	const char *def;
	int min, max;
} vg_dm_setting_def_t;

const vg_dm_setting_def_t *vg_DM_Setting(int i);
int vg_DM_Clamp(int i, int value);

/**
 * @brief Who leads?
 * @param kills   per slot
 * @param plays   1 = this slot takes part
 * @param second  out: kills of the best other player (0 = there is none)
 * @return slot, -1 = nobody or several with the same number
 */
int vg_DM_Leader(const int *kills, const unsigned char *plays, int n, int *second);

/** @brief Place of a player, 1 = first; the same kills give the same place. */
int vg_DM_Place(const int *kills, const unsigned char *plays, int n, int slot);

/** What cgame gets. slot -1 = nobody leads alone. */
typedef struct
{
	int target, slot, kills;
} vg_dm_cs_t;

#define VG_DM_KILLS_MAX 9999

int vg_DM_PackCS(char *out, int size, const vg_dm_cs_t *s);
/** @brief 0 and slot -1 for anything malformed. */
int vg_DM_UnpackCS(const char *in, vg_dm_cs_t *s);

#endif /* VANGUARD_GAME_BG_VG_DM_H */
