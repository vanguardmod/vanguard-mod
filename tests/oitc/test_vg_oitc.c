/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_oitc.c — pins the SDK-free One in the Chamber rules
 * (src/game/bg_vg_oitc.c) and the way the mode drives Last Man
 * Standing's round machine (src/game/bg_vg_lms.c). Why each rule
 * exists: bg_vg_oitc.h and docs/GAME_MODES.md "One in the Chamber".
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bg_vg_oitc.h"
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

static void test_settings(void)
{
	int i;

	check(vg_OITC_Setting(-1) == NULL && vg_OITC_Setting(VG_OITC_NUM_SETTINGS) == NULL, "setting out of range");
	for (i = 0; i < VG_OITC_NUM_SETTINGS; i++)
	{
		const vg_oitc_setting_def_t *d = vg_OITC_Setting(i);
		int                         def;

		check(d && !strncmp(d->cvar, "vg_mode_oitc_", 13), "cvar prefix vg_mode_oitc_");
		/* Map keys (g_vg_funmap_core.c) have room for 47 characters. */
		check(d && strlen(d->cvar) < 48, "cvar name fits a map key");
		def = d ? atoi(d->def) : 0;
		check(d && d->min <= def && def <= d->max, "default inside the clamp");
	}
	check(!strcmp(vg_OITC_Setting(VG_OITC_LIVES)->def, "3"), "three lives by default");
	/* v0.22.0 map clock: -1 (the map's own timelimit) by default, so a
	 * server that never heard of it plays exactly as before; appended last
	 * (older indices unchanged), range -1 .. a day. */
	check(VG_OITC_MAPTIME == VG_OITC_NUM_SETTINGS - 1, "maptime appended at the end");
	check(!strcmp(vg_OITC_Setting(VG_OITC_MAPTIME)->def, "-1"), "maptime -1 (map timelimit) by default");
	check(!strcmp(vg_OITC_Setting(VG_OITC_MAPTIME)->cvar, "vg_mode_oitc_maptime"), "maptime cvar name");
	check(vg_OITC_Clamp(VG_OITC_MAPTIME, -9) == -1 && vg_OITC_Clamp(VG_OITC_MAPTIME, 99999) == 1440, "maptime clamp -1 .. 1440");
	check(!strcmp(vg_OITC_Setting(VG_OITC_BULLETS)->def, "1"), "one bullet by default");
	check(!strcmp(vg_OITC_Setting(VG_OITC_REFUND)->def, "1"), "a kill refunds one bullet by default");
	check(!strcmp(vg_OITC_Setting(VG_OITC_KNIFE)->def, "1"), "stock knife by default");
	check(!strcmp(vg_OITC_Setting(VG_OITC_HEADSHOT)->def, "0"), "every pistol hit kills by default");
	check(vg_OITC_Clamp(VG_OITC_LIVES, 0) == 1, "at least one life");
	check(vg_OITC_Clamp(VG_OITC_LIVES, 50) == 9, "lives fit one configstring digit");
	check(vg_OITC_Clamp(VG_OITC_BULLETS, 0) == 1, "never an empty pistol at spawn");
	check(vg_OITC_Clamp(VG_OITC_BULLETS, 99) == 8, "bullets up to one magazine");
	check(vg_OITC_Clamp(VG_OITC_REFUND, 0) == 0, "refund may be off");
	check(vg_OITC_Clamp(VG_OITC_KNIFE, 7) == 2, "knife is 0/1/2");
	check(vg_OITC_Clamp(VG_OITC_HEADSHOT, 3) == 1, "headshot is 0/1");
	check(vg_OITC_Clamp(VG_OITC_MINPLAYERS, 1) == 2, "a round needs two players");
	check(vg_OITC_Clamp(VG_OITC_ROUNDTIME, 0) == 0, "round clock may be off");
	check(vg_OITC_Clamp(-1, 7) == 0, "bad index");
	check(!strcmp(VG_OITC_DEF_WEAPON, "pistol"), "team pistols by default");
}

