/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_cg_vg_blueprint.c — unit test of the SDK-free Blueprint HUD and
 * camera rules (src/cgame/cg_vg_blueprint_core.c) and of the shared zone
 * outline geometry (src/cgame/cg_vg_outline_core.c).
 *
 * What it pins, and why each matters:
 *   - cg_vgBpHud bits: unknown bits never switch anything on;
 *   - clock: a countdown shows "0:01" until it is really over, "m:ss"
 *     never overflows a caller buffer;
 *   - structure bar: completed / building / later boxes, the power-on
 *     box shows the countdown;
 *   - capture percent per team from the -10..10 meter;
 *   - the own line: every rule and its order (an engineer in his site
 *     hears about salvage before charge; a disguised covert is never
 *     told he captures; a medic is never told to plant);
 *   - world markers: on-screen points, edge arrows for points beside and
 *     behind the player, never off the screen;
 *   - the victory camera circle and its lift;
 *   - carriers: the visibility setting 0/1/2 (the counts themselves
 *     are bg_vg_blueprint.c's, pinned by tests/blueprint/);
 *   - the limbo countdown, the built-stages text and the column fit;
 *   - outlines: Trickjump's box edges unchanged, rings closed, level of
 *     detail inside the render budget, uprights.
 *
 * Build and run (tests/blueprint_cg/run_tests.sh, CI job build-linux):
 *   cc -std=c90 -Wall -Wextra -pedantic -Werror -Isrc/cgame \
 *      tests/blueprint_cg/test_cg_vg_blueprint.c \
 *      src/cgame/cg_vg_blueprint_core.c src/cgame/cg_vg_outline_core.c -lm
 * Exit code 0 = all passed.
 */

#include <stdio.h>
#include <string.h>
#include <math.h>

#include "cg_vg_blueprint_core.h"
#include "cg_vg_outline_core.h"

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

static int nearf(float a, float b, float eps)
{
	return fabs((double)a - (double)b) <= (double)eps;
}

/* ------------------------------------------------------------------ */

static void test_hud_bits(void)
{
	check(CG_VGBpCore_HudBits(63) == 63, "hud: default is everything");
	check(CG_VGBpCore_HudBits(0) == 0, "hud: 0 = nothing");
	check(CG_VGBpCore_HudBits(-1) == 0, "hud: negative = nothing");
	check(CG_VGBpCore_HudBits(127) == 63, "hud: unknown high bit dropped");
	check(CG_VGBpCore_HudBits(64) == 0, "hud: only an unknown bit = nothing");
	check(CG_VGBpCore_HudBits(CG_VGBP_HUD_OUTLINES | CG_VGBP_HUD_CAM) == 40, "hud: bits kept as given");
	check(strcmp(CG_VGBP_HUD_DEFAULT, "63") == 0, "hud: default string matches ALL");
}

static void test_clock(void)
{
	char buf[16];
	char small[5];

	check(CG_VGBpCore_SecsLeft(0, 5000) == 0, "secs: open end = 0");
	check(CG_VGBpCore_SecsLeft(5000, 5000) == 0, "secs: at the end = 0");
	check(CG_VGBpCore_SecsLeft(5000, 6000) == 0, "secs: past = 0");
	check(CG_VGBpCore_SecsLeft(5001, 5000) == 1, "secs: 1 ms left reads 1");
	check(CG_VGBpCore_SecsLeft(35000, 5000) == 30, "secs: exactly 30 s");
	check(CG_VGBpCore_SecsLeft(35001, 5000) == 31, "secs: rounded up");

	CG_VGBpCore_Clock(7, buf, sizeof(buf));
	check(strcmp(buf, "0:07") == 0, "clock: 0:07");
	CG_VGBpCore_Clock(761, buf, sizeof(buf));
	check(strcmp(buf, "12:41") == 0, "clock: 12:41");
	CG_VGBpCore_Clock(7200, buf, sizeof(buf));
	check(strcmp(buf, "120:00") == 0, "clock: 120:00 (longest race clock)");
	CG_VGBpCore_Clock(-5, buf, sizeof(buf));
	check(strcmp(buf, "0:00") == 0, "clock: negative = 0:00");
	CG_VGBpCore_Clock(2147483647, buf, sizeof(buf));
	check(strcmp(buf, "35791394:07") == 0, "clock: INT_MAX fits 16 bytes");
	small[0] = 'x';
	CG_VGBpCore_Clock(5, small, sizeof(small));
	check(small[0] == '\0', "clock: buffer below 6 bytes gets empty string");
	{
		char six[6];

		CG_VGBpCore_Clock(600, six, sizeof(six));   /* "10:00" = 5 + NUL */
		check(strcmp(six, "10:00") == 0, "clock: exact fit");
		CG_VGBpCore_Clock(6000, six, sizeof(six));  /* "100:00" does not fit */
		check(six[0] == '\0', "clock: never a truncated time");
	}

	check(CG_VGBpCore_Blink(0, 900) == 1, "blink: on at start");
	check(CG_VGBpCore_Blink(599, 900) == 1, "blink: on through two thirds");
	check(CG_VGBpCore_Blink(600, 900) == 0, "blink: off in the last third");
	check(CG_VGBpCore_Blink(899, 900) == 0, "blink: off until the period ends");
	check(CG_VGBpCore_Blink(900, 900) == 1, "blink: next period on");
	check(CG_VGBpCore_Blink(-300, 900) == 0, "blink: negative time wraps (=600)");
	check(CG_VGBpCore_Blink(123, 0) == 1, "blink: no period = steady");
}

static void test_boxes(void)
{
	/* 5 stages, 2 done, building the third at 45 % (prog20 = 9). */
	check(CG_VGBpCore_BoxFill(0, 2, 9, 5, 0, 0) == 1000, "box: done stage full");
	check(CG_VGBpCore_BoxFill(1, 2, 9, 5, 0, 0) == 1000, "box: second done stage full");
	check(CG_VGBpCore_BoxFill(2, 2, 9, 5, 0, 0) == 450, "box: building box shows 45 %");
	check(CG_VGBpCore_BoxFill(3, 2, 9, 5, 0, 0) == 0, "box: later box empty");
	check(CG_VGBpCore_BoxFill(4, 2, 9, 5, 0, 0) == 0, "box: power-on box empty");
	check(CG_VGBpCore_BoxFill(2, 2, 25, 5, 0, 0) == 1000, "box: prog20 clamped to 20");
	check(CG_VGBpCore_BoxFill(2, 2, -3, 5, 0, 0) == 0, "box: negative prog20 = 0");
	/* All 4 build stages done, arming the power-on at 60 %. */
	check(CG_VGBpCore_BoxFill(4, 4, 12, 5, 0, 0) == 600, "box: power-on arm progress");
	/* Countdown running: the power-on box shows the survived part. */
	check(CG_VGBpCore_BoxFill(4, 4, 0, 5, 1, 250) == 250, "box: countdown part");
	check(CG_VGBpCore_BoxFill(4, 4, 0, 5, 1, 5000) == 1000, "box: countdown clamped");
	check(CG_VGBpCore_BoxFill(3, 4, 0, 5, 1, 250) == 1000, "box: stages stay full while powering");
	check(CG_VGBpCore_BoxFill(5, 4, 0, 5, 0, 0) == 0, "box: out of range = 0");
	check(CG_VGBpCore_BoxFill(0, 0, 0, 0, 0, 0) == 0, "box: no stages = 0");

	check(CG_VGBpCore_Permille(10000, 40000, 10000) == 0, "permille: start");
	check(CG_VGBpCore_Permille(10000, 40000, 25000) == 500, "permille: half");
	check(CG_VGBpCore_Permille(10000, 40000, 40000) == 1000, "permille: end");
	check(CG_VGBpCore_Permille(10000, 40000, 90000) == 1000, "permille: past end clamped");
	check(CG_VGBpCore_Permille(0, 40000, 25000) == 0, "permille: no start = 0");
	check(CG_VGBpCore_Permille(40000, 40000, 40000) == 0, "permille: empty span = 0");
	check(CG_VGBpCore_Permille(2000000000, 2100000000, 2050000000) == 500, "permille: large level time, no overflow");

	check(CG_VGBpCore_CapturePct(-10, 1) == 100, "capture: Axis own = 100 %");
	check(CG_VGBpCore_CapturePct(-6, 1) == 60, "capture: Axis 60 %");
	check(CG_VGBpCore_CapturePct(-6, 2) == 0, "capture: Allies see 0 % of an Axis-side meter");
	check(CG_VGBpCore_CapturePct(4, 2) == 40, "capture: Allies 40 %");
	check(CG_VGBpCore_CapturePct(15, 2) == 100, "capture: clamped");
	check(CG_VGBpCore_CapturePct(5, 3) == 0, "capture: spectator team = 0");

	check(CG_VGBpCore_HintPct(0) == 0, "hint: 0");
	check(CG_VGBpCore_HintPct(128) == 50, "hint: half");
	check(CG_VGBpCore_HintPct(254) == 99, "hint: never a premature 100");
	check(CG_VGBpCore_HintPct(255) == 100, "hint: full");
	check(CG_VGBpCore_HintPct(999) == 100, "hint: clamped");
}

/** An Axis engineer alive in a running race, standing nowhere special. */
static cg_vgbp_own_t own_base(void)
{
	cg_vgbp_own_t o;

	memset(&o, 0, sizeof(o));
	o.play     = 1;
	o.team     = 1;
	o.alive    = 1;
	o.engineer = 1;
	o.stages   = 5;
	o.level    = 2;
	o.bank     = 5;
	o.nextCost = 5;
	o.chargeOk = 1;
	o.satchel  = 1;
	o.dynamite = 1;
	return o;
}

static void test_own_line(void)
{
	cg_vgbp_own_t o;

	o = own_base();
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NONE, "own: nowhere = none");
	check(CG_VGBpCore_OwnLine(NULL) == CG_VGBP_OWN_NONE, "own: NULL = none");

	/* Engineer in his own site. */
	o = own_base();
	o.inOwnSite = 1;
	o.building  = 1;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_BUILDING, "own: building");
	o.building = 0;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_BUILDHINT, "own: can build = hint");
	o.bank = 4;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NOSALVAGE, "own: too little salvage");
	o.chargeOk = 0;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NOSALVAGE, "own: salvage is said before charge");
	o.bank = 9;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NOCHARGE, "own: charge empty");
	o.building = 1;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_BUILDING, "own: building beats every reason");
	/* Power-on: free by default, arming. */
	o          = own_base();
	o.inOwnSite = 1;
	o.level    = 4;
	o.nextCost = 0;
	o.bank     = 0;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_BUILDHINT, "own: power-on free = hint");
	o.nextCost = 2;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NOSALVAGE, "own: power-on with powercost");
	o.powering = 1;
	o.carried  = 0;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NONE, "own: power-up running = nothing to build");
	/* A medic in the own site: nothing (not his job). */
	o           = own_base();
	o.engineer  = 0;
	o.inOwnSite = 1;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NONE, "own: medic in own site = none");

	/* Foundry. */
	o              = own_base();
	o.engineer     = 0;
	o.inFoundry    = 1;
	o.foundryOwner = 0;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_CAPTURING, "own: neutral Foundry = capturing");
	o.foundryOwner = 2;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_CAPTURING, "own: enemy Foundry = capturing");
	o.foundryOwner = 1;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NONE, "own: own Foundry, empty hands = none");
	o.carried = 2;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_CARRYING, "own: own Foundry with salvage = carrying");
	o.foundryOwner = 2;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_CAPTURING, "own: capturing beats carrying");
	o.disguised = 1;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_CARRYING, "own: disguised never 'captures'");

	/* Enemy site. */
	o             = own_base();
	o.inEnemySite = 1;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_ENEMYSITE, "own: engineer at enemy site = plant hint");
	o.dynamite = 0;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NONE, "own: engineer without dynamite rule = none");
	o.engineer = 0;
	o.covert   = 1;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_ENEMYSITE, "own: covert at enemy site = plant hint");
	o.enemyShielded = 1;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_SHIELDED, "own: shielded enemy site");
	o.satchel = 0;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NONE, "own: covert without satchel rule = none");
	o.covert  = 0;
	o.satchel = 1;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NONE, "own: medic at enemy site = none");
	o.carried = 1;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_CARRYING, "own: carrier at enemy site = carrying");

	/* Gates. */
	o           = own_base();
	o.inOwnSite = 1;
	o.play      = 0;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NONE, "own: no race = none");
	o.play  = 1;
	o.alive = 0;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NONE, "own: down = none");
	o.alive = 1;
	o.team  = 3;
	check(CG_VGBpCore_OwnLine(&o) == CG_VGBP_OWN_NONE, "own: spectator = none");
}

