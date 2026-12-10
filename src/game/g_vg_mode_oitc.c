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
 * g_vg_mode_oitc.c — the game mode One in the Chamber (vg_mode oitc),
 * qagame side. Owner decision 2026-12-08: the Lua example
 * (etmain/lua/modes/example_oitc.lua, v0.21.0) becomes a built-in mode
 * (v0.22.0) - same gameplay, without the limits of the Lua version
 * (team edition only, a 500 ms poll against reserve ammo, no HUD of
 * its own beyond two text lines, bots holding the empty pistol).
 *
 * Rules in one paragraph (long form: docs/GAME_MODES.md "One in the
 * Chamber", the why of every rule: bg_vg_oitc.h)
 * -------------------------------------------------------------------
 * Free-for-all rounds. Countdown (everybody spawns, no damage between
 * players), then the round: the knife plus one pistol with _bullets
 * bullets (default 1) and no reserve; a pistol hit kills (_headshot 1:
 * only a head hit); a kill puts _refund bullets back (default 1). Each
 * player has _lives lives (default 3); without lives he spectates
 * until the round ends. The last one standing wins the round; when the
 * clock runs out the most lives left, then the most kills, win. The
 * hurry-up of Last Man Standing ends rounds of campers and team-mate
 * showdowns.
 *
 * What lives where
 * ----------------
 * bg_vg_lms.c    the round machine, the life rules and the hurry-up
 *                damage - REUSED, not copied (vg_LMS_Step and friends
 *                drive this mode's own vg_lms_round_t);
 * bg_vg_oitc.c   what this mode adds: settings, pistol word, refund,
 *                one-hit rule, clock winner, "vgo" configstring;
 * this file      the glue: settings cache, loadout and weapon lock,
 *                who is still in, refund on a kill, the framework
 *                hooks, XP, messages, games.log lines, Omni-bot;
 * cg_vg_oitc.c   the HUD lines, the round banner, the map result.
 *
 * Players are tracked like in Last Man Standing: the per-frame walk
 * (vg_OITC_TrackPlayers) looks at every player's real state, so a
 * death by any cause (pistol, knife, fall, /kill, hurry-up, !slap)
 * costs a life the same way; player_die only credits the kill.
 *
 * Idle rule of the framework: every hook below is a no-op (one integer
 * test of s_oitc.r.phase) while the round machine is OFF.
 *
 * Clean-room: our own rules and code; no other mod's "One in the
 * Chamber" was looked at.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "g_vg_botstate.h"   /* Omni-bot balancing off while the mode runs (shared with Duel) */
#include "bg_vg_oitc.h"
#include "bg_vg_lms.h"       /* the reused round machine and life rules */
#include "bg_vg_i18n.h"      /* vg_Tr / vg_TrStr / VG_N_: player texts (docs/I18N.md) */
#ifdef FEATURE_OMNIBOT
#include "g_etbot_interface.h"   /* Bot_Event_*: bots learn that a weapon went away */
#endif

/* g_client.c: not in g_local.h (the stock code only calls it there);
 * the loadout hands the pistol out the same way Gun Game does. */
void AddWeaponToPlayer(gclient_t *client, weapon_t weapon, int ammo, int ammoclip, qboolean setcurrent);

/* How often the settings are re-read (ms of level time): the cache
 * every mode uses (vg_Fun_GetInt is a registry walk plus a map
 * settings lookup, and the hooks run per client per frame). */
#define VG_OITC_READ_MS 250

/* How often Omni-bot's balancing is checked (ms), like Duel. */
#define VG_OITC_BOTS_MS 1000

/* The CVAR_TEMP that remembers Omni-bot's balanceteams value while the
 * mode runs ("" = not managing), mirrored into a state file by
 * g_vg_botstate.c so a killed server gets it back. */
#define VG_OITC_BOTSTATE "vg_oitc_botstate"

/* Per-player state, indexed by client slot; cleared when the slot is
 * freed and at every map start. */
typedef struct
{
	int st;          /* VG_LMS_ST_* in the running round                     */
	int lives;       /* lives left AFTER the current one                     */
	int since;       /* level time WAITING began, 0 = spawn now              */
	int kills;       /* kills this round                                     */
	int xp;          /* XP from the mode this round                          */
	int refunds;     /* bullets given back this round (log)                  */
	int roundWins;   /* rounds won on this map                               */
	int lastTeam;    /* team at the last frame (1/2, 0 = none)               */
	int outAt;       /* seconds into the round he was out, 0 = survived      */
	int pistol;      /* weapon_t of the pistol handed out this life, 0 none  */
	int clip;        /* bullets the mode allows in that pistol right now     */
} vg_oitc_client_t;

static struct
{
	vg_lms_round_t   r;              /* Last Man Standing's machine, our own instance */
	vg_oitc_client_t cl[MAX_CLIENTS];
	int              set[VG_OITC_NUM_SETTINGS];
	int              lastRead;
	int              left;           /* players still in (last count)                 */
	int              leftAxis;
	int              leftAllies;
	int              total;          /* players at the round start                    */
	int              winnerSlot;     /* winner of the last round, -1                  */
	int              timeWinner;     /* the clock's winner, set right before EndNow   */
	/* Map totals for the framework's VG_Mode stats line. */
	int              totalKills;
	int              totalRefunds;
	int              draws;
	int              hurryRounds;
	int              nextBotCheck;
	char             cs[256];        /* packed "vgo"                                  */
	/* The intermission after a map of this mode: the mode is OFF there,
	 * but cgame still shows the map leader. */
	int              mapEndShown;
	int              mapEndLeader;
} s_oitc;

static vmCvar_t vg_oitc_botstate;

/* ------------------------------------------------------------------ */
/* Settings and small helpers                                         */
/* ------------------------------------------------------------------ */

static int vg_OITC_Get(int i)
{
	if (!s_oitc.lastRead || level.time - s_oitc.lastRead >= VG_OITC_READ_MS || level.time < s_oitc.lastRead)
	{
		int k;

		for (k = 0; k < VG_OITC_NUM_SETTINGS; k++)
		{
			const vg_oitc_setting_def_t *d = vg_OITC_Setting(k);

			s_oitc.set[k] = vg_OITC_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		s_oitc.lastRead = level.time ? level.time : 1;
	}
	return s_oitc.set[i];
}

/** The pistol word (VG_OITC_W_*), read when a loadout is handed out. */
static int vg_OITC_WeaponSetting(void)
{
	char word[32];

	vg_Fun_GetString(VG_OITC_CVAR_WEAPON, VG_OITC_DEF_WEAPON, word, sizeof(word));
	return vg_OITC_WeaponWord(word);
}

static void vg_OITC_RegisterCvars(void)
{
	int i;

	/* Through the fun registry: archived, shown by vg_status, cup
	 * servers read the cup default, a map's .vgfun can set them
	 * (whitelist in g_vg_funmap_core.c). */
	for (i = 0; i < VG_OITC_NUM_SETTINGS; i++)
	{
		const vg_oitc_setting_def_t *d = vg_OITC_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	vg_Fun_RegisterCvar(VG_OITC_CVAR_WEAPON, VG_OITC_DEF_WEAPON, CVAR_ARCHIVE);
	trap_Cvar_Register(&vg_oitc_botstate, VG_OITC_BOTSTATE, "", CVAR_TEMP);
	/* A fresh server process after a kill mid-mode: take the saved
	 * Omni-bot value back from the state file (g_vg_botstate.c). */
	vg_BotState_Recover("oitc", VG_OITC_BOTSTATE, vg_oitc_botstate.string);
}

static void vg_OITC_Init(void)
{
	/* qagame stays loaded over a map change: every map (and every
	 * map_restart) starts clean. */
	Com_Memset(&s_oitc, 0, sizeof(s_oitc));
	vg_LMS_Reset(&s_oitc.r);
	s_oitc.winnerSlot   = -1;
	s_oitc.timeWinner   = -1;
	s_oitc.mapEndLeader = -1;
}

/** 1 Axis, 2 Allies, 0 otherwise (spectators, connecting). */
static int vg_OITC_Team(const gentity_t *e)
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

static int vg_OITC_IsBot(const gentity_t *e)
{
	return (e->r.svFlags & SVF_BOT) ? 1 : 0;
}

static int vg_OITC_Alive(const gentity_t *e)
{
	return e->client && e->health > 0 && !(e->client->ps.pm_flags & PMF_LIMBO) && e->client->ps.pm_type != PM_DEAD;
}

static int vg_OITC_InLimbo(const gentity_t *e)
{
	return e->client && (e->client->ps.pm_flags & PMF_LIMBO);
}

/** Should the mode run rounds now? */
static int vg_OITC_Active(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_OITC_MODE_NAME)
	       && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       /* The stock LMS gametype has its own rounds: refused by the
	        * framework flag too, this is the belt to those braces. */
	       && g_gametype.integer != GT_WOLF_LMS;
}

/** Does the mode hand out its loadout (and lock it) right now? */
static int vg_OITC_Armed(void)
{
	return s_oitc.r.phase == VG_LMS_PH_PREP || s_oitc.r.phase == VG_LMS_PH_PLAY || s_oitc.r.phase == VG_LMS_PH_END;
}

/** Seconds since the round (PLAY) began. */
static int vg_OITC_RoundSecs(void)
{
	return s_oitc.r.roundStart ? (level.time - s_oitc.r.roundStart) / 1000 : 0;
}

static void vg_OITC_Xp(int slot, int xp, const char *why)
{
	if (xp <= 0 || slot < 0 || slot >= MAX_CLIENTS || !g_entities[slot].client)
	{
		return;
	}
	/* Battle sense, like every other mode's reward: a weapon skill
	 * would only raise a pistol skill nobody can use here, and Light
	 * Weapons level 4 would hand out the akimbo pistols. */
	G_AddSkillPoints(&g_entities[slot], SK_BATTLE_SENSE, (float)xp, why);
	s_oitc.cl[slot].xp += xp;
}

/** Fresh spawn for a team player (countdown, mode end). */
static void vg_OITC_Respawn(gentity_t *ent)
{
	if (vg_OITC_Alive(ent))
	{
		/* Alive: the stock respawn path without a death (new spawn
		 * point, loadout, full health). */
		ClientSpawn(ent, qfalse, qfalse, qtrue, qtrue);
	}
	else if (!vg_OITC_InLimbo(ent))
	{
		/* Wounded: to limbo; the spawn rule brings him back next frame. */
		limbo(ent, qfalse);
	}
}

/* ------------------------------------------------------------------ */
/* Loadout and weapon lock                                            */
/* ------------------------------------------------------------------ */

/** The weapon_t of the pistol this player gets (vg_mode_oitc_weapon). */
static weapon_t vg_OITC_PistolW(const gentity_t *ent)
{
	return vg_OITC_PistolFor(vg_OITC_WeaponSetting(), vg_OITC_Team(ent)) == VG_OITC_W_COLT ? WP_COLT : WP_LUGER;
}

/** Is w either team's knife? */
static int vg_OITC_IsKnifeW(int w)
{
	return w == WP_KNIFE || w == WP_KNIFE_KABAR;
}

/** Is w the pistol of this life or its silenced twin (covert ops)? */
static int vg_OITC_IsPistolW(const vg_oitc_client_t *c, int w)
{
	return c->pistol > WP_NONE && (w == c->pistol || w == GetWeaponTableData((weapon_t)c->pistol)->weapAlts);
}

/** What a means of death is for the one-hit rule (VG_OITC_HIT_*). */
static int vg_OITC_HitKind(int mod)
{
	switch (mod)
	{
	case MOD_LUGER:
	case MOD_COLT:
	case MOD_SILENCER:
	case MOD_SILENCED_COLT:
		return VG_OITC_HIT_PISTOL;
	case MOD_KNIFE:
	case MOD_KNIFE_KABAR:   /* the Allied knife has its own means of death */
	case MOD_BACKSTAB:      /* a stab in the back (kills anyway)          */
		return VG_OITC_HIT_KNIFE;
	default:
		return VG_OITC_HIT_OTHER;
	}
}

/** Take one weapon bit away again and tell Omni-bot. */
static void vg_OITC_Take(gclient_t *client, weapon_t w)
{
	if (w == WP_NONE || !COM_BitCheck(client->ps.weapons, w))
	{
		return;
	}
	COM_BitClear(client->ps.weapons, w);
#ifdef FEATURE_OMNIBOT
	Bot_Event_RemoveWeapon(client->ps.clientNum, Bot_WeaponGameToBot(w));
#endif
}

/**
 * @brief The loadout (SetWolfSpawnWeapons has cleared everything and
 *        given the class knife): the knife stays unless _knife 0, the
 *        pistol comes with _bullets in the clip and nothing in reserve.
 *        AddWeaponToPlayer adds the skill's extra spawn magazines
 *        (Light Weapons), so the ammo is set again afterwards.
 */
static void vg_OITC_Equip(gentity_t *ent)
{
	gclient_t        *client = ent->client;
	vg_oitc_client_t *c      = &s_oitc.cl[ent - g_entities];
	weapon_t         w       = vg_OITC_PistolW(ent);
	int              bullets = vg_OITC_Get(VG_OITC_BULLETS);
	int              i;

	if (vg_OITC_Get(VG_OITC_KNIFE) == VG_OITC_KNIFE_OFF)
	{
		vg_OITC_Take(client, WP_KNIFE);
		vg_OITC_Take(client, WP_KNIFE_KABAR);
	}
	AddWeaponToPlayer(client, w, 0, bullets, qtrue);
	for (i = 0; i < MAX_WEAPONS; i++)
	{
		client->ps.ammo[i] = 0;   /* no reserve at all: one chamber */
	}
	client->ps.ammoclip[GetWeaponTableData(w)->clipIndex] = bullets;
	client->ps.weapon                                       = w;
	c->pistol                                               = w;
	c->clip                                                 = bullets;
}

/**
 * @brief Once per frame per living player while the loadout applies:
 *        the weapon lock and the bullet count.
 *
 *  - Anything but the knife (unless _knife 0) and the pistol goes away
 *    again: every other fun feature that hands out weapons (pick-any,
 *    trip mines, class steal, Lua) is covered without hooking each of
 *    them; pickups are blocked earlier by canPickupWeapon.
 *  - The reserve stays empty and the clip never holds more than the
 *    mode allows (c->clip): it follows the clip down when a bullet is
 *    fired and only the refund raises it. So no ammo source - a field
 *    ops pack of a weapon war, the "ammo" insanity switch, an admin's
 *    give - can load a second bullet. The Lua example could only poll
 *    the reserve twice a second; this runs every frame.
 */
static void vg_OITC_Lock(gentity_t *ent)
{
	gclient_t        *client = ent->client;
	vg_oitc_client_t *c      = &s_oitc.cl[ent - g_entities];
	int              knife   = vg_OITC_Get(VG_OITC_KNIFE) != VG_OITC_KNIFE_OFF;
	int              w, held = 0, ci, ai;

	if (c->pistol <= WP_NONE)
	{
		return;   /* spawned before the mode armed: the next countdown equips him */
	}
	for (w = WP_KNIFE; w < WP_NUM_WEAPONS; w++)
	{
		if (!COM_BitCheck(client->ps.weapons, w))
		{
			continue;
		}
		if ((knife && vg_OITC_IsKnifeW(w)) || vg_OITC_IsPistolW(c, w))
		{
			continue;
		}
		vg_OITC_Take(client, (weapon_t)w);
		if (client->ps.weapon == w)
		{
			held = 1;
		}
	}
	if (held)
	{
		client->ps.weapon = (weapon_t)c->pistol;
		G_AddEvent(ent, EV_WEAPONSWITCHED, 0);
	}
	ci = GetWeaponTableData((weapon_t)c->pistol)->clipIndex;
	ai = GetWeaponTableData((weapon_t)c->pistol)->ammoIndex;
	client->ps.ammo[ai] = 0;
	if (client->ps.ammoclip[ci] < c->clip)
	{
		c->clip = client->ps.ammoclip[ci] > 0 ? client->ps.ammoclip[ci] : 0;   /* fired */
	}
	else if (client->ps.ammoclip[ci] > c->clip)
	{
		client->ps.ammoclip[ci] = c->clip;   /* loaded from somewhere else */
	}
}

/* ------------------------------------------------------------------ */
/* Round events                                                       */
/* ------------------------------------------------------------------ */

static void vg_OITC_ClearRoundState(void)
{
	int i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		vg_oitc_client_t *c = &s_oitc.cl[i];

		c->st      = VG_LMS_ST_NONE;
		c->lives   = 0;
		c->since   = 0;
		c->kills   = 0;
		c->xp      = 0;
		c->refunds = 0;
		c->outAt   = 0;
	}
	s_oitc.left       = 0;
	s_oitc.leftAxis   = 0;
	s_oitc.leftAllies = 0;
	s_oitc.total      = 0;
}

static void vg_OITC_OnBegin(void)
{
	G_LogPrintf("VG_OITC: begin lives=%d bullets=%d refund=%d knife=%d headshot=%d weapon=%s roundtime=%d hurryup=%d rounds=%d\n",
	            vg_OITC_Get(VG_OITC_LIVES), vg_OITC_Get(VG_OITC_BULLETS), vg_OITC_Get(VG_OITC_REFUND), vg_OITC_Get(VG_OITC_KNIFE),
	            vg_OITC_Get(VG_OITC_HEADSHOT), vg_OITC_WeaponName(vg_OITC_WeaponSetting()), vg_OITC_Get(VG_OITC_ROUNDTIME),
	            vg_OITC_Get(VG_OITC_HURRYUP), vg_OITC_Get(VG_OITC_ROUNDS));
	trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3One in the Chamber^7 is on: the first round starts soon")));
}

/** The countdown begins: everybody gets a fresh spawn with the loadout. */
static void vg_OITC_OnPrep(void)
{
	int i;

	vg_OITC_ClearRoundState();
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		s_oitc.cl[i].lastTeam = vg_OITC_Team(e);
		if (s_oitc.cl[i].lastTeam)
		{
			vg_OITC_Respawn(e);
		}
	}
	trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3One in the Chamber:^7 round %d starts in %d seconds - %d lives, every man for himself",
	                                                    s_oitc.r.round + 1, vg_OITC_Get(VG_OITC_PREPTIME), vg_OITC_Get(VG_OITC_LIVES))));
}

