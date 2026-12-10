/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/**
 * @file ui_vg_zipshot.h
 * @brief VanguardMod: read a map's levelshot out of a downloaded pk3
 *
 * Why this exists: a map downloaded while joining is stored in
 * <homepath>/etmain/dlcache/<pack>.pk3. ETLegacy's pak isolation puts
 * that pk3 into the search path only while a server references it, so
 * in the menu the map counts as "not installed" and its levelshot cannot
 * be loaded - even after a client restart. The engine still lets the ui
 * READ the pk3 as a plain file (it is a loose file below etmain/), so the
 * ui opens it, finds levelshots/<map>.* in the zip, inflates it and
 * stores the picture as a loose file in the mod's homepath
 * (vanguard/vgcache/levelshots/), which the renderer can load.
 *
 * This header is the SDK-free part (no trap_ calls, no q_shared.h) so it
 * is unit-tested in tests/hub with crafted and broken zips. The input is
 * an UNTRUSTED file from any server: every size and offset is checked
 * against the buffer it points into, entries are capped, encrypted /
 * zip64 / multi-disk archives are refused, and only a fixed set of names
 * (levelshots/<map>[_cc].<jpg|jpeg|tga|png>, compared without case) is
 * ever looked at - a name from the zip is never used as an output path.
 */

#ifndef UI_VG_ZIPSHOT_H
#define UI_VG_ZIPSHOT_H

/* bytes of central directory we accept (about 15000 entries of a pk3) */
#define VG_ZIP_MAX_CD       (1024L * 1024L)
/* a zip comment may be up to 65535 bytes, the EOCD record is 22 */
#define VG_ZIP_EOCD_SEARCH  (65535L + 22L)
/* tail of the file to read so EOCD + central directory are inside */
#define VG_ZIP_TAIL_MAX     (VG_ZIP_MAX_CD + VG_ZIP_EOCD_SEARCH)
/* biggest levelshot we extract, compressed or not: a 1024x1024 RGBA
 * tga is 4 MB, real levelshots are 50 - 800 KB */
#define VG_ZIP_MAX_DATA     (4L * 1024L * 1024L)
/* entries looked at in the central directory (EOCD counts are 16 bit) */
#define VG_ZIP_MAX_ENTRIES  65535L
/* longest entry name compared; longer names are skipped, not refused */
#define VG_ZIP_MAX_NAME     255
/* size of a local file header without name / extra field */
#define VG_ZIP_LOCAL_HEADER 30L

/* one found picture: where its data is and how to unpack it */
typedef struct
{
	unsigned long localOffset;   /* offset of its local file header */
	unsigned long compSize;      /* bytes stored */
	unsigned long size;          /* bytes after inflating */
	unsigned long crc;           /* CRC-32 of the unpacked bytes */
	int method;                  /* 0 stored, 8 deflate */
	int candidate;               /* 0 levelshot, 1 command map (_cc) */
	char ext[6];                 /* "jpg" / "jpeg" / "tga" / "png", lower case */
} vgZipShot_t;

/*
 * Inflate callback (raw deflate, RFC 1951). The ui passes the engine
 * tree's puff(); the tests pass the same. Contract like puff: *dstLen in
 * = room, out = bytes written; *srcLen in = bytes available; return 0 on
 * success, anything else = broken data.
 */
typedef int (*vgZipInflateFn)(unsigned char *dst, unsigned long *dstLen,
                              const unsigned char *src, unsigned long *srcLen);

/**
 * @brief Find a map's picture in a zip's central directory.
 *
 * @param[in]  tail    the last tailLen bytes of the file
 * @param[in]  tailLen bytes in tail (<= fileLen)
 * @param[in]  fileLen size of the whole file
 * @param[in]  map     map name, must pass vg_HubMapNameOk
 * @param[out] out     the best match: levelshot before command map,
 *                     jpg before jpeg before tga before png
 * @return 1 found, 0 not in this zip / not a zip / refused
 */
int vg_ZipFindShot(const unsigned char *tail, unsigned long tailLen, unsigned long fileLen,
                   const char *map, vgZipShot_t *out);

/**
 * @brief Check a local file header and say where the data starts.
 *
 * @param[in]  hdr     bytes read at shot->localOffset
 * @param[in]  hdrLen  bytes in hdr (at least VG_ZIP_LOCAL_HEADER)
 * @param[in]  shot    the entry from vg_ZipFindShot
 * @param[in]  map     the same map name (the header's name must match)
 * @param[out] skip    bytes from localOffset to the first data byte
 * @return 1 ok, 0 broken / does not match the central directory
 */
int vg_ZipLocalData(const unsigned char *hdr, unsigned long hdrLen, const vgZipShot_t *shot,
                    const char *map, unsigned long *skip);

/**
 * @brief Unpack an entry's data and check size and CRC-32.
 *
 * @return bytes written to dst (== shot->size), or -1
 */
long vg_ZipExtract(const vgZipShot_t *shot, const unsigned char *src, unsigned long srcLen,
                   unsigned char *dst, unsigned long dstCap, vgZipInflateFn inflate);

/**
 * @brief Does the data look like the image type its extension says?
 * (jpg: FF D8 FF, png: the 8 byte signature, tga: a sane header.)
 * The renderer decodes the file later; this only refuses obvious junk.
 */
int vg_ZipShotMagicOk(const vgZipShot_t *shot, const unsigned char *data, unsigned long len);

/**
 * @brief Output name for an extracted picture:
 * "vgcache/levelshots/<map lower case>[_cc].<ext>".
 * Only [a-z0-9_.-] go into it (the map name passed vg_HubMapNameOk), the
 * extension is one of the four image types - never .pk3 / a library.
 *
 * @return 1 ok, 0 name refused or does not fit
 */
int vg_ZipShotCacheName(const char *map, int candidate, const char *ext, char *out, int size);

#endif /* UI_VG_ZIPSHOT_H */