static void test_project(void)
{
	float sx = 0.f, sy = 0.f, ang = 0.f;
	float tanX = 1.f, tanY = .75f;   /* 90 degree horizontal fov on 4:3 */
	float cx = 320.f, cy = 240.f;

	/* Straight ahead: the centre. */
	check(CG_VGBpCore_Project(500.f, 0.f, 0.f, tanX, tanY, cx, cy, 20.f, &sx, &sy, &ang) == 1, "project: ahead on screen");
	check(nearf(sx, 320.f, .01f) && nearf(sy, 240.f, .01f), "project: ahead = centre");
	/* 45 degrees to the right at the edge of a 90 degree fov: x = 640. */
	check(CG_VGBpCore_Project(500.f, -250.f, 0.f, tanX, tanY, cx, cy, 20.f, &sx, &sy, &ang) == 1, "project: right half on screen");
	check(nearf(sx, 480.f, .01f) && nearf(sy, 240.f, .01f), "project: half way right");
	/* Up is up: positive up gives a smaller y. */
	(void)CG_VGBpCore_Project(500.f, 0.f, 100.f, tanX, tanY, cx, cy, 20.f, &sx, &sy, &ang);
	check(sy < 240.f, "project: up is above the centre");
	/* Far right, in front: off screen, arrow on the right edge, pointing right. */
	check(CG_VGBpCore_Project(100.f, -1000.f, 0.f, tanX, tanY, cx, cy, 20.f, &sx, &sy, &ang) == 0, "project: far right off screen");
	check(nearf(sx, 620.f, .01f) && nearf(sy, 240.f, .01f), "project: arrow on the right margin");
	check(nearf(ang, 0.f, .01f), "project: arrow points right");
	/* Behind and to the left: arrow on the left edge, pointing left. */
	check(CG_VGBpCore_Project(-300.f, 200.f, 0.f, tanX, tanY, cx, cy, 20.f, &sx, &sy, &ang) == 0, "project: behind left off screen");
	check(nearf(sx, 20.f, .01f) && nearf(sy, 240.f, .01f), "project: arrow on the left margin");
	check(nearf((float)fabs((double)ang), 180.f, .01f), "project: arrow points left");
	/* Straight behind: bottom edge, pointing down. */
	check(CG_VGBpCore_Project(-300.f, 0.f, 0.f, tanX, tanY, cx, cy, 20.f, &sx, &sy, &ang) == 0, "project: straight behind");
	check(nearf(sx, 320.f, .01f) && nearf(sy, 460.f, .01f) && nearf(ang, 90.f, .01f), "project: straight behind = bottom, down");
	/* Below, in front, off screen: bottom edge. */
	(void)CG_VGBpCore_Project(100.f, 0.f, -1000.f, tanX, tanY, cx, cy, 20.f, &sx, &sy, &ang);
	check(nearf(sy, 460.f, .01f) && nearf(ang, 90.f, .01f), "project: below = bottom edge");
	/* Corner case: diagonal behind, never off the screen. */
	(void)CG_VGBpCore_Project(-10.f, -500.f, 500.f, tanX, tanY, cx, cy, 20.f, &sx, &sy, &ang);
	check(sx >= 20.f && sx <= 620.f && sy >= 20.f && sy <= 460.f, "project: diagonal inside the margin box");
	check(nearf(sy, 20.f, .01f), "project: up-right diagonal touches the top margin first (4:3)");
	/* Wide screen centre. */
	(void)CG_VGBpCore_Project(100.f, -1000.f, 0.f, tanX, tanY, 427.f, cy, 20.f, &sx, &sy, &ang);
	check(nearf(sx, 834.f, .01f), "project: wide screen right margin");
}

