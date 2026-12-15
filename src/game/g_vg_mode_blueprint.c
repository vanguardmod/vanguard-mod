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
 * g_vg_mode_blueprint.c — the game mode Blueprint (vg_mode blueprint),
 * qagame side. Owner approval 2026-12-14 with the concept's defaults;
 * owner decisions: satchel AND dynamite sabotage, power-on = arm 5 s +
 * 30 s defended countdown, the stopwatch variant later (fun only).
 * Every number is a cvar (bg_vg_blueprint.c settings table).
 *
 * Rules in one paragraph (long form: docs/GAME_MODES.md "Blueprint";
 * the why of every rule: the Blueprint concept and bg_vg_blueprint.h)
 * -------------------------------------------------------------------
 * Two teams race to build the same structure in stages at their own
 * build site. Salvage comes from one contested Foundry in the middle
 * (capture meter, production while owned, owner team takes from its
 * stock) and from kill drops; players carry it on foot to the own site
 * (delivery = bank). Engineers build with the pliers inside their site
 * (cost paid at completion, the stock charge bar drains), field ops
 * speed it up with ammo packs, enemy satchels / armed dynamite
 * exploding in a site knock it back one stage (then a shield). All
 * build stages done: an engineer arms the power-on, a defended
 * countdown runs, completing it wins the race. At the race clock: more
 * stages, then more bank, then longer Foundry hold, else a draw.
 *
 * What lives where
 * ----------------
 * bg_vg_blueprint.c  every rule as SDK-free integer maths (meter,
 *                    production, build progress, charge share, sabotage,
 *                    tiebreak, layout parser / writer / hash, the "vgb"
 *                    packer, scores) - the contract with cgame
 *                    (cg_vg_blueprint.c) and the unit test;
 * g_vg_mode_blueprint_bots.c   Omni-bot goals and answers (own work
 *                    package, g_vg_mode_blueprint_bots.h is the
 *                    interface: a read-only view of the race and the
 *                    calls this file makes);
 * this file          the glue: settings cache, layout file I/O, runtime
 *                    entities (anchors, stage pieces, piles), player
 *                    tracking, the per-frame order of the concept (2.4),
 *                    the framework hooks (seven of them were added for
 *                    this mode), XP, texts, "VG_BP:" games.log lines,
 *                    /vg_bp_place, /vg_bp_drop and the dev rcon helper.
 *
 * Per server frame, in this order (concept 2.4): settings cache; player
 * tracking (team, alive / downed / limbo, positions, zones; downed ->
 * limbo drops piles; leavers drop piles; the per-player respawn time);
 * the Foundry (presence, meter, ownership, production, pickups);
 * deliveries and carry timeouts; the sites (builders the pliers hook
 * flagged, progress, charge, completion; supply; power-up); dynamite
 * tracking; clock / overtime / tiebreak / phases; the configstring.
 *
 * Every hook is a no-op while the mode is idle (phase OFF: one integer
 * test), the framework rule (g_vg_mode.h, file comment point 3).
 *
 * Clean-room: our own design on the VanguardMod mode framework; building
 * as a way to win and capture-and-carry are generic genre mechanics. No
 * code, names, models or sounds of another game or mod; only stock
 * pak0 models, shaders and sounds (nothing edited).
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "g_vg_mode_blueprint_bots.h"   /* the bots half: goals + answers (own work package) */
#include "g_vg_fun_d.h"         /* vg_FunD_Cfg: the dog-tag award slot before ours */
#include "g_vg_fun_venom.h"     /* vg_FunVenom_Allowed: no Venom loadout without its assets */
#include "bg_vg_blueprint.h"
#include "bg_vg_hns.h"          /* vg_HNS_Loadout: the loadout words every mode shares */
#include "bg_vg_funwar.h"       /* VG_WW_*: the weapon-war modes behind the loadout words */
#include "bg_vg_i18n.h"         /* vg_Tr / vg_TrStr / VG_N_: player texts (docs/I18N.md) */
#ifdef FEATURE_OMNIBOT
#include "g_etbot_interface.h"  /* Bot_Event_RemoveWeapon: bots learn that the landmine went away */
#endif

#include <stdio.h>              /* fopen: is the layout file in fs_homepath? (log only) */
#include <ctype.h>              /* tolower: the map name as a file name */

/* g_weapon.c, not in g_local.h: the artillery spotter's think
 * functions, so the race cleanup can recognise a pending fire mission
 * (the spotter is a plain entity, not a missile, until it fires). */
void artillerySpotterThink(gentity_t *ent);
void artilleryGoAway(gentity_t *ent);
/* g_trigger.c: the touch function of an active trigger_hurt, so a pile
 * that would land in a death zone goes back to the Foundry. */
void hurt_touch(gentity_t *self, gentity_t *other, trace_t *trace);
/* g_client.c: the player box (SpotWouldTelefrag uses the same). */
extern vec3_t playerMins;
extern vec3_t playerMaxs;

/* ------------------------------------------------------------------ */
/* Constants                                                          */
/* ------------------------------------------------------------------ */

/* How often the settings are re-read (ms of level time): the cache every
 * mode uses (vg_Fun_GetInt is a registry walk plus a map lookup, and the
 * hooks run per client per frame). */
#define VG_BP_READ_MS       250

/* Least time between two configstring sends (ms) unless a major event
 * (capture, stage, sabotage, power-up, phase) asks for one at once. */
#define VG_BP_CS_MS         250

/* A builder counts while his last pliers use is at most this old (ms).
 * The pliers fire every 50 ms; with sv_fps 40 a frame is 25 ms, so
 * "used it since the last frame" would flicker. Three uses of slack. */
#define VG_BP_PLIERS_MS     150

/* /vg_bp_drop cooldown (concept 2.2). */
#define VG_BP_DROP_CD_MS    1000

/* A pile its dropper cannot take back for this long (ms): he stands on
 * it when he drops it (/vg_bp_drop, carry timeout). */
#define VG_BP_PILE_OWNER_MS 2000

/* Largest layout file we read (a full layout with 32 spawn lines and 8
 * kept lines is about 3 KB). */
#define VG_BP_FILE_MAX      16384

/* Spawn pool: room for this many stock spawn points per team. */
#define VG_BP_MAX_POOL      256

/* Armed dynamite tracked inside the sites at once. */
#define VG_BP_MAX_DYN       32

/* Stage piece entities per site: every build stage's pieces. */
#define VG_BP_MAX_SITE_PIECES ((VG_BP_MAX_STAGES - 1) * VG_BP_MAX_PIECES)

/* How long a sabotaged radio crate shows its damaged model (ms). */
#define VG_BP_DAMAGE_MS     2500

/* Pile look (the dog-tag pattern, g_vg_fun_dogtags.c): hover a little
 * above the floor, bob slowly, spin. Scale = VG_BP_PILE_SCALE %. */
#define VG_BP_PILE_HOVER    6.0f
#define VG_BP_PILE_BOB_AMP  2.0f
#define VG_BP_PILE_BOB_MS   2000
#define VG_BP_PILE_SPIN     90.0f

/* Spin speeds of the radar heads (degrees per second): slow while the
 * power-up runs, fast once the structure is online. */
#define VG_BP_SPIN_POWERING 60.0f
#define VG_BP_SPIN_ONLINE   200.0f

/* The power light (s.constantLight: r | g << 8 | b << 16 | intensity/4
 * << 24) in team colours. */
#define VG_BP_LIGHT_AXIS    (255 | (48 << 8) | (32 << 16) | (80 << 24))
#define VG_BP_LIGHT_ALLIES  (64 | (128 << 8) | (255 << 16) | (80 << 24))

/* Foundry dressing offsets from its centre (units, world axes): the
 * ammo stand and three rubble heaps whose number shows the stock. The
 * rig tunes them here. */
#define VG_BP_STAND_OFS_X   72
#define VG_BP_STAND_OFS_Y   0
#define VG_BP_RUBBLE_OFS    48

/* Stock in-world sounds (pak0), looped at the site anchor: the alarm
 * while a power-up counts down, the radar loop once the structure is
 * online. The HQ voice lines and the power-up start sound are played
 * by the cgame from the "vgbe" events (cg_vg_blueprint.c, per team and
 * switchable with the feed), so the server never sends them too. */
#define VG_BP_SND_ALARM         "sound/world/alarm_01.wav"
#define VG_BP_SND_ONLINE        "sound/vehicles/misc/radar_loop.wav"

/* Class names of our runtime entities (G_Find, the bots file, logs). */
#define VG_BP_CLASS_FOUNDRY "vg_bp_foundry"
#define VG_BP_CLASS_SITE    "vg_bp_site"
#define VG_BP_CLASS_PIECE   "vg_bp_piece"
#define VG_BP_CLASS_DRESS   "vg_bp_dressing"
#define VG_BP_CLASS_PILE    "vg_bp_pile"

/* Validator thresholds (concept 2.7 "Validator"). */
#define VG_BP_CHK_FLOOR     64     /* floor within this below a centre      */
#define VG_BP_CHK_BAL_PCT   15     /* team distances may differ this much   */
#define VG_BP_CHK_SITE_MIN  600    /* base -> own site: not closer          */
#define VG_BP_CHK_SITE_MAX  2500   /* ... and not farther                   */
#define VG_BP_CHK_POOL_MIN  8      /* spawn points per team                 */
#define VG_BP_CHK_ENTS_MIN  96     /* free entity slots                     */
#define VG_BP_CHK_MODELS_MIN 16    /* free model indices                    */
#define VG_BP_FOOT_HALF     80     /* half the stage footprint (160 x 160)  */
#define VG_BP_FOOT_HEIGHT   128

/* ------------------------------------------------------------------ */
/* State                                                              */
/* ------------------------------------------------------------------ */

/* Per-player state, indexed by client slot; cleared when the slot is
 * freed, at every map start and when the mode stops. */
typedef struct
{
	int           st;            /* VG_BP_PL_* at the last frame                        */
	int           team;          /* VG_BP_TEAM_* at the last frame, 0 = none             */
	int           carried;       /* salvage on him (on the body while downed)            */
	int           carrySince;    /* level time he started carrying (carry timeout)       */
	int           downAt;        /* level time his health first dropped to 0, 0 = none   */
	int           spawnAt;       /* earliest respawn (level time), 0 = at once           */
	int           aliveSince;    /* level time he (re)appeared alive (kill-drop guard)   */
	float         pos[3];        /* last position: where a leaver's / body's pile lands  */
	int           nextPick;      /* earliest next take from the Foundry stock            */
	int           pliersAt;      /* last pliers use the pliers hook accepted             */
	int           work;          /* his build work on the own site's current stage
	                              * ("ms * percent", vg_BP_BuilderShare)                 */
	int           charged;       /* charge (ms) already taken for that work              */
	int           nextDrop;      /* /vg_bp_drop cooldown end                             */
	int           nextFullMsg;   /* "you can carry at most" text throttle                */
	int           nextSalvMsg;   /* "not enough salvage" text throttle                   */
	int           saveMedic;     /* slot of the medic whose syringe hit him, -1          */
	int           saveAt;        /* level time of that syringe hit                       */
	int           inFoundry;     /* counts as present in the Foundry this frame          */
	int           inOwnSite;     /* alive inside his own team's site this frame          */
	int           inEnemySite;   /* alive inside the enemy site this frame               */
	int           xp;            /* mode XP this race (score line)                       */
	vg_bp_score_t round;         /* this race (log, MVP)                                 */
	vg_bp_score_t map;           /* all races of the map (scoreboard, awards, ws tail)   */
} vg_bp_client_t;

/* One stage piece entity of a site. */
typedef struct
{
	gentity_t           *e;
	const vg_bp_piece_t *p;
	int                 k;         /* build stage number 1..S-1 it belongs to          */
	int                 idx[3];    /* model index: normal, powered (0 = same), damaged  */
	int                 vis;       /* shown state last sent: -1 unknown, 0 hidden, 1 shown */
	int                 under;     /* drawn with the construction shader                */
	int                 variant;   /* 0 normal, 1 powered, 2 damaged                    */
	int                 spin;      /* 0 still, 1 powering, 2 online                     */
	int                 light;     /* power light on                                    */
} vg_bp_pent_t;

/* One armed enemy dynamite inside a site. */
typedef struct
{
	int num;          /* entity number                                         */
	int spawnTime;    /* its spawnTime: a reused slot is another entity        */
	int side;         /* the site it threatens (VG_BP_SIDE_*)                   */
	int planter;      /* slot of the armer, -1                                 */
	int exploded;     /* the explosion hook saw it (not a defuse)              */
} vg_bp_dyn_t;

static struct
{
	int phase;                  /* VG_BP_PH_*                                          */
	int round;                  /* races started this map (log "round=")               */
	int raced;                  /* races finished with a result (not aborted)          */
	int phaseEnd;               /* PREP / END end (level time), 0 = open               */
	int clockEnd;               /* race clock end (ACTIVE), 0 = none                   */
	int raceStart;              /* level time ACTIVE began, 0 = none                   */
	int lastFrame;              /* level time of the last frame (dt)                   */
	int S;                      /* vg_mode_bp_stages latched at PREP for the race      */
	int set[VG_BP_NUM_SETTINGS];
	int lastRead;

	/* Layout. */
	vg_bp_layout_t layout;
	int            layoutLoaded;  /* read for this selection (0 = read at the next frame) */
	int            layoutOk;
	unsigned int   hash;
	char           hex[9];
	char           map[MAX_QPATH];
	int            layoutBad;
	const char     *source;       /* "home", "pk3", "none", "toolarge"                  */

	/* Entities. */
	gentity_t    *foundryEnt;
	gentity_t    *standEnt;
	gentity_t    *rubbleEnt[3];
	int          rubbleVis[3];
	int          foundrySkin;     /* owner shown on the flag (VG_BP_TEAM_*), -1 unknown */
	gentity_t    *siteEnt[2];
	int          siteSound[2];    /* loop sound shown: 0 none, 1 alarm, 2 online        */
	vg_bp_pent_t pieces[2][VG_BP_MAX_SITE_PIECES];
	int          numPieces[2];
	int          piecesS;         /* stage count the pieces were spawned for, 0 none    */
	int          damageUntil[2];

	/* The race. */
	vg_bp_foundry_t f;
	vg_bp_site_t    site[2];
	int             stageStart[2];  /* level time work on the current stage began, 0     */
	int             lastOwner;      /* owner before the last NEUTRAL (log "prev=")       */
	int             catchupShown[2];
	int             pickLast;
	vg_bp_dyn_t     dyn[VG_BP_MAX_DYN];
	int             numDyn;
	int             dynCount[2];
	int             sabotageAt[2];
	int             sabotageTool[2];

	/* Results. */
	int wins[3];                /* [VG_BP_TEAM_*] race wins this map                   */
	int draws;
	int lastWinner;             /* VG_BP_WIN_*                                          */
	int lastReason;             /* VG_BP_R_*                                            */
	int lastDuration;           /* s                                                    */
	int mvp;                    /* slot, -1                                             */
	/* Map totals for the framework's VG_Mode line. */
	int totSabotages, totHauled, totKilldrops, totPowerups, totPoweron, totStages;
	/* Salvage income of the race per side [VG_BP_SIDE_*] and source
	 * [VG_BP_INC_*], for the "income" log line at the race end. Why: a
	 * rig soak showed kill drops outweighing the Foundry, and without
	 * this the share per source could only be estimated (deliveries
	 * minus pile takes); the website stats want it too. */
	int income[2][4];

	/* Spawn pool (stock spawn points near the base). */
	gentity_t *pool[2][VG_BP_MAX_POOL];
	int       poolN[2];

	/* Messages and logs once per selection / map. */
	int toldNosites;
	int toldStopwatch;
	int stopLogged;
	int stripMinesWarned;
	int strikesBlocked;

	/* Configstring. */
	char csSent[MAX_INFO_STRING];
	int  csAt;
	int  csDirty;

	vg_bp_client_t cl[MAX_CLIENTS];
} s_bp;

static char s_bpFileBuf[VG_BP_FILE_MAX];

/* ------------------------------------------------------------------ */
/* Settings and small helpers                                         */
/* ------------------------------------------------------------------ */

static int vg_BP_Get(int i)
{
	if (!s_bp.lastRead || level.time - s_bp.lastRead >= VG_BP_READ_MS || level.time < s_bp.lastRead)
	{
		int k;

		for (k = 0; k < VG_BP_NUM_SETTINGS; k++)
		{
			const vg_bp_setting_def_t *d = vg_BP_Setting(k);

			s_bp.set[k] = vg_BP_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		s_bp.lastRead = level.time ? level.time : 1;
	}
	return s_bp.set[i];
}

static void vg_BP_RegisterCvars(void)
{
	int i;

	/* Through the fun registry: archived, shown by vg_status, cup
	 * servers read the cup default, a map's .vgfun can set them
	 * (whitelist in g_vg_funmap_core.c). */
	for (i = 0; i < VG_BP_NUM_SETTINGS; i++)
	{
		const vg_bp_setting_def_t *d = vg_BP_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	vg_Fun_RegisterCvar(VG_BP_CVAR_WEAPON, VG_BP_DEF_WEAPON, CVAR_ARCHIVE);
}

static void vg_BP_ClearClient(int slot)
{
	Com_Memset(&s_bp.cl[slot], 0, sizeof(s_bp.cl[slot]));
	s_bp.cl[slot].saveMedic = -1;
}

static void vg_BP_Init(void)
{
	int i;

	/* qagame stays loaded over a map change: every map (and every
	 * map_restart) starts clean. The entities of the last map are gone
	 * with it (the engine frees them), so no pointer survives. */
	Com_Memset(&s_bp, 0, sizeof(s_bp));
	s_bp.mvp         = -1;
	s_bp.foundrySkin = -1;
	s_bp.source      = "none";
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_BP_ClearClient(i);
	}
	/* The bots half forgets the last map's goals too (Omni-bot loads
	 * the new map's own goals itself). */
	vg_BP_Bot_Reset();
}

/** VG_BP_TEAM_* of a connected player, 0 otherwise (spectators, connecting). */
static int vg_BP_Team(const gentity_t *e)
{
	if (!e || !e->inuse || !e->client || e->client->pers.connected != CON_CONNECTED)
	{
		return VG_BP_TEAM_NONE;
	}
	if (e->client->sess.sessionTeam == TEAM_AXIS)
	{
		return VG_BP_TEAM_AXIS;
	}
	return e->client->sess.sessionTeam == TEAM_ALLIES ? VG_BP_TEAM_ALLIES : VG_BP_TEAM_NONE;
}

/** The game's team_t of a VG_BP_TEAM_* (TEAM_FREE for none). */
static int vg_BP_GameTeam(int team)
{
	return team == VG_BP_TEAM_AXIS ? TEAM_AXIS : (team == VG_BP_TEAM_ALLIES ? TEAM_ALLIES : TEAM_FREE);
}

static int vg_BP_IsBot(const gentity_t *e)
{
	return (e->r.svFlags & SVF_BOT) ? 1 : 0;
}

static int vg_BP_InLimbo(const gentity_t *e)
{
	return e->client && (e->client->ps.pm_flags & PMF_LIMBO);
}

static int vg_BP_Alive(const gentity_t *e)
{
	return e->client && e->health > 0 && !vg_BP_InLimbo(e) && e->client->ps.pm_type != PM_DEAD;
}

static int vg_BP_Class(const gentity_t *e)
{
	return e->client ? e->client->ps.stats[STAT_PLAYER_CLASS] : -1;
}

/** The race runs (the clock or overtime): salvage, building, sabotage. */
static int vg_BP_Running(void)
{
	return s_bp.phase == VG_BP_PH_ACTIVE || s_bp.phase == VG_BP_PH_OVERTIME;
}

/** Whole seconds since the race started ("t=" of the log). */
static int vg_BP_Secs(void)
{
	return s_bp.raceStart ? (level.time - s_bp.raceStart) / 1000 : 0;
}

/** The mode is selected on a fun server. */
static int vg_BP_Selected(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_BP_MODE_NAME);
}

/** Should Blueprint run races now? */
static int vg_BP_CanRun(void)
{
	return vg_BP_Selected() && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       /* The stock LMS gametype has its own rounds (also refused by
	        * the framework flag); the Stopwatch gametype would replay the
	        * map with swapped teams after our race ended it - Blueprint's
	        * own stopwatch variant is a later phase (owner decision). */
	       && g_gametype.integer != GT_WOLF_LMS && g_gametype.integer != GT_WOLF_STOPWATCH;
}

/** The structure's stage count of the running race (latched at PREP:
 *  a cvar change in the middle must not leave a site above the top). */
static int vg_BP_Stages(void)
{
	return s_bp.S >= VG_BP_MIN_STAGES ? s_bp.S : vg_BP_Get(VG_BP_STAGES);
}

static void vg_BP_Dirty(void)
{
	s_bp.csDirty = 1;
}

/** A site's zone test for a point (radius from the layout). */
static int vg_BP_InSite(int side, const float *p, int margin)
{
	const vg_bp_point_t *pt = &s_bp.layout.site[side];

	return pt->set && vg_BP_InZone(pt->org, pt->radius, vg_BP_Get(VG_BP_ZONEHEIGHT), margin, p);
}

static int vg_BP_InFoundryZone(const float *p)
{
	const vg_bp_point_t *pt = &s_bp.layout.foundry;

	return pt->set && vg_BP_InZone(pt->org, pt->radius, vg_BP_Get(VG_BP_ZONEHEIGHT), 0, p);
}

/** The settings the core's build step needs, clamped. */
static void vg_BP_BuildCfg(vg_bp_build_cfg_t *cfg)
{
	cfg->stages     = vg_BP_Stages();
	cfg->cost       = vg_BP_Get(VG_BP_COST);
	cfg->coststep   = vg_BP_Get(VG_BP_COSTSTEP);
	cfg->buildtime  = vg_BP_Get(VG_BP_BUILDTIME);
	cfg->buildstep  = vg_BP_Get(VG_BP_BUILDSTEP);
	cfg->powerbuild = vg_BP_Get(VG_BP_POWERBUILD);
	cfg->powertime  = vg_BP_Get(VG_BP_POWERTIME);
	cfg->powercost  = vg_BP_Get(VG_BP_POWERCOST);
	cfg->builddecay = vg_BP_Get(VG_BP_BUILDDECAY);
}

/** Can the next stage of a site be built now (bank, no power-up)? */
static int vg_BP_SiteCanBuild(int side)
{
	return vg_BP_CanBuild(&s_bp.site[side], vg_BP_Stages(), vg_BP_Get(VG_BP_COST), vg_BP_Get(VG_BP_COSTSTEP),
	                      vg_BP_Get(VG_BP_POWERCOST), level.time);
}

/** Cost of the next stage of a site, -1 when there is none. */
static int vg_BP_NextCost(int side)
{
	int k = s_bp.site[side].level + 1;

	if (k > vg_BP_Stages() || s_bp.site[side].powerEnd)
	{
		return -1;
	}
	return vg_BP_StageCost(k, vg_BP_Stages(), vg_BP_Get(VG_BP_COST), vg_BP_Get(VG_BP_COSTSTEP), vg_BP_Get(VG_BP_POWERCOST));
}

/** Full progress of the next stage of a site ("ms * percent"). */
static int vg_BP_NextFull(int side)
{
	int k = s_bp.site[side].level + 1;

	if (k > vg_BP_Stages())
	{
		return 0;
	}
	return vg_BP_StageFull(k, vg_BP_Stages(), vg_BP_Get(VG_BP_BUILDTIME), vg_BP_Get(VG_BP_BUILDSTEP), vg_BP_Get(VG_BP_POWERBUILD));
}

