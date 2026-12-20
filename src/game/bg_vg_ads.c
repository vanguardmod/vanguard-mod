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
 * bg_vg_ads.c - SDK-free rules of the fun-mode feature "aim down sights"
 * (vg_fun_ads*). Why each rule exists: bg_vg_ads.h and
 * docs/VG_FUN_MODE.md. Unit test: tests/ads/.
 */

#include <string.h>
#include <math.h>

#include "bg_vg_ads.h"

/*
 * The settings table. Every number of the feature is a cvar (owner
 * rule), clamped here. Defaults are what a server gets with only the
 * toggle switched on; the toggle itself defaults to 0 (fun features are
 * opt-in, cup never sees them).
 *
 *   spread   0.6: 40 % less spread at full aim. Clearly worth aiming
 *            for, but a sub-machine gun at range stays a sub-machine
 *            gun. 0.1 is the "laser" end; 1.0 = no accuracy bonus.
 *   speed    0.6: aiming is a walk - 60 % of the speed you would have
 *            had (sprint is never possible while aiming). Min 0.2 so a
 *            server cannot root players to the spot by accident.
 *   zoom     1.2: a slight zoom (cg_fov 90 becomes about 80 degrees),
 *            enough to feel the sights come up without turning every
 *            gun into a scope. 2.0 at most for the same reason.
 *   time     200 ms to raise the sights (and to lower them): fast
 *            enough not to feel sluggish, slow enough that tapping ADS
 *            for every shot costs the bonus. 0 = instant. Max 1000.
 *   weapons  23 = pistols, SMGs, Kar98 / Carbine and carried MGs: every
 *            group but the covert ops' sniper rifles (K43, Garand; bit
 *            32) and the FG42 (bit 64). Owner, 2026-12-13: "with sniper
 *            weapons it must be off" - a scope is their aim already, and
 *            a second, faster aim would make the long-range classes
 *            stronger still. An admin can switch them back on with the
 *            two bits (fun features stay as configurable as possible).
 *            Range 0-127: 0 = no weapon at all (the toggle stays the
 *            switch to use), bit 8 is retired and dropped (bg_vg_ads.h).
 */
static const vg_ads_def_t s_vg_ads_defs[VG_ADS_NUM_SETTINGS] =
{
	{ "vg_fun_ads",         "0",   0.0f, 1.0f,    1   },
	{ "vg_fun_ads_spread",  "0.6", 0.1f, 1.0f,    100 },
	{ "vg_fun_ads_speed",   "0.6", 0.2f, 1.0f,    100 },
	{ "vg_fun_ads_zoom",    "1.2", 1.0f, 2.0f,    100 },
	{ "vg_fun_ads_time",    "200", 0.0f, 1000.0f, 1   },
	{ "vg_fun_ads_weapons", "23",  0.0f, 127.0f,  1   }
};

const vg_ads_def_t *vg_ADS_Setting(int i)
{
	return (i >= 0 && i < VG_ADS_NUM_SETTINGS) ? &s_vg_ads_defs[i] : 0;
}

int vg_ADS_FromFloat(int i, float value)
{
	const vg_ads_def_t *d = vg_ADS_Setting(i);
	float              x;

	if (!d)
	{
		return 0;
	}
	/* NaN fails both comparisons; treat it as the minimum. */
	if (!(value >= d->min))
	{
		value = d->min;
	}
	if (value > d->max)
	{
		value = d->max;
	}
	x = value * (float)d->scale;
	/* Round half up; values are never negative after the clamp. The
	 * weapon mask is an integer cvar: 7.9 means 7, not 8 (a bitmask must
	 * not grow a bit by rounding), so it is truncated instead - and
	 * masked to the live groups: the retired bit 8 (the FG42 until
	 * v0.25.0-dev3) is dropped here, so a dev3 server's stored 31
	 * publishes 23, the new default, and nothing downstream ever sees
	 * the old bit (bg_vg_ads.h, "Sniper split"). */
	if (i == VG_ADS_WEAPONS)
	{
		return (int)x & VG_ADS_GRP_ALL;
	}
	return (int)(x + 0.5f);
}

