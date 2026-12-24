/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_funwar.c — unit test of src/game/bg_vg_funwar.c.
 *
 * Why it matters: the mode table is read by qagame (loadouts), cgame
 * (pmove prediction through CS_VG_FUN) and the admin command (!war).
 * If a word parses differently, or a flag sits on the wrong mode, the
 * client predicts a war the server does not run, or a grenade war
 * never refills. The !insanity table is a security boundary: it is
 * the complete list of cvars an admin with the "insanity" permission
 * may set. Every rule of the header has a case below.
 *
 * Build and run (tests/funwar/run_tests.sh, CI job build-linux):
 *   cc -std=c90 -Wall -Wextra -pedantic -Werror -Isrc/game \
 *      tests/funwar/test_vg_funwar.c src/game/bg_vg_funwar.c -lm
 * Exit code 0 = all passed.
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bg_vg_funwar.h"

static int s_failed, s_passed;

static void check(int ok, const char *what)
{
	if (ok)
	{
		s_passed++;
	}
	else
	{
		s_failed++;
		printf("FAIL: %s\n", what);
	}
}

static int near(float a, float b)
{
	return fabs((double)(a - b)) < 1e-2 ? 1 : 0;
}

static void testParse(void)
{
	int known = -1, i;

	/* Every canonical name round-trips, case-insensitively. */
	for (i = VG_WW_NONE + 1; i < VG_WW_COUNT; i++)
	{
		char up[32];
		int  k;

		check((int)vg_WW_Parse(vg_WW_Name(i), &known) == i && known == 1, "canonical name parses");
		strcpy(up, vg_WW_Name(i));
		for (k = 0; up[k]; k++)
		{
			if (up[k] >= 'a' && up[k] <= 'z')
			{
				up[k] = (char)(up[k] - 'a' + 'A');
			}
		}
		check((int)vg_WW_Parse(up, NULL) == i, "upper case parses");
		check(vg_WW_Mode(i) != NULL, "every mode has a table row");
	}
	/* The v0.13 words keep their meaning (configs out there use them). */
	check(vg_WW_Parse("panzer", NULL) == VG_WW_PANZER, "panzer");
	check(vg_WW_Parse("sniper", NULL) == VG_WW_SNIPER, "sniper");
	check(vg_WW_Parse("rifle", NULL) == VG_WW_RIFLE, "rifle");
	check(vg_WW_Parse("knife", NULL) == VG_WW_KNIFE, "knife");
	/* New modes. */
	check(vg_WW_Parse("grenade", NULL) == VG_WW_GRENADE, "grenade");
	check(vg_WW_Parse("riflenade", NULL) == VG_WW_RIFLENADE, "riflenade");
	check(vg_WW_Parse("flamethrower", NULL) == VG_WW_FLAMER, "flamethrower");
	check(vg_WW_Parse("poison", NULL) == VG_WW_POISON, "poison");
	check(vg_WW_Parse("smoke", NULL) == VG_WW_SMOKE, "smoke");
	check(vg_WW_Parse("binoculars", NULL) == VG_WW_BINOCULARS, "binoculars");
	check(vg_WW_Parse("pliers", NULL) == VG_WW_PLIERS, "pliers");
	check(vg_WW_Parse("mortar", NULL) == VG_WW_MORTAR, "mortar");
	check(vg_WW_Parse("smg", NULL) == VG_WW_SMG, "smg");
	check(vg_WW_Parse("mg", NULL) == VG_WW_MG, "mg");
	check(vg_WW_Parse("pistol", NULL) == VG_WW_PISTOL, "pistol");
	/* Aliases. */
	check(vg_WW_Parse("MP40", NULL) == VG_WW_SMG && vg_WW_Parse("thompson", NULL) == VG_WW_SMG, "smg aliases");
	check(vg_WW_Parse("nades", NULL) == VG_WW_GRENADE && vg_WW_Parse("rnade", NULL) == VG_WW_RIFLENADE, "nade aliases");
	check(vg_WW_Parse("arty", NULL) == VG_WW_BINOCULARS && vg_WW_Parse("flame", NULL) == VG_WW_FLAMER, "arty/flame aliases");
	check(vg_WW_Parse("syringe", NULL) == VG_WW_POISON && vg_WW_Parse("bazooka", NULL) == VG_WW_PANZER, "syringe/bazooka aliases");
	/* Off spellings are known; typos are not. */
	check(vg_WW_Parse("", &known) == VG_WW_NONE && known == 1, "empty = off, known");
	check(vg_WW_Parse(NULL, &known) == VG_WW_NONE && known == 1, "NULL = off, known");
	check(vg_WW_Parse("OFF", &known) == VG_WW_NONE && known == 1, "OFF known");
	check(vg_WW_Parse("none", &known) == VG_WW_NONE && known == 1, "none known");
	check(vg_WW_Parse("0", &known) == VG_WW_NONE && known == 1, "0 known");
	check(vg_WW_Parse("panzr", &known) == VG_WW_NONE && known == 0, "typo unknown");
	check(vg_WW_Parse("panzer ", &known) == VG_WW_NONE && known == 0, "trailing blank unknown");
	check(vg_WW_Parse("shotgun", &known) == VG_WW_NONE && known == 0, "shotgun does not exist (no asset)");
	/* v0.14.0: the Venom war parses like every mode; the asset gate is
	 * qagame's (g_vg_funmods.c / g_vg_fun_warcmds.c), not the table's. */
	check(vg_WW_Parse("venom", &known) == VG_WW_VENOM && known == 1, "venom parses");
	check(vg_WW_Parse("VENOM", NULL) == VG_WW_VENOM, "venom case-insensitive");
	check(!strcmp(vg_WW_Name(VG_WW_VENOM), "venom"), "venom name");
	check(vg_WW_Mode(VG_WW_VENOM) && vg_WW_Mode(VG_WW_VENOM)->weapon == VG_WWW_VENOM
	      && vg_WW_Mode(VG_WW_VENOM)->flags == 0, "venom row: own weapon, no flags");
	check(vg_WW_Parse("sten", &known) == VG_WW_STEN && known == 1 && vg_WW_Parse("mp34", NULL) == VG_WW_STEN
	      && vg_WW_Mode(VG_WW_STEN)->weapon == VG_WWW_STEN && vg_WW_Mode(VG_WW_STEN)->flags == 0, "sten war");
	check(vg_WW_Parse("ppsh", &known) == VG_WW_PPSH && known == 1 && vg_WW_Parse("PPSh41", NULL) == VG_WW_PPSH
	      && vg_WW_Mode(VG_WW_PPSH)->weapon == VG_WWW_PPSH && vg_WW_Mode(VG_WW_PPSH)->flags == 0, "ppsh war");
	/* Names. */
	check(!strcmp(vg_WW_Name(VG_WW_NONE), "off") && !strcmp(vg_WW_Name(-1), "off")
	      && !strcmp(vg_WW_Name(VG_WW_COUNT), "off"), "out-of-range name is off");
	check(vg_WW_Mode(VG_WW_NONE) == NULL && vg_WW_Mode(VG_WW_COUNT) == NULL, "no row for off / out of range");
	/* Names are unique. */
	{
		int a, b, dup = 0;

		for (a = 1; a < VG_WW_COUNT; a++)
		{
			for (b = a + 1; b < VG_WW_COUNT; b++)
			{
				if (!strcmp(vg_WW_Name(a), vg_WW_Name(b)))
				{
					dup = 1;
				}
			}
		}
		check(!dup, "mode names unique");
	}
}

