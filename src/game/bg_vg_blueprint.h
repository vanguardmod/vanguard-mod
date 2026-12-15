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
 * bg_vg_blueprint.h — the SDK-free rules of the game mode Blueprint
 * (vg_mode blueprint) and the CONTRACT between the parts of the mode:
 * the server glue (src/game/g_vg_mode_blueprint.c), the cgame HUD
 * (src/cgame/cg_vg_blueprint.c), the Omni-bot goals and the UI / docs.
 * Design and player view: docs/GAME_MODES.md, "Blueprint".
 *
 * The mode in one paragraph
 * -------------------------
 * Team race (Axis against Allies). A contested FOUNDRY in the middle of
 * the map produces salvage for the team that owns it. Players carry the
 * salvage on foot to their own BUILD SITE; engineers spend it with the
 * pliers to build the stages of a structure (default Frame, Walls,
 * Power coupling, Antenna), then arm the POWER-ON. A power-up that
 * survives a defended countdown (vg_mode_bp_powertime, 30 s) wins the
 * race at once. An enemy satchel or dynamite that explodes in a site
 * knocks it back exactly one level (then a shield protects it). When
 * the race clock runs out: more completed stages wins, then more salvage
 * in the bank, then the longer Foundry hold time.
 *
 * Why the rules live here
 * -----------------------
 * Everything that is pure arithmetic or text (settings table, costs and
 * build times, the Foundry meter and production, the build progress and
 * the engineer charge share, the sabotage effect, the tiebreak, the
 * layout file format, the configstring and the scoreboard command) is in
 * bg_vg_blueprint.c: qagame and cgame compile the same file, so both
 * sides agree on every number, and tests/blueprint/ pins it with
 * -std=c90 -pedantic -Werror at 32 and 64 bit (the Freeze Tag /
 * Juggernaut precedent: "contract header + rules core + unit test").
 * The glue only measures the world (who stands where, who holds the
 * pliers) and applies the results.
 *
 * Why integer maths
 * -----------------
 * Progress, meters and timers are C90 ints in "ms * percent" or plain
 * ms: no float drift between server frame rates (20 / 40 Hz give the
 * same result), and the unit test can pin exact values. Every
 * intermediate stays below 2^31 at the worst case of the clamped cvar
 * ranges; the bounds are listed at each function and tested.
 *
 * Map data: the layout file
 * -------------------------
 * The Foundry, the two build sites, the team bases (spawn pools), extra
 * spawn points and the victory cameras of a map come from a text file
 * blueprint/<map>.vgbp (format "vgbp 1", see "Layout" below), written by
 * the admin tool /vg_bp_place and shipped for the MVP maps in the mod
 * pk3. Without a valid layout the mode does not race (NOSITES).
 *
 * Name clash check: prefix "bp" everywhere (vg_BP_*, VG_BP_*,
 * vg_mode_bp_*, "VG_BP:" log lines, /vg_bp_place, /vg_bp_drop). Nothing
 * else in the code base uses it.
 *
 * C90 and only <string.h>: qagame and cgame compile it, and
 * tests/blueprint/ builds it with -std=c90 -pedantic -Werror (32 and
 * 64 bit).
 *
 * Clean-room: construction as a win condition and capture-and-carry are
 * generic genre mechanics; rules, names, texts and code are our own. The
 * visuals reference stock W:ET pak0 models (never edited or copied).
 */

#ifndef VANGUARD_GAME_BG_VG_BLUEPRINT_H
#define VANGUARD_GAME_BG_VG_BLUEPRINT_H

/** The mode's vg_mode word. */
#define VG_BP_MODE_NAME      "blueprint"

/** The mode's display name, an untranslated msgid (EN + DE catalogue). */
#define VG_BP_DISPLAY_NAME   "Blueprint"

/** games.log prefix of every line of the mode (with the blank). */
#define VG_BP_LOG_PREFIX     "VG_BP: "

/** Key of the packed state in the CS_VG_MODE info string (vg_BP_PackCS). */
#define VG_BP_CS_KEY         "vgb"

/** Server command: scoreboard companion (vg_BP_BuildScoreCmd), next to
 *  every score update, the dog-tag "vgdt" pattern. */
#define VG_BP_SCORE_CMD      "vgbps"

/** Server command: one game event for the event feed (cg_vgBpHud bit
 *  16) and the command-map alerts, integers only:
 *    vgbe <ev> <team> <slot> <a> <b> <c>
 *  ev = VG_BP_EV_*, the meaning of the other five per event below
 *  (unused ones are 0, slot -1 = nobody). The cgame formats the EN/DE
 *  line itself (its catalogue, the stage-name msgids of this header).
 *  Why not "cpm" text: a player who switched the feed off (bit 16)
 *  really gets no feed lines, and the cgame can raise the command-map
 *  alert from the same event. Centre prints that speak to one player or
 *  need no filter (PREP, START, mode on, no sites, power-up warning,
 *  dropped / saved / carry full / timeout) stay stock "cp" with vg_Tr. */
#define VG_BP_EVENT_CMD      "vgbe"

/* Events of "vgbe" (team = VG_BP_TEAM_*, slot = client or -1). */
#define VG_BP_EV_CAPTURE     1   /* team captured the Foundry; a = capturers present       */
#define VG_BP_EV_NEUTRAL     2   /* the Foundry became neutral; team = the old owner        */
#define VG_BP_EV_DELIVER     3   /* slot of team delivered a = n salvage (>= 1, one event per
                                  * delivery), b = the new bank                              */
#define VG_BP_EV_STAGE       4   /* team completed a stage: a = name index (VG_BP_NAME_*),
                                  * b = the new level, c = S                                */
#define VG_BP_EV_SABOTAGE    5   /* team = the VICTIM site's team, slot = saboteur,
                                  * a = name index of the lost stage (-1 = only work lost),
                                  * b = the new level, c = VG_BP_TOOL_*                      */
#define VG_BP_EV_REFUSED     6   /* sabotage refused by the shield: team = site, slot, c = tool */
#define VG_BP_EV_DYNAMITE    7   /* enemy dynamite armed in team's site: slot = planter     */
#define VG_BP_EV_DEFUSED     8   /* dynamite defused in team's site: slot = defuser         */
#define VG_BP_EV_POWERUP     9   /* team armed the power-on: slot = engineer, a = countdown s */
#define VG_BP_EV_ABORT       10  /* team's power-up was aborted by a sabotage: slot = saboteur,
                                  * c = VG_BP_TOOL_*                                         */
#define VG_BP_EV_SUPPLIED    11  /* slot (field op) of team supplied the site: a = boost %,
                                  * b = supply seconds left                                  */
#define VG_BP_EV_CATCHUP     12  /* team's Foundry runs a catch-up bonus: a = bonus %       */
#define VG_BP_EV_STEAL       13  /* slot of team took b salvage from a pile of the enemy    */
#define VG_BP_EV_CATCHDROP   14  /* catch-up salvage (_killdropmode 2): slot of team killed
                                  * victim b of the LEADING team, whose body dropped a
                                  * salvage; only the two players get a feed line           */
#define VG_BP_EV_COUNT       15

/** Marker of the weapon-stats tail ("ws"/"wws"/"gstats", the dog-tag
 *  pattern): " vgbp <builtMille> <hauled> <sabotages>" only while the
 *  mode is selected; the stock parser ignores anything after its last
 *  field. */
#define VG_BP_WS_TAIL        "vgbp"

/** Directory and extension of the layout files (blueprint/<map>.vgbp),
 *  looked up in fs_homepath first, then in the pk3s (like .vgtj). */
#define VG_BP_LAYOUT_DIR     "blueprint"
#define VG_BP_LAYOUT_EXT     ".vgbp"

/** Client slots (MAX_CLIENTS of the engine). */
#define VG_BP_MAX_SLOTS      64

/* Teams, the numbers the rest of the fun code uses. */
#define VG_BP_TEAM_NONE      0
#define VG_BP_TEAM_AXIS      1
#define VG_BP_TEAM_ALLIES    2

/* "Sides": array index of a team's site / bank / hold time everywhere
 * (0 = Axis, 1 = Allies), so per-team arrays have two entries. */
#define VG_BP_SIDE_AXIS      0
#define VG_BP_SIDE_ALLIES    1

/** @brief VG_BP_SIDE_* of a team (1 / 2), -1 for anything else. */
int vg_BP_TeamSide(int team);

/** @brief VG_BP_TEAM_* of a side, VG_BP_TEAM_NONE for a bad side. */
int vg_BP_SideTeam(int side);

/** @brief The other team (Axis <-> Allies), NONE for anything else. */
int vg_BP_OtherTeam(int team);

/** @brief The log word of a team: "axis", "allies", "none". */
const char *vg_BP_TeamWord(int team);

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

/* The numeric settings, in the order of the cvar table of the concept
 * (docs/GAME_MODES.md "Blueprint" lists them). Every number of the
 * mode is a cvar (owner rule: "max configurable"), clamped here so a
 * typo can never break a race. All are registered with
 * vg_Fun_RegisterCvar (CVAR_ARCHIVE, cup lock) and are map-settable
 * (.vgfun whitelist, g_vg_funmap_core.c).
 * The phase-2 cvars of the concept (vg_mode_bp_stopwatch, _swtime,
 * _solid) are NOT registered: a cvar appears when its feature lands, so
 * no admin sets a switch that does nothing. The core keeps the shape
 * they need (a site per side, the power-up start time, the tiebreak on
 * levels) so the stopwatch variant appends without changing this table.
 * Appending a new setting: add it at the END (before
 * VG_BP_NUM_SETTINGS), so every older index stays. */
