/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 *
 * VanguardMod is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * VanguardMod is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with VanguardMod. If not, see <https://www.gnu.org/licenses/>.
 */
/*
 * g_vg_download_core.c - see g_vg_download_core.h. Pure C90, no game, no
 * sockets. Everything in here is fed by strangers: every length is checked,
 * nothing is copied that does not fit.
 */

#include "g_vg_download_core.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VG_DL_MAXSIZE 2147483647

/* The service speaks ASCII only; <ctype.h> would ask the locale. */
static int vg_DL_Lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

static int vg_DL_IsPrefix(const char *s, int len, const char *word)
{
	int i;

	for (i = 0; word[i]; i++)
	{
		if (i >= len || vg_DL_Lower((unsigned char)s[i]) != word[i])
		{
			return 0;
		}
	}
	return 1;
}

static int vg_DL_Hex(int c)
{
	c = vg_DL_Lower(c);
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	return (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
}

/** Digits only, never more than a pk3 can have. -1 = no number there. */
static int vg_DL_Number(const char *s, int len, int *used)
{
	int i, n = 0;

	for (i = 0; i < len && s[i] >= '0' && s[i] <= '9'; i++)
	{
		if (n > (VG_DL_MAXSIZE - (s[i] - '0')) / 10)
		{
			n = VG_DL_MAXSIZE;   /* beyond every file; stays there */
			for (; i < len && s[i] >= '0' && s[i] <= '9'; i++)
			{
			}
			*used = i;
			return n;
		}
		n = n * 10 + (s[i] - '0');
	}
	*used = i;
	return i ? n : -1;
}

/**
 * Range: bytes=a-b, a- or -n. Anything else (several ranges, other units,
 * rubbish) is ignored, which HTTP allows: the whole file is sent.
 */
static void vg_DL_ReadRange(const char *s, int len, vg_dlReq_t *out)
{
	int used, a = -1, b = -1;

	while (len > 0 && (*s == ' ' || *s == '\t'))
	{
		s++;
		len--;
	}
	if (!vg_DL_IsPrefix(s, len, "bytes="))
	{
		return;
	}
	s   += 6;
	len -= 6;
	a    = vg_DL_Number(s, len, &used);
	s   += used;
	len -= used;
	if (len < 1 || *s != '-')
	{
		return;
	}
	s++;
	len--;
	b    = vg_DL_Number(s, len, &used);
	s   += used;
	len -= used;
	while (len > 0 && (*s == ' ' || *s == '\t'))
	{
		s++;
		len--;
	}
	if (len != 0 || (a < 0 && b < 0) || (a >= 0 && b >= 0 && b < a))
	{
		return;
	}
	out->range = 1;
	out->from  = a;
	out->to    = b;
}

int vg_DL_Parse(const char *buf, int len, vg_dlReq_t *out)
{
	const char *p, *end = NULL, *target, *line;
	int        i, n, c, targetLen;

	memset(out, 0, sizeof(*out));
	out->from = out->to = -1;

	/* The end of the headers. Lines may end with \n alone. */
	for (i = 0; i < len; i++)
	{
		if (buf[i] == '\0')
		{
			return 400;
		}
		if (buf[i] == '\n' && ((i + 1 < len && buf[i + 1] == '\n')
		                       || (i + 2 < len && buf[i + 1] == '\r' && buf[i + 2] == '\n')))
		{
			end = buf + i + 1;
			break;
		}
	}
	if (!end)
	{
		return len >= VG_DL_REQ ? 431 : 0;
	}

	/* GET /name HTTP/1.x */
	p = buf;
	if (end - p > 4 && !memcmp(p, "GET ", 4))
	{
		p += 4;
	}
	else if (end - p > 5 && !memcmp(p, "HEAD ", 5))
	{
		p        += 5;
		out->head = 1;
	}
	else
	{
		return 405;   /* no uploads, nothing else */
	}
	target = p;
	while (p < end && *p != ' ' && *p != '\r' && *p != '\n')
	{
		p++;
	}
	targetLen = (int)(p - target);
	if (p >= end || *p != ' ' || !vg_DL_IsPrefix(p + 1, (int)(end - p - 1), "http/1."))
	{
		return 400;
	}
	while (p < end && *p != '\n')
	{
		p++;
	}

	if (targetLen >= (int)sizeof(VG_DL_MARK) - 1 && !memcmp(target, VG_DL_MARK, sizeof(VG_DL_MARK) - 1)
	    && (targetLen == (int)sizeof(VG_DL_MARK) - 1 || target[sizeof(VG_DL_MARK) - 1] == '/'))
	{
		target    += sizeof(VG_DL_MARK) - 1;
		targetLen -= (int)sizeof(VG_DL_MARK) - 1;
	}
	if (targetLen == 0 || (targetLen == 1 && *target == '/'))
	{
		out->root = 1;
	}
	else if (*target != '/')
	{
		return 400;
	}
	for (i = 1, n = 0; i < targetLen; i++)
	{
		c = (unsigned char)target[i];
		if (c == '%')
		{
			int hi = i + 2 < targetLen ? vg_DL_Hex((unsigned char)target[i + 1]) : -1;
			int lo = i + 2 < targetLen ? vg_DL_Hex((unsigned char)target[i + 2]) : -1;

			if (hi < 0 || lo < 0)
			{
				return 400;
			}
			c  = hi * 16 + lo;
			i += 2;
		}
		if (n >= VG_DL_NAME - 1)
		{
			return 414;
		}
		out->name[n++] = (char)c;
		if (c == 0)
		{
			return 400;
		}
	}
	if (!out->root && !vg_DL_NameOk(out->name))
	{
		return 404;   /* the same answer as for a file that is not offered */
	}

	/* Headers: the only one that matters is Range. */
	line = p < end ? p + 1 : end;
	while (line < end)
	{
		const char *e = line;

		while (e < end && *e != '\n')
		{
			e++;
		}
		n = (int)(e - line);
		if (n > 0 && line[n - 1] == '\r')
		{
			n--;
		}
		if (vg_DL_IsPrefix(line, n, "range:"))
		{
			vg_DL_ReadRange(line + 6, n - 6, out);
		}
		line = e + 1;
	}
	return 200;
}

int vg_DL_Range(const vg_dlReq_t *req, int size, int *from, int *end)
{
	*from = 0;
	*end  = size;
	if (!req->range)
	{
		return 200;
	}
	if (req->from < 0)                     /* the last n bytes */
	{
		if (req->to <= 0)
		{
			return 416;
		}
		*from = req->to >= size ? 0 : size - req->to;
		return 206;
	}
	if (req->from >= size)
	{
		return 416;
	}
	*from = req->from;
	if (req->to >= 0 && req->to < size - 1)
	{
		*end = req->to + 1;
	}
	return 206;
}

int vg_DL_IdPak(const char *name)
{
	const char *f = strrchr(name, '/');
	int        len;

	if (!vg_DL_IsPrefix(name, (int)strlen(name), "etmain/"))
	{
		return 0;
	}
	f   = f ? f + 1 : name;
	len = (int)strlen(f);
	/* pak0-pak9 and mp_bin; the engine blocks the same ones */
	if (vg_DL_IsPrefix(f, len, "pak") && len == 8 && f[3] >= '0' && f[3] <= '9')
	{
		return 1;
	}
	return vg_DL_IsPrefix(f, len, "mp_bin.") || vg_DL_IsPrefix(f, len, "mp_pak");
}

int vg_DL_NameOk(const char *name)
{
	int len = (int)strlen(name), i, slash = -1;

	if (len < 7 || len >= VG_DL_NAME || !vg_DL_IsPrefix(name + len - 4, 4, ".pk3"))
	{
		return 0;
	}
	for (i = 0; i < len; i++)
	{
		int c = (unsigned char)name[i];

		if (c == '/')
		{
			if (slash >= 0)
			{
				return 0;             /* folder/file, never deeper */
			}
			slash = i;
		}
		else if (c <= 32 || c >= 127 || strchr("\\:*?\"<>|;%", c))
		{
			return 0;
		}
		else if (c == '.' && (i == 0 || name[i - 1] == '/' || name[i - 1] == '.'))
		{
			return 0;                 /* no "..", no hidden files */
		}
	}
	return slash > 0 && slash < len - 5 && !vg_DL_IdPak(name);
}

int vg_DL_IsZip(const unsigned char *b, int len)
{
	return len >= 4 && b[0] == 'P' && b[1] == 'K' && b[2] == 3 && b[3] == 4;
}

vg_dlIp_t vg_DL_IpKind(const char *text, unsigned int *ip)
{
	unsigned int v = 0;
	int          part, used, n, a, b;

	*ip = 0;
	for (part = 0; part < 4; part++)
	{
		n = vg_DL_Number(text, (int)strlen(text), &used);
		if (n < 0 || n > 255 || used > 3)
		{
			return VG_DL_IP_NONE;
		}
		v     = v * 256 + (unsigned int)n;
		text += used;
		if (part < 3 && *text++ != '.')
		{
			return VG_DL_IP_NONE;
		}
	}
	if (*text && *text != ':')
	{
		return VG_DL_IP_NONE;
	}
	*ip = v;
	a   = (int)(v >> 24);
	b   = (int)(v >> 16 & 255);
	if (a == 0 || a >= 224)
	{
		return VG_DL_IP_NONE;
	}
	if (a == 127)
	{
		return VG_DL_IP_LOOP;
	}
	/* 100.64/10 is what providers put between a customer and the internet,
	 * 169.254/16 what a machine takes when nobody gave it an address. */
	if (a == 10 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168)
	    || (a == 100 && b >= 64 && b < 128) || (a == 169 && b == 254))
	{
		return VG_DL_IP_PRIVATE;
	}
	return VG_DL_IP_PUBLIC;
}

