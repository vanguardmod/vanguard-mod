/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_zipshot.c - unit tests of the downloaded-pk3 levelshot reader
 * (src/ui/ui_vg_zipshot.c). The zips are made by run_tests.sh with
 * Python's zipfile (real deflate data) and then broken on purpose here:
 * truncated at every length, sizes patched beyond the caps, names that
 * try to leave levelshots/, zip64 / encrypted / split markers, wrong
 * CRC, wrong local header, and random byte flips. run_tests.sh builds
 * this with AddressSanitizer + UBSan when the compiler has them, so a
 * read outside a buffer fails the test even if it does not crash.
 *
 * Usage: test_vg_zipshot <fixture dir>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui_vg_hub_core.h"
#include "ui_vg_zipshot.h"
#include "puff.h"

static int failed, checks;

#define CHECK(cond, what) do { checks++; if (cond) { printf("ok   %s\n", what); } \
		else { failed++; printf("FAIL %s (line %d)\n", what, __LINE__); } } while (0)

/* the ui passes puff() through the same adapter (ui_vg_hub.c) */
static int test_inflate(unsigned char *dst, unsigned long *dstLen, const unsigned char *src, unsigned long *srcLen)
{
	uint32_t d = (uint32_t)*dstLen, s = (uint32_t)*srcLen;
	int32_t  r = puff(dst, &d, (uint8_t *)src, &s);

	*dstLen = d;
	*srcLen = s;
	return r;
}

static unsigned char *load(const char *dir, const char *name, unsigned long *len)
{
	char          path[1024];
	FILE          *f;
	long          n;
	unsigned char *buf;

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	f = fopen(path, "rb");
	if (!f)
	{
		printf("FAIL cannot open fixture %s\n", path);
		exit(1);
	}
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	buf = malloc(n > 0 ? (size_t)n : 1);
	if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n)
	{
		printf("FAIL cannot read fixture %s\n", path);
		exit(1);
	}
	fclose(f);
	*len = (unsigned long)n;
	return buf;
}

/*
 * The whole pipeline as ui_vg_hub.c runs it, on a file in memory:
 * tail -> central directory -> local header -> data -> inflate -> magic.
 * Copies are made into exactly sized heap blocks so ASan sees every
 * byte read past what the ui would have read from the file.
 * Returns the unpacked size or -1; *shot is the entry found.
 */
static long pipeline(const unsigned char *file, unsigned long len, const char *map, vgZipShot_t *shot,
                     unsigned char **outData)
{
	unsigned long tailLen = len < (unsigned long)VG_ZIP_TAIL_MAX ? len : (unsigned long)VG_ZIP_TAIL_MAX;
	unsigned char *tail   = malloc(tailLen ? tailLen : 1);
	unsigned char *hdr, *data, *out;
	unsigned long hdrLen, skip;
	long          r = -1;

	*outData = NULL;
	memcpy(tail, file + (len - tailLen), tailLen);
	if (!vg_ZipFindShot(tail, tailLen, len, map, shot))
	{
		free(tail);
		return -1;
	}
	free(tail);
	/* local header: as many bytes as the file still has, max 30 + 2*64K */
	if (shot->localOffset >= len)
	{
		return -1;
	}
	hdrLen = len - shot->localOffset;
	if (hdrLen > 30UL + 65535UL * 2UL)
	{
		hdrLen = 30UL + 65535UL * 2UL;
	}
	hdr = malloc(hdrLen);
	memcpy(hdr, file + shot->localOffset, hdrLen);
	if (!vg_ZipLocalData(hdr, hdrLen, shot, map, &skip))
	{
		free(hdr);
		return -1;
	}
	free(hdr);
	if (skip > len - shot->localOffset || shot->compSize > len - shot->localOffset - skip)
	{
		return -1;
	}
	data = malloc(shot->compSize ? shot->compSize : 1);
	memcpy(data, file + shot->localOffset + skip, shot->compSize);
	out = malloc(shot->size ? shot->size : 1);
	r   = vg_ZipExtract(shot, data, shot->compSize, out, shot->size, test_inflate);
	free(data);
	if (r >= 0 && !vg_ZipShotMagicOk(shot, out, (unsigned long)r))
	{
		r = -1;
	}
	if (r < 0)
	{
		free(out);
		return -1;
	}
	*outData = out;
	return r;
}

