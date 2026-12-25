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
 * g_vg_house_more.c - second part of the house rules (g_vg_house.h): last
 * kill, start sound, team balance, chat shortcuts, wait between team
 * changes, a command for the empty server, no XP for idle victims, limit
 * for time limit votes, charge of landmines taken back.
 *
 * Everything is off by default and works on cup servers too. Settings are
 * read in g_vg_house.c, decisions without the game in g_vg_house_core.c.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_admin_local.h"
#include "g_vg_mode.h"
#include "g_vg_house.h"
#include "g_vg_house_core.h"
#include "bg_vg_i18n.h"

/* Kept over map changes, which clear everything else: 1 = the command for
 * the empty server has run, wait for the next player first. */
#define VG_EMPTY_CVAR "vg_empty_done"

/** Per player, cleared when somebody else takes the slot. */
typedef struct
{
	int enterTime;
	int team;                 /* the last one he played for: TEAM_AXIS / _ALLIES */
	int changed;              /* level.time he went over to it, 0 = never        */
	int moved;                /* put on the other side for the balance           */
	int idleSince;            /* level.time of his last move                     */
	int died;                 /* level.time of his last death                    */
	vec3_t at, look;
} vg_houseMore_t;

static struct
{
	vg_houseMore_t pl[MAX_CLIENTS];
	int nextSecond;
	char soundHeard[MAX_CLIENTS];
	int soundIndex;
	char lastKiller[MAX_NETNAME], lastVictim[MAX_NETNAME];
	int lastMod, lastTold;
	int unevenSince, unevenTold;
	int died;                 /* somebody did in the last frame */
	int emptySince;
} s_hm;

static vg_houseMore_t *vg_HM_Player(const gentity_t *ent)
{
	vg_houseMore_t *p = &s_hm.pl[ent - g_entities];

	if (p->enterTime != ent->client->pers.enterTime)
	{
		Com_Memset(p, 0, sizeof(*p));
		p->enterTime = ent->client->pers.enterTime;
		p->idleSince = level.time;
	}
	return p;
}

static int vg_HM_Team(const gentity_t *ent)
{
	int t = ent->client->sess.sessionTeam;

	return t == TEAM_AXIS || t == TEAM_ALLIES ? t : 0;
}

void vg_HouseMore_Init(void)
{
	const char   *s = vg_House_Text(VG_HS_START_SOUND);
	fileHandle_t f;
	int          n = (int)strlen(s), len;

	Com_Memset(&s_hm, 0, sizeof(s_hm));
	trap_Cvar_Register(NULL, VG_EMPTY_CVAR, "1", CVAR_ROM);

	/* vg_start_sound: the path goes to every client, so it is checked. The
	 * index is taken now, so nobody loads the file when the round starts. */
	if (!n)
	{
		return;
	}
	if (n < 10 || n >= MAX_QPATH || Q_stricmpn(s, "sound/", 6) || strchr(s, '"') || strchr(s, ';') || strchr(s, '\\') || strstr(s, "..")
	    || (Q_stricmp(s + n - 4, ".wav") && Q_stricmp(s + n - 4, ".ogg")))
	{
		G_Printf("^3vg_start_sound: \"%s\" ignored (must be sound/....wav or .ogg)\n", s);
		return;
	}
	len = trap_FS_FOpenFile(s, &f, FS_READ);
	if (len >= 0)
	{
		trap_FS_FCloseFile(f);
	}
	if (len <= 0)
	{
		G_Printf("^3vg_start_sound: \"%s\" ignored (file not found)\n", s);
		return;
	}
	s_hm.soundIndex = G_SoundIndex(s);
}

/* ------------------------------------------------------------------ */
/* Last kill, idle players                                             */
/* ------------------------------------------------------------------ */

void vg_HouseMore_Killed(gentity_t *victim, gentity_t *attacker, int mod)
{
	s_hm.died = 1;
	if (victim && victim->client)
	{
		vg_HM_Player(victim)->died = level.time;
	}
	if (!victim || !victim->client || !attacker || !attacker->client || attacker == victim || vg_Mode_SameTeamCombat(victim, attacker))
	{
		return;
	}
	Q_strncpyz(s_hm.lastKiller, attacker->client->pers.netname, sizeof(s_hm.lastKiller));
	Q_strncpyz(s_hm.lastVictim, victim->client->pers.netname, sizeof(s_hm.lastVictim));
	s_hm.lastMod = mod;
}

