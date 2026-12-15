#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# tests/releaseassets/run_tests.sh - scripts/ci/release-assets.sh and the
# asset refresh of scripts/ci/backfill-macos.sh, offline.
#
# Builds fake pk3s and release ZIPs (plain zip files with the right
# entry names; no real modules needed) in a temp dir and checks:
#   1. generate + check pass: release.yml layout (server + client ZIP),
#      local dev layout (server + -multiplatform ZIP), an old release with
#      the plain pk3 name; generate is repeatable, replaces a stale
#      standalone pk3 (with a warning), ignores another tag's ZIPs, and
#      what it writes passes `sha256sum -c --strict`;
#   2. check FAILS for every kind of disagreement: pk3 differs between
#      the ZIPs / the standalone file, a ZIP or the standalone pk3 lacks
#      it, SHA256SUMS missing, a stale hash (the v0.24.1 case: ZIPs
#      re-cut, SHA256SUMS not), a missing line, a line for a file that is
#      not there, a line for a non-payload file (manual PDF), duplicate /
#      malformed lines, a modules pk3 in only one ZIP or differing between
#      them, no server ZIP, a broken ZIP; plus the usage errors;
#      plus the Omni-bot runtime of the server ZIP: no vanguard/omni-bot/
#      at all (the v0.25.0-dev2/-dev3 case), one platform's bot library
#      missing, no global_scripts/, no et/nav/ files; and the files of
#      scripts/ci/release-layout.sh: the server ZIP without the plain Lua
#      examples (the dev1-dev3 case) or with one that differs from the
#      pk3's copy, a ZIP without the legal files (all of them, or one);
#      and the dev server overlays (vanguard/dev-profiles/, by the tag
#      rule of scripts/ci/dev-profiles.sh): a dev ZIP from v0.25.0-dev4 on
#      without them or with one missing, a stable or rc release with them
#      in its server or client ZIP (2dp1-2dp5); an older dev tag (dev3)
#      passes without them (1l);
#   3. backfill-macos.sh, the real script, with its two binary verifiers
#      (verify-mod-libs.sh, verify-release-layout.sh) replaced by stubs
#      (they need real ELF/PE/Mach-O modules; they have their own coverage
#      in the build CI) and a fake `gh` that serves and records a release
#      from a directory:
#        a. --dry-run --from-dir: out/ gets the re-cut ZIPs + the
#           standalone pk3 + a SHA256SUMS of the NEW ZIPs, consistent;
#        b. full run on an older release WITHOUT standalone pk3 and
#           SHA256SUMS: both are added (design decision, see the
#           backfill-macos.sh header), the published set passes check,
#           everything is uploaded with --clobber, SHA256SUMS in its own
#           last upload;
#        c. full run on a release with a STALE hand-made pk3 + SHA256SUMS
#           (the v0.24.1 situation): both are replaced, set consistent;
#        d. a failing asset check stops the backfill before any upload,
#           in --dry-run too;
#   4. scripts/ci/stage-omnibot.sh (offline cache and a file:// "mirror"):
#      package + our nav overlay staged, overlay wins over a package file
#      of the same name, CI permissions, and every refusal (tree exists,
#      bot library / global_scripts / et/nav missing, empty cache offline,
#      tarball without omni-bot/);
#   5. scripts/ci/package-dev-local.sh with fake modules, from a scratch
#      copy of the repo with verify-release-layout.sh stubbed (it needs
#      real ELF/PE files; the stub records how it was called): the CI
#      server ZIP layout (every platform's modules, the Lua examples cut
#      from the pk3, the legal files + INSTALL.md from VG_SRC_DIR, the
#      Omni-bot runtime, manual/ only with VG_MANUAL_DIR), the legal files
#      in the multiplatform ZIP, a consistent upload set, and its refusals
#      (missing required platform, wrong pk3 name, non-empty output
#      directory, pk3 without the Lua examples, source tree without a
#      legal file, half a manual, a failing layout check); plus the dev
#      server overlays (5a, 5l-5o): packed from VG_SRC_DIR/dev-profiles
#      byte-identical, a tree without them refused for a dev4+ tag and
#      packed without them for an older dev tag, a broken overlay refused
#      by the lint before anything is written;
#   6. scripts/ci/verify-release-layout.sh, the parts that need no real
#      modules: client-zip passes with the legal files and fails without
#      one; server-zip names a missing legal file and a missing Lua
#      example (its module checks fail on fake files, so only the
#      messages are compared);
#   7. wiring: build-all.yml packs from VG_LEGAL_FILES / VG_LUA_EXAMPLES
#      (no second, hand-written list), and the four users source
#      scripts/ci/release-layout.sh.
#
# WHY: until v0.24.1 the standalone pk3 and SHA256SUMS were attached by
# hand and went stale when the ZIPs were re-cut; the release tooling owns
# them now and this test pins both the generation and the check. The
# Omni-bot cases (2v-2y, 4, 5) pin the fix for the v0.25.0-dev2/-dev3
# server ZIPs, which were packaged locally without vanguard/omni-bot/ and
# made reinstalled servers lose their bots; the Lua / legal cases (2z-2zd,
# 5, 6, 7) pin the second half of that fix: the same ZIPs also lacked the
# plain Lua examples, the GPL text and the other legal files. Needs bash 4+, zip, unzip,
# sha256sum, python3 (the backfill's body edit), curl + tar (the file://
# download of case 4); no network, a few seconds.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
# shellcheck source=scripts/ci/pk3-name.sh
. "${ROOT}/scripts/ci/pk3-name.sh"
# shellcheck source=scripts/ci/mod-platforms.sh
. "${ROOT}/scripts/ci/mod-platforms.sh"
# shellcheck source=scripts/ci/release-layout.sh
. "${ROOT}/scripts/ci/release-layout.sh"
# DEVPROFILE_FILES (the dev overlay set) for the fake dev server ZIPs.
# shellcheck source=scripts/ci/dev-profiles.sh
. "${ROOT}/scripts/ci/dev-profiles.sh"
RA="${ROOT}/scripts/ci/release-assets.sh"
T="$(mktemp -d)"
trap 'rm -rf "${T:?}"' EXIT

PASS=0
FAIL=0
ok()  { PASS=$((PASS + 1)); echo "  [ok]   $*"; }
bad() { FAIL=$((FAIL + 1)); echo "  [FAIL] $*"; }

# expect <name> <want exit> <command...>: run it, output to ${T}/log.
expect() {
	local name="$1" want="$2" rc=0
	shift 2
	"$@" >"${T}/log" 2>&1 || rc=$?
	if [ "${rc}" = "${want}" ]; then
		ok "${name}"
	else
		bad "${name}: exit ${rc} (want ${want})"
		sed 's/^/         /' "${T}/log"
	fi
}

# has <name> <regex>: the last expect's output names the expected reason
# (a failure for some other reason would pass the exit-code check).
has() {
	if grep -qE -- "$2" "${T}/log"; then
		ok "$1 says: $2"
	else
		bad "$1: '$2' missing in:"
		sed 's/^/         /' "${T}/log"
	fi
}

# same_file <name> <a> <b>: byte comparison.
same_file() { if cmp -s "$2" "$3"; then ok "$1"; else bad "$1: $2 != $3"; fi; }

# assert <name> <command...>: ok if the command succeeds.
assert() {
	local name="$1"
	shift
	if "$@"; then ok "${name}"; else bad "${name}"; fi
}

sha() { sha256sum "$1" | cut -d' ' -f1; }

# mkpk3 <out> <marker>: a fake mod pk3. It carries cgame + ui of the six
# required platforms under their real names (backfill-macos.sh copies
# exactly those into its modules pk3), the Lua game-mode examples of
# VG_LUA_EXAMPLES in lua/modes/ (like every pk3 since v0.21.0; PK3_NO_LUA=1
# leaves them out = an older release) and a marker, so two "builds" with
# different markers have different bytes.
mkpk3() {
	local d="${T}/pk3src" p m f
	rm -rf "${d}"
	mkdir -p "${d}"
	for p in "${VG_PLATFORMS[@]}"; do
		[ "${p}" = macos ] && continue
		for m in cgame ui; do
			printf '%s %s %s\n' "${p}" "${m}" "$2" >"${d}/$(vg_mod_file "${p}" "${m}")"
		done
	done
	if [ "${PK3_NO_LUA:-0}" != 1 ]; then
		mkdir -p "${d}/lua/modes"
		for f in "${VG_LUA_EXAMPLES[@]}"; do
			printf -- '-- %s %s\n' "${f}" "$2" >"${d}/lua/modes/${f}"
		done
	fi
	echo "$2" >"${d}/marker.txt"
	rm -f "$1"
	(cd "${d}" && zip -q -r -X "$1" .)
	rm -rf "${d}"
}

