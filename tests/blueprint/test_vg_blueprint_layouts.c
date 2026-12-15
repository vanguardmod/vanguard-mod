/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_blueprint_layouts.c - the shipped Blueprint layouts
 * (etmain/blueprint/<map>.vgbp, packed into the mod pk3) for the four
 * stock maps oasis, radar, railgun and goldrush.
 *
 * Why a test for data files: the layouts were placed and timed on the
 * test rig (concept 2.7), but a later hand edit (a typo, a lost line, a
 * swapped coordinate) would only show on a live server as "this map has
 * no build sites" or as a lopsided race. Here every shipped file must
 *  - fit the game's file buffer (16 KiB, the game refuses larger files),
 *  - parse with no bad line, carry the Foundry, both sites and both base
 *    anchors (a base sets the team's spawn pool),
 *  - survive the writer round trip with the same hash (so the file is in
 *    the canonical form /vg_bp_place writes and the hash in the PR text
 *    is the one the server logs),
 *  - pass the straight-line part of the in-game "/vg_bp_place check":
 *    base -> Foundry and site -> Foundry within 15 % between the teams,
 *    base -> own site between 600 and 2500 units. The constants mirror
 *    VG_BP_CHK_* in g_vg_mode_blueprint.c (game-only, so restated here).
 * The walking-time balance itself is a rig result (route timing with
 * bots), not something a unit test can see.
 *
 * The repository root comes as argv[1] (run_tests.sh passes it), so the
 * test finds the files from any working directory.
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_blueprint.h"

/* Mirrors of the game-only validator constants (g_vg_mode_blueprint.c). */
#define T_FILE_MAX   16384
#define T_BAL_PCT    15
#define T_SITE_MIN   600
#define T_SITE_MAX   2500

static int s_pass, s_fail;

static void check(int ok, const char *map, const char *what)
{
	if (ok)
	{
		s_pass++;
	}
	else
	{
		s_fail++;
		printf("FAIL: %s: %s\n", map, what);
	}
}

/** Read root/etmain/blueprint/<map>.vgbp into buf (NUL-terminated).
 *  @return the length, -1 when missing, -2 when larger than the game's buffer */
static long readLayout(const char *root, const char *map, char *buf, long size)
{
	char  path[1024];
	FILE *f;
	long  n;

	if (strlen(root) + strlen(map) + 32 >= sizeof(path))
	{
		return -1;
	}
	sprintf(path, "%s/etmain/blueprint/%s.vgbp", root, map);
	f = fopen(path, "rb");
	if (!f)
	{
		return -1;
	}
	n = (long)fread(buf, 1, (size_t)(size - 1), f);
	if (n == size - 1 && fgetc(f) != EOF)
	{
		fclose(f);
		return -2;
	}
	fclose(f);
	buf[n] = '\0';
	return n;
}

static void testMap(const char *root, const char *map)
{
	static char    text[T_FILE_MAX + 1];
	static char    again[T_FILE_MAX + 1];
	vg_bp_layout_t l, r;
	int            bad = -1, bad2 = -1, side, bf[2], sf[2], bs;
	long           n = readLayout(root, map, text, (long)sizeof(text));

	check(n != -1, map, "file etmain/blueprint/<map>.vgbp exists");
	check(n != -2, map, "file fits the game's 16 KiB buffer");
	if (n < 0)
	{
		return;
	}
	check(strstr(text, "(vgbp 1)") != NULL, map, "header names format vgbp 1");
	check(vg_BP_LayoutParse(text, &l, &bad) == 1, map, "parses as a valid layout");
	check(bad == 0, map, "no bad line");
	check(l.foundry.set && l.site[VG_BP_SIDE_AXIS].set && l.site[VG_BP_SIDE_ALLIES].set, map, "Foundry and both sites");
	check(l.base[VG_BP_SIDE_AXIS].set && l.base[VG_BP_SIDE_ALLIES].set, map, "both base anchors (spawn pool)");

	/* Canonical form: what /vg_bp_place writes, byte for byte, so the
	 * shipped file and the hash in the PR text are the logged ones. */
	check(vg_BP_LayoutWrite(&l, map, again, (int)sizeof(again)) > 0, map, "writer fits");
	check(strcmp(text, again) == 0, map, "file is in the canonical /vg_bp_place form");
	check(vg_BP_LayoutParse(again, &r, &bad2) == 1 && bad2 == 0, map, "round trip parses");
	check(vg_BP_LayoutHash(&l) == vg_BP_LayoutHash(&r) && vg_BP_LayoutHash(&l) != 0, map, "round trip keeps the hash");

	if (!l.foundry.set || !l.site[0].set || !l.site[1].set || !l.base[0].set || !l.base[1].set)
	{
		return;
	}
	for (side = 0; side < 2; side++)
	{
		bf[side] = vg_BP_Dist(l.base[side].org, l.foundry.org);
		sf[side] = vg_BP_Dist(l.site[side].org, l.foundry.org);
		bs       = vg_BP_Dist(l.base[side].org, l.site[side].org);
		check(bs >= T_SITE_MIN && bs <= T_SITE_MAX, map, side ? "Allied base -> own site 600..2500" : "Axis base -> own site 600..2500");
	}
	check(!vg_BP_BalanceWarn(bf[0], bf[1], T_BAL_PCT), map, "base -> Foundry within 15 % between the teams");
	check(!vg_BP_BalanceWarn(sf[0], sf[1], T_BAL_PCT), map, "site -> Foundry within 15 % between the teams");
	{
		char hex[9];

		vg_BP_HashHex(vg_BP_LayoutHash(&l), hex);
		printf("  %-9s layout=%s base->F %d/%d site->F %d/%d spawns %d/%d cameras %d/%d\n", map, hex, bf[0], bf[1], sf[0], sf[1],
		       l.numSpawns[0], l.numSpawns[1], l.camera[0].set, l.camera[1].set);
	}
}

int main(int argc, char **argv)
{
	static const char *const maps[] = { "oasis", "radar", "railgun", "goldrush" };
	const char               *root  = argc > 1 ? argv[1] : "../..";
	int                      k;

	for (k = 0; k < (int)(sizeof(maps) / sizeof(maps[0])); k++)
	{
		testMap(root, maps[k]);
	}
	printf("test_vg_blueprint_layouts: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
