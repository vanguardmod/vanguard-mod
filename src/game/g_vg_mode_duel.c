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
 * g_vg_mode_duel.c — the game mode 1v1 Duel (vg_mode duel), qagame
 * side. From the original VanguardMod concept ("1v1 duel with a queue");
 * built after the owner's "mach zuerst die fun sachen" (2026-12-08).
 *
 * Rules in one paragraph (long form: docs/GAME_MODES.md "1v1 Duel",
 * the why of every rule: bg_vg_duel.h)
 * ------------------------------------------------------------------
 * Two duelists, one on the Axis (a), one on the Allies (b); everybody
 * else is a spectator, the ones who want to play wait in the queue.
 * Each round both spawn with full health and the same loadout (_weapon)
 * at two spawn points far apart, a countdown (_countdown) holds them in
 * place, then the one left standing wins the round. First to _wins
 * round wins takes the match; the rotation (_rotation) brings the next
 * challenger. /duel joins the queue, /leave leaves it.
 *
 * What lives where
 * ----------------
 * bg_vg_duel.c    the decisions: queue, pair, score, rotation, spawn
 *                 pair, round phases, the "vgd" configstring (unit
 *                 tested, also used by cgame).
 * this file       the glue: who stands where (team moves), spawns and
 *                 the spawn-point teleport, the countdown freeze, the
 *                 loadout, the framework hooks, /duel and /leave,
 *                 Omni-bot balance, XP, messages and games.log lines.
 * cg_vg_duel.c    the HUD (score, queue position), the banners.
 *
 * Why the duelists stay real ET teams: the stock spawn points, the
 * team colours and Omni-bot's "attack the other team" logic all work,
 * so a bot duelist simply fights. Queued players are spectators: they
 * follow the duel with the stock spectator camera.
 *
 * Idle rule of the framework: every hook below is a no-op (one integer
 * test of s_du.r.phase) while the round machine is OFF; the two client
 * commands answer "not running" then.
 *
 * Clean-room: our own rules and code; no other mod's duel was looked at.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "g_vg_fun_venom.h"   /* vg_FunVenom_Allowed: no Venom loadout without its assets */
#include "bg_vg_duel.h"
#include "bg_vg_hns.h"        /* vg_HNS_Loadout: the loadout words */
#include "bg_vg_funwar.h"     /* VG_WW_*: the weapon-war modes behind the loadout words */
#include "bg_vg_i18n.h"       /* vg_Tr / vg_TrStr / VG_N_: player texts (docs/I18N.md) */
#include "g_vg_botstate.h"    /* crash-safe copy of the saved Omni-bot value */

/* Settings cache interval (ms), like every other mode. */
#define VG_DU_READ_MS  250
/* Omni-bot balance check interval (ms). */
#define VG_DU_BOTS_MS  1000
/* Spawn points looked at per team for the automatic pair. */
#define VG_DU_MAX_SPOTS 64
/* The stock spawn height offset (g_client.c: "spawns seem to be sunk
 * into ground"), so a teleported duelist stands exactly like a spawned one. */
#define VG_DU_SPAWN_Z  9.f

typedef struct
{
	int preTeam;     /* team before the mode began (1/2), 0 = none            */
	int spawnFix;    /* 1: move to the duel spawn point on the next think     */
	int matchWins;   /* matches won on this map                               */
	int roundWins;   /* rounds won on this map                                */
	int xp;          /* XP from Duel on this map                              */
	int optedOut;    /* /leave: never queued again until /duel or a team join */
	int joining;     /* just paired from the queue (a spectator): PlaceAll
	                  * moves him to his side; until then he has not "left"
	                  * (rig 2026-12-08: without this flag every bot taken
	                  * from the queue was dropped as "left" the next frame) */
} vg_du_client_t;

static struct
{
	vg_du_round_t  r;
	vg_du_pair_t   p;
	vg_du_queue_t  q;
	vg_du_client_t cl[MAX_CLIENTS];
	int            set[VG_DU_NUM_SETTINGS];
	int            lastRead;
	int            moving;          /* our own SetTeam runs                        */
	int            matchWinner;     /* slot that won the last match, -1             */
	int            roundWinner;     /* slot that won the last round, -1 (draw/none) */
	int            loserGone;       /* the loser of the last match left the game    */
	int            roundStart;      /* level time the round (PLAY) began            */
	int            haveSpots;       /* spotA / spotB are valid for this match       */
	vec3_t         spotA, spotB;    /* duel spawn origins (a = Axis, b = Allies)    */
	vec3_t         angA, angB;      /* view angles there                            */
	int            nextBotCheck;
	char           cs[160];         /* packed "vgd"                                 */
	/* The name of a duelist who disconnected: his slot is free by the
	 * time the next frame announces the forfeit. */
	int            goneSlot;
	char           goneName[MAX_NETNAME];
	/* The intermission after a Duel map: the map leader for cgame. */
	int            mapEndShown;
	int            mapEndLeader;
} s_du;

/* Omni-bot's balanceteams value while Duel runs, "" = not managing
 * (CVAR_TEMP, the same bookkeeping as Zombie's vg_zombie_botstate). */
static vmCvar_t vg_duel_botstate;

/* Every change of vg_duel_botstate goes through
 * vg_BotState_ManageBalance (g_vg_botstate.c, since v0.22.0): the value
 * is also written to vgstate/botstate_duel_<port>.txt, so a server
 * killed in the middle of the mode gets Omni-bot's balancing back at
 * the next start (the fix Hide 'n Seek and Zombie got in backlog fix
 * batch 1). */

/* ------------------------------------------------------------------ */
/* Settings and small helpers                                         */
/* ------------------------------------------------------------------ */