typedef enum
{
	/* Race and map. */
	VG_BP_ROUNDS = 0,       /* races per map, 0 = until the map clock                   */
	VG_BP_WINS,             /* race wins that end the map early, 0 = off                */
	VG_BP_ROUNDTIME,        /* race clock in seconds (the tiebreak decides at the end)  */
	VG_BP_OVERTIME,         /* 1 = a running power-up may finish after the clock        */
	VG_BP_PREPTIME,         /* countdown before each race, seconds (no damage)          */
	VG_BP_ENDTIME,          /* winner banner / victory camera after each race, seconds  */
	VG_BP_MINPLAYERS,       /* players on Axis/Allies needed (and >= 1 per team)        */
	VG_BP_MAPTIME,          /* map clock while the mode runs (-1 map, 0 off, N min)     */
	VG_BP_NOSITES,          /* map without a layout: 1 = normal game, 0 = wait          */
	VG_BP_RESPAWN,          /* s after going down: -1 = map waves, 0 = at once, N       */
	VG_BP_SPAWNS,           /* 1 = everybody spawns at the team base (spawn pool)       */
	VG_BP_SPAWNRADIUS,      /* stock spawn points within this of the base = the pool    */
	/* Stages and building. */
	VG_BP_STAGES,           /* stages per structure, the last one is the power-on       */
	VG_BP_COST,             /* salvage for the first stage                              */
	VG_BP_COSTSTEP,         /* extra salvage per further stage                          */
	VG_BP_BUILDTIME,        /* s one engineer needs for the first stage                 */
	VG_BP_BUILDSTEP,        /* extra s per further stage                                */
	VG_BP_BUILDSTACK,       /* % extra speed per additional engineer                    */
	VG_BP_BUILDMAX,         /* most engineers that count at once                        */
	VG_BP_CHARGECOST,       /* % of a full charge bar one stage costs (split)           */
	VG_BP_BUILDDECAY,       /* % of a stage lost per second while nobody builds         */
	VG_BP_POWERBUILD,       /* s to arm the power-on                                    */
	VG_BP_POWERTIME,        /* s of the power-up countdown, 0 = arming wins at once     */
	VG_BP_POWERCOST,        /* salvage for the power-on                                 */
	/* Sabotage. */
	VG_BP_SATCHEL,          /* 1 = an enemy satchel exploding in a site sabotages it    */
	VG_BP_DYNAMITE,         /* 1 = enemy dynamite exploding in a site sabotages it      */
	VG_BP_KNOCKDOWN,        /* levels one sabotage takes away                           */
	VG_BP_SABOTAGECD,       /* s of shield after a sabotage                             */
	VG_BP_SABOTAGEFLOOR,    /* levels that can never be sabotaged                       */
	VG_BP_SABOTAGEMARGIN,   /* units around a site in which an explosion still counts   */
	/* Foundry and salvage. */
	VG_BP_TICK,             /* s per salvage while the Foundry is owned                 */
	VG_BP_STOCKMAX,         /* most salvage waiting at the Foundry                      */
	VG_BP_CAPTURETIME,      /* s to capture a neutral Foundry (2x to flip)              */
	VG_BP_CAPTUREDECAY,     /* % of a full swing per s the meter drifts back            */
	VG_BP_CONTESTPAUSE,     /* 1 = no production while an enemy of the owner is inside  */
	VG_BP_CARRY,            /* most salvage one player carries                          */
	VG_BP_PICKUPMS,         /* ms between two salvage taken from the Foundry            */
	VG_BP_KILLDROP,         /* salvage an enemy kill drops at the body, 0 = off         */
	VG_BP_KILLDROPPROT,     /* no kill drop from a victim alive less than this (s)      */
	VG_BP_DROPLIFE,         /* s a salvage pile lives                                   */
	VG_BP_DROPMAX,          /* most piles on the map (the oldest goes first)            */
	VG_BP_CARRYTIMEOUT,     /* s of carrying without delivery before a drop, 0 = never  */
	VG_BP_CARRYSPEED,       /* % move speed of a carrier                                */
	VG_BP_CATCHUP,          /* % extra Foundry speed per stage the owner is behind      */
	VG_BP_CATCHUPMAX,       /* % cap of the catch-up bonus                              */
	VG_BP_SUPPLYBOOST,      /* % extra build speed while a site is supplied             */
	VG_BP_SUPPLYTIME,       /* s of supply one absorbed ammo pack adds, 0 = off         */
	VG_BP_SUPPLYCAP,        /* most s of supply a site can hold                         */
	/* Zones (defaults for placement). */
	VG_BP_SITERADIUS,       /* radius of a placed build site                            */
	VG_BP_FOUNDRYRADIUS,    /* radius of a placed Foundry                               */
	VG_BP_ZONEHEIGHT,       /* height of the site and Foundry zones above their floor   */
	/* Loadout, XP, look (vg_mode_bp_weapon is a word, see below). */
	VG_BP_MINES,            /* 1 = engineers keep their landmines                       */
	VG_BP_AIRSTRIKES,       /* 1 = air strikes and artillery are allowed                */
	VG_BP_CLEANUP,          /* 1 = remove mines/explosives/smoke/strikes at each PREP   */
	VG_BP_XP_BUILD,         /* XP per stage for each engineer with >= 20 % of it        */
	VG_BP_XP_HAUL,          /* XP per delivered salvage                                 */
	VG_BP_XP_SABOTAGE,      /* XP for a successful sabotage                             */
	VG_BP_XP_CAPTURE,       /* XP for each capturer when the Foundry is taken           */
	VG_BP_XP_SAVE,          /* XP for a medic who revives a carrier                     */
	VG_BP_XP_WIN,           /* XP for each member of the race-winning team              */
	VG_BP_MARKERS,          /* 1 = world markers and zone outlines are allowed          */
	VG_BP_CARRIERVISIBLE,   /* who sees a carrier's crate: 0 nobody, 1 team, 2 all      */
	VG_BP_VICTORYCAM,       /* 1 = the end-of-race camera orbits the winning site       */
	/* Appended after the MVP table (the index rule above). */
	VG_BP_KILLDROPMODE,     /* when a kill drops: 0 off, 1 every kill, 2 catch-up       */
	VG_BP_NUM_SETTINGS
} vg_bp_setting_t;

/** The loadout cvar (a word, registered next to the table). */
#define VG_BP_CVAR_WEAPON    "vg_mode_bp_weapon"
/** Default: the normal class loadout (a running weapon war included). */
#define VG_BP_DEF_WEAPON     "class"

typedef struct
{
	const char *cvar;
	const char *def;
	int        min;
	int        max;
} vg_bp_setting_def_t;

/** @brief Row i of the settings table, NULL out of range. */
const vg_bp_setting_def_t *vg_BP_Setting(int i);

/** @brief Clamp a raw value of setting i into its range (0 for a bad i). */
int vg_BP_Clamp(int i, int value);

/* Limits that follow from the ranges (arrays are sized by them). */
#define VG_BP_MIN_STAGES     2    /* one build stage + the power-on            */
#define VG_BP_MAX_STAGES     8    /* seven build stages + the power-on         */
#define VG_BP_MAX_CARRY      10   /* vg_mode_bp_carry range top                */

/* ------------------------------------------------------------------ */
/* Phases, reasons, states                                            */
/* ------------------------------------------------------------------ */

/* The mode's own round phases (concept 2.4). The shared framework info
 * (vg_mode_cs_t.phase) gets the coarse mapping of vg_BP_CoarsePhase:
 * NOSITES/WAIT -> WAIT, PREP -> PREP, ACTIVE/OVERTIME -> PLAY,
 * END -> END, MAPEND -> END, OFF -> IDLE. */
#define VG_BP_PH_OFF        0   /* not selected, warmup, cup                           */
#define VG_BP_PH_NOSITES    1   /* the map has no valid layout (normal game or wait)   */
#define VG_BP_PH_WAIT       2   /* too few players                                     */
#define VG_BP_PH_PREP       3   /* countdown: base spawns, no damage, everything reset  */
#define VG_BP_PH_ACTIVE     4   /* the race runs (the race clock)                       */
#define VG_BP_PH_OVERTIME   5   /* clock over, a power-up still runs (_overtime 1)      */
#define VG_BP_PH_END        6   /* winner banner, victory camera                        */
#define VG_BP_PH_MAPEND     7   /* the races are over, the map ends                     */
#define VG_BP_PH_COUNT      8

/** @brief The log word of a phase ("off", "nosites", "wait", ...). */
const char *vg_BP_PhaseWord(int phase);

/** @brief The coarse framework phase (VG_MODE_PH_*, bg_vg_mode.h). */
int vg_BP_CoarsePhase(int phase);

/**
 * @brief 1 when a living player is held in place in this phase: only in
 *        PREP (the countdown). Why: with a 15 s countdown and a base-to-
 *        Foundry walk of 12-13 s (railgun, rig) both teams stood at the
 *        Foundry when the race started, so every race opened with a
 *        brawl and a burst of kill drops; held at their base spawns,
 *        both teams set off together over the distances the layout
 *        check balances. Looking around stays free (only the movement
 *        and the attack of the usercmd are cleared, g_vg_mode_blueprint.c
 *        vg_BP_PreMove); WAIT, the race, the banner and every other
 *        phase move freely.
 */
int vg_BP_HoldInPlace(int phase);

/* Why a race ended (log word "reason=", banner sub-line, stats). */
#define VG_BP_R_NONE        0   /* no race ended yet                                    */
#define VG_BP_R_POWERON     1   /* a power-up countdown completed: "structure powered on" */
#define VG_BP_R_STAGES      2   /* clock end, more completed stages                     */
#define VG_BP_R_SALVAGE     3   /* clock end, equal stages, more salvage in the bank    */
#define VG_BP_R_HOLD        4   /* clock end, equal stages and bank, longer Foundry hold */
#define VG_BP_R_DRAW        5   /* clock end, everything equal (or two power-ups at once) */
#define VG_BP_R_ABORT       6   /* too few players, !mode restart, a placement change   */
#define VG_BP_R_COUNT       7

/** @brief The log word of a VG_BP_R_* reason ("poweron", "stages", ...). */
const char *vg_BP_ReasonWord(int reason);

/* Winner values: VG_MODE_WIN_* numbers (0 none, 1 Axis, 2 Allies,
 * 3 draw), so the glue passes them straight into vg_mode_cs_t. */
