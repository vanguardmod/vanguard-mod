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
 * g_vg_luacore.c — game-free half of the VanguardMod Lua binding, see
 * g_vg_luacore.h for the why. Only the Lua C API, <string.h> and
 * <stdio.h>; unit test: tests/lua (test_vg_luacore.c).
 */

#ifdef FEATURE_LUA

#include <string.h>
#include <stdio.h>

#include "g_vg_luacore.h"
#include "bg_vg_mode.h"   /* vg_Mode_NormName: the same name rule as every mode */

/* ------------------------------------------------------------------ */
/* Protected call with an instruction budget                          */
/* ------------------------------------------------------------------ */

/* Instructions left for the running protected call. One counter is
 * enough: qagame is single-threaded and a nested call saves / restores
 * the outer value (vg_LuaCore_PCall). */
static long s_vgLuaBudgetLeft;

/**
 * @brief Count hook: stop the script once its budget is used up. Why a
 *        count hook and not a wall clock: the count is deterministic
 *        (the same script fails the same way on every server, so an
 *        author can reproduce it), and it needs no time call every
 *        thousand instructions.
 */
static void vg_LuaCore_Hook(lua_State *L, lua_Debug *ar)
{
	(void)ar;
	s_vgLuaBudgetLeft -= VG_LUACORE_HOOK_STEP;
	if (s_vgLuaBudgetLeft <= 0)
	{
		/* From now on the hook fires on EVERY instruction and the budget
		 * stays <= 0: a script that catches this error with its own
		 * pcall inside a loop (while true do pcall(f) end) would
		 * otherwise only ever be hit inside f, where it is caught; now
		 * the very next instruction of the loop raises it again,
		 * outside its pcall. vg_LuaCore_PCall restores the hook. */
		lua_sethook(L, vg_LuaCore_Hook, LUA_MASKCOUNT, 1);
		luaL_error(L, "VanguardMod: instruction budget of the callback used up (endless loop?)");
	}
}

/** Message handler: the error plus a traceback (where in the script). */
static int vg_LuaCore_Traceback(lua_State *L)
{
	const char *msg = lua_tostring(L, 1);

	if (!msg)
	{
		/* error({...}) or error(nil): still say something useful. */
		msg = lua_pushfstring(L, "(error object is a %s value)", luaL_typename(L, 1));
	}
	luaL_traceback(L, L, msg, 1);
	return 1;
}

int vg_LuaCore_PCall(lua_State *L, int nargs, int nresults, long budget, char *err, int errSize)
{
	lua_Hook   oldHook  = lua_gethook(L);
	int        oldMask  = lua_gethookmask(L);
	int        oldCount = lua_gethookcount(L);
	long       oldLeft  = s_vgLuaBudgetLeft;
	int        base     = lua_gettop(L) - nargs;   /* the function */
	int        rc;
	const char *msg;

	if (err && errSize > 0)
	{
		err[0] = '\0';
	}
	lua_pushcfunction(L, vg_LuaCore_Traceback);
	lua_insert(L, base);

	s_vgLuaBudgetLeft = budget > 0 ? budget : VG_LUACORE_BUDGET;
	lua_sethook(L, vg_LuaCore_Hook, LUA_MASKCOUNT, VG_LUACORE_HOOK_STEP);
	rc = lua_pcall(L, nargs, nresults, base);
	/* Restore whatever was there (a debugger hook, or the outer call's
	 * budget hook when this one was nested). */
	lua_sethook(L, oldHook, oldMask, oldCount);
	s_vgLuaBudgetLeft = oldLeft;

	lua_remove(L, base);   /* the message handler */
	if (rc == LUA_OK)
	{
		return 1;
	}
	msg = lua_tostring(L, -1);
	if (err && errSize > 0)
	{
		snprintf(err, (size_t)errSize, "%s", msg ? msg : "(unknown error)");
	}
	lua_pop(L, 1);
	return 0;
}

/* ------------------------------------------------------------------ */
/* Texts                                                              */
/* ------------------------------------------------------------------ */

/** Copy the string field (or array slot) of the table at idx, "" if none. */
static void vg_LuaCore_TextPart(lua_State *L, int idx, const char *key, int slot, char *out, int size)
{
	out[0] = '\0';
	lua_getfield(L, idx, key);
	if (lua_isnil(L, -1))
	{
		lua_pop(L, 1);
		lua_rawgeti(L, idx, slot);
	}
	if (lua_type(L, -1) == LUA_TSTRING || lua_type(L, -1) == LUA_TNUMBER)
	{
		snprintf(out, (size_t)size, "%s", lua_tostring(L, -1));
	}
	lua_pop(L, 1);
}

