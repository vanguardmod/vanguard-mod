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
 * ui_vg_pages.h - the C side of the HOST, REPLAYS and MODS hub pages
 * (etmain/ui/hostgame.menu, viewreplay.menu, mods.menu; menu redesign
 * stage 2). Design notes in docs/MAIN_MENU.md ("Hub pages").
 *
 * The pages keep the stock listboxes and ownerdraws (map list, game
 * type / campaign text, demo / mod / profile lists); only
 * what a menu script cannot show is done here:
 *   - the HOST map preview: levelshot cropped to the wide panel (the
 *     stock one stretches it) with "PREVIEW · Siwa Oasis" on it,
 *   - the REPLAYS detail panel (levelshot of the replay's map, date,
 *     map, file size) and the MAP column of the replay list,
 *   - the MODS side panel (name and folder of the selected mod).
 */

#ifndef VANGUARD_UI_UI_VG_PAGES_H
#define VANGUARD_UI_UI_VG_PAGES_H

/* Ownerdraws UI_VG_HOST_PREVIEW / UI_VG_RP_DETAIL / UI_VG_MOD_DETAIL
 * (menudef.h 360..362). qfalse for an id that is not ours. */
qboolean UI_VgPages_OwnerDraw(int ownerDraw, int special, float x, float y, float w, float h);

/* FEEDER_DEMOS column 1 (the MAP column of viewreplay.menu): the map
 * name read from the replay's file name, "" for folders and for names
 * that carry no map. */
const char *UI_VgPages_DemoMapColumn(int index);

#endif /* VANGUARD_UI_UI_VG_PAGES_H */