/** 1 when an enemy explosion would sabotage this site now (bots, hint). */
static int vg_BP_Sabotageable(int side)
{
	const vg_bp_site_t *s = &s_bp.site[side];

	if (s->shieldEnd && level.time < s->shieldEnd)
	{
		return 0;
	}
	return s->level > vg_BP_Get(VG_BP_SABOTAGEFLOOR) || s->prog > 0 || vg_BP_Powering(s, level.time);
}

/* Salvage sources of s_bp.income (the "income" log line). */
#define VG_BP_INC_FOUNDRY  0   /* taken from the Foundry stock                  */
#define VG_BP_INC_OWN      1   /* from a pile of the own team                   */
#define VG_BP_INC_ENEMY    2   /* from a pile of the other team (a steal)       */
#define VG_BP_INC_KILLDROP 3   /* from a neutral pile: only kill drops are neutral */

/* ------------------------------------------------------------------ */
/* Messages, sounds, XP                                               */
/* ------------------------------------------------------------------ */

/** One game event for the cgame feed / command map ("vgbe", contract). */
static void vg_BP_Event(int ev, int team, int slot, int a, int b, int c)
{
	trap_SendServerCommand(-1, va("%s %d %d %d %d %d %d", VG_BP_EVENT_CMD, ev, team, slot, a, b, c));
	vg_BP_Dirty();
}

static void vg_BP_Cp(int slot, const char *text)
{
	if (slot >= 0 && slot < MAX_CLIENTS && !vg_BP_IsBot(&g_entities[slot]))
	{
		trap_SendServerCommand(slot, va("cp \"%s\" 1", text));
	}
}

/** Mode XP (on top of stock XP) through the stock skill system. */
static void vg_BP_Xp(int slot, int skill, int xp, const char *why)
{
	if (xp <= 0 || slot < 0 || slot >= MAX_CLIENTS || !g_entities[slot].client)
	{
		return;
	}
	G_AddSkillPoints(&g_entities[slot], (skillType_t)skill, (float)xp, why);
	s_bp.cl[slot].xp += xp;
}

/** Clamp a score value for the scoreboard contract. */
static int vg_BP_ScoreAdd(int v, int add, int max)
{
	v += add;
	return v > max ? max : (v < 0 ? 0 : v);
}

/* Each score field changes in both tallies, the race's and the map's. */
static void vg_BP_ScoreHauled(int slot, int n)
{
	s_bp.cl[slot].round.hauled = vg_BP_ScoreAdd(s_bp.cl[slot].round.hauled, n, VG_BP_SCORE_MAX);
	s_bp.cl[slot].map.hauled   = vg_BP_ScoreAdd(s_bp.cl[slot].map.hauled, n, VG_BP_SCORE_MAX);
}

static void vg_BP_ScoreBuilt(int slot, int mille)
{
	s_bp.cl[slot].round.builtMille = vg_BP_ScoreAdd(s_bp.cl[slot].round.builtMille, mille, VG_BP_SCORE_MAX_BUILT);
	s_bp.cl[slot].map.builtMille   = vg_BP_ScoreAdd(s_bp.cl[slot].map.builtMille, mille, VG_BP_SCORE_MAX_BUILT);
}

static void vg_BP_ScoreCount(int slot, int which)
{
	vg_bp_score_t *r = &s_bp.cl[slot].round, *m = &s_bp.cl[slot].map;

	switch (which)
	{
	case 0:
		r->sabotages = vg_BP_ScoreAdd(r->sabotages, 1, VG_BP_SCORE_MAX);
		m->sabotages = vg_BP_ScoreAdd(m->sabotages, 1, VG_BP_SCORE_MAX);
		break;
	case 1:
		r->captures = vg_BP_ScoreAdd(r->captures, 1, VG_BP_SCORE_MAX);
		m->captures = vg_BP_ScoreAdd(m->captures, 1, VG_BP_SCORE_MAX);
		break;
	case 2:
		r->saves = vg_BP_ScoreAdd(r->saves, 1, VG_BP_SCORE_MAX);
		m->saves = vg_BP_ScoreAdd(m->saves, 1, VG_BP_SCORE_MAX);
		break;
	default:
		r->defuses = vg_BP_ScoreAdd(r->defuses, 1, VG_BP_SCORE_MAX);
		m->defuses = vg_BP_ScoreAdd(m->defuses, 1, VG_BP_SCORE_MAX);
		break;
	}
}
#define VG_BP_SC_SABOTAGE 0
#define VG_BP_SC_CAPTURE  1
#define VG_BP_SC_SAVE     2
#define VG_BP_SC_DEFUSE   3

/* ------------------------------------------------------------------ */
/* Layout file (blueprint/<map>.vgbp, concept 2.7)                    */
/* ------------------------------------------------------------------ */

/** The map name as a safe file name part: [a-z0-9_.-], lower case (the
 *  Trickjump rule, so both modes name their files the same way). */
static void vg_BP_SetMapName(void)
{
	int i;

	Q_strncpyz(s_bp.map, level.rawmapname, sizeof(s_bp.map));
	for (i = 0; s_bp.map[i]; i++)
	{
		char ch = (char)tolower((unsigned char)s_bp.map[i]);

		s_bp.map[i] = ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '.') ? ch : '_';
	}
	if (!s_bp.map[0])
	{
		Q_strncpyz(s_bp.map, "unknown", sizeof(s_bp.map));
	}
}

static void vg_BP_LayoutPath(char *out, int size)
{
	Com_sprintf(out, size, "%s/%s%s", VG_BP_LAYOUT_DIR, s_bp.map, VG_BP_LAYOUT_EXT);
}

/**
 * @brief Read a file into s_bpFileBuf through the engine's file system:
 *        fs_homepath first, then the pk3s (a mapper or our own pk3 can
 *        ship a layout, an admin's local one wins - the Trickjump way).
 * @return its length, -1 when missing, -2 when too large
 */
static int vg_BP_ReadFile(const char *name)
{
	fileHandle_t f;
	int          len = trap_FS_FOpenFile(name, &f, FS_READ);

	if (len < 0 || !f)
	{
		return -1;
	}
	if (len >= (int)sizeof(s_bpFileBuf))
	{
		trap_FS_FCloseFile(f);
		return -2;
	}
	trap_FS_Read(s_bpFileBuf, len, f);
	trap_FS_FCloseFile(f);
	s_bpFileBuf[len] = '\0';
	return len;
}

/**
 * @brief Replace a file atomically: write "<name>.tmp", then rename it
 *        over the old one (the admin system's and Trickjump's pattern):
 *        a full disk or a crash in the middle leaves the old file intact.
 */
static int vg_BP_WriteFile(const char *name, const char *text, int len)
{
	fileHandle_t f;
	char         tmp[MAX_QPATH + 8];
	int          wrote;

	Com_sprintf(tmp, sizeof(tmp), "%s.tmp", name);
	if (trap_FS_FOpenFile(tmp, &f, FS_WRITE) < 0 || !f)
	{
		G_Printf("^1Blueprint: could not write %s (no permission?)\n", tmp);
		return 0;
	}
	wrote = trap_FS_Write(text, len, f);
	trap_FS_FCloseFile(f);
	if (wrote != len)
	{
		G_Printf("^1Blueprint: could not write %s (disk full?)\n", tmp);
		return 0;
	}
	trap_FS_Rename(tmp, name);
	return 1;
}

/**
 * @brief Where a layout that the file system found came from, for the
 *        "VG_BP: layout ... source=" log line only: "home" when the file
 *        exists in <fs_homepath>/<fs_game>/ (an admin's own layout, which
 *        wins over a shipped one), else "pk3". The engine has no call
 *        that tells a game module which search path served a file, so
 *        this asks the operating system directly (read-only, no data
 *        is taken from the file). "file" when fs_homepath is not set.
 */
static const char *vg_BP_FileSource(const char *path)
{
	char home[MAX_OSPATH], game[MAX_QPATH], full[MAX_OSPATH + MAX_QPATH * 2 + 4];
	FILE *fp;

	trap_Cvar_VariableStringBuffer("fs_homepath", home, sizeof(home));
	trap_Cvar_VariableStringBuffer("fs_game", game, sizeof(game));
	if (!home[0])
	{
		return "file";
	}
	if (!game[0])
	{
		Q_strncpyz(game, "etmain", sizeof(game));   /* BASEGAME (qcommon.h, not visible to qagame) */
	}
	Com_sprintf(full, sizeof(full), "%s/%s/%s", home, game, path);
	fp = fopen(full, "rb");
	if (fp)
	{
		fclose(fp);
		return "home";
	}
	return "pk3";
}

/** After every change of s_bp.layout: hash, validity, a new "vgb". */
static void vg_BP_LayoutChanged(void)
{
	s_bp.hash     = vg_BP_LayoutHash(&s_bp.layout);
	s_bp.layoutOk = vg_BP_LayoutOk(&s_bp.layout);
	vg_BP_HashHex(s_bp.hash, s_bp.hex);
	vg_BP_Dirty();
}

/**
 * @brief (Re)read the map's layout file and log what it holds (the
 *        "VG_BP: layout" contract line). Runs when the mode is selected,
 *        on /vg_bp_place reload, and when a vote asks whether the map
 *        has build sites (voteCheck). Never touches entities.
 */
static void vg_BP_LoadLayout(void)
{
	char path[MAX_QPATH];
	int  len, bad = 0;

	vg_BP_SetMapName();
	vg_BP_LayoutPath(path, sizeof(path));
	vg_BP_LayoutClear(&s_bp.layout);
	len = vg_BP_ReadFile(path);
	if (len >= 0)
	{
		(void)vg_BP_LayoutParse(s_bpFileBuf, &s_bp.layout, &bad);
	}
	s_bp.layoutBad    = bad;
	s_bp.source       = len >= 0 ? vg_BP_FileSource(path) : (len == -2 ? "toolarge" : "none");
	s_bp.layoutLoaded = 1;
	vg_BP_LayoutChanged();
	G_LogPrintf("VG_BP: layout map=%s file=%s source=%s layout=%s foundry=%d sites=%d bases=%d spawns=%d,%d cameras=%d extra=%d bad=%d ok=%d\n",
	            s_bp.map, path, s_bp.source, s_bp.hex, s_bp.layout.foundry.set,
	            s_bp.layout.site[0].set + s_bp.layout.site[1].set, s_bp.layout.base[0].set + s_bp.layout.base[1].set,
	            s_bp.layout.numSpawns[0], s_bp.layout.numSpawns[1], s_bp.layout.camera[0].set + s_bp.layout.camera[1].set,
	            s_bp.layout.numExtra, bad, s_bp.layoutOk);
}

/** Write s_bp.layout to the map's file (fs_homepath). 1 on success. */
static int vg_BP_SaveLayout(void)
{
	char path[MAX_QPATH];
	int  len;

	vg_BP_LayoutPath(path, sizeof(path));
	len = vg_BP_LayoutWrite(&s_bp.layout, s_bp.map, s_bpFileBuf, sizeof(s_bpFileBuf));
	if (len <= 0)
	{
		return 0;
	}
	if (!vg_BP_WriteFile(path, s_bpFileBuf, len))
	{
		return 0;
	}
	s_bp.source = "home";
	return 1;
}

/* ------------------------------------------------------------------ */
/* Runtime entities: anchors, Foundry dressing, stage pieces           */
/* ------------------------------------------------------------------ */

/**
 * @brief Is there room for n more entities? G_Spawn ends the server
 *        with an error when every slot is taken, so the mode checks
 *        first and simply shows less (no stage pieces, no pile) on a
 *        map that is that full. A margin of 32 stays for the map's own
 *        needs (missiles, corpses, temp entities).
 */
static int vg_BP_EntRoom(int n)
{
	int i, freeSlots;

	if (level.num_entities + n < ENTITYNUM_MAX_NORMAL - 64)
	{
		return 1;
	}
	freeSlots = ENTITYNUM_MAX_NORMAL - level.num_entities;
	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		if (!g_entities[i].inuse)
		{
			freeSlots++;
		}
	}
	return freeSlots >= n + 32;
}

/** Free configstring slots of one index range (models, skins): their
 *  overflow is a server error too (G_FindConfigstringIndex). */
static int vg_BP_CsRoom(int start, int max)
{
	char buf[MAX_QPATH];
	int  i, n = 0;

	for (i = 1; i < max; i++)
	{
		trap_GetConfigstring(start + i, buf, sizeof(buf));
		if (!buf[0])
		{
			n++;
		}
	}
	return n;
}

/**
 * @brief A model or skin index that never stops the server: the stock
 *        G_ModelIndex / G_SkinIndex call G_Error when the configstring
 *        range is full, and a full map would then crash on our first
 *        crate. An index that already exists is returned as it is; a
 *        new one is only made while at least two slots stay free (one
 *        for the map's own late registrations); otherwise 0 - an
 *        ET_GAMEMODEL with model 0 is not drawn (CG_General returns),
 *        skin 0 is the model's own skin. The race does not need any of
 *        them to work: the zones, the HUD and the bots use maths and
 *        the configstring, not the models.
 * @param reg    G_ModelIndex, G_SkinIndex or G_SoundIndex (the range
 *               start / max match)
 * @param offset what reg adds to the slot (G_SoundIndex: GAMESOUND_MAX)
 */
static int vg_BP_CsIndex(const char *name, int start, int max, int (*reg)(const char *), int offset)
{
	char buf[MAX_QPATH];
	int  i;

	if (!name || !name[0])
	{
		return 0;
	}
	/* The stock registration packs the range from 1 up (it stops at
	 * the first empty slot), so the same walk finds the name or the
	 * first free slot. */
	for (i = 1; i < max; i++)
	{
		trap_GetConfigstring(start + i, buf, sizeof(buf));
		if (!buf[0])
		{
			break;
		}
		if (!Q_stricmp(buf, name))
		{
			return i + offset;
		}
	}
	return max - i >= 2 ? reg(name) : 0;
}

static int vg_BP_ModelIdx(const char *name)
{
	return vg_BP_CsIndex(name, CS_MODELS, MAX_MODELS, G_ModelIndex, 0);
}

static int vg_BP_SkinIdx(const char *name)
{
	return vg_BP_CsIndex(name, CS_SKINS, MAX_CS_SKINS, G_SkinIndex, 0);
}

/** A loop sound index (0 = silent when the sound range is full). */
static int vg_BP_SoundIdx(const char *name)
{
	return vg_BP_CsIndex(name, CS_SOUNDS, MAX_SOUNDS, G_SoundIndex, GAMESOUND_MAX);
}

/** The floor under (x, y) near the height z (a point trace from 48
 *  above to 96 below); z itself when nothing is found there. */
static void vg_BP_Floor(float x, float y, float z, float *out)
{
	trace_t tr;
	vec3_t  a, b;

	VectorSet(a, x, y, z + 48.f);
	VectorSet(b, x, y, z - 96.f);
	trap_Trace(&tr, a, NULL, NULL, b, ENTITYNUM_NONE, MASK_SOLID);
	out[0] = x;
	out[1] = y;
	out[2] = (!tr.startsolid && !tr.allsolid && tr.fraction < 1.f) ? tr.endpos[2] : z;
}

/**
 * @brief One of the mode's model entities: ET_GAMEMODEL (cgame applies
 *        the skin from s.modelindex2, the scale from s.angles2 and the
 *        construction shader from s.powerups - CG_General), not solid
 *        (r.contents 0, stock traces pass through: MVP pieces never
 *        block a player, concept 2.8), linked so it is sent.
 * @param box half size of its bounds (culling; anchors get the zone)
 */
static gentity_t *vg_BP_Model(const char *classname, const char *model, const char *skin, const float *org, float yaw,
                              int scalePct, int box)
{
	gentity_t *e;
	vec3_t    o, a;
	float     sc = (float)scalePct / 100.f;

	if (!vg_BP_EntRoom(1))
	{
		return NULL;
	}
	e               = G_Spawn();
	e->classname    = classname;
	e->s.eType      = ET_GAMEMODEL;
	e->s.modelindex  = vg_BP_ModelIdx(model);
	e->s.modelindex2 = skin ? vg_BP_SkinIdx(skin) : 0;
	VectorSet(e->s.angles2, sc, sc, sc);
	VectorCopy(org, o);
	G_SetOrigin(e, o);
	VectorSet(a, 0.f, yaw, 0.f);
	G_SetAngle(e, a);
	VectorSet(e->r.mins, (float)-box, (float)-box, -8.f);
	VectorSet(e->r.maxs, (float)box, (float)box, (float)(box * 2));
	e->r.contents = 0;
	e->s.powerups = STATE_DEFAULT;
	trap_LinkEntity(e);
	return e;
}

static void vg_BP_Free(gentity_t **e)
{
	if (*e && (*e)->inuse)
	{
		G_FreeEntity(*e);
	}
	*e = NULL;
}

static void vg_BP_FreePieces(void)
{
	int side, i;

	for (side = 0; side < 2; side++)
	{
		for (i = 0; i < s_bp.numPieces[side]; i++)
		{
			vg_BP_Free(&s_bp.pieces[side][i].e);
		}
		s_bp.numPieces[side] = 0;
	}
	s_bp.piecesS = 0;
}

static void vg_BP_PileThink(gentity_t *self);

/** Every salvage pile on the map goes (STOP, PREP, a new layout). */
static void vg_BP_FreePiles(void)
{
	int i;

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *e = &g_entities[i];

		if (e->inuse && e->think == vg_BP_PileThink)
		{
			vg_BP_Bot_Pile(e, 0);
			G_FreeEntity(e);
		}
	}
}

/**
 * @brief Free every entity of the mode. The bot goals on the anchors go
 *        first (vg_BP_Bot_Remove: removed while the entities still
 *        exist; vg_BP_Bot_Frame gives them again to new anchors).
 */
static void vg_BP_FreeEntities(void)
{
	int i;

	if (s_bp.foundryEnt || s_bp.siteEnt[0] || s_bp.siteEnt[1])
	{
		vg_BP_Bot_Remove();
	}
	vg_BP_FreePieces();
	vg_BP_FreePiles();
	vg_BP_Free(&s_bp.foundryEnt);
	vg_BP_Free(&s_bp.standEnt);
	for (i = 0; i < 3; i++)
	{
		vg_BP_Free(&s_bp.rubbleEnt[i]);
		s_bp.rubbleVis[i] = -1;
	}
	vg_BP_Free(&s_bp.siteEnt[0]);
	vg_BP_Free(&s_bp.siteEnt[1]);
	s_bp.foundrySkin  = -1;
	s_bp.siteSound[0] = s_bp.siteSound[1] = -1;
	s_bp.numDyn       = 0;
}

/**
 * @brief An anchor's bounds: a small box at its floor point. Omni-bot
 *        puts a goal at r.currentOrigin + the centre of the bounds, so a
 *        zone-sized box would float the goal at mid-zone height; the
 *        zone itself is maths (vg_BP_InZone), the pliers build anywhere
 *        in it, and bots never need to touch the box.
 */
static void vg_BP_AnchorBounds(gentity_t *e)
{
	VectorSet(e->r.mins, -16.f, -16.f, 0.f);
	VectorSet(e->r.maxs, 16.f, 16.f, 32.f);
	trap_LinkEntity(e);
}

/**
 * @brief The stage pieces of both sites for a structure of S stages
 *        (the stage names, and so the pieces, depend on S). Spawned
 *        hidden; vg_BP_Visuals shows them by level. Skipped (the race
 *        still works, only less to see) when the map is short of model
 *        or skin indices - the validator warns about that too.
 */
static void vg_BP_SpawnPieces(int S)
{
	int side, k, i, n;

	vg_BP_FreePieces();
	s_bp.piecesS = S;
	if (vg_BP_CsRoom(CS_MODELS, MAX_MODELS) < VG_BP_CHK_MODELS_MIN || vg_BP_CsRoom(CS_SKINS, MAX_CS_SKINS) < 8)
	{
		G_LogPrintf("VG_BP: warning stage pieces off: too few free model or skin indices on this map\n");
		return;
	}
	for (side = 0; side < 2; side++)
	{
		const vg_bp_point_t *st = &s_bp.layout.site[side];
		float               yawRad = DEG2RAD((float)st->yaw), fw[2], lf[2];

		if (!st->set)
		{
			continue;
		}
		/* The site frame: forward along the site's facing, left 90
		 * degrees counter-clockwise (the piece table's offsets). */
		fw[0] = (float)cos(yawRad);
		fw[1] = (float)sin(yawRad);
		lf[0] = -fw[1];
		lf[1] = fw[0];
		for (k = 1; k < S; k++)
		{
			const vg_bp_piece_t *p = vg_BP_StagePieces(vg_BP_StageNameIdx(k, S), &n);

			for (i = 0; i < n && s_bp.numPieces[side] < VG_BP_MAX_SITE_PIECES; i++)
			{
				vg_bp_pent_t *pe = &s_bp.pieces[side][s_bp.numPieces[side]];
				float        org[3];

				vg_BP_Floor((float)st->org[0] + fw[0] * (float)p[i].ofs[0] + lf[0] * (float)p[i].ofs[1],
				            (float)st->org[1] + fw[1] * (float)p[i].ofs[0] + lf[1] * (float)p[i].ofs[1],
				            (float)st->org[2], org);
				org[2] += (float)p[i].ofs[2];
				pe->e = vg_BP_Model(VG_BP_CLASS_PIECE, p[i].model[side], p[i].skin[side], org,
				                    (float)(st->yaw + p[i].yaw), p[i].scale, 64);
				if (!pe->e)
				{
					return;   /* no entity room: show what exists */
				}
				pe->p      = &p[i];
				pe->k      = k;
				pe->idx[0] = pe->e->s.modelindex;
				pe->idx[1] = p[i].modelOn[side] ? vg_BP_ModelIdx(p[i].modelOn[side]) : 0;
				pe->idx[2] = p[i].modelDamaged[side] ? vg_BP_ModelIdx(p[i].modelDamaged[side]) : 0;
				pe->vis    = -1;
				pe->under  = 0;
				pe->variant = 0;
				pe->spin   = 0;
				pe->light  = 0;
				/* Hidden until vg_BP_Visuals shows it. */
				pe->e->r.svFlags |= SVF_NOCLIENT;
				s_bp.numPieces[side]++;
			}
		}
	}
}

/**
 * @brief The anchors (Foundry flag, both site flags) and the Foundry
 *        dressing (ammo stand, three rubble heaps showing the stock).
 *        The anchors are the bots' goal entities.
 */
