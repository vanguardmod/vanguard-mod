#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# stage-omnibot.sh — put the Omni-bot runtime and our navigation overlay
# into a server tree that is about to be zipped.
#
# Usage:
#   scripts/ci/stage-omnibot.sh <vanguard-dir>
#
#   <vanguard-dir>  the fs_game directory of a server package being
#                   assembled (e.g. staging-server/vanguard). It gets
#                   omni-bot/ = the ETLegacy Omni-bot package, unchanged,
#                   with assets/omni-bot/nav/* copied on top into
#                   omni-bot/et/nav/. <vanguard-dir>/omni-bot must not
#                   exist yet: merging into an old tree could keep files
#                   the package no longer has.
#
# Environment (all optional):
#   VG_OMNIBOT_CACHE    directory holding the EXTRACTED package, i.e.
#                       <cache>/omni-bot/. Default:
#                       <repo>/vendor/omnibot-runtime/extracted - the path
#                       build-all.yml restores with actions/cache and
#                       scripts/bootstrap.sh fills for local builds, so
#                       all three share one download.
#   VG_OMNIBOT_URL      where to download the package on a cache miss.
#                       Default: the ETLegacy mirror URL build-all.yml and
#                       bootstrap.sh use.
#   VG_OMNIBOT_OFFLINE  1 = never download; a cache miss is an error
#                       (tests, air-gapped builds).
#
# WHY THIS SCRIPT EXISTS
#   The server ZIP must carry vanguard/omni-bot/: qagame dlopen()s the bot
#   library from <fs_game>/<omnibot_path> ("omni-bot") at map load, and
#   the Pterodactyl eggs REPLACE the installed omni-bot/ with the one from
#   the package. Up to v0.25.0-dev3 only the CI packaging job
#   (build-all.yml, "Assemble server ZIP") knew how to add it, inline. The
#   dev releases v0.25.0-dev1/-dev2/-dev3 were packaged locally (the CI
#   artifact quota was exhausted) by a hand-written script that copied
#   the pk3 and the server modules but never the Omni-bot runtime, so
#   their server ZIPs had no omni-bot/ at all; a dev server reinstalled
#   with dev3 lost its bots ("Omni-bot: Looking for .../omnibot_et.x86_64.so,
#   not found"). One script for both paths means a local package can no
#   longer differ from the CI one in this part, and the self-check at the
#   end refuses an incomplete tree before anything is zipped.
#   scripts/ci/release-assets.sh (run by every release path) checks the
#   finished server ZIP again.
#
# Called by .github/workflows/build-all.yml ("Assemble server ZIP") and
# scripts/ci/package-dev-local.sh. Tested by tests/releaseassets/run_tests.sh.
# Needs: bash 4+, curl + tar (only on a cache miss), sha256sum.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
# shellcheck source=scripts/ci/mod-platforms.sh
. "${SCRIPT_DIR}/mod-platforms.sh"

