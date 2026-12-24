/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * g_vg_records_core.h - map records (!records): the table and its text
 * format, without any game code, so tests/admin/test_vg_records.c can
 * test it. The game side is g_vg_admin_more.c.
 *
 * One record per line: "<map> <kind> <value> <unix time> <name>". The
 * name comes last because it may contain blanks and colour codes.
 */
#ifndef VANGUARD_GAME_G_VG_RECORDS_CORE_H
#define VANGUARD_GAME_G_VG_RECORDS_CORE_H

#include "g_vg_admin_core.h"

#define VG_REC_MAX      1280   /* 256 maps with all five records        */
#define VG_REC_MAP_MAX  64
#define VG_REC_LINE_MAX 192

/* The numbers are in the file: never renumber, only append. */
typedef enum
{
	VG_REC_KILLS = 0,
	VG_REC_HEADSHOTS,
	VG_REC_DAMAGE,
	VG_REC_REVIVES,
	VG_REC_ACCURACY,           /* tenths of a percent                  */
	VG_REC_SPREE,              /* most kills without dying             */
	VG_REC_KINDS
} vg_rec_kind_t;

typedef struct
{
	char map[VG_REC_MAP_MAX];
	int  kind;
	int  value;
	int  date;
	char name[VG_ADMIN_NAME_MAX];
} vg_rec_t;

typedef struct
{
	int      num;
	vg_rec_t r[VG_REC_MAX];
} vg_rec_table_t;

/** @brief Add one line of the file; 0 = not a record (ignored). */
int vg_Rec_ParseLine(vg_rec_table_t *t, const char *line);
/** @brief Index of a record or -1. */
int vg_Rec_Find(const vg_rec_table_t *t, const char *map, int kind);
/** @brief One line for the file, with the line end. */
void vg_Rec_Format(const vg_rec_t *r, char out[VG_REC_LINE_MAX]);

#define VG_REC_NO     0   /* not better (or no room)                  */
#define VG_REC_FIRST  1   /* the first record of its kind on this map */
#define VG_REC_BEATEN 2   /* better than the old one                  */

/** @brief Enter a value if it is a record; an equal one is not. */
int vg_Rec_Offer(vg_rec_table_t *t, const char *map, int kind, int value, int date, const char *name);

#endif
