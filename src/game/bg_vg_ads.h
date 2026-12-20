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
 * bg_vg_ads.h - SDK-free rules of the fun-mode feature "aim down sights"
 * (ADS, iron sights; vg_fun_ads*). Owner-approved 2026-12-13: the player
 * raises the weapon and looks through its sights, for an accuracy bonus
 * at reduced speed, with a slight zoom. Cup stays stock.
 *
 * The feature in one paragraph (long form: docs/VG_FUN_MODE.md)
 * ---------------------------------------------------------------------
 * While the ADS key is held (or toggled on, client cvar cg_vgAdsToggle)
 * and the weapon in hand is one of vg_fun_ads_weapons, the aim fraction
 * rises from 0 to 1 within vg_fun_ads_time ms (and falls back the same
 * way). At fraction f the bullet spread is multiplied by
 * 1 + f * (vg_fun_ads_spread - 1), the movement speed by
 * 1 + f * (vg_fun_ads_speed - 1), and the view zooms by
 * 1 + f * (vg_fun_ads_zoom - 1). Sprinting is not possible while the
 * sights are wanted (aiming stops the sprint). No ADS while the weapon
 * is switched or reloaded, on a ladder, swimming, mounted on an MG /
 * AA gun / tank, with binoculars or a scope up, dead, in limbo or
 * playing dead. Prone IS allowed - lying down and aiming through the
 * sights is the most natural aim of all (bg_pmove.c vg_PM_AdsTick).
 *
 * Why the fraction ramps (and is not a switch)
 * -------------------------------------------
 * A switch would give full accuracy the moment the key goes down; a
 * player could tap ADS for every shot at no cost. With the ramp the
 * bonus needs the same time as the sights need to come up - what you
 * see is what you get, and vg_fun_ads_time is a real trade-off knob.
 *
 * How the state reaches everybody (netcode)
 * -----------------------------------------
 * Input: the client's ADS key drives the engine's "+useitem" button
 * (usercmd_t buttons bit 2, value VG_ADS_BUTTON). That bit is unused by
 * ETLegacy and vanilla 2.60b alike (q_shared.h: BUTTON_USE_HOLDABLE is
 * commented out as "obsolete/unused"), both engines send it in every
 * usercmd, and a mod cannot add a new usercmd field - so the existing
 * free bit is the only way an input reaches the server's pmove AND the
 * client's prediction in the same command. (ETLegacy masks the cgame's
 * own usercmd flags to one bit, so they are no option; the wbuttons
 * bits 2 and 6 have no engine command that sets them.)
 * State: the aim fraction lives in playerState stats[STAT_VG_ADS] in
 * 1/30000 steps (0..VG_ADS_FULL). pmove advances it with the command time on the
 * server and in cgame's prediction from the same usercmds, exactly like
 * the crouch-slide counter, so there is nothing to correct. Spectators
 * who follow the player get the playerState (SpectatorClientEndFrame
 * copies it), and a demo records it, so both see the sights come up.
 * Settings: the server decides once per frame and publishes all six
 * values as ONE packed integer key "vgads" in CS_VG_FUN (floats x100);
 * qagame's pmove decodes the very string it published, cgame decodes
 * the configstring - same digits, same function, same result. The key
 * is absent while vg_fun is 0 or vg_fun_ads is 0, so a cup server's
 * CS_VG_FUN is byte-identical to before and every hook is a no-op.
 *
 * C90 and only <string.h>/<math.h>, so tests/ads/test_vg_ads.c pins
 * every rule with a plain compiler; cgame and qagame compile the same
 * file (ETLSources.cmake globs src/game/bg_*.c into both).
 *
 * Clean-room: our own design and code. Other ET mods have iron sights;
 * none of their code was looked at or used, only the public idea "aim
 * through the sights of the weapon for better accuracy".
 */

#ifndef VANGUARD_GAME_BG_VG_ADS_H
#define VANGUARD_GAME_BG_VG_ADS_H

/** CS_VG_FUN key of the packed ADS settings (vg_ADS_Pack). */
#define VG_ADS_CS_KEY "vgads"

/** usercmd_t buttons bit of the ADS key: the engine's "+useitem"
 *  (KB_BUTTONS2, 1 << 2), see the file comment for why this bit. */
#define VG_ADS_BUTTON 4

/** stats[STAT_VG_ADS] at full aim. stats[] travel as signed 16-bit, so
 *  30000 is about the largest round number that fits; the fine unit
 *  keeps the integer step per command (msec * 30000 / time) exact
 *  enough that the time to full aim does not depend on the player's
 *  frame rate (with per mille, 8 ms commands and 300 ms lost 2.5 %). */
#define VG_ADS_FULL 30000

