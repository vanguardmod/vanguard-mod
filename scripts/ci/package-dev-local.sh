#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# package-dev-local.sh — assemble the assets of a LOCAL dev release
# (vanguard-dev pre-release built outside release.yml) from finished build
# output, with exactly the server ZIP layout of the CI packaging
# (build-all.yml "Assemble server ZIP"), and check them before anything
# can be uploaded.
#
# Usage:
#   scripts/ci/package-dev-local.sh <tag> <pk3> <prebuilt-dir> <out-dir> [<install.txt>]
#
#   <tag>           the dev tag, e.g. v0.25.0-dev4
#   <pk3>           the finished multi-platform mod pk3 (mod_pk3 output
#                   after the strip + regenerate step); its file name must
#                   be scripts/ci/pk3-name.sh's name for <tag>
#   <prebuilt-dir>  one directory per platform, mod-<platform>/, holding
#                   that platform's stripped qagame + tvgame under their
#                   engine names (vg_mod_file) - the same layout as CI's
#                   prebuilt/ (actions/download-artifact of the mod-*
#                   artifacts). linux-x86_64 too. Every REQUIRED platform
#                   of scripts/ci/mod-platforms.sh must be there; macOS is
#                   optional (a local build normally has none).
#   <out-dir>       must not exist or be empty. Receives the upload set:
#                     vanguard-<tag>-server.zip
#                     vanguard-<tag>-multiplatform.zip
#                     <pk3>            (standalone, cut from the server ZIP)
#                     SHA256SUMS
#   <install.txt>   optional INSTALL.txt (EN + DE notes of this build) for
#                   the multiplatform ZIP
#
# Environment:
#   VG_SRC_DIR     the source tree the release was BUILT from (default:
#                  this checkout). The legal files (VG_LEGAL_FILES of
#                  scripts/ci/release-layout.sh) and docs/INSTALL_SERVER.md
#                  are taken from there, so re-packing an older tag takes
#                  that tag's texts: point it at a `git worktree add` /
#                  `git archive` of the tag.
#   VG_MANUAL_DIR  optional: the output directory of
#                  scripts/ci/fetch-manual.sh (vanguardmod-manual-<mv>.pdf
#                  + vanguardmod-manual-<mv>-de.pdf). Packed into manual/
#                  like CI does. Unset = no manual/, which is also what CI
#                  does for a pre-release tag when the pinned manual is not
#                  available (fetch-manual.sh failure policy): a dev
#                  server does not need ~120 MB of PDFs on every reinstall.
#   VG_OMNIBOT_*   passed on to scripts/ci/stage-omnibot.sh (cache,
#                  mirror URL, offline mode).
#   DEV_PROFILES_DIR  the dev server overlays to pack (default:
#                  ${VG_SRC_DIR}/dev-profiles). Tests point it at a fixture
#                  set; a real release takes the tree's own.
#
# Layout = the CI server ZIP (build-all.yml "Assemble server ZIP"):
#   vanguard/<pk3>, vanguard/description.txt,
#   vanguard/qagame + tvgame of EVERY platform in <prebuilt-dir> (755),
#   vanguard/lua/modes/<VG_LUA_EXAMPLES> (cut from the pk3 itself, so the
#     plain copies are byte-identical to the pk3's by construction),
#   vanguard/omni-bot/ (scripts/ci/stage-omnibot.sh, the SAME script the
#     CI packaging uses: ETLegacy Omni-bot package + our nav overlay),
#   LICENSE COPYING.txt COPYRIGHT NOTICE ACKNOWLEDGEMENTS.md (VG_LEGAL_FILES),
#   INSTALL.md (docs/INSTALL_SERVER.md), manual/ (only with VG_MANUAL_DIR),
#   vanguard/dev-profiles/*.cfg (the dev server profile overlays,
#     scripts/ci/dev-profiles.sh; the dev egg runs them with
#     DEV_FEATURES=1, the dev line's DEV_PIPELINE.md (private)). Required for a tag from
#     v0.25.0-dev4 on; an older dev tree without dev-profiles/ (re-packing
#     dev1..dev3) is packed without them, as published.
#   The one intended difference: description.txt says "VanguardMod <tag>"
#   (dev convention since v0.25.0-dev1) instead of misc/description.txt's
#   brand string, so testers see the exact dev build in the mod menu.
# Multiplatform ZIP (dev-only asset, no CI counterpart): vanguard/<pk3>,
#   server-<platform>/qagame+tvgame for every platform present, the legal
#   files (it ships GPL binaries too) and INSTALL.txt if given.
#
# Checks (any failure = exit 1, nothing to upload):
#   * scripts/ci/dev-profiles.sh lint on the dev overlays BEFORE anything
#     is packed (a typo'd cvar or a stray command must stop the release,
#     not reach the dev server), and dev-profiles.sh verify-zip on the
#     finished server ZIP (the copies inside = the tree's files);
#   * pk3 name round trip, every required platform's modules present, the
#     pk3 carries every VG_LUA_EXAMPLES script, the source tree carries
#     every legal file and docs/INSTALL_SERVER.md;
#   * stage-omnibot.sh's own check (bot library of every Omni-bot
#     platform, global_scripts/, nav overlay checksums);
#   * scripts/ci/verify-release-layout.sh server-zip - the SAME layout
#     check CI runs on its server ZIP (every module by name, architecture,
#     exports and "stripped", the Omni-bot libraries by file type, the Lua
#     examples = the pk3's, INSTALL.md, the legal files, the manual when
#     VG_MANUAL_DIR is set). Needs readelf, file, nm and llvm-objdump or
#     x86_64-w64-mingw32-objdump (see its header);
#   * scripts/ci/verify-omnibot-nav.sh on the finished server ZIP;
#   * scripts/ci/release-assets.sh generate (standalone pk3 + SHA256SUMS,
#     then the full check: same pk3 everywhere, checksums, the Omni-bot
#     runtime and the Lua examples of the server ZIP, the legal files in
#     both ZIPs).
#
# WHY THIS SCRIPT EXISTS
#   v0.25.0-dev1/-dev2/-dev3 were packaged locally because the CI artifact
#   quota was exhausted, by a hand-written script outside the repo. It
#   copied the pk3 and the x86_64/aarch64 server modules and nothing else:
#   no Omni-bot runtime (a dev server reinstalled with dev3 lost its bots,
#   "Omni-bot: Looking for .../omnibot_et.x86_64.so, not found"), no plain
#   Lua examples (what the owner tests game modes with), no legal files
#   (the GPL asks for the licence text with the binaries), no INSTALL.md
#   and only two of the six required server platforms. This script is
#   the in-repo, checked replacement; docs/RELEASE_PROCESS.md "Local dev
#   releases" points here. It packs from the same lists as CI
#   (scripts/ci/mod-platforms.sh, scripts/ci/release-layout.sh) and
#   checks with the same verifier, so the two layouts cannot drift.
#
# Tested by tests/releaseassets/run_tests.sh (fake modules, offline
# Omni-bot cache, verify-release-layout.sh stubbed there because fake
# modules are no real ELF/PE files). Needs: bash 4+, zip, unzip,
# sha256sum and the tools of verify-release-layout.sh; curl + tar only
# when the Omni-bot cache is empty (see stage-omnibot.sh).

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=scripts/ci/mod-platforms.sh
. "${SCRIPT_DIR}/mod-platforms.sh"
# shellcheck source=scripts/ci/pk3-name.sh
. "${SCRIPT_DIR}/pk3-name.sh"
# VG_LEGAL_FILES + VG_LUA_EXAMPLES: the lists CI packs from (build-all.yml).
# shellcheck source=scripts/ci/release-layout.sh
. "${SCRIPT_DIR}/release-layout.sh"
# DEVPROFILE_FILES + vg_dev_profiles_rule: the dev overlay set and
# which tags must carry it (the same rule release-assets.sh checks).
# shellcheck source=scripts/ci/dev-profiles.sh
. "${SCRIPT_DIR}/dev-profiles.sh"