#define VG_BP_WIN_NONE      0
#define VG_BP_WIN_AXIS      1
#define VG_BP_WIN_ALLIES    2
#define VG_BP_WIN_DRAW      3

/* The state of one client slot while the mode runs (concept 2.4,
 * "Player / hauler"). Kept by the glue; only the carried count is
 * networked (the "carriers" string of the configstring). */
#define VG_BP_PL_NONE       0   /* spectator / not connected                 */
#define VG_BP_PL_LIMBO      1   /* on a team, waiting to spawn               */
#define VG_BP_PL_ALIVE      2   /* playing                                   */
#define VG_BP_PL_DOWNED     3   /* wounded: salvage stays on the body        */

/* Derived state of a site (HUD words, bot answers, logs). */
#define VG_BP_SITE_IDLE      0  /* nothing to build now (no salvage) or level 0 empty    */
#define VG_BP_SITE_BUILDING  1  /* progress > 0 on the next stage                        */
#define VG_BP_SITE_READY     2  /* all build stages done, the power-on can be armed      */
#define VG_BP_SITE_POWERING  3  /* the power-up countdown runs                           */
#define VG_BP_SITE_ONLINE    4  /* the countdown completed: this team won the race       */

/* Why salvage dropped as a pile (log word "why="). */
#define VG_BP_DROP_LIMBO      0  /* a downed carrier went to limbo (tap-out, respawn, gib) */
#define VG_BP_DROP_DEATH      1  /* the kill drop of an enemy kill                          */
#define VG_BP_DROP_CMD        2  /* /vg_bp_drop                                             */
#define VG_BP_DROP_TIMEOUT    3  /* vg_mode_bp_carrytimeout                                 */
#define VG_BP_DROP_DISCONNECT 4  /* the carrier left the server                             */
#define VG_BP_DROP_TEAM       5  /* the carrier changed team / went spectator               */
#define VG_BP_DROP_HAZARD     6  /* a pile that would land in a hazard went back to the stock */
#define VG_BP_DROP_COUNT      7

/** @brief The log word of a VG_BP_DROP_* reason ("limbo", "death", ...). */
const char *vg_BP_DropWord(int why);

/* The tool of a sabotage (log word "weapon=", CS sabotageWeapon). */
#define VG_BP_TOOL_NONE      0
#define VG_BP_TOOL_SATCHEL   1
#define VG_BP_TOOL_DYNAMITE  2

/** @brief The log word of a VG_BP_TOOL_*: "none", "satchel", "dynamite". */
const char *vg_BP_ToolWord(int tool);

/* ------------------------------------------------------------------ */
/* Stages: names, costs, build times                                  */
/* ------------------------------------------------------------------ */

/*
 * A structure has S = vg_mode_bp_stages stages, numbered k = 1..S.
 * Stages 1..S-1 are BUILD stages (cost salvage, give a level); stage S
 * is always the POWER-ON (arm, then the countdown). The level L of a
 * site = completed build stages, 0..S-1; the next stage is L + 1.
 *
 * The build stages take their names from the name table in order
 * (Frame, Walls, Power coupling, Antenna, Bunker, Supply shed, Signal
 * mast), so S = 5 gives the pitch's four build stages; the power-on is
 * always "Power-on". A NAME index (0..VG_BP_NUM_NAMES-1) selects a row
 * of the name and piece tables; vg_BP_StageNameIdx maps a stage number.
 */
#define VG_BP_NAME_FRAME      0
#define VG_BP_NAME_WALLS      1
#define VG_BP_NAME_COUPLING   2
#define VG_BP_NAME_ANTENNA    3
#define VG_BP_NAME_BUNKER     4
#define VG_BP_NAME_SHED       5
#define VG_BP_NAME_MAST       6
#define VG_BP_NAME_POWERON    7
#define VG_BP_NUM_NAMES       8

/** @brief Name index of stage k (1..S) of an S-stage structure: k < S ->
 *         k - 1, k == S -> VG_BP_NAME_POWERON; -1 out of range. S is
 *         clamped to VG_BP_MIN_STAGES..VG_BP_MAX_STAGES first. */
int vg_BP_StageNameIdx(int k, int stages);

/** @brief The EN msgid of a name index ("Frame", ..., "Power-on"); the
 *         glue / cgame translate it (vg_TrStr / the cgame catalogue).
 *         "" out of range. */
const char *vg_BP_NameMsgid(int nameIdx);

/** @brief The EN msgid of stage k (1..S): vg_BP_NameMsgid(vg_BP_StageNameIdx(k, S)). */
const char *vg_BP_StageName(int k, int stages);

/** @brief The log word of a name index ("frame", "walls", "coupling",
 *         "antenna", "bunker", "shed", "mast", "poweron"; "none"). */
const char *vg_BP_NameWord(int nameIdx);

/**
 * @brief Salvage cost of stage k (1..S): build stage k costs
 *        cost + (k - 1) * coststep (3, 4, 5, 6 by default); the
 *        power-on (k == S) costs powercost. -1 out of range. Inputs are
 *        clamped to their cvar ranges (bound: 50 + 6 * 20 = 170).
 */
int vg_BP_StageCost(int k, int stages, int cost, int coststep, int powercost);

/**
 * @brief Build time of stage k (1..S) for ONE engineer, in seconds:
 *        buildtime + (k - 1) * buildstep (10, 12, 14, 16 s by default);
 *        the power-on arm (k == S) takes powerbuild. -1 out of range;
 *        at least 1 (bound: 120 + 6 * 60 = 480 s).
 */
int vg_BP_StageTime(int k, int stages, int buildtime, int buildstep, int powerbuild);

/** Progress unit: "ms * percent". One builder at 100 % speed adds 100
 *  per ms, so a FULL bar = stage time (s) * 1000 * 100 (concept 2.5).
 *  Bound: 480 * 100 000 = 48 000 000 < 2^31. */
#define VG_BP_PROG_PER_MS    100

/** @brief The full progress of stage k: vg_BP_StageTime * 100 000; 0 out of range. */
int vg_BP_StageFull(int k, int stages, int buildtime, int buildstep, int powerbuild);

/** @brief Progress in 5 % steps for the configstring: 0..20 (0 for full <= 0). */
int vg_BP_Prog20(int prog, int full);

/** @brief Progress per mille for the cursor-hint bar / HUD: 0..1000. */
int vg_BP_ProgMille(int prog, int full);

/* ------------------------------------------------------------------ */
/* Stage pieces: the stock models a site shows (concept 2.8)          */
/* ------------------------------------------------------------------ */

/*
 * Every completed stage adds its pieces to the site (they stay while
 * the level stays); the NEXT stage's pieces are drawn with the stock
 * construction shader (s.powerups = STATE_UNDERCONSTRUCTION) while it
 * is being built. All models are stock pak0 (every client, ET:L and
 * 2.60b, has them); nothing is edited or copied. ONE table, so the rig
 * tunes offsets / yaw / scale in one place (concept 2.8).
 *
 * Coordinates are in the site's own frame: x along the site's facing
 * (the yaw of the layout line), y to its left, z up from the site's
 * floor; yaw is relative to the facing; scale in percent (100 = stock).
 * model[side] / skin[side] are the Axis / Allies variants (the same
 * pointer when both teams use one); skin NULL = the model's own
 * shaders. modelOn = the model while the site is POWERING / ONLINE
 * (the radio crate opens), NULL = no change. Flags: VG_BP_PF_*.
 */
#define VG_BP_PF_SPIN        1   /* spins while POWERING (slow) / ONLINE (fast)     */
#define VG_BP_PF_LIGHT       2   /* carries the team-coloured power light            */
#define VG_BP_PF_DAMAGEFLASH 4   /* flashes its damaged model for a moment when the
                                  * site is sabotaged (modelDamaged below)          */

#define VG_BP_MAX_PIECES     4   /* per stage                                        */

typedef struct
{
	const char *model[2];        /* [VG_BP_SIDE_*]                                    */
	const char *skin[2];         /* [VG_BP_SIDE_*], NULL = none                       */
	const char *modelOn[2];      /* POWERING / ONLINE variant, NULL = model            */
	const char *modelDamaged[2]; /* VG_BP_PF_DAMAGEFLASH variant, NULL = none          */
	int        ofs[3];           /* site frame: forward, left, up (units)             */
	int        yaw;              /* degrees, relative to the site's facing             */
	int        scale;            /* percent                                            */
	int        flags;            /* VG_BP_PF_*                                         */
} vg_bp_piece_t;

/** @brief The pieces of a name index: *n gets the count (0 for a bad
 *         index or the power-on, which adds no pieces and animates the
 *         existing ones instead); returns the first piece or NULL. */
const vg_bp_piece_t *vg_BP_StagePieces(int nameIdx, int *n);

/* Stock models of the anchors, piles and the Foundry (concept 2.8). */
#define VG_BP_MDL_FLAG        "models/mapobjects/cmarker/cmarker_flag.md3"
#define VG_BP_SKIN_FLAG_AXIS  "models/mapobjects/cmarker/axis_cflag.skin"
#define VG_BP_SKIN_FLAG_ALLIES "models/mapobjects/cmarker/allied_cflag.skin"
#define VG_BP_SKIN_FLAG_NEUTRAL "models/mapobjects/cmarker/neutral_cflag.skin"
#define VG_BP_MDL_CRATES      "models/mapobjects/cmarker/cmarker_crates.md3"
#define VG_BP_SKIN_CRATES_NEUTRAL "models/mapobjects/cmarker/neutral_crates.skin"
#define VG_BP_MDL_STAND       "models/mapobjects/supplystands/stand_ammo.md3"
#define VG_BP_MDL_RUBBLE1     "models/mapobjects/debris/rubble1.mdc"
#define VG_BP_MDL_RUBBLE2     "models/mapobjects/debris/rubble2.mdc"
#define VG_BP_MDL_RUBBLE3     "models/mapobjects/debris/rubble3.mdc"
/** Pile = the neutral crates at this scale (percent), bob + spin. */
#define VG_BP_PILE_SCALE      50

