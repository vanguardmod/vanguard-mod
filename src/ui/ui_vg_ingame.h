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
 * ui_vg_ingame.h - live data and drawing of the redesigned in-game menus
 * (stage 1: ESC menu, vote pages, options pages; etmain/ui/vg_shell.h).
 * Design and data flow in docs/INGAME_MENU.md.
 */

#ifndef VANGUARD_UI_UI_VG_INGAME_H
#define VANGUARD_UI_UI_VG_INGAME_H

/* From UI_Init: forget the previous ui instance (shader handles die with
 * a vid_restart, the language may have changed, item pointers are new). */
void UI_VgIg_Init(void);

/* From UI_Refresh, every frame after the menus are painted. While a menu
 * is open it refreshes the match data (config strings, cvars the cgame
 * publishes) four times a second, writes the ui_vgig_* cvars, fits long
 * texts into their boxes and takes stale hover looks off buttons. Does
 * nothing while no menu is open. */
void UI_VgIg_Frame(void);

/* Ownerdraws UI_VG_IG_* (menudef.h). Returns qfalse for an id that is
 * not ours. */
qboolean UI_VgIg_OwnerDraw(int ownerDraw, int special, float x, float y, float w, float h);

#endif /* VANGUARD_UI_UI_VG_INGAME_H */