if [ $# -lt 4 ] || [ $# -gt 5 ]; then
	echo "usage: $0 <tag> <pk3> <prebuilt-dir> <out-dir> [<install.txt>]" >&2
	exit 2
fi
TAG="$1"
PK3="$2"
PREBUILT="$3"
OUT="$4"
INSTALL_TXT="${5:-}"

# Same tag rule as release-assets.sh: the tag ends up in file names.
[[ "${TAG}" =~ ^v[0-9A-Za-z.+-]+$ ]] || { echo "::error::invalid tag '${TAG}'" >&2; exit 2; }
[ -f "${PK3}" ] || { echo "::error::pk3 ${PK3} does not exist" >&2; exit 2; }
[ -d "${PREBUILT}" ] || { echo "::error::${PREBUILT} is not a directory" >&2; exit 2; }
[ -z "${INSTALL_TXT}" ] || [ -f "${INSTALL_TXT}" ] || { echo "::error::${INSTALL_TXT} does not exist" >&2; exit 2; }
# A fresh output directory only: an old ZIP or SHA256SUMS lying there
# would be picked up by release-assets.sh and uploaded with the new set.
if [ -e "${OUT}" ] && [ -n "$(ls -A "${OUT}")" ]; then
	echo "::error::${OUT} is not empty - use a fresh directory" >&2
	exit 2
fi
# The tree the release was built from (see "Environment" above).
SRC="${VG_SRC_DIR:-$(cd "${SCRIPT_DIR}/../.." && pwd)}"
[ -d "${SRC}" ] || { echo "::error::VG_SRC_DIR ${SRC} is not a directory" >&2; exit 2; }
for f in "${VG_LEGAL_FILES[@]}" docs/INSTALL_SERVER.md; do
	[ -s "${SRC}/${f}" ] || { echo "::error::${SRC}/${f} missing or empty (legal file / server install notes of the server ZIP)" >&2; exit 1; }
done
# Dev server overlays: checked BEFORE anything is built into a ZIP. A typo
# in a cvar name or a stray command must stop the release here instead of
# showing up on the dev server. The cvar names are looked up in the same
# tree (its src/). Without dev-profiles/ in the tree: an error for a tag
# that must carry them (the dev egg would silently fall back to the plain
# profile), a note for an older dev tag (dev1..dev3 shipped none).
DEV_PROFILES_DIR="${DEV_PROFILES_DIR:-${SRC}/dev-profiles}"
DP_RULE="$(vg_dev_profiles_rule "${TAG}")"
DP_PACK=0
if [ -d "${DEV_PROFILES_DIR}" ]; then
	DEV_PROFILES_SRC="${DEV_PROFILES_SRC:-${SRC}/src}" "${SCRIPT_DIR}/dev-profiles.sh" lint "${DEV_PROFILES_DIR}"
	DP_PACK=1
elif [ "${DP_RULE}" = required ]; then
	echo "::error::${DEV_PROFILES_DIR} missing: ${TAG} must ship the dev server overlays (the dev line's DEV_PIPELINE.md (private))" >&2
	exit 1
else
	echo "note: no ${DEV_PROFILES_DIR} - ${TAG} is packed without dev server overlays (rule: ${DP_RULE})"
fi
# Optional manual: exactly the pair fetch-manual.sh writes.
MANUAL=""
if [ -n "${VG_MANUAL_DIR:-}" ]; then
	shopt -s nullglob
	de=("${VG_MANUAL_DIR}"/vanguardmod-manual-*-de.pdf)
	shopt -u nullglob
	[ "${#de[@]}" -eq 1 ] || { echo "::error::VG_MANUAL_DIR ${VG_MANUAL_DIR}: want exactly one vanguardmod-manual-<mv>-de.pdf, found ${#de[@]}" >&2; exit 1; }
	MANUAL="${de[0]##*/vanguardmod-manual-}"
	MANUAL="${MANUAL%-de.pdf}"
	[ -s "${VG_MANUAL_DIR}/vanguardmod-manual-${MANUAL}.pdf" ] \
		|| { echo "::error::VG_MANUAL_DIR ${VG_MANUAL_DIR}: no vanguardmod-manual-${MANUAL}.pdf next to the German one" >&2; exit 1; }
fi
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd)"
PREBUILT="$(cd "${PREBUILT}" && pwd)"

