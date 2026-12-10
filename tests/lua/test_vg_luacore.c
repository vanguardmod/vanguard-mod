/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * test_vg_luacore.c — unit test of the game-free half of the VanguardMod
 * Lua binding (src/game/g_vg_luacore.c, v0.21.0), driven with the real
 * bundled Lua (vendor/lua):
 *   - the protected call: errors come back with a traceback, endless
 *     loops are stopped by the instruction budget (also when the script
 *     catches the error itself), nested calls restore the outer hook;
 *   - text arguments: string, number, {en=, de=}, {"en", "de"};
 *   - vg.mode.register{...}: every field, defaults, ranges and errors;
 *   - vg.tr / vg.i18n (the Lua prelude);
 *   - the shipped scripts (etmain/lua/modes/, every .lua): they compile, load against
 *     a stub "et" and register a table that vg_LuaCore_ReadSpec accepts.
 * Usage: test_vg_luacore <repo root>
 */

#include <stdio.h>
#include <string.h>

#include "g_vg_luacore.h"
#include "bg_vg_mode.h"   /* vg_Mode_BuiltinDisplayName: built-in names are taken (v0.22.0) */

static int s_pass, s_fail;

static void check(int ok, const char *what)
{
	if (ok)
	{
		s_pass++;
	}
	else
	{
		s_fail++;
		printf("FAIL: %s\n", what);
	}
}

/** Run chunk src with the protected call; 1 = success. */
static int run(lua_State *L, const char *src, long budget, char *err, int errSize)
{
	if (luaL_loadstring(L, src) != LUA_OK)
	{
		snprintf(err, (size_t)errSize, "load: %s", lua_tostring(L, -1));
		lua_pop(L, 1);
		return 0;
	}
	return vg_LuaCore_PCall(L, 0, 0, budget, err, errSize);
}

/* A C function that makes a nested protected call (like a vg.* call
 * that triggers another callback). */
static int nested(lua_State *L)
{
	char err[256];
	int  ok;

	luaL_checktype(L, 1, LUA_TFUNCTION);
	lua_pushvalue(L, 1);
	ok = vg_LuaCore_PCall(L, 0, 0, 100000, err, sizeof(err));
	lua_pushboolean(L, ok);
	lua_pushstring(L, err);
	return 2;
}

static void test_pcall(void)
{
	lua_State *L = luaL_newstate();
	char      err[VG_LUACORE_ERR_MAX];
	int       top;

	luaL_openlibs(L);
	top = lua_gettop(L);
	check(run(L, "x = 1 + 1", 0, err, sizeof(err)) && !err[0], "pcall: success, no error text");
	check(lua_gettop(L) == top, "pcall: stack balanced on success");
	check(!run(L, "local t = nil; return t.x", 0, err, sizeof(err)), "pcall: runtime error fails");
	check(strstr(err, "attempt to index") && strstr(err, "stack traceback"), "pcall: message with traceback");
	check(lua_gettop(L) == top, "pcall: stack balanced on error");
	check(!run(L, "error({})", 0, err, sizeof(err)) && strstr(err, "table value"), "pcall: non-string error object");

	/* Endless loops. */
	check(!run(L, "while true do end", 200000, err, sizeof(err)) && strstr(err, "instruction budget"), "budget: endless loop stopped");
	check(!run(L, "while true do pcall(function() local x = 0 for i = 1, 1e12 do x = x + i end end) end", 200000, err, sizeof(err))
	      && strstr(err, "instruction budget"), "budget: a script catching the error is still stopped");
	check(run(L, "local x = 0 for i = 1, 10000 do x = x + i end", 0, err, sizeof(err)), "budget: normal work passes");
	check(lua_gethook(L) == NULL, "hook removed after the call");

	/* Nested: the inner call has its own budget, the outer one goes on. */
	lua_register(L, "nested", nested);
	check(run(L, "local ok, e = nested(function() while true do end end) "
	             "assert(not ok and e:find('instruction budget'), 'inner stopped') "
	             "local x = 0 for i = 1, 1000 do x = x + i end", 0, err, sizeof(err)), "nested: inner stopped, outer continues");
	check(lua_gethook(L) == NULL, "nested: hook removed afterwards");
	lua_close(L);
}

