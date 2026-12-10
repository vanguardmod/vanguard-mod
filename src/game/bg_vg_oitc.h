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
 * bg_vg_oitc.h — the SDK-free rules of the game mode One in the Chamber
 * (vg_mode oitc, built in since v0.22.0). Design and player view:
 * docs/GAME_MODES.md, "One in the Chamber".
 *
 * The mode in one paragraph
 * -------------------------
 * Free-for-all rounds. Everybody has the knife and one pistol with ONE
 * bullet (vg_mode_oitc_bullets) and no reserve. A pistol hit kills at
 * once, whatever the health; a kill puts the bullet back
 * (vg_mode_oitc_refund). Every player has vg_mode_oitc_lives lives per
 * round; without lives he watches until the round ends. The last one
 * standing wins the round; when the round clock runs out, the player
 * with the most lives left (then the most kills) wins it.
 *
 * Why it reuses Last Man Standing's round machine
 * -----------------------------------------------
 * "Lives per round, the last one standing wins, a hurry-up so campers
 * cannot stall a round" is exactly Last Man Standing's free-for-all
 * round (bg_vg_lms.h). Owner rule for this mode: reuse shared code, do
 * not copy it. So the glue (g_vg_mode_oitc.c) drives its OWN instance
 * of vg_lms_round_t with vg_LMS_Step, decides with vg_LMS_Decide /
 * vg_LMS_OnDown / vg_LMS_Counts and takes the rising hurry-up damage
 * from vg_LMS_HurryDamage. Two modes can still never share a round:
 * each keeps its own state, and only the selected one runs.
 *
 * This file holds only what One in the Chamber adds on top: its
 * settings table, the loadout word, the one-hit rule, the bullet
 * refund, the round-clock winner and the "vgo" configstring (with the
 * per-player lives and kills the HUD shows).
 *
 * Teams
 * -----
 * Like LMS free-for-all: players stay on Axis and Allies (spawn points,
 * limbo menu, scoreboard and Omni-bot's targeting need teams); team
 * mates hit each other only with g_friendlyFire, and bots never attack
 * team mates. LMS's "showdown" (everybody still in the round is on one
 * team) therefore starts the hurry-up at once, so such a round ends in
 * a predictable time.
 *
 * C90 and only <string.h>: qagame and cgame compile it, and
 * tests/oitc/ builds it with -std=c90 -pedantic -Werror (32 and 64 bit).
 *
 * Clean-room: our own rules and code on top of the shipped Lua example
 * (etmain/lua/modes/example_oitc.lua, also ours); no other mod's "One
 * in the Chamber" was looked at.
 */

#ifndef VANGUARD_GAME_BG_VG_OITC_H
#define VANGUARD_GAME_BG_VG_OITC_H

/** The mode's vg_mode word. */
#define VG_OITC_MODE_NAME    "oitc"

/** CS_VG_FUN key of the packed One in the Chamber state (vg_OITC_PackCS). */
#define VG_OITC_CS_KEY       "vgo"

/** Client slots (MAX_CLIENTS of the engine). */
#define VG_OITC_MAX_SLOTS    64

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/* The numeric settings, in the order of the table in bg_vg_oitc.c.
 * Every number of the mode is a cvar (owner rule: "max configurable"),
 * clamped here so a typo can never break a round. */
typedef enum
{
	VG_OITC_LIVES = 0,     /* lives per round (1 = no respawn)                    */
	VG_OITC_RESPAWN,       /* seconds before a player with a life left respawns   */
	VG_OITC_ROUNDTIME,     /* round clock in seconds, 0 = none                    */
	VG_OITC_HURRYUP,       /* seconds into the round the hurry-up starts, 0 off   */
	VG_OITC_HURRYDAMAGE,   /* health every standing player loses per tick         */
	VG_OITC_HURRYTICK,     /* seconds between two hurry-up ticks                  */
	VG_OITC_ROUNDS,        /* rounds per map, 0 = until the timelimit             */
	VG_OITC_PREPTIME,      /* countdown before a round, seconds                   */
	VG_OITC_ENDTIME,       /* round banner, seconds                               */
	VG_OITC_MINPLAYERS,    /* players needed to start a round                     */
	VG_OITC_BULLETS,       /* bullets in the pistol at every spawn                */
	VG_OITC_REFUND,        /* bullets a kill puts back (capped at the clip size)  */
	VG_OITC_KNIFE,         /* 0 no knife, 1 stock knife, 2 a knife hit kills too  */
	VG_OITC_HEADSHOT,      /* 1: only pistol head hits count (and kill)           */
	VG_OITC_XP_KILL,       /* battle-sense XP per kill                            */
	VG_OITC_XP_WIN,        /* battle-sense XP for the round winner                */
	VG_OITC_MAPTIME,   /* vg_mode_oitc_maptime: map clock while the mode runs (-1 map, 0 off, N min; v0.22.0) */
	VG_OITC_NUM_SETTINGS
} vg_oitc_setting_t;

