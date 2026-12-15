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
# a series of malformed files, the adoption rule and on-disk change
# stamp of the 60 s live re-check with a file-based fetcher scenario
# and the last-good copy across map changes (VG_BlIo_Load in
# src/game/vg_banlist_io.c), plus the committed fixture in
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
# The I/O half (vg_banlist_io.c: read / write the signed list file and
# the change stamp of the 60 s on-disk re-check) is linked in too and
# exercised on real files in the scratch directory (argv 2). The public
# mod does not download the list, so there is no network path to test.
"${CC}" -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/vg_banlist/test_vg_banlist.c" "${W}/vg_banlist.c" "${W}/vg_banlist_io.c" \
	"${W}/vg_hash.c" "${WORK}/monocypher.o" "${WORK}/monocypher-ed25519.o" \
	-o "${WORK}/test_vg_banlist"

mkdir -p "${WORK}/scratch"
"${WORK}/test_vg_banlist" "${ROOT}/tests/vg_banlist/fixture" "${WORK}/scratch"

# The TEST-key signer of the live check (scripts/testserver/
# banlist-live-check.sh) is built here too, so it cannot rot unnoticed
# between rig runs; it must print the 64-hex TEST root key.
"${CC}" -std=c99 -Wall -Wextra -Werror -O2 -I"${ROOT}/src/game" -I"${MC}" \
	"${ROOT}/tests/vg_banlist/blsign.c" "${W}/vg_banlist.c" "${W}/vg_hash.c" \
	"${WORK}/monocypher.o" "${WORK}/monocypher-ed25519.o" -o "${WORK}/blsign"
"${WORK}/blsign" rootpub | grep -qxE '[0-9a-f]{64}' || { echo "FAIL: blsign rootpub"; exit 1; }
echo "blsign: built, TEST root key OK"
