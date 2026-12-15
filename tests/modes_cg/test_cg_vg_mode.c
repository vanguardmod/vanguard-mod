/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_cg_vg_mode.c — unit test of the shared game-mode HUD layout rule
 * (src/cgame/cg_vg_mode_core.c): centred mode texts move out from under
 * the expanded command map.
 *
 * Why it matters (Freeze Tag rig QA on 005fc25): with the map key held,
 * the mode line and the mode's own lines ran into the map. The rule must
 * (a) leave every text exactly where it was while the map is closed or
 * not in the way (the HUD of every mode looks unchanged then), (b) clear
 * the map on 4:3 and 16:9 screens, and (c) never push a text off the
 * left edge. Every branch of CG_VGModeCore_DodgeX has a case.
 *
 * Build and run (tests/modes_cg/run_tests.sh, CI job build-linux):
 *   cc -std=c90 -Wall -Wextra -pedantic -Werror -Isrc/cgame \
 *      tests/modes_cg/test_cg_vg_mode.c src/cgame/cg_vg_mode_core.c
 * Exit code 0 = all passed.
 */

#include <stdio.h>
#include <math.h>

#include "cg_vg_mode_core.h"

static int s_failed, s_passed;

static void check(int ok, const char *what)
{
	if (ok)
	{
		s_passed++;
	}
	else
	{
		s_failed++;
		printf("FAIL: %s\n", what);
	}
}

static int nearf(float a, float b)
{
	return fabs((double)a - (double)b) <= 0.001;
}

/* The stock expanded map (cg_commandmap.c CG_DrawExpandedAutoMap, fully
 * open): x = wideWidth - 352 - 20, y = 20, 352 x 352, plus the 8-unit
 * border on every side. */
#define MAP_W      352.f
#define MAP_TOP    12.f
#define MAP_BOTTOM 380.f

static float mapLeft(float wideWidth)
{
	return wideWidth - MAP_W - 20.f - 8.f;
}

