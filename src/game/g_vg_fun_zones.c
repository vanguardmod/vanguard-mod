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
 * g_vg_fun_zones.c - fun mode danger zones (vg_fun_dangerzones), server
 * side. Shared part: bg_vg_zones.h. Client: src/cgame/cg_vg_zones.c.
 * Description: docs/VG_FUN_MODE.md "Danger zones".
 *
 * A covert ops looks through his binoculars and presses attack: the place
 * he looks at becomes a danger zone for his team. Attack did nothing for
 * him there before (only field ops call artillery that way), and finding
 * landmines works by looking, without a button, so nothing is taken away.
 *
 * Only the own team is told, by server command and not by configstring:
 * a configstring goes to the enemy's client, too.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "bg_vg_zones.h"
#include "bg_vg_i18n.h"

#define DZ_COOLDOWN_MS  1000    /* between two marks of one player            */
#define DZ_WARN_MS      3000    /* between two warnings of one player         */
#define DZ_CHECK_MS     100
#define DZ_RANGE        8192

static struct
{
	/* settings, 0 = the feature is off */
	int max, teamMax, time, radius, needCP;
	int nextRead;

	/* zones per team, [0] Axis [1] Allies; radius 0 = free place */
	vg_dz_t z[2][VG_DZ_MAX];
	int     owner[2][VG_DZ_MAX];
	int     made[2][VG_DZ_MAX];       /* level time, to find the oldest           */
	int     serial[2];                /* changes with every change, never 0       */

	int nextCheck;
	int nextCP;
	int cp[2];                        /* the team has a Command Post              */

	struct
	{
		int          sent;            /* serial the client has                    */
		int          sentTeam;        /* 0 = has nothing, 1 / 2 the team's zones  */
		unsigned int in;              /* bit per zone: he is inside               */
		int          nextMark, nextWarn;
	} cl[MAX_CLIENTS];
} s_dz;

void vg_Zones_RegisterCvars(void)
{
	vg_Fun_RegisterCvar("vg_fun_dangerzones",         "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_dangerzones_team",    "6",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_dangerzones_time",    "120", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_dangerzones_radius",  "400", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_dangerzones_compost", "1",   CVAR_ARCHIVE);
}

void vg_Zones_Init(void)
{
	Com_Memset(&s_dz, 0, sizeof(s_dz));
	s_dz.serial[0] = s_dz.serial[1] = 1;
}

static void vg_Zones_Read(void)
{
	s_dz.nextRead = level.time + 250;
	s_dz.max      = Com_Clamp(0, VG_DZ_MAX, vg_Fun_GetInt("vg_fun_dangerzones", 0));
	s_dz.teamMax  = Com_Clamp(1, VG_DZ_MAX, vg_Fun_GetInt("vg_fun_dangerzones_team", 6));
	s_dz.time     = Com_Clamp(0, 3600, vg_Fun_GetInt("vg_fun_dangerzones_time", 120));
	s_dz.radius   = Com_Clamp(100, 2000, vg_Fun_GetInt("vg_fun_dangerzones_radius", 400));
	s_dz.needCP   = vg_Fun_GetInt("vg_fun_dangerzones_compost", 1);
}

static void vg_Zones_Free(int t, int i)
{
	int c;

	s_dz.z[t][i].radius = 0;
	s_dz.serial[t]++;
	/* A new zone in this place must be able to warn. */
	for (c = 0; c < MAX_CLIENTS; c++)
	{
		s_dz.cl[c].in &= ~(1u << i);
	}
}

/** 0 Axis, 1 Allies, -1 neither. */
static int vg_Zones_Team(const gclient_t *cl)
{
	return cl->sess.sessionTeam == TEAM_AXIS ? 0 : (cl->sess.sessionTeam == TEAM_ALLIES ? 1 : -1);
}

/**
 * @brief Does the team have a Command Post? The map marks its trigger with
 *        a spawnflag; the thing to build hangs on it, two of them when
 *        both teams can build there.
 */
static int vg_Zones_CommandPost(team_t team)
{
	int i, k;

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *e = &g_entities[i], *c;

		if (!e->inuse || e->s.eType != ET_OID_TRIGGER || !(e->spawnflags & OBJECTIVE_INFO_IS_COMMANDPOST))
		{
			continue;
		}
		for (k = 0; k < 2; k++)
		{
			c = k ? e->chain : e->target_ent;
			if (c && c->inuse && c->s.eType == ET_CONSTRUCTIBLE && c->s.teamNum == team && c->s.angles2[1] != 0.f)
			{
				return 1;
			}
		}
	}
	return 0;
}

