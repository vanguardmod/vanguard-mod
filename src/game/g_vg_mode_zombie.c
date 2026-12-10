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
 * g_vg_mode_zombie.c — the game mode Zombie (vg_mode zombie, infection),
 * qagame side. Owner decision 2026-12-07: "Fun-modes as plugins — Gun
 * Game, LMS, Zombie, Trickjump, ..."; step 4 of the game-mode plan,
 * after Hide 'n Seek and Gun Game.
 *
 * Rules in one paragraph (long form: docs/GAME_MODES.md "Zombie")
 * ---------------------------------------------------------------
 * Round based. In the countdown (PREP) everybody is a human on the
 * human team. When it ends, patient zero (one or more players,
 * _first / _firstpct) is moved to the zombie team (_team, default Axis).
 * Zombies hold only the knife, have _health health, run _speed percent
 * and jump _jump percent of a human, their knife hit deals at least
 * _damage, and they respawn after _respawn seconds. Humans keep their
 * class loadout (_humanweapon) and never respawn: a human who goes down
 * and is not revived within _infectdelay seconds (or taps out, or is
 * gibbed) turns into a zombie. No human left = the zombies win the
 * round; the round clock (_roundtime) runs out = the humans win.
 *
 * What lives where
 * ----------------
 * bg_vg_zombie.c    the decisions: settings table, patient-zero count
 *                   and rotation, round phases, jump maths, the "vgz"
 *                   configstring (unit-tested, also used by cgame and
 *                   bg_pmove.c's jump prediction).
 * this file         the glue: settings cache, team moves, loadouts,
 *                   respawns, the framework hooks, Omni-bot balance,
 *                   XP, messages and games.log lines.
 * cg_vg_zombie.c    the HUD line, the round banner, the zombie tint.
 *
 * Teams are real ET teams (zombies = one team, humans = the other), so
 * the stock spawn points, team colours, scoreboards, friendly-fire
 * rules and Omni-bot's "attack the enemy team" logic all work without
 * special cases: a bot zombie with only a knife runs at the humans it
 * sees, a bot human shoots the zombies it sees.
 *
 * Idle rule of the framework: every hook below is a no-op (one integer
 * test of s_zm.r.phase) while the round machine is OFF, so the
 * framework can call it for every registered mode.
 *
 * Clean-room: our own rules and code; no other mod's zombie mode was
 * looked at. The team move on death follows our own Hide 'n Seek
 * infection option (g_vg_fun_hns.c).
 */

#include "g_local.h"
#include "g_vg_botstate.h"      /* crash-safe copy of the saved Omni-bot values (backlog fix batch 1) */
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "g_vg_fun_venom.h"   /* vg_FunVenom_Allowed: no Venom loadout without its assets */
#include "bg_vg_zombie.h"
#include "bg_vg_hns.h"        /* vg_HNS_Loadout: the same loadout words as Hide 'n Seek */
#include "bg_vg_funwar.h"     /* VG_WW_*: the weapon-war modes behind the loadout words */
#include "bg_vg_i18n.h"       /* vg_Tr / vg_TrStr / VG_N_: player texts (docs/I18N.md) */
#ifdef FEATURE_OMNIBOT
#include "g_etbot_interface.h"   /* Bot_Event_RemoveWeapon: bots learn a weapon is gone */
#endif

/* How often the settings are re-read (ms of level time), the same cache
 * the other modes use: vg_Fun_GetInt is a registry walk plus a
 * map-settings lookup and the hooks run per client per frame. */
#define VG_ZM_READ_MS   250
/* Omni-bot balance check interval (ms). */
#define VG_ZM_BOTS_MS   1000

/*
 * Per-player state, indexed by client slot, cleared when the slot is
 * freed (vg_ZM_ClientDisconnect) and at every map start.
 */
typedef struct
{
	int inRound;        /* a human of this round (counted in "total")              */
	int out;            /* a human who could not be moved to the zombies: out      */
	int first;          /* patient zero of this round                              */
	int timesFirst;     /* rounds started as patient zero on this map (rotation)   */
	int pendingSince;   /* level time a human went down, 0 = not pending           */
	int pendingKiller;  /* slot of the zombie who downed him, -1 = none            */
	int pendingMod;     /* means of death (for the log)                            */
	int deadSince;      /* level time of the last death / turn, 0 = spawn now      */
	int infections;     /* humans this player infected this round                  */
	int infectedAt;     /* seconds into the round he turned, 0 = never             */
	int xp;             /* XP from Zombie this round                               */
	int spawnFix;       /* 1: give the zombie health on the next think             */
	int preTeam;        /* team before the mode began (1/2), 0 = unknown           */
	int lastTeam;       /* team at the last frame, to notice leavers               */
} vg_zm_client_t;

static struct
{
	vg_zm_round_t  r;
	vg_zm_client_t cl[MAX_CLIENTS];
	int            set[VG_ZM_NUM_SETTINGS];
	int            lastRead;
	int            zteam;           /* zombie team of the running round (1/2)    */
	int            moving;          /* our own SetTeam runs                      */
	int            humans;          /* humans still in the round (last count)    */
	int            zombies;         /* players on the zombie team (last count)   */
	int            total;           /* humans at round start (+ late humans)     */
	int            lastHumanSlot;   /* slot of the last human, -1                */
	int            roundStart;      /* level time the round (PLAY) began          */
	int            wins[3];         /* round wins per team (1 Axis, 2 Allies)    */
	/* Map totals for the framework's VG_Mode stats line. */
	int            totalInfections;
	int            totalSurvivors;
	int            zombieWins;
	int            humanWins;
	int            nextBotCheck;
	char           cs[64];          /* packed "vgz"                              */
	/* The zombie team of the map that just ended, for the intermission
	 * screen: the mode stops when the intermission begins (phase OFF,
	 * nothing to publish), but cgame still needs to know which team's
	 * round wins are the zombies' to print "the zombies win the map".
	 * 0 = nothing to show. The next map's InitGame zeroes s_zm. */
	int            mapEndTeam;
} s_zm;

/* Omni-bot's balanceteams value while Zombie runs, "" = not managing.
 * CVAR_TEMP so it survives a map change (the next map's Zombie keeps
 * the setting off) but is never written to a config file. */
static vmCvar_t vg_zombie_botstate;

/* ------------------------------------------------------------------ */
/* Settings and small helpers                                         */
/* ------------------------------------------------------------------ */

static int vg_ZM_Get(int i)
{
	if (!s_zm.lastRead || level.time - s_zm.lastRead >= VG_ZM_READ_MS || level.time < s_zm.lastRead)
	{
		int k;

		for (k = 0; k < VG_ZM_NUM_SETTINGS; k++)
		{
			const vg_zm_setting_def_t *d = vg_ZM_Setting(k);

			s_zm.set[k] = vg_ZM_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		s_zm.lastRead = level.time ? level.time : 1;
	}
	return s_zm.set[i];
}

static void vg_ZM_RegisterCvars(void)
{
	int i;

	/* Every number from the one table in bg_vg_zombie.c. Through the fun
	 * registry: archived, shown by vg_status, cup servers read the cup
	 * default, and a map's .vgfun can set them (whitelist in
	 * g_vg_funmap_core.c). */
	for (i = 0; i < VG_ZM_NUM_SETTINGS; i++)
	{
		const vg_zm_setting_def_t *d = vg_ZM_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	vg_Fun_RegisterCvar(VG_ZM_CVAR_HUMANWEAPON, VG_ZM_DEF_HUMANWEAPON, CVAR_ARCHIVE);
	trap_Cvar_Register(&vg_zombie_botstate, "vg_zombie_botstate", "", CVAR_TEMP);
	/* A fresh server process after a kill mid-mode: take the saved
	 * Omni-bot values back from the state file (g_vg_botstate.c). */
	vg_BotState_Recover("zombie", "vg_zombie_botstate", vg_zombie_botstate.string);
}

static void vg_ZM_Init(void)
{
	int i;

	/* qagame stays loaded over a map change: every map (and every
	 * map_restart) starts clean, no round win or rotation count survives. */
	Com_Memset(&s_zm, 0, sizeof(s_zm));
	vg_ZM_Reset(&s_zm.r);
	s_zm.zteam         = VG_ZM_TEAM_AXIS;
	s_zm.lastHumanSlot = -1;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		s_zm.cl[i].pendingKiller = -1;
	}
}

/** 1 Axis, 2 Allies, 0 otherwise (spectators, connecting). */
static int vg_ZM_Team(const gentity_t *e)
{
	if (!e->inuse || !e->client || e->client->pers.connected != CON_CONNECTED)
	{
		return 0;
	}
	if (e->client->sess.sessionTeam == TEAM_AXIS)
	{
		return VG_ZM_TEAM_AXIS;
	}
	return e->client->sess.sessionTeam == TEAM_ALLIES ? VG_ZM_TEAM_ALLIES : 0;
}

static int vg_ZM_HumanTeam(void)
{
	return vg_ZM_OtherTeam(s_zm.zteam);
}

static int vg_ZM_IsBot(const gentity_t *e)
{
	return (e->r.svFlags & SVF_BOT) ? 1 : 0;
}

static int vg_ZM_Alive(const gentity_t *e)
{
	return e->client && e->health > 0 && !(e->client->ps.pm_flags & PMF_LIMBO) && e->client->ps.pm_type != PM_DEAD;
}

/** Zombies and humans exist only while a round runs or its banner shows. */
static int vg_ZM_RolesLive(void)
{
	return s_zm.r.phase == VG_ZM_PH_PLAY || s_zm.r.phase == VG_ZM_PH_END;
}

/** Is this player a zombie right now (zombie team, round live)? */
static int vg_ZM_IsZombie(const gentity_t *e)
{
	return vg_ZM_RolesLive() && vg_ZM_Team(e) == s_zm.zteam;
}

/** Should Zombie run rounds now? */
static int vg_ZM_Active(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_ZM_MODE_NAME)
	       && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       /* LMS has its own rounds without respawns: refused by the
	        * framework flag too, this is the belt to those braces. */
	       && g_gametype.integer != GT_WOLF_LMS;
}

static const char *vg_ZM_TeamWord(int team)
{
	return team == VG_ZM_TEAM_AXIS ? "axis" : (team == VG_ZM_TEAM_ALLIES ? "allies" : "none");
}

/** Seconds since the round (PLAY) began. */
static int vg_ZM_RoundSecs(void)
{
	return s_zm.roundStart ? (level.time - s_zm.roundStart) / 1000 : 0;
}

/** Our own team move: SetTeam with force, flagged so player_die knows. */
static qboolean vg_ZM_Move(gentity_t *ent, int team)
{
	qboolean ok;

	s_zm.moving = 1;
	ok          = SetTeam(ent, team == VG_ZM_TEAM_AXIS ? "r" : "b", qtrue, WP_NONE, WP_NONE, qfalse);
	s_zm.moving = 0;
	if (!ok)
	{
		/* G_teamJoinCheck refuses a locked or full team even with force. */
		G_LogPrintf("VG_Zombie: round=%d move client=%d team=%s refused\n", s_zm.r.round, (int)(ent - g_entities),
		            vg_ZM_TeamWord(team));
	}
	return ok;
}

/** Fresh spawn for a team player (round start, mode end). */
static void vg_ZM_Respawn(gentity_t *ent)
{
	if (vg_ZM_Alive(ent))
	{
		/* Alive: the stock respawn path without a death (new spawn point,
		 * stock or human loadout, health). */
		ClientSpawn(ent, qfalse, qfalse, qtrue, qtrue);
	}
	else if (!(ent->client->ps.pm_flags & PMF_LIMBO))
	{
		/* Wounded: to limbo; the spawn rule brings him back next frame
		 * (the stock code delays an instant respawn by one frame). */
		limbo(ent, qfalse);
	}
}

static void vg_ZM_Xp(int slot, int xp, const char *why)
{
	if (xp <= 0 || slot < 0 || slot >= MAX_CLIENTS || !g_entities[slot].client)
	{
		return;
	}
	/* Battle sense, like every Hide 'n Seek reward: surviving and hunting
	 * are about awareness, and a weapon skill would give the next round's
	 * humans better guns for having been a good zombie. */
	G_AddSkillPoints(&g_entities[slot], SK_BATTLE_SENSE, (float)xp, why);
	s_zm.cl[slot].xp += xp;
}

/** A list of names (cut to fit), for the "survivors" and "patient zero" lines. */
static void vg_ZM_AddName(char *names, int size, int slot)
{
	if ((int)strlen(names) >= size - 40 || !g_entities[slot].client)
	{
		return;
	}
	if (names[0])
	{
		Q_strcat(names, size, "^7, ");
	}
	Q_strcat(names, size, g_entities[slot].client->pers.netname);
}

/* ------------------------------------------------------------------ */
/* Omni-bot                                                           */
/* ------------------------------------------------------------------ */

/*
 * Omni-bot does not know Zombie, but the mode needs nothing special from
 * it: bots on the zombie team hold only a knife and run at every human
 * they see (the same as a Gun Game knife step), bots on the human team
 * shoot the zombies. One thing must go: Omni-bot's own team balancing
 * ("bot balanceteams 1") would keep sending "team" commands to even out
 * the teams, which the mode refuses (zombies cannot become human, all
 * are human in the countdown), over and over. So it is switched off
 * while the mode runs and the old value comes back when it ends, the
 * same bookkeeping Hide 'n Seek does (vg_hns_botstate). Console lines
 * are fixed words and integers, never player text.
 */
static void vg_ZM_ManageBots(void)
{
	int want;

	if (level.time < s_zm.nextBotCheck)
	{
		return;
	}
	s_zm.nextBotCheck = level.time + VG_ZM_BOTS_MS;

	want = vg_Fun_IsActive() && vg_Mode_IsSelected(VG_ZM_MODE_NAME) && g_gametype.integer != GT_WOLF_LMS;
	/* The shared bookkeeping since v0.22.0 (g_vg_botstate.c), the same
	 * log lines as before; it also hands the saved value over when an
	 * admin switches straight to Duel or One in the Chamber. */
	vg_BotState_ManageBalance("zombie", "vg_zombie_botstate", want, "VG_Zombie");
}

/* ------------------------------------------------------------------ */
/* Patient zero                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Turn want humans into patient zeros (round start, re-pick).
 *        Living humans only for a re-pick (a downed one is about to
 *        turn anyway); every human-team player at round start.
 * @param names receives the patient zeros' names (for the message)
 * @return number of players moved
 */
static int vg_ZM_MakeFirst(int want, char *names, int namesSize)
{
	vg_zm_cand_t c[MAX_CLIENTS];
	int          out[MAX_CLIENTS];
	int          i, n = 0, got, moved = 0;

	names[0] = '\0';
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		if (vg_ZM_Team(e) != vg_ZM_HumanTeam() || s_zm.cl[i].pendingSince || s_zm.cl[i].out)
		{
			continue;
		}
		c[n].slot       = i;
		c[n].timesFirst = s_zm.cl[i].timesFirst;
		c[n].tiebreak   = rand();
		n++;
	}
	got = vg_ZM_PickFirst(c, n, want, out);
	for (i = 0; i < got; i++)
	{
		gentity_t      *e = &g_entities[out[i]];
		vg_zm_client_t *z = &s_zm.cl[out[i]];

		if (!vg_ZM_Move(e, s_zm.zteam))
		{
			continue;
		}
		z->timesFirst++;
		z->first     = 1;
		/* Patient zero spawns at once (the move left him in limbo);
		 * vg_ZM_PlayerDie set deadSince for the move's MOD_SWITCHTEAM. */
		z->deadSince = 0;
		moved++;
		vg_ZM_AddName(names, namesSize, out[i]);
		G_LogPrintf("VG_Zombie: round=%d first client=%d\n", s_zm.r.round, out[i]);
		trap_SendServerCommand(out[i], va("cp \"%s\" 1", vg_Tr("You are ^1PATIENT ZERO^7: infect the humans!")));
	}
	return moved;
}

