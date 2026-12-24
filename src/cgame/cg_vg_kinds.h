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
 * cg_vg_kinds.h - see cg_vg_kinds.c. Include after cg_local.h.
 */

#ifndef VANGUARD_CGAME_CG_VG_KINDS_H
#define VANGUARD_CGAME_CG_VG_KINDS_H

#include "../game/bg_vg_kinds.h"

/** @brief Slot of a weapon that can have kinds, -1 = this one never has. */
int CG_VG_KindSlot(int weapon);
/** @brief Chosen kind: what he asked for a moment ago, else the server's word. */
int CG_VG_Kind(vg_kindSlot_t slot);
/** @brief Kinds he may choose, 0 = no choice. */
int CG_VG_KindMask(vg_kindSlot_t slot);
/** @brief Name of a kind, translated. */
const char *CG_VG_KindName(vg_kindSlot_t slot, int kind);
/** @brief cg.time of the last change of a kind. */
int CG_VG_KindTime(void);

/** @brief Number key "bank" pressed; qtrue = it changed the kind. */
qboolean CG_VG_Kinds_Bank(int bank);
/** @brief The stock code picked this weapon by the same key as the one before:
 *         a round through the key starts with the first kind. */
void CG_VG_Kinds_Restart(int weapon);
/** @brief Alt weapon key; qtrue = it changed the kind. */
qboolean CG_VG_Kinds_Alt(void);
/** @brief /vg_nextkind */
void CG_VG_NextKind_f(void);
/** @brief Ask for a kind (the vg_tripmine command). */
void CG_VG_Kinds_Want(vg_kindSlot_t slot, int kind);
/** @brief New map or restart: the server has forgotten the choice. */
void CG_VG_Kinds_Clear(void);

/** @brief List of the carried weapons (cg_vg_weaponlist.c). */
void CG_VG_WeaponList_Init(void);
/** @brief A number key was pressed: show the list. */
void CG_VG_WeaponList_Key(void);
void CG_VG_WeaponList_Draw(void);

/** @brief Fire of a Molotov cocktail and the burning bottle (cg_vg_fire.c). */
void CG_VG_FireInit(void);
/** @return qtrue = it is a fire, there is no bottle to draw. */
qboolean CG_VG_Fire(centity_t *cent);

#endif /* VANGUARD_CGAME_CG_VG_KINDS_H */
