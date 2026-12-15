/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_blueprint_bots.c - pins vg_BP_BotAnswer (bg_vg_blueprint.c),
 * the mode's answers to Omni-bot's five state questions (concept 2.10).
 * Why it is a pure function: the stock goal scripts read these answers
 * every second and a wrong one shows only as a bot that stands still or
 * runs in circles on the rig; here every branch is pinned with plain
 * numbers. The glue (g_vg_mode_blueprint_bots.c) only measures the
 * numbers and translates the answer into Omni-bot's enums.
 *
 * What the stock scripts do with each answer (read in the ET:L
 * Omni-bot package, et/scripts/goals/): goal_flag walks to a FLAG while
 * CanGrabItem, then to a CAPPOINT while IsCarryingFlag; goal_build holds
 * the pliers while GetConstructableState != 0 (so "nothing to build" in
 * the own site must be 0, never -1); goal_plant plants while
 * GetDestroyableState > 0; a checkpoint is skipped by its controlling
 * team.
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_blueprint.h"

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

/** An Axis bot during a race, empty-handed, outside the Foundry; the
 * target is the own (Axis) site at level 2 of 5 with nothing banked. */
static vg_bp_botq_t base(void)
{
	vg_bp_botq_t q;

	memset(&q, 0, sizeof(q));
	q.racing       = 1;
	q.botTeam      = VG_BP_TEAM_AXIS;
	q.carried      = 0;
	q.carry        = 3;
	q.botInFoundry = 0;
	q.fOwner       = VG_BP_TEAM_AXIS;
	q.fStock       = 4;
	q.target       = VG_BP_BT_SITE;
	q.targetTeam   = VG_BP_TEAM_AXIS;
	q.canBuild     = 0;
	q.level        = 2;
	q.prog         = 0;
	q.powering     = 0;
	q.shielded     = 0;
	q.floor        = 0;
	q.chargeOk     = 1;
	q.canSabotage  = 1;
	return q;
}

/* 1. HASFLAG: carrying sends the bot home, except while it still loads
 *    in its own Foundry (stock left, room left). */
static void test_hasflag(void)
{
	vg_bp_botq_t q = base();

	check(vg_BP_BotAnswer(VG_BP_BQ_HASFLAG, &q) == 0, "hasflag: empty-handed = no");
	q.carried = 1;
	check(vg_BP_BotAnswer(VG_BP_BQ_HASFLAG, &q) == 1, "hasflag: carrying outside the Foundry = deliver");
	q.botInFoundry = 1;
	check(vg_BP_BotAnswer(VG_BP_BQ_HASFLAG, &q) == 0, "hasflag: loading in the own Foundry = stay");
	q.fStock = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_HASFLAG, &q) == 1, "hasflag: own Foundry empty = deliver");
	q.fStock  = 4;
	q.carried = 3;
	check(vg_BP_BotAnswer(VG_BP_BQ_HASFLAG, &q) == 1, "hasflag: full in the own Foundry = deliver");
	q.carried = 1;
	q.fOwner  = VG_BP_TEAM_ALLIES;
	check(vg_BP_BotAnswer(VG_BP_BQ_HASFLAG, &q) == 1, "hasflag: in the enemy Foundry (pile loot) = deliver");
	q.fOwner = VG_BP_TEAM_NONE;
	check(vg_BP_BotAnswer(VG_BP_BQ_HASFLAG, &q) == 1, "hasflag: in a neutral Foundry = deliver");
	q.racing = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_HASFLAG, &q) == 0, "hasflag: no race = no");
}

/* 2. CANGRAB: the Foundry for its owner with stock and room; a pile of
 *    either team with room; nothing else. */
