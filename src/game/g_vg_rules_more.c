/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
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
 * g_vg_rules_more.c - second part of the small play rules (bg_vg_rules.h):
 * those that watch the players frame by frame or need a memory of their
 * own. g_vg_rules.c reads the values; in cup mode every one of them is
 * stock and nothing here does anything.
 *
 * Clean-room note: the ideas come from the public manuals of other ET
 * mods. No foreign code was used.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "g_vg_rules.h"
#include "bg_vg_i18n.h"

/* g_weapon.c, not exported through g_local.h. */
void artillerySpotterThink(gentity_t *ent);
void weapon_checkAirStrikeThink(gentity_t *ent);
void weapon_callAirStrike(gentity_t *ent);
void ReviveEntity(gentity_t *ent, gentity_t *traceEnt);

/* How far a helper reaches, and how far off the middle he may look. */
#define VG_RV_REACH      72.0f
#define VG_RV_LOOK       0.6f

/* Bombs of an airstrike fall up to 75 units beside their line, shells of an
 * artillery strike up to 250 beside the target; both hurt some 300 further. */
#define VG_AW_LINE      400.0f
#define VG_AW_SPOT      550.0f

/** Per player, cleared when somebody else takes the slot or the map ends. */
typedef struct
{
	int enterTime;
	int tankFree;                  /* level.time he may man a tank gun again */
	int reviveTarget;              /* slot + 1 of whom he helps up           */
	int reviveTime;                /* ms he has worked on it                 */
	int reviveTold;                /* last percent shown                     */
	int bombTold;                  /* last warning                           */
	int ammoFor, ammoClip, ammoReserve;   /* what cgame shows, slot + 1      */
} vg_rulePlayer2_t;

static struct
{
	vg_rulePlayer2_t pl[MAX_CLIENTS];
	int nextPacks, nextBombs, nextAmmo, nextSpawn;
	int spawnBase[2], spawnSet[2];   /* the map's respawn time and ours, 0 = untouched */
	int spawnPlayers, spawnSince;
} s_rm;

static vg_rulePlayer2_t *vg_RM_Player(const gentity_t *ent)
{
	vg_rulePlayer2_t *p = &s_rm.pl[ent - g_entities];

	if (p->enterTime != ent->client->pers.enterTime)
	{
		Com_Memset(p, 0, sizeof(*p));
		p->enterTime = ent->client->pers.enterTime;
	}
	return p;
}

/** Is it time again? A smaller level.time means a new map has started. */
static qboolean vg_RM_Due(int *next, int every)
{
	if (level.time < *next && *next - level.time <= every)
	{
		return qfalse;
	}
	*next = level.time + every;
	return qtrue;
}

static qboolean vg_RM_Plays(const gentity_t *ent)
{
	return (ent->inuse && ent->client && ent->client->pers.connected == CON_CONNECTED
	        && (ent->client->sess.sessionTeam == TEAM_AXIS || ent->client->sess.sessionTeam == TEAM_ALLIES)) ? qtrue : qfalse;
}

static qboolean vg_RM_Alive(const gentity_t *ent)
{
	return (vg_RM_Plays(ent) && ent->health > 0 && !(ent->client->ps.pm_flags & PMF_LIMBO)) ? qtrue : qfalse;
}

void vg_RulesMore_Init(void)
{
	Com_Memset(&s_rm, 0, sizeof(s_rm));
}

/* ------------------------------------------------------------------ */
/* Kills, health, tank, voice                                          */
/* ------------------------------------------------------------------ */

