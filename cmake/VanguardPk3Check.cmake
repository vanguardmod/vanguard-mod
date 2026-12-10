# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 wahke
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# VanguardPk3Check.cmake — script mode (cmake -P), run by the mod pk3
# step in ETLBuildMod.cmake right after the pk3 is written, and by
# tests/pk3name/run_tests.sh against hand-made archives.
#
# WHY: up to v0.20.1 the tar command named ui/version_generated.h
# explicitly although the staged ui/ directory (already in the list)
# contains it, so every pk3 carried the file twice. Nothing broke (the
# engine's pk3 reader takes one of the two identical entries), but a
# duplicate entry is ambiguous by definition: with two DIFFERENT
# contents the file the game sees depends on the zip reader, and tools
# like unzip ask interactively. This check makes any duplicate a build
# error instead of a silent surprise in a released pk3.
#
# How: `cmake -E tar tf` (libarchive) walks the local headers, so a name
# stored twice is listed twice; no unzip/python needed on the builder.
# Names are compared case-insensitively, like the engine's file system
# (FS_FilenameCompare): "UI/x.menu" and "ui/x.menu" shadow each other
# in game just like an exact duplicate.
#
# Input: VG_PK3 (path of the archive). Fails (FATAL_ERROR) with the list
# of duplicated names; prints nothing on success.

# Script mode starts with old policies: IN_LIST needs CMP0057.
cmake_policy(SET CMP0057 NEW)

if(NOT VG_PK3)
	message(FATAL_ERROR "VanguardPk3Check.cmake: VG_PK3 is required")
endif()
if(NOT EXISTS "${VG_PK3}")
	message(FATAL_ERROR "VanguardPk3Check.cmake: ${VG_PK3} does not exist")
endif()

execute_process(
	COMMAND "${CMAKE_COMMAND}" -E tar tf "${VG_PK3}"
	OUTPUT_VARIABLE _vg_list
	RESULT_VARIABLE _vg_rc
	ERROR_VARIABLE _vg_err
)
if(NOT _vg_rc EQUAL 0)
	message(FATAL_ERROR "VanguardPk3Check.cmake: cannot list ${VG_PK3}: ${_vg_err}")
endif()

# One entry per line. A ';' in a name would split it into list items
# (CMake lists): escape it first, names in our pk3 never contain one,
# but a false "duplicate" must not come from the list syntax.
string(REPLACE ";" "\\;" _vg_list "${_vg_list}")
string(REPLACE "\n" ";" _vg_lines "${_vg_list}")

set(_vg_seen "")
set(_vg_dupes "")
foreach(_vg_name IN LISTS _vg_lines)
	if(_vg_name STREQUAL "")
		continue()
	endif()
	string(TOLOWER "${_vg_name}" _vg_key)
	if(_vg_key IN_LIST _vg_seen)
		if(NOT _vg_name IN_LIST _vg_dupes)
			list(APPEND _vg_dupes "${_vg_name}")
		endif()
	else()
		list(APPEND _vg_seen "${_vg_key}")
	endif()
endforeach()

if(_vg_dupes)
	list(JOIN _vg_dupes ", " _vg_dupes_text)
	message(FATAL_ERROR "VanguardPk3Check.cmake: ${VG_PK3} has duplicate entries: ${_vg_dupes_text}")
endif()