static void vg_OITC_OnRoundStart(void)
{
	int        i, lives = vg_OITC_Get(VG_OITC_LIVES);
	const char *fight;

	fight = vg_OITC_Get(VG_OITC_HEADSHOT)
	        ? vg_Tr("^3FIGHT!^7 Only a pistol head hit kills. %d lives this round", lives)
	        : vg_Tr("^3FIGHT!^7 A pistol hit kills. %d lives this round", lives);
	s_oitc.total = 0;
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t        *e = &g_entities[i];
		vg_oitc_client_t *c = &s_oitc.cl[i];

		c->lastTeam = vg_OITC_Team(e);
		if (!c->lastTeam)
		{
			continue;
		}
		/* Everybody on a team plays this round. One still in limbo (he
		 * joined in the last second of the countdown) spawns at once
		 * with his first life (WAITING, since 0). */
		c->lives = lives - 1;
		c->st    = vg_OITC_Alive(e) ? VG_LMS_ST_STANDING : VG_LMS_ST_WAITING;
		c->since = 0;
		s_oitc.total++;
		trap_SendServerCommand(i, va("cp \"%s\" 1", fight));
	}
	s_oitc.left = s_oitc.total;
	G_LogPrintf("VG_OITC: round=%d start players=%d lives=%d roundtime=%d\n", s_oitc.r.round, s_oitc.total, lives,
	            vg_OITC_Get(VG_OITC_ROUNDTIME));
}

