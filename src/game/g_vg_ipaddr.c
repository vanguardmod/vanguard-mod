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
 * g_vg_ipaddr.c — client address parsing for IPv4 and IPv6. Why it
 * exists and who calls it: see g_vg_ipaddr.h. Pinned by
 * tests/ipaddr/test_vg_ipaddr.c.
 *
 * Every parser here is STRICT on purpose: the text comes from the
 * engine (trusted format) or from an admin (addip, g_banIPs), and a
 * lenient parser is exactly what made the old IPv4 code read an IPv6
 * address as four random bytes. Anything unexpected is "not an
 * address" and the caller rejects or ignores it.
 */

#include <string.h>

#include "g_vg_ipaddr.h"

/* Hex value of one character, -1 if it is no hex digit. ASCII only
 * (no <ctype.h>: its answer depends on the C locale). */
static int vg_ip_hex(char c)
{
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	if (c >= 'a' && c <= 'f')
	{
		return c - 'a' + 10;
	}
	if (c >= 'A' && c <= 'F')
	{
		return c - 'A' + 10;
	}
	return -1;
}

/* Strict dotted quad in s[0..len): exactly four decimal octets of one
 * to three digits, each <= 255. Why no sscanf: it would accept "+1",
 * spaces and trailing junk.
 * noLeadingZero: reject a multi-digit octet that starts with '0'
 * ("01"). Used for the dotted quad EMBEDDED in IPv6 text
 * ("::ffff:01.2.3.4"), where RFC 4291 / inet_pton refuse it (a leading
 * zero reads as octal in some parsers, so the text is ambiguous). The
 * plain IPv4 path passes 0 and keeps accepting what the engine and the
 * old upstream sscanf accepted. */
static int vg_ip_parse4(const char *s, size_t len, unsigned char *out, int noLeadingZero)
{
	size_t i = 0;
	int    octet;

	for (octet = 0; octet < 4; octet++)
	{
		unsigned v      = 0;
		int      digits = 0;

		while (i < len && s[i] >= '0' && s[i] <= '9')
		{
			v = v * 10 + (unsigned)(s[i] - '0');
			digits++;
			i++;
			if (digits > 3)
			{
				return 0;
			}
		}
		if (digits == 0 || v > 255)
		{
			return 0;
		}
		if (noLeadingZero && digits > 1 && s[i - (size_t)digits] == '0')
		{
			return 0;
		}
		out[octet] = (unsigned char)v;
		if (octet < 3)
		{
			if (i >= len || s[i] != '.')
			{
				return 0;
			}
			i++;
		}
	}
	return i == len;
}

/* Strict IPv6 text (RFC 4291 section 2.2) in s[0..len), no brackets,
 * no scope, no prefix: up to eight groups of one to four hex digits,
 * at most one "::", optionally an embedded dotted quad as the last 32
 * bits ("::ffff:192.0.2.1"). */
static int vg_ip_parse6(const char *s, size_t len, unsigned char *out)
{
	unsigned words[8];
	int      n   = 0;      /* groups read                               */
	int      dbl = -1;     /* group index where "::" stands, -1 = none  */
	size_t   i   = 0;
	int      k;

	if (len < 2)
	{
		return 0;           /* the shortest IPv6 text is "::" */
	}
	if (s[0] == ':')
	{
		if (s[1] != ':')
		{
			return 0;       /* a single leading ':' is never valid */
		}
		dbl = 0;
		i   = 2;
	}

	while (i < len)
	{
		size_t   start  = i;
		unsigned v      = 0;
		int      digits = 0;

		while (i < len && vg_ip_hex(s[i]) >= 0)
		{
			v = v * 16 + (unsigned)vg_ip_hex(s[i]);
			digits++;
			i++;
			if (digits > 4)
			{
				break;      /* maybe the start of a dotted quad; checked below */
			}
		}
		if (i < len && s[i] == '.')
		{
			/* Embedded IPv4: it must be the last thing and fill the
			 * last two groups. */
			unsigned char q[4];

			if (n > 6 || !vg_ip_parse4(s + start, len - start, q, 1))
			{
				return 0;
			}
			words[n++] = ((unsigned)q[0] << 8) | q[1];
			words[n++] = ((unsigned)q[2] << 8) | q[3];
			i          = len;
			break;
		}
		if (digits == 0 || digits > 4 || n >= 8)
		{
			return 0;
		}
		words[n++] = v;
		if (i == len)
		{
			break;
		}
		if (s[i] != ':')
		{
			return 0;
		}
		i++;
		if (i < len && s[i] == ':')
		{
			if (dbl >= 0)
			{
				return 0;   /* a second "::" makes the text ambiguous */
			}
			dbl = n;
			i++;
		}
		else if (i == len)
		{
			return 0;       /* trailing single ':' */
		}
	}

	if (dbl < 0 ? n != 8 : n > 7)
	{
		return 0;           /* too few groups without "::", or "::" standing for nothing */
	}

	/* Expand: groups before "::" at the front, the rest at the back,
	 * zeros in between. */
	memset(out, 0, 16);
	if (dbl < 0)
	{
		dbl = n;
	}
	for (k = 0; k < dbl; k++)
	{
		out[k * 2]     = (unsigned char)(words[k] >> 8);
		out[k * 2 + 1] = (unsigned char)(words[k] & 0xff);
	}
	for (k = dbl; k < n; k++)
	{
		int pos = 8 - (n - k);

		out[pos * 2]     = (unsigned char)(words[k] >> 8);
		out[pos * 2 + 1] = (unsigned char)(words[k] & 0xff);
	}
	return 1;
}