static void test_weapon(void)
{
	check(vg_OITC_WeaponWord("pistol") == VG_OITC_W_TEAM, "pistol word");
	check(vg_OITC_WeaponWord(" Luger ") == VG_OITC_W_LUGER, "luger, trimmed and any case");
	check(vg_OITC_WeaponWord("COLT") == VG_OITC_W_COLT, "colt any case");
	check(vg_OITC_WeaponWord("panzer") == VG_OITC_W_TEAM, "a typo is the team pistol");
	check(vg_OITC_WeaponWord("") == VG_OITC_W_TEAM && vg_OITC_WeaponWord(NULL) == VG_OITC_W_TEAM, "empty is the team pistol");
	check(vg_OITC_WeaponWord("lugerx") == VG_OITC_W_TEAM, "no prefix match");
	check(vg_OITC_PistolFor(VG_OITC_W_TEAM, 1) == VG_OITC_W_LUGER, "Axis: Luger");
	check(vg_OITC_PistolFor(VG_OITC_W_TEAM, 2) == VG_OITC_W_COLT, "Allies: Colt");
	check(vg_OITC_PistolFor(VG_OITC_W_TEAM, 0) == VG_OITC_W_LUGER, "no team: still a pistol");
	check(vg_OITC_PistolFor(VG_OITC_W_COLT, 1) == VG_OITC_W_COLT, "colt for the Axis too");
	check(vg_OITC_PistolFor(VG_OITC_W_LUGER, 2) == VG_OITC_W_LUGER, "luger for the Allies too");
	check(!strcmp(vg_OITC_WeaponName(VG_OITC_W_TEAM), "pistol") && !strcmp(vg_OITC_WeaponName(VG_OITC_W_COLT), "colt")
	      && !strcmp(vg_OITC_WeaponName(VG_OITC_W_LUGER), "luger") && !strcmp(vg_OITC_WeaponName(42), "pistol"), "log words");
}

static void test_refund(void)
{
	check(vg_OITC_Refund(0, 1, 8) == 1, "empty + 1");
	check(vg_OITC_Refund(1, 1, 8) == 2, "a missed-free kill stacks");
	check(vg_OITC_Refund(7, 3, 8) == 8, "capped at the magazine");
	check(vg_OITC_Refund(8, 1, 8) == 8, "full stays full");
	check(vg_OITC_Refund(0, 0, 8) == 0, "refund off");
	check(vg_OITC_Refund(-3, 1, 8) == 1, "a broken clip counts as empty");
	check(vg_OITC_Refund(9, 1, 8) == 9, "a refund never takes bullets");
	check(vg_OITC_Refund(0, 1, 0) == 0, "no magazine size, no refund");
}

static void test_hits(void)
{
	/* kind, take, health, head, headOnly, knifeMode */
	check(vg_OITC_HitTake(VG_OITC_HIT_PISTOL, 18, 140, 0, 0, 1) == 140, "pistol body hit kills a full medic");
	check(vg_OITC_HitTake(VG_OITC_HIT_PISTOL, 200, 100, 1, 0, 1) == 200, "never less than the stock damage");
	check(vg_OITC_HitTake(VG_OITC_HIT_PISTOL, 18, 100, 0, 1, 1) == 0, "headshot-only: body hit is a miss");
	check(vg_OITC_HitTake(VG_OITC_HIT_PISTOL, 36, 100, 1, 1, 1) == 100, "headshot-only: head hit kills");
	check(vg_OITC_HitTake(VG_OITC_HIT_KNIFE, 10, 100, 0, 0, 1) == 10, "stock knife keeps its damage");
	check(vg_OITC_HitTake(VG_OITC_HIT_KNIFE, 10, 100, 0, 1, 1) == 10, "headshot-only does not touch the knife");
	check(vg_OITC_HitTake(VG_OITC_HIT_KNIFE, 10, 100, 0, 0, 2) == 100, "knife 2: a knife hit kills");
	check(vg_OITC_HitTake(VG_OITC_HIT_OTHER, 3, 100, 0, 1, 2) == 3, "hurry-up / falls unchanged");
}

