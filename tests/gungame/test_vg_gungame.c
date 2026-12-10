/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_gungame.c — pins the SDK-free Gun Game rules
 * (src/game/bg_vg_gungame.c). Why each rule exists: bg_vg_gungame.h and
 * docs/GAME_MODES.md "Gun Game".
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_gungame.h"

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

static void test_weapons(void)
{
	check(vg_GG_WeaponByName("mp40") == VG_GGW_MP40, "mp40");
	check(vg_GG_WeaponByName("MP40") == VG_GGW_MP40, "case-insensitive");
	check(vg_GG_WeaponByName("flamethrower") == VG_GGW_FLAMER, "alias flamethrower");
	check(vg_GG_WeaponByName("grenade") == VG_GGW_GRENADE, "grenade is the team word");
	check(vg_GG_WeaponByName("") == -1, "empty word unknown");
	check(vg_GG_WeaponByName("bfg") == -1, "unknown word");
	check(vg_GG_WeaponByName(NULL) == -1, "NULL unknown");

	check(vg_GG_Resolve(VG_GGW_SMG, 1) == VG_GGW_MP40, "smg axis = mp40");
	check(vg_GG_Resolve(VG_GGW_SMG, 2) == VG_GGW_THOMPSON, "smg allies = thompson");
	check(vg_GG_Resolve(VG_GGW_SMG, 0) == VG_GGW_MP40, "other team = axis");
	check(vg_GG_Resolve(VG_GGW_MP40, 2) == VG_GGW_MP40, "exact weapon stays for allies");
	check(vg_GG_Resolve(VG_GGW_GRENADE, 2) == VG_GGW_GRENADE_ALLIES, "grenade allies");
	check(vg_GG_Resolve(VG_GGW_RIFLENADE, 1) == VG_GGW_GPG40, "riflenade axis");
	check(vg_GG_Resolve(VG_GGW_PANZER, 2) == VG_GGW_BAZOOKA, "panzer allies");
	check(vg_GG_Resolve(VG_GGW_COUNT, 1) == -1, "out of range");
	check(vg_GG_Resolve(-1, 1) == -1, "negative");
	check(vg_GG_IsKnife(VG_GGW_KNIFE) && !vg_GG_IsKnife(VG_GGW_PISTOL), "knife");

	check(!strcmp(vg_GG_WeaponWord(VG_GGW_GRENADE_AXIS), "grenade"), "exact grenade logs as grenade");
	check(!strcmp(vg_GG_WeaponWord(99), "?"), "word out of range");
	check(!strcmp(vg_GG_WeaponDisplay(VG_GGW_KNIFE), "Knife"), "display knife");

	/* Every word round-trips (the log word is parseable again). */
	{
		int i, ok = 1;

		for (i = 0; i < VG_GGW_COUNT; i++)
		{
			int back = vg_GG_WeaponByName(vg_GG_WeaponWord(i));

			if (i == VG_GGW_GRENADE_AXIS || i == VG_GGW_GRENADE_ALLIES)
			{
				ok = ok && back == VG_GGW_GRENADE;
			}
			else
			{
				ok = ok && back == i;
			}
		}
		check(ok, "every word round-trips");
	}
}

