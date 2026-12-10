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
 * bg_vg_zombie.h — the SDK-free rules of the game mode Zombie
 * (vg_mode zombie, infection). Design and player view:
 * docs/GAME_MODES.md, "Zombie".
 *
 * The mode in one paragraph
 * -------------------------
 * Rounds. Everybody starts a round as a human on the human team. After
 * a short countdown one or more "patient zero" players are picked and
 * moved to the zombie team (vg_mode_zombie_team, default Axis). Zombies
 * fight with the knife only ("claws"), have more health, run faster
 * and jump higher, and come back after a short respawn delay. A human
 * who dies does not respawn: he turns into a zombie (infection). The
 * zombies win the round when no human is left; the humans win when
 * the round clock runs out with at least one of them alive.
 *
 * Why an SDK-free core
 * --------------------
 * Every decision that is not "move this entity" lives here as plain
 * data: the settings table with its clamps, how many patient zeros a
 * round gets and who they are, the round phases and when a round ends,
 * the jump height, and the "vgz" configstring that cgame reads for the
 * HUD, the zombie tint and the jump prediction. C90 and only
 * <string.h>, so tests/zombie/test_vg_zombie.c pins every rule with a
 * plain compiler, and the same file is compiled into cgame
 * (bg_pmove.c's jump prediction and cg_vg_zombie.c's HUD decode "vgz"
 * with it). The qagame glue (g_vg_mode_zombie.c) moves players between
 * teams, hands out loadouts and talks to players.
 *
 * Clean-room: our own rules and code; no other mod's zombie or
 * infection mode was looked at. Hide 'n Seek's infection option
 * (vg_fun_hns_infect, g_vg_fun_hns.c) is the in-tree model for the
 * team move on death.
 */

#ifndef VANGUARD_GAME_BG_VG_ZOMBIE_H
#define VANGUARD_GAME_BG_VG_ZOMBIE_H

/** The mode's vg_mode word. */
#define VG_ZM_MODE_NAME     "zombie"

/** CS_VG_FUN key of the packed Zombie state (vg_ZM_PackCS). */
#define VG_ZM_CS_KEY        "vgz"

/** Client slots (MAX_CLIENTS of the engine). */
#define VG_ZM_MAX_SLOTS     64

/** The stock jump velocity (bg_local.h JUMP_VELOCITY), for the unit test
 *  and the jump percent; bg_pmove.c passes its own constant. */
#define VG_ZM_STOCK_JUMP    270

/* Teams, the numbers the rest of the fun code uses. */
#define VG_ZM_TEAM_AXIS     1
#define VG_ZM_TEAM_ALLIES   2

/** @brief The other playing team (1 <-> 2); anything else gives 2. */
int vg_ZM_OtherTeam(int team);

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/* The numeric settings, in the order of the table in bg_vg_zombie.c.
 * Every number of the mode is a cvar (owner rule), clamped here. */
typedef enum
{
	VG_ZM_FIRST = 0,      /* patient zeros per round, at least             */
	VG_ZM_FIRSTPCT,       /* ... or this percent of the players, if more   */
	VG_ZM_TEAM,           /* zombie team: 1 Axis, 2 Allies                 */
	VG_ZM_HEALTH,         /* zombie health (and max health)                */
	VG_ZM_SPEED,          /* zombie run speed, percent of stock            */
	VG_ZM_JUMP,           /* zombie jump height, percent of stock velocity */
	VG_ZM_DAMAGE,         /* least damage of one zombie knife hit          */
	VG_ZM_RESPAWN,        /* zombie respawn delay, seconds                 */
	VG_ZM_INFECTDELAY,    /* seconds a downed human can still be revived   */
	VG_ZM_ROUNDTIME,      /* round length, seconds (humans win at the end) */
	VG_ZM_ROUNDS,         /* rounds per map, 0 = until the timelimit       */
	VG_ZM_PREPTIME,       /* countdown before patient zero, seconds        */
	VG_ZM_ENDTIME,        /* winner banner, seconds                        */
	VG_ZM_MINPLAYERS,     /* players needed to start a round               */
	VG_ZM_TINT,           /* 1: zombies are drawn with a green tint        */
	VG_ZM_XP_SURVIVE,     /* XP for every human alive when the humans win  */
	VG_ZM_XP_INFECT,      /* XP for the zombie of each infection           */
	VG_ZM_XP_ZOMBIEWIN,   /* XP for every zombie when the zombies win      */
	VG_ZM_MAPTIME,   /* vg_mode_zombie_maptime: map clock while the mode runs (-1 map, 0 off, N min; v0.22.0) */
	VG_ZM_NUM_SETTINGS
} vg_zm_setting_t;