static void test_orbit(void)
{
	float c[3] = { 100.f, 200.f, 50.f };
	float out[3], yaw = -1.f;

	CG_VGBpCore_OrbitPos(c, 0, 300.f, 150.f, 15.f, 0.f, out, &yaw);
	check(nearf(out[0], 400.f, .01f) && nearf(out[1], 200.f, .01f) && nearf(out[2], 200.f, .01f), "orbit: start on +x");
	check(nearf(yaw, 180.f, .01f), "orbit: looks back at the site");
	CG_VGBpCore_OrbitPos(c, 6000, 300.f, 150.f, 15.f, 0.f, out, &yaw);   /* 90 degrees */
	check(nearf(out[0], 100.f, .05f) && nearf(out[1], 500.f, .05f), "orbit: quarter turn after 6 s");
	check(nearf(yaw, 270.f, .01f), "orbit: yaw follows");
	CG_VGBpCore_OrbitPos(c, 24000, 300.f, 150.f, 15.f, 0.f, out, &yaw);  /* full turn */
	check(nearf(out[0], 400.f, .05f) && nearf(out[1], 200.f, .05f), "orbit: full turn in 24 s");
	CG_VGBpCore_OrbitPos(c, -500, 300.f, 150.f, 15.f, 270.f, out, &yaw);
	check(nearf(out[0], 100.f, .05f) && nearf(out[1], -100.f, .05f), "orbit: negative time = start, start yaw used");
	check(nearf(yaw, 90.f, .01f), "orbit: yaw normalised into 0..360");
	CG_VGBpCore_OrbitPos(c, 1000000000, 300.f, 150.f, 15.f, 0.f, out, NULL);
	check(nearf((float)sqrt((double)((out[0] - 100.f) * (out[0] - 100.f) + (out[1] - 200.f) * (out[1] - 200.f))), 300.f, .1f),
	      "orbit: still on the circle after a very long time");

	check(nearf(CG_VGBpCore_CamLift(1.f, 150.f), 0.f, .001f), "lift: free = none");
	check(nearf(CG_VGBpCore_CamLift(0.f, 150.f), 150.f, .001f), "lift: blocked at once = full height");
	check(nearf(CG_VGBpCore_CamLift(.5f, 150.f), 75.f, .001f), "lift: half");
	check(nearf(CG_VGBpCore_CamLift(-1.f, 150.f), 150.f, .001f), "lift: bad fraction clamped");
}

