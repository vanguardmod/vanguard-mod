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
 * bg_vg_gungame.h — the SDK-free rules of the game mode Gun Game
 * (vg_mode gungame). Design and player view: docs/GAME_MODES.md,
 * "Gun Game".
 *
 * Why an SDK-free core
 * --------------------
 * Everything that decides the race is plain data: which words name a
 * weapon, how a ladder string is parsed, what one kill does to the
 * killer's and the victim's step, who leads, and how the round phases
 * follow each other. Keeping that here (C90, only <string.h>) lets
 * tests/gungame/test_vg_gungame.c pin every rule with a plain compiler,
 * and the same file is compiled into cgame, which decodes the packed
 * "vgg" configstring key and resolves the weapon names for the HUD.
 * The qagame glue (g_vg_mode_gungame.c) only turns the abstract weapon
 * ids into weapon_t, hands out loadouts and talks to players.
 *
 * Clean-room: our own rules and code; no other mod's Gun Game was
 * looked at.
 */

#ifndef VANGUARD_GAME_BG_VG_GUNGAME_H
#define VANGUARD_GAME_BG_VG_GUNGAME_H

/** The mode's vg_mode word. */
#define VG_GG_MODE_NAME     "gungame"

/** CS_VG_FUN key of the packed Gun Game state (vg_GG_PackCS). */
#define VG_GG_CS_KEY        "vgg"

/** Most steps a ladder can have (one base-36 character each in "vgg"). */
#define VG_GG_MAX_STEPS     32

/** Client slots the packed state covers (MAX_CLIENTS of the engine). */
#define VG_GG_MAX_SLOTS     64

/* ------------------------------------------------------------------ */
/* Weapons                                                            */
/* ------------------------------------------------------------------ */

/*
 * Abstract weapon ids. The exact weapons first (both teams get that
 * very weapon), then the team words that resolve to the Axis or the
 * Allied variant. The game maps an exact id to its weapon_t in one
 * switch (g_vg_mode_gungame.c); the order here is part of the "vgg"
 * configstring (one base-36 character per step), so new ids are only
 * ever appended (before VG_GGW_COUNT) and never reordered.
 */
typedef enum
{
	VG_GGW_KNIFE = 0,
	VG_GGW_LUGER,
	VG_GGW_COLT,
	VG_GGW_AKIMBO_LUGER,
	VG_GGW_AKIMBO_COLT,
	VG_GGW_MP40,
	VG_GGW_THOMPSON,
	VG_GGW_STEN,
	VG_GGW_MP34,
	VG_GGW_FG42,
	VG_GGW_KAR98,
	VG_GGW_CARBINE,
	VG_GGW_K43,
	VG_GGW_GARAND,
	VG_GGW_MG42,
	VG_GGW_BROWNING,
	VG_GGW_PANZERFAUST,
	VG_GGW_BAZOOKA,
	VG_GGW_FLAMER,
	VG_GGW_GPG40,
	VG_GGW_M7,
	VG_GGW_GRENADE_AXIS,     /* no ladder word of its own: "grenade" */
	VG_GGW_GRENADE_ALLIES,   /* no ladder word of its own: "grenade" */
	/* team words */
	VG_GGW_PISTOL,
	VG_GGW_AKIMBO,
	VG_GGW_SMG,
	VG_GGW_RIFLE,
	VG_GGW_SNIPER,
	VG_GGW_MG,
	VG_GGW_PANZER,
	VG_GGW_RIFLENADE,
	VG_GGW_GRENADE,
	VG_GGW_COUNT
} vg_ggw_t;

/** The default ladder: both teams' guns, SMGs to knife (16 steps). */
#define VG_GG_DEF_LADDER "thompson mp40 sten fg42 garand k43 carbine kar98 mg panzer flamer riflenade akimbo pistol grenade knife"

/**
 * @brief Abstract id of a ladder word ("mp40", "smg", "flamethrower";
 *        case-insensitive), -1 for an unknown word.
 */
int vg_GG_WeaponByName(const char *name);

/** @brief The canonical ladder / log word of an id ("mp40"), "?" when out of range. */
const char *vg_GG_WeaponWord(int id);

