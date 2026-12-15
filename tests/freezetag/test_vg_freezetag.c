/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_freezetag.c — pins the SDK-free Freeze Tag rules
 * (src/game/bg_vg_freezetag.c) and the way the mode drives Last Man
 * Standing's round machine (src/game/bg_vg_lms.c) with teams = 1 and
 * only the STANDING players counted. Why each rule exists:
 * bg_vg_freezetag.h and docs/GAME_MODES.md "Freeze Tag". The numbered
 * groups follow the concept's unit test plan (2.10).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bg_vg_freezetag.h"
#include "bg_vg_lms.h"
#include "bg_vg_mode.h"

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

/** The default of setting i as a number. */
static int def(int i)
{
	return atoi(vg_FT_Setting(i)->def);
}

/* ------------------------------------------------------------------ */
/* 1. Settings table                                                   */
/* ------------------------------------------------------------------ */

static void test_settings(void)
{
	int i, j;

	check(vg_FT_Setting(-1) == NULL && vg_FT_Setting(VG_FT_NUM_SETTINGS) == NULL, "setting out of range");
	check(VG_FT_NUM_SETTINGS == 34, "34 MVP settings (phase-2/3 cvars are not registered)");
	for (i = 0; i < VG_FT_NUM_SETTINGS; i++)
	{
		const vg_ft_setting_def_t *d = vg_FT_Setting(i);
		int                       v;

		check(d && !strncmp(d->cvar, "vg_mode_ft_", 11), "cvar prefix vg_mode_ft_");
		/* Map keys (g_vg_funmap_core.c) have room for 47 characters. */
		check(d && strlen(d->cvar) < 48, "cvar name fits a map key");
		v = d ? atoi(d->def) : 0;
		check(d && d->min <= v && v <= d->max, "default inside the clamp");
		check(d && d->min <= d->max, "sane range");
		/* Clamping: out of range on both sides lands on the bounds. */
		check(vg_FT_Clamp(i, d->min - 1000) == d->min && vg_FT_Clamp(i, d->max + 1000) == d->max, "clamp to the bounds");
		check(vg_FT_Clamp(i, v) == v, "an in-range value stays");
		for (j = i + 1; j < VG_FT_NUM_SETTINGS; j++)
		{
			check(strcmp(d->cvar, vg_FT_Setting(j)->cvar) != 0, "cvar names are unique");
		}
	}
	check(vg_FT_Clamp(-1, 5) == 0 && vg_FT_Clamp(VG_FT_NUM_SETTINGS, 5) == 0, "clamp of a bad index is 0");

	/* The owner's approved defaults (2026-12-13). */
	check(def(VG_FT_SYRINGE) == VG_FT_SYRINGE_BOOST && def(VG_FT_SYRINGEBOOST) == 50, "syringe 2 = boost +50 %");
	check(def(VG_FT_AUTOTHAW) == 90 && def(VG_FT_SUDDENDEATH) == 60 && def(VG_FT_ROUNDTIME) == 300, "auto-thaw 90, SD 60, round 300");
	check(def(VG_FT_ROUNDS) == 9 && def(VG_FT_WINS) == 5, "best of 9, first to 5");
	check(def(VG_FT_THAWTIME) == 3000 && def(VG_FT_THAWRADIUS) == 100 && def(VG_FT_THAWSTACK) == 50
	      && def(VG_FT_THAWMAX) == 3 && def(VG_FT_THAWDECAY) == 33, "thaw 3 s / 100 u / +50 % / max 3 / 33 %/s");
	check(def(VG_FT_MAPTIME) == -1 && def(VG_FT_TEAMDAMAGE) == -1, "maptime and teamdamage -1 (stock)");
	check(def(VG_FT_MINES) == 0 && def(VG_FT_AIRSTRIKES) == 1 && def(VG_FT_CLEANUP) == 1, "mines off, strikes on, cleanup on");
	check(def(VG_FT_XP_THAW) == 3 && def(VG_FT_XP_WIN) == 10 && def(VG_FT_XP_SURVIVE) == 5, "XP 3 / 10 / 5");
	check(vg_FT_Setting(VG_FT_THAWTIME)->min >= 250, "thawtime >= 250: a full bar is never 0");
	check(!strcmp(VG_FT_CVAR_WEAPON, "vg_mode_ft_weapon") && !strcmp(VG_FT_DEF_WEAPON, "class"), "loadout word cvar");
	check(!strcmp(VG_FT_MODE_NAME, "freezetag") && !strcmp(VG_FT_CS_KEY, "vgf"), "mode word and CS key");
}

