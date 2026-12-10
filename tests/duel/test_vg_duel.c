/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_duel.c — pins the SDK-free 1v1 Duel rules
 * (src/game/bg_vg_duel.c). Why each rule exists: bg_vg_duel.h and
 * docs/GAME_MODES.md "1v1 Duel".
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bg_vg_duel.h"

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

	check(vg_DU_Setting(-1) == NULL && vg_DU_Setting(VG_DU_NUM_SETTINGS) == NULL, "setting out of range");
	for (i = 0; i < VG_DU_NUM_SETTINGS; i++)
	{
		const vg_du_setting_def_t *d = vg_DU_Setting(i);
		int                       def;

		check(d && !strncmp(d->cvar, "vg_mode_duel_", 13), "cvar prefix vg_mode_duel_");
		check(d && strlen(d->cvar) < 48, "cvar name fits a map key");
		def = d ? atoi(d->def) : 0;
		check(d && d->min <= def && def <= d->max, "default inside the clamp");
	}
	check(!strcmp(vg_DU_Setting(VG_DU_WINS)->def, "5"), "first to 5 by default");
	/* v0.22.0 map clock: -1 (the map's own timelimit) by default, so a
	 * server that never heard of it plays exactly as before; appended last
	 * (older indices unchanged), range -1 .. a day. */
	check(VG_DU_MAPTIME == VG_DU_NUM_SETTINGS - 1, "maptime appended at the end");
	check(!strcmp(vg_DU_Setting(VG_DU_MAPTIME)->def, "-1"), "maptime -1 (map timelimit) by default");
	check(!strcmp(vg_DU_Setting(VG_DU_MAPTIME)->cvar, "vg_mode_duel_maptime"), "maptime cvar name");
	check(vg_DU_Clamp(VG_DU_MAPTIME, -9) == -1 && vg_DU_Clamp(VG_DU_MAPTIME, 99999) == 1440, "maptime clamp -1 .. 1440");
	check(!strcmp(vg_DU_Setting(VG_DU_ROTATION)->def, "0"), "winner stays by default");
	check(vg_DU_Clamp(VG_DU_WINS, 0) == 1, "at least one win");
	check(vg_DU_Clamp(VG_DU_COUNTDOWN, 99) == 15, "countdown clamped");
	check(vg_DU_Clamp(-1, 3) == 0, "bad index");
	check(!strcmp(VG_DU_DEF_WEAPON, "smg"), "an SMG each by default");
}

static void test_queue(void)
{
	vg_du_queue_t q;

	vg_DU_QClear(&q);
	check(q.n == 0 && vg_DU_QPop(&q) == -1, "empty queue");
	check(vg_DU_QAdd(&q, 5) == 1 && vg_DU_QAdd(&q, 9) == 2 && vg_DU_QAdd(&q, 2) == 3, "add in order");
	check(vg_DU_QAdd(&q, 9) == 2 && q.n == 3, "re-join keeps the place (idempotent)");
	check(vg_DU_QAdd(&q, -1) == 0 && vg_DU_QAdd(&q, 64) == 0 && q.n == 3, "bad slots refused");
	check(vg_DU_QPos(&q, 2) == 3 && vg_DU_QPos(&q, 7) == 0, "positions");
	check(vg_DU_QRemove(&q, 9) && q.n == 2 && vg_DU_QPos(&q, 2) == 2, "leave, the rest moves up");
	check(!vg_DU_QRemove(&q, 9), "leave twice");
	check(vg_DU_QPop(&q) == 5 && vg_DU_QPop(&q) == 2 && vg_DU_QPop(&q) == -1, "pop head first");
}

