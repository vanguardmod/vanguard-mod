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
 * bg_vg_lms.h — the SDK-free rules of the game mode Last Man Standing
 * (vg_mode lms). Design and player view: docs/GAME_MODES.md, "Last Man
 * Standing".
 *
 * The mode in one paragraph
 * -------------------------
 * Rounds. In the countdown everybody spawns at once and nobody can hurt
 * anybody. Then the round runs without respawns: every player has
 * vg_mode_lms_lives lives (default 1); a player who loses his last life
 * watches the rest of the round from limbo. Free-for-all (default) =
 * the last single player standing wins the round; team variant
 * (vg_mode_lms_teams 1) = the last team with a player standing wins.
 * After vg_mode_lms_hurryup seconds the "hurry up" starts: every
 * standing player loses vg_mode_lms_hurrydamage health every
 * vg_mode_lms_hurrytick seconds, so a round of campers always ends.
 *
 * Not the stock "Last Man Standing" gametype
 * ------------------------------------------
 * ETLegacy has a gametype of that name (g_gametype 5, GT_WOLF_LMS). It
 * needs its own map scripts' cooperation, knows only teams and cannot
 * combine with the fun features. The game mode runs on top of the
 * normal objective gametype (like every vg_mode) and refuses to run
 * inside GT_WOLF_LMS (two round systems on one map cannot both decide;
 * VG_MODE_F_NO_LMS in g_vg_mode.h).
 *
 * Why free-for-all keeps the ET teams
 * -----------------------------------
 * Players stay on Axis and Allies: the stock spawn points, the limbo
 * menu, scoreboards and Omni-bot's "attack the other team" logic all
 * need teams. Since v0.22.0 team mates always hurt each other in
 * free-for-all, and since the fix in v0.24.0 Omni-bots also attack
 * same-team rivals there (GEN_MSG_ISALLIED, g_etbot_interface.cpp);
 * before that bots never attacked team mates. The "showdown" is kept:
 * when only players of ONE team are still standing, the hurry-up
 * starts at once, so the round is decided within a predictable time
 * even when the last bots do not find each other.
 *
 * Why an SDK-free core
 * --------------------
 * Settings table with clamps, the round phases, who wins, when the
 * hurry-up starts and the "vgl" configstring cgame reads for the HUD:
 * plain data, C90 and only <string.h>, so tests/lms/test_vg_lms.c pins
 * every rule with a plain compiler and cgame decodes the same format.
 * The qagame glue (g_vg_mode_lms.c) spawns, counts lives and talks to
 * players.
 *
 * Clean-room: our own rules and code; no other mod's LMS was looked at.
 */

#ifndef VANGUARD_GAME_BG_VG_LMS_H
#define VANGUARD_GAME_BG_VG_LMS_H

/** The mode's vg_mode word. */
#define VG_LMS_MODE_NAME     "lms"

/** CS_VG_FUN key of the packed LMS state (vg_LMS_PackCS). */
#define VG_LMS_CS_KEY        "vgl"

/** Client slots (MAX_CLIENTS of the engine). */
#define VG_LMS_MAX_SLOTS     64

/* Teams, the numbers the rest of the fun code uses. */
#define VG_LMS_TEAM_AXIS     1
#define VG_LMS_TEAM_ALLIES   2

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/* The numeric settings, in the order of the table in bg_vg_lms.c.
 * Every number of the mode is a cvar (owner rule), clamped here. */
typedef enum
{
	VG_LMS_TEAMS = 0,     /* 0 free-for-all, 1 team variant                     */
	VG_LMS_LIVES,         /* lives per round (1 = no respawn at all)            */
	VG_LMS_RESPAWN,       /* seconds before a player with a life left respawns  */
	VG_LMS_REVIVETIME,    /* team variant: seconds a downed player can be revived */
	VG_LMS_ROUNDTIME,     /* round length in seconds, 0 = no clock              */
	VG_LMS_HURRYUP,       /* seconds into the round the hurry-up starts, 0 off  */
	VG_LMS_HURRYDAMAGE,   /* health every standing player loses per tick        */
	VG_LMS_HURRYTICK,     /* seconds between two hurry-up ticks                 */
	VG_LMS_ROUNDS,        /* rounds per map, 0 = until the timelimit            */
	VG_LMS_PREPTIME,      /* countdown before a round, seconds                  */
	VG_LMS_ENDTIME,       /* winner banner, seconds                             */
	VG_LMS_MINPLAYERS,    /* players needed to start a round                    */
	VG_LMS_XP_KILL,       /* XP per kill during a round                         */
	VG_LMS_XP_SURVIVE,    /* XP for every player standing at the round's end on the winning side */
	VG_LMS_XP_WIN,        /* XP for the round winner (FFA) / every winning team player */
	VG_LMS_MAPTIME,   /* vg_mode_lms_maptime: map clock while the mode runs (-1 map, 0 off, N min; v0.22.0) */
	VG_LMS_NUM_SETTINGS
} vg_lms_setting_t;

/** The loadout cvar (a word, registered next to the table). */
#define VG_LMS_CVAR_WEAPON   "vg_mode_lms_weapon"
/** Default: the normal class loadout (a running weapon war included). */
#define VG_LMS_DEF_WEAPON    "class"

