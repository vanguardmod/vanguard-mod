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
 * g_vg_mode_lms.c — the game mode Last Man Standing (vg_mode lms),
 * qagame side. Owner decision 2026-12-07 ("Fun-modes as plugins - Gun
 * Game, LMS, Zombie, Trickjump, ..."), step 6 of the game-mode plan;
 * built after "mach zuerst die fun sachen" (2026-12-08).
 *
 * Rules in one paragraph (long form: docs/GAME_MODES.md "Last Man
 * Standing", the why of every rule: bg_vg_lms.h)
 * -------------------------------------------------------------------
 * Round based. Countdown (everybody spawns, no damage), then the round:
 * nobody respawns unless he still has a life (_lives, default 1). The
 * last player standing (free-for-all, default) or the last team with a
 * player standing (_teams 1) wins the round. After _hurryup seconds -
 * or at once when only one team's players are left in free-for-all -
 * every standing player loses _hurrydamage health every _hurrytick
 * seconds, one more every 10 s of hurry-up (so medic regeneration and
 * health packs cannot stall the round). Dead players spectate from limbo until the next countdown.
 *
 * What lives where
 * ----------------
 * bg_vg_lms.c    the decisions: settings table, downed / life rules,
 *                round phases, the winner, hurry-up timing, the "vgl"
 *                configstring (unit-tested, also used by cgame).
 * this file      the glue: settings cache, who is still in, spawns,
 *                loadouts, the hurry-up damage, framework hooks, XP,
 *                messages and games.log lines.
 * cg_vg_lms.c    the HUD lines, the winner banner, the map result.
 *
 * Players are not tracked through player_die alone: the per-frame walk
 * (vg_LMS_TrackPlayers) looks at every player's real state (standing,
 * wounded, in limbo, team), so a death by any cause - a bullet, a fall,
 * /kill, the hurry-up, an admin's !slap - is counted the same way, and
 * a revive by a medic is noticed without a revive hook.
 *
 * Idle rule of the framework: every hook below is a no-op (one integer
 * test of s_lms.r.phase) while the round machine is OFF.
 *
 * Clean-room: our own rules and code; no other mod's LMS was looked at.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "g_vg_fun_venom.h"   /* vg_FunVenom_Allowed: no Venom loadout without its assets */
#include "bg_vg_lms.h"
#include "bg_vg_hns.h"        /* vg_HNS_Loadout: the same loadout words as Hide 'n Seek */
#include "bg_vg_funwar.h"     /* VG_WW_*: the weapon-war modes behind the loadout words */
#include "bg_vg_i18n.h"       /* vg_Tr / vg_TrStr / VG_N_: player texts (docs/I18N.md) */

/* How often the settings are re-read (ms of level time): the same cache
 * the other modes use (vg_Fun_GetInt is a registry walk plus a map
 * settings lookup, and the hooks run per client per frame). */
#define VG_LMS_READ_MS 250

/* Per-player state, indexed by client slot; cleared when the slot is
 * freed and at every map start. */
typedef struct
{
	int st;          /* VG_LMS_ST_* in the running round                    */
	int lives;       /* lives left AFTER the current one                    */
	int since;       /* level time DOWNED / WAITING began, 0 = spawn now    */
	int kills;       /* kills this round                                    */
	int xp;          /* XP from LMS this round                              */
	int roundWins;   /* free-for-all: rounds won on this map                */
	int lastTeam;    /* team at the last frame (1/2, 0 = none)              */
	int outAt;       /* seconds into the round he was out, 0 = survived     */
} vg_lms_client_t;

static struct
{
	vg_lms_round_t  r;
	vg_lms_client_t cl[MAX_CLIENTS];
	int             set[VG_LMS_NUM_SETTINGS];
	int             lastRead;
	int             teams;          /* variant of the running round (read at PREP) */
	int             left;           /* players still in (last count)               */
	int             leftAxis;
	int             leftAllies;
	int             total;          /* players at the round start (+ none later)   */
	int             winnerSlot;     /* FFA: winner of the last round, -1           */
	int             wins[3];        /* team round wins (1 Axis, 2 Allies)          */
	/* Map totals for the framework's VG_Mode stats line. */
	int             totalKills;
	int             draws;
	int             hurryRounds;
	char            cs[96];         /* packed "vgl"                                */
	/* The intermission after an LMS map: the mode is OFF there, but
	 * cgame still shows the result (the free-for-all map leader). */
	int             mapEndShown;
	int             mapEndTeams;
	int             mapEndLeader;
} s_lms;

/* ------------------------------------------------------------------ */
/* Settings and small helpers                                         */
/* ------------------------------------------------------------------ */

static int vg_LMS_Get(int i)
{
	if (!s_lms.lastRead || level.time - s_lms.lastRead >= VG_LMS_READ_MS || level.time < s_lms.lastRead)
	{
		int k;

		for (k = 0; k < VG_LMS_NUM_SETTINGS; k++)
		{
			const vg_lms_setting_def_t *d = vg_LMS_Setting(k);

			s_lms.set[k] = vg_LMS_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		s_lms.lastRead = level.time ? level.time : 1;
	}
	return s_lms.set[i];
}

static void vg_LMS_RegisterCvars(void)
{
	int i;

	/* Through the fun registry: archived, shown by vg_status, cup
	 * servers read the cup default, a map's .vgfun can set them
	 * (whitelist in g_vg_funmap_core.c). */
	for (i = 0; i < VG_LMS_NUM_SETTINGS; i++)
	{
		const vg_lms_setting_def_t *d = vg_LMS_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	vg_Fun_RegisterCvar(VG_LMS_CVAR_WEAPON, VG_LMS_DEF_WEAPON, CVAR_ARCHIVE);
}

static void vg_LMS_Init(void)
{
	/* qagame stays loaded over a map change: every map (and every
	 * map_restart) starts clean. */
	Com_Memset(&s_lms, 0, sizeof(s_lms));
	vg_LMS_Reset(&s_lms.r);
	s_lms.winnerSlot   = -1;
	s_lms.mapEndLeader = -1;
}

/** 1 Axis, 2 Allies, 0 otherwise (spectators, connecting). */
static int vg_LMS_Team(const gentity_t *e)
{
	if (!e->inuse || !e->client || e->client->pers.connected != CON_CONNECTED)
	{
		return 0;
	}
	if (e->client->sess.sessionTeam == TEAM_AXIS)
	{
		return VG_LMS_TEAM_AXIS;
	}
	return e->client->sess.sessionTeam == TEAM_ALLIES ? VG_LMS_TEAM_ALLIES : 0;
}

static int vg_LMS_IsBot(const gentity_t *e)
{
	return (e->r.svFlags & SVF_BOT) ? 1 : 0;
}

static int vg_LMS_Alive(const gentity_t *e)
{
	return e->client && e->health > 0 && !(e->client->ps.pm_flags & PMF_LIMBO) && e->client->ps.pm_type != PM_DEAD;
}

static int vg_LMS_InLimbo(const gentity_t *e)
{
	return e->client && (e->client->ps.pm_flags & PMF_LIMBO);
}

/** Should LMS run rounds now? */
static int vg_LMS_Active(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_LMS_MODE_NAME)
	       && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       /* The stock LMS gametype has its own rounds: refused by the
	        * framework flag too, this is the belt to those braces. */
	       && g_gametype.integer != GT_WOLF_LMS;
}

/** Seconds since the round (PLAY) began. */
static int vg_LMS_RoundSecs(void)
{
	return s_lms.r.roundStart ? (level.time - s_lms.r.roundStart) / 1000 : 0;
}

static void vg_LMS_Xp(int slot, int xp, const char *why)
{
	if (xp <= 0 || slot < 0 || slot >= MAX_CLIENTS || !g_entities[slot].client)
	{
		return;
	}
	/* Battle sense, like every other mode's reward: surviving is about
	 * awareness, and a weapon skill would hand the next round's winner
	 * a better gun on top. */
	G_AddSkillPoints(&g_entities[slot], SK_BATTLE_SENSE, (float)xp, why);
	s_lms.cl[slot].xp += xp;
}

/** Fresh spawn for a team player (countdown, mode end). */
static void vg_LMS_Respawn(gentity_t *ent)
{
	if (vg_LMS_Alive(ent))
	{
		/* Alive: the stock respawn path without a death (new spawn
		 * point, loadout, full health). */
		ClientSpawn(ent, qfalse, qfalse, qtrue, qtrue);
	}
	else if (!vg_LMS_InLimbo(ent))
	{
		/* Wounded: to limbo; the spawn rule brings him back next frame
		 * (the stock code delays an instant respawn by one frame). */
		limbo(ent, qfalse);
	}
}

/* ------------------------------------------------------------------ */
/* Round events                                                       */
/* ------------------------------------------------------------------ */

static void vg_LMS_ClearRoundState(void)
{
	int i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_lms_client_t *c = &s_lms.cl[i];

		c->st    = VG_LMS_ST_NONE;
		c->lives = 0;
		c->since = 0;
		c->kills = 0;
		c->xp    = 0;
		c->outAt = 0;
	}
	s_lms.left       = 0;
	s_lms.leftAxis   = 0;
	s_lms.leftAllies = 0;
	s_lms.total      = 0;
}

static void vg_LMS_OnBegin(void)
{
	G_LogPrintf("VG_LMS: begin teams=%d lives=%d roundtime=%d hurryup=%d hurrydamage=%d hurrytick=%d rounds=%d\n",
	            vg_LMS_Get(VG_LMS_TEAMS), vg_LMS_Get(VG_LMS_LIVES), vg_LMS_Get(VG_LMS_ROUNDTIME),
	            vg_LMS_Get(VG_LMS_HURRYUP), vg_LMS_Get(VG_LMS_HURRYDAMAGE), vg_LMS_Get(VG_LMS_HURRYTICK),
	            vg_LMS_Get(VG_LMS_ROUNDS));
	trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Last Man Standing^7 is on: the first round starts soon")));
}

/**
 * @brief The countdown begins: everybody gets a fresh spawn and the
 *        round state is cleared. The variant (_teams) is read here, once
 *        per round, so a changed cvar never splits a running round.
 */
static void vg_LMS_OnPrep(void)
{
	int i;

	vg_LMS_ClearRoundState();
	s_lms.teams = vg_LMS_Get(VG_LMS_TEAMS);
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		s_lms.cl[i].lastTeam = vg_LMS_Team(e);
		if (s_lms.cl[i].lastTeam)
		{
			vg_LMS_Respawn(e);
		}
	}
	trap_SendServerCommand(-1, va("cpm \"%s\n\"", s_lms.teams
	                              ? vg_Tr("^3Last Man Standing:^7 round %d starts in %d seconds, the last team standing wins",
	                                      s_lms.r.round + 1, vg_LMS_Get(VG_LMS_PREPTIME))
	                              : vg_Tr("^3Last Man Standing:^7 round %d starts in %d seconds, every man for himself",
	                                      s_lms.r.round + 1, vg_LMS_Get(VG_LMS_PREPTIME))));
}

