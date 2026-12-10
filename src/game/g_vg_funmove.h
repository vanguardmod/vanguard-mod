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
 * g_vg_funmove.h — qagame side of the fun-mode movement options (air
 * control, crouch slide): cvars, the packed "vgmv" CS_VG_FUN key that
 * both pmove sides decode, and the vg_funinfo line. Rules:
 * bg_vg_funmove.h, docs: docs/VG_FUN_MODE.md.
 *
 * Hooks into shared files are one call each (the fun-agent convention):
 *   vg_FunMove_RegisterCvars        vg_Fun_Init (g_vanguard.c)
 *   vg_FunMove_AppendConfigstring   vg_Fun_UpdateConfigstring (g_vanguard.c)
 *   vg_FunMove_AddInfo              vg_FM_BuildActiveList (g_vg_funmods.c)
 *   vg_FunMove_PmPacked             bg_pmove.c (server branch, declared there)
 */

#ifndef VANGUARD_GAME_G_VG_FUNMOVE_H
#define VANGUARD_GAME_G_VG_FUNMOVE_H

#include "g_local.h"

/** @brief Register vg_fun_aircontrol* and vg_fun_slide* (bg_vg_funmove.c table). */
void vg_FunMove_RegisterCvars(void);

/**
 * @brief Decide and pack this frame's movement settings and put them
 *        into the CS_VG_FUN info string as "vgmv" (removed when off).
 *        Also keeps the packed string for vg_FunMove_PmPacked, so the
 *        server's pmove decodes exactly what cgame gets.
 */
void vg_FunMove_AppendConfigstring(char *info, int size);

/** @brief The packed "vgmv" value last published ("" = both off). */
const char *vg_FunMove_PmPacked(void);

/** @brief Append the active movement options to the vg_funinfo list. */
void vg_FunMove_AddInfo(char *buf, int size);

#endif /* VANGUARD_GAME_G_VG_FUNMOVE_H */