/* ------------------------------------------------------------------ */
/* Round events                                                       */
/* ------------------------------------------------------------------ */

static void vg_ZM_ClearRoundState(void)
{
	int i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_zm_client_t *c = &s_zm.cl[i];

		c->inRound       = 0;
		c->out           = 0;
		c->first         = 0;
		c->pendingSince  = 0;
		c->pendingKiller = -1;
		c->infections    = 0;
		c->infectedAt    = 0;
		c->xp            = 0;
		c->spawnFix      = 0;
	}
	s_zm.humans        = 0;
	s_zm.zombies       = 0;
	s_zm.total         = 0;
	s_zm.lastHumanSlot = -1;
}

static void vg_ZM_OnBegin(void)
{
	int i;

	/* Remember everybody's team for the way back (STOP). */
	for (i = 0; i < level.maxclients; i++)
	{
		s_zm.cl[i].preTeam = vg_ZM_Team(&g_entities[i]);
	}
	s_zm.zteam = vg_ZM_Get(VG_ZM_TEAM);
	G_LogPrintf("VG_Zombie: begin zteam=%s first=%d firstpct=%d health=%d speed=%d jump=%d damage=%d respawn=%d roundtime=%d rounds=%d\n",
	            vg_ZM_TeamWord(s_zm.zteam), vg_ZM_Get(VG_ZM_FIRST), vg_ZM_Get(VG_ZM_FIRSTPCT), vg_ZM_Get(VG_ZM_HEALTH),
	            vg_ZM_Get(VG_ZM_SPEED), vg_ZM_Get(VG_ZM_JUMP), vg_ZM_Get(VG_ZM_DAMAGE), vg_ZM_Get(VG_ZM_RESPAWN),
	            vg_ZM_Get(VG_ZM_ROUNDTIME), vg_ZM_Get(VG_ZM_ROUNDS));
	trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^1Zombie^7 is on: the first round starts soon")));
}

