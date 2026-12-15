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
 * g_vg_mode_freezetag.c — the game mode Freeze Tag (vg_mode freezetag),
 * qagame side. Owner approval 2026-12-13 with the recommended defaults
 * (syringe boost +50 %, objectives off, full-reset rounds, auto-thaw
 * 90 s, sudden death 60 s); every value is a cvar.
 *
 * Rules in one paragraph (long form: docs/GAME_MODES.md "Freeze Tag",
 * the why of every rule: bg_vg_freezetag.h)
 * -------------------------------------------------------------------
 * Team rounds. Countdown (everybody spawns at his team spawn, no
 * damage between players, leftover explosives and strikes removed),
 * then the round without respawns: a player whose health drops to 0,
 * for any reason, is FROZEN at that spot - ET's wounded state, held
 * down (no tap-out, no bleed-out, no gib, every hit on the body is
 * ignored). Standing team mates next to the body thaw him (stacking,
 * decay, line of sight), a medic's syringe boosts the bar, and the
 * auto-thaw frees everybody after _autothaw seconds. The frame a team
 * has nobody standing, the other team wins the round. Sudden death in
 * the last _suddendeath seconds of the round clock: no more thawing.
 * Best of _rounds, a team with _wins round wins ends the map early.
 *
 * What lives where
 * ----------------
 * bg_vg_lms.c        the round machine - REUSED, not copied (this mode
 *                    drives its own vg_lms_round_t with teams = 1 and
 *                    feeds it only the STANDING players);
 * bg_vg_freezetag.c  what this mode adds: settings, thaw maths, syringe
 *                    rule, sudden-death / auto-thaw timing, win limit,
 *                    overkill clamp, "vgf" configstring - the contract
 *                    with cgame (cg_vg_freezetag.c) and the docs;
 * this file          the glue: settings cache, who is frozen, the thaw
 *                    scan, hazards, the framework hooks (holdDown and
 *                    reviveRule were added for this mode), XP, texts,
 *                    "VG_FT:" games.log lines, the dev rcon helper.
 *
 * Players are tracked like in Last Man Standing: the playerDie hook
 * freezes at once (it knows the attacker), and the per-frame walk
 * (vg_FT_TrackPlayers) catches every death that bypassed player_die,
 * every revive that bypassed the mode (rcon revive, Lua) and every
 * player who lost his body (killed on a tank).
 *
 * Idle rule of the framework: every hook below is a no-op (one integer
 * test of s_ft.r.phase) while the round machine is OFF, so the stock
 * game is unchanged while the mode does not run.
 *
 * Name clash: ETLegacy's admin "freeze" (client->freezed, PM_FREEZE)
 * and the dev line's bot freeze are NEVER touched here; this mode uses
 * the prefix "ft" everywhere.
 *
 * Clean-room: generic playground-game rules in our own design and code;
 * no other game's or mod's Freeze Tag was used.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "g_vg_fun_venom.h"     /* vg_FunVenom_Allowed: no Venom loadout without its assets */
#include "bg_vg_freezetag.h"
#include "bg_vg_lms.h"          /* the reused round machine */
#include "bg_vg_hns.h"          /* vg_HNS_Loadout: the same loadout words as LMS / Hide 'n Seek */
#include "bg_vg_funwar.h"       /* VG_WW_*: the weapon-war modes behind the loadout words */
#include "bg_vg_i18n.h"         /* vg_Tr / vg_TrStr / VG_N_: player texts (docs/I18N.md) */
#ifdef FEATURE_OMNIBOT
#include "g_etbot_interface.h"  /* Bot_Event_RemoveWeapon: bots learn that the landmine went away */
#endif

/* g_weapon.c, not in g_local.h: the artillery spotter's think
 * functions, so the round cleanup can recognise a pending fire mission
 * (the spotter is a plain entity, not a missile, until it fires). */
void artillerySpotterThink(gentity_t *ent);
void artilleryGoAway(gentity_t *ent);
/* g_trigger.c: the touch function of an active trigger_hurt (hurt_use
 * switches it on and off by setting / clearing touch), so the hazard
 * check can find a death zone around a frozen body. */
void hurt_touch(gentity_t *self, gentity_t *other, trace_t *trace);

/* How often the settings are re-read (ms of level time): the cache
 * every mode uses (vg_Fun_GetInt is a registry walk plus a map settings
 * lookup, and the hooks run per client per frame). */
#define VG_FT_READ_MS 250

/* Least time between two "you are frozen" texts for one player (ms):
 * the jump key repeats every frame while held. */
#define VG_FT_HOLDMSG_MS 2000

/* While vg_mode_ft_airstrikes is 0 the four stock strike budgets are
 * kept above the "used up" line of G_AvailableAirstrike /
 * G_AvailableArtillery (60000) with a frame's worth of headroom: the
 * stock budget check, the HUD's "no strike" icon and the stock refusal
 * text then work as for an empty budget, and nothing else of the stock
 * code changes. Set back to 0 when the block ends. */
#define VG_FT_STRIKE_BLOCK 61000

/* Height above the body origin the line-of-sight trace aims at: a
 * wounded player's origin sits on the floor, and a trace exactly to it
 * could clip the floor brush of a slope. */
#define VG_FT_SIGHT_Z 8

/* A frozen body that has been falling (no ground, not in water) for
 * this long fell into a pit or out of the world: the hazard rule takes
 * it. Long enough for any real drop (gravity 800: 6400 units in 4 s),
 * so a body that froze in the air and lands is never moved. "Falling"
 * means really moving down (VG_FT_FALL_SPEED) and VG_FT_FALL_DROP below
 * where it lost the ground: on some floors a resting dead body keeps
 * groundEntityNum ENTITYNUM_NONE (rig finding on 1d041b8, oasis indoor
 * floor), and such a body must not count as falling. */
#define VG_FT_FALL_MS    4000
#define VG_FT_FALL_SPEED -100.f
#define VG_FT_FALL_DROP  256.f

/* A body must be inside solid this long before it counts: a fresh body
 * can overlap a brush for a frame or two while Pmove slides it out. */
#define VG_FT_SOLID_MS 1000

/* Spawn spots a moved body may take: room for this many team spawn
 * points (the stock MAX_TEAM_SPAWN_POINTS is a local of g_team.c). */
#define VG_FT_MAX_SPOTS 256

/* Per-player state, indexed by client slot; cleared when the slot is
 * freed and at every map start. */
typedef struct
{
	int st;            /* VG_FT_ST_* in the running round                       */
	int team;          /* team in this round (1 Axis, 2 Allies), 0 = none        */
	int lastTeam;      /* team at the last frame (1/2, 0 = none)                 */
	int p;             /* thaw progress (centi-ms, bg_vg_freezetag.h)            */
	int frozenAt;      /* level time he froze                                   */
	int hazardAt;      /* level time the world hurt the body, 0 = none           */
	int noBody;        /* FROZEN without a body (lost it: tank death, gib)       */
	int pendingSpawn;  /* the spawn rule lets him spawn now (round start, rescue) */
	int refreeze;      /* freeze him again right after that spawn                */
	int thawApply;     /* apply thaw health / protection after that spawn        */
	int protectUntil;  /* thaw protection end (level time), 0 = none             */
	int killer;        /* attacker of the last freeze (slot, -1 world / self)    */
	int mod;           /* means of death of the last freeze                      */
	int nextHoldMsg;   /* level time the next "you are frozen" text may go out   */
	int airSince;      /* level time the body lost the ground, 0 = on the ground */
	float airZ;        /* body height when it lost the ground                    */
	int solidSince;    /* level time the body was first seen inside solid, 0 = not */
	int hazardMoved;   /* the hazard rule moved this frozen body to its team spawn:
	                    * no water / fall check there any more (last resort)    */
	/* Per round, for the score line and the MVP. */
	int freezes;       /* enemies he froze                                       */
	int thaws;         /* thaws he took part in (team thawer / syringe)          */
	int frozen;        /* times he was frozen                                    */
	int xp;            /* XP from the mode                                       */
	/* Per frame, for the thawer's HUD (STAT_VG_FT / _AUX). */
	int thawShown;     /* per mille of the body he thaws, -1 = none              */
	int thawTarget;    /* slot of that body, -1 = none                           */
} vg_ft_client_t;

static struct
{
	vg_lms_round_t r;               /* Last Man Standing's machine, our own instance */
	vg_ft_client_t cl[MAX_CLIENTS];
	int            set[VG_FT_NUM_SETTINGS];
	int            lastRead;
	int            lastScan;        /* level time of the last thaw scan, 0 = none   */
	int            sdAt;            /* level time sudden death starts, 0 = never     */
	int            sdOn;            /* sudden death was announced this round         */
	int            standing[3];     /* 1 Axis, 2 Allies: standing players (last count) */
	int            total[3];        /* ... players in the round                       */
	int            lastOne[3];      /* "last one standing" announced for the team    */
	int            wins[3];         /* team round wins this map                       */
	int            mvp;             /* slot of the last round's best player, -1       */
	int            refreezing;      /* a slot being frozen again by the mode, -1      */
	int            strikesBlocked;  /* the strike budgets are held (airstrikes 0)    */
	/* Map totals for the framework's VG_Mode stats line. */
	int            totalFreezes;
	int            totalThaws;
	int            autoThaws;
	int            syringeThaws;
	int            draws;
	char           cs[128];         /* packed "vgf"                                   */
} s_ft;

/* ------------------------------------------------------------------ */
/* Settings and small helpers                                         */
/* ------------------------------------------------------------------ */

static int vg_FT_Get(int i)
{
	if (!s_ft.lastRead || level.time - s_ft.lastRead >= VG_FT_READ_MS || level.time < s_ft.lastRead)
	{
		int k;

		for (k = 0; k < VG_FT_NUM_SETTINGS; k++)
		{
			const vg_ft_setting_def_t *d = vg_FT_Setting(k);

			s_ft.set[k] = vg_FT_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		s_ft.lastRead = level.time ? level.time : 1;
	}
	return s_ft.set[i];
}

static void vg_FT_RegisterCvars(void)
{
	int i;

	/* Through the fun registry: archived, shown by vg_status, cup
	 * servers read the cup default, a map's .vgfun can set them
	 * (whitelist in g_vg_funmap_core.c). */
	for (i = 0; i < VG_FT_NUM_SETTINGS; i++)
	{
		const vg_ft_setting_def_t *d = vg_FT_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	vg_Fun_RegisterCvar(VG_FT_CVAR_WEAPON, VG_FT_DEF_WEAPON, CVAR_ARCHIVE);
}

static void vg_FT_Init(void)
{
	int i;

	/* qagame stays loaded over a map change: every map (and every
	 * map_restart) starts clean. */
	Com_Memset(&s_ft, 0, sizeof(s_ft));
	vg_LMS_Reset(&s_ft.r);
	s_ft.mvp        = -1;
	s_ft.refreezing = -1;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		s_ft.cl[i].killer     = -1;
		s_ft.cl[i].thawShown  = -1;
		s_ft.cl[i].thawTarget = -1;
	}
}

/** 1 Axis, 2 Allies, 0 otherwise (spectators, connecting). */
static int vg_FT_Team(const gentity_t *e)
{
	if (!e->inuse || !e->client || e->client->pers.connected != CON_CONNECTED)
	{
		return 0;
	}
	if (e->client->sess.sessionTeam == TEAM_AXIS)
	{
		return VG_FT_TEAM_AXIS;
	}
	return e->client->sess.sessionTeam == TEAM_ALLIES ? VG_FT_TEAM_ALLIES : 0;
}

static int vg_FT_IsBot(const gentity_t *e)
{
	return (e->r.svFlags & SVF_BOT) ? 1 : 0;
}

static int vg_FT_InLimbo(const gentity_t *e)
{
	return e->client && (e->client->ps.pm_flags & PMF_LIMBO);
}

static int vg_FT_Alive(const gentity_t *e)
{
	return e->client && e->health > 0 && !vg_FT_InLimbo(e) && e->client->ps.pm_type != PM_DEAD;
}

/** A downed player who still has his body (wounded, not in limbo). */
static int vg_FT_HasBody(const gentity_t *e)
{
	return e->client && e->health <= 0 && !vg_FT_InLimbo(e);
}

/** Should Freeze Tag run rounds now? */
static int vg_FT_Active(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_FT_MODE_NAME)
	       && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       /* The stock LMS gametype has its own rounds: refused by the
	        * framework flag too, this is the belt to those braces. */
	       && g_gametype.integer != GT_WOLF_LMS;
}

