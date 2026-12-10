/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * g_vg_link_core.h — the SDK-free part of `/vg_link CODE`: code
 * normalisation, the two hashes and the table of pending link requests
 * that is published as the serverinfo key `vg_link`.
 *
 * Why split from g_vg_link.c: the contract with the website (below) is
 * shared with a second code base (the vanguardmod.com getstatus
 * poller). Keeping this part free of SDK headers lets
 * tests/vg_link/test_vg_link.c compile it standalone and pin it with
 * fixed SHA-256 vectors in CI, the same way tests/vg_banlist/ pins the
 * VanguardMod crypto. g_vg_link.c is only the game glue (command, cvars,
 * serverinfo, frame tick).
 *
 * CONTRACT (serverinfo key `vg_link`, agreed with the website; do not
 * change one side without the other):
 *
 *   value  = 1..4 entries joined by ',' (the website accepts up to
 *            4); this mod publishes at most VG_LINK_MAX_ENTRIES = 3,
 *            see below
 *   entry  = <c>.<g>
 *   c      = first 16 lower-case hex chars of
 *            SHA-256("VGLINK:" + N), N = the normalised code
 *   N      = the code upper-cased, '-' and ' ' removed, Crockford
 *            look-alikes mapped (I and L -> 1, O -> 0); must then be
 *            exactly 8 characters of 0123456789ABCDEFGHJKMNPQRSTVWXYZ
 *   g      = guid_sha256 of the player, 64 lower-case hex chars,
 *            computed by VG_GuidSha256Hex (vg_hash.c), the
 *            same function the VanguardMod bridge uses
 *   life   = an entry is removed VG_LINK_LIFETIME_MS after it was made;
 *            one entry per player (same g replaces), the oldest entry
 *            is dropped when all slots are in use
 *
 * Why 3 and not 4 entries: an ET cvar value is meant to stay below
 * MAX_CVAR_VALUE_STRING (256, i.e. 255 usable characters). The mod
 * itself never mirrors vg_link into a vmCvar_t, but the engine's
 * Cvar_Update would ERR_DROP for any module (a Lua script, an admin
 * tool, a future change) that does, and other tools may assume the
 * limit. 3 entries are 3 * 81 + 2 = 245 characters and stay safely
 * inside it; 4 would be 327. Agreed with the website side.
 *
 * Why only hashes: serverinfo is public (anyone can send getstatus).
 * The website shows the plaintext code only to the logged-in account
 * owner and stores its hash; publishing c lets it match the request
 * without the code ever being readable by others. A 16-hex prefix
 * (64 bits) is plenty to match among a handful of open codes. g is the
 * same pseudonymous key the website already uses for VanguardMod, so the
 * raw cl_guid never leaves the server either.
 *
 * C89, plain C types only (compiled into qagame and into the test).
 */

/*
 * CONTRACT (serverinfo key `vg_ln`, VanguardMod v0.24.0, agreed with the
 * website; OPTIONAL companion of `vg_link`, "link name"):
 *
 *   value  = one piece per `vg_link` entry, in the SAME order, joined by
 *            ','; the key is absent ("") when no piece has a value
 *   piece  = h, or empty when the request has no name
 *   h      = first 8 lower-case hex chars of SHA-256("VGNAME:" + N),
 *            N = the player's name exactly as this server prints it in
 *            its getstatus player lines: the userinfo "name", cut to 35
 *            bytes like the engine's client_t.name (MAX_NAME_LENGTH 36),
 *            raw - colour codes and all bytes kept
 *
 * Why: the website created a linked player as "Unnamed player" until the
 * first match was ingested. With h it finds the player's line in the
 * same getstatus answer (`<score> <ping> "<name>"`) and uses that name.
 *
 * Why a hash reference and not the name itself: space. ET's serverinfo
 * is one 1024-byte info string (MAX_INFO_STRING) and a normal VanguardMod
 * server already uses ~880 bytes of it before any link request (measured
 * on a 12-slot test server: 975 bytes with one vg_link entry). The name
 * itself (up to 35 raw bytes, plus an encoding that survives an info
 * string) would almost never fit; h costs 8 characters per entry, the
 * whole key "\vg_ln\<h>" 15 bytes for one request. The name is already
 * in getstatus anyway - only the link between request and player line
 * was missing.
 * Trade-off: the player must still be connected when the website polls
 * (once a minute; the account page tells the player to wait for it).
 * If not, or if the name changed in between, the website simply keeps
 * the placeholder - h only ever picks a name, it never decides a link.
 *
 * Why a SEPARATE key: backward compatibility in both directions. Older
 * websites parse `vg_link` strictly (`<16 hex>.<64 hex>`) and would drop
 * an entry with an extra field, but ignore an unknown key; and a website
 * that knows `vg_ln` treats it as optional, so older mods keep linking.
 * Best-effort on this side as well: when serverinfo has no room for
 * `vg_ln`, `vg_link` is published without it (the link itself must never
 * fail because of a display name).
 */