/* ------------------------------------------------------------------ */
/* 2. Thaw maths                                                      */
/* ------------------------------------------------------------------ */

/** ms until a bar fills with n thawers at a fixed frame time. */
static int fill_ms(int frameMs, int n, int thawtime, int stack, int thawmax)
{
	int p = 0, t = 0;

	while (!vg_FT_ThawDone(p, thawtime) && t < 600000)
	{
		p  = vg_FT_ThawStep(p, frameMs, n, thawtime, stack, thawmax, 33);
		t += frameMs;
	}
	return t;
}

static void test_thaw(void)
{
	int t;

	check(vg_FT_Full(3000) == 300000 && vg_FT_Full(0) == 25000 && vg_FT_Full(99999) == 3000000, "full bar, clamped thawtime");
	check(vg_FT_ThawFactor(0, 50, 3) == 0 && vg_FT_ThawFactor(1, 50, 3) == 100 && vg_FT_ThawFactor(2, 50, 3) == 150
	      && vg_FT_ThawFactor(3, 50, 3) == 200, "factor 100 / 150 / 200");
	check(vg_FT_ThawFactor(5, 50, 3) == 200, "thawmax caps the factor");
	check(vg_FT_ThawFactor(3, 0, 3) == 100, "stack 0 = no stacking");

	/* One thawer: thawtime +- one frame, at 20 Hz and at 40 Hz. */
	t = fill_ms(50, 1, 3000, 50, 3);
	check(t >= 3000 && t <= 3050, "1 thawer 3000 ms at 20 Hz");
	t = fill_ms(25, 1, 3000, 50, 3);
	check(t >= 3000 && t <= 3025, "1 thawer 3000 ms at 40 Hz");
	/* Two and three thawers with +50 %. */
	t = fill_ms(50, 2, 3000, 50, 3);
	check(t >= 2000 && t <= 2050, "2 thawers 2000 ms");
	t = fill_ms(25, 3, 3000, 50, 3);
	check(t >= 1500 && t <= 1525, "3 thawers 1500 ms");
	t = fill_ms(50, 6, 3000, 50, 3);
	check(t >= 1500 && t <= 1550, "6 thawers count as thawmax 3");
	t = fill_ms(50, 3, 3000, 0, 3);
	check(t >= 3000 && t <= 3050, "stack 0: 3 thawers as slow as 1");

	/* A server hitch does not jump the bar: dt is capped at 250 ms. */
	check(vg_FT_ThawStep(0, 5000, 1, 3000, 50, 3, 33) == 250 * 100, "dt capped at VG_FT_MAX_DT");
	check(vg_FT_ThawStep(1000, -50, 1, 3000, 50, 3, 33) == 1000, "negative dt = no step");
	check(vg_FT_ThawShown(0, 3000) == 0 && vg_FT_ThawShown(150000, 3000) == 500 && vg_FT_ThawShown(300000, 3000) == 1000
	      && vg_FT_ThawShown(999999, 3000) == 1000 && vg_FT_ThawShown(-5, 3000) == 0, "shown per mille");
	check(vg_FT_ThawDone(300000, 3000) && !vg_FT_ThawDone(299999, 3000), "done exactly at FULL");
}

/* ------------------------------------------------------------------ */
/* 3. Decay                                                           */
/* ------------------------------------------------------------------ */