# The pk3 must carry exactly the name the release tooling, FastDL and the
# eggs expect for this tag (the same round trip as build-all.yml's
# "Determine version").
PK3_NAME="$(vg_pk3_main "${TAG}")"
[ "$(basename "${PK3}")" = "${PK3_NAME}" ] \
	|| { echo "::error::pk3 '$(basename "${PK3}")' is not named ${PK3_NAME} (tag ${TAG})"; exit 1; }

# Every required platform's qagame + tvgame must be there; an optional one
# (macOS) is packed when present.
PLATFORMS=()
for p in "${VG_PLATFORMS[@]}"; do
	have=1
	for m in qagame tvgame; do
		[ -f "${PREBUILT}/mod-${p}/$(vg_mod_file "${p}" "${m}")" ] || have=0
	done
	if [ "${have}" -eq 1 ]; then
		PLATFORMS+=("${p}")
	elif vg_is_optional "${p}"; then
		echo "note: optional platform ${p} not in ${PREBUILT}, packed without it"
	else
		echo "::error::${PREBUILT}/mod-${p}/ lacks $(vg_mod_file "${p}" qagame) / $(vg_mod_file "${p}" tvgame) (required platform)"
		exit 1
	fi
done

# The optional platforms that are absent: verify-release-layout.sh may
# accept their absence (VG_SKIP_PLATFORMS), exactly like build-all.yml
# when the macOS job did not deliver.
SKIP=()
for p in "${VG_PLATFORMS[@]}"; do
	[[ " ${PLATFORMS[*]} " == *" ${p} "* ]] || SKIP+=("${p}")
