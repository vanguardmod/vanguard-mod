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
 * g_vg_luacore.h — the game-free half of the VanguardMod Lua binding
 * (v0.21.0, docs/LUA.md): the parts that only need the Lua C API, not
 * the game. qagame's glue (g_vg_lua.c) builds the vg.* library on top.
 *
 * Why split it out
 * ----------------
 * The owner asked for unit tests of the C binding layer. g_vg_lua.c
 * cannot be linked without the whole game, but the risky pieces of a
 * binding are game-free: the protected call with the instruction
 * budget (a script with an endless loop must not hang the server), the
 * reading of the vg.mode.register{...} table (every field checked,
 * clear errors), the "string or {en=, de=}" text arguments, and the
 * Lua-side helpers (vg.tr, vg.i18n). tests/lua/run_tests.sh compiles
 * this file together with the bundled Lua (vendor/lua) and drives it
 * with real Lua code.
 *
 * The file is a "g_" file (qagame only): cgame and ui have no Lua.
 * Everything is inside FEATURE_LUA like g_lua.c, so a build without
 * Lua compiles it to nothing.
 */

#ifndef VANGUARD_GAME_G_VG_LUACORE_H
#define VANGUARD_GAME_G_VG_LUACORE_H

#ifdef FEATURE_LUA

#ifdef BUNDLED_LUA
#    include "lua.h"
#    include "lauxlib.h"
#    include "lualib.h"
#else
#    include <lua.h>
#    include <lauxlib.h>
#    include <lualib.h>
#endif
#ifdef FEATURE_LUAJIT
/* Same as g_lua.c: the 5.2+ helpers LuaJIT lacks. Only for LuaJIT, the
 * header would clash with the real functions of Lua 5.4. */
#    include "luajit_compat.h"
/* LuaJIT 2.1 has no lua_absindex; the 5.2 definition. */
#    ifndef lua_absindex
#        define lua_absindex(L, i) (((i) > 0 || (i) <= LUA_REGISTRYINDEX) ? (i) : lua_gettop(L) + (i) + 1)
#    endif
#endif
#include "bg_vg_luamode.h"

/** Lua instructions one callback may run before it is stopped with an
 *  error. 5 million is about 50 ms on a slow server CPU (PUC Lua 5.4)
 *  - far more than any sane frame callback needs, far less than a
 *  frozen server. */
#define VG_LUACORE_BUDGET      5000000L

/** The count hook fires every this many instructions. */
#define VG_LUACORE_HOOK_STEP   1000

/** Longest error message kept for the log (the console gets the
 *  traceback in full). */
#define VG_LUACORE_ERR_MAX     512

/* Spawn rules of a Lua mode (register field respawn = "..."). */
#define VG_LUA_RESPAWN_STOCK    0   /* stock reinforcement waves              */
#define VG_LUA_RESPAWN_INSTANT  1   /* dead players come back at once         */
#define VG_LUA_RESPAWN_ROUND    2   /* no respawn while a round runs          */

/** Longest title / description (each language) incl. the terminator. */
#define VG_LUA_TITLE_MAX       64

/** One cvar a mode declares in cvars = {...}. */
typedef struct
{
	char name[VG_LM_CVAR_MAX];
	char def[64];
} vg_lua_cvar_t;

/**
 * @brief What vg.mode.register{...} said, checked and clamped. The
 *        callbacks are not copied: the glue keeps a reference to the
 *        script's table and looks them up by name at call time (so a
 *        script may replace a callback later, and a missing callback
 *        costs nothing).
 */
typedef struct
{
	char          name[24];                    /* vg_mode word, [a-z0-9-]      */
	char          titleEn[VG_LUA_TITLE_MAX];   /* display name, English        */
	char          titleDe[VG_LUA_TITLE_MAX];   /* display name, German ("" = en) */
	int           rounds;                      /* round limit, 0 = none        */
	int           roundTime;                   /* seconds, 0 = open            */
	int           prepTime;                    /* seconds of countdown         */
	int           endTime;                     /* seconds of winner banner     */
	int           minPlayers;                  /* players needed for a round   */
	int           respawn;                     /* VG_LUA_RESPAWN_*             */
	int           ownHud;                      /* 1 = no shared HUD line       */
	int           freeForAll;                  /* 1 = team mates are rivals    */
	int           noLms;                       /* 1 = refuses the LMS gametype */
	int           blocksObjective;             /* 1 = objectives do not end the map */
	int           roundRespawn;                /* 1 = everybody gets a fresh spawn at round start */
	int           numCvars;
	vg_lua_cvar_t cvars[VG_LM_MAX_CVARS];
} vg_lua_spec_t;

/**
 * @brief Call the function below nargs arguments on the stack in
 *        protected mode with a traceback handler and an instruction
 *        budget (VG_LUACORE_BUDGET when budget <= 0). Nested calls (a
 *        callback that triggers another callback) keep their own
 *        budget and restore the outer one.
 * @param err receives the error message (first line plus traceback,
 *            cut to errSize) when the call failed; "" on success
 * @return 1 on success (nresults values are on the stack), 0 on error
 *         (nothing left on the stack)
 */
int vg_LuaCore_PCall(lua_State *L, int nargs, int nresults, long budget, char *err, int errSize);

/**
 * @brief Read a text argument: a string (or number) is English only; a
 *        table {en = "...", de = "..."} (or {"english", "german"})
 *        gives both. Missing / non-string parts become "".
 * @return 1 when idx holds a usable text, 0 otherwise (nil, boolean,
 *         function, a table without en)
 */
int vg_LuaCore_Text(lua_State *L, int idx, char *en, int enSize, char *de, int deSize);

/**
 * @brief Check and copy the table at idx (the argument of
 *        vg.mode.register) into spec. Unknown fields are ignored (a
 *        newer script on an older server still loads), wrong types and
 *        out-of-range values are errors, so a typo does not silently
 *        give a different mode.
 * @return 1 on success; 0 with a message in err
 */
int vg_LuaCore_ReadSpec(lua_State *L, int idx, vg_lua_spec_t *spec, char *err, int errSize);

/**
 * @brief Run the Lua part of the library on the vg table at idx: vg.tr
 *        and vg.i18n (the translation table), written in Lua because
 *        string.format and table handling are simplest there.
 * @return 1 on success, 0 if the built-in chunk failed (never expected)
 */
int vg_LuaCore_OpenPrelude(lua_State *L, int idx);

#endif /* FEATURE_LUA */

#endif /* VANGUARD_GAME_G_VG_LUACORE_H */
