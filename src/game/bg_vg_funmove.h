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
 * bg_vg_funmove.h — SDK-free rules of the fun-mode movement options
 * "air control" (vg_fun_aircontrol*) and "crouch slide" (vg_fun_slide*).
 * Owner-approved concept 2026-12-08: "fun movement options (air
 * control, crouch slide)"; cup stays stock movement.
 *
 * The two features in one paragraph each (long form: docs/VG_FUN_MODE.md)
 * ---------------------------------------------------------------------
 * Air control: while airborne the player's air acceleration is
 * vg_fun_aircontrol_accel instead of the stock 1.0, and the horizontal
 * velocity turns towards the direction the movement keys ask for at
 * vg_fun_aircontrol_turn per second, without changing its length. You
 * can steer a jump or a fall instead of flying a fixed arc.
 *
 * Crouch slide: pressing crouch while sprinting forward on the ground
 * (at least vg_fun_slide_minspeed fast) starts a slide: the horizontal
 * speed jumps up by vg_fun_slide_boost (never above sprint speed +
 * boost, so landing speed or air control cannot be stacked), and for
 * vg_fun_slide_time ms the ground friction is scaled by
 * vg_fun_slide_friction, so the speed decays slowly. The slide ends
 * early when the player stands up, jumps, goes prone, climbs a ladder or
 * swims (a short airtime over a bump does not end it; in the air the
 * slide changes nothing). Then vg_fun_slide_cooldown ms must pass
 * before the next slide, and the player must have stood up in between
 * - holding crouch never chains slides. Landing from a jump with crouch
 * held while sprinting forward also starts a slide (same rules).
 *
 * Why an SDK-free core
 * --------------------
 * Both features change pmove, which runs on the server AND in cgame's
 * prediction. A single number that differs between the two makes the
 * client predict a different path and the server correct it every
 * snapshot (visible jitter, cg_showmiss). So every value is decided
 * once, on the server, clamped here, and sent to cgame as ONE packed
 * integer string ("vgmv" in CS_VG_FUN). qagame's pmove does not read
 * the cvars itself: it decodes the very string it published
 * (vg_FunMove_PmPacked), so both sides parse the same digits with the
 * same function. Integers only (floats are sent x100): no %g rounding
 * can make the two sides differ. The key is absent while vg_fun is 0,
 * both features are off, or the game mode Trickjump runs (records must
 * be comparable with stock movement), so a cup server's CS_VG_FUN is
 * byte-identical to before.
 *
 * C90 and only <string.h>/<math.h>, so tests/funmove/test_vg_funmove.c
 * pins every rule with a plain compiler; cgame and qagame compile the
 * same file (ETLSources.cmake globs src/game/bg_*.c into both).
 *
 * Slide state in the playerState
 * ------------------------------
 * stats[STAT_VG_SLIDE] (bg_public.h): > 0 = sliding, ms left; < 0 =
 * cooldown, ms left (negated), and -1 after the cooldown while crouch
 * is still held; 0 = ready. A slide starts on the first ground step in
 * which a ready player is ducked and sprinting - deliberately NOT only
 * in the exact step of the crouch press: running downhill a player is
 * airborne for single steps all the time, and a press that fell into
 * such a step was lost (rig test on oasis, first version). The -1
 * "stand up first" state gives the same "one press, one slide" rule
 * without needing the press itself. The counter runs with the command
 * time in pmove, so prediction replays it exactly like the server.
 * stats[] travel as signed 16-bit, hence the clamps below (slide time
 * <= 3000, cooldown <= 10000).
 *
 * Clean-room: our own design and code; no other mod's movement code
 * (slide/air-control implementations of other games or mods) was
 * looked at or used.
 */

#ifndef VANGUARD_GAME_BG_VG_FUNMOVE_H
#define VANGUARD_GAME_BG_VG_FUNMOVE_H

/** CS_VG_FUN key of the packed movement settings (vg_MV_Pack). */
#define VG_MV_CS_KEY "vgmv"

/* The settings, in the order of the table in bg_vg_funmove.c and of the
 * packed string. */
