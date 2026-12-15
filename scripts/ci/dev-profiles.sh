#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# dev-profiles.sh — the DEV server profile overlays (dev-profiles/*.cfg):
# check the files, check that a server ZIP carries them unchanged, and say
# which release tags must / may / must not carry them.
#
# DEV-ONLY: dev-profiles/ exists only in the private vanguard-dev repo (see
# the dev line's DEV_PIPELINE.md (private), "Dev server profile overlays"). In a stable tree the
# directory is gone (the dev line strips it), and this script then only
# confirms that a server ZIP carries no overlay either.
#
# Usage (executed):
#   scripts/ci/dev-profiles.sh lint [<dir>]
#       Check the overlay files in <dir> (default: dev-profiles/ of this
#       checkout). Exit 1 (one ::error:: line per problem) unless:
#         * the directory holds exactly DEVPROFILE_FILES, nothing else
#           (the packaging copies every *.cfg, and the egg looks for these
#           names; a stray file would ship, a missing one would silently
#           drop a profile's dev features);
#         * every line is blank, a // comment, or ONE
#               set|seta|sets <cvar> "<value>"   [// comment]
#           with a cvar name the source registers somewhere under src/
#           (a quoted "<cvar>" string; catches typos and renamed cvars) and a
#           value without '"' or ';'. No other command is allowed, so an
#           overlay can never run exec/map/vstr/quit, never stop a server,
#           and the egg's count of "settings applied" is exact;
#         * no cvar is set twice in one file (the later line would silently
#           win, the reader sees the first);
#         * ASCII only, LF line ends (the files go through the engine's
#           config parser on every platform).
#       Prints "<file>: N setting(s)" per file.
#       DEV_PROFILES_SRC overrides the src/ directory searched for cvar
#       names (tests use a fixture tree).
#
#   scripts/ci/dev-profiles.sh verify-zip <vanguard-vX-server.zip> [<dir>]
#       With <dir> (default dev-profiles/ of this checkout) present: the ZIP
#       must carry vanguard/dev-profiles/<file> for every file in <dir>,
#       byte-identical, and nothing else under vanguard/dev-profiles/.
#       Without <dir> (a stable tree): the ZIP must carry no
#       vanguard/dev-profiles/ at all. Run on the freshly assembled ZIP by
#       build-all.yml and scripts/ci/package-dev-local.sh. Not part of
#       release-assets.sh on purpose: that check also runs on already
#       published ZIPs with the CURRENT checkout (backfill-macos.sh), and an
#       older ZIP cannot carry today's overlay bytes. release-assets.sh only
#       checks presence by tag (vg_dev_profiles_rule below).
#
# Sourced (by scripts/ci/release-assets.sh): defines DEVPROFILE_FILES
# and vg_dev_profiles_rule, runs nothing.
#
# Tested by the dev line's tests/devprofiles/run_tests.sh (private) and, for the
# stable tree, by tests/releaseassets/run_tests.sh. Needs bash 4+, grep, unzip,
# cmp.

# The overlay set: one file for every profile plus the common part. Keep in
# step with the dev egg (pterodactyl-dev egg-dev/install-dev.sh, function
# dev_overlay: it execs common.cfg, then <SERVER_PROFILE>.cfg) and with the
# official profiles of vanguard-tools (official-servers/instances/).
# shellcheck disable=SC2034  # used by the scripts that source this file
DEVPROFILE_FILES=(common.cfg cup.cfg fun.cfg insanity.cfg)

