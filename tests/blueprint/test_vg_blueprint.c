/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_blueprint.c — pins the SDK-free Blueprint rules
 * (src/game/bg_vg_blueprint.c). Why each rule exists:
 * bg_vg_blueprint.h and docs/GAME_MODES.md "Blueprint". The numbered
 * groups follow the concept's unit test plan (2.13): settings, costs and
 * build times, the Foundry meter, production, pickup round robin, build
 * progress, charge share, the sabotage matrix, tiebreak and overtime,
 * kill drops, the layout file, the "vgb" configstring, integer bounds,
 * plus the "vgbps" command and the mode's registry entry.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bg_vg_blueprint.h"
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
	return atoi(vg_BP_Setting(i)->def);
}

/** The build settings at their defaults. */
static vg_bp_build_cfg_t defCfg(void)
{
	vg_bp_build_cfg_t c;

	c.stages     = def(VG_BP_STAGES);
	c.cost       = def(VG_BP_COST);
	c.coststep   = def(VG_BP_COSTSTEP);
	c.buildtime  = def(VG_BP_BUILDTIME);
	c.buildstep  = def(VG_BP_BUILDSTEP);
	c.powerbuild = def(VG_BP_POWERBUILD);
	c.powertime  = def(VG_BP_POWERTIME);
	c.powercost  = def(VG_BP_POWERCOST);
	c.builddecay = def(VG_BP_BUILDDECAY);
	return c;
}

/* ------------------------------------------------------------------ */
/* 1. Settings table                                                   */
/* ------------------------------------------------------------------ */

static void test_settings(void)
{
	int i, j;

	check(vg_BP_Setting(-1) == NULL && vg_BP_Setting(VG_BP_NUM_SETTINGS) == NULL, "setting out of range");
	/* 63 numeric MVP settings + the weapon word = the 64 cvars of the
	 * concept's table without the three phase-2 ones; plus the appended
	 * _killdropmode (balance pass) = 64 numeric settings. */
	check(VG_BP_NUM_SETTINGS == 64, "63 numeric MVP settings + killdropmode");
	check(VG_BP_KILLDROPMODE == 63, "killdropmode appended at the end (older indices kept)");
	check(def(VG_BP_KILLDROPMODE) == VG_BP_KDM_CATCHUP && vg_BP_Setting(VG_BP_KILLDROPMODE)->max == 2,
	      "killdropmode: default 2 = catch-up, range 0..2");
	for (i = 0; i < VG_BP_NUM_SETTINGS; i++)
	{
		const vg_bp_setting_def_t *d = vg_BP_Setting(i);
		int                       v;

		check(d && !strncmp(d->cvar, "vg_mode_bp_", 11), "cvar prefix vg_mode_bp_");
		check(d && strlen(d->cvar) < 48, "cvar name fits a map key");
		v = d ? atoi(d->def) : 0;
		check(d && d->min <= v && v <= d->max, "default inside the clamp");
		check(vg_BP_Clamp(i, d->min - 1000) == d->min && vg_BP_Clamp(i, d->max + 1000) == d->max, "clamp to the bounds");
		check(vg_BP_Clamp(i, v) == v, "an in-range value stays");
		for (j = i + 1; j < VG_BP_NUM_SETTINGS; j++)
		{
			check(strcmp(d->cvar, vg_BP_Setting(j)->cvar) != 0, "cvar names are unique");
		}
		/* Phase-2 cvars must not be registered (no switch that does nothing). */
		check(strcmp(d->cvar, "vg_mode_bp_stopwatch") && strcmp(d->cvar, "vg_mode_bp_swtime")
		      && strcmp(d->cvar, "vg_mode_bp_solid"), "no phase-2 cvar");
	}
	check(vg_BP_Clamp(-1, 5) == 0 && vg_BP_Clamp(VG_BP_NUM_SETTINGS, 5) == 0, "clamp of a bad index is 0");
	check(!strcmp(VG_BP_CVAR_WEAPON, "vg_mode_bp_weapon") && !strcmp(VG_BP_DEF_WEAPON, "class"), "weapon word");

	/* Table order = the cvar table of the concept (spot checks at the
	 * group borders; WP-C documents from it). */
	check(!strcmp(vg_BP_Setting(VG_BP_ROUNDS)->cvar, "vg_mode_bp_rounds"), "first = rounds");
	check(!strcmp(vg_BP_Setting(VG_BP_SPAWNRADIUS)->cvar, "vg_mode_bp_spawnradius"), "race group ends with spawnradius");
	check(!strcmp(vg_BP_Setting(VG_BP_STAGES)->cvar, "vg_mode_bp_stages"), "stages group");
	check(!strcmp(vg_BP_Setting(VG_BP_POWERCOST)->cvar, "vg_mode_bp_powercost"), "powercost");
	check(!strcmp(vg_BP_Setting(VG_BP_SATCHEL)->cvar, "vg_mode_bp_satchel"), "sabotage group");
	check(!strcmp(vg_BP_Setting(VG_BP_SABOTAGEMARGIN)->cvar, "vg_mode_bp_sabotagemargin"), "sabotagemargin");
	check(!strcmp(vg_BP_Setting(VG_BP_TICK)->cvar, "vg_mode_bp_tick"), "foundry group");
	check(!strcmp(vg_BP_Setting(VG_BP_SUPPLYCAP)->cvar, "vg_mode_bp_supplycap"), "supplycap");
	check(!strcmp(vg_BP_Setting(VG_BP_SITERADIUS)->cvar, "vg_mode_bp_siteradius"), "zone group");
	check(!strcmp(vg_BP_Setting(VG_BP_MINES)->cvar, "vg_mode_bp_mines"), "look group");
	check(!strcmp(vg_BP_Setting(VG_BP_VICTORYCAM)->cvar, "vg_mode_bp_victorycam"), "last = victorycam");

	/* The owner's decisions (2026-12-14) and the "set by us" defaults. */
	check(def(VG_BP_DYNAMITE) == 1 && def(VG_BP_SATCHEL) == 1, "satchel + dynamite sabotage");
	check(def(VG_BP_POWERBUILD) == 5 && def(VG_BP_POWERTIME) == 30, "arm 5 s + 30 s countdown");
	check(def(VG_BP_STAGES) == 5 && def(VG_BP_COST) == 3 && def(VG_BP_COSTSTEP) == 1, "5 stages, 3/4/5/6");
	check(def(VG_BP_BUILDTIME) == 10 && def(VG_BP_BUILDSTEP) == 2, "10/12/14/16 s");
	check(def(VG_BP_TICK) == 10 && def(VG_BP_STOCKMAX) == 6 && def(VG_BP_CAPTURETIME) == 6, "tick 10, cap 6, capture 6");
	check(def(VG_BP_CARRY) == 3 && def(VG_BP_PICKUPMS) == 750, "carry 3 every 0.75 s");
	check(def(VG_BP_ROUNDTIME) == 1200 && def(VG_BP_MAPTIME) == 0 && def(VG_BP_ROUNDS) == 1, "20 min race, maptime 0, 1 race");
	check(def(VG_BP_RESPAWN) == 10 && def(VG_BP_SPAWNS) == 1, "respawn 10, base spawns");
	check(def(VG_BP_KNOCKDOWN) == 1 && def(VG_BP_SABOTAGECD) == 30 && def(VG_BP_SABOTAGEFLOOR) == 0, "one level, 30 s shield");
	check(def(VG_BP_CATCHUP) == 25 && def(VG_BP_CATCHUPMAX) == 75, "catch-up 25/75");
	check(def(VG_BP_CARRIERVISIBLE) == 2, "everybody sees a carrier");
}

/* ------------------------------------------------------------------ */
/* 2. Costs, build times, names                                        */
/* ------------------------------------------------------------------ */

