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
 * g_vg_fun_hns.c — qagame side of fun-mode Hide 'n Seek (v0.16.0).
 *
 * The rules (phases, who seeks, who may respawn, which hit counts, XP
 * ticks) are decided in the SDK-free bg_vg_hns.c; this file only feeds
 * them with the game's state and carries out what they decide. The
 * design decisions, in short (long form: docs/VG_FUN_MODE.md):
 *
 * Roles are teams. The seeking team of the round (s_hns.r.seekTeam)
 * seeks, the other team hides. Pick mode (vg_fun_hns_seekers N > 0)
 * moves players between Axis and Allies at the start of every round so
 * that N players seek; team mode (0) keeps everybody's team. A hit
 * between the two teams is then a normal ET hit, so every weapon, the
 * obituary, Omni-bot's targeting and the stats work as usual. Infection
 * moves a found hider to the seeking team, exactly like an admin !put.
 *
 * Nothing is written to another cvar. Friendly fire, respawn waves and
 * the objective win are overridden in code while a round runs (damage
 * hook, respawn hook, wm_endround / wm_setwinner hook), so switching the
 * mode off restores the operator's settings by construction: there is
 * nothing to restore. Teams are the exception: those are restored to
 * what they were before the first round (players that joined later
 * keep their team). Omni-bot's minbots / maxbots / balanceteams are
 * changed through its own console commands and restored afterwards
 * (vg_hns_botstate, see vg_HNS_ManageBots).
 *
 * The blindfold is real: during the hide phase the hiders' entities are
 * not sent to the seekers at all (snapshot callback), and cgame draws a
 * black screen. A modified client could remove the black, but it would
 * still see nobody. Frozen = PM_FREEZE plus an empty usercmd, the same
 * as the stock match pause.
 *
 * Clean-room: no code, config, script or text of any other mod's Hide
 * 'n Seek was looked at; built on the stock ETLegacy team, respawn and
 * damage code and our own fun-mode framework (see bg_vg_hns.h).
 */

#include "g_local.h"
#include "g_vg_botstate.h"      /* crash-safe copy of the saved Omni-bot values (backlog fix batch 1) */
#include "g_vanguard.h"
#include "g_vg_fun_hns.h"
#include "g_vg_mode.h"            /* v0.18.0: Hide 'n Seek is the framework mode "hns" */
#include "g_vg_fun_venom.h"       /* vg_FunVenom_Allowed: no Venom loadout without assets */
#include "bg_vg_hns.h"
#include "bg_vg_funwar.h"
#include "bg_vg_i18n.h"           /* vg_Tr: translatable player texts (docs/I18N.md) */

/* g_vg_admin_bot.c: Omni-bot's minbots / maxbots / balanceteams.
 * -1 Omni-bot not running, 0 running but unreadable, 1 read. */
int vg_AdminBot_ReadCounts(int *minBots, int *maxBots, int *balance);

/* How often the settings are re-read (ms of level time), like the trip
 * mine cache: vg_Fun_GetInt is a registry walk and the hooks run per
 * client per frame. */
#define VG_HNS_READ_MS   250
/* Bot management check interval (ms). */
#define VG_HNS_BOTS_MS   1000
/* Re-kick interval while bots mode 0 runs and a bot shows up (ms). */
#define VG_HNS_REKICK_MS 5000

/*
 * Per-player state. File-static like every fun group's state (per
 * server process, reset at map start in vg_FunHns_Init). Indexed by
 * client slot; cleared when the slot is freed.
 */
typedef struct
{
	int inRound;       /* takes part in the running round                      */
	int preTeam;       /* team before the first round (1/2), 0 = unknown       */
	int found;         /* hider was found this round                           */
	int pendingSince;  /* level time a hider died, 0 = not pending             */
	int pendingKiller; /* slot of the seeker who killed him, -1 = none         */
	int pendingMod;    /* means of death (for the log)                         */
	int deadSince;     /* level time of the last death                         */
	int timesSeeker;   /* rounds as seeker on this map (pick rotation)         */
	int finds;         /* hiders found this round                              */
	int surviveTicks;  /* survive-XP ticks paid this round                     */
	int foundAt;       /* seconds into the round when found                    */
	int infected;      /* moved to the seekers by infection this round         */
	int xp;            /* XP from Hide 'n Seek this round                      */
	int snapHidden;    /* r.snapshotCallback was set by us (hide phase)        */
	int lastTeam;      /* team at the last frame, to notice leavers            */
	int homeTeam;      /* team before an infection moved him, 0 = none: team
	                    * mode sends him back there for the next round,
	                    * else the infected would pile up on one team and
	                    * the swapped round would be 1 seeker vs. everybody */
	/* v0.17.1 hider cam (rules: bg_vg_hns.h "Hider cam"). The server is
	 * the only authority: cgame shows the orbit camera only between our
	 * "vghc 1" and "vghc 0" commands, and PM_FREEZE keeps the body still
	 * meanwhile (vg_HNS_CamThink). */
	int camOn;         /* the hider cam runs                                   */
	int camUntil;      /* level time it must end (0 = with the hide phase)     */
	int camReadyAt;    /* level time the next use is allowed (mode 2 cooldown) */
} vg_hns_client_t;

static struct
{
	vg_hns_round_t  r;
	vg_hns_client_t cl[MAX_CLIENTS];
	int             set[VG_HNS_NUM_SETTINGS];
	int             lastRead;
	int             moving;        /* our own SetTeam runs: its MOD_SWITCHTEAM death is ours */
	int             hiders;        /* hiders still in the round (last count)  */
	int             seekers;
	int             hidersTotal;   /* hiders at round start (+ late joiners)   */
	int             roundStart;    /* level time of the round's hide phase     */
	int             seekStart;     /* level time of the seek phase             */
	int             tauntDone;     /* taunt ticks done this round              */
	int             wins[3];       /* round wins per team (1 Axis, 2 Allies)   */
	/* v0.18.0: map totals for the framework's VG_Mode stats line. */
	int             totalFound;    /* hiders found this map                    */
	int             totalSurvived; /* hiders who survived a round this map     */
	int             nextBotCheck;
	int             nextRekick;
	char            cs[96];        /* packed round state (key "vgh")          */
} s_hns;

/* Omni-bot state remembered while Hide 'n Seek manages the bots:
 * "<mode> <minbots> <maxbots> <balance>", "" = not managing. CVAR_TEMP so
 * it survives map changes (the bots stay kicked from map to map) but is
 * never written to a config file. Not a vg_fun_* setting. */
static vmCvar_t vg_hns_botstate;

/* Every change of vg_hns_botstate goes through here: the value is mirrored into
 * a file so it survives a killed server process (g_vg_botstate.c; up to
 * v0.20.1 a server killed mid-mode left Omni-bot's balancing off for
 * good). */
static void vg_HNS_SetBotState(const char *value)
{
	trap_Cvar_Set("vg_hns_botstate", value);
	vg_BotState_Save("hns", value);
}

/* v0.17.1 hider cam, defined with its helpers below the round code. */
static void vg_HNS_CamFrame(void);
static void vg_HNS_CamEnd(int slot, const char *why);

/* ------------------------------------------------------------------ */
/* Settings and small helpers                                         */
/* ------------------------------------------------------------------ */

