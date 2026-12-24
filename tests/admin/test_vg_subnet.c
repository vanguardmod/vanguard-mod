/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/* test_vg_subnet.c - subnet bans (g_vg_subnet_core.c): which addresses a
 * range covers, the limits, the file format, and !dewarn's core. */

#include <stdio.h>
#include <string.h>
#include "g_vg_subnet_core.h"

static int s_run, s_fail;

static void check(int ok, const char *what)
{
	s_run++;
	if (!ok)
	{
		s_fail++;
		printf("FAIL %s\n", what);
	}
}

static const char *range(const char *in)
{
	static char out[80];
	vg_ipaddr_t a;
	int         r = vg_Sub_Range(in, &a);

	if (r != VG_SUB_OK)
	{
		return r == VG_SUB_BAD ? "bad" : "wide";
	}
	vg_IP_Format(&a, 1, out, sizeof(out));
	return out;
}

static vg_sub_table_t t, u;
static vg_admin_db_t  db;

static char *s_out;
static int  s_outSize;

static void collectNotes(void *ctx, const char *text)
{
	(void)ctx;
	if (strlen(s_out) + strlen(text) + 1 < (size_t)s_outSize)
	{
		strcat(s_out, text);
	}
}

int main(void)
{
	vg_ipaddr_t n;
	char        line[VG_SUB_LINE_MAX], line2[VG_SUB_LINE_MAX], longtext[400], id[65];
	int         i, num;

	/* documentation addresses only (RFC 5737, RFC 3849) */
	check(!strcmp(range("192.0.2.77:27960"), "192.0.2.0/24"), "a player's address becomes a /24");
	check(!strcmp(range("192.0.2.77/32"), "192.0.2.77/32"), "one address");
	check(!strcmp(range("198.51.100.200/25"), "198.51.100.128/25"), "odd prefix");
	check(!strcmp(range("198.51.100.1/16"), "198.51.0.0/16"), "widest");
	check(!strcmp(range("[2001:db8:1:23ff::5]:27960"), "2001:db8:1:2300::/56"), "IPv6 /56");
	check(!strcmp(range("2001:db8::/32"), "2001:db8::/32"), "IPv6 widest");
	check(!strcmp(range("::ffff:192.0.2.9"), "192.0.2.0/24"), "mapped address is IPv4");
	check(!strcmp(range("10.0.0.0/15"), "wide") && !strcmp(range("0.0.0.0/0"), "wide") && !strcmp(range("2001::/16"), "wide"), "too wide");
	check(!strcmp(range("192.0.2.1/33"), "bad") && !strcmp(range("192.0.2.1/"), "bad") && !strcmp(range("192.0.2.1/-1"), "bad")
	      && !strcmp(range("192.0.2.1/x"), "bad") && !strcmp(range("::ffff:192.0.2.9/24"), "bad"), "bad prefix");
	check(!strcmp(range("5"), "bad") && !strcmp(range(""), "bad") && !strcmp(range("Max"), "bad") && !strcmp(range("localhost"), "bad")
	      && !strcmp(range("192.0.2"), "bad"), "names, slots and localhost are no address");

	/* matching */
	vg_Sub_Range("192.0.2.0/24", &n);
	num = vg_Sub_Add(&t, &n, "bad\tword\nx", "ad\tmin", 1000, 2000);
	check(num == 1, "first number");
	check(vg_Sub_Find(&t, "192.0.2.255:1234", 1500) == 0 && vg_Sub_Find(&t, "::ffff:192.0.2.3", 1500) == 0, "covered");
	check(vg_Sub_Find(&t, "192.0.3.0:1234", 1500) < 0 && vg_Sub_Find(&t, "2001:db8::1", 1500) < 0, "not covered");
	check(vg_Sub_Find(&t, "localhost", 1500) < 0 && vg_Sub_Find(&t, "", 1500) < 0, "bots and local players");
	check(vg_Sub_Find(&t, "192.0.2.1", 2000) < 0, "expired is no ban");
	vg_Sub_Range("2001:db8:1::/56", &n);
	check(vg_Sub_Add(&t, &n, "", "console", 1000, 0) == 2, "second number");
	check(vg_Sub_Find(&t, "[2001:db8:1:ff::9]:1", 999999) == 1 && vg_Sub_Find(&t, "[2001:db8:1:100::9]:1", 9) < 0, "IPv6 range");
	/* same range again: renewed, not doubled */
	vg_Sub_Range("192.0.2.9", &n);
	check(vg_Sub_Add(&t, &n, "again", "x", 1100, 0) == 1 && t.num == 2 && t.s[0].expires == 0, "renewed");

	/* file */
	memset(longtext, 'w', sizeof(longtext) - 1);
	longtext[sizeof(longtext) - 1] = '\0';
	vg_Sub_Range("2001:db8:1234:5678:9abc:def0:1234:5678/128", &n);
	vg_Sub_Add(&t, &n, longtext, longtext, 2000000000, 2100000000);
	for (i = 0; i < t.num; i++)
	{
		vg_Sub_Format(&t.s[i], line);
		check(strlen(line) < sizeof(line) && line[strlen(line) - 1] == '\n', "one line");
		line[strlen(line) - 1] = '\0';
		check(vg_Sub_ParseLine(&u, line) == 1, "line is read back");
	}
	check(u.num == t.num && u.nextNum == t.nextNum, "same table");
	for (i = 0; i < t.num; i++)
	{
		vg_Sub_Format(&t.s[i], line);
		vg_Sub_Format(&u.s[i], line2);
		check(!strcmp(line, line2), "file round trip");
	}
	check(!vg_Sub_ParseLine(&u, "7 0.0.0.0/0 1 0\ta\tb") && !vg_Sub_ParseLine(&u, "7 192.0.2.0 1 0\ta\tb")
	      && !vg_Sub_ParseLine(&u, "hello") && !vg_Sub_ParseLine(&u, "7 203.0.113.0/24 1 0\tnoreason")
	      && !vg_Sub_ParseLine(&u, "1 203.0.113.0/24 1 0\ta\tb") && u.num == t.num, "broken lines and double numbers refused");
	/* numbers are never used twice, also after a removal and out of order */
	check(vg_Sub_ParseLine(&u, "50 203.0.113.0/24 1 0\ta\tb") && vg_Sub_ParseLine(&u, "20 198.51.100.0/24 1 0\ta\tb"), "gaps");
	check(vg_Sub_FindNum(&u, 20) == 4 && u.nextNum == 51, "next number above all");
	vg_Sub_Remove(&u, 0);
	vg_Sub_Remove(&u, 99);
	check(u.num == 4 && u.s[0].num == 2, "removed");
	check(vg_Sub_Prune(&u, 2100000000) == 1 && u.num == 3, "pruned");
	/* full table */
	for (i = 0; i < VG_SUB_MAX + 5; i++)
	{
		sprintf(line, "198.%d.%d.0/24", 18 + i / 256, i % 256);
		vg_Sub_Range(line, &n);
		num = vg_Sub_Add(&u, &n, "", "", 1, 0);
	}
	check(u.num == VG_SUB_MAX && num == -1, "full");

	/* !dewarn: only the newest warning of this player goes */
	memset(id, 'a', 64);
	id[64] = '\0';
	vg_AdminDB_Clear(&db);
	vg_AdminDB_AddWarn(&db, id, "n", "one", "x", 10);
	vg_AdminDB_AddWarn(&db, id, "n", "two", "x", 20);
	id[0] = 'b';
	vg_AdminDB_AddWarn(&db, id, "n", "other", "x", 30);
	id[0] = 'a';
	check(vg_AdminDB_RemoveLastWarn(&db, id) == 1 && db.numWarns == 2 && !strcmp(db.warns[0].reason, "one")
	      && !strcmp(db.warns[1].reason, "other"), "dewarn newest");
	check(vg_AdminDB_RemoveLastWarn(&db, id) == 1 && vg_AdminDB_RemoveLastWarn(&db, id) == 0 && db.numWarns == 1, "dewarn to none");

	/* !note, !delnote: numbered per player, saved, gone with the user */
	{
		static char          text[4096];
		static vg_admin_db_t back;
		vg_admin_parser_t    p;
		char                 oth[VG_ADMIN_ID_LEN + 1];

		strcpy(oth, id);
		oth[0] = 'c';
		check(vg_AdminDB_AddNote(&db, id, "n", "first", "x", 10) == 0 && vg_AdminDB_AddNote(&db, oth, "o", "not him", "x", 11) == 0
		      && vg_AdminDB_AddNote(&db, id, "n", "second\nline", "y", 12) == 0 && db.numNotes == 3, "notes");
		check(vg_AdminDB_AddNote(&db, "x", "n", "t", "x", 1) == -1 && vg_AdminDB_AddNote(&db, id, "n", "", "x", 1) == -1, "notes refused");
		check(vg_AdminDB_FindNote(&db, id, 1) == 0 && vg_AdminDB_FindNote(&db, id, 2) == 2 && vg_AdminDB_FindNote(&db, id, 3) == -1
		      && vg_AdminDB_FindNote(&db, id, 0) == -1, "find notes");
		s_out     = text;
		text[0]   = 0;
		s_outSize = (int)sizeof(text);
		vg_AdminDB_WriteData(&db, collectNotes, NULL);
		vg_AdminDB_Clear(&back);
		check(vg_AdminDB_ParseText(&back, text, &p) == 0 && back.numNotes == 3 && !strcmp(back.notes[0].reason, "first")
		      && !strcmp(back.notes[1].id, oth) && back.notes[2].created == 12 && !strcmp(back.notes[2].by, "y"), "notes saved and read");
		check(back.numWarns == db.numWarns, "warnings stay warnings");
		check(vg_AdminDB_RemoveNotes(&db, id, 1) == 1 && vg_AdminDB_FindNote(&db, id, 1) == 1 && vg_AdminDB_RemoveNotes(&db, id, 5) == 0, "one note removed");
		check(vg_AdminDB_DeleteUser(&db, id) == 1 && db.numNotes == 1, "notes go with the player");
		for (i = 0; i < VG_ADMIN_MAX_NOTES + 3; i++)
		{
			vg_AdminDB_AddNote(&db, oth, "o", "many", "x", 100 + i);
		}
		check(db.numNotes == VG_ADMIN_MAX_NOTES && db.notes[0].created == 103, "the oldest note drops out");
	}

	printf("vg_subnet: %d checks, %d failed\n", s_run, s_fail);
	return s_fail ? 1 : 0;
}
