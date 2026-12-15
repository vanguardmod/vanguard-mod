#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# release-assets.sh — the standalone mod pk3 and the SHA256SUMS file of a
# GitHub Release: generate them from the release ZIPs, and check that
# every copy of the pk3 and every checksum agree.
#
# Usage:
#   scripts/ci/release-assets.sh generate <dir> <tag>
#   scripts/ci/release-assets.sh check    <dir> <tag>
#
#   <dir>  directory with the release's ZIPs, named
#          vanguard-<tag>-<kind>.zip (<kind> = letters/digits only:
#          server, client, multiplatform, ...)
#   <tag>  the release tag, e.g. v0.25.0 or v0.25.0-dev3
#
#   generate  extracts vanguard/<main pk3> out of vanguard-<tag>-server.zip
#             to <dir>/<main pk3> (the standalone release asset), writes
#             <dir>/SHA256SUMS, and then runs `check`: a generated set is
#             never handed on unchecked.
#   check     exits 1 (one ::error:: line per problem) unless ALL of this
#             holds:
#               * vanguard-<tag>-server.zip exists and carries
#                 vanguard/<main pk3>;
#               * the server ZIP carries the Omni-bot runtime (see
#                 "OMNI-BOT" below): vanguard/omni-bot/<bot library> of
#                 every platform whose qagame uses Omni-bot, plus files
#                 in vanguard/omni-bot/global_scripts/ and
#                 vanguard/omni-bot/et/nav/;
#               * the server ZIP carries the plain Lua game-mode examples
#                 (vanguard/lua/modes/<name>, byte-identical to
#                 lua/modes/<name> in the main pk3) for every name of
#                 VG_LUA_EXAMPLES the pk3 has, and EVERY ZIP carries the
#                 legal files of VG_LEGAL_FILES at its top level (see
#                 "LUA EXAMPLES + LEGAL FILES" below);
#               * the dev server profile overlays follow the tag (see
#                 "DEV OVERLAYS" below): a dev server ZIP from
#                 v0.25.0-dev4 on carries vanguard/dev-profiles/<file>
#                 for every overlay file, and no ZIP of a stable tag
#                 carries vanguard/dev-profiles/ at all;
#               * every other vanguard-<tag>-<kind>.zip (the client ZIP of
#                 release.yml, the -multiplatform.zip of a local dev
#                 release) carries a byte-identical vanguard/<main pk3>;
#                 likewise the macOS backfill's modules pk3 as soon as
#                 one ZIP has it (catches a half-done re-cut);
#               * <dir>/<main pk3> exists and is byte-identical to them;
#               * SHA256SUMS has exactly one well-formed line per payload
#                 file (the standalone pk3 + every ZIP), every hash
#                 matches, and there is no line for anything else (a file
#                 that is not there, a stale name, a manual PDF);
#               * `sha256sum -c --strict SHA256SUMS` passes in <dir>
#                 (exactly what a user runs after downloading).
#   Exit 2 = usage error.
#
# Called by .github/workflows/release.yml (job publish, right before the
# release is created) and scripts/ci/backfill-macos.sh (after it re-cut
# the ZIPs, before it uploads anything, also in --dry-run). Tested by
# tests/releaseassets/run_tests.sh. Needs bash 4+, unzip and sha256sum
# (GNU coreutils).
#
# WHY THE TOOLING OWNS THESE TWO FILES
#   Up to v0.24.1 release.yml published only the ZIPs (+ manual PDFs); the
#   standalone vanguard_v*.pk3 and SHA256SUMS were attached by hand. When
#   the v0.24.1 ZIPs were re-cut a day after publishing, nobody refreshed
#   the two hand-made files: the standalone pk3 and the SHA256SUMS lines
#   described the OLD build until they were fixed by hand. A stale pk3
#   with the same name is exactly what makes a pure server and a client
#   disagree (endless re-download), so every tool that writes the ZIPs now
#   rewrites both files from those ZIPs, and this check refuses to let
#   them disagree.
#
# WHAT SHA256SUMS COVERS (and why the manual PDFs are not in it)
#   The standalone pk3 and every vanguard-<tag>-<kind>.zip: the files a
#   server admin or player installs, and the only assets the release
#   tooling ever re-cuts. The manual PDFs are deliberately left out:
#     * they are byte-for-byte copies of the vanguard-manual release's
#       assets (the packaging job checks that), so that release is their
#       source of truth, and they are also inside the server ZIP, whose
#       checksum IS listed;
#     * a backfill never touches them, so listing them would force it to
#       download ~120 MB of PDFs (or copy old, unverified lines) only to
#       write the same lines again;
#     * it is the set of the hand-made v0.24.1 file (pk3, client ZIP,
#       server ZIP), so anything that already reads it sees no change.
#   GitHub also shows a SHA-256 digest for every asset, PDFs included.
#
# OMNI-BOT
#   v0.25.0-dev1/-dev2/-dev3 were packaged locally (the CI artifact quota
#   was exhausted) by a hand-written script that left vanguard/omni-bot/
#   out of the server ZIP; this check only compared pk3s and checksums and
#   let it through. The Pterodactyl eggs replace the installed omni-bot/
#   with the package's, so a reinstall with such a ZIP removed the bots
#   ("Omni-bot: Looking for .../omnibot_et.x86_64.so, not found"). Every
#   release path runs this script (release.yml, backfill-macos.sh, a local
#   dev release), so it is the one place that refuses such a ZIP. The
#   library names come from scripts/ci/mod-platforms.sh (vg_has_omnibot,
#   vg_omnibot_file), the same list verify-release-layout.sh checks with
#   file types; here only presence is checked, so the test can use fake
#   ZIPs and no binary tools are needed. The nav overlay files themselves
#   are NOT checked here (scripts/ci/verify-omnibot-nav.sh does that in
#   the packaging): backfill-macos.sh runs this check on old published
#   ZIPs, which cannot carry overlay files added after their release.
#   With no platform built with Omni-bot (the documented fallback in
#   docs/CI.md "Omni-Bot mirror unreachable": vg_has_omnibot taught to
#   say no) nothing is required.
#
# LUA EXAMPLES + LEGAL FILES
#   The same local packaging of v0.25.0-dev1..dev3 also left out the
#   plain Lua examples (vanguard/lua/modes/, what dev-server admins test
#   game modes with) and the legal files (LICENSE, COPYING.txt =
#   the full GPL text, COPYRIGHT, NOTICE, ACKNOWLEDGEMENTS.md), which the
#   GPL asks us to ship with the binaries in every ZIP. Both lists come
#   from scripts/ci/release-layout.sh, the file build-all.yml and
#   scripts/ci/package-dev-local.sh pack from, so the check and the
#   packaging cannot drift apart. The Lua examples are required only
#   when the main pk3 itself carries them (lua/modes/<name>): an older
#   release without them (before v0.21.0) has nothing to compare. Presence
#   only for the legal files (their text is the repository's, not built).
#   verify-release-layout.sh checks the same files for the server and
#   client ZIP in the packaging; here they are checked for every ZIP of
#   the release, the -multiplatform ZIP of a local dev release included.
#
# DEV OVERLAYS
#   vanguard/dev-profiles/*.cfg (DEV-ONLY, the dev line's DEV_PIPELINE.md (private) "Dev server
#   profile overlays") switch on a dev build's new features on the dev
#   server; the Pterodactyl dev egg runs them after the official profile.
#   A dev ZIP without them would silently give the dev server the plain
#   stable profile, and a stable ZIP with them would publish private dev
#   settings naming cvars the stable build does not have. Which tags need
#   them is decided by vg_dev_profiles_rule (scripts/ci/dev-profiles.sh,
#   sourced): required for dev tags from v0.25.0-dev4 on, optional for the
#   older dev tags (published before the overlay existed; a backfill may
#   re-check them), forbidden for every other tag. Only presence is
#   checked here, for the same reason as the nav overlay above: the bytes
#   are compared with the checkout right after packaging
#   (dev-profiles.sh verify-zip), never on a published older ZIP.
#
# PK3 NAME
#   scripts/ci/pk3-name.sh: zero-padded since v0.16.0
#   (vanguard_v000.025.000.pk3). For an older release whose server ZIP has
#   the plain name (vanguard_v0.15.0.pk3) that name is used instead, the
#   same fallback as backfill-macos.sh, decided by what the ZIP contains.
#
# ZIP SELECTION
#   Only vanguard-<tag>-<kind>.zip with <kind> made of letters/digits.
#   That keeps another release's files out when several lie in one
#   directory: for tag v0.25.0, vanguard-v0.25.0-dev2-server.zip has the
#   kind "dev2-server" and is ignored.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=scripts/ci/pk3-name.sh
. "${SCRIPT_DIR}/pk3-name.sh"
# Platform list + Omni-bot library names (see "OMNI-BOT" above).
# shellcheck source=scripts/ci/mod-platforms.sh
. "${SCRIPT_DIR}/mod-platforms.sh"
# VG_LUA_EXAMPLES + VG_LEGAL_FILES (see "LUA EXAMPLES + LEGAL FILES").
# shellcheck source=scripts/ci/release-layout.sh
. "${SCRIPT_DIR}/release-layout.sh"
# Dev overlay file list + the per-tag rule (see "DEV OVERLAYS" above).
# shellcheck source=scripts/ci/dev-profiles.sh
. "${SCRIPT_DIR}/dev-profiles.sh"

