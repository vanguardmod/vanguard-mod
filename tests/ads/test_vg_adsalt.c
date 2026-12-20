/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_adsalt.c - pins "aim down sights on the Alt Weapon key"
 * (src/game/bg_vg_ads.c vg_ADS_AltBranch / vg_ADS_AltUsable /
 * vg_ADS_AltHold*, cgame glue src/cgame/cg_vg_adsalt.c, hooked into the
 * stock weapalt CG_AltWeapon_f). Owner decisions 2026-12-13: two
 * functions on MOUSE2, smart by weapon, bound directly to weapalt like
 * the knife throw; sniper rifles and FG42 without ADS by default.
 *
 * What is pinned and why:
 *   - the behaviour table: every weapon the stock weapon table knows,
 *     for every class, for the server states (cup / ADS off, default
 *     mask 23, the stored dev3 value 31, all groups, SMG only) and the
 *     player's opt-out cg_vgAdsOnAlt - "alt where it is usable, ADS
 *     where it is not, stock everywhere else" must hold for each;
 *   - the knife: always the stock path (its fun-mode throw lives there);
 *   - the sniper split: K43 / Garand / FG42 never aim by default, a
 *     stored 31 behaves exactly like the new default 23;
 *   - the hold-mode bookkeeping (weapalt has no key-up): a held key
 *     aims, its release ends the aim, a weapon switch to an alt weapon,
 *     death, limbo, the server or the opt-out end it, nothing stays
 *     stuck, a tap shorter than a frame or a console weapalt falls back
 *     to stock, a second bound key does not press twice;
 *   - toggle mode: the branch is the same, the toggle itself is +vg_ads's
 *     (cg_vg_ads.c), so a press on an ADS weapon is an ADS press every
 *     time (on, then off), and never a stock alt.
 *
 * The weapon facts (ADS group, alt weapon, rifle grenade) are a fixture
 * here so the test stays SDK-free; run_tests.sh compares the fixture
 * with src/game/bg_pmove.c (vg_BG_AdsWeaponGroup) and src/game/bg_misc.c
 * (weaponTable: weapAlts, WEAPON_TYPE_RIFLENADE) on every run, so a
 * change there fails here until the fixture follows. Who owns an alt is
 * the server's rule (src/game/g_client.c AddWeaponToPlayer, g_items.c
 * pickups): the silenced pistol only for covert ops, scope / bipod /
 * launcher for everyone holding the weapon; rifle grenades are loaded
 * for engineers (a picked-up rifle may come empty).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bg_vg_ads.h"

static int s_pass, s_fail;

static void check(int ok, const char *what)
{
	if (ok)
	{
		s_pass++;
	}
	else
	{
		s_fail++;
		printf("FAIL: %s\n", what);
	}
}

/* ---- fixture: the stock weapons (names as in bg_public.h) ---------- */

typedef struct
{
	const char *name;    /* WP_* name                                      */
	int group;           /* vg_BG_AdsWeaponGroup                           */
	const char *alt;     /* weaponTable weapAlts, "WP_NONE" = none          */
	int altRiflenade;    /* the alt is a rifle grenade (WEAPON_TYPE_RIFLENADE) */
	int pistolAlt;       /* the alt is the (un)silenced pistol: covert only */
} wpn_t;