/* Weapon groups of vg_fun_ads_weapons (a bitmask). The mapping of the
 * weapons to these groups is vg_BG_AdsWeaponGroup (bg_pmove.c), the
 * per-weapon sight poses are in cgame (cg_vg_ads.c).
 *
 * Sniper split (owner, 2026-12-13: "with sniper weapons it must be
 * off"): up to v0.25.0-dev3 bit 4 also held the covert ops' K43 and
 * Garand and bit 8 was the FG42, default 31 = all. Since then the
 * sniper rifles have their own bit 32 and the FG42 moved to bit 64, both
 * off by default (23). Bit 8 is RETIRED, not reused: every server that
 * ran dev3 saved "vg_fun_ads_weapons 31" in its etconfig.cfg (archived
 * cvars are written out), and with bit 8 dead that stored 31 gives
 * exactly the new default - no operator has to touch a config (owner
 * rule: zero-touch updates). vg_ADS_FromFloat drops bit 8, so it never
 * reaches the configstring. */
#define VG_ADS_GRP_PISTOL  1    /* Luger, Colt, silenced Luger / Colt (no akimbo)       */
#define VG_ADS_GRP_SMG     2    /* MP40, Thompson, Sten, MP34                           */
#define VG_ADS_GRP_RIFLE   4    /* Kar98, Carbine (the engineer rifles) without grenade */
#define VG_ADS_GRP_RETIRED 8    /* retired: was the FG42 until v0.25.0-dev3, ignored    */
#define VG_ADS_GRP_MG      16   /* MG42 / Browning carried (not set up)                 */
#define VG_ADS_GRP_SNIPER  32   /* K43, Garand without scope (covert ops sniper rifles) */
#define VG_ADS_GRP_FG42    64   /* FG42 without scope                                   */
/* Every live group (bit 8 left out on purpose, see above). */
#define VG_ADS_GRP_ALL     (VG_ADS_GRP_PISTOL | VG_ADS_GRP_SMG | VG_ADS_GRP_RIFLE | VG_ADS_GRP_MG \
	                        | VG_ADS_GRP_SNIPER | VG_ADS_GRP_FG42)
/* The default of vg_fun_ads_weapons: all but the sniper rifles and the
 * FG42 (1 + 2 + 4 + 16 = 23). Kept as a define for the unit test; the
 * cvar default string in bg_vg_ads.c must say the same. */
#define VG_ADS_GRP_DEFAULT (VG_ADS_GRP_PISTOL | VG_ADS_GRP_SMG | VG_ADS_GRP_RIFLE | VG_ADS_GRP_MG)

/* The settings, in the order of the table in bg_vg_ads.c and of the
 * packed string. */
typedef enum
{
	VG_ADS_ON = 0,      /* vg_fun_ads: 0 off, 1 on                                */
	VG_ADS_SPREAD,      /* vg_fun_ads_spread x100: spread multiplier at full aim  */
	VG_ADS_SPEED,       /* vg_fun_ads_speed x100: move speed multiplier at full aim */
	VG_ADS_ZOOM,        /* vg_fun_ads_zoom x100: view zoom factor at full aim      */
	VG_ADS_TIME,        /* vg_fun_ads_time: ms from 0 to full aim (and back)       */
	VG_ADS_WEAPONS,     /* vg_fun_ads_weapons: VG_ADS_GRP_* bitmask                */
	VG_ADS_NUM_SETTINGS
} vg_ads_setting_t;

/** One setting: its cvar, the default (as the cvar string), the clamp
 *  and the fixed-point scale of the packed value (1 or 100). */
typedef struct
{
	const char *cvar;
	const char *def;
	float min;
	float max;
	int scale;
} vg_ads_def_t;

/** The decoded settings (all integers, already clamped). */
typedef struct
{
	int v[VG_ADS_NUM_SETTINGS];
} vg_ads_t;

/** @brief Setting i of the table, NULL out of range. */
const vg_ads_def_t *vg_ADS_Setting(int i);

/** @brief The packed integer for setting i from the cvar's float value:
 *         clamped to [min, max], times scale, rounded. The weapon mask
 *         is truncated instead and loses the retired bit 8
 *         (VG_ADS_GRP_RETIRED), so only live groups are ever sent. */
int vg_ADS_FromFloat(int i, float value);

/**
 * @brief Pack the settings into out ("1 60 60 120 200 23"). Off
 *        (v[VG_ADS_ON] 0) packs to "" so the key disappears from the
 *        configstring. Returns 0 if out is too small (out is then "").
 */
int vg_ADS_Pack(char *out, int size, const vg_ads_t *s);

/**
 * @brief Unpack; every field range-checked against the table. Garbage,
 *        an empty string or a wrong field count give 0 and an all-off
 *        state, so a broken key can only switch the feature off.
 */
int vg_ADS_Unpack(const char *in, vg_ads_t *s);

