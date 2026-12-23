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
 * bg_vg_throwknife.h - throwing knives: the numbers behind a throw
 * (charge, speed, damage, spin, bounce), shared by qagame, cgame and the
 * unit test (tests/throwknife). No engine or SDK header on purpose, so
 * the test builds with nothing but a C compiler. Player docs:
 * docs/VG_FUN_MODE.md "Throwing knives".
 *
 * Own design. How it should feel was measured by watching recorded play
 * (hold to wind up, release to throw, a knife that rings off walls and
 * comes to rest); no code of another mod was read or used.
 */

#ifndef VANGUARD_GAME_BG_VG_THROWKNIFE_H
#define VANGUARD_GAME_BG_VG_THROWKNIFE_H

/* Full charge. Integers (permille), so server and client agree exactly. */
#define VG_TK_FULL             1000

/* What a mere tap is worth, in permille of the full speed / damage: a
 * quick throw must still be useful at arm's length, but holding the key
 * has to pay off. */
#define VG_TK_TAP_SPEED        450
#define VG_TK_TAP_DAMAGE       500

/* Hold time for a full throw (ms): default and limits of
 * vg_fun_throwknives_chargetime. 0 = every throw is a full one. */
#define VG_TK_CHARGE_DEFAULT   600
#define VG_TK_CHARGE_MAX       3000

/* Time from one throw until the next knife is in the hand (ms): swing,
 * hand down, hand up. Pmove uses it as weaponTime, cgame spreads the
 * hand animation over it. */
#define VG_TK_THROW_MS         500

/* A knife may lie still once its bounce off a floor is slower than this
 * (units/s), and after this many contacts in any case (wedged knife). */
#define VG_TK_REST_SPEED       90.0f
#define VG_TK_MAX_BOUNCES      8

/* Floor = the slope a player can stand on (pmove's MIN_WALK_NORMAL). */
#define VG_TK_FLOOR_NORMAL_Z   0.7f

/* Knives per life (vg_fun_throwknives_count). The limit keeps a typo from
 * flooding the map with entities. */
#define VG_TK_COUNT_DEFAULT    3
#define VG_TK_COUNT_MAX        20

/* Parameters of the event EV_VG_KNIFE. */
#define VG_TK_EV_THROW         0   /**< on the player: swing sound, hand animation */
#define VG_TK_EV_PICKUP        1   /**< on the player: pick-up sound */
#define VG_TK_EV_BOUNCE        2   /**< temp entity: the blade rings off a surface */

/** @brief A vg_fun_throwknives_count within its limits. */
int vg_TK_ClampCount(int n);

/** @brief Charge (0..VG_TK_FULL) after holding for heldMs. */
int vg_TK_Charge(int heldMs, int chargeTime);

/** @brief Launch speed at this charge; maxSpeed is the full throw's. */
int vg_TK_Speed(int maxSpeed, int charge);

/** @brief Damage at this charge, never below 1. */
int vg_TK_Damage(int maxDamage, int charge);

/** @brief Tumble in degrees per second for a flight speed. */
float vg_TK_Spin(float speed);

/**
 * @brief Velocity after touching a surface with this normal.
 * @return 1 if the knife comes to rest here (out is then zero), else 0
 */
int vg_TK_Bounce(const float in[3], const float normal[3], int contacts, float out[3]);

/**
 * @brief First-person hand while winding up and after a throw.
 * @param[in] wind     0..1, how far the arm is drawn back
 * @param[in] sinceMs  ms since the last throw, < 0 = none
 * @param[out] move    forward / left / up offset in units
 * @param[out] turn    pitch / yaw / roll offset in degrees
 */
void vg_TK_HandPose(float wind, int sinceMs, float move[3], float turn[3]);

/* Tail of the weapon-stats commands (bg_vg_stattail.h), only while
 * throwing knives are on: " vgtk <thrown> <hits> <kills> <farthest>".
 * The numbers are the fields below, in this order. */
#define VG_TK_WS_TAIL "vgtk"

typedef struct
{
	int thrown;
	int hits;        /**< enemies hit */
	int kills;
	int farthest;    /**< farthest hit in game units, 0 = none yet */
} vg_tk_stats_t;

/** @brief Game units as whole metres (a player is 72 units and 1.8 m tall). */
int vg_TK_Metres(int units);

#endif /* VANGUARD_GAME_BG_VG_THROWKNIFE_H */