typedef enum
{
	VG_MV_AIR = 0,      /* vg_fun_aircontrol: 0 off, 1 on                          */
	VG_MV_AIR_ACCEL,    /* vg_fun_aircontrol_accel x100: air acceleration (stock 1.0) */
	VG_MV_AIR_TURN,     /* vg_fun_aircontrol_turn x100: turn rate towards the keys, 1/s */
	VG_MV_SLIDE,        /* vg_fun_slide: 0 off, 1 on                               */
	VG_MV_SLIDE_BOOST,  /* vg_fun_slide_boost: speed added at the start, units/s   */
	VG_MV_SLIDE_TIME,   /* vg_fun_slide_time: slide length, ms                     */
	VG_MV_SLIDE_FRIC,   /* vg_fun_slide_friction x100: ground friction while sliding */
	VG_MV_SLIDE_COOL,   /* vg_fun_slide_cooldown: ms from the end to the next slide */
	VG_MV_SLIDE_MIN,    /* vg_fun_slide_minspeed: horizontal speed needed, units/s */
	VG_MV_NUM_SETTINGS
} vg_mv_setting_t;

/** One setting: its cvar, the default (as the cvar string), the clamp
 *  and the fixed-point scale of the packed value (1 or 100). */
typedef struct
{
	const char *cvar;
	const char *def;
	float min;
	float max;
	int scale;
} vg_mv_def_t;

/** The decoded settings (all integers, already clamped). */
typedef struct
{
	int v[VG_MV_NUM_SETTINGS];
} vg_mv_t;

/** @brief Setting i of the table, NULL out of range. */
const vg_mv_def_t *vg_MV_Setting(int i);

/** @brief The packed integer for setting i from the cvar's float value:
 *         clamped to [min, max], times scale, rounded. */
int vg_MV_FromFloat(int i, float value);

/**
 * @brief Pack the settings into out ("a b c ..."). An all-off state
 *        (both toggles 0) packs to "" so the key disappears from the
 *        configstring. Returns 0 if out is too small (out is then "").
 */
int vg_MV_Pack(char *out, int size, const vg_mv_t *s);

/**
 * @brief Unpack; every field range-checked against the table. Garbage,
 *        an empty string or a wrong field count give 0 and an all-off
 *        state, so a broken key can only switch the features off.
 */
int vg_MV_Unpack(const char *in, vg_mv_t *s);

/** @brief Air acceleration to use while airborne (stock: 1.0). */
float vg_MV_AirAccel(const vg_mv_t *s);

/**
 * @brief Air control's turn: rotate the horizontal velocity vel[0..1]
 *        towards the unit wish direction wish[0..1] by the fraction
 *        turn * frametime (at most 1), keeping its length. Nothing
 *        happens without a wish direction, below 1 unit/s, or when the
 *        keys point backwards (dot <= 0): air control steers, it never
 *        brakes - stopping in mid-air would be a different feature.
 */
void vg_MV_AirTurn(const vg_mv_t *s, float *vel, const float *wish, float frametime);

/**
 * @brief The horizontal speed right after a slide starts: speed +
 *        boost, but never above sprintSpeed + boost (speed from a
 *        landing, a rocket or air control cannot be stacked on top) and
 *        never below the current speed (a cap never brakes).
 */
float vg_MV_SlideStartSpeed(const vg_mv_t *s, float speed, float sprintSpeed);

/**
 * @brief Advance the slide counter (stats[STAT_VG_SLIDE]) by msec.
 * @param stat   current value: > 0 sliding (ms left), < 0 cooldown (-ms left)
 *               or -1 "waiting for the player to stand up", 0 ready
 * @param msec   command time of this pmove step
 * @param keep   1 while the slide may go on (still ducked, not prone ...);
 *               0 ends a running slide now
 * @param ducked 1 while the player is ducked: a finished cooldown then
 *               waits at -1 until he stands up, so holding crouch never
 *               starts the next slide
 * @return the new value; a slide that ends turns into the cooldown
 */
int vg_MV_SlideTick(const vg_mv_t *s, int stat, int msec, int keep, int ducked);

/** @brief Ground friction factor while sliding (1.0 when not sliding). */
float vg_MV_SlideFriction(const vg_mv_t *s, int stat);

#endif /* VANGUARD_GAME_BG_VG_FUNMOVE_H */
