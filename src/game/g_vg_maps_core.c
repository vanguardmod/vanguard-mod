/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * g_vg_maps_core.c - see g_vg_maps_core.h.
 */
#include <stdio.h>
#include <string.h>

#include "g_vg_maps_core.h"

/* Without the locale: file names, not words. */
static int vg_maps_cmp(const char *a, const char *b)
{
	for (;; a++, b++)
	{
		int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a;
		int y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;

		if (x != y || !x)
		{
			return x - y;
		}
	}
}

int vg_Maps_Find(const vg_maps_table_t *t, const char *name)
{
	int i;

	for (i = 0; i < t->num; i++)
	{
		if (!vg_maps_cmp(t->m[i].name, name))
		{
			return i;
		}
	}
	return -1;
}

static int vg_maps_add(vg_maps_table_t *t, const char *name)
{
	vg_map_t *m;

	if (t->num >= VG_MAPS_MAX || !vg_Maps_ValidName(name))
	{
		return -1;
	}
	m = &t->m[t->num];
	memset(m, 0, sizeof(*m));
	strcpy(m->name, name);          /* length checked by ValidName */
	return t->num++;
}

int vg_Maps_Seen(vg_maps_table_t *t, const char *name, int today)
{
	int i = vg_Maps_Find(t, name);

	if (i < 0)
	{
		if ((i = vg_maps_add(t, name)) < 0)
		{
			return -1;
		}
		t->m[i].on    = 1;
		t->m[i].added = today;
	}
	t->m[i].here = 1;
	return i;
}

int vg_Maps_ParseLine(vg_maps_table_t *t, const char *line)
{
	char     name[VG_MAPS_NAME];
	vg_map_t m;
	int      i;

	memset(&m, 0, sizeof(m));
	/* %63s: VG_MAPS_NAME - 1 */
	if (sscanf(line, "%63s %1d %1d %8d %8d %9d %8d %8d %9d %9d %9d %9d", name, &m.on, &m.pin, &m.from, &m.until, &m.played,
	           &m.last, &m.added, &m.seq, &m.players, &m.good, &m.bad) != 12
	    || m.played < 0 || m.last < 0 || m.added < 0 || m.seq < 0 || m.players < 0 || m.good < 0 || m.bad < 0
	    || !vg_Maps_ValidWindow(m.from, m.until) || vg_Maps_Find(t, name) >= 0 || (i = vg_maps_add(t, name)) < 0)
	{
		return 0;
	}
	strcpy(m.name, name);
	m.on    = m.on ? 1 : 0;
	m.pin   = m.pin ? 1 : 0;
	t->m[i] = m;
	return 1;
}

void vg_Maps_FormatLine(const vg_map_t *m, char out[VG_MAPS_LINE])
{
	/* 63 characters, 11 numbers of at most 11 and the blanks fit. */
	sprintf(out, "%s %d %d %d %d %d %d %d %d %d %d %d\n", m->name, m->on, m->pin, m->from, m->until, m->played, m->last,
	        m->added, m->seq, m->players, m->good, m->bad);
}

void vg_Maps_Started(vg_maps_table_t *t, int i)
{
	int k, max = 0;

	for (k = 0; k < t->num; k++)
	{
		if (k != i && t->m[k].seq > max)
		{
			max = t->m[k].seq;
		}
	}
	/* A restart of the same map changes nothing. */
	if (t->m[i].seq <= max)
	{
		t->m[i].seq = max + 1;
	}
}

int vg_Maps_Next(const vg_maps_table_t *t, int cur, int today)
{
	int i, best = -1;

	for (i = 0; i < t->num; i++)
	{
		if (i == cur || !vg_Maps_Active(&t->m[i], today))
		{
			continue;
		}
		if (best < 0 || t->m[i].seq < t->m[best].seq
		    || (t->m[i].seq == t->m[best].seq && vg_maps_cmp(t->m[i].name, t->m[best].name) < 0))
		{
			best = i;
		}
	}
	return best;
}

