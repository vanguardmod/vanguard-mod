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
 * g_vg_fun_kinds.c - server side of the weapon kinds (bg_vg_kinds.h):
 *
 *   bouncing mine (vg_fun_bouncemine)  a landmine that jumps up and then
 *                                      explodes, reaching further
 *   gas mine      (vg_fun_gasmine)     a landmine that lets out poison gas
 *   trip mine     (vg_fun_tripmines)   rules in g_vg_fun_tripmine.c; only
 *                                      that it is in his hands is done here
 *   gas grenade   (vg_fun_gasnade)     the covert ops' smoke grenade with
 *                                      poison gas in it
 *
 * On the ground the first two ARE landmines: WP_LANDMINE, MOD_LANDMINE. So
 * arming, defusing, spotting, team limit, friendly fire rules, flags and
 * statistics work without a word about them anywhere. s.dmgFlags holds the
 * kind; it is 0 for a stock mine and unused on missiles otherwise.
 *
 * The gas is no missile of its own type either but a smoke grenade that
 * already smokes, marked the same way. cgame draws it green. Who stands in
 * it is poisoned (g_vg_fun_poison.c), also for a while after he left.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_fun_d.h"          /* vg_FunPO_Infect */
#include "g_vg_mode.h"           /* vg_Mode_SameTeamCombat */
#include "g_vg_fun_tripmine.h"
#include "bg_vg_funwar.h"        /* VG_WW_NONE */
#include "bg_vg_kinds.h"
#include "bg_vg_i18n.h"
#include "g_vg_fun_kinds.h"

/* g_client.c, not exported through g_local.h (as in g_vg_fun_venom.c). */
void AddWeaponToPlayer(gclient_t *client, weapon_t weapon, int ammo, int ammoclip, qboolean setcurrent);

typedef struct
{
	int radius;
	int damage;          /* health points per second                  */
	int duration;        /* ms at full size                           */
	int linger;          /* ms the poison works on after leaving it   */
} vg_gas_t;

static struct
{
	int nextRead;
	int mineClasses[4];  /* who may choose the kind, 0 = off           */
	int gasnadeClasses;
	int mineMax[4];      /* armed ones per player, 0 = the team limit  */
	int jumpDamage, jumpRadius, jumpHeight;
	vg_gas_t gasMine, gasNade;
	int noheat;

	/* per player */
	int      wish[MAX_CLIENTS][VG_KS_COUNT];
	qboolean given[MAX_CLIENTS];   /* the landmine is only there for the trip mine */

	/* per cloud, by entity number */
	vg_gas_t cloud[MAX_GENTITIES];
	int      tick[MAX_GENTITIES];

	gentity_t *blast;    /* the bouncing mine that explodes right now  */
} s_kd;

/* ------------------------------------------------------------------ */
/* Settings                                                           */
/* ------------------------------------------------------------------ */

void vg_FunKinds_RegisterCvars(void)
{
	vg_Fun_RegisterCvar("vg_fun_bouncemine",         "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bouncemine_classes", "4",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bouncemine_max",     "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bouncemine_damage",  "250", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bouncemine_radius",  "320", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_bouncemine_height",  "48",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasmine",            "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasmine_classes",    "4",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasmine_max",        "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasmine_damage",     "10",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasmine_radius",     "200", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasmine_duration",   "10",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasmine_linger",     "3",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasnade",            "0",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasnade_classes",    "16",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasnade_damage",     "10",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasnade_radius",     "250", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasnade_duration",   "12",  CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_gasnade_linger",     "3",   CVAR_ARCHIVE);
	vg_Fun_RegisterCvar("vg_fun_noheat",             "0",   CVAR_ARCHIVE);
	Com_Memset(&s_kd, 0, sizeof(s_kd));
}

static int vg_KD_Read(const char *name, int def, int lo, int hi)
{
	return (int)Com_Clamp(lo, hi, vg_Fun_GetInt(name, def));
}

