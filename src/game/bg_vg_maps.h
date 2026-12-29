/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * bg_vg_maps.h - maps with switches, dates and numbers (vg_maps): what
 * the server (g_vg_maps.c), cgame and the MAPS page of the admin menu
 * share. No engine or SDK, so tests/maps can test it.
 */
#ifndef VANGUARD_GAME_BG_VG_MAPS_H
#define VANGUARD_GAME_BG_VG_MAPS_H

#define VG_MAPS_MAX  1024   /* maps on one server                       */
#define VG_MAPS_NAME 64     /* file name without ".bsp", with the NUL   */
#define VG_MAPS_ROW  160    /* one row on the wire, with the NUL        */

/* One map. Dates are plain numbers: 20261201 = this one day, 1201 = the
 * 1st of December of every year, 0 = none. */
typedef struct
{
	char name[VG_MAPS_NAME];
	int  on;                 /* switched on                              */
	int  pin;                /* always in the map vote                   */
	int  from, until;        /* only between these days, 0 0 = always    */
	int  played;             /* rounds played to the end                 */
	int  last;               /* day of the last one                      */
	int  added;              /* day the server saw the map first         */
	int  seq;                /* number of its last start, 0 = never      */
	int  players;            /* sum of the average players, in tenths    */
	int  good, bad;          /* ratings                                  */
	int  here;               /* installed now (not stored)               */
} vg_map_t;

/** @brief Characters that are safe in a console line, a list and a file. */
int vg_Maps_ValidName(const char *name);

/**
 * @brief "12-01", "01.12.", "Dec 01" (every year), "2026-12-01" or
 *        "01.12.2026" (once).
 * @return the number, 0 = no such day
 */
int vg_Maps_ParseDate(const char *text);

/** @brief "12-01" / "2026-12-01", "" for 0. */
void vg_Maps_FormatDate(int date, char *out, int size);

/** @brief Both every year or both once, and the once ones in order. */
int vg_Maps_ValidWindow(int from, int until);

/** @brief Is today (20261201) in the window? Over New Year as well. */
int vg_Maps_InWindow(int from, int until, int today);

/** @brief Switched on, installed and in its window. */
int vg_Maps_Active(const vg_map_t *m, int today);

/** @brief Share of good ratings in percent, -1 = nobody has rated. */
int vg_Maps_Percent(const vg_map_t *m);

/** @brief Average players, rounded. */
int vg_Maps_Average(const vg_map_t *m);

/**
 * @brief One map for the admin menu, "name:on:pin:from:until:played:last:
 *        players:good:bad".
 */
void vg_Maps_FormatRow(const vg_map_t *m, char *out, int size);

/** @brief Strict: 1 = valid, m filled; everything else is dropped. */
int vg_Maps_ParseRow(const char *text, vg_map_t *m);

#endif /* VANGUARD_GAME_BG_VG_MAPS_H */
