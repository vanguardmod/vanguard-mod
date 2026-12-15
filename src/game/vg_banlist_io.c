/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * vg_banlist_io.c — read the signed ban-list file from disk and persist
 * the accepted serial. SDK-free C89 (also compiled standalone by
 * tests/vg_banlist/run_tests.sh, and unit-tested there by
 * test_vg_banlist_io.c). No network: the public mod verifies a file an
 * outside fetcher or operator supplies; the Ed25519 signature protects
 * it (vg_banlist.c). Nothing here logs or touches game state.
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
/* Change stamp (the 60 s on-disk re-check)                            */
/* ================================================================== */

/* Fallback stamp from the content itself: size + 32-bit FNV-1a. Only
 * used when the platform stat call fails although the file can be
 * opened (see vg_blio_stamp_t). Reads at most VG_BL_MAX_BYTES + 1 bytes
 * in small chunks, so it never allocates and is bounded like the
 * loader. Returns 0 with out filled, or -1 when the file cannot be
 * opened (= absent for the caller). */
static int blio_StampFromContent(const char *path, vg_blio_stamp_t *out)
{
	FILE          *f;
	unsigned char chunk[4096];
	size_t        n;
	unsigned long h = 2166136261UL, total = 0;

	f = fopen(path, "rb");
	if (!f)
	{
		return -1;
	}
	while ((n = fread(chunk, 1, sizeof(chunk), f)) > 0)
	{
		size_t i;

		for (i = 0; i < n; i++)
		{
			h ^= chunk[i];
			h  = (h * 16777619UL) & 0xffffffffUL;   /* FNV-1a, 32 bit */
		}
		total += (unsigned long)n;
		if (total > VG_BL_MAX_BYTES)
		{
			break;   /* oversized: the loader rejects it anyway */
		}
	}
	fclose(f);
	out->exists = 1;
	out->size   = total;
	out->id     = h;
	return 0;
}