static void test_decay(void)
{
	int p = 198000, t = 0;   /* 66 % of 300000 */

	while (p > 0 && t < 10000)
	{
		p  = vg_FT_ThawStep(p, 50, 0, 3000, 50, 3, 33);
		t += 50;
	}
	check(t == 2000, "33 %/s empties a 66 % bar in 2 s");
	check(vg_FT_ThawStep(198000, 250, 0, 3000, 50, 3, 0) == 198000, "decay 0 keeps the progress");
	check(vg_FT_ThawStep(100, 250, 0, 3000, 50, 3, 500) == 0, "never below 0");
	/* thawtime lowered mid-round: the bar is re-clamped to the new FULL. */
	check(vg_FT_ThawStep(300000, 0, 0, 1000, 50, 3, 33) == 100000, "re-clamp after a lower thawtime");
	/* One second of 33 % on a 3 s bar = 99000. */
	p = vg_FT_ThawStep(200000, 250, 0, 3000, 50, 3, 33);
	p = vg_FT_ThawStep(p, 250, 0, 3000, 50, 3, 33);
	p = vg_FT_ThawStep(p, 250, 0, 3000, 50, 3, 33);
	p = vg_FT_ThawStep(p, 250, 0, 3000, 50, 3, 33);
	check(p == 200000 - 99000, "decay is exactly 33 % of FULL per second");
}

/* ------------------------------------------------------------------ */
/* 4. Auto-thaw, 5. sudden death, hazard                               */
/* ------------------------------------------------------------------ */

static void test_timing(void)
{
	check(!vg_FT_AutoThawDue(1000, 90999, 90, 0) && vg_FT_AutoThawDue(1000, 91000, 90, 0), "auto-thaw at exactly 90 s");
	check(!vg_FT_AutoThawDue(1000, 999999, 0, 0), "auto-thaw 0 = never");
	check(!vg_FT_AutoThawDue(1000, 999999, 90, 1), "no auto-thaw in sudden death");
	check(vg_FT_AutoThawLeft(1000, 1000, 90, 0) == 90 && vg_FT_AutoThawLeft(1000, 1001, 90, 0) == 90
	      && vg_FT_AutoThawLeft(1000, 90001, 90, 0) == 1 && vg_FT_AutoThawLeft(1000, 91000, 90, 0) == 0, "seconds left, rounded up");
	check(vg_FT_AutoThawLeft(1000, 2000, 0, 0) == 0 && vg_FT_AutoThawLeft(1000, 2000, 90, 1) == 0, "no countdown when none comes");

	check(vg_FT_SuddenDeathAt(10000, 300, 60) == 10000 + 240000, "sudden death at roundtime - suddendeath");
	check(vg_FT_SuddenDeathAt(10000, 300, 0) == 0, "suddendeath 0 = never");
	check(vg_FT_SuddenDeathAt(10000, 0, 60) == 0, "no round clock = never");
	check(vg_FT_SuddenDeathAt(10000, 60, 60) == 10000 && vg_FT_SuddenDeathAt(10000, 30, 600) == 10000, "suddendeath >= roundtime: from the start");
	check(vg_FT_SuddenDeathAt(0, 60, 60) == 1, "never 0 for a real start (0 means none)");
	check(!vg_FT_InSuddenDeath(250000, 249999) && vg_FT_InSuddenDeath(250000, 250000) && !vg_FT_InSuddenDeath(0, 999999),
	      "in sudden death from sdAt on, never for 0");

	check(!vg_FT_HazardDue(0, 99999, 3) && !vg_FT_HazardDue(1000, 3999, 3) && vg_FT_HazardDue(1000, 4000, 3), "hazard after 3 s");
	check(vg_FT_HazardDue(1000, 1000, 0), "hazard delay 0 = at once");
}

/* ------------------------------------------------------------------ */
/* 6. Syringe                                                         */
/* ------------------------------------------------------------------ */

