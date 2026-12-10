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
 * g_vg_lua.h — the VanguardMod Lua API (v0.21.0): the "vg" table every
 * Lua script gets next to ETLegacy's "et" table, and game modes
 * written in Lua (vg.mode.register). Reference for script authors:
 * docs/LUA.md and the manual chapter "Lua scripting".
 *
 * How it plugs in
 * ---------------
 *   - g_lua.c (ETLegacy's Lua API, kept intact) calls the vg_Lua_*
 *     functions below at a handful of points: when a VM starts (open
 *     the vg library), before a VM stops (drop its modes and timers),
 *     every frame, on spawn / begin / client command, at shutdown.
 *   - g_vg_mode.c (the game-mode framework) lists the registered Lua
 *     modes after the built-in ones through vg_LuaMode_Count/Get, so
 *     vg_mode, !mode, "callvote mode", the shared HUD and the VG_Mode
 *     log line treat them like any other mode.
 *
 * Without FEATURE_LUA everything here is a no-op macro, so the
 * framework needs no #ifdef of its own.
 */

#ifndef VANGUARD_GAME_G_VG_LUA_H
#define VANGUARD_GAME_G_VG_LUA_H

#include "g_vg_mode.h"

#ifdef FEATURE_LUA

struct lua_State;

/** @brief Number of registered Lua modes (registry order after the built-ins). */
int vg_LuaMode_Count(void);

/** @brief Registered Lua mode i (0-based), NULL out of range. */
const vg_mode_def_t *vg_LuaMode_Get(int i);

/**
 * @brief G_LuaStartVM, after the et library: create the vg table in the
 *        new VM (global "vg") and remember which VM it belongs to. vm is
 *        the lua_vm_t (void * so this header needs no Lua headers).
 */
void vg_Lua_OpenLib(struct lua_State *L, void *vm);

/**
 * @brief G_LuaStopVM, while the VM still runs: stop a mode of this VM
 *        that is running (on_end, teams and loadouts back), unregister
 *        its modes, drop its timers and HUD lines.
 */
void vg_Lua_VMStopping(void *vm);

/** @brief G_LuaInit start: a new map (or lua_restart) loads scripts. */
void vg_Lua_InitGame(void);

/** @brief G_LuaHook_ShutdownGame: the map ends, nothing may move players any more. */
void vg_Lua_ShutdownGame(void);

/** @brief G_LuaHook_RunFrame: timers, HUD lines, disabling failed modes. */
void vg_Lua_RunFrame(int levelTime);

/** @brief G_LuaHook_ClientSpawn: on_spawn of the running Lua mode. */
void vg_Lua_ClientSpawn(int clientNum, int revived);

/** @brief G_LuaHook_ClientBegin: resend the HUD lines to this player. */
void vg_Lua_ClientBegin(int clientNum);

/**
 * @brief G_LuaHook_ClientCommand: "vgml_sync" (cgame restarted, e.g.
 *        vid_restart: send the HUD lines again). 1 = handled.
 */
int vg_Lua_ClientCommand(int clientNum, const char *cmd);

#else /* !FEATURE_LUA */

#define vg_LuaMode_Count()   0
#define vg_LuaMode_Get(i)    ((const vg_mode_def_t *)0)

#endif /* FEATURE_LUA */

#endif /* VANGUARD_GAME_G_VG_LUA_H */
