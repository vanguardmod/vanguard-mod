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
 * cg_vg_tjstrafe.h - where to look for the most speed in the air, for the
 * strafe bar of Trickjump (cg_vg_tjhud.c). No engine header, tested by
 * tests/trickjump.
 *
 * The rule behind it is the game's own air movement (bg_pmove.c, PM_AirMove
 * and PM_Accelerate): in each step up to wish * dt speed is added along the
 * direction of the keys, as long as the speed in that direction is below
 * the wish speed. So the keys must point clearly away from the flight, but
 * not too far. Own derivation, no other mod's code was used.
 */

#ifndef VANGUARD_CGAME_CG_VG_TJSTRAFE_H
#define VANGUARD_CGAME_CG_VG_TJSTRAFE_H

typedef struct
{
	float vx, vy;             /* flight, units per second                   */
	float yaw;                /* view, degrees                              */
	int fwd, right, up;       /* the command's moves, -127..127             */
	float speed;              /* ps.speed times the run or sprint scale     */
	float dt;                 /* length of one movement step in seconds     */
} vg_tjs_in_t;

typedef struct
{
	float edge;               /* less turn than this gains nothing          */
	float best;               /* most speed                                 */
	float end;                /* more turn than this loses speed            */
} vg_tjs_out_t;               /* degrees to turn the view, left is positive */

/** @brief 1 and the three view angles, or 0 while there is nothing to show
 *         (no key, or too slow for strafing to matter). */
int vg_TJS_Angles(const vg_tjs_in_t *in, vg_tjs_out_t *out);

/** @brief The game's wish speed for these moves (PM_CmdScale). */
float vg_TJS_WishSpeed(int fwd, int right, int up, float speed);

/** @brief Degrees as a place on the screen: -1 left edge .. 1 right edge
 *         (view turn left = place left), clamped. */
float vg_TJS_ScreenX(float degrees, float fovx);

#endif /* VANGUARD_CGAME_CG_VG_TJSTRAFE_H */
