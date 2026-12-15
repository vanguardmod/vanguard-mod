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
 * cg_vg_freezetag_core.h — the SDK-free rules of the Freeze Tag HUD and
 * camera (game mode vg_mode freezetag; the drawing is in
 * cg_vg_freezetag.c, the server rules in src/game/bg_vg_freezetag.c).
 *
 * Why a separate core: the HUD decisions (which cg_vgFtHud bit shows
 * what, what the thaw bar says, which body gets a marker, how the
 * orbit camera turns and zooms) are pure arithmetic on plain numbers.
 * Pinned by a unit test (tests/freezetag_cg/test_cg_vg_freezetag.c,
 * C90 -pedantic -Werror, 32 and 64 bit), they cannot silently break
 * when the drawing code changes. The same split as the poison vignette
 * (cg_vg_poison_core.c). Nothing here includes an SDK header;
 * cg_vg_freezetag.c passes plain numbers in.
 *
 * C90, only <math.h> (the orbit position needs sin/cos).
 */

#ifndef VANGUARD_CGAME_CG_VG_FREEZETAG_CORE_H
#define VANGUARD_CGAME_CG_VG_FREEZETAG_CORE_H

/* ------------------------------------------------------------------ */
/* cg_vgFtHud bits (client cvar, archived, default 7)                 */
/* ------------------------------------------------------------------ */

#define CG_VGFT_HUD_BAR      1   /* the thaw bar under the crosshair (frozen and thawer) */
#define CG_VGFT_HUD_OVERLAY  2   /* the frost veil and the "You are FROZEN" text          */
#define CG_VGFT_HUD_TEAM     4   /* the "Axis 4/6 standing" line under the mode line     */
#define CG_VGFT_HUD_ALL      7
#define CG_VGFT_HUD_DEFAULT  "7"

/**
 * @brief The cg_vgFtHud value the HUD uses: negative = 0 (nothing),
 *        otherwise only the three known bits (a typo like 15 means
 *        "everything", 8 means "nothing", never a bit a later version
 *        might give another meaning).
 */
int CG_VGFtCore_HudBits(int cvarValue);

/* ------------------------------------------------------------------ */
/* Thaw bar                                                           */
/* ------------------------------------------------------------------ */

/* Who the bar is for (CG_VGFtCore_Bar). */
#define CG_VGFT_BAR_NONE     0   /* no bar                                   */
#define CG_VGFT_BAR_FROZEN   1   /* the shown player is frozen: own progress */
#define CG_VGFT_BAR_THAWER   2   /* the shown player thaws a body            */

/** A full bar in the stat's units (VG_FT_SHOWN_FULL in bg_vg_freezetag.h). */
#define CG_VGFT_BAR_FULL     1000

/**
 * @brief Decode the two Freeze Tag stats of the shown player into a bar.
 *
 * The server contract (bg_vg_freezetag.h, "playerState contract"):
 *   frozen (the STAT_VG_FT_FROZEN bit): STAT_VG_FT = own progress 0..1000;
 *   thawer: STAT_VG_FT = -progress (-1000..0) and STAT_VG_FT_AUX = target
 *           slot + 1 (> 0 marks a thawer even at 0 %).
 * The frozen bit wins (a frozen player is never a thawer). Values out of
 * range are clamped, so a bad snapshot can never draw a bar wider than
 * its frame.
 *
 * @param frozen   1 = the shown player has the STAT_VG_FT_FROZEN bit
 * @param stat     stats[STAT_VG_FT]
 * @param aux      stats[STAT_VG_FT_AUX]
 * @param permille out: the progress 0..1000 (0 for BAR_NONE); may be NULL
 * @return CG_VGFT_BAR_*
 */
int CG_VGFtCore_Bar(int frozen, int stat, int aux, int *permille);

/**
 * @brief The whole percent the bar text shows: rounded DOWN, so "100 %"
 *        appears only for a really full bar (the frame the body thaws)
 *        and never while it still needs a moment. Clamped 0..100.
 */
int CG_VGFtCore_Percent(int permille);