static void test_stages(void)
{
	int s, k;

	check(vg_BP_StageCost(1, 5, 3, 1, 0) == 3 && vg_BP_StageCost(2, 5, 3, 1, 0) == 4
	      && vg_BP_StageCost(3, 5, 3, 1, 0) == 5 && vg_BP_StageCost(4, 5, 3, 1, 0) == 6, "costs 3/4/5/6");
	check(vg_BP_StageCost(5, 5, 3, 1, 0) == 0 && vg_BP_StageCost(5, 5, 3, 1, 7) == 7, "power-on = powercost");
	check(vg_BP_StageCost(0, 5, 3, 1, 0) == -1 && vg_BP_StageCost(6, 5, 3, 1, 0) == -1, "cost out of range");
	check(vg_BP_StageTime(1, 5, 10, 2, 5) == 10 && vg_BP_StageTime(4, 5, 10, 2, 5) == 16, "times 10..16");
	check(vg_BP_StageTime(5, 5, 10, 2, 5) == 5, "arm 5 s");
	check(vg_BP_StageFull(2, 5, 10, 2, 5) == 1200000, "FULL = s * 100 000");
	check(vg_BP_StageTime(1, 5, 0, 0, 0) == 1 && vg_BP_StageTime(5, 5, 0, 0, 0) == 1, "times never 0 (clamped)");
	for (s = 2; s <= 8; s++)
	{
		for (k = 1; k <= s; k++)
		{
			int idx = vg_BP_StageNameIdx(k, s);

			check(vg_BP_StageCost(k, s, 3, 1, 0) >= 0 && vg_BP_StageTime(k, s, 10, 2, 5) >= 1, "stage k of S valid");
			check(k == s ? idx == VG_BP_NAME_POWERON : idx == k - 1, "name index: build stages in order, power-on last");
			check(vg_BP_StageName(k, s)[0] != '\0', "every stage has a msgid");
		}
		check(vg_BP_StageNameIdx(s + 1, s) == -1, "stage S+1 is no stage");
	}
	/* S out of range is clamped (2..8). */
	check(vg_BP_StageNameIdx(2, 1) == VG_BP_NAME_POWERON && vg_BP_StageNameIdx(9, 12) == -1, "S clamped");
	check(!strcmp(vg_BP_StageName(1, 5), "Frame") && !strcmp(vg_BP_StageName(4, 5), "Antenna")
	      && !strcmp(vg_BP_StageName(5, 5), "Power-on"), "pitch names for S = 5");
	check(!strcmp(vg_BP_StageName(5, 8), "Bunker") && !strcmp(vg_BP_StageName(7, 8), "Signal mast")
	      && !strcmp(vg_BP_StageName(8, 8), "Power-on"), "extra names for S = 8");
	check(!strcmp(vg_BP_NameWord(VG_BP_NAME_COUPLING), "coupling") && !strcmp(vg_BP_NameWord(99), "none"), "log words");
	check(vg_BP_NameMsgid(-1)[0] == '\0', "bad name index = empty");
	/* Pieces: every build stage has at least one, the power-on none. */
	for (k = 0; k < VG_BP_NUM_NAMES; k++)
	{
		int                 n, p;
		const vg_bp_piece_t *pc = vg_BP_StagePieces(k, &n);

		if (k == VG_BP_NAME_POWERON)
		{
			check(pc == NULL && n == 0, "power-on has no pieces");
			continue;
		}
		check(pc != NULL && n >= 1 && n <= VG_BP_MAX_PIECES, "build stage has pieces");
		for (p = 0; p < n; p++)
		{
			check(pc[p].model[0] && pc[p].model[1] && !strncmp(pc[p].model[0], "models/mapobjects/", 18), "stock model path");
			check(pc[p].scale > 0, "piece scale > 0");
		}
	}
	check(vg_BP_StagePieces(-1, NULL) == NULL, "bad piece index");
	/* Progress helpers. */
	check(vg_BP_Prog20(0, 1000000) == 0 && vg_BP_Prog20(999999, 1000000) == 19 && vg_BP_Prog20(1000000, 1000000) == 20,
	      "prog20: full only at full");
	check(vg_BP_ProgMille(500000, 1000000) == 500 && vg_BP_ProgMille(5, 0) == 0, "per mille");
	check(vg_BP_HintVal(1000) == 255 && vg_BP_HintVal(0) == 0 && vg_BP_HintVal(2000) == 255, "hint 0..255");
}

/* ------------------------------------------------------------------ */
/* 3. Foundry meter                                                    */
/* ------------------------------------------------------------------ */

/** Run the Foundry for ms at a frame step, with the given presence. */
static int run(vg_bp_foundry_t *f, int ms, int step, int ax, int al, int bonus)
{
	int ev = 0, t;

	for (t = 0; t < ms; t += step)
	{
		ev |= vg_BP_FoundryStep(f, step, ax, al, 6, 10, 1, 10, 6, bonus);
	}
	return ev;
}

static void test_meter(void)
{
	vg_bp_foundry_t f;
	int             ev;

	vg_BP_FoundryReset(&f);
	ev = run(&f, 5950, 50, 1, 0, 0);
	check(f.owner == VG_BP_TEAM_NONE && !(ev & VG_BP_FEV_CAPTURED), "5.95 s: not yet captured");
	ev = run(&f, 50, 50, 1, 0, 0);
	check(f.owner == VG_BP_TEAM_AXIS && (ev & VG_BP_FEV_CAPTURED) && f.meter == -6000, "6 s from neutral: Axis");
	check(vg_BP_Meter10(&f, 6) == -10 && vg_BP_CapturePct(&f, 6, VG_BP_TEAM_AXIS) == 100, "meter -10, 100 %");
	/* Several Axis players do not speed it up: presence is 0/1. */
	vg_BP_FoundryReset(&f);
	vg_BP_FoundryStep(&f, 100, 5, 0, 6, 10, 1, 10, 6, 0);
	check(f.meter == -100, "count-independent");
	/* Flip: 12 s from Axis-owned to Allies-owned, neutral at 6 s. */
	vg_BP_FoundryReset(&f);
	run(&f, 6000, 50, 1, 0, 0);
	ev = run(&f, 5950, 50, 0, 1, 0);
	check(f.owner == VG_BP_TEAM_AXIS && !(ev & VG_BP_FEV_NEUTRAL), "5.95 s of Allies: Axis still owns");
	ev = run(&f, 50, 50, 0, 1, 0);
	check(f.owner == VG_BP_TEAM_NONE && (ev & VG_BP_FEV_NEUTRAL) && f.meter == 0, "6 s: neutral at 0");
	ev = run(&f, 6000, 50, 0, 1, 0);
	check(f.owner == VG_BP_TEAM_ALLIES && (ev & VG_BP_FEV_CAPTURED) && f.meter == 6000, "12 s: Allies");
	/* Contested: frozen meter. */
	vg_BP_FoundryReset(&f);
	run(&f, 3000, 50, 1, 0, 0);
	ev = run(&f, 5000, 50, 1, 1, 0);
	check(f.meter == -3000 && f.contested && (ev & VG_BP_FEV_CONTESTED), "contested: frozen");
	/* Decay: nobody inside, no owner -> back to 0 at 10 % of a swing/s
	 * (600 per s with capture 6 s): -3000 -> 0 in 5 s. */
	run(&f, 4950, 50, 0, 0, 0);
	check(f.meter == -30 && !f.contested, "decay towards neutral: 4.95 s");
	run(&f, 100, 50, 0, 0, 0);
	check(f.meter == 0, "decay stops at neutral");
	/* Decay towards the owner's side. */
	vg_BP_FoundryReset(&f);
	run(&f, 6000, 50, 1, 0, 0);
	run(&f, 3000, 50, 0, 1, 0);
	check(f.owner == VG_BP_TEAM_AXIS && f.meter == -3000, "half pushed, owner kept");
	run(&f, 10000, 50, 0, 0, 0);
	check(f.meter == -6000 && f.owner == VG_BP_TEAM_AXIS, "drifts back to the owner, never past");
	/* Never past +-CAP. */
	run(&f, 20000, 250, 1, 0, 0);
	check(f.meter == -6000, "never past -CAP");
	/* A hitch is clamped to 250 ms. */
	vg_BP_FoundryReset(&f);
	vg_BP_FoundryStep(&f, 100000, 1, 0, 6, 10, 1, 10, 6, 0);
	check(f.meter == -250, "dt clamp");
	/* Capture time lowered mid-race: the meter is put back on the scale. */
	vg_BP_FoundryReset(&f);
	run(&f, 6000, 50, 1, 0, 0);
	vg_BP_FoundryStep(&f, 0, 0, 0, 3, 10, 1, 10, 6, 0);
	check(f.meter == -3000 && f.owner == VG_BP_TEAM_AXIS, "rescale keeps the owner");
	check(vg_BP_CapturePct(&f, 3, VG_BP_TEAM_ALLIES) == 0, "capture % of the other side is 0");
}

/* ------------------------------------------------------------------ */
/* 4. Production                                                       */
/* ------------------------------------------------------------------ */

