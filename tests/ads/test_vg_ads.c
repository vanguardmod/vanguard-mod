/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_ads.c - pins the SDK-free "aim down sights" rules
 * (src/game/bg_vg_ads.c). Why each rule exists: bg_vg_ads.h and
 * docs/VG_FUN_MODE.md.
 *
 * What is pinned and why:
 *   - the table (names, defaults, clamps) is what qagame registers and
 *     what the config builder documents;
 *   - pack/unpack is what the server's pmove and the client's
 *     prediction decode: any difference would be a prediction error;
 *   - the ramp must be deterministic, reach full aim in vg_fun_ads_time
 *     whatever the command rate, and never leave 0..VG_ADS_FULL;
 *   - spread / speed / zoom / sensitivity are the gameplay numbers the
 *     owner approved (0.6 / 0.6 / 1.2 / 200 ms by default);
 *   - the cup gate: an absent key (vg_fun 0 or vg_fun_ads 0) must give
 *     the stock value from every function.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "bg_vg_ads.h"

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

static int near(double a, double b, double eps)
{
	return fabs(a - b) <= eps;
}

/* Every setting at its table default, with the toggle on (as a server
 * with only "vg_fun_ads 1" packs it). */
static void defaults_on(vg_ads_t *s)
{
	int i;

	for (i = 0; i < VG_ADS_NUM_SETTINGS; i++)
	{
		s->v[i] = vg_ADS_FromFloat(i, (float)atof(vg_ADS_Setting(i)->def));
	}
	s->v[VG_ADS_ON] = 1;
}

static void test_table(void)
{
	int i;

	check(vg_ADS_Setting(-1) == NULL && vg_ADS_Setting(VG_ADS_NUM_SETTINGS) == NULL, "setting out of range");
	for (i = 0; i < VG_ADS_NUM_SETTINGS; i++)
	{
		const vg_ads_def_t *d   = vg_ADS_Setting(i);
		float              def = (float)atof(d->def);

		check(d != NULL && d->cvar && !strncmp(d->cvar, "vg_fun_ads", 10), "cvar name vg_fun_ads*");
		check(def >= d->min && def <= d->max, "default inside its clamp");
		check(d->scale == 1 || d->scale == 100, "scale 1 or 100");
	}
	/* The owner-approved defaults (docs/VG_FUN_MODE.md, config builder). */
	check(!strcmp(vg_ADS_Setting(VG_ADS_ON)->def, "0"), "vg_fun_ads defaults to 0 (opt-in)");
	check(!strcmp(vg_ADS_Setting(VG_ADS_SPREAD)->def, "0.6"), "spread default 0.6");
	check(!strcmp(vg_ADS_Setting(VG_ADS_SPEED)->def, "0.6"), "speed default 0.6");
	check(!strcmp(vg_ADS_Setting(VG_ADS_ZOOM)->def, "1.2"), "zoom default 1.2");
	check(!strcmp(vg_ADS_Setting(VG_ADS_TIME)->def, "200"), "time default 200 ms");
	/* Sniper split (owner 2026-12-13): default 23 = pistols, SMGs,
	 * Kar98 / Carbine, carried MGs; the sniper rifles (32) and the FG42
	 * (64) are off, bit 8 (the FG42 until dev3) is retired. */
	check(!strcmp(vg_ADS_Setting(VG_ADS_WEAPONS)->def, "23"), "weapons default 23 (no sniper rifles, no FG42)");
	check(atoi(vg_ADS_Setting(VG_ADS_WEAPONS)->def) == VG_ADS_GRP_DEFAULT, "cvar default string = VG_ADS_GRP_DEFAULT");
	check(VG_ADS_GRP_DEFAULT == (VG_ADS_GRP_PISTOL | VG_ADS_GRP_SMG | VG_ADS_GRP_RIFLE | VG_ADS_GRP_MG), "default = the four non-sniper groups");
	check(VG_ADS_GRP_ALL == (VG_ADS_GRP_PISTOL | VG_ADS_GRP_SMG | VG_ADS_GRP_RIFLE | VG_ADS_GRP_MG | VG_ADS_GRP_SNIPER | VG_ADS_GRP_FG42), "group mask = the six live groups");
	check(VG_ADS_GRP_ALL == 119 && !(VG_ADS_GRP_ALL & VG_ADS_GRP_RETIRED), "all live groups = 119, bit 8 not among them");
	check(VG_ADS_GRP_SNIPER == 32 && VG_ADS_GRP_FG42 == 64 && VG_ADS_GRP_RETIRED == 8, "bit numbers of the split");
	check(vg_ADS_Setting(VG_ADS_WEAPONS)->min == 0.0f && vg_ADS_Setting(VG_ADS_WEAPONS)->max == 127.0f, "weapons range 0-127");
	/* stats[] are signed 16-bit on the wire */
	check(VG_ADS_FULL <= 32767, "VG_ADS_FULL fits a signed 16-bit stat");
	check(VG_ADS_BUTTON == 4, "ADS rides on usercmd buttons bit 2 (+useitem)");
}

