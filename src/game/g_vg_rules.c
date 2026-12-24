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
 * g_vg_rules.c - the small play rules in qagame (bg_vg_rules.h).
 *
 * How it is built: the values live in one array that is read from the
 * cvars twice a second. Where a rule is a plain yes / no the game code
 * asks vg_Rule() on the spot; everything longer is a function here, so
 * the stock files only carry short hooks. With vg_fun 0 every value is the
 * stock one (vg_Fun_GetInt), so none of the hooks changes anything.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "g_vg_rules.h"
#include "g_vg_house.h"   /* VanguardMod: house rules of a server */
#include "bg_vg_i18n.h"

#ifdef FEATURE_OMNIBOT
#include "g_etbot_interface.h"
#endif

/** Per player, cleared when somebody else takes the slot or the map ends. */
typedef struct
{
	int enterTime;           /* pers.enterTime of the player this belongs to */
	int kills;               /* /kill used on this map                       */
	qboolean killed;         /* his death was a /kill                        */
	int dropSpawn, drops;    /* objective drops since that spawn             */
	int moved;               /* free team change used: spawns until it is back */
	int mineLook;            /* next look for mines                          */
} vg_rulePlayer_t;

static struct
{
	int value[VG_RL_COUNT];
	int nextRead;
	vg_rulesPm_t pm;
	vg_rulePlayer_t pl[MAX_CLIENTS];
	char timerText[2][512];  /* last dynamite list per team (0 axis, 1 allies) */
	int nextTimer, nextTimerSend;
} s_rl;

static vg_rulePlayer_t *vg_RL_Player(gentity_t *ent)
{
	vg_rulePlayer_t *p = &s_rl.pl[ent - g_entities];

	if (p->enterTime != ent->client->pers.enterTime)
	{
		Com_Memset(p, 0, sizeof(*p));
		p->enterTime = ent->client->pers.enterTime;
	}
	return p;
}

int vg_Rule(int rule)
{
	return s_rl.value[rule];
}

const vg_rulesPm_t *vg_Rules_Pm(void)
{
	return &s_rl.pm;
}

void vg_Rules_RegisterCvars(void)
{
	int i;

	/* Runs at every map start: also forgets last map's players. */
	Com_Memset(&s_rl, 0, sizeof(s_rl));
	vg_RulesMore_Init();
	for (i = 0; i < VG_RL_COUNT; i++)
	{
		vg_Fun_RegisterCvar(vg_RL_Def(i)->cvar, va("%d", vg_RL_Def(i)->def), CVAR_ARCHIVE);
		s_rl.value[i] = vg_RL_Def(i)->def;
	}
	vg_RL_PmDefault(&s_rl.pm);
	bg_vgGunShowsHim = qtrue;
}

void vg_Rules_Refresh(void)
{
	int i;

	/* A smaller level.time means a new map has started. */
	if (level.time < s_rl.nextRead && s_rl.nextRead - level.time <= 500)
	{
		return;
	}
	s_rl.nextRead = level.time + 500;
	for (i = 0; i < VG_RL_COUNT; i++)
	{
		s_rl.value[i] = vg_RL_Clamp(i, vg_Fun_GetInt(vg_RL_Def(i)->cvar, vg_RL_Def(i)->def));
	}
	s_rl.pm.smgRate          = vg_Rule(VG_RL_SMG_RATE);
	s_rl.pm.jumpStamina      = vg_Rule(VG_RL_JUMP_STAMINA);
	s_rl.pm.adrenalineCharge = vg_Rule(VG_RL_ADRENALINE_CHARGE);
	s_rl.pm.smgChoice        = vg_Rule(VG_RL_SMG_CHOICE);
	s_rl.pm.satchelSwitch    = vg_Rule(VG_RL_SATCHEL_SWITCH);
	s_rl.pm.gunShowsHim      = vg_Rule(VG_RL_DISGUISE_MG);
	s_rl.pm.switchSpeed      = vg_Rule(VG_RL_SWITCH_SPEED);
	s_rl.pm.breath           = vg_Rule(VG_RL_BREATH);
	s_rl.pm.grenadeWarn      = vg_Rule(VG_RL_GRENADE_WARN);
	s_rl.pm.woundedNames     = vg_Rule(VG_RL_WOUNDED_NAMES);
	bg_vgGunShowsHim         = s_rl.pm.gunShowsHim ? qtrue : qfalse;
}

