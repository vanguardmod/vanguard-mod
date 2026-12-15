/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * vg_banlist.h — the signed global VanguardMod ban list: parser,
 * verifier and lookup (the SDK-free core).
 *
 * WHAT: every VanguardMod server enforces one list signed by
 * vanguardmod.com and refuses the players on it. The mod itself does
 * not download it: a small fetcher outside the game (the Pterodactyl
 * egg's start script, or vanguard-tools' banlist/fetch-banlist.sh for
 * other hosts) keeps the signed file on disk current;
 * vg_banlist_io.c reads that file and vg_banlist_game.c is the game
 * glue (load at map start, re-check the file every 60 s, refuse at
 * connect, drop listed players). This file only turns bytes into a
 * verified, sorted table, answers "is this guid_sha256 banned right
 * now?" and decides whether a freshly read list may replace the
 * enforced one (VG_Bl_Adopt). It has no game headers and
 * no OS headers, so tests/vg_banlist/run_tests.sh compiles it
 * standalone (as C90 with -pedantic -Werror, like qagame compiles it)
 * and pins it with test vectors, and the offline key tool reuses the
 * base64 helpers.
 *
 * WHY SIGNED AND NOT JUST HTTPS: the mod has no TLS stack (no new
 * library allowed, and a TLS stack in every game server is a large
 * attack surface). An Ed25519 signature over the whole file gives the
 * integrity guarantee end to end — independent of the transport, of
 * mirrors and caches, and of the copy on disk — with ~2 KiB of code
 * from Monocypher (vendor/monocypher/, CC0/BSD-2). Confidentiality is
 * not needed: the list is public by design (see PRIVACY below).
 *
 * TWO-LEVEL KEYS: the ROOT key is generated offline and never touches
 * the website; only its public half is compiled into the mod
 * (vg_banlist_keys.h). The website signs lists with a BANLIST key whose
 * public half travels inside every list, certified by the root key
 * (keycert) with an end date (keynotafter). A leaked website key can
 * therefore be replaced by certifying a new one — no mod release
 * needed — and stops being trusted at its keynotafter at the latest.
 * Replacing the ROOT key needs a release; vg_banlist_keys.h is an array so
 * a successor key can ship next to the old one before the switch.
 *
 * CONTRACT "VGBANLIST 1" (agreed with the website; change neither side
 * alone). Plain ASCII, LF line endings, no CR, nothing else:
 *
 *   VGBANLIST 1
 *   serial <uint64, strictly increasing>
 *   issued <unix seconds>
 *   expires <unix seconds>              (website: issued + 7 days)
 *   keyid <16 lowercase hex = first 8 bytes of SHA-256(keypub raw)>
 *   keypub <base64 of the 32-byte Ed25519 public BANLIST key>
 *   keynotafter <unix seconds>
 *   keycert <base64 of the 64-byte Ed25519 signature by the ROOT key
 *            over "VGBLKEY1|<keyid>|<keypub base64>|<keynotafter>">
 *   count <n>
 *   <64 lowercase hex guid_sha256> <WG-XXXX-XXXX> <G|T> <until, 0 = permanent>
 *   ... (n lines, sorted by hash ascending, no duplicates)
 *   sig <base64 of the 64-byte Ed25519 signature by the BANLIST key
 *        over every byte from the start of the file up to and
 *        including the LF before "sig ">
 *
 * G = global ban (VG_BL_TIER_GLOBAL), T = temporary ban
 * (VG_BL_TIER_TEMP, needs until > 0). An entry whose until has passed
 * simply stops matching. The serial is the website's version counter:
 * it is bumped for EVERY newly signed list (also the daily re-sign
 * that only moves expires). The caller compares serials (rollback
 * protection, VG_Bl_SerialCmp) because only the caller knows the last
 * accepted one.
 *
 * PRIVACY: the list holds only SHA-256 hashes of cl_guid (the same key
 * the deny cache and the website use, VG_GuidSha256Hex) and public ban
 * ids — no names, no IP addresses, no reasons. A server learns nothing
 * about a player that is not on its own server.
 *
 * STRICTNESS: every deviation from the contract (unknown or reordered
 * key, extra blank, CR, leading zero, upper-case hex, non-canonical
 * base64, unsorted or duplicate entries, trailing bytes) rejects the
 * whole file. A strict parser has no "interesting" corner cases for an
 * attacker, and the website is the only producer, so there is no
 * compatibility cost.
 *
 * C89, no allocation except the entry table (malloc, freed by
 * VG_Bl_Free), no locale, no time-zone database.
 */

