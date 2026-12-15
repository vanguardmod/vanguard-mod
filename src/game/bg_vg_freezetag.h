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
 * bg_vg_freezetag.h — the SDK-free rules of the game mode Freeze Tag
 * (vg_mode freezetag) and the CONTRACT between the three parts of the
 * mode: the server glue (src/game/g_vg_mode_freezetag.c), the cgame
 * HUD / ice tint (src/cgame/cg_vg_freezetag.c) and the UI / docs.
 * Design and player view: docs/GAME_MODES.md, "Freeze Tag".
 *
 * The mode in one paragraph
 * -------------------------
 * Team rounds (Axis against Allies). A player whose health drops to 0,
 * for any reason, is not dead but FROZEN: his body lies where he fell
 * and he cannot tap out, bleed out or be gibbed. A team mate who stands
 * next to the body (vg_mode_ft_thawradius, line of sight) thaws him in
 * vg_mode_ft_thawtime; more thawers are faster (vg_mode_ft_thawstack,
 * up to vg_mode_ft_thawmax), and the bar decays when nobody is near
 * (vg_mode_ft_thawdecay). A medic's syringe boosts the bar
 * (vg_mode_ft_syringe 2, the owner's choice), and nobody stays frozen
 * longer than vg_mode_ft_autothaw. The frame a team has nobody
 * STANDING, the other team wins the round. In the last
 * vg_mode_ft_suddendeath seconds of the round clock nobody thaws any
 * more, so every round ends. Best of vg_mode_ft_rounds; a team with
 * vg_mode_ft_wins round wins ends the map early.
 *
 * Why "frozen" is ET's wounded state
 * ----------------------------------
 * A frozen player is ET's wounded player (health <= 0, PM_DEAD,
 * EF_DEAD) who is HELD DOWN: the framework hook holdDown keeps him out
 * of limbo (no tap-out, no g_forcerespawn, no bleed-out). The body, the
 * "dead" camera, the medic icons and Omni-bot's revive goal already
 * exist for that state, and a thaw is ET's own revive (ReviveEntity in
 * a quiet variant): the same netcode, the same get-up animation, the
 * same Bot_Event_Revived. A new "standing statue" state would need new
 * animation freezing, collision and bot support.
 *
 * Why it reuses Last Man Standing's round machine
 * -----------------------------------------------
 * "Team rounds without respawns, the team with nobody left loses" is
 * Last Man Standing's team variant (bg_vg_lms.h). Owner rule: reuse
 * shared code, do not copy it, exactly like One in the Chamber does.
 * The glue drives its OWN vg_lms_round_t with vg_LMS_Step (teams = 1,
 * no hurry-up) and feeds it only the STANDING players: frozen ones do
 * not count (LMS's vg_LMS_Counts would count a DOWNED player, so the
 * glue counts itself). This file holds only what Freeze Tag adds: the
 * settings table, the thaw maths, the syringe rule, the auto-thaw and
 * sudden-death timing, the win limit, the overkill clamp and the "vgf"
 * configstring.
 *
 * Name clash
 * ----------
 * ETLegacy already has an admin "freeze" (client->freezed, PM_FREEZE)
 * and the dev line has "bot freeze" (vg_bot_freeze). Freeze Tag uses the
 * prefix "ft" everywhere (vg_FT_*, vg_mode_ft_*, STAT_VG_FT, "VG_FT:"
 * log lines) and never touches client->freezed or PM_FREEZE, so code,
 * logs and admin docs never mix the three up.
 *
 * C90 and only <string.h>: qagame and cgame compile it, and
 * tests/freezetag/ builds it with -std=c90 -pedantic -Werror (32 and
 * 64 bit).
 *
 * Clean-room: generic playground-game rules in our own design and code;
 * no name, text, art, sound or code of any other game's or mod's
 * Freeze Tag was used.
 */

#ifndef VANGUARD_GAME_BG_VG_FREEZETAG_H
#define VANGUARD_GAME_BG_VG_FREEZETAG_H

/** The mode's vg_mode word. */
#define VG_FT_MODE_NAME      "freezetag"

