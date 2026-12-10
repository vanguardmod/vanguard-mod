/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_cup.c — pins the cup tools' rules (src/game/bg_vg_cup.c,
 * v0.24.0): map veto state machine and knife round decisions. Why each
 * rule exists: bg_vg_cup.h.
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_cup.h"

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
		printf("FAIL %s\n", what);
	}
}

/** The step string of a format as a C string ("" on error). */
static const char *steps(const char *fmt, int maps)
{
	static char buf[VG_VETO_MAX_MAPS + 1];
	int         n = vg_Veto_Steps(fmt, maps, buf, VG_VETO_MAX_MAPS);

	if (n < 0)
	{
		buf[0] = '\0';
		return buf;
	}
	buf[n] = '\0';
	return buf;
}

#define POOL7 "adlernest braundorf_b4 frostbite radar supply sw_goldrush_te et_ice"

static void test_formats(void)
{
	char s[VG_VETO_MAX_MAPS];

	check(!strcmp(steps("bo1", 7), "bbbbbb"), "bo1 of 7: six bans");
	check(!strcmp(steps("bo3", 7), "bbppbb"), "bo3 of 7: ban ban pick pick ban ban");
	check(!strcmp(steps("bo5", 7), "bbpppp"), "bo5 of 7: two bans, four picks");
	check(!strcmp(steps("bo3", 5), "bbpp"), "bo3 of 5");
	check(!strcmp(steps("bo3", 4), "bpp"), "bo3 of 4: only one ban");
	check(!strcmp(steps("bo3", 3), "pp"), "bo3 of 3: picks only");
	check(!strcmp(steps("BO1", 2), "b"), "format is case-insensitive, two-map bo1");
	check(vg_Veto_Steps("bo3", 2, s, VG_VETO_MAX_MAPS) == VG_VETO_ERR_FEW, "bo3 needs three maps");
	check(vg_Veto_Steps("bo2", 7, s, VG_VETO_MAX_MAPS) == VG_VETO_ERR_FORMAT, "even bo refused (no decider)");
	check(vg_Veto_Steps("bo1", 1, s, VG_VETO_MAX_MAPS) == VG_VETO_ERR_FEW, "one map is no veto");
	check(vg_Veto_Steps("bestof3", 7, s, VG_VETO_MAX_MAPS) == VG_VETO_ERR_FORMAT, "unknown word");
	/* explicit sequences */
	check(!strcmp(steps("bbppbb", 7), "bbppbb"), "explicit sequence");
	check(!strcmp(steps("b-b-P-p, b b", 7), "bbppbb"), "separators and upper case in a sequence");
	check(vg_Veto_Steps("bbpp", 7, s, VG_VETO_MAX_MAPS) == VG_VETO_ERR_FORMAT, "sequence too short: several maps left");
	check(vg_Veto_Steps("bbbbbbbb", 7, s, VG_VETO_MAX_MAPS) == VG_VETO_ERR_FEW, "sequence too long");
	check(vg_Veto_Steps("bxb", 4, s, VG_VETO_MAX_MAPS) == VG_VETO_ERR_FORMAT, "bad letter");
	check(vg_Veto_Steps("", 4, s, VG_VETO_MAX_MAPS) == VG_VETO_ERR_FORMAT, "empty format");
}

