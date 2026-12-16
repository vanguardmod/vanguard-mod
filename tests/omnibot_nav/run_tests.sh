#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh — checks of the Omni-Bot navigation overlay
# (assets/omni-bot/, shipped into the server ZIP's
# vanguard/omni-bot/et/nav/) and of its release check
# scripts/ci/verify-omnibot-nav.sh.
#
# WHY: the overlay files are third-party data that Omni-Bot EXECUTES
# (.gm is GameMonkey script). They were reviewed once by hand
# (assets/omni-bot/PROVENANCE.md, "Review"); these checks make sure that
# review stays true:
#   1. every file in nav/ is in nav.sha256 and vice versa, and the
#      checksums match (a silently edited or added file fails);
#   2. every checksum is also written in PROVENANCE.md (a file without a
#      provenance entry fails);
#   3. no .gm script uses a file, OS, network or command-execution API
#      (denylist below) - normal map scripts only need the goal, route
#      and trigger API - nor a function Omni-Bot 0.93 removed;
#   4. the overlay is copied AFTER the package (ours win): since the
#      v0.25.0-dev3 re-pack that copy lives in scripts/ci/stage-omnibot.sh,
#      which build-all.yml and scripts/ci/package-dev-local.sh (local dev
#      releases) both call; both run verify-omnibot-nav.sh on the server
#      ZIP;
#   5. verify-omnibot-nav.sh accepts a correct ZIP and refuses a ZIP with
#      a missing file, with a package file in place of ours, an empty
#      manifest and a manifest line pointing outside et/nav/.
# Needs: bash, sha256sum, zip, unzip, grep.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OB="${ROOT}/assets/omni-bot"
NAV="${OB}/nav"
VERIFY="${ROOT}/scripts/ci/verify-omnibot-nav.sh"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

PASS=0
FAIL=0
ok()  { echo "ok   $*"; PASS=$((PASS + 1)); }
bad() { echo "FAIL $*"; FAIL=$((FAIL + 1)); }

# --- 1. manifest <-> files ----------------------------------------------
if (cd "${NAV}" && sha256sum --quiet -c "${OB}/nav.sha256"); then
	ok "nav.sha256 matches the files in nav/"
else
	bad "nav.sha256 does not match the files in nav/"
fi
listed="$(awk 'NF { print $2 }' "${OB}/nav.sha256" | sort)"
present="$(find "${NAV}" -mindepth 1 -maxdepth 1 -printf '%f\n' | sort)"
if [ "${listed}" = "${present}" ]; then
	ok "every file in nav/ is in nav.sha256 and vice versa"
else
	bad "nav/ and nav.sha256 list different files: $(diff <(echo "${listed}") <(echo "${present}") | grep '^[<>]' | tr '\n' ' ')"