typedef struct
{
	const char *cvar;
	const char *def;
	int        min;
	int        max;
} vg_lms_setting_def_t;

/** @brief Row i of the settings table, NULL out of range. */
const vg_lms_setting_def_t *vg_LMS_Setting(int i);

/** @brief Clamp a raw value of setting i into its range (0 for a bad i). */
int vg_LMS_Clamp(int i, int value);

/* ------------------------------------------------------------------ */
/* Who is still in the round                                          */
/* ------------------------------------------------------------------ */

/* The state of one player in a running round (the glue keeps one per
 * client slot; the decisions below only need the counts). */
#define VG_LMS_ST_NONE      0   /* not in this round (spectator, joined late) */
#define VG_LMS_ST_STANDING  1   /* alive                                       */
#define VG_LMS_ST_DOWNED    2   /* wounded, may still be revived (team only)    */
#define VG_LMS_ST_WAITING   3   /* lost a life, respawns after the delay        */
#define VG_LMS_ST_OUT       4   /* no life left: spectates until the round ends */

/**
 * @brief What happens to a player who just went down (health <= 0).
 *        Free-for-all: no medic revives a rival, so the life is lost at
 *        once. Team variant: he may wait for a medic for reviveSecs,
 *        but only while a team mate is still standing (a team with
 *        nobody standing cannot revive anybody: waiting would only
 *        stretch a decided round).
 * @param livesLeft lives he still has AFTER this one (0 = it was his last)
 * @return VG_LMS_ST_DOWNED (wait for a medic), VG_LMS_ST_WAITING (respawn
 *         later) or VG_LMS_ST_OUT
 */
int vg_LMS_OnDown(int teams, int reviveSecs, int mateStanding, int livesLeft);

/**
 * @brief A downed player's revive window ran out (or his team has
 *        nobody standing any more): WAITING with a life left, else OUT.
 */
int vg_LMS_LoseLife(int livesLeft);

/** @brief Does a player in state st still count for his side (not OUT, not NONE)? */
int vg_LMS_Counts(int st);

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

/* Phases (mapped 1:1 onto VG_MODE_PH_* for the shared HUD, plus OFF). */
#define VG_LMS_PH_OFF    0   /* not running (not selected, warmup, intermission) */
#define VG_LMS_PH_WAIT   1   /* waiting for players                               */
#define VG_LMS_PH_PREP   2   /* countdown: everybody spawns, no damage            */
#define VG_LMS_PH_PLAY   3   /* the round runs, no respawn without a life left    */
#define VG_LMS_PH_END    4   /* round over, the winner banner shows               */
#define VG_LMS_PH_COUNT  5

/* Who won a round (the glue maps these onto VG_MODE_WIN_*). */
#define VG_LMS_WIN_NONE     0   /* cancelled                                   */
#define VG_LMS_WIN_AXIS     1   /* team variant                                */
#define VG_LMS_WIN_ALLIES   2   /* team variant                                */
#define VG_LMS_WIN_PLAYER   3   /* free-for-all: one player, see winnerSlot    */
#define VG_LMS_WIN_DRAW     4   /* nobody left / clock ran out without a leader */

/* Why a round ended. */
#define VG_LMS_R_NONE       0
#define VG_LMS_R_LASTMAN    1   /* one player / one team left         */
#define VG_LMS_R_WIPED      2   /* nobody left (both fell at once)    */
#define VG_LMS_R_TIME       3   /* the round clock ran out            */
#define VG_LMS_R_MAPTIME    4   /* the map's timelimit hit             */
#define VG_LMS_R_ABORT      5   /* too few players / !mode restart    */

/* Events of vg_LMS_Step (bit flags, several per call possible). */
#define VG_LMS_EV_BEGIN        1     /* left OFF                                 */
#define VG_LMS_EV_WAIT         2     /* entered WAIT                             */
#define VG_LMS_EV_PREP         4     /* countdown started: respawn everybody     */
#define VG_LMS_EV_ROUND_START  8     /* the round runs: lives handed out         */
#define VG_LMS_EV_ROUND_END    16    /* round over (winner / reason set)         */
#define VG_LMS_EV_MAPEND       32    /* all rounds played: end the map           */
#define VG_LMS_EV_STOP         64    /* back to OFF                              */
#define VG_LMS_EV_HURRY        128   /* the hurry-up starts (once per round)     */
#define VG_LMS_EV_SHOWDOWN     256   /* FFA: only one team's players are left    */
#define VG_LMS_EV_TICK         512   /* hurry-up: damage every standing player now */

typedef struct
{
	int phase;        /* VG_LMS_PH_*                                  */
	int round;        /* rounds started this map                      */
	int phaseEnd;     /* level time the phase ends, 0 = open          */
	int roundStart;   /* level time the round (PLAY) began            */
	int winner;       /* VG_LMS_WIN_* of the last round               */
	int reason;       /* VG_LMS_R_* of the last round end             */
	int mapEnded;     /* MAPEND was reported (never twice)            */
	int hurryAt;      /* level time the hurry-up starts, 0 = never    */
	int hurry;        /* the hurry-up runs                            */
	int nextTick;     /* level time of the next hurry-up tick         */
	int showdown;     /* SHOWDOWN was reported this round             */
	int hurryStart;   /* level time the hurry-up really began (the
	                   * showdown may start it before hurryAt)        */
} vg_lms_round_t;

