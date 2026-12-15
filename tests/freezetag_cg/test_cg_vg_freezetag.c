/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_cg_vg_freezetag.c — unit test of the Freeze Tag HUD and orbit
 * camera rules (src/cgame/cg_vg_freezetag_core.c): cg_vgFtHud bits,
 * the thaw bar decode / percent / smoothing, the frost veil alpha, the
 * marker rule, the late-join wait text, the frozen pose and the orbit
 * maths (pitch from the mouse with wrap and clamp re-base, zoom,
 * position, lift).
 *
 * Why it matters: the bar decode is the client side of the server's
 * playerState contract (bg_vg_freezetag.h) — a wrong sign would show a
 * thawer's bar as "frozen" or no bar at all; the marker rule decides
 * which bodies a player is told about (never an enemy); the orbit must
 * never put the camera under the floor or let the mouse "wind up"
 * beyond the limits. Every rule in cg_vg_freezetag_core.h has a case.
 *
 * Build and run (tests/freezetag_cg/run_tests.sh, CI job build-linux):
 *   cc -std=c90 -Wall -Wextra -pedantic -Werror -Isrc/cgame \
 *      tests/freezetag_cg/test_cg_vg_freezetag.c src/cgame/cg_vg_freezetag_core.c -lm
 * Exit code 0 = all passed.
 */

#include <stdio.h>
#include <string.h>
#include <math.h>

#include "cg_vg_freezetag_core.h"

static int s_failed, s_passed;

static void check(int ok, const char *what)
{
	if (ok)
	{
		s_passed++;
	}
	else
	{
		s_failed++;
		printf("FAIL: %s\n", what);
	}
}

static int nearf(float a, float b, float eps)
{
	return fabs((double)a - (double)b) <= (double)eps;
}

/* 16-bit angle units, like the engine's ANGLE2SHORT (the test may use
 * the SDK convention freely; the core repeats it on purpose). */
static int a2s(float deg)
{
	return (int)(deg * 65536.f / 360.f) & 65535;
}

static void test_hud_bits(void)
{
	check(CG_VGFtCore_HudBits(7) == 7, "hud: default 7 = all bits");
	check(CG_VGFtCore_HudBits(0) == 0, "hud: 0 = nothing");
	check(CG_VGFtCore_HudBits(-1) == 0, "hud: negative = nothing");
	check(CG_VGFtCore_HudBits(1) == CG_VGFT_HUD_BAR, "hud: 1 = bar only");
	check(CG_VGFtCore_HudBits(2) == CG_VGFT_HUD_OVERLAY, "hud: 2 = overlay only");
	check(CG_VGFtCore_HudBits(4) == CG_VGFT_HUD_TEAM, "hud: 4 = team line only");
	check(CG_VGFtCore_HudBits(5) == (CG_VGFT_HUD_BAR | CG_VGFT_HUD_TEAM), "hud: 5 = bar + team");
	check(CG_VGFtCore_HudBits(15) == 7, "hud: 15 = the three known bits");
	check(CG_VGFtCore_HudBits(8) == 0, "hud: 8 = no known bit");
	check(CG_VGFtCore_HudBits(CG_VGFT_HUD_ALL) == 7, "hud: ALL = 7");
	check(!strcmp(CG_VGFT_HUD_DEFAULT, "7"), "hud: cvar default string 7 (concept cvar table)");
}

