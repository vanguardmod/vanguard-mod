/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_trickjump.c — pins the SDK-free Trickjump rules
 * (src/game/bg_vg_trickjump.c): settings, the zone file and course
 * hash, the hit tests, the timer maths, the run state machine, the save
 * slots, the record table and its file format, the "vgt" configstring.
 * Why each rule exists: bg_vg_trickjump.h and docs/GAME_MODES.md
 * "Trickjump".
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bg_vg_trickjump.h"

static int s_pass, s_fail;

static void check(int ok, const char *what)
{
	if (ok)
	{
		s_pass++;
	}
	else
	{
		s_fail++;
		printf("FAIL: %s\n", what);
	}
}

/* The stock ET player box (standing): 18 wide on each side, 24 below
 * the origin, 48 above. */
static const float PMINS[3] = { -18.f, -18.f, -24.f };
static const float PMAXS[3] = { 18.f, 18.f, 48.f };

static void v3(float *v, float x, float y, float z)
{
	v[0] = x;
	v[1] = y;
	v[2] = z;
}

static void i3(int *v, int x, int y, int z)
{
	v[0] = x;
	v[1] = y;
	v[2] = z;
}

static void test_settings(void)
{
	int i;

	check(vg_TJ_Setting(-1) == NULL && vg_TJ_Setting(VG_TJ_NUM_SETTINGS) == NULL, "setting out of range");
	for (i = 0; i < VG_TJ_NUM_SETTINGS; i++)
	{
		const vg_tj_setting_def_t *d = vg_TJ_Setting(i);
		int                       def;

		check(d && !strncmp(d->cvar, "vg_mode_trickjump_", 18), "cvar prefix vg_mode_trickjump_");
		/* Map keys (g_vg_funmap_core.c) have room for 47 characters. */
		check(d && strlen(d->cvar) < 48, "cvar name fits a map key");
		def = d ? atoi(d->def) : 0;
		check(d && d->min <= def && def <= d->max, "default inside the clamp");
	}
	check(strlen(VG_TJ_CVAR_LOADOUT) < 48, "loadout cvar fits a map key");
	check(!strcmp(vg_TJ_Setting(VG_TJ_FALLDAMAGE)->def, "0") && !strcmp(vg_TJ_Setting(VG_TJ_SELFDAMAGE)->def, "0"),
	      "no damage by default (owner scope)");
	check(!strcmp(vg_TJ_Setting(VG_TJ_BOTS)->def, "0"), "bots off by default (owner scope)");
	/* v0.22.0 map clock: -1 (the map's own timelimit) by default, so a
	 * server that never heard of it plays exactly as before; appended last
	 * (older indices unchanged), range -1 .. a day. */
	check(VG_TJ_GHOST == VG_TJ_NUM_SETTINGS - 1 && VG_TJ_MAPTIME == VG_TJ_GHOST - 1, "new settings are appended at the end");
	check(!strcmp(vg_TJ_Setting(VG_TJ_MAPTIME)->def, "-1"), "maptime -1 (map timelimit) by default");
	check(!strcmp(vg_TJ_Setting(VG_TJ_MAPTIME)->cvar, "vg_mode_trickjump_maptime"), "maptime cvar name");
	check(vg_TJ_Clamp(VG_TJ_MAPTIME, -9) == -1 && vg_TJ_Clamp(VG_TJ_MAPTIME, 99999) == 1440, "maptime clamp -1 .. 1440");
	check(!strcmp(vg_TJ_Setting(VG_TJ_SAVESLOTS)->def, "3"), "three save slots by default");
	check(vg_TJ_Clamp(VG_TJ_SAVESLOTS, 99) == VG_TJ_MAX_SLOTS, "save slots capped at the array size");
	check(vg_TJ_Clamp(VG_TJ_SAVESLOTS, -3) == 0, "save slots at least 0 (= off)");
	check(vg_TJ_Clamp(VG_TJ_ZONESIZE, 1) == 8, "zone size at least 8");
	check(vg_TJ_Clamp(VG_TJ_ANNOUNCE, 7) == 2, "announce 0..2");
	check(vg_TJ_Clamp(-1, 7) == 0, "bad index");
}

