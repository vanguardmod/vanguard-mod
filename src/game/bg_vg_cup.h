/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * bg_vg_cup.h — the SDK-free rules of the two cup tools (v0.24.0):
 *
 *   KNIFE ROUND (vg_kniferound): an optional knife-only elimination
 *   round in warmup, before a match. The winning team chooses its side
 *   (stay, swap, Axis, Allies, attack, defence). Game glue:
 *   src/game/g_vg_cup.c.
 *
 *   MAP VETO (vg_veto): before a match (or a series of matches) the two
 *   teams take turns banning and picking maps from a pool (vg_veto_pool)
 *   in a format (bo1, bo3, bo5 or an explicit ban/pick sequence). The
 *   last map left is the decider. The result becomes the next maps of
 *   the server (nextmap), so a best-of-three is played without an admin
 *   typing map commands.
 *
 * WHY A SEPARATE, SDK-FREE FILE: both features are state machines whose
 * mistakes would only show in a real cup (a wrong turn order, a decider
 * that is never set, a pick that lands in the wrong order). Here they
 * are plain functions of their inputs (no level.time, no rand(), no
 * trap calls), so tests/cup/test_vg_cup.c pins every rule as C90 with
 * -pedantic -Werror. The bg_ prefix puts the file into qagame AND
 * cgame: cgame unpacks the veto state from the configstring with the
 * very same code that packed it (no second parser to keep in sync).
 *
 * Team numbers are the game's own (TEAM_AXIS = 1, TEAM_ALLIES = 2,
 * bg_public.h); g_vg_cup.c checks that they still agree at compile time.
 *
 * This file must not include any SDK header.
 */

#ifndef VANGUARD_GAME_BG_VG_CUP_H
#define VANGUARD_GAME_BG_VG_CUP_H

/* The two teams, numbered like team_t (TEAM_AXIS, TEAM_ALLIES). */
#define VG_CUP_AXIS    1
#define VG_CUP_ALLIES  2

/** The other team (0 stays 0). */
int vg_Cup_OtherTeam(int team);

/* ------------------------------------------------------------------ */
/* Knife round                                                        */
/* ------------------------------------------------------------------ */

/*
 * Side choices of the knife round winner (/side <word>):
 *   stay     keep the current teams
 *   swap     change teams with the other side
 *   axis / allies      play on that team
 *   attack / defence   play on the attacking / defending side of the
 *                      map (the map script's defender, CS_MULTI_INFO)
 */
#define VG_SIDE_INVALID  (-1)
#define VG_SIDE_STAY     0
#define VG_SIDE_SWAP     1
#define VG_SIDE_AXIS     2
#define VG_SIDE_ALLIES   3
#define VG_SIDE_ATTACK   4
#define VG_SIDE_DEFENCE  5

/**
 * The choice a word stands for, VG_SIDE_INVALID for anything else.
 * Case-insensitive; accepts "defence" and "defense", "attack" and
 * "offense"/"offence", "axis"/"allies", "stay"/"keep", "swap"/"switch".
 */
int vg_Knife_ParseSide(const char *word);

/** The cvar word of a choice ("stay", "swap", ...), "stay" for invalid. */
const char *vg_Knife_SideName(int side);

/**
 * Does the winner's choice need a team swap?
 *   side      VG_SIDE_*
 *   winner    VG_CUP_AXIS / VG_CUP_ALLIES
 *   defender  the defending team of the map (VG_CUP_*), 0 = unknown
 * Returns 1 = swap, 0 = keep the teams, -1 = the choice cannot be
 * decided (attack/defence on a map without a defender, an invalid
 * side or winner); the caller then keeps the teams and says why.
 */
int vg_Knife_NeedSwap(int side, int winner, int defender);

/**
 * The winner of a knife round.
 *   aliveAxis/aliveAllies  players of each team still standing
 *   hpAxis/hpAllies        their summed health (only for a tie)
 *   coin                   any random number (only for a full tie)
 * The team with more players standing wins; on a tie (time ran out
 * with equal numbers, or both teams died in the same frame) the team
 * with more health left wins; on a full tie the coin decides (odd =
 * Axis). Always returns VG_CUP_AXIS or VG_CUP_ALLIES: a knife round
 * must end with a side choice, a replay could go on forever.
 */