static void test_ladder(void)
{
	vg_gg_ladder_t l;
	char           bad[64], words[512];
	int            of, u;

	u = vg_GG_ParseLadder(VG_GG_DEF_LADDER, &l, bad, sizeof(bad), &of);
	check(u == 0 && l.n == 16 && !of, "default ladder: 16 clean steps");
	check(l.w[0] == VG_GGW_THOMPSON && l.w[15] == VG_GGW_KNIFE, "default starts thompson, ends knife");

	u = vg_GG_ParseLadder("mp40+thompson+knife", &l, bad, sizeof(bad), &of);
	check(u == 0 && l.n == 3 && l.w[1] == VG_GGW_THOMPSON, "map form with +");

	u = vg_GG_ParseLadder("  mp40, ,thompson\tKNIFE  ", &l, bad, sizeof(bad), &of);
	check(u == 0 && l.n == 3 && l.w[2] == VG_GGW_KNIFE, "mixed separators");

	u = vg_GG_ParseLadder("mp40 bfg thompson railgun", &l, bad, sizeof(bad), &of);
	check(u == 2 && l.n == 2 && !strcmp(bad, "bfg railgun"), "unknown words skipped and listed");

	u = vg_GG_ParseLadder("", &l, bad, sizeof(bad), &of);
	check(u == 0 && l.n == 0, "empty ladder");
	u = vg_GG_ParseLadder(NULL, &l, NULL, 0, NULL);
	check(u == 0 && l.n == 0, "NULL ladder, NULL outputs");

	u = vg_GG_ParseLadder("bfg", &l, bad, 2, &of);
	check(u == 1 && l.n == 0 && bad[0] == '\0', "bad list too small stays empty");

	{
		char big[1024];
		int  i;

		big[0] = '\0';
		for (i = 0; i < 40; i++)
		{
			strcat(big, "mp40 ");
		}
		u = vg_GG_ParseLadder(big, &l, bad, sizeof(bad), &of);
		check(u == 0 && l.n == VG_GG_MAX_STEPS && of == 1, "cap at 32 steps");
	}
	{
		char longw[128];

		memset(longw, 'x', 100);
		longw[100] = '\0';
		u = vg_GG_ParseLadder(longw, &l, bad, sizeof(bad), &of);
		check(u == 1 && l.n == 0 && strlen(bad) == 31, "long word cut in the warning");
	}

	vg_GG_ParseLadder("smg knife", &l, NULL, 0, NULL);
	vg_GG_LadderWords(&l, words, sizeof(words));
	check(!strcmp(words, "smg,knife"), "ladder words");
	vg_GG_LadderWords(&l, words, 5);
	check(!strcmp(words, "smg"), "ladder words cut at whole words");
}