static void test_syringe(void)
{
	int p = 1234;

	check(vg_FT_Syringe(VG_FT_SYRINGE_OFF, 0, &p, 3000, 50) == VG_FT_SYR_REFUSE && p == 1234, "syringe 0: no effect");
	check(vg_FT_Syringe(VG_FT_SYRINGE_INSTANT, 0, &p, 3000, 50) == VG_FT_SYR_THAW && p == 300000, "syringe 1: instant");
	p = 0;
	check(vg_FT_Syringe(VG_FT_SYRINGE_BOOST, 0, &p, 3000, 50) == VG_FT_SYR_BOOST && p == 150000, "syringe 2: +50 %");
	check(vg_FT_Syringe(VG_FT_SYRINGE_BOOST, 0, &p, 3000, 50) == VG_FT_SYR_THAW && p == 300000, "two jabs complete the bar");
	p = 200000;
	check(vg_FT_Syringe(VG_FT_SYRINGE_BOOST, 0, &p, 3000, 50) == VG_FT_SYR_THAW && p == 300000, "boost on top of team progress");
	p = 1000;
	check(vg_FT_Syringe(VG_FT_SYRINGE_BOOST, 1, &p, 3000, 50) == VG_FT_SYR_REFUSE && p == 1000, "no boost in sudden death");
	check(vg_FT_Syringe(VG_FT_SYRINGE_INSTANT, 1, &p, 3000, 50) == VG_FT_SYR_REFUSE && p == 1000, "no instant thaw in sudden death");
	check(vg_FT_Syringe(3, 0, &p, 3000, 50) == VG_FT_SYR_REFUSE && vg_FT_Syringe(1, 0, NULL, 3000, 50) == VG_FT_SYR_REFUSE,
	      "bad mode / no progress pointer");
	p = 0;
	check(vg_FT_Syringe(VG_FT_SYRINGE_BOOST, 0, &p, 3000, 0) == VG_FT_SYR_BOOST && p == 3000, "boost clamped to at least 1 %");
}

/* ------------------------------------------------------------------ */
/* Integer bounds (C90 int, every product below 2^31)                 */
/* ------------------------------------------------------------------ */

static void test_bounds(void)
{
	int maxTt = vg_FT_Setting(VG_FT_THAWTIME)->max;
	int p;

	/* The worst cases with the clamped ranges stay exact and positive. */
	check(vg_FT_Full(maxTt) == 3000000, "largest FULL");
	p = vg_FT_ThawStep(0, VG_FT_MAX_DT, 8, maxTt, 200, 8, 0);
	check(p == VG_FT_MAX_DT * (100 + 7 * 200), "largest step: 8 thawers, +200 %");
	/* Largest decay: (250 * 500) * 300 = 37.5 M, far below 2^31; one
	 * such step empties even the largest bar (500 %/s for 250 ms). */
	p = vg_FT_ThawStep(3000000, VG_FT_MAX_DT, 0, maxTt, 50, 3, vg_FT_Setting(VG_FT_THAWDECAY)->max);
	check(p == 0, "largest decay step");
	p = vg_FT_ThawStep(3000000, VG_FT_MAX_DT, 0, maxTt, 50, 3, 100);
	check(p == 3000000 - 750000, "100 %/s takes a quarter in 250 ms");
	p = 3000000;
	check(vg_FT_Syringe(VG_FT_SYRINGE_BOOST, 0, &p, maxTt, 100) == VG_FT_SYR_THAW && p == 3000000, "largest boost");
	check(vg_FT_ThawShown(2999999, maxTt) == 999, "largest shown value");
	check(VG_FT_SHOWN_FULL <= 32767, "the stat fits a signed 16-bit slot");
}

/* ------------------------------------------------------------------ */
/* Overkill clamp, stats, words                                       */
/* ------------------------------------------------------------------ */

