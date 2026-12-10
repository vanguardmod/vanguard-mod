/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_lms.c — pins the SDK-free Last Man Standing rules
 * (src/game/bg_vg_lms.c). Why each rule exists: bg_vg_lms.h and
 * docs/GAME_MODES.md "Last Man Standing".
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bg_vg_lms.h"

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

	check(vg_LMS_Setting(-1) == NULL && vg_LMS_Setting(VG_LMS_NUM_SETTINGS) == NULL, "setting out of range");
	for (i = 0; i < VG_LMS_NUM_SETTINGS; i++)
	{
		const vg_lms_setting_def_t *d = vg_LMS_Setting(i);
		int                        def;

		check(d && !strncmp(d->cvar, "vg_mode_lms_", 12), "cvar prefix vg_mode_lms_");
		/* Map keys (g_vg_funmap_core.c) have room for 47 characters. */
		check(d && strlen(d->cvar) < 48, "cvar name fits a map key");
		def = d ? atoi(d->def) : 0;
		check(d && d->min <= def && def <= d->max, "default inside the clamp");
	}
	check(!strcmp(vg_LMS_Setting(VG_LMS_TEAMS)->def, "0"), "free-for-all by default");
	/* v0.22.0 map clock: -1 (the map's own timelimit) by default, so a
	 * server that never heard of it plays exactly as before; appended last
	 * (older indices unchanged), range -1 .. a day. */
	check(VG_LMS_MAPTIME == VG_LMS_NUM_SETTINGS - 1, "maptime appended at the end");
	check(!strcmp(vg_LMS_Setting(VG_LMS_MAPTIME)->def, "-1"), "maptime -1 (map timelimit) by default");
	check(!strcmp(vg_LMS_Setting(VG_LMS_MAPTIME)->cvar, "vg_mode_lms_maptime"), "maptime cvar name");
	check(vg_LMS_Clamp(VG_LMS_MAPTIME, -9) == -1 && vg_LMS_Clamp(VG_LMS_MAPTIME, 99999) == 1440, "maptime clamp -1 .. 1440");
	check(!strcmp(vg_LMS_Setting(VG_LMS_LIVES)->def, "1"), "one life by default");
	check(vg_LMS_Clamp(VG_LMS_LIVES, 0) == 1, "at least one life");
	check(vg_LMS_Clamp(VG_LMS_TEAMS, 5) == 1, "teams is 0/1");
	check(vg_LMS_Clamp(VG_LMS_MINPLAYERS, 1) == 2, "a round needs two players");
	check(vg_LMS_Clamp(VG_LMS_HURRYTICK, 0) == 1, "tick at least one second");
	check(vg_LMS_Clamp(VG_LMS_ROUNDTIME, 0) == 0, "round clock may be off");
	check(vg_LMS_Clamp(-1, 7) == 0, "bad index");
	check(!strcmp(VG_LMS_DEF_WEAPON, "class"), "class loadout by default");
}

static void test_down(void)
{
	/* FFA: no revive, the life is gone at once. */
	check(vg_LMS_OnDown(0, 10, 1, 0) == VG_LMS_ST_OUT, "ffa: last life -> out");
	check(vg_LMS_OnDown(0, 10, 1, 2) == VG_LMS_ST_WAITING, "ffa: lives left -> respawn later");
	/* Team: a standing mate and a window = wait for a medic. */
	check(vg_LMS_OnDown(1, 10, 1, 0) == VG_LMS_ST_DOWNED, "team: downed while a mate stands");
	check(vg_LMS_OnDown(1, 10, 0, 0) == VG_LMS_ST_OUT, "team: nobody standing -> out at once");
	check(vg_LMS_OnDown(1, 0, 1, 0) == VG_LMS_ST_OUT, "team: revive window off");
	check(vg_LMS_OnDown(1, 0, 1, 1) == VG_LMS_ST_WAITING, "team: window off, a life left");
	check(vg_LMS_LoseLife(0) == VG_LMS_ST_OUT && vg_LMS_LoseLife(3) == VG_LMS_ST_WAITING, "lose a life");
	check(vg_LMS_Counts(VG_LMS_ST_STANDING) && vg_LMS_Counts(VG_LMS_ST_DOWNED) && vg_LMS_Counts(VG_LMS_ST_WAITING),
	      "standing, downed, waiting count");
	check(!vg_LMS_Counts(VG_LMS_ST_OUT) && !vg_LMS_Counts(VG_LMS_ST_NONE), "out and none do not count");
}

