#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — regression test for referee commands from the SERVER
# CONSOLE (rcon "ref referee <name>" crashed stable v0.24.1 with SIGSEGV,
# 2026-12-14; fixed in src/game/g_vote.c, v0.25.0).
#
# Unlike the other core tests this one compiles a STOCK game file: the
# test #includes the real src/game/g_vote.c and stubs what it links
# against, so it pins the exact code the server runs. It is therefore
# built as gnu90 (the qagame dialect; stock ET: Legacy headers are not
# -pedantic clean) with -Wall -Werror, and with only GAMEDLL / MODLIB
# defined: the FEATURE_* switches do not touch the vote handlers. Needs
# only cc. Usage: tests/refconsole/run_tests.sh   (CC="cc -m32" for 32 bit)

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# ${CC} unquoted on purpose (like tests/cup): CC="cc -m32" must split
# shellcheck disable=SC2086
${CC} -std=gnu90 -Wall -Werror -DGAMEDLL=1 -DMODLIB=1 -I"${ROOT}/src/game" \
	"${ROOT}/tests/refconsole/test_ref_console.c" \
	-o "${WORK}/test_ref_console"
"${WORK}/test_ref_console"