static int vg_DU_Get(int i)
{
	if (!s_du.lastRead || level.time - s_du.lastRead >= VG_DU_READ_MS || level.time < s_du.lastRead)
	{
		int k;

		for (k = 0; k < VG_DU_NUM_SETTINGS; k++)
		{
			const vg_du_setting_def_t *d = vg_DU_Setting(k);

			s_du.set[k] = vg_DU_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		s_du.lastRead = level.time ? level.time : 1;
	}
	return s_du.set[i];
}

static void vg_DU_RegisterCvars(void)
{
	int i;

	/* Through the fun registry (archived, vg_status, cup default, map
	 * settings via the whitelist in g_vg_funmap_core.c). */
	for (i = 0; i < VG_DU_NUM_SETTINGS; i++)
	{
		const vg_du_setting_def_t *d = vg_DU_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	vg_Fun_RegisterCvar(VG_DU_CVAR_WEAPON, VG_DU_DEF_WEAPON, CVAR_ARCHIVE);
	vg_Fun_RegisterCvar(VG_DU_CVAR_SPAWN1, "", CVAR_ARCHIVE);
	vg_Fun_RegisterCvar(VG_DU_CVAR_SPAWN2, "", CVAR_ARCHIVE);
	trap_Cvar_Register(&vg_duel_botstate, "vg_duel_botstate", "", CVAR_TEMP);
	/* A fresh server process after a kill mid-mode: take the saved
	 * Omni-bot value back from the state file (g_vg_botstate.c). */
	vg_BotState_Recover("duel", "vg_duel_botstate", vg_duel_botstate.string);
}

static void vg_DU_Init(void)
{
	/* Every map (and map_restart) starts clean: no queue, no score. */
	Com_Memset(&s_du, 0, sizeof(s_du));
	vg_DU_Reset(&s_du.r);
	vg_DU_QClear(&s_du.q);
	s_du.p.a          = -1;
	s_du.p.b          = -1;
	s_du.matchWinner  = -1;
	s_du.roundWinner  = -1;
	s_du.mapEndLeader = -1;
	s_du.goneSlot     = -1;
}

/** 1 Axis, 2 Allies, 0 otherwise (spectators, connecting). */
static int vg_DU_Team(const gentity_t *e)
{
	if (!e->inuse || !e->client || e->client->pers.connected != CON_CONNECTED)
	{
		return 0;
	}
	if (e->client->sess.sessionTeam == TEAM_AXIS)
	{
		return 1;
	}
	return e->client->sess.sessionTeam == TEAM_ALLIES ? 2 : 0;
}

static int vg_DU_Connected(int slot)
{
	return slot >= 0 && slot < MAX_CLIENTS && g_entities[slot].inuse && g_entities[slot].client
	       && g_entities[slot].client->pers.connected == CON_CONNECTED;
}

static int vg_DU_IsBot(const gentity_t *e)
{
	return (e->r.svFlags & SVF_BOT) ? 1 : 0;
}

static int vg_DU_Alive(const gentity_t *e)
{
	return e->client && e->health > 0 && !(e->client->ps.pm_flags & PMF_LIMBO) && e->client->ps.pm_type != PM_DEAD;
}

static int vg_DU_IsDuelist(int slot)
{
	return slot >= 0 && (slot == s_du.p.a || slot == s_du.p.b);
}

/** The side a duelist plays on: a = Axis (1), b = Allies (2). */
static int vg_DU_SideOf(int slot)
{
	return slot == s_du.p.a ? 1 : (slot == s_du.p.b ? 2 : 0);
}

static int vg_DU_Active(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_DU_MODE_NAME)
	       && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       && g_gametype.integer != GT_WOLF_LMS;
}

static const char *vg_DU_Name(int slot)
{
	if (vg_DU_Connected(slot))
	{
		return g_entities[slot].client->pers.netname;
	}
	return (slot >= 0 && slot == s_du.goneSlot && s_du.goneName[0]) ? s_du.goneName : "?";
}

/** Our own team move: SetTeam with force, flagged for the team hook. */
static qboolean vg_DU_Move(gentity_t *ent, const char *team)
{
	qboolean ok;

	s_du.moving = 1;
	ok          = SetTeam(ent, team, qtrue, WP_NONE, WP_NONE, qfalse);
	s_du.moving = 0;
	if (!ok)
	{
		G_LogPrintf("VG_Duel: move client=%d team=%s refused\n", (int)(ent - g_entities), team);
	}
	return ok;
}

static void vg_DU_Xp(int slot, int xp, const char *why)
{
	if (xp <= 0 || !vg_DU_Connected(slot))
	{
		return;
	}
	/* Battle sense like every mode reward: a weapon skill would give
	 * the winner a better gun in the next match. */
	G_AddSkillPoints(&g_entities[slot], SK_BATTLE_SENSE, (float)xp, why);
	s_du.cl[slot].xp += xp;
}

/** Tell a (human) player his queue place. */
static void vg_DU_TellPos(int slot)
{
	int pos = vg_DU_QPos(&s_du.q, slot);

	if (!pos || vg_DU_IsBot(&g_entities[slot]))
	{
		return;
	}
	trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^31v1 Duel:^7 you are number %d in the queue", pos)));
}

/* ------------------------------------------------------------------ */
/* Omni-bot                                                           */
/* ------------------------------------------------------------------ */

/*
 * Omni-bot's own team balancing ("bot balanceteams 1") would keep
 * moving bots between the teams to even them out - with one player per
 * team and everybody else watching, that is a "team" command per bot
 * per balance check, every one of them refused (or worse, a duelist
 * moved). Switched off while Duel runs, the old value comes back when
 * it ends: the bookkeeping of Zombie (vg_zombie_botstate). Bots that
 * Omni-bot adds or that try to join a team are queued like humans.
 */
static void vg_DU_ManageBots(void)
{
	int want;

	if (level.time < s_du.nextBotCheck)
	{
		return;
	}
	s_du.nextBotCheck = level.time + VG_DU_BOTS_MS;
	want              = vg_Fun_IsActive() && vg_Mode_IsSelected(VG_DU_MODE_NAME) && g_gametype.integer != GT_WOLF_LMS;
	/* v0.22.0: the save / switch off / restore steps live in
	 * g_vg_botstate.c now (One in the Chamber uses the same), with the
	 * same "VG_Duel: bots saved|restore balance=N" log lines as before. */
	vg_BotState_ManageBalance("duel", "vg_duel_botstate", want, "VG_Duel");
}

/* ------------------------------------------------------------------ */
/* Spawn points                                                       */
/* ------------------------------------------------------------------ */

/**
 * Spawn spots of one team: active ones only (the rules of
 * SelectRandomTeamSpawnPoint), or every one (activeOnly 0: the spots of
 * forward spawns nobody holds yet are good standing places in the middle
 * of the map, used for the mixed fallback pair).
 */
static int vg_DU_CollectSpots(const char *classname, float *out, int max, int activeOnly)
{
	gentity_t *spot = NULL;
	int       n     = 0;

	while ((spot = G_Find(spot, FOFS(classname), classname)) != NULL && n < max)
	{
		if (activeOnly && (!(spot->spawnflags & 2) || spot->entstate == STATE_INVISIBLE || spot->entstate == STATE_UNDERCONSTRUCTION))
		{
			continue;
		}
		out[n * 3]     = spot->s.origin[0];
		out[n * 3 + 1] = spot->s.origin[1];
		out[n * 3 + 2] = spot->s.origin[2];
		n++;
	}
	return n;
}

/** Face from one point towards another (yaw only, level view). */
static void vg_DU_Face(const vec3_t from, const vec3_t to, vec3_t ang)
{
	vec3_t d;

	VectorSubtract(to, from, d);
	d[2] = 0;
	vectoangles(d, ang);
	ang[PITCH] = 0;
	ang[ROLL]  = 0;
}

/**
 * @brief The duel spawn points for the next match: the two fixed ones
 *        (_spawn1 for a, _spawn2 for b) when both are valid, else the
 *        automatic pair from the active team spawn points
 *        (vg_DU_PickSpawnPair: far apart, within _spawndist). Both face
 *        each other unless a fixed point names its own yaw. No usable
 *        point: the stock spawn is used (haveSpots 0).
 */
static void vg_DU_ChooseSpots(void)
{
	static float ax[VG_DU_MAX_SPOTS * 3], al[VG_DU_MAX_SPOTS * 3];
	char         s1[64], s2[64];
	float        f1[4], f2[4];
	int          nax, nal, ia, ib, r, mixed = 0;

	s_du.haveSpots = 0;
	vg_Fun_GetString(VG_DU_CVAR_SPAWN1, "", s1, sizeof(s1));
	vg_Fun_GetString(VG_DU_CVAR_SPAWN2, "", s2, sizeof(s2));
	if (s1[0] && s2[0] && vg_DU_ParseSpawn(s1, f1) && vg_DU_ParseSpawn(s2, f2))
	{
		VectorCopy(f1, s_du.spotA);
		VectorCopy(f2, s_du.spotB);
		vg_DU_Face(s_du.spotA, s_du.spotB, s_du.angA);
		vg_DU_Face(s_du.spotB, s_du.spotA, s_du.angB);
		if (f1[3] != 0.f)
		{
			s_du.angA[YAW] = f1[3];
		}
		if (f2[3] != 0.f)
		{
			s_du.angB[YAW] = f2[3];
		}
		s_du.haveSpots = 1;
		G_LogPrintf("VG_Duel: spawns fixed a=%.0f,%.0f,%.0f b=%.0f,%.0f,%.0f\n", s_du.spotA[0], s_du.spotA[1], s_du.spotA[2],
		            s_du.spotB[0], s_du.spotB[1], s_du.spotB[2]);
		return;
	}
	if (s1[0] || s2[0])
	{
		G_LogPrintf("VG_Duel: spawn1/spawn2 need both \"x y z [yaw]\" values, using the automatic pair\n");
	}
	nax = vg_DU_CollectSpots("team_CTF_redspawn", ax, VG_DU_MAX_SPOTS, 1);
	nal = vg_DU_CollectSpots("team_CTF_bluespawn", al, VG_DU_MAX_SPOTS, 1);
	r   = vg_DU_PickSpawnPair(ax, nax, al, nal, (float)vg_DU_Get(VG_DU_SPAWNDIST), &ia, &ib);
	if (r == 1 && vg_DU_Get(VG_DU_SPAWNDIST) > 0)
	{
		/* Every Axis spawn is farther than _spawndist from every Allied
		 * one (oasis: 5329 units; the bots never met in 90 s and every
		 * round was a draw by the clock). Then any two spawn points of
		 * the map may be the pair, whatever team they belong to: the
		 * duelists are teleported there anyway. */
		static float all[VG_DU_MAX_SPOTS * 2 * 3];
		int          m, ma, mb, n;   /* own indices: ia / ib stay the cross-team fallback */

		/* Every spawn spot of both teams, held or not. */
		n  = vg_DU_CollectSpots("team_CTF_redspawn", all, VG_DU_MAX_SPOTS, 0);
		n += vg_DU_CollectSpots("team_CTF_bluespawn", all + n * 3, VG_DU_MAX_SPOTS, 0);
		if (vg_DU_PickSpawnPair(all, n, all, n, (float)vg_DU_Get(VG_DU_SPAWNDIST), &ma, &mb) == 2)
		{
			for (m = 0; m < 3; m++)
			{
				s_du.spotA[m] = all[ma * 3 + m];
				s_du.spotB[m] = all[mb * 3 + m];
			}
			s_du.spotA[2] += VG_DU_SPAWN_Z;
			s_du.spotB[2] += VG_DU_SPAWN_Z;
			mixed          = 1;
		}
	}
	if (!r)
	{
		G_LogPrintf("VG_Duel: no active team spawn points (axis=%d allies=%d), stock spawns\n", nax, nal);
		return;
	}
	if (!mixed)
	{
		VectorSet(s_du.spotA, ax[ia * 3], ax[ia * 3 + 1], ax[ia * 3 + 2] + VG_DU_SPAWN_Z);
		VectorSet(s_du.spotB, al[ib * 3], al[ib * 3 + 1], al[ib * 3 + 2] + VG_DU_SPAWN_Z);
	}
	vg_DU_Face(s_du.spotA, s_du.spotB, s_du.angA);
	vg_DU_Face(s_du.spotB, s_du.spotA, s_du.angB);
	s_du.haveSpots = 1;
	G_LogPrintf("VG_Duel: spawns auto a=%.0f,%.0f,%.0f b=%.0f,%.0f,%.0f dist=%.0f mixed=%d\n", s_du.spotA[0], s_du.spotA[1],
	            s_du.spotA[2], s_du.spotB[0], s_du.spotB[1], s_du.spotB[2], Distance(s_du.spotA, s_du.spotB), mixed);
}

/* ------------------------------------------------------------------ */
/* Who stands where                                                   */
/* ------------------------------------------------------------------ */

static void vg_DU_ClearPairSlot(int slot)
{
	if (s_du.p.a == slot)
	{
		s_du.p.a = -1;
	}
	if (s_du.p.b == slot)
	{
		s_du.p.b = -1;
	}
}

/**
 * @brief Keep the teams in line with the pair and the queue, every
 *        frame while the mode runs: a non-duelist on a team goes to the
 *        spectators and into the queue (he wanted to play), a duelist on
 *        the wrong side is moved to his side. Disconnects are handled in
 *        vg_DU_ClientDisconnect; a duelist who went to the spectators is
 *        a forfeit (vg_DU_CheckPair).
 */
static void vg_DU_PlaceAll(void)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];
		int       t  = vg_DU_Team(e);

		if (!t)
		{
			/* A duelist just taken from the queue: to his side now. If the
			 * server refuses (a locked or full team), he loses the place
			 * and the next one in the queue gets it - no endless retries. */
			if (vg_DU_IsDuelist(i) && s_du.cl[i].joining && vg_DU_Connected(i))
			{
				if (!vg_DU_Move(e, vg_DU_SideOf(i) == 1 ? "r" : "b"))
				{
					vg_DU_ClearPairSlot(i);
					s_du.cl[i].joining = 0;
				}
			}
			/* A spectator in the queue who disconnected is dropped in
			 * vg_DU_ClientDisconnect; nothing to do for the others. */
			continue;
		}
		s_du.cl[i].joining = 0;   /* on a team: seated */
		if (vg_DU_IsDuelist(i))
		{
			if (t != vg_DU_SideOf(i))
			{
				vg_DU_Move(e, vg_DU_SideOf(i) == 1 ? "r" : "b");
			}
			continue;
		}
		/* A bot on a team who is not a duelist waits in the queue ON his
		 * team, dead in limbo (the spawn rule blocks him): Omni-bot kicks
		 * bots that sit in the spectators and adds new ones, so a queued
		 * bot as a spectator was kicked and re-added every 4.5 s in the
		 * rig (2026-12-08) and never got his turn. Humans spectate (free
		 * camera, they can follow the duel). */
		if (e->r.svFlags & SVF_BOT)
		{
			vg_DU_QAdd(&s_du.q, i);
			if (vg_DU_Alive(e))
			{
				limbo(e, qfalse);
			}
			continue;
		}
		/* A player on a team who is not a duelist: into the queue. */
		s_du.cl[i].optedOut = 0;
		vg_DU_QAdd(&s_du.q, i);
		if (vg_DU_Move(e, "s"))
		{
			vg_DU_TellPos(i);
		}
	}
}