static void test_production(void)
{
	vg_bp_foundry_t f;
	int             step;

	for (step = 25; step <= 50; step += 25)   /* 40 Hz and 20 Hz */
	{
		vg_BP_FoundryReset(&f);
		run(&f, 6000, step, 1, 0, 0);
		check(f.owner == VG_BP_TEAM_AXIS && f.stock == 0, "owned, empty");
		run(&f, 9950, step, 0, 0, 0);
		check(f.stock == 0, "9.95 s: no salvage yet");
		run(&f, step, step, 0, 0, 0);
		check(f.stock == 0 || step == 50, "frame granularity");
		run(&f, 50, step, 0, 0, 0);
		check(f.stock == 1, "one tick per 10 s");
		run(&f, 100000, step, 0, 0, 0);
		check(f.stock == 6 && f.acc == 0, "cap 6 stops the timer (no stored ticks)");
		f.stock = 5;
		run(&f, 9950, step, 0, 0, 0);
		check(f.stock == 5, "after taking: a fresh tick, no stored time");
	}
	/* Catch-up. */
	check(vg_BP_CatchupBonus(1, 2, 25, 75) == 25 && vg_BP_CatchupBonus(0, 2, 25, 75) == 50
	      && vg_BP_CatchupBonus(0, 4, 25, 75) == 75 && vg_BP_CatchupBonus(3, 2, 25, 75) == 0, "catch-up 25/50/75 capped, never ahead");
	vg_BP_FoundryReset(&f);
	run(&f, 6000, 50, 1, 0, 0);
	run(&f, 8000, 50, 0, 0, 25);
	check(f.stock == 1, "+25 %: 8 s per salvage");
	vg_BP_FoundryReset(&f);
	run(&f, 6000, 50, 1, 0, 0);
	run(&f, 5750, 50, 0, 0, 75);
	check(f.stock == 1, "+75 %: 5.71 s per salvage");
	/* Contested: no production (contestpause 1); enemy alone inside too. */
	vg_BP_FoundryReset(&f);
	run(&f, 6000, 50, 1, 0, 0);
	run(&f, 20000, 50, 1, 1, 0);
	check(f.stock == 0, "contested: no production");
	vg_BP_FoundryReset(&f);
	run(&f, 6000, 50, 1, 0, 0);
	run(&f, 5000, 50, 0, 1, 0);
	check(f.stock == 0 && f.owner == VG_BP_TEAM_AXIS, "enemy inside alone: paused");
	/* contestpause 0: production continues while still owned. */
	vg_BP_FoundryReset(&f);
	run(&f, 6000, 50, 1, 0, 0);
	{
		int t;

		for (t = 0; t < 10000; t += 50)
		{
			vg_BP_FoundryStep(&f, 50, 1, 1, 6, 10, 0, 10, 6, 0);
		}
	}
	check(f.stock == 1, "contestpause 0: produces while contested");
	/* Hold time and a capture resets the tick. */
	vg_BP_FoundryReset(&f);
	run(&f, 6000, 50, 1, 0, 0);
	run(&f, 4000, 50, 0, 0, 0);
	check(f.hold[VG_BP_SIDE_AXIS] == 4000 && f.hold[VG_BP_SIDE_ALLIES] == 0, "hold counts owned ms");
	check(f.acc > 0, "tick running");
	run(&f, 12000, 50, 0, 1, 0);
	check(f.owner == VG_BP_TEAM_ALLIES && f.acc == 0 && f.stock == 0, "capture: fresh tick for the new owner");
}

/* ------------------------------------------------------------------ */
/* 5. Pickup round robin                                               */
/* ------------------------------------------------------------------ */

static void test_pickup(void)
{
	int ready[8] = { 0, 1, 0, 1, 0, 0, 0, 0 }, last = -1, got[8], stock = 5, i, carry[8];

	memset(got, 0, sizeof(got));
	memset(carry, 0, sizeof(carry));
	while (stock > 0)
	{
		i = vg_BP_PickupNext(ready, 8, &last);
		if (i < 0)
		{
			break;
		}
		got[i]++;
		stock--;
	}
	check(got[1] == 3 && got[3] == 2 && stock == 0, "two takers share 5 fairly (3/2)");
	memset(ready, 0, sizeof(ready));
	check(vg_BP_PickupNext(ready, 8, &last) == -1, "nobody ready");
	check(vg_BP_PickupNext(NULL, 8, &last) == -1 && vg_BP_PickupNext(ready, 0, &last) == -1, "bad input");
	/* Carry cap. */
	check(vg_BP_CanTake(0, 3, 5) == 3 && vg_BP_CanTake(2, 3, 5) == 1 && vg_BP_CanTake(3, 3, 1) == 0
	      && vg_BP_CanTake(1, 3, 1) == 1 && vg_BP_CanTake(5, 3, 1) == 0 && vg_BP_CanTake(0, 3, -1) == 0, "carry cap");
	check(vg_BP_CarryTimedOut(1000, 120999, 120) == 0 && vg_BP_CarryTimedOut(1000, 121000, 120) == 1, "carry timeout 120 s");
	check(vg_BP_CarryTimedOut(1000, 999999, 0) == 0 && vg_BP_CarryTimedOut(0, 999999, 120) == 0, "timeout 0 / not carrying");
	check(vg_BP_CarryChar(0) == '0' && vg_BP_CarryChar(10) == 'A' && vg_BP_CarryChar(-1) == '-' && vg_BP_CarryChar(11) == '-',
	      "carry chars");
	check(vg_BP_CharCarry('A') == 10 && vg_BP_CharCarry('-') == -1 && vg_BP_CharCarry('x') == -2, "carry char decode");
}

/* ------------------------------------------------------------------ */
/* 6. Build progress                                                   */
/* ------------------------------------------------------------------ */

/** Build ms at 20 Hz with n builders; returns the last result. */
static int build(vg_bp_site_t *s, const vg_bp_build_cfg_t *c, int ms, int n, int supplied, int *now)
{
	int r = VG_BP_BUILD_NONE, t, f = vg_BP_BuildFactor(n, 50, 3, supplied, 50);

	for (t = 0; t < ms; t += 50)
	{
		*now += 50;
		r     = vg_BP_BuildStep(s, c, 50, f, *now);
		if (r == VG_BP_BUILD_STAGE || r == VG_BP_BUILD_ARMED || r == VG_BP_BUILD_WON)
		{
			return r;
		}
	}
	return r;
}