static int vg_HNS_Get(int i)
{
	/* v0.18.0: "is Hide 'n Seek on" is the game-mode framework's answer
	 * (g_vg_mode.c), read live: it combines vg_mode, the old switch
	 * vg_fun_hns (still honoured unchanged), a map's .vgfun and the cup
	 * lock. Every place below that asked vg_fun_hns now asks this, so
	 * "vg_fun_hns 1" and "vg_mode hns" behave exactly the same. The
	 * framework caches its answer, so this stays one call per read. */
	if (i == VG_HNS_ON)
	{
		return vg_Mode_IsSelected("hns");
	}
	if (!s_hns.lastRead || level.time - s_hns.lastRead >= VG_HNS_READ_MS || level.time < s_hns.lastRead)
	{
		int k;

		for (k = 0; k < VG_HNS_NUM_SETTINGS; k++)
		{
			const vg_hns_setting_def_t *d = vg_HNS_Setting(k);

			s_hns.set[k] = vg_HNS_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		s_hns.lastRead = level.time ? level.time : 1;
	}
	return s_hns.set[i];
}

void vg_FunHns_RegisterCvars(void)
{
	int i;

	/* Numeric tunables from the one table in bg_vg_hns.c (names,
	 * defaults and clamps cannot drift apart). Archived like every fun
	 * cvar; cup default = the table default with vg_fun_hns 0. */
	for (i = 0; i < VG_HNS_NUM_SETTINGS; i++)
	{
		const vg_hns_setting_def_t *d = vg_HNS_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	vg_Fun_RegisterCvar(VG_HNS_CVAR_HIDER_WEAPON, VG_HNS_DEF_HIDER_WEAPON, CVAR_ARCHIVE);
	vg_Fun_RegisterCvar(VG_HNS_CVAR_SEEKER_WEAPON, VG_HNS_DEF_SEEKER_WEAPON, CVAR_ARCHIVE);
	vg_Fun_RegisterCvar(VG_HNS_CVAR_TAUNT_SOUND, VG_HNS_DEF_TAUNT_SOUND, CVAR_ARCHIVE);

	trap_Cvar_Register(&vg_hns_botstate, "vg_hns_botstate", "", CVAR_TEMP);
	/* A fresh server process after a kill mid-mode: take the saved
	 * Omni-bot values back from the state file (g_vg_botstate.c). */
	vg_BotState_Recover("hns", "vg_hns_botstate", vg_hns_botstate.string);
}

void vg_FunHns_Init(void)
{
	/* qagame may stay loaded over a map change: start every map clean.
	 * The round wins are per map (they decide this map's winner). */
	Com_Memset(&s_hns, 0, sizeof(s_hns));
	vg_HNS_Reset(&s_hns.r);
}

/** 1 Axis, 2 Allies, 0 otherwise. */
static int vg_HNS_Team(const gentity_t *e)
{
	if (!e->inuse || !e->client || e->client->pers.connected != CON_CONNECTED)
	{
		return 0;
	}
	if (e->client->sess.sessionTeam == TEAM_AXIS)
	{
		return 1;
	}
	if (e->client->sess.sessionTeam == TEAM_ALLIES)
	{
		return 2;
	}
	return 0;
}

static int vg_HNS_IsBot(const gentity_t *e)
{
	return (e->r.svFlags & SVF_BOT) ? 1 : 0;
}

static int vg_HNS_Alive(const gentity_t *e)
{
	return e->client && e->health > 0 && !(e->client->ps.pm_flags & PMF_LIMBO) && e->client->ps.pm_type != PM_DEAD;
}

static int vg_HNS_InRoundPhase(void)
{
	return s_hns.r.phase == VG_HNS_PH_HIDE || s_hns.r.phase == VG_HNS_PH_SEEK;
}

/** Role in the current round (spawn rule: any team player in WAIT/PREP). */
static int vg_HNS_Role(const gentity_t *e)
{
	int t = vg_HNS_Team(e);

	if (!t || s_hns.r.phase == VG_HNS_PH_OFF)
	{
		return VG_HNS_ROLE_NONE;
	}
	if (s_hns.r.phase == VG_HNS_PH_HIDE || s_hns.r.phase == VG_HNS_PH_SEEK || s_hns.r.phase == VG_HNS_PH_END)
	{
		return t == s_hns.r.seekTeam ? VG_HNS_ROLE_SEEKER : VG_HNS_ROLE_HIDER;
	}
	return VG_HNS_ROLE_HIDER;
}

/** Is Hide 'n Seek supposed to run rounds now? */
static int vg_HNS_Active(void)
{
	return vg_Fun_IsActive() && vg_HNS_Get(VG_HNS_ON)
	       && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       /* Last Man Standing has rounds of its own that end when a team
	        * is dead; two round systems on one map cannot both win. */
	       && g_gametype.integer != GT_WOLF_LMS;
}

static const char *vg_HNS_TeamWord(int team)
{
	return team == 1 ? "axis" : (team == 2 ? "allies" : "none");
}

static const char *vg_HNS_WinWord(int w)
{
	return w == VG_HNS_WIN_HIDERS ? "hiders" : (w == VG_HNS_WIN_SEEKERS ? "seekers" : "none");
}

static const char *vg_HNS_ReasonWord(int r)
{
	switch (r)
	{
	case VG_HNS_R_TIME:     return "time";
	case VG_HNS_R_ALLFOUND: return "allfound";
	case VG_HNS_R_ABORT:    return "abort";
	case VG_HNS_R_MAPTIME:  return "maptime";
	default:                return "none";
	}
}

/** Seconds since the round's hide phase began. */
static int vg_HNS_RoundSecs(void)
{
	return s_hns.roundStart ? (level.time - s_hns.roundStart) / 1000 : 0;
}

/** Our own team move: SetTeam with force, flagged so player_die knows. */
static qboolean vg_HNS_Move(gentity_t *ent, int team)
{
	qboolean ok;

	s_hns.moving = 1;
	ok           = SetTeam(ent, team == 1 ? "r" : "b", qtrue, WP_NONE, WP_NONE, qfalse);
	s_hns.moving = 0;
	if (!ok)
	{
		/* G_teamJoinCheck refuses a locked or full team even with force:
		 * the player stays where he is and plays that role. */
		G_LogPrintf("VG_HnS: round=%d move client=%d team=%s refused\n", s_hns.r.round, (int)(ent - g_entities), vg_HNS_TeamWord(team));
	}
	return ok;
}

/** Fresh spawn for a team player at the start of a round. */
static void vg_HNS_Respawn(gentity_t *ent)
{
	if (vg_HNS_Alive(ent))
	{
		/* Alive: the stock respawn path, without the death. */
		ClientSpawn(ent, qfalse, qfalse, qtrue, qtrue);
	}
	else if (!(ent->client->ps.pm_flags & PMF_LIMBO))
	{
		/* Wounded: to limbo; the respawn hook spawns him next frame
		 * (the stock code delays an instant respawn by one frame). */
		limbo(ent, qfalse);
	}
}

static void vg_HNS_Xp(int slot, int xp, const char *why)
{
	if (xp <= 0 || slot < 0 || slot >= MAX_CLIENTS || !g_entities[slot].client)
	{
		return;
	}
	/* Battle sense for every Hide 'n Seek reward: it is about awareness,
	 * not a weapon, and a weapon skill would give seekers better guns. */
	G_AddSkillPoints(&g_entities[slot], SK_BATTLE_SENSE, (float)xp, why);
	s_hns.cl[slot].xp += xp;
}

/* ------------------------------------------------------------------ */
/* Team planning                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Plan the next round: who takes part and on which team.
 * @return 1 when the round can be played (enough players, >= 1 hider
 *         and >= 1 seeker)
 */
static int vg_HNS_Plan(int seekTeam, int *slots, int *teams, int *count)
{
	vg_hns_cand_t c[MAX_CLIENTS];
	int           i, n = 0, ok, h = 0, s = 0;
	int           bots = vg_HNS_Get(VG_HNS_BOTS);

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];
		int       t  = vg_HNS_Team(e);

		if (!t)
		{
			continue;
		}
		if (bots == 0 && vg_HNS_IsBot(e))
		{
			continue;   /* being kicked */
		}
		c[n].isBot       = vg_HNS_IsBot(e);
		/* Infected players count with the team they hid for (team mode
		 * then moves them back; pick mode picks anew anyway). */
		c[n].team        = s_hns.cl[i].homeTeam ? s_hns.cl[i].homeTeam : t;
		c[n].timesSeeker = s_hns.cl[i].timesSeeker;
		c[n].tiebreak    = rand();
		slots[n]         = i;
		n++;
	}
	ok     = vg_HNS_Assign(c, n, vg_HNS_Get(VG_HNS_SEEKERS), seekTeam, bots, teams, &h, &s);
	*count = n;
	return ok && n >= vg_HNS_Get(VG_HNS_MINPLAYERS);
}

/* ------------------------------------------------------------------ */
/* Events                                                             */
/* ------------------------------------------------------------------ */

static void vg_HNS_OnBegin(void)
{
	int i;

	/* Remember everybody's team for the way back (STOP). */
	for (i = 0; i < level.maxclients; i++)
	{
		s_hns.cl[i].preTeam = vg_HNS_Team(&g_entities[i]);
	}
	G_LogPrintf("VG_HnS: begin seekers=%d seekteam=%s swap=%d infect=%d bots=%d hide=%d seek=%d\n",
	            vg_HNS_Get(VG_HNS_SEEKERS), vg_HNS_TeamWord(vg_HNS_Get(VG_HNS_SEEKERTEAM)), vg_HNS_Get(VG_HNS_SWAP),
	            vg_HNS_Get(VG_HNS_INFECT), vg_HNS_Get(VG_HNS_BOTS), vg_HNS_Get(VG_HNS_HIDETIME), vg_HNS_Get(VG_HNS_SEEKTIME));
	trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Hide 'n Seek^7 is on: the first round starts soon")));
}

static void vg_HNS_ClearRoundState(void)
{
	int i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_hns_client_t *c = &s_hns.cl[i];

		c->inRound      = 0;
		c->found        = 0;
		c->pendingSince = 0;
		c->finds        = 0;
		c->surviveTicks = 0;
		c->infected     = 0;
		c->xp           = 0;
		c->foundAt      = 0;
	}
	s_hns.tauntDone = 0;
}

static void vg_HNS_OnStop(void)
{
	int i;

	G_LogPrintf("VG_HnS: stop rounds=%d axiswins=%d allieswins=%d\n", s_hns.r.round, s_hns.wins[1], s_hns.wins[2]);

	/* At the map's end (intermission) nothing is moved: the next map
	 * starts from the session teams anyway, and moving players during
	 * the intermission would only spam "joined the Axis" lines. */
	if (g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];
			int       t  = vg_HNS_Team(e);

			if (!t)
			{
				continue;
			}
			if (s_hns.cl[i].preTeam && s_hns.cl[i].preTeam != t)
			{
				vg_HNS_Move(e, s_hns.cl[i].preTeam);
			}
			else
			{
				/* Same team: a fresh spawn, so knife-only hiders get
				 * their class weapons back at once. Dead players wait
				 * for the stock reinforcement wave again. */
				if (vg_HNS_Alive(e))
				{
					ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
				}
			}
		}
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Hide 'n Seek^7 is over: normal game rules again")));
	}
	vg_HNS_ClearRoundState();
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		s_hns.cl[i].preTeam  = 0;
		s_hns.cl[i].homeTeam = 0;
	}
	s_hns.hiders      = 0;
	s_hns.seekers     = 0;
	s_hns.hidersTotal = 0;
}