usage() {
	echo "usage: $0 generate|check <dir> <tag>" >&2
	exit 2
}

[ $# -eq 3 ] || usage
CMD="$1"
case "${CMD}" in generate|check) ;; *) usage ;; esac
[ -d "$2" ] || { echo "::error::$2 is not a directory" >&2; exit 2; }
DIR="$(cd "$2" && pwd)"
TAG="$3"
# The tag becomes part of file names and glob patterns: no glob or path
# characters (same rule as release.yml and backfill-macos.sh).
[[ "${TAG}" =~ ^v[0-9A-Za-z.+-]+$ ]] || { echo "::error::invalid tag '${TAG}'" >&2; exit 2; }

SERVER_ZIP="vanguard-${TAG}-server.zip"
SUMS="SHA256SUMS"

# sha_file <path>: sha256 of a file.
sha_file() {
	sha256sum "$1" | cut -d' ' -f1
}

# zip_list <zip>: entry names, one per line. Captured into a variable by
# the callers before grepping: `unzip | grep -q` under pipefail fails
# when grep exits early and unzip gets SIGPIPE (same note as in
# backfill-macos.sh).
zip_list() {
	unzip -Z1 "$1" 2>/dev/null
}

# zip_has <entry list> <entry>: exit 0 if the list names the entry.
zip_has() {
	grep -qxF -- "$2" <<<"$1"
}

