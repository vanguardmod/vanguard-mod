/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * cg_vg_ads.c - client half of the fun-mode feature "aim down sights"
 * (v0.25.0-dev3). Rules and netcode: src/game/bg_vg_ads.h; player docs:
 * docs/VG_FUN_MODE.md "Aim down sights", docs/INSTALL_CLIENT.md.
 *
 * What the client does, and why only this
 * ---------------------------------------
 * The game side (when the sights may come up, spread, speed) runs in
 * pmove and Bullet_Fire on the server; cgame's prediction runs the same
 * pmove, so stats[STAT_VG_ADS] in cg.predictedPlayerState already is
 * the aim fraction the server will compute. This file only turns that
 * number into what the player sees:
 *   - the first-person weapon slides from its hip position to a
 *     per-weapon sight pose (s_vgAdsSights), so the rear and the front
 *     sight line up on the screen centre - where the bullets go
 *     (v0.25.0-dev4: solved from each gun model's sight picture, with
 *     the shot's hand recoil damped; cg_vg_adspose.h);
 *   - the sleeve of the two-handed weapons fades out on the way up
 *     (twin skins, "Sleeve fade" below);
 *   - a slight zoom (vg_fun_ads_zoom) and, by default, a mouse that is
 *     slowed by the same amount, so the aim moves across the screen at
 *     the same speed as from the hip (cg_vgAdsSensitivity);
 *   - the crosshair hides once the sights are half way up (the sights
 *     are the crosshair; cg_vgAdsCrosshair 1 keeps it).
 *
 * The key: "+vg_ads" is a cgame command that presses the engine's own
 * "+useitem" button (usercmd buttons bit 2, VG_ADS_BUTTON). The engine
 * sends that bit in every usercmd, so the server's pmove and the
 * client's prediction see the same input in the same command - the
 * only way to add an input without an engine change (bg_vg_ads.h).
 * Hold mode forwards the key number and time the engine appends to a
 * bound "+command", so two keys on +vg_ads behave like any stock
 * button. Toggle mode (cg_vgAdsToggle 1) presses +useitem without a key
 * number ("typed at the console": stays down until "-useitem").
 *
 * Clean-room: own design and code; the idea "aim through the iron
 * sights" is public, no other mod's code was looked at or used.
 */

#include "cg_local.h"
#include "cg_vg_ads.h"
#include "cg_vg_adsalt.h"   /* ADS on the Alt Weapon key: per-map reset, per-frame hold check */
#include "../game/bg_vg_ads.h"
#include "cg_vg_adspose.h"

/*
 * Sight poses (v0.25.0-dev4 sight polish)
 * ---------------------------------------
 * Every ADS weapon is described by its sight picture, not by a
 * hand-tuned place of the hand model: the rear and the front sight in
 * the coordinates of its first-person gun model, which way is up, and
 * how far the eye stays behind the rear sight (cg_vg_adssights.h, an
 * X-macro table the unit test reads too). cg_vg_adspose.c solves the
 * gun's place in front of the eye from that, so the sight line runs
 * through the eye along the view: rear and front sight on the screen
 * centre - where the bullets go - at every cg_fov and aspect ratio (a
 * straight line through the eye maps to the centre whatever the
 * projection). Why the dev3 hand-pose table went: cg_vg_adspose.h.
 *
 * A weapon in an ADS group without a row here still gets the zoom,
 * spread and speed (those are the server's), the gun just stays at the
 * hip. Every weapon of vg_BG_AdsWeaponGroup has a row; the akimbo
 * pistols are not in a group (two guns, no line of sight).
 */
typedef struct
{
	int weapon;
	vgAdsSight_t sight;
} vgAdsSightRow_t;

#define VG_ADS_SIGHT(wp, model, rx, ry, rz, fx, fy, fz, bx, by, bz, ux, uy, uz, relief) \
	{ wp, { { rx, ry, rz }, { fx, fy, fz }, { bx, by, bz }, { ux, uy, uz }, relief } },
static const vgAdsSightRow_t s_vgAdsSights[] =
{
#include "cg_vg_adssights.h"
};
#undef VG_ADS_SIGHT

/* Share of the stock bob / idle drift that stays at full aim. 0 would
 * glue the sights to the screen centre like a decal; a little sway
 * keeps the weapon alive while running, and the sights still settle on
 * the centre as soon as the player stands. */
#define VG_ADS_BOB_KEEP 0.12f

/* The crosshair hides from this shown fraction on (cg_vgAdsCrosshair 0). */
#define VG_ADS_XHAIR_HIDE 0.5f

static struct
{
	vg_ads_t set;       /* the server's settings ("vgads"), all-off without the key */
	float frac;         /* shown aim fraction, eased, 0..1                          */
	float zoom;         /* current zoom factor (1 = none)                           */
	qboolean toggled;   /* toggle mode: +useitem pressed by us and not yet released */
	int toggleWeapon;   /* cg.weaponSelect when the toggle went on                  */
} s_vgAds;

/** Press or release the engine's ADS button without a key number. */
static void CG_VgAds_Send(qboolean down)
{
	trap_SendConsoleCommand(down ? "+useitem\n" : "-useitem\n");
}

/** Release a toggled aim (no-op when nothing is toggled). */
static void CG_VgAds_Untoggle(void)
{
	if (s_vgAds.toggled)
	{
		s_vgAds.toggled = qfalse;
		CG_VgAds_Send(qfalse);
	}
}

void CG_VgAds_Init(void)
{
	Com_Memset(&s_vgAds, 0, sizeof(s_vgAds));
	s_vgAds.zoom = 1.f;
	/* The engine keeps its button state across map changes and cgame
	 * restarts: a toggle that was on when the last map ended would
	 * otherwise still be "down". Releasing an idle button is harmless. */
	CG_VgAds_Send(qfalse);
	/* A hold of the Alt Weapon key's aim goes with it: the release above
	 * already freed every key of the button, a hold left over would
	 * keep polling for a key the new map never pressed (cg_vg_adsalt.c). */
	CG_VgAdsAlt_Reset();
}

void CG_VgAds_Shutdown(void)
{
	CG_VgAds_Untoggle();
	/* ... and an aim held with the Alt Weapon key (cg_vg_adsalt.c). */
	CG_VgAdsAlt_Shutdown();
}

void CG_VgAds_Down_f(void)
{
	if (cg_vgAdsToggle.integer)
	{
		/* Only toggle on where aiming is possible at all: on a server
		 * without ADS the key would otherwise leave +useitem down for
		 * the whole map (harmless, but a later "vg_fun_ads 1" would
		 * start the player aiming without a key press). */
		if (s_vgAds.toggled)
		{
			CG_VgAds_Untoggle();
		}
		else if (s_vgAds.set.v[VG_ADS_ON])
		{
			s_vgAds.toggled      = qtrue;
			s_vgAds.toggleWeapon = cg.weaponSelect;
			CG_VgAds_Send(qtrue);
		}
		return;
	}
	/* Hold: forward the key number and time the engine appended to the
	 * bound "+vg_ads", so "-useitem <key>" releases exactly this key and
	 * a second key on the same command works like a stock button. */
	trap_SendConsoleCommand(va("+useitem %s %s\n", CG_Argv(1), CG_Argv(2)));
}

void CG_VgAds_Up_f(void)
{
	if (cg_vgAdsToggle.integer)
	{
		return;   /* toggle: the next press releases */
	}
	trap_SendConsoleCommand(va("-useitem %s %s\n", CG_Argv(1), CG_Argv(2)));
}

/** The aim stat to show: predicted, or interpolated between snapshots. */
static float CG_VgAds_ShownStat(void)
{
	const playerState_t *ps = &cg.predictedPlayerState;

	/* A followed player and a demo are not predicted: the stat comes
	 * with every snapshot (20 per second), so without interpolation a
	 * 200 ms raise would show as four jumps. */
	if ((cg.demoPlayback || (cg.snap->ps.pm_flags & PMF_FOLLOW))
	    && cg.nextSnap && cg.nextSnap->ps.clientNum == cg.snap->ps.clientNum
	    && !cg.nextFrameTeleport)
	{
		float a = (float)cg.snap->ps.stats[STAT_VG_ADS];
		float b = (float)cg.nextSnap->ps.stats[STAT_VG_ADS];
		float f = cg.frameInterpolation;

		if (f < 0.f)
		{
			f = 0.f;
		}
		else if (f > 1.f)
		{
			f = 1.f;
		}
		return a + f * (b - a);
	}
	return (float)ps->stats[STAT_VG_ADS];
}

void CG_VgAds_Frame(void)
{
	const playerState_t *ps = &cg.predictedPlayerState;
	float               f;

	(void)vg_ADS_Unpack(Info_ValueForKey(CG_ConfigString(CS_VG_FUN), VG_ADS_CS_KEY), &s_vgAds.set);

	/* End a toggled aim where it can not go on: the server switched ADS
	 * off, the player is dead, in limbo, a spectator or following
	 * (CG_VgAds_PlayerActive), the weapon was switched (the next weapon
	 * starts at the hip, a new press raises it), or the player sprints
	 * (aiming stops the sprint in pmove; in toggle mode the sprint key
	 * is how to get out). */
	if (s_vgAds.toggled)
	{
		usercmd_t cmd;
		qboolean  sprint;

		trap_GetUserCmd(trap_GetCurrentCmdNumber(), &cmd);
		sprint = (cmd.buttons & BUTTON_SPRINT) && (cmd.forwardmove || cmd.rightmove);
		if (!s_vgAds.set.v[VG_ADS_ON] || !CG_VgAds_PlayerActive()
		    || cg.weaponSelect != s_vgAds.toggleWeapon || sprint)
		{
			CG_VgAds_Untoggle();
		}
	}

	/* An aim held with the Alt Weapon key (cg_vg_adsalt.c) is checked
	 * with the settings just decoded: the key released, a switch to a
	 * weapon whose press would be the stock alt, death, limbo or the
	 * server switching ADS off end it here instead of leaving it stuck
	 * (weapalt has no key-up command of its own). */
	CG_VgAdsAlt_Frame();

	/* The shown fraction. pmove keeps the stat at 0 without the key and
	 * for weapons without sights, so the checks here only cover what
	 * pmove does not know: scope / binocular zoom and third person. */
	f = 0.f;
	if (s_vgAds.set.v[VG_ADS_ON] && !cg.zoomed && !cg.zoomedBinoc
	    && vg_ADS_GroupAllowed(&s_vgAds.set, vg_BG_AdsWeaponGroup(ps->weapon)))
	{
		f = vg_ADS_Frac((int)(CG_VgAds_ShownStat() + 0.5f));
	}
	/* Ease in and out (smoothstep): the weapon starts and stops softly,
	 * the integer ramp of the server stays linear underneath. */
	s_vgAds.frac = f * f * (3.f - 2.f * f);
	s_vgAds.zoom = vg_ADS_ZoomAt(&s_vgAds.set, s_vgAds.frac);
}

float CG_VgAds_Frac(void)
{
	return s_vgAds.frac;
}

float CG_VgAds_ZoomFov(float fov_x)
{
	if (s_vgAds.frac <= 0.f || cg.renderingThirdPerson || cg.showGameView
	    || cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{
		return fov_x;
	}
	return vg_ADS_ZoomFov(fov_x, s_vgAds.zoom);
}

float CG_VgAds_SensScale(void)
{
	float fov = cg_fov.value;

	if (s_vgAds.frac <= 0.f || cg.renderingThirdPerson)
	{
		return 1.f;
	}
	/* Same clamp as CG_CalcFov uses for cg_fov outside developer mode. */
	if (fov < 75.f)
	{
		fov = 75.f;
	}
	else if (fov > 160.f)
	{
		fov = 160.f;
	}
	return vg_ADS_SensScale(fov, s_vgAds.zoom, cg_vgAdsSensitivity.value, s_vgAds.frac);
}

/** The sight row of a weapon, NULL = none. */
static const vgAdsSight_t *CG_VgAds_Sight(int weapon)
{
	int i;

	for (i = 0; i < (int)(sizeof(s_vgAdsSights) / sizeof(s_vgAdsSights[0])); i++)
	{
		if (s_vgAdsSights[i].weapon == weapon)
		{
			return &s_vgAdsSights[i].sight;
		}
	}
	return NULL;
}

/**
 * "tag_weapon" of the hand model at the given frames, as a vgAdsFrame_t
 * (hand-model coordinates). The gun model sits on this tag; its idle
 * and its current state are what the recoil compensation compares.
 * qfalse when the model has no such tag (then no pose: the gun stays
 * where the stock code put it rather than somewhere wrong).
 */
static qboolean CG_VgAds_HandTag(const refEntity_t *hand, int frame, int oldframe, float backlerp, vgAdsFrame_t *out)
{
	refEntity_t   r = *hand;
	orientation_t tag;
	int           i;

	r.frame    = frame;
	r.oldframe = oldframe;
	r.backlerp = backlerp;
	if (trap_R_LerpTag(&tag, &r, "tag_weapon", 0) < 0)
	{
		return qfalse;
	}
	for (i = 0; i < 3; i++)
	{
		out->o[i] = tag.origin[i];
		VectorCopy(tag.axis[i], out->ax[i]);
	}
	return qtrue;
}

void CG_VgAds_ViewWeapon(refEntity_t *hand, int weapon, const vec3_t angles)
{
	const vgAdsSight_t *row = CG_VgAds_Sight(weapon);
	float              e    = s_vgAds.frac;
	vgAdsSight_t       sight;
	vgAdsFrame_t       gunView, tagIdle, tagNow, handView, base, target;
	vec3_t             baseAng, targetAng, fin;
	int                i, idle;

	if (e <= 0.f || !row || !hand->hModel)
	{
		return;
	}
	sight = *row;

	/* 1. The gun in front of the eye: its sight line through the eye along
	 *    the view (view space, cg_vg_adspose.c). */
	if (!vg_AdsPose_SolveGun(&sight, &gunView))
	{
		return;
	}

	/* 2. The hand model that carries it there. The engine draws the gun
	 *    on the hand's "tag_weapon" in the frame shown now (set by the
	 *    stock code before this call); during a shot that tag jumps (the
	 *    Colt's 8.7 units, a bolt rifle's 9.8) and would throw the rear
	 *    sight into the camera. VG_ADS_ANIM_KEEP of that jump stays. */
	idle = cg_weapons[weapon].weapAnimations[WEAP_IDLE1].firstFrame;
	if (!CG_VgAds_HandTag(hand, idle, idle, 0.f, &tagIdle)
	    || !CG_VgAds_HandTag(hand, hand->frame, hand->oldframe, hand->backlerp, &tagNow))
	{
		return;
	}
	vg_AdsPose_HandForGun(&gunView, &tagIdle, &tagNow, VG_ADS_ANIM_KEEP, &handView);

	/* 3. The view the sights point along. The stock gun angles are the
	 *    view (refdefViewAngles, which carry the recoil kick) plus d, the
	 *    bob / idle drift / lean, minus the kick. The sights point along
	 *    the view WITHOUT the kick - where the bullets go - plus
	 *    VG_ADS_BOB_KEEP of d; so a shot's kick shows as the sights
	 *    dipping under the centre and coming back. Differences go
	 *    through AngleNormalize180: the stock angles may come back from
	 *    AxisToAngles in another 360-degree range than the view's. The
	 *    gun's place and turn both hang off this one frame - dev3 took
	 *    the place from the kicked view axes and the turn from Euler sums,
	 *    and the two disagreed while looking up or down and in a kick. */
	for (i = 0; i < 3; i++)
	{
		float d = AngleNormalize180(angles[i] + cg.kickAngles[i] - cg.refdefViewAngles[i]);

		baseAng[i] = cg.refdefViewAngles[i] - cg.kickAngles[i] + VG_ADS_BOB_KEEP * d;
	}
	VectorCopy(cg.refdef_current->vieworg, base.o);
	AnglesToAxis(baseAng, base.ax);
	vg_AdsPose_Compose(&handView, &base, &target);

	/* 4. Blend from the stock place (bob, landing dip, prone shift, lean
	 *    and the ETL field-of-view shift included) to the target with the
	 *    eased aim fraction. At full aim the target REPLACES the stock
	 *    place, so the alignment does not depend on any stock offset. On
	 *    the way, the turn is blended as angles (the shortest way per
	 *    angle); at full aim the solved axes are used as they are. */
	for (i = 0; i < 3; i++)
	{
		hand->origin[i] += e * (target.o[i] - hand->origin[i]);
	}
	if (e >= 1.f)
	{
		for (i = 0; i < 3; i++)
		{
			VectorCopy(target.ax[i], hand->axis[i]);
		}
		return;
	}
	AxisToAngles(target.ax, targetAng);
	for (i = 0; i < 3; i++)
	{
		fin[i] = angles[i] + e * AngleNormalize180(targetAng[i] - angles[i]);
	}
	AnglesToAxis(fin, hand->axis);
}

/*
 * Sleeve fade
 * -----------
 * Seen from the eye, the left sleeve of the two-handed weapons hangs in
 * the lower half of the picture (the owner's Thompson and M1 Garand
 * screenshots). The stock .weap skins give it the team's arm texture;
 * for each such skin a twin in models/vanguard/ads/ lists the same
 * surfaces with the same textures, only the sleeve (FG42: and the left
 * hand) on a shader that fades with the entity alpha
 * (scripts/vanguard_ads.shader). While aiming, CG_AddPlayerWeapon draws
 * those parts through the twin; at the hip nothing changes. Text assets
 * only: no model or texture of the game is changed or copied.
 */
static const char *const s_vgAdsFadeNames[][2] =
{
	{ "models/weapons2/mp40/mp40_allied.skin",            "models/vanguard/ads/mp40_allied.skin"      },
	{ "models/weapons2/mp40/mp40_axis.skin",              "models/vanguard/ads/mp40_axis.skin"        },
	{ "models/weapons2/thompson/thompson_allied.skin",    "models/vanguard/ads/thompson_allied.skin"  },
	{ "models/weapons2/thompson/thompson_axis.skin",      "models/vanguard/ads/thompson_axis.skin"    },
	{ "models/multiplayer/kar98/kar98_allied.skin",       "models/vanguard/ads/kar98_allied.skin"     },
	{ "models/multiplayer/kar98/kar98_axis.skin",         "models/vanguard/ads/kar98_axis.skin"       },
	{ "models/multiplayer/m1_garand/m1_garand_allied.skin", "models/vanguard/ads/m1_garand_allied.skin" },
	{ "models/multiplayer/m1_garand/m1_garand_axis.skin", "models/vanguard/ads/m1_garand_axis.skin"   },
	{ "models/multiplayer/mg42/mg42_allied.skin",         "models/vanguard/ads/mg42_allied.skin"      },
	{ "models/multiplayer/mg42/mg42_axis.skin",           "models/vanguard/ads/mg42_axis.skin"        },
	{ "models/weapons2/fg42/fg42_allied.skin",            "models/vanguard/ads/fg42_allied.skin"      },
	{ "models/weapons2/fg42/fg42_axis.skin",              "models/vanguard/ads/fg42_axis.skin"        },
};

#define VG_ADS_FADE_SKINS ((int)(sizeof(s_vgAdsFadeNames) / sizeof(s_vgAdsFadeNames[0])))

/* [i][0] stock skin handle, [i][1] its twin; 0 = not available */
static qhandle_t s_vgAdsFadeSkin[VG_ADS_FADE_SKINS][2];

void CG_VgAds_RegisterFade(void)
{
	int i;

	for (i = 0; i < VG_ADS_FADE_SKINS; i++)
	{
		/* The renderer keeps one handle per skin name: the stock handle
		 * found here is the one the weapon's .weap got. */
		s_vgAdsFadeSkin[i][0] = trap_R_RegisterSkin(s_vgAdsFadeNames[i][0]);
		s_vgAdsFadeSkin[i][1] = s_vgAdsFadeSkin[i][0] ? trap_R_RegisterSkin(s_vgAdsFadeNames[i][1]) : 0;
	}
}

qboolean CG_VgAds_FadeSkin(refEntity_t *ent, int weapon)
{
	int i;

	/* Only while the sights come up, only for a weapon with a sight row
	 * (the one whose pose this file sets), only for a stock skin with a
	 * twin. */
	if (s_vgAds.frac <= 0.f || !ent->customSkin || !CG_VgAds_Sight(weapon))
	{
		return qfalse;
	}
	for (i = 0; i < VG_ADS_FADE_SKINS; i++)
	{
		if (s_vgAdsFadeSkin[i][1] && s_vgAdsFadeSkin[i][0] == ent->customSkin)
		{
			float a = vg_AdsPose_SleeveAlpha(s_vgAds.frac);

			ent->customSkin    = s_vgAdsFadeSkin[i][1];
			ent->shaderRGBA[0] = 255;
			ent->shaderRGBA[1] = 255;
			ent->shaderRGBA[2] = 255;
			ent->shaderRGBA[3] = (byte)(a * 255.f + 0.5f);
			return qtrue;
		}
	}
	return qfalse;
}


qboolean CG_VgAds_HideCrosshair(void)
{
	return (!cg_vgAdsCrosshair.integer && s_vgAds.frac >= VG_ADS_XHAIR_HIDE) ? qtrue : qfalse;
}

/*
 * Accessors for aiming with the Alt Weapon key (cg_vg_adsalt.c, owner
 * decision 2026-12-13). That path reuses this file's input (the
 * +useitem button, CG_VgAds_Down_f for the toggle) and state instead of
 * keeping its own copy: one decoded settings block, one toggle (it
 * calls CG_VgAds_Down_f), one definition of "a player who can aim at
 * all".
 */

const vg_ads_t *CG_VgAds_Settings(void)
{
	return &s_vgAds.set;
}

qboolean CG_VgAds_PlayerActive(void)
{
	const playerState_t *ps = &cg.predictedPlayerState;

	/* Moved here unchanged from CG_VgAds_Frame's toggle check (dev3), so
	 * the toggle and the Alt Weapon key agree on it: a normal, living player
	 * in a team, not in limbo, not following anyone, not a demo. */
	if (ps->pm_type != PM_NORMAL || ps->stats[STAT_HEALTH] <= 0
	    || (ps->pm_flags & (PMF_LIMBO | PMF_FOLLOW)) || cg.demoPlayback
	    || ps->persistant[PERS_TEAM] == TEAM_SPECTATOR)
	{
		return qfalse;
	}
	return qtrue;
}