static void vg_BP_SpawnEntities(void)
{
	const vg_bp_layout_t *l = &s_bp.layout;
	float                org[3];
	int                  side, i;

	vg_BP_FreeEntities();
	if (!s_bp.layoutOk)
	{
		return;
	}
	VectorSet(org, (float)l->foundry.org[0], (float)l->foundry.org[1], (float)l->foundry.org[2]);
	s_bp.foundryEnt = vg_BP_Model(VG_BP_CLASS_FOUNDRY, VG_BP_MDL_FLAG, VG_BP_SKIN_FLAG_NEUTRAL, org, 0.f, 100, 32);
	if (s_bp.foundryEnt)
	{
		vg_BP_AnchorBounds(s_bp.foundryEnt);
	}
	for (side = 0; side < 2; side++)
	{
		VectorSet(org, (float)l->site[side].org[0], (float)l->site[side].org[1], (float)l->site[side].org[2]);
		s_bp.siteEnt[side] = vg_BP_Model(VG_BP_CLASS_SITE, VG_BP_MDL_FLAG,
		                                 side == VG_BP_SIDE_AXIS ? VG_BP_SKIN_FLAG_AXIS : VG_BP_SKIN_FLAG_ALLIES, org,
		                                 (float)l->site[side].yaw, 100, 32);
		if (s_bp.siteEnt[side])
		{
			vg_BP_AnchorBounds(s_bp.siteEnt[side]);
			/* The team the site belongs to (bots, the hint text). */
			s_bp.siteEnt[side]->s.teamNum = vg_BP_GameTeam(vg_BP_SideTeam(side));
		}
	}
	/* Dressing: the ammo stand beside the flag and three rubble heaps
	 * around it; how many heaps show = how full the stock is. */
	vg_BP_Floor((float)(l->foundry.org[0] + VG_BP_STAND_OFS_X), (float)(l->foundry.org[1] + VG_BP_STAND_OFS_Y),
	            (float)l->foundry.org[2], org);
	s_bp.standEnt = vg_BP_Model(VG_BP_CLASS_DRESS, VG_BP_MDL_STAND, NULL, org, 180.f, 100, 48);
	for (i = 0; i < 3; i++)
	{
		static const char *const rubble[3] = { VG_BP_MDL_RUBBLE1, VG_BP_MDL_RUBBLE2, VG_BP_MDL_RUBBLE3 };
		float                    ang       = DEG2RAD(90.f + 120.f * (float)i);

		vg_BP_Floor((float)l->foundry.org[0] + (float)cos(ang) * VG_BP_RUBBLE_OFS,
		            (float)l->foundry.org[1] + (float)sin(ang) * VG_BP_RUBBLE_OFS, (float)l->foundry.org[2], org);
		s_bp.rubbleEnt[i] = vg_BP_Model(VG_BP_CLASS_DRESS, rubble[i], NULL, org, 60.f * (float)i, 100, 48);
		if (s_bp.rubbleEnt[i])
		{
			s_bp.rubbleEnt[i]->r.svFlags |= SVF_NOCLIENT;
		}
		s_bp.rubbleVis[i] = -1;
	}
	vg_BP_SpawnPieces(vg_BP_Stages());
}

/** Show / hide one entity (SVF_NOCLIENT: not sent to anybody). */
static void vg_BP_Show(gentity_t *e, int on)
{
	if (!e)
	{
		return;
	}
	if (on)
	{
		e->r.svFlags &= ~SVF_NOCLIENT;
	}
	else
	{
		e->r.svFlags |= SVF_NOCLIENT;
	}
}

/** Start / stop the yaw spin of a piece (s.apos TR_LINEAR, evaluated by cgame). */
static void vg_BP_Spin(gentity_t *e, float degPerSec, float baseYaw)
{
	e->s.apos.trTime = level.time;
	VectorSet(e->s.apos.trBase, 0.f, baseYaw, 0.f);
	if (degPerSec > 0.f)
	{
		e->s.apos.trType = TR_LINEAR;
		VectorSet(e->s.apos.trDelta, 0.f, degPerSec, 0.f);
	}
	else
	{
		e->s.apos.trType = TR_STATIONARY;
		VectorClear(e->s.apos.trDelta);
	}
}

/**
 * @brief The world look of the race, once per frame, only changed
 *        fields are written (each change costs one entity delta):
 *        the Foundry flag's skin = owner, rubble heaps = stock, stage
 *        pieces by level (built: solid; the next stage while it is
 *        being built: ET's construction shader; the rest hidden), the
 *        powered / damaged model variants, the radar spin, the power
 *        light and the site's loop sound (alarm while powering, the
 *        radar loop once online).
 */
static void vg_BP_Visuals(void)
{
	int side, i, S = s_bp.piecesS ? s_bp.piecesS : vg_BP_Stages();
	int skin, shown, stockMax = vg_BP_Get(VG_BP_STOCKMAX);

	if (s_bp.foundryEnt)
	{
		skin = s_bp.f.owner;
		if (skin != s_bp.foundrySkin)
		{
			s_bp.foundrySkin                 = skin;
			s_bp.foundryEnt->s.modelindex2 = vg_BP_SkinIdx(skin == VG_BP_TEAM_AXIS ? VG_BP_SKIN_FLAG_AXIS
			                                              : (skin == VG_BP_TEAM_ALLIES ? VG_BP_SKIN_FLAG_ALLIES : VG_BP_SKIN_FLAG_NEUTRAL));
		}
	}
	/* Heaps: none for an empty stock, all three at the cap. */
	shown = (s_bp.f.stock <= 0 || stockMax <= 0) ? 0 : (s_bp.f.stock * 3 + stockMax - 1) / stockMax;
	for (i = 0; i < 3; i++)
	{
		int on = i < shown ? 1 : 0;

		if (s_bp.rubbleEnt[i] && on != s_bp.rubbleVis[i])
		{
			s_bp.rubbleVis[i] = on;
			vg_BP_Show(s_bp.rubbleEnt[i], on);
		}
	}
	for (side = 0; side < 2; side++)
	{
		const vg_bp_site_t *s = &s_bp.site[side];
		int                state = vg_BP_SiteState(s, S, level.time);
		int                powering = state == VG_BP_SITE_POWERING, online = state == VG_BP_SITE_ONLINE;
		int                damaged = s_bp.damageUntil[side] && level.time < s_bp.damageUntil[side];
		int                snd, light;
		/* The victory camera (cgame, cg_vgBpHud bit 32) circles the
		 * winning site during the END banner, but it is only a client
		 * view: the snapshot still holds the entities of the player's
		 * own PVS. A player (or a spectator following one) at the other
		 * end of the map saw the camera circle an empty site (rig, radar:
		 * the structure appeared as soon as the viewer stood near the
		 * site). So the winning site's pieces go to every client while
		 * the race-end camera runs; SVF_BROADCAST only for these few
		 * entities and only for the END / MAPEND phase, then the normal
		 * PVS rule again. */
		int                bcast = (s_bp.phase == VG_BP_PH_END || s_bp.phase == VG_BP_PH_MAPEND)
		                           && s_bp.lastWinner == (side == VG_BP_SIDE_AXIS ? VG_BP_WIN_AXIS : VG_BP_WIN_ALLIES);

		for (i = 0; i < s_bp.numPieces[side]; i++)
		{
			vg_bp_pent_t *pe = &s_bp.pieces[side][i];
			int          built = pe->k <= s->level, under = !built && pe->k == s->level + 1 && s->prog > 0;
			int          vis = built || under, variant = 0, spin = 0, lit;

			if (!pe->e)
			{
				continue;
			}
			if (vis != pe->vis)
			{
				pe->vis = vis;
				vg_BP_Show(pe->e, vis);
			}
			if (bcast)
			{
				pe->e->r.svFlags |= SVF_BROADCAST;
			}
			else
			{
				pe->e->r.svFlags &= ~SVF_BROADCAST;
			}
			if (under != pe->under)
			{
				pe->under        = under;
				pe->e->s.powerups = under ? STATE_UNDERCONSTRUCTION : STATE_DEFAULT;
			}
			if (built && damaged && pe->idx[2])
			{
				variant = 2;
			}
			else if (built && (powering || online) && pe->idx[1])
			{
				variant = 1;
			}
			if (variant != pe->variant)
			{
				pe->variant        = variant;
				pe->e->s.modelindex = variant ? pe->idx[variant] : pe->idx[0];
			}
			if (built && (pe->p->flags & VG_BP_PF_SPIN))
			{
				spin = online ? 2 : (powering ? 1 : 0);
			}
			if (spin != pe->spin)
			{
				pe->spin = spin;
				vg_BP_Spin(pe->e, spin == 2 ? VG_BP_SPIN_ONLINE : (spin == 1 ? VG_BP_SPIN_POWERING : 0.f),
				           (float)(s_bp.layout.site[side].yaw + pe->p->yaw));
			}
			/* The power light: steady once online, pulsing (two
			 * intensities, 500 ms each) while the countdown runs. */
			lit = 0;
			if (built && (pe->p->flags & VG_BP_PF_LIGHT) && (powering || online))
			{
				lit = (online || ((level.time / 500) & 1) == 0) ? 2 : 1;
			}
			if (lit != pe->light)
			{
				pe->light = lit;
				light     = side == VG_BP_SIDE_AXIS ? VG_BP_LIGHT_AXIS : VG_BP_LIGHT_ALLIES;
				if (lit == 1)
				{
					light = (light & 0x00FFFFFF) | ((((light >> 24) & 0xFF) / 2) << 24);
				}
				pe->e->s.constantLight = lit ? light : 0;
			}
		}
		if (s_bp.siteEnt[side])
		{
			snd = online ? 2 : (powering ? 1 : 0);
			if (snd != s_bp.siteSound[side])
			{
				s_bp.siteSound[side]              = snd;
				s_bp.siteEnt[side]->s.loopSound = snd == 2 ? vg_BP_SoundIdx(VG_BP_SND_ONLINE)
				                                    : (snd == 1 ? vg_BP_SoundIdx(VG_BP_SND_ALARM) : 0);
			}
		}
	}
}

/* ------------------------------------------------------------------ */
/* Salvage piles (the dog-tag pattern, concept 2.2 "Piles")            */
/* ------------------------------------------------------------------ */

/** Lifetime end: the pile goes. Also the pile's identity (think ==
 *  vg_BP_PileThink), so no classname string compare is needed. */
static void vg_BP_PileThink(gentity_t *self)
{
	vg_BP_Bot_Pile(self, 0);
	G_FreeEntity(self);
}

/**
 * @brief Would a pile at this floor point be lost? Lava or slime at
 *        the floor, water deep enough to swim (40 units up), or an
 *        active trigger_hurt touching the pile's box (exact contact, like
 *        G_TouchTriggers). Such salvage goes back to the Foundry stock
 *        instead (concept 2.2 "Hazard"). "A spot nobody can reach" has
 *        no cheap test; a pile there simply expires (_droplife).
 */
static int vg_BP_PileHazard(const float *floor)
{
	int    touch[MAX_GENTITIES], n, k;
	vec3_t p, mins, maxs;

	VectorSet(p, floor[0], floor[1], floor[2] + 16.f);
	if (trap_PointContents(p, ENTITYNUM_NONE) & (CONTENTS_LAVA | CONTENTS_SLIME))
	{
		return 1;
	}
	p[2] = floor[2] + 40.f;
	if (trap_PointContents(p, ENTITYNUM_NONE) & CONTENTS_WATER)
	{
		return 1;
	}
	VectorSet(mins, floor[0] - 16.f, floor[1] - 16.f, floor[2]);
	VectorSet(maxs, floor[0] + 16.f, floor[1] + 16.f, floor[2] + 48.f);
	n = trap_EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
	for (k = 0; k < n; k++)
	{
		gentity_t *h = &g_entities[touch[k]];

		if (h->touch == hurt_touch && trap_EntityContact(mins, maxs, h))
		{
			return 1;
		}
	}
	return 0;
}

static void vg_BP_PileTouch(gentity_t *self, gentity_t *other, trace_t *trace);

/**
 * @brief Put n salvage on the floor at `at` (or give it back to the
 *        Foundry stock when the spot is a hazard).
 * @param slot    the player it came from (-1 = none), for the log and
 *                the dropper's short grace (he stands on it)
 * @param team    VG_BP_TEAM_* whose salvage it was (0 = a neutral kill
 *                drop): taking another team's pile is a "steal"
 * @param why     VG_BP_DROP_*
 * @param log     1 = the "drop" games.log line (the kill drop has its own)
 * @param graceMs how long the dropper cannot take it back
 */
static void vg_BP_DropPile(int slot, int team, int n, const float *at, int why, int log, int graceMs)
{
	trace_t   tr;
	vec3_t    start, end, mins = { -8.f, -8.f, 0.f }, maxs = { 8.f, 8.f, 8.f }, ground;
	gentity_t *pile, *oldest = NULL;
	int       i, count = 0, dropmax = vg_BP_Get(VG_BP_DROPMAX), hazard;

	if (n <= 0 || !vg_BP_Running())
	{
		return;
	}
	/* The ground under the spot (a carrier killed in the air drops it
	 * where he would land). No ground at all = the void: a hazard. */
	VectorCopy(at, start);
	VectorCopy(at, end);
	end[2] -= 4096.f;
	trap_Trace(&tr, start, mins, maxs, end, slot >= 0 ? slot : ENTITYNUM_NONE, MASK_SOLID | CONTENTS_PLAYERCLIP);
	if (tr.startsolid || tr.allsolid)
	{
		VectorCopy(start, tr.endpos);
		tr.fraction = 0.f;
	}
	VectorCopy(tr.endpos, ground);
	hazard = tr.fraction >= 1.f || vg_BP_PileHazard(ground);
	if (log || hazard)
	{
		G_LogPrintf("VG_BP: round=%d drop client=%d team=%s n=%d why=%s at=%d,%d,%d t=%d%s%s\n", s_bp.round, slot,
		            vg_BP_TeamWord(team), n, vg_BP_DropWord(hazard ? VG_BP_DROP_HAZARD : why), (int)ground[0], (int)ground[1],
		            (int)ground[2], vg_BP_Secs(), hazard ? " cause=" : "", hazard ? vg_BP_DropWord(why) : "");
	}
	if (hazard)
	{
		s_bp.f.stock += n;
		if (s_bp.f.stock > vg_BP_Get(VG_BP_STOCKMAX))
		{
			s_bp.f.stock = vg_BP_Get(VG_BP_STOCKMAX);
		}
		vg_BP_Dirty();
		return;
	}
	/* A pile of the same team close by takes it (two drops of one team
	 * at one spot, e.g. a second carrier downed beside the first, become
	 * one crate): fewer entities, one thing to pick up. Piles of
	 * different teams never merge: the take log and the steal event
	 * need the pile's team (a kill drop is neutral, team 0). */
	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *e = &g_entities[i];

		if (!e->inuse || e->think != vg_BP_PileThink)
		{
			continue;
		}
		count++;
		if (e->count2 == team && Q_fabs(e->r.currentOrigin[0] - ground[0]) < 48.f && Q_fabs(e->r.currentOrigin[1] - ground[1]) < 48.f
		    && Q_fabs(e->r.currentOrigin[2] - VG_BP_PILE_HOVER - ground[2]) < 32.f)
		{
			e->count     = e->count + n > 99 ? 99 : e->count + n;
			e->nextthink = level.time + vg_BP_Get(VG_BP_DROPLIFE) * 1000;
			return;
		}
		if (!oldest || e->spawnTime < oldest->spawnTime)
		{
			oldest = e;
		}
	}
	/* The cap: the oldest pile makes room (concept 2.2). */
	if (count >= dropmax && oldest)
	{
		vg_BP_Bot_Pile(oldest, 0);
		G_FreeEntity(oldest);
	}
	if (!vg_BP_EntRoom(1))
	{
		return;
	}
	pile            = G_Spawn();
	pile->classname = VG_BP_CLASS_PILE;
	pile->s.eType   = ET_GAMEMODEL;
	VectorSet(pile->s.angles2, VG_BP_PILE_SCALE / 100.f, VG_BP_PILE_SCALE / 100.f, VG_BP_PILE_SCALE / 100.f);
	pile->s.modelindex  = vg_BP_ModelIdx(VG_BP_MDL_CRATES);
	pile->s.modelindex2 = vg_BP_SkinIdx(VG_BP_SKIN_CRATES_NEUTRAL);
	pile->count         = n;
	pile->count2        = team;
	pile->s.otherEntityNum = slot >= 0 ? slot : ENTITYNUM_NONE;
	pile->timestamp     = slot >= 0 ? level.time + graceMs : 0;
	/* Hover, bob and spin exactly like a dog tag: the server never
	 * evaluates s.pos of an ET_GAMEMODEL, so r.currentOrigin (and the
	 * touch box) stays put while only the drawn crate moves. */
	ground[2] += VG_BP_PILE_HOVER;
	G_SetOrigin(pile, ground);
	pile->s.pos.trType     = TR_SINE;
	pile->s.pos.trTime     = level.time;
	pile->s.pos.trDuration = VG_BP_PILE_BOB_MS;
	VectorSet(pile->s.pos.trDelta, 0.f, 0.f, VG_BP_PILE_BOB_AMP);
	pile->s.apos.trType = TR_LINEAR;
	pile->s.apos.trTime = level.time;
	VectorSet(pile->s.apos.trBase, 0.f, (float)(rand() % 360), 0.f);
	VectorSet(pile->s.apos.trDelta, 0.f, VG_BP_PILE_SPIN, 0.f);
	VectorCopy(pile->s.apos.trBase, pile->r.currentAngles);
	/* Pick-up box: ground -8 .. ground +32, a little wider than the crate. */
	VectorSet(pile->r.mins, -20.f, -20.f, -8.f - VG_BP_PILE_HOVER);
	VectorSet(pile->r.maxs, 20.f, 20.f, 32.f - VG_BP_PILE_HOVER);
	pile->r.contents = CONTENTS_TRIGGER;
	pile->touch      = vg_BP_PileTouch;
	pile->think      = vg_BP_PileThink;
	pile->nextthink  = level.time + vg_BP_Get(VG_BP_DROPLIFE) * 1000;
	trap_LinkEntity(pile);
	vg_BP_Bot_Pile(pile, 1);
}

/** The text a player gets when he cannot take more (at most every 3 s). */
static void vg_BP_FullMsg(int slot)
{
	vg_bp_client_t *c = &s_bp.cl[slot];

	if (level.time < c->nextFullMsg || vg_BP_IsBot(&g_entities[slot]))
	{
		return;
	}
	c->nextFullMsg = level.time + 3000;
	vg_BP_Cp(slot, vg_Tr("You can carry at most %d salvage", vg_BP_Get(VG_BP_CARRY)));
}

/** Somebody walks over a pile: he takes what he can carry. Anyone on a
 *  team may (mates recover, enemies steal - concept 2.2). */
static void vg_BP_PileTouch(gentity_t *self, gentity_t *other, trace_t *trace)
{
	int            slot, team, take;
	vg_bp_client_t *c;

	(void)trace;
	if (!vg_BP_Running() || !other || !other->client || !vg_BP_Alive(other))
	{
		return;
	}
	team = vg_BP_Team(other);
	if (!team)
	{
		return;
	}
	slot = (int)(other - g_entities);
	if (slot == self->s.otherEntityNum && level.time < self->timestamp)
	{
		return;   /* the dropper stands on it: let it lie for a moment */
	}
	c    = &s_bp.cl[slot];
	take = vg_BP_CanTake(c->carried, vg_BP_Get(VG_BP_CARRY), self->count);
	if (take <= 0)
	{
		vg_BP_FullMsg(slot);
		return;
	}
	if (!c->carried)
	{
		c->carrySince = level.time;
	}
	c->carried  += take;
	self->count -= take;
	s_bp.income[vg_BP_TeamSide(team)][!self->count2 ? VG_BP_INC_KILLDROP : (self->count2 == team ? VG_BP_INC_OWN : VG_BP_INC_ENEMY)]
	    += take;
	G_LogPrintf("VG_BP: round=%d take client=%d team=%s n=%d pileteam=%s t=%d\n", s_bp.round, slot, vg_BP_TeamWord(team), take,
	            vg_BP_TeamWord(self->count2), vg_BP_Secs());
	if (self->count2 && self->count2 != team)
	{
		vg_BP_Event(VG_BP_EV_STEAL, team, slot, 0, take, 0);
	}
	vg_BP_Dirty();
	if (self->count <= 0)
	{
		vg_BP_Bot_Pile(self, 0);
		G_FreeEntity(self);
	}
}

/* ------------------------------------------------------------------ */
/* Players                                                            */
/* ------------------------------------------------------------------ */

/** Forget a player's carried salvage and build work (it was dropped). */
static void vg_BP_ClearCarry(vg_bp_client_t *c)
{
	c->carried    = 0;
	c->carrySince = 0;
}

/**
 * @brief Per frame while the mode runs (WAIT and later): the hauler
 *        state machine of concept 2.4 "Player / hauler". Positions and
 *        zone flags for the Foundry, deliveries and building; the
 *        respawn clock (downAt); drops on limbo / team change; the
 *        "salvage is safe" revive; the forced limbo at the respawn
 *        time (a downed carrier cannot hold his body hostage).
 */
static void vg_BP_TrackPlayers(void)
{
	int i, running = vg_BP_Running(), respawn = vg_BP_Get(VG_BP_RESPAWN);

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t      *e = &g_entities[i];
		vg_bp_client_t *c = &s_bp.cl[i];
		int            t  = vg_BP_Team(e), st, prev = c->st;

		if (c->team && t != c->team)
		{
			/* Team change or a move to the spectators: the salvage
			 * stays on this side as a pile at the last position. */
			if (c->carried > 0)
			{
				vg_BP_DropPile(i, c->team, c->carried, c->pos, VG_BP_DROP_TEAM, 1, 0);
			}
			vg_BP_ClearCarry(c);
			c->work = c->charged = 0;
			c->downAt = 0;
			prev      = VG_BP_PL_NONE;
		}
		if (!t)
		{
			c->st = VG_BP_PL_NONE;
			c->team = 0;
			c->inFoundry = c->inOwnSite = c->inEnemySite = 0;
			continue;
		}
		if (vg_BP_InLimbo(e))
		{
			st = VG_BP_PL_LIMBO;
		}
		else if (e->health <= 0 || e->client->ps.pm_type == PM_DEAD)
		{
			st = VG_BP_PL_DOWNED;
		}
		else
		{
			st = VG_BP_PL_ALIVE;
		}

		/* The respawn time: a downed player whose time is up goes to
		 * limbo (and so drops what he carries, just below). */
		if (running && st == VG_BP_PL_DOWNED && respawn >= 0 && c->downAt && level.time >= c->downAt + respawn * 1000)
		{
			limbo(e, qtrue);
			st = vg_BP_InLimbo(e) ? VG_BP_PL_LIMBO : st;
		}

		if (st == VG_BP_PL_DOWNED && prev != VG_BP_PL_DOWNED)
		{
			c->downAt = level.time ? level.time : 1;   /* the respawn clock starts at the first health <= 0 */
		}
		else if (st == VG_BP_PL_LIMBO && prev != VG_BP_PL_LIMBO)
		{
			if ((prev == VG_BP_PL_DOWNED || prev == VG_BP_PL_ALIVE) && c->carried > 0)
			{
				/* Tap-out, the respawn time, a gib: the body's salvage
				 * lies where the body was. */
				vg_BP_DropPile(i, c->team ? c->team : t, c->carried, c->pos, VG_BP_DROP_LIMBO, 1, 0);
			}
			vg_BP_ClearCarry(c);
			if (prev != VG_BP_PL_DOWNED)
			{
				/* Into limbo without a body we saw (a team join, a
				 * switch, a gib in one frame): the clock starts now. */
				c->downAt = level.time ? level.time : 1;
			}
		}
		else if (st == VG_BP_PL_ALIVE && prev != VG_BP_PL_ALIVE)
		{
			c->aliveSince = level.time;
			if (prev == VG_BP_PL_DOWNED && running && c->carried > 0)
			{
				/* Revived with salvage on him: a medic saved it. */
				int medic = c->saveMedic;

				vg_BP_Cp(i, vg_Tr("Your salvage is safe"));
				if (medic >= 0 && medic < MAX_CLIENTS && medic != i && level.time - c->saveAt < 2000 && g_entities[medic].client)
				{
					vg_BP_Xp(medic, SK_FIRST_AID, vg_BP_Get(VG_BP_XP_SAVE), VG_N_("blueprint salvage saved"));
					vg_BP_ScoreCount(medic, VG_BP_SC_SAVE);
					G_LogPrintf("VG_BP: round=%d save medic=%d client=%d n=%d t=%d\n", s_bp.round, medic, i, c->carried,
					            vg_BP_Secs());
				}
			}
			c->downAt    = 0;
			c->saveMedic = -1;
		}
		if (st == VG_BP_PL_ALIVE || st == VG_BP_PL_DOWNED)
		{
			VectorCopy(e->r.currentOrigin, c->pos);
		}
		c->st   = st;
		c->team = t;
		/* Zone flags of this frame. Disguised covert ops never count in
		 * the Foundry: the meter would move with no visible enemy. */
		c->inFoundry = st == VG_BP_PL_ALIVE && !e->client->ps.powerups[PW_OPS_DISGUISED] && vg_BP_InFoundryZone(c->pos);
		c->inOwnSite = st == VG_BP_PL_ALIVE && vg_BP_InSite(vg_BP_TeamSide(t), c->pos, 0);
		c->inEnemySite = st == VG_BP_PL_ALIVE && vg_BP_InSite(vg_BP_TeamSide(vg_BP_OtherTeam(t)), c->pos, 0);
	}
}

