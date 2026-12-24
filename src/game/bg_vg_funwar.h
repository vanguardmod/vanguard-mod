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
 * bg_vg_funwar.h — the SDK-free rules behind weapon wars
 * (vg_fun_weaponwar), the admin commands !war / !insanity and the
 * fun-mode cameras (v0.14.0).
 *
 * Why one table instead of a switch per mode
 * ------------------------------------------
 * Up to v0.13 every weapon-war mode was a hand-written case in four
 * places (parser in qagame, parser again in bg_pmove.c for cgame, war
 * weapon, damage MOD check). Adding eight modes that way means 32 new
 * cases that must agree with each other — a typo in one of them makes
 * cgame predict a war the server does not run. So the modes now live in
 * ONE table here (name, weapon, flags, defaults). qagame, cgame (through
 * bg_pmove.c) and the admin command all read the same table, and
 * tests/funwar/test_vg_funwar.c pins it.
 *
 * Why abstract weapon ids (VG_WWW_*) instead of weapon_t
 * -----------------------------------------------------
 * This file must stay free of SDK headers so the unit test can build it
 * with a bare C90 compiler (like the other *_core files). The game side
 * (g_vg_funmods.c) maps a VG_WWW_* id to the Axis weapon_t once; the
 * Allied weapon is the weapon table's weapEquiv, the same mapping the
 * stock code uses when a weapon changes teams.
 *
 * Adding a weapon later (e.g. the planned "venom" once the owner's
 * models and sounds exist): one VG_WWW_* id, one row in the mode table
 * of bg_vg_funwar.c, one case in vg_FM_WarWeaponAxis (g_vg_funmods.c)
 * and one row in the !insanity table if it gets a flag. The admin
 * whitelist, the info lines, the CS_VG_FUN prediction check and the
 * admin menu buttons follow from the tables.
 *
 * Built into qagame AND cgame (bg_ prefix = both CMake globs), because
 * bg_pmove.c must accept exactly the mode words qagame accepts.
 *
 * This file must not include any SDK header.
 */

#ifndef VANGUARD_GAME_BG_VG_FUNWAR_H
#define VANGUARD_GAME_BG_VG_FUNWAR_H

/* ------------------------------------------------------------------ */
/* Weapon-war modes                                                   */
/* ------------------------------------------------------------------ */

/**
 * Weapon-war modes, the parsed form of vg_fun_weaponwar. The order is
 * the order of the mode table (bg_vg_funwar.c) and of the admin menu
 * buttons; it is NOT stored anywhere (cvars hold the name), so new modes
 * may be inserted, but keep VG_WW_NONE = 0 (the "off" value everywhere)
 * and VG_WW_COUNT last.
 */
typedef enum
{
	VG_WW_NONE = 0,
	VG_WW_PANZER,      /* Panzerfaust / Bazooka                         */
	VG_WW_SNIPER,      /* K43 / Garand with scope                       */
	VG_WW_RIFLE,       /* Kar98 / Carbine WITHOUT the grenade launcher  */
	VG_WW_KNIFE,       /* knife only                                    */
	VG_WW_GRENADE,     /* hand grenades only, refilled (v0.14.0)        */
	VG_WW_RIFLENADE,   /* rifle grenades only, refilled (v0.14.0)       */
	VG_WW_FLAMER,      /* flamethrower (v0.14.0)                        */
	VG_WW_POISON,      /* poison syringe (v0.14.0)                      */
	VG_WW_SMOKE,       /* choking smoke grenades (v0.14.0)              */
	VG_WW_BINOCULARS,  /* artillery via binoculars only (v0.14.0)       */
	VG_WW_PLIERS,      /* pliers as the only melee weapon (v0.14.0)     */
	VG_WW_MORTAR,      /* mortar (v0.14.0)                              */
	VG_WW_SMG,         /* MP40 / Thompson (v0.14.0)                     */
	VG_WW_MG,          /* mobile MG42 / Browning (v0.14.0)              */
	VG_WW_PISTOL,      /* Luger / Colt (v0.14.0)                        */
	VG_WW_VENOM,       /* Venom rotary gun, both teams; only with its
	                    * assets installed (g_vg_fun_venom.c)         */
	VG_WW_STEN,        /* MP34 / Sten                                   */
	VG_WW_PPSH,        /* PPSh, both teams (bg_vg_arsenal.h)            */
	VG_WW_COUNT
} vg_weaponwar_t;

