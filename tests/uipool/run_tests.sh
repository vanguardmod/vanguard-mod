#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - ui memory pool guard (v0.19.1 hotfix).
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
		log="${WORK}/$(basename "${so}").log"
		set +e
		# roots: generated header first, then the menus of the repo
		"${WORK}/host${bits}" "${so}" "${gen}" "${ROOT}/etmain" > "${log}" 2>&1
		rc=$?
		set -e
		line="$(grep -a '^VanguardMod: ui memory pool' "${log}" | tail -n 1 || true)"
		tested=$((tested + 1))
		if [ "${rc}" -ne 0 ] || [ -z "${line}" ]; then
			echo "FAIL ${so}: ui did not initialise (exit ${rc})"
			grep -aE 'UI_Alloc|trap_Error|Com_Error|uipool_host' "${log}" | head -n 5 || true
			fail=1
			continue
		fi
		mem="$(sed -E 's/.*memory pool [0-9]+ of [0-9]+ bytes \(([0-9]+)%\).*/\1/' <<< "${line}")"
		str="$(sed -E 's/.*string pool [0-9]+ of [0-9]+ bytes \(([0-9]+)%\).*/\1/' <<< "${line}")"
		if [ "${mem}" -gt "${LIMIT}" ] || [ "${str}" -gt "${LIMIT}" ]; then
			echo "FAIL ${so}: pools above ${LIMIT}%: ${line#VanguardMod: }"
			fail=1
		else
			echo "ok   ${so}: ${line#VanguardMod: }"
		fi
	done < <(find "${build}" -maxdepth 2 -name 'ui.mp.*.so' | sort)
done

if [ "${tested}" -eq 0 ]; then
	echo "FAIL no ui.mp.*.so found in: $*"
	exit 1
fi
exit "${fail}"
