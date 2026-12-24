/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/* test_vg_download.c - the socket-free part of vg_download: requests, ranges,
 * names, addresses, and the text that carries downloads over a map change. */

#include "g_vg_download_core.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int s_bad, s_run;

#define CHECK(x) do { s_run++; if (!(x)) { s_bad++; printf("BAD line %d: %s\n", __LINE__, #x); } } while (0)

static vg_dlReq_t q;

static int ask(const char *s)
{
	return vg_DL_Parse(s, (int)strlen(s), &q);
}

static void requests(void)
{
	char big[4000];
	int  i;

	CHECK(ask("GET /vgdl/etmain/map.pk3 HTTP/1.1\r\nHost: x\r\n\r\n") == 200 && !strcmp(q.name, "etmain/map.pk3") && !q.head && !q.range && !q.root);
	CHECK(ask("GET /etmain/map.pk3 HTTP/1.0\r\n\r\n") == 200 && !strcmp(q.name, "etmain/map.pk3"));
	CHECK(ask("HEAD /vgdl/etmain/map.pk3 HTTP/1.1\n\n") == 200 && q.head);
	CHECK(ask("GET /vgdl/etmain/m%61p.pk3 HTTP/1.1\r\n\r\n") == 200 && !strcmp(q.name, "etmain/map.pk3"));
	CHECK(ask("GET / HTTP/1.1\r\n\r\n") == 200 && q.root);
	CHECK(ask("GET /vgdl HTTP/1.1\r\n\r\n") == 200 && q.root);
	CHECK(ask("GET /vgdl/ HTTP/1.1\r\n\r\n") == 200 && q.root);
	/* not complete yet */
	CHECK(ask("") == 0 && ask("GE") == 0 && ask("GET /etmain/map.pk3 HTTP/1.1\r\n") == 0 && ask("GET / HTTP/1.1\r\nA: b\r\n\r") == 0);
	/* wrong */
	CHECK(ask("POST /etmain/map.pk3 HTTP/1.1\r\n\r\n") == 405 && ask("PUT /x HTTP/1.1\r\n\r\n") == 405 && ask("\r\n\r\n") == 405 && ask("get / HTTP/1.1\r\n\r\n") == 405);
	CHECK(ask("GET /etmain/map.pk3\r\n\r\n") == 400 && ask("GET etmain/map.pk3 HTTP/1.1\r\n\r\n") == 400 && ask("GET /a b HTTP/1.1\r\n\r\n") == 400);
	CHECK(ask("GET /etmain/%zz.pk3 HTTP/1.1\r\n\r\n") == 400 && ask("GET /etmain/map.pk3%2 HTTP/1.1\r\n\r\n") == 400 && ask("GET /etmain/a%00.pk3 HTTP/1.1\r\n\r\n") == 400);
	CHECK(vg_DL_Parse("GET /\0 HTTP/1.1\r\n\r\n", 19, &q) == 400);
	CHECK(ask("GET /vgdlx/map.pk3 HTTP/1.1\r\n\r\n") == 200 && !strcmp(q.name, "vgdlx/map.pk3"));
	/* never offered, whatever is on the disk */
	CHECK(ask("GET /etmain/pak0.pk3 HTTP/1.1\r\n\r\n") == 404 && ask("GET /../etc/passwd HTTP/1.1\r\n\r\n") == 404);
	CHECK(ask("GET /etmain/../../x.pk3 HTTP/1.1\r\n\r\n") == 404 && ask("GET /etmain/%2e%2e%2fx.pk3 HTTP/1.1\r\n\r\n") == 404);
	CHECK(ask("GET /vanguard/server.cfg HTTP/1.1\r\n\r\n") == 404 && ask("GET //etmain/map.pk3 HTTP/1.1\r\n\r\n") == 404);
	/* too long */
	memset(big, 'a', sizeof(big));
	memcpy(big, "GET /etmain/", 12);
	big[sizeof(big) - 1] = 0;
	CHECK(vg_DL_Parse(big, VG_DL_REQ, &q) == 431);
	strcpy(big + 1000, " HTTP/1.1\r\n\r\n");
	CHECK(ask(big) == 414);
	/* a name exactly as long as it may be, and one more */
	for (i = 0; i < 2; i++)
	{
		int n = VG_DL_NAME - 1 + i;

		memset(big, 'a', sizeof(big));
		memcpy(big, "GET /etmain/", 12);
		strcpy(big + 5 + n - 4, ".pk3 HTTP/1.1\r\n\r\n");
		CHECK(ask(big) == (i ? 414 : 200));
	}
}

