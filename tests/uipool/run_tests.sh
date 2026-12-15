#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - ui memory pool guard (v0.19.1 hotfix) and, since
# v0.25.0-dev4, the i18n load check (see make_catalogue below).
#
# Why: v0.19.0's menus needed 4.49 MB of the ui memory pool on 32-bit
# builds, which only had 4 MB (upstream halves the pool on x86). The
# 32-bit Windows client closed itself right after downloading the mod;
# every rig and CI run was 64-bit, so nobody saw it. This test loads the
# real, built ui module headless (tests/uipool/uipool_host.c: a stub
# engine with the engine's own menu precompiler), lets UI_Init parse
# EVERY menu and checks the "VanguardMod: ui memory pool ..." line
# (UI_MemoryReport in src/ui/ui_shared.c):
#   - the ui initialised (no trap_Error, no crash),
#   - memory pool and string pool are at most LIMIT percent full
#     (default 75 = at least 25 % headroom for the next menus).
# Each ui.mp.<arch>.so is run by a host built for its own bitness, so
# a 32-bit (i386) build checks the 32-bit pool - the same pool size and
# nearly the same struct sizes as the win-x86 DLL.
# Each module runs twice (v0.25.0-dev4): as seen by an ET: Legacy 2.86.2
# client and by a vanilla 2.60b client (UIPOOL_CLIENT, uipool_host.c).
# Since the etLegacyClient fix an ET: Legacy client parses the menus
# with the ETLEGACY define and more items; before it, every client took
# the 2.60b path and only that one was measured. The host's
# "ui detected ET: Legacy" line must match the kind, so a broken
# detection fails here too instead of silently measuring the wrong path.
#
# Usage: tests/uipool/run_tests.sh <build-dir> [<build-dir>...]
#   <build-dir> is a cmake build of the mod (BUILD_MOD=ON; the pk3 is
#   not needed): its <MODNAME>/ui.mp.*.so are tested, the menus come from
#   the repo's etmain/ plus the build's generated etmain/ui/
#   version_generated.h. Needs cc (and gcc-multilib for i386 modules).
#   LIMIT=<percent> overrides the threshold.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
LIMIT="${LIMIT:-75}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

if [ "$#" -lt 1 ]; then
	echo "usage: $0 <build-dir> [<build-dir>...]" >&2
	exit 2
fi

# one host per bitness, compiled on demand: the precompiler and q_shared
# come from the source tree, exactly as the engine builds them
build_host() {
	local bits="$1"
	[ -x "${WORK}/host${bits}" ] && return 0
	"${CC}" -m"${bits}" -O1 -w -o "${WORK}/host${bits}" \
		"${ROOT}/tests/uipool/uipool_host.c" \
		"${ROOT}/src/botlib/l_precomp.c" "${ROOT}/src/botlib/l_script.c" \
		"${ROOT}/src/qcommon/q_shared.c" "${ROOT}/src/qcommon/q_math.c" \
		-ldl -lm
}

# v0.25.0-dev4: i18n load check. The German catalogue the pk3 ships
# (cmake/VanguardLocale.cmake: ETLegacy's locale/mod/de.po with our
# assets/locale/de.po appended, our header dropped) is loaded by the
# REAL ui module through its own catalogue code (src/qcommon/i18n.c,
# MODLIB=1), which refuses the WHOLE file when it does not fit
# (I18N_MAX_ENTRIES / I18N_MAX_CATALOG_BYTES) - then every text is
# English. tests/i18n checks the counts against the limits; this
# proves the ui really loads the file:
#   real    the shipped catalogue           -> German, no warning
#   padded  + 2500 tiny entries (> 4096,    -> German, no warning
#           ETLegacy's old limit; < 8192)
#   over    + 5000 tiny entries (> 8192)    -> refused ("translation
#           table overflow", or "too large" with the old 512 KiB),
#           English (the check can see a failure)
# "vg_adminmenu" while not connected prints a translated sentence.
I18N_DE="$(grep -A1 '^msgid "The admin menu works only on a server."$' "${ROOT}/assets/locale/de.po" \
	| sed -n 's/^msgstr "\(.*\)"$/\1/p')"
I18N_EN="The admin menu works only on a server."
make_catalogue() {
	local dir="$1" pad="$2" i
	mkdir -p "${dir}/locale/mod"
	{
		cat "${ROOT}/etmain/locale/mod/de.po"
		printf '\n\n# ---- VanguardMod (assets/locale/de.po) ----\n\n'
		sed '1,/^$/d' "${ROOT}/assets/locale/de.po"
		for ((i = 0; i < pad; i++)); do
			printf 'msgid "vgpad%05d"\nmsgstr "p"\n\n' "${i}"
		done
	} > "${dir}/locale/mod/de.po"
}
make_catalogue "${WORK}/cat_real" 0
make_catalogue "${WORK}/cat_padded" 2500
make_catalogue "${WORK}/cat_over" 5000