/* The packed value must lie inside the table's range (x scale). */
static int vg_ads_in_range(int i, int v)
{
	const vg_ads_def_t *d = &s_vg_ads_defs[i];
	int                lo = (int)(d->min * (float)d->scale + 0.5f);
	int                hi = (int)(d->max * (float)d->scale + 0.5f);

	return (v >= lo && v <= hi) ? 1 : 0;
}

int vg_ADS_Pack(char *out, int size, const vg_ads_t *s)
{
	char buf[96];
	int  pos = 0, i;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	/* Off = no key at all: cup-like configstring, nothing to parse. */
	if (!s || !s->v[VG_ADS_ON])
	{
		return 1;
	}
	for (i = 0; i < VG_ADS_NUM_SETTINGS; i++)
	{
		char num[16], rev[16];
		int  v = s->v[i], n = 0, j;

		/* C90 without snprintf: write the non-negative integer by hand. */
		if (v < 0)
		{
			v = 0;
		}
		do
		{
			rev[n++] = (char)('0' + (v % 10));
			v       /= 10;
		}
		while (v > 0 && n < (int)sizeof(rev) - 1);
		for (j = 0; j < n; j++)
		{
			num[j] = rev[n - 1 - j];
		}
		num[n] = '\0';

		if (pos + n + 2 > (int)sizeof(buf))
		{
			return 0;
		}
		if (i > 0)
		{
			buf[pos++] = ' ';
		}
		memcpy(buf + pos, num, (size_t)n);
		pos += n;
	}
	buf[pos] = '\0';
	if (pos + 1 > size)
	{
		return 0;
	}
	memcpy(out, buf, (size_t)pos + 1);
	return 1;
}

int vg_ADS_Unpack(const char *in, vg_ads_t *s)
{
	const char *p = in;
	int        i;

	memset(s, 0, sizeof(*s));
	if (!in || !in[0])
	{
		return 0;
	}
	for (i = 0; i < VG_ADS_NUM_SETTINGS; i++)
	{
		int digits = 0, v = 0;

		if (i > 0)
		{
			if (*p != ' ')
			{
				memset(s, 0, sizeof(*s));
				return 0;
			}
			p++;
		}
		while (*p >= '0' && *p <= '9')
		{
			if (++digits > 6)
			{
				memset(s, 0, sizeof(*s));
				return 0;
			}
			v = v * 10 + (*p - '0');
			p++;
		}
		if (!digits || !vg_ads_in_range(i, v))
		{
			memset(s, 0, sizeof(*s));
			return 0;
		}
		s->v[i] = v;
	}
	/* A packed "0 ..." never comes from vg_ADS_Pack (off packs to ""):
	 * treat it as garbage too, so "decoded" always means "on". */
	if (*p != '\0' || !s->v[VG_ADS_ON])
	{
		memset(s, 0, sizeof(*s));
		return 0;
	}
	return 1;
}

int vg_ADS_GroupAllowed(const vg_ads_t *s, int group)
{
	if (!s || !s->v[VG_ADS_ON] || group <= 0)
	{
		return 0;
	}
	return (s->v[VG_ADS_WEAPONS] & group) ? 1 : 0;
}

/*
 * Aim down sights on the stock Alt Weapon key (bg_vg_ads.h; cgame glue
 * cg_vg_adsalt.c, hooked into CG_AltWeapon_f). Owner decisions
 * 2026-12-13: two functions on MOUSE2, smart by weapon, bound directly
 * to the alt function like the knife throw. Where the weapon's alt
 * function matters (scope, rifle grenade, silencer, MG bipod) weapalt
 * stays stock, elsewhere it aims down the sights. Servers without ADS
 * and cup servers keep weapalt fully stock.
 */

