/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_adspose.c - pins the "aim down sights" sight poses
 * (src/cgame/cg_vg_adspose.c + the table src/cgame/cg_vg_adssights.h,
 * v0.25.0-dev4). Why they exist: cg_vg_adspose.h.
 *
 * What is pinned and why:
 *   - the table: finite numbers, a unit "up", a real sight line, a
 *     relief that is 0 or keeps the rear sight out of the near plane
 *     (r_znear 3), "post over flat" bases below the post tip, and the
 *     same numbers for every weapon on the same gun model (K43 = Kar98,
 *     scoped Garand = M1) - a typo in one copy would show only in-game;
 *   - the promise of the whole feature: rear and front sight on the
 *     screen centre, for every row, at every view angle (pitch, yaw and
 *     roll together - dev3's Euler sums broke exactly there), at every
 *     cg_fov 75..160 and every aspect ratio, with the gun level;
 *   - the recoil damping: VG_ADS_ANIM_KEEP of the hand's animation
 *     stays, 1 gives the stock animation, 0 none;
 *   - the sleeve fade curve: full at the hip, gone at full aim,
 *     monotone and without a jump;
 *   - degenerate input does not produce NaNs.
 * SDK-free (C90): compiled 64- and 32-bit by tests/ads/run_tests.sh.
 */

#include <stdio.h>
#include <string.h>
#include <math.h>

#include "cg_vg_adspose.h"

typedef struct
{
	const char *model;
	vgAdsSight_t s;
} row_t;

/* The X-macro row without the weapon token (the test has no WP_ enum). */
#define VG_ADS_SIGHT(wp, model, rx, ry, rz, fx, fy, fz, bx, by, bz, ux, uy, uz, relief) \
	{ model, { { rx, ry, rz }, { fx, fy, fz }, { bx, by, bz }, { ux, uy, uz }, relief } },
static const row_t rows[] =
{
#include "cg_vg_adssights.h"
};
#undef VG_ADS_SIGHT

#define NROWS ((int)(sizeof(rows) / sizeof(rows[0])))
#define DEG2RAD(a) ((a) * 3.14159265358979323846 / 180.0)

static int fails;
static int checks;

static void check(int ok, const char *what, const char *model, double v)
{
	checks++;
	if (!ok)
	{
		fails++;
		printf("FAIL %s [%s] (%g)\n", what, model, v);
	}
}

static double dot3(const float a[3], const float b[3])
{
	return (double)a[0] * b[0] + (double)a[1] * b[1] + (double)a[2] * b[2];
}

/* The engine's AnglesToAxis (q_math.c AngleVectors: forward, right, up;
 * axis[1] = -right), rebuilt here so the test needs no game header. */
static void anglesToAxis(double pitch, double yaw, double roll, vgAdsFrame_t *f)
{
	double sp = sin(DEG2RAD(pitch)), cp = cos(DEG2RAD(pitch));
	double sy = sin(DEG2RAD(yaw)), cy = cos(DEG2RAD(yaw));
	double sr = sin(DEG2RAD(roll)), cr = cos(DEG2RAD(roll));
	double right[3];

	f->ax[0][0] = (float)(cp * cy);
	f->ax[0][1] = (float)(cp * sy);
	f->ax[0][2] = (float)(-sp);
	right[0]    = -1 * sr * sp * cy + -1 * cr * -sy;
	right[1]    = -1 * sr * sp * sy + -1 * cr * cy;
	right[2]    = -1 * sr * cp;
	f->ax[1][0] = (float)-right[0];
	f->ax[1][1] = (float)-right[1];
	f->ax[1][2] = (float)-right[2];
	f->ax[2][0] = (float)(cr * sp * cy + -sr * -sy);
	f->ax[2][1] = (float)(cr * sp * sy + -sr * cy);
	f->ax[2][2] = (float)(cr * cp);
}

static int finite3(const float v[3])
{
	int i;

	for (i = 0; i < 3; i++)
	{
		/* v != v is NaN; the bound catches inf without isfinite (C99) */
		if (v[i] != v[i] || v[i] > 1e6f || v[i] < -1e6f)
		{
			return 0;
		}
	}
	return 1;
}

/* Screen position (pixels from the centre) of a view-space point, as
 * CG_CalcFov + the renderer project it: cg_fov is the 4:3 horizontal
 * field of view, widened to the real aspect at the same vertical one;
 * the ADS zoom divides the tangent first. */
static void project(const float v[3], double cgFov, double w, double h, double zoom, double *sx, double *sy)
{
	double tx = tan(DEG2RAD(cgFov) / 2.0) / zoom * 0.75 * w / h;   /* tan(fov_x / 2) */
	double ty = tx * h / w;

	*sx = -v[1] / v[0] / tx * (w / 2.0);   /* y is LEFT: positive y = left of centre */
	*sy = -v[2] / v[0] / ty * (h / 2.0);
}

static void test_table(void)
{
	int i, j;

	check(NROWS == 15, "15 sight rows (every weapon of every ADS group)", "all", NROWS);
	for (i = 0; i < NROWS; i++)
	{
		const vgAdsSight_t *s = &rows[i].s;
		float              line[3], tip[3];
		double             len, ulen;

		check(finite3(s->rear) && finite3(s->front) && finite3(s->base) && finite3(s->up), "finite numbers", rows[i].model, 0);
		ulen = sqrt(dot3(s->up, s->up));
		check(fabs(ulen - 1.0) < 0.01, "up is a unit vector", rows[i].model, ulen);
		for (j = 0; j < 3; j++)
		{
			line[j] = s->front[j] - s->rear[j];
			tip[j]  = s->front[j] - s->base[j];
		}
		len = sqrt(dot3(line, line));
		/* the shortest real sight radius (pistols) is ~12 units */
		check(len > 10.0, "rear and front sight are apart", rows[i].model, len);
		/* the sight line runs forward along the gun (+x) */
		check(line[0] > 0.9 * len, "sight line points forward", rows[i].model, line[0] / len);
		/* relief: 0 (eye on the rear reference) or the rear sight at
		 * least r_znear (3) in front of the eye, at most 40 (beyond that
		 * the gun is a speck at fov 120) */
		check(s->relief == 0.f || (s->relief >= 3.f && s->relief <= 40.f), "relief 0 or 3..40", rows[i].model, s->relief);
		/* post over flat: the base is straight below the post tip */
		if (dot3(tip, tip) > 0.0)
		{
			double down = dot3(tip, s->up);

			check(down > 0.1 && down < 2.0, "base 0.1..2 below the post tip", rows[i].model, down);
			check(fabs(tip[0]) < 0.01f && fabs(tip[1]) < 0.01f, "base straight below the tip", rows[i].model, tip[0]);
		}
		/* same gun model -> same numbers */
		for (j = 0; j < i; j++)
		{
			if (!strcmp(rows[i].model, rows[j].model))
			{
				check(!memcmp(&rows[i].s, &rows[j].s, sizeof(vgAdsSight_t)), "rows of one gun model are equal", rows[i].model, j);
			}
		}
	}
}

/* Rear, front (and base) of a row, in world space for a given view. */
static void test_alignment(void)
{
	static const double views[][3] =
	{
		{ 0, 0, 0 }, { -60, 0, 0 }, { 70, 0, 0 }, { 0, 135, 0 }, { -45, -100, 0 },
		{ 30, 45, 0 }, { -20, 210, 8 }, { 85, -30, -12 }, { -85, 300, 15 }
	};
	static const double fovs[]       = { 75, 90, 100, 110, 120, 160 };
	static const double aspects[][2] = { { 16, 9 }, { 16, 10 }, { 4, 3 }, { 21, 9 } };
	int                 i, v, k, a;

	for (i = 0; i < NROWS; i++)
	{
		const vgAdsSight_t *s = &rows[i].s;
		vgAdsFrame_t       gun, view, world;
		float              r[3], f[3], b[3], upView[3], zero[3] = { 0, 0, 0 };
		int                postOverFlat = memcmp(s->front, s->base, sizeof(s->front)) != 0;

		check(vg_AdsPose_SolveGun(s, &gun) == 1, "solves", rows[i].model, 0);

		/* in view space: front on the axis in front of the eye */
		vg_AdsPose_Point(&gun, s->front, f);
		vg_AdsPose_Point(&gun, s->rear, r);
		vg_AdsPose_Point(&gun, s->base, b);
		check(f[0] > 3.f, "front sight in front of the eye", rows[i].model, f[0]);
		check(fabs(f[1]) < 1e-3 && fabs(f[2]) < 1e-3, "front sight on the centre", rows[i].model, f[1] + f[2]);
		if (!postOverFlat)
		{
			check(fabs(r[1]) < 1e-3 && fabs(r[2]) < 1e-3, "rear sight on the centre", rows[i].model, r[1] + r[2]);
			check(fabs(r[0] - s->relief) < 1e-3, "rear sight relief units ahead", rows[i].model, r[0]);
		}
		else
		{
			/* the rear edge covers exactly the post's foot */
			check(fabs(r[1] / r[0] - b[1] / b[0]) < 1e-4 && fabs(r[2] / r[0] - b[2] / b[0]) < 1e-4,
			      "rear edge on the post's foot", rows[i].model, r[2] / r[0] - b[2] / b[0]);
			check(r[2] < 0.f, "post tip above the rear edge", rows[i].model, r[2]);
		}
		/* a turn, not a mirror: the gun's axes stay right-handed (a
		 * flipped "left" keeps every sight on the centre but draws the
		 * gun mirrored, so the centre checks alone would not see it) */
		{
			double det = gun.ax[0][0] * (gun.ax[1][1] * gun.ax[2][2] - gun.ax[1][2] * gun.ax[2][1])
			             - gun.ax[0][1] * (gun.ax[1][0] * gun.ax[2][2] - gun.ax[1][2] * gun.ax[2][0])
			             + gun.ax[0][2] * (gun.ax[1][0] * gun.ax[2][1] - gun.ax[1][1] * gun.ax[2][0]);

			check(fabs(det - 1.0) < 1e-4, "gun axes are a rotation (det +1)", rows[i].model, det);
		}
		/* level: the gun's up has no sideways part on the screen */
		vg_AdsPose_Point(&gun, s->up, upView);
		{
			float o[3];

			vg_AdsPose_Point(&gun, zero, o);
			check(fabs(upView[1] - o[1]) < 1e-4 && upView[2] - o[2] > 0.9f, "gun is level", rows[i].model, upView[1] - o[1]);
		}

		/* every view: compose like cgame does and look from the eye */
		for (v = 0; v < (int)(sizeof(views) / sizeof(views[0])); v++)
		{
			float wf[3], wr[3], eye[3] = { 100.f, -2000.f, 64.f }, dirF[3], dirR[3];
			double lf, lr, c;

			anglesToAxis(views[v][0], views[v][1], views[v][2], &view);
			for (k = 0; k < 3; k++)
			{
				view.o[k] = eye[k];
			}
			vg_AdsPose_Compose(&gun, &view, &world);
			vg_AdsPose_Point(&world, s->front, wf);
			vg_AdsPose_Point(&world, postOverFlat ? s->front : s->rear, wr);
			for (k = 0; k < 3; k++)
			{
				dirF[k] = wf[k] - eye[k];
				dirR[k] = wr[k] - eye[k];
			}
			lf = sqrt(dot3(dirF, dirF));
			lr = sqrt(dot3(dirR, dirR));
			/* both on the view's forward ray (cos = 1); the Browning's and
			 * FG42's rear is AT the eye (relief 0): only the front counts */
			c = dot3(dirF, view.ax[0]) / lf;
			check(c > 1.0 - 1e-6, "front on the view ray at every view angle", rows[i].model, c);
			if (lr > 1e-3)
			{
				c = dot3(dirR, view.ax[0]) / lr;
				check(c > 1.0 - 1e-6, "rear on the view ray at every view angle", rows[i].model, c);
			}
		}

		/* every field of view and aspect: the centre pixel */
		for (k = 0; k < (int)(sizeof(fovs) / sizeof(fovs[0])); k++)
		{
			for (a = 0; a < (int)(sizeof(aspects) / sizeof(aspects[0])); a++)
			{
				double sx, sy, w = 270.0 * aspects[a][0], h = 270.0 * aspects[a][1];

				project(f, fovs[k], w, h, 1.2, &sx, &sy);
				check(fabs(sx) < 0.01 && fabs(sy) < 0.01, "front sight on the centre pixel", rows[i].model, sx + sy);
				if (!postOverFlat && s->relief > 0.f)   /* relief 0: the rear reference is the eye itself */
				{
					project(r, fovs[k], w, h, 1.2, &sx, &sy);
					check(fabs(sx) < 0.01 && fabs(sy) < 0.01, "rear sight on the centre pixel", rows[i].model, sx + sy);
				}
			}
		}
	}
}

/* A recoil frame: the hand's tag pushed back and tilted up. */
static void test_recoil(void)
{
	const vgAdsSight_t *s = &rows[0].s;
	vgAdsFrame_t       gun, idle, now, hand, placed;
	float              keeps[] = { 0.f, VG_ADS_ANIM_KEEP, 1.f };
	int                k, j;

	(void)vg_AdsPose_SolveGun(s, &gun);
	anglesToAxis(0, 0, 0, &idle);
	idle.o[0] = -2.4f;
	idle.o[1] = -5.2f;
	idle.o[2] = -7.2f;
	anglesToAxis(-6, 1, 0, &now);
	now.o[0] = idle.o[0] - 9.8f;
	now.o[1] = idle.o[1];
	now.o[2] = idle.o[2] - 0.7f;

	for (k = 0; k < 3; k++)
	{
		double moved, stock = sqrt(9.8 * 9.8 + 0.7 * 0.7);
		float  d[3];

		vg_AdsPose_HandForGun(&gun, &idle, &now, keeps[k], &hand);
		/* the engine: gun = tagNow placed in the hand */
		vg_AdsPose_Compose(&now, &hand, &placed);
		for (j = 0; j < 3; j++)
		{
			d[j] = placed.o[j] - gun.o[j];
		}
		moved = sqrt(dot3(d, d));
		/* the tag's own origin moves keep x the stock way; the tilt adds
		 * nothing to the origin (it turns about the tag) */
		check(fabs(moved - keeps[k] * stock) < 0.02 * stock + 1e-3, "keep share of the recoil push", "recoil", moved);
		if (keeps[k] == 0.f)
		{
			check(fabs(dot3(placed.ax[0], gun.ax[0]) - 1.0) < 1e-5, "keep 0: no recoil tilt", "recoil", dot3(placed.ax[0], gun.ax[0]));
		}
	}
	/* idle frame: the hand puts the gun exactly on the solved pose */
	vg_AdsPose_HandForGun(&gun, &idle, &idle, VG_ADS_ANIM_KEEP, &hand);
	vg_AdsPose_Compose(&idle, &hand, &placed);
	for (j = 0; j < 3; j++)
	{
		check(fabs(placed.o[j] - gun.o[j]) < 1e-4, "idle: gun on its pose", "recoil", placed.o[j] - gun.o[j]);
		check(fabs(dot3(placed.ax[j], gun.ax[j]) - 1.0) < 1e-5, "idle: gun axes on its pose", "recoil", 0);
	}
}

static void test_fade(void)
{
	float  last = 2.f;
	double maxStep = 0.0;
	int    i;

	check(vg_AdsPose_SleeveAlpha(0.f) == 1.f, "sleeve drawn at the hip", "fade", vg_AdsPose_SleeveAlpha(0.f));
	check(vg_AdsPose_SleeveAlpha(VG_ADS_FADE_FROM) == 1.f, "sleeve drawn up to FADE_FROM", "fade", 0);
	check(vg_AdsPose_SleeveAlpha(1.f) == 0.f, "sleeve gone at full aim", "fade", vg_AdsPose_SleeveAlpha(1.f));
	check(vg_AdsPose_SleeveAlpha(VG_ADS_FADE_TO) == 0.f, "sleeve gone from FADE_TO", "fade", 0);
	check(VG_ADS_FADE_FROM < VG_ADS_FADE_TO, "fade window not empty", "fade", 0);
	for (i = 0; i <= 1000; i++)
	{
		float a = vg_AdsPose_SleeveAlpha(i / 1000.f);

		check(a >= 0.f && a <= 1.f, "alpha in 0..1", "fade", a);
		check(a <= last, "alpha never rises while aiming", "fade", a);
		if (last <= 1.f && last - a > maxStep)
		{
			maxStep = last - a;
		}
		last = a;
	}
	/* smoothstep over a 0.5 window: the steepest step per 0.001 is 0.003 */
	check(maxStep < 0.0035, "no jump in the fade", "fade", maxStep);
}

static void test_degenerate(void)
{
	vgAdsSight_t s = rows[0].s;
	vgAdsFrame_t g;
	int          j;

	memcpy(s.base, s.rear, sizeof(s.base));
	check(vg_AdsPose_SolveGun(&s, &g) == 0, "rear == base is refused", "degenerate", 0);
	s = rows[0].s;
	for (j = 0; j < 3; j++)
	{
		s.up[j] = s.front[j] - s.rear[j];
	}
	check(vg_AdsPose_SolveGun(&s, &g) == 0, "up along the sight line is refused", "degenerate", 0);
	check(finite3(g.o) && finite3(g.ax[0]) && finite3(g.ax[1]) && finite3(g.ax[2]), "refused leaves finite numbers", "degenerate", 0);
}

int main(void)
{
	test_table();
	test_alignment();
	test_recoil();
	test_fade();
	test_degenerate();
	if (fails)
	{
		printf("test_vg_adspose: %d of %d checks FAILED\n", fails, checks);
		return 1;
	}
	printf("test_vg_adspose: all %d checks passed (%d sight rows)\n", checks, NROWS);
	return 0;
}
