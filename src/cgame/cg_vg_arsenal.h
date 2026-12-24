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
 * cg_vg_arsenal.h - client side of the PPSh and the bundle grenade, see
 * cg_vg_arsenal.c. Include after cg_local.h.
 */

#ifndef VANGUARD_CGAME_CG_VG_ARSENAL_H
#define VANGUARD_CGAME_CG_VG_ARSENAL_H

#include "../game/bg_vg_rules.h"

/** @brief CS_VG_FUN is new: put the server's PPSh into the tables. */
void vg_CG_ArsenalConfig(void);
/** @brief The small play rules the client needs (bg_vg_rules.h). */
const vg_rulesPm_t *vg_CG_RulesPm(void);

/** @brief Weapon file to load: "weapons/<name>_own.weap" when the pk3s have
 *         one, else "weapons/<name>.weap" (stock models and sounds). */
const char *vg_CG_ArsenalWeapFile(const char *name);

#endif /* VANGUARD_CGAME_CG_VG_ARSENAL_H */