static void test_bar(void)
{
	int p = -5;

	/* Nothing: not frozen, no thaw target. */
	check(CG_VGFtCore_Bar(0, 0, 0, &p) == CG_VGFT_BAR_NONE && p == 0, "bar: idle = none, 0");
	/* Frozen: own progress, also at 0 % (the bit, not the value, says frozen). */
	check(CG_VGFtCore_Bar(1, 0, 42, &p) == CG_VGFT_BAR_FROZEN && p == 0, "bar: fresh body = frozen 0");
	check(CG_VGFtCore_Bar(1, 450, 42, &p) == CG_VGFT_BAR_FROZEN && p == 450, "bar: frozen 45 %");
	check(CG_VGFtCore_Bar(1, 1000, 0, &p) == CG_VGFT_BAR_FROZEN && p == 1000, "bar: frozen full");
	check(CG_VGFtCore_Bar(1, 5000, 0, &p) == CG_VGFT_BAR_FROZEN && p == 1000, "bar: frozen clamp high");
	check(CG_VGFtCore_Bar(1, -300, 0, &p) == CG_VGFT_BAR_FROZEN && p == 0, "bar: frozen negative = 0");
	/* Thawer: aux = slot + 1, stat = -progress. */
	check(CG_VGFtCore_Bar(0, 0, 1, &p) == CG_VGFT_BAR_THAWER && p == 0, "bar: thawer of slot 0 at 0 %");
	check(CG_VGFtCore_Bar(0, -450, 8, &p) == CG_VGFT_BAR_THAWER && p == 450, "bar: thawer 45 %");
	check(CG_VGFtCore_Bar(0, -1000, 64, &p) == CG_VGFT_BAR_THAWER && p == 1000, "bar: thawer full");
	check(CG_VGFtCore_Bar(0, -32000, 3, &p) == CG_VGFT_BAR_THAWER && p == 1000, "bar: thawer clamp");
	check(CG_VGFtCore_Bar(0, 300, 3, &p) == CG_VGFT_BAR_THAWER && p == 0, "bar: thawer positive stat = 0");
	/* No aux: a stray negative stat without a target is no bar. */
	check(CG_VGFtCore_Bar(0, -450, 0, &p) == CG_VGFT_BAR_NONE && p == 0, "bar: negative stat without aux = none");
	check(CG_VGFtCore_Bar(0, -450, -3, &p) == CG_VGFT_BAR_NONE, "bar: negative aux = none");
	/* The frozen bit wins over a thawer encoding. */
	check(CG_VGFtCore_Bar(1, 200, 5, &p) == CG_VGFT_BAR_FROZEN && p == 200, "bar: frozen wins");
	check(CG_VGFtCore_Bar(0, -100, 2, NULL) == CG_VGFT_BAR_THAWER, "bar: NULL out allowed");
}

static void test_percent(void)
{
	check(CG_VGFtCore_Percent(0) == 0, "percent: 0");
	check(CG_VGFtCore_Percent(9) == 0, "percent: 9 per mille = 0 %");
	check(CG_VGFtCore_Percent(450) == 45, "percent: 450 = 45 %");
	check(CG_VGFtCore_Percent(999) == 99, "percent: 999 = 99 % (never 100 early)");
	check(CG_VGFtCore_Percent(1000) == 100, "percent: full = 100 %");
	check(CG_VGFtCore_Percent(1500) == 100, "percent: clamp high");
	check(CG_VGFtCore_Percent(-20) == 0, "percent: clamp low");
}

static void test_smooth(void)
{
	int v, i, prev, ok;

	/* Equal: stays. */
	check(CG_VGFtCore_BarSmooth(300, 300, 16) == 300, "smooth: equal stays");
	/* No time, no move. */
	check(CG_VGFtCore_BarSmooth(300, 400, 0) == 300, "smooth: dt 0 keeps");
	/* One 16 ms frame closes 16/60 of a 100 gap, rounded up: 27. */
	check(CG_VGFtCore_BarSmooth(300, 400, 16) == 327, "smooth: 16 ms closes 16/60 of the gap");
	/* Rounded up: a gap of 1 is closed in any frame with dt > 0. */
	check(CG_VGFtCore_BarSmooth(999, 1000, 1) == 1000, "smooth: never stalls one short");
	/* Never overshoots, also with a long frame. */
	check(CG_VGFtCore_BarSmooth(300, 400, 200) == 400, "smooth: no overshoot");
	/* Converges from 0 to a target within ~0.5 s at 60 fps, monotonic. */
	v  = 0;
	ok = 1;
	for (i = 0; i < 30; i++)
	{
		prev = v;
		v    = CG_VGFtCore_BarSmooth(v, 700, 16);
		if (v < prev || v > 700)
		{
			ok = 0;
		}
	}
	check(ok && v == 700, "smooth: monotonic, reaches the target");
	/* A small drop (decay) animates down; a big drop snaps. */
	v = CG_VGFtCore_BarSmooth(500, 450, 16);
	check(v < 500 && v >= 450, "smooth: small drop animates");
	check(CG_VGFtCore_BarSmooth(800, 100, 16) == 100, "smooth: big drop snaps");
	check(CG_VGFtCore_BarSmooth(800, 800 - CG_VGFT_BAR_SNAP_DROP, 16) < 800, "smooth: drop at the limit animates");
	/* Stale frames snap. */
	check(CG_VGFtCore_BarSmooth(0, 900, CG_VGFT_BAR_STALE_MS + 1) == 900, "smooth: stale frame snaps");
	check(CG_VGFtCore_BarSmooth(0, 900, -5) == 900, "smooth: negative dt snaps");
	/* Inputs out of range are clamped. */
	check(CG_VGFtCore_BarSmooth(-50, 0, 16) == 0, "smooth: shown clamped low");
	check(CG_VGFtCore_BarSmooth(1000, 5000, 16) == 1000, "smooth: target clamped high");
}