/* ------------------------------------------------------------------ */
/* Zones                                                              */
/* ------------------------------------------------------------------ */

/** Units BELOW a zone's floor that still count (slopes, stairs, a
 *  crouched player's origin): the zone is the cylinder
 *  floor - VG_BP_ZONE_BELOW .. floor + height. */
#define VG_BP_ZONE_BELOW     48

/**
 * @brief Is the point p (a player's origin, an explosion) inside the
 *        cylinder zone centred at c (c[2] = the floor) with this radius
 *        (+ margin) and height? Horizontal distance <= radius + margin,
 *        c[2] - VG_BP_ZONE_BELOW - margin <= p[2] <= c[2] + height +
 *        margin. Floats on purpose: positions are floats in the game.
 */
int vg_BP_InZone(const int c[3], int radius, int height, int margin, const float p[3]);

/* ------------------------------------------------------------------ */
/* The Foundry (concept 2.2 "The Foundry", 2.5)                       */
/* ------------------------------------------------------------------ */

/** Longest frame step the maths accepts (a server hitch must not jump a bar). */
#define VG_BP_MAX_DT         250

typedef struct
{
	int meter;          /* -CAP (Axis) .. +CAP (Allies), CAP = capturetime * 1000   */
	int owner;          /* VG_BP_TEAM_*                                              */
	int stock;          /* salvage waiting, 0..stockmax                              */
	int acc;            /* production accumulator, "ms * percent" of the tick        */
	int contested;      /* 1 = both teams inside this frame                          */
	int hold[2];        /* ms each side owned it this race ([VG_BP_SIDE_*])          */
} vg_bp_foundry_t;

/* Events of one vg_BP_FoundryStep (bits). */
#define VG_BP_FEV_CAPTURED   1   /* the meter reached a full side: f->owner is new  */
#define VG_BP_FEV_NEUTRAL    2   /* the owner lost it (meter reached / crossed 0)   */
#define VG_BP_FEV_PRODUCED   4   /* the stock grew by one                           */
#define VG_BP_FEV_CONTESTED  8   /* contested began this frame                      */

/** @brief A neutral, empty Foundry. */
void vg_BP_FoundryReset(vg_bp_foundry_t *f);

/**
 * @brief The catch-up bonus (percent) of the Foundry owner:
 *        min(catchup * max(0, levelOther - levelOwner), catchupmax).
 *        Only the OWNER's production is boosted, so turtling never pays.
 */
int vg_BP_CatchupBonus(int levelOwner, int levelOther, int catchup, int catchupmax);

/**
 * @brief One frame of the Foundry (concept 2.5), in this order:
 *        1. meter: only Axis inside -> towards -CAP at 1 per ms; only
 *           Allies -> towards +CAP; both -> contested (frozen); nobody
 *           -> drifts towards the owner's side (owner none: towards 0)
 *           by dt * capturedecay * capturetime / 100 (= capturedecay %
 *           of a full swing per second). The number of players does not
 *           matter (no zerg capping).
 *        2. ownership: the meter at -CAP -> Axis, at +CAP -> Allies
 *           (CAPTURED); an owner loses it when the meter reaches 0 from
 *           his side or passes it (NEUTRAL). A flip from one owner to
 *           the other passes NEUTRAL first (both bits in one frame only
 *           when a single step crosses both, which the dt clamp prevents).
 *        3. production while owned, the stock below stockmax and not
 *           paused (contestpause 1 and an enemy of the owner inside):
 *           acc += dt * (100 + bonus); a full tick (tick * 100 000)
 *           adds one salvage (PRODUCED). At the cap acc is 0 (no stored
 *           ticks); a new owner starts with acc 0.
 *        4. hold[owner side] += dt.
 *        dt is clamped to 0..VG_BP_MAX_DT. Settings are clamped to
 *        their ranges. Bounds: dt * (100 + 300) = 100 000; tick
 *        <= 12 000 000; decay step <= 250 * 100 * 60 / 100 = 15 000.
 * @param axisIn   1 when at least one Axis player counts as present
 * @param alliesIn 1 when at least one Allies player counts as present
 * @param bonus    vg_BP_CatchupBonus of the current owner (0 if none)
 * @return VG_BP_FEV_* bits
 */
int vg_BP_FoundryStep(vg_bp_foundry_t *f, int dtMs, int axisIn, int alliesIn, int capturetime,
                      int capturedecay, int contestpause, int tick, int stockmax, int bonus);

/** @brief The meter in 10 % steps for the configstring, -10..10. */
int vg_BP_Meter10(const vg_bp_foundry_t *f, int capturetime);

/** @brief The capture progress shown to a player of team t inside the
 *         Foundry: 0..100 % of the way from the other side's full to
 *         his own full side is NOT what players expect; this returns
 *         how far the meter is towards t's full side from neutral,
 *         0..100 (0 when it is on the other side). */
int vg_BP_CapturePct(const vg_bp_foundry_t *f, int capturetime, int team);

/**
 * @brief Round-robin pick of the next taker at the Foundry: the first
 *        index after *last (wrapping) with ready[i] != 0; *last is set
 *        to it. -1 (and *last unchanged) when nobody is ready. The glue
 *        calls it while the stock lasts; "ready" = an owner-team player
 *        present in the zone, below the carry cap, whose pickupms passed.
 *        So two takers share a short stock fairly (concept 2.2).
 */
int vg_BP_PickupNext(const int *ready, int n, int *last);

/* ------------------------------------------------------------------ */
/* Sites: building, charge, supply, sabotage, power-up                */
/* ------------------------------------------------------------------ */

typedef struct
{
	int level;        /* completed build stages, 0..S-1                          */
	int bank;         /* salvage delivered and not yet spent                     */
	int prog;         /* progress of the next stage (L+1), "ms * percent"        */
	int shieldEnd;    /* level time the sabotage shield ends, 0 = none           */
	int powerStart;   /* level time the power-up began, 0 = none                 */
	int powerEnd;     /* level time the power-up completes, 0 = none             */
	int supplyEnd;    /* level time the field-ops supply ends, 0 = none          */
} vg_bp_site_t;

/** @brief An empty site (level 0, bank 0, nothing running). */
void vg_BP_SiteReset(vg_bp_site_t *s);

/** @brief The derived VG_BP_SITE_* state (now = level time). */
int vg_BP_SiteState(const vg_bp_site_t *s, int stages, int now);

/** @brief 1 while the power-up countdown runs (powerEnd set, not reached). */
int vg_BP_Powering(const vg_bp_site_t *s, int now);

/**
 * @brief Can the next stage be built now? Build stage (L + 1 < S): bank
 *        >= its cost; power-on (L + 1 == S): bank >= powercost and no
 *        power-up running. 0 when L is already S-1 and a power-up runs
 *        or is done.
 */
int vg_BP_CanBuild(const vg_bp_site_t *s, int stages, int cost, int coststep, int powercost, int now);

/**
 * @brief The build speed factor in percent: 0 for n <= 0, else
 *        100 + (min(n, buildmax) - 1) * buildstack + (supplied ?
 *        supplyboost : 0). Bound: 100 + 7 * 200 + 300 = 1800.
 */
int vg_BP_BuildFactor(int n, int buildstack, int buildmax, int supplied, int supplyboost);

/* Results of vg_BP_BuildStep. */
#define VG_BP_BUILD_NONE      0   /* nothing changed (or only decay)            */
#define VG_BP_BUILD_PROGRESS  1   /* progress grew                              */
#define VG_BP_BUILD_STAGE     2   /* a build stage completed: level + 1, bank - cost */
#define VG_BP_BUILD_ARMED     3   /* the power-on was armed: the countdown runs  */
#define VG_BP_BUILD_WON       4   /* armed with powertime 0: the race is won     */

/**
 * @brief One frame of a site's building (concept 2.5 "Site progress"):
 *        with factor > 0 (vg_BP_BuildFactor of this frame's builders)
 *        and vg_BP_CanBuild: prog += dt * factor; a full bar completes
 *        the stage: build stage -> level + 1, bank -= cost (paid at
 *        completion), prog = 0 (STAGE); power-on -> powerStart = now,
 *        powerEnd = now + powertime * 1000, shieldEnd = 0 (ARMED; with
 *        powertime 0 -> WON, powerEnd = now). Without builders (factor
 *        0) progress decays by builddecay % of a full bar per second
 *        (0 = it stays). dt clamped to 0..VG_BP_MAX_DT.
 *        Starting a power-up ends the site's shield (concept 2.2: no
 *        power-up under the own shield).
 *        Bounds: dt * factor <= 450 000; FULL <= 48 000 000; decay
 *        (FULL / 1000) * builddecay * dt / 100 <= 1.2e9.
 * @param set the clamped settings, see vg_bp_build_cfg_t
 */
typedef struct
{
	int stages, cost, coststep, buildtime, buildstep, powerbuild, powertime, powercost, builddecay;
} vg_bp_build_cfg_t;

int vg_BP_BuildStep(vg_bp_site_t *s, const vg_bp_build_cfg_t *set, int dtMs, int factor, int now);

/** @brief The share of one of n builders in this frame's work: dt * factor / n
 *         ("ms * percent", the same unit as prog), 0 for n <= 0. */
int vg_BP_BuilderShare(int dtMs, int factor, int n);

/**
 * @brief The charge (ms of the engineer's class bar) a full stage costs
 *        ONE builder: chargeTime * chargecost / 100, times 66 / 100 with
 *        the stock construction skill discount (ReadyToConstruct's
 *        x 0.66). chargeTime = level.engineerChargeTime[team], clamped
 *        by the glue to <= 120 000. Bound: 120 000 * 200 = 2.4e7.
 */
int vg_BP_ChargeFull(int chargeTime, int chargecost, int skilled);

/**
 * @brief Drift-free charge use of one builder: his work so far on this
 *        stage (work, "ms * percent") maps to a share of the stage
 *        (per mille of FULL), times the charge a full stage costs:
 *          target = (work / (full / 1000)) * chargeFull / 1000.
 *        The glue charges target - charged and stores target, so no
 *        per-frame rounding is lost. Bound: 1000 * 240 000 = 2.4e8.
 */