fi
# Omni-Bot loads <map>.way + <map>.gm + <map>_goals.gm; a lone .gm
# without waypoints (or the reverse) is almost certainly a mistake.
for way in "${NAV}"/*.way; do
	m="$(basename "${way}" .way)"
	if [ -f "${NAV}/${m}.gm" ] && [ -f "${NAV}/${m}_goals.gm" ]; then
		ok "${m}: .way, .gm and _goals.gm present"
	elif [ "${m}" = 1v1dm ] && [ -f "${NAV}/${m}.gm" ]; then
		# Made for Omni-Bot 0.7: the goals are inside the .way, the
		# author shipped no _goals.gm (PROVENANCE.md, "1v1dm").
		ok "${m}: .way and .gm present (old format, no _goals.gm)"
	else
		bad "${m}: .way without its .gm / _goals.gm"
	fi
done

# --- 2. provenance --------------------------------------------------------
while read -r sum name; do
	[ -n "${sum}" ] || continue
	if grep -qF "${sum}" "${OB}/PROVENANCE.md"; then
		ok "PROVENANCE.md records ${name}"
	else
		bad "PROVENANCE.md has no entry with the sha256 of ${name}"
	fi
done <"${OB}/nav.sha256"

# --- 3. .gm content scan --------------------------------------------------
# Denylist of GameMonkey / Omni-Bot names that reach outside the bot's
# map logic: file access (File, the gm file library), OS / shell
# (System, system(), Shell, os., io.), executing console or script text
# (Exec*, dofile, RunScript, require/import), network (Http, Socket).
# Matched case-sensitively as GameMonkey is, with word boundaries so goal
# names like "PLANT_Door_controls" do not trip it.
DENY='\b(File|System|Shell|Http|Socket|dofile|RunScript|require|import)\b|\bExec[A-Za-z]*|\bsystem[[:space:]]*\(|\b(os|io)\.'
# One exact line is allowed: teuthonia_final.gm lets a bot soldier respawn
# near the end of the map. bot.ExecCommand sends a command as that bot
# client; "kill" only kills the bot itself. Any other use still fails.
ALLOW='bot\.ExecCommand\( "kill" \);'
for gm in "${NAV}"/*.gm; do
	hits="$(grep -nE "${DENY}" "${gm}" | grep -vE "^[0-9]+:[[:space:]]*${ALLOW}[[:space:]]*\$" || true)"
	if [ -z "${hits}" ]; then
		ok "$(basename "${gm}"): no file/OS/network/exec calls"
	else
		bad "$(basename "${gm}") uses a denied API: ${hits}"
	fi
done
# Functions the Omni-Bot 0.93 of the ETLegacy package no longer has.
# A call aborts the calling function ("attempt to call non function
# type"); in OnMapLoad that silently drops every goal and route set up
# after it (assets/omni-bot/PROVENANCE.md, adlernest_hns "Changes").
GONE='\bETUtil\.LimitToClass\b'
for gm in "${NAV}"/*.gm; do
	hits="$(grep -nE "${GONE}" "${gm}" || true)"
	if [ -z "${hits}" ]; then
		ok "$(basename "${gm}"): no calls to functions Omni-Bot 0.93 removed"
	else
		bad "$(basename "${gm}") calls a function Omni-Bot 0.93 no longer has: ${hits}"
	fi
done
# The denylist itself must fire (a regex typo would make step 3 pass
# vacuously).
printf 'x = System.Exec("rm");\n' >"${WORK}/evil.gm"
if grep -qE "${DENY}" "${WORK}/evil.gm"; then
	ok "denylist catches System.Exec"
else
	bad "denylist does not catch System.Exec"
fi

# --- 4. wiring: who copies the overlay, and in which order ---------------
# The copy itself is in scripts/ci/stage-omnibot.sh (one implementation for
# CI and the local dev packaging; v0.25.0-dev1..dev3 were packaged locally
# without any Omni-bot). Every grep ends in "|| true": under set -e a grep
# without a match would end the script silently instead of reporting.
SO="${ROOT}/scripts/ci/stage-omnibot.sh"
BA="${ROOT}/.github/workflows/build-all.yml"
PD="${ROOT}/scripts/ci/package-dev-local.sh"
# shellcheck disable=SC2016 # literal ${CACHE}/${OB}: we look for the text of the script
pkg_line="$( (grep -n 'cp -r "${CACHE}/omni-bot/\." "${OB}/"' "${SO}" || true) | head -n1 | cut -d: -f1)"
# shellcheck disable=SC2016 # literal ${NAV_SRC}/${OB}: script text
nav_line="$( (grep -n 'cp "${NAV_SRC}"/\* "${OB}/et/nav/"' "${SO}" || true) | head -n1 | cut -d: -f1)"
if [ -n "${pkg_line}" ] && [ -n "${nav_line}" ] && [ "${nav_line}" -gt "${pkg_line}" ]; then
	ok "stage-omnibot.sh copies the overlay after the Omni-Bot package"
else
	bad "stage-omnibot.sh: overlay copy missing or before the package copy (package ${pkg_line:-?}, overlay ${nav_line:-?})"
fi
# shellcheck disable=SC2016 # literal ${STAGING}: workflow text
if grep -q 'scripts/ci/stage-omnibot.sh "${STAGING}/vanguard"' "${BA}"; then
	ok "build-all.yml stages Omni-bot with stage-omnibot.sh"
else
	bad "build-all.yml does not call scripts/ci/stage-omnibot.sh for the server ZIP"
fi
if grep -q 'cp assets/omni-bot/nav' "${BA}"; then
	bad "build-all.yml copies the overlay itself again (must go through stage-omnibot.sh)"
else
	ok "build-all.yml has no second overlay copy of its own"
fi
# shellcheck disable=SC2016 # literal ${SCRIPT_DIR}/${ST}: script text
if grep -q '"${SCRIPT_DIR}/stage-omnibot.sh" "${ST}/vanguard"' "${PD}"; then
	ok "package-dev-local.sh stages Omni-bot with stage-omnibot.sh"
else
	bad "package-dev-local.sh does not call stage-omnibot.sh"
fi
# shellcheck disable=SC2016 # literal ${VERSION}: workflow text, not expanded here
if grep -q 'scripts/ci/verify-omnibot-nav.sh "vanguard-${VERSION}-server.zip"' "${BA}"; then
	ok "build-all.yml verifies the overlay in the server ZIP"
else
	bad "build-all.yml does not run verify-omnibot-nav.sh on the server ZIP"
fi
if grep -q 'verify-omnibot-nav.sh' "${PD}"; then
	ok "package-dev-local.sh verifies the overlay in the server ZIP"
else
	bad "package-dev-local.sh does not run verify-omnibot-nav.sh"
fi

# --- 5. verify-omnibot-nav.sh --------------------------------------------
# A minimal server ZIP: the package's et/nav/ with an unrelated file, our
# overlay on top. Built the same way build-all.yml does (copy, then zip).
mkzip() { # mkzip <name> - zips ${WORK}/stage into ${WORK}/<name>.zip
	(cd "${WORK}/stage" && zip -qr "${WORK}/$1.zip" .)
}
fresh_stage() {
	rm -rf "${WORK}/stage"
	mkdir -p "${WORK}/stage/vanguard/omni-bot/et/nav"
	echo "package nav" >"${WORK}/stage/vanguard/omni-bot/et/nav/oasis.way"
	cp "${NAV}"/* "${WORK}/stage/vanguard/omni-bot/et/nav/"
}
expect_pass() { if "${VERIFY}" "$@" >"${WORK}/out" 2>&1; then ok "verify passes: $*"; else bad "verify should pass: $* ($(cat "${WORK}/out"))"; fi; }
expect_fail() { # expect_fail <what> <grep pattern> <args...>
	local what="$1" pat="$2"
	shift 2
	if "${VERIFY}" "$@" >"${WORK}/out" 2>&1; then
		bad "verify should fail: ${what}"
	elif grep -q "${pat}" "${WORK}/out"; then
		ok "verify fails: ${what}"
	else
		bad "verify failed for the wrong reason (${what}): $(cat "${WORK}/out")"
	fi
}

fresh_stage
mkzip good
expect_pass "${WORK}/good.zip"

fresh_stage
rm "${WORK}/stage/vanguard/omni-bot/et/nav/adlernest_hns.way"
mkzip missing
expect_fail "overlay file missing" "missing vanguard/omni-bot/et/nav/adlernest_hns.way" "${WORK}/missing.zip"

fresh_stage
# What a reversed copy order would produce: the package's own file of the
# same name in place of ours.
echo "package's own adlernest_hns waypoints" >"${WORK}/stage/vanguard/omni-bot/et/nav/adlernest_hns.way"
mkzip replaced
expect_fail "package file instead of ours" "is not our file" "${WORK}/replaced.zip"

: >"${WORK}/empty.sha256"
expect_fail "empty manifest" "lists no files" "${WORK}/good.zip" "${WORK}/empty.sha256"

printf '%s  ../../../etc/passwd\n' "$(printf '0%.0s' $(seq 64))" >"${WORK}/escape.sha256"
expect_fail "manifest path outside et/nav/" "bad manifest line" "${WORK}/good.zip" "${WORK}/escape.sha256"

expect_fail "not a zip" "not a readable zip" "${OB}/PROVENANCE.md"

echo
echo "omnibot_nav: ${PASS} passed, ${FAIL} failed"
[ "${FAIL}" -eq 0 ]
