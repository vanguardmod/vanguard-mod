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
 * ui_vg_browser.h - the hub-style server browser (etmain/ui/
 * playonline.menu, menu redesign stage 2). Design notes in
 * docs/MAIN_MENU.md ("Server browser").
 *
 * Owner rule: the browser lists the servers of EVERY mod. The mod filter
 * defaults to "All", there is no VanguardMod-only default; VanguardMod
 * servers are only highlighted (VG badge, official servers first).
 */

#ifndef VANGUARD_UI_UI_VG_BROWSER_H
#define VANGUARD_UI_UI_VG_BROWSER_H

/* Extra listbox column of the browser after upstream's SORT_* columns
 * (ui_public.h): the MOD column. Sorting by it is done in the ui
 * (UI_VgBrowser_Compare), the engine only knows SORT_HOST..SORT_PING. */
#define VG_SORT_MOD 7

/* UI_Init, after the cvars are registered: one-time migration of the
 * archived browser filters (see the .c file: upstream's default "with
 * humans" filter hid every server of another mod). */
void UI_VgBrowser_Init(void);

/* UI_Refresh, every frame: per-frame state of the browser page (is the
 * selected server a favourite -> cvar for the ADD/REMOVE FAVORITE
 * button). Does nothing while the page is closed. */
void UI_VgBrowser_Frame(void);

/* "uiScript vgBrowser <action>" from playonline.menu:
 *   togglefav       add the selected server to / remove it from the
 *                   favourites
 *   officialfirst   toggle ui_vgBrowserOfficialFirst and sort again
 *   search          the name field changed: switch its filter on
 *                   ("include") if it was off */
void UI_VgBrowser_Script(char **args);

/* Ownerdraws UI_VG_BR_DETAIL / UI_VG_BR_COUNT / UI_VG_BR_HINT. */
qboolean UI_VgBrowser_OwnerDraw(int ownerDraw, int special, float x, float y, float w, float h);

/* displayContextDef_t.listBoxRowPaint: paints one row of the browser's
 * listbox (item name "vgServerList"); qfalse for every other listbox. */
qboolean UI_VgBrowser_PaintRow(itemDef_t *item, int index, float x, float y, float w, float h, qboolean selected);

/* Sort compare for the display list: official servers first (when
 * ui_vgBrowserOfficialFirst is set), the MOD column, else the engine's
 * trap_LAN_CompareServers. Returns -1 / 0 / 1 like the engine. */
int UI_VgBrowser_Compare(int source, int sortKey, int sortDir, int s1, int s2);

/* A server was selected in the list: ask it for its status (players for
 * the detail panel) through the same request the SERVER INFO popup
 * uses. */
void UI_VgBrowser_Selected(void);

/* JoinServer: the address to connect to. For an IPv6 entry of a
 * server that also answered over IPv4 (same host name and port) the
 * IPv4 entry is used - the game server drops IPv6 clients ("Malformed
 * IP in userinfo"). Writes "connect ...\n" into out. */
void UI_VgBrowser_JoinLine(const char *addr, char *out, int size);

/* MOD filter value of the "VanguardMod" choice (ui_browserModFilter). */
#define VG_MODFILTER_VANGUARD 13

#endif /* VANGUARD_UI_UI_VG_BROWSER_H */