/** The mode's display name, an untranslated msgid (EN + DE catalogue). */
#define VG_FT_DISPLAY_NAME   "Freeze Tag"

/** CS_VG_FUN key of the packed Freeze Tag state (vg_FT_PackCS). */
#define VG_FT_CS_KEY         "vgf"

/** Client slots (MAX_CLIENTS of the engine). */
#define VG_FT_MAX_SLOTS      64

/* Teams, the numbers the rest of the fun code uses. */
#define VG_FT_TEAM_AXIS      1
#define VG_FT_TEAM_ALLIES    2

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/* The numeric settings, in the order of the table in bg_vg_freezetag.c.
 * Every number of the mode is a cvar (owner rule: "max configurable"),
 * clamped here so a typo can never break a round. All are registered
 * with vg_Fun_RegisterCvar (CVAR_ARCHIVE, cup lock) and are map-settable
 * (.vgfun whitelist, g_vg_funmap_core.c). The phase-2 / phase-3 cvars of
 * the concept (_rolling, _freetime, _objective, _beam*, _shatter*,
 * _reveal) are NOT registered: a cvar appears when its feature lands,
 * so no admin sets a switch that does nothing.
 * Appending a new setting: add it at the END (before
 * VG_FT_NUM_SETTINGS), so every older index stays. */
typedef enum
{
	/* Rounds and map. */
	VG_FT_ROUNDS = 0,     /* rounds per map, 0 = until the timelimit / win limit      */
	VG_FT_WINS,           /* round wins that end the map early, 0 = off                */
	VG_FT_ROUNDTIME,      /* round clock in seconds, 0 = no clock                      */
	VG_FT_SUDDENDEATH,    /* last N s of the round clock without thawing, 0 = off      */
	VG_FT_TIMEWIN,        /* clock end: 1 = more standing players wins, 0 = draw       */
	VG_FT_PREPTIME,       /* countdown before each round, seconds (no damage)          */
	VG_FT_ENDTIME,        /* winner banner after each round, seconds                   */
	VG_FT_MINPLAYERS,     /* players on Axis/Allies needed (and >= 1 per team)         */
	VG_FT_MAPTIME,        /* map clock while the mode runs (-1 map, 0 off, N min)      */
	/* Thawing. */
	VG_FT_THAWTIME,       /* ms one team mate needs to thaw a body                     */
	VG_FT_THAWRADIUS,     /* units around the body (horizontal and vertical)           */
	VG_FT_THAWSIGHT,      /* 1 = the thawer needs a line of sight to the body          */
	VG_FT_THAWSTACK,      /* % extra speed per additional thawer, 0 = no stacking      */
	VG_FT_THAWMAX,        /* most thawers that count at once                           */
	VG_FT_THAWDECAY,      /* % of a full bar lost per second while nobody thaws        */
	VG_FT_AUTOTHAW,       /* seconds after which a body thaws by itself, 0 = never     */
	VG_FT_THAWHEALTH,     /* health after a thaw, % of max health                      */
	VG_FT_THAWPROTECT,    /* seconds of protection after a thaw (ends on fire), 0 off  */
	VG_FT_THAWSPOT,       /* 0 = stand up at the body, 1 = respawn at the team spawn   */
	VG_FT_SYRINGE,        /* medic syringe: 0 nothing, 1 instant thaw, 2 boost         */
	VG_FT_SYRINGEBOOST,   /* % of a full bar one jab adds (syringe 2)                  */
	/* Frozen players. */
	VG_FT_HAZARD,         /* body in a death zone / solid / water / a pit, or hit by a
	                       * mover: 0 = moved to the team spawn frozen, 1 = thawed there
	                       * (glue: vg_FT_BodyInHazard; no thaw while it is pending)   */
	VG_FT_HAZARDDELAY,    /* seconds before the hazard rule applies                    */
	VG_FT_FROZENVIEW,     /* 0 body view, 1 + orbit, 2 + follow mates (phase 2; = 1)   */
	VG_FT_LATEJOIN,       /* 0 = wait for the next round, 1 = join frozen at the spawn */
	/* Combat, loadout, XP, look. */
	VG_FT_MINES,          /* 1 = engineers keep their landmines                        */
	VG_FT_AIRSTRIKES,     /* 1 = air strikes and artillery are allowed                 */
	VG_FT_TEAMDAMAGE,     /* -1 = g_friendlyFire, 0 = never, 1 = always                */
	VG_FT_CLEANUP,        /* 1 = remove mines/dynamite/satchels/smoke/strikes at PREP  */
	VG_FT_XP_THAW,        /* battle-sense XP per thawer when a thaw completes          */
	VG_FT_XP_WIN,         /* battle-sense XP for each member of the winning team       */
	VG_FT_XP_SURVIVE,     /* extra XP for each winner still standing at the end        */
	VG_FT_TINT,           /* 1 = frozen players get the ice look (cgame)               */
	VG_FT_MARKERS,        /* 1 = every class sees frozen team mates, not only medics   */
	VG_FT_NUM_SETTINGS
} vg_ft_setting_t;

