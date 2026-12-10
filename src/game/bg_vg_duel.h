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
 * bg_vg_duel.h — the SDK-free rules of the game mode 1v1 Duel (vg_mode
 * duel). Design and player view: docs/GAME_MODES.md, "1v1 Duel".
 *
 * The mode in one paragraph
 * -------------------------
 * Two players fight, everybody else waits in a queue as a spectator.
 * One duelist plays on the Axis, the other on the Allies (so Omni-bot's
 * "attack the other team" logic just works). A match is "first to
 * vg_mode_duel_wins round wins" (default 5). Every round both spawn
 * with full health and the same loadout at two spawn points far apart,
 * a short countdown holds them in place, then they fight; the one left
 * standing wins the round. When a match is decided the rotation rule
 * (vg_mode_duel_rotation) picks the next pair: the winner stays and
 * meets the head of the queue ("king of the hill", default), or both
 * go to the back of the queue and the next two play. /duel joins the
 * queue, /leave leaves it (a duelist who leaves gives up his match).
 *
 * Why an SDK-free core
 * --------------------
 * The queue (order, joining, leaving, the next pair, the rotation),
 * the match score, the round phases, the spawn-pair choice and the
 * "vgd" configstring are plain data: C90 and only <string.h>, so
 * tests/duel/test_vg_duel.c pins every rule and cgame decodes the same
 * format for the HUD (score, queue position). The qagame glue
 * (g_vg_mode_duel.c) moves players, spawns them and talks to them.
 *
 * Clean-room: our own rules and code; no other mod's duel or 1v1 queue
 * was looked at.
 */

#ifndef VANGUARD_GAME_BG_VG_DUEL_H
#define VANGUARD_GAME_BG_VG_DUEL_H

/** The mode's vg_mode word. */
#define VG_DU_MODE_NAME      "duel"

/** CS_VG_FUN key of the packed duel state (vg_DU_PackCS). */
#define VG_DU_CS_KEY         "vgd"

/** Client slots (MAX_CLIENTS of the engine). */
#define VG_DU_MAX_SLOTS      64

/**
 * Queue entries in the configstring. CS_VG_FUN is one info string of at
 * most 1024 bytes shared by every fun key, so the queue is cut there;
 * the full length is still sent, and a player further back sees
 * "queue position 33+" (cgame) - he learns his exact place with /duel.
 * 32 entries = 64 bytes: with the ~600 bytes of the other fun keys the
 * string keeps room for the other modes' and features' keys.
 */
#define VG_DU_CS_QUEUE       32

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

typedef enum
{
	VG_DU_WINS = 0,       /* round wins that win a match ("first to N")        */
	VG_DU_ROTATION,       /* 0 winner stays, 1 both go to the back of the queue */
	VG_DU_COUNTDOWN,      /* seconds both are held in place before a round      */
	VG_DU_ROUNDTIME,      /* round length in seconds, 0 = no clock              */
	VG_DU_ENDTIME,        /* round banner, seconds                              */
	VG_DU_MATCHEND,       /* match banner, seconds                              */
	VG_DU_MATCHES,        /* matches per map, 0 = until the timelimit           */
	VG_DU_SPAWNDIST,      /* auto spawn pair: at most this far apart, 0 = any   */
	VG_DU_XP_ROUND,       /* XP per round win                                   */
	VG_DU_XP_MATCH,       /* XP per match win                                   */
	VG_DU_MAPTIME,   /* vg_mode_duel_maptime: map clock while the mode runs (-1 map, 0 off, N min; v0.22.0) */
	VG_DU_NUM_SETTINGS
} vg_du_setting_t;

/** The loadout word (vg_HNS_Loadout words: "class", "pistol", "knife", "smg", ...). */
#define VG_DU_CVAR_WEAPON    "vg_mode_duel_weapon"
/** Default: an SMG each (MP40 / Thompson), the classic equal duel. */
#define VG_DU_DEF_WEAPON     "smg"
/** Fixed spawn points "x y z [yaw]" ('+' or ',' also separate, for map files). */
#define VG_DU_CVAR_SPAWN1    "vg_mode_duel_spawn1"
#define VG_DU_CVAR_SPAWN2    "vg_mode_duel_spawn2"

typedef struct
{
	const char *cvar;
	const char *def;
	int        min;
	int        max;
} vg_du_setting_def_t;

/** @brief Row i of the settings table, NULL out of range. */
const vg_du_setting_def_t *vg_DU_Setting(int i);

/** @brief Clamp a raw value of setting i into its range (0 for a bad i). */
int vg_DU_Clamp(int i, int value);

/* ------------------------------------------------------------------ */
/* Queue                                                              */
/* ------------------------------------------------------------------ */