qboolean vg_House_Idle(const gentity_t *victim)
{
	int secs = vg_House(VG_HS_XP_IDLE);

	/* Bots stand still for good reasons. */
	if (secs <= 0 || !victim || !victim->client || (victim->r.svFlags & SVF_BOT))
	{
		return qfalse;
	}
	return level.time - vg_HM_Player(victim)->idleSince >= secs * 1000 ? qtrue : qfalse;
}

/* ------------------------------------------------------------------ */
/* Teams                                                               */
/* ------------------------------------------------------------------ */

qboolean vg_House_TeamOk(gentity_t *ent, int team)
{
	vg_houseMore_t *p;
	int            wait = vg_House(VG_HS_TEAMCHANGE_WAIT) * 1000, left;

	if (wait <= 0 || (team != TEAM_AXIS && team != TEAM_ALLIES) || (ent->r.svFlags & SVF_BOT) || g_gamestate.integer != GS_PLAYING)
	{
		return qtrue;
	}
	p    = vg_HM_Player(ent);
	left = p->changed + wait - level.time;
	if (!p->changed || !p->team || p->team == team || left <= 0)
	{
		return qtrue;
	}
	trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", vg_Tr("You can change the team again in %d s", (left + 999) / 1000)));
	return qfalse;
}

/**
 * @brief vg_balance: after vg_balance_time of uneven teams the next player
 *        of the bigger one who dies goes to the other side. Of several dead
 *        ones that is who joined last: he has the least to lose here.
 */
static void vg_HM_Balance(void)
{
	int       n[2] = { 0, 0 }, i, big, best = -1;
	gentity_t *ent;

	if (vg_House(VG_HS_BALANCE) <= 0 || g_gamestate.integer != GS_PLAYING || g_gametype.integer == GT_WOLF_LMS
	    || vg_Mode_FreeForAll() || (vg_Mode_Selected() && !vg_Mode_IsSelected("tdm")))
	{
		s_hm.unevenSince = 0;
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		if (level.clients[i].pers.connected == CON_CONNECTED)
		{
			n[0] += level.clients[i].sess.sessionTeam == TEAM_AXIS;
			n[1] += level.clients[i].sess.sessionTeam == TEAM_ALLIES;
		}
	}
	/* One more than the other is as even as it gets. */
	if (abs(n[0] - n[1]) < MAX(2, vg_House(VG_HS_BALANCE)))
	{
		s_hm.unevenSince = 0;
		return;
	}
	if (!s_hm.unevenSince)
	{
		s_hm.unevenSince = level.time;
		s_hm.unevenTold  = 0;
	}
	if (level.time - s_hm.unevenSince < Com_Clamp(0, 600, vg_House(VG_HS_BALANCE_TIME)) * 1000)
	{
		return;
	}
	big = n[0] > n[1] ? TEAM_AXIS : TEAM_ALLIES;
	if (!s_hm.unevenTold)
	{
		s_hm.unevenTold = 1;
		trap_SendServerCommand(-1, va("cpm \"%s\"", big == TEAM_AXIS
		                              ? vg_Tr("Teams %d : %d - the next Axis player who dies helps the Allies", n[0], n[1])
		                              : vg_Tr("Teams %d : %d - the next Allied player who dies helps the Axis", n[0], n[1])));
	}
	for (i = 0; i < level.maxclients; i++)
	{
		ent = &g_entities[i];
		if (!ent->inuse || !ent->client || ent->client->pers.connected != CON_CONNECTED || (int)ent->client->sess.sessionTeam != big
		    /* bots carry the referee mark, too */
		    || (ent->client->sess.referee && !(ent->r.svFlags & SVF_BOT)) || vg_HM_Player(ent)->moved)
		{
			continue;
		}
		/* Dead, or so shortly ago that he has not done anything yet: with
		 * vg_fun_instantspawn he is back in the same frame. */
		if (ent->health > 0 && !(ent->client->ps.pm_flags & PMF_LIMBO)
		    && (!vg_HM_Player(ent)->died || level.time - vg_HM_Player(ent)->died > 300))
		{
			continue;
		}
		if (best < 0 || ent->client->pers.enterTime > level.clients[best].pers.enterTime)
		{
			best = i;
		}
	}
	if (best < 0)
	{
		return;
	}
	ent                      = &g_entities[best];
	vg_HM_Player(ent)->moved = 1;
	s_hm.unevenSince         = level.time;   /* time for the next one, if needed */
	s_hm.unevenTold          = 0;
	/* The server's own command: it keeps class and weapon. */
	trap_SendConsoleCommand(EXEC_APPEND, va("forceteam %d %s\n", best, big == TEAM_AXIS ? "b" : "r"));
	trap_SendServerCommand(-1, va("cpm \"%s\"", big == TEAM_AXIS
	                              ? vg_Tr("%s^7 plays for the Allies now, to even the teams", ent->client->pers.netname)
	                              : vg_Tr("%s^7 plays for the Axis now, to even the teams", ent->client->pers.netname)));
	G_LogPrintf("vg_house: balance moved client %d (%d:%d)\n", best, n[0], n[1]);
}

