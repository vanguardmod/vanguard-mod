/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 *
 * VanguardMod is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * VanguardMod is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with VanguardMod. If not, see <https://www.gnu.org/licenses/>.
 */

/*
 * test_vg_arsenal.c - rules of PPSh, bundle grenade, shotgun and Molotov
 * (src/game/bg_vg_arsenal.c).
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_arsenal.h"

static int checks, failed;

static void check(int ok, const char *what)
{
	checks++;
	if (!ok)
	{
		failed++;
		printf("FAILED: %s\n", what);
	}
}

static int same(const vg_ppsh_t *a, const vg_ppsh_t *b)
{
	return a->classes == b->classes && a->teams == b->teams && a->clip == b->clip && a->ammo == b->ammo && a->rate == b->rate;
}

static void testPpsh(void)
{
	vg_ppsh_t p, q, def;
	char      b[64], tiny[4];
	int       c, t, m;

	vg_PP_Default(&def);
	for (t = -1; t <= 2; t++)
	{
		for (c = -1; c <= 5; c++)
		{
			check(!vg_PP_ClassHas(&def, t, c), "nobody has it by default");
		}
	}
	p = def;
	vg_PP_Clamp(&p);
	check(same(&p, &def), "the defaults are in range");

	/* What the server packs is what the client uses. */
	for (c = 0; c <= 31; c++)
	{
		for (m = 0; m <= 3; m++)
		{
			p.classes = c;
			p.teams   = m;
			p.clip    = 5 + c;
			p.ammo    = c * 10;
			p.rate    = 50 + c;
			check(vg_PP_Pack(b, sizeof(b), &p), "packs");
			vg_PP_Unpack(b, &q);
			check(same(&p, &q), "round trip");
		}
	}
	check(!vg_PP_Pack(tiny, sizeof(tiny), &p) && !tiny[0], "too small a buffer stays empty");

	/* A broken or missing key switches it off. */
	vg_PP_Unpack(NULL, &q);
	check(same(&q, &def), "no key");
	vg_PP_Unpack("", &q);
	check(same(&q, &def), "empty key");
	vg_PP_Unpack("13 3 35 70", &q);
	check(same(&q, &def), "short key");
	vg_PP_Unpack("x", &q);
	check(same(&q, &def), "garbage");
	vg_PP_Unpack("-1 -1 -1 -1 -1", &q);
	check(q.classes == 0 && q.teams == 0 && q.clip == 5 && q.ammo == 0 && q.rate == 50, "lower limits");
	vg_PP_Unpack("999999 999999 999999 999999 999999", &q);
	check(q.classes <= 31 && q.teams <= 3 && q.clip == 100 && q.ammo == 500 && q.rate == 1000, "upper limits");

	/* Masks. */
	p         = def;
	p.classes = 13;
	check(vg_PP_ClassHas(&p, 0, 0) && !vg_PP_ClassHas(&p, 0, 1) && vg_PP_ClassHas(&p, 0, 2)
	      && vg_PP_ClassHas(&p, 1, 3) && !vg_PP_ClassHas(&p, 1, 4), "class mask 13: soldier, engineer, field ops");
	p.teams = VG_PP_TEAM_ALLIES;
	check(!vg_PP_ClassHas(&p, 0, 0) && vg_PP_ClassHas(&p, 1, 0), "allies only");
	p.teams = 0;
	check(!vg_PP_ClassHas(&p, 0, 0) && !vg_PP_ClassHas(&p, 1, 0), "no team");

	check(vg_PP_MaxAmmo(&def) == 105, "three magazines");
	p.ammo = 400;
	check(vg_PP_MaxAmmo(&p) == 400, "a larger spawn ammo can be carried");
}

