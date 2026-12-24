#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - vg_download: the parser and the names (C90, also with the
# address sanitizer), then the service itself on a local socket, loaded and
# unloaded like the game does. Needs cc and python3; Linux only.
# VG_TEST_SAN=address or thread runs the service under that sanitizer too.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT
G="${ROOT}/src/game"
T="${ROOT}/tests/download"

# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -Wno-long-long -pedantic -Werror -I"${G}" \
	"${T}/test_vg_download.c" "${G}/g_vg_download_core.c" -o "${WORK}/core"
"${WORK}/core"

# shellcheck disable=SC2086
if ${CC} -g -fsanitize=address,undefined -fno-sanitize-recover=all -I"${G}" \
	"${T}/test_vg_download.c" "${G}/g_vg_download_core.c" -o "${WORK}/core_san" 2>/dev/null; then
	"${WORK}/core_san"
fi

SAN=""
if [ -n "${VG_TEST_SAN:-}" ]; then
	SAN="-fsanitize=${VG_TEST_SAN} -g"
	export VG_TEST_SLOW="${VG_TEST_SLOW:-3}"
fi
# shellcheck disable=SC2086
${CC} ${SAN} -std=gnu90 -Wall -Wextra -Werror -fPIC -shared -I"${G}" \
	"${G}/g_vg_download_net.c" "${G}/g_vg_download_core.c" -o "${WORK}/dl.so" -lpthread
# shellcheck disable=SC2086
${CC} ${SAN} -Wall -Wextra -Werror -I"${G}" "${T}/service.c" -o "${WORK}/service" -ldl -lpthread
python3 -I "${T}/test_service.py" "${WORK}/service" "${WORK}/dl.so"