static void vg_LMS_OnRoundStart(void)
{
	int i, lives = vg_LMS_Get(VG_LMS_LIVES);

	s_lms.total = 0;
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t       *e = &g_entities[i];
		vg_lms_client_t *c = &s_lms.cl[i];

		c->lastTeam = vg_LMS_Team(e);
		if (!c->lastTeam)
		{
			continue;
		}
		/* Everybody on a team plays this round. One still in limbo (he
		 * joined in the last second of the countdown) spawns at once
		 * with his first life (WAITING, since 0). */
		c->lives = lives - 1;
		c->st    = vg_LMS_Alive(e) ? VG_LMS_ST_STANDING : VG_LMS_ST_WAITING;
		c->since = 0;
		s_lms.total++;
		if (lives > 1)
		{
			trap_SendServerCommand(i, va("cp \"%s\" 1", vg_Tr("^3FIGHT!^7 You have %d lives this round", lives)));
		}
		else
		{
			trap_SendServerCommand(i, va("cp \"%s\" 1", vg_Tr("^3FIGHT!^7 No respawn: be the last one standing")));
		}
	}
	s_lms.left = s_lms.total;
	G_LogPrintf("VG_LMS: round=%d start teams=%d players=%d lives=%d roundtime=%d\n", s_lms.r.round, s_lms.teams,
	            s_lms.total, lives, vg_LMS_Get(VG_LMS_ROUNDTIME));
}