static void vg_KD_ReadGas(vg_gas_t *g, const char *what, int radius, int duration)
{
	g->damage   = vg_KD_Read(va("vg_fun_%s_damage", what), 10, 0, 500);
	g->radius   = vg_KD_Read(va("vg_fun_%s_radius", what), radius, 32, 800);
	g->duration = vg_KD_Read(va("vg_fun_%s_duration", what), duration, 1, 60) * 1000;
	g->linger   = vg_KD_Read(va("vg_fun_%s_linger", what), 3, 0, 60) * 1000;
}

void vg_FunKinds_Refresh(void)
{
	qboolean on = (vg_Fun_IsActive() && vg_FunWeaponWar_Mode() == VG_WW_NONE) ? qtrue : qfalse;

	/* A smaller level.time means a new map has started. */
	if (level.time < s_kd.nextRead && s_kd.nextRead - level.time <= 250)
	{
		return;
	}
	s_kd.nextRead = level.time + 250;

	/* Not in a weapon war: that one is about its own weapon. */
	s_kd.mineClasses[VG_KD_MINE_BOUNCE] = on && vg_Fun_GetInt("vg_fun_bouncemine", 0) ? vg_Fun_GetInt("vg_fun_bouncemine_classes", 4) : 0;
	s_kd.mineClasses[VG_KD_MINE_GAS]    = on && vg_Fun_GetInt("vg_fun_gasmine", 0) ? vg_Fun_GetInt("vg_fun_gasmine_classes", 4) : 0;
	s_kd.gasnadeClasses                 = on && vg_Fun_GetInt("vg_fun_gasnade", 0) ? vg_Fun_GetInt("vg_fun_gasnade_classes", 16) : 0;
	s_kd.mineMax[VG_KD_MINE_BOUNCE]     = vg_KD_Read("vg_fun_bouncemine_max", 0, 0, 64);
	s_kd.mineMax[VG_KD_MINE_GAS]        = vg_KD_Read("vg_fun_gasmine_max", 0, 0, 64);
	s_kd.jumpDamage                     = vg_KD_Read("vg_fun_bouncemine_damage", 250, 0, 1000);
	s_kd.jumpRadius                     = vg_KD_Read("vg_fun_bouncemine_radius", 320, 16, 1000);
	s_kd.jumpHeight                     = vg_KD_Read("vg_fun_bouncemine_height", 48, 0, 256);
	vg_KD_ReadGas(&s_kd.gasMine, "gasmine", 200, 10);
	vg_KD_ReadGas(&s_kd.gasNade, "gasnade", 250, 12);
	s_kd.noheat = vg_KD_Read("vg_fun_noheat", 0, 0, 3);
}

void vg_FunKinds_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (!vg_Fun_IsActive())
	{
		return;
	}
	/* All only while there is something to tell. "vgkd": there are kinds on
	 * this server, so cgame shows the weapon list after a change. pmove reads
	 * the cool guns by the name of the setting; "vgpz" lets cgame show the
	 * poison. */
	if (vg_Fun_GetInt("vg_fun_bouncemine", 0) || vg_Fun_GetInt("vg_fun_gasmine", 0) || vg_Fun_GetInt("vg_fun_gasnade", 0)
	    || vg_Fun_GetInt("vg_fun_tripmines", 0))
	{
		Info_SetValueForKey(info, "vgkd", "1");
	}
	if (vg_Fun_GetInt("vg_fun_noheat", 0) & 3)
	{
		Info_SetValueForKey(info, "vg_fun_noheat", va("%d", vg_Fun_GetInt("vg_fun_noheat", 0) & 3));
	}
	if (vg_Fun_GetInt("vg_fun_gasmine", 0) || vg_Fun_GetInt("vg_fun_gasnade", 0)
	    || (vg_Fun_GetInt("vg_fun_throwknives", 0) && vg_Fun_GetInt("vg_fun_throwknives_poison", 0) > 0))
	{
		Info_SetValueForKey(info, "vgpz", "1");
	}
}