static void test_veil(void)
{
	float a;
	int   t, ok;

	/* No veil in the freeze frame, full strength after the fade. */
	check(nearf(CG_VGFtCore_VeilAlpha(0, 1234), 0.f, 1e-6f), "veil: 0 at the freeze");
	check(nearf(CG_VGFtCore_VeilAlpha(-100, 1234), 0.f, 1e-6f), "veil: negative since = 0");
	/* Half way through the fade: half of the pulsed value. */
	a = CG_VGFtCore_VeilAlpha(CG_VGFT_VEIL_FADE_MS / 2, 0);
	check(a > 0.f && a <= CG_VGFT_VEIL_ALPHA * 0.5f + 1e-5f, "veil: half way <= half strength");
	/* Bounded at every time: never above the max, never below the
	 * pulse floor once faded in (the world stays visible, the veil
	 * never disappears while frozen). */
	ok = 1;
	for (t = -5000; t < 10000; t += 37)
	{
		a = CG_VGFtCore_VeilAlpha(60000, t);
		if (a > CG_VGFT_VEIL_ALPHA + 1e-6f || a < CG_VGFT_VEIL_ALPHA * (1.f - CG_VGFT_VEIL_DEPTH) - 1e-6f)
		{
			ok = 0;
		}
	}
	check(ok, "veil: faded value within the pulse band at every time");
	check(CG_VGFT_VEIL_ALPHA <= 0.25f, "veil: max alpha keeps the world visible");
}

static void test_marker(void)
{
	check(CG_VGFtCore_Marker(1, 1, 1, 1, 1) == 1, "marker: frozen mate, markers on");
	check(CG_VGFtCore_Marker(0, 1, 1, 1, 1) == 0, "marker: mode off");
	check(CG_VGFtCore_Marker(1, 0, 1, 1, 1) == 0, "marker: markers 0 (medics only, stock)");
	check(CG_VGFtCore_Marker(1, 1, 0, 1, 1) == 0, "marker: body not frozen");
	check(CG_VGFtCore_Marker(1, 1, 1, 0, 1) == 0, "marker: never an enemy body");
	check(CG_VGFtCore_Marker(1, 1, 1, 1, 0) == 0, "marker: not while frozen yourself");
}

static void test_wait_next_round(void)
{
	const int g = CG_VGFT_WAIT_GRACE_MS;

	/* Rig QA on 005fc25: a late joiner (_latejoin 0) saw the stock
	 * "Deploying in N seconds" during a round; he waits for the next
	 * one, and the text has to say so. */
	check(CG_VGFtCore_WaitNextRound(1, 1, 1, 0, g) == 1, "wait: late joiner in limbo after the grace");
	check(CG_VGFtCore_WaitNextRound(1, 1, 1, 0, g + 60000) == 1, "wait: still after a minute");
	/* The grace: _latejoin 1 spawns him within frames, no flash. */
	check(CG_VGFtCore_WaitNextRound(1, 1, 1, 0, g - 1) == 0, "wait: not before the grace");
	check(CG_VGFtCore_WaitNextRound(1, 1, 1, 0, 0) == 0, "wait: not in the first frame");
	check(CG_VGFtCore_WaitNextRound(1, 1, 1, 0, -500) == 0, "wait: time went back (demo seek)");
	/* Each condition on its own. */
	check(CG_VGFtCore_WaitNextRound(0, 1, 1, 0, g) == 0, "wait: not outside PLAY (END banner says it)");
	check(CG_VGFtCore_WaitNextRound(1, 0, 1, 0, g) == 0, "wait: not for a spectator");
	check(CG_VGFtCore_WaitNextRound(1, 1, 0, 0, g) == 0, "wait: not once spawned");
	check(CG_VGFtCore_WaitNextRound(1, 1, 1, 1, g) == 0, "wait: not for a player in the round");
}

