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
 * bg_vg_stattail.h - extra numbers at the end of the weapon-stats commands
 * (ws / wws / gstats): " <name> <n1> <n2> ...". qagame builds them, cgame
 * reads them, and a server without the feature sends nothing. For the
 * thrown knives (VG_TK_WS_TAIL) and the poison syringes (VG_PO_WS_TAIL);
 * the older dog tag and Blueprint tails have their own code. No engine
 * header, tested by tests/throwknife.
 */

#ifndef VANGUARD_GAME_BG_VG_STATTAIL_H
#define VANGUARD_GAME_BG_VG_STATTAIL_H

#define VG_STAIL_VALUES 4                             /* most numbers per tail */
#define VG_STAIL_MAX    (8 + VG_STAIL_VALUES * 7)     /* size of the text      */

/** @brief Build the tail; name has at most 5 letters, numbers are clamped to 0..999999. */
void vg_StatTail_Build(char out[VG_STAIL_MAX], const char *name, const int *v, int n);

/** @brief Read the tail called name at argument idx into v[0..n).
 *  @return 1 if it is there and whole, else 0 and all v are 0 */
int vg_StatTail_Parse(const char *(*argv)(int idx), int idx, const char *name, int *v, int n);

/* Poison syringes (g_vg_fun_poison.c). */
#define VG_PO_WS_TAIL "vgpo"

typedef struct
{
	int injected;    /**< enemies poisoned */
	int damage;
	int kills;
} vg_po_stats_t;

#endif /* VANGUARD_GAME_BG_VG_STATTAIL_H */