static int range(const char *r, int size, int *a, int *b)
{
	char s[300];

	sprintf(s, "GET /etmain/map.pk3 HTTP/1.1\r\nHost: x\r\nrANGE:%s\r\n\r\n", r);
	*a = *b = -9;
	return ask(s) == 200 ? vg_DL_Range(&q, size, a, b) : -1;
}

static void ranges(void)
{
	int a, b;

	CHECK(range(" bytes=0-9", 100, &a, &b) == 206 && a == 0 && b == 10);
	CHECK(range("bytes=50-", 100, &a, &b) == 206 && a == 50 && b == 100);
	CHECK(range(" bytes=99-500", 100, &a, &b) == 206 && a == 99 && b == 100);
	CHECK(range(" bytes=-10", 100, &a, &b) == 206 && a == 90 && b == 100);
	CHECK(range(" bytes=-1000", 100, &a, &b) == 206 && a == 0 && b == 100);
	CHECK(range(" bytes=100-", 100, &a, &b) == 416 && range(" bytes=-0", 100, &a, &b) == 416);
	CHECK(range(" bytes=99999999999999999999-", 100, &a, &b) == 416);
	CHECK(range(" bytes=0-2147483647", 2147483647, &a, &b) == 206 && a == 0 && b == 2147483647);
	CHECK(range(" bytes=0-99999999999999999999", 100, &a, &b) == 206 && b == 100);
	/* not understood: the whole file */
	CHECK(range(" bytes=1-2,5-6", 100, &a, &b) == 200 && a == 0 && b == 100);
	CHECK(range(" bytes=9-3", 100, &a, &b) == 200 && range(" lines=1-2", 100, &a, &b) == 200 && range(" bytes=-", 100, &a, &b) == 200 && range("", 100, &a, &b) == 200);
}

static void names(void)
{
	CHECK(vg_DL_NameOk("etmain/map.pk3") && vg_DL_NameOk("vanguard/vanguard_v000.025.009.pk3") && vg_DL_NameOk("etmain/zz_[a]!+b.PK3"));
	CHECK(!vg_DL_NameOk("map.pk3") && !vg_DL_NameOk("/map.pk3") && !vg_DL_NameOk("etmain/.pk3") && !vg_DL_NameOk("etmain/a/b.pk3"));
	CHECK(!vg_DL_NameOk("../map.pk3") && !vg_DL_NameOk("etmain/..pk3") && !vg_DL_NameOk("etmain/a..b.pk3") && !vg_DL_NameOk("etmain\\map.pk3") && !vg_DL_NameOk("c:x/map.pk3"));
	CHECK(!vg_DL_NameOk("etmain/a b.pk3") && !vg_DL_NameOk("etmain/a\n.pk3") && !vg_DL_NameOk("etmain/a\xe4.pk3") && !vg_DL_NameOk("") && !vg_DL_NameOk("etmain/server.cfg"));
	CHECK(vg_DL_IdPak("etmain/pak0.pk3") && vg_DL_IdPak("ETMAIN/PAK2.pk3") && vg_DL_IdPak("etmain/mp_bin.pk3") && !vg_DL_IdPak("etmain/pakistan.pk3") && !vg_DL_IdPak("legacy/pak3.pk3"));
	CHECK(vg_DL_IsZip((const unsigned char *)"PK\3\4", 4) && !vg_DL_IsZip((const unsigned char *)"PK\3\4", 3) && !vg_DL_IsZip((const unsigned char *)"root", 4));
}

static vg_dlIp_t kind(const char *s)
{
	unsigned int ip;

	return vg_DL_IpKind(s, &ip);
}