static const wpn_t s_wpn[] =
{
	{ "WP_KNIFE",                0,                 "WP_NONE",                0, 0 },
	{ "WP_KNIFE_KABAR",          0,                 "WP_NONE",                0, 0 },
	{ "WP_LUGER",                VG_ADS_GRP_PISTOL, "WP_SILENCER",            0, 1 },
	{ "WP_COLT",                 VG_ADS_GRP_PISTOL, "WP_SILENCED_COLT",       0, 1 },
	{ "WP_SILENCER",             VG_ADS_GRP_PISTOL, "WP_LUGER",               0, 1 },
	{ "WP_SILENCED_COLT",        VG_ADS_GRP_PISTOL, "WP_COLT",                0, 1 },
	{ "WP_AKIMBO_COLT",          0,                 "WP_NONE",                0, 0 },
	{ "WP_AKIMBO_LUGER",         0,                 "WP_NONE",                0, 0 },
	{ "WP_AKIMBO_SILENCEDCOLT",  0,                 "WP_NONE",                0, 0 },
	{ "WP_AKIMBO_SILENCEDLUGER", 0,                 "WP_NONE",                0, 0 },
	{ "WP_MP40",                 VG_ADS_GRP_SMG,    "WP_NONE",                0, 0 },
	{ "WP_THOMPSON",             VG_ADS_GRP_SMG,    "WP_NONE",                0, 0 },
	{ "WP_STEN",                 VG_ADS_GRP_SMG,    "WP_NONE",                0, 0 },
	{ "WP_MP34",                 VG_ADS_GRP_SMG,    "WP_NONE",                0, 0 },
	{ "WP_KAR98",                VG_ADS_GRP_RIFLE,  "WP_GPG40",               1, 0 },
	{ "WP_CARBINE",              VG_ADS_GRP_RIFLE,  "WP_M7",                  1, 0 },
	{ "WP_GPG40",                0,                 "WP_KAR98",               0, 0 },
	{ "WP_M7",                   0,                 "WP_CARBINE",             0, 0 },
	{ "WP_GARAND",               VG_ADS_GRP_SNIPER, "WP_GARAND_SCOPE",        0, 0 },
	{ "WP_K43",                  VG_ADS_GRP_SNIPER, "WP_K43_SCOPE",           0, 0 },
	{ "WP_GARAND_SCOPE",         0,                 "WP_GARAND",              0, 0 },
	{ "WP_K43_SCOPE",            0,                 "WP_K43",                 0, 0 },
	{ "WP_FG42",                 VG_ADS_GRP_FG42,   "WP_FG42_SCOPE",          0, 0 },
	{ "WP_FG42_SCOPE",           0,                 "WP_FG42",                0, 0 },
	{ "WP_MOBILE_MG42",          VG_ADS_GRP_MG,     "WP_MOBILE_MG42_SET",     0, 0 },
	{ "WP_MOBILE_BROWNING",      VG_ADS_GRP_MG,     "WP_MOBILE_BROWNING_SET", 0, 0 },
	{ "WP_MOBILE_MG42_SET",      0,                 "WP_MOBILE_MG42",         0, 0 },
	{ "WP_MOBILE_BROWNING_SET",  0,                 "WP_MOBILE_BROWNING",     0, 0 },
	{ "WP_MORTAR",               0,                 "WP_MORTAR_SET",          0, 0 },
	{ "WP_MORTAR2",              0,                 "WP_MORTAR2_SET",         0, 0 },
	{ "WP_MORTAR_SET",           0,                 "WP_MORTAR",              0, 0 },
	{ "WP_MORTAR2_SET",          0,                 "WP_MORTAR2",             0, 0 },
	{ "WP_PANZERFAUST",          0,                 "WP_NONE",                0, 0 },
	{ "WP_BAZOOKA",              0,                 "WP_NONE",                0, 0 },
	{ "WP_FLAMETHROWER",         0,                 "WP_NONE",                0, 0 },
	{ "WP_GRENADE_LAUNCHER",     0,                 "WP_NONE",                0, 0 },
	{ "WP_GRENADE_PINEAPPLE",    0,                 "WP_NONE",                0, 0 },
	{ "WP_BINOCULARS",           0,                 "WP_NONE",                0, 0 },
	{ "WP_VENOM",                0,                 "WP_NONE",                0, 0 }
};
#define NWPN ((int)(sizeof(s_wpn) / sizeof(s_wpn[0])))

static const wpn_t *wpn(const char *name)
{
	int i;

	for (i = 0; i < NWPN; i++)
	{
		if (!strcmp(s_wpn[i].name, name))
		{
			return &s_wpn[i];
		}
	}
	printf("FAIL: fixture has no %s\n", name);
	exit(1);
}

/* ---- the player and the server ------------------------------------- */

enum { SOLDIER, MEDIC, ENGINEER, FIELDOPS, COVERTOPS, NCLASS };
static const char *s_cls[NCLASS] = { "soldier", "medic", "engineer", "fieldops", "covertops" };

/* ADS settings as the server packs them; mask < 0 = no "vgads" key
 * (cup vg_fun 0, vg_fun_ads 0 or Trickjump - the client sees the same). */