/** Seconds since the round (PLAY) began. */
static int vg_FT_RoundSecs(void)
{
	return s_ft.r.roundStart ? (level.time - s_ft.r.roundStart) / 1000 : 0;
}

/** Is sudden death running in this round right now? */
static int vg_FT_Sudden(void)
{
	return s_ft.r.phase == VG_LMS_PH_PLAY && vg_FT_InSuddenDeath(s_ft.sdAt, level.time);
}

/** The team's name colour-coded for the texts (msgids stay literals). */
static const char *vg_FT_TeamWord(int t)
{
	return t == VG_FT_TEAM_AXIS ? "axis" : (t == VG_FT_TEAM_ALLIES ? "allies" : "none");
}

static void vg_FT_Xp(int slot, int xp, const char *why)
{
	if (xp <= 0 || slot < 0 || slot >= MAX_CLIENTS || !g_entities[slot].client)
	{
		return;
	}
	/* Battle sense, like every other mode's reward: thawing and
	 * surviving are team awareness, and a weapon skill would hand the
	 * next round's winner a better gun on top. */
	G_AddSkillPoints(&g_entities[slot], SK_BATTLE_SENSE, (float)xp, why);
	s_ft.cl[slot].xp += xp;
}

/** Tell every member of a team (cpm, the small popup line). */
static void vg_FT_TeamPrint(int team, const char *text)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		if (vg_FT_Team(&g_entities[i]) == team && !vg_FT_IsBot(&g_entities[i]))
		{
			trap_SendServerCommand(i, va("cpm \"%s\n\"", text));
		}
	}
}

/** Fresh spawn for a team player (countdown). */
static void vg_FT_Respawn(gentity_t *ent)
{
	if (vg_FT_Alive(ent))
	{
		/* Alive: the stock respawn path without a death (new spawn
		 * point, loadout, full health). */
		ClientSpawn(ent, qfalse, qfalse, qtrue, qtrue);
	}
	else if (!vg_FT_InLimbo(ent))
	{
		/* Frozen / wounded: to limbo without a corpse (the bodies of the
		 * last round vanish); the spawn rule brings him back next frame
		 * (the stock code delays an instant respawn by one frame). */
		limbo(ent, qfalse);
	}
}

/**
 * @brief Move a frozen body to one of its team's spawn points (hazard
 *        rule, _thawspot 1). Not TeleportPlayer: that one telefrags
 *        whoever stands on the spot (G_KillBox) and plays the teleport
 *        effect. The body is a PM_DEAD player; Pmove lets it settle on
 *        the floor from the spawn point's height.
 */
static int vg_FT_SpotTaken(const vec3_t o, int self)
{
	int    touch[MAX_GENTITIES], n, k;
	vec3_t mins, maxs;

	/* Taken = a player box at the spot holds a standing player or a body
	 * (SpotWouldTelefrag only knows standing players, so every moved
	 * body landed on the same spot - rig finding on 1d041b8). */
	VectorSet(mins, o[0] - 16.f, o[1] - 16.f, o[2] - 24.f);
	VectorSet(maxs, o[0] + 16.f, o[1] + 16.f, o[2] + 48.f);
	n = trap_EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
	for (k = 0; k < n; k++)
	{
		gentity_t *h = &g_entities[touch[k]];

		if (touch[k] != self && h->client && !(h->client->ps.pm_flags & PMF_LIMBO))
		{
			return 1;
		}
	}
	return 0;
}

/**
 * @brief Would a body lying at this spawn spot be in water, lava or
 *        slime? The player box is dropped from the spot to the floor
 *        (as the body settles), and the eye height of a dead player
 *        (DEAD_VIEWHEIGHT above the resting origin) is tested - the
 *        height at which the water check of vg_FT_BodyInHazard fires.
 *        Rig finding on c8f3761: battery's Allied beach spawns sit at
 *        the waterline, a body moved there sank and drowned again, and
 *        the hazard rule moved it every 3 s until the auto-thaw.
 */
static int vg_FT_SpotWet(const vec3_t o, int self)
{
	trace_t tr;
	vec3_t  mins, maxs, down, eye;

	VectorSet(mins, -16.f, -16.f, -24.f);
	VectorSet(maxs, 16.f, 16.f, 48.f);
	VectorCopy(o, down);
	down[2] -= 512.f;
	trap_Trace(&tr, o, mins, maxs, down, self, MASK_PLAYERSOLID);
	VectorCopy(tr.endpos, eye);
	eye[2] += DEAD_VIEWHEIGHT;
	return (trap_PointContents(eye, self) & MASK_WATER) ? 1 : 0;
}

/** A spawn spot for a moved body: 2 free and dry, 1 free, 0 taken. */
static int vg_FT_SpotQuality(const vec3_t o, int self)
{
	if (vg_FT_SpotTaken(o, self))
	{
		return 0;
	}
	return vg_FT_SpotWet(o, self) ? 1 : 2;
}

static void vg_FT_MoveBody(gentity_t *e)
{
	vec3_t    origin, angles, best, d;
	gentity_t *spot = NULL;
	float     bestDist = -1.f;
	int       self, tries = 0, q, bestQ;

	if (!e->client)
	{
		return;
	}
	self = (int)(e - g_entities);
	/* The spot the stock spawn would pick (the team's active spawn,
	 * the player's chosen spawn point). */
	SelectCTFSpawnPoint(e->client->sess.sessionTeam, e->client->pers.teamState.state, origin, angles,
	                    e->client->sess.userSpawnPointValue, e->client->sess.userMinorSpawnPointValue);
	q = vg_FT_SpotQuality(origin, self);
	if (q < 2)
	{
		/* Taken or wet: the best team spawn point (free and dry before
		 * free), the nearest to the stock one among equals (the same
		 * spawn area), with the stock filters of
		 * SelectRandomTeamSpawnPoint. Nothing better: the stock spot. */
		const char *cls = e->client->sess.sessionTeam == TEAM_AXIS ? "team_CTF_redspawn" : "team_CTF_bluespawn";

		bestQ = q;
		while ((spot = G_Find(spot, FOFS(classname), cls)) != NULL && tries++ < VG_FT_MAX_SPOTS)
		{
			vec3_t o;
			float  dist;
			int    sq;

			if (!(spot->spawnflags & 2) || spot->entstate == STATE_INVISIBLE || spot->entstate == STATE_UNDERCONSTRUCTION)
			{
				continue;
			}
			VectorCopy(spot->s.origin, o);
			o[2] += 9.f;   /* as SelectCTFSpawnPoint */
			sq = vg_FT_SpotQuality(o, self);
			if (sq == 0 || sq < bestQ)
			{
				continue;
			}
			VectorSubtract(o, origin, d);
			dist = VectorLengthSquared(d);
			if (sq > bestQ || bestDist < 0.f || dist < bestDist)
			{
				bestQ    = sq;
				bestDist = dist;
				VectorCopy(o, best);
			}
		}
		if (bestDist >= 0.f)
		{
			VectorCopy(best, origin);
		}
	}
	VectorCopy(origin, e->client->ps.origin);
	VectorClear(e->client->ps.velocity);
	s_ft.cl[self].airSince   = 0;   /* a fresh start for the fall / solid checks */
	s_ft.cl[self].solidSince = 0;
	/* No lerp from the old place on the clients. */
	e->client->ps.eFlags ^= EF_TELEPORT_BIT;
	VectorCopy(origin, e->r.currentOrigin);
	VectorCopy(origin, e->s.pos.trBase);
	BG_PlayerStateToEntityState(&e->client->ps, &e->s, level.time, qtrue);
	trap_LinkEntity(e);
}

/**
 * @brief Strip the landmine from an engineer (_mines 0), the same steps
 *        as the trip mine's strip (bit, ammo, current weapon); if it was
 *        in hand, EV_WEAPONSWITCHED with weapon 0 makes cgame pick the
 *        next best weapon, and Omni-bot hears that it is gone.
 */
static void vg_FT_StripMines(gentity_t *e)
{
	gclient_t *client = e->client;

	if (!COM_BitCheck(client->ps.weapons, WP_LANDMINE))
	{
		return;
	}
	COM_BitClear(client->ps.weapons, WP_LANDMINE);
	client->ps.ammo[GetWeaponTableData(WP_LANDMINE)->ammoIndex]     = 0;
	client->ps.ammoclip[GetWeaponTableData(WP_LANDMINE)->clipIndex] = 0;
	if (client->ps.weapon == WP_LANDMINE)
	{
		client->ps.weapon = 0;
		G_AddEvent(e, EV_WEAPONSWITCHED, 0);
	}
#ifdef FEATURE_OMNIBOT
	Bot_Event_RemoveWeapon(client->ps.clientNum, Bot_WeaponGameToBot(WP_LANDMINE));
#endif
}

/**
 * @brief The round cleanup (_cleanup 1, at every countdown): remove
 *        every missile (mines, dynamite, satchels, grenades, smoke, the
 *        bombs of a running strike), every airstrike plane and every
 *        pending artillery spotter. Why: they live across the full
 *        reset, and a mine or a strike from the last round would kill
 *        players in a fresh countdown or a fresh round.
 */
static void vg_FT_Cleanup(void)
{
	int i, n = 0;

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *e = &g_entities[i];

		if (!e->inuse)
		{
			continue;
		}
		if (e->s.eType == ET_MISSILE || e->s.eType == ET_AIRSTRIKE_PLANE
		    || e->think == artillerySpotterThink || e->think == artilleryGoAway)
		{
			G_FreeEntity(e);
			n++;
		}
	}
	if (n > 0)
	{
		G_LogPrintf("VG_FT: round=%d cleanup removed=%d\n", s_ft.r.round + 1, n);
	}
}

/* ------------------------------------------------------------------ */
/* Freeze and thaw                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief A standing player of the round froze (health <= 0). attacker
 *        is the slot of the killer, -1 for the world or himself.
 */
static void vg_FT_Freeze(int slot, int attacker, int mod)
{
	gentity_t      *e = &g_entities[slot];
	vg_ft_client_t *c = &s_ft.cl[slot];

	if (s_ft.refreezing == slot)
	{
		/* The mode froze him again after a spawn (lost body, late join):
		 * the auto-thaw clock keeps running, nothing is logged twice. */
		c->st       = VG_FT_ST_FROZEN;
		c->hazardAt = 0;
		c->noBody   = 0;
		return;
	}
	c->st           = VG_FT_ST_FROZEN;
	c->p            = 0;
	c->frozenAt     = level.time;
	c->hazardAt     = 0;
	c->noBody       = vg_FT_InLimbo(e) ? 1 : 0;
	c->protectUntil = 0;
	/* A spawn the mode asked for is done (or void): he froze again
	 * before the walk saw him standing, nothing of it may carry over. */
	c->pendingSpawn = 0;
	c->refreeze     = 0;
	c->thawApply    = 0;
	c->airSince     = 0;
	c->solidSince   = 0;
	c->hazardMoved  = 0;
	c->killer       = attacker;
	c->mod          = mod;
	c->frozen++;
	G_LogPrintf("VG_FT: round=%d freeze victim=%d attacker=%d mod=%d t=%d\n", s_ft.r.round, slot, attacker, mod,
	            vg_FT_RoundSecs());
	if (!vg_FT_IsBot(e))
	{
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("You are ^5FROZEN^7")));
	}
}