# sha_entry <zip> <entry>: sha256 of one entry, without extracting to disk.
# Only called after zip_has said the entry exists.
sha_entry() {
	unzip -p "$1" "$2" | sha256sum | cut -d' ' -f1
}

# Release ZIPs of THIS tag, sorted bytewise (stable SHA256SUMS order).
ZIPS=()
shopt -s nullglob
for z in "${DIR}/vanguard-${TAG}-"*.zip; do
	kind="${z##*/vanguard-"${TAG}"-}"
	kind="${kind%.zip}"
	[[ "${kind}" =~ ^[A-Za-z0-9]+$ ]] && ZIPS+=("${z##*/}")
done
shopt -u nullglob
if [ "${#ZIPS[@]}" -gt 0 ]; then
	mapfile -t ZIPS < <(printf '%s\n' "${ZIPS[@]}" | LC_ALL=C sort)
fi

[ -f "${DIR}/${SERVER_ZIP}" ] || { echo "::error::${DIR}/${SERVER_ZIP} missing - nothing to take the pk3 from"; exit 1; }
SERVER_LIST="$(zip_list "${DIR}/${SERVER_ZIP}")" \
	|| { echo "::error::${SERVER_ZIP} is not a readable ZIP"; exit 1; }

# Main + modules pk3 name: padded (v0.16.0+), or the plain name of an
# older release if that is what its server ZIP carries (see header).
PK3="$(vg_pk3_main "${TAG}")"
MODS="$(vg_pk3_modules "${TAG}")"
if ! zip_has "${SERVER_LIST}" "vanguard/${PK3}" && zip_has "${SERVER_LIST}" "vanguard/$(vg_pk3_legacy "${TAG}")"; then
	PK3="$(vg_pk3_legacy "${TAG}")"
	MODS="zzz_vanguard_modules_${TAG}.pk3"
fi

