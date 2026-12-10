/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_funmove.c — pins the SDK-free fun-mode movement rules (air
 * control, crouch slide; src/game/bg_vg_funmove.c). Why each rule
 * exists: bg_vg_funmove.h and docs/VG_FUN_MODE.md.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "bg_vg_funmove.h"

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

static int near(float a, float b, float eps)
{
	return fabs(a - b) <= eps;
}

/* Every setting at its table default (as the server packs it). */
static void defaults(vg_mv_t *s)
{
	int i;

	for (i = 0; i < VG_MV_NUM_SETTINGS; i++)
	{
		s->v[i] = vg_MV_FromFloat(i, (float)atof(vg_MV_Setting(i)->def));
	}
}

static void test_table(void)
{
	int i;

	check(vg_MV_Setting(-1) == NULL && vg_MV_Setting(VG_MV_NUM_SETTINGS) == NULL, "setting out of range");
	for (i = 0; i < VG_MV_NUM_SETTINGS; i++)
	{
		const vg_mv_def_t *d = vg_MV_Setting(i);
		float             def = (float)atof(d->def);

		check(!strncmp(d->cvar, "vg_fun_", 7), "every setting is a vg_fun_* cvar");
		check(def >= d->min && def <= d->max, "default inside its range");
		check(d->scale == 1 || d->scale == 100, "scale 1 or 100");
	}
	/* Fun features are opt-in: both toggles default off. */
	check(!strcmp(vg_MV_Setting(VG_MV_AIR)->def, "0") && !strcmp(vg_MV_Setting(VG_MV_SLIDE)->def, "0"), "toggles default 0");
	/* stats[] are signed 16-bit: slide time and cooldown must fit. */
	check(vg_MV_Setting(VG_MV_SLIDE_TIME)->max <= 32767.0f && vg_MV_Setting(VG_MV_SLIDE_COOL)->max <= 32767.0f, "stat fits 16 bit");
	check(vg_MV_Setting(VG_MV_SLIDE_TIME)->min > 0.0f, "a slide always lasts");

	/* Clamps and fixed point. */
	check(vg_MV_FromFloat(VG_MV_AIR_ACCEL, 4.0f) == 400, "accel x100");
	check(vg_MV_FromFloat(VG_MV_AIR_ACCEL, 0.2f) == 100, "accel below stock clamps to 1.0");
	check(vg_MV_FromFloat(VG_MV_AIR_ACCEL, 99.0f) == 2000, "accel clamps to 20");
	check(vg_MV_FromFloat(VG_MV_SLIDE_FRIC, 0.333f) == 33, "friction rounds");
	check(vg_MV_FromFloat(VG_MV_SLIDE_FRIC, -1.0f) == 0, "friction clamps to 0");
	check(vg_MV_FromFloat(VG_MV_SLIDE_TIME, 0.0f) == 100, "slide time min 100");
	check(vg_MV_FromFloat(VG_MV_SLIDE_COOL, 50000.0f) == 10000, "cooldown max 10000");
	check(vg_MV_FromFloat(VG_MV_AIR, 7.0f) == 1, "toggle clamps to 1");
	check(vg_MV_FromFloat(VG_MV_AIR, (float)sqrt(-1.0)) == 0, "NaN gives the minimum");
	check(vg_MV_FromFloat(-1, 1.0f) == 0, "bad index");
}

