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
 * g_vg_mode_tdm.c - the game mode Team Deathmatch (vg_mode tdm), server
 * side. Rules and settings: bg_vg_tdm.h. HUD: src/cgame/cg_vg_tdm.c.
 * Description: docs/GAME_MODES.md "Team Deathmatch".
 *
 * Teams, classes, respawn waves, XP and friendly fire stay as they are on
 * the server; only what wins the map changes. The score belongs to the
 * team, not to the players: whoever changes sides leaves his points where
 * he made them, and a late joiner simply plays for the score as it is.
 *
 * Idle rule of the framework (g_vg_mode.h point 3): every hook does
 * nothing while the mode is not selected and running.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "bg_vg_tdm.h"
#include "bg_vg_i18n.h"

#define VG_TDM_READ_MS   250      /* settings, like the other modes          */
#define VG_TDM_EMPTY_MS  30000    /* both teams empty this long: start over  */

static struct
{
	int  score[3];                /* [1] Axis, [2] Allies                    */
	int  bonus[3];                /* the team already got its objective points */
	int  ended;                   /* VG_TDM_WIN_*, 0 = still playing         */
	int  emptySince;              /* level time, 0 = somebody plays          */
	int  announced;
	int  set[VG_TDM_NUM_SETTINGS];
	int  lastRead;
	char cs[32];                  /* packed "vgtd"                           */
} s_tdm;

static int vg_TDM_Get(int i)
{
	if (!s_tdm.lastRead || level.time - s_tdm.lastRead >= VG_TDM_READ_MS || level.time < s_tdm.lastRead)
	{
		int k;

		for (k = 0; k < VG_TDM_NUM_SETTINGS; k++)
		{
			const vg_tdm_setting_def_t *d = vg_TDM_Setting(k);

			s_tdm.set[k] = vg_TDM_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		s_tdm.lastRead = level.time ? level.time : 1;
	}
	return s_tdm.set[i];
}

/** Selected, in a gametype it can run in? Stopwatch compares objective
 *  times and Last Man Standing has rounds of its own. */
static int vg_TDM_On(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_TDM_MODE_NAME)
	       && g_gametype.integer != GT_WOLF_LMS && g_gametype.integer != GT_WOLF_STOPWATCH;
}

/** Do points count right now? */
static int vg_TDM_Active(void)
{
	return vg_TDM_On() && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       && !level.intermissionQueued && !s_tdm.ended;
}

static int vg_TDM_Team(const gentity_t *e)
{
	if (!e || !e->client)
	{
		return 0;
	}
	return e->client->sess.sessionTeam == TEAM_AXIS ? 1 : (e->client->sess.sessionTeam == TEAM_ALLIES ? 2 : 0);
}

/** The target score, 0 while only the clock counts. */
static int vg_TDM_Target(void)
{
	int clockMs = (int)(vg_Mode_MapTimelimit() * 60000.f);

	return vg_TDM_TargetCounts(vg_TDM_Get(VG_TDM_TYPE), clockMs) ? vg_TDM_Get(VG_TDM_SCORE) : 0;
}

static void vg_TDM_BuildCS(void)
{
	vg_tdm_cs_t cs;

	cs.axis   = s_tdm.score[1];
	cs.allies = s_tdm.score[2];
	cs.target = vg_TDM_Target();
	vg_TDM_PackCS(s_tdm.cs, sizeof(s_tdm.cs), &cs);
}

static void vg_TDM_Add(int team, int points)
{
	s_tdm.score[team] = Com_Clamp(-VG_TDM_SCORE_MAX, VG_TDM_SCORE_MAX, s_tdm.score[team] + points);
}

/** Forget the score (map start, mode switched on, everybody gone). */
static void vg_TDM_Reset(void)
{
	Com_Memset(s_tdm.score, 0, sizeof(s_tdm.score));
	Com_Memset(s_tdm.bonus, 0, sizeof(s_tdm.bonus));
	s_tdm.ended      = 0;
	s_tdm.emptySince = 0;
}

/**
 * @brief End the map with the winner the score names.
 *
 * The winner goes into CS_MULTI_MAPWINNER, which the end screen, the
 * campaign and the statistics read; -1 is their "tie". The exit is queued
 * here also for the time limit: the stock code holds a tied map open
 * until somebody leads, which on an empty server is forever.
 */