static vg_ads_t server(int mask)
{
	vg_ads_t s;
	char     buf[96];

	memset(&s, 0, sizeof(s));
	if (mask < 0)
	{
		return s;
	}
	s.v[VG_ADS_ON]      = 1;
	s.v[VG_ADS_SPREAD]  = 60;
	s.v[VG_ADS_SPEED]   = 60;
	s.v[VG_ADS_ZOOM]    = 120;
	s.v[VG_ADS_TIME]    = 200;
	s.v[VG_ADS_WEAPONS] = vg_ADS_FromFloat(VG_ADS_WEAPONS, (float)mask);
	/* through the configstring, as cgame gets it */
	check(vg_ADS_Pack(buf, sizeof(buf), &s) && vg_ADS_Unpack(buf, &s), "server settings survive pack/unpack");
	return s;
}

/* Does this class own the weapon's alt (g_client.c / g_items.c)? */
static int owns_alt(const wpn_t *w, int cls)
{
	if (!strcmp(w->alt, "WP_NONE"))
	{
		return 0;
	}
	return w->pistolAlt ? (cls == COVERTOPS) : 1;
}

typedef struct
{
	int onAlt;    /* cg_vgAdsOnAlt                         */
	int active;   /* alive, in a team, not limbo / follow  */
	int nades;    /* rifle grenades loaded                 */
} who_t;

static int branch(const vg_ads_t *s, const wpn_t *w, int cls, who_t p)
{
	vg_ads_altin_t in;

	in.onAlt     = p.onAlt;
	in.group     = w->group;
	in.altUsable = vg_ADS_AltUsable(strcmp(w->alt, "WP_NONE") ? 1 : 0, w->altRiflenade, w->pistolAlt, owns_alt(w, cls), p.nades);
	in.active    = p.active;
	return vg_ADS_AltBranch(s, &in);
}

static const who_t P_DEFAULT = { 1, 1, 1 };   /* opt-in default, alive, grenades loaded */

static void expect(const vg_ads_t *s, const char *weapon, int cls, who_t p, int want, const char *what)
{
	char msg[256];

	sprintf(msg, "%s / %s: %s (%s)", weapon, s_cls[cls], want == VG_ADS_ALT_ADS ? "ADS" : "stock", what);
	check(branch(s, wpn(weapon), cls, p) == want, msg);
}

/* ---- the behaviour table ------------------------------------------- */

