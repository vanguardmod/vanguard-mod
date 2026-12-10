/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * vg_banlist_io.h — the on-disk side of the signed global ban list: the
 * small, SDK-free file helpers the game glue uses to load the list at
 * map start and to persist the accepted serial (rollback guard).
 *
 * WHY NO NETWORK HERE: the public VanguardMod mod does NOT fetch the
 * list itself. The list is a plain signed file that an operator (or an
 * optional add-on) drops into the mod's home directory; the mod loads
 * it and verifies the Ed25519 signature (vg_banlist.c). The signature,
 * not the transport, is the integrity guarantee — so "verify a file on
 * disk" needs no TLS stack, no worker thread and no new dependency.
 * (The earlier networked auto-download lived in a separate module that
 * is not part of this public tree.)
 *
 * C89, no SDK headers, no game headers: this file is also compiled
 * standalone by tests/vg_banlist/run_tests.sh.
 */

#ifndef VANGUARD_GAME_VG_BANLIST_IO_H
#define VANGUARD_GAME_VG_BANLIST_IO_H

#include <stddef.h>

#include "vg_banlist.h"

#define VG_BLIO_PATH_MAX   512
#define VG_BLIO_ERR_MAX    200
#define VG_BLIO_MAX_ROOTS  4

/* Read a whole file (at most max bytes) into a malloc'd buffer.
 * Returns 0 (buf/len set; caller frees), 1 when the file does not
 * exist, -1 on any other error (too large, unreadable). */
int VG_BlIo_ReadFile(const char *path, size_t max, char **buf, size_t *len);

/* Read the persisted last accepted serial (one canonical decimal line)
 * into out (size VG_BL_SERIAL_SIZE). "" when absent or malformed. */
void VG_BlIo_ReadSerial(const char *path, char *out);

/* Write data to path atomically (path.tmp + rename) after creating dir
 * if needed. Returns 0, or -1 with err set. Used to persist the
 * accepted serial. */
int VG_BlIo_WriteAtomic(const char *dir, const char *path, const char *data, size_t len,
                        char *err, size_t errSize);

#endif /* VANGUARD_GAME_VG_BANLIST_IO_H */