static void test_carriers(void)
{
	check(!CG_VGBpCore_CarrierVisible(0, 1, 0), "visible 0: not even team mates");
	check(!CG_VGBpCore_CarrierVisible(0, 0, 1), "visible 0: not spectators");
	check(CG_VGBpCore_CarrierVisible(1, 1, 0), "visible 1: team mates");
	check(!CG_VGBpCore_CarrierVisible(1, 0, 0), "visible 1: not enemies");
	check(CG_VGBpCore_CarrierVisible(1, 0, 1), "visible 1: spectators");
	check(CG_VGBpCore_CarrierVisible(2, 0, 0), "visible 2: enemies");
}

static void test_limbo(void)
{
	check(CG_VGBpCore_DeploySecs(-1, 1000, 2000) == -1, "deploy: waves = stock text");
	check(CG_VGBpCore_DeploySecs(10, 0, 2000) == -1, "deploy: unknown down time = stock text");
	check(CG_VGBpCore_DeploySecs(10, 1000, 1000) == 10, "deploy: 10 at once");
	check(CG_VGBpCore_DeploySecs(10, 1000, 4500) == 7, "deploy: 6.5 s left reads 7");
	check(CG_VGBpCore_DeploySecs(10, 1000, 11000) == 0, "deploy: over = 0");
	check(CG_VGBpCore_DeploySecs(0, 1000, 1000) == 0, "deploy: respawn 0 = now");
}