int vg_Knife_Winner(int aliveAxis, int aliveAllies, int hpAxis, int hpAllies, int coin);

/* ------------------------------------------------------------------ */
/* Map veto                                                           */
/* ------------------------------------------------------------------ */

/* Limits: 16 maps (more would not fit on the HUD panel and make a veto
 * last longer than the match), map names up to 31 characters (the
 * engine's own MAX_QPATH for "maps/<name>.bsp" is far longer, but a
 * longer name does not exist in any known pool). */
#define VG_VETO_MAX_MAPS  16
#define VG_VETO_MAP_LEN   32

/* State of a map in the pool. */
#define VG_VETO_FREE      0
#define VG_VETO_BANNED    1
#define VG_VETO_PICKED    2
#define VG_VETO_DECIDER   3

/* Step kinds in vg_veto_t.steps. */
#define VG_VETO_BAN   'b'
#define VG_VETO_PICK  'p'

/* Error codes (negative) of vg_Veto_Init / vg_Veto_Act / vg_Veto_Find. */
#define VG_VETO_OK          0
#define VG_VETO_ERR_POOL    (-1)  /* fewer than 2 maps, too many, or a bad name */
#define VG_VETO_ERR_FORMAT  (-2)  /* unknown format word / bad sequence          */
#define VG_VETO_ERR_FEW     (-3)  /* the format needs more maps than the pool has */
#define VG_VETO_ERR_DONE    (-4)  /* the veto is already over                      */
#define VG_VETO_ERR_TURN    (-5)  /* not this team's turn                          */
#define VG_VETO_ERR_TAKEN   (-6)  /* the map is already banned or picked           */
#define VG_VETO_ERR_RANGE   (-7)  /* no such map index                             */
#define VG_VETO_ERR_NONE    (-8)  /* vg_Veto_Find: no map matches                  */
#define VG_VETO_ERR_AMBIG   (-9)  /* vg_Veto_Find: more than one map matches       */

/**
 * @brief One map veto. Plain data: copied, packed into a cvar and a
 * configstring, unpacked again on the next map_restart and by cgame.
 */
typedef struct
{
	int numMaps;
	char maps[VG_VETO_MAX_MAPS][VG_VETO_MAP_LEN];
	int status[VG_VETO_MAX_MAPS];  /* VG_VETO_FREE / BANNED / PICKED / DECIDER   */
	int by[VG_VETO_MAX_MAPS];      /* team that banned / picked it, 0 otherwise  */
	int order[VG_VETO_MAX_MAPS];   /* 1-based step that took it, 0 = not yet;
	                                * the decider gets numSteps + 1             */
	int numSteps;
	char steps[VG_VETO_MAX_MAPS];  /* VG_VETO_BAN / VG_VETO_PICK, in order      */
	int step;                      /* next step; == numSteps once the veto ended */
	int firstTeam;                 /* VG_CUP_AXIS / VG_CUP_ALLIES: step 0        */
	int maxMaps;                   /* maps that will be played (1, 3, 5, ...)    */
} vg_veto_t;

/**
 * The step sequence of a format for a pool of numMaps maps, written to
 * steps (VG_VETO_BAN / VG_VETO_PICK, NOT terminated); returns the number
 * of steps or VG_VETO_ERR_FORMAT / VG_VETO_ERR_FEW.
 *   "bo1"  ban, ban, ... until one map is left (the decider)
 *   "bo3"  two bans, two picks, then bans until one map is left
 *   "bo5"  two bans, four picks, then bans until one map is left
 *          (generally boN: min(2, bans) bans, N-1 picks, the remaining
 *          bans; N odd, 1..9)
 *   a sequence of the letters b and p ("bbppbb"): exactly these steps;
 *          it must leave exactly one map (length = numMaps - 1), which
 *          is the decider. Spaces, '-' and ',' between letters are
 *          ignored ("b-b-p-p-b-b").
 * The turn always alternates, starting with the first team: in the
 * classic seven-map bo3 that is A ban, B ban, A pick, B pick, A ban,
 * B ban, decider.
 */