typedef struct
{
	int now;          /* level time                                        */
	int active;       /* selected, cup off, GS_PLAYING, no intermission    */
	int players;      /* players on Axis / Allies                          */
	int teams;        /* 1 = team variant                                  */
	int left;         /* PLAY: players still counting (vg_LMS_Counts)      */
	int leftAxis;     /* PLAY: ... of them on the Axis                     */
	int leftAllies;   /* PLAY: ... of them on the Allies                   */
	int minPlayers;
	int prepMs;
	int playMs;       /* round clock, 0 = none                             */
	int endMs;
	int hurryMs;      /* hurry-up after this much of the round, 0 = off    */
	int tickMs;       /* hurry-up tick                                     */
	int maxRounds;    /* 0 = until the timelimit                           */
} vg_lms_in_t;

/* The hurry-up damage rises by one every VG_LMS_HURRY_STEP_MS: a medic
 * regenerates 2-3 health per second and team mates throw health packs,
 * so a fixed damage of 2 could let two medics of one team stand forever
 * in a free-for-all showdown (seen in the rig: 84 s for the first one to
 * fall). Rising damage ends every round. */
#define VG_LMS_HURRY_STEP_MS 10000
#define VG_LMS_HURRY_MAX_DMG 100

/**
 * @brief The hurry-up damage of the next tick: the base damage
 *        (vg_mode_lms_hurrydamage) plus one per VG_LMS_HURRY_STEP_MS
 *        since the hurry-up began, at most VG_LMS_HURRY_MAX_DMG;
 *        0 when no hurry-up runs.
 */
int vg_LMS_HurryDamage(const vg_lms_round_t *r, int base, int now);

/** @brief A fresh round state (phase OFF, no winner). */
void vg_LMS_Reset(vg_lms_round_t *r);

/**
 * @brief The winner of a running round from the counts, VG_LMS_WIN_NONE
 *        while it goes on: FFA ends at one player left (PLAYER) or none
 *        (DRAW); the team variant when a team has nobody left.
 */
int vg_LMS_Decide(int teams, int left, int leftAxis, int leftAllies);

/**
 * @brief The winner when the round clock (or the map's timelimit) ends
 *        a round that is still open: the team variant gives it to the
 *        team with more players left (equal = DRAW); free-for-all is a
 *        DRAW (several players survived, none was the last).
 */
int vg_LMS_TimeWinner(int teams, int leftAxis, int leftAllies);

/** @brief Advance the round state one server frame; returns VG_LMS_EV_*. */
int vg_LMS_Step(vg_lms_round_t *r, const vg_lms_in_t *in);

/**
 * @brief End a running round now (map timelimit, abort). Returns
 *        VG_LMS_EV_ROUND_END when a round was running, else 0.
 */
int vg_LMS_EndNow(vg_lms_round_t *r, int now, int endMs, int winner, int reason);

/** @brief The log word of a winner ("axis", "allies", "player", "draw", "none"). */
const char *vg_LMS_WinWord(int winner);

/** @brief The log word of a reason ("lastman", "wiped", "time", ...). */
const char *vg_LMS_ReasonWord(int reason);

/* ------------------------------------------------------------------ */
/* Configstring ("vgl")                                               */
/* ------------------------------------------------------------------ */

/**
 * The LMS part of CS_VG_FUN (the shared "vgm" carries the phase, the
 * round, the round clock and the team round wins). Ten integers
 * separated by blanks:
 *   "<teams> <left> <total> <axis> <allies> <hurry> <dmg> <tick> <lives> <winner>"
 *   teams   1 = team variant
 *   left    players still in the round (0..64)
 *   total   players at the start of the round (0..64)
 *   axis    ... of the players left on the Axis (0..64)
 *   allies  ... on the Allies (0..64)
 *   hurry   1 while the hurry-up runs
 *   dmg     hurry-up damage per tick (HUD text)
 *   tick    hurry-up tick in seconds (HUD text)
 *   lives   lives per round (HUD text when more than one)
 *   winner  FFA: slot of the last round's winner / the map leader at
 *           the intermission, -1 = none
 * Only digits, '-' and blanks: nothing that could break the info string.
 */
typedef struct
{
	int teams;
	int left;
	int total;
	int axis;
	int allies;
	int hurry;
	int dmg;
	int tick;
	int lives;
	int winner;
} vg_lms_cs_t;

/** @brief Pack; returns strlen(out), 0 on a bad state or a too small buffer. */
int vg_LMS_PackCS(char *out, int size, const vg_lms_cs_t *s);

/** @brief Unpack, every field range-checked; garbage gives 0 and an empty state. */
int vg_LMS_UnpackCS(const char *in, vg_lms_cs_t *s);

#endif /* VANGUARD_GAME_BG_VG_LMS_H */