static void test_pose(void)
{
	int w, d, l, o, st, out, ok;

	/* Rig QA: a frozen body played the stock wounded loop (sits up,
	 * raises an arm). Arguments: frozen, wantDeath, onDeath, atLast,
	 * fallOver, stale. */

	/* Not frozen: always the stock animation, whatever the lerp frame. */
	check(CG_VGFtCore_Pose(0, 0, 0, 0, 0, 0) == CG_VGFT_POSE_STOCK, "pose: living player stock");
	check(CG_VGFtCore_Pose(0, 0, 1, 1, 1, 1) == CG_VGFT_POSE_STOCK, "pose: unfrozen wounded body stock (writhes as before)");
	check(CG_VGFtCore_Pose(0, 0, 1, 1, 0, 0) == CG_VGFT_POSE_STOCK, "pose: thawed (EF_DEAD gone) stock: revive plays");
	check(CG_VGFtCore_Pose(0, 1, 0, 0, 1, 1) == CG_VGFT_POSE_STOCK, "pose: unfrozen body falls as stock");
	/* Lying: pinned, whatever the server asks for and however old. */
	for (w = 0; w <= 1; w++)
	{
		for (o = 0; o <= 1; o++)
		{
			for (st = 0; st <= 1; st++)
			{
				check(CG_VGFtCore_Pose(1, w, 1, 1, o, st) == CG_VGFT_POSE_HOLD, "pose: on a death animation's last frame: hold");
			}
		}
	}
	/* The fall itself plays as stock while the freeze is young. */
	check(CG_VGFtCore_Pose(1, 1, 0, 0, 0, 0) == CG_VGFT_POSE_STOCK, "pose: switching into the fall");
	check(CG_VGFtCore_Pose(1, 1, 0, 0, 0, 1) == CG_VGFT_POSE_STOCK, "pose: switching into the fall from a stale frame");
	check(CG_VGFtCore_Pose(1, 1, 1, 0, 0, 0) == CG_VGFT_POSE_STOCK, "pose: the fall plays");
	/* A fall being watched ends by itself (slow clients, the rig). */
	check(CG_VGFtCore_Pose(1, 0, 1, 0, 0, 0) == CG_VGFT_POSE_KEEP, "pose: fallen asked, the fall still runs: keep");
	check(CG_VGFtCore_Pose(1, 1, 1, 0, 1, 0) == CG_VGFT_POSE_KEEP, "pose: fall over on the clock, still running here: keep");
	/* Rig QA on fb71d9c and 8cc3a06: a body seen after its fall (it came
	 * into view; frozen a second time in the same spot) replayed a fall
	 * from upright. Never again a stock run then: lie down at once. */
	check(CG_VGFtCore_Pose(1, 1, 0, 0, 1, 1) == CG_VGFT_POSE_END, "pose: fall over, stale old animation: end");
	check(CG_VGFtCore_Pose(1, 1, 0, 0, 1, 0) == CG_VGFT_POSE_END, "pose: fall over, live old animation: end");
	check(CG_VGFtCore_Pose(1, 1, 1, 0, 1, 1) == CG_VGFT_POSE_END, "pose: fall over, stale mid-fall (same or other death anim): end");
	check(CG_VGFtCore_Pose(1, 0, 1, 0, 0, 1) == CG_VGFT_POSE_END, "pose: fallen asked, stale mid-fall: end, no replay");
	check(CG_VGFtCore_Pose(1, 0, 0, 0, 1, 1) == CG_VGFT_POSE_END, "pose: fallen asked, stale standing frame: end");
	check(CG_VGFtCore_Pose(1, 0, 0, 0, 0, 0) == CG_VGFT_POSE_END, "pose: fallen asked, live non-death frame: end (no wounded loop)");
	check(CG_VGFtCore_Pose(1, 0, 0, 1, 1, 0) == CG_VGFT_POSE_END, "pose: last frame of the wounded loop is no death pose: end");

	/* The whole table: a frozen body after its fall (or without a fall
	 * asked for) is never run by the stock code unless a live lerp frame
	 * is finishing a death animation (KEEP); STOCK only for a young fall. */
	ok = 1;
	for (w = 0; w <= 1; w++)
	{
		for (d = 0; d <= 1; d++)
		{
			for (l = 0; l <= 1; l++)
			{
				for (o = 0; o <= 1; o++)
				{
					for (st = 0; st <= 1; st++)
					{
						out = CG_VGFtCore_Pose(1, w, d, l, o, st);
						if (out == CG_VGFT_POSE_STOCK && !(w && !o))
						{
							ok = 0;
						}
						if (out == CG_VGFT_POSE_KEEP && !(d && !l && !st))
						{
							ok = 0;
						}
						if (out == CG_VGFT_POSE_HOLD && !(d && l))
						{
							ok = 0;
						}
					}
				}
			}
		}
	}
	check(ok, "pose: no stock run on a frozen body after its fall, keep only live, hold only lying");

	/* END's target: the server's death animation, the own one, the corpse. */
	check(CG_VGFtCore_EndTarget(1, 0) == CG_VGFT_END_WANTED, "end: the asked-for death animation");
	check(CG_VGFtCore_EndTarget(1, 1) == CG_VGFT_END_WANTED, "end: the asked-for one over the own");
	check(CG_VGFtCore_EndTarget(0, 1) == CG_VGFT_END_OWN, "end: fallen asked: the own death animation");
	check(CG_VGFtCore_EndTarget(0, 0) == CG_VGFT_END_CORPSE, "end: fallen asked, no death anim: the corpse pose");
	/* After END the lerp frame is on a death animation's last frame: the
	 * next frame HOLDs, whatever else holds. */
	for (w = 0; w <= 1; w++)
	{
		check(CG_VGFtCore_Pose(1, w, 1, 1, 1, 0) == CG_VGFT_POSE_HOLD, "pose: END is followed by HOLD");
	}

	/* The fall clock. */
	check(CG_VGFtCore_FallOver(0, 5000, 1100) == 1, "fall over: unknown start (joined late)");
	check(CG_VGFtCore_FallOver(6000, 5000, 1100) == 1, "fall over: start in the future (demo jumped back)");
	check(CG_VGFtCore_FallOver(4000, 5000, 1100) == 0, "fall over: 1.0 s into a 1.1 s fall");
	check(CG_VGFtCore_FallOver(3900, 5000, 1100) == 1, "fall over: exactly the duration");
	check(CG_VGFtCore_FallOver(1000, 60000, 1700) == 1, "fall over: a minute ago");
	check(CG_VGFtCore_FallOver(5000, 5000, 1100) == 0, "fall over: froze this frame");

	/* Stale lerp frames. */
	check(CG_VGFtCore_LerpStale(10000, 10000) == 0, "stale: run this frame");
	check(CG_VGFtCore_LerpStale(9100, 10000) == 0, "stale: 0.9 s behind (1 fps client)");
	check(CG_VGFtCore_LerpStale(8900, 10000) == 1, "stale: 1.1 s behind (out of view)");
	check(CG_VGFtCore_LerpStale(0, 60000) == 1, "stale: never run");
	check(CG_VGFtCore_LerpStale(10300, 10000) == 0, "stale: a blend ends 0.3 s ahead");
	check(CG_VGFtCore_LerpStale(20000, 10000) == 1, "stale: clock far ahead (demo jumped back)");

	/* The death priority is the anim files' convention. */
	check(CG_VGFT_POSE_DEATH_PRIORITY == 99, "pose: death priority 99 (human_base.anim)");
}

