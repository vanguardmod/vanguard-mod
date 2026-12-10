/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * test_vg_luamode.c — unit test of the SDK-free rules of Lua game modes
 * (src/game/bg_vg_luamode.c, v0.21.0): the round state machine every
 * Lua mode gets from C, the text / log / cvar-name checks that keep
 * script strings from breaking server commands and games.log, and the
 * on_think performance guard. C90 like the game code.
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_luamode.h"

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

static vg_lm_in_t mkin(int now, int active, int players)
{
	vg_lm_in_t in;

	memset(&in, 0, sizeof(in));
	in.now        = now;
	in.active     = active;
	in.players    = players;
	in.minPlayers = 2;
	in.prepMs     = 5000;
	in.playMs     = 60000;
	in.endMs      = 3000;
	in.maxRounds  = 2;
	return in;
}

static void test_rounds(void)
{
	vg_lm_round_t r;
	vg_lm_in_t    in;
	int           ev;

	vg_LM_Reset(&r);
	check(r.phase == VG_LM_PH_OFF && r.mvp == -1 && r.round == 0, "reset: off, no mvp");

	/* Not active: nothing happens, no STOP from OFF. */
	in = mkin(1000, 0, 4);
	check(vg_LM_Step(&r, &in) == 0, "inactive from off: no event");

	/* Active, one player: BEGIN + WAIT, stays waiting. */
	in = mkin(1000, 1, 1);
	ev = vg_LM_Step(&r, &in);
	check((ev & VG_LM_EV_BEGIN) && (ev & VG_LM_EV_WAIT) && r.phase == VG_LM_PH_WAIT, "begin -> wait");
	in = mkin(1050, 1, 1);
	check(vg_LM_Step(&r, &in) == 0 && r.phase == VG_LM_PH_WAIT, "wait holds with 1 player");

	/* Two players: PREP with a 5 s countdown. */
	in = mkin(2000, 1, 2);
	ev = vg_LM_Step(&r, &in);
	check((ev & VG_LM_EV_PREP) && r.phase == VG_LM_PH_PREP && r.phaseEnd == 7000, "wait -> prep");
	/* A player leaves in the countdown: back to WAIT. */
	in = mkin(3000, 1, 1);
	ev = vg_LM_Step(&r, &in);
	check((ev & VG_LM_EV_WAIT) && r.phase == VG_LM_PH_WAIT, "prep -> wait when too few");
	in = mkin(4000, 1, 3);
	vg_LM_Step(&r, &in);
	check(r.phase == VG_LM_PH_PREP && r.phaseEnd == 9000, "prep again");
	in = mkin(8999, 1, 3);
	check(vg_LM_Step(&r, &in) == 0, "countdown runs");
	in = mkin(9000, 1, 3);
	ev = vg_LM_Step(&r, &in);
	check((ev & VG_LM_EV_ROUND_START) && r.phase == VG_LM_PH_PLAY && r.round == 1 && r.phaseEnd == 69000, "prep -> play, round 1");

	/* The script ends the round: END with the winner. */
	check(vg_LM_EndRound(&r, 20000, 3000, VG_LM_WIN_AXIS, 4) == 1, "end round");
	check(r.phase == VG_LM_PH_END && r.winner == VG_LM_WIN_AXIS && r.mvp == 4 && r.phaseEnd == 23000, "end: winner, mvp, banner");
	check(vg_LM_EndRound(&r, 20001, 3000, VG_LM_WIN_ALLIES, -1) == 0, "end twice refused");
	in = mkin(23000, 1, 3);
	ev = vg_LM_Step(&r, &in);
	check((ev & VG_LM_EV_PREP) && r.phase == VG_LM_PH_PREP, "end -> prep");

	/* Round 2 times out once: TIMEOUT, phase stays PLAY until the glue ends it. */
	in = mkin(28000, 1, 3);
	vg_LM_Step(&r, &in);
	check(r.phase == VG_LM_PH_PLAY && r.round == 2, "round 2");
	in = mkin(88000, 1, 3);
	ev = vg_LM_Step(&r, &in);
	check((ev & VG_LM_EV_TIMEOUT) && r.phase == VG_LM_PH_PLAY, "timeout event");
	in = mkin(88050, 1, 3);
	check(!(vg_LM_Step(&r, &in) & VG_LM_EV_TIMEOUT), "timeout only once");
	check(vg_LM_EndRound(&r, 88050, 3000, VG_LM_WIN_PLAYER, -1) == 1 && r.winner == VG_LM_WIN_DRAW,
	      "player win without player = draw");
	/* Round limit 2 reached: MAPEND, OFF, and nothing restarts. */
	in = mkin(91050, 1, 3);
	ev = vg_LM_Step(&r, &in);
	check((ev & VG_LM_EV_MAPEND) && r.mapEnded && r.phase == VG_LM_PH_OFF, "round limit -> mapend");
	in = mkin(91100, 1, 3);
	check(vg_LM_Step(&r, &in) == 0 && r.phase == VG_LM_PH_OFF, "no restart after mapend");
}