int vg_ADS_AltUsable(int alt, int altIsRiflenade, int altIsSilencer, int ownsAlt, int altHasAmmo)
{
	/* Owner decision 2026-12-20: the silencer on / off is not an alt that
	 * wins over the sights - covert ops' pistols aim like everyone's
	 * (before, the key screwed the silencer off instead of aiming). */
	if (altIsSilencer)
	{
		return 0;
	}
	/* Same order as the stock test: an alt must exist and be owned; a
	 * rifle grenade also needs a grenade (stock refuses the switch to an
	 * empty launcher, it switches to an empty scope or bipod). */
	if (!alt || !ownsAlt)
	{
		return 0;
	}
	if (altIsRiflenade && !altHasAmmo)
	{
		return 0;
	}
	return 1;
}

int vg_ADS_AltBranch(const vg_ads_t *s, const vg_ads_altin_t *in)
{
	/* 1. The player's opt-out: weapalt fully stock again. */
	if (!in || !in->onAlt)
	{
		return VG_ADS_ALT_STOCK;
	}
	/* 2. Spectating, following, in limbo, dead, mounted, a demo: weapalt
	 *    keeps its stock meaning there ("follow the previous player", or
	 *    nothing at all). */
	if (!in->active)
	{
		return VG_ADS_ALT_STOCK;
	}
	/* 3. No ADS on this server for this weapon: stock. This is what keeps
	 *    weapalt untouched on cup servers (no "vgads" key) and for every
	 *    weapon without sights - the knife's throw included. */
	if (!vg_ADS_GroupAllowed(s, in->group))
	{
		return VG_ADS_ALT_STOCK;
	}
	/* 4. The weapon's own alt function wins (owner's choice). */
	if (in->altUsable)
	{
		return VG_ADS_ALT_STOCK;
	}
	/* 5. Aim down sights; pmove decides when the sights may come up. */
	return VG_ADS_ALT_ADS;
}

void vg_ADS_AltHoldReset(vg_ads_althold_t *h)
{
	h->key = VG_ADS_KEY_FREE;
	h->k1  = -1;
	h->k2  = -1;
}

int vg_ADS_AltHoldBegin(vg_ads_althold_t *h, int k1, int k2, int down1, int down2)
{
	/* The second key of a two-key bind while the first still aims: the
	 * running hold already covers both keys (it ends when NEITHER is
	 * down), so nothing new is pressed. */
	if (h->key != VG_ADS_KEY_FREE)
	{
		return VG_ADS_KEY_BUSY;
	}
	/* Only a bound key that is down right now can be held: a weapalt
	 * from the console or a script, or a tap that went up within the
	 * same frame, has nothing to watch - the caller falls back to the
	 * stock weapalt (which on these weapons does nothing or, with
	 * cg_weapaltReloads 1, reloads) instead of a one-frame twitch. */
	if (!((k1 > 0 && down1) || (k2 > 0 && down2)))
	{
		return VG_ADS_KEY_FREE;
	}
	/* The id is a bound key's number (> 0; the engine button treats 0
	 * as "free slot"): unique, so it can never be mistaken for a +vg_ads
	 * key, which is bound to another key. */
	h->key = (k1 > 0) ? k1 : k2;
	h->k1  = k1;
	h->k2  = k2;
	return h->key;
}

int vg_ADS_AltHoldPoll(vg_ads_althold_t *h, int stillAds, int down1, int down2)
{
	int key;

	if (h->key == VG_ADS_KEY_FREE)
	{
		return VG_ADS_KEY_FREE;
	}
	if (stillAds && ((h->k1 > 0 && down1) || (h->k2 > 0 && down2)))
	{
		return VG_ADS_KEY_FREE;   /* still held and still an ADS weapon */
	}
	key = h->key;
	vg_ADS_AltHoldReset(h);
	return key;
}

int vg_ADS_AltHoldActive(const vg_ads_althold_t *h)
{
	return (h->key != VG_ADS_KEY_FREE) ? 1 : 0;
}