int vg_LuaCore_Text(lua_State *L, int idx, char *en, int enSize, char *de, int deSize)
{
	en[0] = '\0';
	de[0] = '\0';
	idx   = lua_absindex(L, idx);
	switch (lua_type(L, idx))
	{
	case LUA_TSTRING:
	case LUA_TNUMBER:
		snprintf(en, (size_t)enSize, "%s", lua_tostring(L, idx));
		return 1;
	case LUA_TTABLE:
		vg_LuaCore_TextPart(L, idx, "en", 1, en, enSize);
		vg_LuaCore_TextPart(L, idx, "de", 2, de, deSize);
		return en[0] != '\0';
	default:
		return 0;
	}
}

/* ------------------------------------------------------------------ */
/* vg.mode.register{...}                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief An optional whole number field in [lo, hi]; *out keeps its
 *        default when the field is nil.
 * @return 1 ok, 0 error (message in err)
 */
static int vg_LuaCore_IntField(lua_State *L, int idx, const char *key, int lo, int hi, int *out, char *err, int errSize)
{
	lua_Number n;
	int        ok = 1;

	lua_getfield(L, idx, key);
	if (!lua_isnil(L, -1))
	{
		if (lua_type(L, -1) != LUA_TNUMBER)
		{
			snprintf(err, (size_t)errSize, "field '%s' must be a number", key);
			ok = 0;
		}
		else
		{
			n = lua_tonumber(L, -1);
			if (n != (lua_Number)(long)n || n < lo || n > hi)
			{
				snprintf(err, (size_t)errSize, "field '%s' must be a whole number from %d to %d", key, lo, hi);
				ok = 0;
			}
			else
			{
				*out = (int)n;
			}
		}
	}
	lua_pop(L, 1);
	return ok;
}

/** An optional boolean field; *out keeps its default when nil. */
static int vg_LuaCore_BoolField(lua_State *L, int idx, const char *key, int *out, char *err, int errSize)
{
	int ok = 1;

	lua_getfield(L, idx, key);
	if (!lua_isnil(L, -1))
	{
		if (lua_type(L, -1) != LUA_TBOOLEAN)
		{
			snprintf(err, (size_t)errSize, "field '%s' must be true or false", key);
			ok = 0;
		}
		else
		{
			*out = lua_toboolean(L, -1);
		}
	}
	lua_pop(L, 1);
	return ok;
}

/** One cvar entry: the table {name = ..., default = ...} at the stack top. */
static int vg_LuaCore_CvarEntry(lua_State *L, vg_lua_spec_t *s, const char *name, char *err, int errSize)
{
	int i;

	if (s->numCvars >= VG_LM_MAX_CVARS)
	{
		snprintf(err, (size_t)errSize, "at most %d cvars per mode", VG_LM_MAX_CVARS);
		return 0;
	}
	if (!name || !vg_LM_CvarNameOk(name))
	{
		snprintf(err, (size_t)errSize, "cvar '%s' must be named %s<a-z0-9_> (lower case, at most %d characters)",
		         name ? name : "?", VG_LM_CVAR_PREFIX, VG_LM_CVAR_MAX - 1);
		return 0;
	}
	for (i = 0; i < s->numCvars; i++)
	{
		if (!strcmp(s->cvars[i].name, name))
		{
			snprintf(err, (size_t)errSize, "cvar '%s' is declared twice", name);
			return 0;
		}
	}
	snprintf(s->cvars[s->numCvars].name, sizeof(s->cvars[0].name), "%s", name);
	s->cvars[s->numCvars].def[0] = '\0';
	if (lua_type(L, -1) == LUA_TSTRING || lua_type(L, -1) == LUA_TNUMBER)
	{
		snprintf(s->cvars[s->numCvars].def, sizeof(s->cvars[0].def), "%s", lua_tostring(L, -1));
	}
	else if (lua_type(L, -1) == LUA_TBOOLEAN)
	{
		snprintf(s->cvars[s->numCvars].def, sizeof(s->cvars[0].def), "%d", lua_toboolean(L, -1));
	}
	else
	{
		snprintf(err, (size_t)errSize, "cvar '%s' needs a default value (string or number)", name);
		return 0;
	}
	s->numCvars++;
	return 1;
}

/**
 * @brief cvars = { vg_lua_x = "3", ... } or cvars = { {name = "vg_lua_x",
 *        default = "3"}, ... } (the second keeps the order of the list
 *        for vg_status).
 */