static void vg_HNS_StartRound(void)
{
	int slots[MAX_CLIENTS], teams[MAX_CLIENTS];
	int i, n = 0, hideSecs = vg_HNS_Get(VG_HNS_HIDETIME);

	vg_HNS_ClearRoundState();
	s_hns.roundStart = level.time;
	s_hns.seekStart  = 0;

	if (!vg_HNS_Plan(s_hns.r.seekTeam, slots, teams, &n))
	{
		/* Someone left in the very frame the round started: the next
		 * frame's state step sees too few hiders/seekers and voids the
		 * round, which is logged like any other. */
		n = 0;
	}
	/* The way home was used by the plan (or the player is gone). */
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		s_hns.cl[i].homeTeam = 0;
	}
	/* First every team move (each move leaves the player in limbo),
	 * then the respawns, so nobody spawns twice. */
	for (i = 0; i < n; i++)
	{
		gentity_t *e = &g_entities[slots[i]];

		s_hns.cl[slots[i]].inRound = 1;
		if (teams[i] == s_hns.r.seekTeam)
		{
			s_hns.cl[slots[i]].timesSeeker++;
		}
		if (vg_HNS_Team(e) != teams[i])
		{
			vg_HNS_Move(e, teams[i]);
		}
	}
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		if (vg_HNS_Team(e))
		{
			s_hns.cl[i].deadSince = 0;
			s_hns.cl[i].lastTeam  = vg_HNS_Team(e);
			vg_HNS_Respawn(e);
		}
	}

	/* Counts right away for the log, the HUD and the hider total. */
	s_hns.hiders  = 0;
	s_hns.seekers = 0;
	for (i = 0; i < level.maxclients; i++)
	{
		int t = vg_HNS_Team(&g_entities[i]);

		if (t == s_hns.r.seekTeam)
		{
			s_hns.seekers++;
		}
		else if (t)
		{
			s_hns.cl[i].inRound = 1;
			s_hns.hiders++;
		}
	}
	s_hns.hidersTotal = s_hns.hiders;

	G_LogPrintf("VG_HnS: round=%d start seekteam=%s hiders=%d seekers=%d hide=%d seek=%d\n",
	            s_hns.r.round, vg_HNS_TeamWord(s_hns.r.seekTeam), s_hns.hiders, s_hns.seekers,
	            hideSecs, vg_HNS_Get(VG_HNS_SEEKTIME));

	/* Everybody learns his role (the HUD repeats it with the countdown). */
	for (i = 0; i < level.maxclients; i++)
	{
		int t = vg_HNS_Team(&g_entities[i]);

		if (!t)
		{
			continue;
		}
		if (t == s_hns.r.seekTeam)
		{
			trap_SendServerCommand(i, va("cp \"%s\" 1", vg_Tr("You ^1SEEK^7. Wait %d seconds, then find them all!", hideSecs)));
		}
		else
		{
			trap_SendServerCommand(i, va("cp \"%s\" 1", vg_Tr("You ^2HIDE^7. The seekers come in %d seconds!", hideSecs)));
		}
	}
	trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Hide 'n Seek:^7 round %d, %d seekers against %d hiders", s_hns.r.round, s_hns.seekers, s_hns.hiders)));
}

static void vg_HNS_SeekStart(void)
{
	int i;

	s_hns.seekStart = level.time;
	s_hns.tauntDone = 0;
	G_LogPrintf("VG_HnS: round=%d seek hiders=%d seekers=%d\n", s_hns.r.round, s_hns.hiders, s_hns.seekers);
	for (i = 0; i < level.maxclients; i++)
	{
		int t = vg_HNS_Team(&g_entities[i]);

		if (!t)
		{
			continue;
		}
		trap_SendServerCommand(i, va("cp \"%s\" 1", t == s_hns.r.seekTeam
		                                ? vg_Tr("^1GO!^7 Find the hiders!")
		                                : vg_Tr("^1The seekers are coming!")));
	}
}

static void vg_HNS_SetMapWinner(void)
{
	char cs[MAX_STRING_CHARS];
	int  w = vg_HNS_MapWinner(s_hns.wins[1], s_hns.wins[2]);

	/* A tie keeps the map's own winner: "w" -1 would make ETLegacy's
	 * ScoreIsTied() block the timelimit exit forever. */
	if (w < 0)
	{
		return;
	}
	trap_GetConfigstring(CS_MULTI_MAPWINNER, cs, sizeof(cs));
	Info_SetValueForKey(cs, "w", va("%d", w));
	trap_SetConfigstring(CS_MULTI_MAPWINNER, cs);
}

static void vg_HNS_OnRoundEnd(void)
{
	int  i, survivors = 0, best = -1, secs;
	int  hideTeam = vg_HNS_OtherTeam(s_hns.r.seekTeam);
	char names[160];

	names[0] = '\0';
	secs     = vg_HNS_RoundSecs();

	/* Round rewards. */
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t       *e = &g_entities[i];
		vg_hns_client_t *c = &s_hns.cl[i];
		int             t  = vg_HNS_Team(e);

		if (!t)
		{
			continue;
		}
		if (t == hideTeam && c->inRound && !c->found && !c->pendingSince && vg_HNS_Alive(e))
		{
			survivors++;
			if (s_hns.r.winner == VG_HNS_WIN_HIDERS)
			{
				/* VG_N_: the XP popup reason is translated by the client
				 * (cg_popupmessages.c CG_PMXPReason, fix after v0.19.0). */
				vg_HNS_Xp(i, vg_HNS_Get(VG_HNS_XP_ROUND), VG_N_("hide and seek survived"));
				if (strlen(names) < 100)
				{
					if (names[0])
					{
						Q_strcat(names, sizeof(names), "^7, ");
					}
					Q_strcat(names, sizeof(names), e->client->pers.netname);
				}
			}
		}
		if (t == s_hns.r.seekTeam && s_hns.r.winner == VG_HNS_WIN_SEEKERS)
		{
			/* VG_N_: the XP popup reason is translated by the client
			 * (cg_popupmessages.c CG_PMXPReason, fix after v0.19.0). */
			vg_HNS_Xp(i, vg_HNS_Get(VG_HNS_XP_SEEKWIN), VG_N_("hide and seek all found"));
		}
		if (c->finds > 0 && (best < 0 || c->finds > s_hns.cl[best].finds))
		{
			best = i;
		}
	}

	if (s_hns.r.winner == VG_HNS_WIN_HIDERS)
	{
		s_hns.wins[hideTeam]++;
	}
	else if (s_hns.r.winner == VG_HNS_WIN_SEEKERS)
	{
		s_hns.wins[s_hns.r.seekTeam]++;
	}
	vg_HNS_SetMapWinner();
	s_hns.hiders = survivors;
	/* Only rounds with a result count for the map totals (an aborted
	 * round's survivors did not survive anything). */
	if (s_hns.r.winner == VG_HNS_WIN_HIDERS || s_hns.r.winner == VG_HNS_WIN_SEEKERS)
	{
		s_hns.totalSurvived += survivors;
	}

	G_LogPrintf("VG_HnS: round=%d end winner=%s reason=%s hiders=%d survivors=%d duration=%d axiswins=%d allieswins=%d\n",
	            s_hns.r.round, vg_HNS_WinWord(s_hns.r.winner), vg_HNS_ReasonWord(s_hns.r.reason),
	            s_hns.hidersTotal, survivors, secs, s_hns.wins[1], s_hns.wins[2]);
	/* One score line per participant: the stats shipper sums these per
	 * player (slot -> guid via the VG_Player lines). */
	for (i = 0; i < level.maxclients; i++)
	{
		vg_hns_client_t *c = &s_hns.cl[i];
		int             t  = vg_HNS_Team(&g_entities[i]);

		if (!t || (!c->inRound && !c->infected && t != s_hns.r.seekTeam))
		{
			continue;
		}
		G_LogPrintf("VG_HnS: round=%d score client=%d role=%s found=%d infected=%d finds=%d alive=%d xp=%d\n",
		            s_hns.r.round, i, t == s_hns.r.seekTeam ? "seeker" : "hider", c->found, c->infected,
		            c->finds, c->found ? c->foundAt : secs, c->xp);
	}

	/* Announcement (the big banner comes from the configstring). */
	if (s_hns.r.winner == VG_HNS_WIN_HIDERS)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Hide 'n Seek:^7 round %d goes to the ^2hiders^7, %d of %d survived", s_hns.r.round, survivors, s_hns.hidersTotal)));
		if (names[0])
		{
			trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Hide 'n Seek:^7 survivors: %s", names)));
		}
	}
	else if (s_hns.r.winner == VG_HNS_WIN_SEEKERS)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Hide 'n Seek:^7 round %d goes to the ^1seekers^7, all %d hiders found in %d:%02d", s_hns.r.round, s_hns.hidersTotal, secs / 60, secs % 60)));
	}
	else
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Hide 'n Seek:^7 round %d was cancelled", s_hns.r.round)));
	}
	if (best >= 0)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Hide 'n Seek:^7 best seeker %s^7 with %d found", g_entities[best].client->pers.netname, s_hns.cl[best].finds)));
	}
}

/* ------------------------------------------------------------------ */
/* Found, left, revived                                               */
/* ------------------------------------------------------------------ */

static void vg_HNS_CommitFound(int slot)
{
	gentity_t       *e      = &g_entities[slot];
	vg_hns_client_t *c      = &s_hns.cl[slot];
	int             killer  = c->pendingKiller;
	int             infect  = vg_HNS_Get(VG_HNS_INFECT);
	int             credit  = 0;

	c->found        = 1;
	c->pendingSince = 0;
	c->foundAt      = vg_HNS_RoundSecs();
	s_hns.totalFound++;

	if (killer >= 0 && killer < MAX_CLIENTS && killer != slot && vg_HNS_Team(&g_entities[killer]) == s_hns.r.seekTeam)
	{
		credit = 1;
		s_hns.cl[killer].finds++;
		/* VG_N_: the XP popup reason is translated by the client
		 * (cg_popupmessages.c CG_PMXPReason, fix after v0.19.0). */
		vg_HNS_Xp(killer, vg_HNS_Get(VG_HNS_XP_FIND), VG_N_("hide and seek find"));
	}
	G_LogPrintf("VG_HnS: round=%d found hider=%d seeker=%d mod=%d t=%d infect=%d\n",
	            s_hns.r.round, slot, credit ? killer : -1, c->pendingMod, c->foundAt, infect);

	if (credit)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Hide 'n Seek:^7 %s^7 was found by %s", e->client->pers.netname, g_entities[killer].client->pers.netname)));
	}
	else
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Hide 'n Seek:^7 %s^7 is out", e->client->pers.netname)));
	}

	if (infect)
	{
		/* Infection: the found hider joins the hunt. SetTeam leaves him
		 * in limbo; the respawn hook brings him back as a seeker after
		 * vg_fun_hns_seeker_respawn ms. */
		int home = vg_HNS_Team(e);

		if (vg_HNS_Move(e, s_hns.r.seekTeam))
		{
			c->homeTeam  = home;
			c->infected  = 1;
			c->deadSince = level.time;
		}
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("You were found. Now you ^1SEEK^7!")));
	}
	else
	{
		/* Spectate variant: out until the round ends (respawn blocked). */
		if (!(e->client->ps.pm_flags & PMF_LIMBO))
		{
			limbo(e, qtrue);
		}
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("You were found. Wait for the next round.")));
	}
}

