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
 * bg_vg_kinds.c - see bg_vg_kinds.h.
 */

#include <math.h>

#include "bg_vg_kinds.h"

static const struct
{
	int kindShift, kindBits;
	int maskShift, maskBits;
} s_slot[VG_KS_COUNT] =
{
	{ 0, 0x3, 4, 0xf },
	{ 2, 0x1, 8, 0x3 }
};

int vg_KD_Get(int stat, vg_kindSlot_t slot)
{
	return (stat >> s_slot[slot].kindShift) & s_slot[slot].kindBits;
}

int vg_KD_Mask(int stat, vg_kindSlot_t slot)
{
	return (stat >> s_slot[slot].maskShift) & s_slot[slot].maskBits;
}

int vg_KD_TripLeft(int stat)
{
	return (stat >> 10) & 0x1f;
}

int vg_KD_Pack(int mineMask, int mine, int smokeMask, int smoke, int tripLeft)
{
	int stat = 0;

	mineMask  &= 0xf;
	smokeMask &= 0x3;
	/* Only the stock kind = nothing to choose = nothing to send. */
	if (mineMask != (1 << VG_KD_MINE_STOCK))
	{
		stat |= mineMask << 4 | vg_KD_Valid(mineMask, mine);
	}
	if (smokeMask != (1 << VG_KD_SMOKE_STOCK))
	{
		stat |= smokeMask << 8 | vg_KD_Valid(smokeMask, smoke) << 2;
	}
	if (mineMask & (1 << VG_KD_MINE_TRIP))
	{
		stat |= (tripLeft < 0 ? 0 : (tripLeft > 31 ? 31 : tripLeft)) << 10;
	}
	return stat;
}

int vg_KD_Valid(int mask, int wish)
{
	int i;

	if (wish >= 0 && wish < 4 && (mask & (1 << wish)))
	{
		return wish;
	}
	for (i = 0; i < 4; i++)
	{
		if (mask & (1 << i))
		{
			return i;
		}
	}
	return 0;
}

int vg_KD_Count(int mask)
{
	int i, n = 0;

	for (i = 0; i < 4; i++)
	{
		n += (mask >> i) & 1;
	}
	return n;
}

int vg_KD_Next(int mask, int cur, int wrap)
{
	int i;

	for (i = cur + 1; i < 4; i++)
	{
		if (mask & (1 << i))
		{
			return i;
		}
	}
	for (i = 0; wrap && i < cur; i++)
	{
		if (mask & (1 << i))
		{
			return i;
		}
	}
	return -1;
}

vg_kindPress_t vg_KD_Press(int mask, int cur, int on, int others, int *next)
{
	if (!on || vg_KD_Count(mask) < 2)
	{
		return VG_KP_STOCK;
	}
	*next = vg_KD_Next(mask, cur, 0);
	if (*next >= 0)
	{
		return VG_KP_KIND;
	}
	if (others)
	{
		return VG_KP_OTHER;
	}
	*next = vg_KD_Next(mask, cur, 1);
	return VG_KP_KIND;
}

int vg_GAS_Radius(int lived, int radius, int durationMs)
{
	if (lived < 0)
	{
		lived = 0;
	}
	if (lived < VG_GAS_GROW_MS)
	{
		return 16 + (radius > 16 ? (radius - 16) * lived / VG_GAS_GROW_MS : 0);
	}
	if (lived < VG_GAS_GROW_MS + durationMs)
	{
		return radius;
	}
	return lived < VG_GAS_GROW_MS + durationMs + VG_GAS_FADE_MS ? -1 : 0;
}

int vg_GAS_DrawRadius(int radius)
{
	/* A puff flies radius / 2 and is then 16 + 1.25 * radius / 2 wide:
	 * its edge is at about 0.81 * radius + 8. */
	return radius <= 0 ? radius : (radius < 24 ? 17 : (radius - 8) * 16 / 13);
}

float vg_KD_JumpSpeed(float height, float gravity)
{
	return (height <= 0.0f || gravity <= 0.0f) ? 0.0f : (float)sqrt(2.0 * (double)gravity * (double)height);
}

int vg_KD_JumpTime(float height, float gravity)
{
	return (height <= 0.0f || gravity <= 0.0f) ? 0 : (int)(1000.0 * sqrt(2.0 * (double)height / (double)gravity));
}

float vg_KD_ListAlpha(int mode, int kinds, int keyAge, int changeAge, int ms)
{
	int age = keyAge;

	if (mode < VG_WLM_NEVER)
	{
		mode = kinds ? VG_WLM_KEY : VG_WLM_NEVER;
	}
	if (mode == VG_WLM_NEVER)
	{
		return 0.0f;
	}
	if (mode >= VG_WLM_ALWAYS)
	{
		return 1.0f;
	}
	if (mode == VG_WLM_CHANGE && changeAge >= 0 && (age < 0 || changeAge < age))
	{
		age = changeAge;
	}
	if (age < 0 || age >= ms)
	{
		return 0.0f;
	}
	return ms - age < VG_WL_FADE_MS ? (float)(ms - age) / (float)VG_WL_FADE_MS : 1.0f;
}
