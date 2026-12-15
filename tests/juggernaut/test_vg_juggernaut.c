/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_juggernaut.c — pins the SDK-free Juggernaut rules
 * (src/game/bg_vg_juggernaut.c): the settings table and its clamps, the
 * weapon word, the buff arithmetic (tougher skin, harder hits, speed,
 * score-per-second, win score, the clock-end winner) and the "vgj"
 * configstring round-trip. Why each rule exists: bg_vg_juggernaut.h and
 * docs/GAME_MODES.md "Juggernaut".
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bg_vg_juggernaut.h"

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

	check(vg_Jug_Setting(-1) == NULL && vg_Jug_Setting(VG_JUG_NUM_SETTINGS) == NULL, "setting out of range");
	for (i = 0; i < VG_JUG_NUM_SETTINGS; i++)
	{
		const vg_jug_setting_def_t *d = vg_Jug_Setting(i);
		int                        def;

		check(d && !strncmp(d->cvar, "vg_mode_jug_", 12), "cvar prefix vg_mode_jug_");
		/* Map keys (g_vg_funmap_core.c) have room for 47 characters. */
		check(d && strlen(d->cvar) < 48, "cvar name fits a map key");
		check(d && d->min <= d->max, "min <= max");
		def = d ? atoi(d->def) : 0;
		check(d && d->min <= def && def <= d->max, "default inside the clamp");
	}
	/* The map clock is appended last, -1 (the map's own timelimit) by
	 * default, so a server that never heard of it plays as before. */
	check(VG_JUG_MAPTIME == VG_JUG_NUM_SETTINGS - 1, "maptime appended at the end");
	check(!strcmp(vg_Jug_Setting(VG_JUG_MAPTIME)->def, "-1"), "maptime -1 (map timelimit) by default");
	check(!strcmp(vg_Jug_Setting(VG_JUG_MAPTIME)->cvar, "vg_mode_jug_maptime"), "maptime cvar name");
	check(!strcmp(vg_Jug_Setting(VG_JUG_HEALTH)->def, "250"), "250 health by default");
	check(!strcmp(vg_Jug_Setting(VG_JUG_MINPLAYERS)->def, "2"), "two players by default");
}

static void test_clamp(void)
{
	check(vg_Jug_Clamp(VG_JUG_HEALTH, 10) == 50, "health clamps up to min 50");
	check(vg_Jug_Clamp(VG_JUG_HEALTH, 99999) == 5000, "health clamps down to max 5000");
	check(vg_Jug_Clamp(VG_JUG_HEALTH, 300) == 300, "health inside range kept");
	check(vg_Jug_Clamp(VG_JUG_DMG_TAKEN, 0) == 5, "dmg_taken min 5");
	check(vg_Jug_Clamp(VG_JUG_MAPTIME, -5) == -1, "maptime min -1");
	check(vg_Jug_Clamp(-1, 7) == 0 && vg_Jug_Clamp(VG_JUG_NUM_SETTINGS, 7) == 0, "bad index clamps to 0");
}

static void test_weapon(void)
{
	check(vg_Jug_WeaponWord("flamer") == VG_JUG_W_FLAMER, "flamer");
	check(vg_Jug_WeaponWord("  FLAMER  ") == VG_JUG_W_FLAMER, "flamer trimmed + case-folded");
	check(vg_Jug_WeaponWord("stock") == VG_JUG_W_STOCK, "stock keeps the loadout");
	check(vg_Jug_WeaponWord("mg") == VG_JUG_W_MG && vg_Jug_WeaponWord("mg42") == VG_JUG_W_MG, "mg / mg42");
	check(vg_Jug_WeaponWord("panzer") == VG_JUG_W_PANZER, "panzer");
	check(vg_Jug_WeaponWord("venom") == VG_JUG_W_VENOM, "venom");
	check(vg_Jug_WeaponWord(NULL) == VG_JUG_W_FLAMER, "NULL -> default flamer");
	check(vg_Jug_WeaponWord("blabla") == VG_JUG_W_FLAMER, "typo -> default flamer");
	check(!strcmp(vg_Jug_WeaponName(VG_JUG_W_PANZER), "panzer"), "weapon name panzer");
	check(!strcmp(vg_Jug_WeaponName(VG_JUG_W_STOCK), "stock"), "weapon name stock");
}