static void test_rigid(void)
{
	int a, b, c, d, n = 0;

	/* All four or nothing (rig QA: the bend flipped a frozen body). */
	for (a = 0; a <= 1; a++)
	{
		for (b = 0; b <= 1; b++)
		{
			for (c = 0; c <= 1; c++)
			{
				for (d = 0; d <= 1; d++)
				{
					n += CG_VGFtCore_Rigid(a, b, c, d);
				}
			}
		}
	}
	check(n == 1 && CG_VGFtCore_Rigid(1, 1, 1, 1) == 1, "rigid: only with all four");
	check(CG_VGFtCore_Rigid(1, 1, 1, 0) == 0, "rigid: thawed (EF_DEAD gone, slot a snapshot late)");
	check(CG_VGFtCore_Rigid(1, 0, 1, 1) == 0, "rigid: outside PLAY/END never");
	check(CG_VGFtCore_Rigid(0, 1, 1, 1) == 0, "rigid: no Freeze Tag state");
	check(CG_VGFtCore_Rigid(1, 1, 0, 1) == 0, "rigid: a stock wounded body (slot not frozen)");
}

static void test_track_frozen(void)
{
	int was = 0, at = 0;

	/* First decode (joined mid-round, demo start): frozen "long ago". */
	CG_VGFtCore_TrackFrozen(1, &was, &at, 0, 5000);
	check(was == 1 && at == 0, "track: frozen at the first decode = long ago");
	check(CG_VGFtCore_FallOver(at, 5000, 1100) == 1, "track: no fall shown for it");
	/* Stays as it is while frozen. */
	CG_VGFtCore_TrackFrozen(1, &was, &at, 1, 9000);
	check(was == 1 && at == 0, "track: still frozen: unchanged");
	/* Thawed: cleared. */
	CG_VGFtCore_TrackFrozen(0, &was, &at, 1, 10000);
	check(was == 0 && at == 0, "track: thawed: cleared");

	/* Rig repro on 8cc3a06: the same slot frozen twice in one round,
	 * the watcher away. Each freeze gets its own time. */
	CG_VGFtCore_TrackFrozen(1, &was, &at, 1, 20000);
	check(was == 1 && at == 20000, "track: first freeze of the round");
	CG_VGFtCore_TrackFrozen(1, &was, &at, 1, 25000);
	check(at == 20000, "track: the first freeze keeps its time");
	CG_VGFtCore_TrackFrozen(0, &was, &at, 1, 30000);
	check(was == 0 && at == 0, "track: thawed in between");
	CG_VGFtCore_TrackFrozen(1, &was, &at, 1, 31000);
	check(was == 1 && at == 31000, "track: second freeze: its own time");
	/* The watcher comes back 4 s later: the fall is over, and the pose
	 * rule lies the body down whatever its stale lerp frame shows. */
	check(CG_VGFtCore_FallOver(at, 35000, 1100) == 1, "track: second fall over after 4 s");
	check(CG_VGFtCore_Pose(1, 0, 1, 0, 1, 1) == CG_VGFT_POSE_END, "track: stale first-freeze fall: end");
	check(CG_VGFtCore_Pose(1, 0, 0, 0, 1, 1) == CG_VGFT_POSE_END, "track: stale standing frame (thaw seen): end");
	check(CG_VGFtCore_Pose(1, 0, 1, 1, 1, 1) == CG_VGFT_POSE_HOLD, "track: stale first-freeze lying frame: hold");
	/* While the second fall is young it plays (watched in view). */
	check(CG_VGFtCore_FallOver(at, 31500, 1100) == 0, "track: second fall young");
	check(CG_VGFtCore_Pose(1, 1, 0, 0, 0, 0) == CG_VGFT_POSE_STOCK, "track: second fall plays");

	/* A thaw and a new freeze between two decodes (one snapshot, admin
	 * only): the first time is kept, the body lies at once. */
	CG_VGFtCore_TrackFrozen(1, &was, &at, 1, 40000);
	check(at == 31000, "track: thaw + freeze unseen: the old time stays");
	check(CG_VGFtCore_FallOver(at, 40000, 1100) == 1, "track: and counts as over (no replay)");

	/* cg.time 0 in the first frame must not read as "long ago". */
	CG_VGFtCore_TrackFrozen(0, &was, &at, 1, 0);
	CG_VGFtCore_TrackFrozen(1, &was, &at, 1, 0);
	check(at == 1, "track: time 0 stored as 1");
}

