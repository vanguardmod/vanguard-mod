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
 * g_vg_fun_arsenal.h - see g_vg_fun_arsenal.c. Include after g_local.h.
 */

#ifndef VANGUARD_GAME_G_VG_FUN_ARSENAL_H
#define VANGUARD_GAME_G_VG_FUN_ARSENAL_H

void vg_FunArsenal_RegisterCvars(void);
/** @brief Read the settings and write them into the tables (every 250 ms). */
void vg_FunArsenal_Refresh(void);
void vg_FunArsenal_AppendConfigstring(char *info, int size);
void vg_FunArsenal_AddInfo(char *buf, int size);
/** @brief Per living player and frame: refill bundle grenade and Molotov
 *         cocktail, take away what is not allowed any more. */
void vg_FunArsenal_ClientThink(gentity_t *ent);

/** @brief End of the stock loadout: bundle grenade and Molotov cocktail, if
 *         they are his. */
void vg_FunArsenal_Spawn(gclient_t *client);
/** @brief A real spawn, no revive: forget what was thrown before. */
void vg_FunArsenal_NewLife(gclient_t *client);
/** @brief weapFireTable fire function of WP_VG_BUNDLE. */
gentity_t *vg_FunBundle_Fire(gentity_t *ent);
/** @brief One was thrown, or fell out of his hand when he died. */
void vg_FunBundle_Used(gclient_t *client);
/** @brief Damage of the blast on this target (from vg_Tune_Damage). */
int vg_FunBundle_Damage(const gentity_t *targ, int damage);
/** @brief Blast radius that counts for players. */
float vg_FunBundle_PlayerRadius(void);

/** @brief weapFireTable fire function of WP_VG_SHOTGUN. */
gentity_t *vg_FunShotgun_Fire(gentity_t *ent);

/* Molotov cocktail (g_vg_fun_molotov.c) */

/** @brief weapFireTable fire function of WP_VG_MOLOTOV. */
gentity_t *vg_FunMolotov_Fire(gentity_t *ent);
/** @brief Think of the bottle and later of the fire. */
void vg_FunMolotov_Think(gentity_t *ent);
/** @brief The bottle hit something (G_MissileImpact). */
void vg_FunMolotov_Impact(gentity_t *ent, trace_t *trace);
/** @brief Settings for g_vg_fun_molotov.c: health points per second, radius
 *         in units, burning time in ms. */
void vg_FunMolotov_Settings(int *damage, int *radius, int *duration);
/** @brief One was thrown: count it and start the timer for the next. */
void vg_FunMolotov_Used(gclient_t *client);

#endif /* VANGUARD_GAME_G_VG_FUN_ARSENAL_H */
