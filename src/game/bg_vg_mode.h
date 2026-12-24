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
 * bg_vg_mode.h — the SDK-free part of the game-mode framework
 * (vg_mode, v0.18.0). Design: docs/GAME_MODES.md.
 *
 * What a "game mode" is
 * ---------------------
 * A fun-mode rule set that replaces how a map is won: Hide 'n Seek
 * (the first mode, "hns"), later Gun Game, Last Man Standing, Zombie,
 * Trickjump and modes written in Lua. Exactly one mode (or none = the
 * normal objective game) is selected at a time, by the server cvar
 * vg_mode, a map's .vgfun / worldspawn setting, an admin's !mode or a
 * passed "callvote mode". Fun features (vg_fun_*) are add-ons that
 * combine with any mode; a mode is the one thing that decides rounds
 * and the winner.
 *
 * Why an SDK-free core
 * --------------------
 * Which mode is selected is a decision over a handful of strings and
 * flags (the vg_mode word, the map's and the operator's legacy switches
 * such as vg_fun_hns, the vote whitelist). Keeping it here lets
 * tests/modes/test_vg_mode.c pin the precedence rules with a plain C90
 * compiler, and the round-info packer is shared by qagame (packs) and
 * cgame (unpacks, draws the mode HUD and the winner banner), because
 * bg_ files are compiled into both.
 *
 * Clean-room: the framework is our own design on top of the existing
 * VanguardMod fun-mode code; no other mod's code was looked at.
 */

#ifndef VANGUARD_GAME_BG_VG_MODE_H
#define VANGUARD_GAME_BG_VG_MODE_H

/** The server cvar that selects the mode ("" / none = normal game). */
#define VG_MODE_CVAR       "vg_mode"

/** Longest mode name incl. the terminator ("hns", "gungame", ...). */
#define VG_MODE_NAME_MAX   24

/** CS_VG_FUN key of the packed round info (vg_Mode_PackCS). */
#define VG_MODE_CS_KEY     "vgm"

/** CS_VG_FUN key, "1" in an intermission with a map vote that the mode
 *  asked for (in the gametype map voting it is absent as always). */
#define VG_MODE_MAPVOTE_CS_KEY "vgmp"

/* ------------------------------------------------------------------ */
/* Names                                                              */
/* ------------------------------------------------------------------ */

/* Results of vg_Mode_NormName. */
#define VG_MODE_NAME_BAD    -1   /* not a valid name (characters, length) */
#define VG_MODE_NAME_UNSET   0   /* "" : nothing chosen, legacy switches decide */
#define VG_MODE_NAME_NONE    1   /* none / off / 0 / normal: the normal game */
#define VG_MODE_NAME_OK      2   /* a mode name, normalised into out */

/**
 * @brief Normalise a mode word as typed by an operator, a mapper, an
 *        admin or a voter: surrounding blanks removed, lower case.
 *        Allowed are [a-z0-9-], 1..VG_MODE_NAME_MAX-1 characters, so a
 *        name can never carry colour codes, quotes or info-string
 *        separators into a log line or the configstring.
 * @param out receives the normalised name ("" unless VG_MODE_NAME_OK)
 * @return VG_MODE_NAME_*
 */
int vg_Mode_NormName(const char *in, char *out, int size);

/* ------------------------------------------------------------------ */
/* Selection                                                          */
/* ------------------------------------------------------------------ */

/**
 * One legacy switch: a pre-framework cvar that switches a mode on by
 * itself (vg_fun_hns 1 = Hide 'n Seek since v0.16.0). Kept working so
 * old server configs and .vgfun files behave exactly as before.
 *   mode     the mode it stands for ("hns")
 *   mapVal   the map's value for the cvar: -1 not set by the map, else 0/1
 *   srvVal   the operator's cvar value (0/1)
 */
typedef struct
{
	const char *mode;
	int        mapVal;
	int        srvVal;
} vg_mode_legacy_t;

