/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_zombie.c — pins the SDK-free Zombie (infection) rules
 * (src/game/bg_vg_zombie.c). Why each rule exists: bg_vg_zombie.h and
 * docs/GAME_MODES.md "Zombie".
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bg_vg_zombie.h"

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

static void test_settings(void)
{
	int i;

	check(vg_ZM_Setting(-1) == NULL && vg_ZM_Setting(VG_ZM_NUM_SETTINGS) == NULL, "setting out of range");
	for (i = 0; i < VG_ZM_NUM_SETTINGS; i++)
	{
		const vg_zm_setting_def_t *d = vg_ZM_Setting(i);
		int                       def;

		check(d && !strncmp(d->cvar, "vg_mode_zombie_", 15), "cvar prefix vg_mode_zombie_");
		/* Map keys (g_vg_funmap_core.c) have room for 47 characters. */
		check(d && strlen(d->cvar) < 48, "cvar name fits a map key");
		def = d ? atoi(d->def) : 0;
		check(d && d->min <= def && def <= d->max, "default inside the clamp");
	}
	check(vg_ZM_Clamp(VG_ZM_HEALTH, 5) == 50, "health clamped up");
	/* v0.22.0 map clock: -1 (the map's own timelimit) by default, so a
	 * server that never heard of it plays exactly as before; appended last
	 * (older indices unchanged), range -1 .. a day. */
	check(VG_ZM_MAPTIME == VG_ZM_NUM_SETTINGS - 1, "maptime appended at the end");
	check(!strcmp(vg_ZM_Setting(VG_ZM_MAPTIME)->def, "-1"), "maptime -1 (map timelimit) by default");
	check(!strcmp(vg_ZM_Setting(VG_ZM_MAPTIME)->cvar, "vg_mode_zombie_maptime"), "maptime cvar name");
	check(vg_ZM_Clamp(VG_ZM_MAPTIME, -9) == -1 && vg_ZM_Clamp(VG_ZM_MAPTIME, 99999) == 1440, "maptime clamp -1 .. 1440");
	check(vg_ZM_Clamp(VG_ZM_HEALTH, 5000) == 999, "health clamped down");
	check(vg_ZM_Clamp(VG_ZM_TEAM, 0) == 1 && vg_ZM_Clamp(VG_ZM_TEAM, 3) == 2, "team 1..2");
	check(vg_ZM_Clamp(VG_ZM_MINPLAYERS, 1) == 2, "a round needs two players");
	check(vg_ZM_Clamp(-1, 7) == 0, "bad index");
	check(!strcmp(vg_ZM_Setting(VG_ZM_HEALTH)->def, "250"), "health default 250");
	check(!strcmp(vg_ZM_Setting(VG_ZM_ROUNDTIME)->def, "180"), "round time default 180");
	check(vg_ZM_OtherTeam(1) == 2 && vg_ZM_OtherTeam(2) == 1 && vg_ZM_OtherTeam(0) == 2, "other team");
}

static void test_first(void)
{
	vg_zm_cand_t c[5];
	int          out[5], n;

	check(vg_ZM_FirstCount(0, 1, 10) == 0, "no players, no patient zero");
	check(vg_ZM_FirstCount(1, 1, 10) == 0, "one player cannot play");
	check(vg_ZM_FirstCount(2, 1, 10) == 1, "two players: one zombie");
	check(vg_ZM_FirstCount(2, 5, 0) == 1, "never everybody");
	check(vg_ZM_FirstCount(10, 1, 10) == 1, "10 percent of 10 = 1");
	check(vg_ZM_FirstCount(25, 1, 10) == 2, "10 percent of 25 = 2 (rounded down)");
	check(vg_ZM_FirstCount(25, 3, 10) == 3, "the count wins when larger");
	check(vg_ZM_FirstCount(8, 1, 0) == 1, "percent 0 = only the count");
	check(vg_ZM_FirstCount(8, 0, 0) == 1, "at least one");
	check(vg_ZM_FirstCount(20, 1, 90) == 18, "90 percent");

	/* Rotation: the least-often patient zero first, then the tiebreak. */
	c[0].slot = 3; c[0].timesFirst = 1; c[0].tiebreak = 1;
	c[1].slot = 5; c[1].timesFirst = 0; c[1].tiebreak = 9;
	c[2].slot = 7; c[2].timesFirst = 0; c[2].tiebreak = 2;
	c[3].slot = 8; c[3].timesFirst = 2; c[3].tiebreak = 0;
	n = vg_ZM_PickFirst(c, 4, 1, out);
	check(n == 1 && out[0] == 7, "fewest times first, lower tiebreak");
	n = vg_ZM_PickFirst(c, 4, 2, out);
	check(n == 2 && out[0] == 7 && out[1] == 5, "second pick");
	n = vg_ZM_PickFirst(c, 4, 9, out);
	check(n == 4 && out[2] == 3 && out[3] == 8, "want more than candidates");
	check(vg_ZM_PickFirst(c, 4, 0, out) == 0, "want 0");
	check(vg_ZM_PickFirst(c, 0, 1, out) == 0, "no candidates");
	check(vg_ZM_PickFirst(NULL, 4, 1, out) == 0, "NULL candidates");
	c[4].slot = 1; c[4].timesFirst = 0; c[4].tiebreak = 2;
	n = vg_ZM_PickFirst(c, 5, 1, out);
	check(n == 1 && out[0] == 1, "full tie: lower slot");
}