/** The loadout cvar (a word, registered next to the table). */
#define VG_FT_CVAR_WEAPON    "vg_mode_ft_weapon"
/** Default: the normal class loadout (a running weapon war included). */
#define VG_FT_DEF_WEAPON     "class"

typedef struct
{
	const char *cvar;
	const char *def;
	int        min;
	int        max;
} vg_ft_setting_def_t;

/** @brief Row i of the settings table, NULL out of range. */
const vg_ft_setting_def_t *vg_FT_Setting(int i);

/** @brief Clamp a raw value of setting i into its range (0 for a bad i). */
int vg_FT_Clamp(int i, int value);

/* vg_mode_ft_syringe values (owner decision 2026-12-13: 2 = boost). */
#define VG_FT_SYRINGE_OFF      0   /* the jab does nothing on a frozen mate  */
#define VG_FT_SYRINGE_INSTANT  1   /* the jab thaws at once (stock revive)   */
#define VG_FT_SYRINGE_BOOST    2   /* the jab adds vg_mode_ft_syringeboost % */

/* ------------------------------------------------------------------ */
/* Player states                                                      */
/* ------------------------------------------------------------------ */

/* The state of one client slot while the mode runs (the glue keeps one
 * per slot; the HUD gets them through the "vgf" slot string). */
#define VG_FT_ST_NONE     0   /* not in this round (spectator, joined late)    */
#define VG_FT_ST_ALIVE    1   /* standing: counts for his team                 */
#define VG_FT_ST_FROZEN   2   /* held down, can be thawed, does NOT count      */
#define VG_FT_ST_OUT      3   /* left the round (disconnect, spectator move)   */

/* The characters of the states in the "vgf" slot string. */
#define VG_FT_CH_NONE     '-'
#define VG_FT_CH_ALIVE    'a'
#define VG_FT_CH_FROZEN   'f'
#define VG_FT_CH_OUT      'o'

/** @brief The slot-string character of a VG_FT_ST_* state ('-' for a bad value). */
char vg_FT_StateChar(int st);

/** @brief The VG_FT_ST_* state of a slot-string character, -1 for a bad character. */
int vg_FT_CharState(int c);

/* How a body was thawed (log word "how=", stats). */
#define VG_FT_HOW_TEAM      0   /* team mates stood next to it            */
#define VG_FT_HOW_SYRINGE   1   /* a medic's jab completed or forced it   */
#define VG_FT_HOW_AUTO      2   /* vg_mode_ft_autothaw ran out            */
#define VG_FT_HOW_HAZARD    3   /* vg_mode_ft_hazard 1 (thawed at spawn)  */
#define VG_FT_HOW_ADMIN     4   /* dev-only rcon helper (vgft thaw)       */

/** @brief The log word of a VG_FT_HOW_* value ("team", "syringe", ...). */
const char *vg_FT_HowWord(int how);

/* ------------------------------------------------------------------ */
/* Thaw maths (concept 2.5)                                           */
/* ------------------------------------------------------------------ */