/**
 * @brief The selection rule (docs/GAME_MODES.md "Which mode runs"):
 *          1. the map's vg_mode (worldspawn / .vgfun), when set;
 *          2. a map's legacy switch set to 1 (adlernest_hns.vgfun has
 *             "vg_fun_hns 1");
 *          3. the operator's vg_mode, when not "" (none = normal game);
 *          4. the operator's legacy switches (vg_fun_hns 1);
 *          5. otherwise the normal game.
 *        Finally a map that sets a mode's legacy switch to 0 vetoes
 *        that mode (the map says "no Hide 'n Seek here").
 *        Map settings beat the operator, like every other fun setting
 *        (the operator can switch them off with vg_fun_mapsettings 0 or
 *        by changing the cvar during the map, g_vg_funmap.c).
 *        The caller handles cup mode (vg_fun 0 = never a mode) and
 *        unknown names (the result is only normalised, not looked up).
 * @param mapMode  the map's vg_mode value, NULL when the map sets none
 * @param srvMode  the operator's vg_mode value (may be NULL = "")
 * @param out      receives the mode name, "" for the normal game
 * @return 1 when out names a mode, 0 for the normal game
 */
int vg_Mode_Select(const char *mapMode, const char *srvMode, const vg_mode_legacy_t *legacy, int numLegacy,
                   char *out, int size);

/**
 * @brief Is name allowed by a list such as vg_vote_modes ("" or "*" =
 *        every mode; otherwise names separated by blanks or commas,
 *        compared case-insensitively)?
 */
int vg_Mode_ListAllows(const char *list, const char *name);

/* ------------------------------------------------------------------ */
/* Round info for cgame (shared HUD and winner banner)                */
/* ------------------------------------------------------------------ */

/* Coarse phases every round-based mode can map its own phases onto, so
 * the shared HUD can draw a countdown without knowing the mode. */
typedef enum
{
	VG_MODE_PH_IDLE = 0,   /* mode selected, nothing running (warmup, too few players) */
	VG_MODE_PH_WAIT,       /* waiting for players                                       */
	VG_MODE_PH_PREP,       /* countdown to the next round                               */
	VG_MODE_PH_PLAY,       /* a round runs                                              */
	VG_MODE_PH_END,        /* round over, the winner banner shows                       */
	VG_MODE_PH_COUNT
} vg_mode_phase_t;

/* Winner of a round / the map in the packed info. Team numbers match
 * the rest of the fun code (1 Axis, 2 Allies). */
#define VG_MODE_WIN_NONE    0
#define VG_MODE_WIN_AXIS    1
#define VG_MODE_WIN_ALLIES  2
#define VG_MODE_WIN_DRAW    3
#define VG_MODE_WIN_PLAYER  4   /* a single player won (free-for-all modes): see mvp */

