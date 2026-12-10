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
 * g_vg_funmove.c — qagame side of the fun-mode movement options: air
 * control (vg_fun_aircontrol*) and crouch slide (vg_fun_slide*).
 *
 * The server is the only place that decides: every frame
 * vg_FunMove_AppendConfigstring reads the effective cvar values (map
 * settings first, like every fun cvar), clamps them with the table in
 * bg_vg_funmove.c and publishes them as ONE packed integer key "vgmv"
 * in CS_VG_FUN. bg_pmove.c decodes that key - cgame from the
 * configstring, qagame from s_vg_mv_packed below - so the server and the
 * client's prediction always work with the same integers (no float
 * re-parsing, no second cvar read that could see a different value).
 *
 * Off means the key is absent:
 *   - vg_fun 0 (cup): the key is never written, CS_VG_FUN stays exactly
 *     as before this feature, pmove runs the stock code;
 *   - both toggles 0 (the default);
 *   - the game mode Trickjump runs: owner rule "records must be fair" -
 *     a course time must not depend on whether the server had air
 *     control or slides on, so Trickjump always runs stock movement and
 *     its records stay comparable between servers. The toggles keep
 *     their values; the features come back when the mode ends.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_funmove.h"
#include "bg_vg_funmove.h"
#include "bg_vg_i18n.h"   /* vg_Tr: translatable player texts (docs/I18N.md) */

/* g_vg_mode_trickjump.c: 1 while the Trickjump mode runs (its "vgt" key
 * is published). Declared here, like bg_pmove.c declares the mode's
 * other pmove hook, to keep the mode's header list unchanged. */
int vg_ModeTrickjump_Running(void);

/* The value published last frame; what the server's pmove decodes. */
static char s_vg_mv_packed[128];

void vg_FunMove_RegisterCvars(void)
{
	int i;

	/* All from the one table, so names, defaults and clamps can never
	 * drift apart between registration, packing and the unit test.
	 * Archived like every fun cvar, registered through the fun registry:
	 * vg_status lists them, vg_fun 0 locks them to the defaults, and a
	 * map's .vgfun may set them (whitelist in g_vg_funmap_core.c). */
	for (i = 0; i < VG_MV_NUM_SETTINGS; i++)
	{
		const vg_mv_def_t *d = vg_MV_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	s_vg_mv_packed[0] = '\0';
}

void vg_FunMove_AppendConfigstring(char *info, int size)
{
	vg_mv_t mv;
	int     i;

	(void)size;
	Com_Memset(&mv, 0, sizeof(mv));
	s_vg_mv_packed[0] = '\0';

	/* vg_fun 0 or Trickjump: no key (see the file comment). */
	if (vg_fun.integer && !vg_ModeTrickjump_Running())
	{
		for (i = 0; i < VG_MV_NUM_SETTINGS; i++)
		{
			const vg_mv_def_t *d = vg_MV_Setting(i);
			char              buf[32];

			vg_Fun_EffectiveString(d->cvar, buf, sizeof(buf));
			mv.v[i] = vg_MV_FromFloat(i, buf[0] ? Q_atof(buf) : Q_atof(d->def));
		}
		/* Both toggles off packs to "" (vg_MV_Pack). */
		if (!vg_MV_Pack(s_vg_mv_packed, sizeof(s_vg_mv_packed), &mv))
		{
			s_vg_mv_packed[0] = '\0';
		}
	}
	/* An empty value removes the key: cup servers send nothing extra. */
	Info_SetValueForKey(info, VG_MV_CS_KEY, s_vg_mv_packed);
}

const char *vg_FunMove_PmPacked(void)
{
	return s_vg_mv_packed;
}

void vg_FunMove_AddInfo(char *buf, int size)
{
	vg_mv_t mv;

	/* From the published value: what players really get (Trickjump
	 * hides both, see above). */
	if (!vg_MV_Unpack(s_vg_mv_packed, &mv))
	{
		return;
	}
	if (mv.v[VG_MV_AIR])
	{
		if (buf[0])
		{
			Q_strcat(buf, size, ", ");
		}
		Q_strcat(buf, size, vg_Tr("air control"));
	}
	if (mv.v[VG_MV_SLIDE])
	{
		if (buf[0])
		{
			Q_strcat(buf, size, ", ");
		}
		Q_strcat(buf, size, vg_Tr("crouch slide"));
	}
}