/* Decimal port in s[0..len): one to five digits, <= 65535. */
static int vg_ip_parsePort(const char *s, size_t len)
{
	size_t   i;
	unsigned v = 0;

	if (len == 0 || len > 5)
	{
		return -1;
	}
	for (i = 0; i < len; i++)
	{
		if (s[i] < '0' || s[i] > '9')
		{
			return -1;
		}
		v = v * 10 + (unsigned)(s[i] - '0');
	}
	return v > 65535 ? -1 : (int)v;
}

/* Cut an optional scope id ("%eth0") off s[0..len). The scope only
 * says which local interface a link-local address was reached on; it
 * never names a different host, so it is checked for sane characters
 * and dropped. Returns the length without the scope, or (size_t)-1 if
 * the scope is empty or has odd characters. */
static size_t vg_ip_stripScope(const char *s, size_t len)
{
	const char *pct = NULL;
	size_t      i;

	for (i = 0; i < len; i++)
	{
		if (s[i] == '%')
		{
			pct = s + i;
			break;
		}
	}
	if (!pct)
	{
		return len;
	}
	if ((size_t)(pct - s) + 1 >= len)
	{
		return (size_t)-1;
	}
	for (i = (size_t)(pct - s) + 1; i < len; i++)
	{
		char c = s[i];

		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
		      c == '.' || c == '_' || c == '-'))
		{
			return (size_t)-1;
		}
	}
	return (size_t)(pct - s);
}

int vg_IP_LooksV6(const char *s)
{
	int colons = 0;

	if (!s)
	{
		return 0;
	}
	if (s[0] == '[')
	{
		return 1;
	}
	for (; *s; s++)
	{
		if (*s == ':' && ++colons >= 2)
		{
			return 1;
		}
	}
	return 0;
}

int vg_IP_Parse(const char *s, vg_ipaddr_t *out)
{
	vg_ipaddr_t a;
	size_t      len;

	memset(&a, 0, sizeof(a));
	a.port   = -1;
	a.prefix = -1;
	if (out)
	{
		*out = a;           /* VG_IP_NONE unless we get to the end */
	}
	if (!s)
	{
		return VG_IP_NONE;
	}
	len = strlen(s);
	if (len == 0 || len >= VG_IP_STRLEN)
	{
		return VG_IP_NONE;
	}

	/* Same test as upstream GetParsedIP: the engine writes exactly
	 * "localhost" for a listen-server's own client. */
	if (!strncmp(s, "localhost", 9))
	{
		a.family = VG_IP_LOCAL;
	}
	else if (s[0] == '[')
	{
		/* "[v6]" or "[v6]:port" - the engine's form (NET_AdrToString) */
		const char *close = strchr(s, ']');
		size_t      inner;

		if (!close)
		{
			return VG_IP_NONE;
		}
		inner = vg_ip_stripScope(s + 1, (size_t)(close - s - 1));
		if (inner == (size_t)-1 || !vg_ip_parse6(s + 1, inner, a.addr))
		{
			return VG_IP_NONE;
		}
		if (close[1] == ':')
		{
			a.port = vg_ip_parsePort(close + 2, strlen(close + 2));
			if (a.port < 0)
			{
				return VG_IP_NONE;
			}
		}
		else if (close[1] != '\0')
		{
			return VG_IP_NONE;
		}
		a.family = VG_IP_V6;
	}
	else if (vg_IP_LooksV6(s))
	{
		/* bare "v6" (no brackets means no port: "::1:27960" would be a
		 * valid address on its own, so a port cannot be told apart) */
		size_t inner = vg_ip_stripScope(s, len);

		if (inner == (size_t)-1 || !vg_ip_parse6(s, inner, a.addr))
		{
			return VG_IP_NONE;
		}
		a.family = VG_IP_V6;
	}
	else
	{
		/* "a.b.c.d" or "a.b.c.d:port" */
		const char *colon = strchr(s, ':');
		size_t      alen  = colon ? (size_t)(colon - s) : len;

		if (!vg_ip_parse4(s, alen, a.addr, 0))
		{
			return VG_IP_NONE;
		}
		if (colon)
		{
			a.port = vg_ip_parsePort(colon + 1, strlen(colon + 1));
			if (a.port < 0)
			{
				return VG_IP_NONE;
			}
		}
		a.family = VG_IP_V4;
	}

	if (out)
	{
		*out = a;
	}
	return a.family;
}