/**
 * @brief Mark the duelists that are new in the pair since oldA / oldB:
 *        they come from the queue, i.e. from the spectators, and still
 *        have to be moved to their side (vg_DU_PlaceAll).
 */
static void vg_DU_MarkNew(int oldA, int oldB)
{
	int k;

	for (k = 0; k < 2; k++)
	{
		int slot = k == 0 ? s_du.p.a : s_du.p.b;

		if (slot >= 0 && slot < MAX_CLIENTS && slot != oldA && slot != oldB)
		{
			s_du.cl[slot].joining = 1;
		}
	}
}

/** vg_DU_FillPair plus vg_DU_MarkNew for the ones it took from the queue. */
static void vg_DU_Fill(void)
{
	int oldA = s_du.p.a, oldB = s_du.p.b;

	vg_DU_FillPair(&s_du.p, &s_du.q);
	vg_DU_MarkNew(oldA, oldB);
}

/* ------------------------------------------------------------------ */
/* Rounds and matches                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief A round is decided (kill, clock, forfeit): score, XP, banner,
 *        log. result is VG_DU_RES_*; forfeitBy the slot that left, -1.
 */
static void vg_DU_RoundOver(int result, int reason, int forfeitBy)
{
	int winner = result == VG_DU_RES_A ? s_du.p.a : (result == VG_DU_RES_B ? s_du.p.b : -1);
	int over   = 0, secs = s_du.roundStart ? (level.time - s_du.roundStart) / 1000 : 0;
	int a = s_du.p.a, b = s_du.p.b;
	/* A forfeit during the countdown ends the round being prepared: its
	 * number is one more than the rounds played so far (rig 2026-12-08
	 * logged "round=0 ... duration=17" for a /leave in the countdown of a
	 * new match, the duration being the last match's last round). */
	int roundNo = s_du.r.round + (s_du.r.phase == VG_DU_PH_PREP ? 1 : 0);

	if (s_du.r.phase == VG_DU_PH_PREP)
	{
		secs = 0;
	}

	if (reason == VG_DU_R_FORFEIT)
	{
		over = 1;
	}
	else if (winner >= 0)
	{
		over = vg_DU_RoundWin(&s_du.p, winner, vg_DU_Get(VG_DU_WINS)) == 1;
	}
	else if (reason == VG_DU_R_ABORT)
	{
		over = 1;
	}
	s_du.roundWinner = winner;
	if (winner >= 0 && reason != VG_DU_R_FORFEIT)
	{
		s_du.cl[winner].roundWins++;
		/* VG_N_: the XP popup reason is translated by the client. */
		vg_DU_Xp(winner, vg_DU_Get(VG_DU_XP_ROUND), VG_N_("duel round won"));
	}
	if (over)
	{
		s_du.matchWinner = winner;
		s_du.loserGone   = forfeitBy >= 0;
		if (winner >= 0)
		{
			s_du.cl[winner].matchWins++;
			vg_DU_Xp(winner, vg_DU_Get(VG_DU_XP_MATCH), VG_N_("duel match won"));
		}
	}
	vg_DU_EndRound(&s_du.r, level.time, (over ? vg_DU_Get(VG_DU_MATCHEND) : vg_DU_Get(VG_DU_ENDTIME)) * 1000, result,
	               reason, over);

	G_LogPrintf("VG_Duel: round=%d end a=%d b=%d result=%s reason=%s score=%d:%d duration=%d\n", roundNo, a, b,
	            vg_DU_ResultWord(result), vg_DU_ReasonWord(reason), s_du.p.sa, s_du.p.sb, secs);
	if (over)
	{
		G_LogPrintf("VG_Duel: match end winner=%d a=%d b=%d score=%d:%d reason=%s\n", winner, a, b, s_du.p.sa, s_du.p.sb,
		            vg_DU_ReasonWord(reason));
	}

	if (reason == VG_DU_R_FORFEIT && winner >= 0)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^31v1 Duel:^7 %s^7 left, %s^7 wins the duel", vg_DU_Name(forfeitBy),
		                                                      vg_DU_Name(winner))));
	}
	else if (over && winner >= 0)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^31v1 Duel:^7 %s^7 wins the duel against %s^7, %d : %d",
		                                                      vg_DU_Name(winner), vg_DU_Name(winner == a ? b : a),
		                                                      winner == a ? s_du.p.sa : s_du.p.sb,
		                                                      winner == a ? s_du.p.sb : s_du.p.sa)));
	}
	else if (winner >= 0)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^31v1 Duel:^7 %s^7 takes round %d (%d : %d)", vg_DU_Name(winner),
		                                                    s_du.r.round, s_du.p.sa, s_du.p.sb)));
	}
	else if (result == VG_DU_RES_DRAW)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^31v1 Duel:^7 round %d is a draw", s_du.r.round)));
	}
	else
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^31v1 Duel:^7 the duel was cancelled")));
	}
}