typedef struct
{
	int n;                          /* entries used                  */
	int slot[VG_DU_MAX_SLOTS];      /* client slots, head first      */
} vg_du_queue_t;

/** @brief Empty the queue. */
void vg_DU_QClear(vg_du_queue_t *q);

/** @brief 1-based position of slot in the queue, 0 = not queued. */
int vg_DU_QPos(const vg_du_queue_t *q, int slot);

/**
 * @brief Add slot at the back (nothing when it is queued already or out
 *        of range). Returns its 1-based position, 0 on a bad slot.
 */
int vg_DU_QAdd(vg_du_queue_t *q, int slot);

/** @brief Remove slot (the rest moves up). Returns 1 when it was queued. */
int vg_DU_QRemove(vg_du_queue_t *q, int slot);

/** @brief Take the head of the queue, -1 when it is empty. */
int vg_DU_QPop(vg_du_queue_t *q);

/* ------------------------------------------------------------------ */
/* Pair and match                                                     */
/* ------------------------------------------------------------------ */

#define VG_DU_ROT_WINNER_STAYS  0
#define VG_DU_ROT_BOTH          1

typedef struct
{
	int a;        /* duelist on the Axis, -1 = none        */
	int b;        /* duelist on the Allies, -1 = none      */
	int sa;       /* round wins of a in this match         */
	int sb;       /* round wins of b                       */
} vg_du_pair_t;

/**
 * @brief Fill the empty places of the pair from the queue head (a first,
 *        then b). A pair whose both places are taken is left alone.
 *        Scores are reset when a place changes hands.
 * @return number of places filled
 */
int vg_DU_FillPair(vg_du_pair_t *p, vg_du_queue_t *q);

/**
 * @brief Record a round win for slot (a or b). Returns 1 when that win
 *        decides the match (the score reached wins), 0 otherwise, -1
 *        for a slot that is not in the pair.
 */
int vg_DU_RoundWin(vg_du_pair_t *p, int slot, int wins);

/**
 * @brief A match is over (winner = a or b slot): apply the rotation.
 *        WINNER_STAYS: the loser goes to the back of the queue, the
 *        winner keeps his place and side, his score resets. BOTH: the
 *        winner goes to the back, then the loser (the winner gets the
 *        earlier place). With nobody waiting the same two simply play
 *        again (both stay, scores reset), so two players can duel all
 *        map long. Bots and humans are treated the same.
 *        The pair keeps only the stayers; vg_DU_FillPair completes it.
 * @param loserGone 1 when the loser left the game (never re-queued)
 */
void vg_DU_Rotate(vg_du_pair_t *p, vg_du_queue_t *q, int winner, int rotation, int loserGone);

/**
 * @brief The round winner when the round clock runs out: the one with
 *        more health left (as a percent of his max, so a class with
 *        more max health has no edge), equal = draw.
 * @return 1 = a wins, 2 = b wins, 0 = draw
 */
int vg_DU_TimeWinner(int healthA, int maxA, int healthB, int maxB);

/* ------------------------------------------------------------------ */
/* Spawn points                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Parse a fixed spawn point "x y z [yaw]" (blanks, ',' or '+'
 *        separate the numbers; '+' because map files allow no blanks).
 * @return 1 and out[0..3] (yaw 0 when missing), 0 on a malformed value
 */
int vg_DU_ParseSpawn(const char *s, float *out);

/**
 * @brief Choose the duel spawn pair from the Axis and the Allied spawn
 *        points: the pair farthest apart that is at most maxDist apart
 *        (maxDist <= 0: no limit), so the two start out of sight of
 *        each other but not at the opposite ends of a huge map. When no
 *        pair is within maxDist, the closest pair. Pairs closer than
 *        VG_DU_MIN_SPAWN_DIST are never taken (the glue also passes one
 *        merged list as both sides: a point and itself, or two points of
 *        one spawn area, are no duel).
 * @param ax  Axis points, 3 floats each; nax of them
 * @param al  Allied points, 3 floats each; nal of them
 * @param outA, outB receive the chosen indices
 * @return 2 = a pair within maxDist, 1 = only the closest pair (none
 *         within), 0 when a side has no point or every pair is too close
 */
#define VG_DU_MIN_SPAWN_DIST 512.f

int vg_DU_PickSpawnPair(const float *ax, int nax, const float *al, int nal, float maxDist, int *outA, int *outB);

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

#define VG_DU_PH_OFF    0   /* not running                                       */
#define VG_DU_PH_WAIT   1   /* fewer than two players want to duel               */
#define VG_DU_PH_PREP   2   /* countdown: both spawned and held in place         */
#define VG_DU_PH_PLAY   3   /* the round runs                                    */
#define VG_DU_PH_END    4   /* round (or match) over, the banner shows            */
#define VG_DU_PH_COUNT  5