/**
 * @brief Move the drawn bar towards the server's value by one frame.
 *
 * The stat arrives with the snapshots (20 Hz on a default server), so a
 * 3 s thaw would climb in visible 1.7 % steps. The drawn value follows
 * the target smoothly instead: each frame it closes dtMs /
 * CG_VGFT_BAR_TAU_MS of the gap (rounded up, so it always arrives and
 * never stalls one per mille short), which lags the server by about
 * one snapshot and never overshoots. A big drop (the bar decayed while
 * nobody was near, a thawer moved to another body) is drawn at once:
 * an animated fall would look like progress being "used up". A
 * negative or huge frame time (demo seek, map change, menu pause)
 * snaps to the target too.
 *
 * @param shown  the value drawn last frame (0..1000)
 * @param target the decoded server value (0..1000)
 * @param dtMs   ms since the last frame
 * @return the value to draw this frame (0..1000)
 */
int CG_VGFtCore_BarSmooth(int shown, int target, int dtMs);

/** Catch-up time constant of the drawn bar, ms (about one snapshot at 20 Hz). */
#define CG_VGFT_BAR_TAU_MS    60
/** A drop larger than this (per mille) is drawn at once, not animated. */
#define CG_VGFT_BAR_SNAP_DROP 150
/** A frame longer than this (ms) snaps the drawn bar to the target. */
#define CG_VGFT_BAR_STALE_MS  250

/* ------------------------------------------------------------------ */
/* Frozen overlay                                                     */
/* ------------------------------------------------------------------ */

/** Fade-in time of the frost veil after the freeze, ms. */
#define CG_VGFT_VEIL_FADE_MS   500
/** One slow "breath" of the veil, ms (the ice looks alive, not static). */
#define CG_VGFT_VEIL_PULSE_MS  3000
/** Strongest alpha of the full-screen veil: the world stays clearly visible. */
#define CG_VGFT_VEIL_ALPHA     0.16f
/** Pulse depth: the alpha swings between (1 - depth) and 1 of the faded value. */
#define CG_VGFT_VEIL_DEPTH     0.25f

/**
 * @brief Alpha of the full-screen frost veil.
 *
 * Linear fade-in over CG_VGFT_VEIL_FADE_MS from the moment the player
 * froze (sinceMs = 0), so the freeze reads as "ice creeps over the
 * screen" and not as a flash; then a gentle pulse. At most
 * CG_VGFT_VEIL_ALPHA: the frozen player must still see who comes to
 * thaw him. A negative sinceMs (clock jumped back) counts as 0.
 *
 * @param sinceMs ms since the shown player froze (cgame's own record)
 * @param timeMs  cg.time, drives the pulse
 * @return 0..CG_VGFT_VEIL_ALPHA
 */
float CG_VGFtCore_VeilAlpha(int sinceMs, int timeMs);

/* ------------------------------------------------------------------ */
/* Markers                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Does the shown player get the revive sprite over this body
 *        (cg_players.c) although he is no medic?
 *
 * Only while Freeze Tag runs with vg_mode_ft_markers 1 (the server's
 * VG_FT_CSF_MARKERS flag), for a body the server lists as FROZEN, of
 * his own team, while he stands himself (the stock medic rule: a
 * downed medic gets no icons either). Medics keep their stock icon in
 * every case; this only adds the other classes.
 *
 * @param modeOn       Freeze Tag's "vgf" is present (the mode runs)
 * @param markersFlag  VG_FT_CSF_MARKERS is set
 * @param targetFrozen the body's slot is VG_FT_ST_FROZEN
 * @param sameTeam     body and shown player are on the same team
 * @param viewerAlive  the shown player's health > 0
 * @return 1 = draw the sprite
 */
int CG_VGFtCore_Marker(int modeOn, int markersFlag, int targetFrozen, int sameTeam, int viewerAlive);

/* ------------------------------------------------------------------ */
/* Waiting for the next round (late join)                             */
/* ------------------------------------------------------------------ */

/* How long a player must have waited in limbo, outside the round,
 * before "You join the next round" shows (ms). With vg_mode_ft_latejoin
 * 1 the server spawns such a player (frozen) within a frame or two;
 * the client cannot see that cvar, so the short wait keeps the text
 * from flashing up for those frames. With _latejoin 0 (the default)
 * he waits for the whole round, and one second is nothing. */
#define CG_VGFT_WAIT_GRACE_MS 1000