# mkob <dir>: a fake Omni-bot package in <dir>/omni-bot/, shaped like the
# ETLegacy tarball: the bot library of every Omni-bot platform under its
# real name (vg_omnibot_file), global_scripts/, et/nav/ with a waypoint,
# README.txt. OB_SKIP (space separated) leaves parts out: a library name,
# "global_scripts", "et/nav" or "all" (no omni-bot/ at all).
mkob() {
	local d="$1/omni-bot" p f
	case " ${OB_SKIP:-} " in *" all "*) return 0 ;; esac
	mkdir -p "${d}"
	for p in "${VG_PLATFORMS[@]}"; do
		vg_has_omnibot "${p}" || continue
		f="$(vg_omnibot_file "${p}")"
		case " ${OB_SKIP:-} " in *" ${f} "*) continue ;; esac
		echo "bot library ${p}" >"${d}/${f}"
	done
	case " ${OB_SKIP:-} " in *" global_scripts "*) ;; *)
		mkdir -p "${d}/global_scripts"
		echo "// bot core" >"${d}/global_scripts/main.gm" ;;
	esac
	mkdir -p "${d}/et"
	case " ${OB_SKIP:-} " in *" et/nav "*) ;; *)
		mkdir -p "${d}/et/nav"
		echo "waypoints" >"${d}/et/nav/oasis.way" ;;
	esac
	echo "Omni-bot" >"${d}/README.txt"
}

# mkzip <zip> <pk3 file|-> <description> [<extra pk3>]: a release ZIP with
# vanguard/<that pk3> (- = none), vanguard/description.txt (its text makes
# a re-cut ZIP differ), the Linux qagame, optionally another pk3 (the
# backfill's modules pk3) and the legal files of VG_LEGAL_FILES at the top
# level, like every real release ZIP (LEGAL_SKIP: space separated names
# or "all" to leave out). A *-server.zip also gets the fake Omni-bot
# runtime (mkob, OB_SKIP applies) and the plain Lua examples cut from its
# pk3 (LUA_SKIP: names or "all" to leave out; LUA_TAMPER: names whose
# plain copy gets different bytes), like every real server ZIP. The server
# ZIP of a dev tag (*-devN-server.zip) also gets the dev overlay set
# vanguard/dev-profiles/ (mkdp; DP_SKIP: names or "all" to leave out);
# DP_ADD=1 puts the set into any ZIP (the stable-leak cases).
mkdp() {
	local f
	case " ${DP_SKIP:-} " in *" all "*) return 0 ;; esac
	mkdir -p "$1/dev-profiles"
	for f in "${DEVPROFILE_FILES[@]}"; do
		case " ${DP_SKIP:-} " in *" ${f} "*) continue ;; esac
		echo "// fake ${f}" >"$1/dev-profiles/${f}"
	done
}
mkzip() {
	local d="${T}/zipsrc" f
	rm -rf "${d}"
	mkdir -p "${d}/vanguard"
	[ "$2" = - ] || cp "$2" "${d}/vanguard/"
	[ -z "${4:-}" ] || cp "$4" "${d}/vanguard/"
	echo "$3" >"${d}/vanguard/description.txt"
	echo qagame >"${d}/vanguard/qagame.mp.x86_64.so"
	for f in "${VG_LEGAL_FILES[@]}"; do
		case " ${LEGAL_SKIP:-} " in *" all "*|*" ${f} "*) continue ;; esac
		echo "legal ${f}" >"${d}/${f}"
	done
	case "$1" in *-server.zip)
		mkob "${d}/vanguard"
		if [ "$2" != - ]; then
			# The list into a variable first: `unzip | grep -q` under
			# pipefail fails at random (SIGPIPE, see release-assets.sh).
			local pk3list
			pk3list="$(unzip -Z1 "$2")"
			for f in "${VG_LUA_EXAMPLES[@]}"; do
				case " ${LUA_SKIP:-} " in *" all "*|*" ${f} "*) continue ;; esac
				# Only what the pk3 has (an older pk3 has no lua/modes/).
				grep -qxF "lua/modes/${f}" <<<"${pk3list}" || continue
				mkdir -p "${d}/vanguard/lua/modes"
				unzip -p "$2" "lua/modes/${f}" >"${d}/vanguard/lua/modes/${f}"
				case " ${LUA_TAMPER:-} " in *" ${f} "*) echo "-- edited" >>"${d}/vanguard/lua/modes/${f}" ;; esac
			done
		fi ;;
	esac
	case "$1" in *-dev[0-9]*-server.zip) mkdp "${d}/vanguard" ;; esac
	[ "${DP_ADD:-}" != 1 ] || mkdp "${d}/vanguard"
	rm -f "$1"
	(cd "${d}" && zip -q -r -X "$1" .)
	rm -rf "${d}"
}

# resum <dir>: write a CORRECT SHA256SUMS for whatever is in <dir> now
# (pk3 + ZIPs), so a test can isolate one disagreement from the checksum
# mismatch it would otherwise cause too.
resum() {
	local f
	: >"$1/SHA256SUMS"
	for f in "$1"/*.pk3 "$1"/*.zip; do
		[ -f "${f}" ] || continue
		(cd "$1" && sha256sum "${f##*/}") >>"$1/SHA256SUMS"
	done
}

TAG=v0.99.0
PK3="$(vg_pk3_main "${TAG}")"
mkpk3 "${T}/a.pk3" build-a
mkpk3 "${T}/b.pk3" build-b
mkdir -p "${T}/a" "${T}/b"
cp "${T}/a.pk3" "${T}/a/${PK3}"
cp "${T}/b.pk3" "${T}/b/${PK3}"
A_PK3="${T}/a/${PK3}"
B_PK3="${T}/b/${PK3}"

# The good release.yml layout: server + client ZIP, both with pk3 A.
GOOD="${T}/good"
mkdir -p "${GOOD}"
mkzip "${GOOD}/vanguard-${TAG}-server.zip" "${A_PK3}" server
mkzip "${GOOD}/vanguard-${TAG}-client.zip" "${A_PK3}" client

echo "== 1. generate + check pass"
expect "1a. generate (server + client ZIP)" 0 "${RA}" generate "${GOOD}" "${TAG}"
has "1a" "release assets ${TAG}: consistent \\(2 ZIP"
same_file "1a. standalone pk3 = the pk3 inside the ZIPs" "${GOOD}/${PK3}" "${A_PK3}"
want="$(printf '%s  %s\n' "$(sha "${A_PK3}")" "${PK3}" \
	"$(sha "${GOOD}/vanguard-${TAG}-client.zip")" "vanguard-${TAG}-client.zip" \
	"$(sha "${GOOD}/vanguard-${TAG}-server.zip")" "vanguard-${TAG}-server.zip")"
if [ "$(cat "${GOOD}/SHA256SUMS")" = "${want}" ]; then
	ok "1a. SHA256SUMS = pk3, client, server (format of the v0.24.1 file)"
else
	bad "1a. SHA256SUMS content:"; sed 's/^/         /' "${GOOD}/SHA256SUMS"
fi
expect "1b. check on the generated set" 0 "${RA}" check "${GOOD}" "${TAG}"
expect "1c. sha256sum -c --strict (what users run)" 0 bash -c "cd '${GOOD}' && sha256sum -c --strict SHA256SUMS"
cp "${GOOD}/SHA256SUMS" "${T}/sums.1"
expect "1d. generate again" 0 "${RA}" generate "${GOOD}" "${TAG}"
same_file "1d. repeatable (same SHA256SUMS)" "${GOOD}/SHA256SUMS" "${T}/sums.1"

DEV="${T}/dev"
DTAG=v0.99.0-dev3
DPK3="$(vg_pk3_main "${DTAG}")"
mkdir -p "${DEV}" "${T}/d"
cp "${T}/a.pk3" "${T}/d/${DPK3}"
mkzip "${DEV}/vanguard-${DTAG}-server.zip" "${T}/d/${DPK3}" server
mkzip "${DEV}/vanguard-${DTAG}-multiplatform.zip" "${T}/d/${DPK3}" multi
expect "1e. dev layout (server + -multiplatform ZIP)" 0 "${RA}" generate "${DEV}" "${DTAG}"
has "1e. dev ZIP: overlays reported" "dev server overlays present \\(vanguard/dev-profiles/\\)"
assert "1e. SHA256SUMS covers the -multiplatform ZIP" grep -q "  vanguard-${DTAG}-multiplatform.zip\$" "${DEV}/SHA256SUMS"

# A dev build published BEFORE the overlays existed (v0.25.0-dev1..dev3):
# a re-check of such a ZIP (backfill) must still pass without them.
D3="${T}/dev3"
D3TAG=v0.25.0-dev3
mkdir -p "${D3}" "${T}/d3"
cp "${T}/a.pk3" "${T}/d3/$(vg_pk3_main "${D3TAG}")"
DP_SKIP=all mkzip "${D3}/vanguard-${D3TAG}-server.zip" "${T}/d3/$(vg_pk3_main "${D3TAG}")" server
DP_SKIP=all mkzip "${D3}/vanguard-${D3TAG}-multiplatform.zip" "${T}/d3/$(vg_pk3_main "${D3TAG}")" multi
expect "1l. v0.25.0-dev3 (before the overlays) passes without them" 0 "${RA}" generate "${D3}" "${D3TAG}"

