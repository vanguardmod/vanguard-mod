#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the cup tools' rules
# (src/game/bg_vg_cup.c, v0.24.0): the map veto state machine (formats,
# turn order, decider, result order, packed form, series lookup) and
# the knife round decisions (winner, side words, swap or not).
#
# Built as C90 with -pedantic -Werror like the other core tests,
# because qagame compiles the same file as C90. Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086 # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/cup/test_vg_cup.c" "${ROOT}/src/game/bg_vg_cup.c" \
	-o "${WORK}/test_vg_cup"
"${WORK}/test_vg_cup"