/**
 * @brief Per frame during HIDE / SEEK: late hiders, leavers, revives,
 *        found commits, then the counts for the state machine.
 */
static void vg_HNS_TrackPlayers(void)
{
	int i, delay = vg_HNS_Get(VG_HNS_FOUND_DELAY);
	int hideTeam = vg_HNS_OtherTeam(s_hns.r.seekTeam);

	s_hns.hiders  = 0;
	s_hns.seekers = 0;
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t       *e = &g_entities[i];
		vg_hns_client_t *c = &s_hns.cl[i];
		int             t  = vg_HNS_Team(e);

		/* A hider who left the hiding team without being found (to
		 * spectator, disconnect is handled in ClientDisconnect). */
		if (c->inRound && !c->found && c->lastTeam == hideTeam && t != hideTeam && !s_hns.moving)
		{
			G_LogPrintf("VG_HnS: round=%d left client=%d\n", s_hns.r.round, i);
			c->inRound      = 0;
			c->pendingSince = 0;
		}
		c->lastTeam = t;

		if (t == hideTeam && !c->found)
		{
			/* Late joiner during the hide phase: he can still hide. */
			if (s_hns.r.phase == VG_HNS_PH_HIDE && !c->inRound)
			{
				c->inRound = 1;
				s_hns.hidersTotal++;
			}
			if (c->pendingSince)
			{
				if (vg_HNS_Alive(e))
				{
					/* A medic (vg_fun_hns_hider_tools 1) got him back up
					 * before the found delay ran out: still hiding. */
					G_LogPrintf("VG_HnS: round=%d revived client=%d\n", s_hns.r.round, i);
					c->pendingSince = 0;
				}
				else if (level.time - c->pendingSince >= delay || (e->client->ps.pm_flags & PMF_LIMBO))
				{
					vg_HNS_CommitFound(i);
					t = vg_HNS_Team(e);   /* infection moved him */
					c->lastTeam = t;
				}
			}
		}

		if (t == s_hns.r.seekTeam)
		{
			s_hns.seekers++;
		}
		else if (t == hideTeam && c->inRound && !c->found)
		{
			s_hns.hiders++;
		}
	}

	/* Players can still change sides after the count at the round start (seen
	 * live: 1 hider counted, 3 when the seekers were released), and the HUD
	 * then said "3 of 1 hiders left". The total is never below the hiders. */
	if (s_hns.hidersTotal < s_hns.hiders)
	{
		s_hns.hidersTotal = s_hns.hiders;
	}
}

/* ------------------------------------------------------------------ */
/* Seek phase timers: survive XP, taunts                              */
/* ------------------------------------------------------------------ */

static void vg_HNS_SeekTimers(void)
{
	int i, ticks, taunt = vg_HNS_Get(VG_HNS_TAUNT);
	int interval = vg_HNS_Get(VG_HNS_SURVIVE_INTERVAL) * 1000;
	int hideTeam = vg_HNS_OtherTeam(s_hns.r.seekTeam);

	if (!s_hns.seekStart)
	{
		return;
	}
	/* Survive XP: one tick per interval of seeking survived. */
	ticks = vg_HNS_Ticks(s_hns.seekStart, level.time, interval, interval);
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t       *e = &g_entities[i];
		vg_hns_client_t *c = &s_hns.cl[i];

		if (vg_HNS_Team(e) != hideTeam || !c->inRound || c->found || c->pendingSince || !vg_HNS_Alive(e))
		{
			continue;
		}
		while (c->surviveTicks < ticks)
		{
			c->surviveTicks++;
			/* VG_N_: the XP popup reason is translated by the client
			 * (cg_popupmessages.c CG_PMXPReason, fix after v0.19.0). */
			vg_HNS_Xp(i, vg_HNS_Get(VG_HNS_XP_SURVIVE), VG_N_("hide and seek survive"));
		}
	}

	/* Taunts (anti-camping). */
	if (!taunt)
	{
		return;
	}
	ticks = vg_HNS_Ticks(s_hns.seekStart, level.time, vg_HNS_Get(VG_HNS_TAUNT_START) * 1000, vg_HNS_Get(VG_HNS_TAUNT_INTERVAL) * 1000);
	if (ticks <= s_hns.tauntDone)
	{
		return;
	}
	s_hns.tauntDone = ticks;
	{
		char ping[MAX_STRING_CHARS];
		char snd[MAX_QPATH];
		int  n = 0, soundIndex = 0;

		ping[0] = '\0';
		if (taunt & 1)
		{
			/* The operator's choice of sound (not a map setting); the
			 * stock rooster when empty. Only .wav/.ogg paths under
			 * sound/: anything else would only print a warning on every
			 * client. */
			vg_Fun_GetString(VG_HNS_CVAR_TAUNT_SOUND, VG_HNS_DEF_TAUNT_SOUND, snd, sizeof(snd));
			if (Q_strncmp(snd, "sound/", 6) || (!strstr(snd, ".wav") && !strstr(snd, ".ogg")))
			{
				Q_strncpyz(snd, VG_HNS_DEF_TAUNT_SOUND, sizeof(snd));
			}
			soundIndex = G_SoundIndex(snd);
		}
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t       *e = &g_entities[i];
			vg_hns_client_t *c = &s_hns.cl[i];

			if (vg_HNS_Team(e) != hideTeam || !c->inRound || c->found || !vg_HNS_Alive(e))
			{
				continue;
			}
			n++;
			if (taunt & 1)
			{
				/* A broadcast temp entity at the hider: every client
				 * hears it, positioned and attenuated by distance, so the
				 * seekers get a direction, not a map marker. */
				gentity_t *te = G_TempEntity(e->r.currentOrigin, EV_GENERAL_SOUND);

				te->s.eventParm = soundIndex;
				te->r.svFlags  |= SVF_BROADCAST;
				trap_SendServerCommand(i, va("cpm \"%s\n\"", vg_Tr("^3Taunt:^7 the seekers heard you")));
			}
			if ((taunt & 2) && strlen(ping) < sizeof(ping) - 40)
			{
				Q_strcat(ping, sizeof(ping), va(" %d %d %d", (int)e->r.currentOrigin[0], (int)e->r.currentOrigin[1], (int)e->r.currentOrigin[2] + 32));
			}
		}
		if ((taunt & 2) && n)
		{
			/* Radar ping: "vghp <ms> <x y z>..." to every seeker; cgame
			 * (cg_vg_hns.c) draws a marker at each point for <ms>. */
			for (i = 0; i < level.maxclients; i++)
			{
				if (vg_HNS_Team(&g_entities[i]) == s_hns.r.seekTeam)
				{
					trap_SendServerCommand(i, va("vghp %d%s", vg_HNS_Get(VG_HNS_PING_TIME), ping));
				}
			}
		}
		if (n)
		{
			G_LogPrintf("VG_HnS: round=%d taunt hiders=%d mode=%d\n", s_hns.r.round, n, taunt);
		}
	}
}

/* ------------------------------------------------------------------ */
/* Bots                                                               */
/* ------------------------------------------------------------------ */

/*
 * Omni-bot does not know Hide 'n Seek: a bot cannot decide to hide (it
 * runs its map goals) and would neither stay frozen voluntarily nor
 * avoid a seeker. As a seeker it does exactly the right thing, attack
 * every enemy it sees. So:
 *   vg_fun_hns_bots 0  kick every bot while Hide 'n Seek is on
 *                      (minbots/maxbots off so Omni-bot does not refill)
 *   vg_fun_hns_bots 1  bots always seek (default)
 *   vg_fun_hns_bots 2  bots play both roles (tests, bot-only servers)
 * In every mode Omni-bot's own team balancing is switched off while the
 * mode runs: pick mode makes the teams uneven on purpose, and the bots'
 * balancing "team" commands would only be refused (vg_FunHns_TeamCommand)
 * over and over. Everything is restored from vg_hns_botstate when the
 * mode ends (or its bots setting changes). The console lines are fixed
 * words and integers we read from Omni-bot ourselves; no player text.
 */