/* ------------------------------------------------------------------ */
/* The Foundry (concept 2.2 "The Foundry", 2.5)                        */
/* ------------------------------------------------------------------ */

/** The catch-up bonus the Foundry owner's production runs with now. */
static int vg_BP_OwnerBonus(void)
{
	int owner = s_bp.f.owner, side;

	if (owner != VG_BP_TEAM_AXIS && owner != VG_BP_TEAM_ALLIES)
	{
		return 0;
	}
	side = vg_BP_TeamSide(owner);
	return vg_BP_CatchupBonus(s_bp.site[side].level, s_bp.site[!side].level, vg_BP_Get(VG_BP_CATCHUP), vg_BP_Get(VG_BP_CATCHUPMAX));
}

/**
 * @brief One frame of the Foundry: presence, meter, ownership,
 *        production (the core's vg_BP_FoundryStep), the catch-up
 *        notices and the round-robin pickups of the owner team.
 */
static void vg_BP_FoundryFrame(int dt)
{
	int  axisIn = 0, alliesIn = 0, i, ev, bonus, prevOwner = s_bp.f.owner;
	int  carry = vg_BP_Get(VG_BP_CARRY), ready[MAX_CLIENTS];
	char by[256];

	for (i = 0; i < level.maxclients; i++)
	{
		if (s_bp.cl[i].inFoundry)
		{
			if (s_bp.cl[i].team == VG_BP_TEAM_AXIS)
			{
				axisIn = 1;
			}
			else if (s_bp.cl[i].team == VG_BP_TEAM_ALLIES)
			{
				alliesIn = 1;
			}
		}
	}
	ev = vg_BP_FoundryStep(&s_bp.f, dt, axisIn, alliesIn, vg_BP_Get(VG_BP_CAPTURETIME), vg_BP_Get(VG_BP_CAPTUREDECAY),
	                       vg_BP_Get(VG_BP_CONTESTPAUSE), vg_BP_Get(VG_BP_TICK), vg_BP_Get(VG_BP_STOCKMAX), vg_BP_OwnerBonus());
	if (ev & VG_BP_FEV_NEUTRAL)
	{
		s_bp.lastOwner = prevOwner;
		G_LogPrintf("VG_BP: round=%d foundry owner=none prev=%s by=- t=%d\n", s_bp.round, vg_BP_TeamWord(prevOwner), vg_BP_Secs());
		vg_BP_Event(VG_BP_EV_NEUTRAL, prevOwner, -1, 0, 0, 0);
	}
	if (ev & VG_BP_FEV_CAPTURED)
	{
		int owner = s_bp.f.owner, n = 0, first = -1;

		by[0] = '\0';
		for (i = 0; i < level.maxclients; i++)
		{
			if (s_bp.cl[i].inFoundry && s_bp.cl[i].team == owner)
			{
				Q_strcat(by, sizeof(by), va(n ? ",%d" : "%d", i));
				if (first < 0)
				{
					first = i;
				}
				n++;
				vg_BP_Xp(i, SK_BATTLE_SENSE, vg_BP_Get(VG_BP_XP_CAPTURE), VG_N_("blueprint Foundry captured"));
				vg_BP_ScoreCount(i, VG_BP_SC_CAPTURE);
			}
		}
		G_LogPrintf("VG_BP: round=%d foundry owner=%s prev=%s by=%s t=%d\n", s_bp.round, vg_BP_TeamWord(owner),
		            vg_BP_TeamWord(s_bp.lastOwner), n ? by : "-", vg_BP_Secs());
		s_bp.lastOwner = owner;
		vg_BP_Event(VG_BP_EV_CAPTURE, owner, first, n, 0, 0);
	}
	/* The catch-up notice: once when a bonus starts or changes, for the
	 * team whose Foundry runs it (only the owner ever has one). */
	bonus = vg_BP_OwnerBonus();
	for (i = 0; i < 2; i++)
	{
		int team = vg_BP_SideTeam(i), b = (s_bp.f.owner == team) ? bonus : 0;

		if (b != s_bp.catchupShown[i])
		{
			s_bp.catchupShown[i] = b;
			if (b > 0)
			{
				G_LogPrintf("VG_BP: round=%d catchup team=%s behind=%d bonus=%d t=%d\n", s_bp.round, vg_BP_TeamWord(team),
				            s_bp.site[!i].level - s_bp.site[i].level, b, vg_BP_Secs());
				vg_BP_Event(VG_BP_EV_CATCHUP, team, -1, b, 0, 0);
			}
			vg_BP_Dirty();
		}
	}
	/* Pickups: every present player of the owner team below the carry
	 * cap whose pickupms passed takes one per frame, round-robin while
	 * the stock lasts (vg_BP_PickupNext), so two takers share a short
	 * stock fairly. The other team never takes from the stock. */
	if (s_bp.f.owner && s_bp.f.stock > 0)
	{
		for (i = 0; i < level.maxclients; i++)
		{
			vg_bp_client_t *c = &s_bp.cl[i];

			ready[i] = c->inFoundry && c->team == s_bp.f.owner && c->carried < carry && level.time >= c->nextPick;
			if (c->inFoundry && c->team == s_bp.f.owner && c->carried >= carry)
			{
				vg_BP_FullMsg(i);
			}
		}
		while (s_bp.f.stock > 0)
		{
			int            pick = vg_BP_PickupNext(ready, level.maxclients, &s_bp.pickLast);
			vg_bp_client_t *c;

			if (pick < 0)
			{
				break;
			}
			c = &s_bp.cl[pick];
			if (!c->carried)
			{
				c->carrySince = level.time;
			}
			c->carried++;
			s_bp.f.stock--;
			s_bp.income[vg_BP_TeamSide(c->team)][VG_BP_INC_FOUNDRY]++;
			c->nextPick = level.time + vg_BP_Get(VG_BP_PICKUPMS);
			ready[pick] = 0;
		}
	}
}

/* ------------------------------------------------------------------ */
/* Deliveries and carry timeouts                                      */
/* ------------------------------------------------------------------ */

static void vg_BP_Deliveries(void)
{
	int i, timeout = vg_BP_Get(VG_BP_CARRYTIMEOUT);

	for (i = 0; i < level.maxclients; i++)
	{
		vg_bp_client_t *c = &s_bp.cl[i];
		int            side, n;

		if (c->st != VG_BP_PL_ALIVE || c->carried <= 0)
		{
			continue;
		}
		if (c->inOwnSite)
		{
			/* Everything at once into the team's bank. */
			side = vg_BP_TeamSide(c->team);
			n    = c->carried;
			s_bp.site[side].bank = s_bp.site[side].bank + n > 99999 ? 99999 : s_bp.site[side].bank + n;
			vg_BP_ClearCarry(c);
			vg_BP_Xp(i, SK_BATTLE_SENSE, vg_BP_Get(VG_BP_XP_HAUL) * n, VG_N_("blueprint salvage delivered"));
			vg_BP_ScoreHauled(i, n);
			s_bp.totHauled += n;
			G_LogPrintf("VG_BP: round=%d deliver client=%d team=%s n=%d bank=%d t=%d\n", s_bp.round, i, vg_BP_TeamWord(c->team), n,
			            s_bp.site[side].bank, vg_BP_Secs());
			vg_BP_Event(VG_BP_EV_DELIVER, c->team, i, n, s_bp.site[side].bank, 0);
		}
		else if (vg_BP_CarryTimedOut(c->carrySince, level.time, timeout))
		{
			/* Held too long: it drops at his feet. He may take it back
			 * only after 10 s, so an idle carrier does not simply pick
			 * it up again and block his team for another round. */
			n = c->carried;
			vg_BP_ClearCarry(c);
			vg_BP_DropPile(i, c->team, n, c->pos, VG_BP_DROP_TIMEOUT, 1, 10000);
			vg_BP_Cp(i, vg_Tr("You held the salvage too long - it dropped"));
			vg_BP_Dirty();
		}
	}
}

/* ------------------------------------------------------------------ */
/* Sites: building, charge, completion, supply                         */
/* ------------------------------------------------------------------ */

/** level.engineerChargeTime of a team, clamped for the core's bounds. */
static int vg_BP_ChargeTime(int team)
{
	int t = level.engineerChargeTime[vg_BP_GameTeam(team) - 1];

	return t < 1 ? 1 : (t > 120000 ? 120000 : t);
}

/** The stock charge-bar rule (ReadyToConstruct): any charge left now? */
static int vg_BP_HasCharge(const gentity_t *e, int chargeTime)
{
	int wt = e->client->ps.classWeaponTime;

	if (wt + chargeTime < level.time)
	{
		wt = level.time - chargeTime;
	}
	return wt < level.time;
}

/** Forget the build work of a team's players (completion, sabotage). */
static void vg_BP_ResetWork(int team)
{
	int i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (s_bp.cl[i].team == team)
		{
			s_bp.cl[i].work    = 0;
			s_bp.cl[i].charged = 0;
		}
	}
}

/**
 * @brief A stage (or the power-on arm) of a site completed: every
 *        engineer of the team who worked on it gets his per-mille share
 *        on the scoreboard and, with >= 20 %, the build XP.
 * @param by  "slot:mille,..." for the log
 * @return the slot with the largest share (-1 none)
 */
static int vg_BP_CreditBuilders(int team, int full, char *by, int size)
{
	int i, best = -1, bestWork = 0, n = 0;

	by[0] = '\0';
	for (i = 0; i < level.maxclients; i++)
	{
		vg_bp_client_t *c = &s_bp.cl[i];
		int            mille;

		if (c->team != team || c->work <= 0)
		{
			continue;
		}
		mille = vg_BP_ProgMille(c->work, full);
		Q_strcat(by, size, va(n ? ",%d:%d" : "%d:%d", i, mille));
		n++;
		vg_BP_ScoreBuilt(i, mille);
		if (vg_BP_BuildXpShare(c->work, full))
		{
			vg_BP_Xp(i, SK_EXPLOSIVES_AND_CONSTRUCTION, vg_BP_Get(VG_BP_XP_BUILD), VG_N_("blueprint stage built"));
		}
		if (c->work > bestWork)
		{
			bestWork = c->work;
			best     = i;
		}
	}
	if (!n)
	{
		Q_strncpyz(by, "-", size);
	}
	return best;
}

static void vg_BP_EndRace(int winner, int reason);

/**
 * @brief One frame of one site: the builders the pliers hook flagged
 *        (engineer, alive, inside, used the pliers in the last 150 ms,
 *        charge left; the first _buildmax count), the build step of the
 *        core, each builder's share and drift-free charge use (the
 *        stock bar drains), the construction sound and text, and the
 *        completions.
 */
static void vg_BP_SiteFrame(int side, int dt)
{
	vg_bp_site_t      *s = &s_bp.site[side];
	vg_bp_build_cfg_t cfg;
	int               team = vg_BP_SideTeam(side), builders[MAX_CLIENTS], n = 0, i, factor, share, r, full, k;
	int               chargeTime = vg_BP_ChargeTime(team), buildmax = vg_BP_Get(VG_BP_BUILDMAX);
	char              by[256];

	vg_BP_BuildCfg(&cfg);
	k    = s->level + 1;
	full = vg_BP_NextFull(side);
	if (vg_BP_SiteCanBuild(side))
	{
		for (i = 0; i < level.maxclients && n < buildmax; i++)
		{
			vg_bp_client_t *c = &s_bp.cl[i];
			gentity_t      *e = &g_entities[i];

			if (c->team == team && c->st == VG_BP_PL_ALIVE && c->inOwnSite && vg_BP_Class(e) == PC_ENGINEER && c->pliersAt
			    && level.time - c->pliersAt <= VG_BP_PLIERS_MS && vg_BP_HasCharge(e, chargeTime))
			{
				builders[n++] = i;
			}
		}
	}
	factor = vg_BP_BuildFactor(n, vg_BP_Get(VG_BP_BUILDSTACK), buildmax, vg_BP_Supplied(s, level.time), vg_BP_Get(VG_BP_SUPPLYBOOST));
	if (n > 0)
	{
		if (!s_bp.stageStart[side])
		{
			s_bp.stageStart[side] = level.time;
		}
		/* Shares and charge before the step: the step may complete the
		 * stage, and the completion credits this frame's work too. */
		share = vg_BP_BuilderShare(dt, factor, n);
		for (i = 0; i < n; i++)
		{
			vg_bp_client_t *c = &s_bp.cl[builders[i]];
			gentity_t      *e = &g_entities[builders[i]];
			int            skilled, chargeFull, target, wt;

			c->work   += share;
			skilled    = BG_IsSkillAvailable(e->client->sess.skill, SK_EXPLOSIVES_AND_CONSTRUCTION, SK_ENGINEER_STAMINA) ? 1 : 0;
			chargeFull = vg_BP_ChargeFull(chargeTime, vg_BP_Get(VG_BP_CHARGECOST), skilled);
			target     = vg_BP_ChargeTarget(c->work, full, chargeFull);
			/* The stock bar arithmetic of ReadyToConstruct: a full bar
			 * is "chargeTime ago", using charge moves the time forward. */
			wt = e->client->ps.classWeaponTime;
			if (wt + chargeTime < level.time)
			{
				wt = level.time - chargeTime;
			}
			e->client->ps.classWeaponTime = wt + (target - c->charged);
			c->charged                    = target;
			/* Stock feedback: the construction sound (every 4 s, its
			 * length, the stock timer) and the spam-limited centre text. */
			if (!e->client->constructSoundTime || level.time > e->client->constructSoundTime)
			{
				G_AddEvent(e, EV_GENERAL_SOUND, GAMESOUND_WORLD_BUILD);
				e->client->constructSoundTime = level.time + 4000;
			}
			if (!vg_BP_IsBot(e))
			{
				G_PrintClientSpammyCenterPrint(builders[i], "Constructing...");
			}
		}
	}
	r = vg_BP_BuildStep(s, &cfg, dt, factor, level.time);
	if (r == VG_BP_BUILD_STAGE)
	{
		int top = vg_BP_CreditBuilders(team, full, by, sizeof(by)), S = vg_BP_Stages();

		G_LogPrintf("VG_BP: round=%d build team=%s stage=%d name=%s by=%s bank=%d dur=%d t=%d\n", s_bp.round, vg_BP_TeamWord(team), k,
		            vg_BP_NameWord(vg_BP_StageNameIdx(k, S)), by, s->bank,
		            s_bp.stageStart[side] ? (level.time - s_bp.stageStart[side]) / 1000 : 0, vg_BP_Secs());
		vg_BP_Event(VG_BP_EV_STAGE, team, top, vg_BP_StageNameIdx(k, S), s->level, S);
		s_bp.totStages++;
		s_bp.stageStart[side] = 0;
		vg_BP_ResetWork(team);
	}
	else if (r == VG_BP_BUILD_ARMED || r == VG_BP_BUILD_WON)
	{
		int top = vg_BP_CreditBuilders(team, full, by, sizeof(by)), secs = vg_BP_Get(VG_BP_POWERTIME), j;

		G_LogPrintf("VG_BP: round=%d powerup team=%s by=%d ends=%d t=%d\n", s_bp.round, vg_BP_TeamWord(team), top,
		            s_bp.raceStart ? (s->powerEnd - s_bp.raceStart) / 1000 : 0, vg_BP_Secs());
		vg_BP_Event(VG_BP_EV_POWERUP, team, top, secs, 0, 0);
		s_bp.totPowerups++;
		s_bp.stageStart[side] = 0;
		vg_BP_ResetWork(team);
		/* The big warning as a centre print to every human on a team
		 * (the feed line comes from the cgame; a player who switched
		 * the feed off must still see this one). */
		if (r == VG_BP_BUILD_ARMED)
		{
			for (j = 0; j < level.maxclients; j++)
			{
				int t = vg_BP_Team(&g_entities[j]);

				if (!t || vg_BP_IsBot(&g_entities[j]))
				{
					continue;
				}
				if (t == team)
				{
					vg_BP_Cp(j, vg_Tr("Powering up - defend your build site for %d seconds!", secs));
				}
				else if (team == VG_BP_TEAM_AXIS)
				{
					vg_BP_Cp(j, vg_Tr("^1The Axis are powering up!^7 %d seconds to stop them", secs));
				}
				else
				{
					vg_BP_Cp(j, vg_Tr("^1The Allies are powering up!^7 %d seconds to stop them", secs));
				}
			}
		}
		else
		{
			vg_BP_EndRace(team == VG_BP_TEAM_AXIS ? VG_BP_WIN_AXIS : VG_BP_WIN_ALLIES, VG_BP_R_POWERON);
		}
	}
	if (r != VG_BP_BUILD_NONE)
	{
		vg_BP_Dirty();
	}
}

/**
 * @brief Field-ops supply: a landed ammo pack of a field op inside his
 *        own team's site is absorbed (the site builds faster for a
 *        while). Enemy packs and packs outside stay normal packs.
 */
static void vg_BP_SupplyScan(void)
{
	int i;

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *e = &g_entities[i];
		int       team, side, slot;

		if (!e->inuse || e->s.eType != ET_ITEM || !e->item || e->item->giType != IT_WEAPON || e->item->giWeapon != WP_AMMO)
		{
			continue;
		}
		if (e->s.pos.trType != TR_STATIONARY && e->s.pos.trType != TR_GRAVITY_PAUSED)
		{
			continue;   /* still flying */
		}
		if (!e->parent || !e->parent->client || vg_BP_Class(e->parent) != PC_FIELDOPS)
		{
			continue;
		}
		team = vg_BP_Team(e->parent);
		if (!team)
		{
			continue;
		}
		side = vg_BP_TeamSide(team);
		if (!vg_BP_InSite(side, e->r.currentOrigin, 0)
		    || !vg_BP_Supply(&s_bp.site[side], level.time, vg_BP_Get(VG_BP_SUPPLYTIME), vg_BP_Get(VG_BP_SUPPLYCAP)))
		{
			continue;
		}
		slot = (int)(e->parent - g_entities);
		G_LogPrintf("VG_BP: round=%d supply team=%s client=%d until=%d t=%d\n", s_bp.round, vg_BP_TeamWord(team), slot,
		            s_bp.raceStart ? (s_bp.site[side].supplyEnd - s_bp.raceStart) / 1000 : 0, vg_BP_Secs());
		vg_BP_Event(VG_BP_EV_SUPPLIED, team, slot, vg_BP_Get(VG_BP_SUPPLYBOOST), (s_bp.site[side].supplyEnd - level.time) / 1000, 0);
		G_FreeEntity(e);
	}
}

/* ------------------------------------------------------------------ */
/* Sabotage and dynamite                                              */
/* ------------------------------------------------------------------ */

/** VG_BP_TEAM_* of a missile (its s.teamNum is the planter's team_t). */
static int vg_BP_MissileTeam(const gentity_t *m)
{
	return m->s.teamNum == TEAM_AXIS ? VG_BP_TEAM_AXIS : (m->s.teamNum == TEAM_ALLIES ? VG_BP_TEAM_ALLIES : VG_BP_TEAM_NONE);
}

/**
 * @brief The framework's explosion hook (G_ExplodeMissile, before the
 *        splash damage): an enemy satchel or ARMED dynamite exploding
 *        inside a site (+ _sabotagemargin) sabotages it (concept 2.2
 *        "Sabotage"). Every other explosive never does.
 */
static void vg_BP_Explosion(gentity_t *missile, gentity_t *attacker, const float *origin, int mod)
{
	int          tool, team, victim, side, r, aborted = 0, oldLevel, oldPct, slot, k, S;
	vg_bp_site_t *s;

	(void)mod;
	if (s_bp.phase == VG_BP_PH_OFF || !missile || !origin)
	{
		return;
	}
	if (missile->s.weapon == WP_DYNAMITE)
	{
		/* An exploding tracked dynamite is no defuse. */
		for (k = 0; k < s_bp.numDyn; k++)
		{
			if (s_bp.dyn[k].num == missile->s.number)
			{
				s_bp.dyn[k].exploded = 1;
			}
		}
		if (!missile->s.effect1Time || !vg_BP_Get(VG_BP_DYNAMITE))
		{
			return;
		}
		tool = VG_BP_TOOL_DYNAMITE;
	}
	else if (missile->s.weapon == WP_SATCHEL)
	{
		if (!vg_BP_Get(VG_BP_SATCHEL))
		{
			return;
		}
		tool = VG_BP_TOOL_SATCHEL;
	}
	else
	{
		return;
	}
	if (!vg_BP_Running())
	{
		return;
	}
	team = vg_BP_MissileTeam(missile);
	if (!team)
	{
		return;
	}
	/* Only the ENEMY site: the own team's explosives never touch the
	 * own site. */
	victim = vg_BP_OtherTeam(team);
	side   = vg_BP_TeamSide(victim);
	if (!vg_BP_InSite(side, origin, vg_BP_Get(VG_BP_SABOTAGEMARGIN)))
	{
		return;
	}
	s        = &s_bp.site[side];
	S        = vg_BP_Stages();
	slot     = (attacker && attacker->client) ? (int)(attacker - g_entities) : -1;
	oldLevel = s->level;
	oldPct   = vg_BP_ProgMille(s->prog, vg_BP_NextFull(side)) / 10;
	r        = vg_BP_Sabotage(s, level.time, vg_BP_Get(VG_BP_KNOCKDOWN), vg_BP_Get(VG_BP_SABOTAGEFLOOR), vg_BP_Get(VG_BP_SABOTAGECD), &aborted);
	if (r == VG_BP_SAB_SHIELDED || r == VG_BP_SAB_EMPTY)
	{
		G_LogPrintf("VG_BP: round=%d sabotage-refused site=%s by=%d weapon=%s reason=%s t=%d\n", s_bp.round, vg_BP_TeamWord(victim),
		            slot, vg_BP_ToolWord(tool), r == VG_BP_SAB_SHIELDED ? "shield" : "empty", vg_BP_Secs());
		if (r == VG_BP_SAB_SHIELDED)
		{
			vg_BP_Event(VG_BP_EV_REFUSED, victim, slot, 0, 0, tool);
		}
		return;
	}
	G_LogPrintf("VG_BP: round=%d sabotage site=%s by=%d weapon=%s level=%d->%d work=%d shield=%d t=%d\n", s_bp.round,
	            vg_BP_TeamWord(victim), slot, vg_BP_ToolWord(tool), oldLevel, s->level, oldPct, vg_BP_Get(VG_BP_SABOTAGECD), vg_BP_Secs());
	/* XP and the score only for a player of the planting team (a mine
	 * of a player who switched sides since is nobody's sabotage). */
	if (slot >= 0 && vg_BP_Team(attacker) == team)
	{
		vg_BP_Xp(slot, tool == VG_BP_TOOL_SATCHEL ? SK_MILITARY_INTELLIGENCE_AND_SCOPED_WEAPONS : SK_EXPLOSIVES_AND_CONSTRUCTION,
		         vg_BP_Get(VG_BP_XP_SABOTAGE), VG_N_("blueprint build site sabotaged"));
		vg_BP_ScoreCount(slot, VG_BP_SC_SABOTAGE);
	}
	s_bp.totSabotages++;
	vg_BP_Event(VG_BP_EV_SABOTAGE, victim, slot, r == VG_BP_SAB_LEVEL ? vg_BP_StageNameIdx(oldLevel, S) : -1, s->level, tool);
	if (aborted)
	{
		G_LogPrintf("VG_BP: round=%d powerabort team=%s by=%d weapon=%s t=%d\n", s_bp.round, vg_BP_TeamWord(victim), slot,
		            vg_BP_ToolWord(tool), vg_BP_Secs());
		vg_BP_Event(VG_BP_EV_ABORT, victim, slot, 0, 0, tool);
	}
	s_bp.damageUntil[side]  = level.time + VG_BP_DAMAGE_MS;
	s_bp.sabotageAt[side]   = level.time;
	s_bp.sabotageTool[side] = tool;
	s_bp.stageStart[side]   = 0;
	vg_BP_ResetWork(victim);
	vg_BP_Dirty();
}