static void vg_TDM_End(const char *why)
{
	char cs[MAX_STRING_CHARS];
	int  win = vg_TDM_Leader(s_tdm.score[1], s_tdm.score[2]);

	s_tdm.ended = win;
	vg_TDM_BuildCS();
	trap_GetConfigstring(CS_MULTI_MAPWINNER, cs, sizeof(cs));
	Info_SetValueForKey(cs, "w", win == VG_TDM_WIN_AXIS ? "0" : (win == VG_TDM_WIN_ALLIES ? "1" : "-1"));
	trap_SetConfigstring(CS_MULTI_MAPWINNER, cs);
	G_LogPrintf("VG_TDM: end why=%s axis=%d allies=%d winner=%s t=%d\n", why, s_tdm.score[1], s_tdm.score[2],
	            vg_Mode_WinWord(win), (level.time - level.startTime) / 1000);
	if (win == VG_TDM_WIN_DRAW)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Team Deathmatch:^7 a draw, %d : %d", s_tdm.score[1], s_tdm.score[2])));
	}
	else
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Team Deathmatch:^7 %s win the map, Axis %d : %d Allies",
		                                                      win == VG_TDM_WIN_AXIS ? vg_TrStr(VG_N_("the Axis")) : vg_TrStr(VG_N_("the Allies")),
		                                                      s_tdm.score[1], s_tdm.score[2])));
	}
	G_LogExit("Team Deathmatch is over.");
}

/* ------------------------------------------------------------------ */
/* Hooks                                                              */
/* ------------------------------------------------------------------ */

static void vg_TDM_RegisterCvars(void)
{
	int i;

	for (i = 0; i < VG_TDM_NUM_SETTINGS; i++)
	{
		vg_Fun_RegisterCvar(vg_TDM_Setting(i)->cvar, vg_TDM_Setting(i)->def, CVAR_ARCHIVE);
	}
}

static void vg_TDM_Init(void)
{
	/* Also after every map_restart, so the warmup leaves no points. */
	Com_Memset(&s_tdm, 0, sizeof(s_tdm));
}

static void vg_TDM_Selected(void)
{
	vg_TDM_Reset();
	s_tdm.announced = 0;
}

static void vg_TDM_Deselected(void)
{
	vg_TDM_Reset();
	s_tdm.cs[0] = '\0';
	if (g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Team Deathmatch^7 is over: normal game rules again")));
	}
}

static void vg_TDM_Frame(void)
{
	int i, players = 0;

	if (!vg_TDM_On())
	{
		s_tdm.cs[0] = '\0';
		return;
	}
	if (vg_TDM_Active())
	{
		if (!s_tdm.announced)
		{
			s_tdm.announced = 1;
			trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Team Deathmatch^7 is on: every enemy counts a point")));
		}
		for (i = 0; i < level.maxclients; i++)
		{
			if (level.clients[i].pers.connected == CON_CONNECTED && vg_TDM_Team(&g_entities[i]))
			{
				players++;
			}
		}
		if (players)
		{
			s_tdm.emptySince = 0;
		}
		else if (!s_tdm.emptySince)
		{
			s_tdm.emptySince = level.time;
		}
		else if (level.time - s_tdm.emptySince >= VG_TDM_EMPTY_MS && (s_tdm.score[1] || s_tdm.score[2]))
		{
			/* Nobody left of those who made these points. Without this, a
			 * map that only ends by score would greet the next players
			 * with a half finished match. */
			G_LogPrintf("VG_TDM: reset, both teams empty (was %d:%d)\n", s_tdm.score[1], s_tdm.score[2]);
			vg_TDM_Reset();
		}
		/* Every frame, not only after a kill: the target can be lowered
		 * by rcon or an admin. */
		if (vg_TDM_TargetWinner(s_tdm.score[1], s_tdm.score[2], vg_TDM_Target()) != VG_TDM_WIN_NONE)
		{
			vg_TDM_End("score");
		}
	}
	vg_TDM_BuildCS();
}

static void vg_TDM_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	int team, points, victim = vg_TDM_Team(self);

	/* Changing teams kills the player on the way: that is no selfkill. */
	if (!vg_TDM_Active() || meansOfDeath == MOD_SWITCHTEAM)
	{
		return;
	}
	team = vg_TDM_Death(victim, vg_TDM_Team(attacker), attacker == self, vg_TDM_Get(VG_TDM_NEGATIVE), &points);
	if (points)
	{
		vg_TDM_Add(team, points);
	}
}

/** The map script says the objective is done (wm_endround). The map goes
 *  on, the team gets its points, once per map: some scripts say so again
 *  every few seconds. */
static void vg_TDM_Objective(int team)
{
	int points = vg_TDM_Get(VG_TDM_OBJECTIVE);

	if (!vg_TDM_Active() || team < 1 || team > 2 || s_tdm.bonus[team] || points <= 0)
	{
		return;
	}
	s_tdm.bonus[team] = 1;
	vg_TDM_Add(team, points);
	G_LogPrintf("VG_TDM: objective team=%s points=%d axis=%d allies=%d\n", vg_Mode_WinWord(team), points,
	            s_tdm.score[1], s_tdm.score[2]);
	trap_SendServerCommand(-1, va("cpm \"%s\"", vg_Tr("^3Team Deathmatch:^7 %s get %d points for the objective",
	                                                  team == 1 ? vg_TrStr(VG_N_("the Axis")) : vg_TrStr(VG_N_("the Allies")), points)));
}

