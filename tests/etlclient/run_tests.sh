#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - unit test of the ET: Legacy client engine detection
# (src/game/bg_vg_etlclient.c, v0.25.0-dev4) behind cg.etLegacyClient
# and uiInfo.etLegacyClient: real etVersion strings of ETL 2.83 and
# 2.86.2, vanilla 2.60b, ETPro-like and other engines, garbage and empty
# strings, the cross-check with the engine's VM argument and the
# minimum version. Why: before the fix the detection compared the engine
# with the MOD version and was 0 for every player.
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# cgame and ui compile the same file as C90. Run it 64-bit and, with
# CC="cc -m32", 32-bit (the i386 / win-x86 modules). Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086 # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/etlclient/test_vg_etlclient.c" "${ROOT}/src/game/bg_vg_etlclient.c" \
	-o "${WORK}/test_vg_etlclient"
# Print only failures and the summary; the full list is noise in CI.
if "${WORK}/test_vg_etlclient" > "${WORK}/out.txt"; then
	tail -n 1 "${WORK}/out.txt"
else
	grep -v '^ok' "${WORK}/out.txt"
	exit 1
fi