static void test_decide(void)
{
	check(vg_LMS_Decide(0, 3, 2, 1) == VG_LMS_WIN_NONE, "ffa: three left goes on");
	check(vg_LMS_Decide(0, 1, 1, 0) == VG_LMS_WIN_PLAYER, "ffa: the last man");
	check(vg_LMS_Decide(0, 0, 0, 0) == VG_LMS_WIN_DRAW, "ffa: nobody left = draw");
	check(vg_LMS_Decide(1, 3, 2, 1) == VG_LMS_WIN_NONE, "team: both teams left goes on");
	check(vg_LMS_Decide(1, 2, 2, 0) == VG_LMS_WIN_AXIS, "team: axis left");
	check(vg_LMS_Decide(1, 1, 0, 1) == VG_LMS_WIN_ALLIES, "team: allies left");
	check(vg_LMS_Decide(1, 0, 0, 0) == VG_LMS_WIN_DRAW, "team: both wiped");
	check(vg_LMS_TimeWinner(0, 3, 1) == VG_LMS_WIN_DRAW, "ffa: time = draw");
	check(vg_LMS_TimeWinner(1, 3, 1) == VG_LMS_WIN_AXIS, "team: time, more axis");
	check(vg_LMS_TimeWinner(1, 1, 2) == VG_LMS_WIN_ALLIES, "team: time, more allies");
	check(vg_LMS_TimeWinner(1, 2, 2) == VG_LMS_WIN_DRAW, "team: time, equal");
	check(!strcmp(vg_LMS_WinWord(VG_LMS_WIN_PLAYER), "player") && !strcmp(vg_LMS_WinWord(99), "none"), "win words");
	check(!strcmp(vg_LMS_ReasonWord(VG_LMS_R_LASTMAN), "lastman") && !strcmp(vg_LMS_ReasonWord(VG_LMS_R_WIPED), "wiped")
	      && !strcmp(vg_LMS_ReasonWord(-3), "none"), "reason words");
}

/** A typical input: active, 4 players, all still in. */
static vg_lms_in_t mk(int now)
{
	vg_lms_in_t in;

	memset(&in, 0, sizeof(in));
	in.now        = now;
	in.active     = 1;
	in.players    = 4;
	in.teams      = 0;
	in.left       = 4;
	in.leftAxis   = 2;
	in.leftAllies = 2;
	in.minPlayers = 2;
	in.prepMs     = 8000;
	in.playMs     = 300000;
	in.endMs      = 6000;
	in.hurryMs    = 90000;
	in.tickMs     = 1000;
	in.maxRounds  = 2;
	return in;
}

static void test_rounds(void)
{
	vg_lms_round_t r;
	vg_lms_in_t    in;
	int            ev;

	vg_LMS_Reset(&r);
	check(r.phase == VG_LMS_PH_OFF, "reset = off");
	in        = mk(1000);
	in.active = 0;
	check(vg_LMS_Step(&r, &in) == 0, "inactive off stays quiet");

	/* Too few players: wait. */
	in         = mk(1000);
	in.players = 1;
	ev         = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_BEGIN) && (ev & VG_LMS_EV_WAIT) && r.phase == VG_LMS_PH_WAIT, "begin -> wait");
	in = mk(2000);
	ev = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_PREP) && r.phase == VG_LMS_PH_PREP && r.phaseEnd == 10000, "enough players -> countdown");
	in = mk(9999);
	check(vg_LMS_Step(&r, &in) == 0, "countdown runs");
	in = mk(10000);
	ev = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_START) && r.phase == VG_LMS_PH_PLAY && r.round == 1, "round 1 starts");
	check(r.phaseEnd == 310000 && r.hurryAt == 100000 && r.roundStart == 10000, "clocks set");

	/* The first frame never decides (lives were just handed out). */
	in      = mk(10000);
	in.left = 0;
	check(vg_LMS_Step(&r, &in) == 0 && r.phase == VG_LMS_PH_PLAY, "first frame does not decide");

	/* Hurry-up at 90 s, first tick one interval later, then every tick. */
	in = mk(99999);
	check(vg_LMS_Step(&r, &in) == 0, "no hurry yet");
	in = mk(100000);
	ev = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_HURRY) && !(ev & VG_LMS_EV_TICK) && r.hurry, "hurry-up starts");
	in = mk(100500);
	check(!(vg_LMS_Step(&r, &in) & VG_LMS_EV_TICK), "no tick before the interval");
	in = mk(101000);
	check(vg_LMS_Step(&r, &in) & VG_LMS_EV_TICK, "first tick");
	in = mk(101100);
	check(!(vg_LMS_Step(&r, &in) & VG_LMS_EV_TICK), "one tick per interval");
	in = mk(102000);
	check(vg_LMS_Step(&r, &in) & VG_LMS_EV_TICK, "second tick");

	/* The last man. */
	in            = mk(103000);
	in.left       = 1;
	in.leftAxis   = 1;
	in.leftAllies = 0;
	ev            = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_END) && r.winner == VG_LMS_WIN_PLAYER && r.reason == VG_LMS_R_LASTMAN, "last man wins");
	check(r.phase == VG_LMS_PH_END && r.phaseEnd == 109000 && !r.hurry, "banner, hurry over");

	/* Next round, then the round limit. */
	in = mk(109000);
	ev = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_PREP) && r.phase == VG_LMS_PH_PREP, "next countdown");
	in = mk(117000);
	ev = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_START) && r.round == 2 && !r.hurry && !r.showdown, "round 2 starts clean");
	in      = mk(118000);
	in.left = 0;
	in.leftAxis = in.leftAllies = 0;
	ev = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_END) && r.winner == VG_LMS_WIN_DRAW && r.reason == VG_LMS_R_WIPED, "wiped = draw");
	in = mk(124000);
	ev = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_MAPEND) && r.mapEnded, "round limit ends the map");
	in = mk(125000);
	check(!(vg_LMS_Step(&r, &in) & VG_LMS_EV_MAPEND), "map end only once");

	/* Deselect. */
	in        = mk(126000);
	in.active = 0;
	check((vg_LMS_Step(&r, &in) & VG_LMS_EV_STOP) && r.phase == VG_LMS_PH_OFF, "stop");
}

