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


/* Unit test of bg_vg_tdm.c. */

#include <stdio.h>
#include <string.h>

#include "bg_vg_tdm.h"

static int s_n, s_bad;

static void num(int got, int want, const char *what)
{
	s_n++;
	if (got != want)
	{
		s_bad++;
		printf("FAIL %s: %d, want %d\n", what, got, want);
	}
}

/** One death: team and points as one number, team * 10 + points. */
static void death(int v, int k, int self, int neg, int team, int points, const char *what)
{
	int p, t = vg_TDM_Death(v, k, self, neg, &p);

	num(t * 10 + p, team * 10 + points, what);
}

int main(void)
{
	static const char *const bad[] =
	{
		"", "1", "1 2", "1 2 3 4", "1 2 3 ", "1 2 -3", "a b c", "1 2 3x", "9999999 1 1", "1  999999 1",
		"111111111111111111111111111111 1 1"
	};
	vg_tdm_cs_t a, b;
	char        buf[64];
	int         i, r;

	/* deaths */
	death(1, 2, 0, 1, 2, 1, "Allies kill Axis");
	death(2, 1, 0, 1, 1, 1, "Axis kill Allies");
	death(1, 1, 1, 1, 1, -1, "selfkill");
	death(1, 1, 1, 0, 0, 0, "selfkill, not counted");
	death(2, 2, 0, 1, 2, -1, "teamkill");
	death(2, 2, 0, 0, 0, 0, "teamkill, not counted");
	death(1, 0, 0, 1, 0, 0, "killed by the map");
	death(1, 3, 0, 1, 0, 0, "killed by a spectator slot");
	death(0, 1, 0, 1, 0, 0, "victim without a team");

	/* the end */
	num(vg_TDM_TargetWinner(99, 0, 100), VG_TDM_WIN_NONE, "one short");
	num(vg_TDM_TargetWinner(100, 99, 100), VG_TDM_WIN_AXIS, "Axis there");
	num(vg_TDM_TargetWinner(3, 119, 100), VG_TDM_WIN_ALLIES, "bonus jumps over the target");
	num(vg_TDM_TargetWinner(120, 110, 100), VG_TDM_WIN_AXIS, "target lowered: the higher one");
	num(vg_TDM_TargetWinner(110, 110, 100), VG_TDM_WIN_NONE, "target lowered, level: play on");
	num(vg_TDM_TargetWinner(5, 0, 0), VG_TDM_WIN_NONE, "no target");
	num(vg_TDM_Leader(0, 0), VG_TDM_WIN_DRAW, "0:0");
	num(vg_TDM_Leader(-1, 0), VG_TDM_WIN_ALLIES, "below zero");
	num(vg_TDM_Leader(-1, -2), VG_TDM_WIN_AXIS, "both below zero");
	num(vg_TDM_TargetCounts(VG_TDM_TYPE_TIME, 60000), 0, "time only");
	num(vg_TDM_TargetCounts(VG_TDM_TYPE_TIME, 0), 1, "time only without a clock");
	num(vg_TDM_TargetCounts(VG_TDM_TYPE_BOTH, 60000), 1, "both");
	num(vg_TDM_TargetCounts(VG_TDM_TYPE_SCORE, 60000), 1, "score");
	num(vg_TDM_MapClock(VG_TDM_TYPE_SCORE, 100, 15, &r), 0, "score only: no clock");
	num(r, 100, "the target ends it");
	num(vg_TDM_MapClock(VG_TDM_TYPE_BOTH, 100, 15, &r), 15, "both: own clock");
	num(r, 100, "or the target");
	num(vg_TDM_MapClock(VG_TDM_TYPE_TIME, 100, 0, &r), 0, "time only, no clock");
	num(r, 0, "nothing else ends it");

	/* settings */
	for (i = 0; i < VG_TDM_NUM_SETTINGS; i++)
	{
		const vg_tdm_setting_def_t *d = vg_TDM_Setting(i);
		int                        def;

		num(sscanf(d->def, "%d", &def), 1, d->cvar);
		num(vg_TDM_Clamp(i, def), def, "the default is in range");
		num(vg_TDM_Clamp(i, -5000), d->min, "low");
		num(vg_TDM_Clamp(i, 50000), d->max, "high");
	}
	num(vg_TDM_Setting(-1) == NULL && vg_TDM_Setting(VG_TDM_NUM_SETTINGS) == NULL, 1, "no such setting");

	/* the configstring */
	a.axis = -12;
	a.allies = 340;
	a.target = 100;
	num(vg_TDM_PackCS(buf, sizeof(buf), &a) > 0 && vg_TDM_UnpackCS(buf, &b) && !memcmp(&a, &b, sizeof(a)), 1, "round trip");
	a.axis = -VG_TDM_SCORE_MAX;
	a.allies = VG_TDM_SCORE_MAX;
	num(vg_TDM_PackCS(buf, sizeof(buf), &a) > 0 && vg_TDM_UnpackCS(buf, &b) && !memcmp(&a, &b, sizeof(a)), 1, "extremes");
	num(vg_TDM_PackCS(buf, 5, &a), 0, "no room");
	a.axis = VG_TDM_SCORE_MAX + 1;
	num(vg_TDM_PackCS(buf, sizeof(buf), &a), 0, "out of range");
	for (i = 0; i < (int)(sizeof(bad) / sizeof(bad[0])); i++)
	{
		num(vg_TDM_UnpackCS(bad[i], &b) || b.axis || b.allies || b.target, 0, bad[i]);
	}
	num(vg_TDM_UnpackCS(NULL, &b), 0, "NULL");

	printf("tdm: %d checks, %d failed\n", s_n, s_bad);
	return s_bad != 0;
}