static void vg_HNS_ManageBots(void)
{
	int        want, engaged = -1, mn = -2, mx = -2, bal = -2, i, anyBot = 0;
	int        restored = 0;
	const char *from    = "";
	char       buf[64];

	if (level.time < s_hns.nextBotCheck)
	{
		return;
	}
	s_hns.nextBotCheck = level.time + VG_HNS_BOTS_MS;

	want = (vg_Fun_IsActive() && vg_HNS_Get(VG_HNS_ON) && g_gametype.integer != GT_WOLF_LMS) ? vg_HNS_Get(VG_HNS_BOTS) : -1;

	trap_Cvar_Update(&vg_hns_botstate);
	Q_strncpyz(buf, vg_hns_botstate.string, sizeof(buf));
	if (buf[0] && sscanf(buf, "%d %d %d %d", &engaged, &mn, &mx, &bal) != 4)
	{
		engaged = -1;
		vg_HNS_SetBotState("");
	}

	if (engaged >= 0 && engaged != want)
	{
		/* Restore what Omni-bot had before (unknown values stay as
		 * they are; the log says so). */
		/* maxbots BEFORE minbots (v0.22.0): Omni-bot refuses a minbots
		 * above the current maxbots, and while the bots are kicked
		 * maxbots is -1 - minbots first stayed at -1 for good (seen on
		 * the release rig after Trickjump: no bots came back). */
		if (mx >= -1)
		{
			trap_SendConsoleCommand(EXEC_APPEND, va("bot maxbots %d\n", mx));
		}
		if (mn >= -1)
		{
			trap_SendConsoleCommand(EXEC_APPEND, va("bot minbots %d\n", mn));
		}
		if (bal >= 0)
		{
			trap_SendConsoleCommand(EXEC_APPEND, va("bot balanceteams %d\n", bal));
		}
		/* v0.22.0: a mode that starts in the same moment (a direct
		 * "!mode oitc") must save these values, not the ones Omni-bot
		 * still reports until the commands run (g_vg_botstate.c). */
		vg_BotState_NoteRestore(mn, mx, bal);
		G_LogPrintf("VG_HnS: bots restore minbots=%d maxbots=%d balance=%d%s%s\n", mn, mx, bal,
		            (mn < -1 || mx < -1) ? " (unknown values left as they are)" : "",
		            bal == VG_BOTSTATE_BAL_HANDED ? " (balance handed over to the next mode)" : "");
		vg_HNS_SetBotState("");
		engaged  = -1;
		restored = 1;   /* mn / mx / bal hold what was just restored */
	}

	if (want >= 0 && engaged < 0)
	{
		int r, taken;

		if (restored)
		{
			/* v0.22.0: the bots setting changed (vg_fun_hns_bots) and
			 * the restore above is only queued - Omni-bot would still
			 * report the values Hide 'n Seek set (balance 0, with bots
			 * 0 also minbots / maxbots -1), and saving those would lose
			 * the operator's values for good. Keep the restored ones. */
			r = 1;
		}
		else
		{
			r = vg_AdminBot_ReadCounts(&mn, &mx, &bal);
		}
		if (r < 0)
		{
			return;   /* Omni-bot not running: nothing to manage */
		}
		if (r == 0)
		{
			mn  = -2;
			mx  = -2;
			bal = -2;
		}
		/* v0.22.0: a direct switch from another mode that manages
		 * Omni-bot (Duel, Zombie, One in the Chamber, Trickjump): it
		 * still holds the operator's values while Omni-bot reports the
		 * ones it set - take them over (g_vg_botstate.c hand-over
		 * note). After the restore above this finds our own queued
		 * values again, which is what we want. */
		taken = vg_BotState_TakeOverCounts("vg_hns_botstate", want == 0, &mn, &mx, &bal, &from);
		vg_HNS_SetBotState(va("%d %d %d %d", want, mn, mx, bal));
		trap_SendConsoleCommand(EXEC_APPEND, "bot balanceteams 0\n");
		if (want == 0)
		{
			/* The stock vote menu's "kick all bots" sequence: without
			 * minbots/maxbots off Omni-bot refills within seconds. */
			trap_SendConsoleCommand(EXEC_APPEND, "bot minbots -1\nbot maxbots -1\nbot kickall\n");
		}
		G_LogPrintf("VG_HnS: bots mode=%d saved minbots=%d maxbots=%d balance=%d%s%s\n", want, mn, mx, bal,
		            taken ? (from[0] ? " (taken over from " : " (restored by the previous mode a moment ago") : "",
		            taken ? (from[0] ? va("%s)", from) : ")") : "");
		s_hns.nextRekick = level.time + VG_HNS_REKICK_MS;
		return;
	}

	if (want >= 0 && engaged == want)
	{
		static int lastLevel = -1;

		/* Managed since an earlier map: Omni-bot has read its file again
		 * and forgotten our settings (vg_BotState_NewLevel). */
		if (vg_BotState_NewLevel(&lastLevel))
		{
			trap_SendConsoleCommand(EXEC_APPEND, "bot balanceteams 0\n");
			if (want == 0)
			{
				trap_SendConsoleCommand(EXEC_APPEND, "bot minbots -1\nbot maxbots -1\nbot kickall\n");
				s_hns.nextRekick = level.time + VG_HNS_REKICK_MS;
			}
			return;
		}
	}

	if (want == 0 && engaged == 0 && level.time >= s_hns.nextRekick)
	{
		/* An admin's "!bot add" (or an old omni-bot.cfg) brought a bot
		 * back: out again. */
		for (i = 0; i < level.maxclients; i++)
		{
			if (g_entities[i].inuse && g_entities[i].client && vg_HNS_IsBot(&g_entities[i]))
			{
				anyBot = 1;
				break;
			}
		}
		if (anyBot)
		{
			trap_SendConsoleCommand(EXEC_APPEND, "bot kickall\n");
			s_hns.nextRekick = level.time + VG_HNS_REKICK_MS;
		}
	}
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

static void vg_HNS_UpdateSnapshotFlags(void)
{
	int i;
	int hide = vg_HNS_SeekersBlind(s_hns.r.phase, vg_HNS_Get(VG_HNS_BLIND));

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t       *e    = &g_entities[i];
		vg_hns_client_t *c    = &s_hns.cl[i];
		int             t     = vg_HNS_Team(e);
		int             want  = hide && t && t != s_hns.r.seekTeam;

		if (want && !c->snapHidden)
		{
			e->r.snapshotCallback = qtrue;
			c->snapHidden         = 1;
		}
		else if (!want && c->snapHidden)
		{
			if (e->inuse)
			{
				e->r.snapshotCallback = qfalse;
			}
			c->snapHidden = 0;
		}
	}
}

static void vg_HNS_BuildCS(void)
{
	vg_hns_cs_t cs;

	if (s_hns.r.phase == VG_HNS_PH_OFF)
	{
		s_hns.cs[0] = '\0';
		return;
	}
	Com_Memset(&cs, 0, sizeof(cs));
	cs.phase       = s_hns.r.phase;
	cs.round       = s_hns.r.round;
	cs.phaseEnd    = s_hns.r.phaseEnd > 0 ? s_hns.r.phaseEnd : 0;
	cs.seekTeam    = s_hns.r.seekTeam;
	cs.hiders      = s_hns.hiders < 0 ? 0 : (s_hns.hiders > 64 ? 64 : s_hns.hiders);
	cs.hidersTotal = s_hns.hidersTotal < 0 ? 0 : (s_hns.hidersTotal > 64 ? 64 : s_hns.hidersTotal);
	cs.winner      = s_hns.r.winner;
	cs.reason      = s_hns.r.reason;
	cs.blind       = vg_HNS_Get(VG_HNS_BLIND);
	cs.infect      = vg_HNS_Get(VG_HNS_INFECT);
	cs.hidecam     = vg_HNS_Get(VG_HNS_HIDECAM);
	vg_HNS_PackCS(s_hns.cs, sizeof(s_hns.cs), &cs);
}

void vg_FunHns_Frame(void)
{
	vg_hns_in_t in;
	int         ev;

	vg_HNS_ManageBots();

	/* Fast path: mode off and nothing running. No cam can be on here:
	 * the frame that left the round phases ended them (below). */
	if (s_hns.r.phase == VG_HNS_PH_OFF && (!vg_Fun_IsActive() || !vg_HNS_Get(VG_HNS_ON)))
	{
		s_hns.cs[0] = '\0';
		return;
	}

	Com_Memset(&in, 0, sizeof(in));
	in.now          = level.time;
	in.active       = vg_HNS_Active();
	in.hideMs       = vg_HNS_Get(VG_HNS_HIDETIME) * 1000;
	in.seekMs       = vg_HNS_Get(VG_HNS_SEEKTIME) * 1000;
	in.endMs        = vg_HNS_Get(VG_HNS_ENDTIME) * 1000;
	in.maxRounds    = vg_HNS_Get(VG_HNS_MAXROUNDS);
	in.baseSeekTeam = vg_HNS_Get(VG_HNS_SEEKERTEAM);
	in.swap         = vg_HNS_Get(VG_HNS_SWAP);

	if (vg_HNS_InRoundPhase())
	{
		vg_HNS_TrackPlayers();
		in.hiders  = s_hns.hiders;
		in.seekers = s_hns.seekers;
	}
	else if (in.active)
	{
		int slots[MAX_CLIENTS], teams[MAX_CLIENTS], n;

		in.canStart = vg_HNS_Plan(vg_HNS_SeekTeamForRound(in.baseSeekTeam, in.swap, s_hns.r.round + 1), slots, teams, &n);
	}

	ev = vg_HNS_Step(&s_hns.r, &in);

	if (ev & VG_HNS_EV_BEGIN)
	{
		vg_HNS_OnBegin();
	}
	if (ev & VG_HNS_EV_ROUND_END)
	{
		vg_HNS_OnRoundEnd();
	}
	if (ev & VG_HNS_EV_STOP)
	{
		vg_HNS_OnStop();
	}
	if (ev & VG_HNS_EV_MAPEND)
	{
		G_LogPrintf("VG_HnS: maxrounds=%d reached, map ends\n", in.maxRounds);
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Hide 'n Seek:^7 all %d rounds played", in.maxRounds)));
		G_LogExit("Hide 'n Seek round limit reached.");
	}
	if (ev & VG_HNS_EV_WAIT)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Hide 'n Seek:^7 waiting for players (at least %d, one hider and one seeker)", vg_HNS_Get(VG_HNS_MINPLAYERS))));
	}
	if (ev & VG_HNS_EV_ROUND_START)
	{
		vg_HNS_StartRound();
	}
	if (ev & VG_HNS_EV_SEEK_START)
	{
		vg_HNS_SeekStart();
	}
	if (s_hns.r.phase == VG_HNS_PH_SEEK)
	{
		vg_HNS_SeekTimers();
	}
	/* v0.17.1: after the phase step, so a cam ends in the very frame its
	 * phase (or the round, or the mode) ends. */
	vg_HNS_CamFrame();
	vg_HNS_UpdateSnapshotFlags();
	vg_HNS_BuildCS();
}