/**
 * @brief Thaw a frozen player of the round.
 * @param how  VG_FT_HOW_*
 * @param by   the thawers' slots (team: the counted thawers; syringe:
 *             the medic), may be NULL
 * @param nby  how many
 * @param atSpawn 1 = move the body to a team spawn point first
 *             (_thawspot 1, hazard rule 1)
 */
static void vg_FT_Thaw(int slot, int how, const int *by, int nby, int atSpawn)
{
	gentity_t      *e = &g_entities[slot];
	vg_ft_client_t *c = &s_ft.cl[slot];
	gentity_t      *reviver;
	char           list[MAX_CLIENTS * 3 + 4];
	int            i, frozenMs = level.time - c->frozenAt, protect = vg_FT_Get(VG_FT_THAWPROTECT);

	if (c->st != VG_FT_ST_FROZEN)
	{
		return;
	}
	/* The log list of thawers: "2,7", "-" for nobody. */
	list[0] = '\0';
	for (i = 0; by && i < nby; i++)
	{
		Q_strcat(list, sizeof(list), va(i ? ",%d" : "%d", by[i]));
	}
	if (!list[0])
	{
		Q_strncpyz(list, "-", sizeof(list));
	}

	c->st       = VG_FT_ST_ALIVE;
	c->p        = 0;
	c->hazardAt = 0;
	if (c->noBody || vg_FT_InLimbo(e))
	{
		/* No body to stand up from (lost on a tank, ...): he respawns at
		 * his team spawn (the spawn rule lets him), and the thaw health
		 * and protection are applied once he is there. */
		c->noBody       = 0;
		c->pendingSpawn = 1;
		c->refreeze     = 0;
		c->thawApply    = 1;
	}
	else
	{
		if (atSpawn)
		{
			vg_FT_MoveBody(e);
		}
		/* ET's own revive, quiet: get-up animation, Bot_Event_Revived,
		 * weapons, ammo and the class charge kept. The reviver is the
		 * first thawer (the revive event names him), or the player
		 * himself when nobody thawed him (auto, hazard), like the rcon
		 * revive does. */
		reviver = (by && nby > 0 && g_entities[by[0]].client) ? &g_entities[by[0]] : e;
		G_ReviveEntityEx(reviver, e, qtrue);
		/* Health: _thawhealth % of the max health (at least 1). */
		e->health = e->client->ps.stats[STAT_MAX_HEALTH] * vg_FT_Get(VG_FT_THAWHEALTH) / 100;
		if (e->health < 1)
		{
			e->health = 1;
		}
		e->client->ps.stats[STAT_HEALTH] = e->health;
		/* Protection: _thawprotect seconds with the stock powerup (its
		 * look and its damage block), ended early by firing (preMove). */
		c->protectUntil                            = protect > 0 ? level.time + protect * 1000 : 0;
		e->client->ps.powerups[PW_INVULNERABLE] = c->protectUntil;
	}

	/* Credit and XP: every counted thawer / the medic. */
	for (i = 0; by && i < nby; i++)
	{
		if (by[i] >= 0 && by[i] < MAX_CLIENTS)
		{
			s_ft.cl[by[i]].thaws++;
			/* VG_N_: the XP popup reason is translated by the client
			 * (cg_popupmessages.c CG_PMXPReason). */
			vg_FT_Xp(by[i], vg_FT_Get(VG_FT_XP_THAW), VG_N_("freeze tag thaw"));
		}
	}
	s_ft.totalThaws++;
	if (how == VG_FT_HOW_AUTO)
	{
		s_ft.autoThaws++;
	}
	else if (how == VG_FT_HOW_SYRINGE)
	{
		s_ft.syringeThaws++;
	}
	G_LogPrintf("VG_FT: round=%d thaw client=%d how=%s by=%s frozenms=%d t=%d\n", s_ft.r.round, slot, vg_FT_HowWord(how),
	            list, frozenMs, vg_FT_RoundSecs());

	/* Texts: the thawed player, and the team feed when somebody thawed
	 * him (auto / hazard thaws are no team play). */
	if (by && nby > 0 && g_entities[by[0]].client)
	{
		if (!vg_FT_IsBot(e))
		{
			trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("Thawed by %s", g_entities[by[0]].client->pers.netname)));
		}
		vg_FT_TeamPrint(c->team, vg_Tr("%s^7 thawed %s", g_entities[by[0]].client->pers.netname, e->client->pers.netname));
	}
	else if (!vg_FT_IsBot(e))
	{
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("You thawed out")));
	}
}

/**
 * @brief Freeze a player who just spawned (late join with _latejoin 1,
 *        a lost body with the hazard rule 0): the stock death path with
 *        the overkill clamp, so he lies at his team spawn as a frozen
 *        body. The spawn protection would block the hit, so it goes.
 */
static void vg_FT_FreezeAtSpawn(int slot)
{
	gentity_t *e = &g_entities[slot];

	if (!vg_FT_Alive(e))
	{
		return;
	}
	e->client->ps.powerups[PW_INVULNERABLE] = 0;
	s_ft.cl[slot].st                        = VG_FT_ST_ALIVE;   /* the playerDie hook freezes him */
	G_Damage(e, NULL, NULL, NULL, NULL, e->health, DAMAGE_NO_PROTECTION | DAMAGE_NO_KNOCKBACK, MOD_UNKNOWN);
}

/* ------------------------------------------------------------------ */
/* Round events                                                       */
/* ------------------------------------------------------------------ */

static void vg_FT_ClearRoundState(void)
{
	int i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_ft_client_t *c = &s_ft.cl[i];

		c->st           = VG_FT_ST_NONE;
		c->team         = 0;
		c->p            = 0;
		c->frozenAt     = 0;
		c->hazardAt     = 0;
		c->noBody       = 0;
		c->pendingSpawn = 0;
		c->refreeze     = 0;
		c->thawApply    = 0;
		c->protectUntil = 0;
		c->airSince     = 0;
		c->solidSince   = 0;
		c->hazardMoved  = 0;
		c->killer       = -1;
		c->mod          = 0;
		c->freezes      = 0;
		c->thaws        = 0;
		c->frozen       = 0;
		c->xp           = 0;
		c->thawShown    = -1;
		c->thawTarget   = -1;
	}
	for (i = 0; i < 3; i++)
	{
		s_ft.standing[i] = 0;
		s_ft.total[i]    = 0;
		s_ft.lastOne[i]  = 0;
	}
	s_ft.sdAt     = 0;
	s_ft.sdOn     = 0;
	s_ft.lastScan = 0;
}

/**
 * @brief Every frozen body goes to limbo with a corpse (the stock
 *        reinforcement waves bring them back): the mode stopped, or it
 *        fell back to waiting for players. Nobody is left lying around
 *        held by a mode that no longer runs.
 */
static void vg_FT_ReleaseBodies(void)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		if (vg_FT_Team(e) && vg_FT_HasBody(e))
		{
			limbo(e, qtrue);
		}
	}
}

/** Clear the HUD stats of every client (the mode stopped). */
static void vg_FT_ClearStats(void)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		gclient_t *cl = g_entities[i].client;

		if (!cl)
		{
			continue;
		}
		cl->ps.stats[STAT_VG_FT]      = 0;
		cl->ps.stats[STAT_VG_FT_AUX]  = 0;
		cl->ps.stats[STAT_PS_FLAGS]  &= ~STAT_VG_FT_FROZEN;
	}
}

static void vg_FT_OnBegin(void)
{
	G_LogPrintf("VG_FT: begin thawtime=%d radius=%d stack=%d decay=%d autothaw=%d syringe=%d roundtime=%d suddendeath=%d rounds=%d wins=%d\n",
	            vg_FT_Get(VG_FT_THAWTIME), vg_FT_Get(VG_FT_THAWRADIUS), vg_FT_Get(VG_FT_THAWSTACK), vg_FT_Get(VG_FT_THAWDECAY),
	            vg_FT_Get(VG_FT_AUTOTHAW), vg_FT_Get(VG_FT_SYRINGE), vg_FT_Get(VG_FT_ROUNDTIME), vg_FT_Get(VG_FT_SUDDENDEATH),
	            vg_FT_Get(VG_FT_ROUNDS), vg_FT_Get(VG_FT_WINS));
	/* The round machine counts rounds (and this mode the round wins)
	 * per map, like Last Man Standing: switching the mode off and on
	 * again on the same map goes on with the same best-of, so a vote
	 * cannot reset a lost map. Then the text says "next", not "first". */
	if (s_ft.r.round > 0)
	{
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Freeze Tag^7 is on: the next round starts soon")));
	}
	else
	{
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Freeze Tag^7 is on: the first round starts soon")));
	}
}

/**
 * @brief The countdown begins: everybody gets a fresh spawn at his team
 *        spawn, the round state is cleared and (with _cleanup 1) the
 *        leftovers of the last round are removed.
 */
static void vg_FT_OnPrep(void)
{
	int i;

	vg_FT_ClearRoundState();
	if (vg_FT_Get(VG_FT_CLEANUP))
	{
		vg_FT_Cleanup();
	}
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		s_ft.cl[i].lastTeam = vg_FT_Team(e);
		if (s_ft.cl[i].lastTeam)
		{
			vg_FT_Respawn(e);
		}
	}
	trap_SendServerCommand(-1, va("cpm \"%s\n\"",
	                              vg_Tr("^3Freeze Tag:^7 round %d starts in %d seconds - freeze every enemy, thaw your team mates",
	                                    s_ft.r.round + 1, vg_FT_Get(VG_FT_PREPTIME))));
}

static void vg_FT_OnRoundStart(void)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t      *e = &g_entities[i];
		vg_ft_client_t *c = &s_ft.cl[i];

		c->lastTeam = vg_FT_Team(e);
		if (!c->lastTeam)
		{
			continue;
		}
		/* Everybody on a team plays this round. One still in limbo (he
		 * joined in the last second of the countdown) spawns at once:
		 * the spawn rule lets him (pendingSpawn). */
		c->st           = VG_FT_ST_ALIVE;
		c->team         = c->lastTeam;
		c->pendingSpawn = vg_FT_Alive(e) ? 0 : 1;
		if (vg_FT_HasBody(e))
		{
			/* Killed by the world during the countdown and still lying
			 * there: no corpse, a fresh spawn now - he must not start the
			 * round frozen (the walk would take him for a frozen body). */
			limbo(e, qfalse);
		}
		s_ft.total[c->team]++;
		if (!vg_FT_IsBot(e))
		{
			trap_SendServerCommand(i, va("cp \"%s\" 1", vg_Tr("^3FIGHT!^7 Stand next to a frozen team mate to thaw him")));
		}
	}
	s_ft.standing[VG_FT_TEAM_AXIS]   = s_ft.total[VG_FT_TEAM_AXIS];
	s_ft.standing[VG_FT_TEAM_ALLIES] = s_ft.total[VG_FT_TEAM_ALLIES];
	/* Sudden death of this round: fixed at its start, so a cvar changed
	 * mid-round never moves it (the round clock is fixed too). */
	s_ft.sdAt     = vg_FT_SuddenDeathAt(s_ft.r.roundStart, vg_FT_Get(VG_FT_ROUNDTIME), vg_FT_Get(VG_FT_SUDDENDEATH));
	s_ft.sdOn     = 0;
	s_ft.lastScan = level.time;
	G_LogPrintf("VG_FT: round=%d start axis=%d allies=%d\n", s_ft.r.round, s_ft.total[VG_FT_TEAM_AXIS],
	            s_ft.total[VG_FT_TEAM_ALLIES]);
}