void vg_Rules_AppendConfigstring(char *info, int size)
{
	char buf[96];

	(void)size;
	vg_RL_PmPack(&s_rl.pm, buf, sizeof(buf));
	/* Empty while everything is stock, which removes the key. */
	Info_SetValueForKey(info, VG_RL_CS_KEY, buf);
}

/* ------------------------------------------------------------------ */
/* Damage                                                              */
/* ------------------------------------------------------------------ */

int vg_Rule_FriendlyHit(int mod, int dflags)
{
	if ((mod == MOD_LANDMINE && vg_Rule(VG_RL_FF_LANDMINES)) || (mod == MOD_VG_TRIPMINE && vg_Rule(VG_RL_FF_TRIPMINES)))
	{
		return VG_FF_HURT;
	}
	return ((dflags & DAMAGE_RADIUS) && vg_Rule(VG_RL_FF_BOOST)) ? VG_FF_PUSH : VG_FF_STOCK;
}

int vg_Rule_DamageFinal(gentity_t *targ, gentity_t *attacker, int mod, int take)
{
	if (!targ->client || !attacker || !attacker->client || take <= 0)
	{
		return take;
	}
	switch (mod)
	{
	/* deaths the game itself hands out */
	case MOD_SWITCHTEAM:
	case MOD_SUICIDE:
	case MOD_SWAP_PLACES:
	case MOD_TELEFRAG:
		return take;
	default:
		break;
	}
	if (targ == attacker)
	{
		return vg_Rule(VG_RL_SELFDAMAGE) ? take : 0;
	}
	if (!vg_Rule(VG_RL_PLAYERDAMAGE))
	{
		return 0;
	}
	if (targ->health <= 0)
	{
		/* A body on the ground: the stab takes it all. */
		if (vg_Rule(VG_RL_KNIFE_GIB) && (mod == MOD_KNIFE || mod == MOD_KNIFE_KABAR || mod == MOD_BACKSTAB))
		{
			return MAX(take, 200);
		}
		return take;
	}
	if (targ->client->ps.powerups[PW_OPS_DISGUISED])
	{
		take = vg_RL_Percent(take, vg_Rule(GetMODTableData(mod)->isExplosive ? VG_RL_DISGUISE_SPLASH : VG_RL_DISGUISE_DAMAGE));
	}
	return take;
}

qboolean vg_Rule_HitSound(gentity_t *targ, int mod, int hitEventType)
{
	if (hitEventType == HIT_TEAMSHOT && !vg_Rule(VG_RL_HITSOUND_TEAM))
	{
		return qfalse;
	}
	if (targ->health <= 0 && !vg_Rule(VG_RL_HITSOUND_WOUNDED))
	{
		return qfalse;
	}
	return (!GetMODTableData(mod)->isExplosive || vg_Rule(VG_RL_HITSOUND_BLAST)) ? qtrue : qfalse;
}

/* ------------------------------------------------------------------ */
/* Spawn                                                               */
/* ------------------------------------------------------------------ */

void AddWeaponToPlayer(gclient_t *client, weapon_t weapon, int ammo, int ammoclip, qboolean setcurrent);   /* g_client.c */

static qboolean vg_RL_IsSmg(int w)
{
	return (w == WP_MP40 || w == WP_THOMPSON || w == WP_VG_PPSH) ? qtrue : qfalse;
}

/** @brief Take a weapon out of the loadout that was just handed out. */
static void vg_RL_Take(gclient_t *client, weapon_t w)
{
	if (!COM_BitCheck(client->ps.weapons, w))
	{
		return;
	}
	COM_BitClear(client->ps.weapons, w);
	client->ps.ammo[GetWeaponTableData(w)->ammoIndex]     = 0;
	client->ps.ammoclip[GetWeaponTableData(w)->clipIndex] = 0;
	if (client->ps.weapon == w)
	{
		client->ps.weapon = WP_KNIFE;
	}
#ifdef FEATURE_OMNIBOT
	Bot_Event_RemoveWeapon(client->ps.clientNum, Bot_WeaponGameToBot(w));
#endif
}