/**
 * @brief Does the player wait for the next round (the stock "Deploying
 *        in N seconds" never comes true for him)?
 *
 * A player who joined a team while a round runs, or left the round and
 * came back (the server's slot state '-' or 'o'), is held in limbo
 * until the next countdown (_latejoin 0). The stock follow text then
 * counts reinforcement waves that do not exist in Freeze Tag; this
 * rule says when cg_vg_freezetag.c shows "You join the next round"
 * instead (the stock countdown itself is hidden for every limbo player
 * of a round, CG_VG_FT_HideStockDeploy).
 *
 * @param playPhase the mode's phase is PLAY (in END the round banner's
 *                  "next round in N" says it already)
 * @param onTeam    the client's own team is Axis or Allies (a spectator
 *                  waits for nothing)
 * @param inLimbo   the snapshot has PMF_LIMBO (not spawned)
 * @param inRound   the client's OWN slot is ALIVE or FROZEN in "vgf"
 *                  (in the round: a limbo player there spawns at once)
 * @param waitedMs  how long the other four have held, ms
 * @return 1 = show "You join the next round"
 */
int CG_VGFtCore_WaitNextRound(int playPhase, int onTeam, int inLimbo, int inRound, int waitedMs);

/* ------------------------------------------------------------------ */
/* The frozen pose (cg_players.c CG_PlayerAnimation)                  */
/* ------------------------------------------------------------------ */

/* A frozen body is ET's wounded player held down. After the fall (the
 * death animation) the stock animation script loops "fallen", the
 * wounded idle: every few seconds the body sits up and raises an arm.
 * On an ice-tinted body that breaks the "frozen" look (rig QA). The
 * rule below keeps the body still instead: the fall plays as stock,
 * then the body lies on the last frame of a death animation for as
 * long as it is frozen.
 *
 * After the fall the stock lerp frame code never runs for a frozen
 * body again, except to let a fall that is being watched end by itself
 * (KEEP). Rig QA on fb71d9c / 8cc3a06 showed why: a body first seen
 * after its fall (it came into view, it froze a second time in the same
 * spot) replayed a fall from upright. The stock lerp frame of a dead
 * player is not reset when he comes into view (CG_ResetPlayerEntity),
 * so the stock code went on from whatever pose the old lerp frame had,
 * at one animation frame per drawn frame. The wounded loop's own frames
 * are never shown either: they are not all lying poses.
 *
 * What the caller does with each answer (one answer per lerp frame,
 * legs and torso separately; cg_vg_freezetag.c CG_VG_FT_Pose):       */
#define CG_VGFT_POSE_STOCK   0   /* run the stock lerp frame with the server's animation        */
#define CG_VGFT_POSE_KEEP    1   /* run it with the death animation it is on: a fall seen now
                                  * plays to its end and stays on its last frame (the stock code
                                  * holds a finished non-looping animation there), whatever the
                                  * server asks for now                                         */
#define CG_VGFT_POSE_HOLD    2   /* do not run it: pin the (lying) frame it shows               */
#define CG_VGFT_POSE_END     3   /* do not run it: put it on the last frame of a death
                                  * animation (CG_VGFtCore_EndTarget says which one) at once    */

/* The stock convention of the animation files (human_base.anim:
 * "Priorities by convention: 99 - death"): every death animation, and
 * nothing else a living player plays, has priority 99. All of them end
 * on the same lying frame, the one the "dead_corpse" pose shows (frame
 * 31: death_general 9+23-1, death_general_fast 14+18-1, death_crouch
 * 11+21-1, death_prone 13+19-1, dead_corpse 31+1-1). */
#define CG_VGFT_POSE_DEATH_PRIORITY 99

/* A lerp frame whose clock is this far behind cg.time was not run for
 * that long: the body was out of view (or never drawn). Every drawn
 * frame moves the clock of a running animation to at least "now" (and
 * HOLD sets it to "now"), so a body in view is never this far behind,
 * also not on a slow client (1 fps). */
#define CG_VGFT_POSE_STALE_MS  1000

/* A clock this far AHEAD of cg.time is as good as stale (a demo jumped
 * back): the stock code would wait for it. The stock blends set it at
 * most one animation frame (~90 ms) plus a transition ahead. */
#define CG_VGFT_POSE_AHEAD_MS  500

/**
 * @brief Is a player body drawn as a rigid frozen body?
 *
 * The one gate for everything that keeps an ice body still: the frozen
 * pose (CG_VGFtCore_Pose's "frozen") and the stock dead-body bend that
 * is switched off for it (cg_players.c CG_PlayerAngles). All of:
 *
 * @param stateOk    Freeze Tag runs and its configstring decoded
 * @param roundShown the mode's phase is PLAY or END (the bodies of a
 *                   round lie only there; outside, a stale slot state
 *                   must never hold a stock wounded body)
 * @param slotFrozen the server lists the slot as FROZEN
 * @param dead       the entity carries EF_DEAD (the thaw clears it in
 *                   the frame the revive animation starts, so a thaw is
 *                   never held even when the slot state is a snapshot late)
 * @return 1 = rigid frozen body
 */