/*
 * The thaw progress p of a body is an integer in "centi-milliseconds":
 * a full bar is FULL = thawtime * 100, and one thawer adds 100 per ms,
 * so one thawer fills it in exactly thawtime ms. Integer maths on
 * purpose (no float drift between server frame rates, and the unit
 * test can pin exact values). Every intermediate stays below 2^31 with
 * the clamped ranges (C90 int, no 64-bit type needed):
 *   dt * factor              <= 250 * (100 + 7 * 200)   = 375 000
 *   FULL                     <= 30 000 * 100             = 3 000 000
 *   dt * decay * thawtime/100 <= 250 * 500 * 300         = 37 500 000
 *   p + thawtime * boost      <= 3 000 000 + 30 000 * 100 = 6 000 000
 */

/** Longest frame step the maths accepts (a server hitch must not jump the bar). */
#define VG_FT_MAX_DT        250

/** Shown progress is per mille: 0..VG_FT_SHOWN_FULL. */
#define VG_FT_SHOWN_FULL    1000

/** @brief A full bar for this thaw time (thawtime clamped to its range, * 100). */
int vg_FT_Full(int thawtime);

/**
 * @brief The speed factor in percent for n thawers: 0 for n <= 0, else
 *        100 + (min(n, thawmax) - 1) * stack. One thawer = 100.
 */
int vg_FT_ThawFactor(int n, int stack, int thawmax);

/**
 * @brief One frame of a body's thaw progress:
 *          n > 0: p += dt * factor (vg_FT_ThawFactor)
 *          n = 0: p -= decay % of a full bar per second
 *        dt is clamped to 0..VG_FT_MAX_DT, the result to 0..FULL (also
 *        when thawtime changed mid-round and p is above the new FULL).
 *        The caller skips this in sudden death (p stays as it is).
 * @param p        progress before the frame (centi-ms)
 * @param dtMs     ms since the last frame
 * @param n        thawers in range this frame (any count; capped here)
 * @param thawtime vg_mode_ft_thawtime (ms)
 * @param stack    vg_mode_ft_thawstack (%)
 * @param thawmax  vg_mode_ft_thawmax
 * @param decay    vg_mode_ft_thawdecay (% of a full bar per second)
 * @return the new progress, 0..vg_FT_Full(thawtime)
 */
int vg_FT_ThawStep(int p, int dtMs, int n, int thawtime, int stack, int thawmax, int decay);

/** @brief 1 when p is a full bar for this thaw time (the body thaws). */
int vg_FT_ThawDone(int p, int thawtime);

/** @brief The progress shown on the HUD, per mille 0..1000. */
int vg_FT_ThawShown(int p, int thawtime);

/* Results of vg_FT_Syringe. */
#define VG_FT_SYR_REFUSE   0   /* no effect: the stock "invalid target" path (refunded) */
#define VG_FT_SYR_THAW     1   /* thaw the body now (how = syringe)                      */
#define VG_FT_SYR_BOOST    2   /* progress raised, the body stays frozen                 */

/**
 * @brief A medic's syringe jab on a frozen team mate:
 *          syringe 0, or sudden death: REFUSE (p unchanged);
 *          syringe 1: THAW;
 *          syringe 2: *p += boost % of a full bar; THAW when that
 *                     completes the bar (*p = FULL), else BOOST.
 * @param p        in/out: the body's progress (centi-ms)
 */
int vg_FT_Syringe(int syringe, int sudden, int *p, int thawtime, int boost);

/* ------------------------------------------------------------------ */
/* Timing: sudden death, auto-thaw, hazard                            */
/* ------------------------------------------------------------------ */

/**
 * @brief The level time sudden death starts in a round that began at
 *        roundStart: roundStart + (roundtime - suddendeath) seconds.
 *        0 = never (no round clock, or suddendeath 0); suddendeath >=
 *        roundtime = from the start of the round. Never returns 0 for
 *        a real start (at least 1), so 0 always means "none".
 */
int vg_FT_SuddenDeathAt(int roundStart, int roundtimeS, int suddendeathS);

/** @brief 1 while sudden death runs (sdAt from vg_FT_SuddenDeathAt, 0 = never). */
int vg_FT_InSuddenDeath(int sdAt, int now);

