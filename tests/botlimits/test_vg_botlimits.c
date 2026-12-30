/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * test_vg_botlimits.c - the decisions of vg_bot_max_*.
 */
#include <stdio.h>
#include <string.h>

#include "g_vg_botlimits_core.h"

static int s_bad;

static void check(int ok, const char *what)
{
	if (!ok)
	{
		printf("FAIL %s\n", what);
		s_bad++;
	}
}

/* Classes: soldier, medic, engineer, field ops, covert ops. */
static int pick(int l0, int l1, int l2, int l3, int l4, int c0, int c1, int c2, int c3, int c4, int want)
{
	int l[VG_BL_CLASSES], c[VG_BL_CLASSES];

	l[0] = l0; l[1] = l1; l[2] = l2; l[3] = l3; l[4] = l4;
	c[0] = c0; c[1] = c1; c[2] = c2; c[3] = c3; c[4] = c4;
	return vg_BotLimits_PickClass(l, c, want);
}

int main(void)
{
	int k, b, cls;

	check(vg_BotLimits_Parse("-1") == -1 && vg_BotLimits_Parse("-7") == -1, "below 0: no limit");
	check(vg_BotLimits_Parse("") == -1 && vg_BotLimits_Parse(NULL) == -1 && vg_BotLimits_Parse("abc") == -1, "a typo is no limit, not never");
	check(vg_BotLimits_Parse("0") == 0 && vg_BotLimits_Parse(" 3") == 3 && vg_BotLimits_Parse("999") == VG_BL_MAX, "numbers");
	check(vg_BotLimits_Free(-1, 50) && vg_BotLimits_Free(1, 0) && !vg_BotLimits_Free(1, 1) && !vg_BotLimits_Free(0, 0), "room");

	for (k = 0; k < VG_BL_CLASSES; k++)
	{
		check(pick(-1, -1, -1, -1, -1, 9, 9, 9, 9, 9, k) == k, "no limits: the wish");
	}
	check(pick(1, -1, -1, -1, -1, 0, 0, 0, 0, 0, 0) == 0, "room: the wish");
	check(pick(1, -1, -1, -1, -1, 1, 1, 1, 1, 0, 0) == 4, "full: the class with the fewest bots");
	check(pick(0, -1, -1, -1, -1, 0, 0, 0, 0, 0, 0) == 2, "a tie: engineer first");
	check(pick(0, -1, 0, -1, 0, 0, 0, 0, 0, 0, 4) == 1, "then medic");
	check(pick(0, 0, 1, 0, 0, 0, 0, 3, 0, 0, 0) == 2, "more bots than places: never a class with 0");
	check(pick(1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0) == 0, "all equally full: the wish, no changing around");
	check(pick(1, 1, 1, 1, 1, 2, 1, 2, 2, 2, 0) == 1, "all full: the least exceeded");
	check(pick(0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 3) == 3, "all 0: the wish, a bot must play something");
	check(pick(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9) == 9 && pick(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1) == -1, "no class: untouched");

	/* A whole team spawns one after another, everybody wants to be a
	 * soldier: no limit is broken while there is room elsewhere. */
	for (cls = 0; cls < VG_BL_CLASSES; cls++)
	{
		int l[VG_BL_CLASSES], c[VG_BL_CLASSES];

		memset(c, 0, sizeof(c));
		l[0] = 1; l[1] = 3; l[2] = -1; l[3] = 2; l[4] = 0;
		for (b = 0; b < 12; b++)
		{
			c[vg_BotLimits_PickClass(l, c, cls)]++;
		}
		check(c[0] <= 1 && c[1] <= 3 && c[3] <= 2 && c[4] == 0 && c[0] + c[1] + c[2] + c[3] + c[4] == 12, "twelve bots, limits kept");
	}

	if (s_bad)
	{
		printf("%d FAILED\n", s_bad);
	}
	else
	{
		printf("bot limits: all tests passed\n");
	}
	return s_bad ? 1 : 0;
}