static void test_pack(void)
{
	vg_mv_t s, t;
	char    buf[128];
	int     i, same;

	/* Both off: no key at all (cup-identical configstring). */
	memset(&s, 0, sizeof(s));
	defaults(&s);
	check(vg_MV_Pack(buf, sizeof(buf), &s) && buf[0] == '\0', "both off packs to empty");
	check(!vg_MV_Unpack(buf, &t) && !t.v[VG_MV_AIR] && !t.v[VG_MV_SLIDE], "empty unpacks to all off");

	/* Round trip with both on: what the server packs, cgame and the
	 * server's own pmove decode identically. */
	s.v[VG_MV_AIR]   = 1;
	s.v[VG_MV_SLIDE] = 1;
	check(vg_MV_Pack(buf, sizeof(buf), &s) && buf[0] != '\0', "packs");
	check(!strcmp(buf, "1 400 200 1 150 800 20 1500 280"), "packed defaults");
	check(strlen(buf) < 40, "short key (CS_VG_FUN budget)");
	check(vg_MV_Unpack(buf, &t) == 1, "unpacks");
	same = 1;
	for (i = 0; i < VG_MV_NUM_SETTINGS; i++)
	{
		same = same && s.v[i] == t.v[i];
	}
	check(same, "round trip");

	/* Extremes survive too. */
	for (i = 0; i < VG_MV_NUM_SETTINGS; i++)
	{
		s.v[i] = vg_MV_FromFloat(i, vg_MV_Setting(i)->max);
	}
	check(vg_MV_Pack(buf, sizeof(buf), &s) && vg_MV_Unpack(buf, &t) && t.v[VG_MV_SLIDE_COOL] == 10000 && t.v[VG_MV_AIR_TURN] == 2000, "max values round trip");

	/* Too small an output buffer: refused, empty. */
	check(!vg_MV_Pack(buf, 5, &s) && buf[0] == '\0', "small buffer refused");

	/* Garbage only ever switches the features off. */
	check(!vg_MV_Unpack("1 400 200 1 150 800 20 1500", &t) && !t.v[VG_MV_AIR], "too few fields");
	check(!vg_MV_Unpack("1 400 200 1 150 800 20 1500 280 5", &t), "too many fields");
	check(!vg_MV_Unpack("1 400 200 1 150 99999 20 1500 280", &t) && !t.v[VG_MV_SLIDE], "slide time out of range");
	check(!vg_MV_Unpack("2 400 200 1 150 800 20 1500 280", &t), "toggle out of range");
	check(!vg_MV_Unpack("1 50 200 1 150 800 20 1500 280", &t), "accel below stock refused");
	check(!vg_MV_Unpack("1 400 200 1 150 800 20 1500 -1", &t), "negative refused");
	check(!vg_MV_Unpack("1  400 200 1 150 800 20 1500 280", &t), "double space refused");
	check(!vg_MV_Unpack("x", &t) && !vg_MV_Unpack(NULL, &t), "junk / NULL");
	check(!vg_MV_Unpack("1 4000000 200 1 150 800 20 1500 280", &t), "overlong number refused");
}

static void test_air(void)
{
	vg_mv_t s;
	float   vel[3], wish[2];
	float   before, after;
	int     i;

	memset(&s, 0, sizeof(s));
	defaults(&s);
	check(near(vg_MV_AirAccel(&s), 4.0f, 0.0001f), "default air accel 4.0");

	/* Off: nothing changes. */
	vel[0] = 300.0f; vel[1] = 0.0f; vel[2] = 50.0f;
	wish[0] = 0.0f;  wish[1] = 1.0f;
	vg_MV_AirTurn(&s, vel, wish, 0.008f);
	check(vel[0] == 300.0f && vel[1] == 0.0f, "air turn off: no change");

	/* On: turns towards the keys, keeps the speed, leaves z alone. */
	s.v[VG_MV_AIR] = 1;
	wish[0] = 0.70710678f; wish[1] = 0.70710678f;
	vg_MV_AirTurn(&s, vel, wish, 0.008f);
	before = 300.0f;
	after  = (float)sqrt(vel[0] * vel[0] + vel[1] * vel[1]);
	check(near(before, after, 0.01f), "turn keeps the horizontal speed");
	check(vel[1] > 0.0f && vel[0] < 300.0f, "turns towards the wish direction");
	check(vel[2] == 50.0f, "vertical speed untouched");

	/* Repeated turning converges on the wish direction, never overshoots. */
	for (i = 0; i < 1000; i++)
	{
		vg_MV_AirTurn(&s, vel, wish, 0.008f);
	}
	check(near(vel[0], vel[1], 0.5f) && vel[0] > 0.0f, "converges to the keys' direction");

	/* A huge frame time is capped at a full turn (k <= 1). */
	vel[0] = 300.0f; vel[1] = 0.0f;
	vg_MV_AirTurn(&s, vel, wish, 10.0f);
	check(near(vel[0], vel[1], 0.01f), "k capped at 1");

	/* Never brakes: keys against the flight (dot <= 0) do nothing. */
	vel[0] = 300.0f; vel[1] = 0.0f;
	wish[0] = -1.0f; wish[1] = 0.0f;
	vg_MV_AirTurn(&s, vel, wish, 0.008f);
	check(vel[0] == 300.0f && vel[1] == 0.0f, "backwards keys: no change");
	wish[0] = 0.0f; wish[1] = 1.0f;
	vg_MV_AirTurn(&s, vel, wish, 0.008f);
	check(vel[0] == 300.0f && vel[1] == 0.0f, "perpendicular keys: no change (dot 0)");

	/* No keys, no speed, turn 0: nothing. */
	wish[0] = 0.0f; wish[1] = 0.0f;
	vg_MV_AirTurn(&s, vel, wish, 0.008f);
	check(vel[0] == 300.0f, "no keys: no change");
	vel[0] = 0.5f; vel[1] = 0.0f; wish[0] = 0.0f; wish[1] = 1.0f;
	vg_MV_AirTurn(&s, vel, wish, 0.008f);
	check(vel[0] == 0.5f && vel[1] == 0.0f, "standing still in the air: no change");
	s.v[VG_MV_AIR_TURN] = 0;
	vel[0] = 300.0f; vel[1] = 0.0f; wish[0] = 0.70710678f; wish[1] = 0.70710678f;
	vg_MV_AirTurn(&s, vel, wish, 0.008f);
	check(vel[0] == 300.0f && vel[1] == 0.0f, "turn 0: acceleration only");
}