/**
 * @brief Is a body frozen since frozenAt due for the auto-thaw? Never
 *        with autothaw 0, never in sudden death; else exactly when
 *        autothaw seconds have passed.
 */
int vg_FT_AutoThawDue(int frozenAt, int now, int autothawS, int sudden);

/**
 * @brief Whole seconds until the auto-thaw (rounded up, for the HUD's
 *        "thaws by itself in 0:42"); 0 = none coming (autothaw 0 or
 *        sudden death). At least 1 while it is still in the future.
 */
int vg_FT_AutoThawLeft(int frozenAt, int now, int autothawS, int sudden);

/**
 * @brief Is the hazard rule due for a body found in a hazard (death
 *        zone, solid, water, a pit, a mover) at hazardAt (0 = none)?
 *        Exactly when delay seconds passed.
 */
int vg_FT_HazardDue(int hazardAt, int now, int delayS);

/* ------------------------------------------------------------------ */
/* Round and map decisions                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief The winner when the round clock (or the map's timelimit) ends
 *        a running round, as a VG_LMS_WIN_* value (bg_vg_lms.h):
 *        timewin 1: the team with more STANDING players (equal = DRAW);
 *        timewin 0: always DRAW.
 */
int vg_FT_TimeWinner(int timewin, int axisStanding, int alliesStanding);

/** @brief 1 when a team reached the win limit (wins > 0). */
int vg_FT_WinsReached(int wins, int axisWins, int alliesWins);

/**
 * @brief The maxRounds to feed into vg_LMS_Step: the round limit, but
 *        the current round as soon as a team reached the win limit, so
 *        the machine emits MAPEND after this round's banner. rounds 0
 *        and no win reached = 0 (until the timelimit).
 */
int vg_FT_MaxRounds(int rounds, int wins, int axisWins, int alliesWins, int round);

/** Stock G_Damage gibs a player hit for more than this at once,
 *  whatever his health (g_combat.c, "take > 190"). */
#define VG_FT_STOCK_GIB_TAKE 190

/**
 * @brief The overkill clamp (concept 2.2 "Every death is a freeze"):
 *        stock ET gibs a player at once when a hit takes his health to
 *        gibHealth (GIB_HEALTH, -175) or below, or when one hit deals
 *        more than VG_FT_STOCK_GIB_TAKE (a direct panzer hit, dynamite,
 *        artillery): no body, straight to limbo, never thawable. While
 *        the mode runs the glue clamps such a hit on a standing
 *        player to exactly his health (health ends at 0: a body,
 *        frozen), never more than VG_FT_STOCK_GIB_TAKE. A hit that
 *        leaves health above gibHealth and is not above 190 keeps its
 *        stock value (the stock "a little below 0"). Corner case: a
 *        player with more than 190 health survives a huge hit with the
 *        rest instead of being gibbed.
 * @param health the target's health before the hit (> 0 while standing)
 * @param take   the damage the stock rules computed
 * @return the damage to apply
 */
int vg_FT_ClampLethal(int health, int take, int gibHealth);

/* ------------------------------------------------------------------ */
/* playerState contract (bg_public.h)                                 */
/* ------------------------------------------------------------------ */

/*
 * The per-frame values the HUD needs travel in the playerState, not in
 * the configstring: progress changes every frame, and a configstring
 * change is a reliable command to every client. stats[] slots travel
 * as signed 16-bit; a spectator following a player and a demo get them
 * with the copied playerState. The server sets them every frame while
 * the mode runs and clears them (0) everywhere else.
 *
 *   stats[STAT_PS_FLAGS] & STAT_VG_FT_FROZEN (0x8)
 *       set while this player is FROZEN (the one reliable "I am frozen"
 *       bit: a fresh body has 0 % progress, so STAT_VG_FT alone cannot
 *       tell). 0x1/0x2 are the lean bits, 0x4 the poison bit; 0x8 was
 *       free (checked: no other STAT_PS_FLAGS writer in game, cgame,
 *       ui or tvgame). Pmove clears only the lean bits, and
 *       BG_PlayerStateToEntityState masks everything but the lean bits
 *       out of entityState.constantLight, so the bit never leaks to
 *       other clients' entities.
 *
 *   stats[STAT_VG_FT] (slot 13)
 *       frozen player:  0..1000  own thaw progress, per mille
 *       thawer:        -1000..0  minus the progress of the body he thaws
 *                                (several bodies: the one closest to
 *                                done)
 *       else:           0
 *
 *   stats[STAT_VG_FT_AUX] (slot 14)
 *       frozen player:  whole seconds until the auto-thaw ("thaws by
 *                       itself in 0:42"), 0 = none coming (autothaw 0,
 *                       sudden death)
 *       thawer:         client slot + 1 of the body he thaws (> 0 marks
 *                       a thawer, also at 0 % progress; cgame prints
 *                       the name)
 *       else:           0
 *
 * Use the helpers below on both sides so the encoding lives in one
 * place.
 */