/**
 * @brief The countdown begins: everybody becomes a human again (back to
 *        the human team) with a fresh spawn. The zombie team is read
 *        here, once per round, so a changed _team never splits a round.
 */
static void vg_ZM_OnPrep(void)
{
	int i, human;

	vg_ZM_ClearRoundState();
	s_zm.zteam = vg_ZM_Get(VG_ZM_TEAM);
	human      = vg_ZM_HumanTeam();
	/* First every team move (each one leaves the player in limbo), then
	 * the respawns, so nobody spawns twice (the Hide 'n Seek order). */
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];
		int       t  = vg_ZM_Team(e);

		s_zm.cl[i].deadSince = 0;
		if (t && t != human)
		{
			vg_ZM_Move(e, human);
		}
	}
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		s_zm.cl[i].deadSince = 0;
		if (vg_ZM_Team(e))
		{
			s_zm.cl[i].lastTeam = vg_ZM_Team(e);
			vg_ZM_Respawn(e);
		}
	}
	trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^1Zombie:^7 round %d starts in %d seconds, then the infection breaks out",
	                                                    s_zm.r.round + 1, vg_ZM_Get(VG_ZM_PREPTIME))));
}

static void vg_ZM_OnRoundStart(void)
{
	int  i, n = 0, want, moved;
	char names[200];

	s_zm.roundStart = level.time;
	for (i = 0; i < level.maxclients; i++)
	{
		if (vg_ZM_Team(&g_entities[i]))
		{
			n++;
		}
	}
	want  = vg_ZM_FirstCount(n, vg_ZM_Get(VG_ZM_FIRST), vg_ZM_Get(VG_ZM_FIRSTPCT));
	moved = vg_ZM_MakeFirst(want, names, sizeof(names));

	/* Everybody still on the human team plays this round as a human. */
	s_zm.total = 0;
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		s_zm.cl[i].lastTeam = vg_ZM_Team(e);
		if (vg_ZM_Team(e) == vg_ZM_HumanTeam())
		{
			s_zm.cl[i].inRound = 1;
			s_zm.total++;
			trap_SendServerCommand(i, va("cp \"%s\" 1", vg_Tr("^1The infection broke out!^7 Survive for %d:%02d!",
			                                                  vg_ZM_Get(VG_ZM_ROUNDTIME) / 60, vg_ZM_Get(VG_ZM_ROUNDTIME) % 60)));
		}
	}
	s_zm.humans  = s_zm.total;
	s_zm.zombies = moved;
	G_LogPrintf("VG_Zombie: round=%d start zteam=%s humans=%d first=%d roundtime=%d\n", s_zm.r.round,
	            vg_ZM_TeamWord(s_zm.zteam), s_zm.total, moved, vg_ZM_Get(VG_ZM_ROUNDTIME));
	if (moved)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^1Zombie:^7 round %d, patient zero: %s", s_zm.r.round, names)));
	}
}

/** Every zombie left: one living human becomes the new patient zero. */
static void vg_ZM_Repick(void)
{
	char names[200];

	if (vg_ZM_MakeFirst(1, names, sizeof(names)) > 0)
	{
		G_LogPrintf("VG_Zombie: round=%d repick\n", s_zm.r.round);
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^1Zombie:^7 the zombies are gone, %s^7 is the new patient zero", names)));
	}
}

static void vg_ZM_OnLastHuman(void)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		if (vg_ZM_Team(e) == vg_ZM_HumanTeam() && s_zm.cl[i].inRound && !s_zm.cl[i].out && !s_zm.cl[i].pendingSince)
		{
			s_zm.lastHumanSlot = i;
			G_LogPrintf("VG_Zombie: round=%d lasthuman client=%d t=%d\n", s_zm.r.round, i, vg_ZM_RoundSecs());
			trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("%s^7 is the ^1LAST HUMAN^7!", e->client->pers.netname)));
			trap_SendServerCommand(i, va("cpm \"%s\n\"", vg_Tr("^1Zombie:^7 you are the last human, hold out!")));
			return;
		}
	}
}

/**
 * @brief The map winner configstring from the round wins (like Gun Game
 *        and Hide 'n Seek): the stock debriefing then names the team. A
 *        tie keeps the map's own winner ("w" -1 would make ETLegacy's
 *        ScoreIsTied() hold the timelimit exit forever).
 */
