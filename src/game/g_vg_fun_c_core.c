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
 * g_vg_fun_c_core.c — SDK-free rules of the group-C fun features. See
 * g_vg_fun_c_core.h for what each function decides and why it lives
 * here; tests/fun_c/test_vg_fun_c.c pins every rule.
 *
 * Clean-room note: sprees, multikills, "fear" credit and crazy gravity
 * are known from other ET mods; only the behaviour descriptions in
 * vanguard-dev research/fun-feature-catalogue.md were used, no code.
 */

#include <stdio.h>
#include <string.h>

#include "g_vg_fun_c_core.h"

int vg_FunC_SpreeTier(int kills, int step)
{
	int tier;

	/* step < 2 would announce every single kill, which is exactly the
	 * spam the step exists to prevent; the glue clamps, this is the
	 * safety net for the unit test and future callers. */
	if (step < 2)
	{
		step = 2;
	}
	if (kills < step || kills % step != 0)
	{
		return 0;
	}
	tier = kills / step;
	return tier > VG_SPREE_TIERS ? VG_SPREE_TIERS : tier;
}

int vg_FunC_MultikillNext(int count, int lastKill, int now, int windowMs)
{
	/* No running chain, a window of 0 (multikills effectively off) or a
	 * clock that went backwards (map_restart resets level.time, the
	 * per-client state may survive a warmup restart): start over. */
	if (count <= 0 || windowMs <= 0 || now < lastKill)
	{
		return 1;
	}
	/* Inclusive bound: a kill exactly windowMs after the previous one
	 * still chains — the documented meaning of "within N ms". */
	if (now - lastKill <= windowMs)
	{
		return count + 1;
	}
	return 1;
}

int vg_FunC_MultikillName(int chain)
{
	if (chain < 2)
	{
		return -1;
	}
	if (chain - 2 >= VG_MULTIKILL_NAMES)
	{
		return VG_MULTIKILL_NAMES - 1;
	}
	return chain - 2;
}

int vg_FunC_FearCounts(int now, int lastHurt, int windowMs)
{
	if (windowMs <= 0 || lastHurt <= 0 || lastHurt > now)
	{
		/* lastHurt 0 = never hurt since spawn (lasthurt_time starts at
		 * 0); a future time means the level clock was reset. */
		return 0;
	}
	return (now - lastHurt <= windowMs) ? 1 : 0;
}

/* Round v to the nearest multiple of step inside [lo, hi]. */
static int vg_FunC_RoundIn(int v, int lo, int hi, int step)
{
	int r;

	if (step <= 1)
	{
		return v;
	}
	r = ((v + step / 2) / step) * step;
	/* Rounding can leave the range at both ends (e.g. lo 105, step 50
	 * gives 100); step back inside, and give up rounding if the range
	 * is narrower than one step. */
	while (r > hi)
	{
		r -= step;
	}
	while (r < lo)
	{
		r += step;
	}
	return (r > hi) ? v : r;
}

int vg_FunC_CrazyGravityPick(int lo, int hi, int prev, int minDelta, int round, int rnd1, int rnd2)
{
	int span, v;

	if (lo > hi)
	{
		int t = lo;

		lo = hi;
		hi = t;
	}
	span = hi - lo + 1;
	if (rnd1 < 0)
	{
		rnd1 = -rnd1;
	}
	if (rnd2 < 0)
	{
		rnd2 = -rnd2;
	}

	v = vg_FunC_RoundIn(lo + rnd1 % span, lo, hi, round);

	/* Too close to the current value? Second try with the other random
	 * number; if that is still too close, jump to the far end of the
	 * range from prev, which is the most noticeable change possible.
	 * Ranges narrower than minDelta simply give what they can. */
	if (prev > 0 && minDelta > 0 && (v - prev < minDelta && prev - v < minDelta))
	{
		v = vg_FunC_RoundIn(lo + rnd2 % span, lo, hi, round);
		if (v - prev < minDelta && prev - v < minDelta)
		{
			v = (prev - lo > hi - prev) ? lo : hi;
		}
	}
	return v;
}

int vg_FunC_Metres(float units, float unitsPerMetre)
{
	if (unitsPerMetre <= 0.0f)
	{
		unitsPerMetre = 1.0f;
	}
	if (units < 0.0f)
	{
		units = -units;
	}
	return (int)(units / unitsPerMetre + 0.5f);
}

static const char *s_textKeys[VG_SPT_COUNT] =
{
	"spree1", "spree2", "spree3", "spree4", "spree5", "spree6",
	"kills2", "kills3", "kills4", "kills5", "kills6",
	"firstblood", "headshot", "revenge", "ended", "over", "revives", "deaths"
};

const char *vg_FunC_TextKey(int i)
{
	return i >= 0 && i < VG_SPT_COUNT ? s_textKeys[i] : "";
}

int vg_FunC_TextLine(const char *line, char table[VG_SPT_COUNT][VG_SPT_LEN])
{
	const char *eq;
	int        i, n = 0, len;

	while (*line == ' ' || *line == '\t')
	{
		line++;
	}
	if (!line[0] || line[0] == '#' || line[0] == '/' || line[0] == '\r' || line[0] == '\n')
	{
		return 0;
	}
	eq = strchr(line, '=');
	if (!eq)
	{
		return -1;
	}
	len = (int)(eq - line);
	while (len > 0 && (line[len - 1] == ' ' || line[len - 1] == '\t'))
	{
		len--;
	}
	for (i = 0; i < VG_SPT_COUNT; i++)
	{
		if ((int)strlen(s_textKeys[i]) == len && !strncmp(s_textKeys[i], line, (size_t)len))
		{
			break;
		}
	}
	if (i == VG_SPT_COUNT)
	{
		return -1;
	}
	for (eq++; *eq == ' ' || *eq == '\t'; eq++)
	{
	}
	/* Nothing that would end the server command or be read as a format. */
	for (; *eq && *eq != '\r' && *eq != '\n' && n < VG_SPT_LEN - 1; eq++)
	{
		table[i][n++] = (*eq == '"' || *eq == '%' || *eq == ';' || *eq == '\\' || (unsigned char)*eq < ' ') ? ' ' : *eq;
	}
	while (n > 0 && table[i][n - 1] == ' ')
	{
		n--;
	}
	table[i][n] = 0;
	return 1;
}

void vg_FunC_TextFill(const char *text, const char *name, const char *other, int count, char *out, int size)
{
	char num[16];
	int  n = 0;

	sprintf(num, "%d", count);
	while (*text && n < size - 1)
	{
		const char *put = NULL;

		if (text[0] == '[' && text[1] && text[2] == ']')
		{
			put = text[1] == 'n' ? name : (text[1] == 'o' ? other : (text[1] == 'k' ? num : NULL));
		}
		if (!put)
		{
			out[n++] = *text++;
			continue;
		}
		while (*put && n < size - 1)
		{
			out[n++] = *put++;
		}
		text += 3;
	}
	out[n] = 0;
}
