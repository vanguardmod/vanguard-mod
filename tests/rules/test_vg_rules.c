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
 * test_vg_rules.c - table, limits, configstring and sums of the small
 * play rules (src/game/bg_vg_rules.c). argv[1] is the source of the map
 * settings list: every rule has to be in it.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bg_vg_rules.h"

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

static void testTable(const char *listFile)
{
	static char text[200000];
	FILE        *f = fopen(listFile, "rb");
	size_t      n  = 0;
	int         i, k;

	check(f != NULL, "map settings list readable");
	if (f)
	{
		n = fread(text, 1, sizeof(text) - 1, f);
		fclose(f);
	}
	text[n] = 0;
	for (i = 0; i < VG_RL_COUNT; i++)
	{
		const vg_ruleDef_t *d = vg_RL_Def(i);
		char               quoted[80];

		/* A row too few or too many in the table ends here. */
		check(d->cvar && !strncmp(d->cvar, "vg_fun_", 7) && strlen(d->cvar) < 48, "cvar name");
		check(d->min <= d->def && d->def <= d->max && d->min < d->max, d->cvar);
		check(vg_RL_Clamp(i, d->def) == d->def && vg_RL_Clamp(i, d->min - 5) == d->min && vg_RL_Clamp(i, d->max + 5) == d->max, d->cvar);
		sprintf(quoted, "\"%s\"", d->cvar);
		check(strstr(text, quoted) != NULL, d->cvar);
		for (k = 0; k < i; k++)
		{
			check(strcmp(vg_RL_Def(k)->cvar, d->cvar) != 0, "name used twice");
		}
	}
	check(vg_RL_Def(-1) == vg_RL_Def(0) && vg_RL_Def(VG_RL_COUNT) == vg_RL_Def(0), "outside the table");
	/* First, last and a few in between: enum and table in step. */
	check(!strcmp(vg_RL_Def(VG_RL_FF_LANDMINES)->cvar, "vg_fun_ff_landmines"), "order 1");
	check(!strcmp(vg_RL_Def(VG_RL_MINESPOT)->cvar, "vg_fun_minespot"), "order 2");
	check(!strcmp(vg_RL_Def(VG_RL_AMMOPACK_HELMET)->cvar, "vg_fun_ammopack_helmet"), "order 3");
	check(!strcmp(vg_RL_Def(VG_RL_DROP_HINT)->cvar, "vg_fun_weapon_ammohint"), "order 4");
	check(!strcmp(vg_RL_Def(VG_RL_SMOKE_XP)->cvar, "vg_fun_smoke_xp"), "order 5");
	check(!strcmp(vg_RL_Def(VG_RL_KILL_CHARGE)->cvar, "vg_fun_kill_charge"), "order 6");
	check(!strcmp(vg_RL_Def(VG_RL_GOOMBA_GIB)->cvar, "vg_fun_goomba_gib"), "order 7");
	check(!strcmp(vg_RL_Def(VG_RL_HITSOUND_TEAM)->cvar, "vg_fun_hitsound_team"), "order 8");
	check(!strcmp(vg_RL_Def(VG_RL_REVIVE_ALL)->cvar, "vg_fun_revive_all"), "order 9");
	check(!strcmp(vg_RL_Def(VG_RL_HEALTH_COVERTOPS)->cvar, "vg_fun_health_covertops"), "order 10");
	check(!strcmp(vg_RL_Def(VG_RL_AMMO_VIEW)->cvar, "vg_fun_ammo_view"), "order 11");
	/* The air left is a signed 16 bit number of ms on the network. */
	check(vg_RL_Def(VG_RL_BREATH)->max * 1000 < 32768, "breath fits");
}

static int samePm(const vg_rulesPm_t *a, const vg_rulesPm_t *b)
{
	return a->smgRate == b->smgRate && a->jumpStamina == b->jumpStamina && a->adrenalineCharge == b->adrenalineCharge
	       && a->smgChoice == b->smgChoice && a->satchelSwitch == b->satchelSwitch && a->gunShowsHim == b->gunShowsHim
	       && a->switchSpeed == b->switchSpeed && a->breath == b->breath && a->grenadeWarn == b->grenadeWarn && a->woundedNames == b->woundedNames;
}

static void testPack(void)
{
	static const char *bad[] = { "", "1", "1,2,3,4", "x", ",,,,", "120,0,100,0", "120,0,100,0,0", "120,0,100,0,0,1", "120,0,100,0,0,1,100,12,0" };
	vg_rulesPm_t      p, q, def;
	char              b[96], tiny[4];
	int               i;

	vg_RL_PmDefault(&def);
	check(vg_RL_PmPack(&def, b, sizeof(b)) == 0 && !b[0], "stock sends nothing");
	for (i = 0; i < 2000; i++)
	{
		p.smgRate          = 25 + rand() % 376;
		p.jumpStamina      = rand() % 101;
		p.adrenalineCharge = rand() % 101;
		p.smgChoice        = rand() & 1;
		p.satchelSwitch    = rand() & 1;
		p.gunShowsHim      = rand() & 1;
		p.switchSpeed      = 25 + rand() % 376;
		p.breath           = 1 + rand() % 30;
		p.grenadeWarn      = rand() % 1001;
		p.woundedNames     = rand() & 1;
		vg_RL_PmPack(&p, b, sizeof(b));
		vg_RL_PmUnpack(b, &q);
		check(samePm(&p, &q), "pack and unpack");
	}
	check(vg_RL_PmPack(&p, tiny, sizeof(tiny)) == 0 && !tiny[0], "no room");
	for (i = 0; i < (int)(sizeof(bad) / sizeof(bad[0])); i++)
	{
		vg_RL_PmUnpack(bad[i], &q);
		check(samePm(&q, &def), "broken text gives stock");
	}
	vg_RL_PmUnpack(NULL, &q);
	check(samePm(&q, &def), "no text gives stock");
	vg_RL_PmUnpack("99999,-5,900,7,-1,9,1,999,-3,5", &q);
	check(q.smgRate == 400 && q.jumpStamina == 0 && q.adrenalineCharge == 100 && q.smgChoice == 1 && q.satchelSwitch == 1 && q.gunShowsHim == 1
	      && q.switchSpeed == 25 && q.breath == 30 && q.grenadeWarn == 0 && q.woundedNames == 1, "limits on the client");
}