static void vg_ZM_SetMapWinner(void)
{
	char cs[MAX_STRING_CHARS];

	if (s_zm.wins[1] == s_zm.wins[2])
	{
		return;
	}
	trap_GetConfigstring(CS_MULTI_MAPWINNER, cs, sizeof(cs));
	Info_SetValueForKey(cs, "w", va("%d", s_zm.wins[1] > s_zm.wins[2] ? 0 : 1));   /* "w": 0 Axis, 1 Allies */
	trap_SetConfigstring(CS_MULTI_MAPWINNER, cs);
}

static void vg_ZM_OnRoundEnd(void)
{
	int  i, survivors = 0, secs = vg_ZM_RoundSecs(), best = -1;
	int  human = vg_ZM_HumanTeam();
	int  win   = s_zm.r.winner;
	char names[200];

	names[0] = '\0';
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t      *e = &g_entities[i];
		vg_zm_client_t *c = &s_zm.cl[i];
		int            t  = vg_ZM_Team(e);

		if (t == human && c->inRound && !c->out && !c->pendingSince && vg_ZM_Alive(e))
		{
			survivors++;
			if (win == VG_ZM_WIN_HUMANS)
			{
				/* VG_N_: the XP popup reason is translated by the client
				 * (cg_popupmessages.c CG_PMXPReason). */
				vg_ZM_Xp(i, vg_ZM_Get(VG_ZM_XP_SURVIVE), VG_N_("zombie round survived"));
				vg_ZM_AddName(names, sizeof(names), i);
			}
		}
		if (t == s_zm.zteam && win == VG_ZM_WIN_ZOMBIES)
		{
			vg_ZM_Xp(i, vg_ZM_Get(VG_ZM_XP_ZOMBIEWIN), VG_N_("zombie round won"));
		}
		if (c->infections > 0 && (best < 0 || c->infections > s_zm.cl[best].infections))
		{
			best = i;
		}
	}
	if (win == VG_ZM_WIN_ZOMBIES)
	{
		s_zm.wins[s_zm.zteam]++;
		s_zm.zombieWins++;
	}
	else if (win == VG_ZM_WIN_HUMANS)
	{
		s_zm.wins[human]++;
		s_zm.humanWins++;
		s_zm.totalSurvivors += survivors;
	}
	vg_ZM_SetMapWinner();
	s_zm.humans = survivors;

	G_LogPrintf("VG_Zombie: round=%d end winner=%s reason=%s humans=%d survivors=%d duration=%d axiswins=%d allieswins=%d\n",
	            s_zm.r.round, vg_ZM_WinWord(win), vg_ZM_ReasonWord(s_zm.r.reason), s_zm.total, survivors, secs,
	            s_zm.wins[1], s_zm.wins[2]);
	/* One score line per participant: the stats shipper sums these per
	 * player (slot -> guid via the VG_Player lines). "alive" = seconds
	 * he lived as a human (the whole round for a survivor). */
	for (i = 0; i < level.maxclients; i++)
	{
		vg_zm_client_t *c = &s_zm.cl[i];
		int            t  = vg_ZM_Team(&g_entities[i]);

		if (!t || (!c->inRound && !c->first && t != s_zm.zteam))
		{
			continue;
		}
		G_LogPrintf("VG_Zombie: round=%d score client=%d role=%s first=%d infections=%d alive=%d xp=%d\n",
		            s_zm.r.round, i, t == s_zm.zteam ? "zombie" : "human", c->first, c->infections,
		            c->first ? 0 : (c->infectedAt ? c->infectedAt : secs), c->xp);
	}

	if (win == VG_ZM_WIN_ZOMBIES)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^1Zombie:^7 round %d goes to the ^1zombies^7, all %d humans infected in %d:%02d",
		                                                      s_zm.r.round, s_zm.total, secs / 60, secs % 60)));
	}
	else if (win == VG_ZM_WIN_HUMANS)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^1Zombie:^7 round %d goes to the ^2humans^7, %d of %d survived",
		                                                      s_zm.r.round, survivors, s_zm.total)));
		if (names[0])
		{
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^1Zombie:^7 survivors: %s", names)));
		}
	}
	else
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^1Zombie:^7 round %d was cancelled", s_zm.r.round)));
	}
	if (best >= 0)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^1Zombie:^7 most infections: %s^7 with %d",
		                                                      g_entities[best].client->pers.netname, s_zm.cl[best].infections)));
	}
}

static void vg_ZM_OnStop(void)
{
	int i;

	G_LogPrintf("VG_Zombie: stop rounds=%d axiswins=%d allieswins=%d\n", s_zm.r.round, s_zm.wins[1], s_zm.wins[2]);

	/* Played rounds and the map ends now: keep the zombie team for the
	 * intermission line (vg_ZM_BuildCS). */
	s_zm.mapEndTeam = (level.intermissiontime && s_zm.r.round > 0) ? s_zm.zteam : 0;

	/* At the map's end (intermission) nothing is moved: the next map
	 * starts from the session teams anyway. During play everybody goes
	 * back to the team he had when the mode began, and the ones who stay
	 * get a fresh spawn: a zombie must not keep his knife-only loadout
	 * and 250 health into the normal game. */
	if (g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];
			int       t  = vg_ZM_Team(e);

			if (!t)
			{
				continue;
			}
			if (s_zm.cl[i].preTeam && s_zm.cl[i].preTeam != t)
			{
				vg_ZM_Move(e, s_zm.cl[i].preTeam);
			}
			else if (vg_ZM_Alive(e))
			{
				ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
			}
		}
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^1Zombie^7 is over: normal game rules again")));
	}
	vg_ZM_ClearRoundState();
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		s_zm.cl[i].preTeam   = 0;
		s_zm.cl[i].deadSince = 0;
	}
}

/* ------------------------------------------------------------------ */
/* Infection                                                          */
/* ------------------------------------------------------------------ */

/** A downed human was not revived in time: he turns into a zombie. */
static void vg_ZM_CommitInfect(int slot)
{
	gentity_t      *e      = &g_entities[slot];
	vg_zm_client_t *c      = &s_zm.cl[slot];
	int            killer  = c->pendingKiller;
	int            credit  = 0;

	c->pendingSince = 0;
	c->infectedAt   = vg_ZM_RoundSecs();
	if (killer >= 0 && killer < MAX_CLIENTS && killer != slot && vg_ZM_Team(&g_entities[killer]) == s_zm.zteam)
	{
		credit = 1;
		s_zm.cl[killer].infections++;
		vg_ZM_Xp(killer, vg_ZM_Get(VG_ZM_XP_INFECT), VG_N_("zombie infection"));
	}
	s_zm.totalInfections++;
	G_LogPrintf("VG_Zombie: round=%d infect victim=%d zombie=%d mod=%d t=%d\n", s_zm.r.round, slot, credit ? killer : -1,
	            c->pendingMod, c->infectedAt);
	if (credit)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^1Zombie:^7 %s^7 was infected by %s", e->client->pers.netname,
		                                                    g_entities[killer].client->pers.netname)));
	}
	else
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^1Zombie:^7 %s^7 turned into a zombie", e->client->pers.netname)));
	}
	if (vg_ZM_Move(e, s_zm.zteam))
	{
		/* The move left him in limbo; he rises after _respawn seconds
		 * (the spawn rule), counted from now. */
		c->deadSince = level.time ? level.time : 1;
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("You were ^1INFECTED^7. Now hunt the humans!")));
	}
	else
	{
		/* The zombie team is locked or full (team_maxplayers): he cannot
		 * turn, so he is out of this round instead of a living human. */
		c->out = 1;
	}
}