static void test_pair(void)
{
	vg_du_queue_t q;
	vg_du_pair_t  p;
	int           i, r;

	vg_DU_QClear(&q);
	p.a = p.b = -1;
	p.sa = p.sb = 0;
	check(vg_DU_FillPair(&p, &q) == 0, "nothing to fill");
	vg_DU_QAdd(&q, 3);
	check(vg_DU_FillPair(&p, &q) == 1 && p.a == 3 && p.b == -1, "a first");
	vg_DU_QAdd(&q, 7);
	vg_DU_QAdd(&q, 1);
	check(vg_DU_FillPair(&p, &q) == 1 && p.b == 7 && q.n == 1, "b next, 1 still waiting");
	check(vg_DU_FillPair(&p, &q) == 0, "a full pair is left alone");

	/* First to 3. */
	for (i = 0; i < 2; i++)
	{
		check(vg_DU_RoundWin(&p, 3, 3) == 0, "a wins a round");
	}
	check(vg_DU_RoundWin(&p, 7, 3) == 0 && p.sb == 1, "b wins a round");
	check(vg_DU_RoundWin(&p, 99, 3) == -1, "not a duelist");
	r = vg_DU_RoundWin(&p, 3, 3);
	check(r == 1 && p.sa == 3, "a takes the match");

	/* Winner stays: b (7) queues behind 1, 1 comes in on b's side. */
	vg_DU_Rotate(&p, &q, 3, VG_DU_ROT_WINNER_STAYS, 0);
	check(p.a == 3 && p.b == -1 && p.sa == 0 && p.sb == 0, "winner stays, scores reset");
	check(q.n == 2 && q.slot[0] == 1 && q.slot[1] == 7, "loser to the back");
	vg_DU_FillPair(&p, &q);
	check(p.a == 3 && p.b == 1 && q.n == 1 && q.slot[0] == 7, "next challenger");

	/* Both rotate: winner first, then the loser. */
	vg_DU_Rotate(&p, &q, 1, VG_DU_ROT_BOTH, 0);
	check(p.a == -1 && p.b == -1 && q.n == 3 && q.slot[0] == 7 && q.slot[1] == 1 && q.slot[2] == 3, "both rotate");
	vg_DU_FillPair(&p, &q);
	check(p.a == 7 && p.b == 1 && q.n == 1, "the next two play");

	/* Nobody waiting: the same two play again. */
	vg_DU_QClear(&q);
	p.sa = 4;
	vg_DU_Rotate(&p, &q, 7, VG_DU_ROT_BOTH, 0);
	check(p.a == 7 && p.b == 1 && p.sa == 0, "nobody waiting: same pair, rotation ignored");
	vg_DU_Rotate(&p, &q, 7, VG_DU_ROT_WINNER_STAYS, 1);
	check(p.a == 7 && p.b == -1 && q.n == 0, "a loser who left is gone");

	/* Forfeit with a queue: the leaver is never re-queued. */
	p.b = 4;
	vg_DU_QAdd(&q, 8);
	vg_DU_Rotate(&p, &q, 7, VG_DU_ROT_WINNER_STAYS, 1);
	check(p.a == 7 && p.b == -1 && q.n == 1 && q.slot[0] == 8, "forfeit: leaver not queued");
	vg_DU_Rotate(&p, &q, -1, VG_DU_ROT_BOTH, 0);
	check(p.a == 7 && q.n == 1, "no winner: stayers stay");

	/* The clock winner: percent of max health, no floats. */
	check(vg_DU_TimeWinner(60, 100, 50, 100) == 1, "more health wins");
	check(vg_DU_TimeWinner(60, 140, 50, 100) == 2, "percent, not raw health");
	check(vg_DU_TimeWinner(50, 100, 50, 100) == 0, "equal = draw");
	check(vg_DU_TimeWinner(-20, 100, 0, 0) == 0, "dead and zero max: draw");
}

static void test_spawns(void)
{
	float o[4];
	float ax[] = { 0.f, 0.f, 0.f, 100.f, 0.f, 0.f };
	float al[] = { 1000.f, 0.f, 0.f, 5000.f, 0.f, 0.f };
	int   a, b;

	check(vg_DU_ParseSpawn("100 -200.5 64", o) && o[0] == 100.f && o[1] == -200.5f && o[2] == 64.f && o[3] == 0.f,
	      "x y z");
	check(vg_DU_ParseSpawn("1+2+3+90", o) && o[3] == 90.f, "'+' separated with yaw (map files)");
	check(vg_DU_ParseSpawn(" 1,2,3 ", o) && o[2] == 3.f, "commas and blanks");
	check(!vg_DU_ParseSpawn("1 2", o), "too few numbers");
	check(!vg_DU_ParseSpawn("1 2 3 4 5", o), "too many numbers");
	check(!vg_DU_ParseSpawn("1 2 x", o), "garbage");
	check(!vg_DU_ParseSpawn("12345678 0 0", o), "overlong number");
	check(!vg_DU_ParseSpawn("", o) && !vg_DU_ParseSpawn(NULL, o), "empty / NULL");

	/* Pairs: (0,1000) 1000, (0,5000) 5000, (100,1000) 900, (100,5000) 4900. */
	check(vg_DU_PickSpawnPair(ax, 2, al, 2, 3000.f, &a, &b) && a == 0 && b == 0, "farthest within the limit");
	check(vg_DU_PickSpawnPair(ax, 2, al, 2, 0.f, &a, &b) && a == 0 && b == 1, "no limit: farthest");
	check(vg_DU_PickSpawnPair(ax, 2, al, 2, 500.f, &a, &b) && a == 1 && b == 0, "nothing within: closest");
	check(!vg_DU_PickSpawnPair(ax, 0, al, 2, 0.f, &a, &b), "a side without points");
	check(vg_DU_PickSpawnPair(ax, 2, al, 2, 3000.f, &a, &b) == 2, "within the limit: 2");
	check(vg_DU_PickSpawnPair(ax, 2, al, 2, 500.f, &a, &b) == 1, "only the closest: 1");
	{
		/* One merged list as both sides (the glue's fallback when the
		 * team spawns are too far apart, rig oasis 2026-12-08: 5329
		 * units, the bots never met): never a point with itself or a
		 * neighbour of the same spawn area. Points 0, 100, 2000, 6000 on x. */
		float all[12] = { 0.f, 0.f, 0.f, 100.f, 0.f, 0.f, 2000.f, 0.f, 0.f, 6000.f, 0.f, 0.f };

		check(vg_DU_PickSpawnPair(all, 4, all, 4, 3000.f, &a, &b) == 2 && ((a == 0 && b == 2) || (a == 2 && b == 0)),
		      "merged list: farthest within the limit, not itself");
		check(vg_DU_PickSpawnPair(all, 2, all, 2, 3000.f, &a, &b) == 0, "merged list: all too close = none");
	}
}

