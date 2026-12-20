/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * cg_vg_adsalt.c - aim down sights on the stock Alt Weapon key. Header:
 * cg_vg_adsalt.h; rules: src/game/bg_vg_ads.h (vg_ADS_AltBranch,
 * vg_ADS_AltHold*); player docs: docs/VG_FUN_MODE.md "Aim down sights".
 *
 * Why weapalt itself and not a key of its own
 * -------------------------------------------
 * The owner wants both functions on MOUSE2 and "simply bound directly
 * to the alt function, like the knife throw" (2026-12-13). MOUSE2 is
 * weapalt in both stock layouts, so every player gets the feature
 * without touching a bind, and the fun-mode knife throw already showed
 * the pattern: CG_AltWeapon_f asks the mod first and otherwise runs
 * unchanged. Here the question comes right after its stock "nothing to
 * do" checks (spectator / follow, respawn, mounted, frozen, dead,
 * binocular zoom), so those keep their stock meaning before anything
 * else is looked at. The separate "+vg_ads" key stays for players who
 * want ADS on a key of its own (also on weapons with an alt function).
 *
 * What one press does (decided ON PRESS, never both)
 * --------------------------------------------------
 * The weapon is cg.weaponSelect, the weapon the stock alt switch looks
 * at (the one in hand, or the one being switched to).
 *   - stock: CG_AltWeapon_f simply goes on - scope, rifle grenade,
 *     silencer, MG bipod, the binoculars, the knife throw of fun mode,
 *     cg_weapaltReloads, quick chat: all exactly as before;
 *   - ADS: the same input +vg_ads uses, the engine's +useitem button
 *     (bg_vg_ads.h VG_ADS_BUTTON). Toggle mode (cg_vgAdsToggle 1) calls
 *     CG_VgAds_Down_f itself: one press up, the next down, ended by a
 *     weapon switch, sprint, death, limbo like every toggled aim. Hold
 *     mode (default): weapalt has no key-up command, so the key(s)
 *     bound to weapalt are polled every frame (trap_Key_IsDown) and the
 *     button comes up when they are released. The block rules (reload,
 *     ladder, swimming, scope, binoculars, play dead) stay in pmove for
 *     both inputs (vg_PM_AdsTick); nothing here duplicates them.
 *
 * Both syscalls exist on every client the mod supports: CG_KEY_ISDOWN
 * and CG_KEY_BINDINGTOKEYS are stock 2.60b imports (before the ETLegacy
 * extension block of cg_public.h) and read the same engine key table
 * (keys[].down, keys[].binding) in 2.60b and ETLegacy.
 *
 * Clean-room: own design and code.
 */

#include "cg_local.h"
#include "cg_vg_ads.h"
#include "cg_vg_adsalt.h"
#include "../game/bg_vg_ads.h"

/* The running hold-mode aim of the alt key (bg_vg_ads.h). */
static vg_ads_althold_t s_vgAdsAltHold = { VG_ADS_KEY_FREE, -1, -1 };

/**
 * Does the weapon have an alt function this player can use? The table's
 * alt weapon, owned, and for a rifle grenade loaded - the structural
 * part of the last test in CG_AltWeapon_f (vg_ADS_AltUsable explains
 * what is left out on purpose). Ownership is where the class shows: the
 * server gives the silenced pistol only to covert ops (g_client.c
 * AddWeaponToPlayer), scope / bipod / launcher to everyone with the
 * weapon, rifle grenades to engineers (and a picked-up rifle's load).
 */
static int CG_VgAdsAlt_AltUsable(int weapon)
{
	weapon_t alt;
	int      riflenade;
	int      silencer;

	if (weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS)
	{
		return 0;
	}
	alt = GetWeaponTableData(weapon)->weapAlts;
	if (alt <= WP_NONE || alt >= WP_NUM_WEAPONS)
	{
		return 0;
	}
	riflenade = (GetWeaponTableData(alt)->type & WEAPON_TYPE_RIFLENADE) ? 1 : 0;
	/* weapon and alt both pistols = the alt is the silencer on / off
	 * (Luger <-> silenced Luger, Colt <-> silenced Colt); it does not win
	 * over the sights (vg_ADS_AltUsable, owner decision 2026-12-20) */
	silencer = (vg_BG_AdsWeaponGroup(weapon) == VG_ADS_GRP_PISTOL && vg_BG_AdsWeaponGroup(alt) == VG_ADS_GRP_PISTOL) ? 1 : 0;
	/* Stock asks CG_WeaponSelectable for the launcher: owned AND loaded
	 * (and not mounted - a mounted player is not "active" below anyway). */
	return vg_ADS_AltUsable(alt, riflenade, silencer, COM_BitCheck(cg.predictedPlayerState.weapons, alt) ? 1 : 0,
	                        riflenade ? (CG_WeaponSelectable(alt, qfalse) ? 1 : 0) : 1);
}

/**
 * A player for whom weapalt may aim: the same "can aim at all" as the
 * toggle (CG_VgAds_PlayerActive), plus the two stock states in which
 * weapalt has its own meaning or none: multiview (followprev) and a
 * mounted MG / AA gun / tank (CG_AltWeapon_f ignores the key there; the
 * hold also ends when the player mounts one).
 */
