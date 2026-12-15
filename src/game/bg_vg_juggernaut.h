/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * bg_vg_juggernaut.h — the SDK-free rules of the game mode Juggernaut
 * (vg_mode juggernaut). Design and player view: docs/GAME_MODES.md,
 * "Juggernaut".
 *
 * The mode in one paragraph
 * -------------------------
 * Free-for-all. One player is the Juggernaut: buffed health, tougher
 * skin, harder hits, a little faster, and a heavy weapon. Everyone else
 * hunts the Juggernaut; whoever lands the killing blow INHERITS the
 * crown (and a bounty), so the role keeps moving. The Juggernaut earns
 * points for every second it survives and for its own kills. First to
 * vg_mode_jug_winscore wins the map (0 = no score cap: the map clock
 * decides, and the highest score wins).
 *
 * Why the rules live here (SDK-free)
 * ----------------------------------
 * Every gameplay number is a cvar (owner rule: "max configurable"),
 * clamped here so a typo in a server.cfg or .vgfun can never break a
 * match. The glue (g_vg_mode_juggernaut.c) owns the entities: it decides
 * WHO is the Juggernaut and applies these pure numbers through the mode
 * framework hooks (maxHealth, damageScale/damageFinal, spawnWeapons,
 * playerDie, frame). Keeping the arithmetic and the configstring format
 * here means the unit test (tests/juggernaut/) pins them without a
 * server, and qagame and cgame share one copy of the HUD contract.
 *
 * C90 and only <string.h>: qagame and cgame compile it, and
 * tests/juggernaut/ builds it with -std=c90 -pedantic -Werror.
 *
 * Clean-room: our own rules. The "one buffed player, the killer inherits
 * the crown" shape is a genre staple (Call of Duty's Juggernaut); no
 * other mod's source was looked at.
 */

#ifndef VANGUARD_GAME_BG_VG_JUGGERNAUT_H
#define VANGUARD_GAME_BG_VG_JUGGERNAUT_H

/** The mode's vg_mode word. */
#define VG_JUG_MODE_NAME   "juggernaut"

/** CS_VG_FUN key of the packed Juggernaut state (vg_Jug_PackCS). */
#define VG_JUG_CS_KEY      "vgj"

/** Client slots (MAX_CLIENTS of the engine). */
#define VG_JUG_MAX_SLOTS   64

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/* The numeric settings, in the order of the table in bg_vg_juggernaut.c.
 * Every number of the mode is a cvar, clamped here. */
typedef enum
{
	VG_JUG_HEALTH = 0,     /* the Juggernaut's max health                          */
	VG_JUG_DMG_TAKEN,      /* % of incoming damage the Juggernaut takes (<100 tankier) */
	VG_JUG_DMG_DEALT,      /* % of the Juggernaut's outgoing damage (>100 harder)  */
	VG_JUG_SPEED,          /* % of normal move speed for the Juggernaut            */
	VG_JUG_SCORE_SEC,      /* points the Juggernaut earns per second held          */
	VG_JUG_SCORE_KILL,     /* points the Juggernaut earns per kill                 */
	VG_JUG_BOUNTY,         /* points to whoever dethrones the Juggernaut           */
	VG_JUG_WINSCORE,       /* first to this score wins the map (0 = clock decides) */
	VG_JUG_STARTDELAY,     /* seconds before the first Juggernaut is crowned       */
	VG_JUG_MINPLAYERS,     /* players needed for the mode to run                   */
	VG_JUG_MAPTIME,        /* vg_mode_jug_maptime: map clock (-1 map, 0 off, N min) */
	VG_JUG_NUM_SETTINGS
} vg_jug_setting_t;

typedef struct
{
	const char *cvar;
	const char *def;
	int        min;
	int        max;
} vg_jug_setting_def_t;

/** @brief Row i of the settings table, NULL out of range. */
const vg_jug_setting_def_t *vg_Jug_Setting(int i);

/** @brief Clamp a raw value of setting i into its range (0 for a bad i). */
int vg_Jug_Clamp(int i, int value);

/* ------------------------------------------------------------------ */
/* Weapon                                                             */
/* ------------------------------------------------------------------ */

/* vg_mode_jug_weapon word -> the heavy weapon the Juggernaut carries.
 * The glue maps the abstract id to the real WP_* for the player's team
 * (kept out of this SDK-free file on purpose). */