# vg_dev_profiles_rule <tag>: what a server ZIP of <tag> must do about
# vanguard/dev-profiles/. Prints one word:
#   required   a dev tag (vX.Y.Z-devN...) from v0.25.0-dev4 on: the dev
#              build ships the overlay set (the dev egg applies it);
#   optional   an older dev tag (v0.25.0-dev1..dev3 predate the overlay;
#              backfill-macos.sh may re-check such a published ZIP);
#   forbidden  every other tag (vX.Y.Z, -rcN, ...): the stable line, which
#              must never carry a dev overlay (the files would name cvars a
#              stable build does not have, and they are private).
vg_dev_profiles_rule() {
	local tag="$1"
	if [[ "${tag}" =~ ^v([0-9]+)\.([0-9]+)\.([0-9]+)-dev([0-9]+)([.+-].*)?$ ]]; then
		local x="${BASH_REMATCH[1]}" y="${BASH_REMATCH[2]}" z="${BASH_REMATCH[3]}" n="${BASH_REMATCH[4]}"
		# 10# : a leading zero must not turn the number octal.
		local base=$((10#${x} * 1000000 + 10#${y} * 1000 + 10#${z}))
		# v0.25.0 = 25000; the overlay arrived with its dev4.
		if [ "${base}" -gt 25000 ] || { [ "${base}" -eq 25000 ] && [ "$((10#${n}))" -ge 4 ]; }; then
			echo required
		else
			echo optional
		fi
	else
		echo forbidden
	fi
}

# Everything below runs only when the script is executed, not sourced.
if [ "${BASH_SOURCE[0]}" != "$0" ]; then
	return 0
fi

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

usage() {
	echo "usage: $0 lint [<dir>] | verify-zip <server.zip> [<dir>]" >&2
	exit 2
}

ERRORS=0
err() { echo "::error::dev profiles: $*"; ERRORS=$((ERRORS + 1)); }

# ------------------------------------------------------------------- lint
do_lint() {
	local dir="$1" src="${DEV_PROFILES_SRC:-${ROOT}/src}" f name base n line total=0
	[ -d "${dir}" ] || { err "${dir} is not a directory"; return; }
	[ -d "${src}" ] || { err "${src} (cvar source tree) is not a directory"; return; }

	# Exactly the expected set: nothing missing, nothing extra.
	for base in "${DEVPROFILE_FILES[@]}"; do
		[ -f "${dir}/${base}" ] || err "${dir}/${base} missing"
	done
	shopt -s nullglob dotglob
	for f in "${dir}"/*; do
		base="${f##*/}"
		case " ${DEVPROFILE_FILES[*]} " in
			*" ${base} "*) ;;
			*) err "${dir}/${base}: unexpected file (only ${DEVPROFILE_FILES[*]} belong here)" ;;
		esac
	done
	shopt -u nullglob dotglob

	# The cvar names the source knows: every quoted identifier-like string
	# under src/ that could be a cvar. Collected once, then looked up per
	# line (one grep over the tree per cvar would take seconds per file).
	local -A known=() seen=()
	local ln body
	while IFS= read -r name; do
		known["${name,,}"]=1
	done < <(grep -rhoE --include='*.c' --include='*.h' --include='*.cpp' \
		'"[A-Za-z_][A-Za-z0-9_]*"' "${src}" | tr -d '"' | sort -u)

	for base in "${DEVPROFILE_FILES[@]}"; do
		f="${dir}/${base}"
		[ -f "${f}" ] || continue
		if LC_ALL=C grep -q $'\r' "${f}"; then
			err "${base}: CR line ends (use LF)"
		fi
		if LC_ALL=C grep -qP '[^\x00-\x7F]' "${f}"; then
			err "${base}: non-ASCII characters (line $(LC_ALL=C grep -nP '[^\x00-\x7F]' "${f}" | head -n1 | cut -d: -f1))"
		fi
		# Per file: which cvar was set on which line (duplicates).
		seen=()
		n=0
		ln=0
		# The regex for a setting line. Group 2 = the cvar name, group 3 = the
		# value. Anything after the closing quote may only be a // comment.
		local re='^(set|seta|sets)[[:blank:]]+([A-Za-z_][A-Za-z0-9_]*)[[:blank:]]+"([^";]*)"[[:blank:]]*(//.*)?$'
		while IFS= read -r line || [ -n "${line}" ]; do
			ln=$((ln + 1))
			line="${line%$'\r'}"
			# Leading blanks are fine (the engine ignores them).
			body="${line#"${line%%[![:blank:]]*}"}"
			case "${body}" in
				'' | //*) continue ;;
			esac
			if [[ ! "${body}" =~ ${re} ]]; then
				err "${base}:${ln}: not a 'set|seta|sets <cvar> \"<value>\"' line (no other commands, no ';' or '\"' in the value): ${body}"
				continue
			fi
			name="${BASH_REMATCH[2]}"
			# Cvar names are case-insensitive in the engine.
			if [ -z "${known["${name,,}"]:-}" ]; then
				err "${base}:${ln}: cvar ${name} is not registered anywhere under src/ (typo, or renamed in the code?)"
			fi
			if [ -n "${seen["${name,,}"]:-}" ]; then
				err "${base}:${ln}: ${name} is already set on line ${seen["${name,,}"]}"
			else
				seen["${name,,}"]="${ln}"
			fi
			n=$((n + 1))
		done <"${f}"
		echo "   ${base}: ${n} setting(s)"
		total=$((total + n))
	done
	if [ "${ERRORS}" -eq 0 ]; then
		echo "== dev profiles ${dir}: OK (${#DEVPROFILE_FILES[@]} files, ${total} setting(s))"
	fi
}

