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
 * cg_vg_freezetag_core.c — SDK-free rules of the Freeze Tag HUD and
 * orbit camera. Contracts: cg_vg_freezetag_core.h. Unit test:
 * tests/freezetag_cg/test_cg_vg_freezetag.c.
 */

#include <math.h>

#include "cg_vg_freezetag_core.h"

/* The engine's 16-bit angle units (ANGLE2SHORT / SHORT2ANGLE in
 * q_shared.h, repeated here because this file includes no SDK header). */
#define CG_VGFT_SHORT_UNITS  65536
#define CG_VGFT_DEG2SHORT(d) ((int)((d) * (float)CG_VGFT_SHORT_UNITS / 360.f))
#define CG_VGFT_SHORT2DEG(s) ((float)(s) * (360.f / (float)CG_VGFT_SHORT_UNITS))

/* Our own pi: M_PI is not C90 and not defined by every libc in strict
 * mode (the test builds with -std=c90 -pedantic). */
#define CG_VGFT_PI           3.14159265358979323846

int CG_VGFtCore_HudBits(int cvarValue)
{
	/* Negative = "off" (players write -1 for "nothing" as often as 0).
	 * Masking instead of clamping: the value is a bit set, so 15 means
	 * "all three" and 8 "none of the known ones" (a later bit 8 must not
	 * be switched on by today's configs). */
	if (cvarValue < 0)
	{
		return 0;
	}
	return cvarValue & CG_VGFT_HUD_ALL;
}