#ifndef VANGUARD_GAME_G_VG_LINK_CORE_H
#define VANGUARD_GAME_G_VG_LINK_CORE_H

#define VG_LINK_CODE_LEN     8        /* normalised code length          */
#define VG_LINK_C_LEN        16       /* hex chars of the code hash      */
#define VG_LINK_G_LEN        64       /* hex chars of guid_sha256        */
#define VG_LINK_MAX_ENTRIES  3        /* entries published (contract: <=4) */
#define VG_LINK_LIFETIME_MS  120000   /* entry life time: 120 s          */

/* vg_ln (contract above). 35 = MAX_NAME_LENGTH - 1 of q_shared.h (not
 * included: SDK-free): the bytes of the userinfo name the engine keeps in
 * client_t.name and prints in getstatus. */
#define VG_LINK_H_LEN        8        /* hex chars of the name hash h    */
#define VG_LINK_NAME_BYTES   35       /* name bytes hashed (engine cut)  */
/* 3 * 8 + 2 commas = 26 chars + NUL. */
#define VG_LINK_LN_MAX       (VG_LINK_MAX_ENTRIES * (VG_LINK_H_LEN + 1))

/* One entry: "<16 hex>.<64 hex>" = 81 chars. The full value with three
 * entries and two commas is 3 * 81 + 2 = 245 chars, plus NUL: below
 * MAX_CVAR_VALUE_STRING (256). */
#define VG_LINK_ENTRY_LEN    (VG_LINK_C_LEN + 1 + VG_LINK_G_LEN)
#define VG_LINK_VALUE_MAX    (VG_LINK_MAX_ENTRIES * (VG_LINK_ENTRY_LEN + 1))

/* One pending link request. Times are in the caller's millisecond
 * clock (level.time in the game). */
typedef struct
{
	char c[VG_LINK_C_LEN + 1];   /* code hash prefix, lower-case hex        */
	char g[VG_LINK_G_LEN + 1];   /* guid_sha256, lower-case hex             */
	/* Name hash h for vg_ln, "" = none. Not part of the identity: a new
	 * request of the same g replaces the entry whatever the name. */
	char h[VG_LINK_H_LEN + 1];
	int  created;                /* when it was added (decides "oldest")    */
	int  expires;                /* removed once now >= expires             */
} vg_link_entry_t;

/* The pending requests, oldest first (index 0 is dropped first). */
typedef struct
{
	vg_link_entry_t e[VG_LINK_MAX_ENTRIES];
	int             n;           /* entries in use, 0..VG_LINK_MAX_ENTRIES  */
} vg_link_table_t;

/**
 * @brief Normalise a link code as the contract says (see above).
 * @param in  what the player typed (may contain '-', blanks, any case)
 * @param out receives the 8 normalised characters plus NUL
 * @return 0 when the result is a valid code, -1 otherwise (out is then
 *         unspecified). Never reads more than a bounded amount of input:
 *         anything that is not 8 code characters is rejected early.
 */
int vg_Link_NormalizeCode(const char *in, char out[VG_LINK_CODE_LEN + 1]);

/**
 * @brief c = first 16 hex chars of SHA-256("VGLINK:" + norm).
 * @param norm a code already passed through vg_Link_NormalizeCode
 * @param out  receives 16 lower-case hex chars plus NUL
 */
void vg_Link_CodeHash(const char *norm, char out[VG_LINK_C_LEN + 1]);

/**
 * @brief Whether a cl_guid can be linked: exactly 32 hex digits (the
 *        format the engine's own g_guidCheck enforces, either case).
 *        Rejects the empty GUID of bots and the placeholders "unknown"
 *        and "NO_GUID" of old 2.60b clients, which are not unique.
 * @return 1 when valid, 0 otherwise
 */
int vg_Link_GuidValid(const char *guid);

/**
 * @brief g = guid_sha256 of a cl_guid. A thin wrapper around
 *        VG_GuidSha256Hex (vg_hash.c) so the value is
 *        guaranteed identical to the one VanguardMod reports.
 * @return 0, or -1 for an empty GUID (out is then "")
 */
int vg_Link_GuidHash(const char *guid, char out[VG_LINK_G_LEN + 1]);

/** @brief Empty the table. */
void vg_Link_TableClear(vg_link_table_t *t);

/**
 * @brief Add a request. An existing entry with the same g is removed
 *        first (one entry per player: a new /vg_link replaces the old
 *        code); when the table is still full the oldest entry is
 *        dropped. The new entry expires at now + lifetimeMs.
 * @param h the name hash for vg_ln (vg_Link_NameHash), or NULL / "" for
 *        none; anything but 8 lower-case hex is stored as none
 */
void vg_Link_TableAdd(vg_link_table_t *t, const char *c, const char *g, const char *h, int now, int lifetimeMs);