static void test_cangrab(void)
{
	vg_bp_botq_t q = base();

	q.target = VG_BP_BT_FOUNDRY;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 1, "cangrab: own Foundry with stock");
	q.fStock = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 0, "cangrab: own Foundry empty");
	q.fStock = 4;
	q.fOwner = VG_BP_TEAM_ALLIES;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 1, "cangrab: enemy Foundry = go capture");
	q.fStock = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 1, "cangrab: enemy Foundry without stock = still capture");
	q.fStock = 4;
	q.fOwner = VG_BP_TEAM_NONE;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 1, "cangrab: neutral Foundry = go capture");
	q.carried = 3;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 0, "cangrab: hands full = deliver first, no capture");
	q.carried = 0;
	q.fOwner  = VG_BP_TEAM_AXIS;
	q.carried = 3;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 0, "cangrab: own Foundry, hands full");
	q.carried = 2;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 1, "cangrab: own Foundry, one more fits");
	q.botTeam = VG_BP_TEAM_NONE;
	q.fOwner  = VG_BP_TEAM_NONE;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 0, "cangrab: no team = no (neither owner nor capturer)");

	q         = base();
	q.target  = VG_BP_BT_PILE;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 1, "cangrab: pile with room");
	q.fOwner = VG_BP_TEAM_ALLIES;
	q.fStock = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 1, "cangrab: pile ignores the Foundry");
	q.carried = 3;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 0, "cangrab: pile, hands full");

	q = base();
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 0, "cangrab: a site is nothing to grab");
	q.target = VG_BP_BT_NONE;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 0, "cangrab: not ours = no");
	q        = base();
	q.target = VG_BP_BT_FOUNDRY;
	q.racing = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_CANGRAB, &q) == 0, "cangrab: no race = no");
}

/* 3. CONSTRUCT: 1 when the next stage or the power-on can be built now
 *    (canBuild, charge, no power-up), 0 = nothing to build (never -1 for
 *    the own site), -1 otherwise. */
static void test_construct(void)
{
	vg_bp_botq_t q = base();

	check(vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q) == 0, "construct: cannot build (bank) = built");
	q.canBuild = 1;
	check(vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q) == 1, "construct: can build = unbuilt");
	q.chargeOk = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q) == 0, "construct: charge empty = built (no 10 s hold)");
	q.chargeOk = 1;
	q.powering = 1;
	check(vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q) == 0, "construct: power-up running = built");
	q.powering = 0;
	q.racing   = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q) == 0, "construct: no race, own site = built, not invalid");
	q.racing     = 1;
	q.targetTeam = VG_BP_TEAM_ALLIES;
	check(vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q) == -1, "construct: enemy site = invalid");
	q.targetTeam = VG_BP_TEAM_AXIS;
	q.target     = VG_BP_BT_FOUNDRY;
	check(vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q) == -1, "construct: the Foundry = invalid");
	q.target = VG_BP_BT_PILE;
	check(vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q) == -1, "construct: a pile = invalid");
	q.target = VG_BP_BT_NONE;
	check(vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q) == -1, "construct: not ours = invalid");
	q.target  = VG_BP_BT_SITE;
	q.botTeam = VG_BP_TEAM_NONE;
	check(vg_BP_BotAnswer(VG_BP_BQ_CONSTRUCT, &q) == -1, "construct: no team = invalid");
}

/* 4. DESTROY: an enemy site with a tool, worth it (above the floor,
 *    work in progress or a power-up) and not shielded. */
static void test_destroy(void)
{
	vg_bp_botq_t q = base();

	q.targetTeam = VG_BP_TEAM_ALLIES;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 1, "destroy: level above the floor");
	q.shielded = 1;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 0, "destroy: shielded = no");
	q.shielded    = 0;
	q.canSabotage = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 0, "destroy: no tool = no");
	q.canSabotage = 1;
	q.level       = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 0, "destroy: level 0, no work = no (refused EMPTY)");
	q.prog = 1;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 1, "destroy: work in progress = yes");
	q.prog  = 0;
	q.level = 3;
	q.floor = 3;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 0, "destroy: at the floor, no work = no");
	q.powering  = 1;
	q.powerLeft = 30000;   /* countdown just began */
	q.fuse      = 0;       /* satchel */
	q.travel    = 5000;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 1, "destroy: power-up at the floor = yes");
	q.level = 4;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 1, "destroy: power-up above the floor = yes");
	/* Phase 3: a charge that goes off after the countdown is useless. */
	q.fuse = 30000;        /* stock dynamite */
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 0, "destroy: stock dynamite vs stock countdown = no");
	q.fuse   = 10000;      /* short fun-mode fuse, close by */
	q.travel = 2000;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 1, "destroy: short fuse in time = yes");
	q.fuse   = 0;
	q.travel = 27000;      /* satchel, but too far for the rest */
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 0, "destroy: satchel too far = no");
	q.powering  = 0;       /* no power-up: no deadline, the stage counts */
	q.fuse      = 30000;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 1, "destroy: dynamite without a power-up = yes (level above floor)");
	q.fuse      = 0;
	q.travel    = 0;
	q.powerLeft = 0;
	q.powering = 0;
	q.floor    = 0;
	q.racing   = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 0, "destroy: no race = no");
	q.racing     = 1;
	q.targetTeam = VG_BP_TEAM_AXIS;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 0, "destroy: own site = no");
	q.targetTeam = VG_BP_TEAM_ALLIES;
	q.target     = VG_BP_BT_FOUNDRY;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 0, "destroy: the Foundry = no");
	q.target  = VG_BP_BT_SITE;
	q.botTeam = VG_BP_TEAM_NONE;
	check(vg_BP_BotAnswer(VG_BP_BQ_DESTROY, &q) == 0, "destroy: no team = no");
}