static int vg_LuaCore_Cvars(lua_State *L, int idx, vg_lua_spec_t *s, char *err, int errSize)
{
	int t, ok = 1;

	lua_getfield(L, idx, "cvars");
	if (lua_isnil(L, -1))
	{
		lua_pop(L, 1);
		return 1;
	}
	if (!lua_istable(L, -1))
	{
		lua_pop(L, 1);
		snprintf(err, (size_t)errSize, "field 'cvars' must be a table");
		return 0;
	}
	t = lua_gettop(L);
	lua_pushnil(L);
	while (ok && lua_next(L, t))
	{
		if (lua_type(L, -2) == LUA_TSTRING)
		{
			/* name = default */
			ok = vg_LuaCore_CvarEntry(L, s, lua_tostring(L, -2), err, errSize);
		}
		else if (lua_istable(L, -1))
		{
			/* { name = ..., default = ... } */
			char name[VG_LM_CVAR_MAX + 8];

			name[0] = '\0';
			lua_getfield(L, -1, "name");
			if (lua_type(L, -1) == LUA_TSTRING)
			{
				snprintf(name, sizeof(name), "%s", lua_tostring(L, -1));
			}
			lua_pop(L, 1);
			lua_getfield(L, -1, "default");
			ok = vg_LuaCore_CvarEntry(L, s, name[0] ? name : NULL, err, errSize);
			lua_pop(L, 1);
		}
		else
		{
			snprintf(err, (size_t)errSize, "every entry of 'cvars' must be name = default or {name = ..., default = ...}");
			ok = 0;
		}
		lua_pop(L, 1);   /* the value, keep the key for lua_next */
	}
	if (!ok)
	{
		lua_settop(L, t - 1);
		return 0;
	}
	lua_pop(L, 1);   /* the cvars table */
	return 1;
}

int vg_LuaCore_ReadSpec(lua_State *L, int idx, vg_lua_spec_t *s, char *err, int errSize)
{
	char       norm[VG_MODE_NAME_MAX];
	char       word[16];
	const char *str;
	int        top = lua_gettop(L);

	memset(s, 0, sizeof(*s));
	err[0] = '\0';
	idx    = lua_absindex(L, idx);
	/* Defaults: a round mode that the script ends itself (no clock), a
	 * short countdown and banner, two players, stock respawns, and the
	 * objectives do not end the map (the mode decides). */
	s->prepTime        = 10;
	s->endTime         = 5;
	s->minPlayers      = 2;
	s->respawn         = VG_LUA_RESPAWN_STOCK;
	s->blocksObjective = 1;
	s->roundRespawn    = 1;

	if (!lua_istable(L, idx))
	{
		snprintf(err, (size_t)errSize, "vg.mode.register needs a table");
		return 0;
	}

	/* name: the vg_mode word. The same rule as every built-in mode
	 * (bg_vg_mode.c), so it is safe in log lines and configstrings. */
	lua_getfield(L, idx, "name");
	str = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : NULL;
	if (!str || vg_Mode_NormName(str, norm, sizeof(norm)) != VG_MODE_NAME_OK || strcmp(str, norm))
	{
		snprintf(err, (size_t)errSize, "field 'name' must be a mode name: lower case a-z, 0-9 and '-', at most %d characters, "
		         "not none/off/normal/0", VG_MODE_NAME_MAX - 1);
		lua_settop(L, top);
		return 0;
	}
	snprintf(s->name, sizeof(s->name), "%s", norm);
	lua_pop(L, 1);

	/* title: string or {en=, de=}; the name when missing. */
	lua_getfield(L, idx, "title");
	if (!lua_isnil(L, -1) && !vg_LuaCore_Text(L, -1, s->titleEn, sizeof(s->titleEn), s->titleDe, sizeof(s->titleDe)))
	{
		snprintf(err, (size_t)errSize, "field 'title' must be a text (string or {en = ..., de = ...})");
		lua_settop(L, top);
		return 0;
	}
	lua_pop(L, 1);
	if (!s->titleEn[0])
	{
		snprintf(s->titleEn, sizeof(s->titleEn), "%s", s->name);
	}

	if (!vg_LuaCore_IntField(L, idx, "rounds", 0, 999, &s->rounds, err, errSize)
	    || !vg_LuaCore_IntField(L, idx, "round_time", 0, 86400, &s->roundTime, err, errSize)
	    || !vg_LuaCore_IntField(L, idx, "prep_time", 0, 600, &s->prepTime, err, errSize)
	    || !vg_LuaCore_IntField(L, idx, "end_time", 0, 120, &s->endTime, err, errSize)
	    || !vg_LuaCore_IntField(L, idx, "min_players", 1, 64, &s->minPlayers, err, errSize)
	    || !vg_LuaCore_BoolField(L, idx, "own_hud", &s->ownHud, err, errSize)
	    /* free_for_all (v0.22.0): VG_MODE_F_FFA for a Lua mode, so
	     * a script's free-for-all mode gets the same "team mates are
	     * rivals" treatment as the built-in One in the Chamber. */
	    || !vg_LuaCore_BoolField(L, idx, "free_for_all", &s->freeForAll, err, errSize)
	    || !vg_LuaCore_BoolField(L, idx, "no_lms", &s->noLms, err, errSize)
	    || !vg_LuaCore_BoolField(L, idx, "blocks_objective", &s->blocksObjective, err, errSize)
	    || !vg_LuaCore_BoolField(L, idx, "round_respawn", &s->roundRespawn, err, errSize))
	{
		lua_settop(L, top);
		return 0;
	}

	lua_getfield(L, idx, "respawn");
	if (!lua_isnil(L, -1))
	{
		str = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
		snprintf(word, sizeof(word), "%s", str);
		if (!strcmp(word, "stock"))
		{
			s->respawn = VG_LUA_RESPAWN_STOCK;
		}
		else if (!strcmp(word, "instant"))
		{
			s->respawn = VG_LUA_RESPAWN_INSTANT;
		}
		else if (!strcmp(word, "round"))
		{
			s->respawn = VG_LUA_RESPAWN_ROUND;
		}
		else
		{
			snprintf(err, (size_t)errSize, "field 'respawn' must be \"stock\", \"instant\" or \"round\"");
			lua_settop(L, top);
			return 0;
		}
	}
	lua_pop(L, 1);

	if (!vg_LuaCore_Cvars(L, idx, s, err, errSize))
	{
		lua_settop(L, top);
		return 0;
	}
	lua_settop(L, top);
	return 1;
}

