#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit tests of the VanguardMod Lua API (v0.21.0,
# docs/LUA.md):
#   1. test_vg_luamode: the SDK-free rules of Lua game modes
#      (src/game/bg_vg_luamode.c: round state machine, text / log / cvar
#      checks, on_think guard). C90 with -pedantic -Werror like the
#      other core tests, because qagame and cgame compile the same file.
#   2. test_vg_luacore: the game-free half of the Lua binding
#      (src/game/g_vg_luacore.c: protected call with instruction budget,
#      text arguments, vg.mode.register table check, vg.tr / vg.i18n)
#      driven with the real bundled Lua 5.4 (vendor/lua), plus the
#      shipped scripts in etmain/lua/modes/ (lua/modes/ in the mod pk3):
#      they compile and register a valid mode. Lua itself is built with
#      its own flags (C99); our files with -Wall -Wextra -Werror.
# Needs only cc and libm.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/lua/test_vg_luamode.c" "${ROOT}/src/game/bg_vg_luamode.c" \
	-o "${WORK}/test_vg_luamode"
"${WORK}/test_vg_luamode"

# The bundled Lua, without the stand-alone interpreter / compiler.
LUA_SRC=()
for f in "${ROOT}"/vendor/lua/src/*.c; do
	case "$(basename "${f}")" in
		lua.c | luac.c) ;;
		*) LUA_SRC+=("${f}") ;;
	esac
done
mkdir -p "${WORK}/lua"
for f in "${LUA_SRC[@]}"; do
	"${CC}" -std=gnu99 -O1 -w -DLUA_USE_LINUX -c "${f}" -o "${WORK}/lua/$(basename "${f}" .c).o"
done

"${CC}" -std=gnu99 -Wall -Wextra -Werror -DFEATURE_LUA -DBUNDLED_LUA \
	-I"${ROOT}/src/game" -I"${ROOT}/vendor/lua/src" \
	"${ROOT}/tests/lua/test_vg_luacore.c" "${ROOT}/src/game/g_vg_luacore.c" \
	"${ROOT}/src/game/bg_vg_luamode.c" "${ROOT}/src/game/bg_vg_mode.c" \
	"${WORK}"/lua/*.o -lm -ldl -o "${WORK}/test_vg_luacore"
"${WORK}/test_vg_luacore" "${ROOT}"
