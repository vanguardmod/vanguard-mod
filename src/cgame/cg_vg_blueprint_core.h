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
 * cg_vg_blueprint_core.h — the SDK-free rules of the Blueprint HUD and
 * cameras (game mode vg_mode blueprint; the drawing is in
 * cg_vg_blueprint.c, the server rules and the client/server contract in
 * src/game/bg_vg_blueprint.h).
 *
 * Why a separate core: what the HUD shows is a set of small decisions on
 * plain numbers (which cg_vgBpHud bit draws what, which "own line" a
 * player gets in which spot, how full each box of the structure bar is,
 * where an off-screen marker sits on the screen edge, how the victory
 * camera circles, who sees a carrier's crate, when the limbo countdown
 * ends, how the scoreboard columns fit). Pinned by a unit test
 * (tests/blueprint_cg/test_cg_vg_blueprint.c, C90 -pedantic -Werror, 32
 * and 64 bit), they cannot silently break when the drawing changes. The
 * same split as Freeze Tag (cg_vg_freezetag_core.c). Nothing here
 * includes an SDK header; cg_vg_blueprint.c passes plain numbers in.
 *
 * What is NOT here on purpose: the zone test (vg_BP_InZone), the
 * carriers characters (vg_BP_CharCarry / vg_BP_CSCarry) and the round
 * score (vg_BP_RoundScore) live in the shared rules core
 * src/game/bg_vg_blueprint.c, which the cgame compiles too. A second
 * copy here could drift from the server's numbers (the HUD would say
 * "in the zone" where the server says no, the scoreboard would add up
 * differently from the games.log "score" line).
 *
 * C90, only <math.h> (the marker direction and the camera circle).
 */

#ifndef VANGUARD_CGAME_CG_VG_BLUEPRINT_CORE_H
#define VANGUARD_CGAME_CG_VG_BLUEPRINT_CORE_H

/* ------------------------------------------------------------------ */
/* cg_vgBpHud bits (client cvar, archived, default 63; CONCEPT        */
/* "Client cvars")                                                    */
/* ------------------------------------------------------------------ */

#define CG_VGBP_HUD_BARS      1   /* the top bars: both structures, the Foundry, the clock */
#define CG_VGBP_HUD_OWN       2   /* the own line: carrying, capturing, building, ...      */
#define CG_VGBP_HUD_MARKERS   4   /* world markers (Foundry / your site / enemy site)      */
#define CG_VGBP_HUD_OUTLINES  8   /* zone outlines in the 3D view                          */
#define CG_VGBP_HUD_FEED     16   /* the event lines in the chat area                      */
#define CG_VGBP_HUD_CAM      32   /* the victory camera at the end of a race              */
#define CG_VGBP_HUD_ALL      63
#define CG_VGBP_HUD_DEFAULT  "63"

/**
 * @brief The cg_vgBpHud value the HUD uses: negative = 0 (nothing),
 *        otherwise only the six known bits (a typo like 127 means
 *        "everything", 64 means "nothing"; never a bit a later version
 *        might give another meaning).
 */
int CG_VGBpCore_HudBits(int cvarValue);

/* ------------------------------------------------------------------ */
/* Clock                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Whole seconds until endMs, rounded UP (a countdown shows "1"
 *        until the very end, like the stock timers), 0 when endMs is 0
 *        (open) or already past.
 */
int CG_VGBpCore_SecsLeft(int endMs, int nowMs);

/**
 * @brief "m:ss" for secs (negative = 0): "0:07", "12:41", "120:00".
 *        Always terminated; a buffer below 6 bytes gets "" (the caller
 *        uses 16).
 */
void CG_VGBpCore_Clock(int secs, char *out, int size);

/**
 * @brief The flashing of "POWERING UP": 1 during the first two thirds of
 *        every period, 0 in the last third (readable, yet clearly
 *        blinking). periodMs <= 0 = always 1.
 */
int CG_VGBpCore_Blink(int nowMs, int periodMs);

/** Blink period of the power-up warning, ms. */
#define CG_VGBP_BLINK_MS  900

/* ------------------------------------------------------------------ */
/* Top bars                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief How full box `box` (0 .. stages-1) of a structure bar is, in
 *        per mille: completed stages are full, the stage being built
 *        shows its coarse progress (prog20 = 0..20, 5 % steps from the
 *        configstring), later ones are empty. The last box is the
 *        power-on: while the countdown runs it shows powerPermille (the
 *        part of the countdown already survived), otherwise its arm
 *        progress like any stage. Bad input (stages < 1, box out of
 *        range) gives 0.
 */
int CG_VGBpCore_BoxFill(int box, int level, int prog20, int stages, int powering, int powerPermille);