/** start at x 0..128, cp 1 at x 500..600, cp 2 at x 1000..1100, finish x 1500..1600; all y -64..64, z 0..128. */
static void make_course(vg_tj_course_t *c, int withCps)
{
	int a[3], b[3];

	vg_TJ_CourseClear(c);
	i3(a, 0, -64, 0);
	i3(b, 128, 64, 128);
	vg_TJ_CourseSet(c, VG_TJ_ZONE_START, 0, a, b);
	i3(a, 1600, 64, 128);   /* opposite corners in "wrong" order: sorted */
	i3(b, 1500, -64, 0);
	vg_TJ_CourseSet(c, VG_TJ_ZONE_FINISH, 0, a, b);
	if (withCps)
	{
		i3(a, 500, -64, 0);
		i3(b, 600, 64, 128);
		vg_TJ_CourseSet(c, VG_TJ_ZONE_CP, 1, a, b);
		i3(a, 1000, -64, 0);
		i3(b, 1100, 64, 128);
		vg_TJ_CourseSet(c, VG_TJ_ZONE_CP, 2, a, b);
	}
}

static void test_course(void)
{
	vg_tj_course_t c, d;
	int            a[3], b[3], bad = -1, i, n;
	char           line[128], file[2048];
	unsigned int   h1, h2;
	char           hex[9];

	vg_TJ_CourseClear(&c);
	check(!vg_TJ_CourseReady(&c) && vg_TJ_CourseHash(&c) == 0, "empty course: not ready, hash 0");
	make_course(&c, 1);
	check(c.n == 4 && vg_TJ_CourseReady(&c), "start + finish + 2 cps");
	i = vg_TJ_CourseFind(&c, VG_TJ_ZONE_FINISH, 0);
	check(i >= 0 && c.z[i].mins[0] == 1500 && c.z[i].maxs[0] == 1600 && c.z[i].mins[1] == -64, "corners sorted");
	check(vg_TJ_CourseFind(&c, VG_TJ_ZONE_START, 7) >= 0, "start ignores the number");
	check(vg_TJ_CourseCpMask(&c) == 3 && vg_TJ_CourseCpCount(&c) == 2, "cp mask / count");

	/* Refusals. */
	i3(a, 0, 0, 0);
	i3(b, 10, 10, 10);
	check(!vg_TJ_CourseSet(&c, VG_TJ_ZONE_CP, 0, a, b), "cp 0 refused");
	check(!vg_TJ_CourseSet(&c, VG_TJ_ZONE_CP, VG_TJ_MAX_CPS + 1, a, b), "cp > max refused");
	check(!vg_TJ_CourseSet(&c, 9, 0, a, b), "unknown type refused");
	i3(b, 10, 0, 10);
	check(!vg_TJ_CourseSet(&c, VG_TJ_ZONE_CP, 3, a, b), "flat box refused");
	i3(b, 70000, 10, 10);
	check(!vg_TJ_CourseSet(&c, VG_TJ_ZONE_CP, 3, a, b), "corner outside the world refused");
	check(c.n == 4, "refusals change nothing");

	/* Replace, delete. */
	i3(a, 0, -64, 0);
	i3(b, 200, 64, 128);
	check(vg_TJ_CourseSet(&c, VG_TJ_ZONE_START, 0, a, b) && c.n == 4, "start replaced, not added");
	check(vg_TJ_CourseDel(&c, VG_TJ_ZONE_CP, 1) && c.n == 3 && vg_TJ_CourseCpMask(&c) == 2, "cp 1 deleted");
	check(!vg_TJ_CourseDel(&c, VG_TJ_ZONE_CP, 1), "deleting twice fails");

	/* Hash: order independent, changes with any coordinate. */
	make_course(&c, 1);
	h1 = vg_TJ_CourseHash(&c);
	vg_TJ_CourseClear(&d);
	for (i = c.n - 1; i >= 0; i--)
	{
		vg_TJ_CourseSet(&d, c.z[i].type, c.z[i].num, c.z[i].mins, c.z[i].maxs);
	}
	h2 = vg_TJ_CourseHash(&d);
	check(h1 != 0 && h1 == h2, "hash independent of placement order");
	d.z[0].maxs[2]++;
	check(vg_TJ_CourseHash(&d) != h1, "hash changes with a coordinate");
	vg_TJ_HashHex(0x0a1b2c3du, hex);
	check(!strcmp(hex, "0a1b2c3d"), "hash hex");

	/* File round trip. */
	file[0] = '\0';
	for (i = 0; i < c.n; i++)
	{
		n = vg_TJ_ZoneLine(&c, i, line, sizeof(line));
		check(n > 0 && line[n - 1] == '\n', "zone line ends with a newline");
		strcat(file, line);
	}
	check(strstr(file, "start 0 -64 0 128 64 128\n") != NULL, "start line format");
	check(strstr(file, "cp 2 1000 -64 0 1100 64 128\n") != NULL, "cp line format");
	vg_TJ_CourseClear(&d);
	check(vg_TJ_CourseParse(file, &d, &bad) == 4 && bad == 0, "round trip parses");
	check(vg_TJ_CourseHash(&d) == h1, "round trip keeps the hash");
	check(vg_TJ_ZoneLine(&c, 0, line, 8) == 0 && line[0] == '\0', "too small buffer");
	check(vg_TJ_ZoneLine(&c, 99, line, sizeof(line)) == 0, "bad index");

	/* Parser robustness. */
	vg_TJ_CourseClear(&d);
	n = vg_TJ_CourseParse("// comment\n# also\n\n  START 1 2 3 40 50 60\r\nfinish 1 2\ncp x 1 2 3 4 5 6\n"
	                      "cp 3 1 2 3 4 5 6 7\nbogus 1 2 3 4 5 6\ncp 3 0 0 0 10 10 10\nfinish 0 0 0 9 9 9", &d, &bad);
	check(n == 3 && bad == 4, "comments, CRLF, case; four bad lines skipped");
	check(vg_TJ_CourseFind(&d, VG_TJ_ZONE_CP, 3) >= 0 && vg_TJ_CourseFind(&d, VG_TJ_ZONE_FINISH, 0) >= 0, "good lines kept");
	vg_TJ_CourseClear(&d);
	check(vg_TJ_CourseParse("cp 1 0 0 0 10 10 10\ncp 1 0 0 0 20 20 20\n", &d, &bad) == 1 && d.z[0].maxs[0] == 20,
	      "a later line replaces an earlier one");
	vg_TJ_CourseClear(&d);
	check(vg_TJ_CourseParse(NULL, &d, &bad) == 0 && bad == 0, "NULL text");
	check(vg_TJ_CourseParse("start 99999999999 0 0 1 1 1\n", &d, &bad) == 0 && bad == 1, "overlong number refused");
	check(!strcmp(vg_TJ_ZoneWord(VG_TJ_ZONE_CP), "cp") && !strcmp(vg_TJ_ZoneWord(5), "?"), "zone words");
}

