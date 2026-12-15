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
 * g_vg_mode_juggernaut.c — the game mode Juggernaut (vg_mode
 * juggernaut), qagame side. The mode SHIPS to players (not dev-only):
 * it must build with VANGUARD_DEV both on and off, so nothing here is
 * behind the dev compile switch. (v0.25.0-dev2: worded without the
 * switch's macro name - tools/strip_dev.py --check flags that token
 * anywhere in a stable source file, comments included, and the stable
 * export of this file failed the check.)
 *
 * Rules in one paragraph (long form: docs/GAME_MODES.md "Juggernaut",
 * the why of every number: bg_vg_juggernaut.h)
 * -------------------------------------------------------------------
 * Free-for-all. Once vg_mode_jug_minplayers are present and the start
 * delay has passed, one player is crowned the Juggernaut: buffed health
 * (vg_mode_jug_health), tougher skin (_dmg_taken), harder hits
 * (_dmg_dealt), a little faster (_speed) and a heavy weapon
 * (_weapon). Everybody hunts the Juggernaut; whoever lands the killing
 * blow INHERITS the crown and a bounty (_bounty), so the role keeps
 * moving. The Juggernaut earns _score_sec points for every second it
 * survives and _score_kill for each of its own kills. First to
 * _winscore wins the map (0 = no score cap: the map clock decides and
 * the highest score wins).
 *
 * Why the glue is thin
 * --------------------
 * Every gameplay number lives in the SDK-free rules core
 * (bg_vg_juggernaut.c): the settings table and clamps, the weapon word,
 * the buff arithmetic, the scoring and the "vgj" configstring. This
 * file only owns the entities: it decides WHO wears the crown and feeds
 * those pure numbers into the mode framework's hooks (maxHealth,
 * damageScale, spawnWeapons, preMove, playerDie, frame). No arithmetic
 * is re-derived here (owner rule: "reuse the tested rules for every
 * number").
 *
 * Idle rule of the framework (g_vg_mode.h point 3): the framework calls
 * every registered mode's hooks, so each hook below is a no-op (one
 * integer test, usually vg_Jug_Active or s_jug.jug) while Juggernaut is
 * not the selected, running mode.
 *
 * Clean-room: our own rules and code. The "one buffed player, the killer
 * inherits the crown" shape is a genre staple; no other mod's source was
 * looked at.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_mode.h"
#include "bg_vg_juggernaut.h"
#include "bg_vg_funwar.h"      /* VG_WW_* so the heavy weapon is handed out per team */
#include "bg_vg_i18n.h"        /* vg_Tr / vg_TrStr / VG_N_: player texts (docs/I18N.md) */
#include "g_vg_fun_venom.h"    /* vg_FunVenom_Allowed: the Venom gun is opt-in          */

/* How often the settings are re-read (ms of level time): vg_Fun_GetInt
 * is a registry walk plus a map-settings lookup, and the hooks run per
 * client per frame, so the mode caches like the others (oitc). */
#define VG_JUG_READ_MS 250

/* Per-player state, indexed by client slot. Cleared at every map start
 * (vg_Jug_Init) and when a slot is freed (vg_Jug_ClientDisconnect). */
typedef struct
{
	int score;     /* the mode score of this slot: time held + kills as the
	                * Juggernaut, plus every bounty earned. Pushed into
	                * PERS_SCORE each frame (the stock scoreboard shows it). */
	int healFix;   /* 1 = heal to the (raised) Juggernaut max next think   */
} vg_jug_client_t;

static struct
{
	int             jug;        /* slot of the current Juggernaut, -1 = none */
	int             weapon;     /* VG_JUG_W_* the Juggernaut carries this life */
	int             heldMs;     /* carried sub-second held time (vg_Jug_ScoreForHeldMs remainder) */
	int             lastTime;   /* level.time of the last frame, for the held-time delta */
	int             readySince; /* level.time minplayers first satisfied, 0 = not yet  */
	int             ended;      /* 1 = the win score already ended the map (end once)   */
	int             leader;     /* slot with the highest score, -1 = none (HUD cache)   */
	int             dirty;      /* a score changed this frame: re-sort the scoreboard   */
	int             announced;  /* 1 = the "mode is on" banner was shown this selection */
	vg_jug_client_t cl[MAX_CLIENTS];
	int             set[VG_JUG_NUM_SETTINGS];
	int             lastRead;
	char            cs[128];    /* packed "vgj" for cgame                                */
} s_jug;