static void test_table_default_server(void)
{
	vg_ads_t s = server(VG_ADS_GRP_DEFAULT);
	who_t    p = P_DEFAULT;
	who_t    empty = P_DEFAULT;
	int      c;

	empty.nades = 0;

	/* pistols: every class aims, covert ops too - the silencer on / off
	 * does not win over the sights (owner decision 2026-12-20) */
	for (c = 0; c < NCLASS; c++)
	{
		expect(&s, "WP_LUGER", c, p, VG_ADS_ALT_ADS, "pistol aims (silencer does not win)");
		expect(&s, "WP_COLT", c, p, VG_ADS_ALT_ADS, "pistol aims (silencer does not win)");
		/* every SMG aims for every class: no alt function at all */
		expect(&s, "WP_MP40", c, p, VG_ADS_ALT_ADS, "SMG");
		expect(&s, "WP_THOMPSON", c, p, VG_ADS_ALT_ADS, "SMG");
		expect(&s, "WP_STEN", c, p, VG_ADS_ALT_ADS, "SMG");
		expect(&s, "WP_MP34", c, p, VG_ADS_ALT_ADS, "SMG");
		/* akimbo: no sight line, stock (nothing / weapaltReloads) */
		expect(&s, "WP_AKIMBO_COLT", c, p, VG_ADS_ALT_STOCK, "akimbo has no sights");
		expect(&s, "WP_AKIMBO_LUGER", c, p, VG_ADS_ALT_STOCK, "akimbo has no sights");
		expect(&s, "WP_AKIMBO_SILENCEDCOLT", c, p, VG_ADS_ALT_STOCK, "akimbo has no sights");
		expect(&s, "WP_AKIMBO_SILENCEDLUGER", c, p, VG_ADS_ALT_STOCK, "akimbo has no sights");
		/* the knife: stock path, where the fun-mode throw lives */
		expect(&s, "WP_KNIFE", c, p, VG_ADS_ALT_STOCK, "knife throw stays");
		expect(&s, "WP_KNIFE_KABAR", c, p, VG_ADS_ALT_STOCK, "knife throw stays");
		/* sniper rifles and FG42: off by default AND scope is their alt */
		expect(&s, "WP_K43", c, p, VG_ADS_ALT_STOCK, "sniper off, scope");
		expect(&s, "WP_GARAND", c, p, VG_ADS_ALT_STOCK, "sniper off, scope");
		expect(&s, "WP_FG42", c, p, VG_ADS_ALT_STOCK, "FG42 off, scope");
		expect(&s, "WP_K43_SCOPE", c, p, VG_ADS_ALT_STOCK, "unscope");
		expect(&s, "WP_GARAND_SCOPE", c, p, VG_ADS_ALT_STOCK, "unscope");
		expect(&s, "WP_FG42_SCOPE", c, p, VG_ADS_ALT_STOCK, "unscope");
		/* carried MGs: the bipod is the alt */
		expect(&s, "WP_MOBILE_MG42", c, p, VG_ADS_ALT_STOCK, "MG bipod");
		expect(&s, "WP_MOBILE_BROWNING", c, p, VG_ADS_ALT_STOCK, "MG bipod");
		expect(&s, "WP_MOBILE_MG42_SET", c, p, VG_ADS_ALT_STOCK, "MG back up");
		expect(&s, "WP_MOBILE_BROWNING_SET", c, p, VG_ADS_ALT_STOCK, "MG back up");
		/* rifle grenade mode: back to the rifle */
		expect(&s, "WP_GPG40", c, p, VG_ADS_ALT_STOCK, "back to the rifle");
		expect(&s, "WP_M7", c, p, VG_ADS_ALT_STOCK, "back to the rifle");
		/* no sights at all */
		expect(&s, "WP_MORTAR", c, p, VG_ADS_ALT_STOCK, "mortar set");
		expect(&s, "WP_MORTAR2", c, p, VG_ADS_ALT_STOCK, "mortar set");
		expect(&s, "WP_PANZERFAUST", c, p, VG_ADS_ALT_STOCK, "no sights");
		expect(&s, "WP_BAZOOKA", c, p, VG_ADS_ALT_STOCK, "no sights");
		expect(&s, "WP_FLAMETHROWER", c, p, VG_ADS_ALT_STOCK, "no sights");
		expect(&s, "WP_GRENADE_LAUNCHER", c, p, VG_ADS_ALT_STOCK, "grenade");
		expect(&s, "WP_GRENADE_PINEAPPLE", c, p, VG_ADS_ALT_STOCK, "grenade");
		expect(&s, "WP_BINOCULARS", c, p, VG_ADS_ALT_STOCK, "binocular zoom");
		expect(&s, "WP_VENOM", c, p, VG_ADS_ALT_STOCK, "hip-fire Venom");
		/* engineer rifles: the rifle grenade wins while one is loaded */
		expect(&s, "WP_KAR98", c, p, VG_ADS_ALT_STOCK, "rifle grenade loaded");
		expect(&s, "WP_CARBINE", c, p, VG_ADS_ALT_STOCK, "rifle grenade loaded");
		expect(&s, "WP_KAR98", c, empty, VG_ADS_ALT_ADS, "no rifle grenade: aim");
		expect(&s, "WP_CARBINE", c, empty, VG_ADS_ALT_ADS, "no rifle grenade: aim");
	}
	/* the silenced pistols (covert ops only) aim too, the key no longer
	 * screws the silencer off (owner report 2026-12-20) */
	expect(&s, "WP_SILENCER", COVERTOPS, p, VG_ADS_ALT_ADS, "silenced pistol aims");
	expect(&s, "WP_SILENCED_COLT", COVERTOPS, p, VG_ADS_ALT_ADS, "silenced pistol aims");
}