/** The map leader: most round wins, -1 on a tie or none. */
static int vg_OITC_MapLeader(void)
{
	int i, best = -1, tie = 0;

	for (i = 0; i < level.maxclients; i++)
	{
		if (!g_entities[i].client || s_oitc.cl[i].roundWins <= 0)
		{
			continue;
		}
		if (best < 0 || s_oitc.cl[i].roundWins > s_oitc.cl[best].roundWins)
		{
			best = i;
			tie  = 0;
		}
		else if (s_oitc.cl[i].roundWins == s_oitc.cl[best].roundWins)
		{
			tie = 1;
		}
	}
	return tie ? -1 : best;
}

static void vg_OITC_OnRoundEnd(void)
{
	int i, secs = vg_OITC_RoundSecs(), win = s_oitc.r.winner, survivors = 0, best = -1;

	s_oitc.winnerSlot = -1;
	if (win == VG_LMS_WIN_PLAYER)
	{
		if (s_oitc.r.reason == VG_LMS_R_TIME || s_oitc.r.reason == VG_LMS_R_MAPTIME)
		{
			/* Several survivors: the clock's ranking named the winner. */
			s_oitc.winnerSlot = s_oitc.timeWinner;
		}
		else
		{
			/* The last one standing. */
			for (i = 0; i < level.maxclients; i++)
			{
				if (vg_LMS_Counts(s_oitc.cl[i].st) && vg_OITC_Team(&g_entities[i]))
				{
					s_oitc.winnerSlot = i;
				}
			}
		}
	}
	s_oitc.timeWinner = -1;
	for (i = 0; i < level.maxclients; i++)
	{
		vg_oitc_client_t *c = &s_oitc.cl[i];

		if (c->st == VG_LMS_ST_NONE || !vg_OITC_Team(&g_entities[i]))
		{
			continue;
		}
		if (vg_LMS_Counts(c->st))
		{
			survivors++;
		}
		if (c->kills > 0 && (best < 0 || c->kills > s_oitc.cl[best].kills))
		{
			best = i;
		}
	}
	if (s_oitc.winnerSlot >= 0)
	{
		s_oitc.cl[s_oitc.winnerSlot].roundWins++;
		/* VG_N_: the XP popup reason is translated by the client
		 * (cg_popupmessages.c CG_PMXPReason). */
		vg_OITC_Xp(s_oitc.winnerSlot, vg_OITC_Get(VG_OITC_XP_WIN), VG_N_("one in the chamber round won"));
	}
	else if (win == VG_LMS_WIN_DRAW || win == VG_LMS_WIN_PLAYER)
	{
		/* A clock end without a single best player is a draw too. */
		win               = VG_LMS_WIN_DRAW;
		s_oitc.r.winner   = VG_LMS_WIN_DRAW;
		s_oitc.draws++;
	}

	G_LogPrintf("VG_OITC: round=%d end winner=%s reason=%s winnerclient=%d players=%d survivors=%d duration=%d\n",
	            s_oitc.r.round, vg_LMS_WinWord(win), vg_LMS_ReasonWord(s_oitc.r.reason), s_oitc.winnerSlot, s_oitc.total,
	            survivors, secs);
	/* One score line per participant: the stats shipper sums these per
	 * player (slot -> guid via the VG_Player lines). "lives" = lives
	 * left at the end (the current one included, 0 = out), "alive" =
	 * seconds he stayed in the round. */
	for (i = 0; i < level.maxclients; i++)
	{
		vg_oitc_client_t *c = &s_oitc.cl[i];

		if (c->st == VG_LMS_ST_NONE || !vg_OITC_Team(&g_entities[i]))
		{
			continue;
		}
		G_LogPrintf("VG_OITC: round=%d score client=%d kills=%d lives=%d alive=%d survived=%d refunds=%d xp=%d\n",
		            s_oitc.r.round, i, c->kills, vg_LMS_Counts(c->st) ? c->lives + 1 : 0, c->outAt ? c->outAt : secs,
		            vg_LMS_Counts(c->st) ? 1 : 0, c->refunds, c->xp);
	}

	if (s_oitc.winnerSlot >= 0)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3One in the Chamber:^7 %s^7 wins round %d",
		                                                      g_entities[s_oitc.winnerSlot].client->pers.netname, s_oitc.r.round)));
	}
	else if (win == VG_LMS_WIN_DRAW)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3One in the Chamber:^7 round %d is a draw", s_oitc.r.round)));
	}
	else
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3One in the Chamber:^7 round %d was cancelled", s_oitc.r.round)));
	}
	if (best >= 0)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3One in the Chamber:^7 most kills: %s^7 with %d",
		                                                      g_entities[best].client->pers.netname, s_oitc.cl[best].kills)));
	}
}