static void test_hits(void)
{
	vg_tj_zone_t z;
	float        p0[3], p1[3], tin = -1.f, tout = -1.f;
	char         buf[32];

	z.type = VG_TJ_ZONE_START;
	z.num  = 0;
	i3(z.mins, 0, 0, 0);
	i3(z.maxs, 100, 100, 100);

	/* Touch: the player box (not the origin) counts. */
	v3(p0, 50, 50, 50);
	check(vg_TJ_BoxTouch(&z, p0, PMINS, PMAXS), "origin inside");
	v3(p0, 118, 50, 50);
	check(vg_TJ_BoxTouch(&z, p0, PMINS, PMAXS), "box edge touches at +18");
	v3(p0, 118.5f, 50, 50);
	check(!vg_TJ_BoxTouch(&z, p0, PMINS, PMAXS), "half a unit off");
	v3(p0, 50, 50, 124);
	check(vg_TJ_BoxTouch(&z, p0, PMINS, PMAXS), "standing on the top face (feet at 100)");
	v3(p0, 50, 50, -48);
	check(vg_TJ_BoxTouch(&z, p0, PMINS, PMAXS), "head touches the floor face from below");

	/* Swept: enter / leave fractions. Zone grown in x: -18..118. */
	v3(p0, -118, 50, 50);
	v3(p1, 82, 50, 50);
	check(vg_TJ_SegmentHit(&z, p0, p1, PMINS, PMAXS, &tin, &tout), "entering hit");
	check(tin > .499f && tin < .501f && tout == 1.f, "enters at half the move, still in at the end");
	v3(p0, 50, 50, 50);
	v3(p1, 250, 50, 50);
	check(vg_TJ_SegmentHit(&z, p0, p1, PMINS, PMAXS, &tin, &tout), "leaving hit");
	check(tin == 0.f && tout > .339f && tout < .341f, "inside at the start, leaves at 68/200");
	v3(p0, -200, 50, 50);
	v3(p1, 300, 50, 50);
	check(vg_TJ_SegmentHit(&z, p0, p1, PMINS, PMAXS, &tin, &tout) && tin > .36f && tin < .37f && tout > .63f && tout < .64f,
	      "passing through in one move");
	v3(p0, -200, 300, 50);
	v3(p1, 300, 300, 50);
	check(!vg_TJ_SegmentHit(&z, p0, p1, PMINS, PMAXS, &tin, &tout), "passing beside");
	v3(p0, -200, 50, 50);
	v3(p1, -100, 50, 50);
	check(!vg_TJ_SegmentHit(&z, p0, p1, PMINS, PMAXS, &tin, &tout), "stopping short");
	v3(p0, 50, 50, 50);
	v3(p1, 50, 50, 50);
	check(vg_TJ_SegmentHit(&z, p0, p1, PMINS, PMAXS, &tin, &tout) && tin == 0.f && tout == 1.f, "no movement inside");
	v3(p0, 50, 50, 300);
	v3(p1, 50, 50, 100);
	check(vg_TJ_SegmentHit(&z, p0, p1, PMINS, PMAXS, &tin, &tout) && tin > .87f && tin < .89f, "falling in from above");

	/* Timer maths. */
	check(vg_TJ_LerpTime(1000, 1050, 0.f) == 1000 && vg_TJ_LerpTime(1000, 1050, 1.f) == 1050, "lerp ends");
	check(vg_TJ_LerpTime(1000, 1050, .5f) == 1025, "lerp middle");
	check(vg_TJ_LerpTime(1000, 1007, .5f) == 1004, "lerp rounds half up");
	check(vg_TJ_LerpTime(1000, 1050, -2.f) == 1000 && vg_TJ_LerpTime(1000, 1050, 7.f) == 1050, "lerp clamps f");
	check(vg_TJ_LerpTime(1050, 1000, .5f) == 1050, "bad pair gives t0");
	check(vg_TJ_LerpTime(2000000000, 2000000008, .25f) == 2000000002, "large level times keep their milliseconds");

	vg_TJ_FormatTime(0, buf, sizeof(buf));
	check(!strcmp(buf, "0:00.000"), "format 0");
	vg_TJ_FormatTime(65432, buf, sizeof(buf));
	check(!strcmp(buf, "1:05.432"), "format 1:05.432");
	vg_TJ_FormatTime(5007, buf, sizeof(buf));
	check(!strcmp(buf, "0:05.007"), "format leading zeros of ms");
	vg_TJ_FormatTime(3723045, buf, sizeof(buf));
	check(!strcmp(buf, "1:02:03.045"), "format with hours");
	vg_TJ_FormatTime(-5, buf, sizeof(buf));
	check(!strcmp(buf, "-:--.---"), "format negative");
	check(vg_TJ_FormatTime(65432, buf, 5) == 0 && buf[0] == '\0', "format too small buffer");
	vg_TJ_FormatDiff(-120, buf, sizeof(buf));
	check(!strcmp(buf, "-0.120"), "diff negative");
	vg_TJ_FormatDiff(2345, buf, sizeof(buf));
	check(!strcmp(buf, "+2.345"), "diff positive");
	vg_TJ_FormatDiff(0, buf, sizeof(buf));
	check(!strcmp(buf, "+0.000"), "diff zero is +");
	vg_TJ_FormatDiff(-62345, buf, sizeof(buf));
	check(!strcmp(buf, "-1:02.345"), "diff over a minute");
	check(vg_TJ_FormatDiff(VG_TJ_NODIFF, buf, sizeof(buf)) == 0 && buf[0] == '\0', "no diff");
}