static void test_movement(void)
{
	check(vg_ZM_JumpVelocity(VG_ZM_STOCK_JUMP, 100) == 270, "jump 100 percent = stock");
	check(vg_ZM_JumpVelocity(VG_ZM_STOCK_JUMP, 130) == 351, "jump 130 percent");
	check(vg_ZM_JumpVelocity(VG_ZM_STOCK_JUMP, 0) == 1, "jump never 0");
	check(vg_ZM_ScaleSpeed(320, 125) == 400, "speed 125 percent");
	check(vg_ZM_ScaleSpeed(320, 50) == 160, "speed 50 percent");
}

static vg_zm_in_t in_base(int now)
{
	vg_zm_in_t in;

	memset(&in, 0, sizeof(in));
	in.now        = now;
	in.active     = 1;
	in.players    = 6;
	in.minPlayers = 2;
	in.prepMs     = 10000;
	in.playMs     = 180000;
	in.endMs      = 6000;
	in.maxRounds  = 2;
	return in;
}

static void test_rounds(void)
{
	vg_zm_round_t r;
	vg_zm_in_t    in;
	int           ev;

	vg_ZM_Reset(&r);
	check(r.phase == VG_ZM_PH_OFF && r.winner == VG_ZM_WIN_NONE, "reset");

	in = in_base(1000);
	in.active = 0;
	check(vg_ZM_Step(&r, &in) == 0, "inactive OFF stays quiet");

	/* Too few players: BEGIN + WAIT, no countdown. */
	in = in_base(1000);
	in.players = 1;
	ev = vg_ZM_Step(&r, &in);
	check((ev & VG_ZM_EV_BEGIN) && (ev & VG_ZM_EV_WAIT) && !(ev & VG_ZM_EV_PREP) && r.phase == VG_ZM_PH_WAIT, "begin, wait");
	in.minPlayers = 1;
	in.players    = 1;
	check(vg_ZM_Step(&r, &in) == 0 && r.phase == VG_ZM_PH_WAIT, "minplayers below 2 counts as 2");

	in = in_base(2000);
	ev = vg_ZM_Step(&r, &in);
	check(ev == VG_ZM_EV_PREP && r.phase == VG_ZM_PH_PREP && r.phaseEnd == 12000, "countdown");

	/* Somebody leaves during the countdown: back to waiting. */
	in = in_base(3000);
	in.players = 1;
	check(vg_ZM_Step(&r, &in) == VG_ZM_EV_WAIT && r.phase == VG_ZM_PH_WAIT, "countdown aborted");
	in = in_base(4000);
	vg_ZM_Step(&r, &in);
	check(r.phase == VG_ZM_PH_PREP && r.phaseEnd == 14000, "countdown again");

	in = in_base(13999);
	check(vg_ZM_Step(&r, &in) == 0, "countdown runs");
	in = in_base(14000);
	ev = vg_ZM_Step(&r, &in);
	check(ev == VG_ZM_EV_ROUND_START && r.phase == VG_ZM_PH_PLAY && r.round == 1 && r.phaseEnd == 194000, "round starts");
	check(r.repickAt == 14000 + VG_ZM_REPICK_MS, "no re-pick right after the pick");

	/* Infection progresses: 5 humans, 1 zombie. */
	in = in_base(15000);
	in.humans  = 5;
	in.zombies = 0;   /* the move did not show up yet */
	check(vg_ZM_Step(&r, &in) == 0, "no re-pick in the grace time");
	in.now     = 20000;
	check(vg_ZM_Step(&r, &in) == VG_ZM_EV_REPICK, "every zombie gone: re-pick");
	check(vg_ZM_Step(&r, &in) == 0, "re-pick throttled");
	in.now     = 21000;
	in.zombies = 1;
	check(vg_ZM_Step(&r, &in) == 0 && r.maxHumans == 5, "playing");
	in.humans  = 2;
	in.zombies = 4;
	check(vg_ZM_Step(&r, &in) == 0, "two humans left");
	in.humans  = 1;
	in.zombies = 5;
	check(vg_ZM_Step(&r, &in) == VG_ZM_EV_LASTHUMAN && r.lastHuman, "last human");
	check(vg_ZM_Step(&r, &in) == 0, "last human only once");
	in.humans  = 0;
	in.zombies = 6;
	in.now     = 30000;
	ev = vg_ZM_Step(&r, &in);
	check(ev == VG_ZM_EV_ROUND_END && r.phase == VG_ZM_PH_END && r.winner == VG_ZM_WIN_ZOMBIES
	      && r.reason == VG_ZM_R_ALLINFECTED && r.phaseEnd == 36000, "all infected: zombies win");

	/* Banner, then the next countdown. */
	in = in_base(35999);
	check(vg_ZM_Step(&r, &in) == 0, "banner runs");
	in.now = 36000;
	check(vg_ZM_Step(&r, &in) == VG_ZM_EV_PREP && r.phase == VG_ZM_PH_PREP, "next countdown");
	in.now = 46000;
	check(vg_ZM_Step(&r, &in) == VG_ZM_EV_ROUND_START && r.round == 2 && !r.lastHuman && r.maxHumans == 0, "round 2, flags reset");

	/* The round clock runs out with humans alive: humans win. */
	in.now     = 46000 + 180000;
	in.humans  = 3;
	in.zombies = 3;
	ev = vg_ZM_Step(&r, &in);
	check(ev == VG_ZM_EV_ROUND_END && r.winner == VG_ZM_WIN_HUMANS && r.reason == VG_ZM_R_TIME, "time: humans win");

	/* Round limit reached: MAPEND once. */
	in.now = 46000 + 180000 + 6000;
	ev = vg_ZM_Step(&r, &in);
	check(ev == VG_ZM_EV_MAPEND && r.mapEnded, "round limit: map ends");
	in.now += 1000;
	check(vg_ZM_Step(&r, &in) == 0, "map end only once");

	/* Deselect: STOP once. */
	in.active = 0;
	check(vg_ZM_Step(&r, &in) == VG_ZM_EV_STOP && r.phase == VG_ZM_PH_OFF, "stop");
	check(vg_ZM_Step(&r, &in) == 0, "stop only once");
}

