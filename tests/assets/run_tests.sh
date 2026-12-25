#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - can the oldest supported client (ET 2.60b) show and play
# what the mod pk3 brings? ET: Legacy is more tolerant, so such a mistake is
# only seen by players on 2.60b. Needs only python3 (standard library).

set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
python3 -I "${ROOT}/tests/assets/test_assets.py" "${ROOT}/etmain"
