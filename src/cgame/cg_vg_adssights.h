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
 * cg_vg_adssights.h - the sight picture of every "aim down sights"
 * weapon (v0.25.0-dev4). No include guard on purpose: an X-macro table,
 * included where VG_ADS_SIGHT is defined - cg_vg_ads.c turns each row
 * into a vgAdsSight_t keyed by the weapon number, the SDK-free unit test
 * (tests/ads/test_vg_adspose.c) drops the weapon token and checks the
 * numbers. That way the test runs on exactly the numbers that ship.
 *
 *   VG_ADS_SIGHT(weapon, model,
 *                rear x/y/z, front x/y/z, base x/y/z, up x/y/z, relief)
 *
 * weapon - the WP_ number (only read by cgame);
 * model  - the first-person gun model's base name; rows with the same
 *          model must carry the same numbers (tested);
 * rear, front, base, up, relief - see vgAdsSight_t in cg_vg_adspose.h.
 *
 * How the numbers were found
 * --------------------------
 * Measured on the models themselves, not by eye: the stock models were
 * read (not changed, not re-exported) by an offline tool that places
 * them exactly like CG_AddPlayerWeapon does (hand model, "tag_weapon",
 * parts on the hand's tags, the .weap skins) and renders the first-person
 * picture with the engine's projection (cg_fov, the 4:3 -> widescreen
 * step, the ADS zoom, r_znear 3). The rear and front sight points are
 * model vertices (notch bottom / post tip), "up" keeps each gun level
 * as the shooter sees it, and the relief was chosen per weapon on
 * renders at cg_fov 90 / 110 / 120 in 16:10 and 4:3, then checked in
 * the game (docs/VG_FUN_MODE.md "Sight poses"). Gun-model coordinates,
 * idle frame.
 *
 * Why one relief for every cg_fov: the sight line runs through the eye,
 * so the sights sit on the screen centre at every field of view; only
 * the gun's size changes, exactly like the stock weapon at the hip. A
 * relief that shrinks with a wider fov would keep the gun's size but
 * push the receiver into the near plane (r_znear 3) at fov 120.
 *
 * What the rows can not fix (model limits; a fix needs a model edit):
 * the Sten's rear peep is a solid disc (no hole), so it is aimed "post
 * over the disc"; the Browning's rear leaf has no aperture, so the eye
 * sits in front of the leaf and aims with the front sight alone; the
 * FG42's built-in scope mount stands where the rear sight would be, so
 * the eye sits in front of the mount above the receiver flat.
 */

/* pistols: rear notch on the slide / toggle, front post in it (relief
 * 18: the forearm leaves the lower right corner, dev3's 26..31 filled it) */
VG_ADS_SIGHT(WP_LUGER, "luger",
             18.809f, -3.577f, -2.069f,  35.559f, -2.587f, -2.369f,  35.559f, -2.587f, -2.369f,  0.010f, 0.128f, 0.992f,  18.0f)
VG_ADS_SIGHT(WP_SILENCER, "silencer",
             18.841f, -3.576f, -2.078f,  35.571f, -2.586f, -2.373f,  35.571f, -2.586f, -2.373f,  0.010f, 0.128f, 0.992f,  18.0f)
VG_ADS_SIGHT(WP_COLT, "colt",
             23.691f, -4.356f, -1.128f,  35.891f, -3.986f, -1.048f,  35.891f, -3.986f, -1.048f,  -0.007f, 0.0f, 1.000f,  18.0f)
VG_ADS_SIGHT(WP_SILENCED_COLT, "silencedcolt",
             23.656f, -4.300f, -1.177f,  35.856f, -3.913f, -1.010f,  35.856f, -3.913f, -1.010f,  -0.014f, 0.012f, 1.000f,  18.0f)

/* sub-machine guns. MP40 / Thompson: rear notch, hooded front post, the
 * left sleeve fades (it was the Thompson's lower-left blob). Sten: post
 * over the rear disc (base = the post's foot), eye above the receiver
 * end cap instead of behind it (dev3's black octagon over the aim point).
 * MP34: relief 16 keeps the receiver out of the near plane. */