/**
 * @brief Armed enemy dynamite inside a site: announced once (the stock
 *        objective announcement does not fire, the site is no map
 *        objective), a DEFUSE goal for the bots, the count for the HUD;
 *        a tracked charge that goes away without exploding was
 *        defused (stock defuse: think = G_FreeEntity) - the defuser is
 *        the site team's engineer who just finished a pliers task
 *        next to it.
 */
static void vg_BP_DynamiteScan(void)
{
	int i, k, side;

	/* 1. Tracked charges: still there, exploded, or defused? */
	for (k = 0; k < s_bp.numDyn; k++)
	{
		vg_bp_dyn_t *d = &s_bp.dyn[k];
		gentity_t   *e = &g_entities[d->num];
		int         gone = !e->inuse || e->spawnTime != d->spawnTime || e->s.eType != ET_MISSILE, defused;

		defused = !d->exploded && (gone || e->think == G_FreeEntity);
		if (!gone && !defused)
		{
			continue;
		}
		if (defused)
		{
			int team = vg_BP_SideTeam(d->side), best = -1, j;
			float bestD = 200.f * 200.f;

			for (j = 0; j < level.maxclients; j++)
			{
				gentity_t *p = &g_entities[j];
				vec3_t    dv;
				float     dd;

				if (vg_BP_Team(p) != team || !vg_BP_Alive(p) || vg_BP_Class(p) != PC_ENGINEER
				    || level.time - p->lastTaskAchievedTime > 1000)
				{
					continue;
				}
				VectorSubtract(p->r.currentOrigin, e->r.currentOrigin, dv);
				dd = VectorLengthSquared(dv);
				if (dd <= bestD)
				{
					bestD = dd;
					best  = j;
				}
			}
			if (best >= 0)
			{
				vg_BP_ScoreCount(best, VG_BP_SC_DEFUSE);
			}
			G_LogPrintf("VG_BP: round=%d defused site=%s client=%d t=%d\n", s_bp.round, vg_BP_TeamWord(team), best, vg_BP_Secs());
			vg_BP_Event(VG_BP_EV_DEFUSED, team, best, 0, 0, 0);
		}
		/* Drop the entry (swap with the last). */
		s_bp.dyn[k] = s_bp.dyn[--s_bp.numDyn];
		k--;
	}
	/* 2. New armed enemy charges in a site. */
	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *e = &g_entities[i];
		int       team, known = 0;

		if (!e->inuse || e->s.eType != ET_MISSILE || e->s.weapon != WP_DYNAMITE || !e->s.effect1Time || e->think == G_FreeEntity)
		{
			continue;
		}
		team = vg_BP_MissileTeam(e);
		if (!team)
		{
			continue;
		}
		side = vg_BP_TeamSide(vg_BP_OtherTeam(team));
		if (!vg_BP_InSite(side, e->r.currentOrigin, vg_BP_Get(VG_BP_SABOTAGEMARGIN)))
		{
			continue;
		}
		for (k = 0; k < s_bp.numDyn; k++)
		{
			if (s_bp.dyn[k].num == i && s_bp.dyn[k].spawnTime == e->spawnTime)
			{
				known = 1;
				break;
			}
		}
		if (known || s_bp.numDyn >= VG_BP_MAX_DYN)
		{
			continue;
		}
		s_bp.dyn[s_bp.numDyn].num       = i;
		s_bp.dyn[s_bp.numDyn].spawnTime = e->spawnTime;
		s_bp.dyn[s_bp.numDyn].side      = side;
		s_bp.dyn[s_bp.numDyn].planter   = (e->parent && e->parent->client) ? (int)(e->parent - g_entities) : -1;
		s_bp.dyn[s_bp.numDyn].exploded  = 0;
		G_LogPrintf("VG_BP: round=%d dynamite site=%s client=%d t=%d\n", s_bp.round, vg_BP_TeamWord(vg_BP_SideTeam(side)),
		            s_bp.dyn[s_bp.numDyn].planter, vg_BP_Secs());
		vg_BP_Event(VG_BP_EV_DYNAMITE, vg_BP_SideTeam(side), s_bp.dyn[s_bp.numDyn].planter, 0, 0, 0);
		s_bp.numDyn++;
		vg_BP_Bot_Dynamite(e, side);
	}
	s_bp.dynCount[0] = s_bp.dynCount[1] = 0;
	for (k = 0; k < s_bp.numDyn; k++)
	{
		s_bp.dynCount[s_bp.dyn[k].side]++;
	}
}

/* ------------------------------------------------------------------ */
/* Spawn pool (concept 2.7 "Spawn pool")                              */
/* ------------------------------------------------------------------ */

/** The stock spawn points within _spawnradius of each team's base (both
 *  classnames: each is a valid player position). Built at every LOAD. */
static void vg_BP_BuildPool(void)
{
	static const char *const names[2] = { "team_CTF_redspawn", "team_CTF_bluespawn" };
	int                      side, j, radius = vg_BP_Get(VG_BP_SPAWNRADIUS);

	for (side = 0; side < 2; side++)
	{
		const vg_bp_point_t *b = &s_bp.layout.base[side];

		s_bp.poolN[side] = 0;
		if (!b->set)
		{
			continue;
		}
		for (j = 0; j < 2; j++)
		{
			gentity_t *spot = NULL;

			while ((spot = G_Find(spot, FOFS(classname), names[j])) != NULL && s_bp.poolN[side] < VG_BP_MAX_POOL)
			{
				int p[3];

				p[0] = (int)spot->s.origin[0];
				p[1] = (int)spot->s.origin[1];
				p[2] = (int)spot->s.origin[2];
				if (vg_BP_Dist(p, b->org) <= radius)
				{
					s_bp.pool[side][s_bp.poolN[side]++] = spot;
				}
			}
		}
	}
}

/** A player box at o holds a standing player other than self (the
 *  Freeze Tag / Duel free-spot test). */
static int vg_BP_SpotTaken(const vec3_t o, int self)
{
	int    touch[MAX_GENTITIES], n, k;
	vec3_t mins, maxs;

	VectorAdd(o, playerMins, mins);
	VectorAdd(o, playerMaxs, maxs);
	n = trap_EntitiesInBox(mins, maxs, touch, MAX_GENTITIES);
	for (k = 0; k < n; k++)
	{
		gentity_t *h = &g_entities[touch[k]];

		if (touch[k] != self && h->client && !(h->client->ps.pm_flags & PMF_LIMBO) && h->health > 0)
		{
			return 1;
		}
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Loadout limits and the race cleanup (the Freeze Tag rules)          */
/* ------------------------------------------------------------------ */

/* While vg_mode_bp_airstrikes is 0 the stock strike budgets are held
 * above the "used up" line (60000) of G_AvailableAirstrike /
 * G_AvailableArtillery, the Freeze Tag way: the stock refusal text and
 * HUD icon then work as for an empty budget. */
#define VG_BP_STRIKE_BLOCK 61000

static void vg_BP_StripMines(gentity_t *e)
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

/** The mode's rules apply (countdown, race, banner) - not while waiting. */
static int vg_BP_RulesOn(void)
{
	return s_bp.phase >= VG_BP_PH_PREP && s_bp.phase <= VG_BP_PH_MAPEND;
}

static void vg_BP_Loadout(void)
{
	int i, block;

	if (vg_BP_RulesOn() && !vg_BP_Get(VG_BP_MINES))
	{
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];

			if (vg_BP_Team(e) && vg_BP_Alive(e))
			{
				vg_BP_StripMines(e);
			}
		}
	}
	block = vg_BP_RulesOn() && !vg_BP_Get(VG_BP_AIRSTRIKES);
	if (block)
	{
		level.axisAirstrikeCounter   = VG_BP_STRIKE_BLOCK;
		level.alliedAirstrikeCounter = VG_BP_STRIKE_BLOCK;
		level.axisArtilleryCounter   = VG_BP_STRIKE_BLOCK;
		level.alliedArtilleryCounter = VG_BP_STRIKE_BLOCK;
		s_bp.strikesBlocked          = 1;
	}
	else if (s_bp.strikesBlocked)
	{
		/* The block ended: the budgets come back at once. */
		level.axisAirstrikeCounter   = 0;
		level.alliedAirstrikeCounter = 0;
		level.axisArtilleryCounter   = 0;
		level.alliedArtilleryCounter = 0;
		s_bp.strikesBlocked          = 0;
	}
}

/**
 * @brief The race cleanup (_cleanup 1, at every countdown): every
 *        missile (mines, dynamite, satchels, grenades, smoke, the bombs
 *        of a running strike), every strike plane and every pending
 *        artillery spotter go. They live across the race reset, and a
 *        mine or a charge of the last race would kill or sabotage in a
 *        fresh one.
 */
static void vg_BP_Cleanup(void)
{
	int i, n = 0;

	for (i = MAX_CLIENTS; i < level.num_entities; i++)
	{
		gentity_t *e = &g_entities[i];

		if (!e->inuse)
		{
			continue;
		}
		if (e->s.eType == ET_MISSILE || e->s.eType == ET_AIRSTRIKE_PLANE || e->think == artillerySpotterThink
		    || e->think == artilleryGoAway)
		{
			G_FreeEntity(e);
			n++;
		}
	}
	if (n > 0)
	{
		G_LogPrintf("VG_BP: round=%d cleanup removed=%d\n", s_bp.round + 1, n);
	}
}

/** A fresh spawn for a team player at the countdown (Freeze Tag's way). */
static void vg_BP_Respawn(gentity_t *ent)
{
	if (vg_BP_Alive(ent))
	{
		/* Alive: the stock respawn path without a death (the base
		 * spawn point, the mode's loadout, full health). */
		ClientSpawn(ent, qfalse, qfalse, qtrue, qtrue);
	}
	else if (!vg_BP_InLimbo(ent))
	{
		/* Wounded: to limbo without a corpse; the spawn rule (PREP:
		 * NOW) brings him back the next frame. */
		limbo(ent, qfalse);
	}
}

/* ------------------------------------------------------------------ */
/* Phases                                                             */
/* ------------------------------------------------------------------ */

/** The log word of a race winner. */
static const char *vg_BP_WinWord(int w)
{
	return w == VG_BP_WIN_AXIS ? "axis" : (w == VG_BP_WIN_ALLIES ? "allies" : (w == VG_BP_WIN_DRAW ? "draw" : "none"));
}

/** The map winner configstring from the race wins, so the stock
 *  debriefing names the team. A tie keeps the map's own value ("w" -1
 *  would make ScoreIsTied() hold the timelimit exit) - framework rule. */
static void vg_BP_SetMapWinner(void)
{
	char cs[MAX_STRING_CHARS];

	if (s_bp.wins[VG_BP_TEAM_AXIS] == s_bp.wins[VG_BP_TEAM_ALLIES])
	{
		return;
	}
	trap_GetConfigstring(CS_MULTI_MAPWINNER, cs, sizeof(cs));
	Info_SetValueForKey(cs, "w", va("%d", s_bp.wins[VG_BP_TEAM_AXIS] > s_bp.wins[VG_BP_TEAM_ALLIES] ? 0 : 1));
	trap_SetConfigstring(CS_MULTI_MAPWINNER, cs);
}

/** Reset everything of one race (sites, Foundry, piles, carried salvage,
 *  the race tallies of the players). Map tallies and wins stay. */
static void vg_BP_ClearRace(void)
{
	int i;

	vg_BP_SiteReset(&s_bp.site[0]);
	vg_BP_SiteReset(&s_bp.site[1]);
	vg_BP_FoundryReset(&s_bp.f);
	s_bp.stageStart[0] = s_bp.stageStart[1] = 0;
	s_bp.damageUntil[0] = s_bp.damageUntil[1] = 0;
	s_bp.sabotageAt[0] = s_bp.sabotageAt[1] = 0;
	s_bp.sabotageTool[0] = s_bp.sabotageTool[1] = VG_BP_TOOL_NONE;
	s_bp.catchupShown[0] = s_bp.catchupShown[1] = 0;
	s_bp.dynCount[0] = s_bp.dynCount[1] = 0;
	s_bp.numDyn    = 0;
	s_bp.lastOwner = VG_BP_TEAM_NONE;
	s_bp.pickLast  = -1;
	s_bp.clockEnd  = 0;
	s_bp.raceStart = 0;
	Com_Memset(s_bp.income, 0, sizeof(s_bp.income));
	vg_BP_FreePiles();
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_bp_client_t *c = &s_bp.cl[i];

		vg_BP_ClearCarry(c);
		c->work = c->charged = 0;
		c->pliersAt = 0;
		c->nextPick = 0;
		c->downAt   = 0;
		c->saveMedic = -1;
		c->xp       = 0;
		Com_Memset(&c->round, 0, sizeof(c->round));
	}
}

/** "Two teams with players, and enough of them." */
static int vg_BP_TeamsOk(int axis, int allies)
{
	int need = vg_BP_Get(VG_BP_MINPLAYERS);

	return axis >= 1 && allies >= 1 && axis + allies >= (need < 2 ? 2 : need);
}

/**
 * @brief The mode starts on this map (selected, fun, playing): LOAD.
 *        With a valid layout the entities appear and the race waits
 *        for players; without one: NOSITES (the normal game, or waiting
 *        with _nosites 0), told once.
 */
static void vg_BP_Begin(void)
{
	s_bp.stopLogged = 0;
	if (!s_bp.layoutOk)
	{
		s_bp.phase = VG_BP_PH_NOSITES;
		if (!s_bp.toldNosites)
		{
			s_bp.toldNosites = 1;
			G_LogPrintf("VG_BP: nosites map=%s play=%s\n", s_bp.map, vg_BP_Get(VG_BP_NOSITES) ? "normal" : "wait");
			trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_BP_Get(VG_BP_NOSITES)
			                              ? vg_Tr("^3Blueprint:^7 this map has no build sites yet - playing the normal game (admins: /vg_bp_place)")
			                              : vg_Tr("^3Blueprint:^7 this map has no build sites yet - waiting for an admin to place them (/vg_bp_place)")));
		}
		vg_BP_Dirty();
		return;
	}
	vg_BP_SpawnEntities();
	vg_BP_BuildPool();
	s_bp.phase    = VG_BP_PH_WAIT;
	s_bp.phaseEnd = 0;
	G_LogPrintf("VG_BP: begin layout=%s stages=%d cost=%d+%d buildtime=%d+%d power=%d+%d tick=%d stockmax=%d carry=%d killdrop=%d killdropmode=%d catchup=%d/%d roundtime=%d\n",
	            s_bp.hex, vg_BP_Get(VG_BP_STAGES), vg_BP_Get(VG_BP_COST), vg_BP_Get(VG_BP_COSTSTEP), vg_BP_Get(VG_BP_BUILDTIME),
	            vg_BP_Get(VG_BP_BUILDSTEP), vg_BP_Get(VG_BP_POWERBUILD), vg_BP_Get(VG_BP_POWERTIME), vg_BP_Get(VG_BP_TICK),
	            vg_BP_Get(VG_BP_STOCKMAX), vg_BP_Get(VG_BP_CARRY), vg_BP_Get(VG_BP_KILLDROP), vg_BP_Get(VG_BP_KILLDROPMODE), vg_BP_Get(VG_BP_CATCHUP),
	            vg_BP_Get(VG_BP_CATCHUPMAX), vg_BP_Get(VG_BP_ROUNDTIME));
	/* Races (and race wins) count per map: switching the mode off and on
	 * on the same map goes on with the same best-of. */
	trap_SendServerCommand(-1, va("cp \"%s\" 1", s_bp.round > 0 ? vg_Tr("^3Blueprint^7 is on: the next race starts soon")
	                                                            : vg_Tr("^3Blueprint^7 is on: the race starts soon")));
	vg_BP_Dirty();
}

/** The countdown: base spawns, no damage, a fresh race state. */
static void vg_BP_StartPrep(void)
{
	int i;

	s_bp.phase    = VG_BP_PH_PREP;
	s_bp.phaseEnd = level.time + vg_BP_Get(VG_BP_PREPTIME) * 1000;
	/* The structure's size is fixed for the whole race (a cvar change in
	 * the middle must not leave a site above the top stage). */
	s_bp.S = vg_BP_Get(VG_BP_STAGES);
	if (s_bp.piecesS != s_bp.S)
	{
		vg_BP_SpawnPieces(s_bp.S);
	}
	vg_BP_ClearRace();
	if (vg_BP_Get(VG_BP_CLEANUP))
	{
		vg_BP_Cleanup();
	}
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		if (vg_BP_Team(e))
		{
			vg_BP_Respawn(e);
		}
	}
	trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Blueprint:^7 the race starts in %d seconds - take the Foundry, haul salvage, build your structure",
	                                                    vg_BP_Get(VG_BP_PREPTIME))));
	/* The kill-drop rule is the one rule players cannot guess from the
	 * HUD (why does this kill drop salvage and that one not?): one line
	 * per race in the modes that drop. */
	switch (vg_BP_Get(VG_BP_KILLDROPMODE))
	{
	case VG_BP_KDM_CATCHUP:
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Blueprint:^7 catch-up salvage - a kill of a player whose team leads in stages drops salvage")));
		break;
	case VG_BP_KDM_ALL:
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Blueprint:^7 every kill drops salvage at the body")));
		break;
	default:
		break;
	}
	vg_BP_Dirty();
}

/** PREP is over: the race clock runs. */
static void vg_BP_StartRace(int axis, int allies)
{
	int i;

	s_bp.round++;
	s_bp.phase     = VG_BP_PH_ACTIVE;
	s_bp.phaseEnd  = 0;
	s_bp.raceStart = level.time;
	s_bp.clockEnd  = level.time + vg_BP_Get(VG_BP_ROUNDTIME) * 1000;
	s_bp.lastFrame = level.time;
	G_LogPrintf("VG_BP: round=%d start axis=%d allies=%d\n", s_bp.round, axis, allies);
	for (i = 0; i < level.maxclients; i++)
	{
		if (vg_BP_Team(&g_entities[i]) && !vg_BP_IsBot(&g_entities[i]))
		{
			vg_BP_Cp(i, vg_Tr("^3BUILD!^7 Hold the Foundry and carry salvage to your build site"));
		}
	}
	vg_BP_Dirty();
}

/** The console line with the race result (the banner comes from cgame). */
static void vg_BP_ResultPrint(int winner, int reason)
{
	const char *why = "";
	int        ax = s_bp.site[VG_BP_SIDE_AXIS].level, al = s_bp.site[VG_BP_SIDE_ALLIES].level;

	switch (reason)
	{
	case VG_BP_R_POWERON:
		why = vg_TrStr(VG_N_("structure powered on"));
		break;
	case VG_BP_R_STAGES:
		why = winner == VG_BP_WIN_AXIS ? vg_Tr("%d : %d stages at the time limit", ax, al) : vg_Tr("%d : %d stages at the time limit", al, ax);
		break;
	case VG_BP_R_SALVAGE:
		why = vg_TrStr(VG_N_("equal stages - more salvage"));
		break;
	case VG_BP_R_HOLD:
		why = vg_TrStr(VG_N_("equal stages and salvage - longer Foundry hold"));
		break;
	default:
		break;
	}
	if (winner == VG_BP_WIN_AXIS)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Blueprint:^7 the ^1Axis^7 win race %d - %s", s_bp.round, why)));
	}
	else if (winner == VG_BP_WIN_ALLIES)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Blueprint:^7 the ^4Allies^7 win race %d - %s", s_bp.round, why)));
	}
	else if (winner == VG_BP_WIN_DRAW)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Blueprint:^7 race %d is a draw", s_bp.round)));
	}
	else
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Blueprint:^7 race %d was cancelled", s_bp.round)));
	}
}

/**
 * @brief A race ends (power-on, clock, map timelimit, abort): wins, XP,
 *        MVP, the "end" and "score" games.log lines, the banner (END).
 */
static void vg_BP_EndRace(int winner, int reason)
{
	int i, best = -1, bestScore = 0, winTeam = winner == VG_BP_WIN_AXIS ? VG_BP_TEAM_AXIS : (winner == VG_BP_WIN_ALLIES ? VG_BP_TEAM_ALLIES : 0);

	if (!vg_BP_Running())
	{
		return;
	}
	s_bp.lastWinner   = winner;
	s_bp.lastReason   = reason;
	s_bp.lastDuration = vg_BP_Secs();
	s_bp.phase        = VG_BP_PH_END;
	s_bp.phaseEnd     = level.time + (reason == VG_BP_R_ABORT ? 3000 : vg_BP_Get(VG_BP_ENDTIME) * 1000);
	s_bp.clockEnd     = 0;
	if (reason != VG_BP_R_ABORT)
	{
		s_bp.raced++;
	}
	if (reason == VG_BP_R_POWERON)
	{
		s_bp.totPoweron++;
	}
	if (winTeam)
	{
		s_bp.wins[winTeam]++;
		vg_BP_SetMapWinner();
	}
	else if (winner == VG_BP_WIN_DRAW)
	{
		s_bp.draws++;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		vg_bp_client_t *c = &s_bp.cl[i];
		int            score;

		if (!g_entities[i].client)
		{
			continue;
		}
		if (winTeam && vg_BP_Team(&g_entities[i]) == winTeam)
		{
			vg_BP_Xp(i, SK_BATTLE_SENSE, vg_BP_Get(VG_BP_XP_WIN), VG_N_("blueprint race won"));
		}
		/* MVP of the race: the best round score (concept 2.2 "Round
		 * score"); ties keep the lower slot. */
		score = vg_BP_RoundScore(c->round.builtMille, c->round.hauled, c->round.sabotages, c->round.captures, c->round.saves,
		                         c->round.defuses);
		if (score > bestScore)
		{
			best      = i;
			bestScore = score;
		}
	}
	s_bp.mvp = best;
	G_LogPrintf("VG_BP: round=%d end winner=%s reason=%s axis=%d allies=%d axisbank=%d alliesbank=%d axishold=%d allieshold=%d duration=%d\n",
	            s_bp.round, vg_BP_WinWord(winner), vg_BP_ReasonWord(reason), s_bp.site[VG_BP_SIDE_AXIS].level,
	            s_bp.site[VG_BP_SIDE_ALLIES].level, s_bp.site[VG_BP_SIDE_AXIS].bank, s_bp.site[VG_BP_SIDE_ALLIES].bank,
	            s_bp.f.hold[VG_BP_SIDE_AXIS] / 1000, s_bp.f.hold[VG_BP_SIDE_ALLIES] / 1000, s_bp.lastDuration);
	/* Where each team's salvage came from in this race (picked up, not
	 * necessarily delivered: "deliver" lines and the score lines carry
	 * what reached the site). */
	for (i = 0; i < 2; i++)
	{
		G_LogPrintf("VG_BP: round=%d income team=%s foundry=%d ownpiles=%d enemypiles=%d killdrops=%d\n", s_bp.round,
		            vg_BP_TeamWord(vg_BP_SideTeam(i)), s_bp.income[i][VG_BP_INC_FOUNDRY], s_bp.income[i][VG_BP_INC_OWN],
		            s_bp.income[i][VG_BP_INC_ENEMY], s_bp.income[i][VG_BP_INC_KILLDROP]);
	}
	/* One score line per participant (on a team now, or anything done
	 * in this race): the stats shipper sums them per player. */
	for (i = 0; i < level.maxclients; i++)
	{
		vg_bp_client_t *c = &s_bp.cl[i];

		if (!g_entities[i].client || (!vg_BP_Team(&g_entities[i]) && !c->xp))
		{
			continue;
		}
		G_LogPrintf("VG_BP: round=%d score client=%d built=%d hauled=%d sabotages=%d captures=%d saves=%d defuses=%d xp=%d\n",
		            s_bp.round, i, c->round.builtMille, c->round.hauled, c->round.sabotages, c->round.captures, c->round.saves,
		            c->round.defuses, c->xp);
	}
	vg_BP_ResultPrint(winner, reason);
	vg_BP_Dirty();
}