static void test_build(void)
{
	vg_bp_site_t      s;
	vg_bp_build_cfg_t c = defCfg();
	int               now = 100000, r;

	check(vg_BP_BuildFactor(0, 50, 3, 0, 50) == 0 && vg_BP_BuildFactor(1, 50, 3, 0, 50) == 100
	      && vg_BP_BuildFactor(2, 50, 3, 0, 50) == 150 && vg_BP_BuildFactor(3, 50, 3, 0, 50) == 200
	      && vg_BP_BuildFactor(5, 50, 3, 0, 50) == 200, "1/2/3 builders, cap 3");
	check(vg_BP_BuildFactor(1, 50, 3, 1, 50) == 150, "supply +50 %");
	vg_BP_SiteReset(&s);
	/* No bank: no progress. */
	r = build(&s, &c, 2000, 1, 0, &now);
	check(s.prog == 0 && r == VG_BP_BUILD_NONE, "no salvage, no progress");
	check(vg_BP_SiteState(&s, 5, now) == VG_BP_SITE_IDLE, "idle");
	s.bank = 3;
	r      = build(&s, &c, 9950, 1, 0, &now);
	check(r == VG_BP_BUILD_PROGRESS && s.level == 0 && s.bank == 3, "9.95 s: not done, nothing paid");
	check(vg_BP_SiteState(&s, 5, now) == VG_BP_SITE_BUILDING, "building");
	r = build(&s, &c, 50, 1, 0, &now);
	check(r == VG_BP_BUILD_STAGE && s.level == 1 && s.bank == 0 && s.prog == 0, "10 s: frame done, cost paid at completion");
	/* Two engineers: 12 s stage in 8 s. */
	s.bank = 4;
	r      = build(&s, &c, 8000, 2, 0, &now);
	check(r == VG_BP_BUILD_STAGE && s.level == 2, "2 engineers: 1.5x");
	/* Supply + one engineer: 14 s / 1.5. */
	s.bank = 5;
	r      = build(&s, &c, 9350, 1, 1, &now);
	check(r == VG_BP_BUILD_STAGE && s.level == 3 && s.bank == 0, "supplied: 1.5x");
	s.bank = 6;
	build(&s, &c, 16000, 1, 0, &now);
	check(s.level == 4 && vg_BP_SiteState(&s, 5, now) == VG_BP_SITE_READY, "4 stages: ready to arm");
	/* Arm: 5 s, no salvage needed, starts the countdown, ends the shield. */
	s.shieldEnd = now + 20000;
	r           = build(&s, &c, 5000, 1, 0, &now);
	check(r == VG_BP_BUILD_ARMED && s.powerEnd == now + 30000 && s.powerStart == now && s.shieldEnd == 0,
	      "armed: 30 s countdown, shield ended");
	check(vg_BP_Powering(&s, now) && vg_BP_SiteState(&s, 5, now) == VG_BP_SITE_POWERING, "powering");
	check(vg_BP_BuildStep(&s, &c, 50, 100, now) == VG_BP_BUILD_NONE, "nothing to build while powering");
	check(vg_BP_SiteState(&s, 5, s.powerEnd) == VG_BP_SITE_ONLINE, "online at powerEnd");
	/* powertime 0: arming wins. */
	c.powertime = 0;
	s.powerEnd  = 0;
	s.powerStart = 0;
	s.prog      = 0;
	r           = build(&s, &c, 5000, 1, 0, &now);
	check(r == VG_BP_BUILD_WON && s.powerEnd == now, "powertime 0: instant win");
	/* Power-on cost. */
	c           = defCfg();
	c.powercost = 2;
	vg_BP_SiteReset(&s);
	s.level = 4;
	s.bank  = 1;
	r       = build(&s, &c, 6000, 1, 0, &now);
	check(r == VG_BP_BUILD_NONE && s.prog == 0, "powercost not met");
	/* Decay 0 keeps the progress; > 0 eats it. */
	c = defCfg();
	vg_BP_SiteReset(&s);
	s.bank = 3;
	build(&s, &c, 5000, 1, 0, &now);
	r = vg_BP_BuildStep(&s, &c, 50, 0, now);
	check(s.prog == 500000 && r == VG_BP_BUILD_NONE, "decay 0: progress stays");
	c.builddecay = 10;
	{
		int t;

		for (t = 0; t < 1000; t += 50)
		{
			vg_BP_BuildStep(&s, &c, 50, 0, now);
		}
	}
	check(s.prog == 400000, "decay 10 %/s of the stage");
	for (r = 0; r < 200; r++)
	{
		vg_BP_BuildStep(&s, &c, 50, 0, now);
	}
	check(s.prog == 0, "decay stops at 0");
	/* XP share. */
	check(vg_BP_BuildXpShare(200000, 1000000) && !vg_BP_BuildXpShare(199999, 1000000), "XP from 20 %");
	check(vg_BP_BuilderShare(50, 200, 2) == 5000 && vg_BP_BuilderShare(50, 200, 0) == 0, "builder share");
	/* Supply. */
	vg_BP_SiteReset(&s);
	check(vg_BP_Supply(&s, 1000, 15, 45) && s.supplyEnd == 16000, "one pack 15 s");
	check(vg_BP_Supply(&s, 1000, 15, 45) && vg_BP_Supply(&s, 1000, 15, 45) && s.supplyEnd == 46000, "three packs 45 s");
	check(!vg_BP_Supply(&s, 1000, 15, 45) && s.supplyEnd == 46000, "cap: the 4th stays a pack");
	check(vg_BP_Supplied(&s, 45999) && !vg_BP_Supplied(&s, 46000), "supplied until the end");
	check(vg_BP_Supply(&s, 40000, 15, 45) && s.supplyEnd == 61000, "top up after time passed");
	vg_BP_SiteReset(&s);
	check(!vg_BP_Supply(&s, 1000, 0, 45) && !vg_BP_Supply(&s, 1000, 15, 0), "supply off");
}

/* ------------------------------------------------------------------ */
/* 7. Charge share                                                     */
/* ------------------------------------------------------------------ */

static void test_charge(void)
{
	vg_bp_build_cfg_t c = defCfg();
	int               full = vg_BP_StageFull(1, 5, c.buildtime, c.buildstep, c.powerbuild);
	int               cf, work = 0, charged = 0, used = 0, t, target;

	cf = vg_BP_ChargeFull(30000, 50, 0);
	check(cf == 15000, "one stage = 50 % of a 30 s bar");
	check(vg_BP_ChargeFull(30000, 50, 1) == 9900, "skill discount x0.66");
	check(vg_BP_ChargeFull(500000, 200, 0) == 240000, "charge time clamped to 120 s");
	/* One builder for a whole stage, frame by frame, drift-free. */
	for (t = 0; t < 10000; t += 50)
	{
		work  += vg_BP_BuilderShare(50, 100, 1);
		target = vg_BP_ChargeTarget(work, full, cf);
		used  += target - charged;
		charged = target;
	}
	check(work == full && used == 15000, "drift-free: exactly 50 % of the bar");
	/* Two builders split it. */
	work = 0;
	for (t = 0; t < 6650; t += 50)
	{
		work += vg_BP_BuilderShare(50, 150, 2);
	}
	target = vg_BP_ChargeTarget(work, full, cf);
	check(target >= 7400 && target <= 7500, "two builders: half each");
	check(vg_BP_ChargeTarget(full * 2, full, cf) == cf && vg_BP_ChargeTarget(0, full, cf) == 0, "target bounds");
}

/* ------------------------------------------------------------------ */
/* 8. Sabotage matrix                                                  */
/* ------------------------------------------------------------------ */

static void test_sabotage(void)
{
	vg_bp_site_t s;
	int          ab, r;

	vg_BP_SiteReset(&s);
	r = vg_BP_Sabotage(&s, 1000, 1, 0, 30, &ab);
	check(r == VG_BP_SAB_EMPTY && s.shieldEnd == 0 && !ab, "nothing there: nothing, no shield");
	s.prog = 5;
	r      = vg_BP_Sabotage(&s, 1000, 1, 0, 30, &ab);
	check(r == VG_BP_SAB_WORK && s.prog == 0 && s.shieldEnd == 31000, "floor + work: work wiped, shield");
	s.level = 3;
	s.prog  = 77;
	r       = vg_BP_Sabotage(&s, 2000, 1, 0, 30, &ab);
	check(r == VG_BP_SAB_SHIELDED && s.level == 3 && s.prog == 77, "shielded: refused, nothing changes");
	r = vg_BP_Sabotage(&s, 31000, 1, 0, 30, &ab);
	check(r == VG_BP_SAB_LEVEL && s.level == 2 && s.prog == 0 && s.shieldEnd == 61000, "exactly one level, work wiped");
	s.bank = 9;
	r      = vg_BP_Sabotage(&s, 61000, 3, 1, 30, &ab);
	check(r == VG_BP_SAB_LEVEL && s.level == 1 && s.bank == 9, "knockdown never below the floor, bank kept");
	r = vg_BP_Sabotage(&s, 91000, 1, 1, 30, &ab);
	check(r == VG_BP_SAB_EMPTY, "at the floor, no work: empty");
	/* Power-up: wiped and one level. */
	vg_BP_SiteReset(&s);
	s.level      = 4;
	s.powerStart = 5000;
	s.powerEnd   = 35000;
	r            = vg_BP_Sabotage(&s, 20000, 1, 0, 30, &ab);
	check(r == VG_BP_SAB_LEVEL && ab && s.level == 3 && !s.powerEnd && !s.powerStart, "power-up aborted + antenna lost");
	/* Floor at the top: only the power-up goes. */
	vg_BP_SiteReset(&s);
	s.level    = 4;
	s.powerEnd = 35000;
	r          = vg_BP_Sabotage(&s, 20000, 1, 4, 30, &ab);
	check(r == VG_BP_SAB_WORK && ab && s.level == 4 && !s.powerEnd, "floor: power-up wiped only");
	/* Shield 0. */
	vg_BP_SiteReset(&s);
	s.level = 2;
	vg_BP_Sabotage(&s, 1000, 1, 0, 0, &ab);
	check(s.shieldEnd == 0 && s.level == 1, "sabotagecd 0: no shield");
	/* Starting a power-up ends the shield: see test_build (armed). */
	{
		vg_bp_site_t a, b;

		vg_BP_SiteReset(&a);
		vg_BP_SiteReset(&b);
		a.powerStart = 100;
		a.powerEnd   = 30100;
		b.powerStart = 200;
		b.powerEnd   = 30100;
		check(vg_BP_PowerWinner(&a, &b, 30100) == VG_BP_WIN_AXIS, "same frame: the earlier start wins");
		b.powerStart = 100;
		check(vg_BP_PowerWinner(&a, &b, 30100) == VG_BP_WIN_DRAW, "same start: draw");
		check(vg_BP_PowerWinner(&a, &b, 30099) == VG_BP_WIN_NONE, "not yet");
		b.powerEnd = 0;
		check(vg_BP_PowerWinner(&a, &b, 30100) == VG_BP_WIN_AXIS, "one completes");
	}
}