static void test_orbit_pitch(void)
{
	int   base, cmd;
	float p;

	/* No mouse movement: the start pitch. */
	base = a2s(10.f);
	p    = CG_VGFtCore_OrbitPitch(a2s(10.f), &base);
	check(nearf(p, CG_VGFT_CAM_PITCH_START, 0.01f), "orbit: start pitch");
	check(base == a2s(10.f), "orbit: base unchanged inside the limits");
	/* 20 deg down: start + 20. */
	p = CG_VGFtCore_OrbitPitch(a2s(30.f), &base);
	check(nearf(p, CG_VGFT_CAM_PITCH_START + 20.f, 0.02f), "orbit: mouse down raises the camera");
	/* Wrap: base just below a full turn, the mouse moves 10 deg past 0. */
	base = a2s(355.f);
	p    = CG_VGFtCore_OrbitPitch(a2s(5.f), &base);
	check(nearf(p, CG_VGFT_CAM_PITCH_START + 10.f, 0.02f), "orbit: 16-bit wrap is a small step");
	base = a2s(5.f);
	p    = CG_VGFtCore_OrbitPitch(a2s(355.f), &base);
	check(nearf(p, CG_VGFT_CAM_PITCH_START - 10.f, 0.02f), "orbit: wrap the other way");
	/* Clamp at the top, and the base follows: moving 1 deg back from a
	 * huge overshoot turns the camera at once. */
	base = 0;
	cmd  = a2s(150.f);   /* far past the top limit */
	p    = CG_VGFtCore_OrbitPitch(cmd, &base);
	check(nearf(p, CG_VGFT_CAM_PITCH_MAX, 1e-4f), "orbit: clamped at the top");
	p = CG_VGFtCore_OrbitPitch(cmd - a2s(1.f), &base);
	check(p < CG_VGFT_CAM_PITCH_MAX - 0.9f && p > CG_VGFT_CAM_PITCH_MAX - 1.1f, "orbit: no wind-up beyond the top");
	/* Clamp at the bottom, never under the floor; same re-base. */
	base = a2s(100.f);
	cmd  = a2s(20.f);   /* 80 deg up from the base */
	p    = CG_VGFtCore_OrbitPitch(cmd, &base);
	check(nearf(p, CG_VGFT_CAM_PITCH_MIN, 1e-4f), "orbit: clamped at the bottom");
	p = CG_VGFtCore_OrbitPitch(cmd + a2s(2.f), &base);
	check(p > CG_VGFT_CAM_PITCH_MIN + 1.9f && p < CG_VGFT_CAM_PITCH_MIN + 2.1f, "orbit: no wind-up beyond the bottom");
	check(base >= 0 && base < 65536, "orbit: base stays a 16-bit angle");
	/* No base pointer: the start pitch, no crash. */
	check(nearf(CG_VGFtCore_OrbitPitch(a2s(77.f), NULL), CG_VGFT_CAM_PITCH_START, 0.01f), "orbit: NULL base");
	/* Limits make sense for a body on the floor. */
	check(CG_VGFT_CAM_PITCH_MIN > -45.f && CG_VGFT_CAM_PITCH_MAX < 90.f, "orbit: limits never under the floor, never straight down");
}