/** The clock-end rule: more stages, then more bank, then longer hold. */
static void vg_BP_EndByTiebreak(void)
{
	int reason = VG_BP_R_DRAW, w;

	w = vg_BP_Tiebreak(s_bp.site[VG_BP_SIDE_AXIS].level, s_bp.site[VG_BP_SIDE_AXIS].bank, s_bp.f.hold[VG_BP_SIDE_AXIS],
	                   s_bp.site[VG_BP_SIDE_ALLIES].level, s_bp.site[VG_BP_SIDE_ALLIES].bank, s_bp.f.hold[VG_BP_SIDE_ALLIES], &reason);
	vg_BP_EndRace(w, reason);
}

/** The races are over: the map ends (the intermission follows). */
static void vg_BP_MapEnd(void)
{
	int wins = vg_BP_Get(VG_BP_WINS);

	s_bp.phase    = VG_BP_PH_MAPEND;
	s_bp.phaseEnd = 0;
	if (vg_BP_WinsReached(wins, s_bp.wins[VG_BP_TEAM_AXIS], s_bp.wins[VG_BP_TEAM_ALLIES]))
	{
		G_LogPrintf("VG_BP: wins=%d reached, map ends\n", wins);
		/* No count in the text: "1 race wins" would be wrong English
		 * and vg_Tr has no plural forms (rig finding). */
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Blueprint:^7 a team reached the race win limit")));
		G_LogExit("Blueprint win limit reached.");
	}
	else
	{
		G_LogPrintf("VG_BP: rounds=%d reached, map ends\n", vg_BP_Get(VG_BP_ROUNDS));
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Blueprint:^7 the last race of this map is over")));
		G_LogExit("Blueprint race limit reached.");
	}
	vg_BP_Dirty();
}

/** The "VG_BP: stop" line, once per start (map end or switch-off). */
static void vg_BP_LogStop(void)
{
	if (s_bp.stopLogged || s_bp.phase < VG_BP_PH_WAIT)
	{
		return;
	}
	s_bp.stopLogged = 1;
	G_LogPrintf("VG_BP: stop rounds=%d axiswins=%d allieswins=%d draws=%d\n", s_bp.round, s_bp.wins[VG_BP_TEAM_AXIS],
	            s_bp.wins[VG_BP_TEAM_ALLIES], s_bp.draws);
}

/**
 * @brief STOP: deselected, a cup server, warmup, Stopwatch. Everything
 *        of the mode goes (entities, bot goals, piles, carried
 *        salvage); standing players get a fresh normal spawn when this
 *        happens during play (the mode's loadout must not stay).
 */
static void vg_BP_Stop(void)
{
	int i, rules = vg_BP_RulesOn();

	vg_BP_LogStop();
	vg_BP_FreeEntities();
	if (rules && g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		s_bp.phase = VG_BP_PH_OFF;   /* the spawn hooks answer "stock" for these spawns */
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];

			if (vg_BP_Team(e) && vg_BP_Alive(e))
			{
				ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
			}
		}
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Blueprint^7 is over: normal game rules again")));
	}
	vg_BP_ClearRace();
	s_bp.phase    = VG_BP_PH_OFF;
	s_bp.phaseEnd = 0;
	s_bp.S        = 0;
	vg_BP_Loadout();   /* the strike budgets come back */
	vg_BP_Dirty();
}

/**
 * @brief A placement changed the layout (or it was re-read): the world
 *        follows. A running race is aborted first (the admin was told
 *        and had to say "force"); the countdown and the banner simply
 *        start over in WAIT.
 */
static void vg_BP_ApplyLayout(void)
{
	if (s_bp.phase == VG_BP_PH_OFF || s_bp.phase == VG_BP_PH_MAPEND)
	{
		return;   /* warmup / map over: the next start loads it */
	}
	if (vg_BP_Running())
	{
		vg_BP_EndRace(VG_BP_WIN_NONE, VG_BP_R_ABORT);
	}
	if (!s_bp.layoutOk)
	{
		vg_BP_FreeEntities();
		vg_BP_ClearRace();
		s_bp.phase       = VG_BP_PH_OFF;
		s_bp.toldNosites = 0;
		vg_BP_Begin();   /* -> NOSITES */
		return;
	}
	if (s_bp.phase == VG_BP_PH_NOSITES && vg_BP_Get(VG_BP_NOSITES))
	{
		/* The normal game runs: the races start with !mode restart. */
		return;
	}
	vg_BP_ClearRace();
	s_bp.phase = VG_BP_PH_OFF;
	vg_BP_Begin();   /* new entities, the pool, WAIT */
}

/* ------------------------------------------------------------------ */
/* Configstring "vgb" (CS_VG_MODE)                                     */
/* ------------------------------------------------------------------ */

/** Pack the state into CS_VG_MODE when it changed (at most every 250 ms
 *  unless a major event asks for it at once). */
static void vg_BP_BuildCS(int force)
{
	vg_bp_cs_t cs;
	char       packed[MAX_INFO_STRING], info[MAX_INFO_STRING];
	int        side, i, flags;

	if (!force && !s_bp.csDirty && s_bp.csAt && level.time - s_bp.csAt < VG_BP_CS_MS && level.time >= s_bp.csAt)
	{
		return;
	}
	s_bp.csAt    = level.time ? level.time : 1;
	s_bp.csDirty = 0;
	Com_Memset(&cs, 0, sizeof(cs));
	cs.phase        = s_bp.phase;
	cs.round        = s_bp.round;
	cs.phaseEnd     = (s_bp.phase == VG_BP_PH_PREP || s_bp.phase == VG_BP_PH_END) ? s_bp.phaseEnd : 0;
	cs.clockEnd     = s_bp.phase == VG_BP_PH_ACTIVE ? s_bp.clockEnd : 0;
	cs.stages       = vg_BP_Stages();
	cs.respawn      = vg_BP_Get(VG_BP_RESPAWN);
	cs.lastWinner   = s_bp.lastWinner;
	cs.lastReason   = s_bp.lastReason;
	cs.lastDuration = s_bp.lastDuration > 999999 ? 999999 : s_bp.lastDuration;
	cs.zoneHeight   = vg_BP_Get(VG_BP_ZONEHEIGHT);
	cs.carryMax     = vg_BP_Get(VG_BP_CARRY);
	flags           = 0;
	if (vg_BP_Get(VG_BP_MARKERS))
	{
		flags |= VG_BP_CSF_MARKERS;
	}
	if (vg_BP_Get(VG_BP_VICTORYCAM))
	{
		flags |= VG_BP_CSF_VICTORYCAM;
	}
	if (vg_BP_Get(VG_BP_SATCHEL))
	{
		flags |= VG_BP_CSF_SATCHEL;
	}
	if (vg_BP_Get(VG_BP_DYNAMITE))
	{
		flags |= VG_BP_CSF_DYNAMITE;
	}
	flags |= (vg_BP_Get(VG_BP_CARRIERVISIBLE) << VG_BP_CSF_CARRY_SHIFT) & VG_BP_CSF_CARRY_MASK;
	if (vg_BP_Get(VG_BP_SPAWNS) && s_bp.layout.base[0].set && s_bp.layout.base[1].set)
	{
		flags |= VG_BP_CSF_SPAWNS;
	}
	if (vg_BP_Get(VG_BP_CONTESTPAUSE))
	{
		flags |= VG_BP_CSF_CONTESTPAUSE;
	}
	cs.flags = flags;
	for (side = 0; side < 2; side++)
	{
		const vg_bp_site_t *s = &s_bp.site[side];
		vg_bp_cs_site_t    *o = &cs.site[side];
		int                cost = vg_BP_NextCost(side);

		o->level        = s->level < cs.stages - 1 ? s->level : cs.stages - 1;
		o->bank         = s->bank;
		o->nextCost     = cost > 0 ? (cost > 999 ? 999 : cost) : 0;
		o->prog20       = vg_BP_Prog20(s->prog, vg_BP_NextFull(side));
		o->shieldEnd    = (s->shieldEnd && level.time < s->shieldEnd) ? s->shieldEnd : 0;
		o->powerStart   = s->powerStart;
		o->powerEnd     = s->powerEnd;
		o->supplyEnd    = vg_BP_Supplied(s, level.time) ? s->supplyEnd : 0;
		o->holdS        = s_bp.f.hold[side] / 1000;
		o->dynamite     = s_bp.dynCount[side] > 9 ? 9 : s_bp.dynCount[side];
		o->sabotageAt   = s_bp.sabotageAt[side];
		o->sabotageTool = s_bp.sabotageTool[side];
		cs.siteGeo[side][0] = s_bp.layout.site[side].org[0];
		cs.siteGeo[side][1] = s_bp.layout.site[side].org[1];
		cs.siteGeo[side][2] = s_bp.layout.site[side].org[2];
		cs.siteGeo[side][3] = s_bp.layout.site[side].yaw;
		cs.siteGeo[side][4] = s_bp.layout.site[side].set ? s_bp.layout.site[side].radius : 0;
		cs.catchup[side]    = s_bp.catchupShown[side];
	}
	cs.fOwner     = s_bp.f.owner;
	cs.fMeter     = vg_BP_Meter10(&s_bp.f, vg_BP_Get(VG_BP_CAPTURETIME));
	cs.fStock     = s_bp.f.stock;
	cs.fStockMax  = vg_BP_Get(VG_BP_STOCKMAX);
	cs.fContested = s_bp.f.contested ? 1 : 0;
	/* Carriers: one character per slot up to the highest player on a
	 * team ('-' = nobody, '0'..'9' / 'A' = the count, vg_BP_CarryChar). */
	cs.n = 1;
	for (i = 0; i < level.maxclients && i < VG_BP_MAX_SLOTS; i++)
	{
		cs.carry[i] = s_bp.cl[i].team ? s_bp.cl[i].carried : -1;
		if (cs.carry[i] >= 0)
		{
			cs.n = i + 1;
		}
	}
	for (; i < VG_BP_MAX_SLOTS; i++)
	{
		cs.carry[i] = -1;
	}
	cs.foundry[0] = s_bp.layout.foundry.org[0];
	cs.foundry[1] = s_bp.layout.foundry.org[1];
	cs.foundry[2] = s_bp.layout.foundry.org[2];
	cs.foundry[3] = s_bp.layout.foundry.set ? s_bp.layout.foundry.radius : 0;
	cs.layoutHash = s_bp.hash;
	info[0]       = '\0';
	if (vg_BP_PackCS(packed, sizeof(packed), &cs) > 0)
	{
		Info_SetValueForKey(info, VG_BP_CS_KEY, packed);
	}
	else
	{
		/* Out of the contract's ranges (should not happen: every value is
		 * clamped above): send nothing rather than garbage. */
		G_DPrintf("VG_BP: configstring state out of range, not sent\n");
	}
	if (strcmp(info, s_bp.csSent))
	{
		Q_strncpyz(s_bp.csSent, info, sizeof(s_bp.csSent));
		trap_SetConfigstring(CS_VG_MODE, info);
	}
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

static void vg_BP_FrameRun(void)
{
	int i, dt, axis = 0, allies = 0;

	/* Fast path: not selected (or the fun mode is off). */
	if (!vg_BP_Selected())
	{
		if (s_bp.phase != VG_BP_PH_OFF)
		{
			vg_BP_Stop();
		}
		else if (s_bp.strikesBlocked)
		{
			vg_BP_Loadout();
		}
		return;
	}
	if (!s_bp.layoutLoaded)
	{
		vg_BP_LoadLayout();
	}
	dt = level.time - s_bp.lastFrame;
	dt = dt < 0 ? 0 : (dt > VG_BP_MAX_DT ? VG_BP_MAX_DT : dt);
	s_bp.lastFrame = level.time;

	/* The map is over: everything stands still, the structures stay
	 * (the victory camera looks at them). */
	if (level.intermissiontime || level.intermissionQueued)
	{
		vg_BP_LogStop();
		vg_BP_BuildCS(0);
		return;
	}
	if (!vg_BP_CanRun())
	{
		if (s_bp.phase != VG_BP_PH_OFF)
		{
			vg_BP_Stop();
		}
		if (g_gametype.integer == GT_WOLF_STOPWATCH && !s_bp.toldStopwatch && g_gamestate.integer == GS_PLAYING)
		{
			s_bp.toldStopwatch = 1;
			G_LogPrintf("VG_BP: off gametype=stopwatch\n");
			trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Blueprint^7 is off: it has its own stopwatch variant")));
		}
		vg_BP_BuildCS(0);   /* the layout for placing in warmup (outlines) */
		return;
	}
	if (s_bp.phase == VG_BP_PH_OFF)
	{
		vg_BP_Begin();
	}
	for (i = 0; i < level.maxclients; i++)
	{
		int t = vg_BP_Team(&g_entities[i]);

		axis   += t == VG_BP_TEAM_AXIS;
		allies += t == VG_BP_TEAM_ALLIES;
	}
	if (s_bp.phase >= VG_BP_PH_WAIT)
	{
		vg_BP_TrackPlayers();
	}
	switch (s_bp.phase)
	{
	case VG_BP_PH_NOSITES:
		if (s_bp.layoutOk && !vg_BP_Get(VG_BP_NOSITES))
		{
			s_bp.phase = VG_BP_PH_OFF;
			vg_BP_Begin();
		}
		break;
	case VG_BP_PH_WAIT:
		if (vg_BP_TeamsOk(axis, allies))
		{
			vg_BP_StartPrep();
		}
		break;
	case VG_BP_PH_PREP:
		if (!vg_BP_TeamsOk(axis, allies))
		{
			s_bp.phase    = VG_BP_PH_WAIT;
			s_bp.phaseEnd = 0;
			trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Blueprint:^7 waiting for players (at least %d, one per team)",
			                                                    vg_BP_Get(VG_BP_MINPLAYERS) < 2 ? 2 : vg_BP_Get(VG_BP_MINPLAYERS))));
			vg_BP_Dirty();
		}
		else if (level.time >= s_bp.phaseEnd)
		{
			vg_BP_StartRace(axis, allies);
		}
		break;
	case VG_BP_PH_ACTIVE:
	case VG_BP_PH_OVERTIME:
	{
		int w;

		if (!axis || !allies)
		{
			/* A team is empty: the race cannot go on. */
			vg_BP_EndRace(VG_BP_WIN_NONE, VG_BP_R_ABORT);
			break;
		}
		vg_BP_FoundryFrame(dt);
		vg_BP_Deliveries();
		vg_BP_SiteFrame(VG_BP_SIDE_AXIS, dt);
		if (s_bp.phase == VG_BP_PH_END)
		{
			break;   /* won by the arm itself (_powertime 0) */
		}
		vg_BP_SiteFrame(VG_BP_SIDE_ALLIES, dt);
		if (s_bp.phase == VG_BP_PH_END)
		{
			break;
		}
		vg_BP_SupplyScan();
		vg_BP_DynamiteScan();
		w = vg_BP_PowerWinner(&s_bp.site[VG_BP_SIDE_AXIS], &s_bp.site[VG_BP_SIDE_ALLIES], level.time);
		if (w != VG_BP_WIN_NONE)
		{
			vg_BP_EndRace(w, w == VG_BP_WIN_DRAW ? VG_BP_R_DRAW : VG_BP_R_POWERON);
		}
		else if (s_bp.phase == VG_BP_PH_ACTIVE && s_bp.clockEnd && level.time >= s_bp.clockEnd)
		{
			if (vg_BP_ClockEndOvertime(vg_BP_Get(VG_BP_OVERTIME), vg_BP_Powering(&s_bp.site[0], level.time),
			                           vg_BP_Powering(&s_bp.site[1], level.time)))
			{
				s_bp.phase    = VG_BP_PH_OVERTIME;
				s_bp.clockEnd = 0;
				G_LogPrintf("VG_BP: round=%d overtime t=%d\n", s_bp.round, vg_BP_Secs());
				vg_BP_Dirty();
			}
			else
			{
				vg_BP_EndByTiebreak();
			}
		}
		else if (s_bp.phase == VG_BP_PH_OVERTIME && !vg_BP_Powering(&s_bp.site[0], level.time)
		         && !vg_BP_Powering(&s_bp.site[1], level.time))
		{
			/* The power-up that held the race open was sabotaged. */
			vg_BP_EndByTiebreak();
		}
		break;
	}
	case VG_BP_PH_END:
		if (level.time >= s_bp.phaseEnd)
		{
			if (vg_BP_MapOver(vg_BP_Get(VG_BP_ROUNDS), vg_BP_Get(VG_BP_WINS), s_bp.wins[VG_BP_TEAM_AXIS], s_bp.wins[VG_BP_TEAM_ALLIES],
			                  s_bp.raced))
			{
				vg_BP_MapEnd();
			}
			else if (vg_BP_TeamsOk(axis, allies))
			{
				vg_BP_StartPrep();
			}
			else
			{
				s_bp.phase    = VG_BP_PH_WAIT;
				s_bp.phaseEnd = 0;
				vg_BP_ClearRace();
				vg_BP_Dirty();
			}
		}
		break;
	default:
		break;
	}
	vg_BP_Loadout();
	vg_BP_Visuals();
	vg_BP_BuildCS(0);
}

/**
 * @brief The frame hook: the race (vg_BP_FrameRun), then - every frame
 *        while the mode is selected - the bots half, which gives,
 *        retries and removes its goals by the phase on its own.
 */
static void vg_BP_Frame(void)
{
	vg_BP_FrameRun();
	if (vg_BP_Selected())
	{
		vg_BP_Bot_Frame();
	}
}

/* ------------------------------------------------------------------ */
/* Framework hooks                                                    */
/* ------------------------------------------------------------------ */

static void vg_BP_Selected_(void)
{
	/* A new selection reads the layout again (an admin may have edited
	 * the file) and may tell the one-time texts again. The framework
	 * has just emptied CS_VG_MODE: forget what we sent. */
	s_bp.layoutLoaded  = 0;
	s_bp.toldNosites   = 0;
	s_bp.toldStopwatch = 0;
	s_bp.csSent[0]     = '\0';
	s_bp.csAt          = 0;
}

static void vg_BP_Deselected_(void)
{
	/* The frame stops the races (vg_BP_Stop); CS_VG_MODE is already
	 * empty, so nothing must be compared against our last string. The
	 * bots' goals go now (the bots half's frame is no longer called). */
	s_bp.csSent[0] = '\0';
	vg_BP_Bot_Remove();
}

/**
 * @brief Before each player move: the countdown hold, then _carryspeed.
 *
 * Countdown (PREP, vg_BP_HoldInPlace): a living player on a team stands
 * still at his base spawn - no walking, strafing, jumping or crouching,
 * no shot - but may look around, pick a class / weapon for the next
 * spawn and open the limbo menu (none of that goes through the movement
 * of the usercmd). The Duel countdown's way: the usercmd is cleared,
 * nothing is frozen, so nothing needs to be restored when PREP ends and
 * nothing can stay behind in another mode (the hook acts only while
 * Blueprint is selected and in PREP). Players who join or respawn
 * during PREP are held from their first frame. Bots get the same
 * cleared usercmd: they stand at the spawn and take up their goals at
 * the start (the goals are given in WAIT already).
 *
 * _carryspeed: a carrier's move speed (ps.speed is networked, so cgame
 * predicts the same - the Juggernaut way). Nothing at 100 %.
 */
static void vg_BP_PreMove(gentity_t *ent, usercmd_t *ucmd)
{
	int pct, slot;

	if (!ent->client || !vg_BP_Selected())
	{
		return;
	}
	if (vg_BP_HoldInPlace(s_bp.phase) && vg_BP_Team(ent) && vg_BP_Alive(ent))
	{
		ucmd->forwardmove = 0;
		ucmd->rightmove   = 0;
		ucmd->upmove      = 0;
		ucmd->buttons    &= ~BUTTON_ATTACK;
		ucmd->wbuttons   &= ~(WBUTTON_ATTACK2 | WBUTTON_RELOAD);
		ucmd->doubleTap   = 0;
		/* no slide from the spawn or a push still in the velocity */
		ent->client->ps.velocity[0] = 0.f;
		ent->client->ps.velocity[1] = 0.f;
		return;
	}
	if (!vg_BP_Running())
	{
		return;
	}
	slot = (int)(ent - g_entities);
	pct  = vg_BP_Get(VG_BP_CARRYSPEED);
	if (pct != 100 && s_bp.cl[slot].carried > 0 && vg_BP_Alive(ent))
	{
		ent->client->ps.speed = ent->client->ps.speed * pct / 100;
	}
}

/**
 * @brief The spawn rule: everybody at once in the countdown; during the
 *        race the per-player respawn time (_respawn s after going down,
 *        so the revive window is the same on every map); nobody during
 *        the banner (the next countdown spawns all). _respawn -1, WAIT,
 *        NOSITES: the stock reinforcement waves.
 */
static int vg_BP_SpawnRule(gentity_t *ent)
{
	vg_bp_client_t *c;
	int            respawn;

	if (s_bp.phase < VG_BP_PH_PREP || !ent->client || !vg_BP_Team(ent))
	{
		return VG_MODE_SPAWN_STOCK;
	}
	if (s_bp.phase == VG_BP_PH_PREP)
	{
		return VG_MODE_SPAWN_NOW;
	}
	if (s_bp.phase >= VG_BP_PH_END)
	{
		return VG_MODE_SPAWN_BLOCK;
	}
	respawn = vg_BP_Get(VG_BP_RESPAWN);
	if (respawn < 0)
	{
		return VG_MODE_SPAWN_STOCK;
	}
	c = &s_bp.cl[ent - g_entities];
	if (!c->downAt)
	{
		/* In limbo before the frame saw him go there (a fresh team
		 * join): his clock starts now, as the cgame counts it. */
		c->downAt = level.time ? level.time : 1;
	}
	return level.time >= c->downAt + respawn * 1000 ? VG_MODE_SPAWN_NOW : VG_MODE_SPAWN_BLOCK;
}