/** One move along x at y 0, z 24 (feet on the floor at 0). */
static int step(vg_tj_run_t *r, const vg_tj_course_t *c, float x0, float x1, int t0, int t1, int order, int req,
                vg_tj_step_t *out)
{
	float p0[3], p1[3];

	v3(p0, x0, 0, 24);
	v3(p1, x1, 0, 24);
	return vg_TJ_RunStep(r, c, p0, p1, PMINS, PMAXS, t0, t1, order, req, out);
}

static void test_runs(void)
{
	vg_tj_course_t c;
	vg_tj_run_t    r;
	vg_tj_step_t   s;
	int            ev;

	make_course(&c, 1);
	vg_TJ_RunReset(&r);
	check(r.state == VG_TJ_RUN_IDLE, "fresh run idle");

	/* Walk into the start zone, stand, leave: start at the exact moment
	 * the box stopped touching (x 146 = 128 + 18). */
	ev = step(&r, &c, -300, 50, 0, 50, 1, 1, &s);
	check(ev == VG_TJ_EV_ARMED && r.state == VG_TJ_RUN_ARMED, "armed in the start zone");
	ev = step(&r, &c, 50, 60, 50, 100, 1, 1, &s);
	check(ev == 0 && r.state == VG_TJ_RUN_ARMED, "standing in the start: nothing");
	ev = step(&r, &c, 136, 156, 1000, 1010, 1, 1, &s);
	check(ev == VG_TJ_EV_START && r.state == VG_TJ_RUN_RUNNING && r.start == 1005, "start at the leave fraction");

	/* Checkpoint 2 first: order mode ignores it. */
	ev = step(&r, &c, 950, 1050, 2000, 2050, 1, 1, &s);
	check(ev == 0 && r.cpMask == 0, "cp 2 before cp 1 does not count in order mode");
	/* Finish without checkpoints: MISSED once, run goes on. */
	ev = step(&r, &c, 1450, 1500, 2100, 2150, 1, 1, &s);
	check(ev == VG_TJ_EV_MISSED && s.missing == 3 && r.state == VG_TJ_RUN_RUNNING, "finish without cps: missed");
	ev = step(&r, &c, 1500, 1510, 2150, 2200, 1, 1, &s);
	check(ev == 0, "still in the finish: no second missed");
	/* cp 1 then cp 2, splits from the enter fraction. Grown cp 1: 482..618. */
	ev = step(&r, &c, 472, 492, 3000, 3020, 1, 1, &s);
	check(ev == VG_TJ_EV_CP && s.ncps == 1 && s.cpNum[0] == 1 && s.cpSplit[0] == 3010 - 1005, "cp 1 split");
	ev = step(&r, &c, 972, 992, 4000, 4020, 1, 1, &s);
	check(ev == VG_TJ_EV_CP && s.cpNum[0] == 2 && s.cpSplit[0] == 4010 - 1005 && r.cpMask == 3, "cp 2 split");
	ev = step(&r, &c, 972, 992, 4020, 4040, 1, 1, &s);
	check(ev == 0, "a checkpoint counts once");
	/* Finish: enter fraction (grown finish starts at 1482). */
	ev = step(&r, &c, 1472, 1492, 5000, 5020, 1, 1, &s);
	check(ev == VG_TJ_EV_FINISH && s.finishMs == 5010 - 1005 && r.state == VG_TJ_RUN_IDLE, "finish time");
	ev = step(&r, &c, 1492, 1510, 5020, 5040, 1, 1, &s);
	check(ev == 0 && r.state == VG_TJ_RUN_IDLE, "after the finish: idle");

	/* Any order + not required. */
	vg_TJ_RunReset(&r);
	step(&r, &c, 50, 60, 0, 50, 0, 0, &s);
	step(&r, &c, 100, 200, 50, 100, 0, 0, &s);
	ev = step(&r, &c, 950, 1050, 200, 250, 0, 0, &s);
	check(ev == VG_TJ_EV_CP && s.cpNum[0] == 2, "cp 2 first counts without order");
	ev = step(&r, &c, 1450, 1550, 300, 350, 0, 0, &s);
	check((ev & VG_TJ_EV_FINISH) && !(ev & VG_TJ_EV_MISSED), "finish without cp 1 when not required");

	/* Two checkpoints in one move (in order). */
	vg_TJ_RunReset(&r);
	step(&r, &c, 50, 60, 0, 50, 1, 1, &s);
	step(&r, &c, 100, 200, 50, 100, 1, 1, &s);
	ev = step(&r, &c, 400, 1200, 100, 200, 1, 1, &s);
	check(ev == VG_TJ_EV_CP && s.ncps == 2 && s.cpNum[0] == 1 && s.cpNum[1] == 2, "two cps in one move, both count");

	/* Back into the start: cancel + armed. */
	ev = step(&r, &c, 300, 100, 300, 350, 1, 1, &s);
	check(ev == (VG_TJ_EV_CANCEL | VG_TJ_EV_ARMED) && r.state == VG_TJ_RUN_ARMED && r.cpMask == 0, "back at the start cancels");

	/* Teleport out of the start zone (no segment through it): idle. */
	ev = step(&r, &c, 800, 810, 400, 450, 1, 1, &s);
	check(ev == VG_TJ_EV_IDLE && r.state == VG_TJ_RUN_IDLE, "teleported out of the start: no run");

	/* Through the start in one move while running: fresh run. */
	vg_TJ_RunReset(&r);
	step(&r, &c, 50, 60, 0, 50, 1, 1, &s);
	step(&r, &c, 100, 200, 50, 100, 1, 1, &s);
	ev = step(&r, &c, -200, 300, 1000, 1100, 1, 1, &s);
	check((ev & VG_TJ_EV_CANCEL) && (ev & VG_TJ_EV_START) && r.state == VG_TJ_RUN_RUNNING, "through the start restarts");

	/* Start and finish in one move: the finish counts only after the
	 * start was left (fraction ordering), time >= 0. */
	{
		vg_tj_course_t tiny;
		int            a[3], b[3];

		vg_TJ_CourseClear(&tiny);
		i3(a, 0, -64, 0);
		i3(b, 100, 64, 128);
		vg_TJ_CourseSet(&tiny, VG_TJ_ZONE_START, 0, a, b);
		i3(a, 200, -64, 0);
		i3(b, 300, 64, 128);
		vg_TJ_CourseSet(&tiny, VG_TJ_ZONE_FINISH, 0, a, b);
		vg_TJ_RunReset(&r);
		step(&r, &tiny, 50, 60, 0, 50, 1, 1, &s);
		ev = step(&r, &tiny, 60, 260, 100, 300, 1, 1, &s);
		check((ev & VG_TJ_EV_START) && (ev & VG_TJ_EV_FINISH) && s.finishMs == 64, "start and finish in one move");
	}

	/* A course without finish times nothing; deleting mid-run cancels. */
	vg_TJ_RunReset(&r);
	step(&r, &c, 50, 60, 0, 50, 1, 1, &s);
	step(&r, &c, 100, 200, 50, 100, 1, 1, &s);
	vg_TJ_CourseDel(&c, VG_TJ_ZONE_FINISH, 0);
	ev = step(&r, &c, 200, 300, 100, 150, 1, 1, &s);
	check(ev == (VG_TJ_EV_CANCEL | VG_TJ_EV_IDLE) && r.state == VG_TJ_RUN_IDLE, "course broken mid-run");
	ev = step(&r, &c, -300, 50, 150, 200, 1, 1, &s);
	check(ev == 0 && r.state == VG_TJ_RUN_IDLE, "no finish: never armed");

	/* A run of more than ten hours is void. */
	make_course(&c, 0);
	vg_TJ_RunReset(&r);
	step(&r, &c, 50, 60, 0, 50, 1, 1, &s);
	step(&r, &c, 100, 200, 50, 100, 1, 1, &s);
	ev = step(&r, &c, 300, 310, VG_TJ_MAX_RUN_MS + 200, VG_TJ_MAX_RUN_MS + 250, 1, 1, &s);
	check((ev & VG_TJ_EV_CANCEL) && r.state == VG_TJ_RUN_IDLE, "overlong run void");
}

