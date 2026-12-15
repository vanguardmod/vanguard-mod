#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free rules of the game mode Freeze
# Tag (src/game/bg_vg_freezetag.c): the settings table and its clamps,
# the integer thaw maths (one thawer, stacking, the thawmax cap, decay,
# the frame-time cap) at 20 and 40 Hz, the auto-thaw / sudden-death /
# hazard timing, the syringe rule, the overkill clamp, the HUD stat
# helpers, the win limit, the "vgf" configstring (64 slots, garbage),
# the mode's registry entry (src/game/bg_vg_mode.c) and full rounds
# driven through Last Man Standing's round machine (src/game/bg_vg_lms.c)
# with teams = 1 and only the standing players counted - the way the
# glue reuses it instead of copying it.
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
	"${ROOT}/tests/freezetag/test_vg_freezetag.c" "${ROOT}/src/game/bg_vg_freezetag.c" \
	"${ROOT}/src/game/bg_vg_lms.c" "${ROOT}/src/game/bg_vg_mode.c" \
	-o "${WORK}/test_vg_freezetag"
"${WORK}/test_vg_freezetag"