/**
 * @brief Has a duelist left (to the spectators: /leave, the limbo
 *        menu, an admin's !putteam; or the game)? During a match that
 *        is a forfeit, in WAIT the place simply becomes free. A duelist
 *        on the wrong team is not "left": vg_DU_PlaceAll moves him back.
 */
static void vg_DU_CheckPair(void)
{
	int k;

	for (k = 0; k < 2; k++)
	{
		int slot  = k == 0 ? s_du.p.a : s_du.p.b;
		int other = k == 0 ? s_du.p.b : s_du.p.a;

		if (slot < 0 || (vg_DU_Connected(slot) && (vg_DU_Team(&g_entities[slot]) || s_du.cl[slot].joining)))
		{
			/* On a team, or just paired and not moved yet: still in. */
			continue;
		}
		if (s_du.r.phase == VG_DU_PH_END && s_du.r.matchOver)
		{
			/* The match is decided already: the rotation at NEXT drops
			 * him (vg_DU_OnNext); the banner may still name him. A loser
			 * who left is never queued again. */
			if (slot != s_du.matchWinner)
			{
				s_du.loserGone = 1;
			}
			continue;
		}
		G_LogPrintf("VG_Duel: left client=%d\n", slot);
		if ((s_du.r.phase == VG_DU_PH_PREP || s_du.r.phase == VG_DU_PH_PLAY) && other >= 0)
		{
			/* Forfeit: the other one wins the match (and the next
			 * frames see END + matchOver above). */
			vg_DU_RoundOver(other == s_du.p.a ? VG_DU_RES_A : VG_DU_RES_B, VG_DU_R_FORFEIT, slot);
			continue;
		}
		if (s_du.r.phase == VG_DU_PH_END && other >= 0)
		{
			/* Left during a round banner: the match goes to the other one. */
			s_du.r.matchOver = 1;
			s_du.r.matches++;
			s_du.matchWinner = other;
			s_du.loserGone   = 1;
			s_du.cl[other].matchWins++;
			vg_DU_Xp(other, vg_DU_Get(VG_DU_XP_MATCH), VG_N_("duel match won"));
			G_LogPrintf("VG_Duel: match end winner=%d a=%d b=%d score=%d:%d reason=forfeit\n", other, s_du.p.a, s_du.p.b,
			            s_du.p.sa, s_du.p.sb);
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^31v1 Duel:^7 %s^7 left, %s^7 wins the duel",
			                                                      vg_DU_Name(slot), vg_DU_Name(other))));
			continue;
		}
		vg_DU_ClearPairSlot(slot);   /* WAIT or no opponent: the place is free */
	}
}

/** Fresh spawn for both duelists at their duel points (countdown). */
static void vg_DU_SpawnPair(void)
{
	int k;

	for (k = 0; k < 2; k++)
	{
		int       slot = k == 0 ? s_du.p.a : s_du.p.b;
		gentity_t *e;

		if (!vg_DU_Connected(slot))
		{
			continue;
		}
		e                       = &g_entities[slot];
		s_du.cl[slot].spawnFix  = 1;
		if (vg_DU_Alive(e))
		{
			ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
		}
		else if (!(e->client->ps.pm_flags & PMF_LIMBO))
		{
			limbo(e, qfalse);   /* the spawn rule brings him back next frame */
		}
	}
}

