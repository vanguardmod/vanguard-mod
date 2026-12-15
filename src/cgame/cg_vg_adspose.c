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
 * cg_vg_adspose.c - SDK-free geometry of the "aim down sights" view
 * weapon. Why it exists and the coordinate conventions: cg_vg_adspose.h.
 * Only <math.h>: compiled into cgame AND, without the game headers, into
 * tests/ads/test_vg_adspose.c (C90, 32 and 64 bit).
 *
 * Clean-room: own design and code (plain rigid-body maths).
 */

#include <math.h>
#include "cg_vg_adspose.h"

static float vg_Dot(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void vg_Cross(const float a[3], const float b[3], float out[3])
{
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

/** Normalise v in place; returns its old length (0 leaves v alone). */
static float vg_Norm(float v[3])
{
	float l = (float)sqrt(vg_Dot(v, v));

	if (l > 0.f)
	{
		v[0] /= l;
		v[1] /= l;
		v[2] /= l;
	}
	return l;
}

static void vg_Identity(vgAdsFrame_t *f)
{
	int i, j;

	for (i = 0; i < 3; i++)
	{
		f->o[i] = 0.f;
		for (j = 0; j < 3; j++)
		{
			f->ax[i][j] = (i == j) ? 1.f : 0.f;
		}
	}
}

void vg_AdsPose_Point(const vgAdsFrame_t *f, const float p[3], float out[3])
{
	float r[3];
	int   j;

	/* via r: out may alias p */
	for (j = 0; j < 3; j++)
	{
		r[j] = f->o[j] + p[0] * f->ax[0][j] + p[1] * f->ax[1][j] + p[2] * f->ax[2][j];
	}
	out[0] = r[0];
	out[1] = r[1];
	out[2] = r[2];
}

void vg_AdsPose_Compose(const vgAdsFrame_t *local, const vgAdsFrame_t *parent, vgAdsFrame_t *out)
{
	vgAdsFrame_t r;   /* out may alias local or parent */
	int          i, j;

	vg_AdsPose_Point(parent, local->o, r.o);
	for (i = 0; i < 3; i++)
	{
		for (j = 0; j < 3; j++)
		{
			r.ax[i][j] = local->ax[i][0] * parent->ax[0][j] + local->ax[i][1] * parent->ax[1][j]
			             + local->ax[i][2] * parent->ax[2][j];
		}
	}
	*out = r;
}

void vg_AdsPose_Invert(const vgAdsFrame_t *in, vgAdsFrame_t *out)
{
	vgAdsFrame_t r;   /* out may alias in */
	int          i, j;

	/* For an orthonormal axis set the inverse rotation is the transpose,
	 * and the parent's origin seen from "in" is -(o along each axis). */
	for (i = 0; i < 3; i++)
	{
		for (j = 0; j < 3; j++)
		{
			r.ax[i][j] = in->ax[j][i];
		}
	}
	for (i = 0; i < 3; i++)
	{
		r.o[i] = -vg_Dot(in->ax[i], in->o);
	}
	*out = r;
}

int vg_AdsPose_SolveGun(const vgAdsSight_t *s, vgAdsFrame_t *gun)
{
	float back[3], eye[3], f[3], u[3], l[3], d;
	int   i;

	vg_Identity(gun);

	/* The eye: relief units behind the rear sight, on the line from the
	 * front sight's base through the rear sight. For a notch-and-post
	 * sight base == front, so eye, rear and front are on one line - the
	 * line of sight. For "post over flat" (base below the post tip) the
	 * rear edge and the post's base line up and the tip stands above. */
	for (i = 0; i < 3; i++)
	{
		back[i] = s->rear[i] - s->base[i];
	}
	if (vg_Norm(back) <= 0.f)
	{
		return 0;
	}
	for (i = 0; i < 3; i++)
	{
		eye[i] = s->rear[i] + s->relief * back[i];
		f[i]   = s->front[i] - eye[i];   /* view direction: eye -> front sight */
	}
	if (vg_Norm(f) <= 0.f)
	{
		return 0;
	}

	/* "up" made perpendicular to the view direction (Gram-Schmidt), so
	 * the gun's own vertical stays vertical on the screen and only the
	 * small pitch that the sight line needs remains. */
	d = vg_Dot(s->up, f);
	for (i = 0; i < 3; i++)
	{
		u[i] = s->up[i] - d * f[i];
	}
	if (vg_Norm(u) <= 1e-4f)
	{
		return 0;
	}
	vg_Cross(u, f, l);   /* left = up x forward (right-handed: x fwd, y left, z up) */

	/* f, l, u are the view axes in gun coordinates, so the gun's axes in
	 * view coordinates are the columns of that matrix (its transpose),
	 * and the gun origin in view space is the gun's eye -> origin vector
	 * in view axes: -(eye along f, l, u). */
	for (i = 0; i < 3; i++)
	{
		gun->ax[i][0] = f[i];
		gun->ax[i][1] = l[i];
		gun->ax[i][2] = u[i];
	}
	gun->o[0] = -vg_Dot(f, eye);
	gun->o[1] = -vg_Dot(l, eye);
	gun->o[2] = -vg_Dot(u, eye);
	return 1;
}

void vg_AdsPose_HandForGun(const vgAdsFrame_t *gunView, const vgAdsFrame_t *tagIdle,
                           const vgAdsFrame_t *tagNow, float animKeep, vgAdsFrame_t *hand)
{
	vgAdsFrame_t hand0, inv, tt;
	float        c;
	int          i, j;

	/* The hand that puts the gun on the sight line in the idle frame:
	 * gun = tagIdle placed in hand, so hand = tagIdle^-1 placed in gun. */
	vg_AdsPose_Invert(tagIdle, &inv);
	vg_AdsPose_Compose(&inv, gunView, &hand0);

	/* The tag the gun should sit on now: the idle tag moved animKeep of
	 * the way to the animated one (c = the share taken back out). The
	 * axes are blended linearly and re-orthonormalised - the recoil
	 * frames turn the gun by a few degrees, where that is exact enough
	 * and much cheaper than a quaternion. */
	if (animKeep < 0.f)
	{
		animKeep = 0.f;
	}
	else if (animKeep > 1.f)
	{
		animKeep = 1.f;
	}
	c = 1.f - animKeep;
	for (i = 0; i < 3; i++)
	{
		tt.o[i] = tagNow->o[i] + c * (tagIdle->o[i] - tagNow->o[i]);
		for (j = 0; j < 3; j++)
		{
			tt.ax[i][j] = tagNow->ax[i][j] + c * (tagIdle->ax[i][j] - tagNow->ax[i][j]);
		}
	}
	(void)vg_Norm(tt.ax[0]);
	{
		float d = vg_Dot(tt.ax[0], tt.ax[1]);

		for (j = 0; j < 3; j++)
		{
			tt.ax[1][j] -= d * tt.ax[0][j];
		}
	}
	(void)vg_Norm(tt.ax[1]);
	vg_Cross(tt.ax[0], tt.ax[1], tt.ax[2]);

	/* The engine places the gun on tagNow of the hand. For it to land on
	 * tt (of hand0) the hand must be tagNow^-1 placed in (tt in hand0). */
	vg_AdsPose_Compose(&tt, &hand0, &tt);
	vg_AdsPose_Invert(tagNow, &inv);
	vg_AdsPose_Compose(&inv, &tt, hand);
}

float vg_AdsPose_SleeveAlpha(float frac)
{
	float t;

	if (frac <= VG_ADS_FADE_FROM)
	{
		return 1.f;
	}
	if (frac >= VG_ADS_FADE_TO)
	{
		return 0.f;
	}
	/* smoothstep: no visible start or stop of the fade */
	t = (frac - VG_ADS_FADE_FROM) / (VG_ADS_FADE_TO - VG_ADS_FADE_FROM);
	return 1.f - t * t * (3.f - 2.f * t);
}