static void test_table_other_servers(void)
{
	vg_ads_t off  = server(-1);
	vg_ads_t all  = server(VG_ADS_GRP_ALL);
	vg_ads_t smg  = server(VG_ADS_GRP_SMG);
	who_t    p    = P_DEFAULT;
	who_t    nade = P_DEFAULT;
	int      i, c;

	nade.nades = 0;
	/* cup (vg_fun 0) / vg_fun_ads 0 / Trickjump: weapalt fully stock */
	for (i = 0; i < NWPN; i++)
	{
		for (c = 0; c < NCLASS; c++)
		{
			check(branch(&off, &s_wpn[i], c, p) == VG_ADS_ALT_STOCK, "no vgads key: every weapon stock");
			check(branch(&off, &s_wpn[i], c, nade) == VG_ADS_ALT_STOCK, "no vgads key: also an empty launcher");
		}
	}
	/* every group on: the alt function STILL wins on the snipers / FG42 */
	expect(&all, "WP_K43", COVERTOPS, p, VG_ADS_ALT_STOCK, "all groups: scope still wins");
	expect(&all, "WP_GARAND", COVERTOPS, p, VG_ADS_ALT_STOCK, "all groups: scope still wins");
	expect(&all, "WP_FG42", COVERTOPS, p, VG_ADS_ALT_STOCK, "all groups: scope still wins");
	expect(&all, "WP_MP34", COVERTOPS, p, VG_ADS_ALT_ADS, "all groups: SMG");
	expect(&all, "WP_COLT", MEDIC, p, VG_ADS_ALT_ADS, "all groups: pistol");
	/* SMG only: a non-covert pistol is plain stock again */
	expect(&smg, "WP_LUGER", MEDIC, p, VG_ADS_ALT_STOCK, "group not in the mask");
	expect(&smg, "WP_KAR98", ENGINEER, nade, VG_ADS_ALT_STOCK, "group not in the mask");
	expect(&smg, "WP_THOMPSON", SOLDIER, p, VG_ADS_ALT_ADS, "SMG in the mask");
}

static void test_optout_and_states(void)
{
	vg_ads_t s = server(VG_ADS_GRP_ALL);
	who_t    out = P_DEFAULT, dead = P_DEFAULT;
	int      i, c;

	out.onAlt   = 0;
	dead.active = 0;
	for (i = 0; i < NWPN; i++)
	{
		for (c = 0; c < NCLASS; c++)
		{
			/* cg_vgAdsOnAlt 0: weapalt exactly stock, whatever the server */
			check(branch(&s, &s_wpn[i], c, out) == VG_ADS_ALT_STOCK, "cg_vgAdsOnAlt 0: stock");
			/* dead, limbo, spectator, following, mounted: stock
			 * (followprev / nothing) */
			check(branch(&s, &s_wpn[i], c, dead) == VG_ADS_ALT_STOCK, "not active: stock");
		}
	}
	check(vg_ADS_AltBranch(&s, NULL) == VG_ADS_ALT_STOCK, "no input: stock");
}

/* The invariants behind the table, over every combination. */
static void test_invariants(void)
{
	static const int masks[] = { -1, 0, VG_ADS_GRP_DEFAULT, 31, VG_ADS_GRP_ALL, 127, VG_ADS_GRP_SMG };
	int              m, i, c, onAlt, active, nades;

	for (m = 0; m < (int)(sizeof(masks) / sizeof(masks[0])); m++)
	{
		vg_ads_t s = server(masks[m]);

		for (i = 0; i < NWPN; i++)
		{
			for (c = 0; c < NCLASS; c++)
			{
				for (onAlt = 0; onAlt < 2; onAlt++)
				{
					for (active = 0; active < 2; active++)
					{
						for (nades = 0; nades < 2; nades++)
						{
							who_t          p;
							const wpn_t    *w = &s_wpn[i];
							int            b, usable;

							p.onAlt  = onAlt;
							p.active = active;
							p.nades  = nades;
							b        = branch(&s, w, c, p);
							usable   = vg_ADS_AltUsable(strcmp(w->alt, "WP_NONE") ? 1 : 0, w->altRiflenade,
							                            w->pistolAlt, owns_alt(w, c), nades);
							/* ADS only where ALL of these hold - the rule */
							check(b == ((onAlt && active && vg_ADS_GroupAllowed(&s, w->group) && !usable)
							            ? VG_ADS_ALT_ADS : VG_ADS_ALT_STOCK), "branch = the rule");
							/* a usable alt is never taken away */
							if (usable)
							{
								check(b == VG_ADS_ALT_STOCK, "usable alt always stock");
							}
							/* a weapon without sights is never ADS */
							if (!w->group)
							{
								check(b == VG_ADS_ALT_STOCK, "no sights: stock");
							}
						}
					}
				}
			}
		}
	}
}