/**
 * @brief The player-visible name of an id as an untranslated msgid
 *        ("Knife", "MP40"); cgame passes it through __(), qagame through
 *        vg_TrStr. Team words show the generic name ("SMG").
 */
const char *vg_GG_WeaponDisplay(int id);

/**
 * @brief The exact weapon a player of this team gets for an id: team
 *        words resolve to the Axis (team 1) or the Allied (team 2)
 *        variant, exact ids stay as they are. Any other team is treated
 *        as Axis. -1 for an id out of range.
 */
int vg_GG_Resolve(int id, int team);

/** @brief Is this id (after resolving) the knife? */
int vg_GG_IsKnife(int id);

/**
 * @brief The weapon a bot's usercmd should ask for on a Gun Game step.
 *
 * Omni-bot picks the weapon with the highest "desirability". Without a
 * target in reach it takes each weapon's DefaultDesirability, and the
 * stock scripts (et/scripts/weapons/weapon_<name>.gm) give the knife 0.01 but the
 * flamethrower, the grenades and the mortar none (0): a bot whose step
 * is one of these walks around with the knife although the HUD names
 * the step weapon, and only switches when an enemy is close enough.
 * In the stock game this never shows, because those classes also carry
 * a pistol (0.3). The game corrects the request instead of shipping
 * changed Omni-bot scripts, so it works with every Omni-bot install.
 *
 * @param wanted       weapon number Omni-bot asked for
 * @param wantedKnife  1 if wanted is a knife (either team's)
 * @param step         the step weapon's number, 0 = none
 * @param stepKnife    1 if the step weapon is the knife
 * @param stepReady    1 if the player carries the step weapon with
 *                     ammo or fuel left (clip + reserve > 0)
 * @param knifeFight   1 if the bot is fighting with the knife right now
 *                     (it pressed attack while asking for the knife, see
 *                     vg_GG_BotCmdWeapon): then the knife is a real
 *                     choice against a close enemy, not the idle
 *                     fallback - e.g. the grenade ties with the knife at
 *                     melee range, and swapping it in would make the bot
 *                     throw a grenade at its own feet.
 * @return step when a bot asks for the knife although the step weapon
 *         is ready and it is not in a knife fight; otherwise wanted
 *         unchanged (an empty step weapon leaves him the knife until
 *         the _ammoregen refill, any other request is Omni-bot's own
 *         choice and stays).
 */
int vg_GG_BotWeapon(int wanted, int wantedKnife, int step, int stepKnife, int stepReady, int knifeFight);

/* ------------------------------------------------------------------ */
/* Ladder                                                             */
/* ------------------------------------------------------------------ */

typedef struct
{
	int           n;                      /* steps, 0 = empty               */
	unsigned char w[VG_GG_MAX_STEPS];     /* abstract weapon id per step    */
} vg_gg_ladder_t;

/**
 * @brief Parse a ladder string: weapon words separated by blanks, commas
 *        or '+' (the '+' form is what a map setting can carry: map
 *        values allow no blanks or commas, see g_vg_funmap_core.h).
 *        Unknown words are skipped and listed in bad (blank separated,
 *        cut to fit); words past VG_GG_MAX_STEPS are ignored.
 * @param bad      may be NULL
 * @param overflow set to 1 when steps were cut at VG_GG_MAX_STEPS (may be NULL)
 * @return the number of unknown words (0 = clean)
 */
int vg_GG_ParseLadder(const char *in, vg_gg_ladder_t *out, char *bad, int badSize, int *overflow);

/**
 * @brief The ladder as comma-separated words for the log
 *        ("thompson,mp40,...,knife").
 */
void vg_GG_LadderWords(const vg_gg_ladder_t *l, char *out, int size);

/* ------------------------------------------------------------------ */
/* Kills and steps                                                    */
/* ------------------------------------------------------------------ */

/** One player's place on the ladder: step index (0 = first) and kills on it. */
typedef struct
{
	int step;
	int kills;
} vg_gg_pl_t;

/** The rule switches that decide what one kill does. */
typedef struct
{
	int killsPerStep;    /* kills per step (>= 1; the last step always needs 1) */
	int knifeSteal;      /* 1: a knife kill moves killer up, victim down        */
	int suicideDemote;   /* 1: suicide / teamkill costs the player one step     */
} vg_gg_rules_t;