# i18n_check <host> <ui.so> <gen> <catalogue root> <expect: de|overflow>
i18n_check() {
	local host="$1" so="$2" gen="$3" cat="$4" want="$5" log rc
	log="${WORK}/i18n_$(basename "${cat}")_$(basename "${so}").log"
	set +e
	UIPOOL_LANG=de UIPOOL_CMD=vg_adminmenu "${host}" "${so}" "${gen}" "${cat}" "${ROOT}/etmain" > "${log}" 2>&1
	rc=$?
	set -e
	if [ "${rc}" -ne 0 ]; then
		echo "FAIL ${so}: i18n $(basename "${cat}"): ui did not initialise (exit ${rc})"
		return 1
	fi
	if [ "${want}" = "de" ]; then
		if grep -aqE 'translation table overflow|translation file .* is too large|failed to parse' "${log}" \
			|| ! grep -aqF "${I18N_DE}" "${log}"; then
			echo "FAIL ${so}: i18n $(basename "${cat}"): German catalogue not loaded"
			grep -aE 'WARNING|admin menu|Admin-Men' "${log}" | head -n 3 || true
			return 1
		fi
	else
		if ! grep -aqE 'translation table overflow|translation file .* is too large' "${log}" || ! grep -aqF "${I18N_EN}" "${log}"; then
			echo "FAIL ${so}: i18n $(basename "${cat}"): overflow not detected"
			return 1
		fi
	fi
	echo "ok   ${so}: i18n $(basename "${cat}") (${want})"
}

fail=0
tested=0
for build in "$@"; do
	build="$(cd "${build}" && pwd)"
	gen="${build}/etmain"
	if [ ! -f "${gen}/ui/version_generated.h" ]; then
		echo "FAIL ${build}: etmain/ui/version_generated.h missing (configure the build first)"
		fail=1
		continue
	fi
	while IFS= read -r so; do
		case "${so}" in
			*.i386.so) bits=32 ;;
			*.x86_64.so) bits=64 ;;
			*) echo "skip ${so} (not runnable on this host)"; continue ;;
		esac
		build_host "${bits}"
		for client in etl vanilla; do
			log="${WORK}/$(basename "${so}").${client}.log"
			case "${client}" in etl) want=yes ;; *) want=no ;; esac
			set +e
			# roots: generated header first, then the menus of the repo
			UIPOOL_CLIENT="${client}" "${WORK}/host${bits}" "${so}" "${gen}" "${ROOT}/etmain" > "${log}" 2>&1
			rc=$?
			set -e
			line="$(grep -a '^VanguardMod: ui memory pool' "${log}" | tail -n 1 || true)"
			tested=$((tested + 1))
			if [ "${rc}" -ne 0 ] || [ -z "${line}" ]; then
				echo "FAIL ${so} [${client}]: ui did not initialise (exit ${rc})"
				grep -aE 'UI_Alloc|trap_Error|Com_Error|uipool_host' "${log}" | head -n 5 || true
				fail=1
				continue
			fi
			if ! grep -aq "^uipool_host: client ${client}, ui detected ET: Legacy: ${want}\$" "${log}"; then
				echo "FAIL ${so} [${client}]: the ui's ET: Legacy detection is not '${want}'"
				grep -a '^uipool_host: client' "${log}" || true
				fail=1
				continue
			fi
			mem="$(sed -E 's/.*memory pool [0-9]+ of [0-9]+ bytes \(([0-9]+)%\).*/\1/' <<< "${line}")"
			str="$(sed -E 's/.*string pool [0-9]+ of [0-9]+ bytes \(([0-9]+)%\).*/\1/' <<< "${line}")"
			if [ "${mem}" -gt "${LIMIT}" ] || [ "${str}" -gt "${LIMIT}" ]; then
				echo "FAIL ${so} [${client}]: pools above ${LIMIT}%: ${line#VanguardMod: }"
				fail=1
			else
				echo "ok   ${so} [${client}]: ${line#VanguardMod: }"
			fi
		done
		# the i18n load check runs once per module, as a 2.60b client
		# (no UIPOOL_CLIENT): loading the catalogue does not depend on
		# the engine detection
		i18n_check "${WORK}/host${bits}" "${so}" "${gen}" "${WORK}/cat_real" de || fail=1
		i18n_check "${WORK}/host${bits}" "${so}" "${gen}" "${WORK}/cat_padded" de || fail=1
		i18n_check "${WORK}/host${bits}" "${so}" "${gen}" "${WORK}/cat_over" overflow || fail=1
	done < <(find "${build}" -maxdepth 2 -name 'ui.mp.*.so' | sort)
done

if [ "${tested}" -eq 0 ]; then
	echo "FAIL no ui.mp.*.so found in: $*"
	exit 1
fi
exit "${fail}"