static void testTable(void)
{
	int i;

	/* Every mode except the knife war has a weapon of its own. */
	for (i = VG_WW_NONE + 1; i < VG_WW_COUNT; i++)
	{
		const vg_ww_mode_t *m = vg_WW_Mode(i);

		if (i == VG_WW_KNIFE)
		{
			check(m->weapon == VG_WWW_NONE, "knife war has no extra weapon");
		}
		else
		{
			check(m->weapon > VG_WWW_NONE && m->weapon < VG_WWW_COUNT, "mode has a weapon");
		}
		check(m->chargePercent >= 5 && m->chargePercent <= 100, "charge default in range");
		check(m->regenDefault >= 0 && m->regenDefault <= 300, "regen default in range");
	}
	/* Loadout rules. */
	check((vg_WW_Mode(VG_WW_PLIERS)->flags & VG_WWF_NO_KNIFE) != 0, "pliers war takes the knife");
	for (i = VG_WW_NONE + 1; i < VG_WW_COUNT; i++)
	{
		if (i != VG_WW_PLIERS)
		{
			check(!(vg_WW_Mode(i)->flags & VG_WWF_NO_KNIFE), "every other war keeps the knife");
		}
	}
	check((vg_WW_Mode(VG_WW_RIFLE)->flags & VG_WWF_NO_ALT) != 0, "rifle war strips the launcher");
	check(!(vg_WW_Mode(VG_WW_SNIPER)->flags & VG_WWF_NO_ALT), "sniper war keeps the scope");
	check((vg_WW_Mode(VG_WW_RIFLENADE)->flags & (VG_WWF_ALT_ONLY | VG_WWF_TOPUP)) == (VG_WWF_ALT_ONLY | VG_WWF_TOPUP),
	      "riflenade = launcher only, topped up");
	check((vg_WW_Mode(VG_WW_GRENADE)->flags & VG_WWF_TOPUP) && vg_WW_Mode(VG_WW_GRENADE)->regenDefault > 0,
	      "grenade war refills by default");
	check((vg_WW_Mode(VG_WW_POISON)->flags & VG_WWF_TOPUP) && vg_WW_Mode(VG_WW_POISON)->regenDefault > 0,
	      "poison war refills syringes");
	check((vg_WW_Mode(VG_WW_BINOCULARS)->flags & VG_WWF_ARTILLERY) && vg_WW_Mode(VG_WW_BINOCULARS)->chargePercent < 100,
	      "binocular war: artillery for all, faster bar");
	for (i = VG_WW_NONE + 1; i < VG_WW_COUNT; i++)
	{
		if (i != VG_WW_BINOCULARS)
		{
			check(!(vg_WW_Mode(i)->flags & VG_WWF_ARTILLERY), "only the binocular war opens artillery");
		}
	}
	check((vg_WW_Mode(VG_WW_PANZER)->flags & VG_WWF_KEEP_EMPTY) && (vg_WW_Mode(VG_WW_MORTAR)->flags & VG_WWF_KEEP_EMPTY),
	      "panzer and mortar stay in hand");
	check(!(vg_WW_Mode(VG_WW_GRENADE)->flags & VG_WWF_KEEP_EMPTY), "grenades leave the hand when empty (stock)");
	/* v0.13 firearm modes keep their behaviour: no automatic refill,
	 * stock charge speed. */
	check(vg_WW_Mode(VG_WW_PANZER)->regenDefault == 0 && vg_WW_Mode(VG_WW_SNIPER)->regenDefault == 0
	      && vg_WW_Mode(VG_WW_RIFLE)->regenDefault == 0 && vg_WW_Mode(VG_WW_KNIFE)->regenDefault == 0,
	      "v0.13 modes: no default refill");
	check(vg_WW_Mode(VG_WW_PANZER)->chargePercent == 100 && vg_WW_Mode(VG_WW_SNIPER)->chargePercent == 100,
	      "v0.13 modes: stock charge");
}