static void addresses(void)
{
	unsigned int ip;
	char         h[32];
	int          p;

	CHECK(vg_DL_IpKind("1.2.3.4:27960", &ip) == VG_DL_IP_PUBLIC && ip == 0x01020304u);
	CHECK(kind("127.0.0.1") == VG_DL_IP_LOOP && kind("0.0.0.0") == VG_DL_IP_NONE && kind("") == VG_DL_IP_NONE && kind("localhost") == VG_DL_IP_NONE);
	CHECK(kind("10.0.0.1") == VG_DL_IP_PRIVATE && kind("192.168.1.2") == VG_DL_IP_PRIVATE && kind("172.16.0.1") == VG_DL_IP_PRIVATE && kind("172.31.9.9") == VG_DL_IP_PRIVATE && kind("100.64.0.1") == VG_DL_IP_PRIVATE && kind("169.254.0.1") == VG_DL_IP_PRIVATE);
	CHECK(kind("172.32.0.1") == VG_DL_IP_PUBLIC && kind("100.128.0.1") == VG_DL_IP_PUBLIC && kind("192.169.0.1") == VG_DL_IP_PUBLIC);
	CHECK(kind("256.1.1.1") == VG_DL_IP_NONE && kind("1.2.3") == VG_DL_IP_NONE && kind("1.2.3.4.5") == VG_DL_IP_NONE && kind("1.2.3.0004") == VG_DL_IP_NONE && kind("224.0.0.1") == VG_DL_IP_NONE && kind("2001:db8::1") == VG_DL_IP_NONE);
	CHECK(vg_DL_Address("play.Example.org", h, sizeof(h), &p) && !strcmp(h, "play.example.org") && p == 0);
	CHECK(vg_DL_Address("http://1.2.3.4:8080/", h, sizeof(h), &p) && !strcmp(h, "1.2.3.4") && p == 8080);
	CHECK(!vg_DL_Address("a b", h, sizeof(h), &p) && !vg_DL_Address("a;quit", h, sizeof(h), &p) && !vg_DL_Address("a:0", h, sizeof(h), &p) && !vg_DL_Address("a:70000", h, sizeof(h), &p) && !vg_DL_Address("a:1x", h, sizeof(h), &p) && !vg_DL_Address("a/b", h, sizeof(h), &p) && !vg_DL_Address("", h, sizeof(h), &p));
	CHECK(!vg_DL_Address("01234567890123456789012345678901", h, sizeof(h), &p));
	CHECK(vg_DL_OwnUrl("http://1.2.3.4:27960/vgdl") && !vg_DL_OwnUrl("https://dl.example.org") && !vg_DL_OwnUrl("/vgdl") && !vg_DL_OwnUrl(""));
}

static vg_dlKeep_t a, b;

static void keep(void)
{
	static char text[VG_DL_KEEP_TEXT];
	int         i, len;

	memset(&a, 0, sizeof(a));
	a.listener = 7;
	a.port     = 27960;
	a.bindIp   = 0xffffffffu;
	a.seen     = 1;
	a.files    = VG_DL_KEEP_FILES;
	a.peers    = VG_DL_PEERS;
	a.peer[63] = 0xfffffffeu;
	a.conns    = VG_DL_KEEP_CONNS;
	for (i = 0; i < a.files; i++)
	{
		a.file[i].fd   = 100 + i;
		a.file[i].size = 2147483647 - i;
		memset(a.file[i].name, 'a', VG_DL_NAME - 1);
		memcpy(a.file[i].name, "etmain/", 7);
		strcpy(a.file[i].name + VG_DL_NAME - 5, ".pk3");
	}
	for (i = 0; i < a.conns; i++)
	{
		a.conn[i].sock  = 999999999999999LL;
		a.conn[i].file  = i % a.files;
		a.conn[i].first = 5;
		a.conn[i].pos   = 2000000000;
		a.conn[i].end   = 2000000001;
		a.conn[i].age   = 4294967295u;
	}
	memset(&a.conn[3], 0, sizeof(a.conn[3]));
	a.conn[3].file  = -1;
	a.conn[5].waits = 1;
	/* the fullest one there can be has to fit */
	CHECK(vg_DL_KeepWrite(&a, text, sizeof(text)));
	CHECK(vg_DL_KeepRead(text, &b) && b.listener == 7 && b.port == 27960 && b.bindIp == 0xffffffffu && b.seen && !b.suspended && b.peers == 64 && b.peer[63] == 0xfffffffeu);
	CHECK(b.files == a.files && b.conns == a.conns && !strcmp(b.file[9].name, a.file[9].name) && b.file[9].fd == 109 && b.file[9].size == 2147483638);
	CHECK(b.conn[127].sock == 999999999999999LL && b.conn[127].pos == 2000000000 && b.conn[127].age == 4294967295u && b.conn[3].file == -1 && b.conn[5].waits && !b.conn[6].waits);
	CHECK(!vg_DL_KeepWrite(&a, text, 500));
	/* cut off anywhere: refused, never half taken */
	vg_DL_KeepWrite(&a, text, sizeof(text));
	for (len = (int)strlen(text) - 12; len >= 0; len -= 37)   /* 12: more than the last number */
	{
		text[len] = 0;
		if (vg_DL_KeepRead(text, &b))
		{
			break;
		}
	}
	CHECK(len < 0 && b.conns == 0 && b.listener == -1);
	CHECK(!vg_DL_KeepRead("", &b) && !vg_DL_KeepRead("VGDL1", &b) && !vg_DL_KeepRead("VGDL1 -1 0 0 0 0 0 0 0 5", &b) && vg_DL_KeepRead("VGDL1 -1 0 0 0 0 0 0 0", &b));
	CHECK(vg_DL_KeepRead("VGDL1 3 1 0 0 0 1 1 0 5 100 etmain/a.pk3 9 0 0 0 50 100 0", &b));
	CHECK(!vg_DL_KeepRead("VGDL1 3 1 0 0 0 1 1 0 5 100 etmain/a.pk3 9 0 0 0 50 101 0", &b) && !vg_DL_KeepRead("VGDL1 3 1 0 0 0 1 1 0 5 100 etmain/a.pk3 9 1 0 0 50 100 0", &b));
	CHECK(!vg_DL_KeepRead("VGDL1 3 1 0 0 0 1 0 0 5 100 etmain/pak0.pk3", &b) && !vg_DL_KeepRead("VGDL1 3 1 0 0 0 65 0 0", &b));
}