int vg_Veto_Steps(const char *format, int numMaps, char *steps, int size);

/**
 * Start a veto: parse the pool (map names separated by spaces or
 * commas; duplicates, compared case-insensitively, are dropped), build
 * the steps of the format, first team to act = firstTeam. Returns
 * VG_VETO_OK or an error; on error *v is left empty (numMaps 0). A pool
 * needs at least two maps (a veto over one map is no veto).
 */
int vg_Veto_Init(vg_veto_t *v, const char *pool, const char *format, int firstTeam);

/** 1 once every step was taken (the decider is set). */
int vg_Veto_Done(const vg_veto_t *v);

/** The team whose turn it is (VG_CUP_*), 0 when done. */
int vg_Veto_Team(const vg_veto_t *v);

/** VG_VETO_BAN / VG_VETO_PICK of the current step, 0 when done. */
int vg_Veto_Action(const vg_veto_t *v);

/** Number of maps still free. */
int vg_Veto_FreeCount(const vg_veto_t *v);

/**
 * Find a map by what a player typed: an exact name (case-insensitive)
 * first, else the only map whose name CONTAINS the text ("gold" ->
 * "sw_goldrush_te"). Banned and picked maps are found too, so the
 * caller can say "radar is already banned" instead of "no such map".
 * Returns the index, VG_VETO_ERR_NONE or VG_VETO_ERR_AMBIG.
 */
int vg_Veto_Find(const vg_veto_t *v, const char *text);

/**
 * Take the current step for team on map index idx. Returns VG_VETO_OK
 * or VG_VETO_ERR_DONE / _TURN / _RANGE / _TAKEN (nothing changes then).
 * When the last step was taken, the one map still free becomes the
 * decider and the veto is done.
 */
int vg_Veto_Act(vg_veto_t *v, int team, int idx);

/**
 * The map a timed-out step takes: the (rnd mod free)-th free map, in
 * pool order. rnd is any non-negative random number. -1 when done.
 */
int vg_Veto_AutoIndex(const vg_veto_t *v, int rnd);

/**
 * The maps to play, in order: the picks in the order they were made,
 * then the decider; names separated by single spaces into out.
 * Returns the number of maps (0 while the veto is not done).
 */
int vg_Veto_Result(const vg_veto_t *v, char *out, int size);

/*
 * Packed form, for the cvar vg_veto_progress (survives map_restart) and
 * the configstring the HUD reads. One line without '\\', ';' or '"'
 * (allowed in an info string value):
 *     <first>|<step>|<maxMaps>|<steps>|<map>:<status>:<by>:<order>,...
 * e.g. "1|2|3|bbppbb|adlernest:1:1:1,radar:1:2:2,supply:0:0:0,...".
 * Unpack checks every field and rejects anything inconsistent (the
 * cvar can be edited by hand), so a broken string never yields a veto
 * that cannot finish.
 */
#define VG_VETO_PACK_MAX  1024
int vg_Veto_Pack(const vg_veto_t *v, char *out, int size);
int vg_Veto_Unpack(const char *in, vg_veto_t *v);

/*
 * The veto SERIES: the maps the veto chose, played one after the other
 * (cvar vg_veto_series, the names separated by spaces). These helpers
 * answer "where in the series is this map" for the map change logic.
 */

/** Number of names in a series string. */
int vg_Veto_SeriesCount(const char *series);

/**
 * The n-th (0-based) name of a series into out; 1 on success, 0 when
 * there is no such entry.
 */
int vg_Veto_SeriesMap(const char *series, int n, char *out, int size);

/** Index of a map name (case-insensitive) in a series, -1 if absent. */
int vg_Veto_SeriesFind(const char *series, const char *map);

#endif /* VANGUARD_GAME_BG_VG_CUP_H */