static void testRegenCharge(void)
{
	int carry, total, f;

	/* Refill interval. */
	check(vg_WW_RegenSeconds(VG_WW_NONE, 10) == 0, "no war, no war refill");
	check(vg_WW_RegenSeconds(VG_WW_PANZER, 0) == 0, "panzer default: none");
	check(vg_WW_RegenSeconds(VG_WW_PANZER, 10) == 10, "panzer explicit 10");
	check(vg_WW_RegenSeconds(VG_WW_GRENADE, 0) == 5, "grenade default 5");
	check(vg_WW_RegenSeconds(VG_WW_GRENADE, 2) == 2, "grenade explicit 2");
	check(vg_WW_RegenSeconds(VG_WW_GRENADE, -1) == 0, "-1 = never, even grenades");
	check(vg_WW_RegenSeconds(VG_WW_GRENADE, -50) == 0, "negative = never");
	check(vg_WW_RegenSeconds(VG_WW_SMG, 9999) == 300, "clamped to 300");

	/* Charge percentage. */
	check(vg_WW_ChargePercent(VG_WW_NONE, 0.5f) == 100, "no war: stock bar");
	check(vg_WW_ChargePercent(VG_WW_BINOCULARS, 0.0f) == 25, "binoculars default 25");
	check(vg_WW_ChargePercent(VG_WW_SMOKE, 0.0f) == 50, "smoke default 50");
	check(vg_WW_ChargePercent(VG_WW_PANZER, 0.0f) == 100, "panzer default 100");
	check(vg_WW_ChargePercent(VG_WW_PANZER, -3.0f) == 100, "negative = default");
	check(vg_WW_ChargePercent(VG_WW_PANZER, 0.25f) == 25, "explicit 0.25");
	check(vg_WW_ChargePercent(VG_WW_BINOCULARS, 1.0f) == 100, "explicit 1.0 overrides the default");
	check(vg_WW_ChargePercent(VG_WW_PANZER, 0.01f) == 5, "clamped low 5");
	check(vg_WW_ChargePercent(VG_WW_PANZER, 7.0f) == 100, "clamped high 100");

	/* Charge shift: at 25 % the bar must fill 4x as fast, i.e. per
	 * frame 3x the frame time extra, exactly over many frames. */
	carry = 0;
	total = 0;
	for (f = 0; f < 1000; f++)
	{
		total += vg_WW_ChargeShift(25, 50, &carry);
	}
	check(total == 150000, "25 %: 3x frame time extra");
	/* Non-divisible: 30 % of 50 ms frames -> 50*70/30 = 116.67 per
	 * frame; the carry keeps 3 frames at exactly 350. */
	carry = 0;
	total = 0;
	for (f = 0; f < 3; f++)
	{
		total += vg_WW_ChargeShift(30, 50, &carry);
	}
	check(total == 350 && carry == 0, "30 %: remainder carried exactly");
	carry = 7;
	check(vg_WW_ChargeShift(100, 50, &carry) == 0 && carry == 0, "100 %: no shift, carry reset");
	check(vg_WW_ChargeShift(25, 0, &carry) == 0, "no frame time: no shift");
	check(vg_WW_ChargeShift(25, 50, NULL) == 150, "NULL carry works");
}

