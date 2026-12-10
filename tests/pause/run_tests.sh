#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the pause cooldown decision
# (src/game/g_vg_pause.c, cvar vg_pause_cooldown, v0.23.0): off by
# default, per-team wait rounded up, clamp to one hour.
#
# Built as C90 with -pedantic -Werror like the other core tests,
# because qagame compiles the same file as C90. Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/pause/test_vg_pause.c" "${ROOT}/src/game/g_vg_pause.c" \
	-o "${WORK}/test_vg_pause"
"${WORK}/test_vg_pause"
