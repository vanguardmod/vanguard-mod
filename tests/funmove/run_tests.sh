#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free fun-mode movement rules
# (src/game/bg_vg_funmove.c): the settings table and its clamps, the
# packed "vgmv" configstring key that bg_pmove.c decodes on the server
# AND in cgame's prediction (so a broken pack/unpack would be a
# prediction error), the air-control turn, the slide start speed cap
# and the slide/cooldown counter.
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# qagame and cgame compile the same file as C90. Needs only cc (+ libm).

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/funmove/test_vg_funmove.c" "${ROOT}/src/game/bg_vg_funmove.c" \
	-o "${WORK}/test_vg_funmove" -lm
"${WORK}/test_vg_funmove"