/* 5. CTRLTEAM: the Foundry's owner (bots of the owner skip the
 *    checkpoint), a site's team, nobody for anything else. */
static void test_ctrlteam(void)
{
	vg_bp_botq_t q = base();

	q.target = VG_BP_BT_FOUNDRY;
	check(vg_BP_BotAnswer(VG_BP_BQ_CTRLTEAM, &q) == VG_BP_TEAM_AXIS, "ctrlteam: Foundry owner");
	q.fOwner = VG_BP_TEAM_NONE;
	check(vg_BP_BotAnswer(VG_BP_BQ_CTRLTEAM, &q) == VG_BP_TEAM_NONE, "ctrlteam: neutral Foundry");
	q.fOwner = VG_BP_TEAM_ALLIES;
	q.racing = 0;
	check(vg_BP_BotAnswer(VG_BP_BQ_CTRLTEAM, &q) == VG_BP_TEAM_ALLIES, "ctrlteam: owner also outside a race");
	q.target     = VG_BP_BT_SITE;
	q.targetTeam = VG_BP_TEAM_ALLIES;
	check(vg_BP_BotAnswer(VG_BP_BQ_CTRLTEAM, &q) == VG_BP_TEAM_ALLIES, "ctrlteam: a site's team");
	q.target = VG_BP_BT_PILE;
	check(vg_BP_BotAnswer(VG_BP_BQ_CTRLTEAM, &q) == VG_BP_TEAM_NONE, "ctrlteam: a pile = nobody");
}

/* 6. Phase 2 camp goals during a power-up. */
static void test_camp(void)
{
	int raid = -1, team = -1, num = -1, k, raids = 0, holds = 0, strikes = 0;

	check(vg_BP_BotCampWanted(VG_BP_PH_ACTIVE, 1) == 1, "camp: race + power-up");
	check(vg_BP_BotCampWanted(VG_BP_PH_OVERTIME, 1) == 1, "camp: overtime + power-up");
	check(vg_BP_BotCampWanted(VG_BP_PH_ACTIVE, 0) == 0, "camp: no power-up");
	check(vg_BP_BotCampWanted(VG_BP_PH_PREP, 1) == 0, "camp: prep");
	check(vg_BP_BotCampWanted(VG_BP_PH_END, 1) == 0, "camp: end banner");

	check(vg_BP_BotCampSlot(VG_BP_SIDE_AXIS, 0, &raid, &team, &num) == 1 && raid == 1 && team == VG_BP_TEAM_ALLIES && num == 1,
	      "camp: axis slot 0 = allied raid 1");
	check(vg_BP_BotCampSlot(VG_BP_SIDE_AXIS, VG_BP_BOT_RAID_SLOTS, &raid, &team, &num) == 1 && raid == 0 && team == VG_BP_TEAM_AXIS && num == 1,
	      "camp: first hold slot = axis hold 1");
	check(vg_BP_BotCampSlot(VG_BP_SIDE_ALLIES, VG_BP_BOT_RAID_SLOTS + VG_BP_BOT_HOLD_SLOTS - 1, &raid, &team, &num) == 1
	      && raid == VG_BP_CAMP_HOLD && team == VG_BP_TEAM_ALLIES && num == VG_BP_BOT_HOLD_SLOTS, "camp: last allied hold slot = allied hold N");
	check(vg_BP_BotCampSlot(VG_BP_SIDE_ALLIES, VG_BP_BOT_CAMP_SLOTS - 1, &raid, &team, &num) == 1 && raid == VG_BP_CAMP_STRIKE
	      && team == VG_BP_TEAM_AXIS && num == VG_BP_BOT_STRIKE_SLOTS, "camp: last allied slot = axis strike (phase 3)");
	for (k = 0; k < VG_BP_BOT_CAMP_SLOTS; k++)
	{
		if (vg_BP_BotCampSlot(VG_BP_SIDE_ALLIES, k, &raid, &team, &num))
		{
			raids   += raid == VG_BP_CAMP_RAID && team == VG_BP_TEAM_AXIS;
			holds   += raid == VG_BP_CAMP_HOLD && team == VG_BP_TEAM_ALLIES;
			strikes += raid == VG_BP_CAMP_STRIKE && team == VG_BP_TEAM_AXIS;
		}
	}
	check(raids == VG_BP_BOT_RAID_SLOTS && holds == VG_BP_BOT_HOLD_SLOTS && strikes == VG_BP_BOT_STRIKE_SLOTS, "camp: slot counts per role");
	check(VG_BP_BOT_CAMP_SLOTS <= 30, "camp: slots fit the given bitmask");
	raid = 7;
	check(vg_BP_BotCampSlot(VG_BP_SIDE_AXIS, VG_BP_BOT_CAMP_SLOTS, &raid, &team, &num) == 0 && raid == 7, "camp: k past the end");
	check(vg_BP_BotCampSlot(VG_BP_SIDE_AXIS, -1, &raid, &team, &num) == 0, "camp: negative k");
	check(vg_BP_BotCampSlot(2, 0, &raid, &team, &num) == 0, "camp: bad side");
	check(vg_BP_BotCampSlot(VG_BP_SIDE_AXIS, 0, NULL, &team, &num) == 0, "camp: NULL out");
}