/**
 * @brief The part of a countdown already done, per mille: 0 at startMs,
 *        1000 at endMs. Bad or open values (end <= start, a zero) give
 *        0; clamped to 0..1000.
 */
int CG_VGBpCore_Permille(int startMs, int endMs, int nowMs);

/**
 * @brief The Foundry capture as seen by one team, in percent: the
 *        meter runs from -10 (Axis owns) to +10 (Allies own) in 10 %
 *        steps. team 1 = Axis, 2 = Allies; any other team gets 0.
 */
int CG_VGBpCore_CapturePct(int meter10, int team);

/**
 * @brief Percent of the stock cursor-hint bar (serverCursorHintVal,
 *        0..255, the value ET's own construction bar shows), rounded
 *        DOWN so "100 %" appears only when the stage is complete.
 */
int CG_VGBpCore_HintPct(int hintVal);

/* ------------------------------------------------------------------ */
/* Own line                                                           */
/* ------------------------------------------------------------------ */

/* What the own line says (CG_VGBpCore_OwnLine). */
#define CG_VGBP_OWN_NONE       0
#define CG_VGBP_OWN_CARRYING   1   /* "Carrying 2/3 salvage - bring it to your build site"   */
#define CG_VGBP_OWN_CAPTURING  2   /* "Capturing the Foundry 60%"                             */
#define CG_VGBP_OWN_BUILDING   3   /* "Building: Antenna 45%" (also the power-on arm)          */
#define CG_VGBP_OWN_NOSALVAGE  4   /* "Not enough salvage: 4/5"                                */
#define CG_VGBP_OWN_NOCHARGE   5   /* "Charge empty"                                           */
#define CG_VGBP_OWN_BUILDHINT  6   /* "Use your pliers to build: Antenna"                      */
#define CG_VGBP_OWN_ENEMYSITE  7   /* "Enemy build site: plant a satchel or dynamite"          */
#define CG_VGBP_OWN_SHIELDED   8   /* "Shielded - this build site was just sabotaged"          */

/** Everything the own-line rule needs, as plain numbers (1 = yes). */
typedef struct
{
	int play;          /* a race runs (ACTIVE or OVERTIME)                       */
	int team;          /* 1 Axis, 2 Allies (anything else: no line)              */
	int alive;         /* health > 0, not in limbo                               */
	int engineer;      /* class engineer                                         */
	int covert;        /* class covert ops                                       */
	int disguised;     /* a disguised covert does not count in the Foundry       */
	int carried;       /* salvage carried now                                    */
	int inFoundry;     /* inside the Foundry zone                                */
	int inOwnSite;     /* inside the own build site                              */
	int inEnemySite;   /* inside the enemy build site                            */
	int foundryOwner;  /* 0 none, 1 Axis, 2 Allies                               */
	int level;         /* own site: completed stages                             */
	int stages;        /* stages incl. the power-on (S)                          */
	int bank;          /* own site: banked salvage                               */
	int nextCost;      /* own site: cost of the next stage (0 for the power-on) */
	int powering;      /* own site: the power-up countdown runs                  */
	int building;      /* the server flags this player as a builder this moment  */
	int chargeOk;      /* the engineer's charge bar allows building              */
	int satchel;       /* satchels sabotage (server setting)                     */
	int dynamite;      /* dynamite sabotages (server setting)                    */
	int enemyShielded; /* the enemy site is shielded right now                   */
} cg_vgbp_own_t;

/**
 * @brief Which own line to show (CG_VGBP_OWN_*). The rules, in order:
 *        no race or not alive: none; an engineer in his own site:
 *        building, else (structure not finished) too little salvage,
 *        else charge empty, else the build hint (nothing once the
 *        power-up runs: the structure is complete, the team defends);
 *        in the Foundry while the own team does not own it and not
 *        disguised: capturing; carrying salvage: carrying; in the enemy
 *        site with a tool that sabotages (covert + satchels, engineer +
 *        dynamite): shielded or the sabotage hint; otherwise none.
 */
int CG_VGBpCore_OwnLine(const cg_vgbp_own_t *in);

/* ------------------------------------------------------------------ */
/* World markers                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Where a world point appears on the 2D screen, and where its
 *        edge arrow goes when it does not.
 *
 * The caller passes the point's offset from the eye in view axes: fwd
 * (along the view), left (ET's viewaxis[1] points left) and up; tanX /
 * tanY = tan(fov / 2); (cx, cy) the screen centre in virtual units.
 * On screen (in front, inside the margin box): *sx / *sy is the point,
 * return 1. Otherwise: the point on the margin box in the direction of
 * the target (behind the player: the side it is on, straight behind:
 * the bottom edge), *angle the arrow direction in degrees (0 = right,
 * 90 = down, screen coordinates), return 0.
 *
 * @param margin distance of the arrow box from the screen edge
 */