/** @brief 1 if ADS runs and the weapon group is in vg_fun_ads_weapons. */
int vg_ADS_GroupAllowed(const vg_ads_t *s, int group);

/*
 * Aim down sights on the stock Alt Weapon key ("weapalt", MOUSE2 in both
 * stock layouts). Owner decisions 2026-12-13: "It must be possible to
 * put two functions on MOUSE2", smart by weapon, and "like the knife
 * throw, it should simply be bound directly to the alt function" - so no
 * extra command or bind: cgame's weapalt (cg_weapons.c CG_AltWeapon_f)
 * asks vg_ADS_AltBranch first, the way the fun-mode knife throw hooks
 * weapalt for the knife. Where the weapon has an alt function the
 * player can use (scope, rifle grenade, silencer, MG bipod), weapalt
 * stays exactly stock; where it has none, it aims down the sights. The
 * rules are here, SDK-free, so tests/ads/test_vg_adsalt.c can pin every
 * weapon, class and server setting; cgame (cg_vg_adsalt.c) only gathers
 * the inputs and carries out the branch. Long form: docs/VG_FUN_MODE.md,
 * "Aim down sights", "The Alt Weapon key aims too".
 */

/** The two things one weapalt press can do - never both. */
#define VG_ADS_ALT_STOCK 0   /* the stock weapalt, unchanged (incl. the knife throw) */
#define VG_ADS_ALT_ADS   1   /* aim down sights, as the "+vg_ads" key does         */

/** Inputs of one decision, gathered by cgame at the press. */
typedef struct
{
	int onAlt;      /* cg_vgAdsOnAlt: 0 = the player wants weapalt fully stock   */
	int group;      /* vg_BG_AdsWeaponGroup(cg.weaponSelect), 0 = no sights      */
	int altUsable;  /* vg_ADS_AltUsable() for that weapon                        */
	int active;     /* an alive player in the game: not dead, in limbo,          */
	                /* spectating, following, mounted, multiview, a demo         */
} vg_ads_altin_t;

/**
 * @brief Does the weapon in hand have an alt function this player can
 *        use? The structural half of the stock alt switch
 *        (cg_weapons.c CG_AltWeapon_f, its last test): an alt weapon in
 *        the weapon table (alt), which the player owns (ownsAlt; the
 *        covert ops' silencer is the class-bound case: only covert ops
 *        get it), and for a rifle grenade (altIsRiflenade) also ammo for
 *        it (altHasAmmo) - stock switches to a scope or the MG bipod even
 *        with an empty magazine, but never to an empty rifle grenade.
 *        altIsSilencer: the alt only screws the silencer on or off
 *        (Luger <-> silenced Luger, Colt <-> silenced Colt). That never
 *        counts as usable: owner decision 2026-12-20 ("with our sights
 *        it does not work with silenced weapons, he screws the silencer
 *        off") - on the pistols the Alt Weapon key always aims.
 *        Momentary states (switch delay, reload, a switch in progress)
 *        are deliberately NOT part of it: a press in such a moment stays
 *        the stock alt, which ignores it exactly as it always did,
 *        instead of turning into an aim the player did not ask for.
 */
int vg_ADS_AltUsable(int alt, int altIsRiflenade, int altIsSilencer, int ownsAlt, int altHasAmmo);

/**
 * @brief The branch of one weapalt press (VG_ADS_ALT_*):
 *   1. the player switched it off (cg_vgAdsOnAlt 0): stock;
 *   2. not an active player: stock (as spectator / in limbo weapalt is
 *      "follow the previous player", dead or mounted it does nothing);
 *   3. ADS off (no "vgads" key: cup, vg_fun_ads 0, Trickjump) or the
 *      weapon's group not in vg_fun_ads_weapons (knife, akimbo, panzer,
 *      binoculars, the scoped modes, ...): stock - so weapalt is exactly
 *      stock on every server without ADS and for every such weapon, and
 *      the knife throw (fun mode, knife = group 0) is never touched;
 *   4. a usable alt (vg_ADS_AltUsable): stock (scope, rifle grenade,
 *      MG bipod - the owner's choice: the alt function wins; NOT the
 *      silencer since 2026-12-20, the pistols aim);
 *   5. otherwise: aim down sights. Whether the sights may come up right
 *      now (reload, a weapon switch still raising the gun, ladder,
 *      swimming, binoculars, play dead) is NOT decided here: that is
 *      pmove's rule for every ADS input (bg_pmove.c vg_PM_AdsTick), so a
 *      held key raises them as soon as the block ends, like +vg_ads -
 *      the press right after a weapon switch is not lost.
 */
int vg_ADS_AltBranch(const vg_ads_t *s, const vg_ads_altin_t *in);

