#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free Gun Game rules
# (src/game/bg_vg_gungame.c): weapon words and team resolution, ladder
# parsing (blanks, commas, the '+' form of map settings, unknown words,
# the 32-step cap), what one kill does (step weapon, knife steal,
# suicide / teamkill demotion, the one-kill last step), the leader, the
# round state machine and the "vgg" configstring packer cgame decodes.
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# qagame and cgame compile the same file as C90. Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/gungame/test_vg_gungame.c" "${ROOT}/src/game/bg_vg_gungame.c" \
	"${ROOT}/src/game/bg_vg_mode.c" \
	-o "${WORK}/test_vg_gungame"
"${WORK}/test_vg_gungame"
