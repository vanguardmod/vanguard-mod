/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * g_vg_botlimits_core.c - see g_vg_botlimits_core.h.
 */
#include <stdlib.h>
#include "g_vg_botlimits_core.h"

int vg_BotLimits_Parse(const char *text)
{
	char *end;
	long v;

	if (!text)
	{
		return VG_BL_NOLIMIT;
	}
	v = strtol(text, &end, 10);
	/* A typo must not mean 0 = "never": that would empty a class. */
	if (end == text || v < 0)
	{
		return VG_BL_NOLIMIT;
	}
	return v > VG_BL_MAX ? VG_BL_MAX : (int)v;
}

int vg_BotLimits_Free(int limit, int count)
{
	return limit < 0 || count < limit;
}

int vg_BotLimits_PickClass(const int *limits, const int *counts, int want)
{
	static const int order[VG_BL_CLASSES] =
	{
		VG_BL_ENGINEER, VG_BL_MEDIC, VG_BL_FIELDOPS, VG_BL_COVERTOPS, VG_BL_SOLDIER
	};
	int best = -1;
	int i, c;

	if (want < 0 || want >= VG_BL_CLASSES || vg_BotLimits_Free(limits[want], counts[want]))
	{
		return want;
	}
	for (i = 0; i < VG_BL_CLASSES; i++)
	{
		c = order[i];
		if (vg_BotLimits_Free(limits[c], counts[c]) && (best < 0 || counts[c] < counts[best]))
		{
			best = c;
		}
	}
	if (best >= 0)
	{
		return best;
	}
	/* Every class is full. The wanted one goes first, so a bot does not
	 * change its class at every spawn when all are equally exceeded. */
	best = limits[want] > 0 ? want : -1;
	for (i = 0; i < VG_BL_CLASSES; i++)
	{
		c = order[i];
		if (limits[c] > 0 && (best < 0 || counts[c] - limits[c] < counts[best] - limits[best]))
		{
			best = c;
		}
	}
	return best >= 0 ? best : want;
}