static void test_pool(void)
{
	vg_veto_t v;

	check(vg_Veto_Init(&v, POOL7, "bo1", VG_CUP_AXIS) == VG_VETO_OK && v.numMaps == 7, "seven maps");
	check(vg_Veto_Init(&v, "radar, radar RADAR supply", "bo1", VG_CUP_AXIS) == VG_VETO_OK && v.numMaps == 2,
	      "duplicates dropped, commas allowed");
	check(vg_Veto_Init(&v, "radar", "bo1", VG_CUP_AXIS) == VG_VETO_ERR_POOL && v.numMaps == 0, "one map refused");
	check(vg_Veto_Init(&v, "", "bo1", VG_CUP_AXIS) == VG_VETO_ERR_POOL, "empty pool refused");
	check(vg_Veto_Init(&v, "radar sup;ply", "bo1", VG_CUP_AXIS) == VG_VETO_ERR_POOL, "';' in a name refused (nextmap injection)");
	check(vg_Veto_Init(&v, "radar sup\"ply", "bo1", VG_CUP_AXIS) == VG_VETO_ERR_POOL, "quote in a name refused");
	check(vg_Veto_Init(&v, "a b c d e f g h i j k l m n o p q", "bo1", VG_CUP_AXIS) == VG_VETO_ERR_POOL, "17 maps refused");
	check(vg_Veto_Init(&v, "a b c d e f g h i j k l m n o p", "bo1", VG_CUP_AXIS) == VG_VETO_OK && v.numSteps == 15, "16 maps ok");
	check(vg_Veto_Init(&v, "abcdefghijabcdefghijabcdefghij12 radar", "bo1", VG_CUP_AXIS) == VG_VETO_ERR_POOL, "32-char name refused");
	check(vg_Veto_Init(&v, "radar supply", "bo3", VG_CUP_AXIS) == VG_VETO_ERR_FEW, "bo3 on two maps refused");
	check(vg_Veto_Init(&v, "radar supply", "xyz", VG_CUP_AXIS) == VG_VETO_ERR_FORMAT, "bad format refused");
	check(vg_Veto_Init(&v, "radar supply", "bo1", 7) == VG_VETO_OK && v.firstTeam == VG_CUP_AXIS, "bad first team -> Axis");
}

static void test_bo3_flow(void)
{
	vg_veto_t v;
	char      res[256];

	vg_Veto_Init(&v, POOL7, "bo3", VG_CUP_ALLIES);
	check(v.maxMaps == 3, "bo3 plays three maps");
	check(vg_Veto_Team(&v) == VG_CUP_ALLIES && vg_Veto_Action(&v) == VG_VETO_BAN, "Allies ban first");
	check(vg_Veto_Act(&v, VG_CUP_AXIS, 0) == VG_VETO_ERR_TURN, "Axis may not act on Allies' turn");
	check(vg_Veto_Act(&v, VG_CUP_ALLIES, 99) == VG_VETO_ERR_RANGE, "bad index");
	check(vg_Veto_Act(&v, VG_CUP_ALLIES, vg_Veto_Find(&v, "radar")) == VG_VETO_OK, "Allies ban radar");
	check(v.status[3] == VG_VETO_BANNED && v.by[3] == VG_CUP_ALLIES && v.order[3] == 1, "radar banned by Allies, step 1");
	check(vg_Veto_Team(&v) == VG_CUP_AXIS, "then Axis");
	check(vg_Veto_Act(&v, VG_CUP_AXIS, 3) == VG_VETO_ERR_TAKEN, "radar taken");
	check(vg_Veto_Act(&v, VG_CUP_AXIS, vg_Veto_Find(&v, "ice")) == VG_VETO_OK, "Axis ban et_ice by part of the name");
	check(vg_Veto_Action(&v) == VG_VETO_PICK && vg_Veto_Team(&v) == VG_CUP_ALLIES, "Allies pick");
	check(vg_Veto_Act(&v, VG_CUP_ALLIES, vg_Veto_Find(&v, "supply")) == VG_VETO_OK, "Allies pick supply");
	check(vg_Veto_Act(&v, VG_CUP_AXIS, vg_Veto_Find(&v, "adlernest")) == VG_VETO_OK, "Axis pick adlernest");
	check(vg_Veto_Result(&v, res, sizeof(res)) == 0 && !res[0], "no result before the end");
	check(vg_Veto_Act(&v, VG_CUP_ALLIES, vg_Veto_Find(&v, "frost")) == VG_VETO_OK, "Allies ban frostbite");
	check(!vg_Veto_Done(&v) && vg_Veto_FreeCount(&v) == 2, "two maps left");
	check(vg_Veto_Act(&v, VG_CUP_AXIS, vg_Veto_Find(&v, "braundorf_b4")) == VG_VETO_OK, "Axis ban braundorf");
	check(vg_Veto_Done(&v) && vg_Veto_Team(&v) == 0 && vg_Veto_Action(&v) == 0, "veto done");
	check(v.status[5] == VG_VETO_DECIDER && v.order[5] == 7, "goldrush is the decider");
	check(vg_Veto_Act(&v, VG_CUP_ALLIES, 5) == VG_VETO_ERR_DONE, "no act after the end");
	check(vg_Veto_Result(&v, res, sizeof(res)) == 3 && !strcmp(res, "supply adlernest sw_goldrush_te"),
	      "result: picks in order, decider last");
	/* a too small buffer is cut, never overrun */
	check(vg_Veto_Result(&v, res, 8) == 3 && strlen(res) == 7, "result cut to the buffer");
}