static int vg_TDM_SelfkillOk(gentity_t *ent)
{
	if (!vg_TDM_Active() || vg_TDM_Get(VG_TDM_SELFKILL))
	{
		return 1;
	}
	trap_SendServerCommand((int)(ent - g_entities), va("cp \"%s\"", vg_Tr("^3/kill^7 is off in this Team Deathmatch")));
	return 0;
}

static int vg_TDM_BlocksObjectiveEnd(void)
{
	return vg_TDM_On();
}

static void vg_TDM_Timelimit(void)
{
	if (vg_TDM_Active())
	{
		vg_TDM_End("time");
	}
}

static int vg_TDM_MapVoteHook(void)
{
	return vg_TDM_On() && vg_TDM_Get(VG_TDM_MAPVOTE);
}

static int vg_TDM_MapClockHook(int *roundLimit)
{
	return vg_TDM_MapClock(vg_TDM_Get(VG_TDM_TYPE), vg_TDM_Get(VG_TDM_SCORE), vg_TDM_Get(VG_TDM_MAPTIME), roundLimit);
}

static int vg_TDM_VoteCheck(char *why, int size)
{
	if (g_gametype.integer == GT_WOLF_STOPWATCH || g_gametype.integer == GT_WOLF_LMS)
	{
		Q_strncpyz(why, vg_Tr("Team Deathmatch does not run in this gametype"), size);
		return 0;
	}
	return 1;
}

static void vg_TDM_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_tdm.cs[0])
	{
		Info_SetValueForKey(info, VG_TDM_CS_KEY, s_tdm.cs);
	}
}

/** The shared info counts round wins, and points can be below zero: the
 *  whole map is one round here, the points travel in "vgtd". */
static void vg_TDM_RoundInfo(vg_mode_cs_t *out)
{
	if (!vg_TDM_On())
	{
		return;
	}
	if (s_tdm.ended)
	{
		out->round      = 1;
		out->maxRounds  = 1;
		out->phase      = VG_MODE_PH_END;
		out->winner     = s_tdm.ended;
		out->axisWins   = s_tdm.ended == VG_TDM_WIN_AXIS;
		out->alliesWins = s_tdm.ended == VG_TDM_WIN_ALLIES;
		return;
	}
	out->phase = g_gamestate.integer == GS_PLAYING ? VG_MODE_PH_PLAY : VG_MODE_PH_IDLE;
}

static const char *vg_TDM_StatusLine(int i)
{
	int target = vg_TDM_Target();

	if (i != 0)
	{
		return NULL;
	}
	return target ? vg_Tr("Axis %d : %d Allies, target %d", s_tdm.score[1], s_tdm.score[2], target)
	       : vg_Tr("Axis %d : %d Allies", s_tdm.score[1], s_tdm.score[2]);
}

static void vg_TDM_StatsFields(char *buf, int size)
{
	Com_sprintf(buf, size, "axispoints=%d alliespoints=%d", s_tdm.score[1], s_tdm.score[2]);
}

const vg_mode_def_t *vg_ModeTdm_Def(void)
{
	/* Filled in by name: most hooks stay NULL, and the table only grows
	 * at its end. */
	static vg_mode_def_t def;

	if (!def.name)
	{
		def.name               = VG_TDM_MODE_NAME;
		def.displayName        = VG_N_("Team Deathmatch");
		def.flags              = VG_MODE_F_NO_LMS | VG_MODE_F_OWNRESULT;
		def.registerCvars      = vg_TDM_RegisterCvars;
		def.init               = vg_TDM_Init;
		def.frame              = vg_TDM_Frame;
		def.selected           = vg_TDM_Selected;
		def.deselected         = vg_TDM_Deselected;
		def.playerDie          = vg_TDM_PlayerDie;
		def.blocksObjectiveEnd = vg_TDM_BlocksObjectiveEnd;
		def.timelimit          = vg_TDM_Timelimit;
		def.appendConfigstring = vg_TDM_AppendConfigstring;
		def.roundInfo          = vg_TDM_RoundInfo;
		def.statusLine         = vg_TDM_StatusLine;
		def.statsFields        = vg_TDM_StatsFields;
		def.mapClock           = vg_TDM_MapClockHook;
		def.voteCheck          = vg_TDM_VoteCheck;
		def.objective          = vg_TDM_Objective;
		def.selfkillOk         = vg_TDM_SelfkillOk;
		def.mapVote            = vg_TDM_MapVoteHook;
	}
	return &def;
}
