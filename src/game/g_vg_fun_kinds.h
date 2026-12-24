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
 * g_vg_fun_kinds.h - see g_vg_fun_kinds.c. Include after g_local.h.
 */

#ifndef VANGUARD_GAME_G_VG_FUN_KINDS_H
#define VANGUARD_GAME_G_VG_FUN_KINDS_H

void vg_FunKinds_RegisterCvars(void);
/** @brief Read the settings (every 250 ms). */
void vg_FunKinds_Refresh(void);
void vg_FunKinds_AppendConfigstring(char *info, int size);
void vg_FunKinds_AddInfo(char *buf, int size);
/** @brief He starts a new loadout: forget that the landmine was only given
 *         to him as a trip mine. */
void vg_FunKinds_NewLoadout(gclient_t *client);
/** @brief He connected: no wish left over from the one before him. */
void vg_FunKinds_ClientBegin(int num);
/** @brief Per living player and frame: what may he choose, what has he. */
void vg_FunKinds_ClientThink(gentity_t *ent);
/** @brief "vgkind <weapon slot> <kind>" from cgame; qtrue = it was that. */
qboolean vg_FunKinds_ClientCommand(gentity_t *ent, const char *cmd);

/** @brief A mine or smoke grenade was thrown: mark its kind. */
gentity_t *vg_FunKinds_Thrown(gentity_t *ent, gentity_t *m);
/** @brief Room for one more mine of this kind (vg_fun_*mine_max)? */
qboolean vg_FunKinds_MayArm(gentity_t *mine, gentity_t *ent);
/** @brief G_ExplodeMissile: a gas mine turns into its cloud; qtrue = done. */
qboolean vg_FunKinds_Explode(gentity_t *ent);
/** @brief Does this triggered mine jump first? */
qboolean vg_FunKinds_Jumps(const gentity_t *mine);
void vg_FunKinds_Jump(gentity_t *mine);

/** @brief The blast of ent begins / ends; the first one returns what the
 *         second one wants back (a blast can set off another one). */
gentity_t *vg_FunKinds_BlastBegin(gentity_t *ent);
void vg_FunKinds_BlastEnd(gentity_t *outer);
/** @brief Inside the blast of a bouncing mine: its numbers for players. */
qboolean vg_FunKinds_Blast(int *damage, float *radius);

#endif /* VANGUARD_GAME_G_VG_FUN_KINDS_H */
