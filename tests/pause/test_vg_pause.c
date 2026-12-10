/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_pause.c — pins the pause cooldown decision
 * (src/game/g_vg_pause.c, vg_pause_cooldown, v0.23.0). Why each rule
 * exists: g_vg_pause.h.
 */

#include <stdio.h>

#include "g_vg_pause.h"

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
		printf("FAIL %s\n", what);
	}
}

int main(void)
{
	/* off: the default 0 keeps ETLegacy's behaviour exactly */
	check(vg_Pause_CooldownLeft(10000, 10001, 0) == 0, "0 = off");
	check(vg_Pause_CooldownLeft(10000, 10001, -5) == 0, "negative = off");
	/* a team that has not paused yet may always pause */
	check(vg_Pause_CooldownLeft(0, 50000, 120) == 0, "no previous pause");
	/* counting, rounded up */
	check(vg_Pause_CooldownLeft(10000, 10000, 120) == 120, "right after resume");
	check(vg_Pause_CooldownLeft(10000, 10001, 120) == 120, "rounded up, never 0 while refusing");
	check(vg_Pause_CooldownLeft(10000, 129001, 120) == 1, "last second");
	check(vg_Pause_CooldownLeft(10000, 130000, 120) == 0, "exactly over");
	check(vg_Pause_CooldownLeft(10000, 999999, 120) == 0, "long over");
	/* clamp: one hour at most */
	check(vg_Pause_CooldownLeft(10000, 10000, 999999) == VG_PAUSE_COOLDOWN_MAX, "clamped to one hour");
	/* clock going backwards is treated as "just resumed" */
	check(vg_Pause_CooldownLeft(10000, 5000, 30) == 30, "time before resume");
	printf("%d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
