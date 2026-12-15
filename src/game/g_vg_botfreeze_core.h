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
 * g_vg_botfreeze_core.h — bot freeze (vg_bot_freeze), the SDK-free part.
 *
 * What it is: a TEST / PRACTICE switch for the server operator. The owner
 * asked for bots that stand still and do not shoot, as targets for aim
 * tests (iron sights, aiming, hit registration). Omni-bot itself has no
 * "freeze" or "hold fire" command (its commands.gm only knows moveskill,
 * difficulty ...), and the !bot command of the admin system only changes
 * the bot population. So the game module filters the bots' own commands:
 *
 *   bit 1  VG_BF_MOVE  no forward / side / up movement, no jump, crouch,
 *                      prone, sprint or lean; a prone bot stands up
 *   bit 2  VG_BF_FIRE  hold fire: no attack, alt-fire, reload, "use"
 *                      (which also mounts guns); a shot that was already
 *                      on its way (panzer delay, cooked grenade, dynamite
 *                      in hand) is cancelled, not fired
 *   bit 4  VG_BF_TURN  the view stays where it was when the freeze began
 *                      (per life: a respawned bot keeps its spawn view)
 *
 * 3 = standing targets that still look around, 7 = statues.
 *
 * Why the usercmd and not Omni-bot: filtering the command right before
 * the game runs it (ClientThink) leaves Omni-bot completely untouched -
 * it keeps thinking, choosing goals and "pressing buttons", the game
 * simply does not carry them out. Setting the cvar back to 0 therefore
 * resumes normal play at once, with no state to restore in Omni-bot.
 *
 * Why a separate SDK-free core: the decision "which bits of this command
 * survive" is the whole feature and must be provably right for every
 * bit and combination, for bots and humans, on freeze and unfreeze. The
 * core takes plain integers (no usercmd_t, no gentity_t), so
 * tests/botfreeze/test_vg_botfreeze.c can check it without the engine.
 * The game glue (g_vg_botfreeze.c) copies the usercmd fields in and out
 * and checks at compile time that the button bits below equal the
 * engine's (q_shared.h).
 *
 * C90: compiled into qagame (C_STANDARD 90) and into the unit test.
 */

#ifndef VANGUARD_GAME_G_VG_BOTFREEZE_CORE_H
#define VANGUARD_GAME_G_VG_BOTFREEZE_CORE_H

/* ------------------------------------------------------------------ */
/* The mask (cvar vg_bot_freeze)                                       */
/* ------------------------------------------------------------------ */

#define VG_BF_MOVE      1   /* bots do not move                         */
#define VG_BF_FIRE      2   /* bots hold fire                           */
#define VG_BF_TURN      4   /* bots do not turn                         */
#define VG_BF_ALL       7   /* every bit                                */

/* The two presets the admin page and "!bot freeze targets|statues"
 * offer. "on" means TARGETS: it is what the owner asked for ("bots that
 * do not move and do not shoot"); STATUES adds the frozen view. */
#define VG_BF_TARGETS   (VG_BF_MOVE | VG_BF_FIRE)
#define VG_BF_STATUES   VG_BF_ALL

/* ------------------------------------------------------------------ */
/* usercmd button bits                                                 */
/* ------------------------------------------------------------------ */

/* The engine's values (src/qcommon/q_shared.h). Repeated here so the
 * core needs no SDK header; g_vg_botfreeze.c fails to compile if any of
 * them ever differs from the engine's. */
#define VG_BF_BUTTON_ATTACK      1
#define VG_BF_BUTTON_WALKING     16
#define VG_BF_BUTTON_SPRINT      32
#define VG_BF_BUTTON_ACTIVATE    64
#define VG_BF_WBUTTON_ATTACK2    1
#define VG_BF_WBUTTON_RELOAD     8
#define VG_BF_WBUTTON_LEANLEFT   16
#define VG_BF_WBUTTON_LEANRIGHT  32
#define VG_BF_WBUTTON_PRONE      128

/* The engine's usercmd range for forwardmove / rightmove / upmove
 * (signed char, Omni-bot's glue uses +-127). */
#define VG_BF_MOVE_MAX           127

/* ------------------------------------------------------------------ */
/* Types                                                               */
/* ------------------------------------------------------------------ */

/* The parts of a usercmd_t the filter may change (copied in and out by
 * the glue). */
typedef struct
{
	int buttons;      /* BUTTON_*                                      */
	int wbuttons;     /* WBUTTON_*                                     */
	int forwardmove;  /* -127..127                                     */
	int rightmove;    /* -127..127                                     */
	int upmove;       /* -127..127 (> 0 jump, < 0 crouch)              */
	int doubleTap;    /* DT_* double-tap moves                         */
} vg_bf_cmd_t;

/* What the filter needs to know about the client this frame. */
typedef struct
{
	int   isBot;        /* SVF_BOT: humans are never filtered          */
	int   alive;        /* in a team, not dead, not in limbo: a dead or
	                     * wounded bot keeps its input so tapping out,
	                     * respawning and being revived work as always */
	int   prone;        /* EF_PRONE                                     */
	int   mounted;      /* on an emplaced MG42, AA gun or tank          */
	int   shotPending;  /* weaponDelay or grenadeTimeLeft running: a
	                     * shot / throw that fires even after the
	                     * button is let go                             */
	int   life;         /* identity of this life (changes on every
	                     * spawn and for a new client in the slot)      */
	float view[3];      /* the view the bot asks for this frame
	                     * (pitch, yaw, roll in degrees)                */
	float lastView[3];  /* the view the bot had before this frame: the
	                     * one other players saw, and the one a turn
	                     * freeze keeps                                 */
} vg_bf_in_t;