static void vg_DU_OnPrep(void)
{
	if (s_du.r.round == 0)
	{
		/* A new match: new spawn points (objectives may have changed
		 * which spawns are active) and the announcement. */
		vg_DU_ChooseSpots();
		G_LogPrintf("VG_Duel: match start a=%d b=%d wins=%d queue=%d\n", s_du.p.a, s_du.p.b, vg_DU_Get(VG_DU_WINS), s_du.q.n);
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^31v1 DUEL:^7 %s^7 vs %s^7 - first to %d", vg_DU_Name(s_du.p.a),
		                                                  vg_DU_Name(s_du.p.b), vg_DU_Get(VG_DU_WINS))));
	}
	vg_DU_SpawnPair();
}

static void vg_DU_OnRoundStart(void)
{
	s_du.roundStart = level.time;
	G_LogPrintf("VG_Duel: round=%d start a=%d b=%d score=%d:%d\n", s_du.r.round, s_du.p.a, s_du.p.b, s_du.p.sa, s_du.p.sb);
	if (vg_DU_Connected(s_du.p.a))
	{
		trap_SendServerCommand(s_du.p.a, va("cp \"%s\" 1", vg_Tr("^3FIGHT!")));
	}
	if (vg_DU_Connected(s_du.p.b))
	{
		trap_SendServerCommand(s_du.p.b, va("cp \"%s\" 1", vg_Tr("^3FIGHT!")));
	}
}

/** Banner over after a match: rotation, new pair. */
static void vg_DU_OnNext(void)
{
	int winner = s_du.matchWinner, oldA = s_du.p.a, oldB = s_du.p.b, k;

	vg_DU_Rotate(&s_du.p, &s_du.q, winner, vg_DU_Get(VG_DU_ROTATION), s_du.loserGone);
	vg_DU_MarkNew(oldA, oldB);   /* the challengers from the queue */
	/* A stayer who left meanwhile (the game, or to the spectators -
	 * also the winner) is not a duelist any more; FillPair takes the
	 * next one. A new one from the queue is a spectator by design
	 * (joining): only a disconnect drops him. */
	for (k = 0; k < 2; k++)
	{
		int *slot = k == 0 ? &s_du.p.a : &s_du.p.b;

		if (*slot < 0)
		{
			continue;
		}
		if (!vg_DU_Connected(*slot) || (!s_du.cl[*slot].joining && !vg_DU_Team(&g_entities[*slot])))
		{
			s_du.cl[*slot].joining = 0;
			*slot                  = -1;
		}
	}
	s_du.loserGone   = 0;
	s_du.matchWinner = -1;
	s_du.roundWinner = -1;
}

static void vg_DU_OnStop(void)
{
	int i, best = -1;

	G_LogPrintf("VG_Duel: stop matches=%d rounds=%d\n", s_du.r.matches, s_du.r.rounds);
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (s_du.cl[i].matchWins > 0 && (best < 0 || s_du.cl[i].matchWins > s_du.cl[best].matchWins))
		{
			best = i;
		}
	}
	s_du.mapEndShown  = (level.intermissiontime && s_du.r.rounds > 0) ? 1 : 0;
	s_du.mapEndLeader = best;

	/* Switched off during play: the queued players go back to the team
	 * they had when the mode began (or stay spectators), the duelists
	 * get a normal spawn. */
	if (g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];

			if (!vg_DU_Connected(i))
			{
				continue;
			}
			if (!vg_DU_Team(e) && vg_DU_QPos(&s_du.q, i) && s_du.cl[i].preTeam)
			{
				vg_DU_Move(e, s_du.cl[i].preTeam == 1 ? "r" : "b");
			}
			else if (vg_DU_Team(e) && vg_DU_Alive(e))
			{
				ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
			}
		}
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^31v1 Duel^7 is over: normal game rules again")));
	}
	vg_DU_QClear(&s_du.q);
	s_du.p.a = s_du.p.b = -1;
	s_du.p.sa = s_du.p.sb = 0;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		s_du.cl[i].preTeam  = 0;
		s_du.cl[i].spawnFix = 0;
		s_du.cl[i].joining  = 0;
	}
}