static void test_bo1_auto(void)
{
	vg_veto_t v;
	char      res[64];
	int       guard = 0;

	vg_Veto_Init(&v, POOL7, "bo1", VG_CUP_AXIS);
	/* timeouts all the way: every step takes a free map */
	while (!vg_Veto_Done(&v) && guard++ < 20)
	{
		int idx = vg_Veto_AutoIndex(&v, 12345 + guard);

		check(idx >= 0 && v.status[idx] == VG_VETO_FREE, "auto index is free");
		check(vg_Veto_Act(&v, vg_Veto_Team(&v), idx) == VG_VETO_OK, "auto act");
	}
	check(vg_Veto_Done(&v) && guard == 6, "bo1 of 7 ends after six steps");
	check(vg_Veto_AutoIndex(&v, 1) == -1, "no auto index after the end");
	check(vg_Veto_Result(&v, res, sizeof(res)) == 1, "bo1 result: one map");
	check(vg_Veto_AutoIndex(&v, -5) == -1, "negative random after the end");
	vg_Veto_Init(&v, "radar supply goldrush", "bo1", VG_CUP_AXIS);
	check(vg_Veto_AutoIndex(&v, 0) == 0 && vg_Veto_AutoIndex(&v, 4) == 1 && vg_Veto_AutoIndex(&v, -2) == 2,
	      "auto index = rnd mod free, in pool order");
}

static void test_find(void)
{
	vg_veto_t v;

	vg_Veto_Init(&v, "supplydepot2 etl_supply_v6 radar Goldrush sw_goldrush_te", "bo1", VG_CUP_AXIS);
	check(vg_Veto_Find(&v, "RADAR") == 2, "exact, case-insensitive");
	check(vg_Veto_Find(&v, "goldrush") == 3, "exact wins over part");
	check(vg_Veto_Find(&v, "supply") == VG_VETO_ERR_AMBIG, "two maps contain 'supply'");
	check(vg_Veto_Find(&v, "nomap") == VG_VETO_ERR_NONE, "no match");
	check(vg_Veto_Find(&v, "") == VG_VETO_ERR_NONE, "empty text");
	vg_Veto_Act(&v, VG_CUP_AXIS, 0);
	check(vg_Veto_Find(&v, "supply") == 1, "the only FREE match wins after the other was banned");
	check(vg_Veto_Find(&v, "depot") == 0, "a taken map is still found (so the caller can say why)");
}