int vg_Maps_VoteList(const vg_maps_table_t *t, int cur, int today, int minAge, int (*pick)(void), int *out, int max)
{
	int limit = 0, pass, i, k, n, pins;

	/* The seq above which a map was one of the last minAge before this. */
	for (k = 0; k < minAge; k++)
	{
		int best = 0;

		for (i = 0; i < t->num; i++)
		{
			if (i != cur && t->m[i].seq > best && (!limit || t->m[i].seq < limit))
			{
				best = t->m[i].seq;
			}
		}
		if (!best)
		{
			break;
		}
		limit = best;
	}
	for (pass = 0; pass < 2; pass++)
	{
		n = 0;
		for (i = 0; i < t->num && n < max; i++)
		{
			if (i != cur && t->m[i].pin && vg_Maps_Active(&t->m[i], today))
			{
				out[n++] = i;
			}
		}
		pins = n;
		/* Every map has the same chance, also with far more than max. */
		for (i = 0, k = pins; i < t->num; i++)
		{
			const vg_map_t *m = &t->m[i];
			int            at;

			if (i == cur || m->pin || !vg_Maps_Active(m, today) || (!pass && limit && m->seq >= limit))
			{
				continue;
			}
			k++;
			at = pins + pick() % (k - pins);
			if (n < max)
			{
				out[n] = out[at];
				if (at == n)
				{
					out[n] = i;
				}
				else
				{
					out[at] = i;
				}
				n++;
			}
			else if (at < max)
			{
				out[at] = i;
			}
		}
		if (n > 1)
		{
			break;      /* a choice; otherwise take the recent ones too */
		}
	}
	return n;
}

static int vg_maps_ratingAt(const vg_ratings_t *v, unsigned int id, int map)
{
	int i;

	for (i = 0; i < v->num; i++)
	{
		if (v->r[i].id == id && v->r[i].map == map)
		{
			return i;
		}
	}
	return -1;
}

int vg_Maps_RatingOf(const vg_ratings_t *v, unsigned int id, int map)
{
	int i = vg_maps_ratingAt(v, id, map);

	return i < 0 ? 0 : v->r[i].vote;
}

static void vg_maps_remember(vg_ratings_t *v, unsigned int id, int map, int vote)
{
	/* Full: the oldest one goes. It stays in the total; its player could
	 * rate that map a second time, years later. */
	if (v->num == VG_RATINGS_MAX)
	{
		memmove(&v->r[0], &v->r[1], sizeof(v->r[0]) * (VG_RATINGS_MAX - 1));
		v->num--;
	}
	v->r[v->num].id   = id;
	v->r[v->num].map  = (short)map;
	v->r[v->num].vote = (signed char)vote;
	v->num++;
}

int vg_Maps_Rate(vg_maps_table_t *t, vg_ratings_t *v, unsigned int id, int map, int vote)
{
	int      i;
	vg_map_t *m;

	if (map < 0 || map >= t->num || (vote != 1 && vote != -1))
	{
		return 0;
	}
	m = &t->m[map];
	i = vg_maps_ratingAt(v, id, map);
	if (i >= 0)
	{
		if (v->r[i].vote == vote)
		{
			return 0;
		}
		v->r[i].vote = (signed char)vote;
		if (vote > 0)
		{
			m->bad -= m->bad > 0;
		}
		else
		{
			m->good -= m->good > 0;
		}
	}
	else
	{
		vg_maps_remember(v, id, map, vote);
	}
	if (vote > 0)
	{
		m->good++;
	}
	else
	{
		m->bad++;
	}
	return 1;
}

int vg_Maps_ParseRating(const vg_maps_table_t *t, vg_ratings_t *v, const char *line)
{
	unsigned int id;
	int          vote, map;
	char         name[VG_MAPS_NAME];

	if (sscanf(line, "%8x %63s %2d", &id, name, &vote) != 3 || (vote != 1 && vote != -1)
	    || (map = vg_Maps_Find(t, name)) < 0)
	{
		return 0;
	}
	vg_maps_remember(v, id, map, vote);
	return 1;
}