/* ------------------------------------------------------------------ */
/* Hider cam (v0.17.1)                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Switch a running hider cam off: start the cooldown (mode 2),
 *        tell the client ("vghc 0 <readyAt>", cgame returns to first
 *        person at once) and log why. No-op when the cam is not on.
 * @param why  one log word: key, move, time, phase, role, dead, state
 */
static void vg_HNS_CamEnd(int slot, const char *why)
{
	vg_hns_client_t *c = &s_hns.cl[slot];

	if (!c->camOn)
	{
		return;
	}
	c->camOn      = 0;
	c->camUntil   = 0;
	c->camReadyAt = vg_HNS_CamReadyAt(vg_HNS_Get(VG_HNS_HIDECAM), level.time, vg_HNS_Get(VG_HNS_HIDECAM_COOLDOWN) * 1000);
	if (g_entities[slot].client && g_entities[slot].client->pers.connected == CON_CONNECTED)
	{
		trap_SendServerCommand(slot, va("vghc 0 %d", c->camReadyAt));
		/* Running out of time is the one end the player did not cause
		 * himself: say when the next look is possible. */
		if (!Q_stricmp(why, "time") && c->camReadyAt > level.time)
		{
			trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^7Hider cam: time is up, next look in %d s.", (c->camReadyAt - level.time + 999) / 1000)));
		}
	}
	G_LogPrintf("VG_HnS: round=%d hidecam client=%d off reason=%s\n", s_hns.r.round, slot, why);
}

/**
 * @brief Body conditions for the cam on top of the rules (bg_vg_hns.c):
 *        alive, normal movement, standing on the ground, not playing
 *        dead, not on a mounted gun or a ladder, no match pause. The
 *        cam freezes the body where it is: in the air that would leave
 *        the hider hanging, on a gun or ladder it would fight the stock
 *        view lock.
 * @return NULL when fine, else the log word
 */
static const char *vg_HNS_CamBodyProblem(const gentity_t *ent)
{
	const gclient_t *cl = ent->client;

	if (!vg_HNS_Alive(ent))
	{
		return "dead";
	}
	if (level.match_pause != PAUSE_NONE || cl->freezed)
	{
		return "state";
	}
	if ((cl->ps.eFlags & (EF_VG_PLAYDEAD | EF_MG42_ACTIVE | EF_AAGUN_ACTIVE | EF_MOUNTEDTANK))
	    || (cl->ps.pm_flags & PMF_LADDER) || cl->noclip)
	{
		return "state";
	}
	/* In the air (jumping, falling): PM_FREEZE would leave the body
	 * hanging there. Once frozen, ground state is not re-traced, so a
	 * running cam keeps this as it was when it started. */
	if (cl->ps.groundEntityNum == ENTITYNUM_NONE)
	{
		return "state";
	}
	return NULL;
}

/** The refusal text for a VG_HNS_CAMR_* answer (vg_Tr segments). */
static const char *vg_HNS_CamRefusal(int why, int setting, int slot)
{
	switch (why)
	{
	case VG_HNS_CAMR_DISABLED:
		return vg_Tr("^7The hider cam is off on this server.");
	case VG_HNS_CAMR_ROLE:
		return vg_Tr("^7The hider cam is for hiders only.");
	case VG_HNS_CAMR_PHASE:
		if (setting == VG_HNS_CAM_HIDE)
		{
			return vg_Tr("^7The hider cam works only while the seekers are blind (hide phase).");
		}
		return vg_Tr("^7The hider cam works only during a round.");
	case VG_HNS_CAMR_COOLDOWN:
		return vg_Tr("^7Hider cam ready again in %d s.", (s_hns.cl[slot].camReadyAt - level.time + 999) / 1000);
	default:
		return vg_Tr("^7You can not use the hider cam right now.");
	}
}

/**
 * @brief Client command vg_hidecam (cgame forwards the key, F5 by
 *        default): toggle the cam. Every request is checked here; the
 *        client never switches the camera on by itself.
 */
void vg_FunHns_HidecamCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	int             slot, setting, why, role;
	vg_hns_client_t *c;

	(void)dwCommand;
	(void)value;
	if (!ent || !ent->client)
	{
		return;
	}
	slot = (int)(ent - g_entities);
	c    = &s_hns.cl[slot];
	if (c->camOn)
	{
		vg_HNS_CamEnd(slot, "key");
		return;
	}
	/* Not a Hide 'n Seek server / no round machine running: one line
	 * that names the feature, like the other fun commands do. */
	if (!vg_Fun_IsActive() || !vg_HNS_Get(VG_HNS_ON) || s_hns.r.phase == VG_HNS_PH_OFF)
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("The hider cam is part of Hide 'n Seek (fun mode: vg_fun 1 + vg_fun_hns 1).")));
		return;
	}
	setting = vg_HNS_Get(VG_HNS_HIDECAM);
	role    = vg_HNS_Role(ent);
	why     = vg_HNS_CamRule(setting, s_hns.r.phase, role, level.time, c->camReadyAt);
	if (why == VG_HNS_CAMR_OK && vg_HNS_CamBodyProblem(ent))
	{
		trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_Tr("^7Stand still on the ground to use the hider cam.")));
		return;
	}
	if (why != VG_HNS_CAMR_OK)
	{
		trap_SendServerCommand(slot, va("cpm \"%s\n\"", vg_HNS_CamRefusal(why, setting, slot)));
		/* Only refusals of a seeker are worth a log line: they are the
		 * ones a server admin may want to see (somebody trying). */
		if (why == VG_HNS_CAMR_ROLE)
		{
			G_LogPrintf("VG_HnS: round=%d hidecam client=%d denied reason=role\n", s_hns.r.round, slot);
		}
		return;
	}
	c->camOn    = 1;
	c->camUntil = vg_HNS_CamUntil(setting, level.time, vg_HNS_Get(VG_HNS_HIDECAM_TIME) * 1000);
	/* Stand still from this very moment, also between this command and
	 * the next usercmd (velocity of a just-ended run). */
	VectorClear(ent->client->ps.velocity);
	trap_SendServerCommand(slot, va("vghc 1 %d", c->camUntil));
	G_LogPrintf("VG_HnS: round=%d hidecam client=%d on mode=%d until=%d\n", s_hns.r.round, slot, setting, c->camUntil);
}

/**
 * @brief Per usercmd of a player with the cam on (from PreMove): end it
 *        when a rule or the body state no longer allows it or the
 *        player moves / fires; otherwise freeze the body.
 */
static void vg_HNS_CamThink(gentity_t *ent, usercmd_t *ucmd)
{
	int             slot = (int)(ent - g_entities);
	vg_hns_client_t *c   = &s_hns.cl[slot];
	gclient_t       *cl  = ent->client;
	const char      *bad;
	int             i;

	if (!c->camOn)
	{
		return;
	}
	if (!vg_HNS_CamKeep(vg_HNS_Get(VG_HNS_HIDECAM), s_hns.r.phase, vg_HNS_Role(ent), level.time, c->camUntil))
	{
		vg_HNS_CamEnd(slot, c->camUntil && level.time >= c->camUntil ? "time" : "phase");
		return;
	}
	bad = vg_HNS_CamBodyProblem(ent);
	if (bad)
	{
		vg_HNS_CamEnd(slot, bad);
		return;
	}
	if (vg_HNS_CamInputEnds(ucmd->forwardmove, ucmd->rightmove, ucmd->upmove,
	                        (ucmd->buttons & BUTTON_ATTACK) || (ucmd->wbuttons & WBUTTON_ATTACK2)))
	{
		/* The movement of THIS command is swallowed: the player gets
		 * his normal view back first and moves from the next frame on,
		 * so the first step is not taken "blind" in third person. */
		vg_HNS_CamEnd(slot, "move");
		ucmd->forwardmove = 0;
		ucmd->rightmove   = 0;
		ucmd->upmove      = 0;
		ucmd->buttons    &= ~BUTTON_ATTACK;
		ucmd->wbuttons   &= ~WBUTTON_ATTACK2;
		return;
	}
	/* Frozen like the seekers in the hide phase: no movement, no view
	 * turning (the mouse turns only the camera in cgame), no weapon. */
	cl->ps.pm_type = PM_FREEZE;
	VectorClear(cl->ps.velocity);
	ucmd->forwardmove = 0;
	ucmd->rightmove   = 0;
	ucmd->upmove      = 0;
	ucmd->buttons     = 0;
	ucmd->wbuttons    = 0;
	ucmd->doubleTap   = 0;
	/* PM_FREEZE skips PM_UpdateViewAngles, so the mouse keeps adding to
	 * ucmd->angles while the view stays: re-base delta_angles every
	 * frame (what the stock PMF_TIME_LOCKPLAYER does), otherwise the
	 * view would jump by the whole orbit when the cam ends. */
	for (i = 0; i < 3; i++)
	{
		cl->ps.delta_angles[i] = ANGLE2SHORT(cl->ps.viewangles[i]) - ucmd->angles[i];
	}
}

/**
 * @brief Once per frame: end cams whose rule ended without a usercmd of
 *        their owner (phase change, round end, team move, a lagging
 *        client), so the cam never outlives its permission.
 */