static void test_round_edges(void)
{
	vg_zm_round_t r;
	vg_zm_in_t    in;
	int           ev;

	/* A one-human round never announces "last human". */
	vg_ZM_Reset(&r);
	in = in_base(0);
	in.players = 2;
	vg_ZM_Step(&r, &in);
	in.now = 10000;
	check(vg_ZM_Step(&r, &in) == VG_ZM_EV_ROUND_START, "2-player round");
	in.now     = 11000;
	in.humans  = 1;
	in.zombies = 1;
	check(vg_ZM_Step(&r, &in) == 0, "1 human from the start is no last-human moment");

	/* Too few players during the round: abort, nobody wins. */
	in.players = 1;
	ev = vg_ZM_Step(&r, &in);
	check(ev == VG_ZM_EV_ROUND_END && r.winner == VG_ZM_WIN_NONE && r.reason == VG_ZM_R_ABORT, "abort");
	in.now     = 17000;
	in.players = 1;
	check(vg_ZM_Step(&r, &in) == VG_ZM_EV_WAIT, "after an abort with too few: wait");

	/* Everybody left in one frame (0 humans, 0 zombies): abort. */
	vg_ZM_Reset(&r);
	in = in_base(0);
	vg_ZM_Step(&r, &in);
	in.now = 10000;
	vg_ZM_Step(&r, &in);
	in.now     = 11000;
	in.humans  = 0;
	in.zombies = 0;
	ev = vg_ZM_Step(&r, &in);
	check(ev == VG_ZM_EV_ROUND_END && r.winner == VG_ZM_WIN_NONE && r.reason == VG_ZM_R_ABORT, "nobody left: abort");

	/* EndNow (map timelimit) only ends a running round. */
	check(vg_ZM_EndNow(&r, 12000, 6000, VG_ZM_WIN_HUMANS, VG_ZM_R_MAPTIME) == 0, "EndNow outside PLAY");
	vg_ZM_Reset(&r);
	in = in_base(0);
	in.maxRounds = 0;
	vg_ZM_Step(&r, &in);
	in.now = 10000;
	vg_ZM_Step(&r, &in);
	check(vg_ZM_EndNow(&r, 12000, 6000, VG_ZM_WIN_HUMANS, VG_ZM_R_MAPTIME) == VG_ZM_EV_ROUND_END
	      && r.reason == VG_ZM_R_MAPTIME && r.phaseEnd == 18000, "EndNow in PLAY");
	/* maxRounds 0: rounds until the timelimit. */
	in.now = 18000;
	check(vg_ZM_Step(&r, &in) == VG_ZM_EV_PREP, "no round limit: next round");

	/* Round time 0 would end at once: the clamp (30..1800) prevents it,
	 * and a phaseEnd of 0 counts as "open". */
	vg_ZM_Reset(&r);
	in = in_base(0);
	in.playMs = 0;
	vg_ZM_Step(&r, &in);
	in.now = 10000;
	vg_ZM_Step(&r, &in);
	in.now     = 99999;
	in.humans  = 2;
	in.zombies = 1;
	check(vg_ZM_Step(&r, &in) == 0 && r.phase == VG_ZM_PH_PLAY, "open round clock");

	check(!strcmp(vg_ZM_WinWord(VG_ZM_WIN_ZOMBIES), "zombies") && !strcmp(vg_ZM_WinWord(VG_ZM_WIN_HUMANS), "humans")
	      && !strcmp(vg_ZM_WinWord(9), "none"), "win words");
	check(!strcmp(vg_ZM_ReasonWord(VG_ZM_R_ALLINFECTED), "allinfected") && !strcmp(vg_ZM_ReasonWord(VG_ZM_R_MAPTIME), "maptime")
	      && !strcmp(vg_ZM_ReasonWord(42), "none"), "reason words");
}