static void testInsanity(void)
{
	int i, n = vg_INS_Count();
	const vg_ins_feature_t *f;

	check(n == 18, "18 insanity features (venom since v0.14.0, tripmines since v0.15.0, hns since v0.16.0, aircontrol + slide since v0.24.0, ads since v0.25.0-dev3)");
	/* ads is appended at the END: the admin menu's state bits are
	 * indexed by table position, so every earlier button keeps its bit. */
	check(vg_INS_Find("ads") == 17 && vg_INS_Find("slide") == 16, "ads appended after slide");
	check(vg_INS_Find("ironsights") == 17 && vg_INS_Find("aimdownsights") == 17, "ads aliases");
	check(!strcmp(vg_INS_Get(17)->cvar, "vg_fun_ads"), "ads switches vg_fun_ads");
	check(vg_INS_Get(-1) == NULL && vg_INS_Get(n) == NULL, "Get bounds");

	/* Whitelist boundary: every feature sets a vg_fun_* cvar, nothing
	 * else, and every name finds itself. */
	for (i = 0; i < n; i++)
	{
		f = vg_INS_Get(i);
		check(!strncmp(f->cvar, "vg_fun_", 7), "whitelist only holds vg_fun_* cvars");
		check(strcmp(f->cvar, "vg_fun") != 0, "never the master switch");
		check(vg_INS_Find(f->name) == i, "feature name finds itself");
		check(f->kind == VG_INS_BOOL || f->kind == VG_INS_BITS || f->kind == VG_INS_VALUE, "valid kind");
		check(f->value != 0, "on value / mask not 0");
		/* v0.15.0 (v0.14.0 release QA): every feature has a player
		 * label, and it is NOT the command word. The announcement sends
		 * the label through vg_TrStr; v0.14.0 sent the raw word
		 * ("killercam") to every player, untranslated. A label equal to
		 * the word would bring exactly that back. */
		check(f->label != NULL && f->label[0] != '\0', "feature has a player label");
		check(f->label == NULL || strcmp(f->label, f->name) != 0, "label is not the raw command word");
	}
	/* Not on the list: the command must refuse these. */
	check(vg_INS_Find("vg_fun") < 0, "master switch not switchable");
	check(vg_INS_Find("rconpassword") < 0, "random cvar refused");
	check(vg_INS_Find("vg_fun_infiniteammo") < 0, "cvar names are not feature names");
	check(vg_INS_Find("tyranny") < 0, "tyranny is not an insanity switch");
	check(vg_INS_Find("") < 0 && vg_INS_Find(NULL) < 0, "empty refused");
	check(vg_INS_Find("venom") >= 0 && !strcmp(vg_INS_Get(vg_INS_Find("venom"))->cvar, "vg_fun_venom")
	      && vg_INS_Get(vg_INS_Find("venom"))->kind == VG_INS_BOOL
	      && vg_INS_Get(vg_INS_Find("venom"))->value == 1, "venom switches vg_fun_venom 1");
	/* v0.15.0: the trip mine switch and its aliases. */
	check(vg_INS_Find("tripmines") >= 0 && !strcmp(vg_INS_Get(vg_INS_Find("tripmines"))->cvar, "vg_fun_tripmines")
	      && vg_INS_Get(vg_INS_Find("tripmines"))->kind == VG_INS_BOOL
	      && vg_INS_Get(vg_INS_Find("tripmines"))->value == 1, "tripmines switches vg_fun_tripmines 1");
	check(vg_INS_Find("TripMine") == vg_INS_Find("tripmines") && vg_INS_Find("mines") == vg_INS_Find("tripmines"), "aliases tripmine / mines");
	/* v0.16.0: the Hide 'n Seek switch (also !hns on|off) and aliases. */
	check(vg_INS_Find("hns") >= 0 && !strcmp(vg_INS_Get(vg_INS_Find("hns"))->cvar, "vg_fun_hns")
	      && vg_INS_Get(vg_INS_Find("hns"))->kind == VG_INS_BOOL
	      && vg_INS_Get(vg_INS_Find("hns"))->value == 1, "hns switches vg_fun_hns 1");
	check(vg_INS_Find("HideAndSeek") == vg_INS_Find("hns") && vg_INS_Find("hidenseek") == vg_INS_Find("hns"), "aliases hideandseek / hidenseek");
	/* Fun movement options: appended after hns (the admin menu's state
	 * bits are indexed by position, earlier bits must not move). */
	check(vg_INS_Find("aircontrol") == 15 && !strcmp(vg_INS_Get(15)->cvar, "vg_fun_aircontrol")
	      && vg_INS_Get(15)->kind == VG_INS_BOOL && vg_INS_Get(15)->value == 1, "aircontrol is bit 15, switches vg_fun_aircontrol 1");
	check(vg_INS_Find("slide") == 16 && !strcmp(vg_INS_Get(16)->cvar, "vg_fun_slide")
	      && vg_INS_Get(16)->kind == VG_INS_BOOL && vg_INS_Get(16)->value == 1, "slide is bit 16, switches vg_fun_slide 1");
	check(vg_INS_Find("hns") == 14, "hns keeps bit 14");
	check(vg_INS_Find("Air") == 15 && vg_INS_Find("crouchslide") == 16 && vg_INS_Find("sliding") == 16, "movement aliases");
	/* Aliases and case. */
	check(vg_INS_Find("UnlimitedAmmo") == vg_INS_Find("ammo"), "alias unlimitedammo");
	check(vg_INS_Find("attackerhealth") == vg_INS_Find("killerhp"), "alias attackerhealth");
	check(vg_INS_Find("KICKDYNAMITE") == vg_INS_Find("kick"), "alias kickdynamite");
	check(vg_INS_Find("panzercam") == vg_INS_Find("rocketcam"), "alias panzercam");

	/* BOOL: ammo on = 3 (reserve + clip), off = 0, any non-zero is on. */
	f = vg_INS_Get(vg_INS_Find("ammo"));
	check(vg_INS_NewValue(f, 0, 1) == 3 && vg_INS_NewValue(f, 3, 0) == 0, "ammo on 3 / off 0");
	check(vg_INS_IsOn(f, 1) && vg_INS_IsOn(f, 3) && !vg_INS_IsOn(f, 0), "ammo state");
	/* BITS: kick touches only 16|64, other bits stay. */
	f = vg_INS_Get(vg_INS_Find("kick"));
	check(vg_INS_NewValue(f, 15, 1) == (15 | 16 | 64), "kick on keeps grenade bits");
	check(vg_INS_NewValue(f, 127, 0) == 127 - 16 - 64, "kick off keeps other bits");
	check(!vg_INS_IsOn(f, 16) && vg_INS_IsOn(f, 80) && vg_INS_IsOn(f, 127), "kick on only with both dynamite bits");
	/* BITS: cams share one cvar. */
	f = vg_INS_Get(vg_INS_Find("mortarcam"));
	check(vg_INS_NewValue(f, VG_CAM_ROCKET, 1) == (VG_CAM_ROCKET | VG_CAM_MORTAR), "mortarcam adds its bit");
	check(vg_INS_NewValue(f, VG_CAM_ROCKET | VG_CAM_MORTAR, 0) == VG_CAM_ROCKET, "mortarcam off keeps rocketcam");
	/* VALUE: guided / homing share vg_fun_rocket_guided. */
	f = vg_INS_Get(vg_INS_Find("guided"));
	check(vg_INS_NewValue(f, 2, 1) == 1, "guided on replaces homing");
	check(vg_INS_NewValue(f, 2, 0) == 2, "guided off leaves homing running");
	check(vg_INS_NewValue(f, 1, 0) == 0, "guided off");
	check(vg_INS_IsOn(f, 1) && !vg_INS_IsOn(f, 2), "guided state");
	f = vg_INS_Get(vg_INS_Find("homing"));
	check(vg_INS_IsOn(f, 2) && !vg_INS_IsOn(f, 1) && vg_INS_NewValue(f, 0, 1) == 2, "homing");
	check(vg_INS_IsOn(NULL, 1) == 0 && vg_INS_NewValue(NULL, 5, 1) == 5, "NULL feature is harmless");

	/* Switch words. */
	check(vg_INS_ParseSwitch("1") == 1 && vg_INS_ParseSwitch("ON") == 1 && vg_INS_ParseSwitch("an") == 1, "on words");
	check(vg_INS_ParseSwitch("0") == 0 && vg_INS_ParseSwitch("off") == 0 && vg_INS_ParseSwitch("aus") == 0, "off words");
	check(vg_INS_ParseSwitch("2") == -1 && vg_INS_ParseSwitch("") == -1 && vg_INS_ParseSwitch(NULL) == -1, "other words refused");
}