static void test_text(void)
{
	lua_State *L = luaL_newstate();
	char      en[64], de[64];

	luaL_openlibs(L);
	lua_pushstring(L, "hello");
	check(vg_LuaCore_Text(L, -1, en, sizeof(en), de, sizeof(de)) && !strcmp(en, "hello") && !de[0], "text: string");
	lua_pop(L, 1);
	lua_pushinteger(L, 42);
	check(vg_LuaCore_Text(L, -1, en, sizeof(en), de, sizeof(de)) && !strcmp(en, "42"), "text: number");
	lua_pop(L, 1);
	(void)luaL_dostring(L, "return { en = 'Round', de = 'Runde' }");
	check(vg_LuaCore_Text(L, -1, en, sizeof(en), de, sizeof(de)) && !strcmp(en, "Round") && !strcmp(de, "Runde"), "text: {en, de}");
	lua_pop(L, 1);
	(void)luaL_dostring(L, "return { 'Round', 'Runde' }");
	check(vg_LuaCore_Text(L, -1, en, sizeof(en), de, sizeof(de)) && !strcmp(en, "Round") && !strcmp(de, "Runde"), "text: {en, de} as list");
	lua_pop(L, 1);
	(void)luaL_dostring(L, "return { de = 'nur deutsch' }");
	check(!vg_LuaCore_Text(L, -1, en, sizeof(en), de, sizeof(de)), "text: table without en refused");
	lua_pop(L, 1);
	lua_pushnil(L);
	check(!vg_LuaCore_Text(L, -1, en, sizeof(en), de, sizeof(de)), "text: nil refused");
	lua_pop(L, 1);
	lua_pushboolean(L, 1);
	check(!vg_LuaCore_Text(L, -1, en, sizeof(en), de, sizeof(de)), "text: boolean refused");
	lua_pop(L, 1);
	lua_pushstring(L, "a very long text that does not fit");
	check(vg_LuaCore_Text(L, -1, en, 8, de, sizeof(de)) && !strcmp(en, "a very "), "text: cut to the buffer");
	lua_pop(L, 1);
	lua_close(L);
}

/** ReadSpec on the table the chunk returns. */
static int spec(lua_State *L, const char *src, vg_lua_spec_t *s, char *err, int errSize)
{
	int ok, top = lua_gettop(L);

	if (luaL_dostring(L, src) != LUA_OK)
	{
		snprintf(err, (size_t)errSize, "chunk: %s", lua_tostring(L, -1));
		lua_settop(L, top);
		return 0;
	}
	ok = vg_LuaCore_ReadSpec(L, -1, s, err, errSize);
	check(lua_gettop(L) == top + 1, "readspec: stack balanced");
	lua_settop(L, top);
	return ok;
}