/**
 * @brief Per frame during PLAY: pending infections, revives, late or
 *        forced humans, leavers, then the counts for the state machine.
 */
static void vg_ZM_TrackPlayers(void)
{
	int i, delay = vg_ZM_Get(VG_ZM_INFECTDELAY) * 1000;
	int human    = vg_ZM_HumanTeam();

	s_zm.humans  = 0;
	s_zm.zombies = 0;
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t      *e = &g_entities[i];
		vg_zm_client_t *c = &s_zm.cl[i];
		int            t  = vg_ZM_Team(e);

		if (c->lastTeam == human && t != human && c->inRound && !c->out && !s_zm.moving)
		{
			/* A human who went to the spectators (or joined the zombies by
			 * himself): no longer a human of this round. */
			G_LogPrintf("VG_Zombie: round=%d left client=%d role=human\n", s_zm.r.round, i);
			c->pendingSince = 0;
			c->inRound      = 0;
		}
		c->lastTeam = t;

		if (t == human && !c->out)
		{
			if (!c->inRound)
			{
				/* On the human team without being counted: put there by an
				 * admin (!putteam) during the round. He plays as a human. */
				c->inRound = 1;
				s_zm.total++;
			}
			if (c->pendingSince && vg_ZM_Alive(e))
			{
				/* A medic got him back up in time: still human. */
				G_LogPrintf("VG_Zombie: round=%d revived client=%d\n", s_zm.r.round, i);
				c->pendingSince = 0;
			}
			else if ((c->pendingSince && level.time - c->pendingSince >= delay) || (e->client->ps.pm_flags & PMF_LIMBO))
			{
				/* Out of time, tapped out or gibbed (limbo). A human in limbo
				 * without a pending death (admin put him there) turns too:
				 * humans never respawn during a round. */
				vg_ZM_CommitInfect(i);
				t           = vg_ZM_Team(e);
				c->lastTeam = t;
			}
		}
		if (t == human && c->inRound && !c->out)
		{
			s_zm.humans++;   /* pending ones count until they turn */
		}
		else if (t == s_zm.zteam)
		{
			s_zm.zombies++;
		}
	}
	if (s_zm.humans != 1)
	{
		s_zm.lastHumanSlot = -1;
	}
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

/** Zombie upkeep: respawn timers and the knife-only lock. */
static void vg_ZM_Upkeep(void)
{
	int i, respawn = vg_ZM_Get(VG_ZM_RESPAWN) * 1000;

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];
		gclient_t *client;
		int       w, held = 0;

		if (!vg_ZM_IsZombie(e))
		{
			continue;
		}
		client = e->client;
		if (!vg_ZM_Alive(e))
		{
			/* A downed zombie: nobody revives zombies (no medics among
			 * them, knife only), so the body goes to limbo after the
			 * respawn delay and the spawn rule brings him back at once. */
			if (e->health <= 0 && !(client->ps.pm_flags & PMF_LIMBO) && s_zm.cl[i].deadSince
			    && level.time - s_zm.cl[i].deadSince >= respawn)
			{
				limbo(e, qtrue);
			}
			continue;
		}
		/* The claw lock: anything but the knife goes away again within a
		 * frame (another fun feature, /give, a Lua script). Pickups are
		 * refused earlier by canPickupWeapon. */
		for (w = WP_KNIFE; w < WP_NUM_WEAPONS; w++)
		{
			if (w == WP_KNIFE || w == WP_KNIFE_KABAR || !COM_BitCheck(client->ps.weapons, w))
			{
				continue;
			}
			COM_BitClear(client->ps.weapons, w);
#ifdef FEATURE_OMNIBOT
			Bot_Event_RemoveWeapon(client->ps.clientNum, Bot_WeaponGameToBot(w));
#endif
			if (client->ps.weapon == w)
			{
				held = 1;
			}
		}
		if (held)
		{
			client->ps.weapon = COM_BitCheck(client->ps.weapons, WP_KNIFE_KABAR) ? WP_KNIFE_KABAR : WP_KNIFE;
			G_AddEvent(e, EV_WEAPONSWITCHED, 0);
		}
	}
}

/** The packed "vgz" for cgame (HUD, tint, jump prediction). */
static void vg_ZM_BuildCS(void)
{
	vg_zm_cs_t cs;

	if (s_zm.r.phase == VG_ZM_PH_OFF)
	{
		s_zm.cs[0] = '\0';
		if (s_zm.mapEndTeam && level.intermissiontime)
		{
			/* Intermission after a Zombie map: only the team, no jump,
			 * no last human, no tint (cgame tints only while roles are
			 * live anyway). */
			Com_Memset(&cs, 0, sizeof(cs));
			cs.team = s_zm.mapEndTeam;
			cs.last = -1;
			if (!vg_ZM_PackCS(s_zm.cs, sizeof(s_zm.cs), &cs))
			{
				s_zm.cs[0] = '\0';
			}
		}
		return;
	}
	Com_Memset(&cs, 0, sizeof(cs));
	cs.team    = s_zm.zteam;
	cs.humans  = s_zm.humans < 0 ? 0 : (s_zm.humans > VG_ZM_MAX_SLOTS ? VG_ZM_MAX_SLOTS : s_zm.humans);
	cs.zombies = s_zm.zombies < 0 ? 0 : (s_zm.zombies > VG_ZM_MAX_SLOTS ? VG_ZM_MAX_SLOTS : s_zm.zombies);
	cs.total   = s_zm.total < 0 ? 0 : (s_zm.total > VG_ZM_MAX_SLOTS ? VG_ZM_MAX_SLOTS : s_zm.total);
	cs.last    = (s_zm.r.phase == VG_ZM_PH_PLAY && s_zm.lastHumanSlot >= 0 && s_zm.lastHumanSlot < VG_ZM_MAX_SLOTS)
	             ? s_zm.lastHumanSlot : -1;
	/* The jump only while zombies exist; between rounds everybody is a
	 * human with the stock jump. */
	cs.jump = vg_ZM_RolesLive() ? vg_ZM_JumpVelocity(VG_ZM_STOCK_JUMP, vg_ZM_Get(VG_ZM_JUMP)) : 0;
	cs.tint = vg_ZM_Get(VG_ZM_TINT) ? 1 : 0;
	if (!vg_ZM_PackCS(s_zm.cs, sizeof(s_zm.cs), &cs))
	{
		s_zm.cs[0] = '\0';
	}
}