void vg_Rule_SpawnFix(gclient_t *client)
{
	qboolean axis   = client->sess.sessionTeam == TEAM_AXIS ? qtrue : qfalse;
	weapon_t pistol = axis ? WP_LUGER : WP_COLT;
	weapon_t akimbo = axis ? WP_AKIMBO_LUGER : WP_AKIMBO_COLT;
	qboolean noGun  = qfalse;

	if (client->sess.playerType == PC_MEDIC)
	{
		if (!vg_Rule(VG_RL_MEDIC_AKIMBO) && COM_BitCheck(client->ps.weapons, akimbo))
		{
			vg_RL_Take(client, akimbo);
			client->ps.ammo[GetWeaponTableData(pistol)->ammoIndex] = 0;
			AddWeaponToPlayer(client, pistol, 24, 8, qfalse);
		}
		if (!vg_Rule(VG_RL_MEDIC_ADRENALINE))
		{
			/* Only the bit: it shares the ammo with the revive syringe. */
			COM_BitClear(client->ps.weapons, WP_MEDIC_ADRENALINE);
		}
		noGun = !vg_Rule(VG_RL_MEDIC_SMG);
		if (noGun)
		{
			vg_RL_Take(client, WP_MP40);
			vg_RL_Take(client, WP_THOMPSON);
			vg_RL_Take(client, WP_VG_PPSH);
		}
	}
	else if (client->sess.playerType == PC_SOLDIER)
	{
		if (!vg_Rule(VG_RL_SOLDIER_SMG) && vg_RL_IsSmg(client->sess.playerWeapon) && client->sess.playerWeapon != WP_VG_PPSH)
		{
			noGun = qtrue;
			vg_RL_Take(client, WP_MP40);
			vg_RL_Take(client, WP_THOMPSON);
			if (!(g_entities[client - level.clients].r.svFlags & SVF_BOT))
			{
				trap_SendServerCommand(client - level.clients, va("cp \"%s\"", vg_Tr("Soldiers need a heavy weapon on this server")));
			}
		}
		if ((vg_Rule(VG_RL_SOLDIER_PISTOL) || noGun) && !COM_BitCheck(client->ps.weapons, pistol) && !COM_BitCheck(client->ps.weapons, akimbo))
		{
			AddWeaponToPlayer(client, pistol, 24, 8, qfalse);
		}
	}
	if (noGun && client->ps.weapon == WP_KNIFE)
	{
		client->ps.weapon = COM_BitCheck(client->ps.weapons, akimbo) ? akimbo : pistol;
	}
}

void vg_Rule_SpawnCharge(gentity_t *ent)
{
	vg_rulePlayer_t *p = vg_RL_Player(ent);
	gclient_t       *cl = ent->client;
	int             team, t;

	if (p->moved > 0)
	{
		p->moved--;
	}
	if (!p->killed)
	{
		return;
	}
	p->killed = qfalse;
	if (vg_Rule(VG_RL_KILL_CHARGE) < 0 || (cl->sess.sessionTeam != TEAM_AXIS && cl->sess.sessionTeam != TEAM_ALLIES))
	{
		return;
	}
	team = cl->sess.sessionTeam - 1;
	switch (cl->sess.playerType)
	{
	case PC_MEDIC:
		t = level.medicChargeTime[team];
		break;
	case PC_ENGINEER:
		t = level.engineerChargeTime[team];
		break;
	case PC_FIELDOPS:
		t = level.fieldopsChargeTime[team];
		break;
	case PC_COVERTOPS:
		t = level.covertopsChargeTime[team];
		break;
	default:
		t = level.soldierChargeTime[team];
		break;
	}
	cl->ps.classWeaponTime = vg_RL_ChargeStart(level.time, t, vg_Rule(VG_RL_KILL_CHARGE));
}