static void vg_DU_OnBegin(void)
{
	int i;

	/* Everybody on a team wants to play: into the queue in slot order
	 * (PlaceAll then moves them), so the first two of them duel first. */
	for (i = 0; i < level.maxclients; i++)
	{
		s_du.cl[i].preTeam = vg_DU_Team(&g_entities[i]);
		if (s_du.cl[i].preTeam)
		{
			vg_DU_QAdd(&s_du.q, i);
		}
	}
	vg_DU_FillPair(&s_du.p, &s_du.q);
	G_LogPrintf("VG_Duel: begin wins=%d rotation=%d countdown=%d roundtime=%d queue=%d\n", vg_DU_Get(VG_DU_WINS),
	            vg_DU_Get(VG_DU_ROTATION), vg_DU_Get(VG_DU_COUNTDOWN), vg_DU_Get(VG_DU_ROUNDTIME), s_du.q.n);
	trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^31v1 Duel^7 is on: /duel to join the queue, /leave to leave it")));
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

static void vg_DU_BuildCS(void)
{
	vg_du_cs_t cs;
	int        i;

	Com_Memset(&cs, 0, sizeof(cs));
	cs.a    = -1;
	cs.b    = -1;
	cs.wins = vg_DU_Get(VG_DU_WINS);
	if (s_du.r.phase == VG_DU_PH_OFF)
	{
		s_du.cs[0] = '\0';
		if (s_du.mapEndShown && level.intermissiontime)
		{
			/* Intermission: only the map leader, as "a" (cgame reads it). */
			cs.a = (s_du.mapEndLeader >= 0 && s_du.mapEndLeader < VG_DU_MAX_SLOTS) ? s_du.mapEndLeader : -1;
			if (!vg_DU_PackCS(s_du.cs, sizeof(s_du.cs), &cs))
			{
				s_du.cs[0] = '\0';
			}
		}
		return;
	}
	cs.a    = s_du.p.a;
	cs.b    = s_du.p.b;
	cs.sa   = s_du.p.sa > 99 ? 99 : s_du.p.sa;
	cs.sb   = s_du.p.sb > 99 ? 99 : s_du.p.sb;
	cs.over = (s_du.r.phase == VG_DU_PH_END && s_du.r.matchOver) ? 1 : 0;
	cs.qlen = s_du.q.n;
	for (i = 0; i < s_du.q.n && i < VG_DU_CS_QUEUE; i++)
	{
		cs.q[cs.qn++] = s_du.q.slot[i];
	}
	if (!vg_DU_PackCS(s_du.cs, sizeof(s_du.cs), &cs))
	{
		s_du.cs[0] = '\0';
	}
}

static void vg_DU_Frame(void)
{
	vg_du_in_t in;
	int        ev, aAlive, bAlive;

	vg_DU_ManageBots();
	if (s_du.r.phase == VG_DU_PH_OFF && (!vg_Fun_IsActive() || !vg_Mode_IsSelected(VG_DU_MODE_NAME)))
	{
		vg_DU_BuildCS();
		return;
	}

	if (s_du.r.phase != VG_DU_PH_OFF && vg_DU_Active())
	{
		vg_DU_CheckPair();
		if (s_du.r.phase == VG_DU_PH_WAIT)
		{
			vg_DU_Fill();
		}
		vg_DU_PlaceAll();

		/* A round is decided by whoever is down (any cause), or by the
		 * clock: the healthier one (vg_DU_TimeWinner). */
		if (s_du.r.phase == VG_DU_PH_PLAY && s_du.p.a >= 0 && s_du.p.b >= 0)
		{
			gentity_t *ea = &g_entities[s_du.p.a], *eb = &g_entities[s_du.p.b];

			aAlive = vg_DU_Alive(ea);
			bAlive = vg_DU_Alive(eb);
			if (!aAlive || !bAlive)
			{
				vg_DU_RoundOver(aAlive ? VG_DU_RES_A : (bAlive ? VG_DU_RES_B : VG_DU_RES_DRAW), VG_DU_R_KILL, -1);
			}
			else if (s_du.r.phaseEnd > 0 && level.time >= s_du.r.phaseEnd)
			{
				int w = vg_DU_TimeWinner(ea->health, ea->client->ps.stats[STAT_MAX_HEALTH], eb->health,
				                         eb->client->ps.stats[STAT_MAX_HEALTH]);

				vg_DU_RoundOver(w == 1 ? VG_DU_RES_A : (w == 2 ? VG_DU_RES_B : VG_DU_RES_DRAW), VG_DU_R_TIME, -1);
			}
		}
	}

	Com_Memset(&in, 0, sizeof(in));
	in.now        = level.time;
	in.active     = vg_DU_Active();
	in.ready      = s_du.p.a >= 0 && s_du.p.b >= 0 && vg_DU_Team(&g_entities[s_du.p.a]) == 1
	                && vg_DU_Team(&g_entities[s_du.p.b]) == 2;
	in.candidates = (s_du.p.a >= 0) + (s_du.p.b >= 0) + s_du.q.n;
	in.prepMs     = vg_DU_Get(VG_DU_COUNTDOWN) * 1000;
	in.playMs     = vg_DU_Get(VG_DU_ROUNDTIME) * 1000;
	in.endMs      = vg_DU_Get(VG_DU_ENDTIME) * 1000;
	in.matchEndMs = vg_DU_Get(VG_DU_MATCHEND) * 1000;
	in.maxMatches = vg_DU_Get(VG_DU_MATCHES);

	ev = vg_DU_Step(&s_du.r, &in);

	if (ev & VG_DU_EV_BEGIN)
	{
		vg_DU_OnBegin();
		vg_DU_PlaceAll();
	}
	if (ev & VG_DU_EV_STOP)
	{
		vg_DU_OnStop();
	}
	if (ev & VG_DU_EV_ROUND_END)
	{
		/* Only the state machine's own cancel (a pair that fell apart);
		 * every other round end went through vg_DU_RoundOver. */
		G_LogPrintf("VG_Duel: round=%d end result=none reason=abort\n", s_du.r.round);
		s_du.matchWinner = -1;
	}
	if (ev & VG_DU_EV_MAPEND)
	{
		G_LogPrintf("VG_Duel: matches=%d reached, map ends\n", in.maxMatches);
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^31v1 Duel:^7 all %d duels played", in.maxMatches)));
		G_LogExit("Duel match limit reached.");
	}
	if (ev & VG_DU_EV_NEXT)
	{
		vg_DU_OnNext();
		vg_DU_Fill();
		vg_DU_PlaceAll();
	}
	if ((ev & VG_DU_EV_WAIT) && !(ev & VG_DU_EV_NEXT) && in.candidates < 2)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^31v1 Duel:^7 waiting for a second player - /duel to join")));
	}
	if (ev & VG_DU_EV_PREP)
	{
		vg_DU_OnPrep();
	}
	if (ev & VG_DU_EV_ROUND_START)
	{
		vg_DU_OnRoundStart();
	}
	vg_DU_BuildCS();
}

/* ------------------------------------------------------------------ */
/* Gameplay hooks                                                     */
/* ------------------------------------------------------------------ */

static void vg_DU_PreMove(gentity_t *ent, usercmd_t *ucmd)
{
	int slot;

	if (s_du.r.phase == VG_DU_PH_OFF || !ent->client)
	{
		return;
	}
	slot = (int)(ent - g_entities);
	if (!vg_DU_IsDuelist(slot) || !vg_DU_Alive(ent))
	{
		return;
	}
	if (s_du.cl[slot].spawnFix)
	{
		/* First think after the round spawn: to the duel point, facing
		 * the opponent (TeleportPlayer: no lerp, links the entity). */
		s_du.cl[slot].spawnFix = 0;
		if (s_du.haveSpots)
		{
			TeleportPlayer(ent, slot == s_du.p.a ? s_du.spotA : s_du.spotB, slot == s_du.p.a ? s_du.angA : s_du.angB);
		}
		/* Full health for both: ClientSpawn gives a player with the
		 * battle-sense health skill his max minus 15 ("extra max health,
		 * but don't spawn with that much"); with the max capped at 100
		 * (vg_DU_MaxHealth) an experienced duelist started on 85 against
		 * 100 (rig 2026-12-08). */
		if (ent->health > 0 && ent->client->ps.stats[STAT_MAX_HEALTH] > 0)
		{
			ent->health = ent->client->ps.stats[STAT_HEALTH] = ent->client->ps.stats[STAT_MAX_HEALTH];
		}
	}
	if (s_du.r.phase == VG_DU_PH_PREP)
	{
		/* The countdown: both stand still (no move, jump or shot), but
		 * may look around - the view is not frozen, so there is nothing
		 * to re-base afterwards. */
		ucmd->forwardmove = 0;
		ucmd->rightmove   = 0;
		ucmd->upmove      = 0;
		ucmd->buttons    &= ~BUTTON_ATTACK;
		ucmd->wbuttons   &= ~(WBUTTON_ATTACK2 | WBUTTON_RELOAD);
		ucmd->doubleTap   = 0;
		VectorClear(ent->client->ps.velocity);
	}
}

static int vg_DU_SpawnRule(gentity_t *ent)
{
	int slot;

	if (s_du.r.phase == VG_DU_PH_OFF || !ent->client || !vg_DU_Team(ent))
	{
		return VG_MODE_SPAWN_STOCK;
	}
	slot = (int)(ent - g_entities);
	if (s_du.r.phase == VG_DU_PH_PREP && vg_DU_IsDuelist(slot))
	{
		return VG_MODE_SPAWN_NOW;   /* the countdown: in at once */
	}
	/* A downed duelist waits for the next countdown (the round is
	 * decided); in WAIT a lone player waits for an opponent. */
	return VG_MODE_SPAWN_BLOCK;
}

static void vg_DU_ClientDisconnect(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	if (s_du.r.phase != VG_DU_PH_OFF)
	{
		if (vg_DU_QRemove(&s_du.q, clientNum))
		{
			G_LogPrintf("VG_Duel: queue leave client=%d why=disconnect\n", clientNum);
		}
		/* A duelist stays in the pair: the next frame's vg_DU_CheckPair
		 * sees the slot is free (not connected = left) and decides the
		 * forfeit by the same rule as a duelist who went to spectate.
		 * His name is kept for that announcement. */
		if (vg_DU_IsDuelist(clientNum) && g_entities[clientNum].client)
		{
			s_du.goneSlot = clientNum;
			Q_strncpyz(s_du.goneName, g_entities[clientNum].client->pers.netname, sizeof(s_du.goneName));
		}
	}
	Com_Memset(&s_du.cl[clientNum], 0, sizeof(s_du.cl[clientNum]));
}