/* ------------------------------------------------------------------ */
/* 9. Tiebreak, overtime, map end                                       */
/* ------------------------------------------------------------------ */

static void test_tiebreak(void)
{
	int r;

	check(vg_BP_Tiebreak(4, 0, 0, 3, 9, 9, &r) == VG_BP_WIN_AXIS && r == VG_BP_R_STAGES, "stages first");
	check(vg_BP_Tiebreak(3, 2, 900, 3, 5, 100, &r) == VG_BP_WIN_ALLIES && r == VG_BP_R_SALVAGE, "then salvage");
	check(vg_BP_Tiebreak(3, 5, 900, 3, 5, 100, &r) == VG_BP_WIN_AXIS && r == VG_BP_R_HOLD, "then hold");
	check(vg_BP_Tiebreak(3, 5, 100, 3, 5, 100, &r) == VG_BP_WIN_DRAW && r == VG_BP_R_DRAW, "then draw");
	check(vg_BP_Tiebreak(0, 0, 0, 0, 0, 0, NULL) == VG_BP_WIN_DRAW, "NULL reason ok");
	check(vg_BP_ClockEndOvertime(1, 1, 0) && vg_BP_ClockEndOvertime(1, 0, 1) && !vg_BP_ClockEndOvertime(0, 1, 1)
	      && !vg_BP_ClockEndOvertime(1, 0, 0), "overtime only with a running power-up");
	check(vg_BP_MapOver(1, 0, 0, 0, 1) && !vg_BP_MapOver(2, 0, 1, 0, 1) && vg_BP_MapOver(0, 2, 2, 0, 3)
	      && !vg_BP_MapOver(0, 0, 9, 9, 50), "map end: rounds or wins");
	check(!strcmp(vg_BP_ReasonWord(VG_BP_R_POWERON), "poweron") && !strcmp(vg_BP_ReasonWord(VG_BP_R_ABORT), "abort")
	      && !strcmp(vg_BP_ReasonWord(99), "none"), "reason words");
	check(vg_BP_CoarsePhase(VG_BP_PH_NOSITES) == VG_MODE_PH_WAIT && vg_BP_CoarsePhase(VG_BP_PH_OVERTIME) == VG_MODE_PH_PLAY
	      && vg_BP_CoarsePhase(VG_BP_PH_PREP) == VG_MODE_PH_PREP && vg_BP_CoarsePhase(VG_BP_PH_END) == VG_MODE_PH_END
	      && vg_BP_CoarsePhase(VG_BP_PH_OFF) == VG_MODE_PH_IDLE, "coarse phases");
	check(!strcmp(vg_BP_PhaseWord(VG_BP_PH_OVERTIME), "overtime") && !strcmp(vg_BP_DropWord(VG_BP_DROP_HAZARD), "hazard")
	      && !strcmp(vg_BP_ToolWord(VG_BP_TOOL_DYNAMITE), "dynamite") && !strcmp(vg_BP_TeamWord(2), "allies"), "words");
	check(vg_BP_TeamSide(1) == 0 && vg_BP_TeamSide(2) == 1 && vg_BP_TeamSide(3) == -1 && vg_BP_SideTeam(1) == 2
	      && vg_BP_OtherTeam(1) == 2 && vg_BP_OtherTeam(0) == 0, "teams and sides");
	check(vg_BP_RoundScore(2700, 12, 1, 3, 1, 0) == 27 + 12 + 5 + 6 + 3, "round score");
}

/* ------------------------------------------------------------------ */
/* 10. Kill drops                                                      */
/* ------------------------------------------------------------------ */

static void test_killdrop(void)
{
	check(vg_BP_KillDrop(1, 5, 5000, 1) == 1, "enemy kill after 5 s drops 1");
	check(vg_BP_KillDrop(1, 5, 4999, 1) == 0, "fresh spawn: none");
	check(vg_BP_KillDrop(1, 5, 60000, 0) == 0, "teamkill / suicide / world: none");
	check(vg_BP_KillDrop(0, 5, 60000, 1) == 0 && vg_BP_KillDrop(9, 0, 0, 1) == 5, "off / clamped to 5");
}

/** The kill-drop mode (_killdropmode, balance pass): off / every kill /
 *  catch-up, with the tie and lead-change cases, and how it combines
 *  with vg_BP_KillDrop's spawn guard (which stays in every mode). */
static void test_killdropmode(void)
{
	int v, a, lead, trail;

	/* 0 = off: no level pair drops. */
	for (v = 0; v <= 5; v++)
	{
		for (a = 0; a <= 5; a++)
		{
			check(vg_BP_KillDropAllowed(VG_BP_KDM_OFF, v, a) == 0, "mode 0: never");
			check(vg_BP_KillDropAllowed(VG_BP_KDM_ALL, v, a) == 1, "mode 1: every kill (the old rule)");
			check(vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, v, a) == (v > a), "mode 2: only a leading victim");
		}
	}
	/* Mode 2 cases by name. */
	check(vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, 0, 0) == 0, "race start 0:0 = tie: none");
	check(vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, 3, 3) == 0, "tie 3:3: none");
	check(vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, 2, 1) == 1, "victim's team ahead by one: drops");
	check(vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, 1, 2) == 0, "victim's team behind: none (the leader gets nothing from kills)");
	/* Lead change: the same pair of teams, the lead flips after a stage
	 * or a sabotage - who may earn drops flips with it, through a tie. */
	lead  = 2;
	trail = 1;
	check(vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, lead, trail) == 1 && vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, trail, lead) == 0,
	      "before: only the trailing team's kills drop");
	trail = 2;   /* the trailing team builds a stage: tie */
	check(vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, lead, trail) == 0 && vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, trail, lead) == 0,
	      "tie: nobody's kills drop");
	trail = 3;   /* and takes the lead */
	check(vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, trail, lead) == 1 && vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, lead, trail) == 0,
	      "after: the roles swapped");
	lead = 1;    /* a sabotage knocks the old leader down further: still behind */
	check(vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, trail, lead) == 1, "after a knockdown: still the new leader's victims");
	/* Out of range: clamped like the cvar (-1 -> 0 off, 7 -> 2 catch-up). */
	check(vg_BP_KillDropAllowed(-1, 5, 0) == 0, "mode -1 clamps to off");
	check(vg_BP_KillDropAllowed(7, 1, 0) == 1 && vg_BP_KillDropAllowed(7, 0, 1) == 0, "mode 7 clamps to catch-up");
	/* Combined as the glue does: allowed ? KillDrop : 0. The spawn guard
	 * still holds in modes 1 and 2, the teamkill rule too. */
	check((vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, 2, 0) ? vg_BP_KillDrop(1, 5, 4999, 1) : 0) == 0,
	      "mode 2, leading victim, fresh spawn: none");
	check((vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, 2, 0) ? vg_BP_KillDrop(1, 5, 5000, 1) : 0) == 1,
	      "mode 2, leading victim alive 5 s: drops");
	check((vg_BP_KillDropAllowed(VG_BP_KDM_ALL, 0, 2) ? vg_BP_KillDrop(2, 20, 19999, 1) : 0) == 0,
	      "mode 1 keeps killdropprot");
	check((vg_BP_KillDropAllowed(VG_BP_KDM_ALL, 0, 2) ? vg_BP_KillDrop(2, 20, 20000, 1) : 0) == 2, "mode 1 keeps the amount");
	check((vg_BP_KillDropAllowed(VG_BP_KDM_CATCHUP, 4, 0) ? vg_BP_KillDrop(1, 5, 60000, 0) : 0) == 0,
	      "mode 2: a teamkill / suicide still drops nothing");
}

/* ------------------------------------------------------------------ */
/* 11. Layout file                                                     */
/* ------------------------------------------------------------------ */

/* Two halves: C90 compilers only need to support 509-character
 * literals; test_layout joins them. */
static const char *s_oasisA =
	"// VanguardMod Blueprint layout for oasis (vgbp 1)\r\n"
	"foundry 3500 6300 -230 320\r\n"
	"site axis 6594 5200 -395 200 192\r\n"
	"site allies 1900 3600 -480 30 192 // a comment\n"
	"\n"
	"   # another comment\n"
	"base axis 7592 4092 -390\n"
	"base allies 796 2398 -501\n"
	"camera axis 6300 4950 -250 15 40\n"
	"spawn allies 800 2400 -500 -90\n";