static vg_du_in_t mk(int now, int ready)
{
	vg_du_in_t in;

	memset(&in, 0, sizeof(in));
	in.now        = now;
	in.active     = 1;
	in.ready      = ready;
	in.candidates = ready ? 2 : 1;
	in.prepMs     = 3000;
	in.playMs     = 120000;
	in.endMs      = 3000;
	in.matchEndMs = 6000;
	in.maxMatches = 2;
	return in;
}

static void test_rounds(void)
{
	vg_du_round_t r;
	vg_du_in_t    in;
	int           ev;

	vg_DU_Reset(&r);
	in = mk(0, 0);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_BEGIN) && (ev & VG_DU_EV_WAIT) && r.phase == VG_DU_PH_WAIT, "begin -> wait");
	in = mk(100, 0);
	check(vg_DU_Step(&r, &in) == 0, "waits for a pair");
	in = mk(200, 1);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_PREP) && r.phase == VG_DU_PH_PREP && r.phaseEnd == 3200 && r.round == 0, "pair -> countdown");
	in = mk(3200, 1);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_ROUND_START) && r.phase == VG_DU_PH_PLAY && r.round == 1 && r.rounds == 1, "fight");
	check(r.phaseEnd == 123200, "round clock");
	in = mk(4000, 1);
	check(vg_DU_Step(&r, &in) == 0, "the glue decides kills");

	/* A kill, the match goes on. */
	check(vg_DU_EndRound(&r, 5000, 3000, VG_DU_RES_A, VG_DU_R_KILL, 0) == VG_DU_EV_ROUND_END, "round end");
	check(r.phase == VG_DU_PH_END && r.phaseEnd == 8000 && r.matches == 0, "round banner");
	check(vg_DU_EndRound(&r, 5000, 3000, VG_DU_RES_A, VG_DU_R_KILL, 0) == 0, "no double end");
	in = mk(8000, 1);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_PREP) && !(ev & VG_DU_EV_NEXT) && r.phase == VG_DU_PH_PREP, "next round of the match");
	in = mk(11000, 1);
	vg_DU_Step(&r, &in);
	check(r.round == 2, "round 2");

	/* The deciding round: the match banner, then NEXT. */
	check(vg_DU_EndRound(&r, 12000, 6000, VG_DU_RES_B, VG_DU_R_KILL, 1) && r.matchOver && r.matches == 1, "match over");
	in = mk(17999, 1);
	check(vg_DU_Step(&r, &in) == 0, "match banner runs");
	in = mk(18000, 1);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_NEXT) && (ev & VG_DU_EV_WAIT) && r.phase == VG_DU_PH_WAIT && !r.matchOver, "next match");
	in = mk(18050, 1);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_PREP) && r.round == 0, "new match from round 0");

	/* A duelist leaves in the countdown -> wait. */
	in = mk(18100, 0);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_WAIT) && r.phase == VG_DU_PH_WAIT, "countdown broken");

	/* Forfeit in the countdown is a round end too (glue). */
	in = mk(18200, 1);
	vg_DU_Step(&r, &in);
	check(vg_DU_EndRound(&r, 18300, 6000, VG_DU_RES_A, VG_DU_R_FORFEIT, 1) && r.matches == 2, "forfeit in countdown");
	in = mk(24300, 1);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_MAPEND) && r.mapEnded && r.phase == VG_DU_PH_END, "match limit ends the map");
	in = mk(25000, 1);
	check(vg_DU_Step(&r, &in) == 0, "map end once");

	/* Pair falls apart while playing without the glue noticing. */
	vg_DU_Reset(&r);
	in = mk(0, 1);
	vg_DU_Step(&r, &in);
	in = mk(3000, 1);
	vg_DU_Step(&r, &in);
	in = mk(4000, 0);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_ROUND_END) && r.result == VG_DU_RES_NONE && r.matchOver, "broken pair cancels the match");
	in = mk(7000, 0);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_NEXT) && r.phase == VG_DU_PH_WAIT, "then wait");

	/* A round banner with the pair broken -> wait. */
	vg_DU_Reset(&r);
	in = mk(0, 1);
	vg_DU_Step(&r, &in);
	in = mk(3000, 1);
	vg_DU_Step(&r, &in);
	vg_DU_EndRound(&r, 3500, 3000, VG_DU_RES_DRAW, VG_DU_R_TIME, 0);
	in = mk(6500, 0);
	ev = vg_DU_Step(&r, &in);
	check((ev & VG_DU_EV_WAIT) && r.phase == VG_DU_PH_WAIT, "banner, pair gone -> wait");

	in        = mk(7000, 1);
	in.active = 0;
	check((vg_DU_Step(&r, &in) & VG_DU_EV_STOP) && r.phase == VG_DU_PH_OFF, "stop");
	check(!strcmp(vg_DU_ResultWord(VG_DU_RES_DRAW), "draw") && !strcmp(vg_DU_ReasonWord(VG_DU_R_FORFEIT), "forfeit")
	      && !strcmp(vg_DU_ResultWord(42), "none"), "log words");
}