static void vg_KD_Info(char *buf, int size, int on, const char *what)
{
	if (on)
	{
		if (buf[0])
		{
			Q_strcat(buf, size, ", ");
		}
		Q_strcat(buf, size, what);
	}
}

void vg_FunKinds_AddInfo(char *buf, int size)
{
	vg_KD_Info(buf, size, s_kd.mineClasses[VG_KD_MINE_BOUNCE], vg_Tr("bouncing mines"));
	vg_KD_Info(buf, size, s_kd.mineClasses[VG_KD_MINE_GAS], vg_Tr("gas mines"));
	vg_KD_Info(buf, size, s_kd.gasnadeClasses, vg_Tr("gas grenades"));
	vg_KD_Info(buf, size, vg_Fun_IsActive() && s_kd.noheat, vg_Tr("guns stay cool"));
}

/* ------------------------------------------------------------------ */
/* What a player has and has chosen                                   */
/* ------------------------------------------------------------------ */

void vg_FunKinds_NewLoadout(gclient_t *client)
{
	s_kd.given[client->ps.clientNum] = qfalse;
}

static qboolean vg_KD_Has(int classes, const gclient_t *cl)
{
	return (cl->sess.playerType >= 0 && (classes & (1 << cl->sess.playerType))) ? qtrue : qfalse;
}

void vg_FunKinds_ClientThink(gentity_t *ent)
{
	gclient_t *cl = ent->client;
	int       num = (int)(ent - g_entities);
	int       mines = 0, smoke = 0, left = 0, wishMine, wishSmoke;
	qboolean  trip;

	if (!vg_Fun_IsActive())
	{
		cl->ps.stats[STAT_VG_KINDS] = 0;
		return;   /* vg_fun is latched: a landmine given for a trip mine went with the map */
	}
	/* A dead or limbo player keeps what he has until he is alive again. */
	if (cl->ps.stats[STAT_HEALTH] <= 0 || (cl->ps.pm_flags & PMF_LIMBO)
	    || (cl->sess.sessionTeam != TEAM_AXIS && cl->sess.sessionTeam != TEAM_ALLIES))
	{
		return;
	}
	/* Bots choose nothing; Omni-bot knows the stock mine and stock smoke. */
	if (ent->r.svFlags & SVF_BOT)
	{
		cl->ps.stats[STAT_VG_KINDS] = 0;
		return;
	}

	trip = vg_FunTripmine_Offer(ent, &left);
	if (!COM_BitCheck(cl->ps.weapons, WP_LANDMINE))
	{
		s_kd.given[num] = qfalse;
		if (trip)
		{
			/* He has trip mines but no landmines: a game mode took those
			 * away, or an admin did. He gets the weapon, with the trip mine
			 * as its only kind. */
			AddWeaponToPlayer(cl, WP_LANDMINE, 0, 1, qfalse);
			s_kd.given[num] = qtrue;
		}
	}
	else if (s_kd.given[num] && !trip)
	{
		COM_BitClear(cl->ps.weapons, WP_LANDMINE);
		cl->ps.ammoclip[GetWeaponTableData(WP_LANDMINE)->clipIndex] = 0;
		s_kd.given[num]                                             = qfalse;
		if (cl->ps.weapon == WP_LANDMINE)
		{
			cl->ps.weapon = 0;
			G_AddEvent(ent, EV_WEAPONSWITCHED, 0);
		}
	}

	if (COM_BitCheck(cl->ps.weapons, WP_LANDMINE))
	{
		if (!s_kd.given[num])
		{
			mines |= 1 << VG_KD_MINE_STOCK;
			mines |= vg_KD_Has(s_kd.mineClasses[VG_KD_MINE_BOUNCE], cl) ? 1 << VG_KD_MINE_BOUNCE : 0;
			mines |= vg_KD_Has(s_kd.mineClasses[VG_KD_MINE_GAS], cl) ? 1 << VG_KD_MINE_GAS : 0;
		}
		mines |= trip ? 1 << VG_KD_MINE_TRIP : 0;
	}
	if (COM_BitCheck(cl->ps.weapons, WP_SMOKE_BOMB))
	{
		smoke |= 1 << VG_KD_SMOKE_STOCK;
		smoke |= vg_KD_Has(s_kd.gasnadeClasses, cl) ? 1 << VG_KD_SMOKE_GAS : 0;
	}

	/* Not in the middle of a throw: pmove has begun it for the old kind. */
	wishMine  = s_kd.wish[num][VG_KS_MINE];
	wishSmoke = s_kd.wish[num][VG_KS_SMOKE];
	if (cl->ps.weaponDelay > 0)
	{
		wishMine  = cl->ps.weapon == WP_LANDMINE ? vg_KD_Get(cl->ps.stats[STAT_VG_KINDS], VG_KS_MINE) : wishMine;
		wishSmoke = cl->ps.weapon == WP_SMOKE_BOMB ? vg_KD_Get(cl->ps.stats[STAT_VG_KINDS], VG_KS_SMOKE) : wishSmoke;
	}
	cl->ps.stats[STAT_VG_KINDS] = vg_KD_Pack(mines, wishMine, smoke, wishSmoke, left);
}