/**
 * @brief The map winner configstring from the team round wins (team
 *        variant only, like the other modes): the stock debriefing then
 *        names the team. A tie keeps the map's own winner ("w" -1 would
 *        make ETLegacy's ScoreIsTied() hold the timelimit exit forever).
 */
static void vg_LMS_SetMapWinner(void)
{
	char cs[MAX_STRING_CHARS];

	if (s_lms.wins[1] == s_lms.wins[2])
	{
		return;
	}
	trap_GetConfigstring(CS_MULTI_MAPWINNER, cs, sizeof(cs));
	Info_SetValueForKey(cs, "w", va("%d", s_lms.wins[1] > s_lms.wins[2] ? 0 : 1));   /* "w": 0 Axis, 1 Allies */
	trap_SetConfigstring(CS_MULTI_MAPWINNER, cs);
}

/** The free-for-all map leader: most round wins, -1 on a tie or none. */
static int vg_LMS_MapLeader(void)
{
	int i, best = -1, tie = 0;

	for (i = 0; i < level.maxclients; i++)
	{
		if (!g_entities[i].client || s_lms.cl[i].roundWins <= 0)
		{
			continue;
		}
		if (best < 0 || s_lms.cl[i].roundWins > s_lms.cl[best].roundWins)
		{
			best = i;
			tie  = 0;
		}
		else if (s_lms.cl[i].roundWins == s_lms.cl[best].roundWins)
		{
			tie = 1;
		}
	}
	return tie ? -1 : best;
}

static void vg_LMS_OnRoundEnd(void)
{
	int i, secs = vg_LMS_RoundSecs(), win = s_lms.r.winner, survivors = 0, best = -1;

	s_lms.winnerSlot = -1;
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t       *e = &g_entities[i];
		vg_lms_client_t *c = &s_lms.cl[i];
		int             t  = vg_LMS_Team(e);
		int             onWinningSide;

		if (c->st == VG_LMS_ST_NONE || !t)
		{
			continue;
		}
		onWinningSide = (win == VG_LMS_WIN_AXIS && t == VG_LMS_TEAM_AXIS) || (win == VG_LMS_WIN_ALLIES && t == VG_LMS_TEAM_ALLIES)
		                || (win == VG_LMS_WIN_PLAYER && vg_LMS_Counts(c->st));
		if (win == VG_LMS_WIN_PLAYER && vg_LMS_Counts(c->st))
		{
			s_lms.winnerSlot = i;
		}
		if (onWinningSide)
		{
			/* VG_N_: the XP popup reason is translated by the client
			 * (cg_popupmessages.c CG_PMXPReason). */
			vg_LMS_Xp(i, vg_LMS_Get(VG_LMS_XP_WIN), VG_N_("last man standing round won"));
			if (vg_LMS_Counts(c->st))
			{
				survivors++;
				vg_LMS_Xp(i, vg_LMS_Get(VG_LMS_XP_SURVIVE), VG_N_("last man standing round survived"));
			}
		}
		if (c->kills > 0 && (best < 0 || c->kills > s_lms.cl[best].kills))
		{
			best = i;
		}
	}
	if (win == VG_LMS_WIN_AXIS || win == VG_LMS_WIN_ALLIES)
	{
		s_lms.wins[win == VG_LMS_WIN_AXIS ? 1 : 2]++;
		vg_LMS_SetMapWinner();
	}
	else if (win == VG_LMS_WIN_PLAYER && s_lms.winnerSlot >= 0)
	{
		s_lms.cl[s_lms.winnerSlot].roundWins++;
	}
	else if (win == VG_LMS_WIN_DRAW)
	{
		s_lms.draws++;
	}

	G_LogPrintf("VG_LMS: round=%d end winner=%s reason=%s winnerclient=%d players=%d survivors=%d duration=%d axiswins=%d allieswins=%d\n",
	            s_lms.r.round, vg_LMS_WinWord(win), vg_LMS_ReasonWord(s_lms.r.reason), s_lms.winnerSlot, s_lms.total,
	            survivors, secs, s_lms.wins[1], s_lms.wins[2]);
	/* One score line per participant: the stats shipper sums these per
	 * player (slot -> guid via the VG_Player lines). "alive" = seconds
	 * he stayed in the round (the whole round for a survivor). */
	for (i = 0; i < level.maxclients; i++)
	{
		vg_lms_client_t *c = &s_lms.cl[i];

		if (c->st == VG_LMS_ST_NONE || !vg_LMS_Team(&g_entities[i]))
		{
			continue;
		}
		G_LogPrintf("VG_LMS: round=%d score client=%d kills=%d alive=%d survived=%d xp=%d\n", s_lms.r.round, i,
		            c->kills, c->outAt ? c->outAt : secs, vg_LMS_Counts(c->st) ? 1 : 0, c->xp);
	}

	switch (win)
	{
	case VG_LMS_WIN_PLAYER:
		if (s_lms.winnerSlot >= 0)
		{
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Last Man Standing:^7 %s^7 is the last man standing in round %d",
			                                                      g_entities[s_lms.winnerSlot].client->pers.netname, s_lms.r.round)));
		}
		break;
	case VG_LMS_WIN_AXIS:
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Last Man Standing:^7 round %d goes to the ^1Axis^7, %d left standing",
		                                                      s_lms.r.round, survivors)));
		break;
	case VG_LMS_WIN_ALLIES:
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Last Man Standing:^7 round %d goes to the ^4Allies^7, %d left standing",
		                                                      s_lms.r.round, survivors)));
		break;
	case VG_LMS_WIN_DRAW:
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Last Man Standing:^7 round %d is a draw", s_lms.r.round)));
		break;
	default:
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Last Man Standing:^7 round %d was cancelled", s_lms.r.round)));
		break;
	}
	if (best >= 0)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Last Man Standing:^7 most kills: %s^7 with %d",
		                                                      g_entities[best].client->pers.netname, s_lms.cl[best].kills)));
	}
}

