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
 * bg_vg_zones.h - fun mode danger zones (vg_fun_dangerzones): the parts
 * the server and the client share.
 *
 * A covert ops marks a place through his binoculars. His team sees it as
 * a circle on the command map, and gets a warning when a team mate walks
 * in. No engine types here, so tests/zones needs only a C compiler.
 * Server: g_vg_fun_zones.c, client: cg_vg_zones.c.
 */

#ifndef VANGUARD_GAME_BG_VG_ZONES_H
#define VANGUARD_GAME_BG_VG_ZONES_H

#define VG_DZ_MAX        16        /* per team: fits one server command      */
#define VG_DZ_LEAVE      64        /* units a player must go beyond the edge
                                    * before the zone can warn him again     */
#define VG_DZ_CMD        "vgdz"    /* server command: the team's zones        */
#define VG_DZ_WARN_CMD   "vgdzin"  /* server command: you walked into one     */

typedef struct
{
	int x, y, z, radius;
	int end;                       /* level time it disappears, 0 = map end   */
} vg_dz_t;

/**
 * @brief Is a player in the zone? The zone is a cylinder: the circle on
 *        the map, and as high above and below the mark as it is wide, so
 *        that a tunnel far under a marked square stays quiet.
 * @param wasIn 1 = he was inside: the edge is VG_DZ_LEAVE further out, so
 *              walking along it does not warn again and again
 */
int vg_DZ_Inside(const vg_dz_t *d, float x, float y, float z, int wasIn);

/** @brief "x y z r end;x y z r end;..." Returns 0 when it does not fit. */
int vg_DZ_Pack(char *out, int size, const vg_dz_t *d, int num);

/** @brief Number of zones, 0 for an empty or malformed string. */
int vg_DZ_Unpack(const char *in, vg_dz_t *d, int max);

#endif /* VANGUARD_GAME_BG_VG_ZONES_H */