/**
 * Abstract war weapons. g_vg_funmods.c (vg_FM_WarWeaponAxis) maps each
 * to the Axis weapon_t; VG_WWW_NONE = no weapon of its own (knife war).
 */
typedef enum
{
	VG_WWW_NONE = 0,
	VG_WWW_PANZER,
	VG_WWW_K43,
	VG_WWW_KAR98,
	VG_WWW_GRENADE,
	VG_WWW_RIFLENADE,
	VG_WWW_FLAMER,
	VG_WWW_SYRINGE,
	VG_WWW_SMOKEBOMB,
	VG_WWW_BINOCULARS,
	VG_WWW_PLIERS,
	VG_WWW_MORTAR,
	VG_WWW_SMG,
	VG_WWW_MG,
	VG_WWW_PISTOL,
	VG_WWW_VENOM,      /* WP_VENOM (v0.14.0) */
	VG_WWW_STEN,       /* MP34 / Sten */
	VG_WWW_PPSH,       /* WP_VG_PPSH */
	VG_WWW_COUNT
} vg_wwweapon_t;

/* Mode flags (vg_ww_mode_t.flags). */
#define VG_WWF_NO_KNIFE    1   /* take the knife away (pliers war: the pliers ARE the melee weapon) */
#define VG_WWF_NO_ALT      2   /* strip the weapon's alternative (rifle war: no grenade launcher)    */
#define VG_WWF_KEEP_EMPTY  4   /* keep the weapon in hand after the last shot (panzer, mortar)       */
#define VG_WWF_ALT_ONLY    8   /* the war weapon is the alternative of a base weapon: give the base
	                            * weapon WITHOUT ammo and select the alternative (riflenade war)     */
#define VG_WWF_ARTILLERY  16   /* every class may call artillery with the binoculars                 */
#define VG_WWF_TOPUP      32   /* regeneration tops the war weapon up one unit at a time to the war
	                            * cap (grenades, rifle grenades, syringes) instead of one clip        */

/**
 * @brief One weapon-war mode.
 */
typedef struct
{
	const char *name;       /* cvar word (lower case), also the !war word   */
	int weapon;             /* VG_WWW_*                                     */
	int flags;              /* VG_WWF_*                                     */
	int regenDefault;       /* seconds per refill when vg_fun_weaponwar_ammo_regen
	                         * is 0 (0 = no automatic refill: the stock
	                         * vg_fun_regen_ammo applies, as before v0.14)  */
	int chargePercent;      /* charge-time percentage when vg_fun_weaponwar_charge
	                         * is 0 ("auto"): 100 = stock, 25 = 4x faster   */
} vg_ww_mode_t;

/**
 * @brief The table row of a mode, or NULL for VG_WW_NONE / out of range.
 */
const vg_ww_mode_t *vg_WW_Mode(int mode);

/**
 * @brief Parse a vg_fun_weaponwar value.
 *
 * Case-insensitive. "", "off", "none" and "0" are VG_WW_NONE with
 * *known = 1 (explicit "no war"; a map setting cannot be empty, so maps
 * write "off"). Unknown words return VG_WW_NONE with *known = 0 so the
 * caller can warn about the typo once. A few aliases are accepted
 * because admins type them: "nade"/"grenades", "riflegrenade"/"rnade",
 * "flamethrower"/"flame", "syringe", "arty"/"artillery", "smg"/"mp40"/
 * "thompson", "luger"/"colt".
 *
 * @param s     the value; NULL counts as ""
 * @param known receives 1 for a valid word, 0 for a typo (may be NULL)
 */
vg_weaponwar_t vg_WW_Parse(const char *s, int *known);

/**
 * @brief Canonical name of a mode ("panzer"), "off" for VG_WW_NONE or
 *        anything out of range.
 */
const char *vg_WW_Name(int mode);

