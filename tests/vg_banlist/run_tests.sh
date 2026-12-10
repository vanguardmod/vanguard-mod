#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — unit test of the signed global VanguardMod ban list core
# (src/game/vg_banlist.c) plus the shared crypto in src/game/vg_hash.c:
# the FIPS 180-4 / NIST SHA-256 vectors and the RFC 4231 HMAC-SHA-256
# vectors (ported so crypto coverage is not lost), RFC 8032 Ed25519
# vector, base64 /
# keyid / certificate message, a valid list with lookups, bad keycert,
# bad signature, key past keynotafter, keyid mismatch, issued in the
# future, expired list, serial (rollback) ordering, oversized input and
# a series of malformed files, plus the committed fixture in
# tests/vg_banlist/fixture/ (TEST keys only, reproducible: Ed25519 is
# deterministic). Regenerate the fixture after a deliberate format
# change with:  VG_BL_WRITE_FIXTURE=1 tests/vg_banlist/run_tests.sh
#
# The core and the game files it uses are built as C90 with -pedantic
# -Werror, like the other VanguardMod unit tests, because qagame compiles
# them as C90. Monocypher (vendor/monocypher, C99, byte-identical to
# upstream) is compiled separately as C99, exactly as cmake does for
# qagame. Needs only cc. CI runs it in the build-linux job.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

MC="${ROOT}/vendor/monocypher"
"${CC}" -std=c99 -O2 -c "${MC}/monocypher.c" -o "${WORK}/monocypher.o"
"${CC}" -std=c99 -O2 -I"${MC}" -c "${MC}/optional/monocypher-ed25519.c" -o "${WORK}/monocypher-ed25519.o"

W="${ROOT}/src/game"
"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/vg_banlist/test_vg_banlist.c" "${W}/vg_banlist.c" "${W}/vg_hash.c" \
	"${WORK}/monocypher.o" "${WORK}/monocypher-ed25519.o" \
	-o "${WORK}/test_vg_banlist"

# The I/O half (vg_banlist_io.c: read / write the signed list file on
# disk) has OS headers and is only compile-checked here (C90, -pedantic
# -Werror). The public mod does not download the list, so there is no
# network path to exercise.
"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -c "${W}/vg_banlist_io.c" -o "${WORK}/io.o"

"${WORK}/test_vg_banlist" "${ROOT}/tests/vg_banlist/fixture"
