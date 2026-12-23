/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * g_vg_records_core.c - map records, see g_vg_records_core.h.
 */
#include <stdio.h>
#include <string.h>

#include "g_vg_records_core.h"

int vg_Rec_Find(const vg_rec_table_t *t, const char *map, int kind)
{
	int i;

	for (i = 0; i < t->num; i++)
	{
		if (t->r[i].kind == kind && !strcmp(t->r[i].map, map))
		{
			return i;
		}
	}
	return -1;
}

int vg_Rec_Offer(vg_rec_table_t *t, const char *map, int kind, int value, int date, const char *name)
{
	int      i, res = VG_REC_BEATEN;
	vg_rec_t *r;

	if (kind < 0 || kind >= VG_REC_KINDS || value <= 0 || date < 0
	    || strlen(map) >= VG_REC_MAP_MAX || !vg_Admin_ValidMapName(map))
	{
		return VG_REC_NO;
	}
	i = vg_Rec_Find(t, map, kind);
	if (i >= 0 && t->r[i].value >= value)
	{
		return VG_REC_NO;
	}
	if (i < 0)
	{
		if (t->num >= VG_REC_MAX)
		{
			return VG_REC_NO;
		}
		i   = t->num++;
		res = VG_REC_FIRST;
	}
	r = &t->r[i];
	memset(r, 0, sizeof(*r));
	strcpy(r->map, map);            /* length checked above */
	r->kind  = kind;
	r->value = value;
	r->date  = date;
	/* Also removes line breaks, so a name cannot add a line. */
	vg_Admin_Sanitize(name, r->name, sizeof(r->name));
	return res;
}

int vg_Rec_ParseLine(vg_rec_table_t *t, const char *line)
{
	char map[VG_REC_MAP_MAX];
	int  kind, value, date, at = 0;

	/* %63s: VG_REC_MAP_MAX - 1 */
	if (sscanf(line, "%63s %9d %9d %10d %n", map, &kind, &value, &date, &at) != 4 || !at || !line[at])
	{
		return 0;
	}
	return vg_Rec_Offer(t, map, kind, value, date, line + at) != VG_REC_NO;
}

void vg_Rec_Format(const vg_rec_t *r, char out[VG_REC_LINE_MAX])
{
	/* 63 + 35 characters, three ints and the blanks always fit. */
	sprintf(out, "%s %d %d %d %s\n", r->map, r->kind, r->value, r->date, r->name);
}