void vg_Rule_Killed(gentity_t *self, gentity_t *attacker, int mod, qboolean hadNade)
{
	int gain = vg_Rule(VG_RL_KILL_HEALTH);

	if (!self || !self->client || mod == MOD_SWITCHTEAM || mod == MOD_SWAP_PLACES)
	{
		return;
	}
	if (gain > 0 && attacker && attacker->client && attacker != self && attacker->health > 0 && !vg_Mode_SameTeamCombat(self, attacker))
	{
		int max = attacker->client->ps.stats[STAT_MAX_HEALTH];

		/* Up to full health; who has more (a health pack at spawn, a
		 * mode) keeps it. */
		if (attacker->health < max)
		{
			attacker->health                        = MIN(attacker->health + gain, max);
			attacker->client->ps.stats[STAT_HEALTH] = attacker->health;
		}
	}
	/* Not for /kill: that would be a free grenade every few seconds. */
	if (!hadNade && attacker != self && mod != MOD_SUICIDE && vg_Rule(VG_RL_DEATHNADE) > rand() % 100)
	{
		vec3_t dir, at;

		dir[0] = crandom() * 60.0f;
		dir[1] = crandom() * 60.0f;
		dir[2] = 80.0f + random() * 60.0f;
		VectorCopy(self->r.currentOrigin, at);
		at[2] += 20.0f;
		fire_missile(self, at, dir, self->client->sess.sessionTeam == TEAM_AXIS ? WP_GRENADE_LAUNCHER : WP_GRENADE_PINEAPPLE);
		if (g_developer.integer)
		{
			G_Printf("VG_Rules: client %d drops a live grenade\n", (int)(self - g_entities));
		}
	}
}

int vg_Rule_MaxHealth(const gclient_t *client, int stock)
{
	static const int rule[NUM_PLAYER_CLASSES] =
	{
		VG_RL_HEALTH_SOLDIER, VG_RL_HEALTH_MEDIC, VG_RL_HEALTH_ENGINEER, VG_RL_HEALTH_FIELDOPS, VG_RL_HEALTH_COVERTOPS
	};
	int cls = client->sess.playerType;

	if (cls < 0 || cls >= NUM_PLAYER_CLASSES || vg_Rule(rule[cls]) <= 0)
	{
		return stock;
	}
	return vg_Rule(rule[cls]);
}

void vg_Rule_LeftTank(gentity_t *ent)
{
	if (ent->client)
	{
		vg_RM_Player(ent)->tankFree = vg_Rule(VG_RL_TANK_WAIT) > 0 ? level.time + vg_Rule(VG_RL_TANK_WAIT) * 1000 : 0;
	}
}

qboolean vg_Rule_TankOk(gentity_t *ent)
{
	int left = vg_RM_Player(ent)->tankFree - level.time;

	if (vg_Rule(VG_RL_TANK_WAIT) <= 0 || left <= 0)
	{
		return qtrue;
	}
	trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", vg_Tr("You can man the tank gun again in %d s", (left + 999) / 1000)));
	return qfalse;
}

qboolean vg_Rule_VoiceReaches(gentity_t *ent, gentity_t *other, const char *id)
{
	if (vg_Rule(VG_RL_DISGUISE_VOICE) && ent->client && ent->client->ps.powerups[PW_OPS_DISGUISED]
	    && (!Q_stricmp(id, "Medic") || !Q_stricmp(id, "NeedAmmo")))
	{
		/* He hears himself, so he knows it went out. */
		return (other == ent || (vg_RM_Plays(other) && !OnSameTeam(ent, other))) ? qtrue : qfalse;
	}
	return OnSameTeam(ent, other);
}

/* ------------------------------------------------------------------ */
/* Everybody can help a wounded team mate up                           */
/* ------------------------------------------------------------------ */

static gentity_t *vg_RM_Wounded(gentity_t *ent)
{
	vec3_t eye, fwd, dir;
	int    i;

	VectorCopy(ent->client->ps.origin, eye);
	eye[2] += ent->client->ps.viewheight;
	AngleVectors(ent->client->ps.viewangles, fwd, NULL, NULL);
	for (i = 0; i < level.numConnectedClients; i++)
	{
		gentity_t *w = &g_entities[level.sortedClients[i]];
		trace_t   tr;

		if (w == ent || !vg_RM_Plays(w) || w->client->ps.pm_type != PM_DEAD || w->health > 0 || (w->client->ps.pm_flags & PMF_LIMBO)
		    || !OnSameTeam(ent, w))
		{
			continue;
		}
		VectorSubtract(w->client->ps.origin, eye, dir);
		dir[2] -= 8.0f;   /* the body lies on the floor */
		if (VectorNormalize(dir) > VG_RV_REACH + 24.0f || DotProduct(dir, fwd) < VG_RV_LOOK)
		{
			continue;
		}
		trap_Trace(&tr, eye, NULL, NULL, w->client->ps.origin, ent->s.number, MASK_SOLID);
		if (tr.fraction < 1.0f)
		{
			continue;
		}
		return w;
	}
	return NULL;
}

