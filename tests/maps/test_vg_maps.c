/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * test_vg_maps.c - dates, rows, order, map vote and ratings of vg_maps.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "g_vg_maps_core.h"

static int             s_bad;
static vg_maps_table_t t, u;
static vg_ratings_t    v;

static void check(int ok, const char *what)
{
	if (!ok)
	{
		printf("FAIL %s\n", what);
		s_bad++;
	}
}

static int has(const int *a, int n, int x)
{
	int i, c = 0;

	for (i = 0; i < n; i++)
	{
		c += a[i] == x;
	}
	return c;
}

int main(void)
{
	static const char *const badDates[] = { "", "13-01", "02-30", "2025-02-29", "12-1x", "Dec", "Dez 01", "0000-12-01", "always", "12", "31.4.", "1.13.2026", "Dec 32" };
	static const char *const badRows[]  = { "", "a", "a:1:0:0:0:0:0:0:0", "a:1:0:0:0:0:0:0:0:0:0", "a:2:0:0:0:0:0:0:0:0", "a;b:1:0:0:0:0:0:0:0:0", "a:1:0:1201:0:0:0:0:0:0", "a:1:0:0:0:-1:0:0:0:0", "a:1:0:0:0::0:0:0:0", "a:1:0:0:0:9999999999:0:0:0:0", ":1:0:0:0:0:0:0:0:0", "a:1:0:0:0:0:20261399:0:0:0" };
	int      i, n, k, uneven = 0, out[64], count[200];
	char     d[32], row[VG_MAPS_ROW], line[VG_MAPS_LINE];
	vg_map_t m;

	/* dates */
	check(vg_Maps_ParseDate("12-01") == 1201 && vg_Maps_ParseDate("01.12.") == 1201 && vg_Maps_ParseDate("1.12") == 1201
	      && vg_Maps_ParseDate("Dec 01") == 1201 && vg_Maps_ParseDate("dec 1") == 1201, "every year");
	check(vg_Maps_ParseDate("2026-12-01") == 20261201 && vg_Maps_ParseDate("01.12.2026") == 20261201, "once");
	for (i = 0; i < (int)(sizeof(badDates) / sizeof(badDates[0])); i++)
	{
		check(vg_Maps_ParseDate(badDates[i]) == 0, badDates[i]);
	}
	vg_Maps_FormatDate(106, d, sizeof(d));
	check(!strcmp(d, "01-06"), "format every year");
	vg_Maps_FormatDate(20261201, d, sizeof(d));
	check(!strcmp(d, "2026-12-01") && vg_Maps_ParseDate(d) == 20261201, "format once");
	check(vg_Maps_InWindow(1201, 106, 20261201) && vg_Maps_InWindow(1201, 106, 20270106) && vg_Maps_InWindow(1201, 106, 20261231)
	      && !vg_Maps_InWindow(1201, 106, 20270107) && !vg_Maps_InWindow(1201, 106, 20261130), "over New Year");
	check(vg_Maps_InWindow(1024, 1102, 20301031) && !vg_Maps_InWindow(1024, 1102, 20301103), "Halloween");
	check(vg_Maps_InWindow(20261201, 20270106, 20270101) && !vg_Maps_InWindow(20261201, 20270106, 20271224), "once only");
	check(vg_Maps_InWindow(0, 0, 20260101), "always");
	check(vg_Maps_ValidWindow(1201, 106) && !vg_Maps_ValidWindow(20270106, 20261201) && !vg_Maps_ValidWindow(1201, 20270106)
	      && !vg_Maps_ValidWindow(1201, 0) && vg_Maps_ValidWindow(0, 0), "window");

	/* names, rows, lines */
	check(vg_Maps_ValidName("te_valhalla") && vg_Maps_ValidName("mp_b1.2+(x)") && !vg_Maps_ValidName("a b") && !vg_Maps_ValidName("a;quit")
	      && !vg_Maps_ValidName("a,b") && !vg_Maps_ValidName("") && !vg_Maps_ValidName("a\"") && !vg_Maps_ValidName("^1a"), "names");
	i           = vg_Maps_Seen(&t, "xmas", 20261220);
	t.m[i].pin  = 1;
	t.m[i].from = 1201;
	t.m[i].until = 106;
	t.m[i].played = 2;
	t.m[i].players = 250;
	t.m[i].good = 2;
	t.m[i].bad  = 1;
	t.m[i].last = 20261229;
	check(vg_Maps_Average(&t.m[i]) == 13 && vg_Maps_Percent(&t.m[i]) == 67, "numbers");
	vg_Maps_FormatRow(&t.m[i], row, sizeof(row));
	check(!strcmp(row, "xmas:1:1:1201:106:2:20261229:13:2:1"), row);
	check(vg_Maps_ParseRow(row, &m) && m.pin && m.from == 1201 && m.until == 106 && m.players == 13 && m.bad == 1, "row back");
	for (i = 0; i < (int)(sizeof(badRows) / sizeof(badRows[0])); i++)
	{
		check(!vg_Maps_ParseRow(badRows[i], &m), badRows[i]);
	}
	vg_Maps_FormatLine(&t.m[0], line);
	check(vg_Maps_ParseLine(&u, line) && !memcmp(&u.m[0].on, &t.m[0].on, sizeof(int) * 11) && !u.m[0].here, "line and back");
	check(!vg_Maps_ParseLine(&u, line) && !vg_Maps_ParseLine(&u, "foo 1 0") && !vg_Maps_ParseLine(&u, "# foo") && u.num == 1, "bad lines");
	check(vg_Maps_Seen(&t, "XMAS", 20270101) == 0 && t.num == 1 && t.m[0].added == 20261220, "any case");

	/* order: a, b, c after each other, then round again */
	memset(&t, 0, sizeof(t));
	vg_Maps_Seen(&t, "c", 1);
	vg_Maps_Seen(&t, "a", 1);
	vg_Maps_Seen(&t, "b", 1);
	vg_Maps_Seen(&t, "off", 1);
	vg_Maps_Seen(&t, "xmas", 1);
	t.m[3].on   = 0;
	t.m[4].from = 1201;
	t.m[4].until = 106;
	for (i = 0, k = 0; i < 6; i++)
	{
		static const int want[6] = { 1, 2, 0, 1, 2, 0 };

		k = vg_Maps_Next(&t, i ? k : -1, 20260601);
		check(k == want[i], "order");
		vg_Maps_Started(&t, k);
		n = t.m[k].seq;
		vg_Maps_Started(&t, k);
		check(t.m[k].seq == n, "restart keeps the place");
	}
	check(vg_Maps_Next(&t, 0, 20261224) == 4, "a map whose time has come is next");
	t.m[1].on = t.m[2].on = 0;
	check(vg_Maps_Next(&t, 0, 20260601) == -1, "nothing else");

	/* map vote */
	memset(&t, 0, sizeof(t));
	memset(count, 0, sizeof(count));
	for (i = 0; i < 200; i++)
	{
		sprintf(d, "map%d", i);
		vg_Maps_Seen(&t, d, 1);
	}
	t.m[7].pin  = 1;
	t.m[8].on   = 0;
	for (i = 20; i < 25; i++)
	{
		vg_Maps_Started(&t, i);
	}
	vg_Maps_Started(&t, 7);
	vg_Maps_Started(&t, 9);     /* the running one */
	srand(1);
	for (k = 0; k < 2000; k++)
	{
		n = vg_Maps_VoteList(&t, 9, 20260601, 3, rand, out, 64);
		check(n == 64 && out[0] == 7 && has(out, n, 7) == 1, "full, pinned first and once");
		check(!has(out, n, 8) && !has(out, n, 9) && !has(out, n, 24) && !has(out, n, 23), "off, running and recent ones not");
		for (i = 0; i < n; i++)
		{
			count[out[i]]++;
			check(has(out, n, out[i]) == 1, "each once");
		}
		if (s_bad)
		{
			break;
		}
	}
	/* 63 places for 195 maps: about 646 of 2000 each */
	for (i = 0; i < 200; i++)
	{
		if (i != 7 && i != 8 && i != 9 && i != 23 && i != 24)
		{
			uneven += count[i] < 500 || count[i] > 800;
		}
	}
	check(!uneven, "same chance for every map");
	for (i = 3; i < 200; i++)
	{
		t.m[i].on = 0;
	}
	t.m[7].on = 0;
	vg_Maps_Started(&t, 0);
	vg_Maps_Started(&t, 1);
	vg_Maps_Started(&t, 2);
	check(vg_Maps_VoteList(&t, 2, 20260601, 3, rand, out, 64) == 2, "few maps: the recent ones after all");

	/* ratings */
	check(vg_Maps_Rate(&t, &v, 1, 5, 1) && vg_Maps_Rate(&t, &v, 2, 5, 1) && !vg_Maps_Rate(&t, &v, 1, 5, 1), "once each");
	check(t.m[5].good == 2 && vg_Maps_Rate(&t, &v, 1, 5, -1) && t.m[5].good == 1 && t.m[5].bad == 1 && v.num == 2, "changed");
	check(vg_Maps_RatingOf(&v, 1, 5) == -1 && vg_Maps_RatingOf(&v, 1, 6) == 0 && !vg_Maps_Rate(&t, &v, 1, 5, 0) && !vg_Maps_Rate(&t, &v, 1, 999, 1), "lookup");
	check(vg_Maps_ParseRating(&t, &v, "deadbeef map6 -1") && vg_Maps_RatingOf(&v, 0xdeadbeefu, 6) == -1 && t.m[6].bad == 0
	      && !vg_Maps_ParseRating(&t, &v, "deadbeef nomap 1") && !vg_Maps_ParseRating(&t, &v, "x map6 1") && !vg_Maps_ParseRating(&t, &v, "1 map6 5"), "file");
	for (i = 0; i < VG_RATINGS_MAX + 5; i++)
	{
		vg_Maps_Rate(&t, &v, 1000u + (unsigned int)i, 10, 1);
	}
	check(v.num == VG_RATINGS_MAX && t.m[10].good == VG_RATINGS_MAX + 5 && !vg_Maps_RatingOf(&v, 1, 5), "full: the oldest goes");

	printf(s_bad ? "test_vg_maps: %d FAILED\n" : "test_vg_maps: all passed\n", s_bad);
	return s_bad ? 1 : 0;
}
