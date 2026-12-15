#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the bot freeze filter
# (src/game/g_vg_botfreeze_core.c, cvar vg_bot_freeze): every bit and
# combination, bot vs human, dead bots, held buttons on freeze and
# unfreeze, the frozen view, the turned movement, the dropped Omni-bot
# "kill" and the inactivity exemption.
#
# Built as C90 with -pedantic -Werror like the other core tests,
# because qagame compiles the same file as C90. Needs only cc (and
# libm for sin/cos). CI runs it in the build-linux job, 64 bit and - with a
# multilib compiler - 32 bit (the move rotation uses doubles; i386
# servers must round the same way).

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# ${CC} unquoted on purpose (like tests/cup): CC="cc -m32" must split
# into the compiler and its flag for the 32-bit run in CI.
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/botfreeze/test_vg_botfreeze.c" "${ROOT}/src/game/g_vg_botfreeze_core.c" \
	-o "${WORK}/test_vg_botfreeze" -lm
"${WORK}/test_vg_botfreeze"