/* Per bot slot, kept by the glue between frames. */
typedef struct
{
	int   captured;     /* 1 while angles[] is this life's frozen view */
	int   life;         /* vg_bf_in_t.life of the capture              */
	float angles[3];
} vg_bf_state_t;

/* What the glue has to do besides copying the command back. */
typedef struct
{
	int   setView;      /* 1: put the view to view[] (SetClientViewAngle) */
	float view[3];
	int   cancelShot;   /* 1: drop the pending shot (weaponDelay and
	                     * grenadeTimeLeft to 0) before pmove fires it */
	int   dismount;     /* 1: get off the MG42 / AA gun / tank (the
	                     * stock "use" dismount)                        */
	int   filtered;     /* 1: the freeze applied to this command        */
} vg_bf_out_t;

/* ------------------------------------------------------------------ */
/* Functions                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief The mask that applies for a value: clamped to 0..7 (a negative
 *        value is 0 = off, anything above 7 is 7 = every bit).
 *
 * Why a clamp and not "ignore the unknown bits": "!bot freeze" clamps
 * out-of-range numbers like every other !bot number (docs/ADMIN.md
 * "Security": clamped rather than refused, and the reply says so), and
 * the cvar must give the same result for the same number - "9" meaning
 * "statues" by command but "no movement" by rcon would be a trap. The
 * glue writes the clamped value back into the cvar and says so in the
 * console.
 */
int vg_BotFreeze_Normalize(int value);

/**
 * @brief The English phrase for the active bits, e.g. "no movement, hold
 *        fire" (marked with VG_N_ in the .c file, so the German catalogue
 *        has every one of the seven whole phrases - never glued from
 *        parts, docs/I18N.md). "" for 0.
 */
const char *vg_BotFreeze_Phrase(int mask);

/**
 * @brief Filter one command.
 *
 * Unchanged for humans, for mask 0 and for a bot that is not alive (so a
 * dead bot can tap out and respawn - and respawns frozen). For a living
 * bot:
 *   VG_BF_MOVE  movement, jump/crouch, sprint/walk, lean, double taps and
 *               "use" cleared; prone cleared, or SET while the bot lies
 *               prone (the stock "get up" press: frozen bots stand);
 *   VG_BF_FIRE  attack, alt-fire, reload and "use" cleared; cancelShot
 *               when a shot is pending;
 *   MOVE|FIRE   dismount when mounted;
 *   VG_BF_TURN  setView with the view captured on the first frozen frame
 *               of this life (from lastView); without VG_BF_MOVE the
 *               movement is turned so the bot still walks where it
 *               wanted to (vg_BotFreeze_Rotate).
 * When the TURN bit is off (or the bot is not alive, or a new life
 * begins) the capture is dropped, so the next freeze captures afresh.
 *
 * @param mask  the normalised vg_bot_freeze
 * @param in    the client's state (not changed)
 * @param cmd   the command, changed in place
 * @param st    this slot's state, may be updated
 * @param out   receives the extra work for the glue (always written)
 */
void vg_BotFreeze_Filter(int mask, const vg_bf_in_t *in, vg_bf_cmd_t *cmd, vg_bf_state_t *st, vg_bf_out_t *out);

/**
 * @brief Turn a forward / right move made for the view yaw fromYaw into
 *        the same world direction for the view yaw toYaw.
 *
 * Omni-bot computes forwardmove / rightmove against the yaw it WANTS to
 * look at. While the view is frozen the game moves the bot along the
 * FROZEN yaw, so without this a turn-frozen bot would walk sideways or
 * backwards. Result rounded and clamped to +-VG_BF_MOVE_MAX.
 */
void vg_BotFreeze_Rotate(int *forward, int *right, float fromYaw, float toYaw);

/**
 * @brief 1 if a client command Omni-bot issues for a bot must be dropped.
 *
 * Omni-bot's CheckStuck goal (et/scripts/goals/goal_checkstuck.gm) sends
 * "kill" after a bot that wants to walk has not moved for about 5 s:
 * every move-frozen bot would kill itself every few seconds. "kill" is
 * therefore dropped while VG_BF_MOVE is set. Everything else (team,
 * class, chat ...) passes. Case-insensitive, leading blanks ignored.
 */
int vg_BotFreeze_BlockCommand(int mask, const char *cmd);

/**
 * @brief 1 if a living bot counts as active for g_inactivity.
 *
 * A bot that is not allowed to move or shoot never sends what the
 * inactivity timer looks for, and the timer would move it to the
 * spectators (Omni-bot then loses it, docs/ADMIN.md "!put"). It stands
 * still on the operator's order, so it is not idle.
 */
int vg_BotFreeze_KeepsActive(int mask, int isBot, int alive);

#endif /* VANGUARD_GAME_G_VG_BOTFREEZE_CORE_H */