/** @brief STAT_VG_FT for a frozen player: the shown progress, clamped 0..1000. */
int vg_FT_StatFrozen(int shown);

/** @brief STAT_VG_FT for a thawer: minus the shown progress, -1000..0. */
int vg_FT_StatThawer(int shown);

/** @brief STAT_VG_FT_AUX for a thawer: target slot + 1 (0 for a bad slot). */
int vg_FT_AuxThawTarget(int slot);

/** @brief The target slot from STAT_VG_FT_AUX of a thawer, -1 = none. */
int vg_FT_AuxTargetSlot(int aux);

/* ------------------------------------------------------------------ */
/* Configstring ("vgf")                                               */
/* ------------------------------------------------------------------ */

/* Why the last round ended (VG_FT_R_* = the VG_LMS_R_* numbers, so the
 * glue passes the round machine's reason straight through). */
#define VG_FT_R_NONE      0   /* no round ended yet                         */
#define VG_FT_R_FROZEN    1   /* a team had nobody standing: "all X frozen"  */
#define VG_FT_R_WIPED     2   /* both teams in the same frame: a draw        */
#define VG_FT_R_TIME      3   /* the round clock ran out                     */
#define VG_FT_R_MAPTIME   4   /* the map's timelimit hit                     */
#define VG_FT_R_ABORT     5   /* too few players / !mode restart             */

/** @brief The log word of a VG_FT_R_* reason ("frozen", "wiped", "time", ...). */
const char *vg_FT_ReasonWord(int reason);

/* vg_ft_cs_t.flags bits: the server settings the HUD has to know
 * (cgame has no other way to read the server's cvars). */
#define VG_FT_CSF_SYRINGE_MASK   3    /* bits 0-1: vg_mode_ft_syringe (0..2)            */
#define VG_FT_CSF_MARKERS        4    /* vg_mode_ft_markers 1                           */
#define VG_FT_CSF_TINT           8    /* vg_mode_ft_tint 1                              */
#define VG_FT_CSF_VIEW_SHIFT     4    /* bits 4-5: vg_mode_ft_frozenview (0..2)         */
#define VG_FT_CSF_VIEW_MASK      48
#define VG_FT_CSF_AUTOTHAW       64   /* vg_mode_ft_autothaw > 0                        */
#define VG_FT_CSF_SUDDEN         128  /* sudden death runs NOW in this round            */
#define VG_FT_CSF_ALL            255

/** @brief The syringe mode (0..2) from a flags value. */
#define VG_FT_CSF_SYRINGE(f)     ((f) & VG_FT_CSF_SYRINGE_MASK)
/** @brief The frozen-view setting (0..2) from a flags value. */
#define VG_FT_CSF_VIEW(f)        (((f) & VG_FT_CSF_VIEW_MASK) >> VG_FT_CSF_VIEW_SHIFT)