/**
 * @brief vg_fun_revive_all: hold the activate key next to a wounded team
 *        mate. No XP for it: that stays the medics' own.
 */
static void vg_RM_Revive(gentity_t *ent, vg_rulePlayer2_t *p, int msec)
{
	int       need = vg_Rule(VG_RL_REVIVE_ALL) * 1000, percent;
	gentity_t *w;

	if (need <= 0 || !(ent->client->buttons & BUTTON_ACTIVATE) || !vg_RM_Alive(ent) || !(w = vg_RM_Wounded(ent))
	    || vg_Mode_ReviveRule(ent, w) != VG_MODE_REVIVE_STOCK)
	{
		p->reviveTarget = 0;
		p->reviveTime   = 0;
		return;
	}
	if (p->reviveTarget != (int)(w - g_entities) + 1)
	{
		p->reviveTarget = (int)(w - g_entities) + 1;
		p->reviveTime   = 0;
		p->reviveTold   = -1;
	}
	p->reviveTime += msec;
	if (p->reviveTime < need)
	{
		percent = p->reviveTime * 10 / need * 10;
		if (percent != p->reviveTold)
		{
			p->reviveTold = percent;
			trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", vg_Tr("Helping %s^7 up: %d percent", w->client->pers.netname, percent)));
		}
		return;
	}
	p->reviveTarget = 0;
	p->reviveTime   = 0;
	ReviveEntity(ent, w);
	/* ReviveEntity gives what a syringe gives; this is first aid. */
	w->health                        = MAX(1, w->client->ps.stats[STAT_MAX_HEALTH] * vg_Rule(VG_RL_REVIVE_ALL_HEALTH) / 100);
	w->client->ps.stats[STAT_HEALTH] = w->health;
	trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", vg_Tr("You helped %s^7 up", w->client->pers.netname)));
	G_LogPrintf("VG_Rules: %d helped %d up\n", (int)(ent - g_entities), (int)(w - g_entities));
	vg_Rule_ReviveNotice(ent, w);
}

/* ------------------------------------------------------------------ */
/* Packs thrown at a cabinet fill it                                    */
/* ------------------------------------------------------------------ */

static void vg_RM_Cabinet(gentity_t *cab, int percent)
{
	int       list[MAX_GENTITIES], n, i;
	gentity_t *e;
	qboolean  health = cab->s.eType == ET_HEALER ? qtrue : qfalse;

	/* health = what is in it now, count = what fits, -9999 = never empty */
	if (!cab->target_ent || cab->health == -9999 || cab->count <= 0 || cab->health >= cab->count)
	{
		return;
	}
	n = trap_EntitiesInBox(cab->r.absmin, cab->r.absmax, list, MAX_GENTITIES);
	for (i = 0; i < n && cab->health < cab->count; i++)
	{
		e = &g_entities[list[i]];
		if (!e->inuse || e->s.eType != ET_ITEM || !e->item || !e->parent || !e->parent->client || !(e->flags & FL_DROPPED_ITEM)
		    || (health ? e->item->giType != IT_HEALTH : e->item->giWeapon != WP_AMMO))
		{
			continue;
		}
		cab->health += MAX(1, cab->count * percent / 100);
		if (cab->health > cab->count)
		{
			cab->health = cab->count;
		}
		G_AddEvent(cab->target_ent, EV_GENERAL_SOUND, G_SoundIndex(health ? "sound/misc/health_pickup.wav" : "sound/misc/am_pkup.wav"));
		if (g_developer.integer)
		{
			G_Printf("VG_Rules: pack of %d into cabinet %d: %d of %d\n", (int)(e->parent - g_entities), (int)(cab - g_entities), cab->health, cab->count);
		}
		G_FreeEntity(e);
	}
}

/* ------------------------------------------------------------------ */
/* Own bombs                                                           */
/* ------------------------------------------------------------------ */