static void test_kills(void)
{
	vg_gg_rules_t r;
	vg_gg_pl_t    k, v;
	int           f;

	r.killsPerStep  = 1;
	r.knifeSteal    = 1;
	r.suicideDemote = 1;

	k.step = 0; k.kills = 0;
	f = vg_GG_Kill(&r, 3, &k, NULL, VG_GG_K_STEP);
	check(f == VG_GG_F_UP && k.step == 1 && k.kills == 0, "kill = step up");
	f = vg_GG_Kill(&r, 3, &k, NULL, VG_GG_K_STEP);
	check(f == (VG_GG_F_UP | VG_GG_F_LAST) && k.step == 2, "reach last step");
	f = vg_GG_Kill(&r, 3, &k, NULL, VG_GG_K_STEP);
	check(f == VG_GG_F_WIN && k.step == 2, "last step kill wins");

	/* Kills per step. */
	r.killsPerStep = 3;
	k.step = 0; k.kills = 0;
	check(vg_GG_Kill(&r, 3, &k, NULL, VG_GG_K_STEP) == VG_GG_F_KILL && k.kills == 1, "1 of 3");
	check(vg_GG_Kill(&r, 3, &k, NULL, VG_GG_K_STEP) == VG_GG_F_KILL && k.kills == 2, "2 of 3");
	check(vg_GG_Kill(&r, 3, &k, NULL, VG_GG_K_STEP) == VG_GG_F_UP && k.step == 1 && k.kills == 0, "3 of 3 = up");
	k.step = 2; k.kills = 0;
	check(vg_GG_Kill(&r, 3, &k, NULL, VG_GG_K_STEP) == VG_GG_F_WIN, "last step needs one kill");
	check(vg_GG_KillsNeeded(&r, 3, 0) == 3 && vg_GG_KillsNeeded(&r, 3, 2) == 1, "kills needed");
	r.killsPerStep = 0;
	check(vg_GG_KillsNeeded(&r, 3, 0) == 1, "killsPerStep 0 acts as 1");
	r.killsPerStep = 1;

	/* Knife steal. */
	k.step = 1; k.kills = 0; v.step = 4; v.kills = 0;
	f = vg_GG_Kill(&r, 6, &k, &v, VG_GG_K_KNIFE);
	check(f == (VG_GG_F_UP | VG_GG_F_STOLEN) && k.step == 2 && v.step == 3, "knife: killer up, victim down");
	k.step = 1; v.step = 0; v.kills = 0;
	f = vg_GG_Kill(&r, 6, &k, &v, VG_GG_K_KNIFE);
	check(f == VG_GG_F_UP && k.step == 2 && v.step == 0, "knife on a step-1 victim: nothing to steal");
	k.step = 4; v.step = 3;
	f = vg_GG_Kill(&r, 6, &k, &v, VG_GG_K_KNIFE);
	check(f == (VG_GG_F_UP | VG_GG_F_LAST | VG_GG_F_STOLEN) && k.step == 5, "knife steal reaches the last step");
	k.step = 5; v.step = 3;
	f = vg_GG_Kill(&r, 6, &k, &v, VG_GG_K_KNIFE);
	check(f == VG_GG_F_STOLEN && k.step == 5 && v.step == 2, "knife on last step (not knife): no skip, still steals");
	k.step = 2; k.kills = 1; v.step = 3; v.kills = 2;
	r.killsPerStep = 3;
	f = vg_GG_Kill(&r, 6, &k, &v, VG_GG_K_KNIFE);
	check(k.kills == 0 && v.kills == 0, "step changes clear kills");
	r.killsPerStep = 1;
	r.knifeSteal   = 0;
	k.step = 1; v.step = 3;
	check(vg_GG_Kill(&r, 6, &k, &v, VG_GG_K_KNIFE) == 0 && k.step == 1 && v.step == 3, "knifesteal 0");
	r.knifeSteal = 1;

	/* Suicide / teamkill. */
	k.step = 3; k.kills = 0;
	check(vg_GG_Kill(&r, 6, &k, NULL, VG_GG_K_SUICIDE) == VG_GG_F_DOWN && k.step == 2, "suicide demotes");
	check(vg_GG_Kill(&r, 6, &k, NULL, VG_GG_K_TEAMKILL) == VG_GG_F_DOWN && k.step == 1, "teamkill demotes");
	k.step = 0; k.kills = 2;
	check(vg_GG_Kill(&r, 6, &k, NULL, VG_GG_K_SUICIDE) == 0 && k.step == 0 && k.kills == 0, "step 1: only kills lost");
	r.suicideDemote = 0;
	k.step = 3;
	check(vg_GG_Kill(&r, 6, &k, NULL, VG_GG_K_SUICIDE) == 0 && k.step == 3, "suicidedemote 0");
	r.suicideDemote = 1;

	/* Other kinds, guards. */
	k.step = 2; k.kills = 0;
	check(vg_GG_Kill(&r, 6, &k, NULL, VG_GG_K_OTHER) == 0 && k.step == 2, "other kill: nothing");
	check(vg_GG_Kill(&r, 6, &k, NULL, 99) == 0, "unknown kind");
	check(vg_GG_Kill(&r, 0, &k, NULL, VG_GG_K_STEP) == 0, "empty ladder");
	check(vg_GG_Kill(NULL, 6, &k, NULL, VG_GG_K_STEP) == 0, "NULL rules");
	k.step = 9; k.kills = 0;
	check(vg_GG_Kill(&r, 3, &k, NULL, VG_GG_K_STEP) == VG_GG_F_WIN && k.step == 2, "shrunk ladder clamps, then wins");
}