OLD="${T}/old"
OTAG=v0.15.0
mkdir -p "${OLD}" "${T}/o"
cp "${T}/a.pk3" "${T}/o/$(vg_pk3_legacy "${OTAG}")"
mkzip "${OLD}/vanguard-${OTAG}-server.zip" "${T}/o/$(vg_pk3_legacy "${OTAG}")" server
mkzip "${OLD}/vanguard-${OTAG}-client.zip" "${T}/o/$(vg_pk3_legacy "${OTAG}")" client
expect "1f. old release with the plain pk3 name" 0 "${RA}" generate "${OLD}" "${OTAG}"
assert "1f. standalone keeps the plain name vanguard_v0.15.0.pk3" test -f "${OLD}/vanguard_v0.15.0.pk3"

W="${T}/w"
fresh() { rm -rf "${W}"; cp -a "${GOOD}" "${W}"; }

fresh
cp "${B_PK3}" "${W}/${PK3}"
expect "1g. generate replaces a stale standalone pk3" 0 "${RA}" generate "${W}" "${TAG}"
has "1g" "::warning::replaced a different ${PK3}"
same_file "1g. standalone is the ZIP's pk3 again" "${W}/${PK3}" "${A_PK3}"

fresh
# vanguard-v0.99.0-dev3-server.zip also matches vanguard-v0.99.0-*.zip;
# its kind "dev3-server" is not a plain word, so it is not ours.
cp "${DEV}/vanguard-${DTAG}-server.zip" "${W}/"
expect "1h. another tag's ZIP in the same directory is ignored" 0 "${RA}" check "${W}" "${TAG}"

fresh
sed -i 's/^[0-9a-f]*/\U&/' "${W}/SHA256SUMS"
expect "1i. upper-case hex is accepted (sha256sum accepts it)" 0 "${RA}" check "${W}" "${TAG}"
fresh
(cd "${W}" && sha256sum -b "${PK3}" "vanguard-${TAG}-client.zip" "vanguard-${TAG}-server.zip") >"${W}/SHA256SUMS"
expect "1j. binary-mode lines ('*name') are accepted" 0 "${RA}" check "${W}" "${TAG}"
has "1j" "2 Lua example\\(s\\) in vanguard/lua/modes/ = the pk3's"
has "1j" "legal files in every ZIP: ${VG_LEGAL_FILES[*]}"

# A release whose pk3 has no lua/modes/ (before v0.21.0): nothing to
# compare, so no plain copies are required.
OLDL="${T}/oldlua"
mkdir -p "${OLDL}" "${T}/ol"
PK3_NO_LUA=1 mkpk3 "${T}/ol/${PK3}" build-old
mkzip "${OLDL}/vanguard-${TAG}-server.zip" "${T}/ol/${PK3}" server
mkzip "${OLDL}/vanguard-${TAG}-client.zip" "${T}/ol/${PK3}" client
expect "1k. pk3 without lua/modes/: no plain copies required" 0 "${RA}" generate "${OLDL}" "${TAG}"
has "1k" "${PK3} has no Lua examples \\(lua/modes/\\), not checked"

echo "== 2. every disagreement fails"
fresh
mkzip "${W}/vanguard-${TAG}-client.zip" "${B_PK3}" client
resum "${W}"
expect "2a. client ZIP carries another pk3" 1 "${RA}" check "${W}" "${TAG}"
has "2a" "client.zip: vanguard/${PK3} differs from the one in vanguard-${TAG}-server.zip"

fresh
mkzip "${W}/vanguard-${TAG}-server.zip" "${B_PK3}" server
resum "${W}"
expect "2b. server ZIP carries another pk3" 1 "${RA}" check "${W}" "${TAG}"
has "2b" "standalone ${PK3} differs"

fresh
mkzip "${W}/vanguard-${TAG}-client.zip" - client
resum "${W}"
expect "2c. second ZIP without the pk3" 1 "${RA}" check "${W}" "${TAG}"
has "2c" "client.zip has no vanguard/${PK3}"

fresh
mkzip "${W}/vanguard-${TAG}-server.zip" - server
resum "${W}"
expect "2d. server ZIP without the pk3" 1 "${RA}" check "${W}" "${TAG}"
has "2d" "server.zip has no vanguard/${PK3}"
expect "2d. generate refuses it too" 1 "${RA}" generate "${W}" "${TAG}"

fresh
cp "${B_PK3}" "${W}/${PK3}"
resum "${W}"
expect "2e. stale standalone pk3" 1 "${RA}" check "${W}" "${TAG}"
has "2e" "standalone ${PK3} differs from vanguard/${PK3}"

fresh
rm "${W}/${PK3}"
resum "${W}"
expect "2f. standalone pk3 missing" 1 "${RA}" check "${W}" "${TAG}"
has "2f" "standalone ${PK3} missing"

fresh
rm "${W}/SHA256SUMS"
expect "2g. SHA256SUMS missing" 1 "${RA}" check "${W}" "${TAG}"
has "2g" "SHA256SUMS missing"

fresh
# v0.24.1: ZIPs re-cut (same pk3, new bytes), SHA256SUMS left as it was.
mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" "server, re-cut"
expect "2h. re-cut ZIP, SHA256SUMS not refreshed (v0.24.1)" 1 "${RA}" check "${W}" "${TAG}"
has "2h" "SHA256SUMS: vanguard-${TAG}-server.zip is [0-9a-f]{64}, the file says"

fresh
sed -i "s/^[0-9a-f]*  ${PK3}\$/$(sha "${B_PK3}")  ${PK3}/" "${W}/SHA256SUMS"
expect "2i. wrong pk3 hash" 1 "${RA}" check "${W}" "${TAG}"
has "2i" "SHA256SUMS: ${PK3} is"

fresh
sed -i "/client.zip\$/d" "${W}/SHA256SUMS"
expect "2j. missing line" 1 "${RA}" check "${W}" "${TAG}"
has "2j" "SHA256SUMS has no line for vanguard-${TAG}-client.zip"

fresh
printf '%s  %s\n' "$(sha "${B_PK3}")" "vanguard-${TAG}-macos.zip" >>"${W}/SHA256SUMS"
expect "2k. line for a file that is not there" 1 "${RA}" check "${W}" "${TAG}"
has "2k" "lists vanguard-${TAG}-macos.zip, but there is no such file"

fresh
echo '%PDF-1.4' >"${W}/vanguardmod-manual-v0.99.0.pdf"
(cd "${W}" && sha256sum vanguardmod-manual-v0.99.0.pdf) >>"${W}/SHA256SUMS"
expect "2l. line for a manual PDF (not a payload file)" 1 "${RA}" check "${W}" "${TAG}"
has "2l" "lists vanguardmod-manual-v0.99.0.pdf, which is not a release payload file"

fresh
line="$(grep "client.zip\$" "${W}/SHA256SUMS")"
echo "${line}" >>"${W}/SHA256SUMS"
expect "2m. duplicate line" 1 "${RA}" check "${W}" "${TAG}"
has "2m" "lists vanguard-${TAG}-client.zip twice"

fresh
echo 'not a checksum line' >>"${W}/SHA256SUMS"
expect "2n. malformed line" 1 "${RA}" check "${W}" "${TAG}"
has "2n" "SHA256SUMS line 4 is not"

fresh
printf '%s  %s\n' "$(sha "${A_PK3}")" "../a/${PK3}" >>"${W}/SHA256SUMS"
expect "2o. a path instead of a file name" 1 "${RA}" check "${W}" "${TAG}"
has "2o" "SHA256SUMS line 4 is not"

MODS="$(vg_pk3_modules "${TAG}")"
mkdir -p "${T}/m1" "${T}/m2"
mkpk3 "${T}/m1/${MODS}" modules-1
mkpk3 "${T}/m2/${MODS}" modules-2
fresh
mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server "${T}/m1/${MODS}"
resum "${W}"
expect "2p. modules pk3 only in the server ZIP (half re-cut)" 1 "${RA}" check "${W}" "${TAG}"
has "2p" "client.zip has no vanguard/${MODS}"

fresh
mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server "${T}/m1/${MODS}"
mkzip "${W}/vanguard-${TAG}-client.zip" "${A_PK3}" client "${T}/m2/${MODS}"
resum "${W}"
expect "2q. modules pk3 differs between the ZIPs" 1 "${RA}" check "${W}" "${TAG}"
has "2q" "vanguard/${MODS} differs from the one in"

fresh
mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server "${T}/m1/${MODS}"
mkzip "${W}/vanguard-${TAG}-client.zip" "${A_PK3}" client "${T}/m1/${MODS}"
resum "${W}"
expect "2r. (control) same modules pk3 in both ZIPs passes" 0 "${RA}" check "${W}" "${TAG}"

fresh
rm "${W}/vanguard-${TAG}-server.zip"
sed -i "/server.zip\$/d" "${W}/SHA256SUMS"
expect "2s. no server ZIP" 1 "${RA}" check "${W}" "${TAG}"
has "2s" "server.zip missing"

fresh
echo 'garbage' >"${W}/vanguard-${TAG}-client.zip"
resum "${W}"
expect "2t. a ZIP that is not a ZIP" 1 "${RA}" check "${W}" "${TAG}"
has "2t" "client.zip is not a readable ZIP"