static void test_abort_stop_skip(void)
{
	vg_lm_round_t r;
	vg_lm_in_t    in;
	int           ev;

	vg_LM_Reset(&r);
	in = mkin(0, 1, 2);
	vg_LM_Step(&r, &in);
	in = mkin(5000, 1, 2);
	vg_LM_Step(&r, &in);
	check(r.phase == VG_LM_PH_PLAY, "abort: playing");
	in = mkin(6000, 1, 1);
	ev = vg_LM_Step(&r, &in);
	check((ev & VG_LM_EV_ABORT) && r.phase == VG_LM_PH_END && r.winner == VG_LM_WIN_NONE, "too few players: void round");

	/* Skip the banner, then the countdown. */
	check(vg_LM_SkipPhase(&r, 6100) == 1 && r.phaseEnd == 6100, "skip banner");
	in = mkin(6100, 1, 2);
	vg_LM_Step(&r, &in);
	check(r.phase == VG_LM_PH_PREP, "-> prep");
	check(vg_LM_SkipPhase(&r, 6200) == 1, "skip countdown");
	in = mkin(6200, 1, 2);
	vg_LM_Step(&r, &in);
	check(r.phase == VG_LM_PH_PLAY && r.round == 2, "-> play at once");
	check(vg_LM_SkipPhase(&r, 6300) == 0, "no skip while playing");

	/* Deselected: STOP once, counters kept. */
	in = mkin(7000, 0, 2);
	ev = vg_LM_Step(&r, &in);
	check((ev & VG_LM_EV_STOP) && r.phase == VG_LM_PH_OFF && r.round == 2, "stop keeps the round count");
	check(vg_LM_Step(&r, &in) == 0, "stop only once");

	/* Selected again on the same map: a new game from round 1. */
	in = mkin(8000, 1, 2);
	ev = vg_LM_Step(&r, &in);
	check((ev & VG_LM_EV_BEGIN) && r.round == 0 && r.mvp == -1 && r.winner == VG_LM_WIN_NONE, "restart resets the counters");
	in = mkin(13000, 1, 2);
	vg_LM_Step(&r, &in);
	check(r.phase == VG_LM_PH_PLAY && r.round == 1, "restart plays round 1");

	/* Open clock (playMs 0): no timeout ever. */
	vg_LM_Reset(&r);
	in        = mkin(0, 1, 2);
	in.playMs = 0;
	in.prepMs = 0;
	vg_LM_Step(&r, &in);
	in.now = 100;
	vg_LM_Step(&r, &in);
	check(r.phase == VG_LM_PH_PLAY && r.phaseEnd == 0, "open clock");
	in.now = 100000000;
	check(!(vg_LM_Step(&r, &in) & VG_LM_EV_TIMEOUT), "open clock never times out");

	/* minPlayers 0 counts as 1: an empty server never starts. */
	vg_LM_Reset(&r);
	in            = mkin(0, 1, 0);
	in.minPlayers = 0;
	vg_LM_Step(&r, &in);
	check(r.phase == VG_LM_PH_WAIT, "min 0 = 1: empty server waits");
	in.players = 1;
	vg_LM_Step(&r, &in);
	check(r.phase == VG_LM_PH_PREP, "one player is enough with min 1");
}