/* What happened (vg_GG_Kill's "kind"), classified by the game. */
#define VG_GG_K_STEP      0   /* enemy killed with the killer's step weapon (incl. knife on the knife step) */
#define VG_GG_K_KNIFE     1   /* enemy killed with the knife, the step weapon is something else            */
#define VG_GG_K_OTHER     2   /* enemy killed some other way (mounted MG, shove, ...): no effect            */
#define VG_GG_K_SUICIDE   3   /* own death: /kill, own splash, fall, world                                  */
#define VG_GG_K_TEAMKILL  4   /* a teammate killed                                                          */

/* Result flags of vg_GG_Kill. */
#define VG_GG_F_KILL      1   /* killer: one more kill on his step, no step change */
#define VG_GG_F_UP        2   /* killer: moved up one step                         */
#define VG_GG_F_LAST      4   /* killer: has just reached the last step            */
#define VG_GG_F_WIN       8   /* killer: finished the last step, he wins           */
#define VG_GG_F_STOLEN   16   /* victim: lost one step to a knife                  */
#define VG_GG_F_DOWN     32   /* killer: lost one step (suicide / teamkill)        */

/**
 * @brief Apply one kill to the ladder state.
 *
 *   STEP      killer gets a kill; at killsPerStep kills (1 on the last
 *             step) he moves up, or wins when it was the last step.
 *   KNIFE     with knifeSteal: the killer moves up a whole step (not on
 *             the last step: that one needs a kill with its own weapon)
 *             and the victim moves down one step (never below the
 *             first). Without knifeSteal: nothing.
 *   SUICIDE / TEAMKILL
 *             with suicideDemote: the killer (for a suicide the player
 *             himself, pass him as killer) moves down one step; on the
 *             first step he loses his kills on it.
 *   OTHER     nothing.
 *
 * Every step change clears the kills of that player on his old step.
 * @param steps   ladder length (>= 1)
 * @param victim  may be NULL (suicide, teamkill)
 * @return VG_GG_F_* flags
 */
int vg_GG_Kill(const vg_gg_rules_t *r, int steps, vg_gg_pl_t *killer, vg_gg_pl_t *victim, int kind);

/**
 * @brief Kills needed on a step: killsPerStep, but 1 on the last step
 *        ("first to finish the last step wins" stays one decisive kill).
 */
int vg_GG_KillsNeeded(const vg_gg_rules_t *r, int steps, int step);

/**
 * @brief The leader among n players: highest step, then most kills on
 *        it. active[i] 0 = slot i does not play.
 * @param tied set to 1 when another player has exactly the same step
 *             and kills (may be NULL); the first such slot is returned
 * @return slot index, -1 when nobody plays
 */
int vg_GG_Leader(const vg_gg_pl_t *pl, const int *active, int n, int *tied);

/* ------------------------------------------------------------------ */
/* Round state machine                                                */
/* ------------------------------------------------------------------ */

/* Phases (mapped 1:1 onto VG_MODE_PH_* for the shared HUD, plus OFF). */
#define VG_GG_PH_OFF    0   /* not running (not selected, warmup, intermission) */
#define VG_GG_PH_WAIT   1   /* waiting for players                               */
#define VG_GG_PH_PREP   2   /* countdown, everybody on step 1, no damage         */
#define VG_GG_PH_PLAY   3   /* the race                                          */
#define VG_GG_PH_END    4   /* round over, the winner banner shows               */

/* Why a round ended. */
#define VG_GG_R_NONE    0
#define VG_GG_R_LADDER  1   /* someone finished the ladder          */
#define VG_GG_R_TIME    2   /* the map's timelimit: the leader wins */
#define VG_GG_R_ABORT   3   /* too few players / !mode restart       */

/* Events of vg_GG_Step (bit flags, several per call possible). */
#define VG_GG_EV_BEGIN        1    /* left OFF                                      */
#define VG_GG_EV_WAIT         2    /* entered WAIT                                  */
#define VG_GG_EV_PREP         4    /* countdown started: reset steps, respawn all   */
#define VG_GG_EV_ROUND_START  8    /* the race begins                               */
#define VG_GG_EV_ROUND_END   16    /* round over (winner / reason set)              */
#define VG_GG_EV_MAPEND      32    /* all rounds played: end the map                */
#define VG_GG_EV_STOP        64    /* back to OFF                                   */