if [ $# -ne 1 ]; then
	echo "usage: $0 <vanguard-dir>" >&2
	exit 2
fi
DEST="$1"
[ -d "${DEST}" ] || { echo "::error::${DEST} is not a directory" >&2; exit 2; }

CACHE="${VG_OMNIBOT_CACHE:-${REPO_ROOT}/vendor/omnibot-runtime/extracted}"
# Same URL as build-all.yml ("Fetch Omni-Bot runtime") and
# scripts/bootstrap.sh (OMNIBOT_TARBALL_URL). The tarball holds the bot
# libraries of every platform (Linux i386/x86_64/aarch64, Windows
# x86/x64, a universal macOS one), so one download serves all of them.
URL="${VG_OMNIBOT_URL:-https://mirror.etlegacy.com/omnibot/omnibot-linux-latest.tar.gz}"
NAV_SRC="${REPO_ROOT}/assets/omni-bot/nav"
NAV_SUMS="${REPO_ROOT}/assets/omni-bot/nav.sha256"
OB="${DEST}/omni-bot"

# 1. The package, from the cache or downloaded into it. Extracted into a
#    temp dir next to the cache and moved in only when it has omni-bot/,
#    so an interrupted or broken download never leaves a half cache that
#    the next run would take for a hit.
if [ ! -d "${CACHE}/omni-bot" ]; then
	if [ "${VG_OMNIBOT_OFFLINE:-0}" = 1 ]; then
		echo "::error::no Omni-bot package in ${CACHE}/omni-bot and VG_OMNIBOT_OFFLINE=1"
		exit 1
	fi
	mkdir -p "$(dirname "${CACHE}")"
	TMP="$(mktemp -d "$(dirname "${CACHE}")/omnibot-dl.XXXXXX")"
	trap 'rm -rf "${TMP}"' EXIT
	echo "Omni-bot package: downloading ${URL}"
	curl --fail --location --silent --show-error --retry 3 \
		--output "${TMP}/omnibot.tar.gz" "${URL}"
	mkdir -p "${TMP}/x"
	tar -xzf "${TMP}/omnibot.tar.gz" -C "${TMP}/x"
	[ -d "${TMP}/x/omni-bot" ] \
		|| { echo "::error::${URL} has no top-level omni-bot/ directory"; exit 1; }
	rm -rf "${CACHE}"
	mkdir -p "$(dirname "${CACHE}")"
	mv "${TMP}/x" "${CACHE}"
else
	echo "Omni-bot package: cached in ${CACHE}/omni-bot"
fi

# 2. Copy the package unchanged. Refuse an existing omni-bot/ (see the
#    header): the staging tree must be fresh, like CI's.
if [ -e "${OB}" ]; then
	echo "::error::${OB} already exists - stage into a fresh tree"
	exit 1
fi
mkdir -p "${OB}"
cp -r "${CACHE}/omni-bot/." "${OB}/"

# 3. Our navigation overlay (assets/omni-bot/nav/, provenance in
#    assets/omni-bot/PROVENANCE.md): waypoints and map scripts for maps the
#    ETLegacy package lacks, e.g. adlernest_hns. Copied AFTER the package
#    so that, should a later package bring a file of the same name, ours
#    wins: we vouch for the reviewed copy, not for whatever the "latest"
#    tarball holds. The package must already have et/nav/ - if it ever
#    moves, failing here beats shipping waypoints Omni-bot never looks at.
[ -d "${OB}/et/nav" ] \
	|| { echo "::error::Omni-bot package has no et/nav/ - nav overlay has nowhere to go"; exit 1; }
if [ -d "${NAV_SRC}" ]; then
	cp "${NAV_SRC}"/* "${OB}/et/nav/"
fi
# Normalise the permissions to what the CI runner's umask (022) gives:
# files 644, directories 755. A local shell often has umask 002, which
# made the copied overlay files and omni-bot/ itself group-writable, so a
# local package differed from the CI one in the ZIP's stored modes. The
# package ships no executables (the bot libraries are dlopen()ed, not
# run), so "X" only ever applies to directories here.
chmod -R u=rwX,go=rX "${OB}"

# 4. Self-check of the finished tree, so an incomplete package is refused
#    before anything is zipped (the ZIP-level checks come later and from
#    other scripts):
#    - the bot library of every platform whose qagame is built with
#      Omni-bot (vg_has_omnibot / vg_omnibot_file, the same list
#      verify-release-layout.sh checks in the server ZIP);
#    - global_scripts/ (the bot core scripts every library loads) with at
#      least one file;
#    - every overlay file byte-identical to assets/omni-bot/nav.sha256
#      (catches a package file that overwrote ours as well as a lost cp).
FAILED=0
for p in "${VG_PLATFORMS[@]}"; do
	vg_has_omnibot "${p}" || continue
	f="$(vg_omnibot_file "${p}")"
	[ -s "${OB}/${f}" ] || { echo "::error::Omni-bot package has no ${f} (${p}: its qagame would load no bots)"; FAILED=1; }
done
if [ -z "$(find "${OB}/global_scripts" -type f -print -quit 2>/dev/null)" ]; then
	echo "::error::Omni-bot package has no global_scripts/ files"
	FAILED=1
fi
if [ -f "${NAV_SUMS}" ]; then
	(cd "${OB}/et/nav" && sha256sum -c --strict --quiet "${NAV_SUMS}") \
		|| { echo "::error::Omni-bot nav overlay in ${OB}/et/nav differs from assets/omni-bot/nav.sha256"; FAILED=1; }
fi
[ "${FAILED}" -eq 0 ] || exit 1

echo "Omni-bot staged in ${OB}: $(find "${OB}" -type f | wc -l) files"