int vg_ADS_Tick(const vg_ads_t *s, int stat, int msec, int want)
{
	int t, step;

	if (!s || !s->v[VG_ADS_ON])
	{
		return 0;
	}
	if (stat < 0)
	{
		stat = 0;
	}
	if (stat > VG_ADS_FULL)
	{
		stat = VG_ADS_FULL;
	}
	if (msec < 0)
	{
		msec = 0;
	}
	t = s->v[VG_ADS_TIME];
	if (t <= 0)
	{
		return want ? VG_ADS_FULL : 0;
	}
	/* VG_ADS_FULL / t per ms; msec is at most 200 (pmove clamps
	 * pml.msec), so msec * 30000 never overflows an int. Integer
	 * division truncates the same way on both sides; at least 1 per
	 * step so the ramp always moves. */
	step = (msec * VG_ADS_FULL) / t;
	if (step < 1 && msec > 0)
	{
		step = 1;
	}
	if (want)
	{
		stat += step;
		return stat > VG_ADS_FULL ? VG_ADS_FULL : stat;
	}
	stat -= step;
	return stat < 0 ? 0 : stat;
}

float vg_ADS_Frac(int stat)
{
	if (stat <= 0)
	{
		return 0.0f;
	}
	if (stat >= VG_ADS_FULL)
	{
		return 1.0f;
	}
	return (float)stat / (float)VG_ADS_FULL;
}

/* 1 + f * (target - 1): stock at f 0, the setting at f 1. */
static float vg_ads_lerp1(int target100, float f)
{
	return 1.0f + f * ((float)target100 / 100.0f - 1.0f);
}

float vg_ADS_SpreadScale(const vg_ads_t *s, int stat)
{
	if (!s || !s->v[VG_ADS_ON] || stat <= 0)
	{
		return 1.0f;
	}
	return vg_ads_lerp1(s->v[VG_ADS_SPREAD], vg_ADS_Frac(stat));
}

float vg_ADS_SpeedScale(const vg_ads_t *s, int stat)
{
	if (!s || !s->v[VG_ADS_ON] || stat <= 0)
	{
		return 1.0f;
	}
	return vg_ads_lerp1(s->v[VG_ADS_SPEED], vg_ADS_Frac(stat));
}

float vg_ADS_ZoomAt(const vg_ads_t *s, float frac)
{
	if (!s || !s->v[VG_ADS_ON] || !(frac > 0.0f))
	{
		return 1.0f;
	}
	if (frac > 1.0f)
	{
		frac = 1.0f;
	}
	return vg_ads_lerp1(s->v[VG_ADS_ZOOM], frac);
}

#define VG_ADS_PI 3.14159265358979323846

float vg_ADS_ZoomFov(float fov, float zoom)
{
	double half;

	if (!(zoom > 1.0f) || !(fov > 0.0f) || fov >= 180.0f)
	{
		return fov;
	}
	half = tan((double)fov * VG_ADS_PI / 360.0) / (double)zoom;
	return (float)(atan(half) * 360.0 / VG_ADS_PI);
}

float vg_ADS_SensScale(float fov, float zoom, float user, float frac)
{
	float full;

	if (!(frac > 0.0f))
	{
		return 1.0f;
	}
	if (frac > 1.0f)
	{
		frac = 1.0f;
	}
	if (user > 0.0f)
	{
		full = user;
	}
	else
	{
		/* automatic: the tangent ratio of the zoomed and the plain view.
		 * zoom here is the CURRENT zoom (already blended with frac), so
		 * it is not blended a second time below. */
		if (!(zoom > 1.0f) || !(fov > 0.0f) || fov >= 180.0f)
		{
			return 1.0f;
		}
		return (float)(tan((double)vg_ADS_ZoomFov(fov, zoom) * VG_ADS_PI / 360.0)
		               / tan((double)fov * VG_ADS_PI / 360.0));
	}
	return 1.0f + frac * (full - 1.0f);
}