static void test_round_edges(void)
{
	vg_lms_round_t r;
	vg_lms_in_t    in;
	int            ev;

	/* Showdown: FFA, three left, all on the Axis -> hurry-up at once,
	 * even with the hurry-up clock switched off. */
	vg_LMS_Reset(&r);
	in         = mk(0);
	in.hurryMs = 0;
	vg_LMS_Step(&r, &in);
	in         = mk(8000);
	in.hurryMs = 0;
	vg_LMS_Step(&r, &in);
	check(r.phase == VG_LMS_PH_PLAY && r.hurryAt == 0, "round without hurry clock");
	in            = mk(20000);
	in.hurryMs    = 0;
	in.left       = 3;
	in.leftAxis   = 3;
	in.leftAllies = 0;
	ev            = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_SHOWDOWN) && (ev & VG_LMS_EV_HURRY) && r.hurry && r.showdown, "showdown starts the hurry-up");
	in            = mk(21000);
	in.left       = 3;
	in.leftAxis   = 3;
	in.leftAllies = 0;
	ev            = vg_LMS_Step(&r, &in);
	check(!(ev & VG_LMS_EV_SHOWDOWN) && (ev & VG_LMS_EV_TICK), "showdown once, ticks follow");
	/* Rising hurry-up damage: base at the start, +1 per 10 s, capped;
	 * medic regeneration must not hold it off (rig: 84 s stalemate with
	 * a fixed 2). */
	check(r.hurryStart == 20000, "hurry-up start time kept (showdown)");
	check(vg_LMS_HurryDamage(&r, 3, 20000) == 3, "hurry damage: base at the start");
	check(vg_LMS_HurryDamage(&r, 3, 29999) == 3, "hurry damage: base before 10 s");
	check(vg_LMS_HurryDamage(&r, 3, 30000) == 4, "hurry damage: +1 after 10 s");
	check(vg_LMS_HurryDamage(&r, 3, 80000) == 9, "hurry damage: +6 after 60 s");
	check(vg_LMS_HurryDamage(&r, 3, 20000 + 2000000) == VG_LMS_HURRY_MAX_DMG, "hurry damage: capped");
	check(vg_LMS_HurryDamage(&r, 0, 20000) == 1, "hurry damage: at least 1");
	check(vg_LMS_HurryDamage(NULL, 3, 20000) == 0, "hurry damage: NULL round");

	/* Team variant: no showdown, a team out ends it. */
	vg_LMS_Reset(&r);
	in       = mk(0);
	in.teams = 1;
	vg_LMS_Step(&r, &in);
	in       = mk(8000);
	in.teams = 1;
	vg_LMS_Step(&r, &in);
	in            = mk(9000);
	in.teams      = 1;
	in.left       = 2;
	in.leftAxis   = 2;
	in.leftAllies = 0;
	ev            = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_END) && r.winner == VG_LMS_WIN_AXIS && !(ev & VG_LMS_EV_SHOWDOWN), "team: axis wins");

	/* The round clock: team variant, more allies left. */
	vg_LMS_Reset(&r);
	in       = mk(0);
	in.teams = 1;
	vg_LMS_Step(&r, &in);
	in       = mk(8000);
	in.teams = 1;
	vg_LMS_Step(&r, &in);
	in            = mk(308000);
	in.teams      = 1;
	in.left       = 3;
	in.leftAxis   = 1;
	in.leftAllies = 2;
	ev            = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_END) && r.winner == VG_LMS_WIN_ALLIES && r.reason == VG_LMS_R_TIME, "clock: more allies win");

	/* Abort: the others left the game. */
	vg_LMS_Reset(&r);
	in = mk(0);
	vg_LMS_Step(&r, &in);
	in = mk(8000);
	vg_LMS_Step(&r, &in);
	in            = mk(9000);
	in.players    = 1;
	in.left       = 1;
	in.leftAxis   = 1;
	in.leftAllies = 0;
	ev            = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_END) && r.winner == VG_LMS_WIN_NONE && r.reason == VG_LMS_R_ABORT, "leavers void the round");
	/* ... and then wait for players. */
	in         = mk(15000);
	in.players = 1;
	ev         = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_WAIT) && r.phase == VG_LMS_PH_WAIT, "wait after the banner");

	/* Countdown interrupted by leavers. */
	in = mk(16000);
	vg_LMS_Step(&r, &in);
	check(r.phase == VG_LMS_PH_PREP, "countdown again");
	in         = mk(17000);
	in.players = 1;
	ev         = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_WAIT) && r.phase == VG_LMS_PH_WAIT, "countdown back to wait");

	/* EndNow only while a round runs. */
	check(vg_LMS_EndNow(&r, 1, 1, VG_LMS_WIN_DRAW, VG_LMS_R_MAPTIME) == 0, "EndNow outside PLAY");
	/* Unlimited rounds: no map end. */
	vg_LMS_Reset(&r);
	in           = mk(0);
	in.maxRounds = 0;
	vg_LMS_Step(&r, &in);
	in           = mk(8000);
	in.maxRounds = 0;
	vg_LMS_Step(&r, &in);
	check(vg_LMS_EndNow(&r, 9000, 6000, VG_LMS_WIN_DRAW, VG_LMS_R_MAPTIME) == VG_LMS_EV_ROUND_END, "EndNow in PLAY");
	in           = mk(15000);
	in.maxRounds = 0;
	ev           = vg_LMS_Step(&r, &in);
	check(!(ev & VG_LMS_EV_MAPEND) && (ev & VG_LMS_EV_PREP), "no round limit: next round");
}