/* ------------------------------------------------------------------ */
/* The Lua half: vg.tr and vg.i18n                                    */
/* ------------------------------------------------------------------ */

/*
 * Why in Lua: the translation table is a Lua table keyed by the English
 * text, and the formatting is string.format - both are one-liners here
 * and a page of C. The chunk gets the vg table as its argument and keeps
 * the translations in an upvalue, so a script cannot reach (or break)
 * another script's table: every VM runs its own copy.
 */
static const char s_vgLuaPrelude[] =
	"local vg = ...\n"
	"local T = {}\n"
	"vg.i18n = vg.i18n or {}\n"
	"function vg.i18n.add(t)\n"
	"  if type(t) ~= 'table' then error('vg.i18n.add: a table {[english] = german} expected', 2) end\n"
	"  for k, v in pairs(t) do\n"
	"    if type(k) ~= 'string' then error('vg.i18n.add: every key must be the English text', 2) end\n"
	"    if type(v) == 'string' then T[k] = { de = v }\n"
	"    elseif type(v) == 'table' and (v.de == nil or type(v.de) == 'string') then T[k] = { de = v.de, en = v.en }\n"
	"    else error('vg.i18n.add: the value of \"' .. k .. '\" must be the German text or {de = ...}', 2) end\n"
	"  end\n"
	"end\n"
	"function vg.i18n.get(key, lang)\n"
	"  local e = T[key]\n"
	"  if lang == 'de' and e and e.de then return e.de end\n"
	"  return (e and e.en) or key\n"
	"end\n"
	"function vg.tr(key, ...)\n"
	"  if type(key) ~= 'string' then error('vg.tr: the English text (a string) expected', 2) end\n"
	"  local e = T[key]\n"
	"  local ok, en = pcall(string.format, (e and e.en) or key, ...)\n"
	"  if not ok then error('vg.tr: ' .. tostring(en), 2) end\n"
	"  local de\n"
	"  if e and e.de then\n"
	"    local ok2, r = pcall(string.format, e.de, ...)\n"
	"    if not ok2 then error('vg.tr (German text of \"' .. key .. '\"): ' .. tostring(r), 2) end\n"
	"    de = r\n"
	"  end\n"
	"  return { en = en, de = de }\n"
	"end\n";

int vg_LuaCore_OpenPrelude(lua_State *L, int idx)
{
	char err[VG_LUACORE_ERR_MAX];

	idx = lua_absindex(L, idx);
	if (luaL_loadbuffer(L, s_vgLuaPrelude, sizeof(s_vgLuaPrelude) - 1, "=vanguardmod-prelude") != LUA_OK)
	{
		lua_pop(L, 1);
		return 0;
	}
	lua_pushvalue(L, idx);
	return vg_LuaCore_PCall(L, 1, 0, 0, err, sizeof(err));
}

#endif /* FEATURE_LUA */