/** @brief Is this entity a strike that still comes down, and is he in it? */
static qboolean vg_RM_InStrike(const gentity_t *s, const gentity_t *p)
{
	const vec_t *at = p->r.currentOrigin;

	if (s->think == artillerySpotterThink)
	{
		return vg_RL_NearLine(at[0], at[1], s->s.pos.trBase[0], s->s.pos.trBase[1], 0.0f, 0.0f, VG_AW_SPOT) ? qtrue : qfalse;
	}
	if (s->s.eType == ET_AIRSTRIKE_PLANE)
	{
		/* trDelta is the whole line of bombs (weapon_callAirStrike). */
		return (s->active && s->count > 0
		        && vg_RL_NearLine(at[0], at[1], s->s.pos.trBase[0], s->s.pos.trBase[1], s->s.pos.trDelta[0], s->s.pos.trDelta[1], VG_AW_LINE)) ? qtrue : qfalse;
	}
	/* The canister on the ground, before the line is known. */
	return (s->s.eType == ET_MISSILE && s->s.weapon == WP_SMOKE_MARKER && (s->think == weapon_checkAirStrikeThink || s->think == weapon_callAirStrike)
	        && s->s.groundEntityNum != ENTITYNUM_NONE
	        && vg_RL_NearLine(at[0], at[1], s->r.currentOrigin[0], s->r.currentOrigin[1], 0.0f, 0.0f, VG_AW_LINE)) ? qtrue : qfalse;
}

static void vg_RM_Bombs(void)
{
	int i, k;

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *s = &g_entities[i];

		if (!s->inuse || (s->think != artillerySpotterThink && s->s.eType != ET_AIRSTRIKE_PLANE
		                  && !(s->s.eType == ET_MISSILE && s->s.weapon == WP_SMOKE_MARKER)))
		{
			continue;
		}
		for (k = 0; k < level.numConnectedClients; k++)
		{
			gentity_t        *ent = &g_entities[level.sortedClients[k]];
			vg_rulePlayer2_t *p;

			if (!vg_RM_Alive(ent) || (ent->r.svFlags & SVF_BOT) || (int)ent->client->sess.sessionTeam != s->s.teamNum || !vg_RM_InStrike(s, ent))
			{
				continue;
			}
			p = vg_RM_Player(ent);
			if (p->bombTold && level.time - p->bombTold >= 0 && level.time - p->bombTold < 1500)
			{
				continue;
			}
			p->bombTold = level.time;
			trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", vg_Tr("^1Get out!^7 Your own team's bombs come down here")));
		}
	}
}

/* ------------------------------------------------------------------ */
/* Field ops: ammo of the team mate he aims at                          */
/* ------------------------------------------------------------------ */

static void vg_RM_AmmoView(gentity_t *ent, vg_rulePlayer2_t *p)
{
	int       on = 0, clip = 0, reserve = 0, w;
	gentity_t *t;

	if (vg_Rule(VG_RL_AMMO_VIEW) && ent->client->sess.playerType == PC_FIELDOPS && vg_RM_Alive(ent)
	    && ent->client->ps.identifyClient < MAX_CLIENTS)
	{
		t = &g_entities[ent->client->ps.identifyClient];
		if (t != ent && vg_RM_Alive(t) && OnSameTeam(ent, t))
		{
			w = t->client->ps.weapon;
			/* With a knife or a tool in the hand: his main weapon. */
			if (!IS_VALID_WEAPON(w) || !GetWeaponTableData(w)->useClip)
			{
				w = t->client->sess.playerWeapon;
			}
			if (IS_VALID_WEAPON(w) && w != WP_NONE && GetWeaponTableData(w)->useClip && COM_BitCheck(t->client->ps.weapons, w))
			{
				on      = (int)(t - g_entities) + 1;
				clip    = t->client->ps.ammoclip[GetWeaponTableData(w)->clipIndex];
				reserve = t->client->ps.ammo[GetWeaponTableData(w)->ammoIndex];
			}
		}
	}
	if (on == p->ammoFor && (!on || (clip == p->ammoClip && reserve == p->ammoReserve)))
	{
		return;
	}
	p->ammoFor     = on;
	p->ammoClip    = clip;
	p->ammoReserve = reserve;
	trap_SendServerCommand(ent - g_entities, va("vgam %d %d %d", on - 1, clip, reserve));
}