/**
 * @brief Effective refill interval in seconds.
 *
 * @param mode        the war mode
 * @param cvarSeconds vg_fun_weaponwar_ammo_regen (any int; clamped here
 *                    to -1..300): -1 = never (even for refilled modes),
 *                    0 = the mode's regenDefault, N = every N seconds
 * @return 0 = no war refill (the caller falls back to vg_fun_regen_ammo),
 *         otherwise seconds
 */
int vg_WW_RegenSeconds(int mode, int cvarSeconds);

/**
 * @brief Effective charge-time percentage (5..100).
 *
 * @param mode       the war mode
 * @param cvarFactor vg_fun_weaponwar_charge: 0 (or less) = the mode's
 *                   default, otherwise a multiplier clamped to 0.05..1.0
 * @return percentage of the stock charge time, 100 = stock
 */
int vg_WW_ChargePercent(int mode, float cvarFactor);

/**
 * @brief Server-side charge speed-up: by how many ms to move a
 *        player's classWeaponTime back this frame so the bar fills at
 *        100/percent the stock speed.
 *
 * The stock bar is full when (now - classWeaponTime) >= chargeTime.
 * Moving classWeaponTime back by frameMs * (100 - p) / p every frame
 * makes the bar fill 100/p times as fast without touching pmove (the
 * same networked-value approach as vg_fun_nocharge). The remainder is
 * carried in *carry (per player, starts at 0) so the speed-up is exact
 * also when frameMs * (100 - p) is not a multiple of p.
 *
 * @return ms to subtract (0 for percent >= 100 or frameMs <= 0)
 */
int vg_WW_ChargeShift(int percent, int frameMs, int *carry);

/* ------------------------------------------------------------------ */
/* !insanity: the feature whitelist                                    */
/* ------------------------------------------------------------------ */

/* How a feature maps onto its cvar. */
#define VG_INS_BOOL   0   /* on = onValue, off = "0"                               */
#define VG_INS_BITS   1   /* on = cvar | mask, off = cvar & ~mask (bitmask cvars)  */
#define VG_INS_VALUE  2   /* one value of a multi-value cvar: on = onValue,
	                       * off = "0" only while the cvar holds onValue           */

/**
 * @brief One !insanity feature. Only the cvars named here can be set by
 *        the command: the whitelist IS this table.
 */
typedef struct
{
	const char *name;      /* the !insanity word                         */
	const char *cvar;      /* the vg_fun_* cvar it sets                  */
	int kind;              /* VG_INS_*                                   */
	int value;             /* BOOL/VALUE: the on value; BITS: the mask    */
	/* v0.15.0: the player-facing name of the feature, an English msgid
	 * marked with VG_N_ in the table (bg_vg_funwar.c). The announcement
	 * "insanity: X switched on: <label>" sends it with vg_TrStr, so the
	 * cgame shows it in the player's language. `name` above is the
	 * command word an admin types and stays English on purpose (it is
	 * what !insanity accepts); before v0.15.0 the announcement printed
	 * that word ("killercam", "instantspawn") raw to every player, in
	 * German too. */
	const char *label;
} vg_ins_feature_t;

/** @brief Number of !insanity features. */
int vg_INS_Count(void);

/** @brief Feature i (0..count-1), NULL out of range. */
const vg_ins_feature_t *vg_INS_Get(int i);

/**
 * @brief Find a feature by name (case-insensitive, a few aliases such as
 *        "ammo"/"unlimitedammo"), -1 if it is not on the whitelist.
 */
int vg_INS_Find(const char *name);

/**
 * @brief Is the feature on, given the cvar's current integer value?
 */
int vg_INS_IsOn(const vg_ins_feature_t *f, int cvarValue);

/**
 * @brief The new integer cvar value for switching the feature.
 *
 * @param f         the feature
 * @param cvarValue current integer value of its cvar
 * @param on        1 = switch on, 0 = off
 * @return the value to write (for VALUE features switched off while
 *         the cvar holds ANOTHER value, the current value: e.g. "guided
 *         0" leaves a running homing mode alone)
 */
int vg_INS_NewValue(const vg_ins_feature_t *f, int cvarValue, int on);