/* ------------------------------------------------------------------ */
/* Settings and small helpers                                         */
/* ------------------------------------------------------------------ */

static int vg_Jug_Get(int i)
{
	if (!s_jug.lastRead || level.time - s_jug.lastRead >= VG_JUG_READ_MS || level.time < s_jug.lastRead)
	{
		int k;

		for (k = 0; k < VG_JUG_NUM_SETTINGS; k++)
		{
			const vg_jug_setting_def_t *d = vg_Jug_Setting(k);

			s_jug.set[k] = vg_Jug_Clamp(k, vg_Fun_GetInt(d->cvar, Q_atoi(d->def)));
		}
		s_jug.lastRead = level.time ? level.time : 1;
	}
	return s_jug.set[i];
}

/** The configured heavy weapon (VG_JUG_W_*), read when it is handed out. */
static int vg_Jug_WeaponSetting(void)
{
	char word[32];

	vg_Fun_GetString(VG_JUG_CVAR_WEAPON, VG_JUG_DEF_WEAPON, word, sizeof(word));
	return vg_Jug_WeaponWord(word);
}

/** Should the mode run right now? (The hooks' idle test.) */
static int vg_Jug_Active(void)
{
	return vg_Fun_IsActive() && vg_Mode_IsSelected(VG_JUG_MODE_NAME)
	       && g_gamestate.integer == GS_PLAYING && !level.intermissiontime
	       /* The stock Last Man Standing gametype runs its own rounds. */
	       && g_gametype.integer != GT_WOLF_LMS;
}

/** 1 Axis, 2 Allies, 0 otherwise (spectators, connecting). */
static int vg_Jug_Team(const gentity_t *e)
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

static int vg_Jug_Alive(const gentity_t *e)
{
	return e->client && e->health > 0 && !(e->client->ps.pm_flags & PMF_LIMBO) && e->client->ps.pm_type != PM_DEAD;
}

/** A player who may wear the crown: on a team and alive. */
static int vg_Jug_Eligible(const gentity_t *e)
{
	return vg_Jug_Team(e) && vg_Jug_Alive(e);
}

/** Is slot the current Juggernaut? */
static int vg_Jug_IsJug(int slot)
{
	return slot >= 0 && slot == s_jug.jug;
}

/* ------------------------------------------------------------------ */
/* Crown, buffs and the heavy weapon                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Map the abstract weapon id (VG_JUG_W_*) to a weapon-war mode
 *        (VG_WW_*), which hands out the real WP_* for the player's team
 *        with ammo (g_vg_funmods.c, the same path Zombie uses). The
 *        Venom gun is opt-in (vg_fun_venom), so it falls back to the
 *        default heavy weapon when the server did not enable it.
 * @return a VG_WW_* mode, or VG_WW_NONE for VG_JUG_W_STOCK / out of range.
 */
static int vg_Jug_WarMode(int w)
{
	switch (w)
	{
	case VG_JUG_W_FLAMER: return VG_WW_FLAMER;
	case VG_JUG_W_MG:     return VG_WW_MG;
	case VG_JUG_W_PANZER: return VG_WW_PANZER;
	case VG_JUG_W_VENOM:  return vg_FunVenom_Allowed() ? VG_WW_VENOM : VG_WW_FLAMER;
	default:              return VG_WW_NONE;   /* VG_JUG_W_STOCK: keep the normal loadout */
	}
}

/**
 * @brief Give the Juggernaut its heavy weapon (not for VG_JUG_W_STOCK)
 *        and arm the heal-to-full on the next think. Used both at spawn
 *        (spawnWeapons) and the moment a living player is crowned, so the
 *        crown is felt at once and never waits for the next respawn.
 */
static void vg_Jug_Equip(gentity_t *ent)
{
	int war;

	s_jug.weapon = vg_Jug_WeaponSetting();
	war          = vg_Jug_WarMode(s_jug.weapon);
	if (war != VG_WW_NONE)
	{
		/* classTools qtrue: the Juggernaut keeps the knife and its class
		 * tools next to the heavy weapon (a flamer plus a syringe is still
		 * a fair tank, and the HUD weapon icon is the heavy one). */
		(void)vg_FunWeaponWar_GiveMode(ent->client, war, qtrue);
	}
	/* The extra health is applied by the maxHealth hook (STAT_MAX_HEALTH);
	 * the actual health is topped up in preMove once that max is in. */
	s_jug.cl[ent - g_entities].healFix = 1;
}

