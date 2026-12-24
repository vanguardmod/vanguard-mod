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
 * bg_vg_arsenal.h - rules of the extra fun mode weapons: the PPSh
 * sub-machine gun (vg_fun_ppsh), the bundle grenade (vg_fun_bundle), an
 * improvised charge against trucks and other light vehicles, the shotgun
 * (vg_fun_shotgun) and the Molotov cocktail (vg_fun_molotov).
 *
 * Why SDK-free: numbers, masks and one configstring key, so tests/arsenal
 * can pin them with a bare C90 compiler. bg_vg_arsenal_table.c writes the
 * PPSh settings into the weapon and class tables of both sides,
 * g_vg_fun_arsenal.c is the server part, cg_vg_arsenal.c the client part.
 *
 * Clean-room note: another ET mod has weapons like these. Only the idea
 * from its public server manual was used; numbers, rules and code are ours.
 *
 * This file must not include any SDK header.
 */

#ifndef VANGUARD_GAME_BG_VG_ARSENAL_H
#define VANGUARD_GAME_BG_VG_ARSENAL_H

/* ------------------------------------------------------------------ */
/* PPSh                                                               */
/* ------------------------------------------------------------------ */

/** CS_VG_FUN key, "classes teams clip ammo rate". Absent = no PPSh. */
#define VG_PP_CS_KEY   "vgpp"

/* The class bits are those of the other fun settings: 1 soldier,
 * 2 medic, 4 engineer, 8 field ops, 16 covert ops (1 << player class). */
#define VG_PP_CLASSES_ALL  31
#define VG_PP_TEAM_AXIS     1
#define VG_PP_TEAM_ALLIES   2

typedef struct
{
	int classes;    /* who may choose it, 0 = switched off   */
	int teams;      /* VG_PP_TEAM_*                          */
	int clip;       /* rounds in the magazine                */
	int ammo;       /* rounds in reserve at spawn            */
	int rate;       /* ms between two shots                  */
} vg_ppsh_t;

/** @brief Switched off, with the default numbers. */
void vg_PP_Default(vg_ppsh_t *p);

/** @brief Bring every value into its range. */
void vg_PP_Clamp(vg_ppsh_t *p);

/** @brief Write the configstring value; 0 when it does not fit. */
int vg_PP_Pack(char *out, int size, const vg_ppsh_t *p);

/** @brief Read it back, clamped. Anything malformed = vg_PP_Default. */
void vg_PP_Unpack(const char *in, vg_ppsh_t *p);

/** @brief May this class of this team (0 Axis, 1 Allies) choose it? */
int vg_PP_ClassHas(const vg_ppsh_t *p, int team, int cls);

/** @brief Most rounds a player can carry in reserve: like the MP40 three
 *         magazines, or the spawn ammo when that is more. */
int vg_PP_MaxAmmo(const vg_ppsh_t *p);

/* ------------------------------------------------------------------ */
/* Shotgun                                                            */
/* ------------------------------------------------------------------ */

/** CS_VG_FUN key, "classes teams clip ammo rate reload". Absent = none.
 *  Pellets, damage and spread are the server's business alone. */
#define VG_SG_CS_KEY       "vgsg"

#define VG_SG_PELLETS_MAX  16

typedef struct
{
	int classes;    /* who may choose it, 0 = switched off */
	int teams;      /* VG_PP_TEAM_*                        */
	int clip;       /* shells in the gun                   */
	int ammo;       /* shells in reserve at spawn          */
	int rate;       /* ms between two shots                */
	int reload;     /* ms to load one shell                */
} vg_shotgun_t;

/** @brief Switched off, with the default numbers. */
void vg_SG_Default(vg_shotgun_t *p);
void vg_SG_Clamp(vg_shotgun_t *p);
int vg_SG_Pack(char *out, int size, const vg_shotgun_t *p);
/** @brief Read it back, clamped. Anything malformed = vg_SG_Default. */
void vg_SG_Unpack(const char *in, vg_shotgun_t *p);
int vg_SG_ClassHas(const vg_shotgun_t *p, int team, int cls);
/** @brief Most shells in reserve: three fillings, or the spawn ammo. */
int vg_SG_MaxAmmo(const vg_shotgun_t *p);

/* ------------------------------------------------------------------ */
/* Molotov cocktail                                                   */
/* ------------------------------------------------------------------ */

#define VG_MT_TICK_MS   500     /* the fire hurts this often             */

/** @brief Damage of one tick for so many health points per second. */
int vg_MT_Tick(int perSecond);

/**
 * @brief Does the fire reach a player?
 * @param dx,dy  his distance on the floor
 * @param dz     his origin above the floor of the fire (standing: 24)
 */
int vg_MT_Reaches(float dx, float dy, float dz, float radius);

/* ------------------------------------------------------------------ */
/* Bundle grenade                                                     */
/* ------------------------------------------------------------------ */

/** What stands in the blast. */
typedef enum
{
	VG_BN_PLAYER = 0,
	VG_BN_VEHICLE,     /* truck, jeep: a vehicle without a gun             */
	VG_BN_TANK,        /* vehicle with a mounted gun                       */
	VG_BN_OTHER        /* everything else: hurt like by a hand grenade     */
} vg_bnTarget_t;

/**
 * @brief Has the player earned it?
 * @param classes     class mask (see above)
 * @param cls         his class
 * @param engineer    his engineering level, needEngineer the level asked for
 * @param heavy       his heavy weapons level, needHeavy the level asked for
 */
int vg_BN_Earned(int classes, int cls, int engineer, int needEngineer, int heavy, int needHeavy);

/**
 * @brief Does the next one arrive now?
 * @param have,max   how many he has and may have
 * @param next       level time the next one is due, 0 = none is due
 */
int vg_BN_Arrives(int have, int max, int next, int now);

/**
 * @brief Kind of target, from what the server knows about the entity.
 * @param isClient     a player
 * @param isVehicle    script mover that only explosives hurt, with health
 * @param hasGun       it carries a mounted gun: a tank
 */
vg_bnTarget_t vg_BN_Target(int isClient, int isVehicle, int hasGun);

/**
 * @brief Damage of the blast on a target.
 * @param damage  what arrives with the hand grenade's numbers (distance
 *                already counted in)
 * @param stock   the hand grenade's damage at the centre
 * @param custom  damage at the centre for this kind of target
 */
int vg_BN_Damage(int damage, int stock, int custom);

#endif /* VANGUARD_GAME_BG_VG_ARSENAL_H */