int main(void)
{
	/* 4:3 = 640 units wide, 16:9 = 853.33 (Ccg_WideX(640)). */
	const float w43 = 640.f, w169 = 640.f * (16.f / 9.f) / (4.f / 3.f);
	float       x, room;

	/* --- unchanged cases ------------------------------------------- */
	check(nearf(CG_VGModeCore_DodgeX(320.f, 300.f, 46.f, 58.f, 0, mapLeft(w43), MAP_TOP, MAP_BOTTOM), 320.f),
	      "no map: text stays centred");
	check(nearf(CG_VGModeCore_DodgeX(320.f, 300.f, 0.f, MAP_TOP, 1, mapLeft(w43), MAP_TOP, MAP_BOTTOM), 320.f),
	      "text wholly above the map (bottom == map top): unchanged");
	check(nearf(CG_VGModeCore_DodgeX(320.f, 300.f, MAP_BOTTOM, 400.f, 1, mapLeft(w43), MAP_TOP, MAP_BOTTOM), 320.f),
	      "text wholly below the map (top == map bottom): unchanged");
	/* A short line on 16:9: centre 426.7, map border from 473.3, so a
	 * text may reach 467.3 (6-unit gap); an 80-unit text ends at 466.7
	 * and is already clear. */
	check(nearf(CG_VGModeCore_DodgeX(w169 / 2.f, 80.f, 46.f, 58.f, 1, mapLeft(w169), MAP_TOP, MAP_BOTTOM), w169 / 2.f),
	      "16:9 short line already clear of the map: unchanged");
	/* No strip at all left of the map: kept (the rule is total). */
	check(nearf(CG_VGModeCore_DodgeX(100.f, 50.f, 46.f, 58.f, 1, 5.f, MAP_TOP, MAP_BOTTOM), 100.f),
	      "map leaves no strip: unchanged");
	check(nearf(CG_VGModeCore_DodgeX(100.f, 50.f, 46.f, 58.f, 1, CG_VGMODE_MAP_GAP + CG_VGMODE_EDGE, MAP_TOP, MAP_BOTTOM), 100.f),
	      "strip of exactly zero: unchanged");

	/* --- moved cases ----------------------------------------------- */
	/* 16:9, the long Freeze Tag mode line (~260 units): centred in the
	 * strip 4 .. 467.3, i.e. at 235.7, and wholly clear of the map. */
	room = mapLeft(w169) - CG_VGMODE_MAP_GAP - CG_VGMODE_EDGE;
	x    = CG_VGModeCore_DodgeX(w169 / 2.f, 260.f, 46.f, 58.f, 1, mapLeft(w169), MAP_TOP, MAP_BOTTOM);
	check(nearf(x, CG_VGMODE_EDGE + room / 2.f), "16:9 long line: centred in the free strip");
	check(x + 130.f <= mapLeft(w169) - CG_VGMODE_MAP_GAP + .001f, "16:9 long line: clear of the map");
	check(x - 130.f >= CG_VGMODE_EDGE - .001f, "16:9 long line: on screen");

	/* 4:3, the team line (~200 units): strip 4 .. 254, centre 129. */
	room = mapLeft(w43) - CG_VGMODE_MAP_GAP - CG_VGMODE_EDGE;
	x    = CG_VGModeCore_DodgeX(320.f, 200.f, 62.f, 74.f, 1, mapLeft(w43), MAP_TOP, MAP_BOTTOM);
	check(nearf(room, 250.f), "4:3: the free strip is 250 units");
	check(nearf(x, 129.f), "4:3 team line: centred in the strip");
	check(x + 100.f <= mapLeft(w43) - CG_VGMODE_MAP_GAP + .001f, "4:3 team line: clear of the map");

	/* 4:3, a line wider than the strip: starts at the edge. */
	x = CG_VGModeCore_DodgeX(320.f, 300.f, 46.f, 58.f, 1, mapLeft(w43), MAP_TOP, MAP_BOTTOM);
	check(nearf(x - 150.f, CG_VGMODE_EDGE), "4:3 too-wide line: starts at the left edge");
	/* Exactly as wide as the strip: the edge rule (same result as centring). */
	x = CG_VGModeCore_DodgeX(320.f, 250.f, 46.f, 58.f, 1, mapLeft(w43), MAP_TOP, MAP_BOTTOM);
	check(nearf(x, CG_VGMODE_EDGE + 125.f), "4:3 line as wide as the strip: fills it");

	/* Vertical overlap by one unit at either end counts. */
	check(!nearf(CG_VGModeCore_DodgeX(320.f, 200.f, 0.f, MAP_TOP + 1.f, 1, mapLeft(w43), MAP_TOP, MAP_BOTTOM), 320.f),
	      "text reaching 1 unit into the map top: moved");
	check(!nearf(CG_VGModeCore_DodgeX(320.f, 200.f, MAP_BOTTOM - 1.f, 400.f, 1, mapLeft(w43), MAP_TOP, MAP_BOTTOM), 320.f),
	      "text reaching 1 unit into the map bottom: moved");
	/* The banner (y 120..176) and the thaw bar (y 272) are inside the
	 * map's height: they move as well, so nothing centred hides under it. */
	check(!nearf(CG_VGModeCore_DodgeX(320.f, 100.f, 266.f, 282.f, 1, mapLeft(w43), MAP_TOP, MAP_BOTTOM), 320.f),
	      "thaw bar height: moved on 4:3");

	/* The map sliding in from the right (cg_commandMapTime): no move
	 * while its edge is still right of the text, a move once it is not. */
	check(nearf(CG_VGModeCore_DodgeX(w169 / 2.f, 260.f, 46.f, 58.f, 1, w169 - 20.f, MAP_TOP, MAP_BOTTOM), w169 / 2.f),
	      "map just entering at the right: unchanged");
	check(!nearf(CG_VGModeCore_DodgeX(w169 / 2.f, 260.f, 46.f, 58.f, 1, w169 / 2.f + 120.f, MAP_TOP, MAP_BOTTOM), w169 / 2.f),
	      "map edge reaching the text: moved");

	printf("cg_vg_mode_core: %d passed, %d failed\n", s_passed, s_failed);
	return s_failed ? 1 : 0;
}