done

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

# ---------------------------------------------------------------- server ZIP
# Same content as build-all.yml "Assemble server ZIP" (the entry order in
# the ZIP differs, which nothing reads).
ST="${WORK}/server"
mkdir -p "${ST}/vanguard"
# Server modules of every platform we have, loose in fs_game: the server
# dlopen()s the one matching its own platform (the pk3 has none).
for p in "${PLATFORMS[@]}"; do
	for m in qagame tvgame; do
		cp "${PREBUILT}/mod-${p}/$(vg_mod_file "${p}" "${m}")" "${ST}/vanguard/"
	done
done
cp "${PK3}" "${ST}/vanguard/"
# Dev convention (dev1-dev3): the mod menu shows the exact dev build (CI
# copies misc/description.txt instead, see the header). Must lie LOOSE
# next to the pk3 (FS_GetModList reads it with FS_SV_FOpenFileRead, which
# never opens pk3s).
echo "VanguardMod ${TAG}" >"${ST}/vanguard/description.txt"
# Plain Lua examples, cut out of the pk3: byte-identical to the copies the
# engine would otherwise load from the pk3 (the plain file wins, see
# build-all.yml), and from the same build by construction.
mkdir -p "${ST}/vanguard/lua/modes"
for f in "${VG_LUA_EXAMPLES[@]}"; do
	unzip -p "${PK3}" "lua/modes/${f}" >"${ST}/vanguard/lua/modes/${f}" 2>/dev/null \
		|| { echo "::error::${PK3##*/} has no lua/modes/${f} (Lua example the server ZIP must carry)"; exit 1; }
done
# Legal + install metadata of the tree the release was built from.
for f in "${VG_LEGAL_FILES[@]}"; do
	cp "${SRC}/${f}" "${ST}/"
done
cp "${SRC}/docs/INSTALL_SERVER.md" "${ST}/INSTALL.md"
if [ -n "${MANUAL}" ]; then
	mkdir -p "${ST}/manual"
	cp "${VG_MANUAL_DIR}/vanguardmod-manual-${MANUAL}.pdf" \
		"${VG_MANUAL_DIR}/vanguardmod-manual-${MANUAL}-de.pdf" "${ST}/manual/"
