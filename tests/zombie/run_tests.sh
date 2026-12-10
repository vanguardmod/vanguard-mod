#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free Zombie (infection) rules
# (src/game/bg_vg_zombie.c): the settings table and its clamps, the
# patient-zero count and pick rotation, the zombie jump and speed maths,
# the round state machine (countdown, infection, last human, re-pick,
# all infected, round clock, abort, round limit) and the "vgz"
# configstring cgame and bg_pmove.c decode.
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# qagame and cgame compile the same file as C90. Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/zombie/test_vg_zombie.c" "${ROOT}/src/game/bg_vg_zombie.c" \
	-o "${WORK}/test_vg_zombie"
"${WORK}/test_vg_zombie"
