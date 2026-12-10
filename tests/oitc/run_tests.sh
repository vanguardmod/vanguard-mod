#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free rules of the game mode One in
# the Chamber (src/game/bg_vg_oitc.c, v0.22.0): the settings table and
# its clamps, the pistol word, the bullet refund, the one-hit rule
# (headshot-only, one-hit knife), the round-clock winner, the "vgo"
# configstring, the shared bot weapon rule it uses (vg_Mode_BotWeapon,
# src/game/bg_vg_mode.c) and a full round driven through Last Man
# Standing's round machine (src/game/bg_vg_lms.c), which the mode reuses
# instead of copying it.
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# qagame and cgame compile the same files as C90. Needs only cc; set
# CC="cc -m32" for the 32-bit check.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# CC may carry flags ("cc -m32"): split it on purpose.
# shellcheck disable=SC2086
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/oitc/test_vg_oitc.c" "${ROOT}/src/game/bg_vg_oitc.c" \
	"${ROOT}/src/game/bg_vg_lms.c" "${ROOT}/src/game/bg_vg_mode.c" \
	-o "${WORK}/test_vg_oitc"
"${WORK}/test_vg_oitc"