static void test_cs(void)
{
	vg_zm_cs_t s, u;
	char       buf[64];
	int        n;

	memset(&s, 0, sizeof(s));
	s.team    = 1;
	s.humans  = 5;
	s.zombies = 3;
	s.total   = 8;
	s.last    = -1;
	s.jump    = 351;
	s.tint    = 1;
	n = vg_ZM_PackCS(buf, sizeof(buf), &s);
	check(n > 0 && !strcmp(buf, "1 5 3 8 -1 351 1"), "pack");
	check(vg_ZM_UnpackCS(buf, &u) && !memcmp(&s, &u, sizeof(s)), "round trip");

	s.last = 63;
	s.team = 2;
	vg_ZM_PackCS(buf, sizeof(buf), &s);
	check(vg_ZM_UnpackCS(buf, &u) && u.last == 63 && u.team == 2, "slot 63, allies");

	check(vg_ZM_PackCS(buf, 5, &s) == 0 && buf[0] == '\0', "buffer too small");
	s.team = 3;
	check(vg_ZM_PackCS(buf, sizeof(buf), &s) == 0, "bad team refused");
	s.team = 1;
	s.last = 64;
	check(vg_ZM_PackCS(buf, sizeof(buf), &s) == 0, "bad slot refused");

	check(!vg_ZM_UnpackCS("", &u) && u.last == -1, "empty");
	check(!vg_ZM_UnpackCS(NULL, &u), "NULL");
	check(!vg_ZM_UnpackCS("1 5 3 8 -1 351", &u), "too few fields");
	check(!vg_ZM_UnpackCS("1 5 3 8 -1 351 1 7", &u), "too many fields");
	check(!vg_ZM_UnpackCS("3 5 3 8 -1 351 1", &u), "bad team");
	check(!vg_ZM_UnpackCS("1 65 3 8 -1 351 1", &u), "too many humans");
	check(!vg_ZM_UnpackCS("1 5 3 8 -2 351 1", &u), "bad last slot");
	check(!vg_ZM_UnpackCS("1 5 3 8 -1 351 2", &u), "bad tint");
	check(!vg_ZM_UnpackCS("1 5 3 8 -1 99999 1", &u), "overlong number");
	check(!vg_ZM_UnpackCS("1 5 3 8 -1 x 1", &u) && u.team == 0, "garbage gives an empty state");
	check(!vg_ZM_UnpackCS("1  5 3 8 -1 351 1", &u), "double blank");

	/* Jump prediction input. */
	check(vg_ZM_PmJump("1 5 3 8 -1 351 1", 1) == 351, "zombie team jumps higher");
	check(vg_ZM_PmJump("1 5 3 8 -1 351 1", 2) == 0, "humans jump stock");
	check(vg_ZM_PmJump("1 5 3 8 -1 0 1", 1) == 0, "jump 0 = stock (between rounds)");
	check(vg_ZM_PmJump("", 1) == 0, "no key = stock");
	check(vg_ZM_PmJump(NULL, 1) == 0, "NULL = stock");
}

int main(void)
{
	test_settings();
	test_first();
	test_movement();
	test_rounds();
	test_round_edges();
	test_cs();
	printf("zombie core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