static void test_clamp_stats_words(void)
{
	check(vg_FT_ClampLethal(100, 30, -175) == 30, "a normal hit stays");
	check(vg_FT_ClampLethal(100, 150, -175) == 150, "a kill that leaves a body stays (-50)");
	check(vg_FT_ClampLethal(100, 275, -175) == 100, "overkill to the gib line: health ends at 0");
	check(vg_FT_ClampLethal(100, 5000, -175) == 100, "a direct panzer hit: health ends at 0");
	check(vg_FT_ClampLethal(10, 190, -175) == 10, "190 on 10 health would gib: 0");
	check(vg_FT_ClampLethal(250, 400, -175) == VG_FT_STOCK_GIB_TAKE, "never more than 190 at once (stock gib rule)");
	check(vg_FT_ClampLethal(250, 191, -175) == VG_FT_STOCK_GIB_TAKE && vg_FT_ClampLethal(250, 190, -175) == 190,
	      "191 would gib a healthy player, 190 not");
	check(vg_FT_ClampLethal(190, 500, -175) == 190, "190 health: exactly lethal");
	check(vg_FT_ClampLethal(-20, 400, -175) == 400 && vg_FT_ClampLethal(100, 0, -175) == 0, "not ours: bodies, no damage");

	check(vg_FT_StatFrozen(450) == 450 && vg_FT_StatFrozen(5000) == 1000 && vg_FT_StatFrozen(-3) == 0, "frozen stat");
	check(vg_FT_StatThawer(450) == -450 && vg_FT_StatThawer(5000) == -1000 && vg_FT_StatThawer(0) == 0, "thawer stat");
	check(vg_FT_AuxThawTarget(0) == 1 && vg_FT_AuxThawTarget(63) == 64 && vg_FT_AuxThawTarget(64) == 0
	      && vg_FT_AuxThawTarget(-1) == 0, "aux = target + 1");
	check(vg_FT_AuxTargetSlot(1) == 0 && vg_FT_AuxTargetSlot(64) == 63 && vg_FT_AuxTargetSlot(0) == -1
	      && vg_FT_AuxTargetSlot(65) == -1, "target from aux");

	check(vg_FT_StateChar(VG_FT_ST_NONE) == '-' && vg_FT_StateChar(VG_FT_ST_ALIVE) == 'a' && vg_FT_StateChar(VG_FT_ST_FROZEN) == 'f'
	      && vg_FT_StateChar(VG_FT_ST_OUT) == 'o' && vg_FT_StateChar(99) == '-', "state characters");
	check(vg_FT_CharState('a') == VG_FT_ST_ALIVE && vg_FT_CharState('f') == VG_FT_ST_FROZEN && vg_FT_CharState('o') == VG_FT_ST_OUT
	      && vg_FT_CharState('-') == VG_FT_ST_NONE && vg_FT_CharState('x') == -1, "characters to states");
	check(!strcmp(vg_FT_HowWord(VG_FT_HOW_TEAM), "team") && !strcmp(vg_FT_HowWord(VG_FT_HOW_SYRINGE), "syringe")
	      && !strcmp(vg_FT_HowWord(VG_FT_HOW_AUTO), "auto") && !strcmp(vg_FT_HowWord(VG_FT_HOW_HAZARD), "hazard")
	      && !strcmp(vg_FT_HowWord(VG_FT_HOW_ADMIN), "admin") && !strcmp(vg_FT_HowWord(42), "none"), "thaw how words");
	/* The glue passes the machine's reason straight through. */
	check(VG_FT_R_FROZEN == VG_LMS_R_LASTMAN && VG_FT_R_WIPED == VG_LMS_R_WIPED && VG_FT_R_TIME == VG_LMS_R_TIME
	      && VG_FT_R_MAPTIME == VG_LMS_R_MAPTIME && VG_FT_R_ABORT == VG_LMS_R_ABORT, "reason numbers = LMS reasons");
	check(!strcmp(vg_FT_ReasonWord(VG_FT_R_FROZEN), "frozen") && !strcmp(vg_FT_ReasonWord(VG_FT_R_WIPED), "wiped")
	      && !strcmp(vg_FT_ReasonWord(VG_FT_R_TIME), "time") && !strcmp(vg_FT_ReasonWord(VG_FT_R_MAPTIME), "maptime")
	      && !strcmp(vg_FT_ReasonWord(VG_FT_R_ABORT), "abort") && !strcmp(vg_FT_ReasonWord(0), "none"), "reason words");
}

/* ------------------------------------------------------------------ */
/* 7. Round decisions, 8. win limit                                   */
/* ------------------------------------------------------------------ */

/** The machine's input as the glue fills it (teams 1, no hurry-up). */
static void in_init(vg_lms_in_t *in, int now)
{
	memset(in, 0, sizeof(*in));
	in->now        = now;
	in->active     = 1;
	in->players    = 4;
	in->teams      = 1;
	in->minPlayers = 2;
	in->prepMs     = 8000;
	in->playMs     = 300000;
	in->endMs      = 6000;
	in->hurryMs    = 0;
	in->tickMs     = 1000;
	in->maxRounds  = 9;
}