static void test_spec(void)
{
	lua_State     *L = luaL_newstate();
	vg_lua_spec_t s;
	char          err[256];

	luaL_openlibs(L);
	check(spec(L, "return { name = 'hello' }", &s, err, sizeof(err)), "spec: minimal");
	check(!strcmp(s.name, "hello") && !strcmp(s.titleEn, "hello") && !s.titleDe[0], "spec: title defaults to the name");
	check(s.rounds == 0 && s.roundTime == 0 && s.prepTime == 10 && s.endTime == 5 && s.minPlayers == 2, "spec: default numbers");
	check(s.respawn == VG_LUA_RESPAWN_STOCK && s.blocksObjective == 1 && s.roundRespawn == 1 && !s.ownHud && !s.noLms
	      && !s.freeForAll, "spec: default flags");

	check(spec(L, "return { name = 'one-in', title = { en = 'One in', de = 'Eine' }, rounds = 5, round_time = 240,"
	              " prep_time = 0, end_time = 8, min_players = 1, respawn = 'instant', own_hud = true, no_lms = true,"
	              " free_for_all = true, blocks_objective = false, round_respawn = false, on_start = function() end, extra_field = 1 }",
	           &s, err, sizeof(err)), "spec: full");
	check(!strcmp(s.titleEn, "One in") && !strcmp(s.titleDe, "Eine") && s.rounds == 5 && s.roundTime == 240 && s.prepTime == 0
	      && s.endTime == 8 && s.minPlayers == 1 && s.respawn == VG_LUA_RESPAWN_INSTANT && s.ownHud && s.noLms
	      && s.freeForAll && !s.blocksObjective && !s.roundRespawn, "spec: full values");
	/* free_for_all is a boolean like own_hud (v0.22.0). */
	check(!spec(L, "return { name = 'x', free_for_all = 'yes' }", &s, err, sizeof(err)) && strstr(err, "true or false"),
	      "spec: free_for_all boolean type");

	check(!spec(L, "return 5", &s, err, sizeof(err)) && strstr(err, "needs a table"), "spec: not a table");
	check(!spec(L, "return {}", &s, err, sizeof(err)) && strstr(err, "'name'"), "spec: name missing");
	check(!spec(L, "return { name = 'Hello' }", &s, err, sizeof(err)), "spec: upper case name refused");
	check(!spec(L, "return { name = 'none' }", &s, err, sizeof(err)), "spec: reserved name refused");
	check(!spec(L, "return { name = 'a b' }", &s, err, sizeof(err)), "spec: blank refused");
	check(!spec(L, "return { name = 'abcdefghijklmnopqrstuvwxyz' }", &s, err, sizeof(err)), "spec: too long name refused");
	check(!spec(L, "return { name = 'x', title = true }", &s, err, sizeof(err)) && strstr(err, "'title'"), "spec: bad title");
	check(!spec(L, "return { name = 'x', rounds = 'five' }", &s, err, sizeof(err)) && strstr(err, "'rounds'"), "spec: rounds type");
	check(!spec(L, "return { name = 'x', rounds = 1.5 }", &s, err, sizeof(err)), "spec: fraction refused");
	check(!spec(L, "return { name = 'x', min_players = 0 }", &s, err, sizeof(err)) && strstr(err, "1 to 64"), "spec: range");
	check(!spec(L, "return { name = 'x', own_hud = 1 }", &s, err, sizeof(err)) && strstr(err, "true or false"), "spec: boolean type");
	check(!spec(L, "return { name = 'x', respawn = 'sometimes' }", &s, err, sizeof(err)) && strstr(err, "'respawn'"), "spec: respawn word");

	/* cvars, both forms. */
	check(spec(L, "return { name = 'x', cvars = { vg_lua_x_lives = 3, vg_lua_x_on = true } }", &s, err, sizeof(err))
	      && s.numCvars == 2, "spec: cvars as map");
	check(spec(L, "return { name = 'x', cvars = { { name = 'vg_lua_x_a', default = '1' }, { name = 'vg_lua_x_b', default = 'two' } } }",
	           &s, err, sizeof(err))
	      && s.numCvars == 2 && !strcmp(s.cvars[0].name, "vg_lua_x_a") && !strcmp(s.cvars[1].def, "two"), "spec: cvars as list, order kept");
	check(!spec(L, "return { name = 'x', cvars = { g_gravity = 10 } }", &s, err, sizeof(err)) && strstr(err, "vg_lua_"),
	      "spec: foreign cvar refused");
	check(!spec(L, "return { name = 'x', cvars = { { name = 'vg_lua_a', default = 1 }, { name = 'vg_lua_a', default = 2 } } }",
	            &s, err, sizeof(err)) && strstr(err, "twice"), "spec: duplicate cvar refused");
	check(!spec(L, "return { name = 'x', cvars = { { name = 'vg_lua_a' } } }", &s, err, sizeof(err)) && strstr(err, "default"),
	      "spec: cvar without default refused");
	check(!spec(L, "local c = {} for i = 1, 17 do c['vg_lua_c' .. i] = i end return { name = 'x', cvars = c }", &s, err, sizeof(err))
	      && strstr(err, "at most"), "spec: too many cvars refused");
	check(!spec(L, "return { name = 'x', cvars = 'vg_lua_a' }", &s, err, sizeof(err)) && strstr(err, "'cvars'"), "spec: cvars type");
	lua_close(L);
}

