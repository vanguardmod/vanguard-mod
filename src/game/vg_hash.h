/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * vg_hash.h — SHA-256 (FIPS 180-4), HMAC-SHA-256 (RFC 2104), hex and
 * the guid_sha256 player-key helper: the small SDK-free crypto/util
 * shared by the signed global ban list (vg_banlist*), the in-game link
 * (g_vg_link*) and the admin views (g_vg_admin).
 *
 * Why an own implementation: qagame otherwise only links a SHA-1
 * (vendor/sha-1, used for G_SHA1). SHA-256(cl_guid) is the key the
 * website and the ban list use, and no new library dependency is
 * allowed for the mod, so this is written fresh from the FIPS 180-4
 * specification. Correctness is pinned by the vectors in
 * tests/vg_banlist/ (NIST SHA-256, RFC 4231 HMAC, run in CI).
 *
 * Deliberately free of SDK headers (q_shared.h): the file is compiled
 * into qagame AND into the standalone unit test, and only uses plain C
 * types. Not performance-critical: it runs a handful of times per
 * client connect (GUID hash) and when a ban list is loaded.
 *
 * C89 (qagame is compiled as C90): no // comments, no stdint.h; a
 * 32-bit unsigned type is selected below.
 */

#ifndef VANGUARD_GAME_VG_HASH_H
#define VANGUARD_GAME_VG_HASH_H

#include <stddef.h>   /* size_t */

/* unsigned int is 32 bits on every platform the mod ships for (Linux,
 * Windows, macOS; ILP32 and LP64/LLP64). The implementation masks with
 * 0xffffffff anyway, so a wider int would still compute correctly. */
typedef unsigned int vg_u32_t;

#define VG_SHA256_BLOCK  64   /* bytes per compression block, HMAC pad width */
#define VG_SHA256_DIGEST 32   /* bytes of output */

/* Streaming state. Callers treat it as opaque. */
typedef struct
{
	vg_u32_t      h[8];       /* chaining value H0..H7                    */
	vg_u32_t      lenLo;      /* total message length in bytes, low word  */
	vg_u32_t      lenHi;      /* high word (messages >= 4 GiB, for form)  */
	unsigned char buf[VG_SHA256_BLOCK]; /* partial block not yet compressed */
	int           bufLen;     /* bytes used in buf                        */
} vg_sha256_t;

void VG_Sha256_Init(vg_sha256_t *s);
void VG_Sha256_Update(vg_sha256_t *s, const void *data, size_t len);
void VG_Sha256_Final(vg_sha256_t *s, unsigned char out[VG_SHA256_DIGEST]);

/* One-shot convenience. */
void VG_Sha256(const void *data, size_t len, unsigned char out[VG_SHA256_DIGEST]);

/* HMAC-SHA-256 over the concatenation of up to three message parts
 * (any part may be NULL with length 0). Three parts avoid building the
 * message in a temporary buffer. Keys longer than one block are hashed
 * first, as RFC 2104 requires. Kept (with its RFC 4231 test vectors)
 * as a general crypto primitive even though the ban list itself does
 * not currently MAC anything. */
void VG_HmacSha256(const unsigned char *key, size_t keyLen,
                   const void *m1, size_t l1,
                   const void *m2, size_t l2,
                   const void *m3, size_t l3,
                   unsigned char out[VG_SHA256_DIGEST]);

/* Compare two byte strings of equal length without an early exit, so
 * the time taken does not reveal how many leading bytes matched (a
 * timing side channel would let a local attacker guess a MAC byte by
 * byte). Returns 1 when equal, 0 otherwise. */
int VG_ConstTimeEqual(const unsigned char *a, const unsigned char *b, size_t len);

/* Lower-case hex encoding: writes 2*len characters plus a terminating
 * NUL into out (which must hold 2*len+1 bytes). */
void VG_HexEncode(const unsigned char *in, size_t len, char *out);

/* Strict hex decoding of exactly 2*outLen characters (upper or lower
 * case). Returns 0 on success, -1 on a wrong length or a non-hex
 * character (out is then unspecified). */
int VG_HexDecode(const char *in, size_t inLen, unsigned char *out, size_t outLen);

/* guid_sha256: SHA-256 of a cl_guid as 64 lower-case hex characters
 * plus NUL (out must hold 65 bytes). This is THE definition of the
 * guid_sha256 value that VanguardMod and the website use as a player key
 * (the ban list and the vg_link serverinfo key): the hash runs over the raw cl_guid bytes
 * exactly as the game stores them in pers.cl_guid (at most 32
 * characters), WITHOUT any normalisation — no case folding, no
 * trimming. Changing that would change every player's key on the
 * website, so it is kept in one place; the ban list and
 * g_vg_link_core.c both call this.
 * Returns 0, or -1 for an empty GUID (bots, broken clients); out is
 * then the empty string. */
int VG_GuidSha256Hex(const char *guid, char out[65]);

/* ------------------------------------------------------------------ */
/* UTC time formatting. Relocated here from a removed legacy    */
/* module because the ban list and the admin views (g_vg_admin) both   */
/* need the same minute-precise UTC string, so a ban's end time reads  */
/* identically everywhere. No time-zone database, no locale, no static */
/* buffer — identical on every platform.                               */
/* ------------------------------------------------------------------ */

/* Format a Unix time as "YYYY-MM-DD HH:MM" (UTC). Writes at most 17
 * bytes; out must hold 17 (size >= 17). Returns 0, or -1 when t is 0 or
 * implausibly large (out is then "-"). */
int VG_FormatUtc(unsigned long t, char *out, size_t size);

/* Same, but rounded UP to the full minute: a ban that ends at 22:30:26
 * is shown as "22:31", so a player who waits until the shown time is
 * never refused once more (rounding down would show a time at which he
 * is still banned). */
int VG_FormatUtcCeil(unsigned long t, char *out, size_t size);

#endif /* VANGUARD_GAME_VG_HASH_H */
