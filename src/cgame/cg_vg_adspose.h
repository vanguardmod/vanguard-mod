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
 * cg_vg_adspose.h - SDK-free geometry of the fun-mode "aim down sights"
 * view weapon (v0.25.0-dev4 sight polish). cg_vg_ads.c feeds it the
 * engine's numbers; tests/ads/test_vg_adspose.c feeds it test numbers.
 *
 * Why a separate, SDK-free file
 * -----------------------------
 * dev3 kept hand-tuned "where is the hand model" numbers per weapon and
 * added them to the view angles as Euler angles. Two problems came out
 * of the owner's screenshots and the tests behind this file:
 *   - a hand-tuned pose only looks right where it was tuned (cg_fov 90,
 *     no recoil, level view); the Sten's was 8 units off its sight line
 *     and covered the aim point with the receiver end cap;
 *   - Euler offsets do not add: (view pitch + pose pitch, view yaw +
 *     pose yaw) is not "the pose, seen from the view", so the sights
 *     drifted off the centre when looking up or down.
 * Here every weapon is described by what a shooter lines up - the rear
 * sight, the front sight and how far the eye stays behind the rear
 * sight - and the pose is SOLVED from that with matrices. A test can
 * then check the one thing that matters for every weapon at every view
 * angle: rear and front sight on the screen centre. That needs plain C
 * without the game headers, hence this file (C90, <math.h> only).
 *
 * Coordinates
 * -----------
 * vgAdsFrame_t is a placed coordinate system like the engine's
 * orientation_t / refEntity_t: o = its origin in the parent space,
 * ax[i] = its local axis i (x forward, y left, z up) in the parent
 * space. A local point p is p_parent = o + p[0]*ax[0] + p[1]*ax[1] +
 * p[2]*ax[2]. "View space" is the eye: origin at the eye, x along the
 * line of sight, y left, z up - the camera of the first-person view.
 */

#ifndef INCLUDE_CG_VG_ADSPOSE_H
#define INCLUDE_CG_VG_ADSPOSE_H

typedef struct
{
	float o[3];       /* origin in the parent space                 */
	float ax[3][3];   /* local x, y, z axes in the parent space      */
} vgAdsFrame_t;

/*
 * One weapon's sight picture, in the coordinates of its first-person
 * GUN model (the model the hand model carries on "tag_weapon", in the
 * idle frame). Gun-model space and not hand-model space, because the
 * gun model is what has the sights: the scoped K43 and Garand carry the
 * same gun models as the rifle-grenade Kar98 and M1 on other hands, and
 * a changed hand animation in a later ETLegacy can not move the sights.
 *
 *   rear   - the rear sight's aiming point (notch bottom, peep centre,
 *            leaf top);
 *   front  - the front sight's aiming point (post tip); rear and front
 *            together are the line of sight;
 *   base   - for a "post over flat" sight picture (the Sten's rear peep
 *            is a solid disc in the model) the point of the front sight
 *            that the rear edge lines up with; equal to front for a
 *            normal notch-and-post sight;
 *   up     - the gun-model direction that should look vertical on the
 *            screen (the gun is not always modelled level: a canted
 *            pistol in the hand, a rifle pitched in the model file);
 *   relief - distance of the eye behind the rear sight along the line
 *            of sight, in units. Chosen per weapon: short enough that
 *            the sleeves and the forearm stay out of the picture, long
 *            enough that the receiver is not cut by the near plane
 *            (r_znear 3). 0 for the two weapons whose rear sight would
 *            block everything (FG42 scope mount, Browning leaf without
 *            an aperture in the model): the eye then sits ON the rear
 *            reference, the front sight is what is aimed with.
 */
typedef struct
{
	float rear[3];
	float front[3];
	float base[3];
	float up[3];
	float relief;
} vgAdsSight_t;

/*
 * Share of the hand model's own animation (the recoil of a shot: the
 * Colt's hand jumps 8.7 units, the bolt rifles' 9.8) that stays visible
 * at full aim. 1 = stock: with the eye 14..26 units behind the rear
 * sight such a jump throws the rear sight into the camera. 0 = the gun
 * frozen on the sight line: no feedback at all. A quarter keeps every
 * shot visible as a short push of the gun while the sights stay on the
 * target (checked on the Colt, Kar98, M1, MG42, Thompson; ads-polish
 * evidence, "recoil").
 */
#define VG_ADS_ANIM_KEEP 0.25f

/*
 * Sleeve fade: the sleeve (and for the FG42 the left hand) surfaces of
 * the weapons in cg_vg_adssights.h are drawn with a skin whose
 * sleeve shader fades with the entity alpha (scripts/vanguard_ads.shader).
 * Fully drawn up to VG_ADS_FADE_FROM of the shown aim fraction, gone
 * from VG_ADS_FADE_TO on: the sleeve is part of the "from the hip" look
 * and should only leave while the weapon travels to the eye.
 */
#define VG_ADS_FADE_FROM 0.25f
#define VG_ADS_FADE_TO   0.75f

/** out = local placed in parent, i.e. local's coordinates one level up. */
void vg_AdsPose_Compose(const vgAdsFrame_t *local, const vgAdsFrame_t *parent, vgAdsFrame_t *out);

/** out = the inverse placement (parent seen from in); in must be orthonormal. */
void vg_AdsPose_Invert(const vgAdsFrame_t *in, vgAdsFrame_t *out);

/** out = point p (local coordinates of f) in f's parent space. */
void vg_AdsPose_Point(const vgAdsFrame_t *f, const float p[3], float out[3]);

/**
 * Place the gun model in VIEW space so that its sight line runs through
 * the eye along the view direction: the eye sits relief units behind the
 * rear sight on the line base -> rear, the view looks from the eye at
 * the front sight, and s->up looks up. Returns 0 for a degenerate sight
 * (rear == base, or up along the line of sight) and leaves gun as the
 * identity then, 1 otherwise.
 */
int vg_AdsPose_SolveGun(const vgAdsSight_t *s, vgAdsFrame_t *gun);

/**
 * The hand model's placement in view space that puts the gun at gunView.
 * tagIdle / tagNow: "tag_weapon" of the hand model in the idle frame and
 * in the frame shown now (hand-model coordinates). animKeep: the share
 * of the hand animation (tagIdle -> tagNow) that stays visible, see
 * VG_ADS_ANIM_KEEP; 1 = the stock animation unchanged.
 */
void vg_AdsPose_HandForGun(const vgAdsFrame_t *gunView, const vgAdsFrame_t *tagIdle,
                           const vgAdsFrame_t *tagNow, float animKeep, vgAdsFrame_t *hand);

/** Entity alpha 0..1 for the fading sleeve at shown aim fraction frac. */
float vg_AdsPose_SleeveAlpha(float frac);

#endif /* INCLUDE_CG_VG_ADSPOSE_H */
