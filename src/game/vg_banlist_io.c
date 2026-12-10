/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * vg_banlist_io.c — read the signed ban-list file from disk and persist
 * the accepted serial. SDK-free C89 (also compiled standalone by
 * tests/vg_banlist/run_tests.sh). No network: the public mod verifies a
 * file an operator supplies; the Ed25519 signature protects it
 * (vg_banlist.c). Nothing here logs or touches game state.
 *
 * The two tiny platform helpers (make a directory, atomically replace a
 * file) are inlined here so this module depends on no other mod file;
 * they used to live in a removed anti-cheat I/O module.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Platform file helpers, selected by _WIN32 (same behaviour on both). */
#ifndef _WIN32
#include <sys/stat.h>
#else
#include <windows.h>
#endif

#include "vg_banlist_io.h"

/* ================================================================== */
/* Small helpers                                                       */
/* ================================================================== */

/* Bounded copy that always terminates. */
static void blio_Copy(char *dst, size_t size, const char *src)
{
	size_t n;

	if (!size)
	{
		return;
	}
	n = src ? strlen(src) : 0;
	if (n >= size)
	{
		n = size - 1;
	}
	if (n)
	{
		memcpy(dst, src, n);
	}
	dst[n] = '\0';
}

static void blio_Cat(char *dst, size_t size, const char *src)
{
	size_t n = strlen(dst);

	if (n < size)
	{
		blio_Copy(dst + n, size - n, src);
	}
}

/* Create a directory (ignore "already there"). Returns 0 / -1. */
static int blio_MakeDir(const char *path)
{
#ifndef _WIN32
	struct stat st;

	if (mkdir(path, 0750) == 0)
	{
		return 0;
	}
	return (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) ? 0 : -1;
#else
	DWORD a;

	if (CreateDirectoryA(path, NULL))
	{
		return 0;
	}
	a = GetFileAttributesA(path);
	return (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) ? 0 : -1;
#endif
}

/* Atomically move src over dst (same directory). Returns 0 / -1. */
static int blio_ReplaceFile(const char *src, const char *dst)
{
#ifndef _WIN32
	if (rename(src, dst) == 0)
	{
		return 0;
	}
	remove(src);
	return -1;
#else
	if (MoveFileExA(src, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		return 0;
	}
	DeleteFileA(src);
	return -1;
#endif
}

/* ================================================================== */
/* File helpers                                                        */
/* ================================================================== */

int VG_BlIo_ReadFile(const char *path, size_t max, char **buf, size_t *len)
{
	FILE   *f;
	char   *b;
	size_t n;

	*buf = NULL;
	*len = 0;
	f    = fopen(path, "rb");
	if (!f)
	{
		/* Absent (the normal first start) or unreadable: either way there
		 * is no list to load. errno is not portable enough across the
		 * targets to tell the two apart reliably, and the caller treats
		 * both as "no list on disk". */
		return 1;
	}
	b = (char *)malloc(max + 2);
	if (!b)
	{
		fclose(f);
		return -1;
	}
	/* Read one byte more than allowed to detect an oversized file. */
	n = fread(b, 1, max + 1, f);
	fclose(f);
	if (n > max)
	{
		free(b);
		return -1;
	}
	b[n] = '\0';
	*buf = b;
	*len = n;
	return 0;
}

void VG_BlIo_ReadSerial(const char *path, char *out)
{
	char   *b;
	size_t n;

	out[0] = '\0';
	if (VG_BlIo_ReadFile(path, 64, &b, &n) != 0)
	{
		return;
	}
	while (n > 0 && (b[n - 1] == '\n' || b[n - 1] == '\r'))
	{
		b[--n] = '\0';
	}
	if (VG_Bl_ValidSerial(b))
	{
		blio_Copy(out, VG_BL_SERIAL_SIZE, b);
	}
	free(b);
}

int VG_BlIo_WriteAtomic(const char *dir, const char *path, const char *data, size_t len,
                        char *err, size_t errSize)
{
	char tmp[VG_BLIO_PATH_MAX + 8];
	FILE *f;
	int  ok;

	if (blio_MakeDir(dir) != 0)
	{
		blio_Copy(err, errSize, "cannot create directory ");
		blio_Cat(err, errSize, dir);
		return -1;
	}
	blio_Copy(tmp, sizeof(tmp), path);
	blio_Cat(tmp, sizeof(tmp), ".tmp");
	f = fopen(tmp, "wb");
	if (!f)
	{
		blio_Copy(err, errSize, "cannot write ");
		blio_Cat(err, errSize, tmp);
		return -1;
	}
	ok = fwrite(data, 1, len, f) == len;
	ok = (fflush(f) == 0) && ok;
	ok = (fclose(f) == 0) && ok;
	if (!ok)
	{
		remove(tmp);
		blio_Copy(err, errSize, "write error on ");
		blio_Cat(err, errSize, tmp);
		return -1;
	}
	/* Same directory, so the rename is atomic: a crash leaves the old or
	 * the new file, never a half-written one. */
	if (blio_ReplaceFile(tmp, path) != 0)
	{
		blio_Copy(err, errSize, "cannot replace ");
		blio_Cat(err, errSize, path);
		return -1;
	}
	return 0;
}