static void vg_OITC_OnStop(void)
{
	int i;

	G_LogPrintf("VG_OITC: stop rounds=%d kills=%d draws=%d\n", s_oitc.r.round, s_oitc.totalKills, s_oitc.draws);
	/* The map ends: keep what the intermission screen shows. */
	s_oitc.mapEndShown  = (level.intermissiontime && s_oitc.r.round > 0) ? 1 : 0;
	s_oitc.mapEndLeader = vg_OITC_MapLeader();

	/* Switched off during play: everybody standing gets a fresh, normal
	 * spawn (a one-bullet pistol must not stay into the normal game);
	 * the ones in limbo come back with the stock reinforcement waves. */
	if (g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];

			s_oitc.cl[i].pistol = WP_NONE;
			if (vg_OITC_Team(e) && vg_OITC_Alive(e))
			{
				ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
			}
		}
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3One in the Chamber^7 is over: normal game rules again")));
	}
	vg_OITC_ClearRoundState();
}

/* ------------------------------------------------------------------ */
/* Who is still in                                                    */
/* ------------------------------------------------------------------ */

/** A life is gone: WAITING (respawn later) or OUT (spectate), to limbo. */
static void vg_OITC_LifeLost(int slot, const char *why)
{
	gentity_t        *e = &g_entities[slot];
	vg_oitc_client_t *c = &s_oitc.cl[slot];

	/* Free-for-all: nobody revives a rival, the life goes at once
	 * (vg_LMS_OnDown with teams 0 never answers DOWNED). */
	c->st = vg_LMS_OnDown(0, 0, 0, c->lives);
	if (c->st == VG_LMS_ST_WAITING)
	{
		c->lives--;
		c->since = level.time ? level.time : 1;
		G_LogPrintf("VG_OITC: round=%d life client=%d left=%d why=%s t=%d\n", s_oitc.r.round, slot, c->lives + 1, why,
		            vg_OITC_RoundSecs());
		/* The same msgid as Last Man Standing: one translation. */
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("You lost a life: ^3%d^7 left, back in %d s", c->lives + 1,
		                                                      vg_OITC_Get(VG_OITC_RESPAWN))));
	}
	else
	{
		c->outAt = vg_OITC_RoundSecs() > 0 ? vg_OITC_RoundSecs() : 1;
		G_LogPrintf("VG_OITC: round=%d out client=%d why=%s t=%d\n", s_oitc.r.round, slot, why, vg_OITC_RoundSecs());
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("You are ^1OUT^7: spectate until the round ends")));
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3One in the Chamber:^7 %s^7 is out of lives", e->client->pers.netname)));
	}
	/* To limbo at once: the body stays as a corpse, the player watches
	 * the others (the stock limbo camera), and no medic revives a life
	 * the round already took. */
	if (!vg_OITC_InLimbo(e))
	{
		limbo(e, qtrue);
	}
}

/**
 * @brief Per frame during PLAY: deaths, respawns, leavers, then the
 *        counts for the round machine.
 */
static void vg_OITC_TrackPlayers(void)
{
	int i;

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t        *e = &g_entities[i];
		vg_oitc_client_t *c = &s_oitc.cl[i];
		int              t  = vg_OITC_Team(e);

		if (c->st != VG_LMS_ST_NONE && c->st != VG_LMS_ST_OUT && t != c->lastTeam)
		{
			/* Went to the spectators (or switched while dead): out of
			 * this round. */
			G_LogPrintf("VG_OITC: round=%d left client=%d\n", s_oitc.r.round, i);
			c->st    = VG_LMS_ST_OUT;
			c->outAt = vg_OITC_RoundSecs() > 0 ? vg_OITC_RoundSecs() : 1;
		}
		c->lastTeam = t;
		if (!t)
		{
			continue;
		}
		if (c->st == VG_LMS_ST_STANDING && !vg_OITC_Alive(e))
		{
			vg_OITC_LifeLost(i, "down");
		}
		else if (c->st == VG_LMS_ST_WAITING && vg_OITC_Alive(e))
		{
			c->st = VG_LMS_ST_STANDING;   /* the spawn rule brought him back */
		}
	}
	s_oitc.left       = 0;
	s_oitc.leftAxis   = 0;
	s_oitc.leftAllies = 0;
	for (i = 0; i < level.maxclients; i++)
	{
		int t = vg_OITC_Team(&g_entities[i]);

		if (!t || !vg_LMS_Counts(s_oitc.cl[i].st))
		{
			continue;
		}
		s_oitc.left++;
		if (t == VG_LMS_TEAM_AXIS)
		{
			s_oitc.leftAxis++;
		}
		else
		{
			s_oitc.leftAllies++;
		}
	}
}

/**
 * @brief The clock's winner (bg_vg_oitc.c vg_OITC_TimeWinner): most
 *        lives left among the players still in, then most kills.
 */