static void test_buffs(void)
{
	/* max health: the Juggernaut gets its configured max, others the stock. */
	check(vg_Jug_MaxHealth(1, 140, 250) == 250, "jug gets configured max health");
	check(vg_Jug_MaxHealth(0, 140, 250) == 140, "non-jug keeps the stock max");

	/* tougher skin: 70% of incoming, floor 1, non-positive passes through. */
	check(vg_Jug_DamageTaken(100, 70) == 70, "dmg_taken 70%");
	check(vg_Jug_DamageTaken(1, 5) == 1, "dmg_taken floors at 1 (stays killable)");
	check(vg_Jug_DamageTaken(0, 50) == 0 && vg_Jug_DamageTaken(-5, 50) == -5, "non-positive damage passes through");

	/* harder hits: 150% outgoing, floor 1. */
	check(vg_Jug_DamageDealt(20, 150) == 30, "dmg_dealt 150%");
	check(vg_Jug_DamageDealt(1, 25) == 1, "dmg_dealt floors at 1");

	/* speed scale. */
	check(vg_Jug_SpeedScale(320, 110) == 352, "speed 110% of 320");
	check(vg_Jug_SpeedScale(320, 50) == 160, "speed 50% of 320");

	/* score for time held: whole seconds only. */
	check(vg_Jug_ScoreForHeldMs(2500, 2) == 4, "2.5s at 2/s = 4 (whole seconds)");
	check(vg_Jug_ScoreForHeldMs(999, 5) == 0, "under a second earns nothing yet");
	check(vg_Jug_ScoreForHeldMs(5000, 0) == 0 && vg_Jug_ScoreForHeldMs(-1, 3) == 0, "no per-sec / negative -> 0");

	/* win test: 0 win score never wins (the clock decides). */
	check(vg_Jug_IsWin(100, 100) == 1 && vg_Jug_IsWin(101, 100) == 1, "reaching the win score wins");
	check(vg_Jug_IsWin(99, 100) == 0, "below the win score does not win");
	check(vg_Jug_IsWin(99999, 0) == 0, "win score 0 never wins (clock decides)");
}

static void test_winner(void)
{
	int a[4];
	int b[3];
	int c[3];

	a[0] = 10; a[1] = 42; a[2] = 7; a[3] = -1;   /* slot 3 not playing */
	check(vg_Jug_WinnerByScore(a, 4) == 1, "highest score wins the clock end");

	b[0] = 5; b[1] = 5; b[2] = 3;                /* tie for the top */
	check(vg_Jug_WinnerByScore(b, 3) == -1, "a top tie is a draw");

	c[0] = -1; c[1] = -1; c[2] = -1;             /* nobody playing */
	check(vg_Jug_WinnerByScore(c, 3) == -1, "nobody playing -> draw");
	check(vg_Jug_WinnerByScore(NULL, 0) == -1, "n<=0 -> draw");
}

static void test_configstring(void)
{
	vg_jug_cs_t s, r;
	char        buf[64];
	int         len;

	memset(&s, 0, sizeof(s));
	s.jug = 3; s.jugScore = 42; s.winScore = 100;
	s.weapon = VG_JUG_W_FLAMER; s.leader = 3; s.leaderScore = 42;

	len = vg_Jug_PackCS(buf, sizeof(buf), &s);
	check(len > 0 && (int)strlen(buf) == len, "pack returns the length");
	check(vg_Jug_UnpackCS(buf, &r) == 1, "unpack succeeds");
	check(r.jug == 3 && r.jugScore == 42 && r.winScore == 100
	      && r.weapon == VG_JUG_W_FLAMER && r.leader == 3 && r.leaderScore == 42, "round-trip keeps every field");

	/* "no Juggernaut yet" (jug -1, leader -1) round-trips. */
	memset(&s, 0, sizeof(s));
	s.jug = -1; s.leader = -1; s.winScore = 0; s.weapon = VG_JUG_W_STOCK;
	check(vg_Jug_PackCS(buf, sizeof(buf), &s) > 0 && vg_Jug_UnpackCS(buf, &r) == 1
	      && r.jug == -1 && r.leader == -1 && r.winScore == 0, "no-jug state round-trips");

	/* garbage and partial strings give an empty, safe state. */
	check(vg_Jug_UnpackCS("", &r) == 0 && r.jug == -1, "empty input -> 0, jug -1");
	check(vg_Jug_UnpackCS("3 42 100", &r) == 0, "too few fields -> 0");
	check(vg_Jug_UnpackCS("3 42 100 1 3 42 99", &r) == 0, "trailing garbage -> 0");
	check(vg_Jug_UnpackCS("x y z", &r) == 0, "non-numeric -> 0");

	/* out-of-range fields are rejected by both pack and unpack. */
	memset(&s, 0, sizeof(s));
	s.jug = 99; s.weapon = VG_JUG_W_STOCK;   /* jug slot out of range */
	check(vg_Jug_PackCS(buf, sizeof(buf), &s) == 0, "pack rejects a bad slot");
	check(vg_Jug_UnpackCS("3 42 100 9 3 42", &r) == 0, "unpack rejects a bad weapon id");

	/* a too-small buffer never overflows: returns 0, empties out. A valid
	 * state, so the 0 is the buffer check and not the range check. */
	memset(&s, 0, sizeof(s));
	s.jug = 3; s.jugScore = 42; s.winScore = 100;
	s.weapon = VG_JUG_W_FLAMER; s.leader = 3; s.leaderScore = 42;
	check(vg_Jug_PackCS(buf, 3, &s) == 0 && buf[0] == '\0', "too-small buffer -> 0");
}

int main(void)
{
	test_settings();
	test_clamp();
	test_weapon();
	test_buffs();
	test_winner();
	test_configstring();

	printf("vg_juggernaut: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
