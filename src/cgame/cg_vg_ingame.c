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
 * cg_vg_ingame.c - the cgame's part of the redesigned in-game menus
 * (stage 1, etmain/ui/vg_shell.h, docs/INGAME_MENU.md).
 *
 * The ESC menu's top bar and overview show the mission time, the ping
 * and the current weapon. The ui module cannot know them: it has no
 * server time (only the client's real time), no snapshot and no weapon
 * table. The cgame has all three, so while a ui menu is open it writes
 * them into three cvars the ui reads (src/ui/ui_vg_ingame.c):
 *
 *   ui_vgig_time    "21:30" - time left, as the HUD's round timer shows it
 *                   (CG_RoundTime); "WARMUP" outside the playing state
 *   ui_vgig_ping    "34 ms" - the snapshot ping
 *   ui_vgig_weapon  the weapon's name from the weapon table
 *
 * Only while the key catcher has KEYCATCH_UI (a menu is open) and at most
 * every CG_VG_IG_INTERVAL ms: a cvar set is cheap but not free, and
 * nothing needs the values while no menu is open. The cvars are plain
 * client cvars (not archived, not sent anywhere).
 */

#include "cg_local.h"
#include "cg_vg_ingame.h"
#include "../game/bg_vg_mode.h"

#define CG_VG_IG_INTERVAL 250   /* ms between two updates while a menu is open */

static int cg_vgIgNext;         /* cg.time of the next update */

void CG_VG_IngameMenu_Frame(void)
{
	qtime_t    qt;
	const char *weapon = "";

	if (!cg.snap || !(trap_Key_GetCatcher() & KEYCATCH_UI))
	{
		return;
	}
	/* cg.time can go backwards after a map restart / demo seek */
	if (cg.time < cg_vgIgNext - CG_VG_IG_INTERVAL)
	{
		cg_vgIgNext = 0;
	}
	if (cg.time < cg_vgIgNext)
	{
		return;
	}
	cg_vgIgNext = cg.time + CG_VG_IG_INTERVAL;

	/* the round timer of the HUD (CG_RoundTimerText in cg_draw_hud.c) */
	if (cgs.gamestate != GS_PLAYING)
	{
		trap_Cvar_Set("ui_vgig_time", CG_TranslateString("WARMUP"));
	}
	else if (cgs.timelimit <= 0.f)
	{
		/* no time limit: show the time played instead of a countdown
		 * (same rule as the HUD clock, bg_vg_mode.c: never negative,
		 * also right after a map restart / demo seek) */
		int sec = vg_Mode_RoundClockSecs(0, cg.time - cgs.levelStartTime, NULL);

		trap_Cvar_Set("ui_vgig_time", va("%02i:%02i", sec / 60, sec % 60));
	}
	else if (CG_RoundTime(&qt) < 0)
	{
		trap_Cvar_Set("ui_vgig_time", "00:00");
	}
	else
	{
		trap_Cvar_Set("ui_vgig_time", va("%02i:%02i", qt.tm_min, qt.tm_sec));
	}

	trap_Cvar_Set("ui_vgig_ping", va("%i ms", cg.snap->ping));

	if (cg.snap->ps.weapon > WP_NONE && cg.snap->ps.weapon < WP_NUM_WEAPONS && GetWeaponTableData(cg.snap->ps.weapon)->desc)
	{
		weapon = GetWeaponTableData(cg.snap->ps.weapon)->desc;
	}
	trap_Cvar_Set("ui_vgig_weapon", weapon);
}
