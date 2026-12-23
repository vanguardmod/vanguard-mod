/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/* g_vg_subnet_core.c - see g_vg_subnet_core.h. */

#include <stdio.h>
#include <string.h>
#include "g_vg_subnet_core.h"

int vg_Sub_Range(const char *text, vg_ipaddr_t *out)
{
	char          buf[VG_IP_STRLEN];
	char          *slash;
	unsigned char v4[4];
	int           prefix = -1, bits, widest, i;

	if (!text || strlen(text) >= sizeof(buf))
	{
		return VG_SUB_BAD;
	}
	strcpy(buf, text);
	slash = strchr(buf, '/');
	if (slash)
	{
		*slash = '\0';
		if (vg_Admin_ParseInt(slash + 1, &prefix) != 0 || prefix < 0)
		{
			return VG_SUB_BAD;
		}
	}
	if (vg_IP_Parse(buf, out) != VG_IP_V4 && out->family != VG_IP_V6)
	{
		return VG_SUB_BAD;
	}
	/* ::ffff:a.b.c.d is an IPv4 host, see vg_IP_MappedV4. A prefix would
	 * count the IPv6 bits: too confusing to guess. */
	if (out->family == VG_IP_V6 && vg_IP_MappedV4(out, v4))
	{
		if (slash)
		{
			return VG_SUB_BAD;
		}
		memset(out->addr, 0, sizeof(out->addr));
		memcpy(out->addr, v4, 4);
		out->family = VG_IP_V4;
	}
	bits   = out->family == VG_IP_V4 ? 32 : 128;
	widest = out->family == VG_IP_V4 ? VG_SUB_WIDEST4 : VG_SUB_WIDEST6;
	if (prefix < 0)
	{
		prefix = out->family == VG_IP_V4 ? VG_SUB_PREFIX4 : VG_SUB_PREFIX6;
	}
	if (prefix > bits)
	{
		return VG_SUB_BAD;
	}
	if (prefix < widest)
	{
		return VG_SUB_TOO_WIDE;
	}
	for (i = prefix; i < bits; i++)
	{
		out->addr[i / 8] = (unsigned char)(out->addr[i / 8] & ~(0x80 >> (i % 8)));
	}
	out->prefix = prefix;
	out->port   = -1;
	return VG_SUB_OK;
}

int vg_Sub_Matches(const vg_ipaddr_t *net, const vg_ipaddr_t *addr)
{
	unsigned char v4[4];

	if (net->family == VG_IP_V4 && addr->family == VG_IP_V6 && vg_IP_MappedV4(addr, v4))
	{
		return vg_IP_PrefixMatch(v4, net->addr, net->prefix);
	}
	return net->family == addr->family && (net->family == VG_IP_V4 || net->family == VG_IP_V6)
	       && vg_IP_PrefixMatch(addr->addr, net->addr, net->prefix);
}

int vg_Sub_Find(const vg_sub_table_t *t, const char *ip, int now)
{
	vg_ipaddr_t a;
	int         i;

	if (vg_IP_Parse(ip, &a) != VG_IP_V4 && a.family != VG_IP_V6)
	{
		return -1;               /* localhost and bots are never banned */
	}
	for (i = 0; i < t->num; i++)
	{
		if ((t->s[i].expires == 0 || t->s[i].expires > now) && vg_Sub_Matches(&t->s[i].net, &a))
		{
			return i;
		}
	}
	return -1;
}

int vg_Sub_FindNum(const vg_sub_table_t *t, int num)
{
	int i;

	for (i = 0; i < t->num; i++)
	{
		if (t->s[i].num == num)
		{
			return i;
		}
	}
	return -1;
}

int vg_Sub_Add(vg_sub_table_t *t, const vg_ipaddr_t *net, const char *reason, const char *by, int now, int expires)
{
	int      i;
	vg_sub_t *s;

	for (i = 0; i < t->num; i++)
	{
		s = &t->s[i];
		if (s->net.family == net->family && s->net.prefix == net->prefix && !memcmp(s->net.addr, net->addr, sizeof(net->addr)))
		{
			break;
		}
	}
	if (i == t->num)
	{
		if (t->num >= VG_SUB_MAX)
		{
			return -1;
		}
		t->num++;
		memset(&t->s[i], 0, sizeof(t->s[i]));
		if (t->nextNum < 1)
		{
			t->nextNum = 1;
		}
		t->s[i].num = t->nextNum++;
	}
	s          = &t->s[i];
	s->net     = *net;
	s->created = now;
	s->expires = expires;
	/* Removes control characters, so no text can add a line or a field. */
	vg_Admin_Sanitize(by, s->by, sizeof(s->by));
	vg_Admin_Sanitize(reason, s->reason, sizeof(s->reason));
	return s->num;
}

void vg_Sub_Remove(vg_sub_table_t *t, int i)
{
	if (i < 0 || i >= t->num)
	{
		return;
	}
	memmove(&t->s[i], &t->s[i + 1], (size_t)(t->num - i - 1) * sizeof(t->s[0]));
	t->num--;
}

int vg_Sub_Prune(vg_sub_table_t *t, int now)
{
	int i = 0, n = 0;

	while (i < t->num)
	{
		if (t->s[i].expires && t->s[i].expires <= now)
		{
			vg_Sub_Remove(t, i);
			n++;
			continue;
		}
		i++;
	}
	return n;
}

/* number range created expires <tab>by<tab>reason */
int vg_Sub_ParseLine(vg_sub_table_t *t, const char *line)
{
	char        range[VG_IP_STRLEN + 8], by[VG_ADMIN_NAME_MAX];
	const char  *p, *q;
	vg_ipaddr_t net;
	int         num, created, expires, at = 0;
	size_t      len;

	/* %63s: enough for every address with prefix, checked by Range. */
	if (sscanf(line, "%9d %63s %10d %10d%n", &num, range, &created, &expires, &at) != 4 || !at || line[at] != '\t'
	    || num < 1 || created < 0 || expires < 0 || !strchr(range, '/')
	    || vg_Sub_Range(range, &net) != VG_SUB_OK || vg_Sub_FindNum(t, num) >= 0)
	{
		return 0;
	}
	p = line + at + 1;
	q = strchr(p, '\t');
	if (!q)
	{
		return 0;
	}
	len = (size_t)(q - p) < sizeof(by) - 1 ? (size_t)(q - p) : sizeof(by) - 1;
	memcpy(by, p, len);
	by[len] = '\0';
	/* The stored number counts, and the next one is above all of them. */
	if (t->nextNum <= num)
	{
		t->nextNum = num;
	}
	else
	{
		int next = t->nextNum, got;

		t->nextNum = num;
		got        = vg_Sub_Add(t, &net, q + 1, by, created, expires);
		t->nextNum = next;
		return got > 0;
	}
	return vg_Sub_Add(t, &net, q + 1, by, created, expires) > 0;
}

void vg_Sub_Format(const vg_sub_t *s, char out[VG_SUB_LINE_MAX])
{
	char range[VG_IP_STRLEN + 8];

	vg_IP_Format(&s->net, 1, range, sizeof(range));
	sprintf(out, "%d %s %d %d\t%s\t%s\n", s->num, range, s->created, s->expires, s->by, s->reason);
}
