/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 *
 * VanguardMod is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * VanguardMod is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with VanguardMod. If not, see <https://www.gnu.org/licenses/>.
 */


/*
 * cg_vg_zones.c - fun mode danger zones (vg_fun_dangerzones), client side.
 *
 * The server sends the zones of the own team only and decides who walked
 * into one (g_vg_fun_zones.c). Here: remember them, warn, and hand them to
 * the command map (cg_commandmap.c draws the circles).
 */

#include "cg_local.h"
#include "cg_vg_mode.h"
#include "cg_vg_zones.h"

/* cg_vgDangerZones, a sum */
#define DZ_SHOW_MAP    1
#define DZ_SHOW_TEXT   2
#define DZ_SHOW_SOUND  4

#define DZ_TEXT_MS     2500

static struct
{
	int         num;
	vg_dz_t     z[VG_DZ_MAX];
	int         warned;      /* cg.time, 0 = no warning on the screen */
	sfxHandle_t sound;
} s_cdz;

void CG_VG_Zones_Clear(void)
{
	s_cdz.num    = 0;
	s_cdz.warned = 0;
}

void CG_VG_Zones_Init(void)
{
	CG_VG_Zones_Clear();
	s_cdz.sound = trap_S_RegisterSound("sound/vanguard/fun/dangerzone.wav", qfalse);
	/* After a vid_restart the server thinks we still know the zones. */
	trap_SendClientCommand("vgdz_sync");
}

qboolean CG_VG_Zones_ServerCommand(const char *cmd)
{
	if (!Q_stricmp(cmd, VG_DZ_CMD))
	{
		s_cdz.num = vg_DZ_Unpack(CG_Argv(1), s_cdz.z, VG_DZ_MAX);
		return qtrue;
	}
	if (!Q_stricmp(cmd, VG_DZ_WARN_CMD))
	{
		s_cdz.warned = cg.time;
		if (cg_vgDangerZones.integer & DZ_SHOW_SOUND)
		{
			trap_S_StartLocalSound(s_cdz.sound, CHAN_LOCAL_SOUND);
		}
		return qtrue;
	}
	return qfalse;
}

int CG_VG_Zones_Get(const vg_dz_t **out)
{
	*out = s_cdz.z;
	return (cg_vgDangerZones.integer & DZ_SHOW_MAP) ? s_cdz.num : 0;
}

void CG_VG_Zones_Draw2D(void)
{
	vec4_t red = { 1.f, .25f, .2f, 1.f };
	int    t   = cg.time - s_cdz.warned;

	if (!s_cdz.warned || !(cg_vgDangerZones.integer & DZ_SHOW_TEXT) || t < 0 || t >= DZ_TEXT_MS)
	{
		return;
	}
	if (t > DZ_TEXT_MS - 500)
	{
		red[3] = (DZ_TEXT_MS - t) / 500.f;
	}
	CG_VG_Mode_Center(__("DANGER ZONE"), 104, .35f, red);
}