static void test_clamps(void)
{
	check(vg_ADS_FromFloat(VG_ADS_SPREAD, 0.6f) == 60, "spread 0.6 -> 60");
	check(vg_ADS_FromFloat(VG_ADS_SPREAD, 0.0f) == 10, "spread clamps up to 0.1");
	check(vg_ADS_FromFloat(VG_ADS_SPREAD, 5.0f) == 100, "spread clamps down to 1.0");
	check(vg_ADS_FromFloat(VG_ADS_SPEED, 0.05f) == 20, "speed clamps up to 0.2");
	check(vg_ADS_FromFloat(VG_ADS_ZOOM, 0.5f) == 100, "zoom clamps up to 1.0");
	check(vg_ADS_FromFloat(VG_ADS_ZOOM, 3.0f) == 200, "zoom clamps down to 2.0");
	check(vg_ADS_FromFloat(VG_ADS_TIME, -5.0f) == 0, "time clamps up to 0");
	check(vg_ADS_FromFloat(VG_ADS_TIME, 99999.0f) == 1000, "time clamps down to 1000");
	check(vg_ADS_FromFloat(VG_ADS_WEAPONS, -3.0f) == 0, "weapons clamps up to 0 (no weapon)");
	check(vg_ADS_FromFloat(VG_ADS_WEAPONS, 999.0f) == VG_ADS_GRP_ALL, "weapons clamps down to 127, minus the retired bit = 119");
	check(vg_ADS_FromFloat(VG_ADS_WEAPONS, 7.9f) == 7, "weapons mask is truncated, never rounded up a bit");
	/* a dev3 server's stored 31 publishes the new default */
	check(vg_ADS_FromFloat(VG_ADS_WEAPONS, 31.0f) == VG_ADS_GRP_DEFAULT, "stored dev3 value 31 -> 23");
	check(vg_ADS_FromFloat(VG_ADS_WEAPONS, 8.0f) == 0, "the retired bit alone -> no weapon");
	check(vg_ADS_FromFloat(VG_ADS_WEAPONS, 23.0f + 32.0f) == 55, "23 + sniper rifles");
	check(vg_ADS_FromFloat(VG_ADS_WEAPONS, 23.0f + 32.0f + 64.0f) == 119, "23 + sniper rifles + FG42 = all");
	check(vg_ADS_FromFloat(VG_ADS_ON, 2.0f) == 1, "toggle clamps to 1");
	check(vg_ADS_FromFloat(VG_ADS_SPREAD, (float)sqrt(-1.0)) == 10, "NaN becomes the minimum");
	check(vg_ADS_FromFloat(-1, 1.0f) == 0 && vg_ADS_FromFloat(VG_ADS_NUM_SETTINGS, 1.0f) == 0, "bad index -> 0");
}