/**
 * @brief The map winner configstring from the team round wins: the
 *        stock debriefing then names the team. A tie keeps the map's own
 *        winner ("w" -1 would make ETLegacy's ScoreIsTied() hold the
 *        timelimit exit forever) - the framework rule, as in LMS.
 */
static void vg_FT_SetMapWinner(void)
{
	char cs[MAX_STRING_CHARS];

	if (s_ft.wins[1] == s_ft.wins[2])
	{
		return;
	}
	trap_GetConfigstring(CS_MULTI_MAPWINNER, cs, sizeof(cs));
	Info_SetValueForKey(cs, "w", va("%d", s_ft.wins[1] > s_ft.wins[2] ? 0 : 1));   /* "w": 0 Axis, 1 Allies */
	trap_SetConfigstring(CS_MULTI_MAPWINNER, cs);
}

static void vg_FT_OnRoundEnd(void)
{
	int i, secs = vg_FT_RoundSecs(), win = s_ft.r.winner, reason = s_ft.r.reason, best = -1, bestScore = 0;
	int winTeam = win == VG_LMS_WIN_AXIS ? VG_FT_TEAM_AXIS : (win == VG_LMS_WIN_ALLIES ? VG_FT_TEAM_ALLIES : 0);

	for (i = 0; i < level.maxclients; i++)
	{
		vg_ft_client_t *c = &s_ft.cl[i];
		int            score;

		if (c->st == VG_FT_ST_NONE || !g_entities[i].client)
		{
			continue;
		}
		if (winTeam && c->team == winTeam && (c->st == VG_FT_ST_ALIVE || c->st == VG_FT_ST_FROZEN))
		{
			vg_FT_Xp(i, vg_FT_Get(VG_FT_XP_WIN), VG_N_("freeze tag round won"));
			if (c->st == VG_FT_ST_ALIVE)
			{
				vg_FT_Xp(i, vg_FT_Get(VG_FT_XP_SURVIVE), VG_N_("freeze tag round survived"));
			}
		}
		/* MVP of the round: most freezes + thaws (team play counts as
		 * much as fragging); ties keep the lower slot. */
		score = c->freezes + c->thaws;
		if (score > bestScore)
		{
			best      = i;
			bestScore = score;
		}
	}
	s_ft.mvp = best;
	if (winTeam)
	{
		s_ft.wins[winTeam]++;
		vg_FT_SetMapWinner();
	}
	else if (win == VG_LMS_WIN_DRAW)
	{
		s_ft.draws++;
	}

	G_LogPrintf("VG_FT: round=%d end winner=%s reason=%s axisleft=%d alliesleft=%d duration=%d axiswins=%d allieswins=%d\n",
	            s_ft.r.round, vg_LMS_WinWord(win), vg_FT_ReasonWord(reason), s_ft.standing[VG_FT_TEAM_AXIS],
	            s_ft.standing[VG_FT_TEAM_ALLIES], secs, s_ft.wins[1], s_ft.wins[2]);
	/* One score line per participant: the stats shipper sums these per
	 * player (slot -> guid via the VG_Player lines). */
	for (i = 0; i < level.maxclients; i++)
	{
		vg_ft_client_t *c = &s_ft.cl[i];

		if (c->st == VG_FT_ST_NONE || !g_entities[i].client)
		{
			continue;
		}
		G_LogPrintf("VG_FT: round=%d score client=%d freezes=%d thaws=%d frozen=%d xp=%d\n", s_ft.r.round, i, c->freezes,
		            c->thaws, c->frozen, c->xp);
	}

	/* The result for everybody (the banner comes from "vgm" / "vgf"). */
	if (win == VG_LMS_WIN_AXIS && (reason == VG_FT_R_TIME || reason == VG_FT_R_MAPTIME))
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Freeze Tag:^7 round %d goes to the ^1Axis^7 on time, %d : %d standing",
		                                                      s_ft.r.round, s_ft.standing[1], s_ft.standing[2])));
	}
	else if (win == VG_LMS_WIN_ALLIES && (reason == VG_FT_R_TIME || reason == VG_FT_R_MAPTIME))
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Freeze Tag:^7 round %d goes to the ^4Allies^7 on time, %d : %d standing",
		                                                      s_ft.r.round, s_ft.standing[2], s_ft.standing[1])));
	}
	else if (win == VG_LMS_WIN_AXIS)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Freeze Tag:^7 round %d goes to the ^1Axis^7 - all Allies frozen", s_ft.r.round)));
	}
	else if (win == VG_LMS_WIN_ALLIES)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Freeze Tag:^7 round %d goes to the ^4Allies^7 - all Axis frozen", s_ft.r.round)));
	}
	else if (win == VG_LMS_WIN_DRAW)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Freeze Tag:^7 round %d is a draw", s_ft.r.round)));
	}
	else
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Freeze Tag:^7 round %d was cancelled", s_ft.r.round)));
	}
}

static void vg_FT_OnStop(void)
{
	int i;

	G_LogPrintf("VG_FT: stop rounds=%d axiswins=%d allieswins=%d draws=%d\n", s_ft.r.round, s_ft.wins[1], s_ft.wins[2],
	            s_ft.draws);
	/* Switched off during play: the frozen go to limbo (back with the
	 * stock waves), everybody standing gets a fresh, normal spawn (a
	 * weapon-word loadout must not stay into the normal game). */
	if (g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		vg_FT_ReleaseBodies();
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];

			if (vg_FT_Team(e) && vg_FT_Alive(e))
			{
				ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
			}
		}
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Freeze Tag^7 is over: normal game rules again")));
	}
	vg_FT_ClearRoundState();
	vg_FT_ClearStats();
}

/* ------------------------------------------------------------------ */
/* Who is frozen, the thaw scan, hazards                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Per frame during PLAY: freezes that bypassed player_die, thaws
 *        that bypassed the mode, lost bodies, spawns the mode asked
 *        for, leavers.
 */
static void vg_FT_TrackPlayers(void)
{
	int i, latejoin = vg_FT_Get(VG_FT_LATEJOIN);

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t      *e = &g_entities[i];
		vg_ft_client_t *c = &s_ft.cl[i];
		int            t  = vg_FT_Team(e);

		if ((c->st == VG_FT_ST_ALIVE || c->st == VG_FT_ST_FROZEN) && t != c->team)
		{
			/* Went to the spectators (the only allowed move during a
			 * round): out of this round. */
			G_LogPrintf("VG_FT: round=%d left client=%d\n", s_ft.r.round, i);
			c->st = VG_FT_ST_OUT;
		}
		c->lastTeam = t;
		if (!t)
		{
			continue;
		}
		switch (c->st)
		{
		case VG_FT_ST_ALIVE:
			if (vg_FT_InLimbo(e))
			{
				if (!c->pendingSpawn)
				{
					/* Lost his body without the mode seeing a death
					 * (an admin's gib, ...): frozen without a body, the
					 * hazard rule brings him to his spawn. */
					vg_FT_Freeze(i, -1, MOD_UNKNOWN);
					c->noBody   = 1;
					c->hazardAt = level.time;
				}
			}
			else if (e->health <= 0)
			{
				/* A death that did not pass player_die (health set by a
				 * script): the attacker is unknown. */
				vg_FT_Freeze(i, -1, MOD_UNKNOWN);
			}
			else
			{
				c->pendingSpawn = 0;
				if (c->thawApply)
				{
					/* Thawed without a body and just respawned: the thaw
					 * health and protection apply now. */
					int protect = vg_FT_Get(VG_FT_THAWPROTECT);

					c->thawApply = 0;
					e->health    = e->client->ps.stats[STAT_MAX_HEALTH] * vg_FT_Get(VG_FT_THAWHEALTH) / 100;
					if (e->health < 1)
					{
						e->health = 1;
					}
					e->client->ps.stats[STAT_HEALTH]        = e->health;
					c->protectUntil                         = protect > 0 ? level.time + protect * 1000 : 0;
					e->client->ps.powerups[PW_INVULNERABLE] = c->protectUntil;
				}
			}
			break;
		case VG_FT_ST_FROZEN:
			if (vg_FT_Alive(e))
			{
				if (c->refreeze)
				{
					/* Respawned at his team spawn to get a body back
					 * (hazard rule 0): frozen again right there. */
					c->refreeze     = 0;
					c->pendingSpawn = 0;
					s_ft.refreezing = i;
					vg_FT_FreezeAtSpawn(i);
					s_ft.refreezing = -1;
					/* G_Damage may have been refused (god mode): then
					 * he simply plays on. */
					if (e->health > 0)
					{
						c->st = VG_FT_ST_ALIVE;
					}
				}
				else
				{
					/* Revived by something else than the mode (rcon
					 * revive, a Lua script): he plays on. */
					c->st       = VG_FT_ST_ALIVE;
					c->p        = 0;
					c->hazardAt = 0;
					G_LogPrintf("VG_FT: round=%d thaw client=%d how=%s by=- frozenms=%d t=%d\n", s_ft.r.round, i,
					            vg_FT_HowWord(VG_FT_HOW_ADMIN), level.time - c->frozenAt, vg_FT_RoundSecs());
				}
			}
			else if (vg_FT_InLimbo(e) && !c->noBody)
			{
				/* The body went (should not happen: it is immune and
				 * held down): the hazard rule gives him one back. */
				c->noBody = 1;
				if (!c->hazardAt)
				{
					c->hazardAt = level.time;
				}
			}
			break;
		case VG_FT_ST_NONE:
		case VG_FT_ST_OUT:
			/* Late join with _latejoin 1: he joins the round frozen at
			 * his team spawn (the spawn rule let him spawn). Also a
			 * player who left and came back: no free thaw by rejoining. */
			if (latejoin && vg_FT_Alive(e))
			{
				c->team         = t;
				c->frozenAt     = level.time;
				c->pendingSpawn = 0;
				s_ft.total[t]++;
				vg_FT_FreezeAtSpawn(i);
				if (e->health > 0)
				{
					c->st = VG_FT_ST_ALIVE;   /* the hit was refused: he plays */
				}
			}
			break;
		default:
			break;
		}
	}
}

/**
 * @brief Does this frozen body lie where it can never be thawed safely?
 *        A dead player touches no trigger (G_TouchTriggers skips him) and
 *        takes no damage in this mode, so nothing would tell the mode
 *        that a body lies in a death zone (rig finding on 088eaf3: a team
 *        mate thawing him there died with him, again and again). Checked
 *        per frozen body and frame:
 *          - inside an active trigger_hurt (exact brush contact, like
 *            G_TouchTriggers; an inactive one has no touch function);
 *          - inside a solid brush entity other than the world (a
 *            constructible built over him, a mover that closed on him)
 *            for VG_FT_SOLID_MS; players standing on the body never
 *            count, the world never does (see below);
 *          - under water, or in lava / slime (it would drown for ever);
 *          - really falling for VG_FT_FALL_MS (a pit, out of the world).
 */