VG_ADS_SIGHT(WP_MP40, "mp40",
             16.816f, -3.374f, 2.970f,  36.766f, -3.609f, 1.469f,  36.766f, -3.609f, 1.469f,  0.074f, -0.071f, 0.995f,  14.0f)
VG_ADS_SIGHT(WP_THOMPSON, "thompson",
             10.091f, -2.436f, 2.342f,  29.891f, -2.516f, 0.122f,  29.891f, -2.516f, 0.122f,  0.111f, 0.0f, 0.994f,  10.0f)
VG_ADS_SIGHT(WP_STEN, "sten",
             3.534f, -0.205f, 8.633f,  25.584f, -0.595f, 6.253f,  25.584f, -0.595f, 5.853f,  0.114f, -0.002f, 0.993f,  14.0f)
VG_ADS_SIGHT(WP_MP34, "mp34",
             -1.937f, -0.322f, 9.965f,  41.530f, -0.663f, 4.441f,  41.530f, -0.663f, 4.441f,  0.125f, -0.090f, 0.988f,  16.0f)

/* rifles through the irons. Kar98 (and the scoped K43 on the same gun
 * model; its scope then hangs above the picture), M1 Garand (and the
 * scoped Garand; its scope sits to the left as on the real rifle). The
 * sleeves fade. Relief 26 on the Kar98: shorter puts the receiver's
 * inside into the near plane. */
VG_ADS_SIGHT(WP_KAR98, "kar98",
             18.096f, -3.511f, -0.907f,  58.645f, -1.219f, -0.459f,  58.645f, -1.219f, -0.459f,  -0.003f, -0.135f, 0.991f,  26.0f)
VG_ADS_SIGHT(WP_K43, "kar98",
             18.096f, -3.511f, -0.907f,  58.645f, -1.219f, -0.459f,  58.645f, -1.219f, -0.459f,  -0.003f, -0.135f, 0.991f,  26.0f)
VG_ADS_SIGHT(WP_CARBINE, "m1_garand",
             14.397f, -6.807f, 9.255f,  80.101f, -3.831f, 11.564f,  80.101f, -3.831f, 11.564f,  -0.030f, -0.099f, 0.995f,  14.0f)
VG_ADS_SIGHT(WP_GARAND, "m1_garand",
             14.397f, -6.807f, 9.255f,  80.101f, -3.831f, 11.564f,  80.101f, -3.831f, 11.564f,  -0.030f, -0.099f, 0.995f,  14.0f)

/* FG42 (unscoped): eye in front of the scope mount, just above the
 * receiver flat; the front post tip is the aim point. The left hand
 * fades with the sleeve (it would float below the eye). */
VG_ADS_SIGHT(WP_FG42, "fg42",
             19.031f, -3.686f, 4.172f,  44.431f, -3.686f, 4.842f,  44.431f, -3.686f, 4.842f,  -0.026f, 0.0f, 1.000f,  0.0f)

/* carried MGs. MG42: rear V notch, front post; relief 32 keeps the
 * feed cover out of the near plane, the sleeves fade. Browning: the
 * eye sits on the rear leaf's top (relief 0, the leaf behind the
 * camera), the front sight's ring is the aim point. */
VG_ADS_SIGHT(WP_MOBILE_MG42, "mg42",
             -6.710f, -5.248f, 1.597f,  49.276f, -0.965f, 0.184f,  49.276f, -0.965f, 0.184f,  0.035f, -0.139f, 0.990f,  32.0f)
VG_ADS_SIGHT(WP_MOBILE_BROWNING, "brown30cal",
             -25.356f, -6.888f, 4.385f,  8.040f, -4.224f, 1.302f,  8.040f, -4.224f, 1.302f,  0.101f, -0.134f, 0.986f,  0.0f)