/** The loadout cvar (a word, registered next to the table). */
#define VG_OITC_CVAR_WEAPON  "vg_mode_oitc_weapon"
/** Default: each team's own pistol (Luger for the Axis, Colt for the Allies). */
#define VG_OITC_DEF_WEAPON   "pistol"

/* vg_mode_oitc_knife values. */
#define VG_OITC_KNIFE_OFF    0
#define VG_OITC_KNIFE_ON     1
#define VG_OITC_KNIFE_KILLS  2

typedef struct
{
	const char *cvar;
	const char *def;
	int        min;
	int        max;
} vg_oitc_setting_def_t;

/** @brief Row i of the settings table, NULL out of range. */
const vg_oitc_setting_def_t *vg_OITC_Setting(int i);

/** @brief Clamp a raw value of setting i into its range (0 for a bad i). */
int vg_OITC_Clamp(int i, int value);

/* ------------------------------------------------------------------ */
/* Loadout                                                            */
/* ------------------------------------------------------------------ */

/* The pistol of vg_mode_oitc_weapon. */
#define VG_OITC_W_TEAM   0   /* "pistol": the own team's pistol (stock loadout look) */
#define VG_OITC_W_LUGER  1   /* "luger": everybody gets the Luger                    */
#define VG_OITC_W_COLT   2   /* "colt": everybody gets the Colt                      */

/**
 * @brief The pistol word of vg_mode_oitc_weapon, case-insensitive and
 *        trimmed. An unknown word (a typo in a server.cfg or .vgfun) is
 *        the default VG_OITC_W_TEAM, never "no pistol": the mode is
 *        nothing without its bullet.
 */
int vg_OITC_WeaponWord(const char *word);

/** @brief The log / status word of a VG_OITC_W_* value ("pistol", "luger", "colt"). */
const char *vg_OITC_WeaponName(int w);

/**
 * @brief Which pistol a player gets: VG_OITC_W_LUGER or VG_OITC_W_COLT.
 * @param w     VG_OITC_W_* from vg_OITC_WeaponWord
 * @param team  1 Axis, 2 Allies (any other value: Axis)
 */
int vg_OITC_PistolFor(int w, int team);

/**
 * @brief The clip after a kill's refund: clip + refund, at most
 *        maxClip (the pistol's magazine, 8 for both stock pistols), and
 *        never below the current clip (a refund never takes bullets).
 */
int vg_OITC_Refund(int clip, int refund, int maxClip);

/* ------------------------------------------------------------------ */
/* Hits                                                               */
/* ------------------------------------------------------------------ */

/* What hit a player, as far as the mode cares. */
#define VG_OITC_HIT_OTHER   0   /* world, hurry-up, anything not below */
#define VG_OITC_HIT_PISTOL  1   /* the mode's pistol (silenced too)   */
#define VG_OITC_HIT_KNIFE   2   /* either team's knife                */

/**
 * @brief The damage of a player-on-player hit after the hit region is
 *        known (G_Damage, after the stock and fun rules):
 *          - pistol: kills (at least the target's health), except with
 *            headshot-only and a hit that is not on the head: 0, the
 *            bullet is wasted;
 *          - knife with vg_mode_oitc_knife 2: kills;
 *          - everything else (stock knife, falls, hurry-up): unchanged.
 *        "Kills" means take >= health, so the stock death path runs
 *        (obituary, kill credit, the round's life bookkeeping).
 * @param kind      VG_OITC_HIT_*
 * @param take      the damage the stock rules computed
 * @param health    the target's health before the hit (>= 1 while alive)
 * @param isHead    1 when the hit region is the head
 * @param headOnly  vg_mode_oitc_headshot
 * @param knifeMode vg_mode_oitc_knife
 */
int vg_OITC_HitTake(int kind, int take, int health, int isHead, int headOnly, int knifeMode);

/* ------------------------------------------------------------------ */
/* Round winner when the clock runs out                               */
/* ------------------------------------------------------------------ */