static int vg_FT_BodyInHazard(gentity_t *f, vg_ft_client_t *c)
{
	int     touch[MAX_GENTITIES], n, k, inSolid;

	if (!c->hazardMoved && (f->waterlevel >= 3 || (f->waterlevel && (f->watertype & (CONTENTS_LAVA | CONTENTS_SLIME)))))
	{
		return 1;
	}
	/* Falling: no ground, not in water, moving down. A body that rests
	 * (velocity 0) never counts, even where groundEntityNum stays NONE.
	 * Not after a hazard move (see vg_FT_Hazard). */
	if (!c->hazardMoved && f->client->ps.groundEntityNum == ENTITYNUM_NONE && !f->waterlevel
	    && f->client->ps.velocity[2] < VG_FT_FALL_SPEED)
	{
		if (!c->airSince)
		{
			c->airSince = level.time ? level.time : 1;
			c->airZ     = f->r.currentOrigin[2];
		}
		else if (level.time - c->airSince >= VG_FT_FALL_MS && f->r.currentOrigin[2] < c->airZ - VG_FT_FALL_DROP)
		{
			return 1;
		}
	}
	else
	{
		c->airSince = 0;
	}
	/* Death zones and solid map entities: only brush entities other
	 * than the world. The world itself is left out on purpose: a fresh
	 * body overlaps it for a frame or two, and on some floors a resting
	 * body stays "in" it (rig finding on 1d041b8); what matters is a
	 * construction built over the body or a mover closed on it. */
	inSolid = 0;
	n       = trap_EntitiesInBox(f->r.absmin, f->r.absmax, touch, MAX_GENTITIES);
	for (k = 0; k < n; k++)
	{
		gentity_t *h = &g_entities[touch[k]];

		if (touch[k] == ENTITYNUM_WORLD || h->client || !trap_EntityContact(f->r.absmin, f->r.absmax, h))
		{
			continue;
		}
		if (h->touch == hurt_touch)
		{
			return 1;   /* an active trigger_hurt: at once */
		}
		if ((h->r.contents & CONTENTS_SOLID) && h->r.bmodel)
		{
			inSolid = 1;
		}
	}
	if (!inSolid)
	{
		c->solidSince = 0;
		return 0;
	}
	if (!c->solidSince)
	{
		c->solidSince = level.time ? level.time : 1;
		return 0;
	}
	return level.time - c->solidSince >= VG_FT_SOLID_MS;
}

/**
 * @brief The hazard rule for one frozen player whose body the world
 *        hurt (or who has no body): after _hazarddelay seconds the body
 *        goes to a team spawn point, still frozen (_hazard 0) or thawed
 *        there (_hazard 1; not in sudden death, nothing thaws then).
 */
static void vg_FT_Hazard(int slot)
{
	gentity_t      *e     = &g_entities[slot];
	vg_ft_client_t *c     = &s_ft.cl[slot];
	int            doThaw = vg_FT_Get(VG_FT_HAZARD) && !vg_FT_Sudden();

	G_LogPrintf("VG_FT: round=%d hazard client=%d action=%s t=%d\n", s_ft.r.round, slot, doThaw ? "thaw" : "move",
	            vg_FT_RoundSecs());
	c->hazardAt = 0;
	if (doThaw)
	{
		vg_FT_Thaw(slot, VG_FT_HOW_HAZARD, NULL, 0, 1);
		return;
	}
	if (c->noBody || vg_FT_InLimbo(e))
	{
		/* No body to move: respawn at the team spawn, frozen again
		 * there (vg_FT_TrackPlayers, refreeze). */
		c->pendingSpawn = 1;
		c->refreeze     = 1;
		c->hazardMoved  = 1;   /* he lies at the team spawn then: last resort, as below */
		return;
	}
	vg_FT_MoveBody(e);
	/* The team spawn is the last resort: if even the best spot there is
	 * wet (or a pit), the body stays - no move every few seconds until
	 * the auto-thaw. Death zones and solid still count there. */
	c->hazardMoved = 1;
	if (!vg_FT_IsBot(e))
	{
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("Your frozen body was moved to your team's spawn")));
	}
}

/**
 * @brief Once per frame during PLAY (concept 2.5): every frozen body's
 *        thaw progress from the standing team mates around it, the
 *        auto-thaw and the hazard rule. Also fills the thawers' HUD
 *        values (thawShown / thawTarget).
 */
static void vg_FT_ThawScan(void)
{
	int    i, j, n, dt, sudden = vg_FT_Sudden();
	int    radius = vg_FT_Get(VG_FT_THAWRADIUS), sight = vg_FT_Get(VG_FT_THAWSIGHT), thawmax = vg_FT_Get(VG_FT_THAWMAX);
	int    thawtime = vg_FT_Get(VG_FT_THAWTIME), stack = vg_FT_Get(VG_FT_THAWSTACK), decay = vg_FT_Get(VG_FT_THAWDECAY);
	int    autothaw = vg_FT_Get(VG_FT_AUTOTHAW), delay = vg_FT_Get(VG_FT_HAZARDDELAY);
	int    by[MAX_CLIENTS];
	float  r2 = (float)radius * (float)radius;

	dt            = s_ft.lastScan ? level.time - s_ft.lastScan : 0;
	s_ft.lastScan = level.time;
	for (i = 0; i < level.maxclients; i++)
	{
		s_ft.cl[i].thawShown  = -1;
		s_ft.cl[i].thawTarget = -1;
	}

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t      *f = &g_entities[i];
		vg_ft_client_t *c = &s_ft.cl[i];

		if (c->st != VG_FT_ST_FROZEN || !f->client)
		{
			continue;
		}
		/* Hazard first: a body in a death zone is never thawed there
		 * (vg_FT_BodyInHazard; damage refused on the body, the frozen
		 * death in a trigger_hurt / crusher / water and the walk's "lost
		 * the body" also start it). */
		if (c->hazardAt && vg_FT_HazardDue(c->hazardAt, level.time, delay))
		{
			vg_FT_Hazard(i);
			continue;
		}
		if (c->noBody || !vg_FT_HasBody(f))
		{
			/* Waiting for the hazard rule / its respawn: no thawing,
			 * but the auto-thaw still frees him. */
			if (!c->pendingSpawn && vg_FT_AutoThawDue(c->frozenAt, level.time, autothaw, sudden))
			{
				vg_FT_Thaw(i, VG_FT_HOW_AUTO, NULL, 0, 0);
			}
			continue;
		}
		if (!c->hazardAt && vg_FT_BodyInHazard(f, c))
		{
			c->hazardAt = level.time ? level.time : 1;
		}
		if (c->hazardAt)
		{
			/* Waiting for the hazard rule (at most _hazarddelay s): no
			 * thaw progress and no auto-thaw in the zone - a thaw there
			 * would only kill him (and his thawers) again. The bar keeps
			 * its value; the rule moves or thaws him at the spawn. */
			continue;
		}
		if (sudden)
		{
			continue;   /* sudden death: the bar stays as it is, no auto-thaw */
		}

		/* The thawers: standing team mates of the round within the
		 * radius (horizontal, plus the same distance vertically so
		 * nobody thaws through a floor), with a clear line of sight. */
		n = 0;
		for (j = 0; j < level.maxclients; j++)
		{
			gentity_t *m = &g_entities[j];
			vec3_t    d;

			if (j == i || s_ft.cl[j].st != VG_FT_ST_ALIVE || s_ft.cl[j].team != c->team || !vg_FT_Alive(m))
			{
				continue;
			}
			VectorSubtract(m->r.currentOrigin, f->r.currentOrigin, d);
			if (d[0] * d[0] + d[1] * d[1] > r2 || d[2] > (float)radius || d[2] < -(float)radius)
			{
				continue;
			}
			if (sight)
			{
				trace_t tr;
				vec3_t  eye, body;

				VectorCopy(m->client->ps.origin, eye);
				eye[2] += m->client->ps.viewheight;
				VectorCopy(f->r.currentOrigin, body);
				body[2] += VG_FT_SIGHT_Z;
				trap_Trace(&tr, eye, NULL, NULL, body, j, MASK_SOLID);
				if (tr.fraction < 1.0f)
				{
					continue;   /* a wall, a floor, a closed door */
				}
			}
			/* The first _thawmax in slot order count (the speed does
			 * not depend on who they are). */
			if (n < thawmax)
			{
				by[n++] = j;
			}
		}
		c->p = vg_FT_ThawStep(c->p, dt, n, thawtime, stack, thawmax, decay);
		if (vg_FT_ThawDone(c->p, thawtime))
		{
			vg_FT_Thaw(i, VG_FT_HOW_TEAM, by, n, vg_FT_Get(VG_FT_THAWSPOT));
			continue;
		}
		/* The thawers' bar: the body closest to done. */
		for (j = 0; j < n; j++)
		{
			int shown = vg_FT_ThawShown(c->p, thawtime);

			if (shown > s_ft.cl[by[j]].thawShown)
			{
				s_ft.cl[by[j]].thawShown  = shown;
				s_ft.cl[by[j]].thawTarget = i;
			}
		}
		if (vg_FT_AutoThawDue(c->frozenAt, level.time, autothaw, sudden))
		{
			vg_FT_Thaw(i, VG_FT_HOW_AUTO, NULL, 0, vg_FT_Get(VG_FT_THAWSPOT));
		}
	}
}

/** Count the standing / total players of the round per team. */
static void vg_FT_Count(void)
{
	int i;

	for (i = 0; i < 3; i++)
	{
		s_ft.standing[i] = 0;
		s_ft.total[i]    = 0;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		vg_ft_client_t *c = &s_ft.cl[i];

		if ((c->st != VG_FT_ST_ALIVE && c->st != VG_FT_ST_FROZEN) || c->team < 1 || c->team > 2
		    || vg_FT_Team(&g_entities[i]) != c->team)
		{
			continue;
		}
		s_ft.total[c->team]++;
		if (c->st == VG_FT_ST_ALIVE)
		{
			s_ft.standing[c->team]++;
		}
	}
}

/** "<name> is the last one standing!", once per drop to one. */
static void vg_FT_LastOne(void)
{
	int t, i;

	for (t = 1; t <= 2; t++)
	{
		if (s_ft.standing[t] != 1)
		{
			s_ft.lastOne[t] = 0;   /* a thaw brought a second one back: may announce again */
			continue;
		}
		if (s_ft.lastOne[t] || s_ft.total[t] < 2 || s_ft.standing[3 - t] <= 0)
		{
			continue;
		}
		s_ft.lastOne[t] = 1;
		for (i = 0; i < level.maxclients; i++)
		{
			if (s_ft.cl[i].st == VG_FT_ST_ALIVE && s_ft.cl[i].team == t && g_entities[i].client)
			{
				G_LogPrintf("VG_FT: round=%d lastone client=%d team=%s t=%d\n", s_ft.r.round, i, vg_FT_TeamWord(t),
				            vg_FT_RoundSecs());
				trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("%s^7 is the last one standing!",
				                                                    g_entities[i].client->pers.netname)));
				break;
			}
		}
	}
}

/**
 * @brief The HUD values of every client (bg_vg_freezetag.h "playerState
 *        contract"), every frame while the mode runs.
 */
static void vg_FT_WriteStats(void)
{
	int i, play = s_ft.r.phase == VG_LMS_PH_PLAY, held = play || s_ft.r.phase == VG_LMS_PH_END;
	int thawtime = vg_FT_Get(VG_FT_THAWTIME), autothaw = vg_FT_Get(VG_FT_AUTOTHAW), sudden = vg_FT_Sudden();

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t      *e = &g_entities[i];
		vg_ft_client_t *c = &s_ft.cl[i];
		int            ft = 0, aux = 0, frozen = 0;

		if (!e->client)
		{
			continue;
		}
		if (held && c->st == VG_FT_ST_FROZEN && vg_FT_HasBody(e) && !c->noBody)
		{
			/* Frozen and really held down (PLAY / END): the bit, the own
			 * bar and the auto-thaw countdown (none at END). */
			frozen = 1;
			ft     = vg_FT_StatFrozen(vg_FT_ThawShown(c->p, thawtime));
			aux    = play ? vg_FT_AutoThawLeft(c->frozenAt, level.time, autothaw, sudden) : 0;
		}
		else if (play && c->thawTarget >= 0)
		{
			ft  = vg_FT_StatThawer(c->thawShown);
			aux = vg_FT_AuxThawTarget(c->thawTarget);
		}
		e->client->ps.stats[STAT_VG_FT]     = ft;
		e->client->ps.stats[STAT_VG_FT_AUX] = aux;
		if (frozen)
		{
			e->client->ps.stats[STAT_PS_FLAGS] |= STAT_VG_FT_FROZEN;
		}
		else
		{
			e->client->ps.stats[STAT_PS_FLAGS] &= ~STAT_VG_FT_FROZEN;
		}
	}
}

