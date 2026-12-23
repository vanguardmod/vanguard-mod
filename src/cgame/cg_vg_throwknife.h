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
 * cg_vg_throwknife.h - throwing knives on the client: the key, the hand,
 * the sounds and the charge bar (cg_vg_throwknife.c).
 */

#ifndef VANGUARD_CGAME_CG_VG_THROWKNIFE_H
#define VANGUARD_CGAME_CG_VG_THROWKNIFE_H

/** @brief New map / vid_restart: sounds, forget old state (CG_Init). */
void CG_VgKnife_Init(void);

/** @brief Leaving: let go of the button (CG_Shutdown). */
void CG_VgKnife_Shutdown(void);

/** @brief Alt Weapon pressed (CG_AltWeapon_f). qtrue = it winds up a
 *         knife, qfalse = the stock Alt Weapon goes on. */
qboolean CG_VgKnife_Weapalt(void);

/** @brief The command and bind `vg_throwknife`. */
void CG_VgKnife_f(void);

/** @brief Per frame after prediction: notice that the key went up. */
void CG_VgKnife_Frame(void);

/** @brief EV_VG_KNIFE, parm VG_TK_EV_*. */
void CG_VgKnife_Event(centity_t *cent, vec3_t position);

/** @brief Move the first-person hand while winding up and throwing. */
void CG_VgKnife_ViewWeapon(refEntity_t *hand, const playerState_t *ps);

/** @brief Charge bar under the crosshair. */
void CG_VgKnife_Draw2D(void);

/** @brief Does the HUD show a knife count? (feature on for this server) */
qboolean CG_VgKnife_ShowCount(void);

/** @brief +stats window: read the server's knife tail at *iArg. qtrue = show it. */
qboolean CG_VgKnife_StatsTail(int *iArg, vg_tk_stats_t *out);

/** @brief The same for /weaponstats in the console. */
void CG_VgKnife_WeaponStatsTail(unsigned int *iArg, void (*txt_dump)(const char *));

/** @brief The tail of the poison syringes after it, the same two ways. */
qboolean CG_VgPoison_StatsTail(int *iArg, vg_po_stats_t *out);
void CG_VgPoison_WeaponStatsTail(unsigned int *iArg, void (*txt_dump)(const char *));

#endif /* VANGUARD_CGAME_CG_VG_THROWKNIFE_H */