static void test_pack(void)
{
	vg_veto_t v, w;
	char      buf[VG_VETO_PACK_MAX], buf2[VG_VETO_PACK_MAX];

	vg_Veto_Init(&v, POOL7, "bo3", VG_CUP_ALLIES);
	vg_Veto_Act(&v, VG_CUP_ALLIES, 3);
	vg_Veto_Act(&v, VG_CUP_AXIS, 6);
	vg_Veto_Act(&v, VG_CUP_ALLIES, 4);
	check(vg_Veto_Pack(&v, buf, sizeof(buf)) == 1, "pack");
	check(!strcmp(buf, "2|3|3|bbppbb|adlernest:0:0:0,braundorf_b4:0:0:0,frostbite:0:0:0,radar:1:2:1,supply:2:2:3,sw_goldrush_te:0:0:0,et_ice:1:1:2"),
	      "packed form");
	check(vg_Veto_Unpack(buf, &w) == 1, "unpack");
	vg_Veto_Pack(&w, buf2, sizeof(buf2));
	check(!strcmp(buf, buf2), "pack -> unpack -> pack is stable");
	check(vg_Veto_Team(&w) == VG_CUP_AXIS && vg_Veto_Action(&w) == VG_VETO_PICK, "unpacked veto continues");
	check(vg_Veto_Act(&w, VG_CUP_AXIS, 0) == VG_VETO_OK, "and can be acted on");
	/* finished veto round trip */
	while (!vg_Veto_Done(&w))
	{
		vg_Veto_Act(&w, vg_Veto_Team(&w), vg_Veto_AutoIndex(&w, 0));
	}
	vg_Veto_Pack(&w, buf, sizeof(buf));
	check(vg_Veto_Unpack(buf, &v) == 1 && vg_Veto_Done(&v), "finished veto round trip");
	/* empty / broken input */
	check(vg_Veto_Unpack("", &v) == 0 && v.numMaps == 0, "empty string = no veto");
	check(vg_Veto_Unpack("1|0|1|b|radar:0:0:0", &v) == 0, "one map refused");
	check(vg_Veto_Unpack("3|0|1|b|radar:0:0:0,supply:0:0:0", &v) == 0, "bad first team");
	check(vg_Veto_Unpack("1|1|1|b|radar:1:2:1,supply:3:0:2", &v) == 0, "step taken by the wrong team");
	check(vg_Veto_Unpack("1|1|1|b|radar:1:1:1,supply:3:0:2", &v) == 1, "the same, consistent");
	check(vg_Veto_Unpack("1|1|1|b|radar:2:1:1,supply:3:0:2", &v) == 0, "a pick on a ban step");
	check(vg_Veto_Unpack("1|1|1|b|radar:1:1:1,supply:0:0:0", &v) == 0, "done without a decider");
	check(vg_Veto_Unpack("1|0|1|b|radar:0:0:0,supply:3:0:2", &v) == 0, "decider while still running");
	check(vg_Veto_Unpack("1|0|2|b|radar:0:0:0,supply:0:0:0", &v) == 0, "maxMaps does not match the picks");
	check(vg_Veto_Unpack("1|0|1|bb|radar:0:0:0,supply:0:0:0", &v) == 0, "steps do not leave one map");
	check(vg_Veto_Unpack("1|0|1|b|rad;ar:0:0:0,supply:0:0:0", &v) == 0, "bad map character");
	check(vg_Veto_Unpack("1|0|1|b|radar:0:0:0,supply:0:0:0,", &v) == 0, "trailing comma");
	check(vg_Veto_Unpack("1|0|1|b|radar:0:0", &v) == 0, "cut string");
	/* too small output: empty, reported */
	vg_Veto_Init(&v, POOL7, "bo1", VG_CUP_AXIS);
	check(vg_Veto_Pack(&v, buf, 20) == 0 && buf[0] == '\0', "cut pack reported and emptied");
}

static void test_series(void)
{
	char m[VG_VETO_MAP_LEN];

	check(vg_Veto_SeriesCount("supply adlernest sw_goldrush_te") == 3, "series count");
	check(vg_Veto_SeriesCount("  supply   adlernest ") == 2, "extra spaces");
	check(vg_Veto_SeriesCount("") == 0 && vg_Veto_SeriesCount(NULL) == 0, "empty series");
	check(vg_Veto_SeriesMap("supply adlernest sw_goldrush_te", 1, m, sizeof(m)) && !strcmp(m, "adlernest"), "second map");
	check(vg_Veto_SeriesMap("supply adlernest sw_goldrush_te", 2, m, sizeof(m)) && !strcmp(m, "sw_goldrush_te"), "last map");
	check(!vg_Veto_SeriesMap("supply adlernest", 2, m, sizeof(m)) && !m[0], "past the end");
	check(vg_Veto_SeriesFind("supply adlernest sw_goldrush_te", "ADLERNEST") == 1, "find, case-insensitive");
	check(vg_Veto_SeriesFind("supply adlernest", "radar") == -1, "not in the series");
	check(vg_Veto_SeriesFind("supply adlernest", "supp") == -1, "no part match for the series");
}