/**
 * @brief Per frame while the mode runs: _mines 0 takes the landmine
 *        from every engineer (at the spawn and after any pickup), and
 *        _airstrikes 0 holds the stock strike budgets "used up".
 */
static void vg_FT_Loadout(void)
{
	int i, block;

	/* Only while the mode's rules apply (countdown, round, banner): in
	 * WAIT the normal game runs, engineers keep their mines. */
	if (!vg_FT_Get(VG_FT_MINES) && s_ft.r.phase != VG_LMS_PH_OFF && s_ft.r.phase != VG_LMS_PH_WAIT)
	{
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];

			if (vg_FT_Team(e) && vg_FT_Alive(e))
			{
				vg_FT_StripMines(e);
			}
		}
	}
	block = s_ft.r.phase != VG_LMS_PH_OFF && s_ft.r.phase != VG_LMS_PH_WAIT && !vg_FT_Get(VG_FT_AIRSTRIKES);
	if (block)
	{
		level.axisAirstrikeCounter   = VG_FT_STRIKE_BLOCK;
		level.alliedAirstrikeCounter = VG_FT_STRIKE_BLOCK;
		level.axisArtilleryCounter   = VG_FT_STRIKE_BLOCK;
		level.alliedArtilleryCounter = VG_FT_STRIKE_BLOCK;
		s_ft.strikesBlocked          = 1;
	}
	else if (s_ft.strikesBlocked)
	{
		/* The block ended (cvar, mode stop): give the budgets back at
		 * once, not after a minute of counting down. */
		level.axisAirstrikeCounter   = 0;
		level.alliedAirstrikeCounter = 0;
		level.axisArtilleryCounter   = 0;
		level.alliedArtilleryCounter = 0;
		s_ft.strikesBlocked          = 0;
	}
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

/** A count for the configstring: 0..VG_FT_MAX_SLOTS (the packer refuses more). */
static int vg_FT_Slots(int n)
{
	return n < 0 ? 0 : (n > VG_FT_MAX_SLOTS ? VG_FT_MAX_SLOTS : n);
}

/** The packed "vgf" for cgame (HUD, tint, markers, banner). */
static void vg_FT_BuildCS(void)
{
	vg_ft_cs_t cs;
	int        i, flags;

	s_ft.cs[0] = '\0';
	if (s_ft.r.phase == VG_LMS_PH_OFF)
	{
		return;   /* only while the mode runs; the map result is in "vgm" */
	}
	Com_Memset(&cs, 0, sizeof(cs));
	/* The counts and the reason stay as they were at the round end
	 * during the banner (END): cgame's sub-line reads them. */
	cs.axisStanding   = vg_FT_Slots(s_ft.standing[VG_FT_TEAM_AXIS]);
	cs.axisTotal      = vg_FT_Slots(s_ft.total[VG_FT_TEAM_AXIS]);
	cs.alliesStanding = vg_FT_Slots(s_ft.standing[VG_FT_TEAM_ALLIES]);
	cs.alliesTotal    = vg_FT_Slots(s_ft.total[VG_FT_TEAM_ALLIES]);
	if (cs.axisStanding > cs.axisTotal)
	{
		cs.axisStanding = cs.axisTotal;
	}
	if (cs.alliesStanding > cs.alliesTotal)
	{
		cs.alliesStanding = cs.alliesTotal;
	}
	cs.suddenDeathAt = (s_ft.r.phase == VG_LMS_PH_PLAY && s_ft.sdAt > 0) ? s_ft.sdAt : 0;
	flags            = vg_FT_Get(VG_FT_SYRINGE) & VG_FT_CSF_SYRINGE_MASK;
	if (vg_FT_Get(VG_FT_MARKERS))
	{
		flags |= VG_FT_CSF_MARKERS;
	}
	if (vg_FT_Get(VG_FT_TINT))
	{
		flags |= VG_FT_CSF_TINT;
	}
	flags |= (vg_FT_Get(VG_FT_FROZENVIEW) << VG_FT_CSF_VIEW_SHIFT) & VG_FT_CSF_VIEW_MASK;
	if (vg_FT_Get(VG_FT_AUTOTHAW) > 0)
	{
		flags |= VG_FT_CSF_AUTOTHAW;
	}
	if (vg_FT_Sudden())
	{
		flags |= VG_FT_CSF_SUDDEN;
	}
	cs.flags  = flags;
	cs.reason = (s_ft.r.phase == VG_LMS_PH_END && s_ft.r.reason >= VG_FT_R_NONE && s_ft.r.reason <= VG_FT_R_ABORT) ? s_ft.r.reason : VG_FT_R_NONE;
	/* The slot string up to the highest slot in the round. */
	cs.n = 0;
	for (i = 0; i < level.maxclients && i < VG_FT_MAX_SLOTS; i++)
	{
		int st = s_ft.cl[i].st;

		if (st == VG_FT_ST_ALIVE && s_ft.r.phase != VG_LMS_PH_PLAY && s_ft.r.phase != VG_LMS_PH_END)
		{
			st = VG_FT_ST_NONE;   /* no round state outside a round */
		}
		cs.st[i] = st;
		if (st != VG_FT_ST_NONE)
		{
			cs.n = i + 1;
		}
	}
	if (!vg_FT_PackCS(s_ft.cs, sizeof(s_ft.cs), &cs))
	{
		s_ft.cs[0] = '\0';
	}
}

static void vg_FT_Frame(void)
{
	vg_lms_in_t in;
	int         ev = 0, i, axis = 0, allies = 0, sudden;

	/* Fast path: not selected and nothing running. */
	if (s_ft.r.phase == VG_LMS_PH_OFF && (!vg_Fun_IsActive() || !vg_Mode_IsSelected(VG_FT_MODE_NAME)))
	{
		s_ft.cs[0] = '\0';
		if (s_ft.strikesBlocked)
		{
			vg_FT_Loadout();   /* give the strike budgets back */
		}
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		int t = vg_FT_Team(&g_entities[i]);

		if (t == VG_FT_TEAM_AXIS)
		{
			axis++;
		}
		else if (t == VG_FT_TEAM_ALLIES)
		{
			allies++;
		}
	}
	if (s_ft.r.phase == VG_LMS_PH_PLAY)
	{
		vg_FT_TrackPlayers();
		vg_FT_ThawScan();
		vg_FT_Count();
		vg_FT_LastOne();
		sudden = vg_FT_Sudden();
		if (sudden && !s_ft.sdOn)
		{
			s_ft.sdOn = 1;
			G_LogPrintf("VG_FT: round=%d suddendeath t=%d\n", s_ft.r.round, vg_FT_RoundSecs());
			trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^1SUDDEN DEATH:^7 frozen players stay frozen")));
		}
		/* The round clock, with Freeze Tag's clock rule (_timewin),
		 * before the machine's own (which always gives a team-variant
		 * clock end to the team with more players left). A team wipe in
		 * the same frame wins over the clock, as in the machine. */
		if (s_ft.r.phaseEnd > 0 && level.time >= s_ft.r.phaseEnd && level.time != s_ft.r.roundStart
		    && vg_LMS_Decide(1, s_ft.standing[1] + s_ft.standing[2], s_ft.standing[1], s_ft.standing[2]) == VG_LMS_WIN_NONE)
		{
			ev |= vg_LMS_EndNow(&s_ft.r, level.time, vg_FT_Get(VG_FT_ENDTIME) * 1000,
			                    vg_FT_TimeWinner(vg_FT_Get(VG_FT_TIMEWIN), s_ft.standing[1], s_ft.standing[2]), VG_LMS_R_TIME);
		}
	}

	Com_Memset(&in, 0, sizeof(in));
	in.now        = level.time;
	in.active     = vg_FT_Active();
	/* At least one player per team: with one team empty the machine sees
	 * fewer players than any minimum (2..64), so it waits. */
	in.players    = (axis >= 1 && allies >= 1) ? axis + allies : ((axis + allies) > 0 ? 1 : 0);
	in.teams      = 1;
	in.left       = s_ft.standing[1] + s_ft.standing[2];
	in.leftAxis   = s_ft.standing[1];
	in.leftAllies = s_ft.standing[2];
	in.minPlayers = vg_FT_Get(VG_FT_MINPLAYERS);
	in.prepMs     = vg_FT_Get(VG_FT_PREPTIME) * 1000;
	in.playMs     = vg_FT_Get(VG_FT_ROUNDTIME) * 1000;
	in.endMs      = vg_FT_Get(VG_FT_ENDTIME) * 1000;
	in.hurryMs    = 0;   /* no hurry-up: sudden death and the auto-thaw end rounds */
	in.tickMs     = 1000;
	in.maxRounds  = vg_FT_MaxRounds(vg_FT_Get(VG_FT_ROUNDS), vg_FT_Get(VG_FT_WINS), s_ft.wins[1], s_ft.wins[2], s_ft.r.round);

	ev |= vg_LMS_Step(&s_ft.r, &in);

	if (ev & VG_LMS_EV_BEGIN)
	{
		vg_FT_OnBegin();
	}
	if (ev & VG_LMS_EV_WAIT)
	{
		/* Back to waiting (also after a round that ended with too few
		 * players): nobody may stay held down by a round that is over. */
		vg_FT_ReleaseBodies();
		vg_FT_ClearRoundState();
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Freeze Tag:^7 waiting for players (at least %d, one per team)",
		                                                    in.minPlayers < 2 ? 2 : in.minPlayers)));
	}
	if (ev & VG_LMS_EV_ROUND_END)
	{
		vg_FT_OnRoundEnd();
	}
	if (ev & VG_LMS_EV_STOP)
	{
		vg_FT_OnStop();
	}
	if (ev & VG_LMS_EV_MAPEND)
	{
		if (vg_FT_WinsReached(vg_FT_Get(VG_FT_WINS), s_ft.wins[1], s_ft.wins[2]))
		{
			G_LogPrintf("VG_FT: wins=%d reached, map ends\n", vg_FT_Get(VG_FT_WINS));
			if (s_ft.wins[1] == s_ft.wins[2])
			{
				/* Only when an admin lowered _wins mid-map to a value both
				 * teams already have: the map ends as a draw. */
				trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Freeze Tag:^7 both teams reached %d round wins", vg_FT_Get(VG_FT_WINS))));
			}
			else
			{
				trap_SendServerCommand(-1, va("print \"%s\n\"", s_ft.wins[1] > s_ft.wins[2]
				                              ? vg_Tr("^3Freeze Tag:^7 the ^1Axis^7 reached %d round wins", vg_FT_Get(VG_FT_WINS))
				                              : vg_Tr("^3Freeze Tag:^7 the ^4Allies^7 reached %d round wins", vg_FT_Get(VG_FT_WINS))));
			}
			/* The games.log exit line names the limit that ended the map. */
			G_LogExit("Freeze Tag win limit reached.");
		}
		else
		{
			G_LogPrintf("VG_FT: rounds=%d reached, map ends\n", in.maxRounds);
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Freeze Tag:^7 all %d rounds played", in.maxRounds)));
			G_LogExit("Freeze Tag round limit reached.");
		}
	}
	if (ev & VG_LMS_EV_PREP)
	{
		vg_FT_OnPrep();
	}
	if (ev & VG_LMS_EV_ROUND_START)
	{
		vg_FT_OnRoundStart();
	}
	if (s_ft.r.phase != VG_LMS_PH_OFF)
	{
		vg_FT_Loadout();
		vg_FT_WriteStats();
	}
	else if (s_ft.strikesBlocked)
	{
		vg_FT_Loadout();
	}
	vg_FT_BuildCS();
}

/* ------------------------------------------------------------------ */
/* Gameplay hooks                                                     */
/* ------------------------------------------------------------------ */