qboolean vg_FunKinds_ClientCommand(gentity_t *ent, const char *cmd)
{
	char arg[8];
	int  slot, kind;

	if (Q_stricmp(cmd, "vgkind"))
	{
		return qfalse;
	}
	trap_Argv(1, arg, sizeof(arg));
	slot = Q_atoi(arg);
	trap_Argv(2, arg, sizeof(arg));
	kind = Q_atoi(arg);
	/* Only a wish: ClientThink takes it as far as it is allowed, and keeps
	 * it for the next life. */
	if (slot >= 0 && slot < VG_KS_COUNT && kind >= 0 && kind < 4)
	{
		s_kd.wish[ent - g_entities][slot] = kind;
	}
	return qtrue;
}

void vg_FunKinds_ClientBegin(int num)
{
	Com_Memset(s_kd.wish[num], 0, sizeof(s_kd.wish[num]));
	s_kd.given[num] = qfalse;
}

/* ------------------------------------------------------------------ */
/* Gas                                                                */
/* ------------------------------------------------------------------ */

static void vg_GAS_Poison(gentity_t *cloud, const vg_gas_t *g)
{
	gentity_t *owner = cloud->parent;
	int       i;

	/* The thrower left or changed sides: from then on it is only fog. */
	if (!owner || !owner->inuse || !owner->client || owner->client->pers.connected != CON_CONNECTED
	    || (int)owner->client->sess.sessionTeam != cloud->s.teamNum || g->damage <= 0)
	{
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];
		vec3_t    from;
		trace_t   tr;

		if (!e->inuse || !e->client || Distance(e->r.currentOrigin, cloud->r.currentOrigin) > (float)g->radius)
		{
			continue;
		}
		VectorCopy(cloud->r.currentOrigin, from);
		from[2] += 16.0f;   /* it lies on the floor */
		trap_Trace(&tr, from, NULL, NULL, e->r.currentOrigin, cloud->s.number, MASK_SOLID);
		if (tr.fraction < 1.0f)
		{
			continue;
		}
		vg_FunPO_Infect(owner, e, VG_PO_SRC_GAS, g->damage, 1000 + g->linger);
	}
}