/** Clamp v into lo..hi. */
static int CG_VGFtCore_ClampInt(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

int CG_VGFtCore_Bar(int frozen, int stat, int aux, int *permille)
{
	int role = CG_VGFT_BAR_NONE, p = 0;

	if (frozen)
	{
		/* Own progress: 0..1000. A negative value would be a thawer's
		 * encoding on a frozen player (never sent); clamping it to 0
		 * still shows the empty bar, which is the truth for a body. */
		role = CG_VGFT_BAR_FROZEN;
		p    = CG_VGFtCore_ClampInt(stat, 0, CG_VGFT_BAR_FULL);
	}
	else if (aux > 0)
	{
		/* A thawer: aux = target slot + 1 marks him even at 0 %, and the
		 * stat carries minus the body's progress. A positive stat (not
		 * sent for a thawer) counts as 0 rather than as a full bar. */
		role = CG_VGFT_BAR_THAWER;
		p    = stat < 0 ? CG_VGFtCore_ClampInt(-stat, 0, CG_VGFT_BAR_FULL) : 0;
	}
	if (permille)
	{
		*permille = p;
	}
	return role;
}

int CG_VGFtCore_Percent(int permille)
{
	/* Integer division rounds down for non-negative values: 999 per
	 * mille is 99 %, only the full bar says 100 %. */
	return CG_VGFtCore_ClampInt(permille, 0, CG_VGFT_BAR_FULL) / 10;
}

int CG_VGFtCore_BarSmooth(int shown, int target, int dtMs)
{
	int gap, step;

	shown  = CG_VGFtCore_ClampInt(shown, 0, CG_VGFT_BAR_FULL);
	target = CG_VGFtCore_ClampInt(target, 0, CG_VGFT_BAR_FULL);

	/* A gap in the frames (menu, demo seek, map change): the old value
	 * means nothing any more. */
	if (dtMs < 0 || dtMs > CG_VGFT_BAR_STALE_MS)
	{
		return target;
	}
	/* A big drop is a new situation, not progress: show it at once. */
	if (shown - target > CG_VGFT_BAR_SNAP_DROP)
	{
		return target;
	}
	gap = target - shown;
	if (gap == 0)
	{
		return target;
	}
	/* dtMs / TAU of the gap, rounded up (the values stay tiny: |gap| <=
	 * 1000, dtMs <= 250, so no overflow in C90 int). */
	step = ((gap < 0 ? -gap : gap) * dtMs + CG_VGFT_BAR_TAU_MS - 1) / CG_VGFT_BAR_TAU_MS;
	if (gap > 0)
	{
		return shown + (step < gap ? step : gap);
	}
	return shown - (step < -gap ? step : -gap);
}

float CG_VGFtCore_VeilAlpha(int sinceMs, int timeMs)
{
	float fade, phase, pulse;

	if (sinceMs < 0)
	{
		sinceMs = 0;
	}
	fade = sinceMs >= CG_VGFT_VEIL_FADE_MS ? 1.f : (float)sinceMs / (float)CG_VGFT_VEIL_FADE_MS;
	/* Positive modulo: cg.time is positive in practice, but a demo or a
	 * test may pass anything. */
	phase = (float)(((timeMs % CG_VGFT_VEIL_PULSE_MS) + CG_VGFT_VEIL_PULSE_MS) % CG_VGFT_VEIL_PULSE_MS)
	        / (float)CG_VGFT_VEIL_PULSE_MS;
	pulse = 1.f - CG_VGFT_VEIL_DEPTH + CG_VGFT_VEIL_DEPTH * (0.5f + 0.5f * (float)sin(2.0 * CG_VGFT_PI * phase));
	return CG_VGFT_VEIL_ALPHA * fade * pulse;
}

int CG_VGFtCore_Marker(int modeOn, int markersFlag, int targetFrozen, int sameTeam, int viewerAlive)
{
	/* Every condition is a server decision or the stock medic rule; the
	 * client adds nothing of its own (an enemy body is never marked,
	 * that would be a wallhack-like hint). */
	return (modeOn && markersFlag && targetFrozen && sameTeam && viewerAlive) ? 1 : 0;
}

int CG_VGFtCore_WaitNextRound(int playPhase, int onTeam, int inLimbo, int inRound, int waitedMs)
{
	/* All four facts must hold, and for the grace time: a negative
	 * waitedMs (demo seek, cg.time back) counts as "just started". */
	return (playPhase && onTeam && inLimbo && !inRound && waitedMs >= CG_VGFT_WAIT_GRACE_MS) ? 1 : 0;
}

int CG_VGFtCore_Rigid(int stateOk, int roundShown, int slotFrozen, int dead)
{
	return (stateOk && roundShown && slotFrozen && dead) ? 1 : 0;
}

int CG_VGFtCore_Pose(int frozen, int wantDeath, int onDeath, int atLast, int fallOver, int stale)
{
	/* Living players and unfrozen bodies: untouched. */
	if (!frozen)
	{
		return CG_VGFT_POSE_STOCK;
	}
	/* Lying: pin it, the stock code is not needed any more (and must not
	 * run: the server's next animation would be switched to). */
	if (onDeath && atLast)
	{
		return CG_VGFT_POSE_HOLD;
	}
	/* The fall happens now: stock, from wherever the lerp frame is. */
	if (wantDeath && !fallOver)
	{
		return CG_VGFT_POSE_STOCK;
	}
	/* A fall being watched: let it end by itself. Only a live lerp
	 * frame: a stale one would go on from an old pose (a replay). */
	if (onDeath && !stale)
	{
		return CG_VGFT_POSE_KEEP;
	}
	return CG_VGFT_POSE_END;
}

int CG_VGFtCore_EndTarget(int wantDeath, int onDeath)
{
	if (wantDeath)
	{
		return CG_VGFT_END_WANTED;
	}
	return onDeath ? CG_VGFT_END_OWN : CG_VGFT_END_CORPSE;
}

int CG_VGFtCore_FallOver(int frozenAt, int now, int duration)
{
	/* Unknown start, or a start "in the future" after a demo jumped
	 * back: treat as long over (a replay is the visible error, a body
	 * already lying is not). */
	if (frozenAt <= 0 || frozenAt > now)
	{
		return 1;
	}
	return (now - frozenAt >= duration) ? 1 : 0;
}

void CG_VGFtCore_TrackFrozen(int isFrozen, int *wasFrozen, int *frozenAt, int known, int now)
{
	if (!isFrozen)
	{
		*wasFrozen = 0;
		*frozenAt  = 0;
	}
	else if (!*wasFrozen)
	{
		*wasFrozen = 1;
		/* 0 means "long ago" (CG_VGFtCore_FallOver), so a real time
		 * must not be 0: cg.time is 0 only in the very first frame. */
		*frozenAt = known ? (now > 0 ? now : 1) : 0;
	}
}

int CG_VGFtCore_LerpStale(int frameTime, int now)
{
	return (frameTime < now - CG_VGFT_POSE_STALE_MS || frameTime > now + CG_VGFT_POSE_AHEAD_MS) ? 1 : 0;
}

float CG_VGFtCore_OrbitPitch(int cmdPitch, int *base)
{
	const int startS = CG_VGFT_DEG2SHORT(CG_VGFT_CAM_PITCH_START);
	const int minS   = CG_VGFT_DEG2SHORT(CG_VGFT_CAM_PITCH_MIN);
	const int maxS   = CG_VGFT_DEG2SHORT(CG_VGFT_CAM_PITCH_MAX);
	int       b      = base ? *base : cmdPitch;
	int       d, pS;
	float     pitch;

	/* The signed 16-bit difference: the usercmd angle wraps at 65536
	 * (a full turn), so 65000 - 500 is a small step of -1036, not a
	 * huge one. */
	d = (cmdPitch - b) & (CG_VGFT_SHORT_UNITS - 1);
	if (d >= CG_VGFT_SHORT_UNITS / 2)
	{
		d -= CG_VGFT_SHORT_UNITS;
	}
	pS    = startS + d;
	pitch = CG_VGFT_SHORT2DEG(pS);
	/* Out of the limits: clamp and move the base by the excess, so the
	 * mouse travel beyond the limit is not stored (see the header). The
	 * clamped pitch is the exact limit in degrees (the 16-bit unit of
	 * the limit itself is a truncated 84.996 for 85). */
	if (pS > maxS)
	{
		b    += pS - maxS;
		pitch = CG_VGFT_CAM_PITCH_MAX;
	}
	else if (pS < minS)
	{
		b    += pS - minS;
		pitch = CG_VGFT_CAM_PITCH_MIN;
	}
	if (base)
	{
		*base = b & (CG_VGFT_SHORT_UNITS - 1);
	}
	return pitch;
}

float CG_VGFtCore_OrbitZoom(float dist, int dir)
{
	if (dir < 0)
	{
		dist -= CG_VGFT_CAM_DIST_STEP;
	}
	else if (dir > 0)
	{
		dist += CG_VGFT_CAM_DIST_STEP;
	}
	/* Also repairs a stored distance that is out of range (a fresh,
	 * zeroed state): every caller gets a usable value. NaN fails both
	 * comparisons, so it is caught explicitly. */
	if (dist != dist)
	{
		return CG_VGFT_CAM_DIST_DEFAULT;
	}
	if (dist < CG_VGFT_CAM_DIST_MIN)
	{
		dist = CG_VGFT_CAM_DIST_MIN;
	}
	if (dist > CG_VGFT_CAM_DIST_MAX)
	{
		dist = CG_VGFT_CAM_DIST_MAX;
	}
	return dist;
}

void CG_VGFtCore_OrbitPos(const float focus[3], float pitch, float yaw, float dist, float out[3])
{
	double p = pitch * (CG_VGFT_PI / 180.0);
	double y = yaw * (CG_VGFT_PI / 180.0);
	double fx, fy, fz;

	/* AngleVectors' forward vector (q_math.c): pitch positive looks
	 * down, so the forward z is -sin(pitch). The camera sits dist units
	 * BEHIND the focus along it, i.e. above the body for a positive
	 * pitch, and looks at it. */
	fx = cos(p) * cos(y);
	fy = cos(p) * sin(y);
	fz = -sin(p);
	out[0] = (float)(focus[0] - dist * fx);
	out[1] = (float)(focus[1] - dist * fy);
	out[2] = (float)(focus[2] - dist * fz);
}

float CG_VGFtCore_OrbitLift(float fraction)
{
	/* The stock third-person camera lifts a blocked point by the lost
	 * share times 32; the orbit is farther away (140 instead of 80
	 * units), so it lifts twice as much, like the Hide 'n Seek hider
	 * cam (64): a body next to a wall is then seen from above. */
	if (fraction >= 1.f)
	{
		return 0.f;
	}
	if (fraction < 0.f)
	{
		fraction = 0.f;
	}
	return (1.f - fraction) * 64.f;
}
