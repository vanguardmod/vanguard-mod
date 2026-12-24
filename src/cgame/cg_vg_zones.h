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


/*
 * cg_vg_zones.h - fun mode danger zones, client side (cg_vg_zones.c).
 */

#ifndef VANGUARD_CGAME_CG_VG_ZONES_H
#define VANGUARD_CGAME_CG_VG_ZONES_H

#include "../game/bg_vg_zones.h"

/** @brief cgame start: forget everything, ask the server for the zones. */
void CG_VG_Zones_Init(void);
/** @brief map_restart: the server starts without zones, too. */
void CG_VG_Zones_Clear(void);
/** @brief "vgdz" and "vgdzin"; qfalse for every other command. */
qboolean CG_VG_Zones_ServerCommand(const char *cmd);
/** @brief The zones to draw on the command map, 0 when switched off. */
int CG_VG_Zones_Get(const vg_dz_t **out);
/** @brief The warning text after walking into a zone. */
void CG_VG_Zones_Draw2D(void);

#endif /* VANGUARD_CGAME_CG_VG_ZONES_H */