static void test_timewinner(void)
{
	vg_oitc_rank_t p[3];

	check(vg_OITC_TimeWinner(NULL, 0) == -1, "nobody: draw");
	p[0].slot = 4;
	p[0].lives = 2;
	p[0].kills = 0;
	p[1].slot = 7;
	p[1].lives = 3;
	p[1].kills = 0;
	p[2].slot = 9;
	p[2].lives = 1;
	p[2].kills = 6;
	check(vg_OITC_TimeWinner(p, 3) == 7, "most lives wins");
	p[0].lives = 3;
	p[0].kills = 2;
	check(vg_OITC_TimeWinner(p, 3) == 4, "equal lives: more kills wins");
	p[1].kills = 2;
	check(vg_OITC_TimeWinner(p, 3) == -1, "equal lives and kills: draw");
	p[2].lives = 4;
	check(vg_OITC_TimeWinner(p, 3) == 9, "a later leader breaks the tie");
	check(vg_OITC_TimeWinner(p, 1) == 4, "a single survivor wins");
}

static void test_cs(void)
{
	vg_oitc_cs_t a, b;
	char         buf[256];
	int          len;

	memset(&a, 0, sizeof(a));
	a.left   = 3;
	a.total  = 5;
	a.hurry  = 1;
	a.dmg    = 4;
	a.tick   = 1;
	a.lives  = 3;
	a.winner = -1;
	a.rules  = VG_OITC_CSF_HEADSHOT | VG_OITC_CSF_KNIFEKILLS;
	a.n      = 4;
	a.lv[0]  = 2;
	a.lv[1]  = -1;
	a.lv[2]  = 0;
	a.lv[3]  = 9;
	a.kl[0]  = 1;
	a.kl[1]  = -1;
	a.kl[2]  = 12;
	a.kl[3]  = 99;
	len      = vg_OITC_PackCS(buf, sizeof(buf), &a);
	check(len > 0 && !strcmp(buf, "3 5 1 4 1 3 -1 9 2-09 1-cz"), "pack");
	check(vg_OITC_UnpackCS(buf, &b) == 1, "unpack");
	check(b.left == 3 && b.total == 5 && b.hurry == 1 && b.dmg == 4 && b.tick == 1 && b.lives == 3 && b.winner == -1 && b.rules == 9, "round trip ints");
	check(b.n == 4 && vg_OITC_CSLives(&b, 0) == 2 && vg_OITC_CSLives(&b, 1) == -1 && vg_OITC_CSLives(&b, 2) == 0
	      && vg_OITC_CSLives(&b, 3) == 9, "round trip lives");
	check(vg_OITC_CSKills(&b, 0) == 1 && vg_OITC_CSKills(&b, 1) == -1 && vg_OITC_CSKills(&b, 2) == 12
	      && vg_OITC_CSKills(&b, 3) == 35, "round trip kills (capped at 35)");
	check(vg_OITC_CSLives(&b, 4) == -1 && vg_OITC_CSKills(&b, -1) == -1 && vg_OITC_CSLives(NULL, 0) == -1, "slot out of range");

	/* Nobody in a round: a lone '-' per string, never an empty field. */
	memset(&a, 0, sizeof(a));
	a.winner = 5;
	len      = vg_OITC_PackCS(buf, sizeof(buf), &a);
	check(len > 0 && !strcmp(buf, "0 0 0 0 0 0 5 0 - -"), "pack without slots");
	check(vg_OITC_UnpackCS(buf, &b) == 1 && b.winner == 5 && b.n == 1 && vg_OITC_CSLives(&b, 0) == -1, "unpack without slots");

	/* All 64 slots fit the info string with room to spare. */
	memset(&a, 0, sizeof(a));
	a.winner = -1;
	a.n      = VG_OITC_MAX_SLOTS;
	len      = vg_OITC_PackCS(buf, sizeof(buf), &a);
	check(len > 0 && len < 160, "64 slots pack short");
	check(vg_OITC_PackCS(buf, 20, &a) == 0 && buf[0] == '\0', "too small buffer");

	a.lives = 10;
	check(vg_OITC_PackCS(buf, sizeof(buf), &a) == 0, "lives over one digit refused");
	a.lives = 3;
	a.lv[0] = 10;
	check(vg_OITC_PackCS(buf, sizeof(buf), &a) == 0, "slot lives over one digit refused");

	a.lv[0] = 0;
	a.rules = 16;
	check(vg_OITC_PackCS(buf, sizeof(buf), &a) == 0, "unknown rule bits refused");

	check(vg_OITC_UnpackCS("", &b) == 0 && b.winner == -1, "empty");
	check(vg_OITC_UnpackCS(NULL, &b) == 0, "NULL");
	check(vg_OITC_UnpackCS("3 5 1 4 1 3 -1 0 2-0 1-", &b) == 0, "strings of different length");
	check(vg_OITC_UnpackCS("3 5 1 4 1 3 -1 0 2x0 1-c", &b) == 0, "bad lives char");
	check(vg_OITC_UnpackCS("3 5 1 4 1 3 -1 0 2-0 1-C", &b) == 0, "upper case kills refused");
	check(vg_OITC_UnpackCS("3 5 1 4 1 3 -1 0", &b) == 0, "missing strings");
	check(vg_OITC_UnpackCS("3 5 2 4 1 3 -1 0 - -", &b) == 0, "hurry is 0/1");
	check(vg_OITC_UnpackCS("3 5 1 4 1 3 64 0 - -", &b) == 0, "winner slot range");
	check(vg_OITC_UnpackCS("3 5 1 4 1 3 -1 16 - -", &b) == 0, "rule bits range");
	check(vg_OITC_UnpackCS("3 5 1 4 1 3 -1 0 - - x", &b) == 0, "trailing garbage");
	check(vg_OITC_UnpackCS("3\\5 1 4 1 3 -1 0 - -", &b) == 0 && b.n == 0, "info separator refused, state cleared");
}