static const char *s_oasisB =
	"spawn allies 900 2400 -500 450\n"
	"foundry 3736 7352 -508 300\n"
	"site shared 1 2 3 4 5\n"
	"flag forward_flag lock\n"
	"bogus line\n"
	"site axis 1 2\n"
	"site axis 1 2 3 4 5 6\n"
	"site neither 1 2 3 4 192\n"
	"foundry 1 2 3 10\n"
	"camera allies 1 2 3 90 0\n"
	"base axis 99999 0 0\n";

static void test_layout(void)
{
	vg_bp_layout_t l, m;
	int            bad, n, i;
	char           buf[4096], line[256], hex[9];
	unsigned int   h, h2;
	char           oasis[1024];

	strcpy(oasis, s_oasisA);
	strcat(oasis, s_oasisB);
	check(vg_BP_LayoutParse(oasis, &l, &bad) == 1, "oasis layout is valid");
	check(bad == 7, "7 bad lines counted (never fatal)");
	check(l.foundry.set && l.foundry.org[0] == 3500 && l.foundry.org[2] == -230 && l.foundry.radius == 320, "foundry");
	check(l.site[0].yaw == 200 && l.site[1].org[2] == -480 && l.site[1].radius == 192, "sites (CRLF, trailing comment)");
	check(l.base[0].set && l.base[1].org[1] == 2398, "bases");
	check(l.camera[0].set && l.camera[0].pitch == 15 && !l.camera[1].set, "camera axis only (pitch 90 bad)");
	check(l.numSpawns[1] == 2 && l.spawn[1][0].yaw == 270 && l.spawn[1][1].yaw == 90, "spawns, yaw normalised");
	check(l.numExtra == 3 && !strcmp(l.extra[0], "foundry 3736 7352 -508 300") && !strcmp(l.extra[2], "flag forward_flag lock"),
	      "phase-2 lines kept verbatim");
	n = vg_BP_LayoutCount(&l);
	check(n == 1 + 2 + 2 + 2 + 1 + 3, "line count");
	check(vg_BP_LayoutLine(&l, 0, line, sizeof(line)) && !strcmp(line, "foundry 3500 6300 -230 320\n"), "line 0 = foundry");
	check(vg_BP_LayoutLine(&l, 2, line, sizeof(line)) && !strcmp(line, "site allies 1900 3600 -480 30 192\n"), "line 2 = site allies");
	check(vg_BP_LayoutLine(&l, 5, line, sizeof(line)) && !strcmp(line, "spawn allies 800 2400 -500 270\n"), "spawns after bases");
	check(!vg_BP_LayoutLine(&l, n, line, sizeof(line)) && line[0] == '\0', "past the end");
	check(!vg_BP_LayoutLine(&l, 0, line, 5) && line[0] == '\0', "too small buffer");
	/* Round trip. */
	check(vg_BP_LayoutWrite(&l, "oasis\n", buf, sizeof(buf)) > 0, "write");
	check(strstr(buf, "layout for oasis (vgbp 1)\n") != NULL, "header names the map (newline stripped)");
	check(vg_BP_LayoutParse(buf, &m, &bad) == 1 && bad == 0 && !memcmp(&l, &m, sizeof(l)), "parse(write(l)) == l");
	check(vg_BP_LayoutWrite(&l, "oasis", buf, 50) == 0 && buf[0] == '\0', "write into a too small buffer");
	/* Hash: stable, file-order independent, list-order sensitive. */
	h = vg_BP_LayoutHash(&l);
	check(h != 0 && h == vg_BP_LayoutHash(&m), "hash stable");
	vg_BP_LayoutParse("site allies 1900 3600 -480 30 192\nfoundry 3500 6300 -230 320\nsite axis 6594 5200 -395 200 192\n", &m, &bad);
	vg_BP_LayoutParse("foundry 3500 6300 -230 320\nsite axis 6594 5200 -395 200 192\nsite allies 1900 3600 -480 30 192\n", &l, &bad);
	check(vg_BP_LayoutHash(&l) == vg_BP_LayoutHash(&m), "items in another file order: same hash");
	vg_BP_LayoutParse("foundry 1 1 1 64\nsite axis 0 0 0 0 64\nsite allies 0 0 0 0 64\nspawn axis 1 1 1 0\nspawn axis 2 2 2 0\n", &l, &bad);
	vg_BP_LayoutParse("foundry 1 1 1 64\nsite axis 0 0 0 0 64\nsite allies 0 0 0 0 64\nspawn axis 2 2 2 0\nspawn axis 1 1 1 0\n", &m, &bad);
	h  = vg_BP_LayoutHash(&l);
	h2 = vg_BP_LayoutHash(&m);
	check(h != h2, "spawn list order changes the hash (documented)");
	m.foundry.org[0] = 2;
	check(vg_BP_LayoutHash(&m) != h2, "moving the Foundry changes the hash");
	vg_BP_LayoutClear(&l);
	check(vg_BP_LayoutHash(&l) == 0 && vg_BP_LayoutCount(&l) == 0, "empty layout: hash 0");
	vg_BP_HashHex(0x1a2b3c4du, hex);
	check(!strcmp(hex, "1a2b3c4d") && vg_BP_HexHash("1A2B3C4D", &h) && h == 0x1a2b3c4du && !vg_BP_HexHash("1a2b3c4g", &h),
	      "hex");
	/* Missing site: not ok. */
	check(vg_BP_LayoutParse("foundry 1 1 1 64\nsite axis 0 0 0 0 64\n", &l, &bad) == 0 && !vg_BP_LayoutOk(&l), "missing site: ok=0");
	check(vg_BP_LayoutParse(NULL, &l, &bad) == 0 && bad == 0, "NULL text");
	/* A later single item replaces the earlier one. */
	vg_BP_LayoutParse("base axis 1 2 3\nbase axis 4 5 6\n", &l, &bad);
	check(l.base[0].org[0] == 4 && bad == 0, "later line replaces");
	/* Spawn cap: the 17th is bad. */
	buf[0] = '\0';
	for (i = 0; i < 17; i++)
	{
		strcat(buf, "spawn axis 1 2 3 0\n");
	}
	vg_BP_LayoutParse(buf, &l, &bad);
	check(l.numSpawns[0] == VG_BP_MAX_SPAWNS && bad == 1, "17th spawn bad");
	/* Coordinate and radius limits. */
	vg_BP_LayoutParse("foundry 65535 -65535 0 2048\nsite axis 0 0 0 -1 1024\nsite allies 0 0 0 0 1025\nfoundry 1 1 1 2049\n", &l, &bad);
	check(l.foundry.set && l.site[0].set && l.site[0].yaw == 359 && !l.site[1].set && bad == 2, "limits (radius 1025 and 2049 bad)");
	check(vg_BP_LayoutParse("foundry 1234567890 1 1 64\n", &l, &bad) == 0 && bad == 1, "overlong number bad");
	/* Balance helper. */
	check(!vg_BP_BalanceWarn(4650, 4747, 15) && vg_BP_BalanceWarn(5049, 5761, 10) && !vg_BP_BalanceWarn(0, 0, 15),
	      "balance warning");
	{
		int a[3] = { 0, 0, 0 }, b[3] = { 3, 4, 0 }, c[3] = { -65535, -65535, -65535 }, d[3] = { 65535, 65535, 65535 };

		check(vg_BP_Dist(a, b) == 5 && vg_BP_Dist(c, d) == 227019, "integer distance (worst case no overflow)");
	}
}

/* ------------------------------------------------------------------ */
/* Zones                                                               */
/* ------------------------------------------------------------------ */

static void test_zone(void)
{
	int   c[3] = { 100, 200, -50 };
	float p[3];

	p[0] = 100.0f + 192.0f;
	p[1] = 200.0f;
	p[2] = -26.0f;
	check(vg_BP_InZone(c, 192, 192, 0, p), "on the rim");
	p[0] += 1.0f;
	check(!vg_BP_InZone(c, 192, 192, 0, p) && vg_BP_InZone(c, 192, 192, 32, p), "outside; inside with the margin");
	p[0] = 100.0f;
	p[2] = -50.0f + 192.0f;
	check(vg_BP_InZone(c, 192, 192, 0, p), "top");
	p[2] += 1.0f;
	check(!vg_BP_InZone(c, 192, 192, 0, p), "above");
	p[2] = -50.0f - (float)VG_BP_ZONE_BELOW;
	check(vg_BP_InZone(c, 192, 192, 0, p), "a little below the floor counts");
	p[2] -= 1.0f;
	check(!vg_BP_InZone(c, 192, 192, 0, p) && !vg_BP_InZone(c, 0, 192, 0, p), "too low / no radius");
}

/* ------------------------------------------------------------------ */
/* 12. Configstring                                                    */
/* ------------------------------------------------------------------ */

