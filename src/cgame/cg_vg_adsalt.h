/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * cg_vg_adsalt.h - aim down sights on the stock Alt Weapon key
 * (weapalt, MOUSE2 by default). Owner decisions 2026-12-13: "It must be
 * possible to put two functions on MOUSE2", smart by weapon, and "like
 * the knife throw, it should simply be bound directly to the alt
 * function": weapalt keeps its stock alt function where the weapon has
 * one the player can use (scope, rifle grenade, silencer, MG bipod) and
 * aims down the sights where it has none. No new command, no new bind;
 * cg_vgAdsOnAlt 0 makes weapalt fully stock again.
 *
 * Rules (SDK-free, unit-tested): src/game/bg_vg_ads.h vg_ADS_AltBranch
 * and the hold bookkeeping vg_ADS_AltHold*. Player docs:
 * docs/VG_FUN_MODE.md "Aim down sights", "The Alt Weapon key aims too".
 *
 * Hooks (one call each):
 *   CG_VgAdsAlt_Weapalt                     cg_weapons.c CG_AltWeapon_f
 *   CG_VgAdsAlt_Frame                       cg_vg_ads.c CG_VgAds_Frame
 *   CG_VgAdsAlt_Reset / CG_VgAdsAlt_Shutdown cg_vg_ads.c CG_VgAds_Init / CG_VgAds_Shutdown
 */

#ifndef VANGUARD_CGAME_CG_VG_ADSALT_H
#define VANGUARD_CGAME_CG_VG_ADSALT_H

/**
 * @brief Called by weapalt (CG_AltWeapon_f) after its stock "nothing to
 *        do" checks: qtrue = this press aims down the sights (done, the
 *        stock alt must not run), qfalse = run the stock weapalt as
 *        always. Never both.
 */
qboolean CG_VgAdsAlt_Weapalt(void);

/** @brief Per frame: end a held aim when its key is up or the press no
 *         longer applies (weapon, death, limbo, server, opt-out). */
void CG_VgAdsAlt_Frame(void);

/** @brief New map / vid_restart: forget a running hold. */
void CG_VgAdsAlt_Reset(void);

/** @brief Leaving: release a running hold, then forget it. */
void CG_VgAdsAlt_Shutdown(void);

#endif /* VANGUARD_CGAME_CG_VG_ADSALT_H */