int vg_BP_ChargeTarget(int work, int full, int chargeFull);

/** @brief 1 when a builder whose work share is work (of full) earned
 *         the build XP: at least 20 % of the stage. */
int vg_BP_BuildXpShare(int work, int full);

/**
 * @brief An ammo pack absorbed by a site: supplyEnd = max(now, supplyEnd)
 *        + supplytime s, capped at now + supplycap s. Returns 1 when
 *        absorbed (supplytime > 0 and the cap leaves room), 0 = the
 *        pack stays a normal pack (supply off or full).
 */
int vg_BP_Supply(vg_bp_site_t *s, int now, int supplytime, int supplycap);

/** @brief 1 while the site is supplied. */
int vg_BP_Supplied(const vg_bp_site_t *s, int now);

/* Results of vg_BP_Sabotage (concept 2.2 "Sabotage"). */
#define VG_BP_SAB_SHIELDED   0   /* refused: the shield runs (logged as refused)          */
#define VG_BP_SAB_EMPTY      1   /* refused: nothing to sabotage (no shield set)          */
#define VG_BP_SAB_WORK       2   /* level at the floor: only the work / power-up wiped    */
#define VG_BP_SAB_LEVEL      3   /* level - knockdown (not below the floor), work wiped   */

/**
 * @brief One enemy explosion in a site (the glue checks tool, team and
 *        zone first):
 *          now < shieldEnd: SHIELDED, nothing changes;
 *          level > floor: level -= knockdown (not below floor), prog 0,
 *            power-up wiped, shield = now + sabotagecd s: LEVEL;
 *          level <= floor but prog > 0 or a power-up runs: both wiped,
 *            shield set: WORK;
 *          else EMPTY (no shield).
 *        *powerAborted = 1 when a running power-up was wiped (the
 *        "Power-up aborted!" line), else 0. Never touches the bank.
 */
int vg_BP_Sabotage(vg_bp_site_t *s, int now, int knockdown, int floor, int sabotagecd, int *powerAborted);

/**
 * @brief Which power-up completes this frame: AXIS / ALLIES when only
 *        one reached powerEnd; both -> the earlier powerStart wins, the
 *        same start = DRAW; none -> NONE (VG_BP_WIN_*).
 */
int vg_BP_PowerWinner(const vg_bp_site_t *axis, const vg_bp_site_t *allies, int now);

/* ------------------------------------------------------------------ */
/* Race end: tiebreak, overtime, map end                              */
/* ------------------------------------------------------------------ */

/**
 * @brief The clock-end winner (concept 2.2 "Time limit"): more levels
 *        (completed build stages; a running or armed power-up is not a
 *        level) -> STAGES; equal -> more bank -> SALVAGE; equal ->
 *        longer hold (ms) -> HOLD; equal -> DRAW. *reason gets the
 *        VG_BP_R_*; returns VG_BP_WIN_*.
 */
int vg_BP_Tiebreak(int levelAx, int bankAx, int holdAx, int levelAl, int bankAl, int holdAl, int *reason);

/** @brief At the race-clock end: 1 = go to OVERTIME (overtime 1 and a
 *         power-up runs on either side), 0 = decide by the tiebreak. */
int vg_BP_ClockEndOvertime(int overtime, int axisPowering, int alliesPowering);

/** @brief 1 when a team reached the win limit (wins > 0). */
int vg_BP_WinsReached(int wins, int axisWins, int alliesWins);

/** @brief 1 when the map ends after race number `race` (1-based):
 *         rounds > 0 and race >= rounds, or the win limit reached. */
int vg_BP_MapOver(int rounds, int wins, int axisWins, int alliesWins, int race);

/* The map length part of the mode line (vg_BP_MatchLine). */
#define VG_BP_ML_CLOCK 0   /* _rounds 0: races until the map clock (or the win limit) ends the map */
#define VG_BP_ML_ONE   1   /* _rounds 1 (the default): one race decides the map                   */
#define VG_BP_ML_N     2   /* _rounds N > 1                                                       */

/**
 * @brief What the mode line (!mode, the server info, g_vg_mode_blueprint.c
 *        vg_BP_AddInfo) says about the map's length: VG_BP_ML_*.
 *        *showWins (may be NULL) = 1 only when the win limit can end the
 *        map before the race count does: _wins > 0 (0 = off, the
 *        default) and either no race count or wins < rounds - a team
 *        needs at least `wins` races to reach it, so with one race, or
 *        wins >= rounds, the limit never ends the map earlier. Why a
 *        function: the line used to read "1 races, first to 0 race
 *        wins" with the defaults (the 0 was the "off" value of _wins);
 *        the rule is unit-tested here, the texts stay in the glue.
 */
int vg_BP_MatchLine(int rounds, int wins, int *showWins);

/* ------------------------------------------------------------------ */
/* Salvage: kill drops, carrying                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Salvage a kill drops at the body (concept 2.2 "Kill drop"):
 *        killdrop for a kill of an ENEMY player (not a teamkill, not a
 *        suicide, not a world death: enemyKill = 1) who had been alive
 *        at least killdropprot s (aliveMs), else 0.
 */
int vg_BP_KillDrop(int killdrop, int killdropprot, int aliveMs, int enemyKill);

/* vg_mode_bp_killdropmode: WHEN a kill drops (vg_mode_bp_killdrop stays
 * HOW MUCH it drops, _killdropprot the spawn guard in every mode).
 * Why a mode and not just _killdrop 0/1 (balance pass on the rig,
 * owner/coordinator decision): with every kill dropping, kill drops
 * were 70-85 % of all new salvage, races ended in 3-6 min whatever the
 * stage costs were (more fighting = more drops), and the Foundry - the
 * point of the mode - hardly mattered; with no kill drop the races hit
 * the 8-16 min target, but the trailing team had no way back (a 1:4
 * race in which the loser earned 14 salvage in 14 min). Catch-up keeps
 * the owner's rule "a kill drops salvage" where it helps the game: only
 * a kill of a LEADING team's player drops, so the team behind fights
 * its way back while the leader has to win the Foundry. 1 keeps the
 * original rule for servers that want it. */
#define VG_BP_KDM_OFF        0   /* no kill drops at all                                    */
#define VG_BP_KDM_ALL        1   /* every enemy kill drops (the first Blueprint rule)       */
#define VG_BP_KDM_CATCHUP    2   /* only while the victim's team leads in stages (default)  */

/**
 * @brief Whether the kill-drop mode lets this kill drop at all, before
 *        vg_BP_KillDrop's own checks (enemy kill, spawn guard, amount):
 *        OFF 0; ALL 1; CATCHUP 1 only while victimLevel > attackerLevel
 *        (the completed stages of the victim's and the killer's team's
 *        build sites; a tie drops nothing - nobody leads, nobody needs
 *        to catch up). A mode outside 0..2 is clamped like the cvar.
 */
int vg_BP_KillDropAllowed(int mode, int victimLevel, int attackerLevel);

/** @brief How much of `offer` a player carrying `carrying` can take with
 *         the cap `carry`: min(offer, carry - carrying), >= 0. */
int vg_BP_CanTake(int carrying, int carry, int offer);

/** @brief 1 when a carrier must drop by the carry timeout (timeout s,
 *         0 = never) since he started carrying (since, level time). */
int vg_BP_CarryTimedOut(int since, int now, int timeoutS);

/**
 * @brief The round score of one player for the scoreboard and the
 *        awards (concept 2.2 "Round score"): built share * 10 +
 *        hauled + 5 * sabotages + 2 * captures + 3 * saves + 3 * defuses,
 *        builtMille = the sum of his per-mille shares of completed
 *        stages (1000 = one whole stage), so built share * 10 =
 *        builtMille / 100.
 */
int vg_BP_RoundScore(int builtMille, int hauled, int sabotages, int captures, int saves, int defuses);

/* ------------------------------------------------------------------ */
/* Layout file ("vgbp 1", concept 2.7)                                */
/* ------------------------------------------------------------------ */

/*
 * blueprint/<map>.vgbp, one item per line, integers only, "//" or "#"
 * comments, CRLF tolerated:
 *   foundry <x> <y> <z> <radius>
 *   site axis|allies <x> <y> <z> <yaw> <radius>
 *   base axis|allies <x> <y> <z>
 *   spawn axis|allies <x> <y> <z> <yaw>          (0..16 per team, a list)
 *   camera axis|allies <x> <y> <z> <pitch> <yaw> (optional)
 * z of foundry / site / base = the floor (the placing admin's feet).
 * Phase-2 lines are KEPT verbatim and written back, but not used by the
 * MVP, so a file stays forward-compatible: "site shared ...",
 * "flag <scriptname> lock", and every further "foundry" line (the first
 * one is the Foundry; more = the phase-2 rotation).
 * Unknown words and malformed lines count as bad (logged, never fatal).
 * A later line of the same single item (site axis, base allies, ...)
 * replaces the earlier one.
 * Valid layout ("ok=1") = a Foundry and both sites. Bases are needed for
 * vg_mode_bp_spawns 1 (else the stock spawns and a log warning).
 */
#define VG_BP_LAYOUT_VERSION  1
#define VG_BP_COORD_MAX       65535   /* |x|, |y|, |z| (like .vgtj)        */
#define VG_BP_MAX_SPAWNS      16      /* explicit spawn points per team     */
#define VG_BP_MAX_EXTRA       8       /* kept phase-2 lines                 */
#define VG_BP_EXTRA_LEN       128     /* longest kept line (+ NUL)          */
#define VG_BP_SITE_RMIN       64      /* radius ranges = the cvar ranges     */
#define VG_BP_SITE_RMAX       1024
#define VG_BP_FOUNDRY_RMIN    64
#define VG_BP_FOUNDRY_RMAX    2048

