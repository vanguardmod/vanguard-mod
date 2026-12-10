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
 * cg_vg_cup.c — HUD of the cup tools (v0.24.0; server side
 * src/game/g_vg_cup.c, rules src/game/bg_vg_cup.c):
 *
 *   - knife round: one line at the top (countdown, players standing
 *     per team and the time, who chooses the side) and a hint line
 *     for the player who is out / whose team chooses;
 *   - map veto: a small panel on the right with every map of the pool
 *     (free, banned by, picked by, decider), whose turn it is and the
 *     step timer;
 *   - veto series: one line in warmup ("map 2 of 3, next: radar").
 *
 * Everything comes from the configstring CS_VG_CUP (keys documented at
 * vg_cup_updateCS in g_vg_cup.c): no server command, so a spectator,
 * a shoutcaster and a player who connects mid-veto see the same. The
 * veto string is unpacked with the same bg_vg_cup.c code that packed
 * it. All texts through __() (assets/locale/de.po).
 */

#include "cg_local.h"
#include "cg_vg_cup.h"
#include "cg_vg_mode.h"
#include "../game/bg_vg_cup.h"

/* Phases of the knife round, as g_vg_cup.c sends them. */
#define CG_KNIFE_PREFIGHT  1
#define CG_KNIFE_FIGHT     2
#define CG_KNIFE_CHOOSE    3
#define CG_KNIFE_APPLIED   4

static const char *CG_VG_Cup_Team(int team)
{
	return team == TEAM_ALLIES ? __("Allies") : __("Axis");
}

/** "banned by the Axis" / "... the Allies" for the veto panel.
 *
 *  One whole msgid per team instead of "banned by %s" + team noun (fix
 *  in v0.24.1): German needs article and case per team, and v0.24.0's
 *  "gebannt von %s" came out as "gebannt von Alliierte". With one
 *  string per team de.po can say "Bann der Achse" / "Bann der
 *  Alliierten" (genitive, short enough for the 190-unit panel). */
static const char *CG_VG_Cup_BannedBy(int team)
{
	return team == TEAM_ALLIES ? __("banned by the Allies") : __("banned by the Axis");
}

/** "picked by the Axis" / "... the Allies" for the veto panel (same
 *  reason as CG_VG_Cup_BannedBy: v0.24.0 showed "Wahl von Achse"). */
static const char *CG_VG_Cup_PickedBy(int team)
{
	return team == TEAM_ALLIES ? __("picked by the Allies") : __("picked by the Axis");
}

/** Seconds until a server time, rounded up, never negative. */
static int CG_VG_Cup_Left(int serverTime)
{
	int ms = serverTime - cg.time;

	return ms > 0 ? (ms + 999) / 1000 : 0;
}

/** The knife round line(s). */
static void CG_VG_Cup_DrawKnife(const char *k)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	int           phase = 0, winner = 0, endTime = 0, axis = 0, allies = 0, left, myTeam;
	const char    *title = __("KNIFE ROUND");

	if (sscanf(k, "%d %d %d %d %d", &phase, &winner, &endTime, &axis, &allies) != 5)
	{
		return;
	}
	left   = endTime ? CG_VG_Cup_Left(endTime) : 0;
	myTeam = cgs.clientinfo[cg.clientNum].team;

	switch (phase)
	{
	case CG_KNIFE_PREFIGHT:
		CG_VG_Mode_Center(va("^3%s^7  %s", title, va(__("starts in %d"), left)), 56, .2f, white);
		CG_VG_Mode_Center(__("Knives only. The last team standing chooses the side."), 72, .2f, white);
		break;
	case CG_KNIFE_FIGHT:
		CG_VG_Mode_Center(va("^3%s^7  %s%s", title, va(__("standing: Axis %d : %d Allies"), axis, allies),
		                     endTime ? va("  %d:%02d", left / 60, left % 60) : ""), 56, .2f, white);
		/* a dead player in limbo: say why there is no respawn */
		if (cg.snap && (myTeam == TEAM_AXIS || myTeam == TEAM_ALLIES)
		    && ((cg.snap->ps.pm_flags & PMF_LIMBO) || cg.snap->ps.stats[STAT_HEALTH] <= 0))
		{
			CG_VG_Mode_Center(__("You are out until the knife round is decided"), 72, .2f, yellow);
		}
		break;
	case CG_KNIFE_CHOOSE:
		CG_VG_Mode_Center(va("^3%s^7  %s  %d:%02d", title, va(__("%s won - choosing the side"), CG_VG_Cup_Team(winner)), left / 60, left % 60),
		                  56, .2f, white);
		if (myTeam == winner)
		{
			CG_VG_Mode_Center(__("Your team chooses: /side stay, swap, attack or defence"), 72, .2f, yellow);
		}
		break;
	case CG_KNIFE_APPLIED:
		CG_VG_Mode_Center(va("^3%s^7  %s", title, __("side chosen - warmup restarts")), 56, .2f, white);
		break;
	default:
		break;
	}
}

/** One text line of the veto panel. */
static void CG_VG_Cup_PanelText(float x, float y, const char *text, vec4_t color)
{
	CG_Text_Paint_Ext(x, y, .18f, .18f, color, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED, &cgs.media.limboFont1);
}