/** Run the machine from OFF into a PLAY round; returns the round start. */
static int to_play(vg_lms_round_t *r, vg_lms_in_t *in, int now)
{
	in->now = now;
	(void)vg_LMS_Step(r, in);            /* OFF -> WAIT -> PREP */
	in->now = r->phaseEnd;
	(void)vg_LMS_Step(r, in);            /* PREP -> PLAY */
	return r->roundStart;
}

static void test_round(void)
{
	vg_lms_round_t r;
	vg_lms_in_t    in;
	int            ev, start, round;

	/* Team wipe: the frame the Allies have nobody standing. */
	vg_LMS_Reset(&r);
	in_init(&in, 1000);
	in.left = 4;
	in.leftAxis = 2;
	in.leftAllies = 2;
	start = to_play(&r, &in, 1000);
	check(r.phase == VG_LMS_PH_PLAY && r.round == 1, "round 1 runs");
	in.now = start;
	check(vg_LMS_Step(&r, &in) == 0, "the first frame of a round never decides");
	in.now        = start + 26000;
	in.leftAllies = 0;
	in.left       = 2;
	ev            = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_END) && r.winner == VG_LMS_WIN_AXIS && r.reason == VG_FT_R_FROZEN, "all Allies frozen: Axis win");

	/* Both teams frozen in the same frame: a draw. */
	vg_LMS_Reset(&r);
	in_init(&in, 1000);
	in.left = 4;
	in.leftAxis = 2;
	in.leftAllies = 2;
	start         = to_play(&r, &in, 1000);
	in.now        = start + 5000;
	in.left       = 0;
	in.leftAxis   = 0;
	in.leftAllies = 0;
	ev            = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_END) && r.winner == VG_LMS_WIN_DRAW && r.reason == VG_FT_R_WIPED, "both frozen at once: draw");

	/* Clock end: the glue ends the round itself with the _timewin rule. */
	check(vg_FT_TimeWinner(1, 3, 2) == VG_LMS_WIN_AXIS && vg_FT_TimeWinner(1, 1, 4) == VG_LMS_WIN_ALLIES
	      && vg_FT_TimeWinner(1, 2, 2) == VG_LMS_WIN_DRAW, "timewin 1: more standing wins, equal = draw");
	check(vg_FT_TimeWinner(0, 5, 1) == VG_LMS_WIN_DRAW, "timewin 0: always a draw");
	vg_LMS_Reset(&r);
	in_init(&in, 1000);
	in.left = 4;
	in.leftAxis = 3;
	in.leftAllies = 1;
	start = to_play(&r, &in, 1000);
	check(r.phaseEnd == start + 300000, "round clock 300 s");
	in.now = r.phaseEnd;
	ev     = vg_LMS_EndNow(&r, in.now, in.endMs, vg_FT_TimeWinner(1, 3, 1), VG_LMS_R_TIME);
	check(ev == VG_LMS_EV_ROUND_END && r.winner == VG_LMS_WIN_AXIS && r.reason == VG_FT_R_TIME, "clock end: Axis 3 : 1 standing");
	check(vg_LMS_Step(&r, &in) == 0 && r.phase == VG_LMS_PH_END, "the banner runs, no second end");

	/* Win limit: first to 5 ends the map after the END banner of the
	 * round that reached it, even with rounds left. */
	check(vg_FT_MaxRounds(9, 5, 4, 2, 6) == 9, "wins not reached: the round limit");
	check(vg_FT_MaxRounds(9, 5, 5, 2, 7) == 7, "wins reached: this round is the last");
	check(vg_FT_MaxRounds(0, 5, 1, 5, 6) == 6, "rounds 0, wins reached: this round");
	check(vg_FT_MaxRounds(0, 0, 9, 9, 18) == 0, "rounds 0, wins 0: until the timelimit");
	check(vg_FT_MaxRounds(9, 0, 9, 0, 9) == 9, "wins 0: only the rounds");
	check(vg_FT_WinsReached(5, 5, 0) && vg_FT_WinsReached(5, 0, 5) && !vg_FT_WinsReached(5, 4, 4) && !vg_FT_WinsReached(0, 50, 50),
	      "wins reached / off");

	vg_LMS_Reset(&r);
	in_init(&in, 1000);
	in.left = 4;
	in.leftAxis = 2;
	in.leftAllies = 2;
	start = to_play(&r, &in, 1000);
	round = r.round;
	/* The Axis win this round and reach the limit (here: wins 1). */
	in.now        = start + 10000;
	in.leftAllies = 0;
	in.left       = 2;
	ev            = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_END) && r.winner == VG_LMS_WIN_AXIS, "the deciding round ends");
	in.maxRounds = vg_FT_MaxRounds(9, 1, 1, 0, round);
	in.now       = r.phaseEnd - 1;
	check(vg_LMS_Step(&r, &in) == 0, "no map end during the banner");
	in.now = r.phaseEnd;
	ev     = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_MAPEND) && r.mapEnded, "win limit: MAPEND after the banner");
	check(vg_LMS_Step(&r, &in) == 0, "MAPEND never twice");

	/* Too few players while waiting: one team empty = below any minimum. */
	vg_LMS_Reset(&r);
	in_init(&in, 1000);
	in.players = 1;   /* the glue's value with one team empty */
	ev         = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_WAIT) && r.phase == VG_LMS_PH_WAIT, "one team empty: wait");
}