/*
 * !insanity firesupport / vg_fun_nocharge_firesupport (v0.25.0-dev2).
 * The word list and the value parser are the whitelist of this setting
 * (the admin command never takes a cvar name), and vg_FS_Step is the
 * budget maths g_weapon.c applies to every airstrike / artillery call.
 */
static void testFireSupport(void)
{
	int v, i;

	/* The setting is not a row of the switch table (its state is a
	 * number, not a bit) and its words do not shadow a switch. */
	check(vg_INS_Find(VG_FS_WORD) < 0, "firesupport is not an on/off switch");
	check(vg_FS_IsWord("firesupport") && vg_FS_IsWord("FireSupport") && vg_FS_IsWord("fire")
	      && vg_FS_IsWord("arty") && vg_FS_IsWord("Artillery") && vg_FS_IsWord("airstrikes")
	      && vg_FS_IsWord("airstrike") && vg_FS_IsWord("strikes"), "fire-support words");
	check(!vg_FS_IsWord("air") && !vg_FS_IsWord("nocharge") && !vg_FS_IsWord("") && !vg_FS_IsWord(NULL),
	      "other words are not the fire-support word");
	for (i = 0; i < vg_INS_Count(); i++)
	{
		check(!vg_FS_IsWord(vg_INS_Get(i)->name), "no switch name is a fire-support word");
	}
	check(!strcmp(VG_FS_CVAR, "vg_fun_nocharge_firesupport"), "the one cvar it may write");

	/* Value words: the admin panel's four buttons send default / 30 /
	 * 60 / nolimit (src/ui/ui_vg_admin.c), all must parse. */
	v = 99;
	check(vg_FS_Parse("default", &v) && v == VG_FS_STOCK, "default = stock");
	v = 99;
	check(vg_FS_Parse("Standard", &v) && v == 0 && vg_FS_Parse("stock", &v) && v == 0
	      && vg_FS_Parse("off", &v) && v == 0 && vg_FS_Parse("0", &v) && v == 0, "stock words");
	check(vg_FS_Parse("nolimit", &v) && v == VG_FS_NOLIMIT, "nolimit");
	v = 0;
	check(vg_FS_Parse("UNLIMITED", &v) && v == -1 && vg_FS_Parse("unbegrenzt", &v) && v == -1
	      && vg_FS_Parse("-1", &v) && v == -1, "no-limit words (German too)");
	check(vg_FS_Parse("30", &v) && v == 30 && vg_FS_Parse("60", &v) && v == 60, "30 and 60 (the buttons)");
	check(vg_FS_Parse("1", &v) && v == 1 && vg_FS_Parse("600", &v) && v == VG_FS_MAX && vg_FS_Parse("+45", &v) && v == 45,
	      "range edges and a leading +");
	v = 7;
	check(!vg_FS_Parse("601", &v) && !vg_FS_Parse("-2", &v) && !vg_FS_Parse("1.5", &v) && !vg_FS_Parse("", &v)
	      && !vg_FS_Parse("lots", &v) && !vg_FS_Parse("30x", &v) && !vg_FS_Parse("99999999999", &v)
	      && !vg_FS_Parse("+", &v) && !vg_FS_Parse(NULL, &v) && v == 7, "junk rejected, out untouched");
	check(vg_FS_Parse("30", NULL) == 1, "out may be NULL");

	/* Cvar clamp. */
	check(vg_FS_Clamp(0) == 0 && vg_FS_Clamp(30) == 30 && vg_FS_Clamp(-1) == -1, "clamp keeps valid values");
	check(vg_FS_Clamp(-50) == -1 && vg_FS_Clamp(5000) == VG_FS_MAX, "clamp edges");

	/* Budget maths: 60000 / budget ms per call. */
	check(vg_FS_Step(12.0f, 30) == 2000, "fun 30 beats stock 12: 2 s per call");
	check(vg_FS_Step(12.0f, 60) == 1000, "fun 60: 1 s per call");
	check(vg_FS_Step(100.0f, 30) == 600, "stock 100 (team_max) beats fun 30: never lowered");
	check(vg_FS_Step(30.0f, 30) == 2000, "equal budgets");
	check(vg_FS_Step(0.0f, 30) == 0, "stock without limit stays without limit");
	check(vg_FS_Step(-5.0f, 30) == 0, "negative team_max (stock: no limit) stays without limit");
	check(vg_FS_Step(12.0f, VG_FS_NOLIMIT) == 0, "no limit");
	check(vg_FS_Step(0.5f, 1) == 60000, "fun 1 beats a stock half strike per minute");
	check(vg_FS_Step(12.0f, VG_FS_MAX) == 100, "600 per minute = 100 ms per call");
	/* What the counter rule makes of it: after N back-to-back calls of a
	 * budget of N the counter is exactly 60000, which still allows one
	 * more call (the stock test is "> 60000"); the call after that is
	 * refused. Same off-by-one as stock ET, kept on purpose. */
	{
		int counter = 0, calls = 0;

		while (counter <= 60000 && calls < 1000)
		{
			counter += vg_FS_Step(12.0f, 30);
			calls++;
		}
		check(calls == 31, "30 per minute: 31 back-to-back calls accepted, the 32nd refused");
	}
}