/** Announce a crown change to everybody (centre-print feed). */
static void vg_Jug_AnnounceCrown(int slot, int initial)
{
	gentity_t *e = &g_entities[slot];

	if (!e->client)
	{
		return;
	}
	if (initial)
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Juggernaut:^7 %s^7 is the first Juggernaut - hunt him down!",
		                                                    e->client->pers.netname)));
	}
	else
	{
		trap_SendServerCommand(-1, va("cpm \"%s\n\"", vg_Tr("^3Juggernaut:^7 %s^7 takes the crown!", e->client->pers.netname)));
	}
}

/**
 * @brief Crown slot the Juggernaut: remember it, log it, equip the heavy
 *        weapon and heal, announce. A fresh crown restarts the held-time
 *        accumulator so the previous Juggernaut's sub-second remainder is
 *        not handed to the new one.
 */
static void vg_Jug_Crown(int slot, int initial)
{
	gentity_t *e;

	if (slot < 0 || slot >= MAX_CLIENTS)
	{
		return;
	}
	e = &g_entities[slot];
	if (!e->client)
	{
		return;
	}
	s_jug.jug    = slot;
	s_jug.heldMs = 0;
	G_LogPrintf("VG_Jug: crown client=%d %s weapon=%s t=%d\n", slot, initial ? "initial" : "inherited",
	            vg_Jug_WeaponName(vg_Jug_WeaponSetting()), (level.time - level.startTime) / 1000);
	if (vg_Jug_Alive(e))
	{
		vg_Jug_Equip(e);
	}
	vg_Jug_AnnounceCrown(slot, initial);
	s_jug.dirty = 1;
}

/** Give up the crown (no one is the Juggernaut). */
static void vg_Jug_Uncrown(void)
{
	if (s_jug.jug >= 0)
	{
		G_LogPrintf("VG_Jug: uncrown client=%d t=%d\n", s_jug.jug, (level.time - level.startTime) / 1000);
	}
	s_jug.jug    = -1;
	s_jug.heldMs = 0;
}

/**
 * @brief Pick an eligible player at random (on a team and alive), never
 *        the excluded slot; -1 when nobody qualifies.
 */
static int vg_Jug_PickEligible(int exclude)
{
	int cand[MAX_CLIENTS], n = 0, i;

	for (i = 0; i < level.maxclients; i++)
	{
		if (i == exclude)
		{
			continue;
		}
		if (vg_Jug_Eligible(&g_entities[i]))
		{
			cand[n++] = i;
		}
	}
	return n > 0 ? cand[rand() % n] : -1;
}

/** The slot with the highest score, -1 when every score is 0 / nobody plays. */
static int vg_Jug_Leader(void)
{
	int i, best = -1;

	for (i = 0; i < level.maxclients; i++)
	{
		if (!g_entities[i].client || g_entities[i].client->pers.connected != CON_CONNECTED)
		{
			continue;
		}
		if (s_jug.cl[i].score <= 0)
		{
			continue;
		}
		if (best < 0 || s_jug.cl[i].score > s_jug.cl[best].score)
		{
			best = i;
		}
	}
	return best;
}

/* ------------------------------------------------------------------ */
/* Configstring ("vgj")                                               */
/* ------------------------------------------------------------------ */

static void vg_Jug_BuildCS(void)
{
	vg_jug_cs_t cs;
	int         winScore = vg_Jug_Get(VG_JUG_WINSCORE);

	Com_Memset(&cs, 0, sizeof(cs));
	cs.jug         = (s_jug.jug >= 0 && s_jug.jug < VG_JUG_MAX_SLOTS) ? s_jug.jug : -1;
	cs.jugScore    = (s_jug.jug >= 0) ? s_jug.cl[s_jug.jug].score : 0;
	cs.winScore    = winScore;
	cs.weapon      = (s_jug.weapon >= 0 && s_jug.weapon < VG_JUG_W_NUM) ? s_jug.weapon : VG_JUG_W_FLAMER;
	cs.leader      = (s_jug.leader >= 0 && s_jug.leader < VG_JUG_MAX_SLOTS) ? s_jug.leader : -1;
	cs.leaderScore = (s_jug.leader >= 0) ? s_jug.cl[s_jug.leader].score : 0;
	/* The packer range-checks every field; a bad state leaves the key
	 * empty rather than shipping garbage in the info string. */
	if (!vg_Jug_PackCS(s_jug.cs, sizeof(s_jug.cs), &cs))
	{
		s_jug.cs[0] = '\0';
	}
}

