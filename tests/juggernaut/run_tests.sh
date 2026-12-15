#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 wahke
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free rules of the game mode
# Juggernaut (src/game/bg_vg_juggernaut.c): the settings table and its
# clamps, the weapon word, the buff arithmetic (tougher skin, harder
# hits, speed, score-per-second, win score, the clock-end winner) and the
# "vgj" configstring round-trip.
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# qagame and cgame compile the same file as C90. Needs only cc; set
# CC="cc -m32" for the 32-bit check.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# CC may carry flags ("cc -m32"): split it on purpose.
# shellcheck disable=SC2086
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/juggernaut/test_vg_juggernaut.c" \
	"${ROOT}/src/game/bg_vg_juggernaut.c" \
	-o "${WORK}/test_vg_juggernaut"
"${WORK}/test_vg_juggernaut"