/* ------------------------------------------------------------------ */
/* /kill, team change, objective                                       */
/* ------------------------------------------------------------------ */

qboolean vg_Rule_KillAllowed(gentity_t *ent)
{
	int max = vg_Rule(VG_RL_KILL_MAX);

	/* The medics' poison and an admin's !poison: /kill escapes neither. */
	if (!vg_Rule(VG_RL_KILL_POISONED) && ((ent->client->ps.stats[STAT_PS_FLAGS] & STAT_VG_POISONED) || vg_FunFx_Poisoned(ent)))
	{
		trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", vg_Tr("You are poisoned - ^3/kill^7 is disabled.")));
		return qfalse;
	}
	if (max >= 0 && g_gamestate.integer == GS_PLAYING && vg_RL_Player(ent)->kills >= max)
	{
		trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", max ? vg_Tr("You used all your ^3/kill^7 on this map") : vg_Tr("^3/kill^7 is off on this server")));
		return qfalse;
	}
	return qtrue;
}

void vg_Rule_KillDone(gentity_t *ent)
{
	vg_rulePlayer_t *p = vg_RL_Player(ent);

	p->killed = qtrue;
	if (g_gamestate.integer == GS_PLAYING)
	{
		p->kills++;
	}
}

qboolean vg_Rule_FreeTeamChange(gentity_t *ent, int newTeam)
{
	vg_rulePlayer_t *p = vg_RL_Player(ent);

	/* Not with limited lives and not while a mode runs its own rounds:
	 * there a death is part of the rules. */
	if (!vg_Rule(VG_RL_TEAMCHANGE_FREE) || (newTeam != TEAM_AXIS && newTeam != TEAM_ALLIES) || ent->health <= 0
	    || g_gametype.integer == GT_WOLF_LMS || g_maxlives.integer || g_alliedmaxlives.integer || g_axismaxlives.integer
	    || vg_Mode_Selected() || p->moved)
	{
		return qfalse;
	}
	/* What he carries stays where he stood. The change itself spawns him
	 * once; the spawn after that gives the free change back. */
	G_DropItems(ent);
	p->moved = 2;
	return qtrue;
}

qboolean vg_Rule_DropObjective(gentity_t *ent)
{
	vg_rulePlayer_t *p  = vg_RL_Player(ent);
	int             max = vg_Rule(VG_RL_OBJECTIVE_DROPS);

	if (p->dropSpawn != ent->client->pers.lastSpawnTime)
	{
		p->dropSpawn = ent->client->pers.lastSpawnTime;
		p->drops     = 0;
	}
	if (max > 0 && p->drops >= max)
	{
		trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", vg_Tr("You can't drop the objective again in this life")));
		return qfalse;
	}
	p->drops++;
	return qtrue;
}

/* ------------------------------------------------------------------ */
/* Weapons                                                             */
/* ------------------------------------------------------------------ */

qboolean vg_Rule_DisguiseLost(gentity_t *ent, int shot)
{
	int seen = 0;

	/* Looking around costs traces: only when it can matter. */
	if (vg_Rule(VG_RL_DISGUISE_ANY) || (shot == VG_DS_SILENT && vg_Rule(VG_RL_DISGUISE_SEEN)))
	{
		seen = G_PlayerCanBeSeenByOthers(ent);
	}
	return vg_RL_DisguiseLost(shot, seen, vg_Rule(VG_RL_DISGUISE_SEEN), vg_Rule(VG_RL_DISGUISE_LOUD),
	                          vg_Rule(VG_RL_DISGUISE_MG), vg_Rule(VG_RL_DISGUISE_ANY)) ? qtrue : qfalse;
}

void vg_Rule_ShotFired(gentity_t *ent)
{
	if (!vg_Rule(VG_RL_SPAWNSHIELD_FIRE) && ent->client->isSpawnInvulnerability
	    && ent->client->ps.powerups[PW_INVULNERABLE] > level.time)
	{
		ent->client->ps.powerups[PW_INVULNERABLE] = 0;
	}
}

