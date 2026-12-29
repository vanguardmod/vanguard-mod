/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * g_vg_maps.h - hooks of g_vg_maps.c (vg_maps). All of them do nothing
 * while vg_maps is 0.
 */
#ifndef VANGUARD_GAME_G_VG_MAPS_H
#define VANGUARD_GAME_G_VG_MAPS_H

#include "g_local.h"

void vg_Maps_Init(void);
void vg_Maps_Frame(void);
void vg_Maps_MapEnd(void);      /* BeginIntermission                     */
void vg_Maps_Shutdown(void);

/** @brief Switched off or not its season: no /callvote map for it. */
qboolean vg_Maps_Blocked(const char *name);

/** @brief Always in the map vote: vg_mapvote_include or pinned. */
qboolean vg_Maps_VoteAlways(const char *name);

/**
 * @brief Maps for the map vote, as trap_FS_GetFileList gives them.
 * @return their number, 0 = take all files as without vg_maps
 */
int vg_Maps_VoteFiles(char *buf, int size);

/** @brief "vote yes|no" without a vote: a rating in warmup? */
qboolean vg_Maps_VoteKey(gentity_t *ent, qboolean yes);

/** @brief cgame has started again and forgotten the rating line. */
void vg_Maps_Resync(int slot);

/** @brief Client command "vgadm_maps": the list for the MAPS page. */
void vg_Maps_ClientRequest(gentity_t *ent);

/** @brief One line for the page, -1 = header. @return the next row, -1 = done */
int vg_Maps_GuiSend(int slot, int row);

#endif /* VANGUARD_GAME_G_VG_MAPS_H */