/* ------------------------------------------------------------------ */
/* 9. "vgf" configstring                                              */
/* ------------------------------------------------------------------ */

static void test_cs(void)
{
	vg_ft_cs_t a, b;
	char       buf[256];
	int        n, i;

	memset(&a, 0, sizeof(a));
	a.axisStanding   = 3;
	a.axisTotal      = 6;
	a.alliesStanding = 0;
	a.alliesTotal    = 5;
	a.suddenDeathAt  = 251000;
	a.flags          = VG_FT_SYRINGE_BOOST | VG_FT_CSF_MARKERS | VG_FT_CSF_TINT | (1 << VG_FT_CSF_VIEW_SHIFT) | VG_FT_CSF_AUTOTHAW;
	a.reason         = VG_FT_R_FROZEN;
	a.n              = 4;
	a.st[0]          = VG_FT_ST_ALIVE;
	a.st[1]          = VG_FT_ST_FROZEN;
	a.st[2]          = VG_FT_ST_NONE;
	a.st[3]          = VG_FT_ST_OUT;
	n                = vg_FT_PackCS(buf, sizeof(buf), &a);
	check(n > 0 && !strcmp(buf, "3 6 0 5 251000 94 1 af-o"), "pack format");
	check(vg_FT_UnpackCS(buf, &b) == 1 && !memcmp(&a, &b, sizeof(a)), "round trip");
	check(VG_FT_CSF_SYRINGE(b.flags) == 2 && VG_FT_CSF_VIEW(b.flags) == 1 && (b.flags & VG_FT_CSF_TINT), "flag accessors");
	check(vg_FT_CSState(&b, 1) == VG_FT_ST_FROZEN && vg_FT_CSState(&b, 2) == VG_FT_ST_NONE && vg_FT_CSState(&b, 40) == VG_FT_ST_NONE
	      && vg_FT_CSState(&b, -1) == VG_FT_ST_NONE && vg_FT_CSState(NULL, 0) == VG_FT_ST_NONE, "slot lookup");

	/* 64 slots, the largest values: the size the info string must hold. */
	memset(&a, 0, sizeof(a));
	a.axisStanding   = 32;
	a.axisTotal      = 32;
	a.alliesStanding = 32;
	a.alliesTotal    = 32;
	a.suddenDeathAt  = 999999999;
	a.flags          = VG_FT_CSF_ALL & ~(VG_FT_CSF_SYRINGE_MASK | VG_FT_CSF_VIEW_MASK);
	a.flags         |= VG_FT_SYRINGE_BOOST | (2 << VG_FT_CSF_VIEW_SHIFT);
	a.reason         = VG_FT_R_ABORT;
	a.n              = VG_FT_MAX_SLOTS;
	for (i = 0; i < VG_FT_MAX_SLOTS; i++)
	{
		a.st[i] = i % 4;
	}
	n = vg_FT_PackCS(buf, sizeof(buf), &a);
	check(n > 0 && n <= 98 && vg_FT_UnpackCS(buf, &b) == 1 && !memcmp(&a, &b, sizeof(a)), "64 slots round trip, <= 98 chars");
	check(vg_FT_PackCS(buf, 40, &a) == 0 && buf[0] == '\0', "too small a buffer packs nothing");

	/* An empty round still has one slot character. */
	memset(&a, 0, sizeof(a));
	n = vg_FT_PackCS(buf, sizeof(buf), &a);
	check(n > 0 && !strcmp(buf, "0 0 0 0 0 0 0 -") && vg_FT_UnpackCS(buf, &b) == 1 && b.n == 1, "empty state");

	/* Garbage gives an all-zero state (no banner from bad data). */
	memset(&a, 0, sizeof(a));
	{
		static const char *const bad[] =
		{
			"", "x", "1 2 3", "3 6 0 5 251000 94 1", "3 6 0 5 251000 94 1 ", "3 6 0 5 251000 94 1 afx",
			"7 6 0 5 0 0 0 a", "0 0 0 65 0 0 0 a", "-1 6 0 5 0 0 0 a", "3 6 0 5 0 256 0 a", "3 6 0 5 0 3 0 a",
			"3 6 0 5 0 48 0 a", "3 6 0 5 0 0 6 a", "3 6 0 5 9999999999 0 0 a", "3  6 0 5 0 0 0 a",
			"3 6 0 5 0 0 0 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
			"3 6 0 5 0 0 0 a a"
		};

		for (i = 0; i < (int)(sizeof(bad) / sizeof(bad[0])); i++)
		{
			b.axisTotal = 99;
			check(vg_FT_UnpackCS(bad[i], &b) == 0 && !memcmp(&a, &b, sizeof(a)), "garbage -> zero state");
		}
	}
	check(vg_FT_UnpackCS(NULL, &b) == 0 && vg_FT_UnpackCS("0 0 0 0 0 0 0 -", NULL) == 0, "NULL in / out");
	/* The packer refuses a state that breaks the rules. */
	memset(&a, 0, sizeof(a));
	a.axisStanding = 2;
	a.axisTotal    = 1;
	check(vg_FT_PackCS(buf, sizeof(buf), &a) == 0, "standing > total refused");
	memset(&a, 0, sizeof(a));
	a.n     = 1;
	a.st[0] = 7;
	check(vg_FT_PackCS(buf, sizeof(buf), &a) == 0, "bad slot state refused");
	check(vg_FT_PackCS(NULL, 10, &a) == 0 && vg_FT_PackCS(buf, sizeof(buf), NULL) == 0, "NULL pack arguments");
}

/* ------------------------------------------------------------------ */
/* 10. Mode registry (bg_vg_mode.c)                                   */
/* ------------------------------------------------------------------ */

static void test_mode(void)
{
	char norm[VG_MODE_NAME_MAX];

	check(vg_Mode_NormName(" FreezeTag ", norm, sizeof(norm)) == VG_MODE_NAME_OK && !strcmp(norm, "freezetag"), "a valid mode word");
	check(vg_Mode_BuiltinDisplayName("freezetag") && !strcmp(vg_Mode_BuiltinDisplayName("FREEZETAG"), VG_FT_DISPLAY_NAME),
	      "display name for cgame");
	check(vg_Mode_ListAllows("lms freezetag", "freezetag") && vg_Mode_ListAllows("", "freezetag")
	      && !vg_Mode_ListAllows("lms oitc", "freezetag"), "vote list");
}

int main(void)
{
	test_settings();
	test_thaw();
	test_decay();
	test_timing();
	test_syringe();
	test_bounds();
	test_clamp_stats_words();
	test_round();
	test_cs();
	test_mode();
	printf("freezetag core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