static int vg_OITC_ClockWinner(void)
{
	vg_oitc_rank_t p[MAX_CLIENTS];
	int            i, n = 0;

	for (i = 0; i < level.maxclients; i++)
	{
		vg_oitc_client_t *c = &s_oitc.cl[i];

		if (!vg_OITC_Team(&g_entities[i]) || !vg_LMS_Counts(c->st))
		{
			continue;
		}
		p[n].slot  = i;
		p[n].lives = c->lives + 1;   /* the current life counts */
		p[n].kills = c->kills;
		n++;
	}
	return vg_OITC_TimeWinner(p, n);
}

/** End a running round because a clock ran out (round clock or map). */
static int vg_OITC_ClockEnd(int reason)
{
	int w = vg_OITC_ClockWinner();

	s_oitc.timeWinner = w;
	return vg_LMS_EndNow(&s_oitc.r, level.time, vg_OITC_Get(VG_OITC_ENDTIME) * 1000,
	                     w >= 0 ? VG_LMS_WIN_PLAYER : VG_LMS_WIN_DRAW, reason);
}

/** Hurry-up tick: every standing player loses the (rising) hurry-up damage. */
static void vg_OITC_HurryTick(void)
{
	int i, dmg = vg_LMS_HurryDamage(&s_oitc.r, vg_OITC_Get(VG_OITC_HURRYDAMAGE), level.time);

	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		if (!vg_OITC_Team(e) || s_oitc.cl[i].st != VG_LMS_ST_STANDING || !vg_OITC_Alive(e))
		{
			continue;
		}
		/* From the world, through the stock damage path, like Last Man
		 * Standing: the obituary says "died", nobody gets a kill or a
		 * bullet for it. */
		G_Damage(e, NULL, NULL, NULL, NULL, dmg, DAMAGE_NO_PROTECTION | DAMAGE_NO_KNOCKBACK, MOD_UNKNOWN);
	}
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

/** A count for the configstring: 0..VG_OITC_MAX_SLOTS (the packer refuses more). */
static int vg_OITC_Slots(int n)
{
	return n < 0 ? 0 : (n > VG_OITC_MAX_SLOTS ? VG_OITC_MAX_SLOTS : n);
}

/** The packed "vgo" for cgame (HUD, banner, intermission). */
static void vg_OITC_BuildCS(void)
{
	vg_oitc_cs_t cs;
	int          i, knife;

	Com_Memset(&cs, 0, sizeof(cs));
	cs.winner = -1;
	if (s_oitc.r.phase == VG_LMS_PH_OFF)
	{
		s_oitc.cs[0] = '\0';
		if (s_oitc.mapEndShown && level.intermissiontime)
		{
			/* Intermission after a map of this mode: the map leader only. */
			cs.winner = (s_oitc.mapEndLeader >= 0 && s_oitc.mapEndLeader < VG_OITC_MAX_SLOTS) ? s_oitc.mapEndLeader : -1;
			cs.lives  = 1;
			if (!vg_OITC_PackCS(s_oitc.cs, sizeof(s_oitc.cs), &cs))
			{
				s_oitc.cs[0] = '\0';
			}
		}
		return;
	}
	cs.left   = vg_OITC_Slots(s_oitc.left);
	cs.total  = vg_OITC_Slots(s_oitc.total);
	cs.hurry  = (s_oitc.r.phase == VG_LMS_PH_PLAY && s_oitc.r.hurry) ? 1 : 0;
	/* The damage of the next tick (it rises during the hurry-up). */
	cs.dmg    = cs.hurry ? vg_LMS_HurryDamage(&s_oitc.r, vg_OITC_Get(VG_OITC_HURRYDAMAGE), level.time) : vg_OITC_Get(VG_OITC_HURRYDAMAGE);
	cs.tick   = vg_OITC_Get(VG_OITC_HURRYTICK);
	cs.lives  = vg_OITC_Get(VG_OITC_LIVES);
	cs.winner = (s_oitc.winnerSlot >= 0 && s_oitc.winnerSlot < VG_OITC_MAX_SLOTS) ? s_oitc.winnerSlot : -1;
	knife     = vg_OITC_Get(VG_OITC_KNIFE);
	cs.rules  = (vg_OITC_Get(VG_OITC_HEADSHOT) ? VG_OITC_CSF_HEADSHOT : 0) | (vg_OITC_Get(VG_OITC_REFUND) ? 0 : VG_OITC_CSF_NOREFUND)
	            | (knife == VG_OITC_KNIFE_OFF ? VG_OITC_CSF_NOKNIFE : 0) | (knife == VG_OITC_KNIFE_KILLS ? VG_OITC_CSF_KNIFEKILLS : 0);
	/* Per slot: lives left (the current one included) and kills, only
	 * up to the highest slot that is in the round. */
	for (i = 0; i < level.maxclients && i < VG_OITC_MAX_SLOTS; i++)
	{
		vg_oitc_client_t *c = &s_oitc.cl[i];

		if (c->st == VG_LMS_ST_NONE || !vg_OITC_Team(&g_entities[i]))
		{
			cs.lv[i] = -1;
			cs.kl[i] = -1;
			continue;
		}
		cs.lv[i] = vg_LMS_Counts(c->st) ? c->lives + 1 : 0;
		if (cs.lv[i] > 9)
		{
			cs.lv[i] = 9;
		}
		cs.kl[i] = c->kills;
		cs.n     = i + 1;
	}
	if (!vg_OITC_PackCS(s_oitc.cs, sizeof(s_oitc.cs), &cs))
	{
		s_oitc.cs[0] = '\0';
	}
}

static void vg_OITC_ManageBots(void)
{
	if (level.time < s_oitc.nextBotCheck && level.time >= s_oitc.nextBotCheck - VG_OITC_BOTS_MS)
	{
		return;
	}
	s_oitc.nextBotCheck = level.time + VG_OITC_BOTS_MS;
	/* Free-for-all: the teams do not matter, and a running round refuses
	 * every team change - Omni-bot's balancing would only produce
	 * refused "team" commands (and bots moved in the countdown). Off
	 * while the mode is selected, the operator's value back after it,
	 * crash-safe (g_vg_botstate.c, the same code Duel uses). */
	vg_BotState_ManageBalance("oitc", VG_OITC_BOTSTATE,
	                          vg_Fun_IsActive() && vg_Mode_IsSelected(VG_OITC_MODE_NAME) && g_gametype.integer != GT_WOLF_LMS,
	                          "VG_OITC");
}

