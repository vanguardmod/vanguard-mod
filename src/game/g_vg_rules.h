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
 * g_vg_rules.h - qagame side of the small play rules (bg_vg_rules.h,
 * g_vg_rules.c). Include after g_local.h.
 */

#ifndef VANGUARD_GAME_G_VG_RULES_H
#define VANGUARD_GAME_G_VG_RULES_H

#include "bg_vg_rules.h"

/* Stock functions that had no declaration outside their file. */
void G_UpdateTeamMapData_LandMine(gentity_t *ent);
void G_PopupMessageForMines(gentity_t *player);
qboolean G_PlayerCanBeSeenByOthers(gentity_t *ent);

void vg_Rules_RegisterCvars(void);
void vg_Rules_Refresh(void);
void vg_Rules_AddInfo(char *buf, int size);
void vg_Rules_AppendConfigstring(char *info, int size);
/** @brief Once per server frame: dynamite timers, mines found by battle sense. */
void vg_Rules_Frame(void);

/** @brief Value of a rule; the stock value in cup mode. */
int vg_Rule(int rule);
/** @brief The values pmove needs, qagame's copy. */
const vg_rulesPm_t *vg_Rules_Pm(void);

/* Damage (G_DamageExt) */
#define VG_FF_STOCK 0   /* friendly fire is off: no damage           */
#define VG_FF_HURT  1   /* this hit counts anyway                    */
#define VG_FF_PUSH  2   /* the blast pushes, nobody gets hurt        */
int vg_Rule_FriendlyHit(int mod, int dflags);
int vg_Rule_DamageFinal(gentity_t *targ, gentity_t *attacker, int mod, int take);
/** @brief Does the attacker hear this hit? */
qboolean vg_Rule_HitSound(gentity_t *targ, int mod, int hitEventType);

/* Spawn (SetWolfSpawnWeapons, ClientSpawn) */
void vg_Rule_SpawnFix(gclient_t *client);
void vg_Rule_SpawnCharge(gentity_t *ent);

/* /kill, team change, objective */
qboolean vg_Rule_KillAllowed(gentity_t *ent);
void vg_Rule_KillDone(gentity_t *ent);
qboolean vg_Rule_FreeTeamChange(gentity_t *ent, int newTeam);
qboolean vg_Rule_DropObjective(gentity_t *ent);

/* Weapons */
/** @brief Does this shot cost a disguised covert ops his uniform? */
qboolean vg_Rule_DisguiseLost(gentity_t *ent, int shot);
void vg_Rule_ShotFired(gentity_t *ent);
/** @brief Trace of the airstrike canister to the sky: may this hit block it? */
qboolean vg_Rule_AirstrikeIgnores(gentity_t *strike, int blockerNum);
void vg_Rule_AirstrikeAborted(gentity_t *strike, int blockerNum);
/** @brief Smoke that covers a team mate's work earns its owner XP. */
void vg_Rule_SmokeHelped(gentity_t *helped);
void vg_Rule_ReviveNotice(gentity_t *medic, gentity_t *revived);
/** @brief Ammo of a weapon on the ground for the cursor hint, 0..255. */
int vg_Rule_AmmoHint(gentity_t *item, int stockValue);

/* g_vg_rules_more.c */
void vg_RulesMore_Init(void);
void vg_RulesMore_Frame(void);
/** @brief A real death while the match runs: vg_fun_kill_health, vg_fun_deathnade. */
void vg_Rule_Killed(gentity_t *self, gentity_t *attacker, int mod, qboolean hadNade);
/** @brief Full health of his class (AddMedicTeamBonus). */
int vg_Rule_MaxHealth(const gclient_t *client, int stock);
/** @brief He got off a tank. */
void vg_Rule_LeftTank(gentity_t *ent);
/** @brief qfalse = he has to wait before the next one; he is told how long. */
qboolean vg_Rule_TankOk(gentity_t *ent);
/** @brief Who hears a call to the team: the team, or with vg_fun_disguise_voice
 *         the enemy whose uniform the caller wears. */
qboolean vg_Rule_VoiceReaches(gentity_t *ent, gentity_t *other, const char *id);
/** @brief The respawn times of the map again (map end, setting switched off). */
void vg_Rule_SpawnTimeRestore(void);

#endif /* VANGUARD_GAME_G_VG_RULES_H */