/** The veto panel on the right edge. */
static void CG_VG_Cup_DrawVeto(const char *cs)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t grey   = { .55f, .55f, .55f, 1.f };
	static vec4_t green  = { .4f, 1.f, .4f, 1.f };
	static vec4_t yellow = { 1.f, .85f, .2f, 1.f };
	static vec4_t bg     = { 0.f, 0.f, 0.f, .55f };
	vg_veto_t     v;
	char          vf[16], vm[64];
	float         x, y, w = 190.f, lh = 11.f;
	int           i, team, stepEnd;

	if (!vg_Veto_Unpack(Info_ValueForKey(cs, "v"), &v))
	{
		return;
	}
	/* Info_ValueForKey hands out only two rotating static buffers:
	 * copy every value before the next lookup. */
	stepEnd = Q_atoi(Info_ValueForKey(cs, "vt"));
	Q_strncpyz(vf, Info_ValueForKey(cs, "vf"), sizeof(vf));
	Q_strncpyz(vm, Info_ValueForKey(cs, "vm"), sizeof(vm));

	/* Right edge, below the stock round timer / respawn box (which
	 * sits at about y 150 on the default HUD). */
	x = Ccg_WideX(SCREEN_WIDTH) - w - 8.f;
	y = 188.f;
	CG_FillRect(x - 4.f, y - 12.f, w + 8.f, lh * (v.numMaps + 2) + 10.f, bg);

	CG_VG_Cup_PanelText(x, y, va("^3%s^7 (%s)", __("MAP VETO"), vf[0] ? vf : "-"), white);
	y += lh;

	team = vg_Veto_Team(&v);
	if (team)
	{
		const char *what = vg_Veto_Action(&v) == VG_VETO_PICK ? __("PICK") : __("BAN");
		int        left  = stepEnd ? CG_VG_Cup_Left(stepEnd) : 0;

		CG_VG_Cup_PanelText(x, y, va("%s: ^3%s^7%s", CG_VG_Cup_Team(team), what,
		                             stepEnd ? va("  %d:%02d", left / 60, left % 60) : ""),
		                    team == cgs.clientinfo[cg.clientNum].team ? yellow : white);
	}
	else if (vm[0])
	{
		const char *map = strchr(vm, ' ');

		CG_VG_Cup_PanelText(x, y, va(__("done - %s in %d s"), map ? map + 1 : "", CG_VG_Cup_Left(Q_atoi(vm))), green);
	}
	y += lh;

	for (i = 0; i < v.numMaps; i++)
	{
		switch (v.status[i])
		{
		case VG_VETO_BANNED:
			CG_VG_Cup_PanelText(x, y, va("^1x^7 %s  ^9%s", v.maps[i], CG_VG_Cup_BannedBy(v.by[i])), grey);
			break;
		case VG_VETO_PICKED:
			CG_VG_Cup_PanelText(x, y, va("^2+^7 %s  ^2%s", v.maps[i], CG_VG_Cup_PickedBy(v.by[i])), white);
			break;
		case VG_VETO_DECIDER:
			CG_VG_Cup_PanelText(x, y, va("^3*^7 %s  ^3%s", v.maps[i], __("decider")), white);
			break;
		default:
			CG_VG_Cup_PanelText(x, y, va("  %s", v.maps[i]), white);
			break;
		}
		y += lh;
	}
}

/** The series line in warmup. */
static void CG_VG_Cup_DrawSeries(const char *vs)
{
	static vec4_t white = { 1.f, 1.f, 1.f, 1.f };
	char          next[VG_VETO_MAP_LEN];
	const char    *series = strchr(vs, '|');
	int           idx     = Q_atoi(vs), count;

	if (!series || cgs.gamestate != GS_WARMUP)
	{
		return;
	}
	series++;
	count = vg_Veto_SeriesCount(series);
	if (count < 2)
	{
		return;
	}
	if (vg_Veto_SeriesMap(series, idx + 1, next, sizeof(next)))
	{
		CG_VG_Mode_Center(va("^3%s^7  %s", __("Map veto series"), va(__("map %d of %d - next: %s"), idx + 1, count, next)), 88, .18f, white);
	}
	else
	{
		CG_VG_Mode_Center(va("^3%s^7  %s", __("Map veto series"), va(__("map %d of %d - the last one"), idx + 1, count)), 88, .18f, white);
	}
}

qboolean CG_VG_Cup_HidesWarmup(void)
{
	const char *cs = CG_ConfigString(CS_VG_CUP);

	if (!cs || !cs[0])
	{
		return qfalse;
	}
	return (Info_ValueForKey(cs, "k")[0] || Info_ValueForKey(cs, "v")[0]) ? qtrue : qfalse;
}

void CG_VG_Cup_Draw2D(void)
{
	const char *cs = CG_ConfigString(CS_VG_CUP);
	const char *val;

	if (!cs || !cs[0])
	{
		return;
	}
	val = Info_ValueForKey(cs, "k");
	if (val[0])
	{
		CG_VG_Cup_DrawKnife(val);
	}
	val = Info_ValueForKey(cs, "v");
	if (val[0])
	{
		CG_VG_Cup_DrawVeto(cs);
	}
	else
	{
		val = Info_ValueForKey(cs, "vs");
		if (val[0])
		{
			CG_VG_Cup_DrawSeries(val);
		}
	}
}
