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
 * ui_vg_browser_core.h - the SDK-free logic of the hub-style server
 * browser (src/ui/ui_vg_browser.c, etmain/ui/playonline.menu): mod
 * column names, ping bars, address family checks for the IPv6 join fix,
 * the "connect to IP" command line and player names from a getstatus
 * line. Only <string.h>, no engine calls, so tests/hub/run_tests.sh
 * builds and tests it with a plain C90 compiler (like ui_vg_hub_core.c).
 */

#ifndef VANGUARD_UI_UI_VG_BROWSER_CORE_H
#define VANGUARD_UI_UI_VG_BROWSER_CORE_H

/* fs_game of VanguardMod servers ("game" key of getinfo). */
#define VG_BR_VANGUARD_GAME "vanguard"

/* The MOD column text for a server's "game" info value: the value in
 * lower case, cut to size-1 characters; an empty value (a server that
 * runs the base game sends no "game" key) is "etmain". Every mod gets a
 * name - the browser never hides or blanks a mod it does not know. */
void vg_BrModName(const char *game, char *out, int size);

/* 1 if the "game" value is VanguardMod (case-insensitive "vanguard"). */
int vg_BrIsVanguard(const char *game);

/* Number of lit ping bars (of 4): 4 below 60 ms, 3 below 100, 2 below
 * 150, 1 above; 0 for "no answer yet" (ping <= 0). */
int vg_BrPingBars(int ping);

/* 1 if addr is an IPv6 address as the engine prints it: "[...]:port"
 * or a bare address with two or more ':'. Host names and IPv4 give 0. */
int vg_BrIsIPv6(const char *addr);

/* The port of "host:port", "1.2.3.4:27960" or "[::1]:27960"; 0 when
 * there is none (the engine then uses 27960). */
int vg_BrPort(const char *addr);

/* Build the console line for CONNECT TO IP from what the player typed.
 * Leading/trailing blanks are dropped. The text must pass the same
 * character rule as the hub's addresses (vg_HubAddressOk: letters,
 * digits and ". : - _ [ ]") - the old menu put the raw text into
 * "connect %s", so a ';' started a second console command.
 * A host name or an IPv4 address gets "-4" (the IPv6 fix, see
 * docs/MAIN_MENU.md "Why -4"): "connect -4 fun.example.com:27961";
 * an IPv6 address is used as typed ("connect [::1]:27960").
 * Returns 1 and the line (with "\n") in out, or 0 and out = "" for
 * empty or unsafe input. */
int vg_BrConnectLine(const char *typed, char *out, int size);

/* Copy a player name from a getstatus player line value: the engine
 * keeps the quotes ("\"^1Name\""), they are dropped; colour codes stay.
 * Returns the length written. */
int vg_BrPlayerName(const char *raw, char *out, int size);

#endif /* VANGUARD_UI_UI_VG_BROWSER_CORE_H */