# ------------------------------------------------------------- verify-zip
do_verify_zip() {
	local zip="$1" dir="$2" list base entry
	[ -f "${zip}" ] || { err "${zip} does not exist"; return; }
	# Captured first, then grepped: `unzip | grep -q` under pipefail fails
	# when grep exits early (same note as release-assets.sh).
	list="$(unzip -Z1 "${zip}" 2>/dev/null)" || { err "${zip} is not a readable ZIP"; return; }
	if [ ! -d "${dir}" ]; then
		# Stable tree: no overlay may be in the ZIP.
		if grep -q '^vanguard/dev-profiles/' <<<"${list}"; then
			err "$(basename "${zip}") carries vanguard/dev-profiles/, but this tree has no dev-profiles/ (stable): a dev overlay must never ship in a stable ZIP"
		else
			echo "== dev profiles: $(basename "${zip}") carries none (no dev-profiles/ in this tree)"
		fi
		return
	fi
	# Every repo file inside, byte-identical.
	for base in "${DEVPROFILE_FILES[@]}"; do
		entry="vanguard/dev-profiles/${base}"
		if ! grep -qxF -- "${entry}" <<<"${list}"; then
			err "$(basename "${zip}") has no ${entry}"
		elif ! unzip -p "${zip}" "${entry}" | cmp -s - "${dir}/${base}"; then
			err "$(basename "${zip}"): ${entry} differs from ${dir}/${base}"
		fi
	done
	# Nothing else under vanguard/dev-profiles/ (directory entries aside).
	while IFS= read -r entry; do
		base="${entry#vanguard/dev-profiles/}"
		[ -n "${base}" ] || continue
		case " ${DEVPROFILE_FILES[*]} " in
			*" ${base} "*) ;;
			*) err "$(basename "${zip}"): unexpected ${entry}" ;;
		esac
	done < <(grep '^vanguard/dev-profiles/' <<<"${list}" || true)
	if [ "${ERRORS}" -eq 0 ]; then
		echo "== dev profiles: $(basename "${zip}") carries vanguard/dev-profiles/ = ${dir} (${#DEVPROFILE_FILES[@]} files)"
	fi
}

[ $# -ge 1 ] || usage
case "$1" in
	lint)
		[ $# -le 2 ] || usage
		do_lint "${2:-${ROOT}/dev-profiles}"
		;;
	verify-zip)
		[ $# -ge 2 ] && [ $# -le 3 ] || usage
		do_verify_zip "$2" "${3:-${ROOT}/dev-profiles}"
		;;
	*) usage ;;
esac
[ "${ERRORS}" -eq 0 ] || { echo "== dev profiles: ${ERRORS} problem(s)"; exit 1; }