/* ------------------------------------------------------------------ */
/* Life cycle                                                         */
/* ------------------------------------------------------------------ */

static void vg_Jug_RegisterCvars(void)
{
	int i;

	/* Through the fun registry: archived, shown by vg_status, cup servers
	 * read the cup default, a map's .vgfun can set them (the whitelist in
	 * g_vg_funmap_core.c lists every one of these). */
	for (i = 0; i < VG_JUG_NUM_SETTINGS; i++)
	{
		const vg_jug_setting_def_t *d = vg_Jug_Setting(i);

		vg_Fun_RegisterCvar(d->cvar, d->def, CVAR_ARCHIVE);
	}
	vg_Fun_RegisterCvar(VG_JUG_CVAR_WEAPON, VG_JUG_DEF_WEAPON, CVAR_ARCHIVE);
}

static void vg_Jug_Init(void)
{
	/* qagame stays loaded across a map change: every map (and every
	 * map_restart) starts clean - no crown, no scores, no carried time. */
	Com_Memset(&s_jug, 0, sizeof(s_jug));
	s_jug.jug    = -1;
	s_jug.leader = -1;
	s_jug.weapon = VG_JUG_W_FLAMER;
}

static void vg_Jug_Selected(void)
{
	/* The frame crowns the first Juggernaut itself (after the start
	 * delay); here only the "mode is on" banner, once. */
	s_jug.announced = 0;
}

/**
 * @brief Lost the selection (another mode or the normal game): clear the
 *        crown and give a still-living Juggernaut a fresh, normal spawn,
 *        so no heavy weapon or buff leaks into the next game, and restore
 *        the stock skill-based scoreboard score the mode had overwritten.
 */
static void vg_Jug_Deselected(void)
{
	int i;

	if (g_gamestate.integer == GS_PLAYING && !level.intermissiontime)
	{
		for (i = 0; i < level.maxclients; i++)
		{
			gentity_t *e = &g_entities[i];

			/* The Juggernaut's extra weapon must not survive into a normal
			 * game: respawn him cleanly. Everybody else keeps playing. */
			if (vg_Jug_IsJug(i) && vg_Jug_Team(e) && vg_Jug_Alive(e))
			{
				ClientSpawn(e, qfalse, qfalse, qtrue, qtrue);
			}
			/* Hand the scoreboard back to the stock skill-point score we
			 * had been overwriting with the mode score each frame. */
			if (e->client && e->client->pers.connected == CON_CONNECTED)
			{
				G_SetPlayerScore(e->client);
			}
		}
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Juggernaut^7 is over: normal game rules again")));
	}
	vg_Jug_Uncrown();
	s_jug.cs[0] = '\0';
}

/* ------------------------------------------------------------------ */
/* Frame                                                              */
/* ------------------------------------------------------------------ */

/** End the map now, the Juggernaut (highest score) is the winner. */
static void vg_Jug_EndMap(int winScore)
{
	gentity_t *e = &g_entities[s_jug.jug];

	s_jug.ended = 1;
	G_LogPrintf("VG_Jug: winscore client=%d score=%d winscore=%d t=%d\n", s_jug.jug, s_jug.cl[s_jug.jug].score, winScore,
	            (level.time - level.startTime) / 1000);
	if (e->client)
	{
		trap_SendServerCommand(-1, va("print \"%s\n\"", vg_Tr("^3Juggernaut:^7 %s^7 wins the map with %d points",
		                                                      e->client->pers.netname, s_jug.cl[s_jug.jug].score)));
	}
	G_LogExit("Juggernaut win score reached.");
}