# ---------------------------------------------------------------- check
do_check() {
	local errors=0 z list ref_sha="" mods_sha="" mods_zip="" sha
	err() { echo "::error::release assets ${TAG}: $*"; errors=$((errors + 1)); }

	echo "== release assets ${TAG} in ${DIR}"
	# 1. The main pk3 in the server ZIP is the reference: it is what the
	#    game-server egg installs and what FastDL serves.
	if zip_has "${SERVER_LIST}" "vanguard/${PK3}"; then
		ref_sha="$(sha_entry "${DIR}/${SERVER_ZIP}" "vanguard/${PK3}")"
		echo "   ${SERVER_ZIP}: vanguard/${PK3} ${ref_sha}"
	else
		err "${SERVER_ZIP} has no vanguard/${PK3}"
	fi

	# 1b. The server ZIP carries the Omni-bot runtime (see "OMNI-BOT" in
	#     the header for why this lives here).
	local p ob any_ob=0 sub ob_errors="${errors}"
	for p in "${VG_PLATFORMS[@]}"; do
		vg_has_omnibot "${p}" || continue
		any_ob=1
		ob="vanguard/omni-bot/$(vg_omnibot_file "${p}")"
		zip_has "${SERVER_LIST}" "${ob}" \
			|| err "${SERVER_ZIP} has no ${ob} (Omni-bot runtime for ${p}: its bots would not load)"
	done
	if [ "${any_ob}" -eq 1 ]; then
		# At least one FILE below each directory (an entry with
		# something after the slash), not just a directory entry.
		for sub in global_scripts et/nav; do
			grep -q "^vanguard/omni-bot/${sub}/." <<<"${SERVER_LIST}" \
				|| err "${SERVER_ZIP} has no vanguard/omni-bot/${sub}/ files (incomplete Omni-bot runtime)"
		done
		# Only errors of THIS block suppress the OK line.
		[ "${errors}" -gt "${ob_errors}" ] || echo "   ${SERVER_ZIP}: Omni-bot runtime present (vanguard/omni-bot/)"
	fi

	# 1c. The plain Lua examples of the server ZIP = the pk3's copies (see
	#     "LUA EXAMPLES + LEGAL FILES"). The pk3 is cut out of the server
	#     ZIP into a temp file once: unzip cannot read a ZIP inside a ZIP.
	if [ -n "${ref_sha}" ]; then
		local pk3tmp pk3list name want_sha lua_errors="${errors}" nlua=0
		pk3tmp="$(mktemp)"
		pk3list=""
		if unzip -p "${DIR}/${SERVER_ZIP}" "vanguard/${PK3}" >"${pk3tmp}"; then
			pk3list="$(zip_list "${pk3tmp}")" || pk3list=""
		fi
		for name in "${VG_LUA_EXAMPLES[@]}"; do
			zip_has "${pk3list}" "lua/modes/${name}" || continue
			nlua=$((nlua + 1))
			want_sha="$(sha_entry "${pk3tmp}" "lua/modes/${name}")"
			if ! zip_has "${SERVER_LIST}" "vanguard/lua/modes/${name}"; then
				err "${SERVER_ZIP} has no vanguard/lua/modes/${name} (plain copy of the pk3's Lua game-mode example, docs/LUA.md)"
			elif [ "$(sha_entry "${DIR}/${SERVER_ZIP}" "vanguard/lua/modes/${name}")" != "${want_sha}" ]; then
				# The engine prefers the plain file, so a different one
				# would replace the script the release was tested with.
				err "${SERVER_ZIP}: vanguard/lua/modes/${name} differs from lua/modes/${name} in ${PK3}"
			fi
		done
		rm -f "${pk3tmp}"
		if [ "${nlua}" -eq 0 ]; then
			echo "   ${PK3} has no Lua examples (lua/modes/), not checked"
		elif [ "${errors}" -eq "${lua_errors}" ]; then
			echo "   ${SERVER_ZIP}: ${nlua} Lua example(s) in vanguard/lua/modes/ = the pk3's"
		fi
	fi

	# 1d. The legal files at the top level of EVERY ZIP. A ZIP that is
	#     not readable is reported once, by 2. below.
	local legal_errors="${errors}" f
	for z in "${ZIPS[@]}"; do
		list="$(zip_list "${DIR}/${z}")" || continue
		for f in "${VG_LEGAL_FILES[@]}"; do
			zip_has "${list}" "${f}" \
				|| err "${z} has no ${f} (legal file, scripts/ci/release-layout.sh: the GPL binaries need the licence text)"
		done
	done
	[ "${errors}" -gt "${legal_errors}" ] || echo "   legal files in every ZIP: ${VG_LEGAL_FILES[*]}"

	# 1e. Dev server profile overlays (see "DEV OVERLAYS" in the header).
	#     The "forbidden" half is checked per ZIP in loop 2 below (every
	#     ZIP of a stable tag, the client ZIP too).
	local dp_rule dp dp_errors="${errors}"
	dp_rule="$(vg_dev_profiles_rule "${TAG}")"
	if [ "${dp_rule}" = required ]; then
		for dp in "${DEVPROFILE_FILES[@]}"; do
			zip_has "${SERVER_LIST}" "vanguard/dev-profiles/${dp}" \
				|| err "${SERVER_ZIP} has no vanguard/dev-profiles/${dp} (dev server overlay; every dev build from v0.25.0-dev4 on ships the set, see the dev line's DEV_PIPELINE.md (private))"
		done
		[ "${errors}" -gt "${dp_errors}" ] || echo "   ${SERVER_ZIP}: dev server overlays present (vanguard/dev-profiles/)"
	fi

	# 2. Every ZIP carries the same main pk3 (and the same modules pk3
	#    once any ZIP has one).
	for z in "${ZIPS[@]}"; do
		if ! list="$(zip_list "${DIR}/${z}")"; then
			err "${z} is not a readable ZIP"
			continue
		fi
		# Stable tag: no dev overlay in any ZIP (see 1e).
		if [ "${dp_rule}" = forbidden ] && grep -q '^vanguard/dev-profiles/' <<<"${list}"; then
			err "${z} carries vanguard/dev-profiles/ but ${TAG} is not a dev tag: dev server overlays must never ship in a stable release"
		fi
		if [ "${z}" != "${SERVER_ZIP}" ]; then
			if zip_has "${list}" "vanguard/${PK3}"; then
				sha="$(sha_entry "${DIR}/${z}" "vanguard/${PK3}")"
				echo "   ${z}: vanguard/${PK3} ${sha}"
				[ -z "${ref_sha}" ] || [ "${sha}" = "${ref_sha}" ] \
					|| err "${z}: vanguard/${PK3} differs from the one in ${SERVER_ZIP} (${sha} != ${ref_sha})"
			else
				err "${z} has no vanguard/${PK3}"
			fi
		fi
		if zip_has "${list}" "vanguard/${MODS}"; then
			sha="$(sha_entry "${DIR}/${z}" "vanguard/${MODS}")"
			if [ -z "${mods_sha}" ]; then
				mods_sha="${sha}" mods_zip="${z}"
			elif [ "${sha}" != "${mods_sha}" ]; then
				err "${z}: vanguard/${MODS} differs from the one in ${mods_zip}"
			fi
		fi
	done
	if [ -n "${mods_sha}" ]; then
		# A modules pk3 in one ZIP but not in another = a re-cut that only
		# reached some of the ZIPs.
		for z in "${ZIPS[@]}"; do
			list="$(zip_list "${DIR}/${z}")" || continue
			zip_has "${list}" "vanguard/${MODS}" \
				|| err "${z} has no vanguard/${MODS}, but ${mods_zip} has"
		done
	fi

	# 3. The standalone pk3 = the one inside the ZIPs.
	local -A want=()
	if [ -f "${DIR}/${PK3}" ]; then
		want["${PK3}"]="$(sha_file "${DIR}/${PK3}")"
		echo "   standalone ${PK3} ${want["${PK3}"]}"
		[ -z "${ref_sha}" ] || [ "${want["${PK3}"]}" = "${ref_sha}" ] \
			|| err "standalone ${PK3} differs from vanguard/${PK3} in ${SERVER_ZIP} (${want["${PK3}"]} != ${ref_sha})"
	else
		err "standalone ${PK3} missing in ${DIR}"
	fi
	for z in "${ZIPS[@]}"; do
		want["${z}"]="$(sha_file "${DIR}/${z}")"
	done

	# 4. SHA256SUMS: one well-formed line per payload file, nothing else.
	#    Format of sha256sum: "<64 hex>  <name>" (text mode) or
	#    "<64 hex> *<name>" (binary mode); a name is a plain file name.
	local -A seen=()
	local re='^([0-9a-fA-F]{64}) [ *]([^/\\]+)$' line n=0 h f
	if [ ! -f "${DIR}/${SUMS}" ]; then
		err "${SUMS} missing in ${DIR}"
	else
		while IFS= read -r line || [ -n "${line}" ]; do
			n=$((n + 1))
			if [[ ! "${line}" =~ ${re} ]]; then
				err "${SUMS} line ${n} is not '<sha256>  <file name>': '${line}'"
				continue
			fi
			h="$(tr 'A-F' 'a-f' <<<"${BASH_REMATCH[1]}")"
			f="${BASH_REMATCH[2]}"
			if [ -n "${seen["${f}"]:-}" ]; then
				err "${SUMS} lists ${f} twice"
				continue
			fi
			seen["${f}"]=1
			if [ ! -f "${DIR}/${f}" ]; then
				err "${SUMS} lists ${f}, but there is no such file"
			elif [ -z "${want["${f}"]+set}" ]; then
				err "${SUMS} lists ${f}, which is not a release payload file (only the pk3 and vanguard-${TAG}-<kind>.zip belong in it)"
			elif [ "${h}" != "${want["${f}"]}" ]; then
				err "${SUMS}: ${f} is ${want["${f}"]}, the file says ${h} (stale after a re-cut?)"
			fi
		done <"${DIR}/${SUMS}"
		for f in "${!want[@]}"; do
			[ -n "${seen["${f}"]:-}" ] || err "${SUMS} has no line for ${f}"
		done
	fi

	# 5. What a user runs. Only when everything above passed (it would
	#    only repeat the same problems in its own words).
	if [ "${errors}" -eq 0 ]; then
		(cd "${DIR}" && sha256sum -c --strict --quiet "${SUMS}") \
			|| err "sha256sum -c --strict ${SUMS} failed"
	fi

	if [ "${errors}" -gt 0 ]; then
		echo "== release assets ${TAG}: ${errors} problem(s)"
		return 1
	fi
	echo "== release assets ${TAG}: consistent (${#ZIPS[@]} ZIP(s), ${PK3}, ${SUMS})"
}