fi
# Dev server profile overlays, loose in vanguard/dev-profiles/ (the dev egg
# execs them from there through vanguard/dev.cfg; the engine reads configs
# from the plain mod directory). Same step as build-all.yml. The chmod
# below makes them 644 like every data file.
if [ "${DP_PACK}" -eq 1 ]; then
	mkdir -p "${ST}/vanguard/dev-profiles"
	for f in "${DEVPROFILE_FILES[@]}"; do
		cp "${DEV_PROFILES_DIR}/${f}" "${ST}/vanguard/dev-profiles/"
	done
fi
# What CI ships: directories 755, data 644, modules 755 (artifacts and
# git checkouts lose or vary the x bit, and a local umask may differ).
find "${ST}" -type d -exec chmod 755 {} +
find "${ST}" -type f -exec chmod 644 {} +
for p in "${PLATFORMS[@]}"; do
	for m in qagame tvgame; do
		chmod 755 "${ST}/vanguard/$(vg_mod_file "${p}" "${m}")"
	done
done
# Omni-bot runtime + nav overlay: the shared script, see the header. Last,
# because it refuses an existing omni-bot/ and sets its own permissions.
"${SCRIPT_DIR}/stage-omnibot.sh" "${ST}/vanguard"
# From inside the staging root, like CI (top-level legal files + vanguard/).
(cd "${ST}" && zip -q -r -X "${OUT}/vanguard-${TAG}-server.zip" .)

# --------------------------------------------------------- multiplatform ZIP
MP="${WORK}/multi"
mkdir -p "${MP}/vanguard"
cp "${PK3}" "${MP}/vanguard/"
chmod 644 "${MP}/vanguard/${PK3_NAME}"
for p in "${PLATFORMS[@]}"; do
	mkdir -p "${MP}/server-${p}"
	for m in qagame tvgame; do
		cp "${PREBUILT}/mod-${p}/$(vg_mod_file "${p}" "${m}")" "${MP}/server-${p}/"
	done
	chmod 755 "${MP}/server-${p}"/*
done
[ -z "${INSTALL_TXT}" ] || cp "${INSTALL_TXT}" "${MP}/INSTALL.txt"
# It ships GPL binaries too (the modules and the pk3): same legal files.
for f in "${VG_LEGAL_FILES[@]}"; do
	cp "${SRC}/${f}" "${MP}/"
done
find "${MP}" -maxdepth 1 -type f -exec chmod 644 {} +
(cd "${MP}" && zip -q -r -X "${OUT}/vanguard-${TAG}-multiplatform.zip" .)

# ------------------------------------------------------------------- checks
# The layout check CI runs on its own server ZIP (see the header).
VG_SKIP_PLATFORMS="${SKIP[*]}" VG_EXPECT_MANUAL="${MANUAL}" \
	"${SCRIPT_DIR}/verify-release-layout.sh" server-zip "${OUT}/vanguard-${TAG}-server.zip"
# Overlay files byte-identical inside the finished ZIP (catches a package
# file that overwrote ours as well as a lost copy).
"${SCRIPT_DIR}/verify-omnibot-nav.sh" "${OUT}/vanguard-${TAG}-server.zip"
# Same for the dev server overlays: the files in the ZIP = the tree's (or
# none when the tree has none, see above).
if [ "${DP_PACK}" -eq 1 ]; then
	"${SCRIPT_DIR}/dev-profiles.sh" verify-zip "${OUT}/vanguard-${TAG}-server.zip" "${DEV_PROFILES_DIR}"
fi
# Standalone pk3 + SHA256SUMS out of the server ZIP, then the full check
# (the Omni-bot runtime and the Lua examples of the server ZIP, the legal
# files of both ZIPs, checksums). Exit 1 on any problem.
"${SCRIPT_DIR}/release-assets.sh" generate "${OUT}" "${TAG}"

echo "== local dev release ${TAG}: upload set in ${OUT}"
ls -l "${OUT}"