/* Round results (vg_du_round_t.result). */
#define VG_DU_RES_NONE  0   /* cancelled (a duelist left)  */
#define VG_DU_RES_A     1
#define VG_DU_RES_B     2
#define VG_DU_RES_DRAW  3

/* Why a round ended. */
#define VG_DU_R_NONE     0
#define VG_DU_R_KILL     1   /* one went down                           */
#define VG_DU_R_TIME     2   /* the round clock ran out                 */
#define VG_DU_R_FORFEIT  3   /* a duelist left: the other wins the match */
#define VG_DU_R_MAPTIME  4   /* the map's timelimit                      */
#define VG_DU_R_ABORT    5   /* !mode restart / nobody left              */

/* Events of vg_DU_Step. */
#define VG_DU_EV_BEGIN        1    /* left OFF                                    */
#define VG_DU_EV_WAIT         2    /* entered WAIT                                */
#define VG_DU_EV_PREP         4    /* countdown: (new pair in place,) spawn both  */
#define VG_DU_EV_ROUND_START  8    /* fight                                       */
#define VG_DU_EV_ROUND_END    16   /* result / reason set                         */
#define VG_DU_EV_NEXT         32   /* banner over: rotate when the match ended    */
#define VG_DU_EV_MAPEND       64   /* match limit reached: end the map            */
#define VG_DU_EV_STOP         128  /* back to OFF                                 */

typedef struct
{
	int phase;        /* VG_DU_PH_*                                   */
	int phaseEnd;     /* level time the phase ends, 0 = open          */
	int round;        /* round of the current match (1-based)         */
	int rounds;       /* rounds started this map                      */
	int matches;      /* matches finished this map                    */
	int result;       /* VG_DU_RES_* of the last round                */
	int reason;       /* VG_DU_R_* of the last round                  */
	int matchOver;    /* the last round decided the match             */
	int mapEnded;     /* MAPEND was reported                          */
} vg_du_round_t;

typedef struct
{
	int now;
	int active;       /* selected, cup off, GS_PLAYING, no intermission */
	int ready;        /* both duelists are in place (pair complete)     */
	int candidates;   /* duelists + queued players                      */
	int prepMs;
	int playMs;       /* 0 = no round clock                             */
	int endMs;        /* round banner                                   */
	int matchEndMs;   /* match banner                                   */
	int maxMatches;   /* 0 = until the timelimit                        */
} vg_du_in_t;

/** @brief A fresh state (phase OFF). */
void vg_DU_Reset(vg_du_round_t *r);

/**
 * @brief End the running round now with a result. matchOver marks that
 *        the result also ends the match (forfeit, last needed win).
 *        Returns VG_DU_EV_ROUND_END when a round (or its countdown) was
 *        running, else 0.
 */
int vg_DU_EndRound(vg_du_round_t *r, int now, int bannerMs, int result, int reason, int matchOver);

/** @brief Advance one server frame; returns VG_DU_EV_*. */
int vg_DU_Step(vg_du_round_t *r, const vg_du_in_t *in);

/** @brief Log words. */
const char *vg_DU_ResultWord(int result);
const char *vg_DU_ReasonWord(int reason);

/* ------------------------------------------------------------------ */
/* Configstring ("vgd")                                               */
/* ------------------------------------------------------------------ */

/**
 * "<a> <b> <sa> <sb> <wins> <over> <qlen> <queue>"
 *   a, b     duelist slots (-1 = none)
 *   sa, sb   round wins in this match
 *   wins     round wins that win a match
 *   over     1: the last round decided the match (match banner)
 *   qlen     full queue length (0..64)
 *   queue    the first VG_DU_CS_QUEUE queued slots as two lower-case
 *            hex digits each, head first; "-" when empty
 * Only digits, a-f, '-' and blanks.
 */
typedef struct
{
	int a;
	int b;
	int sa;
	int sb;
	int wins;
	int over;
	int qlen;
	int qn;                          /* entries in q (<= VG_DU_CS_QUEUE) */
	int q[VG_DU_CS_QUEUE];
} vg_du_cs_t;

/** @brief Pack; returns strlen(out), 0 on a bad state or a too small buffer. */
int vg_DU_PackCS(char *out, int size, const vg_du_cs_t *s);

/** @brief Unpack, range-checked; garbage gives 0 and an empty state. */
int vg_DU_UnpackCS(const char *in, vg_du_cs_t *s);

/**
 * @brief The queue position of slot from a decoded state: 1-based, 0
 *        when not in the sent part, -1 when the queue is longer than the
 *        sent part and the slot is not in it ("33+" on the HUD).
 */
int vg_DU_CSQueuePos(const vg_du_cs_t *s, int slot);

#endif /* VANGUARD_GAME_BG_VG_DUEL_H */