#ifndef VANGUARD_GAME_VG_BANLIST_H
#define VANGUARD_GAME_VG_BANLIST_H

#include <stddef.h>

/* Ban-id buffer size: "WG-XXXX-XXXX" (12-char website ban-id scheme)
 * plus NUL. Local constant so the ban list depends on no removed
 * anti-cheat module. */
#define VG_BL_BANID_SIZE   13

/* Upper bounds of the contract. 4 MiB holds the 200000 entries (about
 * 94 bytes per line) plus the header; anything bigger is refused before
 * a single byte is parsed, so a hostile or broken server cannot make
 * the game allocate without limit. */
#define VG_BL_MAX_BYTES    (4UL * 1024UL * 1024UL)
#define VG_BL_MAX_ENTRIES  200000UL

/* Clock skew tolerated for "issued": a server whose clock runs a few
 * minutes slow must still accept a list that was just signed. */
#define VG_BL_ISSUED_SKEW  300UL

/* Longest serial: 18446744073709551615 (uint64 max) = 20 digits. Kept
 * as a canonical decimal STRING because C89 has no 64-bit integer type
 * (qagame is compiled as C90 with -pedantic in the tests); canonical
 * (no leading zero) means "longer is bigger, same length compares as
 * text", see VG_Bl_SerialCmp. */
#define VG_BL_SERIAL_SIZE  21

/* Result codes of VG_Bl_Parse. Negative = rejected; the err text says
 * what exactly (one log line by the caller). */
#define VG_BL_OK            0
#define VG_BL_E_SIZE       -1   /* empty or larger than VG_BL_MAX_BYTES      */
#define VG_BL_E_FORMAT     -2   /* anything not exactly the contract         */
#define VG_BL_E_KEYCERT    -3   /* keycert not signed by a trusted root key  */
#define VG_BL_E_KEYEXPIRED -4   /* banlist key past its keynotafter          */
#define VG_BL_E_KEYID      -5   /* keyid does not match keypub               */
#define VG_BL_E_SIG        -6   /* list signature wrong                      */
#define VG_BL_E_FUTURE     -7   /* issued more than VG_BL_ISSUED_SKEW ahead  */
#define VG_BL_E_EXPIRED    -8   /* expires <= now (header fields still set)  */
#define VG_BL_E_NOMEM      -9   /* entry table allocation failed             */

/* Entry tiers as stored (the letters of the file). */
#define VG_BL_TIER_GLOBAL  'G'
#define VG_BL_TIER_TEMP    'T'

typedef struct
{
	unsigned char hash[32];                  /* SHA-256(cl_guid), binary   */
	char          banId[VG_BL_BANID_SIZE];  /* WG-XXXX-XXXX               */
	char          tier;                      /* 'G' or 'T'                 */
	unsigned long until;                     /* Unix seconds, 0 = no end   */
} vg_bl_entry_t;

typedef struct
{
	char          serial[VG_BL_SERIAL_SIZE]; /* "" = no list               */
	unsigned long issued;
	unsigned long expires;
	unsigned long keyNotAfter;
	char          keyId[17];                 /* 16 hex + NUL               */
	unsigned long n;                         /* entries in e               */
	vg_bl_entry_t *e;                        /* sorted by hash, malloc'd   */
} vg_bl_list_t;

/* A compiled-in trusted root public key (vg_banlist_keys.h). */
typedef struct
{
	const char *name;          /* for log lines, e.g. "vg-root-1"         */
	unsigned char pub[32];     /* Ed25519 public key                      */
} vg_bl_rootkey_t;

/* Zero a list (no allocation). Call once before first use. */
void VG_Bl_Init(vg_bl_list_t *l);

/* Release the entry table and zero the list. */
void VG_Bl_Free(vg_bl_list_t *l);

/* Move src into dst (dst's old table is freed, src is left empty). */
void VG_Bl_Move(vg_bl_list_t *dst, vg_bl_list_t *src);

/* Parse and verify buf[0..len) as a "VGBANLIST 1" file, trusting the
 * nRoots keys in roots, at Unix time now. On VG_BL_OK out holds the
 * verified list (out's previous contents are freed). On VG_BL_E_EXPIRED
 * out holds the header fields (serial, issued, expires, keyId) but no
 * entries, so the caller can name the expired list. On every other
 * error out is empty. err (may be NULL) gets one short English line.
 *
 * Check order (contract): strict parse of every line incl. count and
 * sort order; keycert against the roots; keynotafter > now; keyid ==
 * SHA-256(keypub)[0..8]; signature; issued <= now + skew; expires >
 * now. The serial comparison is the caller's (VG_Bl_SerialCmp). */