static void vg_OITC_Frame(void)
{
	vg_lms_in_t in;
	int         ev, i, players = 0;

	/* Every frame, selected or not: it restores Omni-bot's balancing
	 * after the mode, and at most once a second does any work. */
	vg_OITC_ManageBots();

	/* Fast path: not selected and nothing running. */
	if (s_oitc.r.phase == VG_LMS_PH_OFF && (!vg_Fun_IsActive() || !vg_Mode_IsSelected(VG_OITC_MODE_NAME)))
	{
		vg_OITC_BuildCS();   /* the intermission line of a map of this mode */
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		if (!vg_OITC_Team(e))
		{
			continue;
		}
		players++;
		if (vg_OITC_Armed() && vg_OITC_Alive(e))
		{
			vg_OITC_Lock(e);
		}
	}
	if (s_oitc.r.phase == VG_LMS_PH_PLAY)
	{
		vg_OITC_TrackPlayers();
		/* The round clock is decided here, before the machine would call
		 * it a free-for-all draw (vg_LMS_TimeWinner): most lives left,
		 * then most kills win (bg_vg_oitc.c). */
		if (s_oitc.r.phaseEnd > 0 && level.time >= s_oitc.r.phaseEnd && level.time != s_oitc.r.roundStart
		    && (vg_OITC_ClockEnd(VG_LMS_R_TIME) & VG_LMS_EV_ROUND_END))
		{
			vg_OITC_OnRoundEnd();
		}
	}

	Com_Memset(&in, 0, sizeof(in));
	in.now        = level.time;
	in.active     = vg_OITC_Active();
	in.players    = players;
	in.teams      = 0;   /* always free-for-all (bg_vg_oitc.h "Teams") */
	in.left       = s_oitc.left;
	in.leftAxis   = s_oitc.leftAxis;
	in.leftAllies = s_oitc.leftAllies;
	in.minPlayers = vg_OITC_Get(VG_OITC_MINPLAYERS);
	in.prepMs     = vg_OITC_Get(VG_OITC_PREPTIME) * 1000;
	in.playMs     = vg_OITC_Get(VG_OITC_ROUNDTIME) * 1000;
	in.endMs      = vg_OITC_Get(VG_OITC_ENDTIME) * 1000;
	in.hurryMs    = vg_OITC_Get(VG_OITC_HURRYUP) * 1000;
	in.tickMs     = vg_OITC_Get(VG_OITC_HURRYTICK) * 1000;
	in.maxRounds  = vg_OITC_Get(VG_OITC_ROUNDS);

	ev = vg_LMS_Step(&s_oitc.r, &in);

	if (ev & VG_LMS_EV_BEGIN)
	{
		vg_OITC_OnBegin();
	}
	if (ev & VG_LMS_EV_WAIT)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3One in the Chamber:^7 waiting for players (at least %d)",
		                                                    in.minPlayers < 2 ? 2 : in.minPlayers)));
	}
	if (ev & VG_LMS_EV_ROUND_END)
	{
		vg_OITC_OnRoundEnd();
	}
	if (ev & VG_LMS_EV_STOP)
	{
		vg_OITC_OnStop();
	}
	if (ev & VG_LMS_EV_MAPEND)
	{
		G_LogPrintf("VG_OITC: rounds=%d reached, map ends\n", in.maxRounds);
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3One in the Chamber:^7 all %d rounds played", in.maxRounds)));
		G_LogExit("One in the Chamber round limit reached.");
	}
	if (ev & VG_LMS_EV_PREP)
	{
		vg_OITC_OnPrep();
	}
	if (ev & VG_LMS_EV_ROUND_START)
	{
		vg_OITC_OnRoundStart();
	}
	if (ev & VG_LMS_EV_SHOWDOWN)
	{
		G_LogPrintf("VG_OITC: round=%d showdown left=%d t=%d\n", s_oitc.r.round, s_oitc.left, vg_OITC_RoundSecs());
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3One in the Chamber:^7 showdown - only one team's players are left")));
	}
	if (ev & VG_LMS_EV_HURRY)
	{
		s_oitc.hurryRounds++;
		G_LogPrintf("VG_OITC: round=%d hurryup left=%d t=%d\n", s_oitc.r.round, s_oitc.left, vg_OITC_RoundSecs());
		/* The same msgid as Last Man Standing: one translation. */
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^1HURRY UP!^7 Everybody loses %d health every %d s",
		                                                  vg_OITC_Get(VG_OITC_HURRYDAMAGE), vg_OITC_Get(VG_OITC_HURRYTICK))));
	}
	if (ev & VG_LMS_EV_TICK)
	{
		vg_OITC_HurryTick();
	}
	vg_OITC_BuildCS();
}

/* ------------------------------------------------------------------ */
/* Gameplay hooks                                                     */
/* ------------------------------------------------------------------ */

static int vg_OITC_SpawnRule(gentity_t *ent)
{
	vg_oitc_client_t *c;

	if (s_oitc.r.phase == VG_LMS_PH_OFF || s_oitc.r.phase == VG_LMS_PH_WAIT || !ent->client || !vg_OITC_Team(ent))
	{
		return VG_MODE_SPAWN_STOCK;
	}
	if (s_oitc.r.phase == VG_LMS_PH_PREP)
	{
		return VG_MODE_SPAWN_NOW;   /* the countdown: everybody in at once */
	}
	c = &s_oitc.cl[ent - g_entities];
	if (s_oitc.r.phase == VG_LMS_PH_PLAY && c->st == VG_LMS_ST_WAITING
	    && (!c->since || level.time - c->since >= vg_OITC_Get(VG_OITC_RESPAWN) * 1000))
	{
		return VG_MODE_SPAWN_NOW;   /* his next life */
	}
	/* Out, joined late, or the banner: wait for the next countdown. */
	return VG_MODE_SPAWN_BLOCK;
}

/**
 * @brief The kill: credit, XP and the bullet back. Who is still in the
 *        round is decided by the per-frame walk (any death the same way).
 */
static void vg_OITC_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	int              slot, killer, kind, before = 0, after = 0;
	vg_oitc_client_t *k;

	if (s_oitc.r.phase != VG_LMS_PH_PLAY || !self->client || !attacker || !attacker->client || attacker == self
	    || meansOfDeath == MOD_SWITCHTEAM)
	{
		return;
	}
	slot   = (int)(self - g_entities);
	killer = (int)(attacker - g_entities);
	k      = &s_oitc.cl[killer];
	if (s_oitc.cl[slot].st != VG_LMS_ST_STANDING || k->st == VG_LMS_ST_NONE)
	{
		return;   /* a body shot again, or a killer who is not in the round */
	}
	/* Free-for-all: every rival counts, also one who happens to share
	 * the ET team (that kill needed friendly fire anyway). */
	k->kills++;
	s_oitc.totalKills++;
	vg_OITC_Xp(killer, vg_OITC_Get(VG_OITC_XP_KILL), VG_N_("one in the chamber kill"));

	/* The bullet back - only into a living killer's pistol (one who
	 * died in the same moment respawns with a fresh loadout anyway). */
	if (k->pistol > WP_NONE && vg_OITC_Alive(attacker) && vg_OITC_Get(VG_OITC_REFUND) > 0)
	{
		weapon_t w  = (weapon_t)k->pistol;
		int      ci = GetWeaponTableData(w)->clipIndex;

		before = attacker->client->ps.ammoclip[ci];
		after  = vg_OITC_Refund(before, vg_OITC_Get(VG_OITC_REFUND), GetWeaponTableData(w)->maxClip);
		if (after > before)
		{
			/* The lock (vg_OITC_Lock) only lets the clip rise to c->clip:
			 * raise both together. */
			attacker->client->ps.ammoclip[ci] = after;
			k->clip                           = after;
			k->refunds                       += after - before;
			s_oitc.totalRefunds              += after - before;
			if (!vg_OITC_IsBot(attacker))
			{
				/* cpm (the popup feed, as Gun Game's step messages), not
				 * cp: the kill's own obituary ("You killed X") is a
				 * centre print that arrives in the same snapshot and
				 * replaced this line on the rig. The HUD's bullet count
				 * shows the refund anyway. */
				trap_SendServerCommand(killer, va("cpm \"%s\n\"", vg_Tr("^2Bullet back!^7 %d in the chamber", after)));
			}
		}
	}
	kind = vg_OITC_HitKind(meansOfDeath);
	G_LogPrintf("VG_OITC: round=%d kill killer=%d victim=%d mod=%d weapon=%s refund=%d clip=%d t=%d\n", s_oitc.r.round, killer,
	            slot, meansOfDeath, kind == VG_OITC_HIT_PISTOL ? "pistol" : (kind == VG_OITC_HIT_KNIFE ? "knife" : "other"),
	            after > before ? after - before : 0, after > before ? after : before, vg_OITC_RoundSecs());
}