static void test_saves(void)
{
	vg_tj_saves_t s;
	vg_tj_slot_t  out;
	float         o[3], a[3];
	int           wait = -1;

	vg_TJ_SavesClear(&s);
	v3(o, 1, 2, 3);
	v3(a, 10, 20, 0);
	check(vg_TJ_Save(&s, 1, 0, 1000, 1000, 1, 0, o, a, 0, &wait) == VG_TJ_SL_OFF, "slots 0: off");
	check(vg_TJ_Load(&s, 1, 0, 1000, 500, &out, &wait) == VG_TJ_SL_OFF, "load off");
	check(vg_TJ_Load(&s, 1, 3, 1000, 500, &out, &wait) == VG_TJ_SL_EMPTY, "load empty slot");
	check(vg_TJ_Save(&s, 4, 3, 1000, 1000, 1, 0, o, a, 0, &wait) == VG_TJ_SL_BADSLOT, "slot above the count");
	check(vg_TJ_Save(&s, -1, 3, 1000, 1000, 1, 0, o, a, 0, &wait) == VG_TJ_SL_BADSLOT, "negative slot");
	check(vg_TJ_Save(&s, 0, 3, 1000, 1000, 1, 0, o, a, 1, &wait) == VG_TJ_SL_OK && s.s[0].used && s.s[0].ducked,
	      "slot 0 = slot 1, ducked kept");
	check(vg_TJ_Save(&s, 2, 3, 1500, 1000, 1, 0, o, a, 0, &wait) == VG_TJ_SL_COOLDOWN && wait == 500, "save cooldown");
	check(vg_TJ_Save(&s, 2, 3, 2000, 1000, 0, 1, o, a, 0, &wait) == VG_TJ_SL_AIR, "in the air with saveground");
	check(vg_TJ_Save(&s, 2, 3, 2000, 1000, 0, 0, o, a, 0, &wait) == VG_TJ_SL_OK, "in the air without saveground");
	check(vg_TJ_Load(&s, 1, 3, 2100, 500, &out, &wait) == VG_TJ_SL_OK && out.origin[2] == 3.f && out.angles[1] == 20.f
	      && out.ducked == 1, "load slot 1");
	check(vg_TJ_Load(&s, 2, 3, 2300, 500, &out, &wait) == VG_TJ_SL_COOLDOWN && wait == 300, "load cooldown");
	check(vg_TJ_Load(&s, 2, 3, 2600, 500, &out, &wait) == VG_TJ_SL_OK && out.ducked == 0, "load slot 2");
	check(vg_TJ_Save(&s, 1, 3, 10, 1000, 1, 0, o, a, 0, &wait) == VG_TJ_SL_OK, "a reset clock (map_restart) is no cooldown");
	check(vg_TJ_Save(&s, 1, 99, 5000, 0, 1, 0, o, a, 0, &wait) == VG_TJ_SL_OK
	      && vg_TJ_Save(&s, 11, 99, 5000, 0, 1, 0, o, a, 0, &wait) == VG_TJ_SL_BADSLOT, "slot count capped at MAX_SLOTS");
	vg_TJ_SavesClear(&s);
	check(!s.s[0].used && !s.lastSave, "clear forgets everything");
}