/** A death in the race: the kill drop (an enemy's kill of a player alive
 *  long enough drops _killdrop salvage at the body, concept 2.2), gated
 *  by _killdropmode (0 off, 1 every kill, 2 catch-up: only while the
 *  victim's team leads in stages - see VG_BP_KDM_* for the why). */
static void vg_BP_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	int            slot, n, enemyKill, mode, vLevel = 0, aLevel = 0;
	vg_bp_client_t *c;

	if (!vg_BP_Running() || !self->client || meansOfDeath == MOD_SWITCHTEAM || meansOfDeath == MOD_SWAP_PLACES || !vg_BP_Team(self))
	{
		return;
	}
	slot      = (int)(self - g_entities);
	c         = &s_bp.cl[slot];
	enemyKill = attacker && attacker->client && attacker != self && vg_BP_Team(attacker) && vg_BP_Team(attacker) != vg_BP_Team(self);
	mode      = vg_BP_Get(VG_BP_KILLDROPMODE);
	if (enemyKill)
	{
		/* The completed stages of both teams' sites; only read for an
		 * enemy kill (both teams are then a real side). */
		vLevel = s_bp.site[vg_BP_TeamSide(vg_BP_Team(self))].level;
		aLevel = s_bp.site[vg_BP_TeamSide(vg_BP_Team(attacker))].level;
	}
	n = vg_BP_KillDropAllowed(mode, vLevel, aLevel)
	    ? vg_BP_KillDrop(vg_BP_Get(VG_BP_KILLDROP), vg_BP_Get(VG_BP_KILLDROPPROT), c->aliveSince ? level.time - c->aliveSince : 0, enemyKill)
	    : 0;
	if (n > 0)
	{
		/* mode= and the stages (victim:attacker) let a balance pass tell
		 * catch-up drops from every-kill drops in the log alone. */
		G_LogPrintf("VG_BP: round=%d killdrop victim=%d attacker=%d n=%d mode=%d stages=%d:%d t=%d\n", s_bp.round, slot,
		            (int)(attacker - g_entities), n, mode, vLevel, aLevel, vg_BP_Secs());
		s_bp.totKilldrops += n;
		/* Neutral (team 0): new salvage from the kill, nobody's loss. */
		vg_BP_DropPile(slot, VG_BP_TEAM_NONE, n, self->r.currentOrigin, VG_BP_DROP_DEATH, 0, 0);
		if (mode == VG_BP_KDM_CATCHUP)
		{
			/* Say why this kill dropped salvage (and others do not): the
			 * killer and the victim get a feed line (cgame, EN/DE). */
			vg_BP_Event(VG_BP_EV_CATCHDROP, vg_BP_Team(attacker), (int)(attacker - g_entities), n, slot, 0);
		}
	}
}

static void vg_BP_ClientDisconnect(int clientNum)
{
	vg_bp_client_t *c;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	c = &s_bp.cl[clientNum];
	if (vg_BP_Running() && c->carried > 0 && c->team)
	{
		vg_BP_DropPile(clientNum, c->team, c->carried, c->pos, VG_BP_DROP_DISCONNECT, 1, 0);
	}
	/* Nothing of a former occupant of the slot survives. */
	vg_BP_ClearClient(clientNum);
	if (s_bp.mvp == clientNum)
	{
		s_bp.mvp = -1;
	}
	vg_BP_Dirty();
}

/** No damage between players in the countdown and the banner. */
static int vg_BP_DamageAllowed(gentity_t *targ, gentity_t *attacker)
{
	if ((s_bp.phase != VG_BP_PH_PREP && s_bp.phase != VG_BP_PH_END) || !targ || !targ->client || !attacker || !attacker->client
	    || targ == attacker)
	{
		return VG_MODE_DAMAGE_OK;
	}
	return VG_MODE_DAMAGE_REFUSE;
}

/** _weapon: a loadout word (Last Man Standing's words) gives that
 *  weapon plus the class tools (pliers, dynamite, satchel, packs),
 *  because the mode cannot be played without the tools. */
static int vg_BP_SpawnWeapons(gclient_t *client)
{
	char word[32];
	int  kind, mode = VG_WW_NONE;

	if (!vg_BP_RulesOn() || !client)
	{
		return 0;
	}
	vg_Fun_GetString(VG_BP_CVAR_WEAPON, VG_BP_DEF_WEAPON, word, sizeof(word));
	kind = vg_HNS_Loadout(word, VG_WW_NONE, &mode, NULL);
	if (kind != VG_HNS_LO_WAR || mode == VG_WW_NONE || (mode == VG_WW_VENOM && !vg_FunVenom_Allowed()))
	{
		return 0;
	}
	return vg_FunWeaponWar_GiveMode(client, mode, qtrue) ? 1 : 0;
}

static int vg_BP_BlocksObjectiveEnd(void)
{
	/* The races decide the map, not a blown objective. With no layout
	 * and _nosites 1 the normal game runs, objectives included. */
	if (s_bp.phase == VG_BP_PH_OFF)
	{
		return 0;
	}
	if (s_bp.phase == VG_BP_PH_NOSITES)
	{
		return vg_BP_Get(VG_BP_NOSITES) ? 0 : 1;
	}
	return 1;
}

static void vg_BP_Timelimit(void)
{
	/* The map's clock ran out during a race: the clock-end rule at once
	 * (no overtime: the map is over). */
	if (vg_BP_Running())
	{
		vg_BP_EndByTiebreak();
		vg_BP_BuildCS(1);
	}
}

static void vg_BP_RoundInfo(vg_mode_cs_t *out)
{
	out->phase     = vg_BP_CoarsePhase(s_bp.phase);
	out->round     = s_bp.round;   /* the last race during PREP: the HUD shows round + 1 */
	out->maxRounds = vg_BP_Get(VG_BP_ROUNDS);
	out->phaseEnd  = (s_bp.phase == VG_BP_PH_PREP || s_bp.phase == VG_BP_PH_END) ? s_bp.phaseEnd
	                 : (s_bp.phase == VG_BP_PH_ACTIVE ? s_bp.clockEnd : 0);
	switch (s_bp.lastWinner)
	{
	case VG_BP_WIN_AXIS:   out->winner = VG_MODE_WIN_AXIS;   break;
	case VG_BP_WIN_ALLIES: out->winner = VG_MODE_WIN_ALLIES; break;
	case VG_BP_WIN_DRAW:   out->winner = VG_MODE_WIN_DRAW;   break;
	default:               out->winner = VG_MODE_WIN_NONE;   break;
	}
	out->axisWins   = s_bp.wins[VG_BP_TEAM_AXIS];
	out->alliesWins = s_bp.wins[VG_BP_TEAM_ALLIES];
	out->mvp        = (s_bp.mvp >= 0 && s_bp.mvp < MAX_CLIENTS) ? s_bp.mvp : -1;
}

static void vg_BP_AddInfo(char *buf, int size)
{
	if (s_bp.phase == VG_BP_PH_OFF && !vg_Mode_IsSelected(VG_BP_MODE_NAME))
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, ", ");
	}
	/* The race count in its own segment (nested in the line), so every
	 * case reads right: one race (the default), N races, or no count
	 * (_rounds 0: the map clock or the win limit ends the map). The win
	 * limit only where it can end the map earlier than the race count
	 * (rig finding: "1 races, first to 0 race wins" - the 0 was _wins'
	 * "off" default, the right variable in a wrong sentence). The rule
	 * is vg_BP_MatchLine (bg_vg_blueprint.c, unit-tested). */
	{
		int        rounds = vg_BP_Get(VG_BP_ROUNDS), wins = vg_BP_Get(VG_BP_WINS), showWins;
		int        kind   = vg_BP_MatchLine(rounds, wins, &showWins);
		const char *races = kind == VG_BP_ML_ONE ? vg_Tr("one race")
		                    : (kind == VG_BP_ML_N ? vg_Tr("%d races", rounds) : vg_Tr("races until the map clock ends"));

		if (showWins)
		{
			Q_strcat(buf, size, vg_Tr("Blueprint (%s, race win limit %d, %d stages)", races, wins, vg_BP_Get(VG_BP_STAGES)));
		}
		else
		{
			Q_strcat(buf, size, vg_Tr("Blueprint (%s, %d stages)", races, vg_BP_Get(VG_BP_STAGES)));
		}
	}
}

static const char *vg_BP_StatusLine(int i)
{
	/* Marked for the .pot: the admin reads them through vg_TrStr. "off"
	 * and "waiting" / "starting" are the msgids the other modes use. */
	static const char *phases[VG_BP_PH_COUNT] =
	{
		VG_N_("off"), VG_N_("no build sites"), VG_N_("waiting"), VG_N_("starting"), VG_N_("racing"), VG_N_("overtime"),
		VG_N_("race over"), VG_N_("map over")
	};
	int ph = (s_bp.phase >= 0 && s_bp.phase < VG_BP_PH_COUNT) ? s_bp.phase : 0;

	switch (i)
	{
	case 0:
		return vg_Tr("Blueprint: race %d, phase %s, race wins Axis %d / Allies %d", s_bp.round, vg_TrStr(phases[ph]),
		             s_bp.wins[VG_BP_TEAM_AXIS], s_bp.wins[VG_BP_TEAM_ALLIES]);
	case 1:
		return vg_Tr("layout %s from %s: %s", s_bp.hex, s_bp.source,
		             s_bp.layoutOk ? vg_TrStr(VG_N_("ready")) : vg_TrStr(VG_N_("no Foundry or build site yet")));
	case 2:
		if (!vg_BP_Running())
		{
			return NULL;
		}
		return vg_Tr("Axis stage %d bank %d, Allies stage %d bank %d, Foundry stock %d", s_bp.site[0].level, s_bp.site[0].bank,
		             s_bp.site[1].level, s_bp.site[1].bank, s_bp.f.stock);
	default:
		return NULL;
	}
}

/** !mode restart: a running race is void, the countdown or banner skip
 *  ahead, and a map that just got its layout starts its races. */
static int vg_BP_RestartRound(void)
{
	if (s_bp.phase == VG_BP_PH_NOSITES)
	{
		if (!s_bp.layoutOk)
		{
			return 0;
		}
		s_bp.phase = VG_BP_PH_OFF;
		vg_BP_Begin();
		return 1;
	}
	if (vg_BP_Running())
	{
		vg_BP_EndRace(VG_BP_WIN_NONE, VG_BP_R_ABORT);
		return 1;
	}
	if (s_bp.phase == VG_BP_PH_PREP || s_bp.phase == VG_BP_PH_END)
	{
		s_bp.phaseEnd = level.time;
		return 1;
	}
	return 0;
}

static void vg_BP_StatsFields(char *buf, int size)
{
	Com_sprintf(buf, size, "layout=%s stages=%d sabotages=%d hauled=%d killdrops=%d powerups=%d poweron=%d", s_bp.hex, s_bp.totStages,
	            s_bp.totSabotages, s_bp.totHauled, s_bp.totKilldrops, s_bp.totPowerups, s_bp.totPoweron);
}

/** Map clock: _maptime (0 = none: the races end the map) with _rounds
 *  (or _wins) as the limit; a map without a layout that plays the normal
 *  game keeps the map's own timelimit. */
static int vg_BP_MapClock(int *roundLimit)
{
	if (s_bp.phase == VG_BP_PH_NOSITES && vg_BP_Get(VG_BP_NOSITES))
	{
		*roundLimit = 0;
		return -1;
	}
	*roundLimit = vg_BP_Get(VG_BP_ROUNDS) > 0 ? vg_BP_Get(VG_BP_ROUNDS) : vg_BP_Get(VG_BP_WINS);
	return vg_BP_Get(VG_BP_MAPTIME);
}

/** A medic's syringe on a downed team mate: remember who (the save XP
 *  when the revive lands with salvage on the body). Stock revive. */
static int vg_BP_ReviveRule(gentity_t *medic, gentity_t *target)
{
	if (vg_BP_Running() && medic && medic->client && target && target->client)
	{
		s_bp.cl[target - g_entities].saveMedic = (int)(medic - g_entities);
		s_bp.cl[target - g_entities].saveAt    = level.time;
	}
	return VG_MODE_REVIVE_STOCK;
}

/**
 * @brief The pliers hook (Weapon_Engineer found no stock target): an
 *        engineer inside his own site whose next stage can be built
 *        now "builds" - flagged for the frame, which does the work and
 *        the charge. 0 = the stock behaviour (also: nothing to build).
 */
static int vg_BP_Pliers(gentity_t *ent)
{
	int team;

	if (!vg_BP_Running() || !ent || !ent->client || vg_BP_Class(ent) != PC_ENGINEER || !vg_BP_Alive(ent))
	{
		return 0;
	}
	team = vg_BP_Team(ent);
	if (!team || !vg_BP_InSite(vg_BP_TeamSide(team), ent->r.currentOrigin, 0) || !vg_BP_SiteCanBuild(vg_BP_TeamSide(team)))
	{
		return 0;
	}
	s_bp.cl[ent - g_entities].pliersAt = level.time ? level.time : 1;
	return 1;
}

/**
 * @brief A free point of the team base's spawn pool (_spawns 1): the
 *        layout's own spawn lines, else the stock spawn points near the
 *        base. A random start, then the next free one; none free = the
 *        stock choice. Only while the races run (not WAIT / NOSITES).
 */
static int vg_BP_SpawnPoint(gentity_t *ent, float *origin, float *angles)
{
	int team, side, n, start, j;

	if (!vg_BP_RulesOn() || s_bp.phase == VG_BP_PH_MAPEND || !vg_BP_Get(VG_BP_SPAWNS) || !ent || !ent->client)
	{
		return 0;
	}
	team = vg_BP_Team(ent);
	if (!team)
	{
		return 0;
	}
	side = vg_BP_TeamSide(team);
	if (!s_bp.layout.base[side].set && !s_bp.layout.numSpawns[side])
	{
		return 0;
	}
	n = s_bp.layout.numSpawns[side] ? s_bp.layout.numSpawns[side] : s_bp.poolN[side];
	if (n <= 0)
	{
		return 0;
	}
	start = rand() % n;
	for (j = 0; j < n; j++)
	{
		int    k = (start + j) % n;
		vec3_t o, a;

		if (s_bp.layout.numSpawns[side])
		{
			const vg_bp_point_t *p = &s_bp.layout.spawn[side][k];

			VectorSet(o, (float)p->org[0], (float)p->org[1], (float)p->org[2]);
			VectorSet(a, 0.f, (float)p->yaw, 0.f);
		}
		else
		{
			gentity_t *spot = s_bp.pool[side][k];

			VectorCopy(spot->s.origin, o);
			o[2] += 9.f;   /* stock: "spawns seem to be sunk into ground" */
			VectorCopy(spot->s.angles, a);
		}
		if (!vg_BP_SpotTaken(o, ent->s.number))
		{
			VectorCopy(o, origin);
			VectorCopy(a, angles);
			return 1;
		}
	}
	return 0;
}

/**
 * @brief The cursor hint when no stock hint applies: the build bar
 *        (HINT_CONSTRUCTIBLE with the progress) for an engineer in his
 *        own site with something to build; the explosives icon for an
 *        engineer / covert op in an enemy site that a charge would
 *        sabotage now.
 */
static void vg_BP_CursorHint(gentity_t *ent, int *hint, int *val)
{
	int team, own, cls;

	if (!vg_BP_Running() || !ent || !ent->client || !vg_BP_Alive(ent))
	{
		return;
	}
	team = vg_BP_Team(ent);
	if (!team)
	{
		return;
	}
	cls = vg_BP_Class(ent);
	own = vg_BP_TeamSide(team);
	if (cls == PC_ENGINEER && vg_BP_InSite(own, ent->r.currentOrigin, 0) && vg_BP_SiteCanBuild(own))
	{
		*hint = HINT_CONSTRUCTIBLE;
		*val  = vg_BP_HintVal(vg_BP_ProgMille(s_bp.site[own].prog, vg_BP_NextFull(own)));
		return;
	}
	if (vg_BP_InSite(!own, ent->r.currentOrigin, 0) && vg_BP_Sabotageable(!own))
	{
		if (cls == PC_ENGINEER && vg_BP_Get(VG_BP_DYNAMITE))
		{
			*hint = HINT_DYNAMITE;
			*val  = 0;
		}
		else if (cls == PC_COVERTOPS && vg_BP_Get(VG_BP_SATCHEL))
		{
			*hint = HINT_SATCHELCHARGE;
			*val  = 0;
		}
	}
}

/**
 * @brief The intermission camera after a won race: the winner's camera
 *        line, else a spot 300 units in front of his site and 150 up,
 *        looking at it (trace-checked; blocked = the stock point).
 */
static int vg_BP_IntermissionPoint(float *origin, float *angles)
{
	int                 side, w = s_bp.lastWinner;
	const vg_bp_point_t *cam, *st;
	vec3_t              site, eye, dir;
	trace_t             tr;
	float               yaw;

	if ((s_bp.phase != VG_BP_PH_END && s_bp.phase != VG_BP_PH_MAPEND) || (w != VG_BP_WIN_AXIS && w != VG_BP_WIN_ALLIES))
	{
		return 0;
	}
	side = w == VG_BP_WIN_AXIS ? VG_BP_SIDE_AXIS : VG_BP_SIDE_ALLIES;
	cam  = &s_bp.layout.camera[side];
	st   = &s_bp.layout.site[side];
	if (cam->set)
	{
		VectorSet(origin, (float)cam->org[0], (float)cam->org[1], (float)cam->org[2]);
		VectorSet(angles, (float)cam->pitch, (float)cam->yaw, 0.f);
		return 1;
	}
	if (!st->set)
	{
		return 0;
	}
	yaw = DEG2RAD((float)st->yaw);
	VectorSet(site, (float)st->org[0], (float)st->org[1], (float)st->org[2] + 32.f);
	VectorSet(eye, site[0] + (float)cos(yaw) * 300.f, site[1] + (float)sin(yaw) * 300.f, (float)st->org[2] + 150.f);
	trap_Trace(&tr, site, NULL, NULL, eye, ENTITYNUM_NONE, MASK_SOLID);
	if (tr.fraction < 1.f || tr.startsolid)
	{
		return 0;
	}
	VectorSubtract(site, eye, dir);
	vectoangles(dir, angles);
	VectorCopy(eye, origin);
	return 1;
}

/**
 * @brief Asked by a vote / !mode for Blueprint: refuse the Stopwatch
 *        gametype (our own stopwatch variant is a later phase) and a
 *        map without a valid layout (a vote is refused; !mode warns and
 *        switches anyway, so an admin can place the layout).
 */
static int vg_BP_VoteCheck(char *why, int size)
{
	if (g_gametype.integer == GT_WOLF_STOPWATCH)
	{
		Q_strncpyz(why, vg_Tr("Blueprint has its own stopwatch variant: it does not run in Stopwatch"), size);
		return 0;
	}
	if (!s_bp.layoutLoaded)
	{
		vg_BP_LoadLayout();
	}
	if (!s_bp.layoutOk)
	{
		Q_strncpyz(why, vg_Tr("Blueprint needs build sites on this map: admins place them with /vg_bp_place"), size);
		return 0;
	}
	return 1;
}

/* ------------------------------------------------------------------ */
/* Layout validator (/vg_bp_place check, after every placement)        */
/* ------------------------------------------------------------------ */

/* The validator's findings, marked for the .pot (one line each). */
#define VG_BP_W_FLOOR     0
#define VG_BP_W_HEAD      1
#define VG_BP_W_FOOT      2
#define VG_BP_W_HAZARD    3
#define VG_BP_W_BALANCE   4
#define VG_BP_W_DIST      5
#define VG_BP_W_POOL      6
#define VG_BP_W_ENTS      7
#define VG_BP_W_MODELS    8
#define VG_BP_W_NOBASE    9
#define VG_BP_W_COUNT     10

static const char *const s_bpWarn[VG_BP_W_COUNT] =
{
	VG_N_("no floor under the Foundry or a build site"),
	VG_N_("not enough headroom above the Foundry or a build site"),
	VG_N_("stage models may clip into walls at a build site"),
	VG_N_("a hazard (lava, slime, deep water or a death zone) at a centre"),
	VG_N_("the two teams' distances differ by more than 15 percent"),
	VG_N_("a base is closer than 600 or farther than 2500 units from its own build site"),
	VG_N_("fewer than 8 spawn points near a base"),
	VG_N_("few free entity slots on this map"),
	VG_N_("few free model slots on this map"),
	VG_N_("no base anchors: players spawn at the map's own spawn points")
};

/**
 * @brief The validator of concept 2.7: floor, headroom, footprint and
 *        hazard at the centres, the balance report, the spawn pool and
 *        the map's entity / model headroom. One "VG_BP: check" line;
 *        the admin (slot >= 0) gets every warning as a line.
 * @return the number of warnings
 */