/* ------------------------------------------------------------------ */
/* Respawn time by number of players                                    */
/* ------------------------------------------------------------------ */

static const char *s_rmLimbo[2] = { "g_redlimbotime", "g_bluelimbotime" };

void vg_Rule_SpawnTimeRestore(void)
{
	int t;

	for (t = 0; t < 2; t++)
	{
		/* Only while it is still ours: a map script or an admin may have
		 * set a new time since. */
		if (s_rm.spawnSet[t] && trap_Cvar_VariableIntegerValue(s_rmLimbo[t]) == s_rm.spawnSet[t])
		{
			trap_Cvar_Set(s_rmLimbo[t], va("%d", s_rm.spawnBase[t]));
		}
		s_rm.spawnSet[t] = 0;
	}
}

static void vg_RM_SpawnTime(void)
{
	int i, t, n = 0;

	if (vg_Rule(VG_RL_SPAWNTIME_PLAYERS) <= 0 || g_gametype.integer == GT_WOLF_LMS)
	{
		if (s_rm.spawnSet[0] || s_rm.spawnSet[1])
		{
			vg_Rule_SpawnTimeRestore();
		}
		return;
	}
	for (i = 0; i < level.numConnectedClients; i++)
	{
		n += vg_RM_Plays(&g_entities[level.sortedClients[i]]) ? 1 : 0;
	}
	/* The wave moves when its length changes: not for somebody who only
	 * drops in for a moment. */
	if (n != s_rm.spawnPlayers)
	{
		s_rm.spawnPlayers = n;
		s_rm.spawnSince   = level.time;
	}
	if (level.time - s_rm.spawnSince < 5000)
	{
		return;
	}
	for (t = 0; t < 2; t++)
	{
		int now = trap_Cvar_VariableIntegerValue(s_rmLimbo[t]), want;

		if (!s_rm.spawnSet[t] || now != s_rm.spawnSet[t])
		{
			s_rm.spawnBase[t] = now;   /* the map's, also when its script changed it just now */
		}
		want = vg_RL_SpawnTime(s_rm.spawnBase[t], n, vg_Rule(VG_RL_SPAWNTIME_PLAYERS), vg_Rule(VG_RL_SPAWNTIME_MIN));
		if (want != now)
		{
			trap_Cvar_Set(s_rmLimbo[t], va("%d", want));
			G_Printf("VG_Rules: %s %d (map: %d, players: %d)\n", s_rmLimbo[t], want, s_rm.spawnBase[t], n);
		}
		s_rm.spawnSet[t] = want == s_rm.spawnBase[t] ? 0 : want;
	}
}

/* ------------------------------------------------------------------ */

void vg_RulesMore_Frame(void)
{
	int      i;
	qboolean ammo;

	if (level.match_pause != PAUSE_NONE || level.intermissiontime)
	{
		return;
	}
	if (vg_RM_Due(&s_rm.nextSpawn, 1000))
	{
		vg_RM_SpawnTime();
	}
	if (vg_Rule(VG_RL_CABINET_REFILL) > 0 && vg_RM_Due(&s_rm.nextPacks, 100))
	{
		for (i = MAX_CLIENTS; i < level.num_entities; i++)
		{
			if (g_entities[i].inuse && (g_entities[i].s.eType == ET_HEALER || g_entities[i].s.eType == ET_SUPPLIER))
			{
				vg_RM_Cabinet(&g_entities[i], vg_Rule(VG_RL_CABINET_REFILL));
			}
		}
	}
	if (vg_Rule(VG_RL_ARTILLERY_WARN) && vg_RM_Due(&s_rm.nextBombs, 250))
	{
		vg_RM_Bombs();
	}
	ammo = vg_RM_Due(&s_rm.nextAmmo, 250);
	for (i = 0; i < level.numConnectedClients; i++)
	{
		gentity_t        *ent = &g_entities[level.sortedClients[i]];
		vg_rulePlayer2_t *p;

		if (!vg_RM_Plays(ent) || (ent->r.svFlags & SVF_BOT))
		{
			continue;
		}
		p = vg_RM_Player(ent);
		vg_RM_Revive(ent, p, level.frameTime);
		if (ammo)
		{
			vg_RM_AmmoView(ent, p);
		}
	}
}