static void vg_FT_PreMove(gentity_t *ent, usercmd_t *ucmd)
{
	vg_ft_client_t *c;

	if (s_ft.r.phase != VG_LMS_PH_PLAY || !ent->client)
	{
		return;
	}
	c = &s_ft.cl[ent - g_entities];
	if (c->protectUntil && (ucmd->buttons & BUTTON_ATTACK) && c->protectUntil > level.time)
	{
		/* Firing ends the thaw protection: a protected player must not
		 * win fights he cannot lose. */
		c->protectUntil                           = 0;
		ent->client->ps.powerups[PW_INVULNERABLE] = 0;
	}
}

static int vg_FT_SpawnRule(gentity_t *ent)
{
	vg_ft_client_t *c;

	if (s_ft.r.phase == VG_LMS_PH_OFF || s_ft.r.phase == VG_LMS_PH_WAIT || !ent->client || !vg_FT_Team(ent))
	{
		return VG_MODE_SPAWN_STOCK;
	}
	if (s_ft.r.phase == VG_LMS_PH_PREP)
	{
		return VG_MODE_SPAWN_NOW;   /* the countdown: everybody in at once */
	}
	c = &s_ft.cl[ent - g_entities];
	if (s_ft.r.phase == VG_LMS_PH_PLAY)
	{
		if (c->pendingSpawn)
		{
			return VG_MODE_SPAWN_NOW;   /* round start in limbo, lost body, thawed without a body */
		}
		if ((c->st == VG_FT_ST_NONE || c->st == VG_FT_ST_OUT) && vg_FT_Get(VG_FT_LATEJOIN))
		{
			return VG_MODE_SPAWN_NOW;   /* _latejoin 1: joins frozen at the team spawn */
		}
	}
	/* Nobody respawns during a round (frozen players are no limbo
	 * players anyway), and the banner waits for the next countdown. */
	return VG_MODE_SPAWN_BLOCK;
}

static void vg_FT_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	int            slot, killer = -1;
	vg_ft_client_t *c;

	if (s_ft.r.phase != VG_LMS_PH_PLAY || !self->client || meansOfDeath == MOD_SWITCHTEAM)
	{
		return;
	}
	slot = (int)(self - g_entities);
	c    = &s_ft.cl[slot];
	if (c->st != VG_FT_ST_ALIVE || !vg_FT_Team(self))
	{
		return;   /* a body hit again, or somebody who is not in the round */
	}
	if (attacker && attacker->client && attacker != self)
	{
		killer = (int)(attacker - g_entities);
		/* Kill credit only for an enemy in the round: a team kill that
		 * freezes a mate is no achievement. */
		if (!OnSameTeam(self, attacker) && s_ft.cl[killer].st != VG_FT_ST_NONE)
		{
			s_ft.cl[killer].freezes++;
			s_ft.totalFreezes++;
		}
	}
	/* Frozen at once (the walk would only see it next frame): the hold
	 * of the /kill death and the damage immunity need the state now. */
	vg_FT_Freeze(slot, killer, meansOfDeath);
	/* Killed by the place itself (a death zone, a crusher, a building
	 * construction, drowning, lava, slime): the body lies in it, so the
	 * hazard rule starts at once - the per-frame check (vg_FT_BodyInHazard)
	 * would see most of these too, this catches the rest (a one-shot
	 * trigger_hurt that switched itself off). */
	switch (meansOfDeath)
	{
	case MOD_TRIGGER_HURT:
	case MOD_CRUSH:
	case MOD_CRUSH_CONSTRUCTION:
	case MOD_CRUSH_CONSTRUCTIONDEATH:
	case MOD_CRUSH_CONSTRUCTIONDEATH_NOATTACKER:
	case MOD_WATER:
	case MOD_SLIME:
	case MOD_LAVA:
		if (c->st == VG_FT_ST_FROZEN && !c->hazardAt)
		{
			c->hazardAt = level.time ? level.time : 1;
		}
		break;
	default:
		break;
	}
}

static void vg_FT_ClientDisconnect(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	if (s_ft.r.phase == VG_LMS_PH_PLAY && (s_ft.cl[clientNum].st == VG_FT_ST_ALIVE || s_ft.cl[clientNum].st == VG_FT_ST_FROZEN))
	{
		G_LogPrintf("VG_FT: round=%d left client=%d\n", s_ft.r.round, clientNum);
	}
	/* Nothing of a former occupant of the slot survives. */
	Com_Memset(&s_ft.cl[clientNum], 0, sizeof(s_ft.cl[clientNum]));
	s_ft.cl[clientNum].killer     = -1;
	s_ft.cl[clientNum].thawShown  = -1;
	s_ft.cl[clientNum].thawTarget = -1;
	if (s_ft.mvp == clientNum)
	{
		s_ft.mvp = -1;
	}
}

/** Is this player a frozen body of the running round (or one dying this frame)? */
static int vg_FT_IsHeldBody(gentity_t *ent)
{
	vg_ft_client_t *c;

	if ((s_ft.r.phase != VG_LMS_PH_PLAY && s_ft.r.phase != VG_LMS_PH_END) || !ent || !ent->client)
	{
		return 0;
	}
	c = &s_ft.cl[ent - g_entities];
	/* FROZEN, or a standing player of the round whose health just went
	 * to 0 before the mode saw it (a second hit in the same frame, the
	 * /kill death in player_die). */
	return (c->st == VG_FT_ST_FROZEN || c->st == VG_FT_ST_ALIVE) && ent->health <= 0 && vg_FT_Team(ent) == c->team;
}

static int vg_FT_DamageAllowed(gentity_t *targ, gentity_t *attacker)
{
	int td;

	if (s_ft.r.phase == VG_LMS_PH_OFF || s_ft.r.phase == VG_LMS_PH_WAIT || !targ)
	{
		return VG_MODE_DAMAGE_OK;
	}
	if (targ->client && vg_FT_IsHeldBody(targ))
	{
		/* A frozen body takes no damage at all (no gib, no shatter in
		 * the MVP). A mover hurting it (a crusher, a door or a tank that
		 * the body blocks) starts the hazard rule. Only movers: not the
		 * world entity (also the attacker of a harmless landing) and not
		 * a map weapon (a scripted mortar shell next to a body is no
		 * reason to move it). Death zones, solid, water and pits are
		 * found by vg_FT_BodyInHazard in the thaw scan. */
		if (s_ft.r.phase == VG_LMS_PH_PLAY && attacker && !attacker->client && attacker->s.eType == ET_MOVER
		    && !s_ft.cl[targ - g_entities].hazardAt)
		{
			s_ft.cl[targ - g_entities].hazardAt = level.time ? level.time : 1;
		}
		return VG_MODE_DAMAGE_REFUSE;
	}
	if (!targ->client || !attacker || !attacker->client || targ == attacker)
	{
		return VG_MODE_DAMAGE_OK;   /* self damage and the world stay as they are */
	}
	if (s_ft.r.phase != VG_LMS_PH_PLAY)
	{
		return VG_MODE_DAMAGE_REFUSE;   /* countdown and banner: a truce */
	}
	if (OnSameTeam(targ, attacker))
	{
		/* _teamdamage: -1 g_friendlyFire decides (stock), 0 never,
		 * 1 always (the stock gate is skipped, the cvar untouched). */
		td = vg_FT_Get(VG_FT_TEAMDAMAGE);
		if (td == 0)
		{
			return VG_MODE_DAMAGE_REFUSE;
		}
		if (td > 0)
		{
			return VG_MODE_DAMAGE_FORCE;
		}
	}
	return VG_MODE_DAMAGE_OK;
}

static int vg_FT_DamageFinal(gentity_t *targ, gentity_t *attacker, int mod, int take, int isHead)
{
	(void)attacker;
	(void)mod;
	(void)isHead;
	/* Every death is a freeze (concept 2.2): a hit that would take a
	 * standing player to the gib line (direct panzer, dynamite,
	 * artillery, more than 190 at once) is clamped so a body stays. Not
	 * in WAIT (normal play while waiting for players). */
	if (s_ft.r.phase == VG_LMS_PH_OFF || s_ft.r.phase == VG_LMS_PH_WAIT || !targ || !targ->client || targ->health <= 0)
	{
		return take;
	}
	return vg_FT_ClampLethal(targ->health, take, GIB_HEALTH);
}

static int vg_FT_SpawnWeapons(gclient_t *client)
{
	char word[32];
	int  kind, mode = VG_WW_NONE;

	if (s_ft.r.phase == VG_LMS_PH_OFF || s_ft.r.phase == VG_LMS_PH_WAIT || !client)
	{
		return 0;
	}
	/* _weapon: the loadout words of Last Man Standing / Hide 'n Seek
	 * ("class" = the stock class loadout, a running weapon war
	 * included; "smg", "pistol", ... = that weapon-war loadout with the
	 * class tools, so medics still have their syringe). A typo falls
	 * back to "class". The landmine goes in vg_FT_Loadout (_mines). */
	vg_Fun_GetString(VG_FT_CVAR_WEAPON, VG_FT_DEF_WEAPON, word, sizeof(word));
	kind = vg_HNS_Loadout(word, VG_WW_NONE, &mode, NULL);
	if (kind != VG_HNS_LO_WAR || mode == VG_WW_NONE || (mode == VG_WW_VENOM && !vg_FunVenom_Allowed()))
	{
		return 0;
	}
	return vg_FunWeaponWar_GiveMode(client, mode, qtrue) ? 1 : 0;
}

static int vg_FT_TeamCommand(gentity_t *ent, int *team)
{
	int            slot, cur;
	vg_ft_client_t *c;

	if (s_ft.r.phase != VG_LMS_PH_PLAY || !ent->client)
	{
		/* Waiting, the countdown and the banner: the stock rules (and
		 * Omni-bot's team balancing) work as usual; the next countdown
		 * spawns everybody anyway. */
		return VG_MODE_TEAM_OK;
	}
	if (*team != TEAM_AXIS && *team != TEAM_ALLIES)
	{
		return VG_MODE_TEAM_OK;   /* spectator: always allowed (he leaves the round) */
	}
	slot = (int)(ent - g_entities);
	c    = &s_ft.cl[slot];
	cur  = vg_FT_Team(ent);
	if (cur && cur == (*team == TEAM_AXIS ? VG_FT_TEAM_AXIS : VG_FT_TEAM_ALLIES))
	{
		return VG_MODE_TEAM_OK;   /* class / weapon change from the limbo menu */
	}
	if (cur && (c->st == VG_FT_ST_ALIVE || c->st == VG_FT_ST_FROZEN))
	{
		/* Still in the round (standing or frozen): a switch would be a
		 * free thaw on the other side. Bots (Omni-bot's balancing) are
		 * refused silently, they ask again after the round. */
		if (!vg_FT_IsBot(ent))
		{
			trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^3Freeze Tag:^7 no team change while you are in the round")));
		}
		return VG_MODE_TEAM_REFUSE;
	}
	if (!vg_FT_IsBot(ent))
	{
		if (vg_FT_Get(VG_FT_LATEJOIN))
		{
			trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^3Freeze Tag:^7 a round is running, you join it frozen")));
		}
		else
		{
			trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^3Freeze Tag:^7 a round is running, you play from the next one")));
		}
	}
	return VG_MODE_TEAM_OK;
}

static int vg_FT_BlocksObjectiveEnd(void)
{
	/* The rounds decide the map, not a blown objective (engineers keep
	 * their dynamite in the class loadout). */
	return s_ft.r.phase != VG_LMS_PH_OFF;
}