/* The shared bot rule (bg_vg_mode.c), with One in the Chamber's
 * arguments: weapon numbers are arbitrary here (SDK-free core);
 * 1 = Axis knife, 48 = Allied knife, 2 = Luger, 7 = Colt. */
static void test_botweapon(void)
{
	/* wanted, wantedKnife, main, mainKnife, mainReady, knifeFight, knife */
	check(vg_Mode_BotWeapon(1, 1, 2, 0, 1, 0, 1) == 2, "loaded pistol beats the idle knife");
	check(vg_Mode_BotWeapon(48, 1, 7, 0, 1, 0, 48) == 7, "Allied knife -> loaded Colt");
	check(vg_Mode_BotWeapon(2, 0, 2, 0, 0, 0, 1) == 1, "empty pistol request -> knife");
	check(vg_Mode_BotWeapon(1, 1, 2, 0, 0, 0, 1) == 1, "empty pistol: knife request stays");
	check(vg_Mode_BotWeapon(2, 0, 2, 0, 0, 0, 0) == 2, "no knife (knife 0): the request stays");
	check(vg_Mode_BotWeapon(1, 1, 2, 0, 1, 1, 1) == 1, "knife fight keeps the knife");
	check(vg_Mode_BotWeapon(2, 0, 2, 0, 0, 1, 1) == 2, "knife fight flag leaves other requests");
	check(vg_Mode_BotWeapon(5, 0, 2, 0, 1, 0, 1) == 5, "another request untouched (binoculars)");
	check(vg_Mode_BotWeapon(1, 1, 0, 0, 1, 0, 1) == 1, "no main weapon: untouched");
	check(vg_Mode_BotWeapon(1, 1, 1, 1, 1, 0, 1) == 1, "main weapon is the knife: untouched");
}

