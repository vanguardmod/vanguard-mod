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
 * bg_vg_kinds.h - weapon kinds: one weapon, several things to do with it.
 *
 * The engine knows 64 weapon numbers and the mod has nearly used them up.
 * A bouncing mine, a gas mine and a trip mine are mines all the same, and a
 * gas grenade is a smoke grenade with other contents. So they get no
 * numbers of their own: the player carries the landmine (or the covert ops'
 * smoke grenade) and chooses its kind. All kinds share the stock and the
 * charge bar of the weapon they belong to.
 *
 * The choice and what the server allows travel in one playerState slot,
 * stats[STAT_VG_KINDS]: pmove needs the kind on both sides (a trip mine has
 * its own charge cost), and spectators and demos get it for free. 0 means
 * "nothing but the stock weapons" and is all a cup server ever sends.
 *
 *   bits 0-1    chosen kind of the landmine
 *   bit  2      chosen kind of the smoke grenade
 *   bits 4-7    kinds of the landmine he may choose (1 << kind)
 *   bits 8-9    kinds of the smoke grenade he may choose
 *   bits 10-14  trip mines he may still place (0..31)
 *
 * Bit 15 stays free, it is the sign on the network.
 *
 * SDK-free, so tests/kinds can check it with a bare C90 compiler. Clean
 * room: other mods have mines like these; only their public manuals were
 * used for the idea.
 */

#ifndef VANGUARD_GAME_BG_VG_KINDS_H
#define VANGUARD_GAME_BG_VG_KINDS_H

/** The two weapons with kinds. */
typedef enum
{
	VG_KS_MINE = 0,
	VG_KS_SMOKE,
	VG_KS_COUNT
} vg_kindSlot_t;

/* Kinds of the landmine, in the order the keys go through them. */
#define VG_KD_MINE_STOCK    0
#define VG_KD_MINE_BOUNCE   1
#define VG_KD_MINE_GAS      2
#define VG_KD_MINE_TRIP     3

/* Kinds of the smoke grenade. */
#define VG_KD_SMOKE_STOCK   0
#define VG_KD_SMOKE_GAS     1

/** entityState dmgFlags of a mine or grenade: its kind. A stock one has 0,
 *  and nothing else uses that field on a missile. */

/** @brief Chosen kind of a weapon. */
int vg_KD_Get(int stat, vg_kindSlot_t slot);

/** @brief Bit mask of the kinds he may choose; 0 = only the stock weapon. */
int vg_KD_Mask(int stat, vg_kindSlot_t slot);

/** @brief Trip mines he may still place. */
int vg_KD_TripLeft(int stat);

/**
 * @brief Build the value for the playerState.
 * @param mineMask,smokeMask  allowed kinds; a mask with nothing but the
 *                            stock kind is the same as none
 * @param mine,smoke          chosen kinds, corrected by vg_KD_Valid
 */
int vg_KD_Pack(int mineMask, int mine, int smokeMask, int smoke, int tripLeft);

/** @brief The wish if it is allowed, else the first allowed kind. */
int vg_KD_Valid(int mask, int wish);

/** @brief How many kinds the mask holds. */
int vg_KD_Count(int mask);

/**
 * @brief The next allowed kind.
 * @param wrap  start over behind the last one
 * @return -1 when there is no other one
 */
int vg_KD_Next(int mask, int cur, int wrap);

/** What a press of the weapon's own number key does while it is in hand. */
typedef enum
{
	VG_KP_STOCK = 0,   /* what it always did                       */
	VG_KP_KIND,        /* change to the kind in *next              */
	VG_KP_OTHER        /* go on to the other weapons on that key   */
} vg_kindPress_t;

/**
 * @brief Number key again: first through the kinds, then the other weapons
 *        on that key, then from the start.
 * @param on      the player's setting for this key
 * @param others  another weapon on this key can be selected
 */
vg_kindPress_t vg_KD_Press(int mask, int cur, int on, int others, int *next);

/* ------------------------------------------------------------------ */
/* Gas cloud                                                          */
/* ------------------------------------------------------------------ */

#define VG_GAS_GROW_MS   1000   /* until the cloud has its full size  */
#define VG_GAS_FADE_MS   2000   /* until the last puffs are gone      */

/** @brief Radius of the cloud after so many ms; -1 = it fades, 0 = gone. */
int vg_GAS_Radius(int lived, int radius, int durationMs);

/** @brief Number for cgame's smoke drawing, so that what is seen reaches as
 *         far as what poisons (the puffs fly half of it and grow on the way). */
int vg_GAS_DrawRadius(int radius);

/* ------------------------------------------------------------------ */
/* Bouncing mine                                                      */
/* ------------------------------------------------------------------ */

/** @brief Start speed straight up that reaches this height. */
float vg_KD_JumpSpeed(float height, float gravity);

/** @brief ms until it is up there. */
int vg_KD_JumpTime(float height, float gravity);

/* ------------------------------------------------------------------ */
/* Weapon list on the screen (cg_vg_weaponlist.c)                     */
/* ------------------------------------------------------------------ */

#define VG_WLM_KINDS   -1   /* as VG_WLM_KEY, where the server has kinds   */
#define VG_WLM_NEVER    0
#define VG_WLM_KEY      1   /* after a number key or a change of the kind  */
#define VG_WLM_CHANGE   2   /* after every change, also wheel and pickup   */
#define VG_WLM_ALWAYS   3

#define VG_WL_FADE_MS   300

/**
 * @brief How strongly the list is drawn, 0 = not at all, 1 = fully.
 * @param mode        VG_WLM_*
 * @param kinds       the server offers kinds of mines or grenades
 * @param keyAge      ms since a number key or a change of the kind, < 0 = never
 * @param changeAge   ms since any change of the weapon, < 0 = never
 * @param ms          how long it is shown, the fading included
 */
float vg_KD_ListAlpha(int mode, int kinds, int keyAge, int changeAge, int ms);

#endif /* VANGUARD_GAME_BG_VG_KINDS_H */