static int vg_BP_Check(int slot)
{
	const vg_bp_layout_t *l = &s_bp.layout;
	const vg_bp_point_t  *pts[3];
	int                  w[VG_BP_W_COUNT], k, side, n = 0, bf[2] = { 0, 0 }, sf[2] = { 0, 0 }, bs, pool[2], ents, models;
	int                  height = vg_BP_Get(VG_BP_ZONEHEIGHT);
	trace_t              tr;
	vec3_t               a, b, mins, maxs;

	Com_Memset(w, 0, sizeof(w));
	pts[0] = &l->foundry;
	pts[1] = &l->site[0];
	pts[2] = &l->site[1];
	for (k = 0; k < 3; k++)
	{
		const vg_bp_point_t *p = pts[k];
		float               fl[3];

		if (!p->set)
		{
			continue;
		}
		VectorSet(a, (float)p->org[0], (float)p->org[1], (float)p->org[2] + 16.f);
		VectorSet(b, a[0], a[1], (float)(p->org[2] - VG_BP_CHK_FLOOR));
		trap_Trace(&tr, a, NULL, NULL, b, ENTITYNUM_NONE, MASK_SOLID);
		if (tr.fraction >= 1.f)
		{
			w[VG_BP_W_FLOOR] = 1;
		}
		VectorSet(b, a[0], a[1], (float)(p->org[2] + height));
		trap_Trace(&tr, a, NULL, NULL, b, ENTITYNUM_NONE, MASK_SOLID);
		if (tr.fraction < 1.f || tr.startsolid)
		{
			w[VG_BP_W_HEAD] = 1;
		}
		fl[0] = (float)p->org[0];
		fl[1] = (float)p->org[1];
		fl[2] = (float)p->org[2];
		if (vg_BP_PileHazard(fl))
		{
			w[VG_BP_W_HAZARD] = 1;
		}
	}
	for (side = 0; side < 2; side++)
	{
		const vg_bp_point_t *s = &l->site[side];

		if (!s->set)
		{
			continue;
		}
		/* The stage footprint (160 x 160 x 128 from 16 above the floor,
		 * axis-aligned: a little stricter than the rotated real one). */
		VectorSet(a, (float)s->org[0], (float)s->org[1], (float)s->org[2]);
		VectorSet(mins, (float)-VG_BP_FOOT_HALF, (float)-VG_BP_FOOT_HALF, 16.f);
		VectorSet(maxs, (float)VG_BP_FOOT_HALF, (float)VG_BP_FOOT_HALF, (float)VG_BP_FOOT_HEIGHT);
		trap_Trace(&tr, a, mins, maxs, a, ENTITYNUM_NONE, MASK_SOLID);
		if (tr.startsolid || tr.allsolid)
		{
			w[VG_BP_W_FOOT] = 1;
		}
		if (l->base[side].set && l->foundry.set)
		{
			bf[side] = vg_BP_Dist(l->base[side].org, l->foundry.org);
		}
		if (l->foundry.set)
		{
			sf[side] = vg_BP_Dist(s->org, l->foundry.org);
		}
		if (l->base[side].set)
		{
			bs = vg_BP_Dist(l->base[side].org, s->org);
			if (bs < VG_BP_CHK_SITE_MIN || bs > VG_BP_CHK_SITE_MAX)
			{
				w[VG_BP_W_DIST] = 1;
			}
		}
	}
	if ((bf[0] && bf[1] && vg_BP_BalanceWarn(bf[0], bf[1], VG_BP_CHK_BAL_PCT))
	    || (sf[0] && sf[1] && vg_BP_BalanceWarn(sf[0], sf[1], VG_BP_CHK_BAL_PCT)))
	{
		w[VG_BP_W_BALANCE] = 1;
	}
	vg_BP_BuildPool();
	for (side = 0; side < 2; side++)
	{
		pool[side] = l->numSpawns[side] ? l->numSpawns[side] : s_bp.poolN[side];
		if (vg_BP_Get(VG_BP_SPAWNS) && l->base[side].set && pool[side] < VG_BP_CHK_POOL_MIN)
		{
			w[VG_BP_W_POOL] = 1;
		}
	}
	if (vg_BP_Get(VG_BP_SPAWNS) && (!l->base[0].set || !l->base[1].set))
	{
		w[VG_BP_W_NOBASE] = 1;
	}
	ents   = MAX_GENTITIES - level.num_entities;
	models = vg_BP_CsRoom(CS_MODELS, MAX_MODELS);
	w[VG_BP_W_ENTS]   = ents < VG_BP_CHK_ENTS_MIN;
	w[VG_BP_W_MODELS] = models < VG_BP_CHK_MODELS_MIN;
	for (k = 0; k < VG_BP_W_COUNT; k++)
	{
		n += w[k];
	}
	G_LogPrintf("VG_BP: check layout=%s floor=%s headroom=%s footprint=%s hazard=%s balance=base:%d/%d site:%d/%d pool=%d/%d ents=%d models=%d warn=%d\n",
	            s_bp.hex, w[VG_BP_W_FLOOR] ? "warn" : "ok", w[VG_BP_W_HEAD] ? "warn" : "ok", w[VG_BP_W_FOOT] ? "warn" : "ok",
	            w[VG_BP_W_HAZARD] ? "warn" : "ok", bf[0], bf[1], sf[0], sf[1], pool[0], pool[1], ents, models, n);
	if (slot >= 0)
	{
		for (k = 0; k < VG_BP_W_COUNT; k++)
		{
			if (w[k])
			{
				trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^3Blueprint check:^7 %s", vg_TrStr(s_bpWarn[k]))));
			}
		}
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("^5Blueprint:^7 check done, %d warnings. Distances base to Foundry %d / %d, build site to Foundry %d / %d (Axis / Allies).",
		                                                        n, bf[0], bf[1], sf[0], sf[1])));
	}
	return n;
}

/* ------------------------------------------------------------------ */
/* /vg_bp_place and /vg_bp_drop                                       */
/* ------------------------------------------------------------------ */

static void vg_BP_Print(int slot, const char *text)
{
	trap_SendServerCommand(slot, va("print \"%s\n\"", text));
}

static void vg_BP_PlaceUsage(int slot)
{
	vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 /vg_bp_place foundry [radius] | site axis|allies [radius] | base axis|allies | spawn axis|allies [clear] | camera axis|allies"));
	vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 /vg_bp_place del foundry|site|base|spawn|camera [axis|allies] | del all | list | reload | check - add force while a race runs"));
}

/** "axis" / "allies" (also "allied") -> VG_BP_SIDE_*, -1 otherwise. */
static int vg_BP_SideArg(int idx)
{
	char arg[16];

	trap_Argv(idx, arg, sizeof(arg));
	if (!Q_stricmp(arg, "axis"))
	{
		return VG_BP_SIDE_AXIS;
	}
	if (!Q_stricmp(arg, "allies") || !Q_stricmp(arg, "allied"))
	{
		return VG_BP_SIDE_ALLIES;
	}
	return -1;
}

/** An optional radius argument (digits only), def when absent. */
static int vg_BP_RadiusArg(int idx, int def, int lo, int hi)
{
	char arg[16];
	int  v;

	trap_Argv(idx, arg, sizeof(arg));
	if (arg[0] < '0' || arg[0] > '9')
	{
		return def;
	}
	v = Q_atoi(arg);
	return v < lo ? lo : (v > hi ? hi : v);
}

/**
 * @brief /vg_bp_place: build the map's layout in game (admin permission
 *        "mode" or referee, like /vg_tj_zone). Every change is saved
 *        at once (atomic write to fs_homepath), logged with the slot
 *        ("VG_BP: place"), validated, and applied: a running race needs
 *        the word "force" and is cancelled (concept 2.6 "Placement
 *        abuse": visible, auditable, no silent advantage).
 */
void vg_ModeBlueprint_PlaceCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	vg_bp_layout_t *l = &s_bp.layout;
	vg_bp_point_t  *p = NULL;
	char           word[16], arg[16], set[48];
	int            slot, argc, force = 0, i, side, org[3], yaw, radius = 0, del = 0;

	(void)dwCommand;
	(void)value;
	if (!ent || !ent->client)
	{
		return;
	}
	slot = (int)(ent - g_entities);
	if (!vg_Admin_SlotHasPerm(slot, "mode") && !ent->client->sess.referee)
	{
		vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 placing the layout needs the admin permission 'mode'."));
		return;
	}
	if (!vg_BP_Selected())
	{
		vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 the mode is not selected on this server (vg_mode blueprint)."));
		return;
	}
	if (!s_bp.layoutLoaded)
	{
		vg_BP_LoadLayout();
	}
	argc = trap_Argc();
	if (argc < 2)
	{
		vg_BP_PlaceUsage(slot);
		return;
	}
	for (i = 1; i < argc; i++)
	{
		trap_Argv(i, arg, sizeof(arg));
		if (!Q_stricmp(arg, "force"))
		{
			force = 1;
		}
	}
	trap_Argv(1, word, sizeof(word));

	if (!Q_stricmp(word, "list"))
	{
		char line[128];

		vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 layout of %s: %s, from %s, %d lines", s_bp.map, s_bp.hex, s_bp.source,
		                        vg_BP_LayoutCount(l)));
		for (i = 0; i < vg_BP_LayoutCount(l); i++)
		{
			if (vg_BP_LayoutLine(l, i, line, sizeof(line)) > 0)
			{
				trap_SendServerCommand(slot, va("print \"  %s\"", line));
			}
		}
		return;
	}
	if (!Q_stricmp(word, "check"))
	{
		(void)vg_BP_Check(slot);
		return;
	}
	/* Everything below changes the layout. */
	if (vg_BP_Running() && !force)
	{
		vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 a race is running: add the word force to change the layout (the race is cancelled)."));
		return;
	}
	if (!Q_stricmp(word, "reload"))
	{
		vg_BP_LoadLayout();
		vg_BP_ApplyLayout();
		vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 layout reloaded: %s.", s_bp.layoutOk ? vg_TrStr(VG_N_("ready"))
		                                                                         : vg_TrStr(VG_N_("no Foundry or build site yet"))));
		return;
	}

	/* The admin's feet (origin - 24, the floor he stands on) and view. */
	org[0] = (int)floor(ent->client->ps.origin[0] + .5f);
	org[1] = (int)floor(ent->client->ps.origin[1] + .5f);
	org[2] = (int)floor(ent->client->ps.origin[2] + playerMins[2]);
	yaw    = ((int)ent->client->ps.viewangles[YAW] % 360 + 360) % 360;
	for (i = 0; i < 3; i++)
	{
		if (org[i] < -VG_BP_COORD_MAX || org[i] > VG_BP_COORD_MAX)
		{
			vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 this spot is outside the layout's coordinate range."));
			return;
		}
	}
	if (!Q_stricmp(word, "del") || !Q_stricmp(word, "delete"))
	{
		del = 1;
		trap_Argv(2, word, sizeof(word));
		side = vg_BP_SideArg(3);
		if (!Q_stricmp(word, "all"))
		{
			vg_BP_LayoutClear(l);
		}
		else if (!Q_stricmp(word, "foundry") && l->foundry.set)
		{
			l->foundry.set = 0;
		}
		else if (side >= 0 && !Q_stricmp(word, "site") && l->site[side].set)
		{
			l->site[side].set = 0;
		}
		else if (side >= 0 && !Q_stricmp(word, "base") && l->base[side].set)
		{
			l->base[side].set = 0;
		}
		else if (side >= 0 && !Q_stricmp(word, "camera") && l->camera[side].set)
		{
			l->camera[side].set = 0;
		}
		else if (side >= 0 && !Q_stricmp(word, "spawn") && l->numSpawns[side])
		{
			l->numSpawns[side] = 0;
		}
		else
		{
			vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 nothing to remove."));
			return;
		}
		Com_sprintf(set, sizeof(set), "del %s%s%s", word, side >= 0 && Q_stricmp(word, "all") && Q_stricmp(word, "foundry") ? " " : "",
		            side >= 0 && Q_stricmp(word, "all") && Q_stricmp(word, "foundry") ? vg_BP_TeamWord(vg_BP_SideTeam(side)) : "");
	}
	else if (!Q_stricmp(word, "foundry"))
	{
		p         = &l->foundry;
		radius    = vg_BP_RadiusArg(2, vg_BP_Get(VG_BP_FOUNDRYRADIUS), VG_BP_FOUNDRY_RMIN, VG_BP_FOUNDRY_RMAX);
		p->radius = radius;
		p->yaw    = 0;
		Q_strncpyz(set, "foundry", sizeof(set));
	}
	else
	{
		side = vg_BP_SideArg(2);
		if (side < 0)
		{
			vg_BP_PlaceUsage(slot);
			return;
		}
		Com_sprintf(set, sizeof(set), "%s %s", word, vg_BP_TeamWord(vg_BP_SideTeam(side)));
		if (!Q_stricmp(word, "site"))
		{
			p         = &l->site[side];
			radius    = vg_BP_RadiusArg(3, vg_BP_Get(VG_BP_SITERADIUS), VG_BP_SITE_RMIN, VG_BP_SITE_RMAX);
			p->radius = radius;
			p->yaw    = yaw;
		}
		else if (!Q_stricmp(word, "base"))
		{
			p = &l->base[side];
		}
		else if (!Q_stricmp(word, "spawn"))
		{
			trap_Argv(3, arg, sizeof(arg));
			if (!Q_stricmp(arg, "clear"))
			{
				l->numSpawns[side] = 0;
				del                = 1;
				Q_strcat(set, sizeof(set), " clear");
			}
			else if (l->numSpawns[side] >= VG_BP_MAX_SPAWNS)
			{
				vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 at most %d spawn points per team.", VG_BP_MAX_SPAWNS));
				return;
			}
			else
			{
				/* A spawn point is a player origin (not the floor). */
				p = &l->spawn[side][l->numSpawns[side]++];
				Com_Memset(p, 0, sizeof(*p));
				p->yaw = yaw;
				org[2] = (int)floor(ent->client->ps.origin[2] + .5f);
			}
		}
		else if (!Q_stricmp(word, "camera"))
		{
			int pitch = (int)ent->client->ps.viewangles[PITCH];

			p        = &l->camera[side];
			p->yaw   = yaw;
			p->pitch = pitch < -89 ? -89 : (pitch > 89 ? 89 : pitch);
			/* The victory camera is the admin's eye. */
			org[2] = (int)floor(ent->client->ps.origin[2] + (float)ent->client->ps.viewheight + .5f);
		}
		else
		{
			vg_BP_PlaceUsage(slot);
			return;
		}
	}
	if (p)
	{
		p->set    = 1;
		p->org[0] = org[0];
		p->org[1] = org[1];
		p->org[2] = org[2];
	}
	vg_BP_LayoutChanged();
	if (!vg_BP_SaveLayout())
	{
		vg_BP_Print(slot, vg_Tr("^1Blueprint:^7 could not save the layout file (see the server console)."));
	}
	G_LogPrintf("VG_BP: place client=%d set=%s at=%d,%d,%d yaw=%d radius=%d layout=%s\n", slot, set, del ? 0 : org[0], del ? 0 : org[1],
	            del ? 0 : org[2], p ? p->yaw : 0, radius, s_bp.hex);
	vg_BP_ApplyLayout();
	if (del)
	{
		vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 removed: %s. Layout %s.", set, s_bp.hex));
	}
	else
	{
		vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 placed %s at %d %d %d. Layout %s.", set, org[0], org[1], org[2], s_bp.hex));
	}
	(void)vg_BP_Check(slot);
	if (s_bp.phase == VG_BP_PH_NOSITES && s_bp.layoutOk)
	{
		vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 the layout is complete: start the races with !mode restart."));
	}
}

/** /vg_bp_drop: put the carried salvage down for a team mate (1 s cooldown). */
void vg_ModeBlueprint_DropCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	vg_bp_client_t *c;
	int            slot, n;

	(void)dwCommand;
	(void)value;
	if (!ent || !ent->client)
	{
		return;
	}
	slot = (int)(ent - g_entities);
	if (!vg_BP_Running())
	{
		vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 there is no race running."));
		return;
	}
	c = &s_bp.cl[slot];
	if (c->st != VG_BP_PL_ALIVE || c->carried <= 0)
	{
		vg_BP_Print(slot, vg_Tr("^5Blueprint:^7 you carry no salvage."));
		return;
	}
	if (level.time < c->nextDrop)
	{
		return;
	}
	c->nextDrop = level.time + VG_BP_DROP_CD_MS;
	n           = c->carried;
	vg_BP_ClearCarry(c);
	vg_BP_DropPile(slot, c->team, n, ent->r.currentOrigin, VG_BP_DROP_CMD, 1, VG_BP_PILE_OWNER_MS);
	vg_BP_Cp(slot, vg_Tr("You dropped %d salvage", n));
	vg_BP_Dirty();
}

/* ------------------------------------------------------------------ */
/* Scoreboard, stats window, awards                                   */
/* ------------------------------------------------------------------ */

int vg_ModeBlueprint_HoldsPlayers(void)
{
	return vg_BP_Selected() && vg_BP_HoldInPlace(s_bp.phase);
}

/** "vgbps": the map tallies of every contributor, next to each score update. */
void vg_ModeBlueprint_SendScores(gentity_t *ent)
{
	static vg_bp_score_t sc[MAX_CLIENTS];
	int                  eligible[MAX_CLIENTS], i, n;
	char                 buf[1000];

	if (!ent || !ent->client || !vg_BP_Selected())
	{
		return;
	}
	n = level.maxclients < VG_BP_MAX_SLOTS ? level.maxclients : VG_BP_MAX_SLOTS;
	for (i = 0; i < n; i++)
	{
		sc[i]       = s_bp.cl[i].map;
		eligible[i] = g_entities[i].inuse && g_entities[i].client && g_entities[i].client->pers.connected == CON_CONNECTED;
	}
	if (vg_BP_BuildScoreCmd(buf, sizeof(buf), eligible, sc, n) > 0)
	{
		trap_SendServerCommand((int)(ent - g_entities), buf);
	}
}

/** The stats window tail " vgbp <builtMille> <hauled> <sabotages>". */
const char *vg_ModeBlueprint_WsTail(gentity_t *target)
{
	const vg_bp_score_t *m;

	if (!target || !target->client || !vg_BP_Selected())
	{
		return "";
	}
	m = &s_bp.cl[target - g_entities].map;
	return va(" %s %d %d %d", VG_BP_WS_TAIL, m->builtMille, m->hauled, m->sabotages);
}

/**
 * @brief Three end-of-map awards after the dog-tag one: Master Builder
 *        (built per mille), Pack Mule (hauled), Saboteur (sabotages);
 *        "-1 0 0 " (the stock "nobody") when no player has any. Writes
 *        the dog-tag placeholder itself while that award is off, so our
 *        triples are always at the same position for the cgame.
 */
void vg_ModeBlueprint_AppendEndgameAwards(char *buffer, int size)
{
	int k, i;

	if (!vg_BP_Selected())
	{
		return;
	}
	if (!vg_FunD_Cfg()->dtOn)
	{
		Q_strcat(buffer, size, "-1 0 0 ");
	}
	for (k = 0; k < 3; k++)
	{
		int best = -1, bestV = 0;

		for (i = 0; i < level.maxclients; i++)
		{
			const vg_bp_score_t *m = &s_bp.cl[i].map;
			int                 v  = k == 0 ? m->builtMille : (k == 1 ? m->hauled : m->sabotages);

			if (!g_entities[i].inuse || !g_entities[i].client || !vg_BP_Team(&g_entities[i]))
			{
				continue;
			}
			if (v > bestV)
			{
				bestV = v;
				best  = i;
			}
		}
		if (best >= 0)
		{
			Q_strcat(buffer, size, va("%i %i %i ", best, bestV, level.clients[best].sess.sessionTeam));
		}
		else
		{
			Q_strcat(buffer, size, "-1 0 0 ");
		}
	}
}

/* ------------------------------------------------------------------ */
/* The bots half's view of the race (g_vg_mode_blueprint_bots.h)        */
/* ------------------------------------------------------------------ */

int vg_BP_BotView(vg_bp_botview_t *v)
{
	int side;

	if (!v || !vg_BP_Selected())
	{
		return 0;
	}
	v->phase   = s_bp.phase;
	v->foundry = s_bp.foundryEnt;
	v->site[0] = s_bp.siteEnt[0];
	v->site[1] = s_bp.siteEnt[1];
	v->fOwner  = s_bp.f.owner;
	v->fStock  = s_bp.f.stock;
	for (side = 0; side < 2; side++)
	{
		const vg_bp_site_t *s = &s_bp.site[side];

		v->canBuild[side] = vg_BP_SiteCanBuild(side);   /* the pliers hook's own rule */
		v->level[side]    = s->level;
		v->prog[side]     = s->prog;
		v->powering[side] = vg_BP_Powering(s, level.time);
		v->shielded[side] = s->shieldEnd && level.time < s->shieldEnd;
		/* Bots phase 3: how long a sabotage still has to land. */
		v->powerLeft[side] = v->powering[side] ? s->powerEnd - level.time : 0;
	}
	v->carry    = vg_BP_Get(VG_BP_CARRY);
	v->floor    = vg_BP_Get(VG_BP_SABOTAGEFLOOR);
	v->satchel  = vg_BP_Get(VG_BP_SATCHEL);
	v->dynamite = vg_BP_Get(VG_BP_DYNAMITE);
	return 1;
}

int vg_BP_BotCarried(int clientNum)
{
	return (clientNum >= 0 && clientNum < MAX_CLIENTS && s_bp.cl[clientNum].team) ? s_bp.cl[clientNum].carried : 0;
}

int vg_BP_BotIsPile(gentity_t *ent)
{
	return (ent && ent->inuse && ent->think == vg_BP_PileThink) ? 1 : 0;
}

/** The Foundry presence test of the pickups (alive, not disguised, in the zone). */
int vg_BP_BotInFoundry(gentity_t *ent)
{
	return ent && ent->client && vg_BP_Alive(ent) && !ent->client->ps.powerups[PW_OPS_DISGUISED]
	       && vg_BP_InFoundryZone(ent->r.currentOrigin);
}

/** The charge test the site frame makes for every builder. */
int vg_BP_BotChargeOk(gentity_t *ent)
{
	int team = vg_BP_Team(ent);

	return team && vg_BP_Alive(ent) && vg_BP_HasCharge(ent, vg_BP_ChargeTime(team));
}

/* ------------------------------------------------------------------ */
/* Dev-only rcon helper                                               */
/* ------------------------------------------------------------------ */


/* ------------------------------------------------------------------ */
/* The mode in the framework's table                                  */
/* ------------------------------------------------------------------ */

/*
 * Blueprint: no legacy switch (new with the framework), not inside the
 * stock LMS gametype, its own HUD (the shared one draws only the map-end
 * banner), a team mode. The seven hooks at the end were added for it.
 */
static const vg_mode_def_t s_vg_bpMode =
{
	VG_BP_MODE_NAME,                  /* name: vg_mode blueprint, !mode blueprint, callvote mode blueprint */
	VG_N_("Blueprint"),               /* displayName                                                       */
	NULL,                             /* legacyCvar: none                                                  */
	VG_MODE_F_NO_LMS | VG_MODE_F_OWNHUD,
	vg_BP_RegisterCvars,
	vg_BP_Init,
	vg_BP_Frame,
	vg_BP_Selected_,                  /* selected: read the layout again                    */
	vg_BP_Deselected_,                /* deselected: the frame stops the races              */
	vg_BP_PreMove,                    /* preMove: _carryspeed                               */
	vg_BP_SpawnRule,                  /* spawnRule: countdown + the per-player respawn time */
	vg_BP_PlayerDie,                  /* playerDie: the kill drop                           */
	vg_BP_ClientDisconnect,           /* clientDisconnect: a leaver's salvage drops         */
	vg_BP_DamageAllowed,              /* damageAllowed: truce in the countdown and banner   */
	vg_BP_SpawnWeapons,               /* spawnWeapons: _weapon word + the class tools       */
	NULL,                             /* canPickupWeapon: pick up what you find             */
	NULL,                             /* teamCommand: stock (a switch drops the salvage)    */
	NULL,                             /* snapshotVisible: everybody sees everybody          */
	vg_BP_BlocksObjectiveEnd,
	vg_BP_Timelimit,
	NULL,                             /* appendConfigstring: own slot CS_VG_MODE ("vgb")    */
	vg_BP_RoundInfo,
	vg_BP_AddInfo,
	vg_BP_StatusLine,
	vg_BP_RestartRound,
	vg_BP_StatsFields,
	NULL,                             /* damageScale: stock damage                          */
	NULL,                             /* maxHealth: stock max health                        */
	NULL,                             /* postMove: nothing after the move                   */
	NULL,                             /* damageFinal: stock                                 */
	NULL,                             /* botWeapon: Omni-bot's own weapon choice            */
	NULL,                             /* freeForAll: a team mode                            */
	vg_BP_MapClock,                   /* mapClock: _maptime / _rounds                       */
	NULL,                             /* holdDown: stock wounded state (the revive window)  */
	vg_BP_ReviveRule,                 /* reviveRule: remembers the medic (save XP)          */
	vg_BP_Pliers,                     /* pliers: building at the own site                   */
	vg_BP_Explosion,                  /* explosion: sabotage                                */
	vg_BP_SpawnPoint,                 /* spawnPoint: the team base's spawn pool             */
	vg_BP_CursorHint,                 /* cursorHint: build bar / explosives icon            */
	vg_BP_Bot_Query,                  /* botQuery: g_vg_mode_blueprint_bots.c               */
	vg_BP_IntermissionPoint,          /* intermissionPoint: the winner's site               */
	vg_BP_VoteCheck                   /* voteCheck: a layout, not Stopwatch                 */
};

const vg_mode_def_t *vg_ModeBlueprint_Def(void)
{
	return &s_vg_bpMode;
}
