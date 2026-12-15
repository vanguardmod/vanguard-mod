#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free Freeze Tag HUD and orbit
# camera rules (src/cgame/cg_vg_freezetag_core.c): cg_vgFtHud bits, the
# thaw bar decode of STAT_VG_FT / STAT_VG_FT_AUX (the client side of the
# playerState contract in src/game/bg_vg_freezetag.h), percent and
# smoothing, the frost veil alpha, the marker rule, the late-join wait
# text and the orbit maths
# (pitch wrap and clamp re-base, zoom, position, lift).
#
# Why its own directory: tests/freezetag/ pins the server rules core
# (bg_vg_freezetag.c, game logic); this one pins the cgame helpers. The
# two halves are built by different work packages and must not depend on
# each other's test harness.
#
# Built as C90 with -pedantic -Werror like the other core tests (cgame
# compiles the file as C90). Needs only cc (+ libm). CC may carry flags,
# e.g. CC="cc -m32" for the 32-bit run CI does when a 32-bit toolchain
# is present (the 32-bit modules share the code).

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/cgame" \
	"${ROOT}/tests/freezetag_cg/test_cg_vg_freezetag.c" "${ROOT}/src/cgame/cg_vg_freezetag_core.c" \
	-o "${WORK}/test_cg_vg_freezetag" -lm
"${WORK}/test_cg_vg_freezetag"