/* Sniper split: the stored dev3 value 31 equals the new default 23. */
static void test_sniper_split(void)
{
	vg_ads_t a = server(31), b = server(VG_ADS_GRP_DEFAULT);
	int      g;

	check(VG_ADS_GRP_DEFAULT == 23, "default mask 23");
	check(vg_ADS_FromFloat(VG_ADS_WEAPONS, 31.0f) == 23, "31 publishes 23 (bit 8 retired)");
	check(vg_ADS_FromFloat(VG_ADS_WEAPONS, 8.0f) == 0, "bit 8 alone = nothing");
	for (g = 1; g <= 64; g <<= 1)
	{
		check(vg_ADS_GroupAllowed(&a, g) == vg_ADS_GroupAllowed(&b, g), "31 and 23: same groups");
	}
	check(!vg_ADS_GroupAllowed(&b, VG_ADS_GRP_SNIPER) && !vg_ADS_GroupAllowed(&b, VG_ADS_GRP_FG42),
	      "default: sniper rifles and FG42 off");
	check(vg_ADS_GroupAllowed(&b, VG_ADS_GRP_RIFLE), "default: Kar98 / Carbine on");
}

/* ---- hold mode (weapalt has no key-up) ------------------------------ */

#define K_MOUSE2 179   /* any key number > 0 works; the engine's value */
#define K_OTHER  57

static void test_hold(void)
{
	vg_ads_althold_t h;
	int              k;

	vg_ADS_AltHoldReset(&h);
	check(!vg_ADS_AltHoldActive(&h), "reset: no hold");
	check(vg_ADS_AltHoldPoll(&h, 1, 1, 1) == VG_ADS_KEY_FREE, "no hold: poll does nothing");

	/* press MOUSE2 on an SMG: the button goes down with MOUSE2's id */
	k = vg_ADS_AltHoldBegin(&h, K_MOUSE2, -1, 1, 0);
	check(k == K_MOUSE2 && vg_ADS_AltHoldActive(&h), "press: +useitem MOUSE2");
	check(vg_ADS_AltHoldPoll(&h, 1, 1, 0) == VG_ADS_KEY_FREE, "held: keeps aiming");
	check(vg_ADS_AltHoldBegin(&h, K_MOUSE2, -1, 1, 0) == VG_ADS_KEY_BUSY, "second press while held: nothing new");
	/* release: -useitem MOUSE2, exactly once */
	check(vg_ADS_AltHoldPoll(&h, 1, 0, 0) == K_MOUSE2, "release: -useitem MOUSE2");
	check(!vg_ADS_AltHoldActive(&h) && vg_ADS_AltHoldPoll(&h, 1, 0, 0) == VG_ADS_KEY_FREE, "released once");

	/* weapon switch while held: MP40 -> covert ops' K43 (stock there) */
	(void)vg_ADS_AltHoldBegin(&h, K_MOUSE2, -1, 1, 0);
	check(vg_ADS_AltHoldPoll(&h, 0, 1, 0) == K_MOUSE2, "switch to an alt weapon while held: aim ends");
	check(!vg_ADS_AltHoldActive(&h), "not stuck after the switch");
	check(vg_ADS_AltHoldPoll(&h, 0, 0, 0) == VG_ADS_KEY_FREE, "the later key-up finds nothing");

	/* death / limbo / server off / opt-out while held: stillAds 0 */
	(void)vg_ADS_AltHoldBegin(&h, K_MOUSE2, -1, 1, 0);
	check(vg_ADS_AltHoldPoll(&h, 0, 1, 0) == K_MOUSE2, "death while held: aim ends");
	(void)vg_ADS_AltHoldBegin(&h, K_MOUSE2, -1, 1, 0);
	check(vg_ADS_AltHoldPoll(&h, 0, 1, 0) == K_MOUSE2, "limbo while held: aim ends");

	/* nothing to hold: stock fallback */
	vg_ADS_AltHoldReset(&h);
	check(vg_ADS_AltHoldBegin(&h, -1, -1, 0, 0) == VG_ADS_KEY_FREE, "weapalt unbound (console): stock");
	check(vg_ADS_AltHoldBegin(&h, K_MOUSE2, -1, 0, 0) == VG_ADS_KEY_FREE, "key already up (sub-frame tap): stock");
	check(!vg_ADS_AltHoldActive(&h), "fallback leaves no hold");
	check(vg_ADS_AltHoldBegin(&h, 0, -1, 1, 0) == VG_ADS_KEY_FREE, "key 0 is not a key");

	/* two keys on weapalt: either keeps the aim, the id is the first */
	k = vg_ADS_AltHoldBegin(&h, K_MOUSE2, K_OTHER, 0, 1);
	check(k == K_MOUSE2, "second bound key pressed: id is the first bound key");
	check(vg_ADS_AltHoldPoll(&h, 1, 0, 1) == VG_ADS_KEY_FREE, "held by the second key");
	check(vg_ADS_AltHoldPoll(&h, 1, 1, 0) == VG_ADS_KEY_FREE, "first key down, second up: still held");
	check(vg_ADS_AltHoldPoll(&h, 1, 0, 0) == K_MOUSE2, "both up: released with the same id");
	k = vg_ADS_AltHoldBegin(&h, -1, K_OTHER, 0, 1);
	check(k == K_OTHER, "only the second slot bound: its id");
	check(vg_ADS_AltHoldPoll(&h, 1, 0, 0) == K_OTHER, "released");
}

