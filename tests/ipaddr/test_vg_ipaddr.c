/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_ipaddr.c — pins the SDK-free client address parser
 * (src/game/g_vg_ipaddr.c, v0.23.0 IPv6 clients). Why each rule
 * exists: g_vg_ipaddr.h. Only documentation ranges are used
 * (192.0.2.0/24, 198.51.100.0/24, 2001:db8::/32) plus loopback.
 */

#include <stdio.h>
#include <string.h>

#include "g_vg_ipaddr.h"

static int s_pass, s_fail;

static void check(int ok, const char *what)
{
	if (ok)
	{
		s_pass++;
		printf("ok   %s\n", what);
	}
	else
	{
		s_fail++;
		printf("FAIL %s\n", what);
	}
}

/* parse + format round trip: the canonical text of s without port */
static const char *canon(const char *s)
{
	static char buf[VG_IP_STRLEN];
	vg_ipaddr_t a;

	vg_IP_Parse(s, &a);
	vg_IP_Format(&a, 0, buf, sizeof(buf));
	return buf;
}

static const char *canonFilter(const char *s)
{
	static char buf[VG_IP_STRLEN];
	vg_ipaddr_t a;

	if (!vg_IP_ParseFilter6(s, &a))
	{
		return "(bad)";
	}
	vg_IP_Format(&a, 1, buf, sizeof(buf));
	return buf;
}

static void test_ipv4(void)
{
	vg_ipaddr_t a;

	/* the IPv4 forms the engine writes must keep working */
	check(vg_IP_Parse("192.0.2.10:27960", &a) == VG_IP_V4 && a.port == 27960, "v4 with port");
	check(a.addr[0] == 192 && a.addr[1] == 0 && a.addr[2] == 2 && a.addr[3] == 10, "v4 bytes");
	check(vg_IP_Parse("192.0.2.10", &a) == VG_IP_V4 && a.port == -1, "v4 without port");
	check(vg_IP_Parse("255.255.255.255:65535", &a) == VG_IP_V4, "v4 max");
	check(vg_IP_Parse("256.0.0.1:1", NULL) == VG_IP_NONE, "v4 octet > 255");
	check(vg_IP_Parse("192.0.2.10:65536", NULL) == VG_IP_NONE, "v4 port > 65535");
	check(vg_IP_Parse("192.0.2:27960", NULL) == VG_IP_NONE, "v4 three octets");
	check(vg_IP_Parse("192.0.2.10:", NULL) == VG_IP_NONE, "v4 empty port");
	check(vg_IP_Parse("192.0.2.10x", NULL) == VG_IP_NONE, "v4 trailing junk");
	check(vg_IP_Parse("localhost", &a) == VG_IP_LOCAL, "localhost");
	check(vg_IP_Parse("", NULL) == VG_IP_NONE && vg_IP_Parse(NULL, NULL) == VG_IP_NONE, "empty/NULL");
	check(!vg_IP_LooksV6("192.0.2.10:27960") && !vg_IP_LooksV6("localhost"), "v4 is not routed to the v6 path");
	check(!strcmp(canon("192.0.2.10:27960"), "192.0.2.10"), "v4 canonical without port");
}