static void test_score(void)
{
	char buf[16];

	CG_VGBpCore_BuiltText(2700, buf, sizeof(buf));
	check(strcmp(buf, "2.7") == 0, "built: 2.7");
	CG_VGBpCore_BuiltText(270, buf, sizeof(buf));
	check(strcmp(buf, "0.3") == 0, "built: 0.27 rounds to 0.3");
	CG_VGBpCore_BuiltText(0, buf, sizeof(buf));
	check(strcmp(buf, "0.0") == 0, "built: 0.0");
	CG_VGBpCore_BuiltText(1949, buf, sizeof(buf));
	check(strcmp(buf, "1.9") == 0, "built: 1.949 stays 1.9");
	CG_VGBpCore_BuiltText(1950, buf, sizeof(buf));
	check(strcmp(buf, "2.0") == 0, "built: 1.95 rounds to 2.0");
	CG_VGBpCore_BuiltText(2147483647, buf, sizeof(buf));
	check(strcmp(buf, "9999.9") == 0, "built: clamped, 6 characters");
	{
		char three[3];

		CG_VGBpCore_BuiltText(2700, three, sizeof(three));
		check(three[0] == '\0', "built: too small buffer = empty, never cut");
	}

	check(CG_VGBpCore_ScoreColumns(300.f, 30.f, 120.f) == 3, "cols: wide card = 3");
	check(CG_VGBpCore_ScoreColumns(200.f, 30.f, 120.f) == 1, "cols: narrow card = 1");
	check(CG_VGBpCore_ScoreColumns(140.f, 30.f, 120.f) == 0, "cols: too narrow = 0");
	check(CG_VGBpCore_ScoreColumns(300.f, 0.f, 120.f) == 0, "cols: no column width = 0");
}