static void test_knife(void)
{
	/* winner */
	check(vg_Knife_Winner(2, 0, 100, 0, 0) == VG_CUP_AXIS, "Allies wiped out");
	check(vg_Knife_Winner(0, 1, 0, 5, 0) == VG_CUP_ALLIES, "Axis wiped out");
	check(vg_Knife_Winner(3, 2, 10, 500, 0) == VG_CUP_AXIS, "time up: more players standing wins");
	check(vg_Knife_Winner(2, 2, 150, 151, 1) == VG_CUP_ALLIES, "equal numbers: more health wins");
	check(vg_Knife_Winner(0, 0, 0, 0, 1) == VG_CUP_AXIS && vg_Knife_Winner(0, 0, 0, 0, 2) == VG_CUP_ALLIES,
	      "full tie: coin");
	check(vg_Knife_Winner(0, 0, 0, 0, -3) == VG_CUP_AXIS, "negative coin");
	/* side words */
	check(vg_Knife_ParseSide("Stay") == VG_SIDE_STAY && vg_Knife_ParseSide("keep") == VG_SIDE_STAY, "stay");
	check(vg_Knife_ParseSide("SWAP") == VG_SIDE_SWAP && vg_Knife_ParseSide("switch") == VG_SIDE_SWAP, "swap");
	check(vg_Knife_ParseSide("defense") == VG_SIDE_DEFENCE && vg_Knife_ParseSide("defence") == VG_SIDE_DEFENCE, "defence spellings");
	check(vg_Knife_ParseSide("attack") == VG_SIDE_ATTACK && vg_Knife_ParseSide("offense") == VG_SIDE_ATTACK, "attack");
	check(vg_Knife_ParseSide("axis") == VG_SIDE_AXIS && vg_Knife_ParseSide("allies") == VG_SIDE_ALLIES, "teams");
	check(vg_Knife_ParseSide("left") == VG_SIDE_INVALID && vg_Knife_ParseSide(NULL) == VG_SIDE_INVALID
	      && vg_Knife_ParseSide("") == VG_SIDE_INVALID, "invalid words");
	check(!strcmp(vg_Knife_SideName(VG_SIDE_DEFENCE), "defence") && !strcmp(vg_Knife_SideName(99), "stay"), "names");
	/* swap decision */
	check(vg_Knife_NeedSwap(VG_SIDE_STAY, VG_CUP_AXIS, 0) == 0, "stay");
	check(vg_Knife_NeedSwap(VG_SIDE_SWAP, VG_CUP_ALLIES, 0) == 1, "swap");
	check(vg_Knife_NeedSwap(VG_SIDE_AXIS, VG_CUP_AXIS, 0) == 0, "Axis wants Axis: no swap");
	check(vg_Knife_NeedSwap(VG_SIDE_AXIS, VG_CUP_ALLIES, 0) == 1, "Allies want Axis: swap");
	check(vg_Knife_NeedSwap(VG_SIDE_DEFENCE, VG_CUP_AXIS, VG_CUP_AXIS) == 0, "Axis defend, Axis defends: no swap");
	check(vg_Knife_NeedSwap(VG_SIDE_ATTACK, VG_CUP_AXIS, VG_CUP_AXIS) == 1, "Axis attack on an Axis-defends map: swap");
	check(vg_Knife_NeedSwap(VG_SIDE_ATTACK, VG_CUP_ALLIES, VG_CUP_AXIS) == 0, "Allies attack, Axis defends: no swap");
	check(vg_Knife_NeedSwap(VG_SIDE_DEFENCE, VG_CUP_ALLIES, VG_CUP_AXIS) == 1, "Allies defend, Axis defends: swap");
	check(vg_Knife_NeedSwap(VG_SIDE_ATTACK, VG_CUP_ALLIES, 0) == -1, "attack without a known defender");
	check(vg_Knife_NeedSwap(VG_SIDE_STAY, 0, 0) == -1, "no winner");
	check(vg_Knife_NeedSwap(VG_SIDE_INVALID, VG_CUP_AXIS, 0) == -1, "invalid side");
	check(vg_Cup_OtherTeam(VG_CUP_AXIS) == VG_CUP_ALLIES && vg_Cup_OtherTeam(VG_CUP_ALLIES) == VG_CUP_AXIS
	      && vg_Cup_OtherTeam(0) == 0, "other team");
}

int main(void)
{
	test_formats();
	test_pool();
	test_bo3_flow();
	test_bo1_auto();
	test_find();
	test_pack();
	test_series();
	test_knife();
	printf("%d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