int CG_VGFtCore_Rigid(int stateOk, int roundShown, int slotFrozen, int dead);

/**
 * @brief What to do with one lerp frame of a player model.
 *
 * In this order:
 * - not frozen: STOCK, so every living player and every wounded body
 *   outside Freeze Tag looks exactly as before;
 * - on the last frame of a death animation: HOLD, the body lies;
 * - the server asks for a death animation and the freeze is younger
 *   than it lasts: STOCK, the fall plays now;
 * - on a death animation, the lerp frame live (drawn just now): KEEP,
 *   a fall in view ends by itself (on a slow client the stock code
 *   needs longer for it than the server, which then already asks for
 *   the wounded loop; on the test rig several seconds);
 * - anything else: END. The fall is over (or happened out of view), the
 *   lerp frame is stale or on some other animation: lie down at once,
 *   no fall replayed from an old pose, no wounded loop, no "flailing"
 *   of a body that drops (one moved by the hazard rule lands from the
 *   spawn point's height): ice is rigid.
 *
 * The thaw needs nothing here: it clears EF_DEAD (frozen 0) and plays
 * the revive animation, which the stock switch blends in from the lying
 * frame (HOLD keeps the clock at "now", as a finished animation does,
 * so that blend starts at once).
 *
 * @param frozen    the body is drawn frozen (a Freeze Tag round runs,
 *                  EF_DEAD, the server's slot state FROZEN)
 * @param wantDeath the animation the server asks for has the death priority
 * @param onDeath   the lerp frame's animation has the death priority
 * @param atLast    the lerp frame shows that animation's last frame
 * @param fallOver  the body has been frozen at least as long as the
 *                  asked-for animation lasts, or since before this client
 *                  knew (CG_VGFtCore_FallOver)
 * @param stale     the lerp frame was not run for a while (CG_VGFtCore_LerpStale)
 * @return CG_VGFT_POSE_STOCK / _KEEP / _HOLD / _END
 */
int CG_VGFtCore_Pose(int frozen, int wantDeath, int onDeath, int atLast, int fallOver, int stale);

#define CG_VGFT_END_WANTED 0     /* the death animation the server asks for            */
#define CG_VGFT_END_OWN    1     /* the death animation the lerp frame is on           */
#define CG_VGFT_END_CORPSE 2     /* the character's first death animation (dead_corpse) */

/**
 * @brief Which death animation END puts the lerp frame on.
 *
 * The one the server asks for when it is one (the lerp frame then
 * matches the server, nothing switches when the server stays on it),
 * else the one the lerp frame is on, else (the server asks for the
 * wounded loop and the lerp frame has no death animation: the body
 * came into view after its fall) the corpse pose. All end on the same
 * lying frame.
 */
int CG_VGFtCore_EndTarget(int wantDeath, int onDeath);

/**
 * @brief Is the fall of a body over?
 *
 * @param frozenAt cg.time the client saw the body's slot turn FROZEN in
 *                 "vgf" (the configstring reaches every client, also
 *                 while the body is out of view); 0 = before this
 *                 client knew (it joined, the demo started, the mode
 *                 was already running): the fall is long over
 * @param now      cg.time
 * @param duration the death animation's length, ms
 * @return 1 when frozenAt is 0, in the future (a demo jumped back), or
 *         at least duration ago
 */
int CG_VGFtCore_FallOver(int frozenAt, int now, int duration);

/**
 * @brief Keep one slot's freeze record in step with its state in "vgf".
 *
 * A slot that turns FROZEN gets now (or 0 = "long ago" while known is 0,
 * i.e. at the client's first decode: joined mid-round, demo start); a
 * slot that is not FROZEN is cleared, so a second freeze of the same
 * slot in the same round gets its own time. A thaw and a new freeze
 * between two decodes (one snapshot, only by admin command) keep the
 * first time: that freeze then counts as long over, the body lies at
 * once (no fall shown, nothing replayed).
 *
 * @param isFrozen  the slot's state in "vgf" is FROZEN now
 * @param wasFrozen in/out: it was at the last decode
 * @param frozenAt  in/out: the record
 * @param known     a decode happened before (0 at the first one)
 * @param now       cg.time
 */
void CG_VGFtCore_TrackFrozen(int isFrozen, int *wasFrozen, int *frozenAt, int known, int now);

