#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free game-mode framework rules
# (src/game/bg_vg_mode.c, v0.18.0): mode-name normalisation, the
# selection precedence (map vg_mode, map legacy switch, operator vg_mode,
# operator legacy switch, map veto), the vote whitelist and the "vgm"
# round-info packer that cgame decodes.
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# qagame and cgame compile the same file as C90. Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/modes/test_vg_mode.c" "${ROOT}/src/game/bg_vg_mode.c" \
	-o "${WORK}/test_vg_mode"
"${WORK}/test_vg_mode"