# The Omni-bot runtime of the server ZIP (header "OMNI-BOT" of
# release-assets.sh). 2v is exactly the published v0.25.0-dev3 asset.
fresh
OB_SKIP=all mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server
resum "${W}"
expect "2v. server ZIP without vanguard/omni-bot/ (v0.25.0-dev2/-dev3)" 1 "${RA}" check "${W}" "${TAG}"
has "2v" "server.zip has no vanguard/omni-bot/omnibot_et.x86_64.so \\(Omni-bot runtime for linux-x86_64"
has "2v" "server.zip has no vanguard/omni-bot/global_scripts/ files"
expect "2v. generate refuses it too" 1 "${RA}" generate "${W}" "${TAG}"
has "2v (generate)" "has no vanguard/omni-bot/omnibot_et.x86_64.so"

fresh
OB_SKIP=omnibot_et.aarch64.so mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server
resum "${W}"
expect "2w. one platform's bot library missing (aarch64)" 1 "${RA}" check "${W}" "${TAG}"
has "2w" "has no vanguard/omni-bot/omnibot_et.aarch64.so \\(Omni-bot runtime for linux-aarch64"
if grep -q 'omnibot_et.x86_64.so' "${T}/log"; then
	bad "2w: names a bot library that is present"
else
	ok "2w: names only the missing bot library"
fi

fresh
OB_SKIP=global_scripts mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server
resum "${W}"
expect "2x. no global_scripts/" 1 "${RA}" check "${W}" "${TAG}"
has "2x" "has no vanguard/omni-bot/global_scripts/ files"

fresh
OB_SKIP=et/nav mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server
resum "${W}"
expect "2y. no et/nav/ files" 1 "${RA}" check "${W}" "${TAG}"
has "2y" "has no vanguard/omni-bot/et/nav/ files"

# The files of scripts/ci/release-layout.sh (header "LUA EXAMPLES + LEGAL
# FILES" of release-assets.sh). 2z + 2zb together are exactly the
# published v0.25.0-dev3 server ZIP after its Omni-bot repair.
fresh
LUA_SKIP=all mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server
resum "${W}"
expect "2z. server ZIP without the plain Lua examples (dev1-dev3)" 1 "${RA}" check "${W}" "${TAG}"
for f in "${VG_LUA_EXAMPLES[@]}"; do
	has "2z" "server.zip has no vanguard/lua/modes/${f} \\(plain copy of the pk3's Lua game-mode example"
done

fresh
LUA_TAMPER=example_oitc.lua mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server
resum "${W}"
expect "2za. a plain Lua example differs from the pk3's" 1 "${RA}" check "${W}" "${TAG}"
has "2za" "vanguard/lua/modes/example_oitc.lua differs from lua/modes/example_oitc.lua in ${PK3}"
if grep -q 'hello_mode.lua' "${T}/log"; then
	bad "2za: names a Lua example that is fine"
else
	ok "2za: names only the differing example"
fi

fresh
LEGAL_SKIP=all mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server
resum "${W}"
expect "2zb. server ZIP without any legal file (dev1-dev3)" 1 "${RA}" check "${W}" "${TAG}"
for f in "${VG_LEGAL_FILES[@]}"; do
	has "2zb" "server.zip has no ${f} \\(legal file"
done
if grep -q 'client.zip has no' "${T}/log"; then
	bad "2zb: blames the client ZIP, which has them"
else
	ok "2zb: only the server ZIP is named"
fi

fresh
LEGAL_SKIP=COPYING.txt mkzip "${W}/vanguard-${TAG}-client.zip" "${A_PK3}" client
resum "${W}"
expect "2zc. client ZIP without COPYING.txt (the full GPL text)" 1 "${RA}" check "${W}" "${TAG}"
has "2zc" "client.zip has no COPYING.txt \\(legal file"
assert "2zc: exactly one problem" grep -q 'release assets v0.99.0: 1 problem' "${T}/log"

fresh
mkzip "${W}/vanguard-${TAG}-multiplatform.zip" "${A_PK3}" multi
LEGAL_SKIP=NOTICE mkzip "${W}/vanguard-${TAG}-multiplatform.zip" "${A_PK3}" multi
resum "${W}"
expect "2zd. a third ZIP (-multiplatform) is checked too" 1 "${RA}" check "${W}" "${TAG}"
has "2zd" "multiplatform.zip has no NOTICE \\(legal file"

# The dev server overlays (header "DEV OVERLAYS" of release-assets.sh).
DW="${T}/dw"
dfresh() { rm -rf "${DW}"; cp -a "${DEV}" "${DW}"; }
dfresh
DP_SKIP=all mkzip "${DW}/vanguard-${DTAG}-server.zip" "${T}/d/${DPK3}" server
resum "${DW}"
expect "2dp1. dev server ZIP without vanguard/dev-profiles/" 1 "${RA}" check "${DW}" "${DTAG}"
has "2dp1" "server.zip has no vanguard/dev-profiles/common.cfg \\(dev server overlay"
has "2dp1" "server.zip has no vanguard/dev-profiles/insanity.cfg"
expect "2dp1. generate refuses it too" 1 "${RA}" generate "${DW}" "${DTAG}"
dfresh
DP_SKIP=cup.cfg mkzip "${DW}/vanguard-${DTAG}-server.zip" "${T}/d/${DPK3}" server
resum "${DW}"
expect "2dp2. dev server ZIP with one overlay missing" 1 "${RA}" check "${DW}" "${DTAG}"
has "2dp2" "server.zip has no vanguard/dev-profiles/cup.cfg"
if grep -qE 'dev-profiles/(common|fun|insanity)\.cfg' "${T}/log"; then
	bad "2dp2: names an overlay that is present"
else
	ok "2dp2: names only the missing overlay"
fi
fresh
DP_ADD=1 mkzip "${W}/vanguard-${TAG}-server.zip" "${A_PK3}" server
resum "${W}"
expect "2dp3. stable server ZIP carrying dev overlays" 1 "${RA}" check "${W}" "${TAG}"
has "2dp3" "server.zip carries vanguard/dev-profiles/ but ${TAG} is not a dev tag"
fresh
DP_ADD=1 mkzip "${W}/vanguard-${TAG}-client.zip" "${A_PK3}" client
resum "${W}"
expect "2dp4. stable client ZIP carrying dev overlays" 1 "${RA}" check "${W}" "${TAG}"
has "2dp4" "client.zip carries vanguard/dev-profiles/"
RCTAG=v0.99.0-rc1
mkdir -p "${T}/rc"
cp "${A_PK3}" "${T}/rc/$(vg_pk3_main "${RCTAG}")"
rm -rf "${T}/rcw"; mkdir -p "${T}/rcw"
DP_ADD=1 mkzip "${T}/rcw/vanguard-${RCTAG}-server.zip" "${T}/rc/$(vg_pk3_main "${RCTAG}")" server
mkzip "${T}/rcw/vanguard-${RCTAG}-client.zip" "${T}/rc/$(vg_pk3_main "${RCTAG}")" client
expect "2dp5. a release candidate is stable too (no overlays)" 1 "${RA}" generate "${T}/rcw" "${RCTAG}"
has "2dp5" "but ${RCTAG} is not a dev tag"

expect "2u. usage: no arguments" 2 "${RA}"
expect "2u. usage: unknown subcommand" 2 "${RA}" verify "${GOOD}" "${TAG}"
expect "2u. usage: tag with a path" 2 "${RA}" check "${GOOD}" "v1/../x"
expect "2u. usage: not a directory" 2 "${RA}" check "${T}/nope" "${TAG}"

echo "== 3. backfill-macos.sh refreshes the assets"
# The real scripts in a scratch scripts/ci/, the binary verifiers stubbed
# (see the header for why).
CI="${T}/ci"
mkdir -p "${CI}"
cp "${ROOT}/scripts/ci/backfill-macos.sh" "${ROOT}/scripts/ci/pk3-name.sh" \
	"${ROOT}/scripts/ci/mod-platforms.sh" "${ROOT}/scripts/ci/release-assets.sh" \
	"${ROOT}/scripts/ci/release-layout.sh" "${ROOT}/scripts/ci/dev-profiles.sh" "${CI}/"
for s in verify-mod-libs.sh verify-release-layout.sh; do
	printf '#!/usr/bin/env bash\nexit 0\n' >"${CI}/${s}"
	chmod +x "${CI}/${s}"
done
MAC="${T}/mac"
mkdir -p "${MAC}"
for m in cgame ui qagame tvgame; do echo "mac ${m}" >"${MAC}/$(vg_mod_file macos "${m}")"; done