/**
 * @brief Parse the on/off argument of !insanity: 1/0, on/off, yes/no,
 *        true/false, an/aus (German admins). -1 for anything else.
 */
int vg_INS_ParseSwitch(const char *s);

/* ------------------------------------------------------------------ */
/* !insanity firesupport: the no-charge fire-support budget            */
/* (v0.25.0-dev2, cvar vg_fun_nocharge_firesupport)                    */
/* ------------------------------------------------------------------ */

/*
 * Why this exists
 * ---------------
 * Airstrikes and artillery have two limits in stock ET: the field op's
 * charge bar and a TEAM budget per minute (g_weapon.c,
 * G_AddAirstrikeToCounters / G_AddArtilleryToCounters: team_maxAirstrikes
 * / team_maxArtillery, or, while those are 0, the formula
 * clamp(field ops, 2..6) x team players x g_heavyWeaponRestriction %).
 * With vg_fun_nocharge the charge bar is gone and the team budget is the
 * only limit left. Omni-bot field ops then call strikes non-stop and the
 * budget is empty most of the time: players read "All available planes
 * are already en-route" / "Insufficient fire support" on almost every
 * try (owner report, 2026-12-13). The fun setting raises that budget
 * while no charge cost is on.
 *
 * Why these helpers live here (SDK-free) and not in g_weapon.c: the
 * value words of the admin command and the budget maths are pure rules
 * that tests/funwar pins with a bare C90 compiler, like the !insanity
 * whitelist above. qagame (g_weapon.c, g_vg_fun_warcmds.c,
 * g_vg_fun_insanity.c) and the ui (admin FUN panel buttons) read the
 * same functions, so the menu can never send a value the server rejects.
 *
 * Why it is NOT a row of the switch table: the table's features are
 * on/off switches whose state goes to the admin panel as one bit each.
 * Fire support takes a number (standard / N per minute / no limit), so
 * it has its own whitelist entry below (one word, one cvar) and its own
 * field in the panel's state line (vgadm_war, fourth number).
 */

/* vg_fun_nocharge_firesupport values (strikes per team per minute). */
#define VG_FS_STOCK     0    /* stock limits (team_max*, g_heavyWeaponRestriction) */
#define VG_FS_NOLIMIT   (-1) /* no team budget (the entity guard still applies)    */
#define VG_FS_MAX       600  /* largest per-minute value (10 a second)             */

/* The !insanity word and the only cvar it may write (the whitelist of
 * this setting, see the security note at the top of g_vg_fun_warcmds.c). */
#define VG_FS_WORD      "firesupport"
#define VG_FS_CVAR      "vg_fun_nocharge_firesupport"

/**
 * @brief Is s the fire-support word of !insanity (case-insensitive;
 *        aliases "fire", "strikes", "airstrikes", "airstrike",
 *        "artillery", "arty")? 1 = yes, 0 = no (then it may still be a
 *        switch of the table).
 */
int vg_FS_IsWord(const char *s);

/**
 * @brief Parse the value of "!insanity firesupport <value>".
 *
 * Accepted (case-insensitive):
 *   "default", "standard", "stock", "normal", "std", "off", "0"
 *                              -> VG_FS_STOCK (0)
 *   "nolimit", "unlimited", "unbegrenzt", "infinite", "max", "-1"
 *                              -> VG_FS_NOLIMIT (-1)
 *   a whole number 1..VG_FS_MAX (digits only, optional leading '+')
 *                              -> that number
 * Anything else (letters, 601, -2, "1.5", "") is rejected so a typo
 * never sets a surprising budget.
 *
 * @param s    the argument (NULL counts as rejected)
 * @param out  receives the value on success (may be NULL)
 * @return 1 = valid, 0 = rejected (*out unchanged)
 */
int vg_FS_Parse(const char *s, int *out);

/**
 * @brief Clamp a raw cvar integer to the valid range: below -1 counts as
 *        "no limit" (-1), above VG_FS_MAX as VG_FS_MAX. 0 stays 0.
 */
int vg_FS_Clamp(int v);