static void vg_LMS_OnStop(void)
{
	int i;

	G_LogPrintf("VG_LMS: stop rounds=%d axiswins=%d allieswins=%d draws=%d\n", s_lms.r.round, s_lms.wins[1], s_lms.wins[2],
	            s_lms.draws);
	/* The map ends: keep what the intermission screen shows. */
	s_lms.mapEndShown  = (level.intermissiontime && s_lms.r.round > 0) ? 1 : 0;
	s_lms.mapEndTeams  = s_lms.teams;
	s_lms.mapEndLeader = s_lms.teams ? -1 : vg_LMS_MapLeader();

	/* Switched off during play: everybody standing gets a fresh, normal
	 * spawn (a weapon word loadout must not stay into the normal game);
	 * the ones in limbo come back with the stock reinforcement waves. */
	if (g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];

			if (vg_LMS_Team(e) && vg_LMS_Alive(e))
			{
				ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
			}
		}
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Last Man Standing^7 is over: normal game rules again")));
	}
	vg_LMS_ClearRoundState();
}

/* ------------------------------------------------------------------ */
/* Who is still in                                                    */
/* ------------------------------------------------------------------ */

/** Is anybody else of this team standing in the round? */
static int vg_LMS_MateStanding(int slot, int team)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		if (i != slot && s_lms.cl[i].st == VG_LMS_ST_STANDING && vg_LMS_Team(&g_entities[i]) == team
		    && vg_LMS_Alive(&g_entities[i]))
		{
			return 1;
		}
	}
	return 0;
}

/** A life is gone: WAITING (respawn later) or OUT (spectate), to limbo. */
static void vg_LMS_LifeLost(int slot, const char *why)
{
	gentity_t       *e = &g_entities[slot];
	vg_lms_client_t *c = &s_lms.cl[slot];

	c->st = vg_LMS_LoseLife(c->lives);
	if (c->st == VG_LMS_ST_WAITING)
	{
		c->lives--;
		c->since = level.time ? level.time : 1;
		G_LogPrintf("VG_LMS: round=%d life client=%d left=%d why=%s t=%d\n", s_lms.r.round, slot, c->lives + 1, why,
		            vg_LMS_RoundSecs());
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("You lost a life: ^3%d^7 left, back in %d s", c->lives + 1,
		                                                      vg_LMS_Get(VG_LMS_RESPAWN))));
	}
	else
	{
		c->outAt = vg_LMS_RoundSecs() > 0 ? vg_LMS_RoundSecs() : 1;
		G_LogPrintf("VG_LMS: round=%d out client=%d why=%s t=%d\n", s_lms.r.round, slot, why, vg_LMS_RoundSecs());
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("You are ^1OUT^7: spectate until the round ends")));
	}
	/* To limbo at once: the body stays as a corpse, the player watches
	 * the others (the stock limbo camera), and a medic cannot revive
	 * somebody whose life the round already took. */
	if (!vg_LMS_InLimbo(e))
	{
		limbo(e, qtrue);
	}
}

/**
 * @brief Per frame during PLAY: downs, revives, respawns, leavers, then
 *        the counts for the state machine.
 */
static void vg_LMS_TrackPlayers(void)
{
	int i, revive = vg_LMS_Get(VG_LMS_REVIVETIME) * 1000;

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t       *e = &g_entities[i];
		vg_lms_client_t *c = &s_lms.cl[i];
		int             t  = vg_LMS_Team(e);

		if (c->st != VG_LMS_ST_NONE && c->st != VG_LMS_ST_OUT && t != c->lastTeam)
		{
			/* Went to the spectators (or switched while dead): out of
			 * this round. */
			G_LogPrintf("VG_LMS: round=%d left client=%d\n", s_lms.r.round, i);
			c->st    = VG_LMS_ST_OUT;
			c->outAt = vg_LMS_RoundSecs() > 0 ? vg_LMS_RoundSecs() : 1;
		}
		c->lastTeam = t;
		if (!t)
		{
			continue;
		}
		switch (c->st)
		{
		case VG_LMS_ST_STANDING:
			if (!vg_LMS_Alive(e))
			{
				int st = vg_LMS_OnDown(s_lms.teams, revive / 1000, vg_LMS_MateStanding(i, t), c->lives);

				if (st == VG_LMS_ST_DOWNED && !vg_LMS_InLimbo(e))
				{
					c->st    = VG_LMS_ST_DOWNED;
					c->since = level.time ? level.time : 1;
				}
				else
				{
					vg_LMS_LifeLost(i, "down");
				}
			}
			break;
		case VG_LMS_ST_DOWNED:
			if (vg_LMS_Alive(e))
			{
				/* A medic got him back up in time. */
				G_LogPrintf("VG_LMS: round=%d revived client=%d\n", s_lms.r.round, i);
				c->st = VG_LMS_ST_STANDING;
			}
			else if (vg_LMS_InLimbo(e) || level.time - c->since >= revive || !vg_LMS_MateStanding(i, t))
			{
				/* Tapped out, gibbed, out of time - or no mate left on his
				 * feet to revive him. */
				vg_LMS_LifeLost(i, vg_LMS_InLimbo(e) ? "tapout" : "bledout");
			}
			break;
		case VG_LMS_ST_WAITING:
			if (vg_LMS_Alive(e))
			{
				c->st = VG_LMS_ST_STANDING;   /* the spawn rule brought him back */
			}
			break;
		default:
			break;
		}
	}
	s_lms.left       = 0;
	s_lms.leftAxis   = 0;
	s_lms.leftAllies = 0;
	for (i = 0; i < level.maxclients; i++)
	{
		int t = vg_LMS_Team(&g_entities[i]);

		if (!t || !vg_LMS_Counts(s_lms.cl[i].st))
		{
			continue;
		}
		s_lms.left++;
		if (t == VG_LMS_TEAM_AXIS)
		{
			s_lms.leftAxis++;
		}
		else
		{
			s_lms.leftAllies++;
		}
	}
}