static void testSpawnAndLine(void)
{
	int n, last = 0;

	check(vg_RL_SpawnTime(30000, 3, 0, 50) == 30000, "off");
	check(vg_RL_SpawnTime(30000, 12, 12, 50) == 30000 && vg_RL_SpawnTime(30000, 40, 12, 50) == 30000, "full server");
	check(vg_RL_SpawnTime(30000, 0, 12, 50) == 15000 && vg_RL_SpawnTime(30000, -1, 12, 50) == 15000, "empty server");
	check(vg_RL_SpawnTime(30000, 6, 12, 50) == 22000, "half way, whole seconds");
	check(vg_RL_SpawnTime(5000, 0, 64, 10) == 1000 && vg_RL_SpawnTime(1000, 0, 64, 10) == 1000 && vg_RL_SpawnTime(0, 0, 64, 10) == 0, "short times");
	for (n = 0; n <= 20; n++)
	{
		int t = vg_RL_SpawnTime(20000, n, 20, 30);

		check(t >= last && t <= 20000 && t % 1000 == 0, "grows with the players");
		last = t;
	}

	check(vg_RL_NearLine(5, 5, 0, 0, 0, 0, 8) && !vg_RL_NearLine(6, 6, 0, 0, 0, 0, 8), "point");
	check(vg_RL_NearLine(500, 90, 0, 0, 1000, 0, 100) && !vg_RL_NearLine(500, 110, 0, 0, 1000, 0, 100), "beside the line");
	check(vg_RL_NearLine(1080, 0, 0, 0, 1000, 0, 100) && !vg_RL_NearLine(1120, 0, 0, 0, 1000, 0, 100) && !vg_RL_NearLine(-120, 0, 0, 0, 1000, 0, 100), "ends");
	check(vg_RL_NearLine(-700, -700, 0, 0, -1000, -1000, 5), "negative direction");
}

static void testSums(void)
{
	int s, v;

	check(vg_RL_ShotTime(150, 100) == 150 && vg_RL_ShotTime(150, 0) == 150, "stock rate");
	check(vg_RL_ShotTime(150, 200) == 75 && vg_RL_ShotTime(150, 50) == 300 && vg_RL_ShotTime(20, 400) == 10, "rates");

	check(vg_RL_MineTriggers(0, 1, 0, 0) == 1, "stock: everybody sets it off");
	for (v = 0; v < 3; v++)
	{
		check(vg_RL_MineTriggers(v, 0, 0, 0) == 1 && vg_RL_MineDefuse(v, 0, 0) == 1, "enemies always");
	}
	check(!vg_RL_MineTriggers(1, 1, 0, 0) && vg_RL_MineTriggers(1, 1, 1, 0), "1: own engineers");
	check(!vg_RL_MineTriggers(2, 1, 1, 0) && vg_RL_MineTriggers(2, 1, 1, 1), "2: only the owner");
	check(vg_RL_MineDefuse(1, 1, 0) && !vg_RL_MineDefuse(2, 1, 0) && vg_RL_MineDefuse(2, 1, 1), "defuse");

	/* stock values: seen 1, loud 1, mounted 1, any 0 */
	for (s = 0; s < 2; s++)
	{
		check(vg_RL_DisguiseLost(VG_DS_NEVER, s, 1, 1, 1, 0) == 0, "stock knife");
		check(vg_RL_DisguiseLost(VG_DS_SILENT, s, 1, 1, 1, 0) == s, "stock silent");
		check(vg_RL_DisguiseLost(VG_DS_LOUD, s, 1, 1, 1, 0) == 1, "stock loud");
		check(vg_RL_DisguiseLost(VG_DS_MOUNTED, s, 1, 1, 1, 0) == 1, "stock mounted");
		check(vg_RL_DisguiseLost(VG_DS_SILENT, s, 0, 1, 1, 0) == 0, "keeps it when seen");
		check(vg_RL_DisguiseLost(VG_DS_LOUD, s, 1, 0, 1, 0) == 0, "keeps it loud");
		check(vg_RL_DisguiseLost(VG_DS_MOUNTED, s, 1, 1, 0, 0) == 0, "keeps it at the gun");
		check(vg_RL_DisguiseLost(VG_DS_NEVER, s, 0, 0, 0, 1) == s, "any weapon when seen");
	}

	check(vg_RL_ChargeStart(100000, 30000, 0) == 100000, "empty bar");
	check(vg_RL_ChargeStart(100000, 30000, 100) == 70000, "full bar");
	check(vg_RL_ChargeStart(100000, 30000, 50) == 85000 && vg_RL_ChargeStart(100000, 30000, 900) == 70000, "half, limit");

	for (v = 0; v < 400; v++)
	{
		check(vg_RL_Percent(v, 100) == v && vg_RL_Percent(v, 0) == 0 && vg_RL_Percent(v, 50) == v / 2, "percent");
	}
}

int main(int argc, char **argv)
{
	testTable(argc > 1 ? argv[1] : "");
	testPack();
	testSums();
	testSpawnAndLine();
	printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