static void test_outline(void)
{
	float mins[3] = { -10.f, -20.f, -30.f };
	float maxs[3] = { 10.f, 20.f, 30.f };
	float p[3], q[3];
	int   a, b, e, n, i, count;

	CG_VGOutlineCore_BoxCorner(mins, maxs, 0, p);
	check(p[0] == -10.f && p[1] == -20.f && p[2] == -30.f, "box: corner 0 = mins");
	CG_VGOutlineCore_BoxCorner(mins, maxs, 7, p);
	check(p[0] == 10.f && p[1] == 20.f && p[2] == 30.f, "box: corner 7 = maxs");
	CG_VGOutlineCore_BoxCorner(mins, maxs, 5, p);
	check(p[0] == 10.f && p[1] == -20.f && p[2] == 30.f, "box: corner 5 = x max, y min, z max");

	/* Trickjump's twelve edges, in its order (bottom, top, uprights). */
	CG_VGOutlineCore_BoxEdge(0, &a, &b);
	check(a == 0 && b == 1, "box: edge 0");
	CG_VGOutlineCore_BoxEdge(3, &a, &b);
	check(a == 2 && b == 0, "box: edge 3 closes the bottom");
	CG_VGOutlineCore_BoxEdge(6, &a, &b);
	check(a == 7 && b == 6, "box: edge 6");
	CG_VGOutlineCore_BoxEdge(11, &a, &b);
	check(a == 3 && b == 7, "box: edge 11 = last upright");
	CG_VGOutlineCore_BoxEdge(12, &a, &b);
	check(a == 0 && b == 1, "box: out of range = edge 0");
	/* Every edge joins two corners that differ in exactly one axis. */
	count = 0;
	for (e = 0; e < 12; e++)
	{
		int d;

		CG_VGOutlineCore_BoxEdge(e, &a, &b);
		d = a ^ b;
		count += (d == 1 || d == 2 || d == 4) ? 1 : 0;
	}
	check(count == 12, "box: every edge is axis-aligned");

	/* Rings. */
	CG_VGOutlineCore_RingPoint(100.f, 200.f, 5.f, 50.f, 0, 16, p);
	check(nearf(p[0], 150.f, .001f) && nearf(p[1], 200.f, .001f) && p[2] == 5.f, "ring: point 0 on +x");
	CG_VGOutlineCore_RingPoint(100.f, 200.f, 5.f, 50.f, 4, 16, p);
	check(nearf(p[0], 100.f, .001f) && nearf(p[1], 250.f, .001f), "ring: quarter = +y (counter-clockwise)");
	CG_VGOutlineCore_RingPoint(100.f, 200.f, 5.f, 50.f, 16, 16, p);
	CG_VGOutlineCore_RingPoint(100.f, 200.f, 5.f, 50.f, 0, 16, q);
	check(p[0] == q[0] && p[1] == q[1], "ring: point n closes exactly on point 0");
	CG_VGOutlineCore_RingPoint(100.f, 200.f, 5.f, 50.f, -1, 16, p);
	CG_VGOutlineCore_RingPoint(100.f, 200.f, 5.f, 50.f, 15, 16, q);
	check(p[0] == q[0] && p[1] == q[1], "ring: negative index wraps");
	CG_VGOutlineCore_RingPoint(0.f, 0.f, 0.f, 10.f, 1, 1, p);
	check(nearf((float)sqrt((double)(p[0] * p[0] + p[1] * p[1])), 10.f, .001f), "ring: n < 3 treated as 3, still on the ring");

	check(CG_VGOutlineCore_RingSegments(100.f, 192.f) == CG_VGOUTLINE_SEG_NEAR, "lod: near");
	check(CG_VGOutlineCore_RingSegments(2000.f, 192.f) == CG_VGOUTLINE_SEG_MID, "lod: mid");
	check(CG_VGOutlineCore_RingSegments(9000.f, 192.f) == CG_VGOUTLINE_SEG_FAR, "lod: far");
	check(CG_VGOutlineCore_RingSegments(-100.f, 192.f) == CG_VGOUTLINE_SEG_NEAR, "lod: negative distance = near");
	check(CG_VGOutlineCore_RingSegments(100.f, 1024.f) == 32, "lod: big ring near gets a third more");
	check(CG_VGOutlineCore_RingSegments(9000.f, 1024.f) == CG_VGOUTLINE_SEG_FAR, "lod: big ring far stays cheap");
	/* The render budget: three zones at the worst case. */
	n = CG_VGOutlineCore_RingSegments(0.f, 2048.f);
	check(n <= CG_VGOUTLINE_SEG_MAX && 3 * (2 * n + CG_VGOUTLINE_UPRIGHTS) <= 3 * (2 * CG_VGOUTLINE_SEG_MAX + 4),
	      "lod: never past the maximum");

	count = 0;
	for (i = 0; i < 24; i++)
	{
		count += CG_VGOutlineCore_IsUpright(i, 24, 4);
	}
	check(count == 4, "uprights: 4 of 24");
	check(CG_VGOutlineCore_IsUpright(0, 24, 4) && CG_VGOutlineCore_IsUpright(6, 24, 4) && CG_VGOutlineCore_IsUpright(18, 24, 4),
	      "uprights: evenly spaced");
	count = 0;
	for (i = 0; i < 13; i++)
	{
		count += CG_VGOutlineCore_IsUpright(i, 13, 4);
	}
	check(count == 4, "uprights: still 4 on an odd ring");
	check(!CG_VGOutlineCore_IsUpright(24, 24, 4) && !CG_VGOutlineCore_IsUpright(-1, 24, 4), "uprights: out of range = no");
	check(!CG_VGOutlineCore_IsUpright(0, 24, 0), "uprights: none wanted = no");
	count = 0;
	for (i = 0; i < 3; i++)
	{
		count += CG_VGOutlineCore_IsUpright(i, 3, 10);
	}
	check(count == 3, "uprights: more wanted than points = every point");
}