static void vg_Jug_Frame(void)
{
	int now = level.time, i, players = 0, minPlayers, scoreSec, winScore, gained, delta;

	if (!vg_Jug_Active())
	{
		/* Not running: forget any half-counted time. The crown itself is
		 * torn down by vg_Jug_Deselected (the framework calls it when the
		 * selection changes). At the intermission of a Juggernaut map keep
		 * the "vgj" banner alive with the final scores, so the result bar
		 * can still name the winner (the leader); otherwise clear it. */
		if (vg_Mode_IsSelected(VG_JUG_MODE_NAME) && level.intermissiontime)
		{
			s_jug.leader = vg_Jug_Leader();
			vg_Jug_BuildCS();
		}
		else
		{
			s_jug.cs[0] = '\0';
		}
		s_jug.heldMs     = 0;
		s_jug.readySince = 0;
		s_jug.lastTime   = now;
		return;
	}

	minPlayers = vg_Jug_Get(VG_JUG_MINPLAYERS);
	scoreSec   = vg_Jug_Get(VG_JUG_SCORE_SEC);
	winScore   = vg_Jug_Get(VG_JUG_WINSCORE);

	for (i = 0; i < level.maxclients; i++)
	{
		if (vg_Jug_Team(&g_entities[i]))
		{
			players++;
		}
	}

	/* Too few players: no Juggernaut, and the start delay begins again
	 * only once enough have joined. */
	if (players < minPlayers)
	{
		if (s_jug.jug >= 0)
		{
			vg_Jug_Uncrown();
		}
		s_jug.readySince = 0;
	}
	else if (!s_jug.readySince)
	{
		s_jug.readySince = now ? now : 1;
	}

	/* The current Juggernaut left the game / his team / died without a new
	 * crown being handed out (suicide, world): re-pick. */
	if (s_jug.jug >= 0 && !vg_Jug_Eligible(&g_entities[s_jug.jug]))
	{
		int next = vg_Jug_PickEligible(s_jug.jug);

		if (next >= 0)
		{
			vg_Jug_Crown(next, 0);
		}
		else
		{
			vg_Jug_Uncrown();
		}
	}

	/* Crown the first Juggernaut once the start delay has passed. */
	if (s_jug.jug < 0 && s_jug.readySince && now - s_jug.readySince >= vg_Jug_Get(VG_JUG_STARTDELAY) * 1000)
	{
		int first = vg_Jug_PickEligible(-1);

		if (first >= 0)
		{
			vg_Jug_Crown(first, 1);
		}
	}

	/* The "mode is on" banner, once per selection, when the mode is live. */
	if (!s_jug.announced)
	{
		s_jug.announced = 1;
		trap_SendServerCommand(-1, va("cp \"%s\" 1", vg_Tr("^3Juggernaut^7 is on: kill the Juggernaut to take the crown")));
	}

	/* Points for time held: whole seconds, the remainder carried to the
	 * next tick so nothing is lost (vg_Jug_ScoreForHeldMs owns the rule). */
	if (s_jug.jug >= 0 && vg_Jug_Alive(&g_entities[s_jug.jug]))
	{
		delta = now - s_jug.lastTime;
		if (delta > 0 && delta < 10000)   /* ignore a time warp / map load gap */
		{
			s_jug.heldMs += delta;
		}
		gained = vg_Jug_ScoreForHeldMs(s_jug.heldMs, scoreSec);
		if (gained > 0)
		{
			s_jug.cl[s_jug.jug].score += gained;
			s_jug.dirty                = 1;
		}
		s_jug.heldMs %= 1000;   /* keep the sub-second remainder */

		/* First to the win score takes the map (0 = no cap: the clock ends
		 * it, see vg_Jug_MapClock, and the highest score wins). */
		if (!s_jug.ended && vg_Jug_IsWin(s_jug.cl[s_jug.jug].score, winScore))
		{
			vg_Jug_EndMap(winScore);
		}
	}

	/* The authoritative mode score lives in s_jug.cl[].score; mirror it
	 * into PERS_SCORE every frame because the stock G_SetPlayerScore
	 * recomputes PERS_SCORE from skill points whenever a player earns XP
	 * (a kill), which would otherwise wipe the mode score the moment it
	 * mattered. */
	s_jug.leader = vg_Jug_Leader();
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t *e = &g_entities[i];

		if (e->client && e->client->pers.connected == CON_CONNECTED)
		{
			e->client->ps.persistant[PERS_SCORE] = s_jug.cl[i].score;
		}
	}
	if (s_jug.dirty)
	{
		/* Re-sort the scoreboard (level.sortedClients) so the leader and
		 * the win line match the mode score we just pushed. */
		s_jug.dirty = 0;
		CalculateRanks();
	}

	vg_Jug_BuildCS();
	s_jug.lastTime = now;
}

/* ------------------------------------------------------------------ */
/* Gameplay hooks                                                     */
/* ------------------------------------------------------------------ */