/** The human loadout cvar (a word, registered next to the table). */
#define VG_ZM_CVAR_HUMANWEAPON  "vg_mode_zombie_humanweapon"
/** Default: the normal class loadout (a running weapon war included). */
#define VG_ZM_DEF_HUMANWEAPON   "class"

typedef struct
{
	const char *cvar;
	const char *def;
	int        min;
	int        max;
} vg_zm_setting_def_t;

/** @brief Row i of the settings table, NULL out of range. */
const vg_zm_setting_def_t *vg_ZM_Setting(int i);

/** @brief Clamp a raw value of setting i into its range (0 for a bad i). */
int vg_ZM_Clamp(int i, int value);

/* ------------------------------------------------------------------ */
/* Patient zero                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief How many patient zeros a round with this many players gets:
 *        the larger of first and players * pct / 100 (rounded down),
 *        but always at least one and never everybody (one human must be
 *        left, else the round would be won before it began). 0 when
 *        fewer than two players play.
 */
int vg_ZM_FirstCount(int players, int first, int pct);

/** One candidate for patient zero. */
typedef struct
{
	int slot;          /* client slot                                   */
	int timesFirst;    /* rounds he started as patient zero on this map */
	int tiebreak;      /* random number of the caller                   */
} vg_zm_cand_t;

/**
 * @brief Pick the patient zeros: the want candidates that were patient
 *        zero least often on this map, ties broken by the random
 *        tiebreak (lower first), so everybody gets the role in turn
 *        instead of the same unlucky player twice. Bots and humans are
 *        treated the same.
 * @param out receives the slots (room for want entries)
 * @return number of slots written (min(want, n), 0 for want < 1)
 */
int vg_ZM_PickFirst(const vg_zm_cand_t *c, int n, int want, int *out);

/* ------------------------------------------------------------------ */
/* Movement                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief The zombie jump velocity: stockVelocity * pct / 100, at least
 *        1. Shared by qagame and cgame (bg_pmove.c), so the prediction
 *        is exact.
 */
int vg_ZM_JumpVelocity(int stockVelocity, int pct);

/** @brief Scale a speed by a percent (ps.speed of zombies). */
int vg_ZM_ScaleSpeed(int speed, int pct);

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

/* Phases (mapped 1:1 onto VG_MODE_PH_* for the shared HUD, plus OFF). */
#define VG_ZM_PH_OFF    0   /* not running (not selected, warmup, intermission) */
#define VG_ZM_PH_WAIT   1   /* waiting for players                               */
#define VG_ZM_PH_PREP   2   /* countdown, everybody human, no damage             */
#define VG_ZM_PH_PLAY   3   /* the infection runs                                */
#define VG_ZM_PH_END    4   /* round over, the winner banner shows               */
#define VG_ZM_PH_COUNT  5

/* Who won a round. */
#define VG_ZM_WIN_NONE     0
#define VG_ZM_WIN_ZOMBIES  1
#define VG_ZM_WIN_HUMANS   2

/* Why a round ended. */
#define VG_ZM_R_NONE         0
#define VG_ZM_R_ALLINFECTED  1   /* no human left: the zombies win            */
#define VG_ZM_R_TIME         2   /* the round clock ran out: the humans win   */
#define VG_ZM_R_MAPTIME      3   /* the map's timelimit: the humans win       */
#define VG_ZM_R_ABORT        4   /* too few players / !mode restart           */

/* Events of vg_ZM_Step (bit flags, several per call possible). */
#define VG_ZM_EV_BEGIN        1     /* left OFF                                       */
#define VG_ZM_EV_WAIT         2     /* entered WAIT                                   */
#define VG_ZM_EV_PREP         4     /* countdown started: everybody human, respawn    */
#define VG_ZM_EV_ROUND_START  8     /* pick patient zero now                          */
#define VG_ZM_EV_ROUND_END    16    /* round over (winner / reason set)               */
#define VG_ZM_EV_MAPEND       32    /* all rounds played: end the map                 */
#define VG_ZM_EV_STOP         64    /* back to OFF                                    */
#define VG_ZM_EV_LASTHUMAN    128   /* only one human left (once per round)           */
#define VG_ZM_EV_REPICK       256   /* every zombie left: pick a new patient zero     */