static void test_ipv6(void)
{
	vg_ipaddr_t a;

	/* the engine's NET_AdrToString form */
	check(vg_IP_Parse("[::1]:27960", &a) == VG_IP_V6 && a.port == 27960, "[::1]:port");
	check(a.addr[15] == 1 && a.addr[0] == 0, "::1 bytes");
	check(vg_IP_Parse("[2001:db8::1]:28010", &a) == VG_IP_V6, "[2001:db8::1]:port");
	check(a.addr[0] == 0x20 && a.addr[1] == 0x01 && a.addr[2] == 0x0d && a.addr[3] == 0xb8 && a.addr[15] == 1, "2001:db8::1 bytes");
	check(vg_IP_Parse("[2001:db8::1]", &a) == VG_IP_V6 && a.port == -1, "brackets without port");
	check(vg_IP_Parse("2001:db8::1", &a) == VG_IP_V6 && a.port == -1, "bare v6");
	check(vg_IP_Parse("[fe80::1%eth0]:27960", &a) == VG_IP_V6 && a.addr[0] == 0xfe, "scope id accepted");
	check(vg_IP_Parse("[fe80::1%]:27960", NULL) == VG_IP_NONE, "empty scope rejected");
	check(vg_IP_Parse("[fe80::1%e\\x]:1", NULL) == VG_IP_NONE, "odd scope characters rejected");
	check(vg_IP_Parse("[2001:0db8:0000:0000:0000:0000:0000:0001]:1", NULL) == VG_IP_V6, "full form");
	check(vg_IP_Parse("[::ffff:192.0.2.1]:1", &a) == VG_IP_V6, "embedded v4");
	check(a.addr[10] == 0xff && a.addr[12] == 192 && a.addr[15] == 1, "embedded v4 bytes");
	check(vg_IP_Parse("[::]:1", &a) == VG_IP_V6, "unspecified ::");
	check(vg_IP_Parse("[1::]:1", NULL) == VG_IP_V6, "trailing ::");
	check(vg_IP_LooksV6("[::1]:27960") && vg_IP_LooksV6("2001:db8::1"), "LooksV6");

	/* strictness: what the old code silently misread */
	check(vg_IP_Parse("[2001:db8::1::2]:1", NULL) == VG_IP_NONE, "two :: rejected");
	check(vg_IP_Parse("[2001:db8:12345::1]:1", NULL) == VG_IP_NONE, "5-digit group rejected");
	check(vg_IP_Parse("[1:2:3:4:5:6:7:8:9]:1", NULL) == VG_IP_NONE, "nine groups rejected");
	check(vg_IP_Parse("[1:2:3:4:5:6:7]:1", NULL) == VG_IP_NONE, "seven groups without :: rejected");
	check(vg_IP_Parse("[1:2:3:4:5:6:7:8::]:1", NULL) == VG_IP_NONE, ":: standing for nothing rejected");
	check(vg_IP_Parse("[:1::2]:1", NULL) == VG_IP_NONE, "single leading colon rejected");
	check(vg_IP_Parse("[1::2:]:1", NULL) == VG_IP_NONE, "single trailing colon rejected");
	check(vg_IP_Parse("[2001:db8::g]:1", NULL) == VG_IP_NONE, "non-hex rejected");
	check(vg_IP_Parse("[2001:db8::1:1", NULL) == VG_IP_NONE, "missing ] rejected");
	check(vg_IP_Parse("[2001:db8::1]x", NULL) == VG_IP_NONE, "junk after ] rejected");
	check(vg_IP_Parse("[2001:db8::1]:70000", NULL) == VG_IP_NONE, "v6 port > 65535 rejected");
	check(vg_IP_Parse("[::ffff:192.0.2.256]:1", NULL) == VG_IP_NONE, "bad embedded v4 rejected");
	check(vg_IP_Parse("[1:2:3:4:5:6:7:192.0.2.1]:1", NULL) == VG_IP_NONE, "embedded v4 too late rejected");
	check(vg_IP_Parse("[:::]:1", NULL) == VG_IP_NONE, "::: rejected");
	/* embedded dotted quad: no leading zeros (RFC 4291 / inet_pton),
	 * while plain IPv4 keeps upstream's leniency */
	check(vg_IP_Parse("[::ffff:01.2.3.4]:1", NULL) == VG_IP_NONE, "embedded v4 leading zero rejected");
	check(vg_IP_Parse("[::ffff:1.2.3.004]:1", NULL) == VG_IP_NONE, "embedded v4 leading zeros (last octet) rejected");
	check(vg_IP_Parse("[::ffff:0.2.3.4]:1", NULL) == VG_IP_V6, "embedded v4 single 0 accepted");
	check(vg_IP_Parse("[::ffff:10.0.0.100]:1", NULL) == VG_IP_V6, "embedded v4 inner zeros accepted");
	check(vg_IP_Parse("192.0.2.010:27960", NULL) == VG_IP_V4, "plain v4 leading zero still accepted (upstream)");
	check(vg_IP_Parse("[]:1", NULL) == VG_IP_NONE, "empty brackets rejected");

	/* RFC 5952 canonical text */
	check(!strcmp(canon("[2001:0DB8:0000:0000:0000:0000:0000:0001]:1"), "2001:db8::1"), "canonical compress + lower case");
	check(!strcmp(canon("[::1]:1"), "::1"), "canonical ::1");
	check(!strcmp(canon("[::]:1"), "::"), "canonical ::");
	check(!strcmp(canon("[2001:db8:0:1:1:1:1:1]:1"), "2001:db8:0:1:1:1:1:1"), "single zero group not compressed");
	check(!strcmp(canon("[2001:0:0:1:0:0:0:1]:1"), "2001:0:0:1::1"), "longest run wins");
	check(!strcmp(canon("[2001:db8:0:0:1:0:0:1]:1"), "2001:db8::1:0:0:1"), "first run wins a tie");
	check(!strcmp(canon("[1::]:1"), "1::"), "canonical trailing ::");
}