/** Hurry-up tick: every standing player loses the hurry-up damage. */
static void vg_LMS_HurryTick(void)
{
	/* Rising damage (bg_vg_lms.h VG_LMS_HURRY_STEP_MS): medic
	 * regeneration and health packs cannot hold it off for ever. */
	int i, dmg = vg_LMS_HurryDamage(&s_lms.r, vg_LMS_Get(VG_LMS_HURRYDAMAGE), level.time);

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		if (!vg_LMS_Team(e) || s_lms.cl[i].st != VG_LMS_ST_STANDING || !vg_LMS_Alive(e))
		{
			continue;
		}
		/* From the world, through the stock damage path (pain sound,
		 * HUD flash, armour-free, spawn protection ignored): the
		 * obituary says "died", nobody gets a kill for it. */
		G_Damage(e, NULL, NULL, NULL, NULL, dmg, DAMAGE_NO_PROTECTION | DAMAGE_NO_KNOCKBACK, MOD_UNKNOWN);
	}
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

/** A count for the configstring: 0..VG_LMS_MAX_SLOTS (the packer refuses more). */
static int vg_LMS_Slots(int n)
{
	return n < 0 ? 0 : (n > VG_LMS_MAX_SLOTS ? VG_LMS_MAX_SLOTS : n);
}

/** The packed "vgl" for cgame (HUD, banner, intermission). */
static void vg_LMS_BuildCS(void)
{
	vg_lms_cs_t cs;

	Com_Memset(&cs, 0, sizeof(cs));
	cs.winner = -1;
	if (s_lms.r.phase == VG_LMS_PH_OFF)
	{
		s_lms.cs[0] = '\0';
		if (s_lms.mapEndShown && level.intermissiontime)
		{
			/* Intermission after an LMS map: the variant and the map
			 * leader, nothing else. */
			cs.teams  = s_lms.mapEndTeams ? 1 : 0;
			cs.winner = (s_lms.mapEndLeader >= 0 && s_lms.mapEndLeader < VG_LMS_MAX_SLOTS) ? s_lms.mapEndLeader : -1;
			cs.lives  = 1;
			if (!vg_LMS_PackCS(s_lms.cs, sizeof(s_lms.cs), &cs))
			{
				s_lms.cs[0] = '\0';
			}
		}
		return;
	}
	cs.teams  = s_lms.teams ? 1 : 0;
	cs.left   = vg_LMS_Slots(s_lms.left);
	cs.total  = vg_LMS_Slots(s_lms.total);
	cs.axis   = vg_LMS_Slots(s_lms.leftAxis);
	cs.allies = vg_LMS_Slots(s_lms.leftAllies);
	cs.hurry  = (s_lms.r.phase == VG_LMS_PH_PLAY && s_lms.r.hurry) ? 1 : 0;
	/* The damage of the next tick (it rises during the hurry-up). */
	cs.dmg    = cs.hurry ? vg_LMS_HurryDamage(&s_lms.r, vg_LMS_Get(VG_LMS_HURRYDAMAGE), level.time) : vg_LMS_Get(VG_LMS_HURRYDAMAGE);
	cs.tick   = vg_LMS_Get(VG_LMS_HURRYTICK);
	cs.lives  = vg_LMS_Get(VG_LMS_LIVES);
	cs.winner = (s_lms.winnerSlot >= 0 && s_lms.winnerSlot < VG_LMS_MAX_SLOTS) ? s_lms.winnerSlot : -1;
	if (!vg_LMS_PackCS(s_lms.cs, sizeof(s_lms.cs), &cs))
	{
		s_lms.cs[0] = '\0';
	}
}

static void vg_LMS_Frame(void)
{
	vg_lms_in_t in;
	int         ev, i, players = 0;

	/* Fast path: not selected and nothing running. */
	if (s_lms.r.phase == VG_LMS_PH_OFF && (!vg_Fun_IsActive() || !vg_Mode_IsSelected(VG_LMS_MODE_NAME)))
	{
		vg_LMS_BuildCS();   /* the intermission line of an LMS map */
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		if (vg_LMS_Team(&g_entities[i]))
		{
			players++;
		}
	}
	if (s_lms.r.phase == VG_LMS_PH_PLAY)
	{
		vg_LMS_TrackPlayers();
	}

	Com_Memset(&in, 0, sizeof(in));
	in.now        = level.time;
	in.active     = vg_LMS_Active();
	in.players    = players;
	in.teams      = s_lms.r.phase == VG_LMS_PH_PLAY ? s_lms.teams : vg_LMS_Get(VG_LMS_TEAMS);
	in.left       = s_lms.left;
	in.leftAxis   = s_lms.leftAxis;
	in.leftAllies = s_lms.leftAllies;
	in.minPlayers = vg_LMS_Get(VG_LMS_MINPLAYERS);
	in.prepMs     = vg_LMS_Get(VG_LMS_PREPTIME) * 1000;
	in.playMs     = vg_LMS_Get(VG_LMS_ROUNDTIME) * 1000;
	in.endMs      = vg_LMS_Get(VG_LMS_ENDTIME) * 1000;
	in.hurryMs    = vg_LMS_Get(VG_LMS_HURRYUP) * 1000;
	in.tickMs     = vg_LMS_Get(VG_LMS_HURRYTICK) * 1000;
	in.maxRounds  = vg_LMS_Get(VG_LMS_ROUNDS);

	ev = vg_LMS_Step(&s_lms.r, &in);

	if (ev & VG_LMS_EV_BEGIN)
	{
		vg_LMS_OnBegin();
	}
	if (ev & VG_LMS_EV_WAIT)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Last Man Standing:^7 waiting for players (at least %d)",
		                                                    in.minPlayers < 2 ? 2 : in.minPlayers)));
	}
	if (ev & VG_LMS_EV_ROUND_END)
	{
		vg_LMS_OnRoundEnd();
	}
	if (ev & VG_LMS_EV_STOP)
	{
		vg_LMS_OnStop();
	}
	if (ev & VG_LMS_EV_MAPEND)
	{
		G_LogPrintf("VG_LMS: rounds=%d reached, map ends\n", in.maxRounds);
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Last Man Standing:^7 all %d rounds played", in.maxRounds)));
		G_LogExit("Last Man Standing round limit reached.");
	}
	if (ev & VG_LMS_EV_PREP)
	{
		vg_LMS_OnPrep();
	}
	if (ev & VG_LMS_EV_ROUND_START)
	{
		vg_LMS_OnRoundStart();
	}
	if (ev & VG_LMS_EV_SHOWDOWN)
	{
		G_LogPrintf("VG_LMS: round=%d showdown left=%d t=%d\n", s_lms.r.round, s_lms.left, vg_LMS_RoundSecs());
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Last Man Standing:^7 showdown - only one team's players are left")));
	}
	if (ev & VG_LMS_EV_HURRY)
	{
		s_lms.hurryRounds++;
		G_LogPrintf("VG_LMS: round=%d hurryup left=%d t=%d\n", s_lms.r.round, s_lms.left, vg_LMS_RoundSecs());
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^1HURRY UP!^7 Everybody loses %d health every %d s",
		                                                  vg_LMS_Get(VG_LMS_HURRYDAMAGE), vg_LMS_Get(VG_LMS_HURRYTICK))));
	}
	if (ev & VG_LMS_EV_TICK)
	{
		vg_LMS_HurryTick();
	}
	vg_LMS_BuildCS();
}

