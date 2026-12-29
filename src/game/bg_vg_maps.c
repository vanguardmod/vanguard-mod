/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * bg_vg_maps.c - see bg_vg_maps.h.
 */
#include <stdio.h>
#include <string.h>

#include "bg_vg_maps.h"

int vg_Maps_ValidName(const char *name)
{
	int i;

	for (i = 0; name[i]; i++)
	{
		char c = name[i];

		/* No blank, comma, colon, quote, semicolon, percent or ^: those
		 * separate or end something on the way. */
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("_-.+!@#()", c)))
		{
			return 0;
		}
	}
	return i > 0 && i < VG_MAPS_NAME;
}

/* A day that exists; the 29th of February is one every year. */
static int vg_maps_day(int y, int m, int d)
{
	static const int days[12] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

	if (m < 1 || m > 12 || d < 1 || d > days[m - 1] || (y && (y < 2000 || y > 2099))
	    || (y && m == 2 && d == 29 && y % 4))
	{
		return 0;
	}
	return y * 10000 + m * 100 + d;
}

int vg_Maps_ParseDate(const char *text)
{
	static const char months[] = "janfebmaraprmayjunjulaugsepoctnovdec";
	int               a, b, c, n = 0, i;
	char              word[4];

	/* %n behind the last number: nothing may follow. */
	if (sscanf(text, "%4d-%2d-%2d%n", &a, &b, &c, &n) == 3 && n && !text[n])
	{
		return a ? vg_maps_day(a, b, c) : 0;
	}
	n = 0;
	if (sscanf(text, "%2d.%2d.%4d%n", &a, &b, &c, &n) == 3 && n && !text[n])
	{
		return c ? vg_maps_day(c, b, a) : 0;
	}
	n = 0;
	if (sscanf(text, "%2d-%2d%n", &a, &b, &n) == 2 && n && !text[n])
	{
		return vg_maps_day(0, a, b);
	}
	n = 0;
	if (sscanf(text, "%2d.%2d%n", &a, &b, &n) == 2 && n && (!text[n] || !strcmp(text + n, ".")))
	{
		return vg_maps_day(0, b, a);
	}
	n = 0;
	if (sscanf(text, "%3[A-Za-z] %2d%n", word, &a, &n) == 2 && n && !text[n] && strlen(word) == 3)
	{
		for (i = 0; i < 12; i++)
		{
			if ((word[0] | 32) == months[3 * i] && (word[1] | 32) == months[3 * i + 1] && (word[2] | 32) == months[3 * i + 2])
			{
				return vg_maps_day(0, i + 1, a);
			}
		}
	}
	return 0;
}

void vg_Maps_FormatDate(int date, char *out, int size)
{
	char buf[48];

	if (date <= 0)
	{
		buf[0] = '\0';
	}
	else if (date < 10000)
	{
		sprintf(buf, "%02d-%02d", date / 100, date % 100);
	}
	else
	{
		sprintf(buf, "%04d-%02d-%02d", date / 10000, date / 100 % 100, date % 100);
	}
	if (size > 0)
	{
		out[0] = '\0';
		strncat(out, buf, (size_t)size - 1);
	}
}

static int vg_maps_isDay(int date)
{
	return date >= 0 && vg_maps_day(date / 10000, date / 100 % 100, date % 100) == date;
}

int vg_Maps_ValidWindow(int from, int until)
{
	if (!from && !until)
	{
		return 1;
	}
	if (!from || !until || !vg_maps_isDay(from) || !vg_maps_isDay(until) || (from < 10000) != (until < 10000))
	{
		return 0;
	}
	/* Every year may run over New Year (12-01 to 01-06). */
	return from < 10000 || from <= until;
}

int vg_Maps_InWindow(int from, int until, int today)
{
	if (!from)
	{
		return 1;
	}
	if (from < 10000)
	{
		today %= 10000;
		if (from > until)
		{
			return today >= from || today <= until;
		}
	}
	return today >= from && today <= until;
}

int vg_Maps_Active(const vg_map_t *m, int today)
{
	return m->on && m->here && vg_Maps_InWindow(m->from, m->until, today);
}

int vg_Maps_Percent(const vg_map_t *m)
{
	int all = m->good + m->bad;

	return all > 0 ? (int)(100.0 * m->good / all + 0.5) : -1;
}

int vg_Maps_Average(const vg_map_t *m)
{
	return m->played > 0 ? (int)(m->players / 10.0 / m->played + 0.5) : 0;
}

void vg_Maps_FormatRow(const vg_map_t *m, char *out, int size)
{
	char buf[VG_MAPS_NAME + 9 * 12];

	sprintf(buf, "%s:%d:%d:%d:%d:%d:%d:%d:%d:%d", m->name, m->on ? 1 : 0, m->pin ? 1 : 0, m->from, m->until, m->played,
	        m->last, vg_Maps_Average(m), m->good, m->bad);
	if (size > 0)
	{
		out[0] = '\0';
		strncat(out, buf, (size_t)size - 1);
	}
}

int vg_Maps_ParseRow(const char *text, vg_map_t *m)
{
	int         v[9], i, k;
	const char *p = strchr(text, ':');

	memset(m, 0, sizeof(*m));
	if (!p || p - text >= VG_MAPS_NAME)
	{
		return 0;
	}
	memcpy(m->name, text, (size_t)(p - text));
	if (!vg_Maps_ValidName(m->name))
	{
		return 0;
	}
	for (i = 0; i < 9; i++)
	{
		if (*p++ != ':')
		{
			return 0;
		}
		for (v[i] = 0, k = 0; *p >= '0' && *p <= '9'; p++, k++)
		{
			if (k == 9)
			{
				return 0;
			}
			v[i] = v[i] * 10 + (*p - '0');
		}
		if (!k)
		{
			return 0;
		}
	}
	if (*p || v[0] > 1 || v[1] > 1 || !vg_Maps_ValidWindow(v[2], v[3]) || !vg_maps_isDay(v[5] ? v[5] : 101))
	{
		return 0;
	}
	m->on      = v[0];
	m->pin     = v[1];
	m->from    = v[2];
	m->until   = v[3];
	m->played  = v[4];
	m->last    = v[5];
	m->players = v[6] > 1000 ? 1000 : v[6];   /* the average itself here */
	m->good    = v[7];
	m->bad     = v[8];
	m->here    = 1;
	return 1;
}