static void vg_HNS_CamFrame(void)
{
	int i, setting = vg_HNS_Get(VG_HNS_HIDECAM);

	for (i = 0; i < level.maxclients; i++)
	{
		vg_hns_client_t *c = &s_hns.cl[i];

		if (!c->camOn)
		{
			continue;
		}
		if (!g_entities[i].inuse || !g_entities[i].client)
		{
			c->camOn = 0;
			continue;
		}
		if (!vg_HNS_CamKeep(setting, s_hns.r.phase, vg_HNS_Role(&g_entities[i]), level.time, c->camUntil))
		{
			vg_HNS_CamEnd(i, c->camUntil && level.time >= c->camUntil ? "time" : "phase");
		}
		else if (!vg_HNS_Alive(&g_entities[i]))
		{
			vg_HNS_CamEnd(i, "dead");
		}
	}
}

/* ------------------------------------------------------------------ */
/* Hooks                                                              */
/* ------------------------------------------------------------------ */

void vg_FunHns_PreMove(gentity_t *ent, usercmd_t *ucmd)
{
	int role, pct;

	if (s_hns.r.phase == VG_HNS_PH_OFF || !ent->client)
	{
		return;
	}
	/* v0.17.1 hider cam: freeze the body (or end the cam on movement);
	 * after the stock pm_type like the seeker freeze below. */
	vg_HNS_CamThink(ent, ucmd);
	role = vg_HNS_Role(ent);
	pct  = vg_HNS_SpeedPercent(s_hns.r.phase, role, vg_HNS_Get(VG_HNS_HIDER_SPEED), vg_HNS_Get(VG_HNS_SEEKER_SPEED));
	if (pct != 100)
	{
		/* ps.speed is networked, so cgame predicts with the same value. */
		ent->client->ps.speed = ent->client->ps.speed * pct / 100;
	}
	if (role == VG_HNS_ROLE_SEEKER && vg_HNS_SeekersFrozen(s_hns.r.phase) && vg_HNS_Alive(ent))
	{
		/* The stock match pause does the same: no movement, no view
		 * turning, no weapon, no +activate. */
		ent->client->ps.pm_type = PM_FREEZE;
		VectorClear(ent->client->ps.velocity);
		ucmd->forwardmove = 0;
		ucmd->rightmove   = 0;
		ucmd->upmove      = 0;
		ucmd->buttons     = 0;
		ucmd->wbuttons    = 0;
		ucmd->doubleTap   = 0;
	}
}

int vg_FunHns_SpawnRule(gentity_t *ent)
{
	int slot, deadMs;

	if (s_hns.r.phase == VG_HNS_PH_OFF || !ent->client)
	{
		return VG_HNS_SPAWN_STOCK;
	}
	slot   = (int)(ent - g_entities);
	deadMs = s_hns.cl[slot].deadSince ? level.time - s_hns.cl[slot].deadSince : 0x7fffffff;
	return vg_HNS_SpawnRule(s_hns.r.phase, vg_HNS_Role(ent), s_hns.cl[slot].found, deadMs, vg_HNS_Get(VG_HNS_SEEKER_RESPAWN));
}

void vg_FunHns_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	vg_hns_client_t *c;
	int             slot;

	if (s_hns.r.phase == VG_HNS_PH_OFF || !self->client)
	{
		return;
	}
	slot         = (int)(self - g_entities);
	c            = &s_hns.cl[slot];
	c->deadSince = level.time;
	/* A hider knifed while looking at himself: back to the normal death
	 * view at once (also for our own team moves). */
	vg_HNS_CamEnd(slot, "dead");

	/* Our own team moves kill the player (SetTeam's MOD_SWITCHTEAM), and
	 * a player's own switch to spectator is "left", not "found". */
	if (s_hns.moving || meansOfDeath == MOD_SWITCHTEAM || !vg_HNS_InRoundPhase())
	{
		return;
	}
	if (vg_HNS_Role(self) == VG_HNS_ROLE_HIDER && c->inRound && !c->found && !c->pendingSince)
	{
		c->pendingSince  = level.time ? level.time : 1;
		c->pendingMod    = meansOfDeath;
		c->pendingKiller = (attacker && attacker->client && attacker != self) ? (int)(attacker - g_entities) : -1;
	}
}

void vg_FunHns_ClientDisconnect(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	if (vg_HNS_InRoundPhase() && s_hns.cl[clientNum].inRound && !s_hns.cl[clientNum].found)
	{
		G_LogPrintf("VG_HnS: round=%d left client=%d\n", s_hns.r.round, clientNum);
	}
	Com_Memset(&s_hns.cl[clientNum], 0, sizeof(s_hns.cl[clientNum]));
}

int vg_FunHns_DamageAllowed(gentity_t *targ, gentity_t *attacker)
{
	int same;

	if (s_hns.r.phase != VG_HNS_PH_HIDE && s_hns.r.phase != VG_HNS_PH_SEEK && s_hns.r.phase != VG_HNS_PH_END)
	{
		return 1;
	}
	if (!targ || !attacker || targ == attacker || !targ->client || !attacker->client)
	{
		return 1;
	}
	same = vg_HNS_Team(targ) == vg_HNS_Team(attacker);
	return vg_HNS_DamageRule(s_hns.r.phase, same) != 0;
}

int vg_FunHns_SpawnWeapons(gclient_t *client)
{
	char      word[32];
	int       role, kind, mode = VG_WW_NONE, tools;
	gentity_t *ent;

	if (!vg_HNS_InRoundPhase() || !client)
	{
		return 0;
	}
	ent  = &g_entities[client - level.clients];
	role = vg_HNS_Role(ent);
	if (role == VG_HNS_ROLE_HIDER)
	{
		vg_Fun_GetString(VG_HNS_CVAR_HIDER_WEAPON, VG_HNS_DEF_HIDER_WEAPON, word, sizeof(word));
		kind  = vg_HNS_Loadout(word, VG_WW_KNIFE, &mode, NULL);
		tools = vg_HNS_Get(VG_HNS_HIDER_TOOLS);
		if (kind == VG_HNS_LO_WAR && mode == VG_WW_VENOM && !vg_FunVenom_Allowed())
		{
			mode = VG_WW_KNIFE;   /* no Venom without its assets */
		}
	}
	else if (role == VG_HNS_ROLE_SEEKER)
	{
		vg_Fun_GetString(VG_HNS_CVAR_SEEKER_WEAPON, VG_HNS_DEF_SEEKER_WEAPON, word, sizeof(word));
		/* Since v0.19.3: an unknown word and a Venom without its assets fall
		 * back to the pistol, the default, like a hider's typo falls
		 * back to his default knife: a typo must not hand the seekers
		 * machine guns the admin never asked for. Only "class" (and its
		 * spellings default / stock / empty) gives the class loadout.
		 * Seekers keep their class tools (pliers, med packs, ammo packs,
		 * ...; vg_FM_WarKeepsItem): a field ops seeker can still refill
		 * the pistols of his team, and grenades never come with a war
		 * loadout, so "pistol" means pistol + knife and nothing that
		 * kills on its own. */
		kind  = vg_HNS_Loadout(word, VG_WW_PISTOL, &mode, NULL);
		tools = 1;
		if (kind == VG_HNS_LO_WAR && mode == VG_WW_VENOM && !vg_FunVenom_Allowed())
		{
			mode = VG_WW_PISTOL;
		}
	}
	else
	{
		return 0;
	}
	if (kind == VG_HNS_LO_CLASS)
	{
		return 0;
	}
	return vg_FunWeaponWar_GiveMode(client, mode, tools ? qtrue : qfalse) ? 1 : 0;
}

int vg_FunHns_CanPickupWeapon(gentity_t *ent)
{
	/* Hiders keep their loadout: a dropped seeker gun would turn the
	 * hunted into hunters. */
	if (!vg_HNS_InRoundPhase() || !ent || !ent->client)
	{
		return 1;
	}
	return vg_HNS_Role(ent) != VG_HNS_ROLE_HIDER;
}

int vg_FunHns_TeamCommand(gentity_t *ent, int *team)
{
	int cur, want;
	int ph = s_hns.r.phase;

	if (ph == VG_HNS_PH_OFF || ph == VG_HNS_PH_WAIT || !ent->client)
	{
		return 1;
	}
	if (*team != TEAM_AXIS && *team != TEAM_ALLIES)
	{
		return 1;   /* spectator: always allowed */
	}
	cur  = vg_HNS_Team(ent);
	want = *team == TEAM_AXIS ? 1 : 2;

	/* Bots in mode 1 always seek; the next round's team in PREP/END. */
	if (vg_HNS_IsBot(ent) && vg_HNS_Get(VG_HNS_BOTS) == 1)
	{
		int st = (ph == VG_HNS_PH_PREP || ph == VG_HNS_PH_END)
		         ? vg_HNS_SeekTeamForRound(vg_HNS_Get(VG_HNS_SEEKERTEAM), vg_HNS_Get(VG_HNS_SWAP), s_hns.r.round + 1)
		         : s_hns.r.seekTeam;

		if (cur)
		{
			return 0;   /* already on a team: Omni-bot balancing, refused silently */
		}
		*team = st == 1 ? TEAM_AXIS : TEAM_ALLIES;
		return 1;
	}

	if (cur && cur != want && vg_HNS_InRoundPhase())
	{
		if (!vg_HNS_IsBot(ent))
		{
			trap_SendServerCommand((int)(ent - g_entities), va("cp \"%s\" 1", vg_Tr("^3Hide 'n Seek:^7 no team switching during a round")));
		}
		return 0;
	}
	if (!cur && vg_HNS_InRoundPhase() && vg_HNS_Get(VG_HNS_SEEKERS) > 0)
	{
		/* Pick mode: a joiner can still hide while the hiders hide;
		 * later he joins the hunt instead of waiting for the next round. */
		int t = (ph == VG_HNS_PH_HIDE) ? vg_HNS_OtherTeam(s_hns.r.seekTeam) : s_hns.r.seekTeam;

		*team = t == 1 ? TEAM_AXIS : TEAM_ALLIES;
	}
	if (cur && cur != want)
	{
		/* His own choice between rounds: no way home any more. */
		s_hns.cl[ent - g_entities].homeTeam = 0;
	}
	return 1;
}