static void test_pack(void)
{
	vg_ads_t s, d;
	char     buf[96];

	defaults_on(&s);
	check(vg_ADS_Pack(buf, sizeof(buf), &s) == 1, "pack defaults");
	check(!strcmp(buf, "1 60 60 120 200 23"), "packed defaults text (weapons 23 since the sniper split)");
	check(vg_ADS_Unpack(buf, &d) == 1 && !memcmp(&s, &d, sizeof(s)), "round trip");

	s.v[VG_ADS_ON] = 0;
	check(vg_ADS_Pack(buf, sizeof(buf), &s) == 1 && buf[0] == '\0', "off packs to an empty key");
	check(vg_ADS_Pack(buf, 4, NULL) == 1 && buf[0] == '\0', "NULL settings pack to empty");
	defaults_on(&s);
	check(vg_ADS_Pack(buf, 5, &s) == 0 && buf[0] == '\0', "too small a buffer -> 0 and empty");

	/* garbage switches the feature off, never on */
	check(vg_ADS_Unpack("", &d) == 0 && !d.v[VG_ADS_ON], "empty key = off (cup)");
	check(vg_ADS_Unpack(NULL, &d) == 0 && !d.v[VG_ADS_ON], "NULL key = off");
	check(vg_ADS_Unpack("1 60 60 120 200", &d) == 0 && !d.v[VG_ADS_ON], "too few fields");
	check(vg_ADS_Unpack("1 60 60 120 200 31 5", &d) == 0, "too many fields");
	check(vg_ADS_Unpack("1 5 60 120 200 31", &d) == 0, "spread below its range");
	check(vg_ADS_Unpack("1 60 60 120 200 128", &d) == 0, "weapons above its range (127)");
	check(vg_ADS_Unpack("1 60 60 120 200 119", &d) == 1 && d.v[VG_ADS_WEAPONS] == 119, "every live group decodes");
	check(vg_ADS_Unpack("1 60 60 120 200 0", &d) == 1 && !vg_ADS_GroupAllowed(&d, VG_ADS_GRP_SMG), "weapons 0: on, but no weapon aims");
	check(vg_ADS_Unpack("1 60 60 120 2000 31", &d) == 0, "time above its range");
	check(vg_ADS_Unpack("0 60 60 120 200 31", &d) == 0 && !d.v[VG_ADS_ON], "a packed 0 is not 'on'");
	check(vg_ADS_Unpack("1 60 60 120 200 3x", &d) == 0, "letters");
	check(vg_ADS_Unpack("1  60 60 120 200 31", &d) == 0, "double space");
	check(vg_ADS_Unpack("1 60 60 120 200 0000031", &d) == 0, "overlong number");
}

