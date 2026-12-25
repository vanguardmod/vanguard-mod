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
 * cg_vg_announcer.c - sounds for the kill announcements (vg_fun_sprees_sounds).
 *
 * The server says "vgann <event> <player>" next to the text line
 * (g_vg_fun_sprees.c). A number instead of a sound name saves the server one
 * of its 256 sound slots per file and lets every player decide for himself
 * (cg_vgAnnouncer: 0 never, 1 all, 2 only what is about me).
 *
 * One kill can be several events at once (first blood, double kill, end of a
 * spree). Played together nobody understands any of them, so they wait for
 * each other for a moment; what would come too late is left out.
 */

#include "cg_local.h"
#include "../game/g_vg_fun_c_core.h"   /* VG_SPT_*: the events, no SDK in it */

#define ANN_WAIT    3        /* events that may wait */
#define ANN_GAP_MS  1300     /* from one start to the next: a spoken line fits */
#define ANN_OLD_MS  3500     /* older news are no news */

/* sound/vanguard/announcer/<name>.wav, in the order of VG_SPT_*. A server
 * can replace single files with a pk3 of its own that uses the same names. */
static const char *s_files[VG_SPT_COUNT] =
{
	"killingspree", "rampage", "dominating", "unstoppable", "godlike", "legendary",
	"doublekill", "triplekill", "multikill", "megakill", "monsterkill",
	"firstblood", "firstheadshot", "revenge", "spreestopped", "spreeover", "revivespree", "badluck"
};

static struct
{
	sfxHandle_t sound[VG_SPT_COUNT];
	int         num;                     /* waiting */
	int         event[ANN_WAIT];
	int         player[ANN_WAIT];
	int         since[ANN_WAIT];
	int         next;                    /* cg.time from which one may start */
} s_ann;

void CG_VG_Announcer_Init(void)
{
	int i;

	Com_Memset(&s_ann, 0, sizeof(s_ann));
	for (i = 0; i < VG_SPT_COUNT; i++)
	{
		s_ann.sound[i] = trap_S_RegisterSound(va("sound/vanguard/announcer/%s.wav", s_files[i]), qfalse);
	}
}

static void vg_Ann_Remove(int i)
{
	for (s_ann.num--; i < s_ann.num; i++)
	{
		s_ann.event[i]  = s_ann.event[i + 1];
		s_ann.player[i] = s_ann.player[i + 1];
		s_ann.since[i]  = s_ann.since[i + 1];
	}
}

qboolean CG_VG_Announcer_ServerCommand(const char *cmd)
{
	int event, player, i;

	if (Q_stricmp(cmd, "vgann"))
	{
		return qfalse;
	}
	event  = Q_atoi(CG_Argv(1));
	player = Q_atoi(CG_Argv(2));
	if (event < 0 || event >= VG_SPT_COUNT || cg_vgAnnouncer.integer <= 0 || !cg.snap
	    || (cg_vgAnnouncer.integer == 2 && player != cg.snap->ps.clientNum))
	{
		return qtrue;
	}
	/* A triple kill makes the double kill of the same player that is still
	 * waiting pointless. */
	for (i = 0; i < s_ann.num; i++)
	{
		if (s_ann.player[i] == player && event > s_ann.event[i]
		    && s_ann.event[i] >= VG_SPT_MULTI2 && event <= VG_SPT_MULTI6)
		{
			s_ann.event[i] = event;
			s_ann.since[i] = cg.time;
			return qtrue;
		}
	}
	if (s_ann.num == ANN_WAIT)
	{
		vg_Ann_Remove(0);
	}
	s_ann.event[s_ann.num]  = event;
	s_ann.player[s_ann.num] = player;
	s_ann.since[s_ann.num]  = cg.time;
	s_ann.num++;
	return qtrue;
}

void CG_VG_Announcer_Frame(void)
{
	/* Time ran backwards (map_restart, rewound demo): nothing is due later
	 * than one gap from now. */
	if (s_ann.next > cg.time + ANN_GAP_MS)
	{
		s_ann.next = 0;
	}
	while (s_ann.num && (cg.time - s_ann.since[0] > ANN_OLD_MS || cg.time < s_ann.since[0]))
	{
		vg_Ann_Remove(0);
	}
	if (!s_ann.num || cg.time < s_ann.next)
	{
		return;
	}
	trap_S_StartLocalSound(s_ann.sound[s_ann.event[0]], CHAN_ANNOUNCER);
	s_ann.next = cg.time + ANN_GAP_MS;
	vg_Ann_Remove(0);
}