# Fake gh: a release is the directory ${FAKE_REL}/<tag> (assets + body.md).
# Every upload is logged as one line in ${FAKE_REL}/uploads.log.
mkdir -p "${T}/bin"
cat >"${T}/bin/gh" <<'GH'
#!/usr/bin/env bash
set -euo pipefail
[ "$1" = release ] || exit 1
cmd="$2" tag="$3"
shift 3
dir="${FAKE_REL}/${tag}"
[ -d "${dir}" ] || { echo "release not found" >&2; exit 1; }
case "${cmd}" in
	download)
		out="" pats=()
		while [ $# -gt 0 ]; do
			case "$1" in
				-D) out="$2"; shift 2 ;;
				-p) pats+=("$2"); shift 2 ;;
				*) shift ;;
			esac
		done
		for p in "${pats[@]}"; do cp "${dir}/${p}" "${out}/"; done ;;
	upload)
		files=() clobber=0
		for a in "$@"; do
			if [ "${a}" = --clobber ]; then clobber=1; else files+=("${a}"); fi
		done
		names=""
		for f in "${files[@]}"; do
			n="${f##*/}"
			if [ -e "${dir}/${n}" ] && [ "${clobber}" -eq 0 ]; then
				echo "asset ${n} already exists" >&2
				exit 1
			fi
			cp "${f}" "${dir}/${n}"
			names+=" ${n}"
		done
		echo "upload clobber=${clobber}${names}" >>"${FAKE_REL}/uploads.log" ;;
	view)
		cat "${dir}/body.md" ;;
	edit)
		[ "$1" = --notes-file ] && cp "$2" "${dir}/body.md" ;;
	*) exit 1 ;;
esac
GH
chmod +x "${T}/bin/gh"
export PATH="${T}/bin:${PATH}" FAKE_REL="${T}/rel"

BTAG=v0.99.1
BPK3="$(vg_pk3_main "${BTAG}")"
BMODS="$(vg_pk3_modules "${BTAG}")"
mkdir -p "${T}/bp"
cp "${T}/a.pk3" "${T}/bp/${BPK3}"
PUB="${T}/pub"
mkdir -p "${PUB}"
mkzip "${PUB}/vanguard-${BTAG}-server.zip" "${T}/bp/${BPK3}" server
mkzip "${PUB}/vanguard-${BTAG}-client.zip" "${T}/bp/${BPK3}" client