/* little endian patch helpers */
static void put16(unsigned char *p, unsigned long v)
{
	p[0] = (unsigned char)(v & 0xff);
	p[1] = (unsigned char)((v >> 8) & 0xff);
}

static void put32(unsigned char *p, unsigned long v)
{
	put16(p, v & 0xffff);
	put16(p + 2, (v >> 16) & 0xffff);
}

static unsigned long get32(const unsigned char *p)
{
	return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

/* offset of the n-th central directory entry (n from 0), -1 if none */
static long central(const unsigned char *z, unsigned long len, int n)
{
	unsigned long i;

	for (i = 0; i + 4 <= len; i++)
	{
		if (get32(z + i) == 0x02014b50UL && n-- == 0)
		{
			return (long)i;
		}
	}
	return -1;
}

static long eocdAt(const unsigned char *z, unsigned long len)
{
	unsigned long i = len - 22;

	for (;; i--)
	{
		if (get32(z + i) == 0x06054b50UL)
		{
			return (long)i;
		}
		if (i == 0)
		{
			return -1;
		}
	}
}

/* run the pipeline on a patched copy; returns its result, *shot the hit */
static long run_patched(const unsigned char *z, unsigned long len, const char *map,
                        long off, int width, unsigned long value, vgZipShot_t *shot)
{
	unsigned char *c = malloc(len);
	unsigned char *out;
	long          r;

	memcpy(c, z, len);
	if (width == 2)
	{
		put16(c + off, value);
	}
	else
	{
		put32(c + off, value);
	}
	r = pipeline(c, len, map, shot, &out);
	free(out);
	free(c);
	return r;
}

static int fails_patched(const unsigned char *z, unsigned long len, const char *map,
                         long off, int width, unsigned long value)
{
	vgZipShot_t s;

	return run_patched(z, len, map, off, width, value, &s) < 0;
}

int main(int argc, char **argv)
{
	const char    *dir;
	unsigned char *z, *ref, *out;
	unsigned long len, refLen, i;
	vgZipShot_t   s;
	long          r, c0;
	char          name[128];
	int           ok;

	if (argc < 2)
	{
		printf("usage: %s <fixture dir>\n", argv[0]);
		return 2;
	}
	dir = argv[1];

	/* --- good.zip: deflated jpg levelshot + stored tga command map --- */
	z   = load(dir, "good.zip", &len);
	ref = load(dir, "shot.jpg", &refLen);
	r   = pipeline(z, len, "testmap", &s, &out);
	CHECK(r == (long)refLen && out && !memcmp(out, ref, refLen), "deflated levelshot unpacks byte-exact");
	CHECK(s.candidate == 0 && !strcmp(s.ext, "jpg") && s.method == 8, "levelshot preferred over command map");
	free(out);
	r = pipeline(z, len, "TESTMAP", &s, &out);
	CHECK(r == (long)refLen, "map name compared without case");
	free(out);
	r = pipeline(z, len, "othermap", &s, &out);
	CHECK(r < 0, "other map: nothing found");
	free(out);
	r = pipeline(z, len, "../testmap", &s, &out);
	CHECK(r < 0, "unsafe map name refused before the zip is read");
	free(out);

	/* truncated at every length: never found wrongly, never out of bounds */
	ok = 1;
	for (i = 0; i < len; i++)
	{
		r = pipeline(z, i, "testmap", &s, &out);
		if (r >= 0 && (r != (long)refLen || memcmp(out, ref, refLen)))
		{
			ok = 0;
		}
		free(out);
	}
	CHECK(ok, "every truncation fails cleanly (or still yields the exact picture)");

	/* oversized / zip64 / encrypted / method / crc / local header */
	c0 = central(z, len, 0);
	CHECK(c0 >= 0, "fixture has a central directory");
	r = run_patched(z, len, "testmap", c0 + 24, 4, (unsigned long)VG_ZIP_MAX_DATA + 1, &s);
	CHECK(r > 0 && s.candidate == 1, "levelshot over the size cap: skipped, command map used");
	{
		/* both entries oversized -> nothing */
		unsigned char *c  = malloc(len);
		long          c1 = central(z, len, 1);

		memcpy(c, z, len);
		put32(c + c0 + 24, (unsigned long)VG_ZIP_MAX_DATA + 1);
		put32(c + c1 + 24, 0xffffffffUL);
		r = pipeline(c, len, "testmap", &s, &out);
		CHECK(r < 0, "oversized + zip64 size: refused");
		free(out);
		memcpy(c, z, len);
		put16(c + c0 + 8, 1);   /* encrypted */
		put16(c + c1 + 8, 1);
		r = pipeline(c, len, "testmap", &s, &out);
		CHECK(r < 0, "encrypted entries: refused");
		free(out);
		memcpy(c, z, len);
		put16(c + c0 + 10, 12);   /* bzip2 */
		put16(c + c1 + 10, 14);   /* lzma */
		r = pipeline(c, len, "testmap", &s, &out);
		CHECK(r < 0, "unknown compression methods: refused");
		free(out);
		memcpy(c, z, len);
		put32(c + c0 + 42, 0xffffffffUL);
		put32(c + c1 + 42, 0xffffffffUL);
		r = pipeline(c, len, "testmap", &s, &out);
		CHECK(r < 0, "zip64 local offsets: refused");
		free(out);
		free(c);
	}
	{
		long e = eocdAt(z, len);

		CHECK(fails_patched(z, len, "testmap", e + 10, 2, 0xffff), "zip64 entry count: refused");
		CHECK(fails_patched(z, len, "testmap", e + 12, 4, 0xffffffffUL), "zip64 directory size: refused");
		CHECK(fails_patched(z, len, "testmap", e + 16, 4, 0xffffffffUL), "zip64 directory offset: refused");
		CHECK(fails_patched(z, len, "testmap", e + 4, 2, 1), "split archive (disk 1): refused");
		CHECK(fails_patched(z, len, "testmap", e + 12, 4, (unsigned long)VG_ZIP_MAX_CD + 1), "directory over the cap: refused");
		CHECK(fails_patched(z, len, "testmap", e + 16, 4, 0), "directory offset pointing at file data: refused");
		CHECK(fails_patched(z, len, "testmap", e + 8, 2, 60000)
		      && fails_patched(z, len, "testmap", e + 10, 2, 60000), "entry count larger than the directory: refused");
	}
	CHECK(fails_patched(z, len, "testmap", c0 + 16, 4, 0x12345678UL), "wrong CRC: refused");
	CHECK(fails_patched(z, len, "testmap", c0 + 28, 2, 0xffff), "name length past the directory: refused");
	{
		/* local header of entry 0 says another name */
		unsigned long lo = get32(z + c0 + 42);
		unsigned char *c = malloc(len);

		memcpy(c, z, len);
		c[lo + 30 + 11] ^= 0x20 ^ 0x01;   /* 't' -> 'u' in levelshots/testmap */
		CHECK(vg_ZipFindShot(c + 0, len, len, "testmap", &s) == 1, "directory still finds the entry");
		CHECK(pipeline(c, len, "testmap", &s, &out) < 0, "local header name mismatch: refused");
		free(out);
		memcpy(c, z, len);
		c[lo + 30 + 30 + 2] ^= 0xff;   /* garbage in the deflate stream */
		r = pipeline(c, len, "testmap", &s, &out);
		CHECK(r < 0, "corrupt deflate data: refused (size/CRC)");
		free(out);
		free(c);
	}

	/* random byte flips: must never read out of bounds (ASan) and never
	 * hand out data that fails the CRC */
	srand(12345);
	ok = 1;
	for (i = 0; i < 4000; i++)
	{
		unsigned char *c = malloc(len);
		int           k, flips = 1 + rand() % 4;

		memcpy(c, z, len);
		for (k = 0; k < flips; k++)
		{
			c[(unsigned long)rand() % len] = (unsigned char)rand();
		}
		r = pipeline(c, len, "testmap", &s, &out);
		if (r >= 0 && s.candidate == 0 && (r != (long)refLen || memcmp(out, ref, refLen)))
		{
			ok = 0;
		}
		free(out);
		free(c);
	}
	CHECK(ok, "4000 random corruptions: no wrong picture accepted");
	free(z);

	/* --- cc_only.zip: only levelshots/testmap_cc.tga (stored) --- */
	z = load(dir, "cc_only.zip", &len);
	r = pipeline(z, len, "testmap", &s, &out);
	CHECK(r == 18 + 4 * 4 * 3 && s.candidate == 1 && !strcmp(s.ext, "tga") && s.method == 0,
	      "command map found when there is no levelshot (stored tga)");
	free(out);
	free(z);

	/* --- evil.zip: names that try to leave levelshots/ or look alike --- */
	z = load(dir, "evil.zip", &len);
	r = pipeline(z, len, "testmap", &s, &out);
	CHECK(r < 0, "../, absolute, backslash and nested names never match");
	free(out);
	free(z);

	/* --- comment.zip: a zip comment of 60000 bytes before the end --- */
	z = load(dir, "comment.zip", &len);
	r = pipeline(z, len, "testmap", &s, &out);
	CHECK(r == (long)refLen, "long zip comment: EOCD still found");
	free(out);
	free(z);

	/* --- notzip.bin: random bytes --- */
	z = load(dir, "notzip.bin", &len);
	r = pipeline(z, len, "testmap", &s, &out);
	CHECK(r < 0, "not a zip: nothing found");
	free(out);
	free(z);
	free(ref);

	/* --- magic check --- */
	{
		vgZipShot_t         t;
		static const unsigned char jpg[] = { 0xff, 0xd8, 0xff, 0xe0 };
		static const unsigned char html[] = { '<', 'h', 't', 'm', 'l', '>' };

		memset(&t, 0, sizeof(t));
		strcpy(t.ext, "jpg");
		CHECK(vg_ZipShotMagicOk(&t, jpg, sizeof(jpg)), "jpg magic accepted");
		CHECK(!vg_ZipShotMagicOk(&t, html, sizeof(html)), "html named .jpg refused");
		strcpy(t.ext, "tga");
		CHECK(!vg_ZipShotMagicOk(&t, html, sizeof(html)), "short junk named .tga refused");
	}

	/* --- cache names: never a path out of vgcache/, never .pk3 --- */
	CHECK(vg_ZipShotCacheName("Adlernest_HNS", 0, "tga", name, sizeof(name))
	      && !strcmp(name, "vgcache/levelshots/adlernest_hns.tga"), "cache name lower case");
	CHECK(vg_ZipShotCacheName("te_valhalla", 1, "jpg", name, sizeof(name))
	      && !strcmp(name, "vgcache/levelshots/te_valhalla_cc.jpg"), "command map cache name");
	CHECK(!vg_ZipShotCacheName("../../etmain/x", 0, "jpg", name, sizeof(name)) && !name[0], "zip-slip map name refused");
	CHECK(!vg_ZipShotCacheName("x/y", 0, "jpg", name, sizeof(name)), "slash in map name refused");
	CHECK(!vg_ZipShotCacheName("testmap", 0, "pk3", name, sizeof(name)), "pk3 extension refused");
	CHECK(!vg_ZipShotCacheName("testmap", 0, "so", name, sizeof(name)), "library extension refused");
	CHECK(!vg_ZipShotCacheName("testmap", 2, "jpg", name, sizeof(name)), "unknown candidate refused");
	CHECK(!vg_ZipShotCacheName("testmap", 0, "jpg", name, 20), "too small buffer refused, not cut");

	if (failed)
	{
		printf("%d of %d checks FAILED\n", failed, checks);
		return 1;
	}
	printf("all ok: %d zipshot checks, 0 failed\n", checks);
	return 0;
}
