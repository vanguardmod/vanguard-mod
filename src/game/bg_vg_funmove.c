/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * bg_vg_funmove.c — SDK-free rules of the fun-mode movement options
 * (air control, crouch slide). Why each rule exists: bg_vg_funmove.h
 * and docs/VG_FUN_MODE.md. Unit test: tests/funmove/.
 */

#include <string.h>
#include <math.h>

#include "bg_vg_funmove.h"

/*
 * The settings table. Every number of the features is a cvar (owner
 * rule), clamped here. Defaults are what a server gets with only the
 * toggle switched on; the toggles themselves default to 0 (fun
 * features are opt-in, cup never sees them).
 *
 *   aircontrol_accel  4.0: four times the stock air acceleration - you
 *                     clearly steer a jump, but strafe-jumping does not
 *                     turn into flying. 20 is the Quake-style "full
 *                     control" end; below 1 would be less than stock.
 *   aircontrol_turn   2.0 per second: a full turn of the flight path
 *                     towards the keys takes about half a second; 0
 *                     keeps only the extra acceleration.
 *   slide_boost       150 units/s on top of the ~350 of a sprint.
 *   slide_time        800 ms, short enough that a slide is a move, not
 *                     a way of travelling. Max 3000: stats[] is 16-bit.
 *   slide_friction    0.2 of the ground friction: the speed decays
 *                     slowly instead of dropping to crouch speed at once.
 *   slide_cooldown    1500 ms from the end of a slide to the next: no
 *                     chaining. Max 10000 (16-bit stat, negated).
 *   slide_minspeed    280 units/s: above the stock run speed (~256),
 *                     so only a real sprint starts a slide.
 */
static const vg_mv_def_t s_vg_mv_defs[VG_MV_NUM_SETTINGS] =
{
	{ "vg_fun_aircontrol",       "0",    0.0f,   1.0f,     1   },
	{ "vg_fun_aircontrol_accel", "4.0",  1.0f,   20.0f,    100 },
	{ "vg_fun_aircontrol_turn",  "2.0",  0.0f,   20.0f,    100 },
	{ "vg_fun_slide",            "0",    0.0f,   1.0f,     1   },
	{ "vg_fun_slide_boost",      "150",  0.0f,   600.0f,   1   },
	{ "vg_fun_slide_time",       "800",  100.0f, 3000.0f,  1   },
	{ "vg_fun_slide_friction",   "0.2",  0.0f,   1.0f,     100 },
	{ "vg_fun_slide_cooldown",   "1500", 0.0f,   10000.0f, 1   },
	{ "vg_fun_slide_minspeed",   "280",  0.0f,   1000.0f,  1   }
};

const vg_mv_def_t *vg_MV_Setting(int i)
{
	return (i >= 0 && i < VG_MV_NUM_SETTINGS) ? &s_vg_mv_defs[i] : 0;
}

int vg_MV_FromFloat(int i, float value)
{
	const vg_mv_def_t *d = vg_MV_Setting(i);
	float             x;

	if (!d)
	{
		return 0;
	}
	/* NaN fails both comparisons; treat it as the minimum. */
	if (!(value >= d->min))
	{
		value = d->min;
	}
	if (value > d->max)
	{
		value = d->max;
	}
	x = value * (float)d->scale;
	/* Round half up; values are never negative after the clamp. */
	return (int)(x + 0.5f);
}

/* The packed value must lie inside the table's range (x scale). */
static int vg_mv_in_range(int i, int v)
{
	const vg_mv_def_t *d = &s_vg_mv_defs[i];
	int               lo = (int)(d->min * (float)d->scale + 0.5f);
	int               hi = (int)(d->max * (float)d->scale + 0.5f);

	return (v >= lo && v <= hi) ? 1 : 0;
}

int vg_MV_Pack(char *out, int size, const vg_mv_t *s)
{
	char buf[128];
	int  pos = 0, i;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	/* Both off = no key at all: cup-like configstring, nothing to parse. */
	if (!s || (!s->v[VG_MV_AIR] && !s->v[VG_MV_SLIDE]))
	{
		return 1;
	}
	for (i = 0; i < VG_MV_NUM_SETTINGS; i++)
	{
		char num[16];
		int  v = s->v[i], n = 0, j;
		char rev[16];

		/* C90 without snprintf: write the non-negative integer by hand. */
		if (v < 0)
		{
			v = 0;
		}
		do
		{
			rev[n++] = (char)('0' + (v % 10));
			v       /= 10;
		}
		while (v > 0 && n < (int)sizeof(rev) - 1);
		for (j = 0; j < n; j++)
		{
			num[j] = rev[n - 1 - j];
		}
		num[n] = '\0';

		if (pos + n + 2 > (int)sizeof(buf))
		{
			return 0;
		}
		if (i > 0)
		{
			buf[pos++] = ' ';
		}
		memcpy(buf + pos, num, (size_t)n);
		pos += n;
	}
	buf[pos] = '\0';
	if (pos + 1 > size)
	{
		return 0;
	}
	memcpy(out, buf, (size_t)pos + 1);
	return 1;
}