qboolean vg_Rule_AirstrikeIgnores(gentity_t *strike, int blockerNum)
{
	gentity_t *blocker;
	int       need = vg_Rule(VG_RL_AIRSTRIKE_SKILL);

	if (blockerNum < 0 || blockerNum >= MAX_CLIENTS || !strike->parent || !strike->parent->client)
	{
		return qfalse;
	}
	blocker = &g_entities[blockerNum];
	if (!vg_Rule(VG_RL_AIRSTRIKE_TEAMBLOCK) && blocker->client && (int)blocker->client->sess.sessionTeam == strike->s.teamNum)
	{
		return qtrue;
	}
	return (need > 0 && strike->parent->client->sess.skill[SK_SIGNALS] >= need) ? qtrue : qfalse;
}

void vg_Rule_AirstrikeAborted(gentity_t *strike, int blockerNum)
{
	gentity_t *owner = strike->parent;
	gentity_t *blocker;
	int       refund = vg_Rule(VG_RL_AIRSTRIKE_REFUND);

	if (!owner || !owner->client)
	{
		return;
	}
	if (refund > 0 && owner->client->sess.playerType == PC_FIELDOPS && owner->client->sess.sessionTeam != TEAM_SPECTATOR)
	{
		const weaponTable_t *wt  = GetWeaponTableData(WP_SMOKE_MARKER);
		int                 full = level.fieldopsChargeTime[owner->client->sess.sessionTeam - 1];

		/* What the canister cost him, give or take the skill he had. */
		owner->client->ps.classWeaponTime -= (int)(wt->chargeTimeCoeff[BG_IsSkillAvailable(owner->client->sess.skill, wt->skillBased, wt->chargeTimeSkill) ? 1 : 0]
		                                           * (float)full * (float)refund / 100.0f);
	}
	if (blockerNum < 0 || blockerNum >= MAX_CLIENTS || !g_entities[blockerNum].client || blockerNum == owner - g_entities)
	{
		return;
	}
	blocker = &g_entities[blockerNum];
	if (vg_Rule(VG_RL_AIRSTRIKE_NOTICE))
	{
		trap_SendServerCommand(-1, va("cpm \"%s\"", vg_Tr("%s^7 blocked an airstrike of %s", blocker->client->pers.netname, owner->client->pers.netname)));
	}
	if (vg_Rule(VG_RL_AIRSTRIKE_XP) > 0 && g_gamestate.integer == GS_PLAYING && (int)blocker->client->sess.sessionTeam != strike->s.teamNum)
	{
		G_AddSkillPoints(blocker, SK_BATTLE_SENSE, (float)vg_Rule(VG_RL_AIRSTRIKE_XP), "airstrike blocked");
	}
}

void vg_Rule_SmokeHelped(gentity_t *helped)
{
	int i;

	if (vg_Rule(VG_RL_SMOKE_XP) <= 0 || !helped || !helped->client || g_gamestate.integer != GS_PLAYING)
	{
		return;
	}
	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *s = &g_entities[i];

		/* effect1Time is the radius of the cloud (weapon_smokeBombExplode). */
		if (!s->inuse || s->s.eType != ET_MISSILE || s->s.weapon != WP_SMOKE_BOMB || s->s.dmgFlags || s->s.effect1Time < 16 || !s->parent || !s->parent->client
		    || s->parent == helped || s->parent->client->sess.sessionTeam != helped->client->sess.sessionTeam
		    || VectorDistance(s->r.currentOrigin, helped->r.currentOrigin) > (float)s->s.effect1Time)
		{
			continue;
		}
		G_AddSkillPoints(s->parent, SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS, (float)vg_Rule(VG_RL_SMOKE_XP), "useful smoke");
		return;   /* one cloud is enough */
	}
}

void vg_Rule_ReviveNotice(gentity_t *medic, gentity_t *revived)
{
	if (vg_Rule(VG_RL_REVIVE_NOTICE))
	{
		trap_SendServerCommand(-1, va("cpm \"%s\"", vg_Tr("%s^7 was revived by %s", revived->client->pers.netname, medic->client->pers.netname)));
	}
}