/* A whole round on Last Man Standing's machine, driven the way the
 * glue (g_vg_mode_oitc.c) drives it: free-for-all (teams 0), the lives
 * bookkeeping with vg_LMS_OnDown / vg_LMS_LoseLife, the round-clock end
 * decided by vg_OITC_TimeWinner before the machine's own clock. */
static void test_round(void)
{
	vg_lms_round_t r;
	vg_lms_in_t    in;
	int            ev, st, lives;

	vg_LMS_Reset(&r);
	memset(&in, 0, sizeof(in));
	in.active     = 1;
	in.players    = 3;
	in.minPlayers = 2;
	in.prepMs     = 8000;
	in.playMs     = 300000;
	in.endMs      = 6000;
	in.hurryMs    = 180000;
	in.tickMs     = 1000;
	in.maxRounds  = 5;

	in.now = 1000;
	ev     = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_BEGIN) && (ev & VG_LMS_EV_PREP) && r.phase == VG_LMS_PH_PREP, "begin and countdown");
	in.now = 9000;
	ev     = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_START) && r.round == 1 && r.phaseEnd == 309000, "round 1 with a 300 s clock");

	/* Three lives: the first two deaths respawn, the third is out (FFA:
	 * no revive window, the life goes at once). */
	lives = 3 - 1;
	st    = vg_LMS_OnDown(0, 10, 1, lives);
	check(st == VG_LMS_ST_WAITING, "FFA: first death waits for the respawn");
	lives--;
	st = vg_LMS_OnDown(0, 10, 1, lives);
	check(st == VG_LMS_ST_WAITING, "second death still has a life");
	lives--;
	st = vg_LMS_OnDown(0, 10, 1, lives);
	check(st == VG_LMS_ST_OUT, "third death: out");

	/* Two left on different teams, no decision; one left: he wins. */
	in.now        = 20000;
	in.left       = 2;
	in.leftAxis   = 1;
	in.leftAllies = 1;
	ev            = vg_LMS_Step(&r, &in);
	check(ev == 0 && r.phase == VG_LMS_PH_PLAY, "two left on both teams: the round goes on");
	in.now   = 21000;
	in.left  = 1;
	in.leftAllies = 0;
	ev       = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_END) && r.winner == VG_LMS_WIN_PLAYER && r.reason == VG_LMS_R_LASTMAN, "last one standing wins");

	/* Round 2: both survivors on one team -> showdown hurry-up at once. */
	in.now = 27000;
	ev     = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_PREP) && r.phase == VG_LMS_PH_PREP, "next countdown after the banner");
	in.now = 35000;
	ev     = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_ROUND_START) && r.round == 2, "round 2");
	in.now        = 36000;
	in.left       = 2;
	in.leftAxis   = 2;
	in.leftAllies = 0;
	ev            = vg_LMS_Step(&r, &in);
	check((ev & VG_LMS_EV_SHOWDOWN) && (ev & VG_LMS_EV_HURRY) && r.hurry, "one team left: showdown hurry-up");
	check(vg_LMS_HurryDamage(&r, 3, 36000) == 3 && vg_LMS_HurryDamage(&r, 3, 56000) == 5, "shared rising hurry-up damage");

	/* The glue ends a timed-out round itself with its own winner before
	 * the machine's clock would call it a draw. */
	in.now = r.phaseEnd;
	ev     = vg_LMS_EndNow(&r, in.now, in.endMs, VG_LMS_WIN_PLAYER, VG_LMS_R_TIME);
	check(ev == VG_LMS_EV_ROUND_END && r.phase == VG_LMS_PH_END && r.winner == VG_LMS_WIN_PLAYER && !r.hurry,
	      "clock end with the lives/kills winner");
	check(vg_LMS_EndNow(&r, in.now, in.endMs, VG_LMS_WIN_DRAW, VG_LMS_R_TIME) == 0, "never ends twice");
}

int main(void)
{
	test_settings();
	test_weapon();
	test_refund();
	test_hits();
	test_timewinner();
	test_cs();
	test_botweapon();
	test_round();
	printf("oitc core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
