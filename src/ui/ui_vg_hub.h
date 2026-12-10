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
 * ui_vg_hub.h - live data of the "server hub" main menu
 * (etmain/ui/main.menu): official server cards, update badge, status
 * box and news panel. Design and data flow in docs/MAIN_MENU.md.
 */

#ifndef VANGUARD_UI_UI_VG_HUB_H
#define VANGUARD_UI_UI_VG_HUB_H

/* From UI_Init: forget everything of the previous ui instance (shader
 * handles die with a vid_restart, the language may have changed). */
void UI_VgHub_Init(void);

/* From UI_Refresh, every frame. Does nothing unless the main menu is
 * open and the client is not connected: then it loads the server list
 * and the news once, sends the periodic server queries and collects
 * the answers. */
void UI_VgHub_Frame(void);

/* "uiScript vgHub <action> [arg]" from main.menu:
 *   join <card>   connect to the card's server (only while it is online)
 *   refresh       query the servers again now (rate-limited) */
void UI_VgHub_Script(char **args);

/* Ownerdraws UI_VG_HUB_SHOT / _BAR / _BADGE / _AVATAR (menudef.h);
 * special = card number for SHOT and BAR. Returns qfalse for an id
 * that is not ours. */
qboolean UI_VgHub_OwnerDraw(int ownerDraw, int special, float x, float y, float w, float h);

/* VANGUARD (in-game menu redesign, stage 1, used by ui_vg_ingame.c):
 * load the server list and the news without the main menu (no network
 * query), and look an address up in the official server list. */
void UI_VgHub_EnsureLoaded(void);
qboolean UI_VgHub_FindOfficial(const char *address, char *tag, int tagSize, vec4_t color, char *desc, int descSize);

/* --- connect screen (menu redesign stage 2, ui_vg_connect.c) ------ */

/* Draw the connect / download screen (ui_vg_connect.c), called by
 * UI_DrawLoadPanel. ownerdraw = popup background (no status). */
void UI_VgConnect_Draw(qboolean ownerdraw);

/* Newest NEWS entry in the menu language; qfalse if none. */
qboolean UI_VgHub_LatestNews(const char **version, const char **title, const char **text);

/* Official card at "connect" address addr (configured name or resolved
 * ip:port): title always, map / gametype / players only while the card
 * is online (else "" and -1). qfalse = no official server. */
qboolean UI_VgHub_ServerForAddress(const char *addr, char *title, int titleSize, char *map, int mapSize,
                                   int *gametype, int *players, int *maxPlayers);

/* --- used by the hub pages (menu redesign stage 2) --------------- */

/* Shrink left-aligned texts of a menu that do not fit their rect (down
 * to 60 %), rail buttons ("bttn_*") by one common factor. main.menu and
 * every hub page (ui_vg_hubpage.c) run it every 250 ms. */
void UI_VgHub_FitTexts(menuDef_t *menu);

/* Re-run the mouseExit script of rail / JOIN / page buttons ("bttn_",
 * "join", "hpb_") the cursor has left (a fast mouse can leave a button
 * lit). */
void UI_VgHub_ClearStaleHover(menuDef_t *menu);

/* Card number of the official server at a numeric "ip:port" (as the
 * hub resolved it), or -1. */
int UI_VgHub_OfficialIndex(const char *numericAddr);

/* Tag text and badge colour (vec4) of official card <card>. */
qboolean UI_VgHub_OfficialTag(int card, const char **tag, float *color);

/*
 * Map preview (ui_vg_hub.c, docs/MAIN_MENU.md "Map pictures"): the one
 * resolver every screen uses for a map's picture - its own levelshot
 * (levelshots/<map>), else its command map (levelshots/<map>_cc), else
 * VanguardMod's placeholder (ui/assets/vanguardmod/hub_noshot) with a
 * translated "NO PREVIEW" label. Cached; misses are checked again every
 * few seconds so a map downloaded meanwhile shows up.
 */
#define VG_MAPSHOT_OWN      0   /* the map's own picture */
#define VG_MAPSHOT_NOSHOT   1   /* map installed, no picture: placeholder, "NO PREVIEW" */
#define VG_MAPSHOT_MISSING  2   /* map not installed: placeholder, "NO PREVIEW" + "map not installed" */
#define VG_MAPSHOT_NONAME   3   /* empty or unsafe name: placeholder, "NO PREVIEW" */

#define VG_MAPSHOT_F_JOINHINT  1   /* MISSING says "... downloads on join" (servers), else just "map not installed" */

qhandle_t UI_VgHub_MapShot(const char *map, int *state);
int UI_VgHub_DrawMapShot(float x, float y, float w, float h, const char *map, int flags, qhandle_t overlay);

#endif /* VANGUARD_UI_UI_VG_HUB_H */