/**
 * The Freeze Tag part of CS_VG_FUN, present only while the mode runs
 * (the shared "vgm" carries the phase, the round, the round clock, the
 * winner and the round wins). Seven integers and one per-slot string,
 * separated by blanks:
 *   "<axisSt> <axisTot> <alliesSt> <alliesTot> <sdAt> <flags> <reason> <slots>"
 *   axisSt     Axis players STANDING (0..64)
 *   axisTot    Axis players in the round, standing + frozen (0..64)
 *   alliesSt   Allies players standing (0..64)
 *   alliesTot  Allies players in the round (0..64)
 *   sdAt       level time (ms, the clock of cg.time / vgm's phaseEnd)
 *              sudden death starts in this round, 0 = none
 *   flags      VG_FT_CSF_* bits
 *   reason     VG_FT_R_* of the last round end (banner sub-line:
 *              "all Allies frozen" for R_FROZEN)
 *   slots      one character per client slot 0..n-1 (n = highest slot
 *              in the round + 1, at least 1): '-' not in the round,
 *              'a' alive, 'f' frozen, 'o' out (VG_FT_CH_*)
 * Example: "3 6 0 5 251000 83 1 aaf-ffa--fff-af"
 * Rebuilt only on events (freeze, thaw, join, leave, phase, sudden
 * death), never per frame. Longest value with 64 slots: 4 * 2 + 10 + 3
 * + 1 + 64 + 7 blanks = 93 characters (+ 5 for "\vgf\"). Only digits,
 * letters, '-' and blanks: nothing that could break the info string.
 */
typedef struct
{
	int axisStanding;
	int axisTotal;
	int alliesStanding;
	int alliesTotal;
	int suddenDeathAt;               /* level time, 0 = none            */
	int flags;                       /* VG_FT_CSF_*                     */
	int reason;                      /* VG_FT_R_*                       */
	int n;                           /* slots in st (0 = none)          */
	int st[VG_FT_MAX_SLOTS];         /* VG_FT_ST_* per slot             */
} vg_ft_cs_t;

/** @brief Pack; returns strlen(out), 0 on a bad state or a too small buffer. */
int vg_FT_PackCS(char *out, int size, const vg_ft_cs_t *s);

/** @brief Unpack, every field range-checked; garbage gives 0 and an all-zero state. */
int vg_FT_UnpackCS(const char *in, vg_ft_cs_t *s);

/** @brief The VG_FT_ST_* state of a slot from an unpacked state (NONE out of range). */
int vg_FT_CSState(const vg_ft_cs_t *s, int slot);

/* ------------------------------------------------------------------ */
/* games.log lines (contract for the stats shipper and the rig tests) */
/* ------------------------------------------------------------------ */

/*
 * Prefix "VG_FT: ", one event per line, key=value words, times "t=" in
 * whole seconds since the round started (PLAY), client = slot number.
 *   VG_FT: begin thawtime=3000 radius=100 stack=50 decay=33 autothaw=90 syringe=2 roundtime=300 suddendeath=60 rounds=9 wins=5
 *   VG_FT: round=1 start axis=6 allies=6
 *   VG_FT: round=1 freeze victim=5 attacker=3 mod=8 t=26        (attacker -1 = world / self)
 *   VG_FT: round=1 thaw client=5 how=team|syringe|auto|hazard|admin by=2,7 frozenms=14020 t=40   (by=- when nobody)
 *   VG_FT: round=1 hazard client=5 action=move|thaw t=31
 *   VG_FT: round=1 suddendeath t=240
 *   VG_FT: round=1 lastone client=4 team=axis|allies t=251
 *   VG_FT: round=1 left client=7
 *   VG_FT: round=1 end winner=axis|allies|draw|none reason=frozen|wiped|time|maptime|abort axisleft=3 alliesleft=0 duration=94 axiswins=1 allieswins=0
 *   VG_FT: round=1 score client=2 freezes=3 thaws=2 frozen=1 xp=16
 *   VG_FT: round=2 cleanup removed=4      (countdown of round 2, _cleanup 1, only when something was removed)
 *   VG_FT: wins=5 reached, map ends
 *   VG_FT: rounds=9 reached, map ends     (the round limit instead of the win limit)
 *   VG_FT: stop rounds=7 axiswins=5 allieswins=2 draws=0
 * and the framework's per-map line with the mode's statsFields:
 *   VG_Mode: mode=freezetag rounds=7 axiswins=5 allieswins=2 winner=axis freezes=88 thaws=41 autothaws=6 syringethaws=9 draws=0
 */

#endif /* VANGUARD_GAME_BG_VG_FREEZETAG_H */
