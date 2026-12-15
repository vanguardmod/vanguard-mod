#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free layout rule of the shared
# game-mode HUD (src/cgame/cg_vg_mode_core.c): centred mode texts move
# out from under the expanded command map, and stay exactly where they
# were whenever the map is closed or not in the way.
#
# Why its own directory: tests/modes/ pins the game-mode framework rules
# (src/game/bg_vg_mode.c, shared by qagame and cgame); this one pins a
# cgame-only HUD helper, built without the game headers.
#
# Built as C90 with -pedantic -Werror like the other core tests (cgame
# compiles the file as C90). Needs only cc (+ libm for the test's
# fabs). CC may carry flags, e.g. CC="cc -m32" for the 32-bit run CI
# does when a 32-bit toolchain is present.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/cgame" \
	"${ROOT}/tests/modes_cg/test_cg_vg_mode.c" "${ROOT}/src/cgame/cg_vg_mode_core.c" \
	-o "${WORK}/test_cg_vg_mode" -lm
"${WORK}/test_cg_vg_mode"
