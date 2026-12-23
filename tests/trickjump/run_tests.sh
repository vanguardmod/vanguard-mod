#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free Trickjump rules
# (src/game/bg_vg_trickjump.c): the settings table and its clamps, the
# zone file format and the course hash, the swept zone hit test, the
# timer maths (fraction of a move -> milliseconds, time formatting), the
# run state machine (armed, start, checkpoints in order, missed
# checkpoints, finish, cancel at the start), the /save /load slots, the
# record table with its file format (personal best, server record, full
# table, foreign course) and the "vgt" configstring cgame and
# bg_pmove.c decode.
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# qagame and cgame compile the same file as C90. Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/trickjump/test_vg_trickjump.c" "${ROOT}/src/game/bg_vg_trickjump.c" \
	-o "${WORK}/test_vg_trickjump"
"${WORK}/test_vg_trickjump"

# The strafe bar of the Trickjump HUD against a simulated air step.
"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/cgame" \
	"${ROOT}/tests/trickjump/test_vg_tjstrafe.c" "${ROOT}/src/cgame/cg_vg_tjstrafe.c" \
	-o "${WORK}/test_vg_tjstrafe" -lm
"${WORK}/test_vg_tjstrafe"
