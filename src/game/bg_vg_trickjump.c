/*
 * SPDX-License-Identifier: GPL-3.0-or-later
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
 * bg_vg_trickjump.c — SDK-free Trickjump rules, see bg_vg_trickjump.h
 * for the why. C90 and only <string.h>: qagame and cgame compile it,
 * and tests/trickjump/ builds it with -std=c90 -pedantic -Werror.
 *
 * No sprintf / sscanf on purpose (the same rule as the other bg cores):
 * the number formatting and the line parsers below are a few lines
 * each, and keeping libc's printf family out means the file behaves the
 * same in every build (native, 32-bit, the unit test) and can never be
 * handed a format string from a file.
 */

#include <string.h>

#include "bg_vg_trickjump.h"

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/*
 * Every number of the mode as a cvar (owner rule: "every number a
 * cvar"). Names, defaults and clamps live in this one table, so the
 * registration (g_vg_mode_trickjump.c), the reads, the unit test and
 * the docs cannot drift apart. Why these defaults:
 *   falldamage 0, selfdamage 0   the owner's "no damage": a trickjump
 *                server is about the jump, not about dying from it. A
 *                server that wants the stock fall risk switches it on.
 *   saveslots 3   enough for "before the hard jump", "the ledge" and a
 *                spare; 10 at most (a slot is a few floats per player).
 *   savecooldown 1000, loadcooldown 500   a key held down must not turn
 *                into a save / teleport every frame (server load, and
 *                a load spam would look like a stutter to spectators).
 *   saveground 0  saving in the air is useful to practise one jump of a
 *                long chain; the load always stops the movement anyway.
 *   cporder 1, cprequired 1   a time only counts for the whole course:
 *                skipping a checkpoint (or touching them in another
 *                order) must not be a shortcut to a record.
 *   markers 1     zones are invisible map brushes otherwise.
 *   stamina 1     trickjumps chain sprint jumps; an empty stamina bar
 *                after three jumps is a fight mechanic, not a jump one.
 *   bots 0        Omni-bot has no idea of a course and would only run
 *                around in the way (owner plan: bots off by default).
 *   zonesize 64, zoneheight 128   a 128 x 128 x 128 box: a player
 *                (32 wide, 72 tall) fits with room to stand still.
 *   toplist 10, announce 1   the usual top ten; records to everybody,
 *                personal bests only to the player (2 = every finish).
 * The cup default does not matter (a cup server never runs a mode).
 */
static const vg_tj_setting_def_t s_vg_tj_settings[VG_TJ_NUM_SETTINGS] =
{
	{ "vg_mode_trickjump_falldamage",   "0",    0, 1     },
	{ "vg_mode_trickjump_selfdamage",   "0",    0, 1     },
	{ "vg_mode_trickjump_saveslots",    "3",    0, VG_TJ_MAX_SLOTS },
	{ "vg_mode_trickjump_savecooldown", "1000", 0, 60000 },
	{ "vg_mode_trickjump_loadcooldown", "500",  0, 60000 },
	{ "vg_mode_trickjump_saveground",   "0",    0, 1     },
	{ "vg_mode_trickjump_cporder",      "1",    0, 1     },
	{ "vg_mode_trickjump_cprequired",   "1",    0, 1     },
	{ "vg_mode_trickjump_markers",      "1",    0, 1     },
	{ "vg_mode_trickjump_stamina",      "1",    0, 1     },
	{ "vg_mode_trickjump_bots",         "0",    0, 1     },
	{ "vg_mode_trickjump_zonesize",     "64",   8, 2048  },
	{ "vg_mode_trickjump_zoneheight",   "128",  16, 4096 },
	{ "vg_mode_trickjump_toplist",      "10",   1, 50    },
	{ "vg_mode_trickjump_announce",     "1",    0, 2     },
	/* v0.22.0 map clock (bg_vg_mode.h "Map clock"): -1 = the map's own
	 * timelimit, the behaviour before; servers opt in to 0 / N. Appended
	 * last so every older index (and the docs order) stays. */
	{ "vg_mode_trickjump_maptime", "-1", -1, 1440 },
	/* Runners pass through each other: somebody practising on the course
	 * must not be able to stand in the way of a record. */
	{ "vg_mode_trickjump_ghost", "1", 0, 1 }
};

const vg_tj_setting_def_t *vg_TJ_Setting(int i)
{
	return (i >= 0 && i < VG_TJ_NUM_SETTINGS) ? &s_vg_tj_settings[i] : NULL;
}

int vg_TJ_Clamp(int i, int value)
{
	const vg_tj_setting_def_t *d = vg_TJ_Setting(i);

	if (!d)
	{
		return 0;
	}
	if (value < d->min)
	{
		return d->min;
	}
	if (value > d->max)
	{
		return d->max;
	}
	return value;
}

/* ------------------------------------------------------------------ */
/* Small text helpers (no printf family, see the file comment)        */
/* ------------------------------------------------------------------ */

/** Append a decimal integer at out[*n]; 0 when it does not fit. */
static int vg_tj_putInt(char *out, int size, int *n, int v)
{
	char         tmp[12];
	int          len = 0, neg = 0;
	unsigned int u;

	if (v < 0)
	{
		neg = 1;
		/* Unsigned negation: also right for the most negative int. */
		u = 0u - (unsigned int)v;
	}
	else
	{
		u = (unsigned int)v;
	}
	do
	{
		tmp[len++] = (char)('0' + (int)(u % 10u));
		u         /= 10u;
	}
	while (u && len < (int)sizeof(tmp));
	if (*n + len + neg + 1 > size)
	{
		return 0;
	}
	if (neg)
	{
		out[(*n)++] = '-';
	}
	while (len > 0)
	{
		out[(*n)++] = tmp[--len];
	}
	out[*n] = '\0';
	return 1;
}

