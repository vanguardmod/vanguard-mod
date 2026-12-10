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
 * ui_vg_zipshot.c - find and unpack a map's levelshot in a downloaded
 * pk3 (zip). See ui_vg_zipshot.h for why and for the contracts; tests in
 * tests/hub/test_vg_zipshot.c. C90, no engine headers.
 *
 * Zip layout used (APPNOTE.TXT, only what a pk3 needs):
 *   [local header + data]...  [central directory]  [EOCD]
 * The EOCD (end of central directory) is found by searching backwards
 * from the end; it says where the central directory starts and how big
 * it is. Each central entry has the name, sizes, method and the offset
 * of its local header. All numbers are little endian.
 *
 * Every read goes through vg_ZipU16 / vg_ZipU32 with an explicit
 * "is this inside the buffer" check before it, written as
 * "offset > len - need" (never "offset + need > len") so a huge offset
 * from the file cannot wrap around.
 */

#include <string.h>

#include "ui_vg_hub_core.h"
#include "ui_vg_zipshot.h"

#define VG_ZIP_SIG_EOCD    0x06054b50UL
#define VG_ZIP_SIG_CENTRAL 0x02014b50UL
#define VG_ZIP_SIG_LOCAL   0x04034b50UL
#define VG_ZIP_CENTRAL_LEN 46UL
#define VG_ZIP_EOCD_LEN    22UL

/* picture types in the order we prefer them (the same file types the
 * resolver in ui_vg_hub.c looks for) */
static const char *const vg_zipExts[] = { "jpg", "jpeg", "tga", "png" };
#define VG_ZIP_NUM_EXTS ((int)(sizeof(vg_zipExts) / sizeof(vg_zipExts[0])))

static unsigned long vg_ZipU16(const unsigned char *p)
{
	return (unsigned long)p[0] | ((unsigned long)p[1] << 8);
}

