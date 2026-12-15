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
 * cg_vg_blueprint_core.c — SDK-free rules of the Blueprint HUD and
 * cameras. Why and what: see cg_vg_blueprint_core.h. Pinned by
 * tests/blueprint_cg/.
 */

#include <math.h>

#include "cg_vg_blueprint_core.h"

/* ------------------------------------------------------------------ */
/* cg_vgBpHud                                                         */
/* ------------------------------------------------------------------ */

int CG_VGBpCore_HudBits(int cvarValue)
{
	if (cvarValue <= 0)
	{
		return 0;
	}
	return cvarValue & CG_VGBP_HUD_ALL;
}

/* ------------------------------------------------------------------ */
/* Clock                                                              */
/* ------------------------------------------------------------------ */

int CG_VGBpCore_SecsLeft(int endMs, int nowMs)
{
	int ms;

	if (endMs <= 0 || endMs <= nowMs)
	{
		return 0;
	}
	ms = endMs - nowMs;
	/* Rounded up: the last second reads "0:01" until it is over, as
	 * the stock reinforcement timer does. ms > 0 here, so no overflow
	 * near INT_MAX matters for real level times (hours). */
	return ms / 1000 + (ms % 1000 ? 1 : 0);
}

/** Write the decimal digits of v (>= 0) at out, return the count. */
static int CG_VGBpCore_PutInt(char *out, int v)
{
	char tmp[12];
	int  n = 0, i;

	do
	{
		tmp[n++] = (char)('0' + v % 10);
		v       /= 10;
	}
	while (v > 0 && n < (int)sizeof(tmp));
	for (i = 0; i < n; i++)
	{
		out[i] = tmp[n - 1 - i];
	}
	return n;
}

void CG_VGBpCore_Clock(int secs, char *out, int size)
{
	char buf[16];
	int  n, s;

	if (!out || size <= 0)
	{
		return;
	}
	out[0] = '\0';
	if (size < 6)
	{
		return;   /* not even "0:00" fits: say nothing rather than a cut-off time */
	}
	if (secs < 0)
	{
		secs = 0;
	}
	/* Hand-formatted: C90 has no snprintf, and a plain sprintf into a
	 * caller buffer is what the core must never do. The longest value
	 * (INT_MAX seconds) needs 10 + 3 characters. */
	s        = secs % 60;
	n        = CG_VGBpCore_PutInt(buf, secs / 60);
	buf[n++] = ':';
	buf[n++] = (char)('0' + s / 10);
	buf[n++] = (char)('0' + s % 10);
	buf[n]   = '\0';
	if (n >= size)
	{
		return;   /* too long for the buffer: "" (never a truncated time) */
	}
	for (s = 0; s <= n; s++)
	{
		out[s] = buf[s];
	}
}