#define VG_JUG_W_STOCK   0   /* keep the normal loadout (only the buffs apply) */
#define VG_JUG_W_FLAMER  1   /* flamethrower                                   */
#define VG_JUG_W_MG      2   /* mobile MG 42 / Browning                        */
#define VG_JUG_W_PANZER  3   /* Panzerfaust / Bazooka                          */
#define VG_JUG_W_VENOM   4   /* Venom minigun (VanguardMod fun weapon)         */
#define VG_JUG_W_NUM     5

/** The loadout cvar (a word, registered next to the table). */
#define VG_JUG_CVAR_WEAPON  "vg_mode_jug_weapon"
/** Default: the flamethrower — iconic, close-range, readable at a glance. */
#define VG_JUG_DEF_WEAPON   "flamer"

/**
 * @brief The weapon word of vg_mode_jug_weapon, case-insensitive and
 *        trimmed. An unknown word (a typo) is the default VG_JUG_W_FLAMER.
 */
int vg_Jug_WeaponWord(const char *word);

/** @brief The log / HUD word of a VG_JUG_W_* value. */
const char *vg_Jug_WeaponName(int w);

/* ------------------------------------------------------------------ */
/* Buff arithmetic (pure)                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief The max health a player should have: the clamped Juggernaut
 *        health when he is the Juggernaut, else the stock max unchanged.
 */
int vg_Jug_MaxHealth(int isJuggernaut, int stockMax, int jugHealthCfg);

/**
 * @brief Incoming damage to the Juggernaut after the tougher-skin
 *        setting: take * pct / 100, but never below 1 when take > 0 — the
 *        Juggernaut must always stay killable, whatever the admin sets.
 * @param pct vg_mode_jug_dmg_taken (clamped 5..100)
 */
int vg_Jug_DamageTaken(int take, int pct);

/**
 * @brief Outgoing damage FROM the Juggernaut after the harder-hits
 *        setting: take * pct / 100, at least 1 when take > 0.
 * @param pct vg_mode_jug_dmg_dealt (clamped 25..1000)
 */
int vg_Jug_DamageDealt(int take, int pct);

/**
 * @brief The Juggernaut's move speed: base * pct / 100.
 * @param pct vg_mode_jug_speed (clamped 50..250)
 */
int vg_Jug_SpeedScale(int base, int pct);

/**
 * @brief Points for time held: perSec * whole seconds in heldMs. The glue
 *        accumulates held milliseconds and keeps the remainder
 *        (heldMs % 1000) for the next tick, so no fraction is ever lost.
 */
int vg_Jug_ScoreForHeldMs(int heldMs, int perSec);

/** @brief 1 when a score reaches the win score (0 winScore = never: the clock decides). */
int vg_Jug_IsWin(int score, int winScore);

/**
 * @brief The map winner by score when the clock ends: the single highest
 *        score among playing slots (scores[i] >= 0). A tie for the top, or
 *        nobody playing, is a draw (-1).
 * @param scores per-slot score, < 0 = not playing
 */
int vg_Jug_WinnerByScore(const int *scores, int n);

/* ------------------------------------------------------------------ */
/* Configstring ("vgj")                                               */
/* ------------------------------------------------------------------ */

/*
 * The Juggernaut part of CS_VG_FUN (the shared "vgm" carries the phase,
 * the map clock and the winner). Six integers separated by blanks:
 *   "<jug> <jugScore> <winScore> <weapon> <leader> <leaderScore>"
 *   jug          slot of the current Juggernaut, -1 = none yet
 *   jugScore     the Juggernaut's current score
 *   winScore     the score that wins the map (0 = clock decides)
 *   weapon       VG_JUG_W_* the Juggernaut carries (HUD icon / text)
 *   leader       slot with the highest score, -1 = none
 *   leaderScore  that leader's score
 * The per-player score is already on the stock scoreboard (the glue puts
 * it in PERS_SCORE), so the configstring only carries the HUD banner:
 * who wears the crown, with what weapon, their score and the target, and
 * who is ahead. Only digits, '-' and blanks: nothing that could break the
 * info string.
 */
typedef struct
{
	int jug;           /* -1 = none                         */
	int jugScore;
	int winScore;      /* 0 = no score cap                  */
	int weapon;        /* VG_JUG_W_*                        */
	int leader;        /* -1 = none                         */
	int leaderScore;
} vg_jug_cs_t;

/** @brief Pack; returns strlen(out), 0 on a bad state or a too small buffer. */
int vg_Jug_PackCS(char *out, int size, const vg_jug_cs_t *s);

/** @brief Unpack, every field range-checked; garbage gives 0 and an empty state. */
int vg_Jug_UnpackCS(const char *in, vg_jug_cs_t *s);

#endif /* VANGUARD_GAME_BG_VG_JUGGERNAUT_H */