int vg_IP_ParseFilter6(const char *s, vg_ipaddr_t *out)
{
	vg_ipaddr_t a;
	const char  *slash;
	size_t      len;
	int         k;

	if (!s || !out)
	{
		return 0;
	}
	len = strlen(s);
	if (len == 0 || len >= VG_IP_STRLEN)
	{
		return 0;
	}
	memset(&a, 0, sizeof(a));
	a.port = -1;

	slash = strchr(s, '/');
	if (s[0] == '[')
	{
		/* the client form, as the kick/ban code passes the "ip"
		 * userinfo straight to AddIPBan */
		if (slash || vg_IP_Parse(s, &a) != VG_IP_V6)
		{
			return 0;
		}
		/* an IPv4-mapped client is ONE IPv4 host: /128, which
		 * vg_IP_FilterAsV4 turns into an IPv4 /32 filter. Its /64 would
		 * be ::/64 - never hit by the mapped client (it is matched as
		 * IPv4) and covering ::1 and other unrelated addresses. */
		a.prefix = vg_IP_MappedV4(&a, NULL) ? 128 : VG_IP6_DEFAULT_PREFIX;
	}
	else
	{
		size_t alen = slash ? (size_t)(slash - s) : len;
		size_t inner;

		inner = vg_ip_stripScope(s, alen);
		if (inner == (size_t)-1 || !vg_ip_parse6(s, inner, a.addr))
		{
			return 0;
		}
		if (slash)
		{
			int p = vg_ip_parsePort(slash + 1, strlen(slash + 1));   /* same digit rules */

			if (p < 1 || p > 128)
			{
				return 0;
			}
			a.prefix = p;
		}
		else
		{
			a.prefix = VG_IP6_DEFAULT_PREFIX;
		}
		a.family = VG_IP_V6;
		if (vg_IP_MappedV4(&a, NULL))
		{
			/* IPv4-mapped text (see above): without "/len" it is the one
			 * host (/128 -> IPv4 /32). With "/len" only /128 (same thing)
			 * or a prefix below /96 (a real IPv6 network the admin chose)
			 * is accepted; /96../127 would be an IPv4 range with a
			 * non-octet mask, which the IPv4 ban list cannot show
			 * (g_banIPs writes '*' per octet) - write "a.b.c.*" instead. */
			if (!slash)
			{
				a.prefix = 128;
			}
			else if (a.prefix >= 96 && a.prefix < 128)
			{
				return 0;
			}
		}
	}

	/* Clear the host bits, so the stored network (and the text written
	 * back into g_banIPs) is the canonical "2001:db8:1:2::/64" and
	 * removeip finds it whichever host address the admin types. */
	for (k = 0; k < 16; k++)
	{
		int bits = a.prefix - k * 8;

		if (bits <= 0)
		{
			a.addr[k] = 0;
		}
		else if (bits < 8)
		{
			a.addr[k] &= (unsigned char)(0xff << (8 - bits));
		}
	}
	a.port = -1;
	*out   = a;
	return 1;
}

int vg_IP_PrefixMatch(const unsigned char *a, const unsigned char *net, int bits)
{
	int k;

	if (bits < 0 || bits > 128)
	{
		return 0;
	}
	for (k = 0; bits > 0; k++, bits -= 8)
	{
		unsigned char m = bits >= 8 ? 0xff : (unsigned char)(0xff << (8 - bits));

		if ((a[k] & m) != (net[k] & m))
		{
			return 0;
		}
	}
	return 1;
}