/*
 * Hold mode on the alt key. weapalt is a press-only command: the engine
 * sends no key-up for it (only "+" commands get "-cmd <key>"). So the
 * aim is held by the key(s) weapalt is bound to, polled every frame
 * with trap_Key_IsDown (a stock 2.60b syscall, CG_KEY_ISDOWN, like
 * CG_KEY_BINDINGTOKEYS that finds the keys). The engine's +useitem
 * button is pressed with the first bound key's number as its key id, so
 * "-useitem <id>" releases exactly this hold and a +vg_ads key held at
 * the same time keeps aiming. Toggle mode (cg_vgAdsToggle 1) needs none
 * of this: a weapalt press toggles exactly like a +vg_ads press.
 */
#define VG_ADS_KEY_FREE (-1)   /* no hold / no key to watch       */
#define VG_ADS_KEY_BUSY (-2)   /* a hold is already running       */

typedef struct
{
	int key;   /* the +useitem key id of the running hold, VG_ADS_KEY_FREE = none */
	int k1;    /* the keys bound to weapalt at the press (-1 = none)            */
	int k2;
} vg_ads_althold_t;

/** @brief No hold (new map, vid_restart, shutdown). */
void vg_ADS_AltHoldReset(vg_ads_althold_t *h);

/**
 * @brief A hold-mode ADS press: k1 / k2 are the keys bound to weapalt
 *        (-1 = none), down1 / down2 whether they are down right now.
 * @return the key id to press "+useitem" with; VG_ADS_KEY_FREE when no
 *         bound key is down (weapalt came from the console, a script or
 *         a tap shorter than a frame: there is nothing to hold, the
 *         caller runs the stock weapalt instead); VG_ADS_KEY_BUSY when a
 *         hold already runs (the second key of the bind: nothing new).
 */
int vg_ADS_AltHoldBegin(vg_ads_althold_t *h, int k1, int k2, int down1, int down2);

/**
 * @brief Once per frame while a hold runs: it ends when neither bound
 *        key is down any more (the release), or when stillAds is 0 - the
 *        weapon changed to one whose press would be stock (MP40 -> the
 *        covert ops' K43), the player died, went to limbo, mounted a
 *        gun, the server switched ADS off, the player set cg_vgAdsOnAlt
 *        0. Nothing stays stuck, and the alt function is never started
 *        by a switch: only a new press can.
 * @return the key id to release with "-useitem", or VG_ADS_KEY_FREE.
 */
int vg_ADS_AltHoldPoll(vg_ads_althold_t *h, int stillAds, int down1, int down2);

/** @brief 1 while a hold runs (cgame skips the per-frame work otherwise). */
int vg_ADS_AltHoldActive(const vg_ads_althold_t *h);

/**
 * @brief Advance the aim fraction (stats[STAT_VG_ADS], 0..VG_ADS_FULL) by
 *        msec of command time towards VG_ADS_FULL while want is 1, or
 *        towards 0 while want is 0. vg_fun_ads_time 0 jumps at once.
 *        Integer maths only: the server and cgame's prediction step the
 *        same commands and must land on the same value.
 * @return the new value, always 0..VG_ADS_FULL; 0 while ADS is off.
 */
int vg_ADS_Tick(const vg_ads_t *s, int stat, int msec, int want);

/** @brief The aim fraction 0..1 of a stats[STAT_VG_ADS] value. */
float vg_ADS_Frac(int stat);

/** @brief Bullet spread multiplier at this stat (1.0 = stock). */
float vg_ADS_SpreadScale(const vg_ads_t *s, int stat);

/** @brief Movement speed multiplier at this stat (1.0 = stock). */
float vg_ADS_SpeedScale(const vg_ads_t *s, int stat);

/** @brief View zoom factor at this fraction (1.0 = no zoom). The visual
 *         side takes a smoothed fraction, hence the float argument. */
float vg_ADS_ZoomAt(const vg_ads_t *s, float frac);

/**
 * @brief A horizontal field of view (degrees) zoomed by zoom: the angle
 *        whose tangent is tan(fov / 2) / zoom, doubled. Zooming the
 *        tangent, not the angle, keeps the magnification the same in
 *        the screen centre for every cg_fov. zoom <= 1 returns fov.
 */
float vg_ADS_ZoomFov(float fov, float zoom);

/**
 * @brief Mouse sensitivity multiplier at a zoom: user > 0 is the
 *        player's own factor (cg_vgAdsSensitivity) blended in with
 *        frac; user <= 0 is "automatic": the ratio of the zoomed and
 *        the plain tangent, so the aim moves across the screen at the
 *        same speed as without the zoom.
 */
float vg_ADS_SensScale(float fov, float zoom, float user, float frac);

#endif /* VANGUARD_GAME_BG_VG_ADS_H */