typedef struct
{
	int set;                         /* 1 when present                   */
	int org[3];                      /* x y z (z = floor)                */
	int yaw;                         /* 0..359 (sites, spawns, cameras)  */
	int pitch;                       /* -89..89 (cameras)                */
	int radius;                      /* foundry / site                   */
} vg_bp_point_t;

typedef struct
{
	vg_bp_point_t foundry;
	vg_bp_point_t site[2];                       /* [VG_BP_SIDE_*]       */
	vg_bp_point_t base[2];
	vg_bp_point_t camera[2];
	vg_bp_point_t spawn[2][VG_BP_MAX_SPAWNS];
	int           numSpawns[2];
	char          extra[VG_BP_MAX_EXTRA][VG_BP_EXTRA_LEN];   /* phase-2 lines, trimmed */
	int           numExtra;
} vg_bp_layout_t;

/** @brief An empty layout. */
void vg_BP_LayoutClear(vg_bp_layout_t *l);

/**
 * @brief Parse a layout file into l (cleared first). *bad (may be NULL)
 *        gets the number of bad lines. Coordinates outside
 *        +-VG_BP_COORD_MAX, radii outside their range, a 17th spawn of a
 *        team, a 9th kept line: bad. Yaw is normalised to 0..359.
 * @return 1 when the layout is valid (vg_BP_LayoutOk), else 0
 */
int vg_BP_LayoutParse(const char *text, vg_bp_layout_t *l, int *bad);

/** @brief 1 when the layout has the Foundry and both sites. */
int vg_BP_LayoutOk(const vg_bp_layout_t *l);

/** @brief Number of file lines the layout writes (items + kept lines). */
int vg_BP_LayoutCount(const vg_bp_layout_t *l);

/**
 * @brief File line i (0..vg_BP_LayoutCount-1) with "\n", in the fixed
 *        order foundry, site axis, site allies, base axis, base allies,
 *        spawns axis, spawns allies, camera axis, camera allies, kept
 *        lines. "" and 0 for a bad index or a too small buffer.
 * @return strlen(out)
 */
int vg_BP_LayoutLine(const vg_bp_layout_t *l, int i, char *out, int size);

/**
 * @brief The whole file: a "// VanguardMod Blueprint layout for <map>
 *        (vgbp 1)" header with the syntax lines, then every line.
 *        Parse(Write(l)) == l (round trip). 0 and "" when it does not fit.
 * @return strlen(out)
 */
int vg_BP_LayoutWrite(const vg_bp_layout_t *l, const char *map, char *out, int size);

/**
 * @brief A 32-bit FNV-1a hash of the layout, over the canonical lines
 *        (vg_BP_LayoutLine order), so the same items give the same hash
 *        whatever line order a hand-written file has - EXCEPT the order
 *        of the spawn lines of a team and of the kept lines, which are
 *        lists (documented, tested). 0 = empty layout; never 0 else.
 *        Goes into every log line ("layout=1a2b3c4d") so the website can
 *        group balance data per layout version.
 */
unsigned int vg_BP_LayoutHash(const vg_bp_layout_t *l);

/** @brief The hash as 8 lower-case hex digits (out needs 9 bytes). */
void vg_BP_HashHex(unsigned int h, char out[9]);

/** @brief Parse 8 hex digits (exactly) into *h; 1 on success. */
int vg_BP_HexHash(const char *in, unsigned int *h);

/**
 * @brief Balance warning of two straight-line distances (validator,
 *        concept 2.7): 1 when they differ by more than pct percent of
 *        the longer one. 0 when both are 0.
 */
int vg_BP_BalanceWarn(int a, int b, int pct);

/** @brief Integer straight-line distance between two points (rounded down). */
int vg_BP_Dist(const int a[3], const int b[3]);

/* ------------------------------------------------------------------ */
/* Configstring (CS_VG_MODE, key "vgb")                               */
/* ------------------------------------------------------------------ */

/* vg_bp_cs_t.flags bits: the server settings the HUD has to know (the
 * cgame has no other way to read the server's cvars). */
#define VG_BP_CSF_MARKERS       1    /* vg_mode_bp_markers 1                          */
#define VG_BP_CSF_VICTORYCAM    2    /* vg_mode_bp_victorycam 1                       */
#define VG_BP_CSF_SATCHEL       4    /* vg_mode_bp_satchel 1 (hint text)              */
#define VG_BP_CSF_DYNAMITE      8    /* vg_mode_bp_dynamite 1 (hint text)             */
#define VG_BP_CSF_CARRY_SHIFT   4    /* bits 4-5: vg_mode_bp_carriervisible (0..2)    */
#define VG_BP_CSF_CARRY_MASK    48
#define VG_BP_CSF_SPAWNS        64   /* vg_mode_bp_spawns 1 and both bases set        */
#define VG_BP_CSF_CONTESTPAUSE  128  /* vg_mode_bp_contestpause 1 (HUD "paused")      */
#define VG_BP_CSF_ALL           255

/** @brief vg_mode_bp_carriervisible (0..2) from a flags value. */
#define VG_BP_CSF_CARRY(f)      (((f) & VG_BP_CSF_CARRY_MASK) >> VG_BP_CSF_CARRY_SHIFT)

/* The carried count of a slot in the carriers string: '-' = not on a
 * team / no player, '0'..'9' = 0..9, 'A' = 10 (vg_mode_bp_carry tops at
 * 10). Use vg_BP_CarryChar / vg_BP_CharCarry. */
#define VG_BP_CH_NONE           '-'

/** @brief The carriers character of a count (-1 = none), '-' out of range. */
char vg_BP_CarryChar(int n);

/** @brief The count of a carriers character: -1 for '-', -2 for garbage. */
int vg_BP_CharCarry(int c);

/** One site in the configstring. */
typedef struct
{
	int level;        /* completed build stages 0..S-1                              */
	int bank;         /* salvage in the bank                                        */
	int nextCost;     /* cost of the next stage (power-on: powercost), 0 when none  */
	int prog20;       /* progress of the next stage (or the arm) in 5 % steps 0..20 */
	int shieldEnd;    /* level time (ms), 0 = no shield                             */
	int powerStart;   /* level time the power-up began, 0 = none (countdown bar)    */
	int powerEnd;     /* level time the power-up completes, 0 = none                */
	int supplyEnd;    /* level time the supply ends, 0 = none                       */
	int holdS;        /* whole seconds this team owned the Foundry this race        */
	int dynamite;     /* armed enemy dynamite in the site zone now (0..9)           */
	int sabotageAt;   /* level time of the last successful sabotage, 0 = none       */
	int sabotageTool; /* VG_BP_TOOL_* of that sabotage                              */
} vg_bp_cs_site_t;

/**
 * The Blueprint state in CS_VG_MODE (configstring 47), key "vgb",
 * present only while the mode is selected (the framework clears the
 * slot on every selection change). Integers separated by single blanks,
 * then the carriers string and the layout hash:
 *
 *   1 <phase> <round> <phaseEnd> <clockEnd> <S> <flags> <respawn>
 *     <lastWinner> <lastReason> <lastDurationS> <zoneHeight> <carry>
 *   <axis site: level bank nextCost prog20 shieldEnd powerStart powerEnd
 *               supplyEnd holdS dynamite sabotageAt sabotageTool>
 *   <allies site: the same 12>
 *   <fOwner> <fMeter10> <fStock> <fStockMax> <fContested> <catchupAx> <catchupAl>
 *   <carriers: one character per slot 0..n-1, at least 1>
 *   <fx> <fy> <fz> <fr> <axx> <axy> <axz> <axyaw> <axr> <alx> <aly> <alz> <alyaw> <alr>
 *   <layoutHash: 8 hex>
 *
 *   1            format version; an unknown version unpacks as all-zero
 *   phase        VG_BP_PH_*
 *   round        current / last race, 0 = none yet
 *   phaseEnd     level time (ms) the PREP / END phase ends, 0 = open
 *   clockEnd     level time the race clock ends (ACTIVE), 0 = none
 *   S            vg_mode_bp_stages (2..8)
 *   flags        VG_BP_CSF_*
 *   respawn      vg_mode_bp_respawn (-1..60): the limbo "Deploying in N"
 *   lastWinner   VG_BP_WIN_* of the last race (banner)
 *   lastReason   VG_BP_R_* of the last race (banner sub-line)
 *   lastDurationS race length in s ("powered on at 14:32")
 *   zoneHeight   vg_mode_bp_zoneheight (outlines)
 *   carry        vg_mode_bp_carry (1..10): "Carrying 2/3 salvage"
 *   fOwner       VG_BP_TEAM_* owning the Foundry (0 none, 1 Axis, 2 Allies)
 *   OVERTIME is phase VG_BP_PH_OVERTIME (no flag needed)
 *   fMeter10     -10 (Axis full) .. +10 (Allies full)
 *   fContested   1 while both teams are inside
 *   catchupAx/Al the catch-up bonus % running for that team (0 = none)
 *   fx..alr      Foundry x y z radius, site x y z yaw radius per side
 *                (all 0 without a layout)
 * Negative numbers: fMeter10, respawn and the coordinates may carry a
 * '-'; everything else is >= 0. Rebuilt at most every 250 ms, at once on
 * major events (capture, stage, sabotage, power-up, phase). Longest
 * value: ~13 * 11 + 24 * 11 + 7 * 4 + 64 + 14 * 7 + 8 + ~60 blanks
 * = ~660 characters. Only digits, letters, '-' and blanks: nothing that
 * could break the info string.
 */
typedef struct
{
	int             phase;
	int             round;
	int             phaseEnd;
	int             clockEnd;
	int             stages;
	int             flags;
	int             respawn;
	int             lastWinner;
	int             lastReason;
	int             lastDuration;
	int             zoneHeight;
	int             carryMax;                /* vg_mode_bp_carry 1..10       */
	vg_bp_cs_site_t site[2];                 /* [VG_BP_SIDE_*]               */
	int             fOwner;
	int             fMeter;                  /* -10..10                      */
	int             fStock;
	int             fStockMax;
	int             fContested;
	int             catchup[2];              /* [VG_BP_SIDE_*]               */
	int             n;                       /* slots in carry (>= 1 packed) */
	int             carry[VG_BP_MAX_SLOTS];  /* -1 none, 0..10               */
	int             foundry[4];              /* x y z radius                 */
	int             siteGeo[2][5];           /* [side] x y z yaw radius      */
	unsigned int    layoutHash;
} vg_bp_cs_t;