static unsigned long vg_ZipU32(const unsigned char *p)
{
	return (unsigned long)p[0] | ((unsigned long)p[1] << 8)
	       | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

/* "need bytes at off fit into len" without overflow */
static int vg_ZipFits(unsigned long off, unsigned long need, unsigned long len)
{
	return need <= len && off <= len - need;
}

/* ASCII lower case, locale-free (see ui_vg_hub_core.c) */
static int vg_ZipLower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

/*
 * Does the zip entry name (nameLen bytes, not 0-terminated) equal
 * "levelshots/<map><suffix>.<ext>" without case? Builds the wanted name
 * in a local buffer; the zip name is only compared, never copied out.
 */
static int vg_ZipNameIs(const unsigned char *name, unsigned long nameLen,
                        const char *map, const char *suffix, const char *ext)
{
	char          want[VG_ZIP_MAX_NAME + 1];
	unsigned long wl = strlen("levelshots/") + strlen(map) + strlen(suffix) + 1 + strlen(ext);
	unsigned long i;

	if (wl != nameLen || wl > VG_ZIP_MAX_NAME)
	{
		return 0;
	}
	strcpy(want, "levelshots/");
	strcat(want, map);
	strcat(want, suffix);
	strcat(want, ".");
	strcat(want, ext);
	for (i = 0; i < nameLen; i++)
	{
		if (vg_ZipLower(name[i]) != vg_ZipLower((unsigned char)want[i]))
		{
			return 0;
		}
	}
	return 1;
}

/*
 * Find the EOCD in the tail: last record whose comment length reaches
 * exactly the end of the file. Returns its offset in tail or -1.
 */
static long vg_ZipFindEocd(const unsigned char *tail, unsigned long tailLen)
{
	unsigned long pos, lowest;

	if (tailLen < VG_ZIP_EOCD_LEN)
	{
		return -1;
	}
	pos    = tailLen - VG_ZIP_EOCD_LEN;
	lowest = tailLen > (unsigned long)VG_ZIP_EOCD_SEARCH ? tailLen - (unsigned long)VG_ZIP_EOCD_SEARCH : 0;
	for (;;)
	{
		if (vg_ZipU32(tail + pos) == VG_ZIP_SIG_EOCD
		    && pos + VG_ZIP_EOCD_LEN + vg_ZipU16(tail + pos + 20) == tailLen)
		{
			return (long)pos;
		}
		if (pos == lowest)
		{
			return -1;
		}
		pos--;
	}
}

int vg_ZipFindShot(const unsigned char *tail, unsigned long tailLen, unsigned long fileLen,
                   const char *map, vgZipShot_t *out)
{
	static const char *const suffix[2] = { "", "_cc" };
	long                     eocd;
	unsigned long            entries, cdSize, cdOffset, tailStart, p, cdEnd, n;
	int                      best = -1;   /* candidate * VG_ZIP_NUM_EXTS + ext, lower = better */

	if (!tail || !out || !map || !vg_HubMapNameOk(map) || tailLen > fileLen)
	{
		return 0;
	}
	memset(out, 0, sizeof(*out));
	eocd = vg_ZipFindEocd(tail, tailLen);
	if (eocd < 0)
	{
		return 0;   /* not a zip, or a comment longer than the search */
	}
	/* disk numbers must be 0 and "entries on this disk" == "entries":
	 * a spanned / split archive is refused */
	if (vg_ZipU16(tail + eocd + 4) != 0 || vg_ZipU16(tail + eocd + 6) != 0
	    || vg_ZipU16(tail + eocd + 8) != vg_ZipU16(tail + eocd + 10))
	{
		return 0;
	}
	entries  = vg_ZipU16(tail + eocd + 10);
	cdSize   = vg_ZipU32(tail + eocd + 12);
	cdOffset = vg_ZipU32(tail + eocd + 16);
	/* zip64 marks these with all-ones; a pk3 never needs zip64 */
	if (entries == 0xffffUL || cdSize == 0xffffffffUL || cdOffset == 0xffffffffUL)
	{
		return 0;
	}
	if (cdSize > (unsigned long)VG_ZIP_MAX_CD || entries > (unsigned long)VG_ZIP_MAX_ENTRIES)
	{
		return 0;
	}
	/* the central directory must end where the EOCD starts and lie
	 * inside the tail we were given */
	tailStart = fileLen - tailLen;
	if (cdOffset < tailStart || cdOffset - tailStart > (unsigned long)eocd
	    || cdSize != (unsigned long)eocd - (cdOffset - tailStart))
	{
		return 0;
	}
	p     = cdOffset - tailStart;
	cdEnd = (unsigned long)eocd;
	for (n = 0; n < entries; n++)
	{
		unsigned long ent = p;   /* start of this central entry */
		unsigned long flags, method, comp, size, nameLen, extraLen, commentLen, local;
		const unsigned char *name;
		int c, e;

		if (!vg_ZipFits(p, VG_ZIP_CENTRAL_LEN, cdEnd) || vg_ZipU32(tail + p) != VG_ZIP_SIG_CENTRAL)
		{
			return 0;   /* broken directory: trust nothing in it */
		}
		flags      = vg_ZipU16(tail + p + 8);
		method     = vg_ZipU16(tail + p + 10);
		comp       = vg_ZipU32(tail + p + 20);
		size       = vg_ZipU32(tail + p + 24);
		nameLen    = vg_ZipU16(tail + p + 28);
		extraLen   = vg_ZipU16(tail + p + 30);
		commentLen = vg_ZipU16(tail + p + 32);
		local      = vg_ZipU32(tail + p + 42);
		if (!vg_ZipFits(p + VG_ZIP_CENTRAL_LEN, nameLen + extraLen + commentLen, cdEnd))
		{
			return 0;
		}
		name = tail + p + VG_ZIP_CENTRAL_LEN;
		p   += VG_ZIP_CENTRAL_LEN + nameLen + extraLen + commentLen;

		for (c = 0; c < 2; c++)
		{
			for (e = 0; e < VG_ZIP_NUM_EXTS; e++)
			{
				int rank = c * VG_ZIP_NUM_EXTS + e;

				if ((best >= 0 && rank >= best) || !vg_ZipNameIs(name, nameLen, map, suffix[c], vg_zipExts[e]))
				{
					continue;
				}
				/* a matching name with something we cannot or will not
				 * unpack is skipped (another type may still match):
				 * encrypted (bit 0), unknown method, zip64 sizes, too big,
				 * data that would run into the central directory */
				if ((flags & 1UL) || (method != 0 && method != 8)
				    || comp == 0xffffffffUL || size == 0xffffffffUL || local == 0xffffffffUL
				    || size == 0 || size > (unsigned long)VG_ZIP_MAX_DATA || comp > (unsigned long)VG_ZIP_MAX_DATA
				    || (method == 0 && comp != size)
				    || local >= cdOffset || comp > cdOffset - local)
				{
					continue;
				}
				best             = rank;
				out->localOffset = local;
				out->compSize    = comp;
				out->size        = size;
				out->crc         = vg_ZipU32(tail + ent + 16);
				out->method      = (int)method;
				out->candidate   = c;
				strcpy(out->ext, vg_zipExts[e]);
			}
		}
	}
	return best >= 0;
}

int vg_ZipLocalData(const unsigned char *hdr, unsigned long hdrLen, const vgZipShot_t *shot,
                    const char *map, unsigned long *skip)
{
	static const char *const suffix[2] = { "", "_cc" };
	unsigned long            nameLen, extraLen;

	if (!hdr || !shot || !skip || !map || shot->candidate < 0 || shot->candidate > 1
	    || hdrLen < (unsigned long)VG_ZIP_LOCAL_HEADER || vg_ZipU32(hdr) != VG_ZIP_SIG_LOCAL)
	{
		return 0;
	}
	/* encrypted or a different method than the directory says: refuse */
	if ((vg_ZipU16(hdr + 6) & 1UL) || (int)vg_ZipU16(hdr + 8) != shot->method)
	{
		return 0;
	}
	nameLen  = vg_ZipU16(hdr + 26);
	extraLen = vg_ZipU16(hdr + 28);
	if (!vg_ZipFits(VG_ZIP_LOCAL_HEADER, nameLen, hdrLen)
	    || !vg_ZipNameIs(hdr + VG_ZIP_LOCAL_HEADER, nameLen, map, suffix[shot->candidate], shot->ext))
	{
		return 0;   /* local name must be the one the directory promised */
	}
	*skip = (unsigned long)VG_ZIP_LOCAL_HEADER + nameLen + extraLen;
	return 1;
}

/* CRC-32 (zip polynomial), table built on first use */
static unsigned long vg_ZipCrc32(const unsigned char *p, unsigned long len)
{
	static unsigned long table[256];
	static int           ready;
	unsigned long        crc = 0xffffffffUL;
	unsigned long        i;

	if (!ready)
	{
		for (i = 0; i < 256; i++)
		{
			unsigned long c = i;
			int           k;

			for (k = 0; k < 8; k++)
			{
				c = (c & 1UL) ? 0xedb88320UL ^ (c >> 1) : c >> 1;
			}
			table[i] = c;
		}
		ready = 1;
	}
	for (i = 0; i < len; i++)
	{
		crc = table[(crc ^ p[i]) & 0xffUL] ^ (crc >> 8);
	}
	return (crc ^ 0xffffffffUL) & 0xffffffffUL;
}

long vg_ZipExtract(const vgZipShot_t *shot, const unsigned char *src, unsigned long srcLen,
                   unsigned char *dst, unsigned long dstCap, vgZipInflateFn inflate)
{
	unsigned long outLen, inLen;

	if (!shot || !src || !dst || shot->size == 0 || shot->size > dstCap
	    || shot->size > (unsigned long)VG_ZIP_MAX_DATA || srcLen < shot->compSize)
	{
		return -1;
	}
	if (shot->method == 0)
	{
		if (shot->compSize != shot->size)
		{
			return -1;
		}
		memcpy(dst, src, shot->size);
	}
	else if (shot->method == 8 && inflate)
	{
		/* exactly size bytes of room: a stream that wants more fails in
		 * the inflater instead of writing past dst */
		outLen = shot->size;
		inLen  = shot->compSize;
		if (inflate(dst, &outLen, src, &inLen) != 0 || outLen != shot->size)
		{
			return -1;
		}
	}
	else
	{
		return -1;
	}
	if (vg_ZipCrc32(dst, shot->size) != shot->crc)
	{
		return -1;
	}
	return (long)shot->size;
}

int vg_ZipShotMagicOk(const vgZipShot_t *shot, const unsigned char *data, unsigned long len)
{
	static const unsigned char png[8] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a };

	if (!shot || !data)
	{
		return 0;
	}
	if (!strcmp(shot->ext, "jpg") || !strcmp(shot->ext, "jpeg"))
	{
		return len >= 3 && data[0] == 0xff && data[1] == 0xd8 && data[2] == 0xff;
	}
	if (!strcmp(shot->ext, "png"))
	{
		return len >= 8 && !memcmp(data, png, 8);
	}
	if (!strcmp(shot->ext, "tga"))
	{
		/* 18 byte header: no colour map (1), image type 2/3/10/11
		 * (true colour / grey, raw or RLE) like the renderer loads,
		 * width and height > 0, 8/24/32 bits per pixel */
		return len >= 18 && data[1] == 0
		       && (data[2] == 2 || data[2] == 3 || data[2] == 10 || data[2] == 11)
		       && (data[12] | data[13]) && (data[14] | data[15])
		       && (data[16] == 8 || data[16] == 24 || data[16] == 32);
	}
	return 0;
}

int vg_ZipShotCacheName(const char *map, int candidate, const char *ext, char *out, int size)
{
	int  i, ok = 0, len;
	char *p;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!vg_HubMapNameOk(map) || candidate < 0 || candidate > 1 || !ext)
	{
		return 0;
	}
	for (i = 0; i < VG_ZIP_NUM_EXTS; i++)
	{
		if (!strcmp(ext, vg_zipExts[i]))
		{
			ok = 1;   /* only the four picture types, never .pk3 / .so / .dll */
		}
	}
	if (!ok)
	{
		return 0;
	}
	len = (int)(strlen("vgcache/levelshots/") + strlen(map) + (candidate ? 3 : 0) + 1 + strlen(ext));
	if (len >= size)
	{
		return 0;
	}
	strcpy(out, "vgcache/levelshots/");
	p = out + strlen(out);
	strcat(out, map);
	/* lower case: one file per map however a server spells its name,
	 * and only [a-z0-9_.-] on disk */
	for (; *p; p++)
	{
		*p = (char)vg_ZipLower((unsigned char)*p);
	}
	if (candidate)
	{
		strcat(out, "_cc");
	}
	strcat(out, ".");
	strcat(out, ext);
	return 1;
}
