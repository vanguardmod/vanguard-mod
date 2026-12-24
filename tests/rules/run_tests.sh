#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - unit tests of the small play rules: table, limits,
# configstring, sums, and that maps may set every one of them
# (src/game/bg_vg_rules.c). Built as C90 with -pedantic -Werror like
# the other core tests. Needs only cc and libm.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# Twice: plain, and with the fast float maths the release build of the mod
# uses (a percentage once came out one lower only there).
for opt in "" "-O2 -ffast-math"; do
	# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
	${CC} -std=c90 -Wall -Wextra -pedantic -Werror ${opt} -I"${ROOT}/src/game" \
		"${ROOT}/tests/rules/test_vg_rules.c" "${ROOT}/src/game/bg_vg_rules.c" \
		-o "${WORK}/test_vg_rules" -lm
	"${WORK}/test_vg_rules" "${ROOT}/src/game/g_vg_funmap_core.c"
done