static void test_slide(void)
{
	vg_mv_t s;
	int     st, t;

	memset(&s, 0, sizeof(s));
	defaults(&s);
	s.v[VG_MV_SLIDE] = 1;

	/* Start speed: +boost, capped at sprint + boost, never a brake. */
	check(near(vg_MV_SlideStartSpeed(&s, 350.0f, 352.0f), 500.0f, 0.01f), "sprint + boost");
	check(near(vg_MV_SlideStartSpeed(&s, 600.0f, 352.0f), 600.0f, 0.01f), "already faster than the cap: unchanged (no stacking, no brake)");
	check(near(vg_MV_SlideStartSpeed(&s, 450.0f, 352.0f), 502.0f, 0.01f), "capped at sprint + boost");
	s.v[VG_MV_SLIDE_BOOST] = 0;
	check(near(vg_MV_SlideStartSpeed(&s, 350.0f, 352.0f), 350.0f, 0.01f), "boost 0: no change");
	defaults(&s);
	s.v[VG_MV_SLIDE] = 1;

	/* The counter: slide time counts down, then the cooldown. */
	st = 800;
	st = vg_MV_SlideTick(&s, st, 8, 1, 1);
	check(st == 792, "slide counts down");
	st = vg_MV_SlideTick(&s, 5, 8, 1, 1);
	check(st == -1500, "slide over: cooldown starts");
	st = vg_MV_SlideTick(&s, 400, 8, 0, 0);
	check(st == -1500, "ended early (stood up / jumped): cooldown starts at once");
	st = -1500;
	for (t = 0; t < 1500; t += 8)
	{
		st = vg_MV_SlideTick(&s, st, 8, 1, 0);
	}
	check(st == 0, "cooldown runs out to ready (standing)");
	check(vg_MV_SlideTick(&s, 0, 8, 1, 1) == 0 && vg_MV_SlideTick(&s, 0, 8, 1, 0) == 0, "ready stays ready (only the start sets it)");
	check(vg_MV_SlideTick(&s, -3, -5, 1, 0) == -3, "negative msec counts as 0");

	/* One press, one slide: a cooldown that ends while crouch is still
	 * held waits at -1 until the player stands up. */
	st = -1500;
	for (t = 0; t < 3000; t += 8)
	{
		st = vg_MV_SlideTick(&s, st, 8, 1, 1);
	}
	check(st == -1, "cooldown over while ducked: waits at -1");
	check(vg_MV_SlideTick(&s, -1, 8, 1, 1) == -1, "still ducked: still waiting");
	check(vg_MV_SlideTick(&s, -1, 8, 1, 0) == 0, "stood up: ready");

	/* An admin lowers or switches off the cooldown: applies at once. */
	s.v[VG_MV_SLIDE_COOL] = 200;
	check(vg_MV_SlideTick(&s, -1400, 8, 1, 0) == -200, "cooldown cut to a lowered setting");
	memset(&s, 0, sizeof(s));
	check(vg_MV_SlideTick(&s, 300, 8, 1, 1) == 292, "feature off: a running slide counts down (its friction is already stock)");
	check(vg_MV_SlideTick(&s, 8, 8, 1, 0) == 0, "feature off: slide end goes straight to ready (cooldown 0)");
	check(vg_MV_SlideTick(&s, 8, 8, 1, 1) == -1, "cooldown 0 but still ducked: waits for the stand-up");
	check(vg_MV_SlideTick(&s, -900, 8, 1, 0) == 0, "feature off: cooldown cleared");

	/* Friction: scaled only while sliding with the feature on. */
	defaults(&s);
	s.v[VG_MV_SLIDE] = 1;
	check(near(vg_MV_SlideFriction(&s, 500), 0.2f, 0.0001f), "slide friction 0.2");
	check(vg_MV_SlideFriction(&s, 0) == 1.0f && vg_MV_SlideFriction(&s, -300) == 1.0f, "no slide: stock friction (exact 1.0)");
	s.v[VG_MV_SLIDE] = 0;
	check(vg_MV_SlideFriction(&s, 500) == 1.0f, "feature off: stock friction");
}

int main(void)
{
	test_table();
	test_pack();
	test_air();
	test_slide();
	printf("%d checks, %d failed\n", s_pass + s_fail, s_fail);
	return s_fail ? 1 : 0;
}