int vg_Rule_AmmoHint(gentity_t *item, int stockValue)
{
	const weaponTable_t *wt;
	int                 max;

	if (!vg_Rule(VG_RL_DROP_HINT) || !item->item || item->item->giType != IT_WEAPON || !(item->flags & FL_DROPPED_ITEM))
	{
		return stockValue;
	}
	wt  = GetWeaponTableData(item->item->giWeapon);
	max = wt->useClip ? wt->maxClip : wt->maxAmmo;
	if (max < 1)
	{
		return stockValue;
	}
	/* 0 would draw no bar at all: an empty weapon shows an empty bar. */
	return (int)Com_Clamp(1, 254, (float)item->count * 254.0f / (float)max);
}

/* ------------------------------------------------------------------ */
/* Every frame                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Battle sense 4 reveals mines for the team (vg_fun_minespot).
 *
 * The stock skill shows the mines to the player himself. With the rule he
 * marks what he looks at and what is near enough, the same way a covert
 * ops does with the binoculars and in the same time (g_teammapdata.c).
 */
static void vg_RL_MineSpot(gentity_t *ent)
{
	float  range = (float)vg_Rule(VG_RL_MINESPOT);
	vec3_t eye, fwd, dir;
	int    i;

	VectorCopy(ent->client->ps.origin, eye);
	eye[2] += ent->client->ps.viewheight;
	AngleVectors(ent->client->ps.viewangles, fwd, NULL, NULL);
	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *m = &g_entities[i];
		trace_t   tr;

		if (!m->inuse || m->s.eType != ET_MISSILE || m->methodOfDeath != MOD_LANDMINE || !G_LandmineArmed(m) || G_LandmineSpotted(m)
		    || m->s.teamNum == (int)ent->client->sess.sessionTeam)
		{
			continue;
		}
		VectorSubtract(m->r.currentOrigin, eye, dir);
		if (VectorNormalize(dir) > range || DotProduct(dir, fwd) < 0.9f)
		{
			continue;
		}
		trap_Trace(&tr, eye, NULL, NULL, m->r.currentOrigin, ent->s.number, MASK_SOLID);
		if (tr.fraction < 1.0f && tr.entityNum != i && DotProduct(tr.plane.normal, dir) != 0 && VectorDistance(tr.endpos, m->r.currentOrigin) > 8.0f)
		{
			continue;
		}
		m->count2 += 50;
		if (m->count2 < 250)
		{
			return;
		}
		m->count2             = 250;
		m->s.modelindex2      = 1;
		m->takedamage         = qtrue;
		m->r.snapshotCallback = qfalse;
		m->s.frame            = rand() % 20;
		m->r.contents         = CONTENTS_TRANSLUCENT;
		trap_LinkEntity(m);
		G_UpdateTeamMapData_LandMine(m);
		/* The notice names the mine through these two. */
		ent->client->landmineSpottedTime = level.time;
		ent->client->landmineSpotted     = m;
		if (vg_House_MineFound(ent))
		{
			G_PopupMessageForMines(ent);
		}
		trap_SendServerCommand(ent - g_entities, "cp \"Landmine revealed\"");
		if (g_gamestate.integer == GS_PLAYING)
		{
			G_AddSkillPoints(ent, SK_BATTLE_SENSE, 3.f, "landmine spotted");
		}
		return;
	}
}

/** @brief The map's name of the objective a dynamite sits on. */
static const char *vg_RL_DynamitePlace(gentity_t *d)
{
	gentity_t *hit = d->onobjective;

	if (!hit || !hit->inuse)
	{
		return "";
	}
	/* The same two cases as G_DynamitePlantedAnnoucement. */
	if (hit->s.eType != ET_OID_TRIGGER && hit->parent)
	{
		hit = hit->parent;
	}
	return hit->track ? hit->track : "";
}

/**
 * @brief The dynamites on objectives as a list for one team
 *        (vg_fun_dynamite_timer): "<end time> <own> <place>|...".
 *        End time 0 = the enemy's, he does not learn the time.
 */
