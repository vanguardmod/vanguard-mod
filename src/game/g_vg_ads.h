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
 * g_vg_ads.h - qagame side of the fun-mode feature "aim down sights"
 * (vg_fun_ads*): cvars, the packed "vgads" CS_VG_FUN key that both
 * pmove sides decode, the spread bonus for Bullet_Fire, the bot filter
 * and the vg_funinfo line. Rules: bg_vg_ads.h, docs: docs/VG_FUN_MODE.md.
 *
 * Hooks into shared files are one call each (the fun-agent convention):
 *   vg_FunAds_RegisterCvars        vg_Fun_Init (g_vanguard.c)
 *   vg_FunAds_AppendConfigstring   vg_Fun_UpdateConfigstring (g_vanguard.c)
 *   vg_FunAds_AddInfo              vg_FM_BuildActiveList (g_vg_funmods.c)
 *   vg_FunAds_FilterCmd            ClientThink_real (g_active.c)
 *   vg_FunAds_SpreadScale          Bullet_Fire (g_weapon.c)
 *   vg_FunAds_PmPacked             bg_pmove.c (server branch, declared there)
 */

#ifndef VANGUARD_GAME_G_VG_ADS_H
#define VANGUARD_GAME_G_VG_ADS_H

#include "g_local.h"

/** @brief Register vg_fun_ads and vg_fun_ads_* (bg_vg_ads.c table). */
void vg_FunAds_RegisterCvars(void);

/**
 * @brief Decide and pack this frame's ADS settings and put them into the
 *        CS_VG_FUN info string as "vgads" (removed when off). Also keeps
 *        the packed string for vg_FunAds_PmPacked and the decoded copy
 *        for vg_FunAds_SpreadScale.
 */
void vg_FunAds_AppendConfigstring(char *info, int size);

/** @brief The packed "vgads" value last published ("" = off). */
const char *vg_FunAds_PmPacked(void);

/** @brief Append "aim down sights" to the vg_funinfo list while it runs. */
void vg_FunAds_AddInfo(char *buf, int size);

/**
 * @brief Before Pmove: bots never aim down sights (owner rule; Omni-bot
 *        does not know the feature and its aim code must not get an
 *        accuracy bonus by an accidental bit). Clears VG_ADS_BUTTON.
 */
void vg_FunAds_FilterCmd(gentity_t *ent, usercmd_t *cmd);

/** @brief Bullet spread multiplier for ent's current aim (1.0 = stock). */
float vg_FunAds_SpreadScale(gentity_t *ent);


#endif /* VANGUARD_GAME_G_VG_ADS_H */
