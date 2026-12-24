/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_mode.c — pins the SDK-free rules of the game-mode framework
 * (src/game/bg_vg_mode.c). Why each rule exists: bg_vg_mode.h and
 * docs/GAME_MODES.md. Above all the backwards-compatibility promise of
 * v0.18.0: "vg_fun_hns 1" (server cfg or a map's .vgfun) selects Hide 'n
 * Seek exactly as before the framework, and nothing selects a mode by
 * accident.
 */

#include <stdio.h>
#include <string.h>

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

/** Selection with one legacy switch "hns"; returns the chosen name in a static buffer. */
static const char *sel(const char *mapMode, const char *srvMode, int mapVal, int srvVal)
{
	static char      out[VG_MODE_NAME_MAX];
	vg_mode_legacy_t l;

	l.mode   = "hns";
	l.mapVal = mapVal;
	l.srvVal = srvVal;
	vg_Mode_Select(mapMode, srvMode, &l, 1, out, sizeof(out));
	return out;
}

static void test_names(void)
{
	char out[VG_MODE_NAME_MAX];

	check(vg_Mode_NormName("hns", out, sizeof(out)) == VG_MODE_NAME_OK && !strcmp(out, "hns"), "plain name");
	check(vg_Mode_NormName("  HnS \n", out, sizeof(out)) == VG_MODE_NAME_OK && !strcmp(out, "hns"), "trim + lower");
	check(vg_Mode_NormName("gun-game", out, sizeof(out)) == VG_MODE_NAME_OK, "dash allowed");
	check(vg_Mode_NormName("", out, sizeof(out)) == VG_MODE_NAME_UNSET && !out[0], "empty = unset");
	check(vg_Mode_NormName("   ", out, sizeof(out)) == VG_MODE_NAME_UNSET, "blanks = unset");
	check(vg_Mode_NormName(NULL, out, sizeof(out)) == VG_MODE_NAME_UNSET, "NULL = unset");
	check(vg_Mode_NormName("none", out, sizeof(out)) == VG_MODE_NAME_NONE && !out[0], "none");
	check(vg_Mode_NormName("OFF", out, sizeof(out)) == VG_MODE_NAME_NONE, "off");
	check(vg_Mode_NormName("0", out, sizeof(out)) == VG_MODE_NAME_NONE, "0");
	check(vg_Mode_NormName("normal", out, sizeof(out)) == VG_MODE_NAME_NONE, "normal");
	/* Nothing that could break a log line, an info string or the HUD. */
	check(vg_Mode_NormName("h ns", out, sizeof(out)) == VG_MODE_NAME_BAD && !out[0], "inner blank refused");
	check(vg_Mode_NormName("^1hns", out, sizeof(out)) == VG_MODE_NAME_BAD, "colour code refused");
	check(vg_Mode_NormName("hns\\x", out, sizeof(out)) == VG_MODE_NAME_BAD, "backslash refused");
	check(vg_Mode_NormName("hns;", out, sizeof(out)) == VG_MODE_NAME_BAD, "semicolon refused");
	check(vg_Mode_NormName("h_ns", out, sizeof(out)) == VG_MODE_NAME_BAD, "underscore refused (not a legal map value)");
	check(vg_Mode_NormName("abcdefghijklmnopqrstuvwxyz", out, sizeof(out)) == VG_MODE_NAME_BAD, "too long refused");
	check(vg_Mode_NormName("abcdefghijklmnopqrstuvw", out, sizeof(out)) == VG_MODE_NAME_OK, "23 chars fit");
	check(vg_Mode_NormName("hns", out, 3) == VG_MODE_NAME_BAD, "small buffer refused");
	check(vg_Mode_NormName("hns", NULL, 8) == VG_MODE_NAME_BAD, "NULL out refused");
}

static void test_select(void)
{
	vg_mode_legacy_t l[2];
	char             out[VG_MODE_NAME_MAX];

	/* Nothing set: the normal game. */
	check(!strcmp(sel(NULL, "", -1, 0), ""), "nothing = normal game");
	check(vg_Mode_Select(NULL, "", NULL, 0, out, sizeof(out)) == 0 && !out[0], "no legacy table");
	/* Backwards compatibility: vg_fun_hns 1 alone selects hns. */
	check(!strcmp(sel(NULL, "", -1, 1), "hns"), "legacy server switch");
	check(!strcmp(sel(NULL, NULL, -1, 1), "hns"), "legacy with NULL vg_mode");
	/* adlernest_hns.vgfun: map legacy switch, unchanged server cfg. */
	check(!strcmp(sel(NULL, "", 1, 0), "hns"), "map legacy switch");
	/* The new door. */
	check(!strcmp(sel(NULL, "hns", -1, 0), "hns"), "vg_mode hns");
	check(!strcmp(sel(NULL, " HNS ", -1, 0), "hns"), "vg_mode normalised");
	check(!strcmp(sel(NULL, "gungame", -1, 1), "gungame"), "operator vg_mode beats operator legacy");
	check(!strcmp(sel(NULL, "none", -1, 1), ""), "vg_mode none beats a server legacy switch");
	/* Map settings beat the operator. */
	check(!strcmp(sel(NULL, "gungame", 1, 0), "hns"), "map legacy beats operator vg_mode");
	check(!strcmp(sel("gungame", "hns", 1, 1), "gungame"), "map vg_mode beats everything");
	check(!strcmp(sel("none", "hns", -1, 1), ""), "map vg_mode none = normal game");
	/* A map vetoes a mode through its legacy switch 0. */
	check(!strcmp(sel(NULL, "hns", 0, 1), ""), "map vg_fun_hns 0 vetoes operator's hns");
	check(!strcmp(sel(NULL, "", 0, 1), ""), "map vg_fun_hns 0 vetoes legacy hns");
	check(!strcmp(sel(NULL, "gungame", 0, 0), "gungame"), "veto only for its own mode");
	check(!strcmp(sel("hns", "", 0, 0), "hns"), "map's own vg_mode beats its veto");
	/* A broken word is not a choice: the next door decides. */
	check(!strcmp(sel("bad word", "hns", -1, 0), "hns"), "bad map value ignored");
	check(!strcmp(sel(NULL, "^1x", -1, 1), "hns"), "bad operator value falls back to legacy");
	/* Unknown but well-formed names are passed on (the game warns). */
	check(!strcmp(sel(NULL, "zombie", -1, 0), "zombie"), "unknown name passed on");
	/* Two legacy switches: the first that is on wins. */
	l[0].mode = "hns";     l[0].mapVal = -1; l[0].srvVal = 0;
	l[1].mode = "gungame"; l[1].mapVal = -1; l[1].srvVal = 1;
	check(vg_Mode_Select(NULL, "", l, 2, out, sizeof(out)) == 1 && !strcmp(out, "gungame"), "second legacy switch");
	l[0].srvVal = 1;
	check(vg_Mode_Select(NULL, "", l, 2, out, sizeof(out)) == 1 && !strcmp(out, "hns"), "first legacy wins");
	check(vg_Mode_Select(NULL, "hns", l, 2, out, 3) == 0 && !out[0], "too small output");
}

static void test_list(void)
{
	check(vg_Mode_ListAllows("", "hns"), "empty list = all");
	check(vg_Mode_ListAllows(NULL, "hns"), "NULL list = all");
	check(vg_Mode_ListAllows(" * ", "hns"), "star = all");
	check(vg_Mode_ListAllows("hns gungame", "gungame"), "blank separated");
	check(vg_Mode_ListAllows("hns,gungame", "HNS"), "comma separated, case-insensitive");
	check(!vg_Mode_ListAllows("gungame", "hns"), "not listed");
	check(!vg_Mode_ListAllows("hnsx", "hns"), "no prefix match");
	check(!vg_Mode_ListAllows("hns", ""), "empty name never");
	check(vg_Mode_ListAllows("lms, *", "hns"), "star inside a list");
}

static void test_cs(void)
{
	vg_mode_cs_t a, b;
	char         buf[128];

	memset(&a, 0, sizeof(a));
	strcpy(a.name, "hns");
	a.flags      = VG_MODE_CSF_OWNHUD;
	a.phase      = VG_MODE_PH_END;
	a.round      = 7;
	a.maxRounds  = 10;
	a.phaseEnd   = 123456;
	a.winner     = VG_MODE_WIN_ALLIES;
	a.axisWins   = 3;
	a.alliesWins = 4;
	a.mvp        = -1;
	check(vg_Mode_PackCS(buf, sizeof(buf), &a) > 0, "pack");
	check(vg_Mode_UnpackCS(buf, &b) == 1, "unpack");
	check(!strcmp(b.name, "hns") && b.flags == 1 && b.phase == VG_MODE_PH_END && b.round == 7 && b.maxRounds == 10
	      && b.phaseEnd == 123456 && b.winner == VG_MODE_WIN_ALLIES && b.axisWins == 3 && b.alliesWins == 4 && b.mvp == -1,
	      "round trip");
	check(vg_Mode_PackCS(buf, 8, &a) == 0 && !buf[0], "pack too small");
	strcpy(a.name, "^1x");
	check(vg_Mode_PackCS(buf, sizeof(buf), &a) == 0, "pack refuses a bad name");
	/* Garbage never yields a state. */
	check(!vg_Mode_UnpackCS("", &b) && !b.name[0], "empty");
	check(!vg_Mode_UnpackCS(NULL, &b), "NULL");
	check(!vg_Mode_UnpackCS("hns 0 1 2 3 4 5 6 7", &b), "too few fields");
	check(!vg_Mode_UnpackCS("HNS 0 1 2 3 4 0 6 7 -1", &b), "upper-case name");
	check(!vg_Mode_UnpackCS("hns 0 9 2 3 4 0 6 7 -1", &b), "phase out of range");
	check(!vg_Mode_UnpackCS("hns 0 1 2 3 4 9 6 7 -1", &b), "winner out of range");
	check(!vg_Mode_UnpackCS("hns 0 1 2 3 4 0 6 7 -2", &b), "mvp out of range");
	check(!vg_Mode_UnpackCS("hns 0 1 2 3 4 0 6 7 x", &b), "letter in numbers");
	check(!vg_Mode_UnpackCS("abcdefghijklmnopqrstuvwxyz 0 1 2 3 4 0 6 7 -1", &b), "long name");
	check(vg_Mode_UnpackCS("lms 0 3 1 0 0 4 0 0 5", &b) == 1 && b.winner == VG_MODE_WIN_PLAYER && b.mvp == 5, "player winner");
	/* v0.22.0: the free-for-all flag travels to cgame next to OWNHUD. */
	strcpy(a.name, "oitc");
	a.flags = VG_MODE_CSF_FFA;
	check(vg_Mode_PackCS(buf, sizeof(buf), &a) > 0 && vg_Mode_UnpackCS(buf, &b) == 1 && (b.flags & VG_MODE_CSF_FFA)
	      && !(b.flags & VG_MODE_CSF_OWNHUD), "ffa flag round trip");
	a.flags = VG_MODE_CSF_FFA | VG_MODE_CSF_OWNHUD;
	check(vg_Mode_PackCS(buf, sizeof(buf), &a) > 0 && vg_Mode_UnpackCS(buf, &b) == 1 && b.flags == 3, "both flags");
}

/* v0.22.0: free-for-all modes (One in the Chamber, LMS _teams 0) treat
 * team mates as rivals: no teamkill, no complaint, normal obituary. */
static void test_ffa(void)
{
	check(vg_Mode_FfaDecide(1, -1) == 1, "flag: always free-for-all");
	check(vg_Mode_FfaDecide(1, 0) == 1, "flag beats the hook");
	check(vg_Mode_FfaDecide(0, 1) == 1, "hook yes (LMS _teams 0)");
	check(vg_Mode_FfaDecide(0, 0) == 0, "hook no (LMS _teams 1)");
	check(vg_Mode_FfaDecide(0, -1) == 0, "no flag, no hook: team mode");
	check(vg_Mode_TeamKill(0, 0, 0) == 0 && vg_Mode_TeamKill(0, 1, 0) == 0, "enemies never");
	check(vg_Mode_TeamKill(1, 0, 0) == 1, "team mate in a team mode: teamkill");
	check(vg_Mode_TeamKill(1, 1, 0) == 0, "team mate in free-for-all: normal kill");
	check(vg_Mode_TeamKill(1, 1, 1) == 1, "swap places stays a team thing");
	check(vg_Mode_TeamKill(1, 0, 1) == 1, "swap places in a team mode");
}

/* v0.22.0: the Omni-bot balance hand-over reads both bot-state formats
 * (bare value: Duel / Zombie / OITC; "<want> <min> <max> <bal>": HnS). */
static void test_botstate(void)
{
	char out[64];

	check(vg_Mode_BotStateBalance("1", 0) == 1 && vg_Mode_BotStateBalance("0", 0) == 0, "bare value");
	check(vg_Mode_BotStateBalance("-1", 0) == -1, "bare unknown stays -1 (restore leaves it alone)");
	check(vg_Mode_BotStateBalance("", 0) == VG_BOTSTATE_BAL_UNKNOWN && vg_Mode_BotStateBalance(NULL, 1) == VG_BOTSTATE_BAL_UNKNOWN,
	      "nothing saved");
	check(vg_Mode_BotStateBalance("1 4 8 1", 1) == 1 && vg_Mode_BotStateBalance("0 -1 -1 0", 1) == 0, "hns balance");
	check(vg_Mode_BotStateBalance("1 -2 -2 -2", 1) == VG_BOTSTATE_BAL_UNKNOWN, "hns unreadable");
	check(vg_Mode_BotStateBalance("1 4 8 -3", 1) == VG_BOTSTATE_BAL_UNKNOWN, "hns already handed over");
	check(vg_Mode_BotStateBalance("1 4 8", 1) == VG_BOTSTATE_BAL_UNKNOWN, "hns too few fields");
	check(vg_Mode_BotStateBalance("1 4 8 1 x", 1) == VG_BOTSTATE_BAL_UNKNOWN, "hns trailing garbage");
	check(vg_Mode_BotStateDropBalance("1 4 8 1", out, sizeof(out)) && !strcmp(out, "1 4 8 -3"), "drop keeps want/min/max");
	check(vg_Mode_BotStateDropBalance("0 -1 -1 0", out, sizeof(out)) && !strcmp(out, "0 -1 -1 -3"), "drop with bots 0");
	check(!vg_Mode_BotStateDropBalance("1", out, sizeof(out)) && !out[0], "drop refuses the bare format");
	check(!vg_Mode_BotStateDropBalance("1 4 8 1", out, 5) && !out[0], "drop: out too small");
	{
		int w = 9, mn = 9, mx = 9, bal = 9;

		check(vg_Mode_BotStateCounts("0 4 8 1", &w, &mn, &mx, &bal) && w == 0 && mn == 4 && mx == 8 && bal == 1,
		      "counts: all four");
		w = 9;
		check(!vg_Mode_BotStateCounts("1", &w, &mn, &mx, &bal) && w == 9, "counts: bare value is not a 4-number state");
		check(!vg_Mode_BotStateCounts(NULL, &w, &mn, &mx, &bal), "counts: NULL");
	}
}

static void test_winner(void)
{
	check(vg_Mode_MapWinner(3, 2) == VG_MODE_WIN_AXIS, "axis");
	check(vg_Mode_MapWinner(2, 3) == VG_MODE_WIN_ALLIES, "allies");
	check(vg_Mode_MapWinner(2, 2) == VG_MODE_WIN_DRAW, "draw");
	check(vg_Mode_MapWinner(0, 0) == VG_MODE_WIN_DRAW, "0:0 draw");
	check(!strcmp(vg_Mode_WinWord(VG_MODE_WIN_AXIS), "axis") && !strcmp(vg_Mode_WinWord(VG_MODE_WIN_DRAW), "draw")
	      && !strcmp(vg_Mode_WinWord(99), "none"), "log words");
	check(vg_Mode_BuiltinDisplayName("hns") && !strcmp(vg_Mode_BuiltinDisplayName("HNS"), "Hide 'n Seek"), "hns display name");
	/* Zombie (g_vg_mode_zombie.c): cgame shows its display name too. */
	check(vg_Mode_BuiltinDisplayName("zombie") && !strcmp(vg_Mode_BuiltinDisplayName("zombie"), "Zombie"), "zombie display name");
	/* Trickjump (g_vg_mode_trickjump.c) as well. */
	check(vg_Mode_BuiltinDisplayName("trickjump") && !strcmp(vg_Mode_BuiltinDisplayName("trickjump"), "Trickjump"), "trickjump display name");
	/* Last Man Standing and 1v1 Duel (g_vg_mode_lms.c, g_vg_mode_duel.c). */
	check(vg_Mode_BuiltinDisplayName("lms") && !strcmp(vg_Mode_BuiltinDisplayName("LMS"), "Last Man Standing"), "lms display name");
	check(vg_Mode_BuiltinDisplayName("duel") && !strcmp(vg_Mode_BuiltinDisplayName("duel"), "1v1 Duel"), "duel display name");
	/* One in the Chamber (g_vg_mode_oitc.c, v0.22.0). */
	check(vg_Mode_BuiltinDisplayName("oitc") && !strcmp(vg_Mode_BuiltinDisplayName("OITC"), "One in the Chamber"), "oitc display name");
	/* Team Deathmatch (g_vg_mode_tdm.c). */
	check(vg_Mode_BuiltinDisplayName("tdm") && !strcmp(vg_Mode_BuiltinDisplayName("TDM"), "Team Deathmatch"), "tdm display name");
	check(vg_Mode_BuiltinDisplayName("dm") && !strcmp(vg_Mode_BuiltinDisplayName("DM"), "Deathmatch"), "dm display name");
	/* Juggernaut (g_vg_mode_juggernaut.c). */
	check(vg_Mode_BuiltinDisplayName("juggernaut") && !strcmp(vg_Mode_BuiltinDisplayName("Juggernaut"), "Juggernaut"), "juggernaut display name");
	/* Freeze Tag (g_vg_mode_freezetag.c): cgame's intermission reads it. */
	check(vg_Mode_BuiltinDisplayName("freezetag") && !strcmp(vg_Mode_BuiltinDisplayName("FreezeTag"), "Freeze Tag"), "freezetag display name");
	/* Blueprint (g_vg_mode_blueprint.c): HUD and intermission bar. */
	check(vg_Mode_BuiltinDisplayName("blueprint") && !strcmp(vg_Mode_BuiltinDisplayName("BluePrint"), "Blueprint"), "blueprint display name");
	check(vg_Mode_BuiltinDisplayName("oitc-teams") == NULL, "the Lua example's name is not built in");
	check(vg_Mode_BuiltinDisplayName("nosuch") == NULL && vg_Mode_BuiltinDisplayName(NULL) == NULL, "unknown display name");
}

/* fix in v0.19.0: the HUD round clock never goes negative (was "-12:-3" in
 * Gun Game / Hide 'n Seek with timelimit 0) */
static void test_clock(void)
{
	int up = -1;

	check(vg_Mode_RoundClockSecs(0, 723000, &up) == 723 && up == 1, "no timelimit counts up (12:03 played)");
	check(vg_Mode_RoundClockSecs(-60000, 5000, &up) == 5 && up == 1, "negative timelimit counts up");
	check(vg_Mode_RoundClockSecs(600000, 59500, &up) == 540 && up == 0, "10 min limit counts down");
	check(vg_Mode_RoundClockSecs(600000, 600000, NULL) == 0, "limit reached -> 0");
	check(vg_Mode_RoundClockSecs(600000, 900000, NULL) == 0, "overtime -> 0, not negative");
	check(vg_Mode_RoundClockSecs(0, -2500, NULL) == 0, "clock before level start -> 0");
	check(vg_Mode_RoundClockSecs(600000, -2500, NULL) == 600, "full limit before level start");
}

/*
 * v0.22.0 map clock (bg_vg_mode.h "Map clock"). The owner's wish: with
 * Hide 'n Seek on, the map's 30 minutes must not cut the rounds short;
 * the scenarios below are the ones the rig test plays on oasis.
 */
static void test_mapclock_kind(void)
{
	check(vg_Mode_MapClockKind(-1, 8) == VG_MODE_CLOCK_MAP, "kind: -1 keeps the map clock");
	check(vg_Mode_MapClockKind(-7, 8) == VG_MODE_CLOCK_MAP, "kind: any negative keeps the map clock (typo-safe)");
	check(vg_Mode_MapClockKind(0, 8) == VG_MODE_CLOCK_OFF, "kind: 0 with a round limit = no map clock");
	check(vg_Mode_MapClockKind(0, 0) == VG_MODE_CLOCK_FALLBACK, "kind: 0 without a round limit falls back (map would never end)");
	check(vg_Mode_MapClockKind(0, -3) == VG_MODE_CLOCK_FALLBACK, "kind: a bogus negative round limit is no limit");
	check(vg_Mode_MapClockKind(20, 0) == VG_MODE_CLOCK_MINUTES, "kind: N minutes need no round limit");
	check(vg_Mode_MapClockKind(20, 8) == VG_MODE_CLOCK_MINUTES, "kind: N minutes with a round limit");
}

static void test_mapclock_step(void)
{
	vg_mode_clock_t c;
	const int       map30 = 30 * 60000;

	/* No mode / -1 all map long: the cvar applies, never an override. */
	vg_Mode_ClockReset(&c);
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MAP, -1, map30, 0) == VG_MODE_CLOCK_USE_CVAR, "step: map clock untouched at start");
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MAP, -1, map30, 3600000) == VG_MODE_CLOCK_USE_CVAR, "step: map clock untouched later");
	check(c.givenBackMs == -1 && !c.owned, "step: nothing given back without an owner");

	/* HnS from the map start with maptime 0: no clock. */
	vg_Mode_ClockReset(&c);
	vg_Mode_ClockSelect(&c, 0);
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_OFF, 0, map30, 0) == 0, "step: maptime 0 = no clock");
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_OFF, 0, map30, 45 * 60000) == 0, "step: still no clock after 45 min (beyond the map's 30)");
	/* ... switched off after 45 min: the map clock restarts with the
	 * full 30 minutes from now. */
	vg_Mode_ClockSelect(&c, 45 * 60000);
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MAP, -1, map30, 45 * 60000) == 75 * 60000, "step: mode off -> full map time from now");
	check(c.givenBackMs == 45 * 60000 && !c.owned, "step: given-back moment remembered");
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MAP, -1, map30, 50 * 60000) == 75 * 60000, "step: the restarted limit stays put");
	/* rcon timelimit 10 after the hand-back: counts from the hand-back. */
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MAP, -1, 10 * 60000, 50 * 60000) == 55 * 60000, "step: a new timelimit counts from the hand-back");
	/* A map without a timelimit stays without one. */
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MAP, -1, 0, 50 * 60000) == 0, "step: timelimit 0 after the hand-back = no clock");

	/* N minutes, switched on mid-map at 12 min: N counts from 12. */
	vg_Mode_ClockReset(&c);
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MAP, -1, map30, 12 * 60000) == VG_MODE_CLOCK_USE_CVAR, "step: normal game first");
	vg_Mode_ClockSelect(&c, 12 * 60000);
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MINUTES, 20, map30, 12 * 60000) == 32 * 60000, "step: maptime 20 from the switch at 12 min");
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MINUTES, 25, map30, 13 * 60000) == 37 * 60000, "step: a changed N still counts from the mode start");
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MINUTES, 99999, map30, 13 * 60000) == 12 * 60000 + VG_MODE_MAPTIME_MAX * 60000,
	      "step: N clamped to the maximum");

	/* HnS (0) -> Zombie (-1) directly: the clock is given back at the switch. */
	vg_Mode_ClockReset(&c);
	vg_Mode_ClockSelect(&c, 0);
	(void)vg_Mode_ClockStep(&c, VG_MODE_CLOCK_OFF, 0, map30, 20 * 60000);
	vg_Mode_ClockSelect(&c, 20 * 60000);
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MAP, -1, map30, 20 * 60000) == 50 * 60000, "step: HnS -> zombie(-1): full map time from the switch");
	/* ... and Zombie (N=10) after that, at 22 min: 10 from its own start. */
	vg_Mode_ClockSelect(&c, 22 * 60000);
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MINUTES, 10, map30, 22 * 60000) == 32 * 60000, "step: next mode's N from its own start");

	/* HnS (0) -> Zombie (0): still no clock, nothing given back. */
	vg_Mode_ClockReset(&c);
	vg_Mode_ClockSelect(&c, 0);
	(void)vg_Mode_ClockStep(&c, VG_MODE_CLOCK_OFF, 0, map30, 5 * 60000);
	vg_Mode_ClockSelect(&c, 5 * 60000);
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_OFF, 0, map30, 5 * 60000) == 0 && c.givenBackMs == -1, "step: off -> off keeps no clock");

	/* Unsafe 0 at start (maxrounds 0): the plain map clock, no override. */
	vg_Mode_ClockReset(&c);
	vg_Mode_ClockSelect(&c, 0);
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_FALLBACK, 0, map30, 0) == VG_MODE_CLOCK_USE_CVAR, "step: fallback at start = the cvar");
	/* ... but an admin who sets maxrounds 0 after 40 min of no clock gets
	 * the clock back from that moment (not an instant map end). */
	vg_Mode_ClockReset(&c);
	vg_Mode_ClockSelect(&c, 0);
	(void)vg_Mode_ClockStep(&c, VG_MODE_CLOCK_OFF, 0, map30, 40 * 60000);
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_FALLBACK, 0, map30, 40 * 60000) == 70 * 60000, "step: fallback mid-map restarts the clock");

	/* Selection in the warmup (negative elapsed) counts as the start. */
	vg_Mode_ClockReset(&c);
	vg_Mode_ClockSelect(&c, -5000);
	check(c.startMs == 0, "select: negative elapsed = start");
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MINUTES, 5, map30, -5000) == 5 * 60000, "step: N from the start");

	/* Overflow: a huge map limit after a hand-back saturates. */
	vg_Mode_ClockReset(&c);
	c.owned = 1;
	check(vg_Mode_ClockStep(&c, VG_MODE_CLOCK_MAP, -1, 0x7fffffff, 1000) == 0x7fffffff, "step: saturating add");
}

