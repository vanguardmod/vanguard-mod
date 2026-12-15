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
 * g_vg_ads.c - qagame side of the fun-mode feature "aim down sights"
 * (vg_fun_ads*). Rules: bg_vg_ads.h; docs: docs/VG_FUN_MODE.md.
 *
 * The server is the only place that decides: every frame
 * vg_FunAds_AppendConfigstring reads the effective cvar values (map
 * settings first, like every fun cvar), clamps them with the table in
 * bg_vg_ads.c and publishes them as ONE packed integer key "vgads" in
 * CS_VG_FUN. bg_pmove.c decodes that key - cgame from the configstring,
 * qagame from s_vg_ads_packed below - so the server and the client's
 * prediction raise the sights with the same integers.
 *
 * Off means the key is absent:
 *   - vg_fun 0 (cup): the key is never written, CS_VG_FUN stays exactly
 *     as before this feature, pmove and Bullet_Fire run the stock code;
 *   - vg_fun_ads 0 (the default);
 *   - the game mode Trickjump runs: Trickjump guarantees stock movement
 *     so its records stay comparable between servers (the same rule
 *     switches air control and slide off there, g_vg_funmove.c), and
 *     ADS changes the movement speed. The toggle keeps its value; ADS
 *     comes back when the mode ends.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_ads.h"
#include "bg_vg_ads.h"
#include "bg_vg_i18n.h"   /* vg_Tr: translatable player texts (docs/I18N.md) */

/* g_vg_mode_trickjump.c: 1 while the Trickjump mode runs. Declared here
 * like g_vg_funmove.c does, to keep the mode's header list unchanged. */
int vg_ModeTrickjump_Running(void);

/* The value published last frame (what the server's pmove decodes) and
 * its decoded form (what Bullet_Fire multiplies with). */
static char     s_vg_ads_packed[96];
static vg_ads_t s_vg_ads;

void vg_FunAds_RegisterCvars(void)
{
	int i;

	/* All from the one table, so names, defaults and clamps can never
	 * drift apart between registration, packing and the unit test.
	 * Archived like every fun cvar, registered through the fun registry:
	 * vg_status lists them, vg_fun 0 locks them to the defaults, and a
	 * map's .vgfun may set them (whitelist in g_vg_funmap_core.c). */
	for (i = 0; i < VG_ADS_NUM_SETTINGS; i++)
	{
		const vg_ads_def_t *d = vg_ADS_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	s_vg_ads_packed[0] = '\0';
	Com_Memset(&s_vg_ads, 0, sizeof(s_vg_ads));
}

void vg_FunAds_AppendConfigstring(char *info, int size)
{
	vg_ads_t ads;
	int      i;

	(void)size;
	Com_Memset(&ads, 0, sizeof(ads));
	s_vg_ads_packed[0] = '\0';

	/* vg_fun 0 or Trickjump: no key (see the file comment). */
	if (vg_fun.integer && !vg_ModeTrickjump_Running())
	{
		for (i = 0; i < VG_ADS_NUM_SETTINGS; i++)
		{
			const vg_ads_def_t *d = vg_ADS_Setting(i);
			char               buf[32];

			vg_Fun_EffectiveString(d->cvar, buf, sizeof(buf));
			ads.v[i] = vg_ADS_FromFloat(i, buf[0] ? Q_atof(buf) : Q_atof(d->def));
		}
		/* vg_fun_ads 0 packs to "" (vg_ADS_Pack). */
		if (!vg_ADS_Pack(s_vg_ads_packed, sizeof(s_vg_ads_packed), &ads))
		{
			s_vg_ads_packed[0] = '\0';
		}
	}
	/* The decoded copy comes from the published string, not from ads:
	 * Bullet_Fire then uses exactly what the clients were told. */
	(void)vg_ADS_Unpack(s_vg_ads_packed, &s_vg_ads);
	/* An empty value removes the key: cup servers send nothing extra. */
	Info_SetValueForKey(info, VG_ADS_CS_KEY, s_vg_ads_packed);
}

const char *vg_FunAds_PmPacked(void)
{
	return s_vg_ads_packed;
}

void vg_FunAds_AddInfo(char *buf, int size)
{
	int sniper, fg42;

	if (!s_vg_ads.v[VG_ADS_ON])
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, ", ");
	}
	/* The sniper rifles (K43, Garand) and the FG42 are off by default
	 * (owner, 2026-12-13); a player holding one should not have to try
	 * the key to learn whether it aims here, so the line names them
	 * while a server has them switched back on. The plain text stays
	 * the one of the default set. One whole msgid per case, so the
	 * German catalogue can word each naturally (docs/I18N.md). */
	sniper = vg_ADS_GroupAllowed(&s_vg_ads, VG_ADS_GRP_SNIPER);
	fg42   = vg_ADS_GroupAllowed(&s_vg_ads, VG_ADS_GRP_FG42);
	if (sniper && fg42)
	{
		Q_strcat(buf, size, vg_Tr("aim down sights, also sniper rifles and FG42"));
	}
	else if (sniper)
	{
		Q_strcat(buf, size, vg_Tr("aim down sights, also sniper rifles"));
	}
	else if (fg42)
	{
		Q_strcat(buf, size, vg_Tr("aim down sights, also FG42"));
	}
	else
	{
		Q_strcat(buf, size, vg_Tr("aim down sights"));
	}
}

void vg_FunAds_FilterCmd(gentity_t *ent, usercmd_t *cmd)
{
	/* Unconditional for bots (also in cup mode, where the bit means
	 * nothing anyway): a bot's usercmd never carries the ADS bit, so
	 * neither pmove nor Bullet_Fire can give a bot the bonus. */
	if (ent && cmd && (ent->r.svFlags & SVF_BOT))
	{
		cmd->buttons &= ~VG_ADS_BUTTON;
	}
}

float vg_FunAds_SpreadScale(gentity_t *ent)
{
	int stat;

	if (!s_vg_ads.v[VG_ADS_ON] || !ent || !ent->client)
	{
		return 1.0f;
	}
	/* Belt and braces: pmove already zeroes the stat for a weapon
	 * without sights, but the bonus is tied to the weapon that fires,
	 * not to whatever the stat says. Bots never have a stat > 0
	 * (vg_FunAds_FilterCmd); the check keeps it that way even if a
	 * future code path sets one. */
	if (ent->r.svFlags & SVF_BOT)
	{
		return 1.0f;
	}
	if (!vg_ADS_GroupAllowed(&s_vg_ads, vg_BG_AdsWeaponGroup(ent->s.weapon)))
	{
		return 1.0f;
	}
	stat = ent->client->ps.stats[STAT_VG_ADS];
	return vg_ADS_SpreadScale(&s_vg_ads, stat);
}