static void test_cs(void)
{
	vg_du_cs_t s, u;
	char       buf[256];
	int        i;

	memset(&s, 0, sizeof(s));
	s.a    = 3;
	s.b    = 12;
	s.sa   = 2;
	s.sb   = 4;
	s.wins = 5;
	s.over = 0;
	s.qlen = 2;
	s.qn   = 2;
	s.q[0] = 0;
	s.q[1] = 63;
	check(vg_DU_PackCS(buf, sizeof(buf), &s) && !strcmp(buf, "3 12 2 4 5 0 2 003f"), "pack");
	check(vg_DU_UnpackCS(buf, &u) && u.a == 3 && u.b == 12 && u.qn == 2 && u.q[1] == 63 && u.wins == 5, "round trip");
	check(vg_DU_CSQueuePos(&u, 63) == 2 && vg_DU_CSQueuePos(&u, 5) == 0, "queue position");

	s.qlen = s.qn = 0;
	s.a    = -1;
	check(vg_DU_PackCS(buf, sizeof(buf), &s) && !strcmp(buf, "-1 12 2 4 5 0 0 -"), "empty queue is -");
	check(vg_DU_UnpackCS(buf, &u) && u.a == -1 && u.qn == 0, "empty queue round trip");

	/* A long queue: only the first VG_DU_CS_QUEUE are sent. */
	s.qlen = 40;
	s.qn   = VG_DU_CS_QUEUE;
	for (i = 0; i < VG_DU_CS_QUEUE; i++)
	{
		s.q[i] = i;
	}
	check(vg_DU_PackCS(buf, sizeof(buf), &s) > 0, "long queue packs");
	check(vg_DU_UnpackCS(buf, &u) && vg_DU_CSQueuePos(&u, 40) == -1 && vg_DU_CSQueuePos(&u, 31) == 32, "33+ position");
	check(vg_DU_PackCS(buf, 30, &s) == 0 && buf[0] == '\0', "too small buffer");

	s.qn = 3;
	s.qlen = 2;
	check(vg_DU_PackCS(buf, sizeof(buf), &s) == 0, "qn > qlen refused");
	check(!vg_DU_UnpackCS("3 12 2 4 5 0 2 003", &u) && u.a == -1, "odd hex");
	check(!vg_DU_UnpackCS("3 12 2 4 5 0 2 00G0", &u), "bad hex");
	check(!vg_DU_UnpackCS("3 12 2 4 5 0 2 0040", &u), "slot 64 refused");
	check(!vg_DU_UnpackCS("3 12 2 4 5 0 1 0001", &u), "more entries than qlen");
	check(!vg_DU_UnpackCS("3 12 2 4 0 0 0 -", &u), "wins 0 refused");
	check(!vg_DU_UnpackCS("3 12 2 4 5 0 0 ", &u), "missing queue");
	check(!vg_DU_UnpackCS("3 12 2 4 5 0 0", &u), "missing queue field");
	check(!vg_DU_UnpackCS("", &u) && !vg_DU_UnpackCS(NULL, &u), "empty / NULL");
}

int main(void)
{
	test_settings();
	test_queue();
	test_pair();
	test_spawns();
	test_rounds();
	test_cs();
	printf("duel core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