/* 6b. The defender cap: the hold slots together take half of the
 * team's bots (rounded down), at least VG_BP_BOT_DEFEND_MIN. */
static int hold_sum(int teamBots)
{
	int h, sum = 0;

	for (h = 0; h < VG_BP_BOT_HOLD_SLOTS; h++)
	{
		sum += vg_BP_BotHoldUsers(teamBots, h);
	}
	return sum;
}

static void test_defendcap(void)
{
	int n, ok = 1;

	check(vg_BP_BotDefendCap(0) == VG_BP_BOT_DEFEND_MIN, "cap: no bots = minimum");
	check(vg_BP_BotDefendCap(-3) == VG_BP_BOT_DEFEND_MIN, "cap: negative count = minimum");
	check(vg_BP_BotDefendCap(3) == 2, "cap: 3 bots -> 2 (minimum)");
	check(vg_BP_BotDefendCap(5) == 2, "cap: 5 bots -> 2 (rounded down)");
	check(vg_BP_BotDefendCap(6) == 3, "cap: 6 bots -> 3 (coordinator's example)");
	check(vg_BP_BotDefendCap(7) == 3, "cap: 7 bots -> 3");
	check(vg_BP_BotDefendCap(12) == 6, "cap: 12 bots -> 6");
	check(vg_BP_BotDefendCap(32) == 16, "cap: 32 bots -> 16");

	/* Spread over the slots: the remainder to the first slots, a
	 * slot with 0 is not given. */
	check(vg_BP_BotHoldUsers(4, 0) == 1 && vg_BP_BotHoldUsers(4, 1) == 1 && vg_BP_BotHoldUsers(4, 2) == 0, "hold: cap 2 = 1,1,0");
	check(vg_BP_BotHoldUsers(6, 0) == 1 && vg_BP_BotHoldUsers(6, 1) == 1 && vg_BP_BotHoldUsers(6, 2) == 1, "hold: cap 3 = 1,1,1");
	check(vg_BP_BotHoldUsers(8, 0) == 2 && vg_BP_BotHoldUsers(8, 1) == 1 && vg_BP_BotHoldUsers(8, 2) == 1, "hold: cap 4 = 2,1,1");
	check(vg_BP_BotHoldUsers(10, 0) == 2 && vg_BP_BotHoldUsers(10, 1) == 2 && vg_BP_BotHoldUsers(10, 2) == 1, "hold: cap 5 = 2,2,1");
	check(vg_BP_BotHoldUsers(12, 0) == 2 && vg_BP_BotHoldUsers(12, 1) == 2 && vg_BP_BotHoldUsers(12, 2) == 2, "hold: cap 6 = 2,2,2");
	/* The slots always add up to the cap, and a slot never takes 2
	 * more than another (an even spread). */
	for (n = -1; n <= 64; n++)
	{
		const int a = vg_BP_BotHoldUsers(n, 0), c = vg_BP_BotHoldUsers(n, VG_BP_BOT_HOLD_SLOTS - 1);

		if (hold_sum(n) != vg_BP_BotDefendCap(n) || a - c > 1 || a < c)
		{
			ok = 0;
		}
	}
	check(ok, "hold: sum = cap and even spread for -1 .. 64 bots");
	check(vg_BP_BotHoldUsers(6, -1) == 0 && vg_BP_BotHoldUsers(6, VG_BP_BOT_HOLD_SLOTS) == 0, "hold: bad slot = 0");
}