/** One player still in the round, for vg_OITC_TimeWinner. */
typedef struct
{
	int slot;    /* client slot                                       */
	int lives;   /* lives left, the current one included (>= 1)        */
	int kills;   /* kills this round                                   */
} vg_oitc_rank_t;

/**
 * @brief The winner of a round the clock ended (or the map's timelimit):
 *        the player with the most lives left; on equal lives the one
 *        with more kills; still equal = nobody (-1, a draw).
 *        Improvement over Last Man Standing, whose free-for-all clock
 *        end is always a draw: in One in the Chamber lives and kills
 *        are earned, so "who did best" has a fair answer that does not
 *        reward hiding (hiding keeps lives but earns no kills, and the
 *        hurry-up takes the lives of hiders anyway).
 * @return the winner's slot, -1 for a draw (also for n <= 0)
 */
int vg_OITC_TimeWinner(const vg_oitc_rank_t *p, int n);

/* ------------------------------------------------------------------ */
/* Configstring ("vgo")                                               */
/* ------------------------------------------------------------------ */

/* Per-slot characters of the lives / kills strings. */
#define VG_OITC_CS_NOTIN   '-'   /* slot not in the round (free, spectator, joined late) */
#define VG_OITC_CS_MAXKILLS 35   /* kills are one base-36 digit: 0-9, a-z                 */

/**
 * The One in the Chamber part of CS_VG_FUN (the shared "vgm" carries
 * the phase, the round, the round clock and the winner kind). Eight
 * integers and two per-slot strings, separated by blanks:
 *   "<left> <total> <hurry> <dmg> <tick> <lives> <winner> <rules> <lv> <kl>"
 *   left    players still in the round (0..64)
 *   total   players at the start of the round (0..64)
 *   hurry   1 while the hurry-up runs
 *   dmg     hurry-up damage of the next tick (HUD text)
 *   tick    hurry-up tick in seconds (HUD text)
 *   lives   lives per round (HUD text)
 *   winner  slot of the last round's winner / the map leader at the
 *           intermission, -1 = none
 *   rules   VG_OITC_CSF_* bits: which rule set the HUD has to explain
 *           (cgame has no other way to know the server's cvars)
 *   lv      one character per slot 0..n-1: lives left ('0'-'9') or '-'
 *   kl      one character per slot 0..n-1: kills this round in base 36
 *           ('0'-'9', 'a'-'z', capped at 35) or '-'
 * lv and kl have the same length n (1..64): only up to the highest slot
 * in the round, so the string stays short on small servers. Why per
 * slot: every player's HUD shows his OWN lives and kills, and the
 * configstring is the one channel cgame already reads (a spectator
 * following somebody sees that player's numbers too).
 * Only digits, letters, '-' and blanks: nothing that could break the
 * info string.
 */
/* vg_oitc_cs_t.rules bits (0..15). */
#define VG_OITC_CSF_HEADSHOT    1   /* vg_mode_oitc_headshot 1          */
#define VG_OITC_CSF_NOREFUND    2   /* vg_mode_oitc_refund 0            */
#define VG_OITC_CSF_NOKNIFE     4   /* vg_mode_oitc_knife 0             */
#define VG_OITC_CSF_KNIFEKILLS  8   /* vg_mode_oitc_knife 2             */
#define VG_OITC_CSF_ALL         15

typedef struct
{
	int left;
	int total;
	int hurry;
	int dmg;
	int tick;
	int lives;
	int winner;
	int rules;                        /* VG_OITC_CSF_*                 */
	int n;                            /* slots in lv / kl (0 = none)   */
	int lv[VG_OITC_MAX_SLOTS];        /* -1 = not in the round         */
	int kl[VG_OITC_MAX_SLOTS];        /* -1 = not in the round         */
} vg_oitc_cs_t;

/** @brief Pack; returns strlen(out), 0 on a bad state or a too small buffer. */
int vg_OITC_PackCS(char *out, int size, const vg_oitc_cs_t *s);

/** @brief Unpack, every field range-checked; garbage gives 0 and an empty state. */
int vg_OITC_UnpackCS(const char *in, vg_oitc_cs_t *s);

/** @brief Lives left of a slot from an unpacked state, -1 = not in the round. */
int vg_OITC_CSLives(const vg_oitc_cs_t *s, int slot);

/** @brief Kills of a slot from an unpacked state, -1 = not in the round. */
int vg_OITC_CSKills(const vg_oitc_cs_t *s, int slot);

#endif /* VANGUARD_GAME_BG_VG_OITC_H */