static int CG_VgAdsAlt_Active(void)
{
	if (!cg.snap)
	{
		return 0;
	}
#ifdef FEATURE_MULTIVIEW
	if (cg.mvTotalClients > 0)
	{
		return 0;
	}
#endif
	if (BG_PlayerMounted(cg.predictedPlayerState.eFlags))
	{
		return 0;
	}
	return CG_VgAds_PlayerActive() ? 1 : 0;
}

/** The branch a weapalt press would take right now (bg_vg_ads.h). */
static int CG_VgAdsAlt_Branch(void)
{
	vg_ads_altin_t in;

	in.onAlt     = cg_vgAdsOnAlt.integer ? 1 : 0;
	in.group     = vg_BG_AdsWeaponGroup(cg.weaponSelect);
	in.altUsable = CG_VgAdsAlt_AltUsable(cg.weaponSelect);
	in.active    = CG_VgAdsAlt_Active();
	return vg_ADS_AltBranch(CG_VgAds_Settings(), &in);
}

/* WHY here, after the dev block and not as its "#else": tools/strip_dev.py
 * deletes a dev block from its #ifdef to its #endif, an #else branch
 * included, so the stable fallback vanished with the dev code and the
 * stripped cgame no longer compiled (implicit declaration of
 * VG_ADSALT_DIAG). The no-op lives outside instead: the dev build has the
 * macro already, the stable build gets this one, the strip leaves it
 * alone. (No dev-switch name in this comment: it survives the strip, and
 * strip_dev.py --check fails on that token.) docs/DEV_PIPELINE.md, rule
 * "No #else in a dev block"; strip_dev.py --apply refuses one. */
#ifndef VG_ADSALT_DIAG
#define VG_ADSALT_DIAG(what, key) ((void)0)
#endif

/** Is key down? -1 (not bound) never is. */
static int CG_VgAdsAlt_KeyDown(int key)
{
	return (key > 0 && trap_Key_IsDown(key)) ? 1 : 0;
}

qboolean CG_VgAdsAlt_Weapalt(void)
{
	int k1 = -1, k2 = -1, key;

	if (CG_VgAdsAlt_Branch() != VG_ADS_ALT_ADS)
	{
		VG_ADSALT_DIAG("stock", -1);
		return qfalse;   /* stock weapalt, unchanged */
	}
	if (cg_vgAdsToggle.integer)
	{
		VG_ADSALT_DIAG("ads-toggle", -1);
		/* +vg_ads's toggle, so both keys share one toggled aim: on, or
		 * off again; CG_VgAds_Frame ends it on a weapon switch, sprint,
		 * death or limbo. */
		CG_VgAds_Down_f();
		return qtrue;
	}
	/* Hold: watch the key(s) bound to weapalt (lower case, as the
	 * syscall wants). The command runs in the frame of the key-down, so
	 * the pressed key is down now. */
	trap_Key_KeysForBinding("weapalt", &k1, &k2);
	key = vg_ADS_AltHoldBegin(&s_vgAdsAltHold, k1, k2, CG_VgAdsAlt_KeyDown(k1), CG_VgAdsAlt_KeyDown(k2));
	if (key == VG_ADS_KEY_FREE)
	{
		VG_ADSALT_DIAG("stock-nokey", -1);
		return qfalse;   /* nothing to hold (console, script, a sub-frame tap): stock */
	}
	VG_ADSALT_DIAG(key == VG_ADS_KEY_BUSY ? "ads-hold-busy" : "ads-hold", key);
	if (key != VG_ADS_KEY_BUSY)
	{
		/* The key's number as the button's key id: "-useitem <id>"
		 * releases exactly this hold, a +vg_ads key keeps its own. */
		trap_SendConsoleCommand(va("+useitem %d\n", key));
	}
	return qtrue;
}

void CG_VgAdsAlt_Frame(void)
{
	vg_ads_althold_t *h = &s_vgAdsAltHold;
	int              key;

	if (!vg_ADS_AltHoldActive(h))
	{
		return;   /* the usual case: no hold, nothing to poll */
	}
	/* The engine clears every key's down state when the console or a
	 * menu opens (Key_ClearStates), so opening one ends the aim too. */
	key = vg_ADS_AltHoldPoll(h, CG_VgAdsAlt_Branch() == VG_ADS_ALT_ADS,
	                         CG_VgAdsAlt_KeyDown(h->k1), CG_VgAdsAlt_KeyDown(h->k2));
	if (key != VG_ADS_KEY_FREE)
	{
		VG_ADSALT_DIAG("release", key);
		trap_SendConsoleCommand(va("-useitem %d\n", key));
	}
}

void CG_VgAdsAlt_Reset(void)
{
	vg_ADS_AltHoldReset(&s_vgAdsAltHold);
}

void CG_VgAdsAlt_Shutdown(void)
{
	/* stillAds 0 ends a running hold and returns its key id. */
	int key = vg_ADS_AltHoldPoll(&s_vgAdsAltHold, 0, 0, 0);

	if (key != VG_ADS_KEY_FREE)
	{
		trap_SendConsoleCommand(va("-useitem %d\n", key));
	}
}