int CG_VGBpCore_Blink(int nowMs, int periodMs)
{
	int t;

	if (periodMs <= 0)
	{
		return 1;
	}
	t = nowMs % periodMs;
	if (t < 0)
	{
		t += periodMs;   /* a negative time (demo seek) blinks like any other */
	}
	return (t * 3 < periodMs * 2) ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* Top bars                                                           */
/* ------------------------------------------------------------------ */

int CG_VGBpCore_BoxFill(int box, int level, int prog20, int stages, int powering, int powerPermille)
{
	if (stages < 1 || box < 0 || box >= stages)
	{
		return 0;
	}
	if (prog20 < 0)
	{
		prog20 = 0;
	}
	else if (prog20 > 20)
	{
		prog20 = 20;
	}
	/* The power-on box: the countdown that must be survived, so the
	 * bar fills while the danger lasts. */
	if (box == stages - 1 && powering)
	{
		if (powerPermille < 0)
		{
			return 0;
		}
		return powerPermille > 1000 ? 1000 : powerPermille;
	}
	if (box < level)
	{
		return 1000;
	}
	if (box == level)
	{
		return prog20 * 50;   /* 20 steps of 5 % = 50 per mille each */
	}
	return 0;
}

int CG_VGBpCore_Permille(int startMs, int endMs, int nowMs)
{
	double f;

	if (startMs <= 0 || endMs <= 0 || endMs <= startMs)
	{
		return 0;
	}
	if (nowMs <= startMs)
	{
		return 0;
	}
	if (nowMs >= endMs)
	{
		return 1000;
	}
	/* In double: (now - start) * 1000 can pass 2^31 for a level that
	 * has run for weeks; the result is 0..1000 either way. */
	f = (double)(nowMs - startMs) * 1000.0 / (double)(endMs - startMs);
	return (int)f;
}

int CG_VGBpCore_CapturePct(int meter10, int team)
{
	if (meter10 < -10)
	{
		meter10 = -10;
	}
	else if (meter10 > 10)
	{
		meter10 = 10;
	}
	if (team == 1)
	{
		return meter10 < 0 ? -meter10 * 10 : 0;
	}
	if (team == 2)
	{
		return meter10 > 0 ? meter10 * 10 : 0;
	}
	return 0;
}

int CG_VGBpCore_HintPct(int hintVal)
{
	if (hintVal <= 0)
	{
		return 0;
	}
	if (hintVal >= 255)
	{
		return 100;
	}
	/* Rounded down: 254 of 255 is 99 %, never a premature 100 %. */
	return hintVal * 100 / 255;
}

/* ------------------------------------------------------------------ */
/* Own line                                                           */
/* ------------------------------------------------------------------ */

int CG_VGBpCore_OwnLine(const cg_vgbp_own_t *in)
{
	if (!in || !in->play || !in->alive || (in->team != 1 && in->team != 2))
	{
		return CG_VGBP_OWN_NONE;
	}
	/* An engineer at work comes first: his structure is the goal of the
	 * whole race, and every reason why it does not grow must be said
	 * where he stands (salvage, charge). */
	if (in->engineer && in->inOwnSite && !in->powering && in->stages > 0 && in->level < in->stages)
	{
		if (in->building)
		{
			return CG_VGBP_OWN_BUILDING;
		}
		/* The power-on (the last stage, level == stages - 1) costs
		 * nextCost too (vg_mode_bp_powercost, 0 by default). */
		if (in->bank < in->nextCost)
		{
			return CG_VGBP_OWN_NOSALVAGE;
		}
		if (!in->chargeOk)
		{
			return CG_VGBP_OWN_NOCHARGE;
		}
		return CG_VGBP_OWN_BUILDHINT;
	}
	/* The Foundry: capturing it is the job while it is not ours. A
	 * disguised covert does not count there (CONCEPT 2.2 "Presence"),
	 * so telling him he captures would be a lie. */
	if (in->inFoundry && in->foundryOwner != in->team && !in->disguised)
	{
		return CG_VGBP_OWN_CAPTURING;
	}
	if (in->carried > 0)
	{
		return CG_VGBP_OWN_CARRYING;
	}
	/* Only for the classes that can sabotage with the tools the server
	 * allows: a medic in the enemy site cannot do anything about it. */
	if (in->inEnemySite && ((in->covert && in->satchel) || (in->engineer && in->dynamite)))
	{
		return in->enemyShielded ? CG_VGBP_OWN_SHIELDED : CG_VGBP_OWN_ENEMYSITE;
	}
	return CG_VGBP_OWN_NONE;
}

/* ------------------------------------------------------------------ */
/* World markers                                                      */
/* ------------------------------------------------------------------ */

int CG_VGBpCore_Project(float fwd, float left, float up, float tanX, float tanY, float cx, float cy, float margin,
                        float *sx, float *sy, float *angle)
{
	float dx, dy, len, tx, ty, t;

	if (angle)
	{
		*angle = 90.f;
	}
	/* In front (with the stock 0.1 guard of CG_WorldCoordToScreenCoord):
	 * the perspective projection, then the margin box decides. */
	if (fwd > .1f && tanX > 0.f && tanY > 0.f)
	{
		float x = cx - left * cx / (tanX * fwd);
		float y = cy - up * cy / (tanY * fwd);

		if (x >= margin && x <= 2.f * cx - margin && y >= margin && y <= 2.f * cy - margin)
		{
			*sx = x;
			*sy = y;
			return 1;
		}
		/* In front but outside: the arrow points along the projected
		 * offset from the centre. */
		dx = x - cx;
		dy = y - cy;
	}
	else
	{
		/* Behind (or beside): only the side matters. Screen x grows to
		 * the right, which is -left; screen y grows down, which is -up. */
		dx = -left;
		dy = -up;
	}
	len = (float)sqrt((double)(dx * dx + dy * dy));
	if (len < .0001f)
	{
		/* Straight behind: point down, the "turn around" edge. */
		dx  = 0.f;
		dy  = 1.f;
		len = 1.f;
	}
	dx /= len;
	dy /= len;
	/* Scale the direction until it touches the margin box. */
	tx = (dx != 0.f) ? (cx - margin) / (float)fabs((double)dx) : 1e9f;
	ty = (dy != 0.f) ? (cy - margin) / (float)fabs((double)dy) : 1e9f;
	t  = tx < ty ? tx : ty;
	if (t < 0.f)
	{
		t = 0.f;   /* a margin bigger than half the screen: the centre */
	}
	*sx = cx + dx * t;
	*sy = cy + dy * t;
	if (angle)
	{
		*angle = (float)(atan2((double)dy, (double)dx) * 57.29577951308232);
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Victory camera                                                     */
/* ------------------------------------------------------------------ */

void CG_VGBpCore_OrbitPos(const float centre[3], int elapsedMs, float radius, float height, float degPerSec,
                          float startYaw, float out[3], float *yaw)
{
	double a;
	float  y;

	if (elapsedMs < 0)
	{
		elapsedMs = 0;
	}
	a      = (double)startYaw + (double)elapsedMs * (double)degPerSec / 1000.0;
	a      = fmod(a, 360.0);
	out[0] = centre[0] + (float)(cos(a * 0.017453292519943295) * (double)radius);
	out[1] = centre[1] + (float)(sin(a * 0.017453292519943295) * (double)radius);
	out[2] = centre[2] + height;
	if (yaw)
	{
		/* From the camera back to the centre: the opposite direction. */
		y = (float)a + 180.f;
		while (y >= 360.f)
		{
			y -= 360.f;
		}
		while (y < 0.f)
		{
			y += 360.f;
		}
		*yaw = y;
	}
}

float CG_VGBpCore_CamLift(float fraction, float height)
{
	if (fraction >= 1.f)
	{
		return 0.f;
	}
	if (fraction < 0.f)
	{
		fraction = 0.f;
	}
	/* Blocked right at the site (fraction 0): one more full height, so
	 * the camera looks down from above; blocked near the wanted point:
	 * hardly any lift. */
	return (1.f - fraction) * height;
}

/* ------------------------------------------------------------------ */
/* Carriers                                                           */
/* ------------------------------------------------------------------ */

int CG_VGBpCore_CarrierVisible(int vis, int sameTeam, int spectator)
{
	if (vis >= 2)
	{
		return 1;
	}
	if (vis == 1)
	{
		return (sameTeam || spectator) ? 1 : 0;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Limbo                                                              */
/* ------------------------------------------------------------------ */

int CG_VGBpCore_DeploySecs(int respawnS, int downAtMs, int nowMs)
{
	if (respawnS < 0 || downAtMs <= 0)
	{
		return -1;
	}
	return CG_VGBpCore_SecsLeft(downAtMs + respawnS * 1000, nowMs);
}

/* ------------------------------------------------------------------ */
/* Scoreboard                                                         */
/* ------------------------------------------------------------------ */

void CG_VGBpCore_BuiltText(int builtPermille, char *out, int size)
{
	char buf[16];
	int  n, tenths, i;

	if (!out || size <= 0)
	{
		return;
	}
	out[0] = '\0';
	if (builtPermille < 0)
	{
		builtPermille = 0;
	}
	if (builtPermille > 9999949)
	{
		builtPermille = 9999949;   /* "9999.9": the field never grows past 6 characters */
	}
	tenths   = (builtPermille + 50) / 100;   /* rounded half up to tenths */
	n        = CG_VGBpCore_PutInt(buf, tenths / 10);
	buf[n++] = '.';
	buf[n++] = (char)('0' + tenths % 10);
	buf[n]   = '\0';
	if (n >= size)
	{
		return;
	}
	for (i = 0; i <= n; i++)
	{
		out[i] = buf[i];
	}
}

int CG_VGBpCore_ScoreColumns(float room, float colW, float minName)
{
	if (colW <= 0.f)
	{
		return 0;
	}
	if (room - 3.f * colW >= minName)
	{
		return 3;
	}
	if (room - colW >= minName)
	{
		return 1;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Layout                                                             */
/* ------------------------------------------------------------------ */

int CG_VGBpCore_Overlap(const cg_vgbp_rect_t *a, const cg_vgbp_rect_t *b)
{
	if (!a || !b)
	{
		return 0;
	}
	return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h;
}

float CG_VGBpCore_DodgeLeft(const cg_vgbp_rect_t *panel, const cg_vgbp_rect_t *obstacle, float gap, float minX)
{
	float x;

	if (!panel)
	{
		return -1.f;
	}
	if (!obstacle || obstacle->w <= 0.f || obstacle->h <= 0.f)
	{
		return panel->x;
	}
	/* Only the gap counts as part of the obstacle's area: a panel that
	 * ends gap units before it is already clear. */
	if (!(panel->y < obstacle->y + obstacle->h && obstacle->y < panel->y + panel->h) || panel->x + panel->w <= obstacle->x - gap
	    || panel->x >= obstacle->x + obstacle->w)
	{
		return panel->x;
	}
	x = obstacle->x - gap - panel->w;
	return x < minX ? -1.f : x;
}

int CG_VGBpCore_Declutter(const cg_vgbp_rect_t *placed, int n, cg_vgbp_rect_t *r, float step, int maxSteps)
{
	int steps = 0, i, hit;

	if (!r || !placed || n <= 0 || step <= 0.f)
	{
		return 0;
	}
	for (;;)
	{
		hit = 0;
		for (i = 0; i < n; i++)
		{
			if (CG_VGBpCore_Overlap(&placed[i], r))
			{
				hit = 1;
				break;
			}
		}
		if (!hit || steps >= maxSteps)
		{
			return steps;
		}
		r->y -= step;
		steps++;
	}
}
