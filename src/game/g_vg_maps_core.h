/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * g_vg_maps_core.h - the tables behind vg_maps: numbers and switches of
 * the maps, ratings, which map comes next. No engine, see tests/maps.
 */
#ifndef VANGUARD_GAME_G_VG_MAPS_CORE_H
#define VANGUARD_GAME_G_VG_MAPS_CORE_H

#include "bg_vg_maps.h"

#define VG_MAPS_LINE    224     /* one line of vg_maps.txt               */
#define VG_RATINGS_MAX  16384   /* remembered ratings (who and what)     */

typedef struct
{
	int      num;
	vg_map_t m[VG_MAPS_MAX];
} vg_maps_table_t;

/* Who rated what, so that everybody counts once per map. The player is
 * the first 32 bits of his hashed GUID. */
typedef struct
{
	unsigned int  id;
	short         map;           /* index in the table                   */
	signed char   vote;          /* 1 good, -1 bad                       */
} vg_rating_t;

typedef struct
{
	int         num;
	vg_rating_t r[VG_RATINGS_MAX];
} vg_ratings_t;

/** @brief Index of a map (any case), -1 = unknown. */
int vg_Maps_Find(const vg_maps_table_t *t, const char *name);

/** @brief A map found on the disk; a new one is switched on. */
int vg_Maps_Seen(vg_maps_table_t *t, const char *name, int today);

/** @brief One line of vg_maps.txt, 0 = not usable. */
int vg_Maps_ParseLine(vg_maps_table_t *t, const char *line);
void vg_Maps_FormatLine(const vg_map_t *m, char out[VG_MAPS_LINE]);

/** @brief This map has started: it goes to the end of the order. */
void vg_Maps_Started(vg_maps_table_t *t, int i);

/** @brief The active map that has waited longest, -1 = none but cur. */
int vg_Maps_Next(const vg_maps_table_t *t, int cur, int today);

/**
 * @brief Maps for a map vote: active, not the running one, not one of the
 *        last minAge (unless pinned, or nothing else is left).
 * @param pick  a random number from 0 on
 * @param out   indices, the pinned ones first, the others in random order
 */
int vg_Maps_VoteList(const vg_maps_table_t *t, int cur, int today, int minAge, int (*pick)(void), int *out, int max);

/** @brief 1 good, -1 bad, 0 not rated. */
int vg_Maps_RatingOf(const vg_ratings_t *v, unsigned int id, int map);

/** @brief Rate or change the rating. @return 1 = something changed. */
int vg_Maps_Rate(vg_maps_table_t *t, vg_ratings_t *v, unsigned int id, int map, int vote);

/** @brief One line of vg_mapratings.txt; the totals are in vg_maps.txt. */
int vg_Maps_ParseRating(const vg_maps_table_t *t, vg_ratings_t *v, const char *line);

#endif /* VANGUARD_GAME_G_VG_MAPS_CORE_H */