static void vg_GAS_Think(gentity_t *ent)
{
	const vg_gas_t *g = &s_kd.cloud[ent->s.number];
	int            lived, r;

	if (!ent->grenadeExplodeTime)
	{
		ent->grenadeExplodeTime   = level.time;   /* moved on in a pause, as for smoke */
		s_kd.tick[ent->s.number] = 0;
		if (g_developer.integer)
		{
			G_Printf("VG_Gas: cloud=%d owner=%d at=(%.0f %.0f %.0f) radius=%d duration=%d damage=%d\n", ent->s.number, ent->s.clientNum,
			         (double)ent->r.currentOrigin[0], (double)ent->r.currentOrigin[1], (double)ent->r.currentOrigin[2],
			         g->radius, g->duration, g->damage);
		}
	}
	lived = level.time - ent->grenadeExplodeTime;
	r     = vg_GAS_Radius(lived, g->radius, g->duration);
	if (!r)
	{
		G_FreeEntity(ent);
		return;
	}
	ent->nextthink     = level.time + FRAMETIME;
	ent->s.effect1Time = vg_GAS_DrawRadius(r);
	/* Twice a second is enough: who was in it stays poisoned for a second
	 * at least, and the poison has its own clock. */
	if (r > 0 && lived >= s_kd.tick[ent->s.number])
	{
		s_kd.tick[ent->s.number] = lived + 500;
		vg_GAS_Poison(ent, g);
	}
}

/* ------------------------------------------------------------------ */
/* Mines and grenades on their way                                    */
/* ------------------------------------------------------------------ */

gentity_t *vg_FunKinds_Thrown(gentity_t *ent, gentity_t *m)
{
	int stat, kind;

	if (!m || !ent->client)
	{
		return m;
	}
	stat = ent->client->ps.stats[STAT_VG_KINDS];
	if (m->s.weapon == WP_LANDMINE)
	{
		m->s.dmgFlags = vg_KD_Get(stat, VG_KS_MINE);
	}
	else if (m->s.weapon == WP_SMOKE_BOMB)
	{
		kind          = vg_KD_Get(stat, VG_KS_SMOKE);
		m->s.dmgFlags = kind;
		if (kind == VG_KD_SMOKE_GAS)
		{
			m->think                  = vg_GAS_Think;
			m->methodOfDeath          = MOD_VG_GAS;
			s_kd.cloud[m->s.number]   = s_kd.gasNade;
		}
	}
	if (g_developer.integer && m->s.dmgFlags)
	{
		G_Printf("VG_Kinds: client=%d throws weapon=%d kind=%d ent=%d\n", ent->s.number, m->s.weapon, m->s.dmgFlags, m->s.number);
	}
	return m;
}

qboolean vg_FunKinds_MayArm(gentity_t *mine, gentity_t *ent)
{
	int kind = mine->s.dmgFlags, max, i, n = 0;

	if (kind <= 0 || kind > 3 || !vg_Fun_IsActive() || (max = s_kd.mineMax[kind]) <= 0)
	{
		return qtrue;
	}
	/* The one who arms it owns it from then on (s.otherEntityNum). */
	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *e = &g_entities[i];

		if (e->inuse && e->s.eType == ET_MISSILE && e->methodOfDeath == MOD_LANDMINE && e->s.effect1Time == 1
		    && e->s.dmgFlags == kind && e->s.otherEntityNum == ent->s.number)
		{
			n++;
		}
	}
	if (n < max)
	{
		return qtrue;
	}
	trap_SendServerCommand(ent - g_entities, va("cp \"%s\" 1", vg_Tr("You already have %d mines of this kind (the limit).", max)));
	return qfalse;
}

static qboolean vg_KD_IsMine(const gentity_t *ent, int kind)
{
	return (ent->s.weapon == WP_LANDMINE && ent->methodOfDeath == MOD_LANDMINE && ent->s.dmgFlags == kind && vg_Fun_IsActive()) ? qtrue : qfalse;
}