/** How long after a REPICK the next one may come (ms): a refused team
 *  move must not turn into a new pick every frame. */
#define VG_ZM_REPICK_MS       3000

typedef struct
{
	int phase;        /* VG_ZM_PH_*                                       */
	int round;        /* rounds started this map                          */
	int phaseEnd;     /* level time the phase ends, 0 = open              */
	int winner;       /* VG_ZM_WIN_* of the last round                    */
	int reason;       /* VG_ZM_R_* of the last round end                  */
	int mapEnded;     /* MAPEND was reported (never twice)                */
	int lastHuman;    /* LASTHUMAN was reported this round                */
	int repickAt;     /* level time the next REPICK is allowed            */
	int maxHumans;    /* most humans seen this round (for LASTHUMAN)      */
} vg_zm_round_t;

typedef struct
{
	int now;          /* level time                                         */
	int active;       /* selected, cup off, GS_PLAYING, no intermission     */
	int players;      /* players on Axis / Allies                           */
	int humans;       /* PLAY: humans still in the round (pending included) */
	int zombies;      /* PLAY: players on the zombie team                   */
	int minPlayers;
	int prepMs;
	int playMs;
	int endMs;
	int maxRounds;    /* 0 = until the timelimit                            */
} vg_zm_in_t;

/** @brief A fresh round state (phase OFF, no winner). */
void vg_ZM_Reset(vg_zm_round_t *r);

/** @brief Advance the round state one server frame; returns VG_ZM_EV_*. */
int vg_ZM_Step(vg_zm_round_t *r, const vg_zm_in_t *in);

/**
 * @brief End a running round now (map timelimit, abort). Returns
 *        VG_ZM_EV_ROUND_END when a round was running, else 0.
 */
int vg_ZM_EndNow(vg_zm_round_t *r, int now, int endMs, int winner, int reason);

/** @brief The log word of a winner ("zombies", "humans", "none"). */
const char *vg_ZM_WinWord(int winner);

/** @brief The log word of a reason ("allinfected", "time", ...). */
const char *vg_ZM_ReasonWord(int reason);

/* ------------------------------------------------------------------ */
/* Configstring ("vgz")                                               */
/* ------------------------------------------------------------------ */

/**
 * The Zombie part of CS_VG_FUN (the shared "vgm" carries the phase, the
 * round and the round wins). Seven integers separated by blanks:
 *   "<team> <humans> <zombies> <total> <last> <jump> <tint>"
 *   team    zombie team (1 Axis, 2 Allies)
 *   humans  humans still alive in the round (0..64)
 *   zombies players on the zombie team (0..64)
 *   total   humans at the start of the round (0..64)
 *   last    slot of the last human, -1 = none
 *   jump    zombie jump velocity while the round runs, 0 = stock
 *           (bg_pmove.c predicts with it)
 *   tint    1: cgame tints the zombies
 * Only digits, '-' and blanks: nothing that could break the info string.
 */
typedef struct
{
	int team;
	int humans;
	int zombies;
	int total;
	int last;
	int jump;
	int tint;
} vg_zm_cs_t;

/** @brief Pack; returns strlen(out), 0 on a bad state or a too small buffer. */
int vg_ZM_PackCS(char *out, int size, const vg_zm_cs_t *s);

/** @brief Unpack, every field range-checked; garbage gives 0 and an empty state. */
int vg_ZM_UnpackCS(const char *in, vg_zm_cs_t *s);

/**
 * @brief The jump velocity for a player of this team from a "vgz"
 *        value: the packed jump when he is on the zombie team and the
 *        round runs (jump > 0), else 0 (= stock jump). bg_pmove.c's
 *        cgame branch calls it with the configstring value, the
 *        qagame branch with the server's own packed value, so both
 *        sides compute the same number.
 */
int vg_ZM_PmJump(const char *packed, int team);

#endif /* VANGUARD_GAME_BG_VG_ZOMBIE_H */
