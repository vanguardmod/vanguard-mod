/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * cg_vg_ads.h - client half of the fun-mode feature "aim down sights"
 * (v0.25.0-dev3): the +vg_ads key (hold or toggle), the view weapon
 * that slides to its sights, the zoom, the mouse speed while aiming and
 * the crosshair. The server decides everything that matters for the
 * game (bg_vg_ads.h, g_vg_ads.c); this file only shows it.
 *
 * Hooks (one call each):
 *   CG_VgAds_Init / CG_VgAds_Shutdown   cg_main.c CG_Init / CG_Shutdown
 *   CG_VgAds_Down_f / CG_VgAds_Up_f     cg_consolecmds.c "+vg_ads" / "-vg_ads"
 *   CG_VgAds_Frame                      cg_view.c, right after CG_PredictPlayerState
 *   CG_VgAds_ZoomFov                    cg_view.c CG_CalcFov, before the widescreen step
 *   CG_VgAds_SensScale                  cg_view.c CG_CalcFov, after the stock sensitivity
 *   CG_VgAds_ViewWeapon                 cg_weapons.c CG_AddViewWeapon
 *   CG_VgAds_HideCrosshair              cg_draw.c CG_DrawCrosshair
 * Aiming with the stock Alt Weapon key (weapalt) on weapons without an
 * alt function lives in cg_vg_adsalt.c and uses the accessors at the
 * end of this header.
 */

#ifndef VANGUARD_CGAME_CG_VG_ADS_H
#define VANGUARD_CGAME_CG_VG_ADS_H

#include "../game/bg_vg_ads.h"   /* vg_ads_t of CG_VgAds_Settings (SDK-free, guarded) */

/** @brief New map / vid_restart: release a +useitem left over from before. */
void CG_VgAds_Init(void);

/** @brief Leaving: release +useitem so no key stays "down" in the engine. */
void CG_VgAds_Shutdown(void);

/** @brief "+vg_ads": hold = press the engine's +useitem, toggle = flip. */
void CG_VgAds_Down_f(void);

/** @brief "-vg_ads": hold = release +useitem, toggle = nothing. */
void CG_VgAds_Up_f(void);

/**
 * @brief Once per frame after prediction: decode the server settings,
 *        compute the shown aim fraction (interpolated between snapshots
 *        for a followed player and in demos) and end a toggled aim when
 *        the player sprints, dies, switches the weapon or the server
 *        has no ADS.
 */
void CG_VgAds_Frame(void);

/** @brief The shown aim fraction 0..1, eased (0 = hip, no ADS). */
float CG_VgAds_Frac(void);

/** @brief fov_x zoomed by the current aim (unchanged when not aiming). */
float CG_VgAds_ZoomFov(float fov_x);

/** @brief Mouse sensitivity factor for the current aim (1 = unchanged). */
float CG_VgAds_SensScale(void);

/**
 * @brief Move the first-person weapon towards its sight pose. hand is the
 *        stock-placed hand model (hModel and animation frame already
 *        set), angles the stock gun angles (bob, drift, kick included).
 *        No-op without aim or without a sight row (cg_vg_adssights.h).
 */
void CG_VgAds_ViewWeapon(refEntity_t *hand, int weapon, const vec3_t angles);

/**
 * @brief Register the sleeve-fade twin skins (models/vanguard/ads/) and
 *        their stock originals. Once per map load, next to the weapons
 *        (CG_RegisterGraphics): the renderer hands out one handle per
 *        skin name, so the stock handle found here is the one the
 *        weapon's .weap registered.
 */
void CG_VgAds_RegisterFade(void);

/**
 * @brief While aiming, swap a first-person gun / part entity's stock skin
 *        for its sleeve-fade twin and set the fade alpha. Only for the
 *        view weapon (CG_AddPlayerWeapon with ps). Returns qtrue when the
 *        entity was changed - the caller then puts shaderRGBA back after
 *        adding it, so the next part draws with the stock colour.
 */
qboolean CG_VgAds_FadeSkin(refEntity_t *ent, int weapon);


/** @brief qtrue while the sights replace the crosshair (cg_vgAdsCrosshair 0). */
qboolean CG_VgAds_HideCrosshair(void);

/*
 * For aiming with the Alt Weapon key (cg_vg_adsalt.c, 2026-12-13): it
 * toggles through CG_VgAds_Down_f above and reads these, so +vg_ads and
 * weapalt share one settings block, one toggle and one "can aim at all".
 */

/** @brief The server's settings decoded this frame ("vgads"; all-off
 *         without the key, i.e. on cup servers). */
const vg_ads_t *CG_VgAds_Settings(void);

/** @brief qtrue for a normal, living player in a team: not dead, not in
 *         limbo, not spectating or following, not a demo. The toggle
 *         ends when this turns qfalse. */
qboolean CG_VgAds_PlayerActive(void);

#endif /* VANGUARD_CGAME_CG_VG_ADS_H */
