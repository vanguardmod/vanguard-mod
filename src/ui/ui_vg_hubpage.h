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
 * ui_vg_hubpage.h - the C side of the hub page frame (etmain/ui/
 * vg_hubpage.h): text fitting and hover cleanup for the pages reached
 * from the main menu's rail, and the key hint ownerdraw. Design notes in
 * docs/MAIN_MENU.md ("Hub pages").
 */

#ifndef VANGUARD_UI_UI_VG_HUBPAGE_H
#define VANGUARD_UI_UI_VG_HUBPAGE_H

/* From UI_Refresh, every frame: for every visible hub page, shrink texts
 * that do not fit (German) and clear stale hover looks. Cheap: only
 * every 250 ms and only for open pages. */
void UI_VgHubPage_Frame(void);

/* Ownerdraw UI_VG_HP_KEYS (and future frame ownerdraws). qfalse for an
 * id that is not ours. */
qboolean UI_VgHubPage_OwnerDraw(int ownerDraw, int special, float x, float y, float w, float h);

#endif /* VANGUARD_UI_UI_VG_HUBPAGE_H */
