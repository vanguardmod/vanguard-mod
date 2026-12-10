#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# verify-omnibot-nav.sh — check that a server ZIP carries our Omni-Bot
# navigation overlay (assets/omni-bot/nav/) unchanged.
#
# Usage:
#   scripts/ci/verify-omnibot-nav.sh <vanguard-vX-server.zip> [<manifest>]
#
# <manifest> defaults to assets/omni-bot/nav.sha256 of this checkout: one
# "<sha256>  <file name>" line per overlay file (sha256sum format).
#
# WHY: the server ZIP gets the ETLegacy Omni-Bot package first and our
# overlay copied on top (build-all.yml, "Assemble server ZIP"). Two ways
# that can silently go wrong, and the first person to notice would be an
# admin whose bots stand still on adlernest_hns:
#   - the cp of the overlay is lost in a refactor -> file missing;
#   - the order flips, or a package file of the same name lands later
#     -> the package's file instead of ours.
# Checking the sha256 of every overlay file INSIDE the ZIP against the
# manifest catches both. The manifest, not the files in assets/, is the
# reference, so a nav file edited in the repo without updating the
# manifest (and PROVENANCE.md) fails here as well as in
# tests/omnibot_nav/run_tests.sh.
#
# Not part of verify-release-layout.sh on purpose: backfill-macos.sh runs
# that script on already published ZIPs with the current checkout, and an
# old ZIP cannot contain nav files that were added after its release.
#
# Needs: unzip, sha256sum.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

if [ $# -lt 1 ] || [ $# -gt 2 ]; then
	echo "usage: $0 <server.zip> [<nav.sha256>]" >&2
	exit 2
fi
ZIP="$1"
MANIFEST="${2:-${REPO_ROOT}/assets/omni-bot/nav.sha256}"
[ -f "${ZIP}" ] || { echo "::error::${ZIP} does not exist"; exit 1; }
[ -f "${MANIFEST}" ] || { echo "::error::manifest ${MANIFEST} does not exist"; exit 1; }

# Where Omni-Bot looks for <mapname>.way/.gm: <fs_game>/<omnibot_path>/et/nav/
# with omnibot_path "omni-bot" (docs/INSTALL_SERVER.md, "Bots").
PREFIX="vanguard/omni-bot/et/nav/"

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
unzip -Z1 "${ZIP}" >"${WORK}/list" || { echo "::error::$(basename "${ZIP}"): not a readable zip"; exit 1; }

FAILED=0
COUNT=0
while read -r sum name; do
	# Blank lines are tolerated; anything else must be a plain sha256 and
	# a plain file name (no directories: the overlay is flat, and a "/" or
	# ".." in the manifest would let it point outside et/nav/).
	[ -n "${sum}" ] || continue
	if ! [[ "${sum}" =~ ^[0-9a-f]{64}$ ]] || ! [[ "${name}" =~ ^[A-Za-z0-9_.-]+$ ]] || [ "${name}" = ".." ]; then
		echo "::error::bad manifest line: ${sum} ${name}"
		FAILED=1
		continue
	fi
	COUNT=$((COUNT + 1))
	if ! grep -qxF "${PREFIX}${name}" "${WORK}/list"; then
		echo "::error::$(basename "${ZIP}"): missing ${PREFIX}${name} (Omni-Bot nav overlay, assets/omni-bot/)"
		FAILED=1
		continue
	fi
	got="$(unzip -p "${ZIP}" "${PREFIX}${name}" | sha256sum | cut -d' ' -f1)"
	if [ "${got}" != "${sum}" ]; then
		echo "::error::$(basename "${ZIP}"): ${PREFIX}${name} is not our file (sha256 ${got}, expected ${sum}) - did the Omni-Bot package overwrite it?"
		FAILED=1
	fi
done <"${MANIFEST}"

if [ "${COUNT}" -eq 0 ]; then
	# An empty manifest would make this check pass vacuously forever.
	echo "::error::manifest ${MANIFEST} lists no files"
	FAILED=1
fi
if [ "${FAILED}" -ne 0 ]; then
	echo "== omnibot-nav ${ZIP}: FAILED"
	exit 1
fi
echo "== omnibot-nav ${ZIP}: OK (${COUNT} overlay files in ${PREFIX})"