/* ------------------------------------------------------------------ */
/* Chat shortcuts                                                      */
/* ------------------------------------------------------------------ */

static const char *vg_HM_Shortcut(void *ctx, char letter)
{
	static char buf[MAX_NETNAME + 16];
	gentity_t   *ent = (gentity_t *)ctx;
	gclient_t   *cl  = ent->client;
	int         w    = cl->ps.weapon, other = -1;
	qboolean    alive;

	alive  = (vg_HM_Team(ent) && ent->health > 0 && !(cl->ps.pm_flags & PMF_LIMBO)) ? qtrue : qfalse;
	buf[0] = 0;
	switch (letter)
	{
	case 'h':
		return va("%d", alive ? ent->health : 0);
	case 'a':
		if (!alive || !IS_VALID_WEAPON(w) || !GetWeaponTableData(w)->useAmmo)
		{
			return "-";
		}
		return GetWeaponTableData(w)->useClip
		       ? va("%d/%d", cl->ps.ammoclip[GetWeaponTableData(w)->clipIndex], cl->ps.ammo[GetWeaponTableData(w)->ammoIndex])
		       : va("%d", cl->ps.ammoclip[GetWeaponTableData(w)->clipIndex] + cl->ps.ammo[GetWeaponTableData(w)->ammoIndex]);
	case 'w':
		return alive && IS_VALID_WEAPON(w) && GetWeaponTableData(w)->indexWeaponStat < WS_MAX
		       ? aWeaponInfo[GetWeaponTableData(w)->indexWeaponStat].pszName : "-";
	case 'c':
		return vg_HM_Team(ent) ? BG_ClassnameForNumber(cl->sess.playerType) : "-";
	case 'l':
		return vg_HM_Team(ent) ? BG_GetLocationString(ent->r.currentOrigin[0], ent->r.currentOrigin[1]) : "-";
	case 'k':
		other = cl->pers.lastkiller_client;
		break;
	case 'v':
		other = cl->pers.lastkilled_client;
		break;
	case 'n':
		return cl->pers.netname;
	default:
		return NULL;   /* no shortcut: [x] stays [x] */
	}
	if (other < 0 || other >= level.maxclients || level.clients[other].pers.connected != CON_CONNECTED)
	{
		return "-";
	}
	Com_sprintf(buf, sizeof(buf), "%s^7", level.clients[other].pers.netname);
	return buf;
}

void vg_House_Shortcuts(gentity_t *ent, char *text, int size)
{
	if (ent && ent->client && strchr(text, '['))
	{
		vg_HS_Shortcuts(text, size, vg_HM_Shortcut, ent);
	}
}

/* ------------------------------------------------------------------ */
/* Votes, mines                                                        */
/* ------------------------------------------------------------------ */

qboolean vg_House_TimelimitOk(gentity_t *ent, const char *minutes)
{
	int max = vg_House(VG_HS_VOTE_TIMELIMIT_MAX);

	/* 0 minutes = no limit at all, which is more than any limit. */
	if (max <= 0 || (Q_atof(minutes) > 0 && Q_atof(minutes) <= (float)max))
	{
		return qtrue;
	}
	if (ent)
	{
		trap_SendServerCommand(ent - g_entities, va("print \"%s\n\"", vg_Tr("The time limit can be voted from 1 to %d minutes here", max)));
	}
	return qfalse;
}

qboolean vg_House_MineCharge(const gentity_t *owner, const gentity_t *taker)
{
	return vg_HS_MineCharge(vg_House(VG_HS_MINE_CHARGE), owner == taker) ? qtrue : qfalse;
}

/* ------------------------------------------------------------------ */
/* Every frame                                                         */
/* ------------------------------------------------------------------ */

