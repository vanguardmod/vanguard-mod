#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# check_adsalt_fixture.py - keeps the weapon fixture of
# tests/ads/test_vg_adsalt.c honest. The C test is SDK-free, so it
# carries the weapon facts it needs as a table; this script compares
# that table (the test binary's --fixture output, on stdin) with the
# sources the game really uses:
#   * src/game/bg_pmove.c vg_BG_AdsWeaponGroup - the ADS group per weapon
#     (group names resolved through the #defines of bg_vg_ads.h);
#   * src/game/bg_misc.c weaponTable - the alt weapon (weapAlts, 5th
#     column) and whether that alt is a rifle grenade (type column,
#     WEAPON_TYPE_RIFLENADE).
# It also demands that every weapon with an ADS group and every weapon
# with an alt is in the fixture, so a new weapon cannot slip past the
# Alt-key behaviour table. Standard library only.
#
# Usage: test_vg_adsalt --fixture | check_adsalt_fixture.py <repo-root>

import re
import sys
from pathlib import Path

root = Path(sys.argv[1])
pmove = (root / "src/game/bg_pmove.c").read_text(encoding="utf-8", errors="replace")
misc = (root / "src/game/bg_misc.c").read_text(encoding="utf-8", errors="replace")
hdr = (root / "src/game/bg_vg_ads.h").read_text(encoding="utf-8", errors="replace")

defs = {m.group(1): int(m.group(2)) for m in re.finditer(r"#define\s+(VG_ADS_GRP_\w+)\s+(\d+)\b", hdr)}

# vg_BG_AdsWeaponGroup: "case WP_X:" lines up to "return VG_ADS_GRP_Y;"
body = pmove[pmove.index("int vg_BG_AdsWeaponGroup(int weapon)"):]
body = body[:body.index("\n}\n")]
group, pending = {}, []
for line in body.splitlines():
    m = re.match(r"\s*case\s+(WP_\w+):", line)
    if m:
        pending.append(m.group(1))
        continue
    m = re.match(r"\s*return\s+(VG_ADS_GRP_\w+);", line)
    if m:
        for w in pending:
            group[w] = defs[m.group(1)]
        pending = []

# weaponTable rows: { WP_X, item, team, skill, weapAlts, ..., type (15th), ...
table = misc[misc.index("weaponTable_t weaponTable[WP_NUM_WEAPONS] ="):]
table = table[:table.index("\n};")]
alt, wtype = {}, {}
for line in table.splitlines():
    m = re.match(r"\s*\{\s*(WP_\w+)\s*,", line)
    if not m:
        continue
    cols = [c.strip() for c in line.strip().lstrip("{").split(",")]
    alt[cols[0]] = cols[4]
    wtype[cols[0]] = cols[14]

fails = 0
seen = set()
for line in sys.stdin.read().splitlines():
    name, g, a, rn = line.split()
    seen.add(name)
    want_g = group.get(name, 0)
    want_a = alt.get(name)
    want_rn = 1 if want_a and "WEAPON_TYPE_RIFLENADE" in wtype.get(want_a, "") else 0
    if want_a is None:
        print("FAIL: fixture weapon %s is not in bg_misc.c weaponTable" % name)
        fails += 1
        continue
    if int(g) != want_g:
        print("FAIL: %s ADS group %s in the fixture, %d in bg_pmove.c" % (name, g, want_g))
        fails += 1
    if a != want_a:
        print("FAIL: %s alt %s in the fixture, %s in bg_misc.c" % (name, a, want_a))
        fails += 1
    if int(rn) != want_rn:
        print("FAIL: %s rifle-grenade alt %s in the fixture, %d in bg_misc.c" % (name, rn, want_rn))
        fails += 1
for w in sorted(set(group) | {w for w, a in alt.items() if a != "WP_NONE"}):
    if w not in seen:
        print("FAIL: %s has an ADS group or an alt but is missing from the fixture" % w)
        fails += 1
print("adsalt fixture: %d weapons checked against bg_pmove.c / bg_misc.c, %d failed" % (len(seen), fails))
sys.exit(1 if fails else 0)