int vg_IP_SameHost(const char *a, const char *b)
{
	vg_ipaddr_t pa, pb;

	if (vg_IP_Parse(a, &pa) == VG_IP_NONE || vg_IP_Parse(b, &pb) == VG_IP_NONE)
	{
		return -1;
	}
	if (pa.family != pb.family)
	{
		return 0;
	}
	if (pa.family == VG_IP_LOCAL)
	{
		return 1;
	}
	return !memcmp(pa.addr, pb.addr, pa.family == VG_IP_V4 ? 4 : 16);
}

int vg_IP_FilterAsV4(const vg_ipaddr_t *f, unsigned char *v4)
{
	if (!f || f->family != VG_IP_V6 || f->prefix != 128)
	{
		return 0;
	}
	return vg_IP_MappedV4(f, v4);
}

int vg_IP_MappedV4(const vg_ipaddr_t *a, unsigned char *v4)
{
	static const unsigned char pfx[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff };

	if (!a || a->family != VG_IP_V6 || memcmp(a->addr, pfx, 12))
	{
		return 0;
	}
	if (v4)
	{
		memcpy(v4, a->addr + 12, 4);
	}
	return 1;
}

/* Bounded append helpers: the output is always NUL-terminated and
 * silently truncated, never overrun. */
static void vg_ip_putc(char *out, size_t size, size_t *pos, char c)
{
	if (*pos + 1 < size)
	{
		out[*pos] = c;
		(*pos)++;
		out[*pos] = '\0';
	}
}

static void vg_ip_putDec(char *out, size_t size, size_t *pos, unsigned v)
{
	char tmp[8];
	int  n = 0;

	do
	{
		tmp[n++] = (char)('0' + v % 10);
		v       /= 10;
	}
	while (v && n < (int)sizeof(tmp));
	while (n > 0)
	{
		vg_ip_putc(out, size, pos, tmp[--n]);
	}
}

static void vg_ip_putHex(char *out, size_t size, size_t *pos, unsigned v)
{
	static const char digits[] = "0123456789abcdef";
	int               shift;
	int               started = 0;

	for (shift = 12; shift >= 0; shift -= 4)
	{
		unsigned d = (v >> shift) & 0xf;

		if (d || started || shift == 0)
		{
			vg_ip_putc(out, size, pos, digits[d]);
			started = 1;
		}
	}
}

void vg_IP_Format(const vg_ipaddr_t *a, int withPrefix, char *out, size_t size)
{
	size_t pos = 0;

	if (!out || size == 0)
	{
		return;
	}
	out[0] = '\0';
	if (!a || a->family == VG_IP_NONE)
	{
		return;
	}
	if (a->family == VG_IP_LOCAL)
	{
		const char *l = "localhost";

		while (*l)
		{
			vg_ip_putc(out, size, &pos, *l++);
		}
		return;
	}
	if (a->family == VG_IP_V4)
	{
		int k;

		for (k = 0; k < 4; k++)
		{
			if (k)
			{
				vg_ip_putc(out, size, &pos, '.');
			}
			vg_ip_putDec(out, size, &pos, a->addr[k]);
		}
	}
	else
	{
		/* RFC 5952: compress the LONGEST run of zero groups (the first
		 * one on a tie) if it is at least two groups long. */
		unsigned w[8];
		int      k, best = -1, bestLen = 0, run = 0;

		for (k = 0; k < 8; k++)
		{
			w[k] = ((unsigned)a->addr[k * 2] << 8) | a->addr[k * 2 + 1];
		}
		for (k = 0; k <= 8; k++)
		{
			if (k < 8 && w[k] == 0)
			{
				run++;
			}
			else
			{
				if (run > bestLen && run >= 2)
				{
					best    = k - run;
					bestLen = run;
				}
				run = 0;
			}
		}
		for (k = 0; k < 8; k++)
		{
			if (k == best)
			{
				vg_ip_putc(out, size, &pos, ':');
				vg_ip_putc(out, size, &pos, ':');
				k += bestLen - 1;
				continue;
			}
			if (k && k != best + bestLen)
			{
				vg_ip_putc(out, size, &pos, ':');
			}
			vg_ip_putHex(out, size, &pos, w[k]);
		}
	}
	if (withPrefix && a->prefix >= 0)
	{
		vg_ip_putc(out, size, &pos, '/');
		vg_ip_putDec(out, size, &pos, (unsigned)a->prefix);
	}
}