static void vg_OITC_ClientDisconnect(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	if (s_oitc.r.phase == VG_LMS_PH_PLAY && vg_LMS_Counts(s_oitc.cl[clientNum].st))
	{
		G_LogPrintf("VG_OITC: round=%d left client=%d\n", s_oitc.r.round, clientNum);
	}
	/* Nothing of a former occupant of the slot survives (round wins
	 * included: a rejoiner starts at 0). */
	Com_Memset(&s_oitc.cl[clientNum], 0, sizeof(s_oitc.cl[clientNum]));
	if (s_oitc.winnerSlot == clientNum)
	{
		s_oitc.winnerSlot = -1;
	}
}

static int vg_OITC_DamageAllowed(gentity_t *targ, gentity_t *attacker)
{
	/* The countdown and the banner are a truce: a kill there decides
	 * nothing (and would hand out a bullet). Self damage and the world
	 * stay as they are. */
	if (s_oitc.r.phase != VG_LMS_PH_PREP && s_oitc.r.phase != VG_LMS_PH_END)
	{
		return 1;
	}
	if (!targ || !attacker || targ == attacker || !targ->client || !attacker->client)
	{
		return 1;
	}
	return 0;
}

static int vg_OITC_DamageFinal(gentity_t *targ, gentity_t *attacker, int mod, int take, int isHead)
{
	/* Only a player's hit on another player during a round; everything
	 * else (falls, the hurry-up, self damage, idle mode) unchanged. */
	if (s_oitc.r.phase != VG_LMS_PH_PLAY || !targ || !attacker || targ == attacker || !targ->client || !attacker->client
	    || !vg_OITC_Team(targ) || targ->health <= 0)
	{
		return take;
	}
	return vg_OITC_HitTake(vg_OITC_HitKind(mod), take, targ->health, isHead, vg_OITC_Get(VG_OITC_HEADSHOT),
	                       vg_OITC_Get(VG_OITC_KNIFE));
}

static int vg_OITC_SpawnWeapons(gclient_t *client)
{
	gentity_t *ent;

	if (!vg_OITC_Armed() || !client)
	{
		return 0;
	}
	ent = &g_entities[client - level.clients];
	if (!vg_OITC_Team(ent))
	{
		return 0;
	}
	/* Returning 1 skips the stock grenades, primary, secondary and
	 * class items: knife and pistol are the whole loadout. */
	vg_OITC_Equip(ent);
	return 1;
}

static int vg_OITC_CanPickupWeapon(gentity_t *ent)
{
	/* No weapon from the floor (the dead drop theirs, maps place some):
	 * the one bullet is the whole game. */
	if (!vg_OITC_Armed() || !ent || !ent->client)
	{
		return 1;
	}
	return vg_OITC_Team(ent) ? 0 : 1;
}

static int vg_OITC_TeamCommand(gentity_t *ent, int *team)
{
	int slot, cur;

	if (s_oitc.r.phase != VG_LMS_PH_PLAY || !ent->client)
	{
		/* Waiting, the countdown and the banner: the stock rules work as
		 * usual; the next countdown spawns everybody anyway. */
		return VG_MODE_TEAM_OK;
	}
	if (*team != TEAM_AXIS && *team != TEAM_ALLIES)
	{
		return VG_MODE_TEAM_OK;   /* spectator: always allowed (he is out) */
	}
	slot = (int)(ent - g_entities);
	cur  = vg_OITC_Team(ent);
	if (cur && cur == (*team == TEAM_AXIS ? VG_LMS_TEAM_AXIS : VG_LMS_TEAM_ALLIES))
	{
		return VG_MODE_TEAM_OK;   /* class change from the limbo menu */
	}
	if (cur && vg_LMS_Counts(s_oitc.cl[slot].st))
	{
		/* Still in the round: a switch would be a free respawn with a
		 * fresh bullet. Bots are refused silently. */
		if (!vg_OITC_IsBot(ent))
		{
			trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^3One in the Chamber:^7 no team change while you are in the round")));
		}
		return VG_MODE_TEAM_REFUSE;
	}
	if (!cur && !vg_OITC_IsBot(ent))
	{
		trap_SendServerCommand(slot, va("cp \"%s\" 1", vg_Tr("^3One in the Chamber:^7 a round is running, you play from the next one")));
	}
	return VG_MODE_TEAM_OK;
}

static int vg_OITC_BlocksObjectiveEnd(void)
{
	/* The rounds decide the map, not a blown objective. */
	return s_oitc.r.phase != VG_LMS_PH_OFF;
}

static void vg_OITC_Timelimit(void)
{
	/* The map is out of time in the middle of a round: decided like the
	 * round clock (most lives, then most kills). */
	if (s_oitc.r.phase == VG_LMS_PH_PLAY && (vg_OITC_ClockEnd(VG_LMS_R_MAPTIME) & VG_LMS_EV_ROUND_END))
	{
		vg_OITC_OnRoundEnd();
		vg_OITC_BuildCS();
	}
}

/**
 * @brief Omni-bot's weapon request (framework hook, see
 *        vg_Mode_BotCmdWeapon): the pistol while it has a bullet, the
 *        knife when it is empty. Without this a bot whose pistol is
 *        empty keeps the useless pistol in hand (Omni-bot's scripts know
 *        nothing of a weapon that can never be reloaded), and with the
 *        bullet back it would idle with the knife.
 */
static int vg_OITC_BotWeapon(gentity_t *ent, int wanted, int knifeFight)
{
	vg_oitc_client_t *c;
	gclient_t        *client;
	int              ready, knife;

	if (!vg_OITC_Armed() || !ent || !ent->client || !vg_OITC_Team(ent) || !vg_OITC_Alive(ent))
	{
		return wanted;
	}
	c      = &s_oitc.cl[ent - g_entities];
	client = ent->client;
	if (c->pistol <= WP_NONE || !COM_BitCheck(client->ps.weapons, c->pistol))
	{
		return wanted;
	}
	ready = client->ps.ammoclip[GetWeaponTableData((weapon_t)c->pistol)->clipIndex] > 0;
	knife = COM_BitCheck(client->ps.weapons, WP_KNIFE) ? WP_KNIFE : (COM_BitCheck(client->ps.weapons, WP_KNIFE_KABAR) ? WP_KNIFE_KABAR : 0);
	/* A request for the silenced twin (covert ops) is the pistol too. */
	if (vg_OITC_IsPistolW(c, wanted))
	{
		wanted = c->pistol;
	}
	return vg_Mode_BotWeapon(wanted, vg_OITC_IsKnifeW(wanted), c->pistol, 0, ready, knifeFight, knife);
}

/* ------------------------------------------------------------------ */
/* Presentation, admin, stats                                         */
/* ------------------------------------------------------------------ */

static void vg_OITC_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_oitc.cs[0])
	{
		Info_SetValueForKey(info, VG_OITC_CS_KEY, s_oitc.cs);
	}
}