/* ------------------------------------------------------------------ */
/* Gameplay hooks                                                     */
/* ------------------------------------------------------------------ */

static int vg_LMS_SpawnRule(gentity_t *ent)
{
	vg_lms_client_t *c;

	if (s_lms.r.phase == VG_LMS_PH_OFF || s_lms.r.phase == VG_LMS_PH_WAIT || !ent->client || !vg_LMS_Team(ent))
	{
		return VG_MODE_SPAWN_STOCK;
	}
	if (s_lms.r.phase == VG_LMS_PH_PREP)
	{
		return VG_MODE_SPAWN_NOW;   /* the countdown: everybody in at once */
	}
	c = &s_lms.cl[ent - g_entities];
	if (s_lms.r.phase == VG_LMS_PH_PLAY && c->st == VG_LMS_ST_WAITING
	    && (!c->since || level.time - c->since >= vg_LMS_Get(VG_LMS_RESPAWN) * 1000))
	{
		return VG_MODE_SPAWN_NOW;   /* his next life */
	}
	/* Out, joined late, or the banner: wait for the next countdown. */
	return VG_MODE_SPAWN_BLOCK;
}

static void vg_LMS_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	int slot, killer;

	/* Only the kill credit lives here; who is still in the round is
	 * decided by the per-frame walk (any death the same way). */
	if (s_lms.r.phase != VG_LMS_PH_PLAY || !self->client || !attacker || !attacker->client || attacker == self
	    || meansOfDeath == MOD_SWITCHTEAM)
	{
		return;
	}
	slot   = (int)(self - g_entities);
	killer = (int)(attacker - g_entities);
	if (s_lms.cl[slot].st != VG_LMS_ST_STANDING || s_lms.cl[killer].st == VG_LMS_ST_NONE)
	{
		return;   /* a body shot again, or a killer who is not in the round */
	}
	/* In the team variant a team kill is no achievement; in free-for-all
	 * every rival counts, also one who happens to share the ET team. */
	if (s_lms.teams && OnSameTeam(self, attacker))
	{
		return;
	}
	s_lms.cl[killer].kills++;
	s_lms.totalKills++;
	vg_LMS_Xp(killer, vg_LMS_Get(VG_LMS_XP_KILL), VG_N_("last man standing kill"));
	G_LogPrintf("VG_LMS: round=%d kill killer=%d victim=%d mod=%d t=%d\n", s_lms.r.round, killer, slot, meansOfDeath,
	            vg_LMS_RoundSecs());
}

static void vg_LMS_ClientDisconnect(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	if (s_lms.r.phase == VG_LMS_PH_PLAY && vg_LMS_Counts(s_lms.cl[clientNum].st))
	{
		G_LogPrintf("VG_LMS: round=%d left client=%d\n", s_lms.r.round, clientNum);
	}
	/* Nothing of a former occupant of the slot survives (round wins
	 * included: a rejoiner starts at 0). */
	Com_Memset(&s_lms.cl[clientNum], 0, sizeof(s_lms.cl[clientNum]));
	if (s_lms.winnerSlot == clientNum)
	{
		s_lms.winnerSlot = -1;
	}
}

static int vg_LMS_DamageAllowed(gentity_t *targ, gentity_t *attacker)
{
	/* The countdown and the banner are a truce: a kill there decides
	 * nothing. Self damage and the world stay as they are. */
	if (s_lms.r.phase != VG_LMS_PH_PREP && s_lms.r.phase != VG_LMS_PH_END)
	{
		return 1;
	}
	if (!targ || !attacker || targ == attacker || !targ->client || !attacker->client)
	{
		return 1;
	}
	return 0;
}

static int vg_LMS_SpawnWeapons(gclient_t *client)
{
	char word[32];
	int  kind, mode = VG_WW_NONE;

	if (s_lms.r.phase == VG_LMS_PH_OFF || s_lms.r.phase == VG_LMS_PH_WAIT || !client)
	{
		return 0;
	}
	/* _weapon: the Hide 'n Seek loadout words ("class" = the stock class
	 * loadout, a running weapon war included; "smg", "pistol", ... =
	 * that weapon-war loadout with the class tools, so medics still
	 * heal and revive). A typo falls back to "class". */
	vg_Fun_GetString(VG_LMS_CVAR_WEAPON, VG_LMS_DEF_WEAPON, word, sizeof(word));
	kind = vg_HNS_Loadout(word, VG_WW_NONE, &mode, NULL);
	if (kind != VG_HNS_LO_WAR || mode == VG_WW_NONE || (mode == VG_WW_VENOM && !vg_FunVenom_Allowed()))
	{
		return 0;
	}
	return vg_FunWeaponWar_GiveMode(client, mode, qtrue) ? 1 : 0;
}

