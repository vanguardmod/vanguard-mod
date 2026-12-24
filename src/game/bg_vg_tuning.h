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
 * bg_vg_tuning.h - the plain rules behind the "tuning" settings of the
 * fun mode: damage and blast radius per weapon group, headshot rules,
 * reflected friendly fire, stamina recharge and the hit-sound volume.
 *
 * Why SDK-free: these are numbers and tables, so tests/tuning can pin
 * them with a bare C90 compiler. qagame feeds them from g_vg_tuning.c;
 * bg_pmove.c (both sides) uses vg_TU_StaminaGain and cgame the hit-sound
 * helpers, so client and server can never disagree about them.
 *
 * Clean-room note: other ET mods have settings like these. Only the idea
 * and their public server manuals were used, no foreign code.
 *
 * This file must not include any SDK header.
 */

#ifndef VANGUARD_GAME_BG_VG_TUNING_H
#define VANGUARD_GAME_BG_VG_TUNING_H

/** Weapon groups. The order is the order of the table in bg_vg_tuning.c. */
typedef enum
{
	VG_DG_KNIFE = 0,   /* knife stab from the front (not the backstab)      */
	VG_DG_STEN,        /* Sten, MP34                                        */
	VG_DG_FG42,        /* FG42 without the scope                            */
	VG_DG_FG42SCOPE,   /* FG42 through the scope                            */
	VG_DG_PISTOL,      /* Luger, Colt, silenced and akimbo                  */
	VG_DG_SMG,         /* MP40, Thompson                                    */
	VG_DG_PPSH,        /* the fun mode PPSh (vg_fun_ppsh)                   */
	VG_DG_MG,          /* the soldier's mobile MG42 / Browning              */
	VG_DG_EMPLACED,    /* fixed and tank-mounted MGs                        */
	VG_DG_RIFLE,       /* K43, Garand, Kar98, Carbine without a scope       */
	VG_DG_SNIPER,      /* K43, Garand through the scope                     */
	VG_DG_FLAMER,
	VG_DG_GRENADE,     /* hand grenades; the groups from here explode       */
	VG_DG_RIFLENADE,
	VG_DG_LANDMINE,
	VG_DG_SATCHEL,
	VG_DG_PANZER,
	VG_DG_MORTAR,
	VG_DG_DYNAMITE,
	VG_DG_AIRSTRIKE,
	VG_DG_ARTILLERY,
	VG_DG_COUNT
} vg_dmgGroup_t;

/* Bits of vg_fun_reflect_weapons. */
#define VG_RF_GUNS       1
#define VG_RF_GRENADES   2     /* hand and rifle grenades      */
#define VG_RF_KNIVES     4     /* stab, backstab, thrown knife */
#define VG_RF_PANZER     8
#define VG_RF_FLAMER    16
#define VG_RF_MORTAR    32
#define VG_RF_SATCHEL   64
#define VG_RF_SUPPORT  128     /* airstrike and artillery      */
#define VG_RF_DYNAMITE 256
#define VG_RF_MINES    512     /* landmines and trip mines     */
#define VG_RF_ALL     1023

/** "Leave it as it is" for a damage or radius setting. */
#define VG_TU_STOCK    (-1)
#define VG_TU_MAX      1000    /* largest damage / radius */

typedef struct
{
	const char *dmgCvar;
	const char *radiusCvar;    /* NULL = the weapon does not explode */
	int reflectBit;            /* VG_RF_* */
} vg_dmgGroupDef_t;

/** @brief Row of a group, NULL out of range. */
const vg_dmgGroupDef_t *vg_TU_Group(int group);

/** @brief Clamp a damage or radius setting: anything below 0 = stock. */
int vg_TU_ClampSetting(int v);

/**
 * @brief The damage of a hit when its weapon group has its own damage.
 *
 * Works on the damage that already arrived, as custom / stock: that keeps
 * everything the game did before (blast distance, the covert ops' double
 * stab, the party panzer's share) in proportion.
 *
 * @param damage damage of this hit with the stock weapon
 * @param stock  the weapon's stock damage (<= 0: unknown, nothing changes)
 * @param custom the setting (< 0: stock)
 * @return at least 1 while both damage and custom are above 0
 */
int vg_TU_Scale(int damage, int stock, int custom);

/** @brief Blast radius for players, same idea as vg_TU_Scale. */
float vg_TU_Radius(float radius, int stock, int custom);

/**
 * @brief Damage of a headshot.
 *
 * Only a minimum. The multiplier has its own setting already,
 * vanguard_dmg_head of the hit regions; a second one here would only
 * make the two contradict each other.
 *
 * @param stockHead  what the running hit detection makes of it (already
 *                   with its own multiplier and minimum)
 * @param min        vg_fun_headshot_min (<= 0: stockHead stays as it is)
 */
int vg_TU_Headshot(int stockHead, int min);

/** @brief Damage that comes back to the shooter, 0 = none. */
int vg_TU_Reflect(int damage, float factor);

/**
 * @brief Stamina gained in one movement step.
 *
 * The stock code adds rate * frametime and cuts it to a whole number every
 * frame, which at a low rate and a high frame rate is always 0. Counting
 * along the command time gives the same total at every frame rate, and
 * both sides predict it exactly because they step through the same times.
 *
 * @param time    command time at the end of the step (ms)
 * @param msec    length of the step
 * @param rate    stock units per second
 * @param percent vg_fun_stamina in percent (100 = stock)
 */
int vg_TU_StaminaGain(int time, int msec, int rate, int percent);

/* Hit sound: the event parameter's lower two bits are the stock hit type,
 * the four bits above carry the damage level (0 = not sent). */
#define VG_HIT_TYPE(parm)   ((parm) & 3)
#define VG_HIT_LEVEL(parm)  (((parm) >> 2) & 15)

/** @brief Damage level 1..15 of a hit (10 HP per level), 0 without damage. */
int vg_TU_HitLevel(int damage);

/** @brief Sound volume of a level; 127 is the engine's normal volume. */
int vg_TU_HitVolume(int level);

#endif /* VANGUARD_GAME_BG_VG_TUNING_H */
