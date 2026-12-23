/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 *
 * VanguardMod is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * VanguardMod is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with VanguardMod. If not, see <https://www.gnu.org/licenses/>.
 */


/* cg_vg_tjhud.h - Trickjump HUD: pressed keys, strafe bar, jump speeds. */

#ifndef VANGUARD_CGAME_CG_VG_TJHUD_H
#define VANGUARD_CGAME_CG_VG_TJHUD_H

/** @brief The key display on its own, for cg_vgTjKeys 2 (every mode). */
void CG_VgTjHud_KeysEverywhere(void);

/**
 * @brief All three parts for the shown player while Trickjump runs.
 * @param own    qtrue = ourselves (predicted), qfalse = somebody we follow
 * @param runId  changes when a new run starts, so the jump list restarts
 */
void CG_VgTjHud_Draw(const playerState_t *ps, qboolean own, int runId);

/** @brief Highest speed since the jump list started. */
int CG_VgTjHud_MaxSpeed(void);

/** @brief Trickjump with vg_mode_trickjump_ghost: leave out a player who
 *         stands in our own body, we would look at his inside (CG_Player). */
qboolean CG_VgTjHud_HidePlayer(const centity_t *cent);

#endif /* VANGUARD_CGAME_CG_VG_TJHUD_H */