static void vg_RL_DynamiteList(int team, char *buf, int size)
{
	int i;

	buf[0] = 0;
	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *d = &g_entities[i];
		int       own;
		char      place[64];
		char      *c;

		if (!d->inuse || d->s.eType != ET_MISSILE || d->s.weapon != WP_DYNAMITE || !d->s.effect1Time
		    || d->think != G_ExplodeMissile || !(d->etpro_misc_1 & 1))
		{
			continue;
		}
		own = d->s.teamNum == team;
		if (!own && vg_Rule(VG_RL_DYNAMITE_TIMER) < 2)
		{
			continue;
		}
		Q_strncpyz(place, vg_RL_DynamitePlace(d), sizeof(place));
		for (c = place; *c; c++)
		{
			/* Characters that would end the command or the entry. */
			if (*c == '"' || *c == '|' || *c == ';' || *c == '%')
			{
				*c = ' ';
			}
		}
		if (strlen(buf) + strlen(place) + 24 >= (size_t)size)
		{
			return;
		}
		Q_strcat(buf, size, va("%s%d %d %s", buf[0] ? "|" : "", own ? d->nextthink : 0, own, place));
	}
}

static void vg_RL_DynamiteFrame(void)
{
	char text[512];
	int  t, i;
	qboolean resend;

	if (level.time < s_rl.nextTimer && s_rl.nextTimer - level.time <= 500)
	{
		return;
	}
	s_rl.nextTimer = level.time + 500;
	/* Again every few seconds for players who joined or changed teams. */
	resend = (level.time >= s_rl.nextTimerSend || s_rl.nextTimerSend - level.time > 5000) ? qtrue : qfalse;
	if (resend)
	{
		s_rl.nextTimerSend = level.time + 5000;
	}
	for (t = 0; t < 2; t++)
	{
		if (vg_Rule(VG_RL_DYNAMITE_TIMER))
		{
			vg_RL_DynamiteList(t + TEAM_AXIS, text, sizeof(text));
		}
		else
		{
			text[0] = 0;
		}
		if (!strcmp(text, s_rl.timerText[t]) && !(resend && text[0]))
		{
			continue;
		}
		Q_strncpyz(s_rl.timerText[t], text, sizeof(s_rl.timerText[t]));
		for (i = 0; i < level.numConnectedClients; i++)
		{
			int n = level.sortedClients[i];

			if ((int)level.clients[n].sess.sessionTeam == t + TEAM_AXIS && !(g_entities[n].r.svFlags & SVF_BOT))
			{
				trap_SendServerCommand(n, va("vgdyn \"%s\"", text));
			}
		}
	}
}

void vg_Rules_Frame(void)
{
	int i;

	vg_RL_DynamiteFrame();
	vg_RulesMore_Frame();
	if (vg_Rule(VG_RL_MINESPOT) <= 0)
	{
		return;
	}
	for (i = 0; i < level.numConnectedClients; i++)
	{
		gentity_t       *ent = &g_entities[level.sortedClients[i]];
		vg_rulePlayer_t *p;

		if (!ent->inuse || !ent->client || ent->client->pers.connected != CON_CONNECTED || ent->health <= 0
		    || (ent->client->sess.sessionTeam != TEAM_AXIS && ent->client->sess.sessionTeam != TEAM_ALLIES)
		    || (ent->client->ps.pm_flags & PMF_LIMBO)
		    || !BG_IsSkillAvailable(ent->client->sess.skill, SK_BATTLE_SENSE, SK_BATTLE_SENSE_TRAP_AWARENESS))
		{
			continue;
		}
		p = vg_RL_Player(ent);
		if (level.time < p->mineLook && p->mineLook - level.time <= 200)
		{
			continue;
		}
		p->mineLook = level.time + 200;
		vg_RL_MineSpot(ent);
	}
}

void vg_Rules_AddInfo(char *buf, int size)
{
	int i, n = 0;

	for (i = 0; i < VG_RL_COUNT; i++)
	{
		n += vg_Rule(i) != vg_RL_Def(i)->def;
	}
	if (n > 0)
	{
		if (buf[0])
		{
			Q_strcat(buf, size, ", ");
		}
		Q_strcat(buf, size, vg_Tr("%d small rules changed", n));
	}
}
