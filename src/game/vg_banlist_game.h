/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * vg_banlist_game.h — game glue of the signed global VanguardMod ban
 * list. Contract and key model: vg_banlist.h. On-disk helpers:
 * vg_banlist_io.h.
 *
 * WHAT IT DOES: at every map start it loads the signed list file from
 * the mod's home directory, verifies its Ed25519 signature against the
 * compiled-in root keys (vg_banlist_keys.h), and refuses every listed
 * player at connect (and drops any already on the server). It is wired
 * DIRECTLY into the game loop (G_InitGame / G_RunFrame / ClientConnect
 * / G_ShutdownGame) — it is a first-class public mod feature, not part
 * of the neutral extension hook (g_vg_ext.h).
 *
 * The list is NOT downloaded by the public mod: an operator (or an
 * optional add-on) places the signed file on disk; the signature, not
 * the transport, protects it. See docs/CHANGELOG for the one-line
 * operator refresh.
 */

#ifndef VANGUARD_GAME_VG_BANLIST_GAME_H
#define VANGUARD_GAME_VG_BANLIST_GAME_H

#include <stddef.h>

/* Load the list from disk and bring the feature up. Idempotent per
 * map (G_InitGame). */
void VG_Banlist_Init(void);

/* Release the list (G_ShutdownGame). */
void VG_Banlist_Shutdown(void);

/* Once-a-second housekeeping (G_RunFrame): cvar changes and expiry. */
void VG_Banlist_Frame(void);

/* ClientConnect ban check. Returns NULL to accept, or the ban message
 * the engine shows the client (a static buffer, valid until the next
 * call). Bots and an off/empty list always return NULL. */
char *VG_Banlist_ClientConnect(int clientNum, int isBot);

/* status line (printed by the status command). */
void VG_Banlist_PrintStatus(void);

/* Console / rcon commands: vg_banlist_status and vg_banlist_refresh
 * (the latter re-reads the file from disk). */
void VG_Banlist_StatusCmd(void);
void VG_Banlist_RefreshCmd(void);

#endif /* VANGUARD_GAME_VG_BANLIST_GAME_H */
