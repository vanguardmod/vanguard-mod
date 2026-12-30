#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# Unit test of the bot limits (src/game/g_vg_botlimits_core.c, cvars
# vg_bot_max_*): values, room in a class, the class a refused bot gets.
# C90 like qagame itself.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/botlimits/test_vg_botlimits.c" "${ROOT}/src/game/g_vg_botlimits_core.c" \
	-o "${WORK}/test_vg_botlimits"
"${WORK}/test_vg_botlimits"