qboolean vg_FunKinds_Explode(gentity_t *ent)
{
	mapEntityData_t *mEnt;
	gentity_t       *gas;
	int             i;

	if (ent->s.eType != ET_MISSILE || !vg_KD_IsMine(ent, VG_KD_MINE_GAS))
	{
		return qfalse;
	}
	for (i = 0; i < 2; i++)
	{
		if ((mEnt = G_FindMapEntityData(&mapEntityData[i], ent - g_entities)) != NULL)
		{
			G_FreeMapEntityData(&mapEntityData[i], mEnt);
		}
	}

	gas                      = G_Spawn();
	gas->classname           = "vg_gascloud";
	gas->s.eType             = ET_MISSILE;
	gas->s.weapon            = WP_SMOKE_BOMB;
	gas->s.dmgFlags          = VG_KD_SMOKE_GAS;
	gas->methodOfDeath       = MOD_VG_GAS;
	gas->splashMethodOfDeath = MOD_VG_GAS;
	gas->parent              = ent->parent;
	gas->s.clientNum         = ent->s.clientNum;
	gas->s.teamNum           = ent->s.teamNum;
	gas->r.ownerNum          = ENTITYNUM_NONE;
	gas->r.svFlags           = SVF_BROADCAST;
	gas->s.time              = level.time;
	/* It lies on the floor like a thrown one that came to rest, and falls
	 * with a lift or a wreck that goes away under it. */
	gas->s.eFlags            = EF_BOUNCE_HALF | EF_BOUNCE;
	gas->clipmask            = MASK_SOLID;
	G_SetOrigin(gas, ent->r.currentOrigin);
	gas->s.groundEntityNum   = ENTITYNUM_WORLD;
	/* The first think is a moment away on purpose: cgame has to see the
	 * entity once without smoke to start its puffs afresh. */
	gas->think               = vg_GAS_Think;
	gas->nextthink           = level.time + 2 * FRAMETIME;
	trap_LinkEntity(gas);
	s_kd.cloud[gas->s.number] = s_kd.gasMine;

	G_FreeEntity(ent);
	return qtrue;
}

qboolean vg_FunKinds_Jumps(const gentity_t *mine)
{
	return (s_kd.jumpHeight > 0 && vg_KD_IsMine(mine, VG_KD_MINE_BOUNCE)) ? qtrue : qfalse;
}

void vg_FunKinds_Jump(gentity_t *mine)
{
	vec3_t  end;
	trace_t tr;
	float   height, gravity = (float)DEFAULT_GRAVITY;   /* what TR_GRAVITY falls with */

	VectorCopy(mine->r.currentOrigin, end);
	end[2] += (float)s_kd.jumpHeight + 4.0f;
	trap_Trace(&tr, mine->r.currentOrigin, NULL, NULL, end, mine->s.number, MASK_SOLID);
	height = tr.startsolid ? 0.0f : tr.endpos[2] - mine->r.currentOrigin[2] - 4.0f;   /* a low ceiling */

	mine->think = G_ExplodeMissile;
	if (height < 8.0f)
	{
		mine->nextthink = level.time;
		return;
	}
	VectorCopy(mine->r.currentOrigin, mine->s.pos.trBase);
	VectorSet(mine->s.pos.trDelta, 0.0f, 0.0f, vg_KD_JumpSpeed(height, gravity));
	mine->s.pos.trType      = TR_GRAVITY;
	mine->s.pos.trTime      = level.time;
	mine->s.groundEntityNum = ENTITYNUM_NONE;
	mine->clipmask          = MASK_SOLID;    /* not on the soldier above it */
	mine->nextthink         = level.time + vg_KD_JumpTime(height, gravity);
	trap_LinkEntity(mine);
	if (g_developer.integer)
	{
		G_Printf("VG_Kinds: mine=%d jumps %.0f in %d ms\n", mine->s.number, (double)height, mine->nextthink - level.time);
	}
}

gentity_t *vg_FunKinds_BlastBegin(gentity_t *ent)
{
	gentity_t *outer = s_kd.blast;

	s_kd.blast = vg_KD_IsMine(ent, VG_KD_MINE_BOUNCE) ? ent : NULL;
	return outer;
}

void vg_FunKinds_BlastEnd(gentity_t *outer)
{
	s_kd.blast = outer;
}

qboolean vg_FunKinds_Blast(int *damage, float *radius)
{
	if (!s_kd.blast)
	{
		return qfalse;
	}
	*damage = s_kd.jumpDamage;
	*radius = (float)s_kd.jumpRadius;
	return qtrue;
}