/* A whole press cycle as cg_vg_adsalt.c runs it, per mode. */
static void test_sequences(void)
{
	vg_ads_t         s = server(VG_ADS_GRP_DEFAULT);
	vg_ads_althold_t h;
	who_t            p = P_DEFAULT;
	int              toggledOn = 0, presses, stockAlts = 0, adsPresses = 0;

	/* toggle mode on an MP40: every press is an ADS press (the toggle in
	 * cg_vg_ads.c flips on, then off), never the stock alt */
	for (presses = 0; presses < 4; presses++)
	{
		if (branch(&s, wpn("WP_MP40"), MEDIC, p) == VG_ADS_ALT_ADS)
		{
			adsPresses++;
			toggledOn = !toggledOn;
		}
		else
		{
			stockAlts++;
		}
	}
	check(adsPresses == 4 && stockAlts == 0 && !toggledOn, "toggle: on, off, on, off - never the alt");

	/* toggle mode on the covert ops' K43: every press is the scope */
	check(branch(&s, wpn("WP_K43"), COVERTOPS, p) == VG_ADS_ALT_STOCK, "toggle mode, K43: scope");

	/* hold mode: MP40 held -> weapon switch to Luger (medic, ADS too):
	 * the frame check keeps the aim; -> Kar98 with a grenade: ends */
	vg_ADS_AltHoldReset(&h);
	(void)vg_ADS_AltHoldBegin(&h, K_MOUSE2, -1, 1, 0);
	check(vg_ADS_AltHoldPoll(&h, branch(&s, wpn("WP_LUGER"), MEDIC, p) == VG_ADS_ALT_ADS, 1, 0) == VG_ADS_KEY_FREE,
	      "MP40 -> Luger while held: still aiming");
	check(vg_ADS_AltHoldPoll(&h, branch(&s, wpn("WP_KAR98"), ENGINEER, p) == VG_ADS_ALT_ADS, 1, 0) == K_MOUSE2,
	      "-> Kar98 with a rifle grenade while held: aim ends, no grenade switch");
	/* death while held: not active -> stock -> the aim ends */
	{
		who_t dead = P_DEFAULT;

		dead.active = 0;
		(void)vg_ADS_AltHoldBegin(&h, K_MOUSE2, -1, 1, 0);
		check(vg_ADS_AltHoldPoll(&h, branch(&s, wpn("WP_MP40"), MEDIC, dead) == VG_ADS_ALT_ADS, 1, 0) == K_MOUSE2,
		      "death while held: aim ends");
	}
	/* the server switches ADS off while held */
	{
		vg_ads_t off = server(-1);

		(void)vg_ADS_AltHoldBegin(&h, K_MOUSE2, -1, 1, 0);
		check(vg_ADS_AltHoldPoll(&h, branch(&off, wpn("WP_MP40"), MEDIC, p) == VG_ADS_ALT_ADS, 1, 0) == K_MOUSE2,
		      "server off while held: aim ends");
	}
}

/* --fixture: the facts run_tests.sh compares with the sources. */
static void dump_fixture(void)
{
	int i;

	for (i = 0; i < NWPN; i++)
	{
		printf("%s %d %s %d\n", s_wpn[i].name, s_wpn[i].group, s_wpn[i].alt, s_wpn[i].altRiflenade);
	}
}

int main(int argc, char **argv)
{
	if (argc > 1 && !strcmp(argv[1], "--fixture"))
	{
		dump_fixture();
		return 0;
	}
	test_table_default_server();
	test_table_other_servers();
	test_optout_and_states();
	test_invariants();
	test_sniper_split();
	test_hold();
	test_sequences();
	printf("vg_adsalt: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