/** @brief Pack; returns strlen(out), 0 (and "") on a bad state or a too small buffer. */
int vg_BP_PackCS(char *out, int size, const vg_bp_cs_t *s);

/** @brief Unpack, every field range-checked; garbage gives 0 and an all-zero state. */
int vg_BP_UnpackCS(const char *in, vg_bp_cs_t *s);

/** @brief The carried count of a slot from an unpacked state, -1 = none. */
int vg_BP_CSCarry(const vg_bp_cs_t *s, int slot);

/* ------------------------------------------------------------------ */
/* Scoreboard companion command ("vgbps")                              */
/* ------------------------------------------------------------------ */

/*
 *   vgbps <k> { <clientNum> <builtMille> <hauled> <sabotages> <captures> <saves> <defuses> } * k
 * Sent next to every score update while the mode is selected; it carries
 * the complete state (a client that is not listed has 0 everywhere), so
 * only players with a non-zero value are listed. Values are per MAP
 * (all races), clamped to VG_BP_SCORE_MAX. Length bound for 64 listed
 * players: 64 * strlen(" 63 9999 999 99 99 99 99") = 1536 is above the
 * engine's 1022-byte command limit, so the builder stops (and returns
 * the count written) when the next entry would not fit in `size`: the
 * glue passes size <= 1000, and in practice a map has far fewer than
 * 40 contributors. builtMille is clamped to 9999 (9.999 stages).
 */
#define VG_BP_SCORE_MAX_BUILT  9999
#define VG_BP_SCORE_MAX        999

typedef struct
{
	int builtMille;
	int hauled;
	int sabotages;
	int captures;
	int saves;
	int defuses;
} vg_bp_score_t;

/** @brief Build the command for the entries with eligible[i] (index = client). */
int vg_BP_BuildScoreCmd(char *out, int size, const int *eligible, const vg_bp_score_t *sc, int n);

/** Argument accessor for the parser: cgame passes CG_Argv. */
typedef const char *(*vg_bp_argfn)(int idx);

/** @brief Parse a "vgbps" command (argument 0 is the command name) into
 *         sc[maxClients] (zeroed first). Malformed -> all 0 and -1. */
int vg_BP_ParseScoreCmd(vg_bp_argfn argv, int argc, vg_bp_score_t *sc, int maxClients);

/* ------------------------------------------------------------------ */
/* Cursor hint and HUD contract                                       */
/* ------------------------------------------------------------------ */

/*
 * No playerState stat slot (slots 13-14 are Freeze Tag's, 15 stays
 * free). The own build bar is ET's server cursor hint, networked per
 * player already and drawn by every cgame (also 2.60b):
 *   builder (engineer, pliers, own site, buildable):
 *       ps.serverCursorHint = HINT_CONSTRUCTIBLE,
 *       ps.serverCursorHintVal = vg_BP_HintVal(progMille) (0..255)
 *   engineer / covert ops in a sabotageable ENEMY site zone:
 *       HINT_DYNAMITE (engineer) / HINT_SATCHELCHARGE (covert), val 0
 * The glue sets them through the cursorHint framework hook, only when no
 * stock hint was set (aiming at a mine or dynamite keeps the stock hint).
 * The own carried count is the slot's carriers character.
 */

/** @brief ps.serverCursorHintVal for a per-mille progress: 0..255. */
int vg_BP_HintVal(int progMille);

/* ------------------------------------------------------------------ */
/* games.log lines (contract for the stats shipper and the rig tests) */
/* ------------------------------------------------------------------ */

/*
 * Prefix "VG_BP: ", one event per line, key=value words, "t=" = whole
 * seconds since the race started (ACTIVE), client = slot number,
 * layout = vg_BP_HashHex of the loaded layout.
 *   VG_BP: layout map=oasis file=blueprint/oasis.vgbp source=pk3|home|none layout=1a2b3c4d foundry=1 sites=2 bases=2 spawns=0,0 cameras=1 extra=0 bad=0 ok=1
 *   VG_BP: check layout=1a2b3c4d floor=ok headroom=ok footprint=ok hazard=ok balance=base:4650/4747 site:3284/3138 pool=24/22 ents=412 models=180 warn=0
 *   VG_BP: place client=0 set=site axis at=6594,5200,-395 yaw=200 radius=192 layout=5e6f7a8b
 *   VG_BP: begin layout=1a2b3c4d stages=5 cost=3+1 buildtime=10+2 power=5+30 tick=10 stockmax=6 carry=3 killdrop=1 killdropmode=2 catchup=25/75 roundtime=1200
 *   VG_BP: round=1 start axis=6 allies=6
 *   VG_BP: round=1 foundry owner=axis|allies|none prev=none by=3,5 t=34
 *   VG_BP: round=1 deliver client=3 team=axis n=3 bank=7 t=61
 *   VG_BP: round=1 drop client=5 team=allies n=2 why=limbo|death|cmd|timeout|disconnect|team|hazard at=1234,5678,-300 t=80
 *   VG_BP: round=1 killdrop victim=6 attacker=2 n=1 mode=2 stages=2:1 t=81
 *   VG_BP: round=1 take client=2 team=axis n=2 pileteam=allies t=84
 *   VG_BP: round=1 save medic=7 client=5 n=2 t=86
 *   VG_BP: round=1 build team=axis stage=2 name=walls by=4:700,7:300 bank=4 dur=11 t=130   (by = client:per-mille share)
 *   VG_BP: round=1 supply team=axis client=8 until=165 t=150
 *   VG_BP: round=1 dynamite site=axis client=9 t=200
 *   VG_BP: round=1 defused site=axis client=4 t=215
 *   VG_BP: round=1 sabotage site=axis by=9 weapon=satchel|dynamite level=3->2 work=40 shield=30 t=230
 *   VG_BP: round=1 sabotage-refused site=axis by=11 weapon=satchel reason=shield|empty t=232
 *   VG_BP: round=1 catchup team=allies behind=2 bonus=50 t=300
 *   VG_BP: round=1 powerup team=axis by=4 ends=480 t=450
 *   VG_BP: round=1 powerabort team=axis by=11 weapon=dynamite t=470
 *   VG_BP: round=1 overtime t=1200
 *   VG_BP: round=1 end winner=axis|allies|draw|none reason=poweron|stages|salvage|hold|draw|abort axis=5 allies=3 axisbank=2 alliesbank=6 axishold=610 allieshold=420 duration=480
 *   VG_BP: round=1 score client=4 built=2700 hauled=12 sabotages=1 captures=3 saves=1 defuses=0 xp=31
 *   VG_BP: round=2 cleanup removed=4
 *   VG_BP: stop rounds=1 axiswins=1 allieswins=0 draws=0
 * and the framework's per-map line with the mode's statsFields:
 *   VG_Mode: mode=blueprint rounds=1 axiswins=1 allieswins=0 winner=axis layout=1a2b3c4d stages=8 sabotages=5 hauled=61 killdrops=23 powerups=2 poweron=1
 * Pickups at the Foundry are not logged (too frequent; deliveries carry
 * the haul stats). built = per-mille stage shares (1000 = one stage).
 */

/* ------------------------------------------------------------------ */
/* Bots (Omni-bot goals, concept 2.10)                                */
/* ------------------------------------------------------------------ */

/*
 * The mode gives Omni-bot stock goal types on its own anchors (glue:
 * src/game/g_vg_mode_blueprint_bots.c, interface: Bot_Vg_AddGoal in
 * src/game/etbot/g_etbot_interface.cpp):
 *   CHECKPOINT on the Foundry (both teams; the owner's bots skip it),
 *   FLAG       on the Foundry (both teams; only the owner may take),
 *   FLAG       on every salvage pile (both teams, removed with the pile),
 *   CAPPOINT   on each site (its team: deliver),
 *   BUILD      on each site (its team),
 *   PLANT      on each site (the other team: sabotage),
 *   DEFUSE     on enemy dynamite armed in a site (its team).
 * The stock goal scripts then ask the game the five state questions
 * below; vg_BP_BotAnswer gives the mode's answer from plain numbers, so
 * the rule is unit-tested (tests/blueprint/test_vg_blueprint_bots.c).
 *
 * Goal names: Omni-bot names a goal TYPE_TagName, so every name of the
 * mode starts with the tag prefix below (the priority snippet and the
 * removal at STOP match on it).
 */
#define VG_BP_BOT_TAG_PREFIX "vgbp_"

/* The questions (one per stock interface message). */
#define VG_BP_BQ_HASFLAG    1   /* ET_MSG_GHASFLAG: does the bot carry a "flag" (go deliver)?   */
#define VG_BP_BQ_CANGRAB    2   /* ET_MSG_GCANBEGRABBED: may the bot take from this goal now?    */
#define VG_BP_BQ_CONSTRUCT  3   /* ET_MSG_GCONSTRUCTABLE: can the bot build this site now?       */
#define VG_BP_BQ_DESTROY    4   /* ET_MSG_GDYNDESTROYABLE: is a sabotage of this site worth it?  */
#define VG_BP_BQ_CTRLTEAM   5   /* GEN_MSG_GETCONTROLLINGTEAM: who controls this checkpoint?     */

/* What the goal's entity is. */
#define VG_BP_BT_NONE       0   /* not one of the mode's entities: stock answer   */
#define VG_BP_BT_FOUNDRY    1
#define VG_BP_BT_SITE       2
#define VG_BP_BT_PILE       3