static void test_leader(void)
{
	vg_gg_pl_t pl[4];
	int        act[4] = { 1, 1, 1, 0 };
	int        tied;

	memset(pl, 0, sizeof(pl));
	pl[0].step = 2; pl[1].step = 5; pl[2].step = 5; pl[2].kills = 1; pl[3].step = 9;
	check(vg_GG_Leader(pl, act, 4, &tied) == 2 && !tied, "highest step, then kills; inactive ignored");
	pl[2].kills = 0;
	check(vg_GG_Leader(pl, act, 4, &tied) == 1 && tied, "tie flagged, first slot returned");
	pl[0].step = 6;
	check(vg_GG_Leader(pl, act, 4, &tied) == 0 && !tied, "tie cleared by a better one");
	act[0] = act[1] = act[2] = 0;
	check(vg_GG_Leader(pl, act, 4, NULL) == -1, "nobody plays");
}

static void test_rounds(void)
{
	vg_gg_round_t r;
	vg_gg_in_t    in;
	int           ev;

	vg_GG_Reset(&r);
	memset(&in, 0, sizeof(in));
	in.active     = 1;
	in.minPlayers = 2;
	in.prepMs     = 5000;
	in.endMs      = 6000;
	in.maxRounds  = 2;
	in.finisher   = -1;
	in.players    = 1;
	in.now        = 1000;

	ev = vg_GG_Step(&r, &in);
	check(ev == (VG_GG_EV_BEGIN | VG_GG_EV_WAIT) && r.phase == VG_GG_PH_WAIT, "begin -> wait");
	in.players = 2;
	ev         = vg_GG_Step(&r, &in);
	check(ev == VG_GG_EV_PREP && r.phase == VG_GG_PH_PREP && r.phaseEnd == 6000, "wait -> prep");
	in.now = 5999;
	check(vg_GG_Step(&r, &in) == 0, "prep runs");
	in.now = 6000;
	ev     = vg_GG_Step(&r, &in);
	check(ev == VG_GG_EV_ROUND_START && r.phase == VG_GG_PH_PLAY && r.round == 1, "prep -> play");
	in.finisher = 3;
	in.now      = 9000;
	ev          = vg_GG_Step(&r, &in);
	check(ev == VG_GG_EV_ROUND_END && r.winner == 3 && r.reason == VG_GG_R_LADDER && r.phaseEnd == 15000, "finish -> end");
	in.finisher = -1;
	in.now      = 15000;
	ev          = vg_GG_Step(&r, &in);
	check(ev == VG_GG_EV_PREP && r.phase == VG_GG_PH_PREP, "end -> next prep");
	in.now = 20000;
	vg_GG_Step(&r, &in);
	check(r.round == 2 && r.winner == -1, "round 2 runs, winner cleared");
	in.players = 1;
	ev         = vg_GG_Step(&r, &in);
	check(ev == VG_GG_EV_ROUND_END && r.reason == VG_GG_R_ABORT && r.winner == -1, "too few players aborts");
	in.now = 26000;
	ev     = vg_GG_Step(&r, &in);
	check(ev == VG_GG_EV_MAPEND && r.mapEnded, "round limit -> map end");
	in.now = 40000;
	check(vg_GG_Step(&r, &in) == 0, "map end only once");

	/* Prep falls back to wait; rounds 0 = endless; timelimit end; stop. */
	vg_GG_Reset(&r);
	in.maxRounds = 0;
	in.players   = 2;
	in.now       = 0;
	vg_GG_Step(&r, &in);
	in.players = 1;
	check(vg_GG_Step(&r, &in) == VG_GG_EV_WAIT && r.phase == VG_GG_PH_WAIT, "prep -> wait");
	in.players = 2;
	vg_GG_Step(&r, &in);
	in.now = 5000;
	vg_GG_Step(&r, &in);
	check(vg_GG_EndNow(&r, 7000, 6000, -1, VG_GG_R_TIME) == VG_GG_EV_ROUND_END && r.reason == VG_GG_R_TIME, "timelimit ends");
	check(vg_GG_EndNow(&r, 7000, 6000, -1, VG_GG_R_TIME) == 0, "EndNow only while playing");
	in.now = 13000;
	check(vg_GG_Step(&r, &in) == VG_GG_EV_PREP, "rounds 0: next round");
	in.active = 0;
	check(vg_GG_Step(&r, &in) == VG_GG_EV_STOP && r.phase == VG_GG_PH_OFF, "inactive -> stop");
	check(vg_GG_Step(&r, &in) == 0, "stays off");
	in.active = 1;
	in.players = 2;
	in.prepMs  = 0;
	ev         = vg_GG_Step(&r, &in);
	check(ev == (VG_GG_EV_BEGIN | VG_GG_EV_WAIT | VG_GG_EV_PREP) && r.phase == VG_GG_PH_PREP, "begin with enough players");
	in.minPlayers = 0;
	in.players    = 0;
	check(vg_GG_Step(&r, &in) == 0 || r.phase == VG_GG_PH_WAIT, "minPlayers 0 acts as 1");
}