static void vg_OITC_RoundInfo(vg_mode_cs_t *out)
{
	switch (s_oitc.r.phase)
	{
	case VG_LMS_PH_WAIT: out->phase = VG_MODE_PH_WAIT; break;
	case VG_LMS_PH_PREP: out->phase = VG_MODE_PH_PREP; break;
	case VG_LMS_PH_PLAY: out->phase = VG_MODE_PH_PLAY; break;
	case VG_LMS_PH_END:  out->phase = VG_MODE_PH_END;  break;
	default:             out->phase = VG_MODE_PH_IDLE; break;
	}
	out->round     = s_oitc.r.round;
	out->maxRounds = vg_OITC_Get(VG_OITC_ROUNDS);
	out->phaseEnd  = s_oitc.r.phaseEnd > 0 ? s_oitc.r.phaseEnd : 0;
	switch (s_oitc.r.winner)
	{
	case VG_LMS_WIN_PLAYER: out->winner = VG_MODE_WIN_PLAYER; break;
	case VG_LMS_WIN_DRAW:   out->winner = VG_MODE_WIN_DRAW;   break;
	default:                out->winner = VG_MODE_WIN_NONE;   break;
	}
	out->mvp = s_oitc.winnerSlot;
	/* Free-for-all scores players, not teams: no team round wins. At
	 * the intermission the map leader is the result (the framework's
	 * VG_Mode line then says winner=player). */
	out->axisWins   = 0;
	out->alliesWins = 0;
	if (level.intermissiontime)
	{
		out->mvp    = s_oitc.r.phase == VG_LMS_PH_OFF ? s_oitc.mapEndLeader : vg_OITC_MapLeader();
		out->winner = VG_MODE_WIN_PLAYER;
	}
	if (out->mvp < -1 || out->mvp >= MAX_CLIENTS)
	{
		out->mvp = -1;
	}
}

static void vg_OITC_AddInfo(char *buf, int size)
{
	if (s_oitc.r.phase == VG_LMS_PH_OFF && !vg_Mode_IsSelected(VG_OITC_MODE_NAME))
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, ", ");
	}
	Q_strcat(buf, size, vg_Tr("One in the Chamber (%d lives, %d bullets at spawn, %d back per kill)", vg_OITC_Get(VG_OITC_LIVES),
	                          vg_OITC_Get(VG_OITC_BULLETS), vg_OITC_Get(VG_OITC_REFUND)));
}

static const char *vg_OITC_StatusLine(int i)
{
	/* The same msgids as Last Man Standing's phases (one translation). */
	static const char *phases[VG_LMS_PH_COUNT] = { VG_N_("off"), VG_N_("waiting"), VG_N_("starting"), VG_N_("fighting"), VG_N_("round over") };
	int               ph = (s_oitc.r.phase >= 0 && s_oitc.r.phase < VG_LMS_PH_COUNT) ? s_oitc.r.phase : 0;

	switch (i)
	{
	case 0:
		return vg_Tr("One in the Chamber: round %d, phase %s, kills %d, draws %d", s_oitc.r.round, vg_TrStr(phases[ph]),
		             s_oitc.totalKills, s_oitc.draws);
	case 1:
		if (s_oitc.r.phase != VG_LMS_PH_PLAY)
		{
			return NULL;
		}
		return vg_Tr("left: %d of %d, hurry-up %s", s_oitc.left, s_oitc.total,
		             s_oitc.r.hurry ? vg_TrStr(VG_N_("on")) : vg_TrStr(VG_N_("off")));
	default:
		return NULL;
	}
}

static int vg_OITC_RestartRound(void)
{
	/* !mode restart: a running round is void (nobody wins it), the next
	 * countdown follows after a short banner; in the countdown or the
	 * banner it just skips ahead. */
	if (s_oitc.r.phase == VG_LMS_PH_PLAY)
	{
		vg_LMS_EndNow(&s_oitc.r, level.time, 3000, VG_LMS_WIN_NONE, VG_LMS_R_ABORT);
		vg_OITC_OnRoundEnd();
		return 1;
	}
	if (s_oitc.r.phase == VG_LMS_PH_PREP || s_oitc.r.phase == VG_LMS_PH_END)
	{
		s_oitc.r.phaseEnd = level.time;
		return 1;
	}
	return 0;
}

/** The mode's own fields of the VG_Mode games.log line. */
static void vg_OITC_StatsFields(char *buf, int size)
{
	Com_sprintf(buf, size, "kills=%d refunds=%d draws=%d hurryrounds=%d winnerclient=%d", s_oitc.totalKills,
	            s_oitc.totalRefunds, s_oitc.draws, s_oitc.hurryRounds, vg_OITC_MapLeader());
}

/**
 * @brief Map clock (v0.22.0, framework hook mapClock): the map-time
 *        setting vg_mode_oitc_maptime and, as the round limit that has to end
 *        the map when the clock is off, vg_mode_oitc_rounds (0 = none, then
 *        maptime 0 falls back to the map's timelimit, g_vg_mode.c).
 */
static int vg_OITC_MapClock(int *roundLimit)
{
	*roundLimit = vg_OITC_Get(VG_OITC_ROUNDS);
	return vg_OITC_Get(VG_OITC_MAPTIME);
}

/*
 * One in the Chamber in the framework's table. No legacy switch (new
 * with v0.22.0), no own HUD flag (cgame's lines replace the shared one,
 * see cg_vg_oitc.c), not inside the stock LMS gametype.
 */
static const vg_mode_def_t s_vg_oitcMode =
{
	VG_OITC_MODE_NAME,                /* name: vg_mode oitc, !mode oitc, callvote mode oitc */
	VG_N_("One in the Chamber"),      /* displayName                                        */
	NULL,                             /* legacyCvar: none                                   */
	/* VG_MODE_F_FFA (v0.22.0): always free-for-all, so a kill
	 * of a same-team player is a normal kill (no "You killed teammate",
	 * no complaint prompt, no teamkill penalty) and friendly fire
	 * applies whatever g_friendlyFire says. */
	VG_MODE_F_NO_LMS | VG_MODE_F_FFA,
	vg_OITC_RegisterCvars,
	vg_OITC_Init,
	vg_OITC_Frame,
	NULL,                             /* selected: the frame starts the rounds itself       */
	NULL,                             /* deselected: the frame stops them (EV_STOP)         */
	NULL,                             /* preMove: nothing per move                          */
	vg_OITC_SpawnRule,
	vg_OITC_PlayerDie,
	vg_OITC_ClientDisconnect,
	vg_OITC_DamageAllowed,
	vg_OITC_SpawnWeapons,
	vg_OITC_CanPickupWeapon,
	vg_OITC_TeamCommand,
	NULL,                             /* snapshotVisible: everybody sees everybody          */
	vg_OITC_BlocksObjectiveEnd,
	vg_OITC_Timelimit,
	vg_OITC_AppendConfigstring,
	vg_OITC_RoundInfo,
	vg_OITC_AddInfo,
	vg_OITC_StatusLine,
	vg_OITC_RestartRound,
	vg_OITC_StatsFields,
	NULL,                             /* damageScale: the one-hit rule needs the region     */
	NULL,                             /* maxHealth: stock max health                        */
	NULL,                             /* postMove: nothing after the move                   */
	vg_OITC_DamageFinal,              /* damageFinal: a pistol hit kills                    */
	vg_OITC_BotWeapon,                /* botWeapon: pistol when loaded, knife when empty    */
	NULL,                             /* freeForAll: VG_MODE_F_FFA above says "always"      */
	vg_OITC_MapClock      /* mapClock: map time while the mode runs (v0.22.0)        */
};

const vg_mode_def_t *vg_ModeOitc_Def(void)
{
	return &s_vg_oitcMode;
}