# newrel <with stale pk3 + SHA256SUMS: 0|1>: the published release as the
# fake gh serves it, freshly.
newrel() {
	rm -rf "${FAKE_REL}"
	mkdir -p "${FAKE_REL}/${BTAG}"
	cp "${PUB}"/*.zip "${FAKE_REL}/${BTAG}/"
	printf 'notes\n\n<!-- vg-macos -->\n**macOS: not included yet.**\n<!-- /vg-macos -->\n' >"${FAKE_REL}/${BTAG}/body.md"
	if [ "$1" = 1 ]; then
		# Hand-made, stale: another build's pk3, SHA256SUMS of older ZIPs.
		cp "${B_PK3}" "${FAKE_REL}/${BTAG}/${BPK3}"
		printf '%s  %s\n' "$(sha "${B_PK3}")" "${BPK3}" "$(sha "${B_PK3}")" "vanguard-${BTAG}-client.zip" \
			"$(sha "${B_PK3}")" "vanguard-${BTAG}-server.zip" >"${FAKE_REL}/${BTAG}/SHA256SUMS"
	fi
	: >"${FAKE_REL}/uploads.log"
}

newrel 0
expect "3a. backfill --dry-run --from-dir" 0 "${CI}/backfill-macos.sh" --dry-run --from-dir "${PUB}" "${BTAG}" "${MAC}" "${T}/work"
has "3a. the asset check ran in the dry run" "release assets ${BTAG}: consistent \\(2 ZIP"
has "3a" "dry run: not uploading"
OUT="${T}/work/out"
expect "3a. check on out/" 0 "${RA}" check "${OUT}" "${BTAG}"
same_file "3a. standalone pk3 = the published main pk3 (unchanged bytes)" "${OUT}/${BPK3}" "${T}/bp/${BPK3}"
for k in server client; do
	z="vanguard-${BTAG}-${k}.zip"
	if grep -qx "$(sha "${OUT}/${z}")  ${z}" "${OUT}/SHA256SUMS" && [ "$(sha "${OUT}/${z}")" != "$(sha "${PUB}/${z}")" ]; then
		ok "3a. SHA256SUMS has the NEW ${k} ZIP (not the published one)"
	else
		bad "3a. SHA256SUMS line for ${z} is not the re-cut ZIP's"
	fi
	unzip -Z1 "${OUT}/${z}" >"${T}/list"
	assert "3a. ${k} ZIP has the modules pk3" grep -qx "vanguard/${BMODS}" "${T}/list"
done
assert "3a. dry run uploaded nothing" test ! -s "${FAKE_REL}/uploads.log"

newrel 0
expect "3b. backfill of an older release without pk3 / SHA256SUMS" 0 "${CI}/backfill-macos.sh" "${BTAG}" "${MAC}" "${T}/work"
R="${FAKE_REL}/${BTAG}"
assert "3b. standalone pk3 was added" test -f "${R}/${BPK3}"
assert "3b. SHA256SUMS was added" test -f "${R}/SHA256SUMS"
expect "3b. the published asset set passes check" 0 "${RA}" check "${R}" "${BTAG}"
if [ "$(cat "${FAKE_REL}/uploads.log")" = "upload clobber=1 vanguard-${BTAG}-server.zip vanguard-${BTAG}-client.zip ${BPK3}
upload clobber=1 SHA256SUMS" ]; then
	ok "3b. uploads: ZIPs + pk3 with --clobber, then SHA256SUMS alone, last"
else
	bad "3b. uploads were:"; sed 's/^/         /' "${FAKE_REL}/uploads.log"
fi
assert "3b. release body: macOS included" grep -q 'macOS: included' "${R}/body.md"
assert "3b. release body: SHA256SUMS note" grep -q 'sha256sum -c SHA256SUMS' "${R}/body.md"

newrel 1
expect "3c. stale hand-made pk3 + SHA256SUMS before the check" 1 "${RA}" check "${FAKE_REL}/${BTAG}" "${BTAG}"
expect "3c. backfill of a release with STALE pk3 + SHA256SUMS (v0.24.1)" 0 "${CI}/backfill-macos.sh" "${BTAG}" "${MAC}" "${T}/work"
expect "3c. afterwards the published set passes check" 0 "${RA}" check "${FAKE_REL}/${BTAG}" "${BTAG}"
same_file "3c. stale standalone pk3 replaced by the ZIPs' pk3" "${FAKE_REL}/${BTAG}/${BPK3}" "${T}/bp/${BPK3}"

# 3d: a release-assets.sh whose check fails must stop the backfill before
# any upload (the real script is restored afterwards).
mv "${CI}/release-assets.sh" "${CI}/release-assets.sh.real"
printf '#!/usr/bin/env bash\necho "::error::release assets: simulated mismatch"\nexit 1\n' >"${CI}/release-assets.sh"
chmod +x "${CI}/release-assets.sh"
newrel 0
expect "3d. failing asset check stops the backfill" 1 "${CI}/backfill-macos.sh" "${BTAG}" "${MAC}" "${T}/work"
has "3d" "simulated mismatch"
assert "3d. nothing was uploaded" test ! -s "${FAKE_REL}/uploads.log"
assert "3d. release body untouched" grep -q 'macOS: not included yet' "${FAKE_REL}/${BTAG}/body.md"
expect "3d. failing asset check fails the dry run too" 1 "${CI}/backfill-macos.sh" --dry-run --from-dir "${PUB}" "${BTAG}" "${MAC}" "${T}/work"
has "3d (dry run)" "simulated mismatch"
mv -f "${CI}/release-assets.sh.real" "${CI}/release-assets.sh"

echo "== 4. stage-omnibot.sh"
SO="${ROOT}/scripts/ci/stage-omnibot.sh"
NAV="${ROOT}/assets/omni-bot/nav"
# A fake extracted package as the cache (the real one is ~30 MB from the
# ETLegacy mirror). It also carries a package file with the name of one
# of OUR overlay files, so 4a proves the overlay is copied last and wins.
OBC="${T}/obcache"
mkdir -p "${OBC}"
mkob "${OBC}"
first_nav="$(ls "${NAV}" | head -n 1)"
echo "the package's own version" >"${OBC}/omni-bot/et/nav/${first_nav}"
chmod 664 "${OBC}/omni-bot/README.txt"   # a umask-002 extract
# stage <cache> <dest> [env...]: run the stager offline against <cache>.
stage() {
	local cache="$1" dest="$2"
	shift 2
	rm -rf "${dest}"
	mkdir -p "${dest}"
	env VG_OMNIBOT_CACHE="${cache}" VG_OMNIBOT_OFFLINE=1 "$@" "${SO}" "${dest}"
}
expect "4a. stage from the cache" 0 stage "${OBC}" "${T}/st/vanguard"
OBS="${T}/st/vanguard/omni-bot"
for p in "${VG_PLATFORMS[@]}"; do
	vg_has_omnibot "${p}" || continue
	assert "4a. bot library of ${p} staged" test -s "${OBS}/$(vg_omnibot_file "${p}")"
done
assert "4a. global_scripts/ staged" test -f "${OBS}/global_scripts/main.gm"
assert "4a. package nav file kept" test -f "${OBS}/et/nav/oasis.way"
for f in "${NAV}"/*; do
	same_file "4a. overlay ${f##*/} = assets/omni-bot/nav (ours win over the package)" "${OBS}/et/nav/${f##*/}" "${f}"
done
assert "4a. CI permissions: files 644" test -z "$(find "${OBS}" -type f ! -perm 644)"
assert "4a. CI permissions: directories 755" test -z "$(find "${OBS}" -type d ! -perm 755)"
expect "4b. omni-bot/ already in the tree is refused" 1 env VG_OMNIBOT_CACHE="${OBC}" VG_OMNIBOT_OFFLINE=1 "${SO}" "${T}/st/vanguard"
has "4b" "already exists"

# obcache_without <what>: a copy of the fake package without one part.
obcache_without() {
	# Only the part name is made path-safe ("et/nav" -> "et_nav"); the
	# directory stays under ${T}.
	local c="${T}/obc-${1//\//_}"
	rm -rf "${c}"
	mkdir -p "${c}"
	OB_SKIP="$1" mkob "${c}"
	printf '%s' "${c}"
}
expect "4c. package without the x86_64 bot library" 1 stage "$(obcache_without omnibot_et.x86_64.so)" "${T}/st/vanguard"
has "4c" "Omni-bot package has no omnibot_et.x86_64.so \\(linux-x86_64"
expect "4d. package without global_scripts/" 1 stage "$(obcache_without global_scripts)" "${T}/st/vanguard"
has "4d" "has no global_scripts/ files"
expect "4e. package without et/nav/" 1 stage "$(obcache_without et/nav)" "${T}/st/vanguard"
has "4e" "has no et/nav/ - nav overlay has nowhere to go"
expect "4f. empty cache + VG_OMNIBOT_OFFLINE=1" 1 stage "${T}/no-cache" "${T}/st/vanguard"
has "4f" "VG_OMNIBOT_OFFLINE=1"

# Cache miss: the download path, with a file:// "mirror" (no network).
tar -czf "${T}/omnibot-good.tar.gz" -C "${OBC}" omni-bot
mkdir -p "${T}/badtar/other"
echo x >"${T}/badtar/other/x"
tar -czf "${T}/omnibot-bad.tar.gz" -C "${T}/badtar" other
rm -rf "${T}/dlcache"
expect "4g. cache miss: download + extract into the cache" 0 env VG_OMNIBOT_CACHE="${T}/dlcache/extracted" \
	VG_OMNIBOT_URL="file://${T}/omnibot-good.tar.gz" bash -c 'rm -rf "$1" && mkdir -p "$1" && "$2" "$1"' _ "${T}/st2/vanguard" "${SO}"
assert "4g. cache filled" test -s "${T}/dlcache/extracted/omni-bot/omnibot_et.x86_64.so"
assert "4g. staged from the download" test -s "${T}/st2/vanguard/omni-bot/omnibot_et.x86_64.so"
assert "4g. no temp download left next to the cache" test -z "$(find "${T}/dlcache" -maxdepth 1 -name 'omnibot-dl.*')"
rm -rf "${T}/dlcache2"
expect "4h. tarball without omni-bot/ is refused" 1 env VG_OMNIBOT_CACHE="${T}/dlcache2/extracted" \
	VG_OMNIBOT_URL="file://${T}/omnibot-bad.tar.gz" bash -c 'rm -rf "$1" && mkdir -p "$1" && "$2" "$1"' _ "${T}/st3/vanguard" "${SO}"
has "4h" "has no top-level omni-bot/ directory"
assert "4h. no half cache left behind" test ! -e "${T}/dlcache2/extracted"
expect "4i. usage: no argument" 2 "${SO}"

echo "== 5. package-dev-local.sh"
# A scratch copy of what the script uses: the real scripts and the real nav
# overlay, fake legal files + install notes as "this checkout", and a stub
# verify-release-layout.sh that records how it was called (the real one
# needs real ELF/PE modules: section 6 covers the parts it can, the build
# CI the rest).
PR="${T}/pdrepo"
mkdir -p "${PR}/scripts/ci" "${PR}/assets/omni-bot" "${PR}/docs"
for f in package-dev-local.sh stage-omnibot.sh release-assets.sh pk3-name.sh \
	mod-platforms.sh release-layout.sh verify-omnibot-nav.sh dev-profiles.sh; do
	cp "${ROOT}/scripts/ci/${f}" "${PR}/scripts/ci/"
done
cp -r "${ROOT}/assets/omni-bot/nav" "${ROOT}/assets/omni-bot/nav.sha256" "${PR}/assets/omni-bot/"
for f in "${VG_LEGAL_FILES[@]}"; do echo "checkout ${f}" >"${PR}/${f}"; done
echo "checkout install notes" >"${PR}/docs/INSTALL_SERVER.md"
# mkdevtree <dir> <marker>: the real dev overlays in <dir>/dev-profiles/
# (with a marker comment, so the test can tell which tree a ZIP's copies
# came from) and a src/ that registers every cvar they set (the lint looks
# the names up in the packed tree's src/; the real src/ is too big to copy).
mkdevtree() {
	local f
	mkdir -p "$1/dev-profiles" "$1/src/game"
	for f in "${DEVPROFILE_FILES[@]}"; do
		# The stable repo has no dev-profiles/ (the overlays are private to
		# the dev line since v0.25.0), so the packaging tests below use a
		# small fixed stand-in overlay there: one comment and one setting of
		# a cvar the stand-in src/ registers. That still exercises the
		# packing, the lint and the verify-zip byte comparison.
		if [ -f "${ROOT}/dev-profiles/${f}" ]; then
			{ cat "${ROOT}/dev-profiles/${f}"; echo "// $2"; } >"$1/dev-profiles/${f}"
		else
			printf '// stand-in dev overlay %s (test fixture)\nset vg_test_overlay "1"   // fixture setting\n// %s\n' "${f}" "$2" >"$1/dev-profiles/${f}"
		fi
	done
	sed -nE 's/^[[:blank:]]*(set|seta|sets)[[:blank:]]+([A-Za-z0-9_]+).*/static const char *c_\2 = "\2";/p' \
		"$1"/dev-profiles/*.cfg | sort -u >"$1/src/game/devprofile_cvars.c"
}
mkdevtree "${PR}" "checkout"
cat >"${PR}/scripts/ci/verify-release-layout.sh" <<'VRL'
#!/usr/bin/env bash
echo "stub verify-release-layout $* skip=[${VG_SKIP_PLATFORMS:-}] manual=[${VG_EXPECT_MANUAL:-}]" | tee -a "${VRL_LOG}"
exit "${VRL_RC:-0}"
VRL
chmod +x "${PR}/scripts/ci/verify-release-layout.sh"
PD="${PR}/scripts/ci/package-dev-local.sh"
# The tree the release was "built from" (VG_SRC_DIR), different texts.
SRCT="${T}/srctree"
mkdir -p "${SRCT}/docs"
for f in "${VG_LEGAL_FILES[@]}"; do echo "tag tree ${f}" >"${SRCT}/${f}"; done
echo "tag tree install notes" >"${SRCT}/docs/INSTALL_SERVER.md"
mkdevtree "${SRCT}" "tag tree"

LTAG=v0.99.0-dev4
LPK3="$(vg_pk3_main "${LTAG}")"
mkdir -p "${T}/lp"
cp "${T}/a.pk3" "${T}/lp/${LPK3}"
# Fake stripped modules of the six required platforms (no macOS, like a
# local build), in CI's prebuilt/mod-<platform>/ layout.
PB="${T}/prebuilt"
for p in "${VG_PLATFORMS[@]}"; do
	[ "${p}" = macos ] && continue
	mkdir -p "${PB}/mod-${p}"
	for m in qagame tvgame; do echo "${p} ${m}" >"${PB}/mod-${p}/$(vg_mod_file "${p}" "${m}")"; done
done
echo "INSTALL notes" >"${T}/INSTALL.txt"
# pkg <out> [<pk3>] [<prebuilt>]: run it offline against the fake cache
# (extra settings such as VG_SRC_DIR come from the caller's environment).
pkg() {
	: >"${T}/vrl.log"
	env VG_OMNIBOT_CACHE="${OBC}" VG_OMNIBOT_OFFLINE=1 VRL_LOG="${T}/vrl.log" \
		"${PD}" "${LTAG}" "${2:-${T}/lp/${LPK3}}" "${3:-${PB}}" "$1" "${T}/INSTALL.txt"
}
# mode_of <zip> <entry>: the permission string zipinfo shows.
mode_of() { zipinfo "$1" "$2" 2>/dev/null | awk 'NR==1 {print $1}'; }
LO="${T}/lout"
SZ="${LO}/vanguard-${LTAG}-server.zip"
MZ="${LO}/vanguard-${LTAG}-multiplatform.zip"
# (An assignment in front of a function call reaches the commands the
# function runs: VG_SRC_DIR gets to package-dev-local.sh.)
VG_SRC_DIR="${SRCT}" expect "5a. local dev release assembled" 0 pkg "${LO}"
has "5a" "release assets ${LTAG}: consistent \\(2 ZIP"
has "5a" "Omni-bot runtime present"
has "5a" "2 Lua example\\(s\\) in vanguard/lua/modes/ = the pk3's"
has "5a" "legal files in every ZIP"
has "5a" "dev server overlays present \\(vanguard/dev-profiles/\\)"
has "5a" "dev profiles: vanguard-${LTAG}-server.zip carries vanguard/dev-profiles/"
has "5a" "== dev profiles .*: OK \\(4 files"
assert "5a. the layout check ran: server-zip, macOS allowed to be missing, no manual" \
	grep -qxF "stub verify-release-layout server-zip ${SZ} skip=[macos] manual=[]" "${T}/vrl.log"
assert "5a. upload set = 2 ZIPs + standalone pk3 + SHA256SUMS" test "$(ls "${LO}" | LC_ALL=C sort | tr '\n' ' ')" = "SHA256SUMS vanguard-${LTAG}-multiplatform.zip vanguard-${LTAG}-server.zip ${LPK3} "
same_file "5a. standalone pk3 = the input pk3" "${LO}/${LPK3}" "${T}/lp/${LPK3}"
expect "5a. check on the set" 0 "${RA}" check "${LO}" "${LTAG}"
unzip -Z1 "${SZ}" >"${T}/list"
# The CI server ZIP layout (build-all.yml "Assemble server ZIP").
want_entries=("vanguard/${LPK3}" vanguard/description.txt INSTALL.md "${VG_LEGAL_FILES[@]}"
	vanguard/omni-bot/global_scripts/main.gm)
for p in "${VG_PLATFORMS[@]}"; do
	[ "${p}" = macos ] && continue
	want_entries+=("vanguard/$(vg_mod_file "${p}" qagame)" "vanguard/$(vg_mod_file "${p}" tvgame)")
	vg_has_omnibot "${p}" && want_entries+=("vanguard/omni-bot/$(vg_omnibot_file "${p}")")
done
for f in "${VG_LUA_EXAMPLES[@]}"; do want_entries+=("vanguard/lua/modes/${f}"); done
for e in "${want_entries[@]}"; do
	assert "5a. server ZIP has ${e}" grep -qxF "${e}" "${T}/list"
done
for f in "${NAV}"/*; do
	assert "5a. server ZIP has the overlay ${f##*/}" grep -qxF "vanguard/omni-bot/et/nav/${f##*/}" "${T}/list"
done
assert "5a. no manual/ without VG_MANUAL_DIR" test -z "$(grep '^manual/' "${T}/list" || true)"
for f in "${VG_LUA_EXAMPLES[@]}"; do
	assert "5a. plain ${f} = the pk3's copy" cmp -s <(unzip -p "${SZ}" "vanguard/lua/modes/${f}") <(unzip -p "${T}/lp/${LPK3}" "lua/modes/${f}")
done
assert "5a. legal files come from VG_SRC_DIR" test "$(unzip -p "${SZ}" COPYING.txt)" = "tag tree COPYING.txt"
assert "5a. INSTALL.md = VG_SRC_DIR's docs/INSTALL_SERVER.md" test "$(unzip -p "${SZ}" INSTALL.md)" = "tag tree install notes"
for f in "${DEVPROFILE_FILES[@]}"; do
	assert "5a. server ZIP has the dev overlay ${f}" grep -qxF "vanguard/dev-profiles/${f}" "${T}/list"
	assert "5a. dev overlay ${f} = VG_SRC_DIR's dev-profiles/${f}" cmp -s <(unzip -p "${SZ}" "vanguard/dev-profiles/${f}") "${SRCT}/dev-profiles/${f}"
done
assert "5a. dev overlays 644 (CI permissions)" test "$(mode_of "${SZ}" vanguard/dev-profiles/fun.cfg)" = "-rw-r--r--"
assert "5a. description.txt names the dev build" test "$(unzip -p "${SZ}" vanguard/description.txt)" = "VanguardMod ${LTAG}"
assert "5a. modules 755 (CI permissions)" test "$(mode_of "${SZ}" vanguard/qagame_mp_x86.dll)" = "-rwxr-xr-x"
assert "5a. data 644 (CI permissions)" test "$(mode_of "${SZ}" vanguard/lua/modes/hello_mode.lua) $(mode_of "${SZ}" LICENSE)" = "-rw-r--r-- -rw-r--r--"
unzip -Z1 "${MZ}" >"${T}/list"
for p in "${VG_PLATFORMS[@]}"; do
	[ "${p}" = macos ] && continue
	assert "5a. multiplatform ZIP has server-${p}/" grep -qxF "server-${p}/$(vg_mod_file "${p}" qagame)" "${T}/list"
done
assert "5a. multiplatform ZIP has INSTALL.txt" grep -qxF INSTALL.txt "${T}/list"
for f in "${VG_LEGAL_FILES[@]}"; do
	assert "5a. multiplatform ZIP has ${f}" grep -qxF "${f}" "${T}/list"
done
expect "5b. output directory not empty" 2 pkg "${LO}"
has "5b" "is not empty"
rm -rf "${T}/pb-noarm"
cp -a "${PB}" "${T}/pb-noarm"
rm -f "${T}/pb-noarm/mod-linux-armv7/qagame.mp.arm.so"
expect "5c. a required platform is missing" 1 pkg "${T}/lout-c" "" "${T}/pb-noarm"
has "5c" "mod-linux-armv7/ lacks qagame.mp.arm.so"
cp "${T}/a.pk3" "${T}/lp/vanguard_wrong.pk3"
expect "5d. pk3 not named for the tag" 1 pkg "${T}/lout-d" "${T}/lp/vanguard_wrong.pk3"
has "5d" "is not named ${LPK3}"

# 5e: no VG_SRC_DIR = this checkout's texts.
expect "5e. default source tree = this checkout" 0 pkg "${T}/lout-e"
assert "5e. legal files from the checkout" test "$(unzip -p "${T}/lout-e/vanguard-${LTAG}-server.zip" NOTICE)" = "checkout NOTICE"
assert "5e. dev overlays from the checkout" grep -qxF "// checkout" <(unzip -p "${T}/lout-e/vanguard-${LTAG}-server.zip" vanguard/dev-profiles/cup.cfg)
assert "5e. multiplatform legal files from the checkout" test "$(unzip -p "${T}/lout-e/vanguard-${LTAG}-multiplatform.zip" LICENSE)" = "checkout LICENSE"

# 5f: the manual, packed like CI and announced to the layout check.
mkdir -p "${T}/man"
printf '%%PDF en\n' >"${T}/man/vanguardmod-manual-v9.9.9.pdf"
printf '%%PDF de\n' >"${T}/man/vanguardmod-manual-v9.9.9-de.pdf"
VG_MANUAL_DIR="${T}/man" expect "5f. with VG_MANUAL_DIR" 0 pkg "${T}/lout-f"
unzip -Z1 "${T}/lout-f/vanguard-${LTAG}-server.zip" >"${T}/list"
assert "5f. manual/ has both PDFs" test "$(grep '^manual/.' "${T}/list" | LC_ALL=C sort | tr '\n' ' ')" = "manual/vanguardmod-manual-v9.9.9-de.pdf manual/vanguardmod-manual-v9.9.9.pdf "
assert "5f. the layout check requires that manual" grep -qF "manual=[v9.9.9]" "${T}/vrl.log"
assert "5f. no manual in the multiplatform ZIP" test -z "$(unzip -Z1 "${T}/lout-f/vanguard-${LTAG}-multiplatform.zip" | grep '^manual/' || true)"
mkdir -p "${T}/man-en"
cp "${T}/man/vanguardmod-manual-v9.9.9.pdf" "${T}/man-en/"
VG_MANUAL_DIR="${T}/man-en" expect "5g. manual without the German PDF" 1 pkg "${T}/lout-g"
has "5g" "want exactly one vanguardmod-manual-<mv>-de.pdf, found 0"
mkdir -p "${T}/man-de"
cp "${T}/man/vanguardmod-manual-v9.9.9-de.pdf" "${T}/man-de/"
VG_MANUAL_DIR="${T}/man-de" expect "5g. manual without the English PDF" 1 pkg "${T}/lout-g2"
has "5g" "no vanguardmod-manual-v9.9.9.pdf next to the German one"

# 5h: a source tree without one legal file is refused before packing.
rm -rf "${T}/src-nonotice"
cp -a "${SRCT}" "${T}/src-nonotice"
rm -f "${T}/src-nonotice/NOTICE"
VG_SRC_DIR="${T}/src-nonotice" expect "5h. source tree without NOTICE" 1 pkg "${T}/lout-h"
has "5h" "src-nonotice/NOTICE missing or empty"
assert "5h. nothing written" test ! -e "${T}/lout-h"

# 5i: a pk3 without the Lua examples cannot give the server ZIP its copies.
PK3_NO_LUA=1 mkpk3 "${T}/lp-nolua.pk3" build-nolua
mkdir -p "${T}/lpn"
cp "${T}/lp-nolua.pk3" "${T}/lpn/${LPK3}"
expect "5i. pk3 without lua/modes/" 1 pkg "${T}/lout-i" "${T}/lpn/${LPK3}"
has "5i" "${LPK3} has no lua/modes/${VG_LUA_EXAMPLES[0]}"

# 5j: the layout check fails -> no SHA256SUMS, nothing to upload.
VRL_RC=1 expect "5j. a failing layout check stops the packaging" 1 pkg "${T}/lout-j"
assert "5j. no SHA256SUMS written" test ! -e "${T}/lout-j/SHA256SUMS"

# 5k: with macOS modules, macOS is packed and nothing may be skipped.
rm -rf "${T}/pb-mac"
cp -a "${PB}" "${T}/pb-mac"
mkdir -p "${T}/pb-mac/mod-macos"
for m in qagame tvgame; do echo "mac ${m}" >"${T}/pb-mac/mod-macos/$(vg_mod_file macos "${m}")"; done
expect "5k. with macOS modules" 0 pkg "${T}/lout-k" "" "${T}/pb-mac"
assert "5k. qagame_mac packed" grep -qxF vanguard/qagame_mac <(unzip -Z1 "${T}/lout-k/vanguard-${LTAG}-server.zip")
assert "5k. nothing allowed to be missing" grep -qF "skip=[] manual=[]" "${T}/vrl.log"

# 5l: a dev4+ tag from a tree without dev-profiles/ is refused before
# anything is written (the dev egg would silently run the plain profile).
rm -rf "${T}/src-nodp"
cp -a "${SRCT}" "${T}/src-nodp"
rm -rf "${T}/src-nodp/dev-profiles"
VG_SRC_DIR="${T}/src-nodp" expect "5l. dev4 tree without dev-profiles/" 1 pkg "${T}/lout-l"
has "5l" "src-nodp/dev-profiles missing: ${LTAG} must ship the dev server overlays"
assert "5l. nothing written" test ! -e "${T}/lout-l"
# 5m: a broken overlay (unknown cvar) is refused by the lint, nothing written.
rm -rf "${T}/src-baddp"
cp -a "${SRCT}" "${T}/src-baddp"
echo 'seta vg_fun_adz "1"' >>"${T}/src-baddp/dev-profiles/fun.cfg"
VG_SRC_DIR="${T}/src-baddp" expect "5m. a dev overlay that fails the lint" 1 pkg "${T}/lout-m"
has "5m" "cvar vg_fun_adz is not registered"
assert "5m. nothing written" test ! -e "${T}/lout-m"
# 5n: an older dev tag re-packed from its own tree (no dev-profiles/ yet):
# packed without overlays, and the check accepts that for dev1..dev3.
OTAG3=v0.25.0-dev3
mkdir -p "${T}/lp3"
cp "${T}/a.pk3" "${T}/lp3/$(vg_pk3_main "${OTAG3}")"
: >"${T}/vrl.log"
VG_SRC_DIR="${T}/src-nodp" expect "5n. dev3 tree without dev-profiles/ (re-pack)" 0 \
	env VG_OMNIBOT_CACHE="${OBC}" VG_OMNIBOT_OFFLINE=1 VRL_LOG="${T}/vrl.log" \
	"${PD}" "${OTAG3}" "${T}/lp3/$(vg_pk3_main "${OTAG3}")" "${PB}" "${T}/lout-n" "${T}/INSTALL.txt"
has "5n" "packed without dev server overlays \\(rule: optional\\)"
assert "5n. no vanguard/dev-profiles/ in the ZIP" test -z "$(unzip -Z1 "${T}/lout-n/vanguard-${OTAG3}-server.zip" | grep '^vanguard/dev-profiles/' || true)"
# 5o: DEV_PROFILES_DIR overrides the tree's set (test hook, documented).
rm -rf "${T}/dp-alt"
cp -a "${SRCT}/dev-profiles" "${T}/dp-alt"
echo "// alt set" >>"${T}/dp-alt/common.cfg"
VG_SRC_DIR="${SRCT}" DEV_PROFILES_DIR="${T}/dp-alt" expect "5o. DEV_PROFILES_DIR" 0 pkg "${T}/lout-o"
assert "5o. the ZIP carries that set" grep -qxF "// alt set" <(unzip -p "${T}/lout-o/vanguard-${LTAG}-server.zip" vanguard/dev-profiles/common.cfg)

echo "== 6. verify-release-layout.sh: legal files + Lua examples"
VRLR="${ROOT}/scripts/ci/verify-release-layout.sh"
# mkclient <zip> [<legal file to leave out>]: a complete fake client ZIP
# (the client check has no module part, so it runs end to end).
mkclient() {
	local d="${T}/clsrc" f
	rm -rf "${d}"
	mkdir -p "${d}/vanguard"
	cp "${A_PK3}" "${d}/vanguard/"
	echo client >"${d}/vanguard/description.txt"
	echo "install notes" >"${d}/INSTALL.md"
	for f in "${VG_LEGAL_FILES[@]}"; do
		[ "${f}" = "${2:-}" ] || echo "legal ${f}" >"${d}/${f}"
	done
	rm -f "$1"
	(cd "${d}" && zip -q -r -X "$1" .)
	rm -rf "${d}"
}
mkclient "${T}/vrl-client.zip"
expect "6a. client-zip with every legal file" 0 "${VRLR}" client-zip "${T}/vrl-client.zip"
mkclient "${T}/vrl-client-nocopying.zip" COPYING.txt
expect "6b. client-zip without COPYING.txt" 1 "${VRLR}" client-zip "${T}/vrl-client-nocopying.zip"
has "6b" "no COPYING.txt \\(legal file"
# Server ZIP: the module checks fail on fake modules (exit 1 either way),
# so only the messages of the two new parts are compared.
mkzip "${T}/vrl-server.zip" "${A_PK3}" server
expect "6c. server-zip, fake modules (fails for them)" 1 "${VRLR}" server-zip "${T}/vrl-server.zip"
if grep -qE 'legal file|lua/modes' "${T}/log"; then
	bad "6c: complains about legal files / Lua examples that are there:"
	grep -E 'legal file|lua/modes' "${T}/log" | sed 's/^/         /'
else
	ok "6c: no complaint about the legal files and Lua examples it has"
fi
LEGAL_SKIP=LICENSE LUA_SKIP=hello_mode.lua mkzip "${T}/vrl-server-bad.zip" "${A_PK3}" server
expect "6d. server-zip without LICENSE and hello_mode.lua" 1 "${VRLR}" server-zip "${T}/vrl-server-bad.zip"
has "6d" "no LICENSE \\(legal file"
has "6d" "missing vanguard/lua/modes/hello_mode.lua"

echo "== 7. wiring: one list for packing and checking"
BA="${ROOT}/.github/workflows/build-all.yml"
assert "7a. build-all.yml sources release-layout.sh in both assemble steps" \
	test "$(grep -c '^ *\. scripts/ci/release-layout\.sh$' "${BA}")" -eq 2
assert "7a. build-all.yml copies \"\${VG_LEGAL_FILES[@]}\" into both ZIPs" \
	test "$(grep -cF 'cp "${VG_LEGAL_FILES[@]}" "${STAGING}/"' "${BA}")" -eq 2
assert "7a. build-all.yml copies the Lua examples from VG_LUA_EXAMPLES" grep -qF 'for f in "${VG_LUA_EXAMPLES[@]}"; do' "${BA}"
assert "7a. no hand-written legal file list left in build-all.yml" test -z "$(grep -E '^\s*cp .*COPYING\.txt' "${BA}" || true)"
assert "7a. no hand-written Lua file list left in build-all.yml" test -z "$(grep -E '^\s*cp .*hello_mode\.lua' "${BA}" || true)"
for f in verify-release-layout.sh release-assets.sh package-dev-local.sh; do
	assert "7b. ${f} sources release-layout.sh" grep -qF '. "${SCRIPT_DIR}/release-layout.sh"' "${ROOT}/scripts/ci/${f}"
done
assert "7b. verify-release-layout.sh has no own Lua file list" test -z "$(grep -F 'hello_mode.lua example_oitc.lua' "${VRLR}" || true)"
assert "7d. build-all.yml packs the dev overlays from DEVPROFILE_FILES" grep -qF 'for f in "${DEVPROFILE_FILES[@]}"; do' "${BA}"
assert "7d. build-all.yml verifies them in the server ZIP" grep -qF 'scripts/ci/dev-profiles.sh verify-zip "vanguard-${VERSION}-server.zip"' "${BA}"
for f in release-assets.sh package-dev-local.sh; do
	assert "7d. ${f} sources dev-profiles.sh" grep -qF '. "${SCRIPT_DIR}/dev-profiles.sh"' "${ROOT}/scripts/ci/${f}"
done
assert "7c. package-dev-local.sh runs the CI layout check" grep -qF '"${SCRIPT_DIR}/verify-release-layout.sh" server-zip' "${ROOT}/scripts/ci/package-dev-local.sh"

echo
echo "releaseassets tests: ${PASS} passed, ${FAIL} failed"
[ "${FAIL}" -eq 0 ]
