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
 * list itself. The list is a plain signed file that a fetcher outside
 * the game keeps current in the mod's home directory (the Pterodactyl
 * egg's start script, vanguard-tools' banlist/fetch-banlist.sh from
 * cron / a systemd timer, or an operator by hand); the mod loads it and
 * verifies the Ed25519 signature (vg_banlist.c). The signature, not the
 * transport, is the integrity guarantee — so "verify a file on disk"
 * needs no TLS stack, no worker thread and no new dependency.
 *
 * WHY A STAMP: the fetcher replaces the file while the server runs, and
 * new bans must apply within about a minute without a map change. The
 * game glue therefore compares a cheap stamp of the file (VG_BlIo_Stamp:
 * size, times and file id from one stat call) every 60 s and re-reads +
 * re-verifies the list only when the stamp moved. A stat a minute costs
 * nothing; re-verifying a 4 MiB list every minute would.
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

/* A cheap fingerprint of the list file, compared by the game glue every
 * 60 s (VG_BlIo_StampSame). Two stamps differ when the file appeared,
 * vanished, or was replaced or rewritten:
 *   POSIX:   size, st_mtime, st_ctime and the inode number. The inode
 *            catches the fetchers' atomic "write temp + mv" even inside
 *            the same second with the same size (mv gives a new inode);
 *            ctime catches an in-place rewrite that kept the mtime.
 *   Windows: size and the 100 ns last-write FILETIME (high + low part).
 *   Fallback (stat failed but the file opens, e.g. EOVERFLOW on a
 *            32-bit build with 64-bit inode numbers): size plus a
 *            32-bit FNV-1a hash of the content, so the re-check still
 *            works there instead of silently never firing.
 * Fields are plain unsigned longs so the struct compares field by field
 * and needs no 64-bit type (C89). */
typedef struct
{
	int           exists;   /* 0 = no such file (or not readable)       */
	unsigned long size;     /* bytes                                    */
	unsigned long t1, t2;   /* POSIX mtime/ctime; Windows FILETIME hi/lo */
	unsigned long id;       /* POSIX inode; fallback: content hash      */
} vg_blio_stamp_t;

/* Fill out with the stamp of path (all zero when the file is absent). */
void VG_BlIo_Stamp(const char *path, vg_blio_stamp_t *out);

/* 1 when two stamps describe the same file state, else 0. */
int VG_BlIo_StampSame(const vg_blio_stamp_t *a, const vg_blio_stamp_t *b);

/* ------------------------------------------------------------------ */
/* Loading a list with the adoption rule and the last-good copy        */
/* ------------------------------------------------------------------ */

/* Extra outcomes for a file that was not even parsed (next to the
 * VG_BL_ADOPT_* codes of vg_banlist.h, which are all >= 0). */
#define VG_BLIO_NOFILE      -1   /* the file does not exist              */
#define VG_BLIO_UNREADABLE  -2   /* unreadable or larger than 4 MiB      */

/* What VG_BlIo_Load found and what the caller has to do. The caller
 * (vg_banlist_game.c, and the scenario test) only logs and installs;
 * every decision is made here, SDK-free, so the unit test runs exactly
 * the production logic. */
typedef struct
{
	/* banlist.txt itself - for the caller's one log line. */
	int           mainAdopt;                 /* VG_BL_ADOPT_* or VG_BLIO_*   */
	int           mainParseRc;               /* VG_Bl_Parse result, if parsed */
	char          mainSerial[VG_BL_SERIAL_SIZE]; /* serial it names, or ""  */
	unsigned long mainExpires;               /* its expires, if parsed       */
	char          err[160];                  /* parse error text (INVALID)   */

	/* The result. */
	int           install;     /* 1 = out holds the list to enforce now       */
	int           installRc;   /* VG_BL_OK, or VG_BL_E_EXPIRED (header only)  */
	int           fromCopy;    /* 1 = out came from the last-good copy        */
	int           copyFailed;  /* 1 = refreshing the last-good copy failed    */
	char          copyErr[VG_BLIO_ERR_MAX];
} vg_blio_load_t;

/* Load the list the server should enforce.
 *
 *   1. Read, verify and judge listPath (banlist.txt) with VG_Bl_Adopt
 *      against cur (the enforced list) and accepted (the persisted
 *      serial). INSTALL -> out = that list; if it is fully valid, its
 *      exact bytes are also kept in copyPath (banlist.good), rewritten
 *      only when they differ.
 *   2. Otherwise - banlist.txt missing, unreadable, invalid (bad
 *      signature, garbage), older than an accepted serial, or expired -
 *      and only if nothing is enforced right now (cur not active: the
 *      case at every map start and restart, when memory is empty), the
 *      same check runs on copyPath. A fully valid, unexpired copy is
 *      installed (fromCopy = 1).
 *   3. With no usable copy, an expired banlist.txt is installed as a
 *      header only (installRc VG_BL_E_EXPIRED: nothing enforced, the
 *      status names it); anything else installs nothing.
 *
 * WHY THE COPY: the fetchers outside the game can check the file's
 * shape but not its Ed25519 signature, so a correctly shaped file that
 * fails verification (or a replayed older list) can land in
 * banlist.txt. While the server runs, VG_Bl_Adopt keeps the enforced
 * list in memory; but memory is empty after a map change or restart,
 * and without the copy that bad file would leave the server with NO
 * list until a good one arrives. The copy is only ever a list that
 * passed every check before, and it is verified again in full (keys,
 * expiry, rollback serial) on every use, so it cannot be used to
 * smuggle in anything - an expired copy is not used either.
 *
 * out must be initialised (VG_Bl_Init); it is left empty unless
 * install is 1. dir is created if needed (for the copy). */
void VG_BlIo_Load(const char *dir, const char *listPath, const char *copyPath,
                  const vg_bl_rootkey_t *roots, int nRoots, unsigned long now,
                  const char *accepted, const vg_bl_list_t *cur, vg_bl_list_t *out,
                  vg_blio_load_t *res);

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