static void vg_ZM_Frame(void)
{
	vg_zm_in_t in;
	int        ev, i, players = 0;

	vg_ZM_ManageBots();

	/* Fast path: not selected and nothing running. */
	if (s_zm.r.phase == VG_ZM_PH_OFF && (!vg_Fun_IsActive() || !vg_Mode_IsSelected(VG_ZM_MODE_NAME)))
	{
		/* ... but the intermission after a Zombie map keeps its team
		 * line (mapEndTeam, see vg_ZM_BuildCS). */
		vg_ZM_BuildCS();
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		if (vg_ZM_Team(&g_entities[i]))
		{
			players++;
		}
	}
	if (s_zm.r.phase == VG_ZM_PH_PLAY)
	{
		vg_ZM_TrackPlayers();
	}

	Com_Memset(&in, 0, sizeof(in));
	in.now        = level.time;
	in.active     = vg_ZM_Active();
	in.players    = players;
	in.humans     = s_zm.humans;
	in.zombies    = s_zm.zombies;
	in.minPlayers = vg_ZM_Get(VG_ZM_MINPLAYERS);
	in.prepMs     = vg_ZM_Get(VG_ZM_PREPTIME) * 1000;
	in.playMs     = vg_ZM_Get(VG_ZM_ROUNDTIME) * 1000;
	in.endMs      = vg_ZM_Get(VG_ZM_ENDTIME) * 1000;
	in.maxRounds  = vg_ZM_Get(VG_ZM_ROUNDS);

	ev = vg_ZM_Step(&s_zm.r, &in);

	if (ev & VG_ZM_EV_BEGIN)
	{
		vg_ZM_OnBegin();
	}
	if (ev & VG_ZM_EV_WAIT)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^1Zombie:^7 waiting for players (at least %d)", in.minPlayers < 2 ? 2 : in.minPlayers)));
	}
	if (ev & VG_ZM_EV_ROUND_END)
	{
		vg_ZM_OnRoundEnd();
	}
	if (ev & VG_ZM_EV_STOP)
	{
		vg_ZM_OnStop();
	}
	if (ev & VG_ZM_EV_MAPEND)
	{
		G_LogPrintf("VG_Zombie: rounds=%d reached, map ends\n", in.maxRounds);
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^1Zombie:^7 all %d rounds played", in.maxRounds)));
		G_LogExit("Zombie round limit reached.");
	}
	if (ev & VG_ZM_EV_PREP)
	{
		vg_ZM_OnPrep();
	}
	if (ev & VG_ZM_EV_ROUND_START)
	{
		vg_ZM_OnRoundStart();
	}
	if (ev & VG_ZM_EV_REPICK)
	{
		vg_ZM_Repick();
	}
	if (ev & VG_ZM_EV_LASTHUMAN)
	{
		vg_ZM_OnLastHuman();
	}
	if (s_zm.r.phase != VG_ZM_PH_OFF)
	{
		vg_ZM_Upkeep();
	}
	vg_ZM_BuildCS();
}

/* ------------------------------------------------------------------ */
/* Gameplay hooks                                                     */
/* ------------------------------------------------------------------ */

static void vg_ZM_PreMove(gentity_t *ent, usercmd_t *ucmd)
{
	int slot;

	(void)ucmd;
	if (s_zm.r.phase == VG_ZM_PH_OFF || !ent->client || !vg_ZM_IsZombie(ent))
	{
		return;
	}
	slot = (int)(ent - g_entities);
	if (s_zm.cl[slot].spawnFix && vg_ZM_Alive(ent))
	{
		/* First think after a zombie spawn: ClientSpawn set the health
		 * from the max health, which the maxHealth hook already raised,
		 * minus the stock battle-sense / medic spawn cuts. A zombie rises
		 * at full zombie health. */
		s_zm.cl[slot].spawnFix         = 0;
		ent->health                    = ent->client->ps.stats[STAT_MAX_HEALTH];
		ent->client->ps.stats[STAT_HEALTH] = ent->health;
	}
	/* ps.speed is networked, so cgame predicts with the same value (the
	 * Hide 'n Seek speed percent works the same way). */
	ent->client->ps.speed = vg_ZM_ScaleSpeed(ent->client->ps.speed, vg_ZM_Get(VG_ZM_SPEED));
}

static int vg_ZM_SpawnRule(gentity_t *ent)
{
	int slot, t;

	if (s_zm.r.phase == VG_ZM_PH_OFF || s_zm.r.phase == VG_ZM_PH_WAIT || !ent->client)
	{
		return VG_MODE_SPAWN_STOCK;
	}
	t = vg_ZM_Team(ent);
	if (!t)
	{
		return VG_MODE_SPAWN_STOCK;
	}
	if (s_zm.r.phase == VG_ZM_PH_PREP)
	{
		return VG_MODE_SPAWN_NOW;   /* the countdown: everybody in at once */
	}
	if (t == s_zm.zteam)
	{
		slot = (int)(ent - g_entities);
		/* deadSince 0: patient zero, or he joined the zombies by himself. */
		if (!s_zm.cl[slot].deadSince || level.time - s_zm.cl[slot].deadSince >= vg_ZM_Get(VG_ZM_RESPAWN) * 1000)
		{
			return VG_MODE_SPAWN_NOW;
		}
		return VG_MODE_SPAWN_BLOCK;
	}
	/* Humans never respawn during a round (and the banner): they turn. */
	return VG_MODE_SPAWN_BLOCK;
}

static void vg_ZM_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	vg_zm_client_t *c;
	int            slot;

	if (s_zm.r.phase == VG_ZM_PH_OFF || !self->client)
	{
		return;
	}
	slot         = (int)(self - g_entities);
	c            = &s_zm.cl[slot];
	c->deadSince = level.time ? level.time : 1;
	/* Our own team moves kill the player (SetTeam's MOD_SWITCHTEAM), and
	 * a player's own switch is "left", not "infected". */
	if (s_zm.moving || meansOfDeath == MOD_SWITCHTEAM || s_zm.r.phase != VG_ZM_PH_PLAY)
	{
		return;
	}
	if (vg_ZM_Team(self) == vg_ZM_HumanTeam() && c->inRound && !c->out && !c->pendingSince)
	{
		/* Any death of a human counts (a zombie's knife, a fall, his own
		 * grenade): humans never respawn, they turn. The zombie who
		 * downed him gets the credit. */
		c->pendingSince  = level.time ? level.time : 1;
		c->pendingMod    = meansOfDeath;
		c->pendingKiller = (attacker && attacker->client && attacker != self) ? (int)(attacker - g_entities) : -1;
	}
}

static void vg_ZM_ClientDisconnect(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	if (s_zm.r.phase == VG_ZM_PH_PLAY && vg_ZM_Team(&g_entities[clientNum]))
	{
		G_LogPrintf("VG_Zombie: round=%d left client=%d role=%s\n", s_zm.r.round, clientNum,
		            vg_ZM_Team(&g_entities[clientNum]) == s_zm.zteam ? "zombie" : "human");
	}
	/* Nothing of a former occupant of the slot survives (no rejoin trick
	 * to dodge being patient zero: the rotation count starts at 0, which
	 * makes a rejoiner the first candidate, not the last). */
	Com_Memset(&s_zm.cl[clientNum], 0, sizeof(s_zm.cl[clientNum]));
	s_zm.cl[clientNum].pendingKiller = -1;
	if (s_zm.lastHumanSlot == clientNum)
	{
		s_zm.lastHumanSlot = -1;
	}
}

static int vg_ZM_DamageAllowed(gentity_t *targ, gentity_t *attacker)
{
	/* The countdown and the banner are a truce: nobody is a zombie in the
	 * countdown, and a kill after the round decides nothing. Self damage
	 * and the world stay as they are. */
	if (s_zm.r.phase != VG_ZM_PH_PREP && s_zm.r.phase != VG_ZM_PH_END)
	{
		return 1;
	}
	if (!targ || !attacker || targ == attacker || !targ->client || !attacker->client)
	{
		return 1;
	}
	return 0;
}