/** Everything one answer needs, measured by the glue (1 = yes). */
typedef struct
{
	int racing;         /* phase ACTIVE or OVERTIME                                   */
	int botTeam;        /* VG_BP_TEAM_* of the asking bot                             */
	int carried;        /* salvage the bot carries                                    */
	int carry;          /* vg_mode_bp_carry                                           */
	int botInFoundry;   /* the bot stands in the Foundry zone                         */
	int fOwner;         /* VG_BP_TEAM_* owning the Foundry                            */
	int fStock;         /* salvage waiting at the Foundry                             */
	int target;         /* VG_BP_BT_* of the goal entity                              */
	int targetTeam;     /* a site's team (VG_BP_TEAM_*)                               */
	/* The target site (target == VG_BP_BT_SITE). */
	int canBuild;       /* vg_BP_CanBuild of the site now (the glue asks the same
	                     * rule the pliers use, so bots and players never differ)  */
	int level;          /* completed build stages                                     */
	int prog;           /* progress on the next stage, > 0 = work in progress         */
	int powering;       /* vg_BP_Powering: its power-up countdown runs                */
	int shielded;       /* its sabotage shield runs (now < shieldEnd)                 */
	int floor;          /* vg_mode_bp_sabotagefloor                                   */
	/* The bot's tools. */
	int chargeOk;       /* the engineer's charge bar allows building now              */
	int canSabotage;    /* the bot's class has a tool the server lets sabotage
	                     * (covert ops + _satchel 1, engineer + _dynamite 1)          */
	/* Phase 3, the race against a running power-up (only read while
	 * powering): a charge that goes off after the countdown is no
	 * sabotage any more, the race is already won. */
	int powerLeft;      /* ms left on the target's power-up countdown                  */
	int fuse;           /* ms from armed to explosion of the bot's charge: the
	                     * dynamite fuse (vg_fun_dynamite_time, 30 s stock), 0 for
	                     * the satchel (the covert op detonates it himself)           */
	int travel;         /* ms the bot needs to reach the target (vg_BP_BotTravelMs)   */
} vg_bp_botq_t;

/**
 * @brief The mode's answer to one bot question:
 *   HASFLAG:   1 while the bot carries salvage and should take it home:
 *              carrying, and not still loading in the own Foundry (in it,
 *              stock left, room left); else 0.
 *   CANGRAB:   Foundry, bot with room: 1 for the owner while stock > 0
 *              (load), 1 for the other team or while neutral (go and
 *              capture: holds a bot in the zone longer than the stock
 *              checkpoint goal does); a pile: 1 when the bot has room
 *              (piles of both teams can be taken); else 0.
 *   CONSTRUCT: the bot's own site: 1 = "unbuilt" (canBuild: the next
 *              stage or the power-on can be built now, no power-up
 *              running, and charge left), 0 = nothing to build; -1 for
 *              anything else (an enemy site, not a site).
 *   DESTROY:   an enemy site: 1 when the bot has a tool that sabotages
 *              and the site is worth it (above the floor, work in
 *              progress or a power-up running: vg_BP_Sabotage's LEVEL /
 *              WORK cases) and not shielded; else 0.
 *   CTRLTEAM:  the Foundry: its owner; a site: its team (VG_BP_TEAM_*).
 *   Outside a race every answer is "nothing to do" (0; CONSTRUCT 0 for
 *   the own site; CTRLTEAM still the owner). -1 for an unknown question
 *   or a NULL q.
 */
int vg_BP_BotAnswer(int what, const vg_bp_botq_t *q);

/* Phase 3 (rig after PR #37, coordinator: raiders stall ~1000 units out,
 * no power-up interrupted): a power-up is only ever aborted by a
 * SABOTAGE, an enemy satchel or armed dynamite exploding in the site
 * (vg_BP_Sabotage) - standing in the zone does nothing. And the stock
 * dynamite fuse (30 s) equals the stock countdown (vg_mode_bp_powertime
 * 30 s): dynamite armed after the countdown began explodes after the
 * power-up already won. So an engineer sent to PLANT at a powering site
 * walks there for nothing, while the covert op's satchel is the one
 * charge that can still stop it. */
#define VG_BP_BOT_ARM_MS   4000  /* from arriving to armed: lay + arm with the pliers
                                  * (dynamite), lay + run clear + detonate (satchel)   */
#define VG_BP_BOT_RUN_UPS  300   /* bot running speed for the travel estimate (units/s;
                                  * ET g_speed 320, a path is never straighter than
                                  * the line, so this errs towards "too late")        */

/** @brief ms a bot needs for dist units at VG_BP_BOT_RUN_UPS (straight
 *         line; 0 for dist <= 0). */
int vg_BP_BotTravelMs(int dist);

/**
 * @brief 1 when a charge laid now still goes off before the power-up
 *        completes: travel + VG_BP_BOT_ARM_MS + fuse < powerLeft. Always
 *        1 while nothing powers (powerLeft <= 0: no deadline, the
 *        sabotage still knocks down a stage).
 */
int vg_BP_BotChargeInTime(int powerLeft, int fuse, int travel);

/* Which charges a PLANT goal takes (rig, PR #38 run C: an Axis covert op
 * stood unhurt at the powering site for 12 s, the strike goal live at
 * 1.7, and never laid his satchel). The stock PLANT mapgoal script
 * (mapgoal_blowuptarget.gm) reads the goal's "ExplosiveType" property
 * when the goal is created and falls back to DYNAMITE only when the game
 * gives none; goal_plant.gm then skips every goal without the satchel
 * bit for a covert op. The mode's PLANT goals came without it, so no
 * covert op ever planted at a Blueprint site (only engineers, whose
 * dynamite cannot beat a power-up). Now they carry both bits; whether a
 * tool may sabotage at all stays with the DESTROY answer (canSabotage,
 * the server's _satchel / _dynamite). The values are the script's and
 * the SDK's (ET_Config.h XPLO_TYPE_*, compile-time checked in
 * g_etbot_interface.cpp). */
#define VG_BP_BOT_XPLO_DYNAMITE 1
#define VG_BP_BOT_XPLO_SATCHEL  2
#define VG_BP_BOT_PLANT_XPLO    (VG_BP_BOT_XPLO_DYNAMITE | VG_BP_BOT_XPLO_SATCHEL)

/** @brief goal_plant.gm's explosive filter, for the tests: 1 when a
 *         PLANT goal with ExplosiveType xplo (0 = none given, the script
 *         then uses DYNAMITE) lets a covert op (satchel) or an engineer
 *         (dynamite) use it. */
int vg_BP_BotPlantAccepts(int xplo, int covertOps);

/* Phase 2: camp goals while a site's power-up runs (rig batch 1 B1:
 * bots never contested a power-up). ATTACK "raid" slots for the other
 * team, DEFEND "hold" slots for the site's team; several slots because
 * a stock camp goal seats one camper at a time. */
#define VG_BP_BOT_RAID_SLOTS 4
#define VG_BP_BOT_HOLD_SLOTS 3
/* Phase 3: one extra PLANT goal on the powering site for the other team,
 * the "strike". It answers like the fixed PLANT goal on the same anchor
 * (DESTROY, so only a bot whose charge is ready and in time takes it)
 * but has the highest priority of all the mode's goals: a covert op with
 * a satchel drops everything, even a salvage load, to stop the
 * power-up - the one move that can still turn the race. */
#define VG_BP_BOT_STRIKE_SLOTS 1
#define VG_BP_BOT_CAMP_SLOTS (VG_BP_BOT_RAID_SLOTS + VG_BP_BOT_HOLD_SLOTS + VG_BP_BOT_STRIKE_SLOTS)

/* The role of a camp slot (vg_BP_BotCampSlot *raid). */
#define VG_BP_CAMP_HOLD    0   /* DEFEND for the site's team               */
#define VG_BP_CAMP_RAID    1   /* ATTACK for the other team                */
#define VG_BP_CAMP_STRIKE  2   /* PLANT for the other team (phase 3)       */

/** @brief 1 while a site's camp goals should exist: a race runs (ACTIVE /
 *         OVERTIME) and the site's power-up countdown runs. */
int vg_BP_BotCampWanted(int phase, int powering);

/**
 * @brief Camp slot k (0 .. VG_BP_BOT_CAMP_SLOTS-1) of the site of side:
 *        *raid the VG_BP_CAMP_* role (RAID = ATTACK for the other team,
 *        HOLD = DEFEND for the site's team, STRIKE = PLANT for the other
 *        team; the slots come in that order); *team the VG_BP_TEAM_*
 *        using it; *num the slot's number
 *        within its role (1-based, part of the goal tag). Returns 0 (and
 *        sets nothing) for a bad side or k.
 */
int vg_BP_BotCampSlot(int side, int k, int *raid, int *team, int *num);

/* The defender cap (coordinator balance call after rig PR #36: 6 of 6
 * owner bots stood in the zone of a powering site and the raid never got
 * in). The stock camp goal lets 2 bots walk to it while only 1 camps
 * (mapgoal_camp.gm MaxUsers_InProgress 2 / InUse 1), so 3 hold slots
 * pulled up to 6 bots. Now the hold slots TOGETHER take at most half of
 * the team's bots, rounded down, and never fewer than this minimum; the
 * rest keep hauling and contesting the Foundry. No cvar: a bot-only
 * balance value, not a server setting. */
#define VG_BP_BOT_DEFEND_MIN 2

/** @brief The total defenders at a powering site for a team with
 *         teamBots bots: teamBots / 2 (rounded down), at least
 *         VG_BP_BOT_DEFEND_MIN (a negative count counts as 0). */
int vg_BP_BotDefendCap(int teamBots);

/**
 * @brief MaxUsers of hold slot h (0 .. VG_BP_BOT_HOLD_SLOTS-1, the
 *        DEFEND goals in slot order) for a team with teamBots bots: the
 *        cap spread evenly over the slots, the first slots take the
 *        remainder (cap 2: 1,1,0; cap 5: 2,2,1). 0 = the slot is not
 *        given at all (and for a bad h). The slots add up to the cap.
 */
int vg_BP_BotHoldUsers(int teamBots, int h);

#endif /* VANGUARD_GAME_BG_VG_BLUEPRINT_H */
