/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * test_vg_records.c - map records (g_vg_records_core.c) and deleting a
 * stored player (vg_AdminDB_DeleteUser).
 */
#include <stdio.h>
#include <string.h>
#include "g_vg_records_core.h"

static int fails, total;

static void check(int ok, const char *what)
{
	total++;
	if (!ok)
	{
		fails++;
		printf("FAIL %s\n", what);
	}
}

static vg_rec_table_t t, u;
static vg_admin_db_t  db;

int main(void)
{
	char line[VG_REC_LINE_MAX], map[32], ida[65], idb[65], idc[65];
	int  i;

	check(vg_Rec_Offer(&t, "oasis", VG_REC_KILLS, 20, 1000, "^1Big Boss") == VG_REC_FIRST, "first");
	check(vg_Rec_Offer(&t, "oasis", VG_REC_KILLS, 20, 1001, "b") == VG_REC_NO, "equal is no record");
	check(vg_Rec_Offer(&t, "oasis", VG_REC_KILLS, 0, 1001, "b") == VG_REC_NO, "zero is no record");
	check(vg_Rec_Offer(&t, "oasis", VG_REC_KINDS, 5, 1001, "b") == VG_REC_NO, "unknown kind");
	check(vg_Rec_Offer(&t, "oa sis", VG_REC_KILLS, 5, 1001, "b") == VG_REC_NO, "bad map name");
	check(vg_Rec_Offer(&t, "radar", VG_REC_KILLS, 5, 1001, "x") == VG_REC_FIRST && t.num == 2, "per map");
	vg_Rec_Format(&t.r[0], line);
	check(!strcmp(line, "oasis 0 20 1000 ^1Big Boss\n"), "format");
	line[strlen(line) - 1] = 0;
	check(vg_Rec_ParseLine(&u, line) && u.num == 1 && !memcmp(&u.r[0], &t.r[0], sizeof(vg_rec_t)), "there and back");
	check(vg_Rec_Offer(&t, "oasis", VG_REC_KILLS, 21, 1002, "b\nradar 0 999 1 evil") == VG_REC_BEATEN && t.num == 2, "beaten");
	vg_Rec_Format(&t.r[0], line);
	check(strchr(line, '\n') == line + strlen(line) - 1, "a name cannot add a line");
	check(!vg_Rec_ParseLine(&u, "") && !vg_Rec_ParseLine(&u, "oasis 1 2") && !vg_Rec_ParseLine(&u, "oasis 1 5 7 ")
	      && !vg_Rec_ParseLine(&u, "oasis 77 5 7 x") && !vg_Rec_ParseLine(&u, "oasis 1 -5 7 x") && u.num == 1, "junk ignored");
	for (i = 0; i < VG_REC_MAX + 5; i++)
	{
		sprintf(map, "m%d", i);
		vg_Rec_Offer(&u, map, 0, 1, 1, "x");
	}
	check(u.num == VG_REC_MAX, "table limit");

	memset(ida, 'a', 64);
	memset(idb, 'b', 64);
	memset(idc, 'c', 64);
	ida[64] = idb[64] = idc[64] = 0;
	vg_AdminDB_Clear(&db);
	vg_AdminDB_TouchPlayer(&db, ida, "A", 1000);
	vg_AdminDB_TouchPlayer(&db, idb, "B", 1001);
	vg_AdminDB_TouchPlayer(&db, idc, "C", 1002);
	vg_AdminDB_SetLevel(&db, idb, "B", 3, "x", 1000);
	vg_AdminDB_AddWarn(&db, idb, "B", "r", "x", 1000);
	vg_AdminDB_AddWarn(&db, ida, "A", "r", "x", 1000);
	check(vg_AdminDB_DeleteUser(&db, idb) == 1, "deleted");
	check(db.numPlayers == 2 && vg_AdminDB_FindPlayer(&db, ida) == 0 && vg_AdminDB_FindPlayer(&db, idc) == 1
	      && vg_AdminDB_FindPlayer(&db, idb) < 0, "the others stay");
	check(!vg_AdminDB_LevelOf(&db, idb) && db.numWarns == 1, "level and warnings gone");
	check(vg_AdminDB_DeleteUser(&db, idb) == 0, "nothing left");

	printf("records and user delete: %d checks, %d failed\n", total, fails);
	return fails != 0;
}