static void test_mapclock_cs(void)
{
	check(vg_Mode_ClockMinutes(NULL, 30.f) == 30.f, "cs: no key = serverinfo");
	check(vg_Mode_ClockMinutes("", 30.f) == 30.f, "cs: empty = serverinfo");
	check(vg_Mode_ClockMinutes("0", 30.f) == 0.f, "cs: 0 = no clock");
	check(vg_Mode_ClockMinutes("1800000", 0.f) == 30.f, "cs: 1800000 ms = 30 min");
	check(vg_Mode_ClockMinutes("90000", 30.f) == 1.5f, "cs: 90 s = 1.5 min");
	check(vg_Mode_ClockMinutes("-5", 30.f) == 30.f, "cs: a sign is malformed");
	check(vg_Mode_ClockMinutes("12a", 30.f) == 30.f, "cs: garbage is ignored");
	check(vg_Mode_ClockMinutes("99999999999999", 30.f) == 30.f, "cs: overflow is ignored");
	check(vg_Mode_ClockMinutes("2147483647", 30.f) > 35000.f, "cs: INT_MAX parses");
}

int main(void)
{
	test_names();
	test_select();
	test_list();
	test_cs();
	test_botstate();
	test_ffa();
	test_winner();
	test_clock();
	test_mapclock_kind();
	test_mapclock_step();
	test_mapclock_cs();
	printf("game-mode core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
