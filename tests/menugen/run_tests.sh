#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - the generated in-game menu pages (etmain/ui: vote,
# options, server info, changelog, dialogs) match their generators in
# tools/menu-gen (README there). Why: a hand edit of a generated page is
# lost at the next generator run, so page and generator must agree.
# Since the fix in v0.19.2 also: every dialog a page opens is drawn
# above that page (test_menu_dialogs.py: in game, the EXIT dialog was
# painted under the ESC menu and EXIT seemed to do nothing).
# Needs python3 and a C preprocessor (cc, or $CC); run from anywhere.
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 tools/menu-gen/run_all.py --check
python3 tests/menugen/test_menu_dialogs.py