#define ID_A "aaaa000000000000000000000000000000000000000000000000000000000001"
#define ID_B "bbbb000000000000000000000000000000000000000000000000000000000002"
#define ID_C "CCCC000000000000000000000000000000000000000000000000000000000003"

static vg_tj_table_t s_t, s_u;   /* static: a table is ~130 KB */

static void test_records(void)
{
	int  cp[2] = { 1000, 2000 }, pb, sr, rank, f, i, bad, foreign;
	char name[64], line[512], *file;
	int  len;

	vg_TJ_TableClear(&s_t, 0x1234abcdu);
	f = vg_TJ_RecSubmit(&s_t, ID_A, "Alice", 30000, 100, 2, cp, &pb, &sr, &rank);
	check(f == (VG_TJ_REC_PB | VG_TJ_REC_SERVER | VG_TJ_REC_STORED) && pb == VG_TJ_NOTIME && sr == VG_TJ_NOTIME && rank == 1,
	      "first time: PB + server record");
	f = vg_TJ_RecSubmit(&s_t, ID_B, "Bob", 35000, 101, 2, cp, &pb, &sr, &rank);
	check(f == (VG_TJ_REC_PB | VG_TJ_REC_STORED) && sr == 30000 && rank == 2, "slower first time: PB only");
	f = vg_TJ_RecSubmit(&s_t, ID_B, "Bob", 36000, 102, 2, cp, &pb, &sr, &rank);
	check(f == 0 && pb == 35000 && rank == 2 && s_t.r[1].ms == 35000, "worse time: nothing changes");
	f = vg_TJ_RecSubmit(&s_t, ID_B, "Bob", 30000, 103, 2, cp, &pb, &sr, &rank);
	check(f == (VG_TJ_REC_PB | VG_TJ_REC_STORED) && rank == 2 && s_t.r[0].ms == 30000 && !strcmp(s_t.r[0].name, "Alice"),
	      "tie with the record: PB, the older record stays ahead");
	f = vg_TJ_RecSubmit(&s_t, ID_B, "Bob2", 29000, 104, 2, cp, &pb, &sr, &rank);
	check((f & VG_TJ_REC_SERVER) && rank == 1 && pb == 30000 && sr == 30000 && s_t.n == 2 && !strcmp(s_t.r[0].name, "Bob2"),
	      "new server record; one record per player; newest name");
	f = vg_TJ_RecSubmit(&s_t, ID_C, "Carl", 31000, 105, 1, cp, &pb, &sr, &rank);
	check(rank == 3 && vg_TJ_RecFind(&s_t, "cccc000000000000000000000000000000000000000000000000000000000003") == 2,
	      "ids are case-insensitive (stored lower case)");
	check(s_t.r[2].cp[0] == 1000 && s_t.r[2].cp[1] == -1, "splits beyond ncp are -1");
	check(vg_TJ_RecSubmit(&s_t, "", "Bot", 1, 1, 0, NULL, &pb, &sr, &rank) == 0 && rank == 0, "no id: not stored");
	check(vg_TJ_RecSubmit(&s_t, "xyz", "Bad", 1, 1, 0, NULL, &pb, &sr, &rank) == 0, "non-hex id: not stored");
	check(vg_TJ_RecSubmit(&s_t, ID_A, "A", -1, 1, 0, NULL, &pb, &sr, &rank) == 0, "negative time refused");

	vg_TJ_CleanName("a\"b\\c;d%e\nf", name, sizeof(name));
	check(!strcmp(name, "a_b_c_d_e_f"), "name cleaned");
	vg_TJ_CleanName("", name, sizeof(name));
	check(!strcmp(name, "?"), "empty name -> ?");
	vg_TJ_CleanName("^1Red ^7Name", name, sizeof(name));
	check(!strcmp(name, "^1Red ^7Name"), "colour codes and blanks stay");

	/* File round trip. */
	file    = (char *)malloc(65536);
	file[0] = '\0';
	len     = vg_TJ_RecHeader(&s_t, line, sizeof(line));
	check(len > 0 && strstr(line, "course 1234abcd\n") != NULL, "header names the course");
	strcat(file, line);
	for (i = 0; i < s_t.n; i++)
	{
		check(vg_TJ_RecLine(&s_t, i, line, sizeof(line)) > 0, "record line");
		strcat(file, line);
	}
	check(strstr(file, "rec 29000 104 2 1000 2000 bbbb0000") != NULL, "line format");
	strcat(file, "rec garbage\nrec 1 2 3\n\n// c\n");
	vg_TJ_TableClear(&s_u, 0x1234abcdu);
	check(vg_TJ_RecParse(file, &s_u, &bad, &foreign) == 3 && bad == 2 && !foreign, "round trip loads 3, skips 2");
	check(s_u.r[0].ms == 29000 && !strcmp(s_u.r[0].name, "Bob2") && s_u.r[2].ncp == 1 && s_u.r[2].cp[0] == 1000,
	      "round trip keeps times, names, splits");
	vg_TJ_TableClear(&s_u, 0x99999999u);
	check(vg_TJ_RecParse(file, &s_u, &bad, &foreign) == 0 && foreign && s_u.n == 0, "another course: foreign, nothing loaded");
	vg_TJ_TableClear(&s_u, 5);
	check(vg_TJ_RecParse("rec 500 1 0 " ID_A " Name With Blanks\nrec 400 1 0 " ID_A " Better\n", &s_u, &bad, &foreign) == 1
	      && s_u.r[0].ms == 400 && !strcmp(s_u.r[0].name, "Better"), "no course line: accepted; duplicates keep the best");
	check(vg_TJ_RecParse("rec 500 1 0 " ID_A "\n", &s_u, &bad, &foreign) == 1 && bad == 1, "a line without a name is bad");
	free(file);

	/* A full table keeps the best. */
	vg_TJ_TableClear(&s_t, 1);
	for (i = 0; i < VG_TJ_MAX_RECORDS; i++)
	{
		char id[16];

		sprintf(id, "%x", i + 1);
		vg_TJ_RecSubmit(&s_t, id, "p", 10000 + i, 1, 0, NULL, NULL, NULL, NULL);
	}
	check(s_t.n == VG_TJ_MAX_RECORDS, "table full");
	check(vg_TJ_RecSubmit(&s_t, "fffff", "slow", 99999, 1, 0, NULL, &pb, &sr, &rank) == 0 && rank == 0, "slower than a full table: dropped");
	f = vg_TJ_RecSubmit(&s_t, "eeeee", "fast", 5000, 1, 0, NULL, &pb, &sr, &rank);
	check((f & VG_TJ_REC_SERVER) && s_t.n == VG_TJ_MAX_RECORDS && s_t.r[VG_TJ_MAX_RECORDS - 1].ms == 10000 + VG_TJ_MAX_RECORDS - 2,
	      "faster one pushes the slowest out");
}