/** Tell one client his team's zones, or that there are none for him. */
static void vg_Zones_Send(int slot, int t)
{
	vg_dz_t list[VG_DZ_MAX];
	char    buf[900];
	int     i, n = 0;

	for (i = 0; t >= 0 && i < VG_DZ_MAX; i++)
	{
		if (s_dz.z[t][i].radius)
		{
			list[n++] = s_dz.z[t][i];
		}
	}
	if (vg_DZ_Pack(buf, sizeof(buf), list, n))
	{
		trap_SendServerCommand(slot, va(VG_DZ_CMD " \"%s\"", buf));
	}
	s_dz.cl[slot].sentTeam = n ? t + 1 : 0;
	s_dz.cl[slot].sent     = t >= 0 ? s_dz.serial[t] : 0;
}

void vg_Zones_Resend(int slot)
{
	if (slot >= 0 && slot < MAX_CLIENTS)
	{
		/* His cgame started anew and knows nothing. */
		s_dz.cl[slot].sentTeam = 0;
		s_dz.cl[slot].sent     = 0;
	}
}

void vg_Zones_Attack(gentity_t *ent, const usercmd_t *ucmd, const usercmd_t *oldcmd)
{
	gclient_t *cl   = ent->client;
	int       slot = (int)(ent - g_entities), t, i, mine = 0, all = 0, oldest = -1, spare = -1;
	vec3_t    eye, dir, end;
	trace_t   tr;

	if (!s_dz.max || !(ucmd->buttons & BUTTON_ATTACK) || (oldcmd->buttons & BUTTON_ATTACK) || (ucmd->buttons & BUTTON_TALK)
	    || cl->sess.playerType != PC_COVERTOPS || !(cl->ps.eFlags & EF_ZOOMING) || ent->health <= 0
	    || (ent->r.svFlags & SVF_BOT) || g_gamestate.integer != GS_PLAYING || level.intermissiontime
	    || level.match_pause != PAUSE_NONE
	    || vg_FunWeaponWar_AnyArtillery())   /* there attack calls artillery for every class */
	{
		return;
	}
	t = vg_Zones_Team(cl);
	if (t < 0 || level.time < s_dz.cl[slot].nextMark)
	{
		return;
	}
	s_dz.cl[slot].nextMark = level.time + DZ_COOLDOWN_MS;

	VectorCopy(cl->ps.origin, eye);
	eye[2] += cl->ps.viewheight;
	AngleVectors(cl->ps.viewangles, dir, NULL, NULL);
	VectorMA(eye, DZ_RANGE, dir, end);
	trap_Trace(&tr, eye, NULL, NULL, end, slot, MASK_SOLID);
	if (tr.startsolid || tr.fraction >= 1.f || (tr.surfaceFlags & (SURF_SKY | SURF_NOIMPACT)))
	{
		trap_SendServerCommand(slot, va("cp \"%s\"", vg_Tr("Nothing to mark there")));
		return;
	}

	for (i = 0; i < VG_DZ_MAX; i++)
	{
		if (!s_dz.z[t][i].radius)
		{
			spare = i;
			continue;
		}
		all++;
		if (s_dz.owner[t][i] != slot)
		{
			continue;
		}
		if (vg_DZ_Inside(&s_dz.z[t][i], tr.endpos[0], tr.endpos[1], tr.endpos[2], 0))
		{
			/* His own zone once more: he wants it gone. */
			vg_Zones_Free(t, i);
			trap_SendServerCommand(slot, va("cp \"%s\"", vg_Tr("Danger zone removed")));
			return;
		}
		mine++;
		if (oldest < 0 || s_dz.made[t][i] < s_dz.made[t][oldest])
		{
			oldest = i;
		}
	}
	if (mine >= s_dz.max || (all >= s_dz.teamMax && oldest >= 0))
	{
		vg_Zones_Free(t, oldest);   /* his oldest one makes room */
		spare = oldest;
	}
	else if (all >= s_dz.teamMax || spare < 0)
	{
		trap_SendServerCommand(slot, va("cp \"%s\"", vg_Tr("Your team has no danger zone left")));
		return;
	}
	s_dz.z[t][spare].x      = (int)tr.endpos[0];
	s_dz.z[t][spare].y      = (int)tr.endpos[1];
	s_dz.z[t][spare].z      = (int)tr.endpos[2];
	s_dz.z[t][spare].radius = s_dz.radius;
	s_dz.z[t][spare].end    = s_dz.time ? level.time + s_dz.time * 1000 : 0;
	s_dz.owner[t][spare]    = slot;
	s_dz.made[t][spare]     = level.time;
	s_dz.serial[t]++;
	G_LogPrintf("VG_Zone: mark client=%d team=%d at=%d,%d,%d radius=%d\n", slot, t + 1, s_dz.z[t][spare].x, s_dz.z[t][spare].y,
	            s_dz.z[t][spare].z, s_dz.radius);
	for (i = 0; i < level.maxclients; i++)
	{
		if (level.clients[i].pers.connected == CON_CONNECTED && vg_Zones_Team(&level.clients[i]) == t)
		{
			trap_SendServerCommand(i, va("cpm \"%s\"", vg_Tr("%s^7 marked a danger zone", cl->pers.netname)));
		}
	}
}

