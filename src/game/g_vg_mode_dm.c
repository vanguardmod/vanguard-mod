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
 * g_vg_mode_dm.c - the game mode Deathmatch (vg_mode dm), server side.
 * Rules and settings: bg_vg_dm.h. HUD: src/cgame/cg_vg_dm.c. Description:
 * docs/GAME_MODES.md "Deathmatch".
 *
 * There are still two teams, for uniforms, classes and spawn places, but
 * they mean nothing: VG_MODE_F_FFA makes everybody a rival, with normal
 * kills, XP and damage inside a team. Every kill counts for the player.
 * Hit regions and damage are those of the normal game.
 *
 * Idle rule of the framework (g_vg_mode.h point 3): every hook does
 * nothing while the mode is not selected and running.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "bg_vg_dm.h"
#include "bg_vg_i18n.h"

#define VG_DM_READ_MS 250      /* settings, like the other modes */

static struct
{
	int  kills[MAX_CLIENTS];
	int  since[MAX_CLIENTS];      /* level.time of his death, 0 = alive     */
	int  told[MAX_CLIENTS];       /* what he was sent last: kills * 128 + place, + 1 */
	int  ended;                   /* 1 = the map is decided                 */
	int  winner;                  /* slot, -1 = a draw                      */
	int  winnerKills;
	int  announced;
	int  set[VG_DM_NUM_SETTINGS];
	int  lastRead;
	char cs[32];                  /* packed "vgdm"                          */
} s_dm;

static int vg_DM_Get(int i)
{
	if (!s_dm.lastRead || level.time - s_dm.lastRead >= VG_DM_READ_MS || level.time < s_dm.lastRead)
	{
		int k;

		for (k = 0; k < VG_DM_NUM_SETTINGS; k++)
		{
			const vg_dm_setting_def_t *d = vg_DM_Setting(k);

			s_dm.set[k] = vg_DM_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		s_dm.lastRead = level.time ? level.time : 1;
	}
	return s_dm.set[i];
}

/** Selected, in a gametype it can run in (as Team Deathmatch). */
static int vg_DM_On(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_DM_MODE_NAME)
	       && g_gametype.integer != GT_WOLF_LMS && g_gametype.integer != GT_WOLF_STOPWATCH;
}

static int vg_DM_Active(void)
{
	return vg_DM_On() && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       && !level.intermissionQueued && !s_dm.ended;
}

static int vg_DM_PlaysSlot(int i)
{
	return level.clients[i].pers.connected == CON_CONNECTED
	       && (level.clients[i].sess.sessionTeam == TEAM_AXIS || level.clients[i].sess.sessionTeam == TEAM_ALLIES);
}

/** Who takes part, for the rules. */
static const unsigned char *vg_DM_Plays(void)
{
	static unsigned char plays[MAX_CLIENTS];
	int                  i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		plays[i] = i < level.maxclients && vg_DM_PlaysSlot(i);
	}
	return plays;
}

/** Kills that end the map. Without a target and without a clock nothing
 *  would: then the default target counts. */
static int vg_DM_Target(void)
{
	int target = vg_DM_Get(VG_DM_SCORE);

	if (!target && vg_Mode_MapTimelimit() <= 0.f)
	{
		target = Q_atoi(vg_DM_Setting(VG_DM_SCORE)->def);
	}
	return target;
}

static void vg_DM_BuildCS(void)
{
	vg_dm_cs_t cs;
	int        second;

	cs.target = vg_DM_Target();
	if (s_dm.ended)
	{
		cs.slot  = s_dm.winner;
		cs.kills = s_dm.winnerKills;
	}
	else
	{
		cs.slot  = vg_DM_Leader(s_dm.kills, vg_DM_Plays(), MAX_CLIENTS, &second);
		cs.kills = cs.slot >= 0 ? s_dm.kills[cs.slot] : second;
	}
	vg_DM_PackCS(s_dm.cs, sizeof(s_dm.cs), &cs);
}

/** Forget the kills (map start, mode switched on). */
static void vg_DM_Reset(void)
{
	Com_Memset(s_dm.kills, 0, sizeof(s_dm.kills));
	Com_Memset(s_dm.since, 0, sizeof(s_dm.since));
	Com_Memset(s_dm.told, 0, sizeof(s_dm.told));
	s_dm.ended  = 0;
	s_dm.winner = -1;
}