/* Flags in the packed info. */
#define VG_MODE_CSF_OWNHUD  1   /* the mode draws its own round HUD and round banner
                                 * (Hide 'n Seek): the shared HUD then draws only the
                                 * map-end banner, never a second countdown */
#define VG_MODE_CSF_FFA     2   /* free-for-all right now (vg_Mode_FreeForAll): cgame
                                 * shows a kill of a same-team player as a normal kill,
                                 * not "You killed teammate" in red (v0.22.0) */

/**
 * @brief The shared round info of the selected mode, packed into
 *        CS_VG_FUN key "vgm" (only while a mode is selected).
 */
typedef struct
{
	char name[VG_MODE_NAME_MAX];   /* "hns"; cgame shows the display name below */
	int  flags;                    /* VG_MODE_CSF_*                              */
	int  phase;                    /* vg_mode_phase_t                            */
	int  round;                    /* current / last round, 0 = none yet         */
	int  maxRounds;                /* 0 = no limit (the map's timelimit)         */
	int  phaseEnd;                 /* level time the phase ends, 0 = open        */
	int  winner;                   /* VG_MODE_WIN_* of the last round            */
	int  axisWins;                 /* round wins this map                        */
	int  alliesWins;
	int  mvp;                      /* client slot of the round's best player, -1 */
} vg_mode_cs_t;

/**
 * @brief Pack the info (name and integers, separated by blanks).
 *        Returns strlen(out), or 0 when the name is not a valid mode
 *        name or out is too small.
 */
int vg_Mode_PackCS(char *out, int size, const vg_mode_cs_t *s);

/**
 * @brief Unpack a value made by vg_Mode_PackCS. Every field is
 *        range-checked; garbage gives an all-zero state and 0, so cgame
 *        never draws a banner from a malformed configstring.
 */
int vg_Mode_UnpackCS(const char *in, vg_mode_cs_t *s);

/*
 * Omni-bot balance hand-over between modes (v0.22.0, g_vg_botstate.c).
 * Duel, Zombie and One in the Chamber store the bare "bot balanceteams"
 * value in their CVAR_TEMP ("1"); Hide 'n Seek and Trickjump store
 * "<want> <minbots> <maxbots> <balance>" because they also manage the
 * bot counts (the "HnS format" below). These pure helpers read and drop
 * the values in either format, so the hand-over works between every
 * pair of modes.
 */
#define VG_BOTSTATE_BAL_UNKNOWN  -2   /* nothing usable saved                       */
#define VG_BOTSTATE_BAL_HANDED   -3   /* HnS format: handed over to the next mode   */

/**
 * @brief The saved balanceteams value in a mode's bot state.
 * @param value     the CVAR_TEMP's text ("" = nothing saved)
 * @param hnsFormat 1 = "<want> <min> <max> <balance>", 0 = bare value
 * @return the value (>= 0), -1 when it was unknown when saved, or
 *         VG_BOTSTATE_BAL_UNKNOWN when nothing (usable) is stored, also
 *         for an HnS state whose balance was already handed over
 */
int vg_Mode_BotStateBalance(const char *value, int hnsFormat);

/**
 * @brief Hide 'n Seek / Trickjump format: the four numbers of a state
 *        "<want> <minbots> <maxbots> <balance>".
 * @return 1 and all four set, 0 for anything else (outputs untouched)
 */
int vg_Mode_BotStateCounts(const char *value, int *want, int *minBots, int *maxBots, int *balance);

/**
 * @brief Hide 'n Seek format only: the same state with the balance
 *        replaced by VG_BOTSTATE_BAL_HANDED (want / minbots / maxbots
 *        stay, so HnS still restores the bot counts it changed and
 *        leaves balanceteams to the mode that took it over).
 * @return 1 and out filled, 0 when in is not a 4-number state or out is
 *         too small (out is then "")
 */
int vg_Mode_BotStateDropBalance(const char *in, char *out, int size);

/**
 * @brief Free-for-all decision of the selected mode (v0.22.0, pure so the
 *        unit test pins it): the static flag (g_vg_mode.h VG_MODE_F_FFA,
 *        passed as staticFfa 0/1) wins; otherwise the mode's freeForAll
 *        hook answers (hookAnswer 0/1), -1 = the mode has no hook = no.
 */
int vg_Mode_FfaDecide(int staticFfa, int hookAnswer);

/**
 * @brief Is a hit / kill between these two a teamkill? sameTeam = the
 *        two share an Axis / Allies team, ffa = a free-for-all mode runs
 *        (vg_Mode_FreeForAll / VG_MODE_CSF_FFA). A swap of places
 *        (swap 1) is always between team mates, whatever the mode.
 *        Shared by qagame (vg_Mode_SameTeamCombat) and cgame's
 *        obituary, so the message always matches what the server
 *        counted.
 */
int vg_Mode_TeamKill(int sameTeam, int ffa, int swap);

/**
 * @brief The map winner from the round wins: VG_MODE_WIN_AXIS /
 *        _ALLIES, or VG_MODE_WIN_DRAW for a tie (also 0:0).
 */
int vg_Mode_MapWinner(int axisWins, int alliesWins);

/**
 * @brief The player-visible name of a built-in mode as an untranslated
 *        msgid ("hns" -> "Hide 'n Seek"), NULL for a name this build
 *        does not know. cgame gets only the mode NAME in "vgm" (short,
 *        safe); the display name comes from here and is translated with
 *        __(). A mode this cgame does not know is shown by its name.
 */
const char *vg_Mode_BuiltinDisplayName(const char *name);

/** @brief The log word of a VG_MODE_WIN_* value ("axis", "draw", ...). */
const char *vg_Mode_WinWord(int winner);

/**
 * @brief Seconds the HUD round clock shows (fix in v0.19.0, never negative).
 *
 * Why it exists: Hide 'n Seek and Gun Game decide the map by rounds and
 * are usually played with "timelimit 0" (no map clock). The stock HUD
 * clock (cg_draw_hud.c, CG_RoundTimerText) computed "timelimit minus
 * time played" and only clamped it when a timelimit was SET - with 0 it
 * printed the negative elapsed time split into minutes and seconds,
 * e.g. "-12:-3". The rule, in one place for cgame and the unit test:
 *
 *   timelimitMs > 0   counts down: timelimitMs - elapsedMs, 0 when over
 *   timelimitMs <= 0  counts up: the time played (like the ESC menu's
 *                     clock, cg_vg_ingame.c, has done since v0.17.0)
 *
 * A negative elapsedMs (cg.time before levelStartTime right after a map
 * restart / demo seek) counts as 0. *countUp is set when not NULL.
 */
int vg_Mode_RoundClockSecs(int timelimitMs, int elapsedMs, int *countUp);

/* ------------------------------------------------------------------ */
/* Bots: the weapon a mode wants a bot to hold                        */
/* ------------------------------------------------------------------ */

/**
 * @brief The weapon a bot's usercmd should ask for while a mode gives
 *        it one main weapon (Gun Game's step weapon, One in the
 *        Chamber's pistol). Generalised in v0.22.0 from Gun Game's fix
 *        (vanguard#173, vg_GG_BotWeapon now calls this).
 *
 * Omni-bot picks the weapon with the highest "desirability". Without a
 * target in reach it takes each weapon's DefaultDesirability, and the
 * stock scripts give the knife 0.01 but some weapons none (flamethrower,
 * grenades, mortar): a bot then walks around with the knife although
 * the mode wants the main weapon in its hand. And with an EMPTY main
 * weapon (One in the Chamber after the shot) Omni-bot may keep asking
 * for it to "reload" a gun that has no reserve. The game corrects the
 * request instead of shipping changed Omni-bot scripts, so it works
 * with every Omni-bot install.
 *
 * @param wanted       weapon number Omni-bot asked for
 * @param wantedKnife  1 if wanted is a knife (either team's)
 * @param main         the mode's main weapon number, 0 = none
 * @param mainKnife    1 if the main weapon is the knife
 * @param mainReady    1 if the bot carries the main weapon with ammo
 *                     or fuel left (clip + reserve > 0)
 * @param knifeFight   1 if the bot is fighting with the knife right now
 *                     (it pressed attack while asking for the knife
 *                     shortly before, see vg_Mode_BotCmdWeapon): the
 *                     knife is then a real choice against a close enemy,
 *                     not the idle fallback, and stays
 * @param knife        the knife to hand over when the main weapon is
 *                     empty and the bot asks for it anyway; 0 = leave
 *                     the request alone (Gun Game: its _ammoregen
 *                     refills the step weapon, the old behaviour stays)
 * @return main when a bot asks for the knife although the main weapon
 *         is ready and it is not in a knife fight; knife when it asks
 *         for an empty main weapon and knife > 0; otherwise wanted
 */
int vg_Mode_BotWeapon(int wanted, int wantedKnife, int main, int mainKnife, int mainReady, int knifeFight, int knife);

/* ------------------------------------------------------------------ */
/* Map clock: how long a map lasts while a mode runs (v0.22.0)        */
/* ------------------------------------------------------------------ */

/*
 * Owner wish (2026-12-08): "unlimited, because the rounds are decided by
 * Hide 'n Seek". A round-based mode decides when a map is over by its
 * own round limit; the map's timelimit (30 minutes on oasis) then only
 * cuts the last rounds short. Every built-in mode therefore has a
 * "maptime" setting (vg_fun_hns_maptime, vg_mode_<mode>_maptime):
 *
 *   -1  keep the map's own timelimit (the behaviour before v0.22.0)
 *    0  no map clock while the mode runs: the mode's round limit ends
 *       the map (G_LogExit in the mode's frame)
 *    N  the map ends N minutes after the mode started (map start, or
 *       the moment an admin / a vote switched it on mid-map)
 *
 * Design: the timelimit cvar is never written. The framework only
 * computes an EFFECTIVE limit (ms since level.startTime, the clock
 * CheckExitRules and the HUD already count from) and publishes it to
 * cgame in CS_VG_FUN key "vgt". Writing the cvar would need a
 * save / restore dance against everything else that writes it (map
 * scripts' wm_set_round_timelimit at map start, Stopwatch's
 * g_nextTimeLimit, votes, rcon) and would leave "timelimit 0" behind in
 * the archived config after a crash. Without a write there is nothing
 * to restore: a new map, a map_restart or a new server process simply
 * starts without an override (vg_Mode_Init).
 *
 * The rules live here, SDK-free, so tests/modes pins them; the qagame
 * glue (g_vg_mode.c, vg_Mode_ClockFrame) only feeds in the numbers.
 */

/** The setting values. */
#define VG_MODE_MAPTIME_KEEP  -1     /* the map's own timelimit                  */
#define VG_MODE_MAPTIME_OFF    0     /* no map clock: the round limit ends it    */
#define VG_MODE_MAPTIME_MAX    1440  /* a day: far beyond any real map, and the
                                      * limit in ms stays inside an int         */

/** CS_VG_FUN key of the effective map limit (ms since the level start,
 *  "0" = no clock). Absent = the serverinfo timelimit applies. */
#define VG_MODE_CLOCK_CS_KEY "vgt"

/** vg_Mode_ClockStep's answer when no override applies (use the cvar). */
#define VG_MODE_CLOCK_USE_CVAR -1

/* vg_Mode_MapClockKind results. */
#define VG_MODE_CLOCK_MAP       0   /* the map's timelimit applies (setting -1, no mode) */
#define VG_MODE_CLOCK_OFF       1   /* the mode switched the map clock off                */
#define VG_MODE_CLOCK_MINUTES   2   /* the mode gives the map N minutes from its start    */
#define VG_MODE_CLOCK_FALLBACK  3   /* 0 without a round limit: the map's timelimit, and
                                     * the operator is warned (the map would never end)  */

/**
 * @brief Classify a mode's map-time setting.
 * @param maptime    the setting (-1, 0, N minutes); values below -1 count
 *                   as -1, above VG_MODE_MAPTIME_MAX as the maximum
 * @param roundLimit the mode's own map-end limit (HnS maxrounds, the
 *                   rounds / matches of the other modes), 0 = none
 * @return VG_MODE_CLOCK_*. Safety rule: "no map clock" (0) needs a round
 *         limit, otherwise nothing would ever end the map (a server
 *         stuck on one map for good); such a combination falls back to
 *         the map's timelimit (VG_MODE_CLOCK_FALLBACK).
 */
int vg_Mode_MapClockKind(int maptime, int roundLimit);

/**
 * The framework's map-clock memory for one map. All times are ms of
 * "elapsed map time" (level.timeCurrent - level.startTime), the clock
 * the stock exit check and cgame's HUD both count.
 */
typedef struct
{
	int owned;         /* 1 while the running mode owns the clock (OFF / MINUTES)        */
	int startMs;       /* elapsed time when the current mode was selected                */
	int givenBackMs;   /* elapsed time when a mode last gave the clock back, -1 = never  */
} vg_mode_clock_t;

/** @brief A new map / map_restart: no override, nothing given back yet. */
void vg_Mode_ClockReset(vg_mode_clock_t *c);

/**
 * @brief The selection changed (another mode, or none): a mode's "N
 *        minutes" count from this moment.
 */
void vg_Mode_ClockSelect(vg_mode_clock_t *c, int elapsedMs);

/**
 * @brief One step of the map clock (every server frame).
 *
 * When a mode that owned the clock stops owning it (switched off,
 * replaced by a mode with -1, or its setting changed to -1 / an unsafe
 * 0), the map clock RESTARTS from that moment with the map's full
 * timelimit: the players were playing the mode, not the map, so they
 * get the whole map time for the objective game (owner-approved rule,
 * docs/GAME_MODES.md "Map time"). Until a mode has ever owned the clock
 * on this map nothing is overridden, so a mode with -1 behaves exactly
 * as before v0.22.0.
 *
 * @param kind       vg_Mode_MapClockKind of the selected mode (MAP when none)
 * @param maptime    the selected mode's setting (used for MINUTES)
 * @param mapLimitMs the map's timelimit in ms (cvar), 0 = none
 * @param elapsedMs  elapsed map time now
 * @return the effective limit in ms of elapsed map time, 0 = no clock,
 *         or VG_MODE_CLOCK_USE_CVAR when the cvar applies unchanged
 */
int vg_Mode_ClockStep(vg_mode_clock_t *c, int kind, int maptime, int mapLimitMs, int elapsedMs);

/**
 * @brief cgame: the timelimit in minutes the HUD should use. csValue is
 *        the "vgt" value of CS_VG_FUN ("" or NULL when absent = the
 *        serverinfo timelimit serverMinutes applies). A malformed value
 *        (anything but digits) is ignored the same way, so a broken
 *        configstring can never hide the real clock.
 */
float vg_Mode_ClockMinutes(const char *csValue, float serverMinutes);

#endif /* VANGUARD_GAME_BG_VG_MODE_H */