/* 6c. Phase 3: does a charge still beat the countdown? */
static void test_intime(void)
{
	check(vg_BP_BotTravelMs(0) == 0 && vg_BP_BotTravelMs(-5) == 0, "travel: none");
	check(vg_BP_BotTravelMs(VG_BP_BOT_RUN_UPS) == 1000, "travel: one second of running");
	check(vg_BP_BotTravelMs(3000) == 3000 * 1000 / VG_BP_BOT_RUN_UPS, "travel: 3000 units");
	check(vg_BP_BotTravelMs(2147483647) > 0, "travel: huge distance does not overflow");

	check(vg_BP_BotChargeInTime(0, 30000, 99999) == 1, "intime: nothing powers = no deadline");
	check(vg_BP_BotChargeInTime(30000, 30000, 0) == 0, "intime: stock dynamite never beats the stock countdown");
	check(vg_BP_BotChargeInTime(30000, 0, 0) == 1, "intime: satchel on the spot");
	check(vg_BP_BotChargeInTime(30000, 0, 30000 - VG_BP_BOT_ARM_MS - 1) == 1, "intime: satchel just in time");
	check(vg_BP_BotChargeInTime(30000, 0, 30000 - VG_BP_BOT_ARM_MS) == 0, "intime: satchel just too late");
	check(vg_BP_BotChargeInTime(30000, 20000, 30000 - 20000 - VG_BP_BOT_ARM_MS) == 0
	      && vg_BP_BotChargeInTime(30000, 20000, 30000 - 20000 - VG_BP_BOT_ARM_MS - 1) == 1, "intime: short fuse, the arm time counts");
	check(vg_BP_BotChargeInTime(30000, 20000, 5000) == 1, "intime: short fuse close by");
	check(vg_BP_BotChargeInTime(30000, -5, -5) == 1, "intime: negative inputs count as 0");
	check(vg_BP_BotChargeInTime(2147483647, 2147483646, 2147483647) == 0, "intime: huge inputs do not overflow");
	check(vg_BP_BotChargeInTime(5000, 0, 0) == 1 && vg_BP_BotChargeInTime(VG_BP_BOT_ARM_MS, 0, 0) == 0,
	      "intime: the last seconds are too short to arm");
}

/* 6d. The explosives a PLANT goal takes (rig PR #38 run C: the covert
 *     op never used the strike goal, it had no ExplosiveType). */
static void test_plantxplo(void)
{
	check(vg_BP_BotPlantAccepts(0, 1) == 0, "xplo: no type given = dynamite only, a covert op is refused (the bug)");
	check(vg_BP_BotPlantAccepts(0, 0) == 1, "xplo: no type given, an engineer may");
	check(vg_BP_BotPlantAccepts(VG_BP_BOT_PLANT_XPLO, 1) == 1, "xplo: the mode's goals take the satchel");
	check(vg_BP_BotPlantAccepts(VG_BP_BOT_PLANT_XPLO, 0) == 1, "xplo: the mode's goals take dynamite");
	check(vg_BP_BotPlantAccepts(VG_BP_BOT_XPLO_SATCHEL, 0) == 0, "xplo: a satchel-only goal refuses an engineer");
	check(VG_BP_BOT_XPLO_DYNAMITE == 1 && VG_BP_BOT_XPLO_SATCHEL == 2, "xplo: the script's bit values (1<<0, 1<<1)");
}

/* 7. Bad input. */
static void test_bad(void)
{
	vg_bp_botq_t q = base();

	check(vg_BP_BotAnswer(VG_BP_BQ_HASFLAG, NULL) == -1, "bad: NULL");
	check(vg_BP_BotAnswer(0, &q) == -1, "bad: question 0");
	check(vg_BP_BotAnswer(6, &q) == -1, "bad: question 6");
	check(vg_BP_BotAnswer(-1, &q) == -1, "bad: question -1");
	check(strncmp(VG_BP_BOT_TAG_PREFIX, "vgbp_", 5) == 0 && strlen(VG_BP_BOT_TAG_PREFIX) == 5, "tag prefix");
}

int main(void)
{
	test_hasflag();
	test_cangrab();
	test_construct();
	test_destroy();
	test_ctrlteam();
	test_camp();
	test_defendcap();
	test_intime();
	test_plantxplo();
	test_bad();
	printf("blueprint bots: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