static void testBundle(void)
{
	int d;

	check(vg_BN_Earned(1, 0, 3, 3, 4, 4), "soldier with both levels");
	check(!vg_BN_Earned(1, 0, 2, 3, 4, 4) && !vg_BN_Earned(1, 0, 3, 3, 3, 4), "one level short");
	check(!vg_BN_Earned(1, 2, 4, 3, 4, 4), "engineer not in the mask");
	check(vg_BN_Earned(4, 2, 0, 0, 0, 0), "level 0 = everyone of the class");
	check(!vg_BN_Earned(31, -1, 4, 0, 4, 0) && !vg_BN_Earned(31, 5, 4, 0, 4, 0), "no such class");
	check(!vg_BN_Earned(0, 0, 4, 0, 4, 0), "empty mask");

	check(!vg_BN_Arrives(0, 1, 0, 99999), "none due");
	check(!vg_BN_Arrives(0, 1, 5000, 4999) && vg_BN_Arrives(0, 1, 5000, 5000), "on time");
	check(!vg_BN_Arrives(1, 1, 5000, 6000), "never above the limit");

	check(vg_BN_Target(1, 0, 0) == VG_BN_PLAYER && vg_BN_Target(1, 1, 1) == VG_BN_PLAYER, "player");
	check(vg_BN_Target(0, 1, 0) == VG_BN_VEHICLE && vg_BN_Target(0, 1, 1) == VG_BN_TANK, "truck and tank");
	check(vg_BN_Target(0, 0, 0) == VG_BN_OTHER && vg_BN_Target(0, 0, 1) == VG_BN_OTHER, "everything else");

	for (d = -5; d <= 250; d++)
	{
		check(vg_BN_Damage(d, 250, 250) == d && vg_BN_Damage(d, 250, -1) == d, "the grenade's own number changes nothing");
		check(vg_BN_Damage(d, 250, 0) <= 0, "0 = no damage");
		check(d <= 0 || vg_BN_Damage(d, 250, 600) >= d, "more against vehicles, at any distance");
		check(d <= 0 || vg_BN_Damage(d, 250, 1) == 1, "at least 1");
	}
	check(vg_BN_Damage(250, 250, 600) == 600 && vg_BN_Damage(125, 250, 600) == 300, "in proportion");
	check(vg_BN_Damage(100, 0, 600) == 100, "unknown stock damage");
}

static void testShotgun(void)
{
	vg_shotgun_t p, q;
	char         b[64];
	int          t, c;

	vg_SG_Default(&p);
	check(p.classes == 0 && p.clip == 5 && p.ammo == 15 && p.rate == 900 && p.reload == 550, "defaults, switched off");
	for (t = 0; t < 2; t++)
	{
		for (c = 0; c < 5; c++)
		{
			check(!vg_SG_ClassHas(&p, t, c), "off: nobody has it");
		}
	}
	p.classes = 13;
	p.teams   = VG_PP_TEAM_ALLIES;
	check(!vg_SG_ClassHas(&p, 0, 0) && vg_SG_ClassHas(&p, 1, 0) && !vg_SG_ClassHas(&p, 1, 1) && vg_SG_ClassHas(&p, 1, 2), "class and team");
	check(!vg_SG_ClassHas(&p, 1, -1) && !vg_SG_ClassHas(&p, 1, 5) && !vg_SG_ClassHas(&p, 2, 0), "no such class or team");
	check(vg_SG_Pack(b, sizeof(b), &p) && !strcmp(b, "13 2 5 15 900 550"), "packed");
	vg_SG_Unpack(b, &q);
	check(!memcmp(&p, &q, sizeof(p)), "and back");
	check(!vg_SG_Pack(b, 5, &p) && !b[0], "too small: nothing at all");
	vg_SG_Unpack("", &q);
	check(q.classes == 0 && q.clip == 5, "no key = off");
	vg_SG_Unpack("13 2 5 15 900", &q);
	check(q.classes == 0, "a short one = off");
	vg_SG_Unpack("999 9 0 -4 1 1", &q);
	check(q.classes == (999 & 31) && q.teams == 1 && q.clip == 1 && q.ammo == 0 && q.rate == 200 && q.reload == 100, "limits");
	check(vg_SG_MaxAmmo(&p) == 15, "three fillings");
	p.ammo = 40;
	check(vg_SG_MaxAmmo(&p) == 40, "or the spawn ammo");
}

static void testMolotov(void)
{
	int d, i, sum;

	check(vg_MT_Tick(0) == 0 && vg_MT_Tick(1) == 1, "0 = harmless, never less than 1");
	for (d = 2; d <= 500; d += 2)
	{
		for (i = 0, sum = 0; i < 1000; i += VG_MT_TICK_MS)
		{
			sum += vg_MT_Tick(d);
		}
		check(sum == d, "a second of ticks is the damage per second");
	}
	check(vg_MT_Reaches(0, 0, 24, 110) && vg_MT_Reaches(77, 77, 24, 110) && !vg_MT_Reaches(79, 79, 24, 110), "a circle on the floor");
	check(vg_MT_Reaches(0, 0, -24, 110) && !vg_MT_Reaches(0, 0, -40, 110) && !vg_MT_Reaches(0, 0, 100, 110), "not the floor above or below");
}

int main(void)
{
	testPpsh();
	testBundle();
	testShotgun();
	testMolotov();
	printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
