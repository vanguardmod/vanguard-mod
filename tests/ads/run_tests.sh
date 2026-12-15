#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# run_tests.sh - unit tests of the SDK-free "aim down sights" rules
# (src/game/bg_vg_ads.c): the settings table and its clamps, the packed
# "vgads" configstring key that bg_pmove.c decodes on the server AND in
# cgame's prediction (a broken pack/unpack would be a prediction error),
# the aim ramp, the spread / speed / zoom / sensitivity maths and the
# cup gate (no key = every hook returns the stock value).
#
# Built as C90 with -pedantic -Werror like the other core tests, because
# qagame and cgame compile the same file as C90. Needs only cc (+ libm).

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-cc}"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK:?}"' EXIT

# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/ads/test_vg_ads.c" "${ROOT}/src/game/bg_vg_ads.c" \
	-o "${WORK}/test_vg_ads" -lm
"${WORK}/test_vg_ads"

# Aim down sights on the Alt Weapon key (weapalt; owner decisions
# 2026-12-13, cg_vg_adsalt.c): the decision table weapon x class x
# server mask x opt-out x player state, the sniper split (31 == 23), the
# hold-mode bookkeeping (weapalt has no key-up: release, weapon switch,
# death, limbo, server off, sub-frame tap) and the toggle sequence. The
# test's weapon fixture is compared with bg_pmove.c / bg_misc.c, so a
# changed weapon table or ADS group fails here until the fixture follows.
# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/game" \
	"${ROOT}/tests/ads/test_vg_adsalt.c" "${ROOT}/src/game/bg_vg_ads.c" \
	-o "${WORK}/test_vg_adsalt" -lm
"${WORK}/test_vg_adsalt"
"${WORK}/test_vg_adsalt" --fixture | python3 "${ROOT}/tests/ads/check_adsalt_fixture.py" "${ROOT}"

# Sight poses (v0.25.0-dev4 sight polish, src/cgame/cg_vg_adspose.c and
# the X-macro table src/cgame/cg_vg_adssights.h): every row's rear and
# front sight on the screen centre at every view angle, cg_fov and
# aspect ratio, the table's sanity (same gun model = same numbers, a
# relief that keeps the rear sight out of the near plane), the recoil
# damping of the hand animation and the sleeve fade curve. The test
# includes the very table cgame ships.
# shellcheck disable=SC2086  # CC may carry flags ("cc -m32")
${CC} -std=c90 -Wall -Wextra -pedantic -Werror -I"${ROOT}/src/cgame" \
	"${ROOT}/tests/ads/test_vg_adspose.c" "${ROOT}/src/cgame/cg_vg_adspose.c" \
	-o "${WORK}/test_vg_adspose" -lm
"${WORK}/test_vg_adspose"