static void test_cs(void)
{
	vg_tj_cs_t s, u;
	char       buf[64];

	memset(&s, 0, sizeof(s));
	s.zver    = 12;
	s.ready   = 1;
	s.ncps    = 3;
	s.markers = 1;
	s.stamina = 1;
	s.ghost   = 1;
	check(vg_TJ_PackCS(buf, sizeof(buf), &s) > 0 && !strcmp(buf, "12 1 3 1 1 1"), "pack");
	check(vg_TJ_UnpackCS(buf, &u) && u.zver == 12 && u.ready == 1 && u.ncps == 3 && u.markers == 1 && u.stamina == 1 && u.ghost == 1, "unpack");
	check(vg_TJ_PackCS(buf, 4, &s) == 0 && buf[0] == '\0', "pack too small");
	s.ncps = 17;
	check(vg_TJ_PackCS(buf, sizeof(buf), &s) == 0, "pack refuses bad ncps");
	check(!vg_TJ_UnpackCS("12 1 3 1 1", &u), "too few fields");
	check(!vg_TJ_UnpackCS("12 1 3 1 1 1 1", &u), "too many fields");
	check(!vg_TJ_UnpackCS("12 2 3 1 1 1", &u), "bad ready");
	check(!vg_TJ_UnpackCS("123456 1 3 1 1 1", &u), "overlong zver");
	check(!vg_TJ_UnpackCS("-1 1 3 1 1 1", &u) && u.zver == 0, "garbage gives an empty state");
	check(!vg_TJ_UnpackCS(NULL, &u) && !vg_TJ_UnpackCS("", &u), "empty");
	check(vg_TJ_PmNoFatigue("1 1 0 1 1 0") == 1 && vg_TJ_PmNoFatigue("1 1 0 1 0 1") == 0, "stamina flag for pmove");
	check(vg_TJ_PmGhost("1 1 0 1 0 1") == 1 && vg_TJ_PmGhost("1 1 0 1 1 0") == 0 && vg_TJ_PmGhost(NULL) == 0, "ghost flag for pmove");
	check(vg_TJ_PmNoFatigue(NULL) == 0 && vg_TJ_PmNoFatigue("x") == 0, "no key = stock stamina");
}

int main(void)
{
	test_settings();
	test_course();
	test_hits();
	test_runs();
	test_saves();
	test_records();
	test_cs();
	printf("trickjump core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