static void vg_Jug_PreMove(gentity_t *ent, usercmd_t *ucmd)
{
	int slot;

	(void)ucmd;
	if (!vg_Jug_Active() || !ent->client || !vg_Jug_IsJug((int)(ent - g_entities)))
	{
		return;
	}
	slot = (int)(ent - g_entities);

	/* Heal to full once the maxHealth hook has raised STAT_MAX_HEALTH to
	 * the Juggernaut value: a player crowned mid-life (or a fresh spawn)
	 * rises to the full buffed health instead of his stock health. */
	if (s_jug.cl[slot].healFix && vg_Jug_Alive(ent))
	{
		int mx = ent->client->ps.stats[STAT_MAX_HEALTH];

		if (mx >= vg_Jug_Get(VG_JUG_HEALTH))
		{
			ent->health                        = mx;
			ent->client->ps.stats[STAT_HEALTH] = mx;
			s_jug.cl[slot].healFix             = 0;
		}
	}

	/* ps.speed is networked, so cgame predicts with the same value (Hide
	 * 'n Seek and Zombie set their per-client speed the same way). */
	ent->client->ps.speed = vg_Jug_SpeedScale(ent->client->ps.speed, vg_Jug_Get(VG_JUG_SPEED));
}

/**
 * @brief A death. If the Juggernaut died, the killer inherits the crown
 *        and the bounty (a suicide / world death re-picks instead); if
 *        the Juggernaut made the kill, it scores _score_kill.
 */
static void vg_Jug_PlayerDie(gentity_t *self, gentity_t *attacker, int meansOfDeath)
{
	int slot, killer;

	if (!vg_Jug_Active() || !self->client)
	{
		return;
	}
	slot   = (int)(self - g_entities);
	killer = (attacker && attacker->client && attacker != self) ? (int)(attacker - g_entities) : -1;

	if (vg_Jug_IsJug(slot) && meansOfDeath != MOD_SWITCHTEAM)
	{
		/* The crown moves. A real, living, connected killer takes it and
		 * the bounty; a suicide / world kill / a dead killer re-picks. */
		if (killer >= 0 && vg_Jug_Eligible(attacker))
		{
			int bounty = vg_Jug_Get(VG_JUG_BOUNTY);

			if (bounty > 0)
			{
				s_jug.cl[killer].score += bounty;   /* the dethrone bounty */
			}
			G_LogPrintf("VG_Jug: dethrone victim=%d killer=%d bounty=%d t=%d\n", slot, killer, bounty,
			            (level.time - level.startTime) / 1000);
			vg_Jug_Crown(killer, 0);
		}
		else
		{
			int next = vg_Jug_PickEligible(slot);

			G_LogPrintf("VG_Jug: jug lost (no valid killer) victim=%d t=%d\n", slot, (level.time - level.startTime) / 1000);
			if (next >= 0)
			{
				vg_Jug_Crown(next, 0);
			}
			else
			{
				vg_Jug_Uncrown();   /* the frame re-crowns when someone is alive again */
			}
		}
		s_jug.dirty = 1;
	}
	else if (killer >= 0 && vg_Jug_IsJug(killer) && meansOfDeath != MOD_SWITCHTEAM)
	{
		/* The Juggernaut downed a hunter: its own kill points. */
		int kill = vg_Jug_Get(VG_JUG_SCORE_KILL);

		if (kill > 0)
		{
			s_jug.cl[killer].score += kill;
			s_jug.dirty             = 1;
		}
		G_LogPrintf("VG_Jug: jugkill killer=%d victim=%d points=%d t=%d\n", killer, slot, kill,
		            (level.time - level.startTime) / 1000);
	}
}

static void vg_Jug_ClientDisconnect(int clientNum)
{
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	/* Nothing of a former occupant of the slot survives (score and crown
	 * included: a rejoiner starts at 0 and is not the Juggernaut). */
	Com_Memset(&s_jug.cl[clientNum], 0, sizeof(s_jug.cl[clientNum]));
	if (s_jug.jug == clientNum)
	{
		vg_Jug_Uncrown();   /* the frame re-picks next tick */
	}
	if (s_jug.leader == clientNum)
	{
		s_jug.leader = -1;
	}
}

/**
 * @brief Damage scaling (framework hook damageScale, before the hit
 *        region multipliers): the Juggernaut takes _dmg_taken percent of
 *        a hit (tougher skin, always at least 1 so it stays killable) and
 *        deals _dmg_dealt percent (harder hits). Both numbers come from
 *        the rules core; a region multiplier (headshot) then still scales
 *        the result, so a head hit on the Juggernaut is tougher-but-fair.
 */