static void test_prelude(void)
{
	lua_State *L = luaL_newstate();
	char      err[VG_LUACORE_ERR_MAX];

	luaL_openlibs(L);
	lua_newtable(L);
	check(vg_LuaCore_OpenPrelude(L, -1), "prelude loads");
	lua_setglobal(L, "vg");
	check(run(L, "local t = vg.tr('Round %d', 3) assert(t.en == 'Round 3' and t.de == nil)", 0, err, sizeof(err)),
	      "tr: no translation -> English only");
	check(run(L, "vg.i18n.add{ ['Round %d'] = 'Runde %d', ['%s wins'] = { de = '%s gewinnt' } } "
	             "local t = vg.tr('Round %d', 3) assert(t.en == 'Round 3' and t.de == 'Runde 3') "
	             "t = vg.tr('%s wins', 'Bob') assert(t.de == 'Bob gewinnt') "
	             "assert(vg.i18n.get('Round %d', 'de') == 'Runde %d' and vg.i18n.get('Round %d', 'en') == 'Round %d') "
	             "assert(vg.i18n.get('unknown', 'de') == 'unknown')", 0, err, sizeof(err)), "tr: translations");
	check(!run(L, "vg.tr('%d', 'x')", 0, err, sizeof(err)) && strstr(err, "vg.tr"), "tr: format error reported");
	check(!run(L, "vg.i18n.add(5)", 0, err, sizeof(err)) && strstr(err, "vg.i18n.add"), "i18n.add: table required");
	check(!run(L, "vg.i18n.add{ [1] = 'x' }", 0, err, sizeof(err)) && strstr(err, "English text"), "i18n.add: string keys");
	check(!run(L, "vg.tr(nil)", 0, err, sizeof(err)), "tr: key required");
	lua_close(L);
}

/* vg.mode.register for the script test: check the table with ReadSpec. */
static int s_registered;
static int stub_register(lua_State *L)
{
	vg_lua_spec_t s;
	char          err[256];

	if (!vg_LuaCore_ReadSpec(L, 1, &s, err, sizeof(err)))
	{
		return luaL_error(L, "vg.mode.register: %s", err);
	}
	/* The real register (g_vg_lua.c) refuses a built-in name. A shipped
	 * example must never clash with one: example_oitc.lua had to move
	 * from "oitc" to "oitc-teams" when One in the Chamber became a
	 * built-in mode (v0.22.0); this pins it for the next built-in mode. */
	if (vg_Mode_BuiltinDisplayName(s.name))
	{
		return luaL_error(L, "vg.mode.register: a mode named '%s' exists already (built in)", s.name);
	}
	s_registered++;
	return 0;
}

/** Load a shipped script against stubs: vg (prelude + register) and et. */
static void test_script(const char *root, const char *file)
{
	lua_State *L = luaL_newstate();
	char      path[512], err[VG_LUACORE_ERR_MAX], what[600];
	int       ok;

	luaL_openlibs(L);
	lua_newtable(L);
	vg_LuaCore_OpenPrelude(L, -1);
	lua_newtable(L);
	lua_pushcfunction(L, stub_register);
	lua_setfield(L, -2, "register");
	lua_setfield(L, -2, "mode");
	lua_setglobal(L, "vg");
	/* et: every constant a number (the scripts only read et.WP_* /
	 * et.MOD_* at load time, if at all). */
	(void)luaL_dostring(L, "et = setmetatable({}, { __index = function() return 1 end })");

	s_registered = 0;
	snprintf(path, sizeof(path), "%s/%s", root, file);
	ok = luaL_loadfile(L, path) == LUA_OK;
	snprintf(what, sizeof(what), "script %s compiles", file);
	check(ok, what);
	if (ok)
	{
		ok = vg_LuaCore_PCall(L, 0, 0, 0, err, sizeof(err));
		snprintf(what, sizeof(what), "script %s loads and registers a valid mode (%s)", file, ok ? "ok" : err);
		check(ok && s_registered == 1, what);
	}
	else
	{
		printf("  %s\n", lua_tostring(L, -1));
	}
	lua_close(L);
}

int main(int argc, char **argv)
{
	const char *root = argc > 1 ? argv[1] : ".";

	test_pcall();
	test_text();
	test_spec();
	test_prelude();
	test_script(root, "etmain/lua/modes/hello_mode.lua");
	test_script(root, "etmain/lua/modes/example_oitc.lua");
	printf("lua binding core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