/** Append a string at out[*n]; 0 when it does not fit. */
static int vg_tj_putStr(char *out, int size, int *n, const char *s)
{
	int len = (int)strlen(s);

	if (*n + len + 1 > size)
	{
		return 0;
	}
	memcpy(out + *n, s, (size_t)len);
	*n     += len;
	out[*n] = '\0';
	return 1;
}

/** Append a number with at least two digits (the "05" of 1:05.123). */
static int vg_tj_put2(char *out, int size, int *n, int v)
{
	if (v < 10 && !vg_tj_putStr(out, size, n, "0"))
	{
		return 0;
	}
	return vg_tj_putInt(out, size, n, v);
}

/** Skip blanks and tabs (never a line end). */
static const char *vg_tj_skipBlank(const char *p)
{
	while (*p == ' ' || *p == '\t')
	{
		p++;
	}
	return p;
}

/**
 * Read one decimal integer after optional blanks. At most 10 digits and
 * within int range; returns the position after it, NULL when there is
 * no number or it is followed by something other than a blank / the end
 * of the line.
 */
static const char *vg_tj_getInt(const char *p, int *v)
{
	int  neg = 0, digits = 0;
	long acc = 0;

	p = vg_tj_skipBlank(p);
	if (*p == '-')
	{
		neg = 1;
		p++;
	}
	while (*p >= '0' && *p <= '9')
	{
		if (++digits > 10)
		{
			return NULL;
		}
		acc = acc * 10 + (*p - '0');
		if (acc > 2147483647L)
		{
			return NULL;
		}
		p++;
	}
	if (!digits || (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n'))
	{
		return NULL;
	}
	*v = neg ? -(int)acc : (int)acc;
	return p;
}

/** Read one word (letters, digits, '_') into out; NULL when there is none. */
static const char *vg_tj_getWord(const char *p, char *out, int size)
{
	int n = 0;

	p = vg_tj_skipBlank(p);
	while ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_')
	{
		if (n + 1 >= size)
		{
			return NULL;
		}
		out[n++] = *p++;
	}
	out[n] = '\0';
	return n ? p : NULL;
}

/** Only blanks up to the end of the line? */
static int vg_tj_lineEnds(const char *p)
{
	p = vg_tj_skipBlank(p);
	return *p == '\0' || *p == '\r' || *p == '\n';
}

/** Copy the line starting at p (without its end) into buf; returns the next line. */
static const char *vg_tj_nextLine(const char *p, char *buf, int size)
{
	int n = 0;

	while (*p && *p != '\n')
	{
		if (n + 1 < size)
		{
			buf[n++] = *p;
		}
		p++;
	}
	/* A line longer than the buffer is cut: it then fails its own
	 * parser (missing fields) instead of spilling into the next one. */
	while (n > 0 && buf[n - 1] == '\r')
	{
		n--;
	}
	buf[n] = '\0';
	return *p == '\n' ? p + 1 : p;
}

static int vg_tj_lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

static int vg_tj_strieq(const char *a, const char *b)
{
	while (*a && *b)
	{
		if (vg_tj_lower((unsigned char)*a) != vg_tj_lower((unsigned char)*b))
		{
			return 0;
		}
		a++;
		b++;
	}
	return *a == *b;
}

/* ------------------------------------------------------------------ */
/* Zones and the course                                               */
/* ------------------------------------------------------------------ */

const char *vg_TJ_ZoneWord(int type)
{
	switch (type)
	{
	case VG_TJ_ZONE_START:  return "start";
	case VG_TJ_ZONE_FINISH: return "finish";
	case VG_TJ_ZONE_CP:     return "cp";
	default:                return "?";
	}
}

void vg_TJ_CourseClear(vg_tj_course_t *c)
{
	memset(c, 0, sizeof(*c));
}

int vg_TJ_CourseFind(const vg_tj_course_t *c, int type, int num)
{
	int i;

	if (type != VG_TJ_ZONE_CP)
	{
		num = 0;   /* start and finish have no number */
	}
	for (i = 0; i < c->n; i++)
	{
		if (c->z[i].type == type && c->z[i].num == num)
		{
			return i;
		}
	}
	return -1;
}

int vg_TJ_CourseSet(vg_tj_course_t *c, int type, int num, const int a[3], const int b[3])
{
	vg_tj_zone_t z;
	int          i, k;

	if (type != VG_TJ_ZONE_START && type != VG_TJ_ZONE_FINISH && type != VG_TJ_ZONE_CP)
	{
		return 0;
	}
	if (type == VG_TJ_ZONE_CP && (num < 1 || num > VG_TJ_MAX_CPS))
	{
		return 0;
	}
	z.type = type;
	z.num  = type == VG_TJ_ZONE_CP ? num : 0;
	for (k = 0; k < 3; k++)
	{
		if (a[k] < -VG_TJ_COORD_MAX || a[k] > VG_TJ_COORD_MAX || b[k] < -VG_TJ_COORD_MAX || b[k] > VG_TJ_COORD_MAX)
		{
			return 0;
		}
		z.mins[k] = a[k] < b[k] ? a[k] : b[k];
		z.maxs[k] = a[k] < b[k] ? b[k] : a[k];
		/* A flat box (a plane) can be stepped over between two moves
		 * only by luck; at least one unit thick on every axis. */
		if (z.maxs[k] - z.mins[k] < 1)
		{
			return 0;
		}
	}
	i = vg_TJ_CourseFind(c, type, z.num);
	if (i < 0)
	{
		/* Cannot overflow: one start, one finish, MAX_CPS numbers. */
		if (c->n >= VG_TJ_MAX_ZONES)
		{
			return 0;
		}
		i = c->n++;
	}
	c->z[i] = z;
	return 1;
}

int vg_TJ_CourseDel(vg_tj_course_t *c, int type, int num)
{
	int i = vg_TJ_CourseFind(c, type, num);

	if (i < 0)
	{
		return 0;
	}
	for (; i < c->n - 1; i++)
	{
		c->z[i] = c->z[i + 1];
	}
	c->n--;
	return 1;
}

int vg_TJ_CourseReady(const vg_tj_course_t *c)
{
	return vg_TJ_CourseFind(c, VG_TJ_ZONE_START, 0) >= 0 && vg_TJ_CourseFind(c, VG_TJ_ZONE_FINISH, 0) >= 0;
}

int vg_TJ_CourseCpMask(const vg_tj_course_t *c)
{
	int i, m = 0;

	for (i = 0; i < c->n; i++)
	{
		if (c->z[i].type == VG_TJ_ZONE_CP && c->z[i].num >= 1 && c->z[i].num <= VG_TJ_MAX_CPS)
		{
			m |= 1 << (c->z[i].num - 1);
		}
	}
	return m;
}

int vg_TJ_CourseCpCount(const vg_tj_course_t *c)
{
	int m = vg_TJ_CourseCpMask(c), n = 0;

	while (m)
	{
		n += m & 1;
		m  = (int)((unsigned int)m >> 1);
	}
	return n;
}

/** FNV-1a over the 4 bytes of an int (little-endian order, fixed on
 *  every platform: the hash names a file, it must not depend on the
 *  build). */
static unsigned int vg_tj_fnvInt(unsigned int h, int v)
{
	unsigned int u = (unsigned int)v;
	int          i;

	for (i = 0; i < 4; i++)
	{
		h ^= (u >> (8 * i)) & 0xffu;
		h *= 16777619u;
		h &= 0xffffffffu;   /* unsigned int may be wider than 32 bits */
	}
	return h;
}

unsigned int vg_TJ_CourseHash(const vg_tj_course_t *c)
{
	unsigned int h = 2166136261u;
	int          order, k, i, any = 0;

	/* The fixed order start, finish, cp 1..MAX: the same zones give the
	 * same hash however they were placed (a file written by hand in
	 * another line order included). */
	for (order = 0; order < VG_TJ_MAX_CPS + 2; order++)
	{
		int type = order == 0 ? VG_TJ_ZONE_START : (order == 1 ? VG_TJ_ZONE_FINISH : VG_TJ_ZONE_CP);
		int num  = order >= 2 ? order - 1 : 0;

		i = vg_TJ_CourseFind(c, type, num);
		if (i < 0)
		{
			continue;
		}
		any = 1;
		h   = vg_tj_fnvInt(h, type);
		h   = vg_tj_fnvInt(h, num);
		for (k = 0; k < 3; k++)
		{
			h = vg_tj_fnvInt(h, c->z[i].mins[k]);
			h = vg_tj_fnvInt(h, c->z[i].maxs[k]);
		}
	}
	if (!any)
	{
		return 0;
	}
	/* 0 means "no course" to the callers. */
	return h ? h : 1u;
}

void vg_TJ_HashHex(unsigned int h, char out[9])
{
	static const char hex[] = "0123456789abcdef";
	int               i;

	for (i = 0; i < 8; i++)
	{
		out[i] = hex[(h >> (28 - 4 * i)) & 0xfu];
	}
	out[8] = '\0';
}

int vg_TJ_CourseParse(const char *text, vg_tj_course_t *c, int *bad)
{
	char       line[256], word[16];
	const char *p, *q;
	int        type, num, a[3], b[3], k, nbad = 0;

	p = text ? text : "";
	while (*p)
	{
		p = vg_tj_nextLine(p, line, sizeof(line));
		q = vg_tj_skipBlank(line);
		if (!*q || *q == '#' || (q[0] == '/' && q[1] == '/'))
		{
			continue;
		}
		q = vg_tj_getWord(q, word, sizeof(word));
		if (!q)
		{
			nbad++;
			continue;
		}
		num = 0;
		if (vg_tj_strieq(word, "start"))
		{
			type = VG_TJ_ZONE_START;
		}
		else if (vg_tj_strieq(word, "finish"))
		{
			type = VG_TJ_ZONE_FINISH;
		}
		else if (vg_tj_strieq(word, "cp"))
		{
			type = VG_TJ_ZONE_CP;
			q    = vg_tj_getInt(q, &num);
		}
		else
		{
			nbad++;
			continue;
		}
		for (k = 0; q && k < 3; k++)
		{
			q = vg_tj_getInt(q, &a[k]);
		}
		for (k = 0; q && k < 3; k++)
		{
			q = vg_tj_getInt(q, &b[k]);
		}
		if (!q || !vg_tj_lineEnds(q) || !vg_TJ_CourseSet(c, type, num, a, b))
		{
			nbad++;
		}
	}
	if (bad)
	{
		*bad = nbad;
	}
	return c->n;
}

int vg_TJ_ZoneLine(const vg_tj_course_t *c, int i, char *out, int size)
{
	int n = 0, k, ok;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (i < 0 || i >= c->n)
	{
		return 0;
	}
	ok = vg_tj_putStr(out, size, &n, vg_TJ_ZoneWord(c->z[i].type));
	if (ok && c->z[i].type == VG_TJ_ZONE_CP)
	{
		ok = vg_tj_putStr(out, size, &n, " ") && vg_tj_putInt(out, size, &n, c->z[i].num);
	}
	for (k = 0; ok && k < 3; k++)
	{
		ok = vg_tj_putStr(out, size, &n, " ") && vg_tj_putInt(out, size, &n, c->z[i].mins[k]);
	}
	for (k = 0; ok && k < 3; k++)
	{
		ok = vg_tj_putStr(out, size, &n, " ") && vg_tj_putInt(out, size, &n, c->z[i].maxs[k]);
	}
	ok = ok && vg_tj_putStr(out, size, &n, "\n");
	if (!ok)
	{
		out[0] = '\0';
		return 0;
	}
	return n;
}

/* ------------------------------------------------------------------ */
/* Hit tests and timer maths                                          */
/* ------------------------------------------------------------------ */

int vg_TJ_BoxTouch(const vg_tj_zone_t *z, const float org[3], const float mins[3], const float maxs[3])
{
	int k;

	for (k = 0; k < 3; k++)
	{
		if (org[k] + maxs[k] < (float)z->mins[k] || org[k] + mins[k] > (float)z->maxs[k])
		{
			return 0;
		}
	}
	return 1;
}

int vg_TJ_SegmentHit(const vg_tj_zone_t *z, const float p0[3], const float p1[3], const float mins[3],
                     const float maxs[3], float *tIn, float *tOut)
{
	float lo, hi, d, a, b, t0 = 0.f, t1 = 1.f, tmp;
	int   k;

	for (k = 0; k < 3; k++)
	{
		/* The zone grown by the player box: the ORIGIN is in this box
		 * exactly when the player box touches the zone. */
		lo = (float)z->mins[k] - maxs[k];
		hi = (float)z->maxs[k] - mins[k];
		d  = p1[k] - p0[k];
		if (d > -1e-6f && d < 1e-6f)
		{
			/* No movement on this axis: inside the slab the whole move
			 * or never. */
			if (p0[k] < lo || p0[k] > hi)
			{
				return 0;
			}
			continue;
		}
		a = (lo - p0[k]) / d;
		b = (hi - p0[k]) / d;
		if (a > b)
		{
			tmp = a;
			a   = b;
			b   = tmp;
		}
		if (a > t0)
		{
			t0 = a;
		}
		if (b < t1)
		{
			t1 = b;
		}
		if (t0 > t1)
		{
			return 0;
		}
	}
	if (tIn)
	{
		*tIn = t0;
	}
	if (tOut)
	{
		*tOut = t1;
	}
	return 1;
}

int vg_TJ_LerpTime(int t0, int t1, float f)
{
	float d;

	if (t1 <= t0)
	{
		return t0;
	}
	if (f < 0.f)
	{
		f = 0.f;
	}
	if (f > 1.f)
	{
		f = 1.f;
	}
	/* Only the (small) difference goes through the float: a level time
	 * of hours would lose milliseconds as a float of its own. */
	d = f * (float)(t1 - t0) + .5f;
	return t0 + (int)d;
}

int vg_TJ_FormatTime(int ms, char *out, int size)
{
	int n = 0, h, m, s, ok;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (ms < 0)
	{
		return vg_tj_putStr(out, size, &n, "-:--.---") ? n : 0;
	}
	h  = ms / 3600000;
	m  = (ms / 60000) % 60;
	s  = (ms / 1000) % 60;
	ms = ms % 1000;
	if (h > 0)
	{
		ok = vg_tj_putInt(out, size, &n, h) && vg_tj_putStr(out, size, &n, ":") && vg_tj_put2(out, size, &n, m);
	}
	else
	{
		ok = vg_tj_putInt(out, size, &n, m);
	}
	ok = ok && vg_tj_putStr(out, size, &n, ":") && vg_tj_put2(out, size, &n, s) && vg_tj_putStr(out, size, &n, ".");
	ok = ok && (ms >= 100 || vg_tj_putStr(out, size, &n, ms >= 10 ? "0" : "00")) && vg_tj_putInt(out, size, &n, ms);
	if (!ok)
	{
		out[0] = '\0';
		return 0;
	}
	return n;
}

int vg_TJ_FormatDiff(int ms, char *out, int size)
{
	int n = 0, a, ok;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (ms == VG_TJ_NODIFF)
	{
		return 0;
	}
	a  = ms < 0 ? -ms : ms;
	/* Zero counts as "+": a tie is no gain. */
	ok = vg_tj_putStr(out, size, &n, ms < 0 ? "-" : "+");
	if (ok && a >= 60000)
	{
		char t[24];

		ok = vg_TJ_FormatTime(a, t, sizeof(t)) && vg_tj_putStr(out, size, &n, t);
	}
	else if (ok)
	{
		ok = vg_tj_putInt(out, size, &n, a / 1000) && vg_tj_putStr(out, size, &n, ".")
		     && ((a % 1000) >= 100 || vg_tj_putStr(out, size, &n, (a % 1000) >= 10 ? "0" : "00"))
		     && vg_tj_putInt(out, size, &n, a % 1000);
	}
	if (!ok)
	{
		out[0] = '\0';
		return 0;
	}
	return n;
}

/* ------------------------------------------------------------------ */
/* Runs                                                               */
/* ------------------------------------------------------------------ */

void vg_TJ_RunReset(vg_tj_run_t *r)
{
	memset(r, 0, sizeof(*r));
	r->state = VG_TJ_RUN_IDLE;
}

/** Forget the checkpoints of a run (a new start). */
static void vg_tj_runClearCps(vg_tj_run_t *r)
{
	int i;

	r->cpMask = 0;
	for (i = 0; i < VG_TJ_MAX_CPS; i++)
	{
		r->cpTime[i] = -1;
	}
}

int vg_TJ_RunStep(vg_tj_run_t *r, const vg_tj_course_t *c, const float p0[3], const float p1[3],
                  const float mins[3], const float maxs[3], int t0, int t1, int cpOrder, int cpRequired,
                  vg_tj_step_t *out)
{
	int   si, fi, n, i, need, endInStart, hitS;
	float sIn = 0.f, sOut = 0.f, from = 0.f, fIn = 0.f, fOut = 0.f, cIn = 0.f, cOut = 0.f;

	memset(out, 0, sizeof(*out));
	si = vg_TJ_CourseFind(c, VG_TJ_ZONE_START, 0);
	fi = vg_TJ_CourseFind(c, VG_TJ_ZONE_FINISH, 0);
	if (si < 0 || fi < 0)
	{
		/* No course (an admin deleted a zone mid-run): nothing times. */
		if (r->state == VG_TJ_RUN_RUNNING)
		{
			out->events |= VG_TJ_EV_CANCEL;
		}
		if (r->state != VG_TJ_RUN_IDLE)
		{
			out->events |= VG_TJ_EV_IDLE;
		}
		vg_TJ_RunReset(r);
		return out->events;
	}

	endInStart = vg_TJ_BoxTouch(&c->z[si], p1, mins, maxs);
	hitS       = vg_TJ_SegmentHit(&c->z[si], p0, p1, mins, maxs, &sIn, &sOut);

	if (r->state == VG_TJ_RUN_RUNNING)
	{
		if (endInStart)
		{
			/* Back at the start: the run is given up, the next leave
			 * starts a fresh one (the usual "restart by walking back"). */
			vg_tj_runClearCps(r);
			r->state    = VG_TJ_RUN_ARMED;
			r->inFinish = 0;
			out->events = VG_TJ_EV_CANCEL | VG_TJ_EV_ARMED;
			return out->events;
		}
		if (hitS)
		{
			/* Through the start zone within one move (very fast, or a
			 * thin zone): a fresh run from where it was left. */
			vg_tj_runClearCps(r);
			r->start     = vg_TJ_LerpTime(t0, t1, sOut);
			from         = sOut;
			out->events |= VG_TJ_EV_CANCEL | VG_TJ_EV_START;
		}
	}
	else
	{
		if (endInStart)
		{
			if (r->state != VG_TJ_RUN_ARMED)
			{
				out->events |= VG_TJ_EV_ARMED;
			}
			r->state    = VG_TJ_RUN_ARMED;
			r->inFinish = 0;
			return out->events;
		}
		if (!hitS)
		{
			/* Not at the start and did not pass it: a teleport out of the
			 * start zone (/load, a respawn) gives no run. */
			if (r->state == VG_TJ_RUN_ARMED)
			{
				out->events |= VG_TJ_EV_IDLE;
			}
			r->state = VG_TJ_RUN_IDLE;
			return out->events;
		}
		/* Left the start zone during this move: the timer starts at the
		 * fraction where the player box stopped touching it. */
		vg_tj_runClearCps(r);
		r->state     = VG_TJ_RUN_RUNNING;
		r->start     = vg_TJ_LerpTime(t0, t1, sOut);
		r->inFinish  = 0;
		from         = sOut;
		out->events |= VG_TJ_EV_START;
	}

	/* RUNNING from here. A run that outlives any sane course (a player
	 * left standing for hours) is void, so a time can never overflow. */
	if (t1 - r->start > VG_TJ_MAX_RUN_MS)
	{
		vg_TJ_RunReset(r);
		out->events |= VG_TJ_EV_CANCEL | VG_TJ_EV_IDLE;
		return out->events;
	}

	/* Checkpoints in number order: in order mode a checkpoint counts only
	 * when every lower checkpoint of the course was reached, and going up
	 * the numbers lets two checkpoints passed in one move count both. */
	need = vg_TJ_CourseCpMask(c);
	for (n = 1; n <= VG_TJ_MAX_CPS; n++)
	{
		int bit = 1 << (n - 1);
		int lower = need & (bit - 1);

		i = vg_TJ_CourseFind(c, VG_TJ_ZONE_CP, n);
		if (i < 0 || (r->cpMask & bit))
		{
			continue;
		}
		if (cpOrder && (r->cpMask & lower) != lower)
		{
			continue;
		}
		if (!vg_TJ_SegmentHit(&c->z[i], p0, p1, mins, maxs, &cIn, &cOut) || cOut < from)
		{
			continue;   /* not touched, or only before the run began */
		}
		r->cpMask   |= bit;
		r->cpTime[n - 1] = vg_TJ_LerpTime(t0, t1, cIn > from ? cIn : from) - r->start;
		if (r->cpTime[n - 1] < 0)
		{
			r->cpTime[n - 1] = 0;
		}
		out->cpNum[out->ncps]   = n;
		out->cpSplit[out->ncps] = r->cpTime[n - 1];
		out->ncps++;
		out->events |= VG_TJ_EV_CP;
	}

	/* The finish. */
	if (!vg_TJ_SegmentHit(&c->z[fi], p0, p1, mins, maxs, &fIn, &fOut) || fOut < from)
	{
		r->inFinish = 0;
		return out->events;
	}
	need = cpRequired ? need : 0;
	if ((r->cpMask & need) != need)
	{
		/* Touching the finish without every checkpoint: once per touch,
		 * the run goes on (he can still fetch the missing ones). */
		if (!r->inFinish)
		{
			out->events |= VG_TJ_EV_MISSED;
			out->missing = need & ~r->cpMask;
		}
		r->inFinish = 1;
		return out->events;
	}
	out->finishMs = vg_TJ_LerpTime(t0, t1, fIn > from ? fIn : from) - r->start;
	if (out->finishMs < 0)
	{
		out->finishMs = 0;
	}
	out->events |= VG_TJ_EV_FINISH;
	r->state     = VG_TJ_RUN_IDLE;
	r->inFinish  = 1;
	return out->events;
}

/* ------------------------------------------------------------------ */
/* Save slots                                                         */
/* ------------------------------------------------------------------ */

void vg_TJ_SavesClear(vg_tj_saves_t *s)
{
	memset(s, 0, sizeof(*s));
}

/** The common checks of /save and /load; *idx receives the 0-based slot. */
static int vg_tj_slotCheck(int slot, int slots, int now, int last, int cooldown, int *idx, int *wait)
{
	if (wait)
	{
		*wait = 0;
	}
	if (slots <= 0)
	{
		return VG_TJ_SL_OFF;
	}
	if (slots > VG_TJ_MAX_SLOTS)
	{
		slots = VG_TJ_MAX_SLOTS;
	}
	if (slot == 0)
	{
		slot = 1;   /* "/save" without a number = slot 1 */
	}
	if (slot < 1 || slot > slots)
	{
		return VG_TJ_SL_BADSLOT;
	}
	/* last 0 = never used; now < last = a map_restart reset the clock. */
	if (last && now >= last && now - last < cooldown)
	{
		if (wait)
		{
			*wait = cooldown - (now - last);
		}
		return VG_TJ_SL_COOLDOWN;
	}
	*idx = slot - 1;
	return VG_TJ_SL_OK;
}

int vg_TJ_Save(vg_tj_saves_t *s, int slot, int slots, int now, int cooldown, int onGround, int needGround,
               const float origin[3], const float angles[3], int ducked, int *wait)
{
	int idx = 0, r, k;

	r = vg_tj_slotCheck(slot, slots, now, s->lastSave, cooldown, &idx, wait);
	if (r != VG_TJ_SL_OK)
	{
		return r;
	}
	if (needGround && !onGround)
	{
		return VG_TJ_SL_AIR;
	}
	for (k = 0; k < 3; k++)
	{
		s->s[idx].origin[k] = origin[k];
		s->s[idx].angles[k] = angles[k];
	}
	s->s[idx].ducked = ducked ? 1 : 0;
	s->s[idx].used   = 1;
	s->lastSave      = now ? now : 1;
	return VG_TJ_SL_OK;
}

int vg_TJ_Load(vg_tj_saves_t *s, int slot, int slots, int now, int cooldown, vg_tj_slot_t *out, int *wait)
{
	int idx = 0, r;

	r = vg_tj_slotCheck(slot, slots, now, s->lastLoad, cooldown, &idx, wait);
	if (r != VG_TJ_SL_OK)
	{
		return r;
	}
	if (!s->s[idx].used)
	{
		return VG_TJ_SL_EMPTY;
	}
	*out        = s->s[idx];
	s->lastLoad = now ? now : 1;
	return VG_TJ_SL_OK;
}

/* ------------------------------------------------------------------ */
/* Records                                                            */
/* ------------------------------------------------------------------ */

void vg_TJ_TableClear(vg_tj_table_t *t, unsigned int hash)
{
	memset(t, 0, sizeof(*t));
	t->hash = hash;
}

int vg_TJ_RecFind(const vg_tj_table_t *t, const char *id)
{
	int i;

	for (i = 0; id && id[0] && i < t->n; i++)
	{
		if (vg_tj_strieq(t->r[i].id, id))
		{
			return i;
		}
	}
	return -1;
}

/** A storable id: 1..VG_TJ_ID_LEN hex digits. */
static int vg_tj_validId(const char *id)
{
	int n = 0;

	if (!id)
	{
		return 0;
	}
	while (id[n])
	{
		int ch = vg_tj_lower((unsigned char)id[n]);

		if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f')) || ++n > VG_TJ_ID_LEN)
		{
			return 0;
		}
	}
	return n > 0;
}

void vg_TJ_CleanName(const char *in, char *out, int size)
{
	int n = 0;

	if (size <= 0)
	{
		return;
	}
	while (in && *in && n < size - 1 && n < VG_TJ_NAME_LEN)
	{
		unsigned char ch = (unsigned char)*in++;

		/* The file is line based and the name goes into quoted server
		 * commands ("vgtjb ... \"name\""): no line ends, quotes,
		 * backslashes, command separators or printf percent signs. */
		out[n++] = (ch < 32 || ch == 127 || ch == '"' || ch == '\\' || ch == ';' || ch == '%') ? '_' : (char)ch;
	}
	out[n] = '\0';
	if (!n && size > 1)
	{
		out[0] = '?';
		out[1] = '\0';
	}
}

int vg_TJ_RecSubmit(vg_tj_table_t *t, const char *id, const char *name, int ms, int date, int ncp, const int *cp,
                    int *prevPb, int *prevSr, int *rank)
{
	vg_tj_rec_t rec;
	int         i, pos, k, flags;

	if (prevPb)
	{
		*prevPb = VG_TJ_NOTIME;
	}
	if (prevSr)
	{
		*prevSr = t->n > 0 ? t->r[0].ms : VG_TJ_NOTIME;
	}
	if (rank)
	{
		*rank = 0;
	}
	if (!vg_tj_validId(id) || ms < 0 || ms > VG_TJ_MAX_RUN_MS)
	{
		return 0;
	}
	i = vg_TJ_RecFind(t, id);
	if (i >= 0)
	{
		if (prevPb)
		{
			*prevPb = t->r[i].ms;
		}
		if (ms >= t->r[i].ms)
		{
			/* Not better than his best: nothing changes. */
			if (rank)
			{
				*rank = i + 1;
			}
			return 0;
		}
		/* Take the old record out; the new one goes in at its place. */
		for (k = i; k < t->n - 1; k++)
		{
			t->r[k] = t->r[k + 1];
		}
		t->n--;
	}
	/* First index with a slower time: equal times stay ahead (the
	 * earlier one keeps its place). */
	pos = t->n;
	for (k = 0; k < t->n; k++)
	{
		if (t->r[k].ms > ms)
		{
			pos = k;
			break;
		}
	}
	if (t->n >= VG_TJ_MAX_RECORDS)
	{
		if (pos >= VG_TJ_MAX_RECORDS)
		{
			return 0;   /* slower than the slowest of a full table */
		}
		t->n = VG_TJ_MAX_RECORDS - 1;   /* drop the slowest */
	}

	memset(&rec, 0, sizeof(rec));
	for (k = 0; id[k] && k < VG_TJ_ID_LEN; k++)
	{
		rec.id[k] = (char)vg_tj_lower((unsigned char)id[k]);
	}
	vg_TJ_CleanName(name, rec.name, sizeof(rec.name));
	rec.ms   = ms;
	rec.date = date;
	rec.ncp  = (ncp < 0) ? 0 : (ncp > VG_TJ_MAX_CPS ? VG_TJ_MAX_CPS : ncp);
	for (k = 0; k < VG_TJ_MAX_CPS; k++)
	{
		rec.cp[k] = (cp && k < rec.ncp && cp[k] >= 0 && cp[k] <= VG_TJ_MAX_RUN_MS) ? cp[k] : -1;
	}
	for (k = t->n; k > pos; k--)
	{
		t->r[k] = t->r[k - 1];
	}
	t->r[pos] = rec;
	t->n++;

	flags = VG_TJ_REC_PB | VG_TJ_REC_STORED;
	if (pos == 0 && (!prevSr || *prevSr == VG_TJ_NOTIME || ms < *prevSr))
	{
		flags |= VG_TJ_REC_SERVER;
	}
	if (rank)
	{
		*rank = pos + 1;
	}
	return flags;
}

int vg_TJ_RecHeader(const vg_tj_table_t *t, char *out, int size)
{
	char hex[9];
	int  n = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	vg_TJ_HashHex(t->hash, hex);
	if (!vg_tj_putStr(out, size, &n, "// VanguardMod Trickjump records (vgtjr 1)\ncourse ")
	    || !vg_tj_putStr(out, size, &n, hex) || !vg_tj_putStr(out, size, &n, "\n"))
	{
		out[0] = '\0';
		return 0;
	}
	return n;
}

int vg_TJ_RecLine(const vg_tj_table_t *t, int i, char *out, int size)
{
	const vg_tj_rec_t *r;
	int               n = 0, k, ok;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (i < 0 || i >= t->n)
	{
		return 0;
	}
	r  = &t->r[i];
	ok = vg_tj_putStr(out, size, &n, "rec ") && vg_tj_putInt(out, size, &n, r->ms) && vg_tj_putStr(out, size, &n, " ")
	     && vg_tj_putInt(out, size, &n, r->date) && vg_tj_putStr(out, size, &n, " ") && vg_tj_putInt(out, size, &n, r->ncp);
	for (k = 0; ok && k < r->ncp; k++)
	{
		ok = vg_tj_putStr(out, size, &n, " ") && vg_tj_putInt(out, size, &n, r->cp[k]);
	}
	ok = ok && vg_tj_putStr(out, size, &n, " ") && vg_tj_putStr(out, size, &n, r->id) && vg_tj_putStr(out, size, &n, " ")
	     && vg_tj_putStr(out, size, &n, r->name) && vg_tj_putStr(out, size, &n, "\n");
	if (!ok)
	{
		out[0] = '\0';
		return 0;
	}
	return n;
}

/** Parse 1..8 hex digits up to the end of the line. */
static int vg_tj_getHex(const char *p, unsigned int *v)
{
	int          n = 0;
	unsigned int acc = 0;

	p = vg_tj_skipBlank(p);
	for (;; p++)
	{
		int ch = vg_tj_lower((unsigned char)*p);

		if (ch >= '0' && ch <= '9')
		{
			acc = (acc << 4) | (unsigned int)(ch - '0');
		}
		else if (ch >= 'a' && ch <= 'f')
		{
			acc = (acc << 4) | (unsigned int)(ch - 'a' + 10);
		}
		else
		{
			break;
		}
		if (++n > 8)
		{
			return 0;
		}
	}
	if (!n || !vg_tj_lineEnds(p))
	{
		return 0;
	}
	*v = acc & 0xffffffffu;
	return 1;
}

int vg_TJ_RecParse(const char *text, vg_tj_table_t *t, int *bad, int *foreign)
{
	char         line[512], word[16], id[VG_TJ_ID_LEN + 2];
	const char   *p, *q;
	int          ms, date, ncp, cp[VG_TJ_MAX_CPS], k, nbad = 0, loaded = 0, idn;
	unsigned int h;

	if (bad)
	{
		*bad = 0;
	}
	if (foreign)
	{
		*foreign = 0;
	}
	p = text ? text : "";
	while (*p)
	{
		p = vg_tj_nextLine(p, line, sizeof(line));
		q = vg_tj_skipBlank(line);
		if (!*q || *q == '#' || (q[0] == '/' && q[1] == '/'))
		{
			continue;
		}
		q = vg_tj_getWord(q, word, sizeof(word));
		if (q && vg_tj_strieq(word, "course"))
		{
			if (!vg_tj_getHex(q, &h))
			{
				nbad++;
				continue;
			}
			if (h != t->hash)
			{
				/* The file belongs to other zones: nothing of it may mix
				 * with this course's times. */
				vg_TJ_TableClear(t, t->hash);
				if (foreign)
				{
					*foreign = 1;
				}
				if (bad)
				{
					*bad = nbad;
				}
				return 0;
			}
			continue;
		}
		if (!q || !vg_tj_strieq(word, "rec"))
		{
			nbad++;
			continue;
		}
		q = vg_tj_getInt(q, &ms);
		q = q ? vg_tj_getInt(q, &date) : NULL;
		q = q ? vg_tj_getInt(q, &ncp) : NULL;
		if (!q || ncp < 0 || ncp > VG_TJ_MAX_CPS)
		{
			nbad++;
			continue;
		}
		for (k = 0; q && k < ncp; k++)
		{
			q = vg_tj_getInt(q, &cp[k]);
		}
		if (!q)
		{
			nbad++;
			continue;
		}
		/* The id: hex digits up to the next blank. */
		q   = vg_tj_skipBlank(q);
		idn = 0;
		while (*q && *q != ' ' && *q != '\t' && idn < (int)sizeof(id) - 1)
		{
			id[idn++] = *q++;
		}
		id[idn] = '\0';
		if (*q != ' ' && *q != '\t')
		{
			nbad++;   /* no name after the id, or an over-long id */
			continue;
		}
		q = vg_tj_skipBlank(q);
		/* The name is the rest of the line (it may contain blanks). */
		if (!vg_tj_validId(id) || !*q)
		{
			nbad++;
			continue;
		}
		if (vg_TJ_RecSubmit(t, id, q, ms, date, ncp, cp, NULL, NULL, NULL) & VG_TJ_REC_STORED)
		{
			loaded++;
		}
	}
	if (bad)
	{
		*bad = nbad;
	}
	(void)loaded;
	return t->n;
}

/* ------------------------------------------------------------------ */
/* Configstring ("vgt")                                               */
/* ------------------------------------------------------------------ */

int vg_TJ_PackCS(char *out, int size, const vg_tj_cs_t *s)
{
	int vals[6], i, n = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!s || s->zver < 0 || s->zver > 99999 || (s->ready != 0 && s->ready != 1) || s->ncps < 0
	    || s->ncps > VG_TJ_MAX_CPS || (s->markers != 0 && s->markers != 1) || (s->stamina != 0 && s->stamina != 1)
	    || (s->ghost != 0 && s->ghost != 1))
	{
		return 0;
	}
	vals[0] = s->zver;
	vals[1] = s->ready;
	vals[2] = s->ncps;
	vals[3] = s->markers;
	vals[4] = s->stamina;
	vals[5] = s->ghost;
	for (i = 0; i < 6; i++)
	{
		if ((i > 0 && !vg_tj_putStr(out, size, &n, " ")) || !vg_tj_putInt(out, size, &n, vals[i]))
		{
			out[0] = '\0';
			return 0;
		}
	}
	return n;
}

int vg_TJ_UnpackCS(const char *in, vg_tj_cs_t *s)
{
	int        vals[6], i;
	const char *p = in;

	memset(s, 0, sizeof(*s));
	if (!in || !in[0])
	{
		return 0;
	}
	for (i = 0; i < 6; i++)
	{
		int digits = 0, v = 0;

		if (i > 0)
		{
			if (*p != ' ')
			{
				return 0;
			}
			p++;
		}
		while (*p >= '0' && *p <= '9')
		{
			if (++digits > 5)
			{
				return 0;
			}
			v = v * 10 + (*p - '0');
			p++;
		}
		if (!digits)
		{
			return 0;
		}
		vals[i] = v;
	}
	if (*p || vals[1] > 1 || vals[2] > VG_TJ_MAX_CPS || vals[3] > 1 || vals[4] > 1 || vals[5] > 1)
	{
		return 0;
	}
	s->zver    = vals[0];
	s->ready   = vals[1];
	s->ncps    = vals[2];
	s->markers = vals[3];
	s->stamina = vals[4];
	s->ghost   = vals[5];
	return 1;
}

int vg_TJ_PmNoFatigue(const char *packed)
{
	vg_tj_cs_t s;

	return (vg_TJ_UnpackCS(packed, &s) && s.stamina) ? 1 : 0;
}

int vg_TJ_PmGhost(const char *packed)
{
	vg_tj_cs_t s;

	return (vg_TJ_UnpackCS(packed, &s) && s.ghost) ? 1 : 0;
}