static int vg_DU_DamageAllowed(gentity_t *targ, gentity_t *attacker)
{
	/* Countdown and banner: a truce. Self damage and the world as usual. */
	if (s_du.r.phase != VG_DU_PH_PREP && s_du.r.phase != VG_DU_PH_END)
	{
		return 1;
	}
	if (!targ || !attacker || targ == attacker || !targ->client || !attacker->client)
	{
		return 1;
	}
	return 0;
}

static int vg_DU_SpawnWeapons(gclient_t *client)
{
	char word[32];
	int  kind, mode = VG_WW_NONE, slot;

	if (s_du.r.phase == VG_DU_PH_OFF || !client)
	{
		return 0;
	}
	slot = (int)(client - level.clients);
	if (!vg_DU_IsDuelist(slot))
	{
		return 0;
	}
	/* _weapon: "class" = the stock class loadout; any weapon-war word
	 * ("smg", "pistol", "knife", "rifle", ...) = exactly that weapon and
	 * the knife, WITHOUT the class tools (no grenades, syringes, ammo
	 * packs): both get the same. A typo falls back to "class". */
	vg_Fun_GetString(VG_DU_CVAR_WEAPON, VG_DU_DEF_WEAPON, word, sizeof(word));
	kind = vg_HNS_Loadout(word, VG_WW_NONE, &mode, NULL);
	if (kind != VG_HNS_LO_WAR || mode == VG_WW_NONE || (mode == VG_WW_VENOM && !vg_FunVenom_Allowed()))
	{
		return 0;
	}
	return vg_FunWeaponWar_GiveMode(client, mode, qfalse) ? 1 : 0;
}

static int vg_DU_CanPickupWeapon(gentity_t *ent)
{
	/* An equal duel: no weapon from the floor (ammo packs are not
	 * weapons and stay allowed). */
	if (s_du.r.phase == VG_DU_PH_OFF || !ent || !ent->client)
	{
		return 1;
	}
	return vg_DU_IsDuelist((int)(ent - g_entities)) ? 0 : 1;
}

static int vg_DU_MaxHealth(gclient_t *client, int stockMax)
{
	int slot;

	/* Equal health for both: the stock base of 100, without the medic
	 * team bonus (a medic duelist's own class would raise his max) and
	 * the battle-sense bonus (XP would decide duels). */
	if (s_du.r.phase == VG_DU_PH_OFF || !client)
	{
		return stockMax;
	}
	slot = (int)(client - level.clients);
	return vg_DU_IsDuelist(slot) ? 100 : stockMax;
}

static int vg_DU_TeamCommand(gentity_t *ent, int *team)
{
	int slot, pos;

	if (s_du.r.phase == VG_DU_PH_OFF || !ent->client || s_du.moving)
	{
		return VG_MODE_TEAM_OK;
	}
	slot = (int)(ent - g_entities);
	if (*team != TEAM_AXIS && *team != TEAM_ALLIES)
	{
		/* To the spectators: a duelist gives up (CheckPair), a queued
		 * player leaves the queue (the limbo menu's SPECTATE). */
		if (vg_DU_QRemove(&s_du.q, slot))
		{
			s_du.cl[slot].optedOut = 1;
			G_LogPrintf("VG_Duel: queue leave client=%d why=spectate\n", slot);
		}
		return VG_MODE_TEAM_OK;
	}
	if (vg_DU_IsDuelist(slot))
	{
		/* Own side again = a class change from the limbo menu; the other
		 * side is not his to choose. */
		return (*team == TEAM_AXIS ? 1 : 2) == vg_DU_SideOf(slot) ? VG_MODE_TEAM_OK : VG_MODE_TEAM_REFUSE;
	}
	/* A bot (Omni-bot puts its bots on a team) may join: it waits in
	 * the queue on that team in limbo (vg_DU_PlaceAll queues it). */
	if (ent->r.svFlags & SVF_BOT)
	{
		vg_DU_QAdd(&s_du.q, slot);
		return VG_MODE_TEAM_OK;
	}
	/* Anybody else who wants to play: into the queue. */
	s_du.cl[slot].optedOut = 0;
	pos                    = vg_DU_QAdd(&s_du.q, slot);
	if (pos)
	{
		vg_DU_TellPos(slot);
	}
	return VG_MODE_TEAM_REFUSE;
}

static int vg_DU_BlocksObjectiveEnd(void)
{
	return s_du.r.phase != VG_DU_PH_OFF;
}

static void vg_DU_Timelimit(void)
{
	/* The map ends during a round: nobody wins it (the match score so
	 * far stays in the log). */
	if (s_du.r.phase == VG_DU_PH_PLAY || s_du.r.phase == VG_DU_PH_PREP)
	{
		vg_DU_EndRound(&s_du.r, level.time, vg_DU_Get(VG_DU_ENDTIME) * 1000, VG_DU_RES_NONE, VG_DU_R_MAPTIME, 0);
		G_LogPrintf("VG_Duel: round=%d end a=%d b=%d result=none reason=maptime score=%d:%d\n", s_du.r.round, s_du.p.a,
		            s_du.p.b, s_du.p.sa, s_du.p.sb);
		vg_DU_BuildCS();
	}
}

/* ------------------------------------------------------------------ */
/* Client commands                                                    */
/* ------------------------------------------------------------------ */

/** /duel: join the queue (or say where you stand). */
void vg_ModeDuel_JoinCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	int slot = (int)(ent - g_entities), pos;

	(void)dwCommand;
	(void)value;
	if (s_du.r.phase == VG_DU_PH_OFF)
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("1v1 Duel is not running on this server right now.")));
		return;
	}
	if (vg_DU_IsDuelist(slot))
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("You are in the duel right now.")));
		return;
	}
	s_du.cl[slot].optedOut = 0;
	pos                    = vg_DU_QPos(&s_du.q, slot);
	if (!pos)
	{
		pos = vg_DU_QAdd(&s_du.q, slot);
		G_LogPrintf("VG_Duel: queue join client=%d pos=%d\n", slot, pos);
	}
	trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("You are number %d in the duel queue (/leave to leave it).", pos)));
	vg_DU_TellPos(slot);
}

/** /leave: leave the queue; a duelist gives up his match. */
void vg_ModeDuel_LeaveCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	int slot = (int)(ent - g_entities);

	(void)dwCommand;
	(void)value;
	if (s_du.r.phase == VG_DU_PH_OFF)
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("1v1 Duel is not running on this server right now.")));
		return;
	}
	s_du.cl[slot].optedOut = 1;
	if (vg_DU_IsDuelist(slot))
	{
		/* To the spectators; the next frame's pair check counts it as a
		 * forfeit. */
		G_LogPrintf("VG_Duel: queue leave client=%d why=duelist\n", slot);
		vg_DU_Move(ent, "s");
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("You left the duel.")));
		return;
	}
	if (vg_DU_QRemove(&s_du.q, slot))
	{
		G_LogPrintf("VG_Duel: queue leave client=%d why=command\n", slot);
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("You left the duel queue.")));
		return;
	}
	trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("You are not in the duel queue (/duel to join it).")));
}

