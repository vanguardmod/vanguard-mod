#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# Unit test of the word filter's matching (src/game/g_vg_censor_core.c).
# C90, warnings are errors; CC="cc -m32" builds the 32-bit variant, as in
# the other core tests. Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -O1 -I"${ROOT}/src/game" \
	"${ROOT}/tests/censor/test_vg_censor.c" "${ROOT}/src/game/g_vg_censor_core.c" \
	-o "${WORK}/test_vg_censor"
"${WORK}/test_vg_censor"