static void vg_FT_Timelimit(void)
{
	/* The map is out of time in the middle of a round: the clock rule
	 * of the round clock (_timewin). */
	if (vg_LMS_EndNow(&s_ft.r, level.time, vg_FT_Get(VG_FT_ENDTIME) * 1000,
	                  vg_FT_TimeWinner(vg_FT_Get(VG_FT_TIMEWIN), s_ft.standing[1], s_ft.standing[2]), VG_LMS_R_MAPTIME) & VG_LMS_EV_ROUND_END)
	{
		vg_FT_OnRoundEnd();
		vg_FT_BuildCS();
	}
}

/**
 * @brief The framework's holdDown hook: a frozen player keeps his body
 *        for the whole round and the banner (PLAY / END). The texts go
 *        out only when the player tried something himself.
 */
static int vg_FT_HoldDown(gentity_t *ent, int why)
{
	vg_ft_client_t *c;
	int            slot;

	if (!vg_FT_IsHeldBody(ent))
	{
		return 0;
	}
	slot = (int)(ent - g_entities);
	c    = &s_ft.cl[slot];
	if ((why == VG_MODE_HOLD_TAPOUT || why == VG_MODE_HOLD_CMD) && !vg_FT_IsBot(ent)
	    && (level.time >= c->nextHoldMsg || why == VG_MODE_HOLD_CMD))
	{
		c->nextHoldMsg = level.time + VG_FT_HOLDMSG_MS;
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("You are frozen: only a team mate can thaw you")));
	}
	return 1;
}

/**
 * @brief The framework's reviveRule hook: a medic's syringe on a
 *        downed team mate while the mode runs a round. _syringe 0 no
 *        effect, 1 instant thaw, 2 boost of the bar (owner decision).
 */
static int vg_FT_ReviveRule(gentity_t *medic, gentity_t *target)
{
	int            slot, r, thawtime, medicSlot, syringe;
	vg_ft_client_t *c;

	if ((s_ft.r.phase != VG_LMS_PH_PLAY && s_ft.r.phase != VG_LMS_PH_END) || !target->client)
	{
		return VG_MODE_REVIVE_STOCK;
	}
	slot = (int)(target - g_entities);
	c    = &s_ft.cl[slot];
	if (!vg_FT_IsHeldBody(target))
	{
		/* A downed player the round does not hold (joined late, ...):
		 * the stock revive would be a free respawn during a round. */
		return s_ft.r.phase == VG_LMS_PH_PLAY && c->st == VG_FT_ST_NONE ? VG_MODE_REVIVE_REFUSE : VG_MODE_REVIVE_STOCK;
	}
	if (s_ft.r.phase == VG_LMS_PH_END || c->st != VG_FT_ST_FROZEN)
	{
		return VG_MODE_REVIVE_REFUSE;   /* the banner, or the frame he froze in */
	}
	medicSlot = (int)(medic - g_entities);
	thawtime  = vg_FT_Get(VG_FT_THAWTIME);
	syringe   = vg_FT_Get(VG_FT_SYRINGE);
	r         = vg_FT_Syringe(syringe, vg_FT_Sudden(), &c->p, thawtime, vg_FT_Get(VG_FT_SYRINGEBOOST));
	if (r == VG_FT_SYR_REFUSE)
	{
		if (!vg_FT_IsBot(medic))
		{
			trap_SendServerCommand(medicSlot, va("cp \"%s\" 1", vg_FT_Sudden()
			                                     ? vg_Tr("^1SUDDEN DEATH:^7 no more thawing")
			                                     : vg_Tr("Your syringe cannot thaw in Freeze Tag: stand next to him")));
		}
		return VG_MODE_REVIVE_REFUSE;
	}
	if (r == VG_FT_SYR_THAW)
	{
		vg_FT_Thaw(slot, VG_FT_HOW_SYRINGE, &medicSlot, 1, vg_FT_Get(VG_FT_THAWSPOT));
		return VG_MODE_REVIVE_HANDLED;
	}
	if (!vg_FT_IsBot(medic))
	{
		trap_SendServerCommand(medicSlot, va("cp \"%s\" 1", vg_Tr("Thaw boost: %s^7 at %d%%", target->client->pers.netname,
		                                                          vg_FT_ThawShown(c->p, thawtime) / 10)));
	}
	return VG_MODE_REVIVE_HANDLED;
}

/* ------------------------------------------------------------------ */
/* Presentation, admin, stats                                         */
/* ------------------------------------------------------------------ */

static void vg_FT_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_ft.cs[0])
	{
		Info_SetValueForKey(info, VG_FT_CS_KEY, s_ft.cs);
	}
}

static void vg_FT_RoundInfo(vg_mode_cs_t *out)
{
	switch (s_ft.r.phase)
	{
	case VG_LMS_PH_WAIT: out->phase = VG_MODE_PH_WAIT; break;
	case VG_LMS_PH_PREP: out->phase = VG_MODE_PH_PREP; break;
	case VG_LMS_PH_PLAY: out->phase = VG_MODE_PH_PLAY; break;
	case VG_LMS_PH_END:  out->phase = VG_MODE_PH_END;  break;
	default:             out->phase = VG_MODE_PH_IDLE; break;
	}
	out->round     = s_ft.r.round;
	out->maxRounds = vg_FT_Get(VG_FT_ROUNDS);
	out->phaseEnd  = s_ft.r.phaseEnd > 0 ? s_ft.r.phaseEnd : 0;
	switch (s_ft.r.winner)
	{
	case VG_LMS_WIN_AXIS:   out->winner = VG_MODE_WIN_AXIS;   break;
	case VG_LMS_WIN_ALLIES: out->winner = VG_MODE_WIN_ALLIES; break;
	case VG_LMS_WIN_DRAW:   out->winner = VG_MODE_WIN_DRAW;   break;
	default:                out->winner = VG_MODE_WIN_NONE;   break;
	}
	out->axisWins   = s_ft.wins[1];
	out->alliesWins = s_ft.wins[2];
	out->mvp        = (s_ft.mvp >= 0 && s_ft.mvp < MAX_CLIENTS) ? s_ft.mvp : -1;
}

static void vg_FT_AddInfo(char *buf, int size)
{
	if (s_ft.r.phase == VG_LMS_PH_OFF && !vg_Mode_IsSelected(VG_FT_MODE_NAME))
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, ", ");
	}
	Q_strcat(buf, size, vg_Tr("Freeze Tag (%d rounds, first to %d round wins, auto-thaw after %d s)", vg_FT_Get(VG_FT_ROUNDS),
	                          vg_FT_Get(VG_FT_WINS), vg_FT_Get(VG_FT_AUTOTHAW)));
}

static const char *vg_FT_StatusLine(int i)
{
	/* Marked for the .pot: the admin reads them through vg_TrStr (the
	 * same msgids LMS uses, so de.po has each once). */
	static const char *phases[VG_LMS_PH_COUNT] = { VG_N_("off"), VG_N_("waiting"), VG_N_("starting"), VG_N_("fighting"), VG_N_("round over") };
	int               ph = (s_ft.r.phase >= 0 && s_ft.r.phase < VG_LMS_PH_COUNT) ? s_ft.r.phase : 0;

	switch (i)
	{
	case 0:
		return vg_Tr("Freeze Tag: round %d, phase %s, round wins Axis %d / Allies %d", s_ft.r.round, vg_TrStr(phases[ph]),
		             s_ft.wins[1], s_ft.wins[2]);
	case 1:
		if (s_ft.r.phase != VG_LMS_PH_PLAY)
		{
			return NULL;
		}
		return vg_Tr("standing: Axis %d of %d, Allies %d of %d, sudden death %s", s_ft.standing[1], s_ft.total[1],
		             s_ft.standing[2], s_ft.total[2], vg_FT_Sudden() ? vg_TrStr(VG_N_("on")) : vg_TrStr(VG_N_("off")));
	default:
		return NULL;
	}
}

static int vg_FT_RestartRound(void)
{
	/* !mode restart: a running round is void (nobody wins it), the next
	 * countdown follows after a short banner; in the countdown or the
	 * banner it just skips ahead. */
	if (s_ft.r.phase == VG_LMS_PH_PLAY)
	{
		vg_LMS_EndNow(&s_ft.r, level.time, 3000, VG_LMS_WIN_NONE, VG_LMS_R_ABORT);
		vg_FT_OnRoundEnd();
		return 1;
	}
	if (s_ft.r.phase == VG_LMS_PH_PREP || s_ft.r.phase == VG_LMS_PH_END)
	{
		s_ft.r.phaseEnd = level.time;
		return 1;
	}
	return 0;
}

/** The mode's own fields of the VG_Mode games.log line. */
static void vg_FT_StatsFields(char *buf, int size)
{
	Com_sprintf(buf, size, "freezes=%d thaws=%d autothaws=%d syringethaws=%d draws=%d", s_ft.totalFreezes, s_ft.totalThaws,
	            s_ft.autoThaws, s_ft.syringeThaws, s_ft.draws);
}

/**
 * @brief Map clock (framework hook mapClock): vg_mode_ft_maptime and,
 *        as the limit that has to end the map when the clock is off,
 *        vg_mode_ft_rounds - or the win limit vg_mode_ft_wins when the
 *        round limit is 0 (a team reaching it ends the map too). Both 0
 *        = none, then maptime 0 falls back to the map's timelimit
 *        (g_vg_mode.c, with a warning).
 */
static int vg_FT_MapClock(int *roundLimit)
{
	*roundLimit = vg_FT_Get(VG_FT_ROUNDS) > 0 ? vg_FT_Get(VG_FT_ROUNDS) : vg_FT_Get(VG_FT_WINS);
	return vg_FT_Get(VG_FT_MAPTIME);
}


/*
 * Freeze Tag in the framework's table. No legacy switch (new with the
 * framework), not inside the stock LMS gametype, a team mode (no
 * free-for-all hook). The two hooks at the end were added for it.
 */
static const vg_mode_def_t s_vg_ftMode =
{
	VG_FT_MODE_NAME,                  /* name: vg_mode freezetag, !mode freezetag, callvote mode freezetag */
	VG_N_("Freeze Tag"),              /* displayName                                                       */
	NULL,                             /* legacyCvar: none                                                  */
	VG_MODE_F_NO_LMS,
	vg_FT_RegisterCvars,
	vg_FT_Init,
	vg_FT_Frame,
	NULL,                             /* selected: the frame starts the rounds itself      */
	NULL,                             /* deselected: the frame stops them (EV_STOP)        */
	vg_FT_PreMove,                    /* preMove: firing ends the thaw protection          */
	vg_FT_SpawnRule,
	vg_FT_PlayerDie,
	vg_FT_ClientDisconnect,
	vg_FT_DamageAllowed,
	vg_FT_SpawnWeapons,
	NULL,                             /* canPickupWeapon: pick up what you find            */
	vg_FT_TeamCommand,
	NULL,                             /* snapshotVisible: everybody sees everybody         */
	vg_FT_BlocksObjectiveEnd,
	vg_FT_Timelimit,
	vg_FT_AppendConfigstring,
	vg_FT_RoundInfo,
	vg_FT_AddInfo,
	vg_FT_StatusLine,
	vg_FT_RestartRound,
	vg_FT_StatsFields,
	NULL,                             /* damageScale: stock damage                         */
	NULL,                             /* maxHealth: stock max health                       */
	NULL,                             /* postMove: nothing after the move                  */
	vg_FT_DamageFinal,                /* damageFinal: the overkill clamp (always a body)   */
	NULL,                             /* botWeapon: Omni-bot's own weapon choice           */
	NULL,                             /* freeForAll: a team mode                           */
	vg_FT_MapClock,                   /* mapClock: map time while the mode runs            */
	vg_FT_HoldDown,                   /* holdDown: a frozen player keeps his body          */
	vg_FT_ReviveRule                  /* reviveRule: the syringe on a frozen team mate     */
};

const vg_mode_def_t *vg_ModeFreezeTag_Def(void)
{
	return &s_vg_ftMode;
}