static int vg_Jug_DamageScale(gentity_t *targ, gentity_t *attacker, int mod, int take)
{
	int ts, as;

	(void)mod;
	if (!vg_Jug_Active() || s_jug.jug < 0 || !targ || !targ->client)
	{
		return take;
	}
	ts = (int)(targ - g_entities);
	as = (attacker && attacker->client) ? (int)(attacker - g_entities) : -1;

	/* The Juggernaut hitting someone else: harder hits. (Self damage is
	 * left alone - a Juggernaut should not nuke himself with his buff.) */
	if (as >= 0 && as != ts && vg_Jug_IsJug(as))
	{
		return vg_Jug_DamageDealt(take, vg_Jug_Get(VG_JUG_DMG_DEALT));
	}
	/* A hit landing on the Juggernaut: tougher skin. */
	if (vg_Jug_IsJug(ts) && as != ts)
	{
		return vg_Jug_DamageTaken(take, vg_Jug_Get(VG_JUG_DMG_TAKEN));
	}
	return take;
}

/* Named *_Hook to avoid clashing with the rules-core vg_Jug_MaxHealth. */
static int vg_Jug_MaxHealthHook(gclient_t *client, int stockMax)
{
	gentity_t *ent;

	if (!vg_Jug_Active() || s_jug.jug < 0 || !client)
	{
		return stockMax;
	}
	ent = &g_entities[client - level.clients];
	/* vg_Jug_MaxHealth (rules core) returns the clamped Juggernaut health
	 * for the Juggernaut and the stock max for everybody else. */
	return vg_Jug_MaxHealth(vg_Jug_IsJug((int)(ent - g_entities)), stockMax, vg_Jug_Get(VG_JUG_HEALTH));
}

static int vg_Jug_SpawnWeapons(gclient_t *client)
{
	gentity_t *ent;

	if (!vg_Jug_Active() || s_jug.jug < 0 || !client)
	{
		return 0;
	}
	ent = &g_entities[client - level.clients];
	if (!vg_Jug_IsJug((int)(ent - g_entities)))
	{
		return 0;   /* an ordinary hunter keeps the stock loadout */
	}
	if (vg_Jug_WeaponSetting() == VG_JUG_W_STOCK)
	{
		return 0;   /* "stock" weapon: only the buffs apply, no special gun */
	}
	/* Returning 1 skips the stock grenades, primary, secondary and class
	 * weapons: the heavy weapon plus the kept class tools is the loadout
	 * (Zombie's spawnWeapons returns 1 the same way). */
	vg_Jug_Equip(ent);
	return 1;
}

static int vg_Jug_FreeForAll(void)
{
	/* Everyone hunts everyone: killing the Juggernaut and killing each
	 * other both count, so a same-team kill is a normal kill (no teamkill
	 * penalty) and friendly fire always applies. Asked only for the
	 * selected mode by the framework. */
	return 1;
}

/**
 * @brief Map clock (framework hook mapClock): the map-time setting
 *        vg_mode_jug_maptime, and - as the "round limit" that satisfies
 *        the framework's "maptime 0 needs a map-ender" safety rule - the
 *        win score. Juggernaut plays no rounds, so *roundLimit is really
 *        the score cap: a positive win score ends the map itself (the
 *        clock may be off), a win score of 0 falls back to the map's
 *        timelimit (and the framework warns, which is correct - with no
 *        clock and no cap the map would never end).
 */
static int vg_Jug_MapClock(int *roundLimit)
{
	*roundLimit = vg_Jug_Get(VG_JUG_WINSCORE);
	return vg_Jug_Get(VG_JUG_MAPTIME);
}

static void vg_Jug_AppendConfigstring(char *info, int size)
{
	(void)size;
	if (s_jug.cs[0])
	{
		Info_SetValueForKey(info, VG_JUG_CS_KEY, s_jug.cs);
	}
}

/**
 * @brief The shared "vgm" round info: Juggernaut has no rounds, so it
 *        only names the phase (waiting / playing) and, at the
 *        intermission, the map winner (the highest score) so the shared
 *        result banner and the games.log line are right.
 */
