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
 * player at connect (and drops any already on the server). Once a
 * minute it checks whether the file changed on disk and, if so,
 * re-verifies it and drops newly listed players - so a ban reaches a
 * running server within minutes, without a map change. A bad, missing,
 * older or expired file never unbans anyone, also not across a map
 * change (the mod's own verified copy of the last good list,
 * banlist.good, see vg_banlist_io.h VG_BlIo_Load). It is wired
 * DIRECTLY into the game loop (G_InitGame / G_RunFrame / ClientConnect
 * / G_ShutdownGame) — it is a first-class public mod feature, not part
 * of the neutral extension hook (g_vg_ext.h).
 *
 * The list is NOT downloaded by the public mod: a fetcher outside the
 * game (the Pterodactyl egg's start script, or vanguard-tools'
 * banlist/fetch-banlist.sh with cron / a systemd timer) keeps the signed
 * file on disk current; the signature, not the transport, protects it.
 * Operator docs: README.md "Global ban list" and docs/INSTALL_SERVER.md.
 */

#ifndef VANGUARD_GAME_VG_BANLIST_GAME_H
#define VANGUARD_GAME_VG_BANLIST_GAME_H

#include <stddef.h>

/* Load the list from disk and bring the feature up. Idempotent per
 * map (G_InitGame). */
void VG_Banlist_Init(void);

/* Release the list (G_ShutdownGame). */
void VG_Banlist_Shutdown(void);

/* Once-a-second housekeeping (G_RunFrame): cvar changes, expiry, and
 * every 60 s the on-disk re-check of the list file. */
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
