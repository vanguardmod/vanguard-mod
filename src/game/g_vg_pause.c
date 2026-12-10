/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * g_vg_pause.c — pause cooldown decision. Why: g_vg_pause.h. The game
 * glue lives in g_cmds_ext.c (G_pause_cmd refuses) and g_match.c
 * (G_delayPrint stamps the resume time).
 */

#include "g_vg_pause.h"

int vg_Pause_CooldownLeft(int resumeTime, int now, int cooldownSec)
{
	int left;

	if (cooldownSec <= 0 || resumeTime <= 0)
	{
		return 0;
	}
	if (cooldownSec > VG_PAUSE_COOLDOWN_MAX)
	{
		cooldownSec = VG_PAUSE_COOLDOWN_MAX;
	}
	/* now < resumeTime cannot happen inside one map (level.time only
	 * grows); treat it as "just resumed" rather than trusting it. */
	if (now < resumeTime)
	{
		now = resumeTime;
	}
	left = cooldownSec * 1000 - (now - resumeTime);
	if (left <= 0)
	{
		return 0;
	}
	return (left + 999) / 1000;
}