static void vg_Jug_RoundInfo(vg_mode_cs_t *out)
{
	out->round     = 0;
	out->maxRounds = 0;
	out->axisWins  = 0;
	out->alliesWins = 0;

	if (level.intermissiontime)
	{
		int scores[MAX_CLIENTS], i, winner;

		for (i = 0; i < MAX_CLIENTS; i++)
		{
			scores[i] = (g_entities[i].client && g_entities[i].client->pers.connected == CON_CONNECTED)
			            ? s_jug.cl[i].score : -1;
		}
		winner      = vg_Jug_WinnerByScore(scores, MAX_CLIENTS);
		out->phase  = VG_MODE_PH_END;
		out->winner = winner >= 0 ? VG_MODE_WIN_PLAYER : VG_MODE_WIN_DRAW;
		out->mvp    = winner;
		return;
	}
	out->phase  = (s_jug.jug >= 0) ? VG_MODE_PH_PLAY : VG_MODE_PH_WAIT;
	out->winner = VG_MODE_WIN_NONE;
	out->mvp    = s_jug.jug;
}

static const char *vg_Jug_StatusLine(int i)
{
	const char *name;

	switch (i)
	{
	case 0:
		if (s_jug.jug >= 0 && g_entities[s_jug.jug].client)
		{
			name = g_entities[s_jug.jug].client->pers.netname;
			return vg_Tr("Juggernaut: %s, score %d / %d", name, s_jug.cl[s_jug.jug].score, vg_Jug_Get(VG_JUG_WINSCORE));
		}
		return vg_Tr("Juggernaut: nobody crowned yet (win score %d)", vg_Jug_Get(VG_JUG_WINSCORE));
	case 1:
		if (s_jug.leader >= 0 && g_entities[s_jug.leader].client)
		{
			return vg_Tr("leader: %s with %d", g_entities[s_jug.leader].client->pers.netname, s_jug.cl[s_jug.leader].score);
		}
		return NULL;
	default:
		return NULL;
	}
}

/*
 * Juggernaut in the framework's table. No legacy switch (new mode), no
 * own HUD flag (cgame draws its banner from "vgj" but keeps the shared
 * line's place), free-for-all, not inside the stock LMS gametype.
 */
static const vg_mode_def_t s_juggernaut =
{
	VG_JUG_MODE_NAME,            /* name: vg_mode juggernaut, !mode juggernaut, callvote */
	VG_N_("Juggernaut"),         /* displayName                                          */
	NULL,                        /* legacyCvar: none                                     */
	VG_MODE_F_FFA,               /* everyone is everyone's rival                         */
	vg_Jug_RegisterCvars,
	vg_Jug_Init,
	vg_Jug_Frame,
	vg_Jug_Selected,
	vg_Jug_Deselected,
	vg_Jug_PreMove,              /* per move: the Juggernaut's speed and the heal-to-full */
	NULL,                        /* spawnRule: the stock reinforcement waves             */
	vg_Jug_PlayerDie,
	vg_Jug_ClientDisconnect,
	NULL,                        /* damageAllowed: the buffs handle the balance          */
	vg_Jug_SpawnWeapons,
	NULL,                        /* canPickupWeapon: the Juggernaut may grab what it finds */
	NULL,                        /* teamCommand: the stock team rules                    */
	NULL,                        /* snapshotVisible: everybody sees everybody            */
	NULL,                        /* blocksObjectiveEnd: the score / clock decides the map */
	NULL,                        /* timelimit: the map clock ends it                     */
	vg_Jug_AppendConfigstring,
	vg_Jug_RoundInfo,
	NULL,                        /* addInfo: nothing extra on the vg_funinfo line        */
	vg_Jug_StatusLine,
	NULL,                        /* restartRound: no rounds to restart                   */
	NULL,                        /* statsFields: nothing extra yet                       */
	vg_Jug_DamageScale,          /* damageScale: tougher skin / harder hits              */
	vg_Jug_MaxHealthHook,        /* maxHealth: the Juggernaut's extra health             */
	NULL,                        /* postMove: nothing after the move                     */
	NULL,                        /* damageFinal: the flat buffs do not need the region   */
	NULL,                        /* botWeapon: bots use the heavy weapon as given        */
	vg_Jug_FreeForAll,           /* freeForAll: always 1                                 */
	vg_Jug_MapClock              /* mapClock: the map clock, the win score ends it       */
};

const vg_mode_def_t *vg_ModeJuggernaut_Def(void)
{
	return &s_juggernaut;
}
