#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free rules of the game mode
# Blueprint (src/game/bg_vg_blueprint.c): the settings table and its
# clamps, costs / build times / stage names for S = 2..8, the Foundry
# meter (capture, flip, contested, decay) and production (tick, cap,
# catch-up) at 20 and 40 Hz, the pickup round robin, build progress with
# 1-3 engineers and supply, the drift-free charge share, the sabotage
# matrix, tiebreak / overtime / map end, kill drops, the "vgbp 1" layout
# parser / writer / hash, the "vgb" configstring (64 carriers, garbage),
# the "vgbps" score command, the integer bounds at the worst case of the
# ranges, the mode's registry entry (src/game/bg_vg_mode.c) and the four
# shipped layouts (etmain/blueprint/<map>.vgbp: valid, canonical, the
# straight-line part of the in-game check).
#
# Every test_*.c in this directory is built and run (the bot answers of
# the Omni-bot work package add their own file next to this one).
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# qagame and cgame compile the same files as C90. Needs only cc; set
# CC="cc -m32" for the 32-bit check.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

for t in "${ROOT}"/tests/blueprint/test_*.c; do
	name="$(basename "${t}" .c)"
	# CC may carry flags ("cc -m32"): split it on purpose.
	# shellcheck disable=SC2086
	${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
		"${t}" "${ROOT}/src/game/bg_vg_blueprint.c" "${ROOT}/src/game/bg_vg_mode.c" \
		-o "${WORK}/${name}"
	# The repository root as argv[1]: the shipped-layout test reads
	# etmain/blueprint/*.vgbp from it (the other tests ignore it).
	"${WORK}/${name}" "${ROOT}"
done
