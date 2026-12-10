#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free rules of the game mode Last
# Man Standing (src/game/bg_vg_lms.c): the settings table and its
# clamps, what happens to a downed player (revive window, lives), who
# wins a round (free-for-all, team variant, clock), the round state
# machine (countdown, last man, wipe-out, showdown, hurry-up and its
# ticks, abort, round limit) and the "vgl" configstring cgame decodes.
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# qagame and cgame compile the same file as C90. Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/lms/test_vg_lms.c" "${ROOT}/src/game/bg_vg_lms.c" \
	-o "${WORK}/test_vg_lms"
"${WORK}/test_vg_lms"