static void test_samehost(void)
{
	/* the "client changed its ip" check (ClientUserinfoChanged) */
	check(vg_IP_SameHost("[2001:db8::1]:27960", "[2001:db8::1]:27961") == 1, "v6 same host, other port");
	check(vg_IP_SameHost("[2001:db8::1]:27960", "[2001:0db8:0::1]:27960") == 1, "v6 same host, other spelling");
	check(vg_IP_SameHost("[2001:db8::1]:27960", "[2001:db8::2]:27960") == 0, "v6 other host");
	check(vg_IP_SameHost("[2001:db8::1]:1", "192.0.2.1:1") == 0, "v6 vs v4");
	check(vg_IP_SameHost("192.0.2.1:1", "192.0.2.1:2") == 1, "v4 same host");
	check(vg_IP_SameHost("[2001:db8::1]:1", "[2001") == -1, "truncated text is not an address");
	check(vg_IP_SameHost("localhost", "localhost") == 1, "localhost");
}

static void test_filters(void)
{
	vg_ipaddr_t f, c;
	unsigned char v4[4];

	/* admin forms; no "/len" = the /64 (one end-user network) */
	check(!strcmp(canonFilter("2001:db8:1:2:3:4:5:6"), "2001:db8:1:2::/64"), "bare address -> its /64");
	check(!strcmp(canonFilter("2001:db8:1:2:3:4:5:6/128"), "2001:db8:1:2:3:4:5:6/128"), "explicit /128");
	check(!strcmp(canonFilter("2001:db8::/32"), "2001:db8::/32"), "/32");
	check(!strcmp(canonFilter("2001:db8:ffff::/33"), "2001:db8:8000::/33"), "host bits cleared on odd prefix");
	check(!strcmp(canonFilter("[2001:db8:1:2::99]:27960"), "2001:db8:1:2::/64"), "client form (kick ban) -> /64");
	check(!strcmp(canonFilter("2001:db8::/0"), "(bad)"), "/0 rejected (would ban everybody)");
	check(!strcmp(canonFilter("2001:db8::/129"), "(bad)"), "/129 rejected");
	check(!strcmp(canonFilter("2001:db8::/"), "(bad)"), "empty prefix rejected");
	check(!strcmp(canonFilter("[2001:db8::1]:1/64"), "(bad)"), "client form + prefix rejected");
	check(!strcmp(canonFilter("192.0.2.1"), "(bad)"), "v4 is not a v6 filter");

	/* matching */
	vg_IP_ParseFilter6("2001:db8:1:2::/64", &f);
	vg_IP_Parse("[2001:db8:1:2:aaaa::7]:27960", &c);
	check(vg_IP_PrefixMatch(c.addr, f.addr, f.prefix), "host inside /64 matches");
	vg_IP_Parse("[2001:db8:1:3::7]:27960", &c);
	check(!vg_IP_PrefixMatch(c.addr, f.addr, f.prefix), "neighbour /64 does not match");
	vg_IP_ParseFilter6("2001:db8:8000::/33", &f);
	vg_IP_Parse("[2001:db8:ffff::1]:1", &c);
	check(vg_IP_PrefixMatch(c.addr, f.addr, f.prefix), "odd prefix match");
	vg_IP_Parse("[2001:db8:7fff::1]:1", &c);
	check(!vg_IP_PrefixMatch(c.addr, f.addr, f.prefix), "odd prefix mismatch");
	check(vg_IP_PrefixMatch(c.addr, f.addr, 0) && !vg_IP_PrefixMatch(c.addr, f.addr, 129), "prefix bounds");

	/* IPv4-mapped FILTERS: one IPv4 host (/128 -> IPv4 /32), never
	 * the ::/64 that would miss the mapped client and cover ::1 */
	check(!strcmp(canonFilter("::ffff:192.0.2.7"), "::ffff:c000:207/128"), "mapped filter defaults to /128");
	check(!strcmp(canonFilter("[::ffff:192.0.2.7]:27960"), "::ffff:c000:207/128"), "mapped client form (ref ban) -> /128");
	check(!strcmp(canonFilter("::ffff:192.0.2.7/128"), "::ffff:c000:207/128"), "mapped explicit /128");
	check(!strcmp(canonFilter("::ffff:192.0.2.0/120"), "(bad)"), "mapped /96../127 refused");
	check(!strcmp(canonFilter("::ffff:192.0.2.7/64"), "::/64"), "mapped text with a real v6 prefix stays v6");
	vg_IP_ParseFilter6("[::ffff:192.0.2.7]:27960", &f);
	check(vg_IP_FilterAsV4(&f, v4) && v4[0] == 192 && v4[1] == 0 && v4[2] == 2 && v4[3] == 7, "mapped filter stored as IPv4 /32");
	vg_IP_ParseFilter6("::ffff:192.0.2.7/64", &f);
	check(!vg_IP_FilterAsV4(&f, v4), "v6 prefix is not an IPv4 filter");
	vg_IP_ParseFilter6("2001:db8::1/128", &f);
	check(!vg_IP_FilterAsV4(&f, v4), "plain /128 is not an IPv4 filter");
	vg_IP_ParseFilter6("[::1]:27960", &f);
	check(f.prefix == 64 && !vg_IP_FilterAsV4(&f, v4), "::1 keeps the /64 default");

	/* IPv4-mapped */
	vg_IP_Parse("[::ffff:192.0.2.7]:1", &c);
	check(vg_IP_MappedV4(&c, v4) && v4[0] == 192 && v4[3] == 7, "mapped v4 detected");
	vg_IP_Parse("[2001:db8::1]:1", &c);
	check(!vg_IP_MappedV4(&c, v4), "plain v6 is not mapped");
}

static void test_bounds(void)
{
	char        small[6];
	vg_ipaddr_t a;
	char        longv[80];

	vg_IP_Parse("[2001:db8::1]:1", &a);
	vg_IP_Format(&a, 0, small, sizeof(small));
	check(strlen(small) == 5, "format truncates, stays terminated");
	memset(longv, 'a', sizeof(longv) - 1);
	longv[sizeof(longv) - 1] = '\0';
	check(vg_IP_Parse(longv, NULL) == VG_IP_NONE, "over-long text rejected");
	/* longest engine form: IPv4-mapped text + scope + port */
	check(vg_IP_Parse("[0000:0000:0000:0000:0000:ffff:198.51.100.200%abcdef]:65535", NULL) == VG_IP_V6,
	      "longest engine form fits VG_IP_STRLEN");
}

int main(void)
{
	test_ipv4();
	test_ipv6();
	test_samehost();
	test_filters();
	test_bounds();
	printf("%d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