static void fillCS(vg_bp_cs_t *a)
{
	int i;

	memset(a, 0, sizeof(*a));
	a->phase                = VG_BP_PH_ACTIVE;
	a->round                = 3;
	a->phaseEnd             = 999999999;
	a->clockEnd             = 1234567;
	a->stages               = 8;
	a->flags                = VG_BP_CSF_ALL & ~VG_BP_CSF_CARRY_MASK;
	a->flags               |= 2 << VG_BP_CSF_CARRY_SHIFT;
	a->respawn              = -1;
	a->lastWinner           = VG_BP_WIN_DRAW;
	a->lastReason           = VG_BP_R_HOLD;
	a->lastDuration         = 7380;
	a->zoneHeight           = 1024;
	a->carryMax             = 10;
	a->site[0].level        = 7;
	a->site[0].bank         = 99999;
	a->site[0].nextCost     = 170;
	a->site[0].prog20       = 20;
	a->site[0].shieldEnd    = 5;
	a->site[0].powerStart   = 6;
	a->site[0].powerEnd     = 7;
	a->site[0].supplyEnd    = 8;
	a->site[0].holdS        = 999999;
	a->site[0].dynamite     = 9;
	a->site[0].sabotageAt   = 11;
	a->site[0].sabotageTool = VG_BP_TOOL_DYNAMITE;
	a->site[1].level        = 1;
	a->fOwner               = VG_BP_TEAM_ALLIES;
	a->fMeter               = -10;
	a->fStock               = 50;
	a->fStockMax            = 50;
	a->fContested           = 1;
	a->catchup[0]           = 300;
	a->catchup[1]           = 0;
	a->n                    = VG_BP_MAX_SLOTS;
	for (i = 0; i < VG_BP_MAX_SLOTS; i++)
	{
		a->carry[i] = (i % 12) - 1;
	}
	a->foundry[0]    = -65535;
	a->foundry[1]    = 65535;
	a->foundry[2]    = -230;
	a->foundry[3]    = 2048;
	a->siteGeo[0][3] = 359;
	a->siteGeo[0][4] = 1024;
	a->siteGeo[1][0] = -1;
	a->layoutHash    = 0xdeadbeefu;
}

static void test_cs(void)
{
	vg_bp_cs_t a, b;
	char       buf[1024], bad[1100];
	int        n;

	fillCS(&a);
	n = vg_BP_PackCS(buf, sizeof(buf), &a);
	check(n > 0 && n < 700, "pack worst case below 700 characters");
	check(vg_BP_UnpackCS(buf, &b) == 1, "unpack");
	check(!memcmp(&a, &b, sizeof(a)), "round trip with 64 carriers");
	check(strspn(buf, "0123456789abcdefA- ") == strlen(buf), "only safe characters");
	check(vg_BP_CSCarry(&b, 0) == -1 && vg_BP_CSCarry(&b, 11) == 10 && vg_BP_CSCarry(&b, 64) == -1, "carry per slot");
	check(VG_BP_CSF_CARRY(b.flags) == 2 && b.carryMax == 10, "carriervisible in the flags, carry cap");
	/* Too small buffer. */
	check(vg_BP_PackCS(buf, 100, &a) == 0 && buf[0] == '\0', "too small buffer");
	/* Bad states are refused. */
	a.stages = 1;
	check(vg_BP_PackCS(buf, sizeof(buf), &a) == 0, "bad stages refused");
	fillCS(&a);
	a.carryMax = 0;
	check(vg_BP_PackCS(buf, sizeof(buf), &a) == 0, "carry 0 refused");
	fillCS(&a);
	a.site[1].level = 8;
	check(vg_BP_PackCS(buf, sizeof(buf), &a) == 0, "level >= S refused");
	fillCS(&a);
	a.fMeter = 11;
	check(vg_BP_PackCS(buf, sizeof(buf), &a) == 0, "meter out of range refused");
	/* n = 0 packs one '-' and unpacks as n = 1, none. */
	fillCS(&a);
	a.n = 0;
	n   = vg_BP_PackCS(buf, sizeof(buf), &a);
	check(n > 0 && vg_BP_UnpackCS(buf, &b) && b.n == 1 && b.carry[0] == -1, "empty carriers");
	/* Garbage -> all zero. */
	memset(&b, 0x55, sizeof(b));
	check(!vg_BP_UnpackCS("", &b) && b.phase == 0 && b.n == 0, "empty");
	check(!vg_BP_UnpackCS("2 4 1", &b) && b.round == 0, "wrong version / short");
	fillCS(&a);
	vg_BP_PackCS(buf, sizeof(buf), &a);
	strcpy(bad, buf);
	bad[strlen(bad) - 1] = 'x';
	check(!vg_BP_UnpackCS(bad, &b) && b.stages == 0, "bad hash");
	strcpy(bad, buf);
	strcat(bad, " 1");
	check(!vg_BP_UnpackCS(bad, &b), "trailing field");
	strcpy(bad, buf);
	bad[1] = '\t';
	check(!vg_BP_UnpackCS(bad, &b), "wrong separator");
	strcpy(bad, "1 4 3 0 0 5 0 10 0 0 0 192 3 0 0 3 0 0 0 0 0 0 0 0 0 0 0 3 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 01x 0 0 0 0 0 0 0 0 0 0 0 0 0 0 00000000");
	check(!vg_BP_UnpackCS(bad, &b), "bad carrier character");
	strcpy(bad, "1 4 3 0 0 5 0 10 0 0 0 192 3 0 0 3 0 0 0 0 0 0 0 0 0 0 0 3 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 01- 0 0 0 0 0 0 0 0 0 0 0 0 0 0 00000000");
	check(vg_BP_UnpackCS(bad, &b) == 1 && b.n == 3 && b.carry[2] == -1, "a minimal hand-made value");
	check(!vg_BP_UnpackCS(NULL, &b) && !vg_BP_UnpackCS(buf, NULL), "NULL");
}

/* ------------------------------------------------------------------ */
/* Score command                                                       */
/* ------------------------------------------------------------------ */

static const char *s_args[512];

static const char *argv_fn(int i)
{
	return (i >= 0 && i < 512 && s_args[i]) ? s_args[i] : "";
}

/** Split a command into s_args (in place); returns argc. */
static int split(char *cmd)
{
	int   n = 0;
	char *p = cmd;

	while (*p && n < 512)
	{
		while (*p == ' ')
		{
			*p++ = '\0';
		}
		if (!*p)
		{
			break;
		}
		s_args[n++] = p;
		while (*p && *p != ' ')
		{
			p++;
		}
	}
	return n;
}

static void test_score(void)
{
	vg_bp_score_t sc[VG_BP_MAX_SLOTS], out[VG_BP_MAX_SLOTS];
	int           el[VG_BP_MAX_SLOTS], i, k, argc;
	char          cmd[1024];

	memset(sc, 0, sizeof(sc));
	memset(el, 0, sizeof(el));
	el[2]            = 1;
	el[5]            = 1;
	el[7]            = 1;
	sc[2].builtMille = 2700;
	sc[2].hauled     = 12;
	sc[2].sabotages  = 1;
	sc[5].defuses    = 3;
	sc[9].hauled     = 4;   /* not eligible */
	k = vg_BP_BuildScoreCmd(cmd, sizeof(cmd), el, sc, VG_BP_MAX_SLOTS);
	check(k == 2 && !strcmp(cmd, "vgbps 2 2 2700 12 1 0 0 0 5 0 0 0 0 0 3"), "only non-zero eligible entries");
	argc = split(cmd);
	check(vg_BP_ParseScoreCmd(argv_fn, argc, out, VG_BP_MAX_SLOTS) == 2 && out[2].builtMille == 2700 && out[5].defuses == 3
	      && out[7].hauled == 0, "parse round trip");
	/* Every slot full of big values: the builder stops before 1000. */
	for (i = 0; i < VG_BP_MAX_SLOTS; i++)
	{
		el[i]            = 1;
		sc[i].builtMille = 99999;
		sc[i].hauled     = 99999;
		sc[i].sabotages  = 999;
		sc[i].captures   = 999;
		sc[i].saves      = 999;
		sc[i].defuses    = 999;
	}
	k = vg_BP_BuildScoreCmd(cmd, 1000, el, sc, VG_BP_MAX_SLOTS);
	check(k > 30 && k < VG_BP_MAX_SLOTS && (int)strlen(cmd) < 1000, "stops below the command limit");
	argc = split(cmd);
	check(vg_BP_ParseScoreCmd(argv_fn, argc, out, VG_BP_MAX_SLOTS) == k && out[0].builtMille == VG_BP_SCORE_MAX_BUILT
	      && out[0].hauled == VG_BP_SCORE_MAX, "clamped values parse");
	/* Malformed. */
	strcpy(cmd, "vgbps 2 1 1 1 1 1 1 1");
	argc = split(cmd);
	check(vg_BP_ParseScoreCmd(argv_fn, argc, out, VG_BP_MAX_SLOTS) == -1 && out[1].hauled == 0, "short");
	strcpy(cmd, "vgbps 2 1 1 1 1 1 1 1 1 1 1 1 1 1 1");
	argc = split(cmd);
	check(vg_BP_ParseScoreCmd(argv_fn, argc, out, VG_BP_MAX_SLOTS) == -1, "duplicate client");
	strcpy(cmd, "vgbps 1 70 1 1 1 1 1 1");
	argc = split(cmd);
	check(vg_BP_ParseScoreCmd(argv_fn, argc, out, VG_BP_MAX_SLOTS) == -1, "client out of range");
	strcpy(cmd, "vgbps 1 3 -1 1 1 1 1 1");
	argc = split(cmd);
	check(vg_BP_ParseScoreCmd(argv_fn, argc, out, VG_BP_MAX_SLOTS) == -1, "negative");
	strcpy(cmd, "vgbps 0");
	argc = split(cmd);
	check(vg_BP_ParseScoreCmd(argv_fn, argc, out, VG_BP_MAX_SLOTS) == 0, "empty table");
}

