#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - unit tests of the house rules of a server: vote times,
# durations, XP warning, team hits, settings by players, own menu
# (src/game/g_vg_house_core.c). Built as C90 with -pedantic -Werror like
# the other core tests. Needs only cc and libm.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/house/test_vg_house.c" "${ROOT}/src/game/g_vg_house_core.c" \
	-o "${WORK}/test_vg_house" -lm
"${WORK}/test_vg_house"