static void test_texts(void)
{
	char buf[64];

	check(vg_LM_CleanText("a\"b\nc\x1d" "d", buf, sizeof(buf)) == 7 && !strcmp(buf, "a'b c d"), "clean: quote, newline, framing byte");
	check(vg_LM_CleanText("abcdef", buf, 4) == 3 && !strcmp(buf, "abc"), "clean: cut");
	check(vg_LM_CleanText(NULL, buf, sizeof(buf)) == 0 && !buf[0], "clean: NULL");
	check(vg_LM_LogValue("Mr \"X\"", buf, sizeof(buf)) && !strcmp(buf, "Mr_'X'"), "log value: blanks, quotes");
	check(vg_LM_LogFields("  kills=3   best=Bob\nVG_Match: fake ", buf, sizeof(buf)) && !strcmp(buf, "kills=3 best=Bob VG_Match: fake"),
	      "log fields: collapse, no newline");
	check(vg_LM_LogFields("a\"b;c", buf, sizeof(buf)) && !strcmp(buf, "a b c"), "log fields: separators");

	check(vg_LM_CvarNameOk("vg_lua_oitc_teams_lives"), "cvar ok");
	check(!vg_LM_CvarNameOk("vg_lua_"), "cvar: bare prefix");
	check(!vg_LM_CvarNameOk("vg_fun_gravity"), "cvar: other prefix");
	check(!vg_LM_CvarNameOk("vg_lua_Upper"), "cvar: upper case");
	check(!vg_LM_CvarNameOk("vg_lua_a-b"), "cvar: dash");
	check(!vg_LM_CvarNameOk("vg_lua_0123456789012345678901234567890123456789ab"), "cvar: too long");
	check(!vg_LM_CvarNameOk(NULL), "cvar: NULL");

	check(vg_LM_AutoCvar("one-in", "rounds", buf, sizeof(buf)) && !strcmp(buf, "vg_lua_one_in_rounds"), "auto cvar: dash to underscore");
	check(vg_LM_AutoCvar("abcdefghijklmnopqrstuvw", "minplayers", buf, sizeof(buf)) && strlen(buf) < VG_LM_CVAR_MAX,
	      "auto cvar: longest name fits");
	check(!vg_LM_AutoCvar("x", "rounds", buf, 8) && !buf[0], "auto cvar: buffer too small");

	check(vg_LM_ParseWinner("Axis") == VG_LM_WIN_AXIS && vg_LM_ParseWinner("ALLIES") == VG_LM_WIN_ALLIES
	      && vg_LM_ParseWinner("draw") == VG_LM_WIN_DRAW && vg_LM_ParseWinner("none") == VG_LM_WIN_NONE, "winner words");
	check(vg_LM_ParseWinner("blue") == -1 && vg_LM_ParseWinner(NULL) == -1, "bad winner words");
}

static void test_guard(void)
{
	vg_lm_guard_t g;
	int           i, r = 0, warns = 0;

	memset(&g, 0, sizeof(g));
	check(vg_LM_GuardThink(&g, 1, 0) == VG_LM_GUARD_OK, "fast call ok");
	check(vg_LM_GuardThink(&g, VG_LM_THINK_SLOW_MS, 50) == VG_LM_GUARD_WARN, "first slow call warns");
	check(vg_LM_GuardThink(&g, 0, 100) == VG_LM_GUARD_OK && g.slowRun == 0, "a fast call resets the run");
	for (i = 0; i < VG_LM_THINK_KILL_RUN; i++)
	{
		r = vg_LM_GuardThink(&g, 30, 200 + i * 50);
		if (r == VG_LM_GUARD_WARN)
		{
			warns++;
		}
	}
	check(r == VG_LM_GUARD_DISABLE, "a whole second of slow calls disables");
	check(warns == 0, "warnings are rate limited");
	memset(&g, 0, sizeof(g));
	vg_LM_GuardThink(&g, 10, 0);
	vg_LM_GuardThink(&g, 0, 10);
	check(vg_LM_GuardThink(&g, 10, VG_LM_THINK_WARN_MS + 1) == VG_LM_GUARD_WARN, "warns again after the interval");
}

int main(void)
{
	test_rounds();
	test_abort_stop_skip();
	test_texts();
	test_guard();
	printf("lua-mode core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