typedef struct
{
	int phase;      /* VG_GG_PH_*                                  */
	int round;      /* rounds started this map                      */
	int phaseEnd;   /* level time the phase ends, 0 = open          */
	int winner;     /* slot of the last round's winner, -1 = none   */
	int reason;     /* VG_GG_R_* of the last round end              */
	int mapEnded;   /* MAPEND was reported (never twice)            */
} vg_gg_round_t;

typedef struct
{
	int now;          /* level time                                          */
	int active;       /* selected, cup off, GS_PLAYING, no intermission      */
	int players;      /* players on Axis / Allies                            */
	int minPlayers;
	int prepMs;
	int endMs;
	int maxRounds;    /* 0 = until the timelimit                             */
	int finisher;     /* slot that finished the ladder this frame, -1 = none */
} vg_gg_in_t;

/** @brief A fresh round state (phase OFF, no winner). */
void vg_GG_Reset(vg_gg_round_t *r);

/** @brief Advance the round state one server frame; returns VG_GG_EV_*. */
int vg_GG_Step(vg_gg_round_t *r, const vg_gg_in_t *in);

/**
 * @brief End a running race now (timelimit, abort): winner -1 for a
 *        draw / abort. Returns VG_GG_EV_ROUND_END when a race was
 *        running, else 0.
 */
int vg_GG_EndNow(vg_gg_round_t *r, int now, int endMs, int winner, int reason);

/* ------------------------------------------------------------------ */
/* Configstring ("vgg")                                               */
/* ------------------------------------------------------------------ */

/**
 * The Gun Game part of CS_VG_FUN (the shared "vgm" carries phase, round
 * and wins). "<ladder> <leader> <steps>":
 *   ladder  one base-36 character per step (abstract weapon id)
 *   leader  slot of the leader, -1 = none
 *   steps   one character per client slot: '-' not playing, else the
 *           base-36 step index (so spectators and the HUD of a followed
 *           player read the step without a server command)
 * At most 32 + 1 + 3 + 1 + 64 characters, only [0-9a-z-] and blanks:
 * nothing that could break the info string.
 */
typedef struct
{
	vg_gg_ladder_t ladder;
	int            leader;
	int            numSlots;
	signed char    step[VG_GG_MAX_SLOTS];   /* -1 = not playing */
} vg_gg_cs_t;

/** @brief Pack; returns strlen(out), 0 on a bad state or a too small buffer. */
int vg_GG_PackCS(char *out, int size, const vg_gg_cs_t *s);

/** @brief Unpack, every field range-checked; garbage gives 0 and an empty state. */
int vg_GG_UnpackCS(const char *in, vg_gg_cs_t *s);

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/* The numeric settings, in the order of the table in bg_vg_gungame.c. */
typedef enum
{
	VG_GG_KILLSPERSTEP = 0,
	VG_GG_KNIFESTEAL,
	VG_GG_SUICIDEDEMOTE,
	VG_GG_SPAWNPROTECT,
	VG_GG_REFILL,
	VG_GG_AMMOREGEN,
	VG_GG_FREECHARGE,
	VG_GG_CLASSTOOLS,
	VG_GG_TEAMWIN,
	VG_GG_ROUNDS,
	VG_GG_RESPAWN,
	VG_GG_PREPTIME,
	VG_GG_ENDTIME,
	VG_GG_MINPLAYERS,
	VG_GG_MAPTIME,   /* vg_mode_gungame_maptime: map clock while the mode runs (-1 map, 0 off, N min; v0.22.0) */
	VG_GG_NUM_SETTINGS
} vg_gg_setting_t;

/** The ladder cvar (a string, registered next to the table). */
#define VG_GG_CVAR_LADDER "vg_mode_gungame_ladder"

typedef struct
{
	const char *cvar;
	const char *def;
	int        min;
	int        max;
} vg_gg_setting_def_t;

/** @brief Row i of the settings table, NULL out of range. */
const vg_gg_setting_def_t *vg_GG_Setting(int i);

/** @brief Clamp a raw value of setting i into its range (0 for a bad i). */
int vg_GG_Clamp(int i, int value);

#endif /* VANGUARD_GAME_BG_VG_GUNGAME_H */