static void testCams(void)
{
	float eye[3] = { 100.0f, 200.0f, 50.0f };
	float pos[3], ang[3];

	check(vg_CAM_MissileBits(3, 3) == 3, "both allowed and wanted");
	check(vg_CAM_MissileBits(1, 3) == 1, "server allows rocket only");
	check(vg_CAM_MissileBits(3, 2) == 2, "player wants mortar only");
	check(vg_CAM_MissileBits(0, 3) == 0, "server off = off (cup)");
	check(vg_CAM_MissileBits(255, 255) == 3, "unknown bits ignored");

	/* /vg_killercam and /vg_missilecam (v0.15.0 key bindings): a bare
	 * command toggles off <-> full on; switch words set; junk = -1. */
	check(vg_CAM_ToggleValue(1, NULL, 1) == 0, "killer cam on -> off");
	check(vg_CAM_ToggleValue(0, "", 1) == 1, "killer cam off -> on");
	check(vg_CAM_ToggleValue(3, NULL, 3) == 0, "missile cams on -> off");
	check(vg_CAM_ToggleValue(0, NULL, 3) == 3, "missile cams off -> both on");
	check(vg_CAM_ToggleValue(1, NULL, 3) == 0, "rocket-only counts as on");
	check(vg_CAM_ToggleValue(0, "on", 3) == 3, "on sets the full value");
	check(vg_CAM_ToggleValue(3, "aus", 3) == 0, "German aus switches off");
	check(vg_CAM_ToggleValue(0, "1", 1) == 1 && vg_CAM_ToggleValue(1, "0", 1) == 0, "1/0 work");
	check(vg_CAM_ToggleValue(1, "maybe", 1) == -1, "junk argument = usage");

	check(!vg_CAM_KillerCamActive(0, 5000, 3), "no death, no cam");
	check(vg_CAM_KillerCamActive(1000, 1000, 3), "starts at death");
	check(vg_CAM_KillerCamActive(1000, 3999, 3), "runs 3 s");
	check(!vg_CAM_KillerCamActive(1000, 4000, 3), "ends after 3 s");
	check(!vg_CAM_KillerCamActive(1000, 500, 3), "time before death: no cam");
	check(vg_CAM_KillerCamActive(1000, 1999, 0) && !vg_CAM_KillerCamActive(1000, 2000, 0), "clamped to at least 1 s");
	check(vg_CAM_KillerCamActive(1000, 10999, 60) && !vg_CAM_KillerCamActive(1000, 11000, 60), "clamped to at most 10 s");

	/* Facing +x (yaw 0): camera 96 behind on -x, 24 up, looking +x and
	 * down at atan(24/96) = 14.04 degrees. */
	vg_CAM_ChasePosition(eye, 0.0f, 96.0f, 24.0f, pos, ang);
	check(near(pos[0], 4.0f) && near(pos[1], 200.0f) && near(pos[2], 74.0f), "chase position yaw 0");
	check(near(ang[0], 14.036f) && near(ang[1], 0.0f) && near(ang[2], 0.0f), "chase angles yaw 0");
	/* Facing +y (yaw 90): camera on -y. */
	vg_CAM_ChasePosition(eye, 90.0f, 96.0f, 24.0f, pos, ang);
	check(near(pos[0], 100.0f) && near(pos[1], 104.0f) && near(ang[1], 90.0f), "chase position yaw 90");
}

int main(void)
{
	testParse();
	testTable();
	testRegenCharge();
	testInsanity();
	testFireSupport();
	testCams();

	printf("%d checks, %d failed\n", s_passed + s_failed, s_failed);
	return s_failed ? 1 : 0;
}