static int vg_LMS_TeamCommand(gentity_t *ent, int *team)
{
	int slot, cur;

	if (s_lms.r.phase != VG_LMS_PH_PLAY || !ent->client)
	{
		/* Waiting, the countdown and the banner: the stock rules (and
		 * Omni-bot's team balancing) work as usual; the next countdown
		 * spawns everybody anyway. */
		return VG_MODE_TEAM_OK;
	}
	if (*team != TEAM_AXIS && *team != TEAM_ALLIES)
	{
		return VG_MODE_TEAM_OK;   /* spectator: always allowed (he is out) */
	}
	slot = (int)(ent - g_entities);
	cur  = vg_LMS_Team(ent);
	if (cur && cur == (*team == TEAM_AXIS ? VG_LMS_TEAM_AXIS : VG_LMS_TEAM_ALLIES))
	{
		return VG_MODE_TEAM_OK;   /* class / weapon change from the limbo menu */
	}
	if (cur && vg_LMS_Counts(s_lms.cl[slot].st))
	{
		/* Still in the round: a switch would be a free respawn on the
		 * other side. Bots (Omni-bot's balancing) are refused silently,
		 * they ask again after the round. */
		if (!vg_LMS_IsBot(ent))
		{
			trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^3Last Man Standing:^7 no team change while you are in the round")));
		}
		return VG_MODE_TEAM_REFUSE;
	}
	if (!cur && !vg_LMS_IsBot(ent))
	{
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^3Last Man Standing:^7 a round is running, you play from the next one")));
	}
	return VG_MODE_TEAM_OK;
}

static int vg_LMS_BlocksObjectiveEnd(void)
{
	/* The rounds decide the map, not a blown objective (engineers keep
	 * their dynamite in the class loadout). */
	return s_lms.r.phase != VG_LMS_PH_OFF;
}

static void vg_LMS_Timelimit(void)
{
	/* The map is out of time in the middle of a round: like the round
	 * clock (vg_LMS_TimeWinner). */
	if (vg_LMS_EndNow(&s_lms.r, level.time, vg_LMS_Get(VG_LMS_ENDTIME) * 1000,
	                  vg_LMS_TimeWinner(s_lms.teams, s_lms.leftAxis, s_lms.leftAllies), VG_LMS_R_MAPTIME) & VG_LMS_EV_ROUND_END)
	{
		vg_LMS_OnRoundEnd();
		vg_LMS_BuildCS();
	}
}

/* ------------------------------------------------------------------ */
/* Presentation, admin, stats                                         */
/* ------------------------------------------------------------------ */

static void vg_LMS_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_lms.cs[0])
	{
		Info_SetValueForKey(info, VG_LMS_CS_KEY, s_lms.cs);
	}
}

static void vg_LMS_RoundInfo(vg_mode_cs_t *out)
{
	int teams = s_lms.r.phase == VG_LMS_PH_OFF ? s_lms.mapEndTeams : s_lms.teams;

	switch (s_lms.r.phase)
	{
	case VG_LMS_PH_WAIT: out->phase = VG_MODE_PH_WAIT; break;
	case VG_LMS_PH_PREP: out->phase = VG_MODE_PH_PREP; break;
	case VG_LMS_PH_PLAY: out->phase = VG_MODE_PH_PLAY; break;
	case VG_LMS_PH_END:  out->phase = VG_MODE_PH_END;  break;
	default:             out->phase = VG_MODE_PH_IDLE; break;
	}
	out->round     = s_lms.r.round;
	out->maxRounds = vg_LMS_Get(VG_LMS_ROUNDS);
	out->phaseEnd  = s_lms.r.phaseEnd > 0 ? s_lms.r.phaseEnd : 0;
	switch (s_lms.r.winner)
	{
	case VG_LMS_WIN_AXIS:   out->winner = VG_MODE_WIN_AXIS;   break;
	case VG_LMS_WIN_ALLIES: out->winner = VG_MODE_WIN_ALLIES; break;
	case VG_LMS_WIN_PLAYER: out->winner = VG_MODE_WIN_PLAYER; break;
	case VG_LMS_WIN_DRAW:   out->winner = VG_MODE_WIN_DRAW;   break;
	default:                out->winner = VG_MODE_WIN_NONE;   break;
	}
	out->mvp = s_lms.winnerSlot;
	if (teams)
	{
		out->axisWins   = s_lms.wins[1];
		out->alliesWins = s_lms.wins[2];
	}
	else
	{
		/* Free-for-all scores players, not teams: no team round wins at
		 * all. At the intermission the map leader is the result (the
		 * framework's VG_Mode line then says winner=player). */
		out->axisWins   = 0;
		out->alliesWins = 0;
		if (level.intermissiontime)
		{
			out->mvp    = s_lms.r.phase == VG_LMS_PH_OFF ? s_lms.mapEndLeader : vg_LMS_MapLeader();
			out->winner = VG_MODE_WIN_PLAYER;
		}
	}
	if (out->mvp < -1 || out->mvp >= MAX_CLIENTS)
	{
		out->mvp = -1;
	}
}

static void vg_LMS_AddInfo(char *buf, int size)
{
	if (s_lms.r.phase == VG_LMS_PH_OFF && !vg_Mode_IsSelected(VG_LMS_MODE_NAME))
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, ", ");
	}
	Q_strcat(buf, size, vg_LMS_Get(VG_LMS_TEAMS)
	         ? vg_Tr("Last Man Standing (teams, %d lives, hurry-up after %d s)", vg_LMS_Get(VG_LMS_LIVES), vg_LMS_Get(VG_LMS_HURRYUP))
	         : vg_Tr("Last Man Standing (free-for-all, %d lives, hurry-up after %d s)", vg_LMS_Get(VG_LMS_LIVES), vg_LMS_Get(VG_LMS_HURRYUP)));
}