/* Rubbish and slightly broken requests: whatever happens, only a name that
 * passes may come out, and nothing may be read beyond the end (run with
 * -fsanitize=address, tests/download/run_tests.sh does). */
static void rubbish(void)
{
	static const char *seed[] = {
		"GET /vgdl/etmain/map.pk3 HTTP/1.1\r\nHost: a\r\nRange: bytes=5-90\r\n\r\n",
		"HEAD /etmain/%6dap.pk3 HTTP/1.1\r\nRange: bytes=-7\r\n\r\n",
		"VGDL1 3 27960 0 1 0 1 2 1 77 5 100 etmain/a.pk3 9 0 0 0 50 100 7 11 -1 0 0 0 0 0"
	};
	unsigned int r = 12345;
	int          i, k, n;

	for (i = 0; i < 300000; i++)
	{
		const char *s   = seed[i % 3];
		int        len  = (int)strlen(s), from, end, code;
		char       *buf = (char *)malloc((size_t)len + 1);

		memcpy(buf, s, (size_t)len + 1);
		for (k = 0; k < 1 + i % 4; k++)
		{
			r = r * 1103515245u + 12345u;
			n = (int)(r >> 8) & 0xffff;
			buf[n % len] = (char)((r >> 24) % 3 ? "%/. \r\n-0:9P="[(r >> 16) % 12] : (int)(r >> 16));
		}
		if (i % 3 == 2)
		{
			buf[len] = 0;
			if (vg_DL_KeepRead(buf, &b) && b.files > 0 && !vg_DL_NameOk(b.file[0].name))
			{
				s_bad++;
			}
		}
		else
		{
			char *exact = (char *)malloc((size_t)len);   /* no zero behind it */

			memcpy(exact, buf, (size_t)len);
			code = vg_DL_Parse(exact, len, &q);
			if (code == 200)
			{
				if (!q.root && !vg_DL_NameOk(q.name))
				{
					s_bad++;
				}
				if (vg_DL_Range(&q, 100, &from, &end) != 416 && (from < 0 || end > 100 || from >= end))
				{
					s_bad++;
				}
			}
			free(exact);
		}
		free(buf);
	}
	s_run++;
}

int main(void)
{
	requests();
	ranges();
	names();
	addresses();
	keep();
	rubbish();
	printf("vg_download: %d checks, %d bad\n", s_run, s_bad);
	return s_bad ? 1 : 0;
}