static void test_cs(void)
{
	vg_lms_cs_t s, u;
	char        buf[128];
	int         n;

	memset(&s, 0, sizeof(s));
	s.teams  = 0;
	s.left   = 5;
	s.total  = 8;
	s.axis   = 3;
	s.allies = 2;
	s.hurry  = 1;
	s.dmg    = 2;
	s.tick   = 1;
	s.lives  = 1;
	s.winner = -1;
	n        = vg_LMS_PackCS(buf, sizeof(buf), &s);
	check(n > 0 && !strcmp(buf, "0 5 8 3 2 1 2 1 1 -1"), "pack");
	check(vg_LMS_UnpackCS(buf, &u) && !memcmp(&s, &u, sizeof(s)), "round trip");
	check(vg_LMS_PackCS(buf, 10, &s) == 0 && buf[0] == '\0', "too small buffer");
	s.winner = 64;
	check(vg_LMS_PackCS(buf, sizeof(buf), &s) == 0, "bad winner slot refused");
	s.winner = 12;
	s.teams  = 2;
	check(vg_LMS_PackCS(buf, sizeof(buf), &s) == 0, "bad teams refused");
	check(!vg_LMS_UnpackCS("0 5 8 3 2 1 2 1 1", &u) && u.winner == -1, "too few fields");
	check(!vg_LMS_UnpackCS("0 5 8 3 2 1 2 1 1 -1 7", &u), "too many fields");
	check(!vg_LMS_UnpackCS("0 65 8 3 2 1 2 1 1 -1", &u), "left out of range");
	check(!vg_LMS_UnpackCS("0 5 8 3 2 1 2 1 1 x", &u) && u.left == 0, "garbage gives an empty state");
	check(!vg_LMS_UnpackCS("0  5 8 3 2 1 2 1 1 -1", &u), "double blank");
	check(!vg_LMS_UnpackCS("0 5 8 3 2 1 2 1 1 99999", &u), "overlong number");
	check(!vg_LMS_UnpackCS("", &u) && !vg_LMS_UnpackCS(NULL, &u), "empty / NULL");
	check(vg_LMS_UnpackCS("1 0 0 0 0 0 0 0 1 3", &u) && u.teams == 1 && u.winner == 3, "team state");
}

int main(void)
{
	test_settings();
	test_down();
	test_decide();
	test_rounds();
	test_round_edges();
	test_cs();
	printf("lms core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