static int vg_ZM_DamageScale(gentity_t *targ, gentity_t *attacker, int mod, int take)
{
	int least;

	/* A zombie's knife hit on a human deals at least _damage: the stock
	 * stab (10) would need ten hits per human. A backstab keeps its stock
	 * damage when that is higher. _damage 0 = stock knife. */
	if (s_zm.r.phase != VG_ZM_PH_PLAY || !targ || !attacker || !targ->client || !attacker->client || targ == attacker)
	{
		return take;
	}
	if (mod != MOD_KNIFE && mod != MOD_KNIFE_KABAR && mod != MOD_BACKSTAB)
	{
		return take;
	}
	if (vg_ZM_Team(attacker) != s_zm.zteam || vg_ZM_Team(targ) != vg_ZM_HumanTeam())
	{
		return take;
	}
	least = vg_ZM_Get(VG_ZM_DAMAGE);
	return take < least ? least : take;
}

static int vg_ZM_MaxHealth(gclient_t *client, int stockMax)
{
	gentity_t *ent;

	if (s_zm.r.phase == VG_ZM_PH_OFF || !client)
	{
		return stockMax;
	}
	ent = &g_entities[client - level.clients];
	return vg_ZM_IsZombie(ent) ? vg_ZM_Get(VG_ZM_HEALTH) : stockMax;
}

static int vg_ZM_SpawnWeapons(gclient_t *client)
{
	gentity_t *ent;
	char      word[32];
	int       kind, mode = VG_WW_NONE;

	if (s_zm.r.phase == VG_ZM_PH_OFF || s_zm.r.phase == VG_ZM_PH_WAIT || !client)
	{
		return 0;
	}
	ent = &g_entities[client - level.clients];
	if (vg_ZM_IsZombie(ent))
	{
		/* Claws: SetWolfSpawnWeapons gave the class knife (Ka-Bar for the
		 * Allies) and nothing else yet; returning 1 skips the grenades,
		 * guns and class items. The knife war's loadout is exactly that
		 * and keeps the knife in hand. */
		s_zm.cl[client - level.clients].spawnFix  = 1;
		s_zm.cl[client - level.clients].deadSince = 0;
		(void)vg_FunWeaponWar_GiveMode(client, VG_WW_KNIFE, qfalse);
		client->ps.weapon = COM_BitCheck(client->ps.weapons, WP_KNIFE_KABAR) ? WP_KNIFE_KABAR : WP_KNIFE;
		return 1;
	}
	if (vg_ZM_Team(ent) != vg_ZM_HumanTeam())
	{
		return 0;
	}
	/* Humans: _humanweapon, the Hide 'n Seek loadout words ("class" =
	 * the stock class loadout, a running weapon war included; "smg",
	 * "pistol", ... = that weapon-war loadout with the class tools, so
	 * medics still revive). A typo falls back to "class". */
	vg_Fun_GetString(VG_ZM_CVAR_HUMANWEAPON, VG_ZM_DEF_HUMANWEAPON, word, sizeof(word));
	kind = vg_HNS_Loadout(word, VG_WW_NONE, &mode, NULL);
	if (kind != VG_HNS_LO_WAR || mode == VG_WW_NONE || (mode == VG_WW_VENOM && !vg_FunVenom_Allowed()))
	{
		return 0;
	}
	return vg_FunWeaponWar_GiveMode(client, mode, qtrue) ? 1 : 0;
}

static int vg_ZM_CanPickupWeapon(gentity_t *ent)
{
	/* Zombies only have claws: a dropped gun would make a zombie a human
	 * with more health. Humans pick up what they find, ammo packs too. */
	if (s_zm.r.phase == VG_ZM_PH_OFF || !ent || !ent->client)
	{
		return 1;
	}
	return vg_ZM_IsZombie(ent) ? 0 : 1;
}

static int vg_ZM_TeamCommand(gentity_t *ent, int *team)
{
	int cur, want, human = vg_ZM_HumanTeam();
	int ph = s_zm.r.phase;
	int slot;

	if (ph == VG_ZM_PH_OFF || ph == VG_ZM_PH_WAIT || !ent->client)
	{
		return VG_MODE_TEAM_OK;
	}
	if (*team != TEAM_AXIS && *team != TEAM_ALLIES)
	{
		return VG_MODE_TEAM_OK;   /* spectator: always allowed */
	}
	slot = (int)(ent - g_entities);
	cur  = vg_ZM_Team(ent);
	want = *team == TEAM_AXIS ? VG_ZM_TEAM_AXIS : VG_ZM_TEAM_ALLIES;

	if (cur && cur == want)
	{
		/* The same team again: a class or weapon change from the limbo
		 * menu ("team <same> <class> <weapon>"). Always fine. */
		return VG_MODE_TEAM_OK;
	}
	if (ph == VG_ZM_PH_PREP)
	{
		/* Everybody is human until patient zero is picked. */
		if (cur)
		{
			if (!vg_ZM_IsBot(ent))
			{
				trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^1Zombie:^7 everybody is human until patient zero is picked")));
			}
			return VG_MODE_TEAM_REFUSE;
		}
		*team = human == VG_ZM_TEAM_AXIS ? TEAM_AXIS : TEAM_ALLIES;
		/* Everybody is on the human team now: the stock balance check
		 * would refuse it ("too many players"). */
		return VG_MODE_TEAM_PLACED;
	}
	/* PLAY and the banner. */
	if (!cur)
	{
		/* A joiner (also a bot Omni-bot adds) comes in as a zombie: a
		 * fresh human would dodge the infection, and humans never respawn. */
		*team = s_zm.zteam == VG_ZM_TEAM_AXIS ? TEAM_AXIS : TEAM_ALLIES;
		if (!vg_ZM_IsBot(ent))
		{
			trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^1Zombie:^7 the round is running, you join the zombies")));
		}
		/* No respawn delay for a joiner. */
		s_zm.cl[slot].deadSince = 0;
		return VG_MODE_TEAM_PLACED;   /* zombies outnumber humans on purpose */
	}
	if (cur == s_zm.zteam && want == human)
	{
		if (!vg_ZM_IsBot(ent))
		{
			trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^1Zombie:^7 zombies cannot become human again during a round")));
		}
		return VG_MODE_TEAM_REFUSE;   /* bots: Omni-bot balancing, refused silently */
	}
	if (cur == human && want == s_zm.zteam && ph == VG_ZM_PH_END)
	{
		return VG_MODE_TEAM_REFUSE;   /* the next countdown makes him human anyway */
	}
	/* A human who joins the zombies by himself: allowed (TrackPlayers
	 * logs him as "left"); he rises at once. */
	s_zm.cl[slot].deadSince = 0;
	return VG_MODE_TEAM_PLACED;
}

static int vg_ZM_BlocksObjectiveEnd(void)
{
	/* The infection decides the map, not a blown objective (humans keep
	 * their class tools, engineers still carry dynamite). */
	return s_zm.r.phase != VG_ZM_PH_OFF;
}

static void vg_ZM_Timelimit(void)
{
	/* The map is out of time while humans are still alive: they held out. */
	if (vg_ZM_EndNow(&s_zm.r, level.time, vg_ZM_Get(VG_ZM_ENDTIME) * 1000, VG_ZM_WIN_HUMANS, VG_ZM_R_MAPTIME) & VG_ZM_EV_ROUND_END)
	{
		vg_ZM_OnRoundEnd();
		vg_ZM_BuildCS();
	}
}

/* ------------------------------------------------------------------ */
/* Presentation, admin, stats                                         */
/* ------------------------------------------------------------------ */

static void vg_ZM_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_zm.cs[0])
	{
		Info_SetValueForKey(info, VG_ZM_CS_KEY, s_zm.cs);
	}
}