int vg_MV_Unpack(const char *in, vg_mv_t *s)
{
	const char *p = in;
	int        i;

	memset(s, 0, sizeof(*s));
	if (!in || !in[0])
	{
		return 0;
	}
	for (i = 0; i < VG_MV_NUM_SETTINGS; i++)
	{
		int digits = 0, v = 0;

		if (i > 0)
		{
			if (*p != ' ')
			{
				memset(s, 0, sizeof(*s));
				return 0;
			}
			p++;
		}
		while (*p >= '0' && *p <= '9')
		{
			if (++digits > 6)
			{
				memset(s, 0, sizeof(*s));
				return 0;
			}
			v = v * 10 + (*p - '0');
			p++;
		}
		if (!digits || !vg_mv_in_range(i, v))
		{
			memset(s, 0, sizeof(*s));
			return 0;
		}
		s->v[i] = v;
	}
	if (*p != '\0')
	{
		memset(s, 0, sizeof(*s));
		return 0;
	}
	return 1;
}

float vg_MV_AirAccel(const vg_mv_t *s)
{
	return (float)s->v[VG_MV_AIR_ACCEL] / 100.0f;
}

void vg_MV_AirTurn(const vg_mv_t *s, float *vel, const float *wish, float frametime)
{
	float speed, k, nx, ny, len;

	if (!s->v[VG_MV_AIR] || s->v[VG_MV_AIR_TURN] <= 0)
	{
		return;
	}
	if (wish[0] == 0.0f && wish[1] == 0.0f)
	{
		return;
	}
	speed = (float)sqrt(vel[0] * vel[0] + vel[1] * vel[1]);
	if (speed < 1.0f)
	{
		return;
	}
	/* Steer, never brake: keys pointing against the flight leave it. */
	if (vel[0] * wish[0] + vel[1] * wish[1] <= 0.0f)
	{
		return;
	}
	k = (float)s->v[VG_MV_AIR_TURN] / 100.0f * frametime;
	if (k > 1.0f)
	{
		k = 1.0f;
	}
	/* Blend the flight direction towards the wish direction, then give
	 * the result back its old length: a turn, not an acceleration (the
	 * acceleration is vg_MV_AirAccel's job). */
	nx  = vel[0] / speed * (1.0f - k) + wish[0] * k;
	ny  = vel[1] / speed * (1.0f - k) + wish[1] * k;
	len = (float)sqrt(nx * nx + ny * ny);
	if (len < 0.0001f)
	{
		return;
	}
	vel[0] = nx / len * speed;
	vel[1] = ny / len * speed;
}

float vg_MV_SlideStartSpeed(const vg_mv_t *s, float speed, float sprintSpeed)
{
	float boost = (float)s->v[VG_MV_SLIDE_BOOST];
	float want  = speed + boost;
	float cap   = sprintSpeed + boost;

	if (want > cap)
	{
		want = cap;
	}
	return (want > speed) ? want : speed;
}

int vg_MV_SlideTick(const vg_mv_t *s, int stat, int msec, int keep, int ducked)
{
	if (msec < 0)
	{
		msec = 0;
	}
	if (stat > 0)
	{
		if (keep)
		{
			stat -= msec;
			if (stat > 0)
			{
				return stat;
			}
		}
		/* The slide is over (time up or ended early): the cooldown
		 * starts. */
		stat = -s->v[VG_MV_SLIDE_COOL];
	}
	else if (stat < 0)
	{
		stat += msec;
		/* A cooldown longer than the current setting (admin lowered it)
		 * is cut to the setting, so a change applies at once. */
		if (stat < -s->v[VG_MV_SLIDE_COOL])
		{
			stat = -s->v[VG_MV_SLIDE_COOL];
		}
	}
	else
	{
		/* Ready: only the slide start changes it. */
		return 0;
	}
	if (stat < 0)
	{
		return stat;
	}
	/* Cooldown over (or none). Ready again only once the player stood
	 * up: while crouch is still held the counter waits at -1, so holding
	 * crouch never chains a second slide. A switched-off feature has
	 * cooldown 0 and ends here too. */
	return ducked ? -1 : 0;
}

float vg_MV_SlideFriction(const vg_mv_t *s, int stat)
{
	if (stat <= 0 || !s->v[VG_MV_SLIDE])
	{
		return 1.0f;
	}
	return (float)s->v[VG_MV_SLIDE_FRIC] / 100.0f;
}