static void test_cs(void)
{
	vg_gg_cs_t a, b;
	char       buf[256];
	int        n, i;

	memset(&a, 0, sizeof(a));
	vg_GG_ParseLadder("smg knife", &a.ladder, NULL, 0, NULL);
	a.leader   = 12;
	a.numSlots = 4;
	a.step[0]  = 0;
	a.step[1]  = -1;
	a.step[2]  = 1;
	a.step[3]  = 7;   /* out of range: packed as not playing */
	n          = vg_GG_PackCS(buf, sizeof(buf), &a);
	check(n > 0 && !strcmp(buf, "p0 12 0-1-"), "pack");
	check(vg_GG_UnpackCS(buf, &b) && b.ladder.n == 2 && b.leader == 12 && b.numSlots == 4
	      && b.step[0] == 0 && b.step[1] == -1 && b.step[2] == 1 && b.step[3] == -1, "unpack");

	a.leader = -1;
	vg_GG_PackCS(buf, sizeof(buf), &a);
	check(vg_GG_UnpackCS(buf, &b) && b.leader == -1, "leader -1 round-trips");
	a.numSlots = 0;
	vg_GG_PackCS(buf, sizeof(buf), &a);
	check(vg_GG_UnpackCS(buf, &b) && b.numSlots == 1 && b.step[0] == -1, "no slots marked with '-'");

	/* Full size: 32 steps, 64 slots. */
	memset(&a, 0, sizeof(a));
	a.ladder.n = VG_GG_MAX_STEPS;
	for (i = 0; i < VG_GG_MAX_STEPS; i++)
	{
		a.ladder.w[i] = (unsigned char)(i % VG_GGW_COUNT);
	}
	a.leader   = 63;
	a.numSlots = VG_GG_MAX_SLOTS;
	for (i = 0; i < VG_GG_MAX_SLOTS; i++)
	{
		a.step[i] = (signed char)(i % VG_GG_MAX_STEPS);
	}
	n = vg_GG_PackCS(buf, sizeof(buf), &a);
	check(n == 32 + 1 + 2 + 1 + 64, "full size");
	check(vg_GG_UnpackCS(buf, &b) && b.step[63] == 31 && b.leader == 63, "full size round-trip");
	check(vg_GG_PackCS(buf, 50, &a) == 0 && buf[0] == '\0', "too small buffer");

	check(!vg_GG_UnpackCS("", &b), "empty");
	check(!vg_GG_UnpackCS(NULL, &b), "NULL");
	check(!vg_GG_UnpackCS("p0", &b), "no leader");
	check(!vg_GG_UnpackCS("p0 x 00", &b), "bad leader");
	check(!vg_GG_UnpackCS("p0 64 00", &b), "leader out of range");
	check(!vg_GG_UnpackCS("p0 -2 00", &b), "negative leader other than -1");
	check(!vg_GG_UnpackCS("p0 1 05", &b), "step beyond ladder");
	check(!vg_GG_UnpackCS("P0 1 00", &b), "upper case is not base-36 here");
	check(!vg_GG_UnpackCS("zz 1 00", &b), "weapon id out of range");
	check(!vg_GG_UnpackCS(" 1 00", &b), "empty ladder");
	check(!vg_GG_UnpackCS("p0 1 0\"", &b) && b.leader == -1 && b.ladder.n == 0, "garbage clears state");
}