int VG_Bl_Parse(const char *buf, size_t len, const vg_bl_rootkey_t *roots, int nRoots,
                unsigned long now, vg_bl_list_t *out, char *err, size_t errSize);

/* The live entry for hash at time now, or NULL. NULL also when the
 * list is empty or itself expired (expires <= now): an expired list is
 * never enforced — the website re-signs daily, so a list that old means
 * the server lost contact for a week, and stale bans (lifted or
 * reversed appeals) must not keep players out forever. Binary search
 * (the list is sorted), so a 200000-entry list costs ~18 compares. */
const vg_bl_entry_t *VG_Bl_Find(const vg_bl_list_t *l, const unsigned char hash[32],
                                unsigned long now);

/* 1 if l is loaded and not expired at now (= enforced). */
int VG_Bl_Active(const vg_bl_list_t *l, unsigned long now);

/* Outcomes of VG_Bl_Adopt: may a list just read from disk replace the
 * list the server enforces right now? Everything except INSTALL keeps
 * the enforced list untouched. */
#define VG_BL_ADOPT_INSTALL   0   /* take the new list (enforce it, or - if
                                   * it is expired and nothing is enforced
                                   * anyway - keep its header for status) */
#define VG_BL_ADOPT_INVALID   1   /* the file failed parse / verification  */
#define VG_BL_ADOPT_ROLLBACK  2   /* serial older than one already accepted */
#define VG_BL_ADOPT_STALE     3   /* the file is expired while the enforced
                                   * list is still active                    */

/* The adoption rule for a re-read list, shared by every load path (map
 * start, vg_banlist_refresh, the 60 s on-disk re-check) so they can
 * never disagree. parseRc is VG_Bl_Parse's result for cand, cur the
 * list enforced now (may be empty), accepted the persisted highest
 * serial ("" = none), now the Unix time.
 *
 * WHY THESE RULES: the file on disk is replaced by an outside fetcher
 * while the server runs, so a broken download, a half-copied file, a
 * replayed old list or a stale file must NEVER unban a player who is
 * kept out by a valid list right now:
 *   - a file that does not parse or verify     -> INVALID  (keep cur);
 *   - a serial below accepted OR below cur's    -> ROLLBACK (keep cur);
 *     (cur's serial counts too, so a failed write of banlist.serial
 *     cannot open a rollback window while the server runs);
 *   - an expired file while cur is still active -> STALE    (keep cur
 *     until cur itself expires - expiry still ends enforcement, exactly
 *     as before, just on cur's own date);
 *   - otherwise                                 -> INSTALL.
 * A valid newer list with FEWER entries is installed: that is how a
 * lifted ban or a granted appeal reaches the servers. */
int VG_Bl_Adopt(int parseRc, const vg_bl_list_t *cand, const vg_bl_list_t *cur,
                const char *accepted, unsigned long now);

/* 1 if s is a canonical serial: 1..20 digits, no leading zero (except
 * "0" itself), at most 18446744073709551615. */
int VG_Bl_ValidSerial(const char *s);

/* Compare two canonical serials; "" (no list) is smaller than any
 * serial. Returns <0, 0, >0 like strcmp. */
int VG_Bl_SerialCmp(const char *a, const char *b);

/* Strict standard base64 (RFC 4648, with '=' padding) of exactly
 * outLen bytes: inLen must be 4 * ceil(outLen / 3), padding exact, the
 * unused bits of the last character zero (one canonical spelling per
 * value). Returns 0, or -1. */
int VG_Bl_B64Decode(const char *in, size_t inLen, unsigned char *out, size_t outLen);

/* Standard base64 with padding; out must hold 4 * ceil(len / 3) + 1
 * bytes. */
void VG_Bl_B64Encode(const unsigned char *in, size_t len, char *out);

/* keyid of a public key: first 8 bytes of SHA-256(pub) as 16 lower-
 * case hex characters + NUL. */
void VG_Bl_KeyId(const unsigned char pub[32], char out[17]);

/* The ASCII message the root key signs for a banlist key:
 * "VGBLKEY1|<keyid>|<keypub base64>|<keynotafter>". Returns its length,
 * or 0 when size (>= 128 is always enough) is too small. Shared by the
 * verifier and the offline key tool so the two can never disagree. */
size_t VG_Bl_CertMessage(const char *keyId, const char *keyPubB64, unsigned long notAfter,
                         char *out, size_t size);

#endif /* VANGUARD_GAME_VG_BANLIST_H */