/* ------------------------------------------------------------------ */
/* Presentation, admin, stats                                         */
/* ------------------------------------------------------------------ */

static void vg_DU_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_du.cs[0])
	{
		Info_SetValueForKey(info, VG_DU_CS_KEY, s_du.cs);
	}
}

static void vg_DU_RoundInfo(vg_mode_cs_t *out)
{
	switch (s_du.r.phase)
	{
	case VG_DU_PH_WAIT: out->phase = VG_MODE_PH_WAIT; break;
	case VG_DU_PH_PREP: out->phase = VG_MODE_PH_PREP; break;
	case VG_DU_PH_PLAY: out->phase = VG_MODE_PH_PLAY; break;
	case VG_DU_PH_END:  out->phase = VG_MODE_PH_END;  break;
	default:            out->phase = VG_MODE_PH_IDLE; break;
	}
	/* "round" = rounds played on the map (the VG_Mode line and the
	 * framework's "played at least one round"); the round of the match
	 * and the score are in "vgd". Players, not teams, score: no team
	 * round wins. */
	out->round      = s_du.r.rounds;
	out->maxRounds  = 0;
	out->phaseEnd   = s_du.r.phaseEnd > 0 ? s_du.r.phaseEnd : 0;
	out->axisWins   = 0;
	out->alliesWins = 0;
	if (s_du.r.result == VG_DU_RES_DRAW)
	{
		out->winner = VG_MODE_WIN_DRAW;
	}
	else
	{
		out->winner = s_du.roundWinner >= 0 ? VG_MODE_WIN_PLAYER : VG_MODE_WIN_NONE;
	}
	out->mvp = s_du.roundWinner;
	if (level.intermissiontime)
	{
		/* The map result: the player with the most duels won. */
		out->winner = VG_MODE_WIN_PLAYER;
		out->mvp    = s_du.mapEndLeader;
	}
	if (out->mvp < -1 || out->mvp >= MAX_CLIENTS)
	{
		out->mvp = -1;
	}
}

static void vg_DU_AddInfo(char *buf, int size)
{
	if (s_du.r.phase == VG_DU_PH_OFF && !vg_Mode_IsSelected(VG_DU_MODE_NAME))
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, ", ");
	}
	Q_strcat(buf, size, vg_Tr("1v1 Duel (first to %d, %s)", vg_DU_Get(VG_DU_WINS),
	                          vg_DU_Get(VG_DU_ROTATION) ? vg_TrStr(VG_N_("both rotate")) : vg_TrStr(VG_N_("winner stays"))));
}

static const char *vg_DU_StatusLine(int i)
{
	static const char *phases[VG_DU_PH_COUNT] = { VG_N_("off"), VG_N_("waiting"), VG_N_("countdown"), VG_N_("fighting"), VG_N_("round over") };
	int               ph = (s_du.r.phase >= 0 && s_du.r.phase < VG_DU_PH_COUNT) ? s_du.r.phase : 0;

	switch (i)
	{
	case 0:
		return vg_Tr("1v1 Duel: phase %s, %d duels and %d rounds played, %d in the queue", vg_TrStr(phases[ph]),
		             s_du.r.matches, s_du.r.rounds, s_du.q.n);
	case 1:
		if (s_du.p.a < 0 || s_du.p.b < 0)
		{
			return NULL;
		}
		return vg_Tr("%s^7 %d : %d %s", vg_DU_Name(s_du.p.a), s_du.p.sa, s_du.p.sb, vg_DU_Name(s_du.p.b));
	default:
		return NULL;
	}
}

static int vg_DU_RestartRound(void)
{
	/* !mode restart: the running round is void (no point), the next
	 * countdown follows; in the countdown or the banner it skips ahead. */
	if (s_du.r.phase == VG_DU_PH_PLAY)
	{
		vg_DU_EndRound(&s_du.r, level.time, 2000, VG_DU_RES_NONE, VG_DU_R_ABORT, 0);
		s_du.roundWinner = -1;
		G_LogPrintf("VG_Duel: round=%d end result=none reason=abort\n", s_du.r.round);
		return 1;
	}
	if (s_du.r.phase == VG_DU_PH_PREP || s_du.r.phase == VG_DU_PH_END)
	{
		s_du.r.phaseEnd = level.time;
		return 1;
	}
	return 0;
}

static void vg_DU_StatsFields(char *buf, int size)
{
	Com_sprintf(buf, size, "matches=%d duelrounds=%d winnerclient=%d", s_du.r.matches, s_du.r.rounds,
	            level.intermissiontime ? s_du.mapEndLeader : -1);
}

/**
 * @brief Map clock (v0.22.0, framework hook mapClock): the map-time
 *        setting vg_mode_duel_maptime and, as the round limit that has to end
 *        the map when the clock is off, vg_mode_duel_matches (0 = none, then
 *        maptime 0 falls back to the map's timelimit, g_vg_mode.c).
 */
static int vg_DU_MapClock(int *roundLimit)
{
	*roundLimit = vg_DU_Get(VG_DU_MATCHES);
	return vg_DU_Get(VG_DU_MAPTIME);
}

/*
 * Duel in the framework's table. No legacy switch, no own HUD flag
 * (cgame's Duel lines replace the shared line, see cg_vg_duel.c), not
 * inside the stock LMS gametype.
 */
static const vg_mode_def_t s_vg_duMode =
{
	VG_DU_MODE_NAME,                  /* name: vg_mode duel, !mode duel, callvote mode duel */
	VG_N_("1v1 Duel"),                /* displayName                                          */
	NULL,                             /* legacyCvar: none                                     */
	VG_MODE_F_NO_LMS,
	vg_DU_RegisterCvars,
	vg_DU_Init,
	vg_DU_Frame,
	NULL,                             /* selected: the frame starts the mode itself            */
	NULL,                             /* deselected: the frame stops it (EV_STOP)              */
	vg_DU_PreMove,
	vg_DU_SpawnRule,
	NULL,                             /* playerDie: the frame looks at who is down             */
	vg_DU_ClientDisconnect,
	vg_DU_DamageAllowed,
	vg_DU_SpawnWeapons,
	vg_DU_CanPickupWeapon,
	vg_DU_TeamCommand,
	NULL,                             /* snapshotVisible: everybody sees everybody             */
	vg_DU_BlocksObjectiveEnd,
	vg_DU_Timelimit,
	vg_DU_AppendConfigstring,
	vg_DU_RoundInfo,
	vg_DU_AddInfo,
	vg_DU_StatusLine,
	vg_DU_RestartRound,
	vg_DU_StatsFields,
	NULL,                             /* damageScale: stock damage                             */
	vg_DU_MaxHealth,
	NULL,                             /* postMove: nothing after the move                  */
	NULL,                             /* damageFinal: stock damage after the hit region (v0.22.0)     */
	NULL,                             /* botWeapon: Omni-bot's own weapon choice (v0.22.0)            */
	NULL,                             /* freeForAll: the VG_MODE_F_* flags decide (v0.22.0)          */
	vg_DU_MapClock        /* mapClock: map time while the mode runs (v0.22.0)        */
};

const vg_mode_def_t *vg_ModeDuel_Def(void)
{
	return &s_vg_duMode;
}
