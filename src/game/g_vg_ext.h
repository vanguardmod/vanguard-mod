/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke <info@wahke.lu> (https://wahke.lu)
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
 * g_vg_ext.h — the VanguardMod extension-hook interface.
 *
 * WHY THIS EXISTS
 * ---------------
 * qagame calls a small, fixed set of VG_Ext_* hooks at well-defined
 * sites in the game loop (init/shutdown, per-frame, per-usercmd,
 * connect/begin/disconnect, weapon-fire, damage, snapshot filtering,
 * console/client commands). The GPL mod ships ONLY a neutral no-op
 * implementation of these hooks (g_vg_ext_null.c): every hook does
 * nothing, connect is always accepted and every entity stays visible.
 *
 * An optional, separately maintained add-on (for example an
 * anti-cheat provider) can supply its OWN implementation of this same
 * ABI by building the mod with a different extension source selected
 * at configure time (see cmake/ETLBuildMod.cmake, VG_EXTENSION_DIR /
 * VG_EXTENSION_SOURCE). Such an add-on is NEVER part of this GPL tree:
 * the tree only defines the boundary and the no-op default. This keeps
 * the call sites one-liners and makes "where does the extension see X"
 * greppable, exactly as the previous host layer did, but without any
 * dependency on — or reference to — a specific provider.
 *
 * Requires g_local.h to be included first (gentity_t, usercmd_t,
 * meansOfDeath_t, hitRegion_t, vec3_t, qboolean ...). All functions run
 * on the main game thread.
 */

#ifndef VANGUARD_GAME_G_VG_EXT_H
#define VANGUARD_GAME_G_VG_EXT_H

/* G_InitGame startup banner. The no-op provider prints a neutral
 * banner (mod name + version, website, cup/fun mode; since
 * v0.25.0-dev2); an add-on replaces it with its own. Called right
 * before VG_Ext_Init so the banner precedes runtime init in the log. */
void VG_Ext_PrintStartupBanner(void);

/* G_InitGame, after the startup banner. Brings the extension up for the
 * new map. restart is non-zero on a map_restart. */
void VG_Ext_Init(int levelTime, int restart);

/* G_ShutdownGame. Tears the extension down. Idempotent. Runs before
 * games.log is closed so any shutdown log lines still reach the file. */
void VG_Ext_Shutdown(int restart);

/* G_RunFrame, after level.time was advanced. Per-frame tick. */
void VG_Ext_Frame(int levelTime);

/* BeginIntermission: the round is over. */
void VG_Ext_RoundEnd(void);

/* ClientThink, for every received usercmd, before antiwarp queueing,
 * the serverTime clamp and Pmove — i.e. exactly what the client sent.
 * Hot path; the no-op provider returns immediately. */
void VG_Ext_Usercmd(gentity_t *ent, const usercmd_t *ucmd);

/* ClientConnect, right after VG_Ext_ClientSessionStart and before any
 * visible effect. Returns NULL to accept the client, or the rejection
 * text the engine shows the client (for example a ban message). char *,
 * not const, because ClientConnect returns char *. The no-op provider
 * always returns NULL (accept). */
char *VG_Ext_ClientConnect(int clientNum, const char *userinfo, qboolean firstTime,
                           qboolean isBot);

/* ClientConnect, after every engine/mod rejection test. Starts or keeps
 * the per-player extension session; firstTime as in ClientConnect. */
void VG_Ext_ClientSessionStart(int clientNum, qboolean firstTime, qboolean isBot);

/* End of ClientBegin (also re-entered on team and map changes). */
void VG_Ext_ClientBegin(int clientNum);

/* ClientUserinfoChanged, after validation, before the configstring is
 * written. userinfo is the validated string (contains the IP). */
void VG_Ext_ClientUserinfoChanged(int clientNum, const char *userinfo);

/* Start of ClientDisconnect. */
void VG_Ext_ClientDisconnect(int clientNum);

/* ClientCommand, argv[0] only, before the mod dispatches the command.
 * Observational: cannot block it. */
void VG_Ext_ClientCommand(int clientNum, const char *cmd);

/* FireWeapon, right before the weapon's fire function runs. muzzle is
 * the trace start computed by CalcMuzzlePoints. */
void VG_Ext_WeaponFire(gentity_t *ent, const vec3_t muzzle);

/* G_DamageExt, after hit-region classification and before antilag
 * restores the target position. hr is HR_NUM_HITREGIONS when the hit
 * was not classified (splash, world damage, ...). */
void VG_Ext_Damage(gentity_t *targ, gentity_t *attacker, meansOfDeath_t mod, int damage,
                   hitRegion_t hr);

/* ConsoleCommand, after the mod's own command table found nothing.
 * qtrue if the extension handled the command (so it may add its own
 * server-console commands but never shadow a mod command). The no-op
 * provider always returns qfalse. */
qboolean VG_Ext_ConsoleCommand(const char *cmd);

/* G_SnapshotCallbackExt. qfalse = do not send entityNum to clientNum.
 * The no-op provider always returns qtrue (entity stays visible). */
qboolean VG_Ext_SnapshotFilter(int entityNum, int clientNum);

/* Runtime status line, printed on demand (for example by an
 * add-on's own status command). The no-op provider prints nothing. */
void VG_Ext_PrintStatus(void);

#endif /* VANGUARD_GAME_G_VG_EXT_H */
