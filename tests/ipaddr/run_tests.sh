#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the SDK-free client address parser
# (src/game/g_vg_ipaddr.c, v0.23.0): IPv4 and IPv6 "ip" userinfo forms,
# strictness, RFC 5952 canonical text, same-host check, IPv6 ban
# filters (prefixes, /64 default) and IPv4-mapped addresses.
#
# Built as C90 with -pedantic -Werror like the other core tests,
# because qagame and tvgame compile the same file. Needs only cc.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086 # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/ipaddr/test_vg_ipaddr.c" "${ROOT}/src/game/g_vg_ipaddr.c" \
	-o "${WORK}/test_vg_ipaddr"
# Print only failures and the summary; the full list is noise in CI.
if "${WORK}/test_vg_ipaddr" > "${WORK}/out.txt"; then
	tail -n 1 "${WORK}/out.txt"
else
	grep -v '^ok' "${WORK}/out.txt"
	exit 1
fi