/**
 * @brief Is a lerp frame stale (not run for a while)?
 *
 * @param frameTime the lerp frame's clock (lerpFrame_t.frameTime)
 * @param now       cg.time
 * @return 1 when the clock is more than CG_VGFT_POSE_STALE_MS behind
 *         now, or more than CG_VGFT_POSE_AHEAD_MS ahead of it
 */
int CG_VGFtCore_LerpStale(int frameTime, int now);

/* ------------------------------------------------------------------ */
/* Orbit camera (cg_vgFtCam 1, server vg_mode_ft_frozenview >= 1)     */
/* ------------------------------------------------------------------ */

/* Orbit distance from the body centre, units. 140 shows the whole
 * lying body and the ground around it at the default fov (the stock
 * wounded view sits much closer, cg_thirdPersonRange 80); 64 is still
 * outside the model, 320 overlooks a small room. One wheel notch = 16. */
#define CG_VGFT_CAM_DIST_DEFAULT 140.f
#define CG_VGFT_CAM_DIST_MIN     64.f
#define CG_VGFT_CAM_DIST_MAX     320.f
#define CG_VGFT_CAM_DIST_STEP    16.f

/* Pitch in degrees (positive = the camera is above and looks down). It
 * starts from above (30 deg), because the body lies on the floor and a
 * flat view shows mostly the floor next to it. The lower limit keeps
 * the camera from diving under the floor the body lies on (a slightly
 * upward look, -10 deg, still shows who comes from the far side); the
 * upper limit stops short of straight down, where the yaw flips. */
#define CG_VGFT_CAM_PITCH_START  30.f
#define CG_VGFT_CAM_PITCH_MIN    (-10.f)
#define CG_VGFT_CAM_PITCH_MAX    85.f

/* Height of the focus point above the player origin. A wounded body
 * lies with its origin 24 units above the floor (the bbox mins); the
 * middle of the lying model is about 16 units lower, the same value as
 * the stock dead view height (DEAD_VIEWHEIGHT -16). */
#define CG_VGFT_CAM_FOCUS_Z      (-16.f)

/**
 * @brief The orbit pitch from the mouse, in degrees.
 *
 * While a player is wounded, Pmove leaves his view angles alone (it
 * only copies the yaw into STAT_DEAD_YAW), but the usercmd angles still
 * follow the mouse. The pitch is CG_VGFT_CAM_PITCH_START plus how far
 * the usercmd pitch moved since *base (the value when the orbit
 * started), computed in the engine's 16-bit angle units so the
 * difference wraps correctly at +-180 deg. When that leaves the limits,
 * the pitch is clamped AND *base is moved along, so the extra mouse
 * travel is forgotten: moving the mouse back turns the camera at once
 * instead of first "unwinding" the overshoot.
 *
 * @param cmdPitch the newest usercmd's angles[PITCH] (16-bit units)
 * @param base     in/out: the usercmd pitch the orbit is measured from
 * @return the pitch in degrees, CG_VGFT_CAM_PITCH_MIN..MAX
 */
float CG_VGFtCore_OrbitPitch(int cmdPitch, int *base);

/**
 * @brief The orbit distance after one wheel step: dir < 0 closer,
 *        dir > 0 farther, 0 = unchanged; always clamped to
 *        CG_VGFT_CAM_DIST_MIN..MAX (a stored value out of range is
 *        repaired by any call).
 */
float CG_VGFtCore_OrbitZoom(float dist, int dir);

/**
 * @brief The wanted camera position: dist units back from focus along
 *        the view direction (pitch, yaw), the same convention as
 *        AngleVectors (pitch positive = looking down, so the camera is
 *        above the focus). The caller clips it against the world.
 *
 * @param focus the body centre
 * @param pitch degrees
 * @param yaw   degrees
 * @param dist  units
 * @param out   the camera position
 */
void CG_VGFtCore_OrbitPos(const float focus[3], float pitch, float yaw, float dist, float out[3]);

/**
 * @brief Raise a blocked camera like the stock third-person view: a
 *        trace from the focus stopped at fraction (0..1) of the way,
 *        so the wanted point is lifted by the lost part times 64 units
 *        and traced again by the caller. A camera behind a wall then
 *        looks from above instead of from inside the wall.
 *
 * @return the extra height in units, 0 for an unblocked trace (fraction >= 1)
 */
float CG_VGFtCore_OrbitLift(float fraction);

#endif /* VANGUARD_CGAME_CG_VG_FREEZETAG_CORE_H */
