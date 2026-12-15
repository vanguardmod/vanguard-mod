#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# release-layout.sh — single source of truth for the NON-binary files a
# VanguardMod release ZIP carries next to the modules and the pk3: the
# legal files and the plain Lua game-mode examples.
#
# Sourced (not executed) by:
#   .github/workflows/build-all.yml   "Assemble server ZIP" / "Assemble
#                                     client ZIP" (what CI packs)
#   scripts/ci/package-dev-local.sh   (what a local dev release packs)
#   scripts/ci/verify-release-layout.sh, scripts/ci/release-assets.sh
#                                     (what the checks require)
# The platform list and the module / bot library names are NOT here:
# they live in scripts/ci/mod-platforms.sh.
#
# WHY ONE LIST: v0.25.0-dev1..dev3 were packaged locally by a hand-written
# script that copied the pk3 and two server modules and nothing else. The
# server ZIPs had no Omni-bot runtime (fixed by scripts/ci/stage-omnibot.sh),
# and also none of the files below: no GPL text with the GPL binaries and
# no plain Lua examples for the admins who test game modes. A file list
# repeated in a workflow, a packaging script and two checks drifts; this
# one is used by all of them, so adding a file here makes CI pack it, the
# local packaging pack it and both checks require it.

# Legal files, top level of EVERY release ZIP (server, client, the
# -multiplatform ZIP of a local dev release). All of them ship GPL
# binaries (the server modules loose, cgame/ui inside the pk3), and the
# GPL asks for the full licence text with them, not just a pointer:
#   LICENSE             the licence notice (GPL-3.0-or-later, copyright
#                       lines, pointer to COPYING.txt)
#   COPYING.txt         the full GPL-3.0 text
#   COPYRIGHT           copyright holders
#   NOTICE              third-party components and their licences
#   ACKNOWLEDGEMENTS.md human-readable credits (maps, waypoints, art)
# Taken from the repository root of the tree the release was built from.
# shellcheck disable=SC2034  # used by the scripts that source this file
VG_LEGAL_FILES=(
	LICENSE
	COPYING.txt
	COPYRIGHT
	NOTICE
	ACKNOWLEDGEMENTS.md
)

# Lua game-mode examples (docs/LUA.md) that the SERVER ZIP carries as
# plain files in vanguard/lua/modes/, next to the copies inside the pk3
# (since v0.21.0): admins read and copy them without unpacking the pk3.
# The plain copy must be byte-identical to the pk3's (the engine prefers
# the plain file, see build-all.yml "Assemble server ZIP"). Source:
# etmain/lua/modes/<name> in CI (the tree the pk3 is built from), the
# pk3 itself in package-dev-local.sh (identical by construction). Client
# ZIPs carry none: clients never run Lua.
# shellcheck disable=SC2034  # used by the scripts that source this file
VG_LUA_EXAMPLES=(
	hello_mode.lua
	example_oitc.lua
)