/**
 * @brief Counter step in ms for ONE airstrike / artillery call under
 *        the fun budget.
 *
 * The stock counter works like this: every call adds 60000 / budget ms
 * to the team's counter, the server frame takes frameTime ms off again
 * (g_main.c), and a new call is refused while the counter is above
 * 60000. So about "budget" calls fit into one minute. A step of 0 means
 * "no budget at all" (the caller sets the counter to 0, as the stock
 * code does for g_heavyWeaponRestriction 0).
 *
 * The fun value only ever RAISES the budget: the effective budget is the
 * larger of the stock one and the fun one, so a server whose operator
 * already allows more (team_maxAirstrikes 100) keeps that, and a server
 * without any stock limit stays without one.
 *
 * @param stockPerMinute the stock budget of this call: team_maxAirstrikes
 *                       / team_maxArtillery when set, else the
 *                       g_heavyWeaponRestriction formula; <= 0 = the stock
 *                       rule has no limit
 * @param funPerMinute   vg_FS_Clamp()ed cvar value: VG_FS_NOLIMIT, or
 *                       1..VG_FS_MAX (VG_FS_STOCK is never passed: the
 *                       caller runs the stock code then)
 * @return ms to add to the team counter, 0 = no limit (reset it to 0)
 */
int vg_FS_Step(float stockPerMinute, int funPerMinute);

/* ------------------------------------------------------------------ */
/* Cameras (client side, cgame)                                        */
/* ------------------------------------------------------------------ */

/* vg_fun_missilecam bits (server permission, mirrored in CS_VG_FUN) and
 * cg_vgMissileCam bits (the player's own opt-in/opt-out). */
#define VG_CAM_ROCKET 1    /* Panzerfaust / Bazooka rockets */
#define VG_CAM_MORTAR 2    /* mortar shells                 */

/**
 * @brief Which projectile cameras a client draws: the server's
 *        permission AND the player's own choice (both bitmasks; the
 *        player's cvar can only switch off what the server allows).
 */
int vg_CAM_MissileBits(int serverBits, int clientBits);

/**
 * @brief New value of a player camera cvar for the bindable client
 *        commands /vg_killercam and /vg_missilecam (v0.15.0, key
 *        bindings menu).
 *
 * The cameras already had an opt-out cvar (cg_vgKillerCam,
 * cg_vgMissileCam), but a cvar cannot be bound in the Controls menu
 * and "toggle cg_vgMissileCam" would flip the bitmask 3 to 0 and back
 * to 1 (rocket only), silently losing the mortar cam. The commands
 * therefore toggle between "off" and the full default instead.
 *
 * @param current  the cvar's current integer value
 * @param arg      the command argument: NULL/"" = toggle, else a switch
 *                 word understood by vg_INS_ParseSwitch (1/0, on/off,
 *                 an/aus, ...)
 * @param onValue  the value for "on" (1 killer cam, 3 both missile cams)
 * @return the value to set, or -1 when arg is not a switch word (the
 *         caller prints the usage and changes nothing)
 */
int vg_CAM_ToggleValue(int current, const char *arg, int onValue);

/**
 * @brief Killer-cam window: is the camera still running?
 *
 * @param deathTime  client time of the own death (0 = no death recorded)
 * @param now        current client time
 * @param seconds    vg_fun_killercam_time (clamped to 1..10 here)
 * @return 1 while now is inside [deathTime, deathTime + seconds)
 */
int vg_CAM_KillerCamActive(int deathTime, int now, int seconds);

/**
 * @brief Chase-camera placement behind the killer.
 *
 * Puts the camera `back` units behind and `up` units above the
 * killer's eye along his horizontal view direction (yaw only, so the
 * view does not swing when he looks up/down), and returns the view
 * angles from the camera to the killer's eye.
 *
 * @param eye     killer eye position (3 floats)
 * @param yawDeg  killer view yaw in degrees
 * @param back    distance behind (units)
 * @param up      height above the eye (units)
 * @param outPos  camera position (3 floats)
 * @param outAng  pitch, yaw, roll in degrees (3 floats)
 */
void vg_CAM_ChasePosition(const float *eye, float yawDeg, float back, float up,
                          float *outPos, float *outAng);

#endif /* VANGUARD_GAME_BG_VG_FUNWAR_H */