static void vg_ZM_RoundInfo(vg_mode_cs_t *out)
{
	int team;

	switch (s_zm.r.phase)
	{
	case VG_ZM_PH_WAIT: out->phase = VG_MODE_PH_WAIT; break;
	case VG_ZM_PH_PREP: out->phase = VG_MODE_PH_PREP; break;
	case VG_ZM_PH_PLAY: out->phase = VG_MODE_PH_PLAY; break;
	case VG_ZM_PH_END:  out->phase = VG_MODE_PH_END;  break;
	default:            out->phase = VG_MODE_PH_IDLE; break;
	}
	out->round     = s_zm.r.round;
	out->maxRounds = vg_ZM_Get(VG_ZM_ROUNDS);
	out->phaseEnd  = s_zm.r.phaseEnd > 0 ? s_zm.r.phaseEnd : 0;
	/* Zombies and humans are teams: the round winner is that team (the
	 * stats line and the stock debriefing speak in teams; cgame's Zombie
	 * banner turns it back into "zombies" / "humans" with "vgz"). */
	team = s_zm.r.winner == VG_ZM_WIN_ZOMBIES ? s_zm.zteam : (s_zm.r.winner == VG_ZM_WIN_HUMANS ? vg_ZM_HumanTeam() : 0);
	out->winner     = team == VG_ZM_TEAM_AXIS ? VG_MODE_WIN_AXIS : (team == VG_ZM_TEAM_ALLIES ? VG_MODE_WIN_ALLIES : VG_MODE_WIN_NONE);
	out->axisWins   = s_zm.wins[1];
	out->alliesWins = s_zm.wins[2];
	out->mvp        = -1;
}

static void vg_ZM_AddInfo(char *buf, int size)
{
	if (s_zm.r.phase == VG_ZM_PH_OFF && !vg_Mode_IsSelected(VG_ZM_MODE_NAME))
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, ", ");
	}
	Q_strcat(buf, size, vg_Tr("Zombie (zombies %d HP, rounds of %d s)", vg_ZM_Get(VG_ZM_HEALTH), vg_ZM_Get(VG_ZM_ROUNDTIME)));
}

static const char *vg_ZM_StatusLine(int i)
{
	/* Marked for the .pot: the admin reads them through vg_TrStr. */
	static const char *phases[VG_ZM_PH_COUNT] = { VG_N_("off"), VG_N_("waiting"), VG_N_("starting"), VG_N_("infection"), VG_N_("round over") };
	int               ph = (s_zm.r.phase >= 0 && s_zm.r.phase < VG_ZM_PH_COUNT) ? s_zm.r.phase : 0;

	switch (i)
	{
	case 0:
		return vg_Tr("Zombie: round %d, phase %s, round wins Axis %d / Allies %d", s_zm.r.round, vg_TrStr(phases[ph]),
		             s_zm.wins[1], s_zm.wins[2]);
	case 1:
		if (!vg_ZM_RolesLive())
		{
			return NULL;
		}
		return vg_Tr("zombies: %s, humans left: %d of %d, zombies: %d",
		             s_zm.zteam == VG_ZM_TEAM_ALLIES ? vg_TrStr(VG_N_("Allies")) : vg_TrStr(VG_N_("Axis")),
		             s_zm.humans, s_zm.total, s_zm.zombies);
	default:
		return NULL;
	}
}

static int vg_ZM_RestartRound(void)
{
	/* !mode restart: a running round is void (nobody wins it), the next
	 * countdown follows after a short banner; in the countdown or the
	 * banner it just skips ahead. */
	if (s_zm.r.phase == VG_ZM_PH_PLAY)
	{
		vg_ZM_EndNow(&s_zm.r, level.time, 3000, VG_ZM_WIN_NONE, VG_ZM_R_ABORT);
		vg_ZM_OnRoundEnd();
		return 1;
	}
	if (s_zm.r.phase == VG_ZM_PH_PREP || s_zm.r.phase == VG_ZM_PH_END)
	{
		s_zm.r.phaseEnd = level.time;
		return 1;
	}
	return 0;
}

/** The mode's own fields of the VG_Mode games.log line. */
static void vg_ZM_StatsFields(char *buf, int size)
{
	Com_sprintf(buf, size, "zteam=%s infections=%d survivors=%d zombiewins=%d humanwins=%d", vg_ZM_TeamWord(s_zm.zteam),
	            s_zm.totalInfections, s_zm.totalSurvivors, s_zm.zombieWins, s_zm.humanWins);
}

/**
 * @brief bg_pmove.c (qagame branch): the zombie jump velocity for a team
 *        from the value this frame publishes in CS_VG_FUN, 0 = stock.
 *        Same decoder as cgame (vg_ZM_PmJump), so both sides agree.
 */
int vg_ModeZombie_PmJump(int team)
{
	return s_zm.cs[0] ? vg_ZM_PmJump(s_zm.cs, team) : 0;
}

/**
 * @brief Map clock (v0.22.0, framework hook mapClock): the map-time
 *        setting vg_mode_zombie_maptime and, as the round limit that has to end
 *        the map when the clock is off, vg_mode_zombie_rounds (0 = none, then
 *        maptime 0 falls back to the map's timelimit, g_vg_mode.c).
 */
static int vg_ZM_MapClock(int *roundLimit)
{
	*roundLimit = vg_ZM_Get(VG_ZM_ROUNDS);
	return vg_ZM_Get(VG_ZM_MAPTIME);
}

/*
 * Zombie in the framework's table. No legacy switch (new with the
 * framework), no own round HUD flag (the shared line and banner, plus
 * cgame's Zombie line and banner text), not in Last Man Standing (its
 * own rounds without respawns would never let a zombie rise).
 */
static const vg_mode_def_t s_vg_zmMode =
{
	VG_ZM_MODE_NAME,                  /* name: vg_mode zombie, !mode zombie, callvote mode zombie */
	VG_N_("Zombie"),                  /* displayName                                                */
	NULL,                             /* legacyCvar: none                                           */
	VG_MODE_F_NO_LMS,
	vg_ZM_RegisterCvars,
	vg_ZM_Init,
	vg_ZM_Frame,
	NULL,                             /* selected: the frame starts the rounds itself              */
	NULL,                             /* deselected: the frame stops them (EV_STOP)                */
	vg_ZM_PreMove,
	vg_ZM_SpawnRule,
	vg_ZM_PlayerDie,
	vg_ZM_ClientDisconnect,
	vg_ZM_DamageAllowed,
	vg_ZM_SpawnWeapons,
	vg_ZM_CanPickupWeapon,
	vg_ZM_TeamCommand,
	NULL,                             /* snapshotVisible: everybody sees everybody                 */
	vg_ZM_BlocksObjectiveEnd,
	vg_ZM_Timelimit,
	vg_ZM_AppendConfigstring,
	vg_ZM_RoundInfo,
	vg_ZM_AddInfo,
	vg_ZM_StatusLine,
	vg_ZM_RestartRound,
	vg_ZM_StatsFields,
	vg_ZM_DamageScale,
	vg_ZM_MaxHealth,
	NULL,                             /* postMove: nothing per move (Trickjump's run timer hook)     */
	NULL,                             /* damageFinal: stock damage after the hit region (v0.22.0)     */
	NULL,                             /* botWeapon: Omni-bot's own weapon choice (v0.22.0)            */
	NULL,                             /* freeForAll: the VG_MODE_F_* flags decide (v0.22.0)          */
	vg_ZM_MapClock        /* mapClock: map time while the mode runs (v0.22.0)        */
};

const vg_mode_def_t *vg_ModeZombie_Def(void)
{
	return &s_vg_zmMode;
}
