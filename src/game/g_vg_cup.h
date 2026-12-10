/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * g_vg_cup.h — cup tools (v0.24.0): knife round (vg_kniferound*) and
 * map veto (vg_veto*). The rules are SDK-free in bg_vg_cup.c; this is
 * the game glue in g_vg_cup.c. Every hook below is a no-op while the
 * feature is off, so the stock match flow (ready-up, countdown,
 * stopwatch, pause) is unchanged by default.
 *
 * Where the hooks sit (all marked "VanguardMod v0.24.0"):
 *   g_main.c     G_InitGame -> vg_Cup_Init, G_RunFrame -> vg_Cup_Frame,
 *                CheckWolfMP -> vg_Cup_WarmupHold / vg_Cup_StartKnifeInstead
 *   g_cmds_ext.c G_ready_cmd -> vg_Cup_ReadyBlocked; commands side, veto
 *   g_referee.c  G_refCommandCheck -> vg_Cup_RefCmd ("ref kniferound",
 *                "ref veto"; also from the server console / rcon)
 *   g_client.c   SetWolfSpawnWeapons -> vg_Knife_SpawnWeapons
 *   g_active.c   limbo respawn -> vg_Knife_RespawnBlocked
 *   g_combat.c   G_Damage -> vg_Knife_DamageRule
 */

#ifndef VANGUARD_GAME_G_VG_CUP_H
#define VANGUARD_GAME_G_VG_CUP_H

/** Map start: restore the knife round / veto state from the cvars
 *  (restart = map_restart) or start fresh on a new map (and move a
 *  veto series on: nextmap). */
void vg_Cup_Init(int levelTime, int restart);

/** Every server frame, before CheckWolfMP. */
void vg_Cup_Frame(void);

/** CheckWolfMP, GS_WARMUP: qtrue = do not start the countdown now (a
 *  knife round or a map veto is running). */
qboolean vg_Cup_WarmupHold(void);

/** CheckWolfMP, GS_WARMUP, everybody is ready: qtrue = a knife round
 *  starts instead of the countdown. */
qboolean vg_Cup_StartKnifeInstead(void);

/** G_ready_cmd: qtrue (and a message to ent) = /ready and /notready
 *  are not used right now. */
qboolean vg_Cup_ReadyBlocked(gentity_t *ent);

/** SetWolfSpawnWeapons after the knife: qtrue = knife only (knife
 *  round), the stock loadout is skipped. */
qboolean vg_Knife_SpawnWeapons(gclient_t *client);

/** Limbo: qtrue = no respawn (a player who died in the knife round
 *  fight stays out until the round is decided). */
qboolean vg_Knife_RespawnBlocked(gentity_t *ent);

/** G_Damage: -1 = stock rules, 0 = no damage, 1 = damage even though it
 *  is warmup (the knife round fight ignores match_warmupDamage). */
int vg_Knife_DamageRule(gentity_t *targ, gentity_t *attacker, int mod);

/** Client commands /side and /veto (command table of g_cmds_ext.c). */
void vg_Cup_SideCmd(gentity_t *ent, unsigned int dwCommand, int value);
void vg_Cup_VetoCmd(gentity_t *ent, unsigned int dwCommand, int value);

/** G_refCommandCheck: "kniferound" and "veto"; ent NULL = server
 *  console. qtrue = handled. */
qboolean vg_Cup_RefCmd(gentity_t *ent, const char *cmd);

/** One line each for "ref help". */
void vg_Cup_RefHelp(gentity_t *ent);

#endif /* VANGUARD_GAME_G_VG_CUP_H */