int vg_DL_Address(const char *text, char *host, int hostSize, int *port)
{
	int i, used;

	*port = 0;
	/* People paste a whole URL. */
	if (vg_DL_IsPrefix(text, (int)strlen(text), "http://"))
	{
		text += 7;
	}
	for (i = 0; text[i] && text[i] != ':' && text[i] != '/'; i++)
	{
		int c = vg_DL_Lower((unsigned char)text[i]);

		if (i >= hostSize - 1 || !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
		{
			return 0;
		}
		host[i] = (char)c;
	}
	host[i] = '\0';
	if (text[i] == ':')
	{
		*port = vg_DL_Number(text + i + 1, (int)strlen(text + i + 1), &used);
		if (*port < 1 || *port > 65535)
		{
			return 0;
		}
		i += 1 + used;
	}
	if (text[i] == '/' && !text[i + 1])
	{
		i++;
	}
	return host[0] && !text[i];
}

int vg_DL_OwnUrl(const char *url)
{
	size_t n = strlen(url), m = sizeof(VG_DL_MARK) - 1;

	return n > m && !strcmp(url + n - m, VG_DL_MARK);
}

/* ---- over a map change ------------------------------------------------- */

#define VG_DL_MAGIC "VGDL1"

/* C90 has no format for long long, Windows had one of its own. */
static char *vg_DL_Put(char *at, char *stop, long long v)
{
	char               tmp[24];
	int                n = 0;
	unsigned long long u = v < 0 ? (unsigned long long)-(v + 1) + 1u : (unsigned long long)v;

	do
	{
		tmp[n++] = (char)('0' + (int)(u % 10u));
		u       /= 10u;
	}
	while (u);
	if (v < 0)
	{
		tmp[n++] = '-';
	}
	if (!at || stop - at < n + 2)
	{
		return NULL;
	}
	*at++ = ' ';
	while (n)
	{
		*at++ = tmp[--n];
	}
	*at = '\0';
	return at;
}

static const char *vg_DL_Get(const char *at, long long min, long long max, long long *v, int *bad)
{
	int                neg = 0, digits = 0;
	unsigned long long u = 0;

	if (*bad || *at != ' ')
	{
		*bad = 1;
		return at;
	}
	at++;
	if (*at == '-')
	{
		neg = 1;
		at++;
	}
	for (; *at >= '0' && *at <= '9'; at++)
	{
		if (++digits > 18)
		{
			*bad = 1;
			return at;
		}
		u = u * 10u + (unsigned long long)(*at - '0');
	}
	*v = neg ? -(long long)u : (long long)u;
	if (!digits || *v < min || *v > max)
	{
		*bad = 1;
	}
	return at;
}

int vg_DL_KeepWrite(const vg_dlKeep_t *k, char *text, int size)
{
	char *at = text, *stop = text + size;
	int  i;

	if (size < 16)
	{
		return 0;
	}
	strcpy(at, VG_DL_MAGIC);
	at += sizeof(VG_DL_MAGIC) - 1;
	at  = vg_DL_Put(at, stop, k->listener);
	at  = vg_DL_Put(at, stop, k->port);
	at  = vg_DL_Put(at, stop, (long long)k->bindIp);
	at  = vg_DL_Put(at, stop, k->seen);
	at  = vg_DL_Put(at, stop, k->suspended);
	at  = vg_DL_Put(at, stop, k->files);
	at  = vg_DL_Put(at, stop, k->conns);
	at  = vg_DL_Put(at, stop, k->peers);
	for (i = 0; i < k->peers; i++)
	{
		at = vg_DL_Put(at, stop, (long long)k->peer[i]);
	}
	for (i = 0; i < k->files; i++)
	{
		int n = (int)strlen(k->file[i].name);

		at = vg_DL_Put(at, stop, k->file[i].fd);
		at = vg_DL_Put(at, stop, k->file[i].size);
		if (!at || stop - at < n + 2)
		{
			return 0;
		}
		*at++ = ' ';
		memcpy(at, k->file[i].name, (size_t)n + 1);
		at += n;
	}
	for (i = 0; i < k->conns; i++)
	{
		at = vg_DL_Put(at, stop, k->conn[i].sock);
		at = vg_DL_Put(at, stop, k->conn[i].file);
		at = vg_DL_Put(at, stop, k->conn[i].waits);
		at = vg_DL_Put(at, stop, k->conn[i].first);
		at = vg_DL_Put(at, stop, k->conn[i].pos);
		at = vg_DL_Put(at, stop, k->conn[i].end);
		at = vg_DL_Put(at, stop, (long long)k->conn[i].age);
	}
	return at != NULL;
}

int vg_DL_KeepRead(const char *text, vg_dlKeep_t *k)
{
	const long long big = 999999999999999999LL;
	const char      *at = text;
	long long       v = 0;
	int             bad = 0, i, n;

	memset(k, 0, sizeof(*k));
	k->listener = -1;
	if (strncmp(at, VG_DL_MAGIC, sizeof(VG_DL_MAGIC) - 1))
	{
		return 0;
	}
	at += sizeof(VG_DL_MAGIC) - 1;
	at  = vg_DL_Get(at, -1, big, &k->listener, &bad);
	at  = vg_DL_Get(at, 0, 65535, &v, &bad);
	k->port = (int)v;
	at      = vg_DL_Get(at, 0, 4294967295LL, &v, &bad);
	k->bindIp = (unsigned int)v;
	at        = vg_DL_Get(at, 0, 1, &v, &bad);
	k->seen   = (int)v;
	at        = vg_DL_Get(at, 0, 1, &v, &bad);
	k->suspended = (int)v;
	at           = vg_DL_Get(at, 0, VG_DL_KEEP_FILES, &v, &bad);
	k->files     = bad ? 0 : (int)v;
	at           = vg_DL_Get(at, 0, VG_DL_KEEP_CONNS, &v, &bad);
	k->conns     = bad ? 0 : (int)v;
	at           = vg_DL_Get(at, 0, VG_DL_PEERS, &v, &bad);
	k->peers     = bad ? 0 : (int)v;
	for (i = 0; i < k->peers && !bad; i++)
	{
		at         = vg_DL_Get(at, 0, 4294967295LL, &v, &bad);
		k->peer[i] = (unsigned int)v;
	}
	for (i = 0; i < k->files && !bad; i++)
	{
		at = vg_DL_Get(at, 0, big, &k->file[i].fd, &bad);
		at = vg_DL_Get(at, 1, VG_DL_MAXSIZE, &v, &bad);
		k->file[i].size = (int)v;
		if (bad || *at != ' ')
		{
			bad = 1;
			break;
		}
		at++;
		for (n = 0; at[n] && at[n] != ' '; n++)
		{
			if (n >= VG_DL_NAME - 1)
			{
				bad = 1;
				break;
			}
			k->file[i].name[n] = at[n];
		}
		k->file[i].name[n] = '\0';
		at                += n;
		bad               |= !vg_DL_NameOk(k->file[i].name);
	}
	for (i = 0; i < k->conns && !bad; i++)
	{
		vg_dlKeepConn_t *c = &k->conn[i];

		at       = vg_DL_Get(at, 0, big, &c->sock, &bad);
		at       = vg_DL_Get(at, -1, k->files - 1, &v, &bad);
		c->file  = (int)v;
		at       = vg_DL_Get(at, 0, 1, &v, &bad);
		c->waits = (int)v;
		at       = vg_DL_Get(at, 0, VG_DL_MAXSIZE, &v, &bad);
		c->first = (int)v;
		at       = vg_DL_Get(at, 0, VG_DL_MAXSIZE, &v, &bad);
		c->pos   = (int)v;
		at       = vg_DL_Get(at, 0, VG_DL_MAXSIZE, &v, &bad);
		c->end   = (int)v;
		at       = vg_DL_Get(at, 0, 4294967295LL, &v, &bad);
		c->age   = (unsigned int)v;
		if (!bad && (c->first > c->pos || c->pos > c->end
		             || c->end > (c->file < 0 ? 0 : k->file[c->file].size)))
		{
			bad = 1;
		}
	}
	if (bad || *at)
	{
		memset(k, 0, sizeof(*k));
		k->listener = -1;
		return 0;
	}
	return 1;
}