/** Warn whoever just walked into a zone of his team. */
static void vg_Zones_Check(int slot, int t)
{
	gentity_t    *ent = &g_entities[slot];
	unsigned int in  = 0, fresh;
	int          i;

	if (t < 0 || ent->health <= 0 || (ent->client->ps.pm_flags & PMF_LIMBO))
	{
		s_dz.cl[slot].in = 0;
		return;
	}
	for (i = 0; i < VG_DZ_MAX; i++)
	{
		if (s_dz.z[t][i].radius
		    && vg_DZ_Inside(&s_dz.z[t][i], ent->client->ps.origin[0], ent->client->ps.origin[1], ent->client->ps.origin[2],
		                    (s_dz.cl[slot].in >> i) & 1))
		{
			in |= 1u << i;
		}
	}
	fresh            = in & ~s_dz.cl[slot].in;
	s_dz.cl[slot].in = in;
	if (!fresh || (ent->r.svFlags & SVF_BOT) || level.time < s_dz.cl[slot].nextWarn || (s_dz.needCP && !s_dz.cp[t]))
	{
		return;
	}
	for (i = 0; i < VG_DZ_MAX; i++)
	{
		if (((fresh >> i) & 1) && s_dz.owner[t][i] != slot)   /* who marked it knows */
		{
			s_dz.cl[slot].nextWarn = level.time + DZ_WARN_MS;
			trap_SendServerCommand(slot, VG_DZ_WARN_CMD);
			return;
		}
	}
}

void vg_Zones_Frame(void)
{
	int i, t;

	if (level.time >= s_dz.nextRead)
	{
		vg_Zones_Read();
	}
	if (level.time < s_dz.nextCheck)
	{
		return;
	}
	s_dz.nextCheck = level.time + DZ_CHECK_MS;
	if (level.time >= s_dz.nextCP)
	{
		s_dz.nextCP = level.time + 1000;
		s_dz.cp[0]  = s_dz.max && s_dz.needCP && vg_Zones_CommandPost(TEAM_AXIS);
		s_dz.cp[1]  = s_dz.max && s_dz.needCP && vg_Zones_CommandPost(TEAM_ALLIES);
	}
	for (t = 0; t < 2; t++)
	{
		for (i = 0; i < VG_DZ_MAX; i++)
		{
			vg_dz_t   *z = &s_dz.z[t][i];
			gclient_t *o = &level.clients[s_dz.owner[t][i]];

			/* Out of time, switched off, map over, or the covert ops left
			 * the team or the server. */
			if (z->radius && (!s_dz.max || level.intermissiontime || (z->end && level.time >= z->end)
			                  || o->pers.connected != CON_CONNECTED || vg_Zones_Team(o) != t))
			{
				vg_Zones_Free(t, i);
			}
		}
	}
	for (i = 0; i < level.maxclients; i++)
	{
		gclient_t *cl = &level.clients[i];

		if (cl->pers.connected != CON_CONNECTED)
		{
			s_dz.cl[i].sentTeam = 0;
			s_dz.cl[i].sent     = 0;
			s_dz.cl[i].in       = 0;
			continue;
		}
		t = vg_Zones_Team(cl);
		if (!(g_entities[i].r.svFlags & SVF_BOT))
		{
			/* Changed team: also the old team's zones have to go. A client
			 * that has none and gets none is left alone, so the feature
			 * sends nothing at all while it is not used. */
			if (t < 0 ? s_dz.cl[i].sentTeam != 0
			    : (s_dz.cl[i].sent != s_dz.serial[t] || (s_dz.cl[i].sentTeam && s_dz.cl[i].sentTeam != t + 1)))
			{
				int any = 0, k;

				for (k = 0; t >= 0 && k < VG_DZ_MAX; k++)
				{
					any |= s_dz.z[t][k].radius;
				}
				if (any || s_dz.cl[i].sentTeam)
				{
					vg_Zones_Send(i, t);
				}
				else if (t >= 0)
				{
					s_dz.cl[i].sent = s_dz.serial[t];
				}
			}
		}
		if (s_dz.max)
		{
			vg_Zones_Check(i, t);
		}
	}
}

void vg_Zones_AddInfo(char *buf, int size)
{
	if (s_dz.max)
	{
		if (buf[0])
		{
			Q_strcat(buf, size, ", ");
		}
		Q_strcat(buf, size, vg_Tr("covert ops mark danger zones"));
	}
}