static void test_orbit_zoom(void)
{
	check(nearf(CG_VGFtCore_OrbitZoom(CG_VGFT_CAM_DIST_DEFAULT, -1), CG_VGFT_CAM_DIST_DEFAULT - CG_VGFT_CAM_DIST_STEP, 1e-4f), "zoom: closer");
	check(nearf(CG_VGFtCore_OrbitZoom(CG_VGFT_CAM_DIST_DEFAULT, 1), CG_VGFT_CAM_DIST_DEFAULT + CG_VGFT_CAM_DIST_STEP, 1e-4f), "zoom: farther");
	check(nearf(CG_VGFtCore_OrbitZoom(CG_VGFT_CAM_DIST_DEFAULT, 0), CG_VGFT_CAM_DIST_DEFAULT, 1e-4f), "zoom: 0 keeps");
	check(nearf(CG_VGFtCore_OrbitZoom(CG_VGFT_CAM_DIST_MIN, -1), CG_VGFT_CAM_DIST_MIN, 1e-4f), "zoom: min limit");
	check(nearf(CG_VGFtCore_OrbitZoom(CG_VGFT_CAM_DIST_MAX, 1), CG_VGFT_CAM_DIST_MAX, 1e-4f), "zoom: max limit");
	check(nearf(CG_VGFtCore_OrbitZoom(0.f, 0), CG_VGFT_CAM_DIST_MIN, 1e-4f), "zoom: a zeroed state is repaired");
	check(nearf(CG_VGFtCore_OrbitZoom(9999.f, 0), CG_VGFT_CAM_DIST_MAX, 1e-4f), "zoom: too far repaired");
	check(CG_VGFT_CAM_DIST_MIN <= CG_VGFT_CAM_DIST_DEFAULT && CG_VGFT_CAM_DIST_DEFAULT <= CG_VGFT_CAM_DIST_MAX, "zoom: default within limits");
}

