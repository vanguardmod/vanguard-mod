#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - unit tests of the throwing knives' numbers
# (src/game/bg_vg_throwknife.c). Built as C90 with -pedantic -Werror like
# the other core tests. Needs only cc and libm.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/throwknife/test_vg_throwknife.c" "${ROOT}/src/game/bg_vg_throwknife.c" \
	"${ROOT}/src/game/bg_vg_stattail.c" \
	-o "${WORK}/test_vg_throwknife" -lm
"${WORK}/test_vg_throwknife"