/** @brief vg_empty_exec: once, some minutes after the last player left. */
static void vg_HM_Empty(void)
{
	int i, people = 0;

	for (i = 0; i < level.maxclients; i++)
	{
		people += level.clients[i].pers.connected != CON_DISCONNECTED && !(g_entities[i].r.svFlags & SVF_BOT);
	}
	if (people)
	{
		s_hm.emptySince = 0;
		if (trap_Cvar_VariableIntegerValue(VG_EMPTY_CVAR))
		{
			trap_Cvar_Set(VG_EMPTY_CVAR, "0");
		}
		return;
	}
	if (vg_House(VG_HS_EMPTY_TIME) <= 0 || !vg_House_Text(VG_HS_EMPTY_EXEC)[0] || trap_Cvar_VariableIntegerValue(VG_EMPTY_CVAR))
	{
		s_hm.emptySince = 0;
		return;
	}
	if (!s_hm.emptySince)
	{
		s_hm.emptySince = level.time;
	}
	if (level.time - s_hm.emptySince < vg_House(VG_HS_EMPTY_TIME) * 60000)
	{
		return;
	}
	/* First the mark, then the command: it may restart the map. */
	trap_Cvar_Set(VG_EMPTY_CVAR, "1");
	s_hm.emptySince = 0;
	G_Printf("vg_empty_exec: nobody here for %d min, running: %s\n", vg_House(VG_HS_EMPTY_TIME), vg_House_Text(VG_HS_EMPTY_EXEC));
	trap_SendConsoleCommand(EXEC_APPEND, va("%s\n", vg_House_Text(VG_HS_EMPTY_EXEC)));
}

static void vg_HM_Watch(gentity_t *ent, vg_houseMore_t *p)
{
	int team = vg_HM_Team(ent);

	if (team && team != p->team)
	{
		/* The first team he joins is no change. */
		p->changed = p->team ? level.time : 0;
		p->team    = team;
	}
	/* Dead or waiting for the spawn: nobody can be busy there. */
	if (!team || ent->health <= 0 || (ent->client->ps.pm_flags & PMF_LIMBO) || !VectorCompare(p->look, ent->client->ps.viewangles)
	    || Distance(p->at, ent->client->ps.origin) > 24.0f || (ent->client->buttons & (BUTTON_ATTACK | BUTTON_ACTIVATE)))
	{
		p->idleSince = level.time;
	}
	VectorCopy(ent->client->ps.viewangles, p->look);
	VectorCopy(ent->client->ps.origin, p->at);
}

/* How long after the start of the round somebody may still come out of the
 * loading screen and hear the start sound. */
#define VG_START_SOUND_LATE 45000

/**
 * @brief vg_start_sound, to each player when he is really there
 *
 * One sound for all half a second into the round was lost after a map change
 * without warmup: everybody was still loading the map.
 */
static void vg_HM_StartSound(void)
{
	int i;

	if (!s_hm.soundIndex || g_gamestate.integer != GS_PLAYING || level.time - level.startTime > VG_START_SOUND_LATE)
	{
		return;
	}
	for (i = 0; i < level.numConnectedClients; i++)
	{
		int       num = level.sortedClients[i];
		gentity_t *ent = &g_entities[num];

		if (!s_hm.soundHeard[num] && ent->client->pers.connected == CON_CONNECTED && !(ent->r.svFlags & SVF_BOT)
		    && level.time - ent->client->pers.enterTime >= 500 && level.time - level.startTime >= 500)
		{
			s_hm.soundHeard[num] = 1;
			G_ClientSound(ent, s_hm.soundIndex);
		}
	}
}

void vg_HouseMore_Frame(void)
{
	int i;

	vg_HM_StartSound();
	if (level.intermissiontime && !s_hm.lastTold)
	{
		s_hm.lastTold = 1;
		if (vg_House(VG_HS_LASTKILL) && s_hm.lastKiller[0])
		{
			trap_SendServerCommand(-1, va("chat \"%s\" -1", vg_Tr("^3Last kill of the round:^7 %s^7 killed %s", s_hm.lastKiller, s_hm.lastVictim)));
			G_LogPrintf("vg_house: last kill: %s\\%s\\%s\n", s_hm.lastKiller, s_hm.lastVictim, GetMODTableData(s_hm.lastMod)->modName);
		}
	}
	if (level.time < s_hm.nextSecond && s_hm.nextSecond - level.time <= 1000)
	{
		/* Not a second later: with vg_fun_instantspawn he is back by then. */
		if (s_hm.died && !level.intermissiontime && level.match_pause == PAUSE_NONE)
		{
			vg_HM_Balance();
		}
		s_hm.died = 0;
		return;
	}
	s_hm.died       = 0;
	s_hm.nextSecond = level.time + 1000;
	vg_HM_Empty();
	if (level.intermissiontime || level.match_pause != PAUSE_NONE)
	{
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *ent = &g_entities[i];

		if (ent->inuse && ent->client && ent->client->pers.connected == CON_CONNECTED)
		{
			vg_HM_Watch(ent, vg_HM_Player(ent));
		}
	}
	vg_HM_Balance();
}