static void test_tick(void)
{
	vg_ads_t s, off;
	int      st, i, a, b;

	defaults_on(&s);
	memset(&off, 0, sizeof(off));

	/* 200 ms: 25 commands of 8 ms = full, 4 of 50 ms = full */
	for (st = 0, i = 0; i < 25; i++)
	{
		st = vg_ADS_Tick(&s, st, 8, 1);
	}
	check(st == VG_ADS_FULL, "200 ms of 8 ms commands = full aim");
	for (st = 0, i = 0; i < 4; i++)
	{
		st = vg_ADS_Tick(&s, st, 50, 1);
	}
	check(st == VG_ADS_FULL, "200 ms of 50 ms commands = full aim");

	/* half way is half way, whatever the command rate */
	for (a = 0, i = 0; i < 25; i++)
	{
		a = vg_ADS_Tick(&s, a, 4, 1);
	}
	b = vg_ADS_Tick(&s, vg_ADS_Tick(&s, 0, 50, 1), 50, 1);
	check(a == VG_ADS_FULL / 2 && b == VG_ADS_FULL / 2, "100 ms = half aim at 4 ms and 50 ms commands");

	/* 300 ms with 8 ms commands: the fine unit keeps the time to full aim
	 * within one command of 300 ms (per mille lost 2.5 %) */
	s.v[VG_ADS_TIME] = 300;
	for (st = 0, i = 0; st < VG_ADS_FULL && i < 1000; i++)
	{
		st = vg_ADS_Tick(&s, st, 8, 1);
	}
	check(i == 38, "300 ms at 8 ms commands: full after 38 commands (304 ms)");
	for (st = 0, i = 0; st < VG_ADS_FULL && i < 1000; i++)
	{
		st = vg_ADS_Tick(&s, st, 3, 1);
	}
	check(i == 100, "300 ms at 3 ms commands: full after 100 commands");
	s.v[VG_ADS_TIME] = 200;

	/* down again, clamps */
	st = vg_ADS_Tick(&s, VG_ADS_FULL, 100, 0);
	check(st == VG_ADS_FULL / 2, "lowering runs at the same speed");
	check(vg_ADS_Tick(&s, 10, 100, 0) == 0, "never below 0");
	check(vg_ADS_Tick(&s, VG_ADS_FULL - 10, 100, 1) == VG_ADS_FULL, "never above full");
	check(vg_ADS_Tick(&s, 99999, 0, 1) == VG_ADS_FULL, "a stale out-of-range stat is clamped");
	check(vg_ADS_Tick(&s, -5, 0, 0) == 0, "negative stat clamped");
	check(vg_ADS_Tick(&s, 100, 0, 1) == 100, "0 ms changes nothing");

	/* time 0 = instant */
	s.v[VG_ADS_TIME] = 0;
	check(vg_ADS_Tick(&s, 0, 1, 1) == VG_ADS_FULL && vg_ADS_Tick(&s, VG_ADS_FULL, 1, 0) == 0, "time 0 jumps");
	/* a long time with 1 ms commands still moves */
	s.v[VG_ADS_TIME] = 1000;
	check(vg_ADS_Tick(&s, 0, 1, 1) == 30, "1000 ms: 30 per ms");

	/* cup gate: off = always 0, even from a stale value */
	check(vg_ADS_Tick(&off, VG_ADS_FULL, 8, 1) == 0, "off: the stat drops to 0 at once");
	check(vg_ADS_Tick(NULL, 500, 8, 1) == 0, "NULL settings: 0");
}

