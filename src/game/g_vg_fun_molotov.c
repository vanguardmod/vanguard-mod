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
 * g_vg_fun_molotov.c - the Molotov cocktail (vg_fun_molotov): a bottle that
 * breaks on the first thing it hits and burns on the floor below for a
 * while. Settings and supply: g_vg_fun_arsenal.c, flames: cg_vg_fire.c.
 *
 * One entity is first the bottle and then the fire: ET_MISSILE with
 * s.weapon WP_VG_MOLOTOV. As a fire it lies still and has s.effect1Time =
 * radius and s.time = when it broke out, which is all cgame needs.
 *
 * Only players burn. Objectives, vehicles and breakables have stock rules
 * for each weapon, and this one has no place in them.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"   /* vg_Mode_SameTeamCombat: free-for-all modes */
#include "bg_vg_arsenal.h"
#include "g_vg_fun_arsenal.h"

/* g_weapon.c, not exported through g_local.h. */
gentity_t *weapon_grenadelauncher_fire(gentity_t *ent);

/* weapon_grenadelauncher_fire throws what is no hand grenade at under half
 * a hand grenade's speed; a bottle flies almost as far as one. */
#define VG_MT_THROW   1.9f

/* The floor is looked for this far below the point where it broke. */
#define VG_MT_DROP    512.0f

gentity_t *vg_FunMolotov_Fire(gentity_t *ent)
{
	gentity_t *m = weapon_grenadelauncher_fire(ent);

	if (m)
	{
		VectorScale(m->s.pos.trDelta, VG_MT_THROW, m->s.pos.trDelta);
		SnapVector(m->s.pos.trDelta);   /* save net bandwidth, as fire_missile */
	}
	vg_FunMolotov_Used(ent->client);
	return m;
}

/** Who gets the kill: the thrower, while he is here and in the same team. */
static gentity_t *vg_MT_Attacker(gentity_t *fire)
{
	gentity_t *o = fire->parent;

	return (o && o->inuse && o->client && o->client->pers.connected == CON_CONNECTED
	        && (int)o->client->sess.sessionTeam == fire->s.teamNum) ? o : &g_entities[ENTITYNUM_WORLD];
}

static void vg_MT_Burn(gentity_t *fire)
{
	gentity_t *attacker = vg_MT_Attacker(fire);
	int       perSecond, radius, duration, i;

	vg_FunMolotov_Settings(&perSecond, &radius, &duration);
	if (perSecond <= 0)
	{
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];
		trace_t   tr;
		vec3_t    from, d;

		if (!e->inuse || !e->client || e->health <= 0 || e->client->ps.pm_type != PM_NORMAL
		    || (e->client->sess.sessionTeam != TEAM_AXIS && e->client->sess.sessionTeam != TEAM_ALLIES))
		{
			continue;
		}
		VectorSubtract(e->r.currentOrigin, fire->r.currentOrigin, d);
		if (!vg_MT_Reaches(d[0], d[1], d[2], (float)fire->s.effect1Time))
		{
			continue;
		}
		/* The rules of the flamethrower (G_BurnTarget): no fire under
		 * water, none behind the spawn shield, none on team mates without
		 * friendly fire. The thrower himself does burn. */
		if (e->waterlevel >= 3 || e->client->ps.powerups[PW_INVULNERABLE] >= level.time
		    || (!g_friendlyFire.integer && attacker->client && e != attacker && vg_Mode_SameTeamCombat(e, attacker)))
		{
			continue;
		}
		VectorCopy(fire->r.currentOrigin, from);
		from[2] += 16.0f;
		trap_Trace(&tr, from, NULL, NULL, e->r.currentOrigin, fire->s.number, MASK_SOLID);
		if (tr.fraction < 1.0f)
		{
			continue;   /* a wall in between */
		}

		/* The flames on him: only to be seen. The flamethrower's own burning
		 * (G_WorldEffects) would hurt him again and name a flamethrower. */
		if (e->s.onFireEnd < level.time)
		{
			e->s.onFireStart = level.time;
		}
		if (e->s.onFireEnd <= level.time || e->s.onFireEnd == e->vgFireShown)
		{
			e->s.onFireEnd = level.time + FIRE_FLASH_TIME;
			e->vgFireShown = e->s.onFireEnd;
		}
		e->client->ps.onFireStart = level.time;

		G_Damage(e, fire, attacker, NULL, NULL, vg_MT_Tick(perSecond), DAMAGE_NO_KNOCKBACK, MOD_VG_MOLOTOV);
		if (g_developer.integer)
		{
			G_Printf("VG_Molotov: burn fire=%d victim=%d damage=%d health=%d\n", fire->s.number, i, vg_MT_Tick(perSecond), e->health);
		}
	}
}

void vg_FunMolotov_Think(gentity_t *ent)
{
	int damage, radius, duration;

	if (!ent->s.effect1Time || !vg_Fun_IsActive())
	{
		G_FreeEntity(ent);   /* a bottle that never came down */
		return;
	}
	vg_FunMolotov_Settings(&damage, &radius, &duration);
	if (level.time - ent->s.time >= duration || (trap_PointContents(ent->r.currentOrigin, ent->s.number) & MASK_WATER))
	{
		G_FreeEntity(ent);
		return;
	}
	ent->nextthink = level.time + VG_MT_TICK_MS;
	vg_MT_Burn(ent);
}

void vg_FunMolotov_Impact(gentity_t *ent, trace_t *trace)
{
	vec3_t  start, end;
	trace_t tr;
	int     damage, radius, duration;

	if (ent->s.effect1Time)
	{
		return;   /* it burns already; the floor under it is no news */
	}
	vg_FunMolotov_Settings(&damage, &radius, &duration);

	/* From a wall, a ceiling or a player down to the floor. */
	VectorMA(trace->endpos, 4.0f, trace->plane.normal, start);
	VectorCopy(start, end);
	end[2] -= VG_MT_DROP;
	trap_Trace(&tr, start, NULL, NULL, end, ent->s.number, MASK_SOLID);
	if (tr.startsolid)
	{
		VectorCopy(trace->endpos, tr.endpos);
	}
	else if (tr.fraction == 1.0f)
	{
		G_FreeEntity(ent);   /* nothing down there to burn on */
		return;
	}
	tr.endpos[2] += 1.0f;
	if (trap_PointContents(tr.endpos, ent->s.number) & MASK_WATER)
	{
		G_FreeEntity(ent);
		return;
	}
	G_SetOrigin(ent, tr.endpos);
	ent->s.pos.trType      = TR_STATIONARY;
	ent->s.groundEntityNum = tr.entityNum;
	ent->clipmask          = MASK_SOLID;   /* players walk through */
	ent->s.effect1Time     = radius;
	ent->s.time            = level.time;
	ent->think             = vg_FunMolotov_Think;
	ent->nextthink         = level.time + FRAMETIME;
	trap_LinkEntity(ent);
	if (g_developer.integer)
	{
		G_Printf("VG_Molotov: fire=%d owner=%d at=(%.0f %.0f %.0f) radius=%d duration=%d\n", ent->s.number, ent->s.clientNum,
		         (double)tr.endpos[0], (double)tr.endpos[1], (double)tr.endpos[2], radius, duration);
	}
}
