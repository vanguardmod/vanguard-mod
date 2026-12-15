#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free Blueprint HUD and camera rules
# (src/cgame/cg_vg_blueprint_core.c: cg_vgBpHud bits, clock, zone test,
# structure bar boxes, capture percent, the own-line rule, the world
# marker projection and edge arrow, the victory camera circle, carrier
# visibility, the limbo countdown, the round score and the scoreboard
# column fit) and of the shared zone outline geometry
# (src/cgame/cg_vg_outline_core.c: box corners and edges, ring points,
# level of detail, uprights), which Trickjump and Blueprint both draw
# with.
#
# Why its own directory: tests/blueprint/ pins the server rules core
# (bg_vg_blueprint.c, game logic, work package A); this one pins the
# cgame helpers (work package B). The two halves are built by different
# work packages and must not depend on each other's test harness.
#
# Built as C90 with -pedantic -Werror like the other core tests (cgame
# compiles the files as C90). Needs only cc (+ libm). CC may carry flags,
# e.g. CC="cc -m32" for the 32-bit run CI does when a 32-bit toolchain
# is present (the 32-bit modules share the code).

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/cgame" \
	"${ROOT}/tests/blueprint_cg/test_cg_vg_blueprint.c" \
	"${ROOT}/src/cgame/cg_vg_blueprint_core.c" "${ROOT}/src/cgame/cg_vg_outline_core.c" \
	-o "${WORK}/test_cg_vg_blueprint" -lm
"${WORK}/test_cg_vg_blueprint"
