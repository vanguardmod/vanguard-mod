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
 * bg_vg_luamode.h — the SDK-free rules of game modes written in Lua
 * (the Lua game-mode API, v0.21.0; docs/LUA.md).
 *
 * Owner decision (2026-12-07): "Fun-modes as plugins — Gun Game, LMS,
 * Zombie, Trickjump, plus custom modes via Lua API". A server operator
 * writes a Lua script that calls vg.mode.register{...}; the qagame glue
 * (g_vg_lua.c) turns that into one more entry of the game-mode registry
 * (g_vg_mode.c), so vg_mode, !mode, "callvote mode", the shared mode
 * HUD and the VG_Mode games.log line work for it exactly as for the
 * built-in modes.
 *
 * What lives here and why
 * -----------------------
 * Everything a Lua mode needs that is a decision over plain numbers and
 * strings: the round state machine every Lua mode gets for free (wait
 * for players, countdown, round, winner banner, round limit), the text
 * and name checks that keep script-supplied strings from breaking a
 * server command, a configstring or a games.log line, and the
 * performance guard of on_think. C90 and only <string.h>, so
 * tests/lua/test_vg_luamode.c pins every rule with a plain compiler
 * (the same reason bg_vg_mode.c and bg_vg_zombie.c exist). The file is
 * also compiled into cgame through the bg_*.c glob; cgame uses only
 * the HUD constants.
 *
 * Clean-room: our own design on top of the VanguardMod game-mode
 * framework and ETLegacy's Lua API; no other mod's Lua API was looked
 * at.
 */

#ifndef VANGUARD_GAME_BG_VG_LUAMODE_H
#define VANGUARD_GAME_BG_VG_LUAMODE_H

/** At most this many Lua modes at once (all scripts together). Eight is
 *  more than a server rotates through; each slot costs a fixed table of
 *  callback thunks in g_vg_lua.c. */
#define VG_LM_MAX_MODES      8

/** Every cvar a Lua mode declares must start with this prefix. Why a
 *  fixed prefix: maps may set these cvars through their .vgfun /
 *  worldspawn (g_vg_funmap_core.c accepts the prefix), and a map must
 *  never reach any other cvar (g_*, sv_*, rcon, ...). */
#define VG_LM_CVAR_PREFIX    "vg_lua_"

/** Longest cvar name incl. the terminator: the map-settings key limit
 *  (VG_FUNMAP_KEY_MAX in g_vg_funmap_core.h), so every Lua cvar can be
 *  a map setting. */
#define VG_LM_CVAR_MAX       48

/** Cvars one mode may declare in its cvars = {...} list (the five
 *  automatic round cvars are extra). */
#define VG_LM_MAX_CVARS      16

/** HUD lines a mode can show under the shared mode line (per player or
 *  for everybody), see vg.hud.set. */
#define VG_LM_HUD_LINES      3

/** Bytes of one HUD line as sent (an encoded bilingual segment carries
 *  both languages, so this is about 2 x 120 visible characters). */
#define VG_LM_HUD_MAX        256

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

/* Phases. Mapped 1:1 onto vg_mode_phase_t (bg_vg_mode.h) for the shared
 * HUD by the glue; kept separate so OFF (not running) exists. */
#define VG_LM_PH_OFF    0   /* mode not running                         */
#define VG_LM_PH_WAIT   1   /* waiting for min_players                  */
#define VG_LM_PH_PREP   2   /* countdown to the next round              */
#define VG_LM_PH_PLAY   3   /* a round runs                             */
#define VG_LM_PH_END    4   /* round over, winner banner                */
#define VG_LM_PH_COUNT  5

/* Events of one step (bit set): what the glue must tell the script. */
#define VG_LM_EV_BEGIN        1    /* mode started running: on_start       */
#define VG_LM_EV_WAIT         2    /* entered WAIT                          */
#define VG_LM_EV_PREP         4    /* entered PREP: on_prep                 */
#define VG_LM_EV_ROUND_START  8    /* PREP -> PLAY: on_round_start          */
#define VG_LM_EV_TIMEOUT      16   /* round clock ran out: ask the script   */
#define VG_LM_EV_ABORT        32   /* too few players: round void           */
#define VG_LM_EV_MAPEND       64   /* round limit reached: end the map      */
#define VG_LM_EV_STOP         128  /* stopped running: on_end               */

/* Round winners: the same numbers as VG_MODE_WIN_* (bg_vg_mode.h), so
 * the glue passes them through to the shared round info unchanged. */
#define VG_LM_WIN_NONE    0
#define VG_LM_WIN_AXIS    1
#define VG_LM_WIN_ALLIES  2
#define VG_LM_WIN_DRAW    3
#define VG_LM_WIN_PLAYER  4

/** The round state of one Lua mode. All-zero = OFF, nothing played. */
typedef struct
{
	int phase;      /* VG_LM_PH_*                                        */
	int phaseEnd;   /* level time the phase ends, 0 = open (no clock)    */
	int round;      /* rounds started this map                           */
	int winner;     /* VG_LM_WIN_* of the last round                     */
	int mvp;        /* client slot of the round winner / best player, -1 */
	int mapEnded;   /* the round limit ended the map (no more rounds)     */
	int timeoutAsked; /* EV_TIMEOUT sent for this round (sent only once)  */
} vg_lm_round_t;