void VG_BlIo_Stamp(const char *path, vg_blio_stamp_t *out)
{
#ifndef _WIN32
	struct stat st;
#else
	WIN32_FILE_ATTRIBUTE_DATA a;
#endif

	memset(out, 0, sizeof(*out));
	if (!path || !path[0])
	{
		return;
	}
#ifndef _WIN32
	if (stat(path, &st) == 0)
	{
		out->exists = 1;
		out->size   = (unsigned long)st.st_size;
		out->t1     = (unsigned long)st.st_mtime;
		out->t2     = (unsigned long)st.st_ctime;
		out->id     = (unsigned long)st.st_ino;
		return;
	}
#else
	if (GetFileAttributesExA(path, GetFileExInfoStandard, &a)
	    && !(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
	{
		out->exists = 1;
		out->size   = (unsigned long)a.nFileSizeLow;
		out->t1     = (unsigned long)a.ftLastWriteTime.dwHighDateTime;
		out->t2     = (unsigned long)a.ftLastWriteTime.dwLowDateTime;
		return;
	}
#endif
	/* stat failed: absent (the stamp stays all zero) or a platform
	 * quirk on an existing file (then fingerprint the content). */
	if (blio_StampFromContent(path, out) != 0)
	{
		memset(out, 0, sizeof(*out));
	}
}

int VG_BlIo_StampSame(const vg_blio_stamp_t *a, const vg_blio_stamp_t *b)
{
	return a->exists == b->exists && a->size == b->size && a->t1 == b->t1 && a->t2 == b->t2
	       && a->id == b->id;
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

/* ================================================================== */
/* Load with the adoption rule and the last-good copy                  */
/* ================================================================== */

/* Read, verify and judge one file. Returns a VG_BL_ADOPT_* code or
 * VG_BLIO_NOFILE / VG_BLIO_UNREADABLE. cand gets the parsed list (the
 * caller frees it in every case); *bytes and *len the raw file when bytes
 * is not NULL and the file was read (the caller frees *bytes). */
static int blio_TryFile(const char *path, const vg_bl_rootkey_t *roots, int nRoots,
                        unsigned long now, const char *accepted, const vg_bl_list_t *cur,
                        vg_bl_list_t *cand, int *parseRc, char **bytes, size_t *len, char *err,
                        size_t errSize)
{
	char   *buf = NULL;
	size_t n    = 0;
	int    rc;

	*parseRc = VG_BL_E_FORMAT;
	if (bytes)
	{
		*bytes = NULL;
		*len   = 0;
	}
	rc = VG_BlIo_ReadFile(path, VG_BL_MAX_BYTES, &buf, &n);
	if (rc == 1)
	{
		return VG_BLIO_NOFILE;
	}
	if (rc < 0)
	{
		return VG_BLIO_UNREADABLE;
	}
	/* Re-verified in full on every read: the file could have been edited
	 * or damaged, and only a list that passes every check with the roots
	 * trusted NOW may be enforced. */
	*parseRc = VG_Bl_Parse(buf, n, roots, nRoots, now, cand, err, errSize);
	if (bytes)
	{
		*bytes = buf;
		*len   = n;
	}
	else
	{
		free(buf);
	}
	return VG_Bl_Adopt(*parseRc, cand, cur, accepted, now);
}

/* Keep data in path unless the file there already holds exactly these
 * bytes (so the copy is not rewritten at every map start). Returns 0
 * (same or written) or -1 with err set. */
static int blio_SaveCopy(const char *dir, const char *path, const char *data, size_t len,
                         char *err, size_t errSize)
{
	char   *old = NULL;
	size_t oldLen = 0;
	int    same;

	if (VG_BlIo_ReadFile(path, VG_BL_MAX_BYTES, &old, &oldLen) == 0)
	{
		same = (oldLen == len && memcmp(old, data, len) == 0);
		free(old);
		if (same)
		{
			return 0;
		}
	}
	return VG_BlIo_WriteAtomic(dir, path, data, len, err, errSize);
}

void VG_BlIo_Load(const char *dir, const char *listPath, const char *copyPath,
                  const vg_bl_rootkey_t *roots, int nRoots, unsigned long now,
                  const char *accepted, const vg_bl_list_t *cur, vg_bl_list_t *out,
                  vg_blio_load_t *res)
{
	char   *bytes = NULL;
	size_t len    = 0;
	int    adopt, rc;

	memset(res, 0, sizeof(*res));
	VG_Bl_Free(out);

	/* 1. banlist.txt, the file the fetcher keeps current. */
	adopt = blio_TryFile(listPath, roots, nRoots, now, accepted, cur, out, &rc, &bytes, &len,
	                     res->err, sizeof(res->err));
	res->mainAdopt   = adopt;
	res->mainParseRc = rc;
	blio_Copy(res->mainSerial, sizeof(res->mainSerial), out->serial);
	res->mainExpires = out->expires;
	if (adopt == VG_BL_ADOPT_INSTALL && rc == VG_BL_OK)
	{
		res->install   = 1;
		res->installRc = VG_BL_OK;
		/* Only a fully valid, unexpired list becomes the last-good copy:
		 * the copy must never be something the server would not enforce. */
		if (copyPath && copyPath[0]
		    && blio_SaveCopy(dir, copyPath, bytes, len, res->copyErr, sizeof(res->copyErr)) != 0)
		{
			res->copyFailed = 1;
		}
		free(bytes);
		return;
	}
	free(bytes);

	/* 2. The last-good copy, only when nothing is enforced right now. A
	 * running server keeps its list in memory (step 1 refused to replace
	 * it), so the copy matters only after a map change or restart. That
	 * includes an EXPIRED banlist.txt (VG_Bl_Adopt says INSTALL for it
	 * only when nothing is active): a still-valid copy wins over it, so a
	 * stale download cannot end bans the copy still carries. */
	if (copyPath && copyPath[0] && !VG_Bl_Active(cur, now))
	{
		vg_bl_list_t copy;
		char         cerr[160];
		int          crc;

		VG_Bl_Init(&copy);
		adopt = blio_TryFile(copyPath, roots, nRoots, now, accepted, cur, &copy, &crc, NULL, NULL,
		                     cerr, sizeof(cerr));
		if (adopt == VG_BL_ADOPT_INSTALL && crc == VG_BL_OK)
		{
			VG_Bl_Move(out, &copy);
			res->install   = 1;
			res->installRc = VG_BL_OK;
			res->fromCopy  = 1;
			return;
		}
		VG_Bl_Free(&copy);
	}

	/* 3. No usable copy: an expired banlist.txt is still installed as a
	 * header (nothing enforced, the status line can name it - the rule
	 * from before); everything else leaves the enforced list alone. */
	if (res->mainAdopt == VG_BL_ADOPT_INSTALL)
	{
		res->install   = 1;
		res->installRc = rc;   /* VG_BL_E_EXPIRED */
		return;
	}
	VG_Bl_Free(out);
}