/** End the map. The team result is a tie: no team has won anything. */
static void vg_DM_End(const char *why)
{
	char cs[MAX_STRING_CHARS];
	int  second, win = vg_DM_Leader(s_dm.kills, vg_DM_Plays(), MAX_CLIENTS, &second);

	s_dm.ended       = 1;
	s_dm.winner      = win;
	s_dm.winnerKills = win >= 0 ? s_dm.kills[win] : second;
	vg_DM_BuildCS();
	trap_GetConfigstring(CS_MULTI_MAPWINNER, cs, sizeof(cs));
	Info_SetValueForKey(cs, "w", "-1");
	trap_SetConfigstring(CS_MULTI_MAPWINNER, cs);
	G_LogPrintf("VG_DM: end why=%s winnerclient=%d kills=%d second=%d t=%d\n", why, win, s_dm.winnerKills, second,
	            (level.time - level.startTime) / 1000);
	trap_SendServerCommand(-1, va("print \"%s\n\"", win >= 0
	                              ? vg_Tr("^3Deathmatch:^7 %s^7 wins the map with %d kills", level.clients[win].pers.netname, s_dm.winnerKills)
	                              : vg_Tr("^3Deathmatch:^7 a draw, nobody leads alone")));
	G_LogExit("Deathmatch is over.");
}

/* ------------------------------------------------------------------ */
/* Hooks                                                              */
/* ------------------------------------------------------------------ */

static void vg_DM_RegisterCvars(void)
{
	int i;

	for (i = 0; i < VG_DM_NUM_SETTINGS; i++)
	{
		vg_Fun_RegisterCvar(vg_DM_Setting(i)->cvar, vg_DM_Setting(i)->def, CVAR_ARCHIVE);
	}
}

static void vg_DM_Init(void)
{
	Com_Memset(&s_dm, 0, sizeof(s_dm));
	s_dm.winner = -1;
}

static void vg_DM_Selected(void)
{
	vg_DM_Reset();
	s_dm.announced = 0;
}

static void vg_DM_Deselected(void)
{
	vg_DM_Reset();
	s_dm.cs[0] = '\0';
	/* An empty line takes the own kills off everybody's screen. */
	trap_SendServerCommand(-1, "vgdm");
	if (g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Deathmatch^7 is over: normal game rules again")));
	}
}

static void vg_DM_Frame(void)
{
	const unsigned char *plays;
	int                 i, best = -1, second, target;

	if (!vg_DM_On())
	{
		s_dm.cs[0] = '\0';
		return;
	}
	if (vg_DM_Active())
	{
		if (!s_dm.announced)
		{
			s_dm.announced = 1;
			trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Deathmatch^7 is on: everybody against everybody")));
		}
		plays  = vg_DM_Plays();
		target = vg_DM_Target();
		for (i = 0; i < level.maxclients; i++)
		{
			int mark;

			if (!plays[i])
			{
				s_dm.told[i] = 0;
				continue;
			}
			if (g_entities[i].health > 0)
			{
				s_dm.since[i] = 0;
			}
			if (g_entities[i].r.svFlags & SVF_BOT)
			{
				continue;
			}
			mark = s_dm.kills[i] * 128 + vg_DM_Place(s_dm.kills, plays, MAX_CLIENTS, i) + 1;
			if (mark != s_dm.told[i])
			{
				s_dm.told[i] = mark;
				trap_SendServerCommand(i, va("vgdm %d %d", s_dm.kills[i], vg_DM_Place(s_dm.kills, plays, MAX_CLIENTS, i)));
			}
		}
		/* Every frame: the target can be lowered by rcon. Two there with
		 * the same number (one explosion) play on for one more kill. */
		best = vg_DM_Leader(s_dm.kills, plays, MAX_CLIENTS, &second);
		if (target > 0 && best >= 0 && s_dm.kills[best] >= target)
		{
			vg_DM_End("score");
		}
	}
	vg_DM_BuildCS();
}

static void vg_DM_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	int slot = (int)(self - g_entities);

	if (!vg_DM_Active() || !self->client || meansOfDeath == MOD_SWITCHTEAM)
	{
		return;
	}
	s_dm.since[slot] = level.time;
	if (attacker == self)
	{
		if (vg_DM_Get(VG_DM_NEGATIVE) && s_dm.kills[slot] > -VG_DM_KILLS_MAX)
		{
			s_dm.kills[slot]--;
		}
		return;
	}
	if (attacker && attacker->client && s_dm.kills[attacker - g_entities] < VG_DM_KILLS_MAX)
	{
		s_dm.kills[attacker - g_entities]++;
	}
}

static void vg_DM_ClientDisconnect(int clientNum)
{
	if (clientNum >= 0 && clientNum < MAX_CLIENTS)
	{
		s_dm.kills[clientNum] = 0;
		s_dm.since[clientNum] = 0;
		s_dm.told[clientNum]  = 0;
		if (s_dm.winner == clientNum)
		{
			s_dm.winner = -1;
		}
	}
}