/**
 * @brief h = first 8 hex chars of SHA-256("VGNAME:" + N), N = name cut
 *        to VG_LINK_NAME_BYTES bytes (the engine's client_t.name).
 * @param name the raw userinfo name (colour codes kept)
 * @param out  receives 8 lower-case hex chars plus NUL, or "" for an
 *             empty/NULL name (nothing to find in getstatus)
 */
void vg_Link_NameHash(const char *name, char out[VG_LINK_H_LEN + 1]);

/**
 * @brief Write the vg_ln value: one piece per entry in table order (h or
 *        empty), joined by ','; "" when no entry has an h.
 * @param size size of out; VG_LINK_LN_MAX always suffices
 * @return length written, or -1 when out is too small (out is then "")
 */
int vg_Link_TableFormatNames(const vg_link_table_t *t, char *out, int size);

/**
 * @brief Re-adopt a published vg_ln value after a map change; call AFTER
 *        vg_Link_TableParse. Positional: only when the value has exactly
 *        one piece per table entry (else nothing is adopted - a value
 *        that does not line up could pin a name on the wrong request).
 *        Pieces that are not 8 lower-case hex leave the entry nameless.
 * @return number of hashes adopted
 */
int vg_Link_TableParseNames(vg_link_table_t *t, const char *value);

/**
 * @brief Remove every entry with now >= expires.
 * @return number of entries removed (the caller republishes when > 0)
 */
int vg_Link_TableExpire(vg_link_table_t *t, int now);

/**
 * @brief Write the serverinfo value ("c.g,c.g,...", "" when empty).
 * @param size size of out; VG_LINK_VALUE_MAX always suffices
 * @return length written, or -1 when out is too small (out is then "")
 */
int vg_Link_TableFormat(const vg_link_table_t *t, char *out, int size);

/**
 * @brief Re-adopt a published value (after a map change the game module
 *        is reloaded, but the serverinfo cvar keeps its value). Well-
 *        formed entries are added with a fresh lifetime starting at now;
 *        malformed ones are skipped.
 * @return number of entries adopted
 */
int vg_Link_TableParse(vg_link_table_t *t, const char *value, int now, int lifetimeMs);

/* ---- games.log player line (stats shippers, VanguardMod v0.15.0) ----
 *
 * Contract (docs/VG_FUN_MODE.md "Player GUID hashes in games.log",
 * parsed by the server-tools stats-shipper):
 *
 *   VG_Player: client=<n> guid=<64 lower-hex|bot|-> team=<axis|allies|spectator>
 *
 * Why: until now games.log carried a GUID hash only inside the dog-tag
 * stats block (fun mode with vg_fun_dogtags 1), so a stats shipper could
 * not tie cup matches or other fun matches to the players.guid of the
 * website. The value is the same guid_sha256 /vg_link, VanguardMod and the
 * dog-tag block report - never the raw cl_guid, never an IP. Written at
 * ClientBegin (map start, team change, late join) and once per client
 * at the start of the intermission (a full roster even when the shipper
 * started mid-map). */

/* Longest line: "client=" + 2 digits + " guid=" + 64 + " team=" +
 * "spectator" = 7 + 2 + 6 + 64 + 6 + 9 = 94 chars; 128 leaves slack. */
#define VG_LINK_PLAYERLINE_MAX 128

/**
 * @brief The guid field of a VG_Player line: "bot" for a bot, the
 *        guid_sha256 for a valid cl_guid (vg_Link_GuidValid), else "-".
 * @param out receives the field; VG_LINK_G_LEN + 1 always suffices
 */
void vg_Link_PlayerGuidField(int isBot, const char *clGuid, char out[VG_LINK_G_LEN + 1]);

/**
 * @brief Format the VG_Player line WITHOUT the "VG_Player: " tag and the
 *        newline (the caller adds both via G_LogPrintf). Anything that
 *        does not fit the contract is replaced, never passed through:
 *        a guid that is not 64 lower-hex/"bot"/"-" becomes "-", a team
 *        other than axis/allies becomes "spectator", a client number
 *        outside 0..63 makes the line empty.
 * @return length written, or -1 when nothing was written (out is "")
 */
int vg_Link_FormatPlayerLine(char *out, int size, int clientNum, const char *guid, const char *team);

/* ---- games.log match result line (stats shippers) ----
 *
 *   VG_Match: winner=<axis|allies|draw>
 *
 * Written once at the start of the intermission, right after the
 * VG_Player roster. Why: games.log names the winner only for some exits
 * (LMS, surrender); an objective map that ends with "Timelimit hit." or
 * "Wolf EndRound." leaves it to CS_MULTI_MAPWINNER, which a log reader
 * cannot see. Without it the website's "wins" stay 0. */

/**
 * @brief Name of a CS_MULTI_MAPWINNER "w" value: 0 = "axis",
 *        1 = "allies", anything else (-1 = no winner set) = "draw".
 */
const char *vg_Link_WinnerName(int w);

#endif /* VANGUARD_GAME_G_VG_LINK_CORE_H */
