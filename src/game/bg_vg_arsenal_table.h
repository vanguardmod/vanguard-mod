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
 * bg_vg_arsenal_table.h - see bg_vg_arsenal_table.c. Include after the
 * module's own local header.
 */

#ifndef VANGUARD_GAME_BG_VG_ARSENAL_TABLE_H
#define VANGUARD_GAME_BG_VG_ARSENAL_TABLE_H

#include "bg_vg_arsenal.h"

/** @brief Write the PPSh settings into this module's weapon and class tables. */
void vg_BG_PpshApply(const vg_ppsh_t *p);

/**
 * @brief vg_fun_smg_choice: MP40 and Thompson in the lists of every class
 *        that has one of them, whatever the team. on 0 = the stock lists.
 *        Call before vg_BG_PpshApply, which keeps the PPSh behind it.
 */
void vg_BG_SmgApply(int on);

/**
 * @brief The class lists and the weapon table with all three settings, in
 *        the one order that works: second SMG, PPSh, shotgun last.
 */
void vg_BG_ClassWeaponsApply(int bothSmgs, const vg_ppsh_t *ppsh, const vg_shotgun_t *sg);

#endif /* VANGUARD_GAME_BG_VG_ARSENAL_TABLE_H */
