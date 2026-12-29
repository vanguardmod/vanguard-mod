/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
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
 * cg_vg_extras.h - small additions to the player's screen that need no
 * file of their own (cg_vg_extras.c).
 */

#ifndef VANGUARD_CGAME_CG_VG_EXTRAS_H
#define VANGUARD_CGAME_CG_VG_EXTRAS_H

/** @brief Map start / restart: forget everything the server told us. */
void CG_VG_Extras_Clear(void);
/** @brief cgame started: the same, and ask the server for the watermark. */
void CG_VG_Extras_Init(void);
/** @brief qtrue when the server command was one of ours. */
qboolean CG_VG_Extras_ServerCommand(const char *cmd);

/** @brief "Do you like this map?" in warmup (vg_maps_rate), NULL = not now. */
const char *CG_VG_Extras_RateText(const char *yes, const char *no);
void CG_VG_Extras_Draw2D(void);

/* The server's own menu (vg_servermenu.cfg on the server) */
void CG_VG_ServerMenu_Show(qboolean on);
qboolean CG_VG_ServerMenu_Open(void);
/** @brief A key while it is open; qtrue = it is one of ours. doaction qfalse only asks. */
qboolean CG_VG_ServerMenu_Key(int key, qboolean doaction);

/** @brief cg_vgEffectDistance: is a bullet's mark or smoke there worth drawing? */
qboolean CG_VG_EffectVisible(vec3_t at);

#endif /* VANGUARD_CGAME_CG_VG_EXTRAS_H */