static void test_settings(void)
{
	int i, ok = 1;

	for (i = 0; i < VG_GG_NUM_SETTINGS; i++)
	{
		const vg_gg_setting_def_t *d = vg_GG_Setting(i);

		ok = ok && d && !strncmp(d->cvar, "vg_mode_gungame_", 16) && d->min <= d->max;
	}
	check(ok, "settings table sane");
	check(vg_GG_Setting(VG_GG_NUM_SETTINGS) == NULL && vg_GG_Setting(-1) == NULL, "settings range");
	check(vg_GG_Clamp(VG_GG_KILLSPERSTEP, 0) == 1 && vg_GG_Clamp(VG_GG_KILLSPERSTEP, 99) == 10, "clamp");
	check(vg_GG_Clamp(VG_GG_RESPAWN, -5) == -1, "respawn -1 allowed");
	/* v0.22.0 map clock: -1 (the map's own timelimit) by default, so a
	 * server that never heard of it plays exactly as before; appended last
	 * (older indices unchanged), range -1 .. a day. */
	check(VG_GG_MAPTIME == VG_GG_NUM_SETTINGS - 1, "maptime appended at the end");
	check(!strcmp(vg_GG_Setting(VG_GG_MAPTIME)->def, "-1"), "maptime -1 (map timelimit) by default");
	check(!strcmp(vg_GG_Setting(VG_GG_MAPTIME)->cvar, "vg_mode_gungame_maptime"), "maptime cvar name");
	check(vg_GG_Clamp(VG_GG_MAPTIME, -9) == -1 && vg_GG_Clamp(VG_GG_MAPTIME, 99999) == 1440, "maptime clamp -1 .. 1440");
	check(vg_GG_Clamp(99, 5) == 0, "bad index");
	check(!strcmp(vg_GG_Setting(VG_GG_ROUNDS)->def, "1"), "rounds default 1");
}

/* vg_GG_BotWeapon: weapon numbers are arbitrary here (the core is
 * SDK-free); 1 = knife, 48 = Allied knife, 6 = flamethrower, 3 = MP40. */
static void test_botweapon(void)
{
	check(vg_GG_BotWeapon(1, 1, 6, 0, 1, 0) == 6, "bot knife -> ready flamer");
	check(vg_GG_BotWeapon(48, 1, 6, 0, 1, 0) == 6, "allied knife -> ready flamer");
	check(vg_GG_BotWeapon(1, 1, 6, 0, 0, 0) == 1, "empty step weapon keeps the knife");
	check(vg_GG_BotWeapon(6, 0, 6, 0, 1, 0) == 6, "step weapon request stays");
	check(vg_GG_BotWeapon(3, 0, 6, 0, 1, 0) == 3, "other request untouched");
	check(vg_GG_BotWeapon(1, 1, 1, 1, 1, 0) == 1, "knife step stays knife");
	check(vg_GG_BotWeapon(1, 1, 0, 0, 1, 0) == 1, "no step weapon");
	check(vg_GG_BotWeapon(1, 1, 4, 0, 1, 1) == 1, "knife fight keeps the knife (grenade step)");
	check(vg_GG_BotWeapon(6, 0, 6, 0, 1, 1) == 6, "knife fight flag ignores other requests");
}

int main(void)
{
	test_weapons();
	test_ladder();
	test_kills();
	test_leader();
	test_rounds();
	test_cs();
	test_settings();
	test_botweapon();
	printf("gungame core: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