static void test_scales(void)
{
	vg_ads_t s, off;

	defaults_on(&s);
	memset(&off, 0, sizeof(off));

	check(near(vg_ADS_Frac(0), 0.0, 1e-6) && near(vg_ADS_Frac(VG_ADS_FULL), 1.0, 1e-6), "frac ends");
	check(near(vg_ADS_Frac(VG_ADS_FULL / 2), 0.5, 1e-6), "frac middle");
	check(near(vg_ADS_Frac(-3), 0.0, 1e-6) && near(vg_ADS_Frac(VG_ADS_FULL * 2), 1.0, 1e-6), "frac clamps");

	check(near(vg_ADS_SpreadScale(&s, 0), 1.0, 1e-6), "spread: stock at 0");
	check(near(vg_ADS_SpreadScale(&s, VG_ADS_FULL), 0.6, 1e-6), "spread: 0.6 at full aim");
	check(near(vg_ADS_SpreadScale(&s, VG_ADS_FULL / 2), 0.8, 1e-6), "spread: 0.8 half way");
	check(near(vg_ADS_SpeedScale(&s, VG_ADS_FULL), 0.6, 1e-6), "speed: 0.6 at full aim");
	check(near(vg_ADS_SpeedScale(&s, VG_ADS_FULL / 4), 0.9, 1e-6), "speed: 0.9 a quarter in");
	check(near(vg_ADS_ZoomAt(&s, 1.0f), 1.2, 1e-6) && near(vg_ADS_ZoomAt(&s, 0.5f), 1.1, 1e-6), "zoom lerp");
	check(near(vg_ADS_ZoomAt(&s, 3.0f), 1.2, 1e-6), "zoom frac clamps");

	/* the cup gate: no key, stock numbers everywhere */
	check(near(vg_ADS_SpreadScale(&off, VG_ADS_FULL), 1.0, 1e-6), "off: spread stock");
	check(near(vg_ADS_SpeedScale(&off, VG_ADS_FULL), 1.0, 1e-6), "off: speed stock");
	check(near(vg_ADS_ZoomAt(&off, 1.0f), 1.0, 1e-6), "off: no zoom");
	check(near(vg_ADS_SpreadScale(NULL, VG_ADS_FULL), 1.0, 1e-6), "NULL: spread stock");

	/* weapon groups */
	check(vg_ADS_GroupAllowed(&s, VG_ADS_GRP_PISTOL) && vg_ADS_GroupAllowed(&s, VG_ADS_GRP_MG)
	      && vg_ADS_GroupAllowed(&s, VG_ADS_GRP_SMG) && vg_ADS_GroupAllowed(&s, VG_ADS_GRP_RIFLE),
	      "default: pistols, SMGs, Kar98 / Carbine, carried MGs");
	check(!vg_ADS_GroupAllowed(&s, VG_ADS_GRP_SNIPER) && !vg_ADS_GroupAllowed(&s, VG_ADS_GRP_FG42),
	      "default: no sniper rifles, no FG42 (owner: with sniper weapons it must be off)");
	s.v[VG_ADS_WEAPONS] = VG_ADS_GRP_RIFLE | VG_ADS_GRP_FG42;
	check(!vg_ADS_GroupAllowed(&s, VG_ADS_GRP_SMG) && vg_ADS_GroupAllowed(&s, VG_ADS_GRP_RIFLE), "mask selects groups");
	check(!vg_ADS_GroupAllowed(&s, 0), "group 0 (no ADS weapon) never");
	check(!vg_ADS_GroupAllowed(&off, VG_ADS_GRP_RIFLE), "off: no group");
}

static void test_fov(void)
{
	double f;

	/* tan-zoom: 90 degrees at 1.2 -> 2*atan(1/1.2) = 79.61 */
	f = vg_ADS_ZoomFov(90.0f, 1.2f);
	check(near(f, 79.6111, 0.01), "90 at 1.2 = 79.6 degrees");
	check(near(vg_ADS_ZoomFov(90.0f, 2.0f), 53.130, 0.01), "90 at 2.0 = 53.1 degrees");
	check(near(vg_ADS_ZoomFov(110.0f, 1.0f), 110.0, 1e-6), "zoom 1 = unchanged");
	check(near(vg_ADS_ZoomFov(90.0f, 0.5f), 90.0, 1e-6), "zoom below 1 = unchanged");
	check(vg_ADS_ZoomFov(120.0f, 1.2f) < 120.0f && vg_ADS_ZoomFov(120.0f, 1.2f) > 100.0f, "wide fov zooms too");

	/* sensitivity: automatic = tangent ratio = 1 / zoom */
	check(near(vg_ADS_SensScale(90.0f, 1.2f, 0.0f, 1.0f), 1.0 / 1.2, 1e-4), "auto sens = 1/zoom");
	check(near(vg_ADS_SensScale(90.0f, 1.0f, 0.0f, 1.0f), 1.0, 1e-6), "auto sens without zoom = 1");
	check(near(vg_ADS_SensScale(90.0f, 1.2f, 0.5f, 1.0f), 0.5, 1e-6), "user factor at full aim");
	check(near(vg_ADS_SensScale(90.0f, 1.2f, 0.5f, 0.5f), 0.75, 1e-6), "user factor blends with the aim");
	check(near(vg_ADS_SensScale(90.0f, 1.2f, 0.5f, 0.0f), 1.0, 1e-6), "no aim, no change");
}

int main(void)
{
	test_table();
	test_clamps();
	test_pack();
	test_tick();
	test_scales();
	test_fov();
	printf("vg_ads: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