/** No waves: each one comes back after his own few seconds. */
static int vg_DM_SpawnRule(gentity_t *ent)
{
	int wait = vg_DM_Get(VG_DM_RESPAWN), slot = (int)(ent - g_entities);

	if (!vg_DM_Active() || wait < 0 || !ent->client || !vg_DM_PlaysSlot(slot))
	{
		return VG_MODE_SPAWN_STOCK;
	}
	return (!s_dm.since[slot] || level.time - s_dm.since[slot] >= wait * 1000) ? VG_MODE_SPAWN_NOW : VG_MODE_SPAWN_BLOCK;
}

static int vg_DM_SelfkillOk(gentity_t *ent)
{
	if (!vg_DM_Active() || vg_DM_Get(VG_DM_SELFKILL))
	{
		return 1;
	}
	trap_SendServerCommand((int)(ent - g_entities), va("cp \"%s\"", vg_Tr("^3/kill^7 is off in this Deathmatch")));
	return 0;
}

static int vg_DM_BlocksObjectiveEnd(void)
{
	return vg_DM_On();
}

static void vg_DM_Timelimit(void)
{
	if (vg_DM_Active())
	{
		vg_DM_End("time");
	}
}

static int vg_DM_MapVoteHook(void)
{
	return vg_DM_On() && vg_DM_Get(VG_DM_MAPVOTE);
}

static int vg_DM_MapClockHook(int *roundLimit)
{
	*roundLimit = vg_DM_Get(VG_DM_SCORE);
	return vg_DM_Get(VG_DM_MAPTIME);
}

static int vg_DM_VoteCheck(char *why, int size)
{
	if (g_gametype.integer == GT_WOLF_STOPWATCH || g_gametype.integer == GT_WOLF_LMS)
	{
		Q_strncpyz(why, vg_Tr("Deathmatch does not run in this gametype"), size);
		return 0;
	}
	return 1;
}

static void vg_DM_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_dm.cs[0])
	{
		Info_SetValueForKey(info, VG_DM_CS_KEY, s_dm.cs);
	}
}

/** The whole map is one round. */
static void vg_DM_RoundInfo(vg_mode_cs_t *out)
{
	if (!vg_DM_On())
	{
		return;
	}
	if (s_dm.ended)
	{
		out->round     = 1;
		out->maxRounds = 1;
		out->phase     = VG_MODE_PH_END;
		out->winner    = s_dm.winner >= 0 ? VG_MODE_WIN_PLAYER : VG_MODE_WIN_DRAW;
		out->mvp       = s_dm.winner;
		return;
	}
	out->phase = g_gamestate.integer == GS_PLAYING ? VG_MODE_PH_PLAY : VG_MODE_PH_IDLE;
}

static const char *vg_DM_StatusLine(int i)
{
	int second, best;

	if (i != 0)
	{
		return NULL;
	}
	best = vg_DM_Leader(s_dm.kills, vg_DM_Plays(), MAX_CLIENTS, &second);
	return best >= 0 ? vg_Tr("%s^7 leads with %d kills, target %d", level.clients[best].pers.netname, s_dm.kills[best], vg_DM_Target())
	       : vg_Tr("Nobody leads alone, target %d", vg_DM_Target());
}

static void vg_DM_StatsFields(char *buf, int size)
{
	Com_sprintf(buf, size, "winnerclient=%d kills=%d", s_dm.winner, s_dm.winnerKills);
}

const vg_mode_def_t *vg_ModeDm_Def(void)
{
	static vg_mode_def_t def;

	if (!def.name)
	{
		def.name               = VG_DM_MODE_NAME;
		def.displayName        = VG_N_("Deathmatch");
		def.flags              = VG_MODE_F_NO_LMS | VG_MODE_F_FFA | VG_MODE_F_OWNRESULT;
		def.registerCvars      = vg_DM_RegisterCvars;
		def.init               = vg_DM_Init;
		def.frame              = vg_DM_Frame;
		def.selected           = vg_DM_Selected;
		def.deselected         = vg_DM_Deselected;
		def.spawnRule          = vg_DM_SpawnRule;
		def.playerDie          = vg_DM_PlayerDie;
		def.clientDisconnect   = vg_DM_ClientDisconnect;
		def.blocksObjectiveEnd = vg_DM_BlocksObjectiveEnd;
		def.timelimit          = vg_DM_Timelimit;
		def.appendConfigstring = vg_DM_AppendConfigstring;
		def.roundInfo          = vg_DM_RoundInfo;
		def.statusLine         = vg_DM_StatusLine;
		def.statsFields        = vg_DM_StatsFields;
		def.mapClock           = vg_DM_MapClockHook;
		def.voteCheck          = vg_DM_VoteCheck;
		def.selfkillOk         = vg_DM_SelfkillOk;
		def.mapVote            = vg_DM_MapVoteHook;
	}
	return &def;
}
