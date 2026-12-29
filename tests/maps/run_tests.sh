#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - unit tests of the maps with switches, dates and
# numbers (vg_maps): dates, menu rows, order, map vote, ratings
# (src/game/g_vg_maps_core.c). Built as C90 with -pedantic -Werror like
# the other core tests. Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/maps/test_vg_maps.c" "${ROOT}/src/game/g_vg_maps_core.c" "${ROOT}/src/game/bg_vg_maps.c" \
	-o "${WORK}/test_vg_maps"
"${WORK}/test_vg_maps"