/** Inputs of one step. Times in ms of level time. */
typedef struct
{
	int now;
	int active;      /* selected, fun on, GS_PLAYING, no intermission  */
	int players;     /* players on Axis + Allies                       */
	int minPlayers;  /* below this: WAIT (and a running round is void) */
	int prepMs;      /* countdown length                               */
	int playMs;      /* round length, 0 = open (the script ends it)    */
	int endMs;       /* banner length after a round                    */
	int maxRounds;   /* 0 = no limit (the map's timelimit)             */
} vg_lm_in_t;

/** @brief Reset a round state to OFF with nothing played (map start). */
void vg_LM_Reset(vg_lm_round_t *r);

/**
 * @brief Advance the round state by one server frame.
 *        Rules (docs/LUA.md "Rounds"):
 *          - not active (deselected, warmup, intermission): OFF, STOP once;
 *          - OFF -> WAIT (BEGIN) when active;
 *          - WAIT -> PREP when players >= max(minPlayers, 1);
 *          - PREP -> WAIT when players drop below; PREP -> PLAY when the
 *            countdown is over (round + 1);
 *          - PLAY: players below the minimum = the round is void
 *            (ABORT, winner NONE); the round clock over = TIMEOUT once
 *            (the glue asks the script for the winner and calls
 *            vg_LM_EndRound; a script that never ends the round keeps
 *            it running);
 *          - END -> MAPEND when the round limit is reached, else PREP
 *            (enough players) or WAIT.
 * @return VG_LM_EV_* bits
 */
int vg_LM_Step(vg_lm_round_t *r, const vg_lm_in_t *in);

/**
 * @brief End the running round now with a winner (the script's
 *        vg.round.finish, a timeout answer, the map's timelimit).
 * @return 1 when a round was running and is now over, 0 otherwise
 */
int vg_LM_EndRound(vg_lm_round_t *r, int now, int endMs, int winner, int mvp);

/**
 * @brief Skip the countdown / the banner (vg.round.start, !mode restart
 *        outside a round): the current phase ends now. 1 if it did.
 */
int vg_LM_SkipPhase(vg_lm_round_t *r, int now);

/* ------------------------------------------------------------------ */
/* Texts, names, log fields                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Make a script text safe inside a quoted server command
 *        (print "...", cp "..."): control bytes (incl. the vg_Tr
 *        segment framing bytes 0x1D-0x1F, so a script cannot forge a
 *        translation segment) and newlines become blanks, '"' becomes
 *        '\''. Always terminates out; cuts at size - 1.
 * @return strlen(out)
 */
int vg_LM_CleanText(const char *in, char *out, int size);

/**
 * @brief A value for a games.log line: like vg_LM_CleanText, plus
 *        blanks become '_' so the value stays one key=value field.
 * @return strlen(out)
 */
int vg_LM_LogValue(const char *in, char *out, int size);

/**
 * @brief The extra key=value fields a script returns from stats():
 *        only [A-Za-z0-9_.:,=+-] and single blanks survive, so a field
 *        can never start a new log line or fake another line's prefix.
 * @return strlen(out)
 */
int vg_LM_LogFields(const char *in, char *out, int size);

/**
 * @brief 1 if name is a valid Lua-mode cvar: VG_LM_CVAR_PREFIX, then at
 *        least one of [a-z0-9_], shorter than VG_LM_CVAR_MAX. Lower case
 *        only, so the map-settings key and the cvar name always match.
 */
int vg_LM_CvarNameOk(const char *name);

/**
 * @brief The automatic cvar of a mode setting: "vg_lua_<mode>_<what>"
 *        with '-' in the mode name turned into '_'. 1 on success, 0
 *        when it would not be a valid cvar (too long).
 */
int vg_LM_AutoCvar(const char *mode, const char *what, char *out, int size);

/**
 * @brief A winner word as a script writes it: "axis", "allies", "draw",
 *        "none" (any case). Returns VG_LM_WIN_* or -1 for anything else.
 */
int vg_LM_ParseWinner(const char *word);

/* ------------------------------------------------------------------ */
/* on_think performance guard                                         */
/* ------------------------------------------------------------------ */

/** A call at or above this many ms counts as slow. One server frame at
 *  sv_fps 20 is 50 ms; a mode may use a tenth of it. */
#define VG_LM_THINK_SLOW_MS   5
/** This many slow calls in a row (one second at 20 fps) disable the
 *  mode: a script that is always that slow makes the server lag. */
#define VG_LM_THINK_KILL_RUN  20
/** At most one "slow" warning per this many ms. */
#define VG_LM_THINK_WARN_MS   30000

#define VG_LM_GUARD_OK       0
#define VG_LM_GUARD_WARN     1   /* log a warning (rate limited)   */
#define VG_LM_GUARD_DISABLE  2   /* disable the mode               */

typedef struct
{
	int slowRun;    /* slow calls in a row          */
	int lastWarn;   /* level time of the last warn  */
	int warned;     /* a warning was ever given     */
} vg_lm_guard_t;

/**
 * @brief Feed one on_think duration. Returns VG_LM_GUARD_*.
 */
int vg_LM_GuardThink(vg_lm_guard_t *g, int ms, int now);

#endif /* VANGUARD_GAME_BG_VG_LUAMODE_H */