int vg_FunHns_SnapshotVisible(int entityNum, int clientNum)
{
	if (s_hns.r.phase != VG_HNS_PH_HIDE || entityNum < 0 || entityNum >= MAX_CLIENTS
	    || clientNum < 0 || clientNum >= MAX_CLIENTS || !s_hns.cl[entityNum].snapHidden)
	{
		return 1;
	}
	/* A hider is not sent to a seeker while the seekers are blind. */
	return vg_HNS_Team(&g_entities[clientNum]) != s_hns.r.seekTeam;
}

int vg_FunHns_BlocksObjectiveEnd(void)
{
	return vg_HNS_Active();
}

void vg_FunHns_Timelimit(void)
{
	if (vg_HNS_EndNow(&s_hns.r, level.time) & VG_HNS_EV_ROUND_END)
	{
		vg_HNS_OnRoundEnd();
		vg_HNS_BuildCS();
	}
}

void vg_FunHns_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_hns.cs[0])
	{
		Info_SetValueForKey(info, VG_HNS_CS_KEY, s_hns.cs);
	}
}

void vg_FunHns_AddInfo(char *buf, int size)
{
	if (!vg_Fun_IsActive() || !vg_HNS_Get(VG_HNS_ON))
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, ", ");
	}
	if (vg_HNS_Get(VG_HNS_SEEKERS) > 0)
	{
		Q_strcat(buf, size, vg_Tr("Hide 'n Seek (%d seekers, %d s to hide)", vg_HNS_Get(VG_HNS_SEEKERS), vg_HNS_Get(VG_HNS_HIDETIME)));
	}
	else
	{
		Q_strcat(buf, size, vg_Tr("Hide 'n Seek (team against team, %d s to hide)", vg_HNS_Get(VG_HNS_HIDETIME)));
	}
}

const char *vg_FunHns_StatusLine(int i)
{
	/* Marked for the .pot: the admin reads them through vg_TrStr. */
	static const char *phases[VG_HNS_PH_COUNT] = { VG_N_("off"), VG_N_("waiting"), VG_N_("starting"), VG_N_("hide"), VG_N_("seek"), VG_N_("round over") };
	int               left = s_hns.r.phaseEnd > level.time ? (s_hns.r.phaseEnd - level.time) / 1000 : 0;

	switch (i)
	{
	case 0:
		return vg_Tr("Hide 'n Seek: %s, round %d, phase %s (%d s left)",
		             vg_HNS_Get(VG_HNS_ON) ? vg_TrStr(VG_N_("on")) : vg_TrStr(VG_N_("off")),
		             s_hns.r.round, vg_TrStr(phases[s_hns.r.phase >= 0 && s_hns.r.phase < VG_HNS_PH_COUNT ? s_hns.r.phase : 0]), left);
	case 1:
		if (s_hns.r.phase == VG_HNS_PH_OFF)
		{
			return NULL;
		}
		return vg_Tr("seekers: %s, hiders left: %d of %d, round wins Axis %d / Allies %d",
		             s_hns.r.seekTeam == 2 ? vg_TrStr(VG_N_("Allies")) : vg_TrStr(VG_N_("Axis")),
		             s_hns.hiders, s_hns.hidersTotal, s_hns.wins[1], s_hns.wins[2]);
	default:
		return NULL;
	}
}

int vg_FunHns_RestartRound(void)
{
	if (vg_HNS_InRoundPhase())
	{
		s_hns.r.winner   = VG_HNS_WIN_NONE;
		s_hns.r.reason   = VG_HNS_R_ABORT;
		s_hns.r.phase    = VG_HNS_PH_END;
		s_hns.r.phaseEnd = level.time + 3000;
		vg_HNS_OnRoundEnd();
		return 1;
	}
	if (s_hns.r.phase == VG_HNS_PH_PREP || s_hns.r.phase == VG_HNS_PH_END)
	{
		s_hns.r.phaseEnd = level.time;
		return 1;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Game-mode framework glue (v0.18.0)                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief The shared round info (bg_vg_mode.h) from the Hide 'n Seek
 *        round state: the coarse phase for the framework, the round
 *        wins for the intermission banner and the VG_Mode stats line.
 *        Hide 'n Seek draws its own round HUD (VG_MODE_F_OWNHUD), so the
 *        shared HUD only uses this for the map result.
 */
static void vg_HNS_RoundInfo(vg_mode_cs_t *out)
{
	int hideTeam = vg_HNS_OtherTeam(s_hns.r.seekTeam);

	switch (s_hns.r.phase)
	{
	case VG_HNS_PH_WAIT: out->phase = VG_MODE_PH_WAIT; break;
	case VG_HNS_PH_PREP: out->phase = VG_MODE_PH_PREP; break;
	case VG_HNS_PH_HIDE:
	case VG_HNS_PH_SEEK: out->phase = VG_MODE_PH_PLAY; break;
	case VG_HNS_PH_END:  out->phase = VG_MODE_PH_END;  break;
	default:             out->phase = VG_MODE_PH_IDLE; break;
	}
	out->round      = s_hns.r.round;
	out->maxRounds  = vg_HNS_Get(VG_HNS_MAXROUNDS);
	out->phaseEnd   = s_hns.r.phaseEnd > 0 ? s_hns.r.phaseEnd : 0;
	/* Hiders / seekers are teams: the round winner is that team. */
	if (s_hns.r.winner == VG_HNS_WIN_HIDERS)
	{
		out->winner = hideTeam == 1 ? VG_MODE_WIN_AXIS : VG_MODE_WIN_ALLIES;
	}
	else if (s_hns.r.winner == VG_HNS_WIN_SEEKERS)
	{
		out->winner = s_hns.r.seekTeam == 1 ? VG_MODE_WIN_AXIS : VG_MODE_WIN_ALLIES;
	}
	else
	{
		out->winner = VG_MODE_WIN_NONE;
	}
	out->axisWins   = s_hns.wins[1];
	out->alliesWins = s_hns.wins[2];
	out->mvp        = -1;
}

/** The mode's own fields of the VG_Mode games.log line. */
static void vg_HNS_StatsFields(char *buf, int size)
{
	Com_sprintf(buf, size, "found=%d survived=%d", s_hns.totalFound, s_hns.totalSurvived);
}

/**
 * @brief Map clock (v0.22.0, framework hook mapClock): the map-time
 *        setting vg_fun_hns_maptime and, as the round limit that has to end
 *        the map when the clock is off, vg_fun_hns_maxrounds (0 = none, then
 *        maptime 0 falls back to the map's timelimit, g_vg_mode.c).
 */
static int vg_HNS_MapClock(int *roundLimit)
{
	*roundLimit = vg_HNS_Get(VG_HNS_MAXROUNDS);
	return vg_HNS_Get(VG_HNS_MAPTIME);
}

/*
 * Hide 'n Seek as the first framework mode. The hooks are the very
 * functions the stock code called directly in v0.16.0..v0.17.1; the
 * call sites now go through vg_Mode_* (g_vg_mode.c), which forwards
 * here. Every hook stays a no-op while the round machine is OFF, the
 * framework's rule for idle modes.
 */
static const vg_mode_def_t s_vg_hnsMode =
{
	"hns",                            /* name: vg_mode hns, !mode hns, callvote mode hns  */
	VG_N_("Hide 'n Seek"),            /* displayName (de.po: "Verstecken")                 */
	"vg_fun_hns",                     /* legacyCvar: vg_fun_hns 1 keeps working            */
	VG_MODE_F_NO_LMS | VG_MODE_F_OWNHUD,
	vg_FunHns_RegisterCvars,
	vg_FunHns_Init,
	vg_FunHns_Frame,
	NULL,                             /* selected: the frame starts the rounds itself    */
	NULL,                             /* deselected: the frame stops them (EV_STOP)      */
	vg_FunHns_PreMove,
	vg_FunHns_SpawnRule,
	vg_FunHns_PlayerDie,
	vg_FunHns_ClientDisconnect,
	vg_FunHns_DamageAllowed,
	vg_FunHns_SpawnWeapons,
	vg_FunHns_CanPickupWeapon,
	vg_FunHns_TeamCommand,
	vg_FunHns_SnapshotVisible,
	vg_FunHns_BlocksObjectiveEnd,
	vg_FunHns_Timelimit,
	vg_FunHns_AppendConfigstring,
	vg_HNS_RoundInfo,
	vg_FunHns_AddInfo,
	vg_FunHns_StatusLine,
	vg_FunHns_RestartRound,
	vg_HNS_StatsFields,
	NULL,                             /* damageScale: stock damage                                   */
	NULL,                             /* maxHealth: stock max health                                 */
	NULL,                             /* postMove: nothing per move (Trickjump's run timer hook)     */
	NULL,                             /* damageFinal: stock damage after the hit region (v0.22.0)     */
	NULL,                             /* botWeapon: Omni-bot's own weapon choice (v0.22.0)            */
	NULL,                             /* freeForAll: a team game (v0.22.0)                            */
	vg_HNS_MapClock       /* mapClock: map time while the mode runs (v0.22.0)        */
};

const vg_mode_def_t *vg_FunHns_ModeDef(void)
{
	return &s_vg_hnsMode;
}
