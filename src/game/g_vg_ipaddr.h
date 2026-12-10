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
 * g_vg_ipaddr.h — client address parsing for IPv4 AND IPv6 (v0.23.0).
 *
 * THE PROBLEM: the engine writes the client's address into the "ip"
 * userinfo key with NET_AdrToString (src/qcommon/net_ip.c): "a.b.c.d:port"
 * for IPv4, "[v6-address]:port" for IPv6 (scope ids such as "%eth0"
 * possible for link-local addresses). The game modules inherited from
 * ETLegacy parse that key with IPv4-only code: GetParsedIP rejected
 * every IPv6 client with "Malformed IP in userinfo" (g_client.c
 * CheckUserinfo), the ban list (g_banIPs / addip) is a 4-byte mask
 * compare that read "[2001:db8::1]:27960" as garbage numbers, the
 * "ip changed" check (CompareIPNoPort) cut the address at the FIRST
 * ':' - inside the brackets - and client_ip was a 16-byte buffer.
 *
 * THE SOLUTION: one small parser that understands every form the
 * engine (and an admin typing "addip") can produce, used by the game
 * glue in g_client.c / g_svcmds.c / g_cmds.c and by the
 * ETTV module (tvgame). IPv4 keeps the old code paths: the glue calls
 * this file only when the text is IPv6 (vg_IP_LooksV6), so IPv4
 * behaviour is byte-identical to before.
 *
 * WHY SDK-FREE (only <string.h>): tests/ipaddr/test_vg_ipaddr.c builds
 * it alone as C90 with -pedantic -Werror (like the admin and duel
 * cores), and tvgame links it too without the qagame headers. No
 * <ctype.h> (locale-dependent), no snprintf (not C90), no malloc.
 */

#ifndef VANGUARD_GAME_G_VG_IPADDR_H
#define VANGUARD_GAME_G_VG_IPADDR_H

#include <stddef.h>   /* size_t */

/* Room for the longest "ip" value the engine can write: "[" + 45
 * chars of IPv6 text (with embedded IPv4) + "%" + interface name (the
 * engine's NET_ADDRSTRMAXLEN is 48 for the whole thing) + "]:65535".
 * 64 covers it with margin; the old MAX_IP4_LENGTH (16) could not even
 * hold "255.255.255.255:65535". */
#define VG_IP_STRLEN       64

/* Longest canonical IPv6 text without port/brackets (RFC 4291:
 * 8 groups of 4 hex digits + 7 colons) + NUL. */
#define VG_IP6_TEXTLEN     40

/* What a string turned out to be. */
#define VG_IP_NONE         0   /* not an address                       */
#define VG_IP_V4           4   /* dotted quad                          */
#define VG_IP_V6           6   /* IPv6                                 */
#define VG_IP_LOCAL        1   /* "localhost" (listen-server client)   */

typedef struct
{
	int family;                 /* VG_IP_*                                */
	unsigned char addr[16];     /* v4: addr[0..3]; v6: all 16 bytes       */
	int port;                   /* -1 when the text had no port           */
	int prefix;                 /* filter prefix length, -1 when none     */
} vg_ipaddr_t;

/*
 * 1 if the text is an IPv6 client/filter address, i.e. it starts with
 * '[' or contains at least two ':'. Why this cheap test exists: the
 * IPv4 paths ("a.b.c.d:port" has exactly one ':') must stay exactly
 * the old upstream code, so the glue asks this first and only then
 * takes the new path.
 */
int vg_IP_LooksV6(const char *s);

/*
 * Parse a CLIENT address as the engine writes it: "localhost",
 * "a.b.c.d", "a.b.c.d:port", "[v6]", "[v6]:port", bare "v6"; a scope id
 * ("%eth0") inside the v6 part is accepted and ignored (it never
 * identifies a different host). Returns the family (VG_IP_*), fills
 * *out (may be NULL). Strict: anything else - stray characters, more
 * than one "::", a group over 4 hex digits, an octet over 255, a port
 * over 65535 - is VG_IP_NONE.
 */
int vg_IP_Parse(const char *s, vg_ipaddr_t *out);

/*
 * Parse an IPv6 FILTER as an admin writes it for addip / g_banIPs:
 * "v6", "v6/len" (len 1..128) or the client form "[v6]:port". Without
 * "/len" the filter covers the /64 the address is in (see
 * VG_IP6_DEFAULT_PREFIX) - except an IPv4-mapped address, which gets
 * /128 (one IPv4 host, see vg_IP_FilterAsV4). Returns 1 and fills *out
 * on success.
 */
#define VG_IP6_DEFAULT_PREFIX 64
int vg_IP_ParseFilter6(const char *s, vg_ipaddr_t *out);

/*
 * 1 if the first `bits` bits of a and net are equal (bits 0..128).
 */
int vg_IP_PrefixMatch(const unsigned char *a, const unsigned char *net, int bits);

/*
 * 1 if both texts name the same host (ports ignored), 0 if not, -1 if
 * either is not an address. Replaces CompareIPNoPort for IPv6, which
 * stops at the first ':' and so compared only "[2001" of an IPv6
 * address.
 */
int vg_IP_SameHost(const char *a, const char *b);

/*
 * Canonical text of a parsed address WITHOUT port and brackets:
 * dotted quad for v4, RFC 5952 for v6 (lower-case hex, no leading
 * zeros, the longest run of two or more zero groups as "::"). With
 * withPrefix and prefix >= 0 "/len" is appended. Always NUL-terminated
 * ("" for VG_IP_NONE, "localhost" for VG_IP_LOCAL).
 */
void vg_IP_Format(const vg_ipaddr_t *a, int withPrefix, char *out, size_t size);

/*
 * IPv4-mapped IPv6 (::ffff:a.b.c.d): 1 and the four IPv4 bytes in v4
 * when a is such an address. Why: an address written that way IS an
 * IPv4 host, so an IPv4 ban must still hit it.
 */
int vg_IP_MappedV4(const vg_ipaddr_t *a, unsigned char *v4);

/*
 * 1 and the four IPv4 bytes in v4 when the parsed FILTER f is one
 * IPv4-mapped host (::ffff:a.b.c.d, prefix 128). Why: G_FilterPacket
 * matches a mapped client against the IPv4 filters, so such a ban
 * (addip ::ffff:192.0.2.1, or "ref ban" of a mapped client) must be
 * stored as the IPv4 /32 filter, not as an IPv6 prefix that would
 * never be compared with that client. vg_IP_ParseFilter6 gives a
 * mapped address /128 by default (not the /64 of other addresses) and
 * refuses /96../127 for it.
 */
int vg_IP_FilterAsV4(const vg_ipaddr_t *f, unsigned char *v4);

#endif /* VANGUARD_GAME_G_VG_IPADDR_H */
