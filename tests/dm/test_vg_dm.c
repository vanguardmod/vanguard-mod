/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * Unit test of the Deathmatch rules (src/game/bg_vg_dm.c).
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_dm.h"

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

static void test_settings(void)
{
	int i, k;

	for (i = 0; i < VG_DM_NUM_SETTINGS; i++)
	{
		const vg_dm_setting_def_t *d = vg_DM_Setting(i);
		int                       def;

		check(d && !strncmp(d->cvar, "vg_mode_dm_", 11) && sscanf(d->def, "%d", &def) == 1, "row");
		check(vg_DM_Clamp(i, def) == def && vg_DM_Clamp(i, d->min - 1) == d->min && vg_DM_Clamp(i, d->max + 1) == d->max, d->cvar);
		for (k = 0; k < i; k++)
		{
			check(strcmp(vg_DM_Setting(k)->cvar, d->cvar) != 0, "name used twice");
		}
	}
	check(!vg_DM_Setting(-1) && !vg_DM_Setting(VG_DM_NUM_SETTINGS) && vg_DM_Clamp(99, 5) == 0, "outside");
	check(!strcmp(vg_DM_Setting(VG_DM_MAPTIME)->cvar, "vg_mode_dm_maptime"), "order");
}

static void test_leader(void)
{
	int           kills[6] = { 3, 9, 7, 9, -2, 50 }, second;
	unsigned char plays[6] = { 1, 1, 1, 0, 1, 0 };

	check(vg_DM_Leader(kills, plays, 6, &second) == 1 && second == 7, "leader; who does not play does not count");
	plays[3] = 1;
	check(vg_DM_Leader(kills, plays, 6, &second) == -1 && second == 9, "two at the top");
	kills[2] = 12;
	check(vg_DM_Leader(kills, plays, 6, &second) == 2 && second == 9, "tie below the leader does not matter");
	memset(plays, 0, sizeof(plays));
	check(vg_DM_Leader(kills, plays, 6, &second) == -1 && second == 0, "nobody here");
	plays[4] = 1;
	check(vg_DM_Leader(kills, plays, 6, &second) == 4 && second == 0, "alone, below zero");
	plays[0]  = 1;
	kills[0]  = -5;
	check(vg_DM_Leader(kills, plays, 6, &second) == 4 && second == -5, "second below zero");
}

static void test_place(void)
{
	int           kills[5] = { 3, 9, 9, 1, 100 };
	unsigned char plays[5] = { 1, 1, 1, 1, 0 };

	check(vg_DM_Place(kills, plays, 5, 1) == 1 && vg_DM_Place(kills, plays, 5, 2) == 1, "shared first place");
	check(vg_DM_Place(kills, plays, 5, 0) == 3 && vg_DM_Place(kills, plays, 5, 3) == 4, "the others");
}

static void test_cs(void)
{
	static const char *bad[] = { "", "1", "1 2", "x 1 2", "30 5 7 9", "30 64 7", "-1 2 3", "30 -2 7", "30 5 7x", "99999999999999999999 1 2" };
	vg_dm_cs_t        a, b;
	char              buf[32], tiny[4];
	int               i;

	for (i = -1; i < 64; i++)
	{
		a.target = i * 50 + 50;
		a.slot   = i;
		a.kills  = i * 7 - 20;
		check(vg_DM_PackCS(buf, sizeof(buf), &a) > 0 && vg_DM_UnpackCS(buf, &b), "pack");
		check(a.target == b.target && a.slot == b.slot && a.kills == b.kills, "the same comes out");
	}
	check(!vg_DM_PackCS(tiny, sizeof(tiny), &a) && !tiny[0], "no room");
	a.slot = 64;
	check(!vg_DM_PackCS(buf, sizeof(buf), &a) && !vg_DM_PackCS(buf, sizeof(buf), NULL), "not valid");
	for (i = 0; i < (int)(sizeof(bad) / sizeof(bad[0])); i++)
	{
		check(!vg_DM_UnpackCS(bad[i], &b) && b.slot == -1 && !b.kills, bad[i]);
	}
	check(!vg_DM_UnpackCS(NULL, &b) && b.slot == -1, "nothing");
}

int main(void)
{
	test_settings();
	test_leader();
	test_place();
	test_cs();
	printf("vg_dm: %d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