static void test_orbit_pos(void)
{
	float focus[3] = { 100.f, 200.f, 50.f };
	float out[3];
	float dx, dy, dz;

	/* Flat, yaw 0 (looking along +x): the camera is dist behind on -x. */
	CG_VGFtCore_OrbitPos(focus, 0.f, 0.f, 140.f, out);
	check(nearf(out[0], -40.f, 0.01f) && nearf(out[1], 200.f, 0.01f) && nearf(out[2], 50.f, 0.01f), "pos: flat, yaw 0");
	/* Yaw 90 (looking along +y): behind on -y. */
	CG_VGFtCore_OrbitPos(focus, 0.f, 90.f, 140.f, out);
	check(nearf(out[0], 100.f, 0.01f) && nearf(out[1], 60.f, 0.01f), "pos: yaw 90");
	/* Pitch +30 (looking down): the camera is above the focus. */
	CG_VGFtCore_OrbitPos(focus, 30.f, 0.f, 140.f, out);
	check(out[2] > focus[2] + 69.f && out[2] < focus[2] + 71.f, "pos: pitch 30 puts the camera 70 above");
	/* Always exactly dist away. */
	CG_VGFtCore_OrbitPos(focus, 47.f, 213.f, 200.f, out);
	dx = out[0] - focus[0];
	dy = out[1] - focus[1];
	dz = out[2] - focus[2];
	check(nearf((float)sqrt((double)(dx * dx + dy * dy + dz * dz)), 200.f, 0.01f), "pos: distance kept for any angle");
}

static void test_orbit_lift(void)
{
	check(nearf(CG_VGFtCore_OrbitLift(1.f), 0.f, 1e-6f), "lift: free = 0");
	check(nearf(CG_VGFtCore_OrbitLift(0.5f), 32.f, 1e-4f), "lift: half blocked = 32");
	check(nearf(CG_VGFtCore_OrbitLift(0.f), 64.f, 1e-4f), "lift: fully blocked = 64");
	check(nearf(CG_VGFtCore_OrbitLift(-1.f), 64.f, 1e-4f), "lift: below 0 clamped");
	check(nearf(CG_VGFtCore_OrbitLift(2.f), 0.f, 1e-6f), "lift: above 1 = free");
}

int main(void)
{
	test_hud_bits();
	test_bar();
	test_percent();
	test_smooth();
	test_veil();
	test_marker();
	test_wait_next_round();
	test_pose();
	test_track_frozen();
	test_rigid();
	test_orbit_pitch();
	test_orbit_zoom();
	test_orbit_pos();
	test_orbit_lift();

	printf("cg_vg_freezetag_core: %d passed, %d failed\n", s_passed, s_failed);
	return s_failed ? 1 : 0;
}