int CG_VGBpCore_Project(float fwd, float left, float up, float tanX, float tanY, float cx, float cy, float margin,
                        float *sx, float *sy, float *angle);

/* ------------------------------------------------------------------ */
/* Victory camera                                                     */
/* ------------------------------------------------------------------ */

/* The circle around the winning site (CONCEPT 2.9 "Victory camera"):
 * 300 units out and 150 up, the intermission camera's numbers, one full
 * turn in 24 s (the 10 s END banner shows a slow third of it). */
#define CG_VGBP_CAM_RADIUS    300.f
#define CG_VGBP_CAM_HEIGHT    150.f
#define CG_VGBP_CAM_DEG_S     15.f

/**
 * @brief The camera position on the circle elapsedMs after it started:
 *        centre + (cos a, sin a) * radius + height, a = startYaw +
 *        elapsed * degPerSec, and the yaw that looks back at the centre
 *        (a + 180, normalised to 0..360). elapsedMs < 0 counts as 0.
 */
void CG_VGBpCore_OrbitPos(const float centre[3], int elapsedMs, float radius, float height, float degPerSec,
                          float startYaw, float out[3], float *yaw);

/**
 * @brief How far to lift a blocked camera (the trace from the site to the
 *        wanted point ended at fraction < 1): the shorter the free
 *        part, the higher, up to the full height again, so the camera
 *        looks down into the site over the obstacle. 0 for fraction >= 1.
 */
float CG_VGBpCore_CamLift(float fraction, float height);

/* ------------------------------------------------------------------ */
/* Carriers                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Does the viewer see a carrier's crate (and its sprite)?
 *        vis = the server's vg_mode_bp_carriervisible: 0 nobody, 1 team
 *        mates, 2 everybody. A spectator sees what the players of both
 *        teams see between them (he is nobody's enemy).
 */
int CG_VGBpCore_CarrierVisible(int vis, int sameTeam, int spectator);

/* ------------------------------------------------------------------ */
/* Limbo                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief "Deploying in N" for the mode's own respawn delay: -1 = use the
 *        stock text (respawnS < 0 = the map's waves, or the time the
 *        player went down is unknown: downAtMs <= 0), else the seconds
 *        left, rounded up, never below 0.
 */
int CG_VGBpCore_DeploySecs(int respawnS, int downAtMs, int nowMs);

/* ------------------------------------------------------------------ */
/* Scoreboard                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Built stages as "2.7" (tenths, rounded) from per mille.
 *        Always terminated; at most 7 characters before the end.
 */
void CG_VGBpCore_BuiltText(int builtPermille, char *out, int size);

/**
 * @brief How many Blueprint columns fit into a team card: 3 (built,
 *        hauled, sabotages) when the name keeps at least minName units
 *        after them, else 1 (the round score), else 0.
 * @param room the width between the name's start and the next column
 */
int CG_VGBpCore_ScoreColumns(float room, float colW, float minName);

/* ------------------------------------------------------------------ */
/* Layout: keeping clear of other HUD parts (rig batch 1, C1-C3)      */
/* ------------------------------------------------------------------ */

/** A screen rectangle (virtual 640x480 units, widescreen-extended). */
typedef struct
{
	float x, y, w, h;
} cg_vgbp_rect_t;

/** @brief 1 when the two rectangles share any area (touching edges do not count). */
int CG_VGBpCore_Overlap(const cg_vgbp_rect_t *a, const cg_vgbp_rect_t *b);

/**
 * @brief Where the top panel goes when an obstacle (the compass, the
 *        expanded command map; both sit at the top right) is in its way:
 *        unchanged when they do not overlap; else moved left so its
 *        right edge keeps gap units from the obstacle. Returns the new
 *        left edge, or -1 when even that would put it left of minX (the
 *        panel does not fit beside the obstacle).
 */
float CG_VGBpCore_DodgeLeft(const cg_vgbp_rect_t *panel, const cg_vgbp_rect_t *obstacle, float gap, float minX);

/**
 * @brief World-marker labels that would cover each other (the Foundry
 *        and a site in one line of sight, rig C3): moves r up by step
 *        until it overlaps none of the n placed labels, at most
 *        maxSteps times (then it stays where the last step left it).
 *        Returns the number of steps taken.
 */
int CG_VGBpCore_Declutter(const cg_vgbp_rect_t *placed, int n, cg_vgbp_rect_t *r, float step, int maxSteps);

#endif /* VANGUARD_CGAME_CG_VG_BLUEPRINT_CORE_H */