static const char *vg_LMS_StatusLine(int i)
{
	/* Marked for the .pot: the admin reads them through vg_TrStr. */
	static const char *phases[VG_LMS_PH_COUNT] = { VG_N_("off"), VG_N_("waiting"), VG_N_("starting"), VG_N_("fighting"), VG_N_("round over") };
	int               ph = (s_lms.r.phase >= 0 && s_lms.r.phase < VG_LMS_PH_COUNT) ? s_lms.r.phase : 0;

	switch (i)
	{
	case 0:
		return vg_Tr("Last Man Standing: round %d, phase %s, round wins Axis %d / Allies %d", s_lms.r.round, vg_TrStr(phases[ph]),
		             s_lms.wins[1], s_lms.wins[2]);
	case 1:
		if (s_lms.r.phase != VG_LMS_PH_PLAY)
		{
			return NULL;
		}
		return vg_Tr("left: %d of %d (Axis %d, Allies %d), hurry-up %s", s_lms.left, s_lms.total, s_lms.leftAxis,
		             s_lms.leftAllies, s_lms.r.hurry ? vg_TrStr(VG_N_("on")) : vg_TrStr(VG_N_("off")));
	default:
		return NULL;
	}
}

static int vg_LMS_RestartRound(void)
{
	/* !mode restart: a running round is void (nobody wins it), the next
	 * countdown follows after a short banner; in the countdown or the
	 * banner it just skips ahead. */
	if (s_lms.r.phase == VG_LMS_PH_PLAY)
	{
		vg_LMS_EndNow(&s_lms.r, level.time, 3000, VG_LMS_WIN_NONE, VG_LMS_R_ABORT);
		vg_LMS_OnRoundEnd();
		return 1;
	}
	if (s_lms.r.phase == VG_LMS_PH_PREP || s_lms.r.phase == VG_LMS_PH_END)
	{
		s_lms.r.phaseEnd = level.time;
		return 1;
	}
	return 0;
}

/** The mode's own fields of the VG_Mode games.log line. */
static void vg_LMS_StatsFields(char *buf, int size)
{
	int leader = vg_LMS_MapLeader();

	Com_sprintf(buf, size, "teams=%d kills=%d draws=%d hurryrounds=%d winnerclient=%d", s_lms.teams, s_lms.totalKills,
	            s_lms.draws, s_lms.hurryRounds, s_lms.teams ? -1 : leader);
}

/**
 * @brief Map clock (v0.22.0, framework hook mapClock): the map-time
 *        setting vg_mode_lms_maptime and, as the round limit that has to end
 *        the map when the clock is off, vg_mode_lms_rounds (0 = none, then
 *        maptime 0 falls back to the map's timelimit, g_vg_mode.c).
 */
static int vg_LMS_MapClock(int *roundLimit)
{
	*roundLimit = vg_LMS_Get(VG_LMS_ROUNDS);
	return vg_LMS_Get(VG_LMS_MAPTIME);
}

/*
 * LMS in the framework's table. No legacy switch (new with the
 * framework), no own HUD flag (cgame's LMS lines replace the shared
 * line, see cg_vg_lms.c), not inside the stock LMS gametype.
 */
/**
 * @brief The framework's freeForAll hook (v0.22.0): LMS is
 *        free-for-all unless _teams 1. During a round the value latched
 *        at its start counts (s_lms.teams, the one the round's rules
 *        use), otherwise the cvar - the same choice vg_LMS_Frame makes
 *        for its input. With it a kill of a same-team player is a normal
 *        kill and friendly fire applies whatever g_friendlyFire says;
 *        before, LMS free-for-all needed g_friendlyFire on and gave the
 *        victim the stock complaint prompt.
 */
static int vg_LMS_FreeForAll(void)
{
	return !(s_lms.r.phase == VG_LMS_PH_PLAY ? s_lms.teams : vg_LMS_Get(VG_LMS_TEAMS));
}

static const vg_mode_def_t s_vg_lmsMode =
{
	VG_LMS_MODE_NAME,                 /* name: vg_mode lms, !mode lms, callvote mode lms */
	VG_N_("Last Man Standing"),       /* displayName                                       */
	NULL,                             /* legacyCvar: none                                  */
	VG_MODE_F_NO_LMS,
	vg_LMS_RegisterCvars,
	vg_LMS_Init,
	vg_LMS_Frame,
	NULL,                             /* selected: the frame starts the rounds itself      */
	NULL,                             /* deselected: the frame stops them (EV_STOP)        */
	NULL,                             /* preMove: nothing per move                         */
	vg_LMS_SpawnRule,
	vg_LMS_PlayerDie,
	vg_LMS_ClientDisconnect,
	vg_LMS_DamageAllowed,
	vg_LMS_SpawnWeapons,
	NULL,                             /* canPickupWeapon: pick up what you find            */
	vg_LMS_TeamCommand,
	NULL,                             /* snapshotVisible: everybody sees everybody         */
	vg_LMS_BlocksObjectiveEnd,
	vg_LMS_Timelimit,
	vg_LMS_AppendConfigstring,
	vg_LMS_RoundInfo,
	vg_LMS_AddInfo,
	vg_LMS_StatusLine,
	vg_LMS_RestartRound,
	vg_LMS_StatsFields,
	NULL,                             /* damageScale: stock damage                         */
	NULL,                             /* maxHealth: stock max health                       */
	NULL,                             /* postMove: nothing after the move                  */
	NULL,                             /* damageFinal: stock damage after the hit region (v0.22.0)     */
	NULL,                             /* botWeapon: Omni-bot's own weapon choice (v0.22.0)            */
	vg_LMS_FreeForAll,                /* freeForAll: unless _teams 1                                  */
	vg_LMS_MapClock       /* mapClock: map time while the mode runs (v0.22.0)        */
};

const vg_mode_def_t *vg_ModeLms_Def(void)
{
	return &s_vg_lmsMode;
}