/* ------------------------------------------------------------------ */
/* 13. Integer bounds at the worst case of the ranges                  */
/* ------------------------------------------------------------------ */

static void test_bounds(void)
{
	vg_bp_site_t      s;
	vg_bp_build_cfg_t c;
	vg_bp_foundry_t   f;
	int               full, i, factor;

	c.stages     = 8;
	c.cost       = 50;
	c.coststep   = 20;
	c.buildtime  = 120;
	c.buildstep  = 60;
	c.powerbuild = 60;
	c.powertime  = 180;
	c.powercost  = 50;
	c.builddecay = 100;
	full         = vg_BP_StageFull(7, 8, 120, 60, 60);
	check(full == 48000000, "largest FULL = 48 000 000");
	check(vg_BP_StageCost(7, 8, 50, 20, 0) == 170, "largest cost 170");
	factor = vg_BP_BuildFactor(8, 200, 8, 1, 300);
	check(factor == 1800, "largest factor 1800");
	check(vg_BP_BuilderShare(250, factor, 1) == 450000, "largest frame work 450 000");
	vg_BP_SiteReset(&s);
	s.level = 6;
	s.bank  = 99999;
	s.prog  = full - 1;
	check(vg_BP_BuildStep(&s, &c, 250, factor, 1000) == VG_BP_BUILD_STAGE && s.level == 7 && s.bank == 99999 - 170,
	      "worst-case step completes cleanly");
	s.prog = full;
	s.level = 6;
	vg_BP_BuildStep(&s, &c, 250, 0, 1000);
	check(s.prog == full - 48000 * 100 * 250 / 100, "worst-case decay step exact");
	check(vg_BP_ChargeTarget(full, full, vg_BP_ChargeFull(120000, 200, 0)) == 240000, "largest charge 2.4e5");
	/* The Foundry at the slowest tick and the biggest bonus. */
	vg_BP_FoundryReset(&f);
	f.owner = VG_BP_TEAM_AXIS;
	f.meter = -60000;
	for (i = 0; i < 4000; i++)
	{
		vg_BP_FoundryStep(&f, 250, 0, 0, 60, 100, 1, 120, 50, 300);
	}
	check(f.stock == 33 && f.acc >= 0 && f.acc < 12000000, "slow tick with +300 %: 1000 s -> 33 salvage");
	check(f.hold[VG_BP_SIDE_AXIS] == 1000000, "hold 1000 s");
}

/* ------------------------------------------------------------------ */
/* 14. The mode's registry entry                                       */
/* ------------------------------------------------------------------ */

/**
 * The mode line's map length (vg_BP_MatchLine). The defaults are one
 * race and no win limit: the old line "1 races, first to 0 race wins"
 * printed _wins' "off" value (0 is the intended default, not a wrong
 * variable). The win limit is named only where vg_BP_MapOver can end
 * the map with it before the race count.
 */
/** The countdown hold: only PREP holds players in place. */
static void test_hold(void)
{
	int ph, n = 0;

	for (ph = -1; ph <= VG_BP_PH_COUNT; ph++)
	{
		n += vg_BP_HoldInPlace(ph) ? 1 : 0;
	}
	check(n == 1 && vg_BP_HoldInPlace(VG_BP_PH_PREP), "hold in place: PREP only");
	check(!vg_BP_HoldInPlace(VG_BP_PH_WAIT) && !vg_BP_HoldInPlace(VG_BP_PH_ACTIVE) && !vg_BP_HoldInPlace(VG_BP_PH_OVERTIME)
	      && !vg_BP_HoldInPlace(VG_BP_PH_END) && !vg_BP_HoldInPlace(VG_BP_PH_OFF) && !vg_BP_HoldInPlace(VG_BP_PH_NOSITES)
	      && !vg_BP_HoldInPlace(VG_BP_PH_MAPEND), "free movement in every other phase");
}

static void test_matchline(void)
{
	int show = -1, r, w, early, race;

	check(def(VG_BP_ROUNDS) == 1 && def(VG_BP_WINS) == 0, "defaults: one race, win limit off");
	check(vg_BP_MatchLine(def(VG_BP_ROUNDS), def(VG_BP_WINS), &show) == VG_BP_ML_ONE && show == 0,
	      "defaults: \"one race\", no win limit in the line");
	check(vg_BP_MatchLine(1, 2, &show) == VG_BP_ML_ONE && show == 0, "one race: a win limit never ends it earlier");
	check(vg_BP_MatchLine(3, 0, &show) == VG_BP_ML_N && show == 0, "3 races, limit off");
	check(vg_BP_MatchLine(3, 2, &show) == VG_BP_ML_N && show == 1, "3 races, first to 2: named");
	check(vg_BP_MatchLine(3, 3, &show) == VG_BP_ML_N && show == 0, "wins == rounds: cannot end earlier");
	check(vg_BP_MatchLine(3, 5, &show) == VG_BP_ML_N && show == 0, "wins > rounds: cannot end earlier");
	check(vg_BP_MatchLine(0, 0, &show) == VG_BP_ML_CLOCK && show == 0, "no count, no limit: the clock");
	check(vg_BP_MatchLine(0, 3, &show) == VG_BP_ML_CLOCK && show == 1, "no count: the win limit ends it");
	check(vg_BP_MatchLine(-1, -1, &show) == VG_BP_ML_CLOCK && show == 0, "negative values: the clock, no limit");
	check(vg_BP_MatchLine(2, 1, NULL) == VG_BP_ML_N, "showWins may be NULL");
	/* Against the real map end: the limit is named exactly when some
	 * race before the last one can end the map through it. */
	for (r = 0; r <= 6; r++)
	{
		for (w = 0; w <= 8; w++)
		{
			early = 0;
			for (race = 1; race <= (r > 0 ? r - 1 : 20); race++)
			{
				/* the fastest way to the limit: one team wins every race */
				if (vg_BP_MapOver(r, w, race, 0, race))
				{
					early = 1;
				}
			}
			(void)vg_BP_MatchLine(r, w, &show);
			check(show == early, "win limit named == it can end the map before the race count");
		}
	}
}

static void test_mode(void)
{
	char out[VG_MODE_NAME_MAX];

	check(vg_Mode_NormName(VG_BP_MODE_NAME, out, sizeof(out)) == VG_MODE_NAME_OK && !strcmp(out, "blueprint"), "valid mode word");
	check(vg_Mode_BuiltinDisplayName("blueprint") && !strcmp(vg_Mode_BuiltinDisplayName("blueprint"), VG_BP_DISPLAY_NAME),
	      "built-in display name");
	check(!strcmp(VG_BP_CS_KEY, "vgb") && !strcmp(VG_BP_LOG_PREFIX, "VG_BP: "), "keys");
}

int main(void)
{
	test_settings();
	test_stages();
	test_meter();
	test_production();
	test_pickup();
	test_build();
	test_charge();
	test_sabotage();
	test_tiebreak();
	test_killdrop();
	test_killdropmode();
	test_layout();
	test_zone();
	test_cs();
	test_score();
	test_bounds();
	test_matchline();
	test_hold();
	test_mode();
	printf("blueprint core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
