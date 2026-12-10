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
 * cg_vg_loading.h - the hub-style map loading screen (menu redesign
 * stage 2). Own header instead of cg_local.h so the many branches that
 * edit cg_local.h do not collide on this line.
 */

#ifndef VANGUARD_CGAME_CG_VG_LOADING_H
#define VANGUARD_CGAME_CG_VG_LOADING_H

/* Draw the loading screen; CG_DrawConnectScreen calls it every refresh
 * while the map loads (replaces upstream's campaign-map panel). */
void CG_VgLoading_Draw(void);

/* Translated game type name ("Objective"), defined in cg_loadpanel.c
 * (upstream has no prototype for it in a header). */
const char *CG_LoadPanel_GameTypeName(gametype_t gt);

#endif /* VANGUARD_CGAME_CG_VG_LOADING_H */