# ------------------------------------------------------------- generate
do_generate() {
	zip_has "${SERVER_LIST}" "vanguard/${PK3}" \
		|| { echo "::error::${SERVER_ZIP} has no vanguard/${PK3}"; exit 1; }
	local old="" new
	# No half-written temp file may survive a failed run (it would sit
	# next to the real assets in a release directory).
	trap 'rm -f "${DIR}/${PK3}.tmp" "${DIR}/${SUMS}.tmp"' EXIT
	[ ! -f "${DIR}/${PK3}" ] || old="$(sha_file "${DIR}/${PK3}")"
	# The server ZIP is the source: its pk3 is what the egg installs and
	# FastDL serves, so the standalone asset is cut from exactly that.
	unzip -p "${DIR}/${SERVER_ZIP}" "vanguard/${PK3}" >"${DIR}/${PK3}.tmp"
	mv -f "${DIR}/${PK3}.tmp" "${DIR}/${PK3}"
	chmod 644 "${DIR}/${PK3}"
	new="$(sha_file "${DIR}/${PK3}")"
	if [ -n "${old}" ] && [ "${old}" != "${new}" ]; then
		# Not an error (the ZIP wins), but whoever put the old file there
		# should know it was stale.
		echo "::warning::replaced a different ${PK3} in ${DIR} (${old}) with the one from ${SERVER_ZIP} (${new})"
	fi
	# Standalone pk3 first, then the ZIPs in bytewise order, two spaces:
	# plain `sha256sum` output, the format of the hand-made v0.24.1 file.
	(cd "${DIR}" && sha256sum "${PK3}" "${ZIPS[@]}") >"${DIR}/${SUMS}.tmp"
	mv -f "${DIR}/${SUMS}.tmp" "${DIR}/${SUMS}"
	chmod 644 "${DIR}/${SUMS}"
	echo "== release assets ${TAG}: wrote ${PK3} and ${SUMS}:"
	sed 's/^/   /' "${DIR}/${SUMS}"
	do_check
}

case "${CMD}" in
	generate) do_generate ;;
	check)    do_check ;;
esac