/* Layout: the panel dodging the compass / expanded map, marker labels
 * keeping clear of each other (rig batch 1, C1-C3). */
static void test_layout(void)
{
	cg_vgbp_rect_t panel = { 110.f, 40.f, 420.f, 36.f };
	cg_vgbp_rect_t comp  = { 510.f, 10.f, 120.f, 120.f };
	cg_vgbp_rect_t map   = { 260.f, 12.f, 368.f, 368.f };
	cg_vgbp_rect_t low   = { 510.f, 200.f, 120.f, 120.f };
	cg_vgbp_rect_t far   = { 723.f, 10.f, 120.f, 120.f };   /* 16:9 compass */
	cg_vgbp_rect_t placed[2] = { { 100.f, 100.f, 60.f, 10.f }, { 100.f, 89.f, 60.f, 10.f } };
	cg_vgbp_rect_t r;
	float          x;

	check(CG_VGBpCore_Overlap(&panel, &comp) == 1, "layout: panel over compass");
	check(CG_VGBpCore_Overlap(&panel, &low) == 0, "layout: compass lower down");
	r.x = 530.f; r.y = 40.f; r.w = 10.f; r.h = 10.f;
	check(CG_VGBpCore_Overlap(&panel, &r) == 0, "layout: touching edge is no overlap");
	check(CG_VGBpCore_Overlap(NULL, &panel) == 0, "layout: NULL");

	x = CG_VGBpCore_DodgeLeft(&panel, &comp, 4.f, 2.f);
	check(x == 86.f, "layout: moved left of the compass");
	check(x + panel.w <= comp.x - 4.f, "layout: gap kept");
	check(CG_VGBpCore_DodgeLeft(&panel, &low, 4.f, 2.f) == 110.f, "layout: no overlap, no move");
	check(CG_VGBpCore_DodgeLeft(&panel, &map, 4.f, 2.f) == -1.f, "layout: 4:3 expanded map leaves no room");
	panel.x = 216.f;   /* 16:9: (853 - 420) / 2 */
	map.x   = 473.f;
	check(CG_VGBpCore_DodgeLeft(&panel, &map, 4.f, 2.f) == 49.f, "layout: 16:9 expanded map, panel fits to its left");
	check(CG_VGBpCore_DodgeLeft(&panel, &far, 4.f, 2.f) == 216.f, "layout: far right compass at 16:9 = no move");
	panel.x = 110.f;
	r = comp;
	r.x = 532.f;
	check(CG_VGBpCore_DodgeLeft(&panel, &r, 4.f, 2.f) == 108.f, "layout: within the gap moves");
	r.w = 0.f;
	check(CG_VGBpCore_DodgeLeft(&panel, &r, 4.f, 2.f) == 110.f, "layout: empty obstacle ignored");

	r.x = 120.f; r.y = 104.f; r.w = 50.f; r.h = 10.f;
	check(CG_VGBpCore_Declutter(placed, 1, &r, 11.f, 4) == 2 && r.y == 82.f, "declutter: up until clear of one label");
	r.y = 104.f;
	check(CG_VGBpCore_Declutter(placed, 2, &r, 11.f, 4) == 3 && r.y == 71.f, "declutter: past two stacked labels");
	r.y = 104.f;
	check(CG_VGBpCore_Declutter(placed, 2, &r, 11.f, 1) == 1 && r.y == 93.f, "declutter: step limit");
	r.x = 300.f; r.y = 104.f;
	check(CG_VGBpCore_Declutter(placed, 2, &r, 11.f, 4) == 0 && r.y == 104.f, "declutter: clear stays");
	check(CG_VGBpCore_Declutter(placed, 0, &r, 11.f, 4) == 0, "declutter: nothing placed");
}

int main(void)
{
	test_hud_bits();
	test_clock();
	test_boxes();
	test_own_line();
	test_project();
	test_orbit();
	test_carriers();
	test_limbo();
	test_score();
	test_outline();
	test_layout();
	printf("%d passed, %d failed\n", s_passed, s_failed);
	return s_failed ? 1 : 0;
}
