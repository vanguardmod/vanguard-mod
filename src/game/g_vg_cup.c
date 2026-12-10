/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * g_vg_cup.c — cup tools (v0.24.0): knife round and map veto, the game
 * glue around the SDK-free rules in bg_vg_cup.c. Hook sites: g_vg_cup.h.
 * Player documentation: docs/CUP_VS_PUBLIC.md and the manual's cup
 * chapter.
 *
 * KNIFE ROUND (vg_kniferound 1, default 0)
 * ---------------------------------------
 * Built INTO ETLegacy's warmup, not next to it, so ready-up, referee
 * and stopwatch keep working as they are:
 *
 *   1. Warmup, players /ready. When CheckWolfMP would start the match
 *      countdown, vg_Cup_StartKnifeInstead() starts the knife round
 *      instead: vg_kniferound_state = "round", map_restart into warmup
 *      (everybody respawns at the spawns, ready flags are reset).
 *   2. After the restart (vg_Cup_Init sees "round"): a short countdown
 *      (no damage), then FIGHT: knives only (vg_Knife_SpawnWeapons).
 *      Knife hits between enemies who were in the round when it
 *      started always count, whatever match_warmupDamage says (a cup
 *      config may set 0); every other player damage is blocked
 *      (vg_Knife_DamageRule); a dead player stays dead
 *      (vg_Knife_RespawnBlocked). Warmup stays the game state: no match
 *      clock, no objectives, no stats, no pauses spent.
 *   3. The last team standing wins (vg_Knife_Winner; at the time limit
 *      vg_kniferound_time the team with more players / more health).
 *   4. The winners choose with /side (stay, swap, axis, allies,
 *      attack, defence) within vg_kniferound_choosetime; then
 *      vg_kniferound_default applies. state = "done", teams swapped if
 *      needed (G_swapTeams), map_restart into warmup.
 *   5. Players /ready again; the done state lets the countdown start.
 *
 * Why a second /ready: the knife round must start with everybody
 * present (the first ready is that signal) and the match must start
 * with everybody on the right side with the class they want (the
 * second). Referees can skip both with "ref allready" as usual.
 *
 * "done" survives map_restart (stopwatch round 2, a stopped countdown,
 * "ref restart"), so there is one knife round per match. It is cleared
 * on a new map (vg_Cup_Init with restart 0) and when the match ends
 * (intermission of its last round), so a replay of the same map with
 * nextmap "map_restart 0" (legacy6 / vanguard6) gets a new one.
 *
 * MAP VETO (vg_veto 1 lets players start it; referees always can)
 * ---------------------------------------------------------------
 *   1. In warmup both teams type /veto start (or a referee "ref veto
 *      start"): the pool vg_veto_pool is checked (maps missing on the
 *      server are left out), the format vg_veto_format gives the steps,
 *      vg_veto_first the team that begins.
 *   2. The team whose turn it is types /veto <map> (any member: ETLegacy
 *      has no team captains; the first valid command counts, so teams
 *      agree in team chat first, like with /ready). A step that runs
 *      out of time (vg_veto_time) takes a random free map.
 *   3. While the veto runs the match cannot start (vg_Cup_WarmupHold).
 *   4. Result = picks in order + decider -> vg_veto_series. The server
 *      changes to the first map after a few seconds and from then on
 *      keeps "nextmap" pointing at the next map of the series
 *      (stopwatch: "map_restart 0" between the two rounds). After the
 *      last map's match, nextmap is restored to the value it had
 *      before the veto (vg_veto_savednext).
 *
 * Persistence: all state that must outlive a map_restart or a map
 * change lives in cvars (vg_kniferound_state, vg_veto_progress,
 * vg_veto_series, vg_veto_seriespos, vg_veto_savednext; read-only for
 * players and rcon "set", written by the game). The static s_cup below
 * is rebuilt from them in vg_Cup_Init. The HUD reads CS_VG_CUP
 * (src/cgame/cg_vg_cup.c).
 */

#include "g_local.h"
#include "g_vg_cup.h"
#include "bg_vg_cup.h"
#include "bg_vg_i18n.h"
#include "g_vg_mode.h"

/* bg_vg_cup.c numbers the teams like team_t; a change there must fail
 * the build, not silently swap the teams of a cup final. */
typedef char vg_cup_team_numbers_agree[(TEAM_AXIS == VG_CUP_AXIS && TEAM_ALLIES == VG_CUP_ALLIES) ? 1 : -1];

/* Knife round phases (s_cup.phase, also sent to cgame in CS_VG_CUP). */
#define VG_KNIFE_OFF       0
#define VG_KNIFE_PREFIGHT  1   /* countdown after the restart, no damage   */
#define VG_KNIFE_FIGHT     2   /* knives out, no respawn                    */
#define VG_KNIFE_CHOOSE    3   /* the winners choose their side             */
#define VG_KNIFE_APPLIED   4   /* choice made, restart into warmup pending  */

/* Countdown before the fight: long enough to read the message and walk
 * out of the spawn, short enough that nobody gets bored. Clients stay
 * connected through a map_restart, so no loading time is needed. */
#define VG_KNIFE_PREFIGHT_MS  6000
/* Pause between the side choice and the restart into warmup, so the
 * "teams are swapped" message is read before the screen changes. */
#define VG_KNIFE_RESTART_MS   4000
/* Reminder of the open side choice to the winners. */
#define VG_KNIFE_REMIND_MS    10000
/* Pause between the end of the veto and the change to the first map. */
#define VG_VETO_MAPCHANGE_MS  10000

static struct
{
	/* knife round */
	int phase;                 /* VG_KNIFE_*                                  */
	int fightTime;             /* level.time of FIGHT (PREFIGHT)              */
	int endTime;               /* fight time limit / choice deadline, 0 = none */
	int winner;                /* TEAM_AXIS / TEAM_ALLIES in CHOOSE/APPLIED  */
	int lastCount;             /* last countdown second announced            */
	int nextRemind;            /* level.time of the next /side reminder      */
	int restartAt;             /* level.time of a delayed map_restart, 0 none */
	qboolean restartQueued;    /* a map_restart was sent: wait for it        */
	int restartQueuedAt;       /* level.time it was sent (safety net)        */
	int in[MAX_CLIENTS];       /* team a player fought for, 0 = not in round  */
	int alive[TEAM_NUM_TEAMS]; /* players standing (for the HUD)             */

	/* map veto */
	vg_veto_t veto;
	qboolean vetoActive;       /* steps are being taken                      */
	int stepEnd;               /* level.time the current step runs out, 0 none */
	int request[TEAM_NUM_TEAMS]; /* /veto start of a team (1 = asked)        */
	int mapAt;                 /* level.time of the map change, 0 none       */
	char mapTo[VG_VETO_MAP_LEN];
	char format[16];           /* format of the running veto (for messages)  */

	/* match end seen (intermission of the last round), once per map */
	qboolean matchEndSeen;
	/* last CS_VG_CUP sent */
	char cs[2048];
} s_cup;

/* ------------------------------------------------------------------ */
/* Small helpers                                                      */
/* ------------------------------------------------------------------ */

/** "Axis" / "Allies" as a translatable segment (argument of vg_Tr).
 *  Only for label-style lines ("Allies: ban a map ...", "turn:
 *  Allies"), where the bare team noun is grammatical in every
 *  language. Inside a sentence use vg_cup_teamBy / vg_cup_teamFor. */
static const char *vg_cup_teamName(int team)
{
	return team == TEAM_AXIS ? vg_TrStr(VG_N_("Axis")) : vg_TrStr(VG_N_("Allies"));
}

/** "by the Axis" / "by the Allies" as ONE translatable segment.
 *
 *  Why a whole phrase instead of "by %s" + team noun (fix in v0.24.1):
 *  German needs the article and the case of the team noun, and they
 *  differ per team ("von der Achse" but "von den Alliierten"). v0.24.0
 *  inserted the bare noun into the sentence, which gave "gebannt von
 *  Alliierte" / "Wahl von Achse" in German. With the preposition, the
 *  article and the inflected noun in one msgid per team, de.po can
 *  get every form right, and English reads "by the Allies" instead of
 *  the ungrammatical "Allies begins" / "Allies asks". */
static const char *vg_cup_teamBy(int team)
{
	return team == TEAM_AXIS ? vg_TrStr(VG_N_("by the Axis")) : vg_TrStr(VG_N_("by the Allies"));
}

/** "for the Axis" / "for the Allies" as ONE translatable segment (same
 *  reason as vg_cup_teamBy: German "für die Achse" / "für die
 *  Alliierten" instead of "für Achse"). */
static const char *vg_cup_teamFor(int team)
{
	return team == TEAM_AXIS ? vg_TrStr(VG_N_("for the Axis")) : vg_TrStr(VG_N_("for the Allies"));
}

/** Text to the console of everybody (and the server log). */
static void vg_cup_printAll(const char *text)
{
	AP(va("print \"%s\n\"", text));
}

/** Text as console line AND centre print to everybody. */
static void vg_cup_announce(const char *text)
{
	AP(va("print \"%s\n\"", text));
	AP(va("cp \"%s\n\"", text));
}

/** A server command to every player of one team. */
static void vg_cup_toTeam(int team, const char *cmd)
{
	int i;

	for (i = 0; i < level.numConnectedClients; i++)
	{
		int cl = level.sortedClients[i];

		if (level.clients[cl].sess.sessionTeam == team)
		{
			CPx(cl, cmd);
		}
	}
}

/** Answer to a player (console) or to the server console (English). */
static void vg_cup_reply(gentity_t *ent, const char *text)
{
	if (ent)
	{
		CP(va("print \"%s\n\"", text));
	}
	else
	{
		G_Printf("%s\n", vg_TrEnglish(text));
	}
}

/** A string cvar into a static buffer (one at a time). */
static const char *vg_cup_cvar(const char *name)
{
	/* MAX_STRING_CHARS, not MAX_STRING_CHARS (256): the packed
	 * veto and a long pool are longer than a vmCvar_t can hold, the
	 * engine's cvar itself is not limited to 256. */
	static char buf[MAX_STRING_CHARS];

	trap_Cvar_VariableStringBuffer(name, buf, sizeof(buf));
	return buf;
}

/** Clamp helper for the second-based cvars. */
static int vg_cup_clamp(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

/** The map's defending team from the map script (CS_MULTI_INFO "d"),
 *  0 when the script names none. */
static int vg_cup_defender(void)
{
	char       cs[MAX_STRING_CHARS];
	const char *d;

	trap_GetConfigstring(CS_MULTI_INFO, cs, sizeof(cs));
	d = Info_ValueForKey(cs, "d");
	if (!d[0])
	{
		return 0;
	}
	/* wm_set_defending_team 0 = Axis defend, 1 = Allies defend */
	return Q_atoi(d) ? TEAM_ALLIES : TEAM_AXIS;
}

/** Is the current gametype one with sides and a normal map end? */
static qboolean vg_cup_teamGametype(void)
{
	return (g_gametype.integer == GT_WOLF || g_gametype.integer == GT_WOLF_STOPWATCH
	        || g_gametype.integer == GT_WOLF_CAMPAIGN) ? qtrue : qfalse;
}

/** Is a player standing in the knife round (alive, in limbo or not)? */
static qboolean vg_cup_standing(int cl)
{
	gentity_t *ent = g_entities + cl;

	return (ent->client && ent->client->pers.connected == CON_CONNECTED
	        && ent->client->sess.sessionTeam == s_cup.in[cl] && ent->health > 0
	        && !(ent->client->ps.pm_flags & PMF_LIMBO)) ? qtrue : qfalse;
}

/* ------------------------------------------------------------------ */
/* Knife round                                                        */
/* ------------------------------------------------------------------ */

/**
 * Can a knife round start now? Reasons it cannot go to why (a vg_Tr
 * text) when not NULL. Only warmup, only team gametypes without a
 * VanguardMod game mode (a mode has its own rounds), stopwatch only
 * before the first round, and both teams need players.
 */
static qboolean vg_cup_knifeAllowed(const char **why)
{
	const char *dummy;

	if (!why)
	{
		why = &dummy;
	}
	if (g_gamestate.integer != GS_WARMUP)
	{
		*why = vg_Tr("^3The knife round can only start in warmup.");
		return qfalse;
	}
	if (!vg_cup_teamGametype() || vg_Mode_Selected())
	{
		*why = vg_Tr("^3No knife round in this game type or game mode.");
		return qfalse;
	}
	if (g_gametype.integer == GT_WOLF_STOPWATCH && trap_Cvar_VariableIntegerValue("g_currentRound") != 0)
	{
		*why = vg_Tr("^3The knife round is only played before the first stopwatch round.");
		return qfalse;
	}
	if (!TeamCount(-1, TEAM_AXIS) || !TeamCount(-1, TEAM_ALLIES))
	{
		*why = vg_Tr("^3Both teams need players for a knife round.");
		return qfalse;
	}
	if (s_cup.vetoActive || s_cup.mapAt)
	{
		*why = vg_Tr("^3Not while a map veto is running.");
		return qfalse;
	}
	return qtrue;
}

/** Start the knife round: remember it in the cvar and restart the map
 *  into warmup (everybody spawns fresh with the knife). */
static void vg_cup_knifeStart(void)
{
	trap_Cvar_Set("vg_kniferound_state", "round");
	vg_cup_announce(vg_Tr("^3KNIFE ROUND!^7 Knives only - the winning team chooses its side."));
	G_LogPrintf("VG_Knife: start\n");
	s_cup.restartQueued   = qtrue;
	s_cup.restartQueuedAt = level.time;
	s_cup.phase           = VG_KNIFE_OFF;
	/* GS_RESET, not GS_WARMUP: the engine refuses a warmup -> warmup
	 * transition (SV_CheckTransitionGameState); GS_RESET becomes warmup
	 * again, like "reset_match" in warmup does it. */
	trap_SendConsoleCommand(EXEC_APPEND, va("map_restart 0 %i\n", GS_RESET));
}

/** Knife round over without a side choice (cancel / skip). done = the
 *  match may start without one; otherwise the next ready-up starts a
 *  new knife round. Restarts into warmup when a round was running. */
static void vg_cup_knifeStop(qboolean done)
{
	qboolean running = (s_cup.phase != VG_KNIFE_OFF) ? qtrue : qfalse;

	trap_Cvar_Set("vg_kniferound_state", done ? "done" : "");
	s_cup.phase   = VG_KNIFE_OFF;
	s_cup.endTime = 0;
	if (running)
	{
		/* back to a normal warmup with the normal loadout */
		s_cup.restartAt = level.time + 1000;
	}
}

/** Apply the side choice of the winners. */
static void vg_cup_knifeApply(int side, qboolean timedOut)
{
	int        winner = s_cup.winner;
	int        swap   = vg_Knife_NeedSwap(side, winner, vg_cup_defender());
	const char *label;

	/* The choice as players typed it, translated (de.po). */
	switch (side)
	{
	case VG_SIDE_SWAP:
		label = vg_TrStr(VG_N_("swap"));
		break;
	case VG_SIDE_AXIS:
		label = vg_TrStr(VG_N_("Axis"));
		break;
	case VG_SIDE_ALLIES:
		label = vg_TrStr(VG_N_("Allies"));
		break;
	case VG_SIDE_ATTACK:
		label = vg_TrStr(VG_N_("attack"));
		break;
	case VG_SIDE_DEFENCE:
		label = vg_TrStr(VG_N_("defence"));
		break;
	default:
		label = vg_TrStr(VG_N_("stay"));
		break;
	}

	if (timedOut)
	{
		vg_cup_printAll(vg_Tr("^3No side chosen in time:^7 the server default (%s) applies.", label));
	}
	if (swap < 0)
	{
		/* attack/defence on a map whose script names no defender */
		vg_cup_announce(vg_Tr("^3This map has no defending side: the teams stay as they are."));
		swap = 0;
	}
	/* Passive with the "by the <team>" phrase (fix in v0.24.1): the
	 * v0.24.0 lines put the bare team noun first, which German could
	 * only render as "Wahl von Alliierte" (see vg_cup_teamBy). */
	if (swap)
	{
		vg_cup_announce(vg_Tr("^3%s^7 was chosen %s - the teams are swapped.", label, vg_cup_teamBy(winner)));
	}
	else
	{
		vg_cup_announce(vg_Tr("^3%s^7 was chosen %s - the teams stay as they are.", label, vg_cup_teamBy(winner)));
	}
	G_LogPrintf("VG_Knife: side winner=%d choice=%s swap=%d timeout=%d\n", winner, vg_Knife_SideName(side), swap, timedOut ? 1 : 0);

	trap_Cvar_Set("vg_kniferound_state", "done");
	s_cup.phase   = VG_KNIFE_APPLIED;
	s_cup.endTime = 0;
	if (swap)
	{
		/* ETLegacy's own swap (the same as "ref swap" in warmup): teams,
		 * team weapons, unready, respawn. The restart below then starts
		 * a clean warmup on the new sides. */
		G_swapTeams();
	}
	vg_cup_printAll(vg_Tr("^7Warmup restarts in a moment - then ^3/ready^7 to start the match."));
	s_cup.restartAt = level.time + VG_KNIFE_RESTART_MS;
}

/** The fight is decided: winners choose. */
static void vg_cup_knifeWinner(int winner, qboolean timeUp)
{
	int secs = vg_cup_clamp(vg_kniferound_choosetime.integer, 5, 300);

	s_cup.phase      = VG_KNIFE_CHOOSE;
	s_cup.winner     = winner;
	s_cup.endTime    = level.time + secs * 1000;
	s_cup.nextRemind = level.time + VG_KNIFE_REMIND_MS;
	trap_Cvar_Set("vg_kniferound_state", winner == TEAM_AXIS ? "choose 1" : "choose 2");
	G_globalSound("sound/osp/fight.wav");
	if (timeUp)
	{
		vg_cup_printAll(vg_Tr("^3Knife round time is up:^7 more players standing (then more health) wins."));
	}
	vg_cup_announce(vg_Tr("^3%s^7 won the knife round!", vg_cup_teamName(winner)));
	vg_cup_toTeam(winner, va("cp \"%s\n\"", vg_Tr("^3Your team won the knife round!^7\nChoose your side: ^3/side stay^7, ^3swap^7, ^3attack^7 or ^3defence^7 (%d s)", secs)));
	vg_cup_toTeam(winner, va("print \"%s\n\"", vg_Tr("^7Choose your side: ^3/side stay^7, ^3/side swap^7, ^3/side axis^7, ^3/side allies^7, ^3/side attack^7 or ^3/side defence^7 (%d s).", secs)));
	G_LogPrintf("VG_Knife: winner=%d axis=%d allies=%d timeup=%d\n", winner, s_cup.alive[TEAM_AXIS], s_cup.alive[TEAM_ALLIES], timeUp ? 1 : 0);
}

/** One frame of the knife round. */
static void vg_cup_knifeFrame(void)
{
	int i;

	switch (s_cup.phase)
	{
	case VG_KNIFE_PREFIGHT:
	{
		int left = (s_cup.fightTime - level.time + 999) / 1000;

		if (left > 0)
		{
			if (left != s_cup.lastCount && left <= 5)
			{
				s_cup.lastCount = left;
				AP(va("cp \"%s\n\"", vg_Tr("^3KNIFE ROUND^7 starts in ^1%d", left)));
			}
			return;
		}
		/* FIGHT: whoever is standing now is in the round. */
		Com_Memset(s_cup.in, 0, sizeof(s_cup.in));
		s_cup.alive[TEAM_AXIS] = s_cup.alive[TEAM_ALLIES] = 0;
		for (i = 0; i < level.numConnectedClients; i++)
		{
			int       cl  = level.sortedClients[i];
			gclient_t *c  = level.clients + cl;
			gentity_t *ce = g_entities + cl;

			if (c->pers.connected == CON_CONNECTED && (c->sess.sessionTeam == TEAM_AXIS || c->sess.sessionTeam == TEAM_ALLIES)
			    && ce->health > 0 && !(c->ps.pm_flags & PMF_LIMBO))
			{
				s_cup.in[cl] = c->sess.sessionTeam;
				s_cup.alive[c->sess.sessionTeam]++;
			}
		}
		if (!s_cup.alive[TEAM_AXIS] || !s_cup.alive[TEAM_ALLIES])
		{
			vg_cup_announce(vg_Tr("^3Knife round cancelled:^7 a team has no players. Ready up again."));
			G_LogPrintf("VG_Knife: cancelled (empty team)\n");
			vg_cup_knifeStop(qfalse);
			return;
		}
		s_cup.phase   = VG_KNIFE_FIGHT;
		s_cup.endTime = vg_kniferound_time.integer > 0 ? level.time + vg_cup_clamp(vg_kniferound_time.integer, 10, 600) * 1000 : 0;
		G_globalSound("sound/osp/fight.wav");
		AP(va("cp \"%s\n\"", vg_Tr("^1FIGHT!^7 Knives only.")));
		G_LogPrintf("VG_Knife: fight axis=%d allies=%d\n", s_cup.alive[TEAM_AXIS], s_cup.alive[TEAM_ALLIES]);
		return;
	}
	case VG_KNIFE_FIGHT:
	{
		int      hp[TEAM_NUM_TEAMS] = { 0 };
		qboolean timeUp;

		s_cup.alive[TEAM_AXIS] = s_cup.alive[TEAM_ALLIES] = 0;
		for (i = 0; i < MAX_CLIENTS; i++)
		{
			if (s_cup.in[i] && vg_cup_standing(i))
			{
				s_cup.alive[s_cup.in[i]]++;
				hp[s_cup.in[i]] += g_entities[i].health;
			}
		}
		timeUp = (s_cup.endTime && level.time >= s_cup.endTime) ? qtrue : qfalse;
		if (timeUp || !s_cup.alive[TEAM_AXIS] || !s_cup.alive[TEAM_ALLIES])
		{
			vg_cup_knifeWinner(vg_Knife_Winner(s_cup.alive[TEAM_AXIS], s_cup.alive[TEAM_ALLIES], hp[TEAM_AXIS], hp[TEAM_ALLIES], rand()),
			                   (timeUp && s_cup.alive[TEAM_AXIS] && s_cup.alive[TEAM_ALLIES]) ? qtrue : qfalse);
		}
		return;
	}
	case VG_KNIFE_CHOOSE:
		if (level.time >= s_cup.endTime)
		{
			int side = vg_Knife_ParseSide(vg_kniferound_default.string);

			vg_cup_knifeApply(side == VG_SIDE_INVALID ? VG_SIDE_STAY : side, qtrue);
			return;
		}
		if (level.time >= s_cup.nextRemind)
		{
			s_cup.nextRemind = level.time + VG_KNIFE_REMIND_MS;
			vg_cup_toTeam(s_cup.winner, va("cpm \"%s\n\"", vg_Tr("^3Choose your side:^7 /side stay, swap, attack or defence (%d s left)", (s_cup.endTime - level.time + 999) / 1000)));
		}
		return;
	default:
		return;
	}
}

qboolean vg_Knife_SpawnWeapons(gclient_t *client)
{
	/* Knife only from the restart until the restart after the choice
	 * (the choice phase too: nobody should shoot while the winners
	 * talk). The knife itself was given by the caller. */
	return (s_cup.phase != VG_KNIFE_OFF && (client->sess.sessionTeam == TEAM_AXIS || client->sess.sessionTeam == TEAM_ALLIES))
	       ? qtrue : qfalse;
}

qboolean vg_Knife_RespawnBlocked(gentity_t *ent)
{
	/* Out is out while the fight lasts; afterwards (choice phase) the
	 * warmup's instant respawn applies again. */
	return (s_cup.phase == VG_KNIFE_FIGHT && ent->client
	        && (ent->client->sess.sessionTeam == TEAM_AXIS || ent->client->sess.sessionTeam == TEAM_ALLIES)) ? qtrue : qfalse;
}

int vg_Knife_DamageRule(gentity_t *targ, gentity_t *attacker, int mod)
{
	int t, a;

	if (s_cup.phase == VG_KNIFE_OFF || !targ || !targ->client)
	{
		return -1;
	}
	t = targ - g_entities;
	/* Hits from the world or from oneself (falls, a crusher, /kill):
	 * real in the fight, stock warmup rules otherwise. */
	if (!attacker || !attacker->client || attacker == targ)
	{
		return (s_cup.phase == VG_KNIFE_FIGHT && s_cup.in[t]) ? 1 : -1;
	}
	a = attacker - g_entities;
	/* Between players: only in the fight, only between the two teams'
	 * players who were in the round from the start (a late joiner can
	 * neither hit nor be hit), only with the knife (a mounted MG or a
	 * tank of the map would beat a knife). Never a team mate:
	 * match_warmupDamage 2 would allow that in warmup. */
	if (s_cup.phase != VG_KNIFE_FIGHT || !s_cup.in[t] || !s_cup.in[a] || s_cup.in[t] == s_cup.in[a]
	    || (mod != MOD_KNIFE && mod != MOD_KNIFE_KABAR))
	{
		return 0;
	}
	return 1;
}

/* ------------------------------------------------------------------ */
/* Map veto                                                           */
/* ------------------------------------------------------------------ */

/** Save the running veto into vg_veto_progress (survives map_restart). */
static void vg_cup_vetoSave(void)
{
	char buf[VG_VETO_PACK_MAX];

	if (!s_cup.vetoActive || !vg_Veto_Pack(&s_cup.veto, buf, sizeof(buf)))
	{
		buf[0] = '\0';
	}
	trap_Cvar_Set("vg_veto_progress", buf);
	trap_Cvar_Set("vg_veto_progressfmt", s_cup.vetoActive ? s_cup.format : "");
}

/** Seconds per step (0 = no limit). */
static int vg_cup_vetoStepSecs(void)
{
	return vg_veto_time.integer > 0 ? vg_cup_clamp(vg_veto_time.integer, 10, 300) : 0;
}

/** Tell everybody whose turn it is; the acting team also gets a
 *  centre print. */
static void vg_cup_vetoPrompt(void)
{
	int team = vg_Veto_Team(&s_cup.veto);

	if (!team)
	{
		return;
	}
	if (vg_Veto_Action(&s_cup.veto) == VG_VETO_PICK)
	{
		vg_cup_printAll(vg_Tr("^3%s^7: pick a map to play with ^3/veto <map>^7.", vg_cup_teamName(team)));
		vg_cup_toTeam(team, va("cp \"%s\n\"", vg_Tr("^3Your turn: PICK a map^7\n/veto <map>")));
	}
	else
	{
		vg_cup_printAll(vg_Tr("^3%s^7: ban a map with ^3/veto <map>^7.", vg_cup_teamName(team)));
		vg_cup_toTeam(team, va("cp \"%s\n\"", vg_Tr("^3Your turn: BAN a map^7\n/veto <map>")));
	}
	s_cup.stepEnd = vg_cup_vetoStepSecs() ? level.time + vg_cup_vetoStepSecs() * 1000 : 0;
}

/** The veto is over: announce, store the series, schedule the map. */
static void vg_cup_vetoFinish(void)
{
	char result[VG_VETO_MAX_MAPS * VG_VETO_MAP_LEN];
	char first[VG_VETO_MAP_LEN], cur[MAX_QPATH];
	int  n = vg_Veto_Result(&s_cup.veto, result, sizeof(result));

	s_cup.vetoActive = qfalse;
	s_cup.stepEnd    = 0;
	vg_cup_vetoSave();
	if (n <= 0)
	{
		return;
	}
	vg_Veto_SeriesMap(result, 0, first, sizeof(first));
	if (n == 1)
	{
		vg_cup_announce(vg_Tr("^3Map veto done.^7 The map is ^3%s^7.", first));
	}
	else
	{
		vg_cup_announce(vg_Tr("^3Map veto done.^7 Maps in order: ^3%s^7 (the last one is the decider).", result));
	}
	G_LogPrintf("VG_Veto: done maps=%s\n", result);

	/* The value nextmap had before the series, restored after it. A
	 * second veto during a running series keeps the first saved value
	 * (the series' own nextmap is no "before"). */
	if (!vg_cup_cvar("vg_veto_series")[0])
	{
		trap_Cvar_Set("vg_veto_savednext", vg_cup_cvar("nextmap"));
	}
	trap_Cvar_Set("vg_veto_series", result);
	trap_Cvar_Set("vg_veto_seriespos", "0");

	trap_Cvar_VariableStringBuffer("mapname", cur, sizeof(cur));
	if (!Q_stricmp(cur, first))
	{
		vg_cup_printAll(vg_Tr("^7%s is already running: ready up to start.", first));
		return;
	}
	vg_cup_printAll(vg_Tr("^7Changing to ^3%s^7 in %d seconds.", first, VG_VETO_MAPCHANGE_MS / 1000));
	Q_strncpyz(s_cup.mapTo, first, sizeof(s_cup.mapTo));
	s_cup.mapAt = level.time + VG_VETO_MAPCHANGE_MS;
}

/* How a veto step was taken (vg_cup_vetoAct): the message differs. */
#define VG_VETO_BY_TEAM     0   /* /veto <map> of the team, or a referee for it */
#define VG_VETO_BY_TIMEOUT  1   /* vg_veto_time ran out: random free map        */
#define VG_VETO_BY_SKIP     2   /* "ref veto skip": random free map             */

/** Take the current step on map idx for team (how: VG_VETO_BY_*). */
static void vg_cup_vetoAct(int team, int idx, int how)
{
	int        action = vg_Veto_Action(&s_cup.veto);
	const char *map;

	if (vg_Veto_Act(&s_cup.veto, team, idx) != VG_VETO_OK)
	{
		return;
	}
	map = s_cup.veto.maps[idx];
	/* The team goes in as a whole phrase ("for the Allies", "by the
	 * Axis"; fix in v0.24.1, see vg_cup_teamBy): German needs the
	 * article and the case per team ("für die Alliierten", "von der
	 * Achse"), which a bare "Allies"/"Axis" noun cannot give. */
	if (how == VG_VETO_BY_SKIP)
	{
		vg_cup_announce(action == VG_VETO_PICK ? vg_Tr("^3Referee skip:^7 ^2%s^7 was picked %s.", map, vg_cup_teamFor(team))
		                : vg_Tr("^3Referee skip:^7 ^1%s^7 was banned %s.", map, vg_cup_teamFor(team)));
	}
	else if (how == VG_VETO_BY_TIMEOUT)
	{
		vg_cup_announce(action == VG_VETO_PICK ? vg_Tr("^3Time is up:^7 ^2%s^7 was picked %s.", map, vg_cup_teamFor(team))
		                : vg_Tr("^3Time is up:^7 ^1%s^7 was banned %s.", map, vg_cup_teamFor(team)));
	}
	else
	{
		vg_cup_announce(action == VG_VETO_PICK ? vg_Tr("^2%s^7 was picked %s.", map, vg_cup_teamBy(team))
		                : vg_Tr("^1%s^7 was banned %s.", map, vg_cup_teamBy(team)));
	}
	G_LogPrintf("VG_Veto: %s team=%d map=%s auto=%d\n", action == VG_VETO_PICK ? "pick" : "ban", team, map, how);
	if (vg_Veto_Done(&s_cup.veto))
	{
		vg_cup_vetoFinish();
		return;
	}
	vg_cup_vetoSave();
	vg_cup_vetoPrompt();
}

/**
 * Start a veto. format NULL = vg_veto_format. Messages go to everybody
 * (a started veto) or to ent / the console (why it cannot start).
 */
static void vg_cup_vetoStart(gentity_t *ent, const char *format)
{
	char       pool[MAX_STRING_CHARS], kept[MAX_STRING_CHARS];
	const char *p;
	const char *first;
	int        team, err;

	if (g_gamestate.integer != GS_WARMUP)
	{
		vg_cup_reply(ent, vg_Tr("^3A map veto is only possible in warmup."));
		return;
	}
	/* Campaign and map-vote game types choose the next map themselves. */
	if (g_gametype.integer != GT_WOLF && g_gametype.integer != GT_WOLF_STOPWATCH)
	{
		vg_cup_reply(ent, vg_Tr("^3A map veto needs game type objective (2) or stopwatch (3)."));
		return;
	}
	if (s_cup.vetoActive || s_cup.mapAt)
	{
		vg_cup_reply(ent, vg_Tr("^3A map veto is already running."));
		return;
	}
	if (s_cup.phase != VG_KNIFE_OFF || s_cup.restartQueued)
	{
		vg_cup_reply(ent, vg_Tr("^3Not during the knife round."));
		return;
	}
	if (!format || !format[0])
	{
		format = vg_veto_format.string;
	}

	/* Leave out the maps this server does not have: a veto that picks a
	 * missing map would end in "Can't find map" and a stuck server. */
	trap_Cvar_VariableStringBuffer("vg_veto_pool", pool, sizeof(pool));
	kept[0] = '\0';
	for (p = pool; *p; )
	{
		char name[VG_VETO_MAP_LEN + 1];
		int  len = 0;

		while (*p == ' ' || *p == ',' || *p == '\t')
		{
			p++;
		}
		while (*p && *p != ' ' && *p != ',' && *p != '\t')
		{
			if (len < (int)sizeof(name) - 1)
			{
				name[len++] = *p;
			}
			p++;
		}
		name[len] = '\0';
		if (!len)
		{
			continue;
		}
		if (len >= VG_VETO_MAP_LEN || trap_FS_FOpenFile(va("maps/%s.bsp", name), NULL, FS_READ) <= 0)
		{
			vg_cup_printAll(vg_Tr("^3Map veto:^7 %s is not on this server and was left out.", name));
			continue;
		}
		Q_strcat(kept, sizeof(kept), va("%s ", name));
	}

	first = vg_veto_first.string;
	if (!Q_stricmp(first, "axis"))
	{
		team = TEAM_AXIS;
	}
	else if (!Q_stricmp(first, "allies"))
	{
		team = TEAM_ALLIES;
	}
	else
	{
		team = (rand() & 1) ? TEAM_AXIS : TEAM_ALLIES;
	}

	err = vg_Veto_Init(&s_cup.veto, kept, format, team);
	if (err == VG_VETO_ERR_FORMAT)
	{
		vg_cup_reply(ent, vg_Tr("^3Map veto:^7 unknown format '%s' (bo1, bo3, bo5 or a sequence of b and p).", format));
		return;
	}
	if (err == VG_VETO_ERR_FEW)
	{
		vg_cup_reply(ent, vg_Tr("^3Map veto:^7 the pool has too few maps for %s.", format));
		return;
	}
	if (err != VG_VETO_OK)
	{
		vg_cup_reply(ent, vg_Tr("^3Map veto:^7 vg_veto_pool needs at least two maps of this server (at most %d).", VG_VETO_MAX_MAPS));
		return;
	}

	Q_strncpyz(s_cup.format, format, sizeof(s_cup.format));
	s_cup.vetoActive                = qtrue;
	s_cup.request[TEAM_AXIS]        = 0;
	s_cup.request[TEAM_ALLIES]      = 0;
	/* "first turn: <team>" (fix in v0.24.1): label style, so the bare
	 * team noun fits both teams in every language ("Allies begins"
	 * was wrong English). */
	vg_cup_announce(vg_Tr("^3MAP VETO^7 (%s, %d maps): first turn: %s.", format, s_cup.veto.numMaps, vg_cup_teamName(team)));
	G_LogPrintf("VG_Veto: start format=%s first=%d pool=%s\n", format, team, kept);
	vg_cup_vetoSave();
	vg_cup_vetoPrompt();
}

/** Cancel a running veto (the series stays). */
static void vg_cup_vetoStop(void)
{
	s_cup.vetoActive = qfalse;
	s_cup.stepEnd    = 0;
	s_cup.mapAt      = 0;
	Com_Memset(&s_cup.veto, 0, sizeof(s_cup.veto));
	s_cup.request[TEAM_AXIS] = s_cup.request[TEAM_ALLIES] = 0;
	vg_cup_vetoSave();
	G_LogPrintf("VG_Veto: stopped\n");
}

/** End a veto series: nextmap gets back what it had before. */
static void vg_cup_seriesClear(void)
{
	if (vg_cup_cvar("vg_veto_series")[0])
	{
		trap_Cvar_Set("nextmap", vg_cup_cvar("vg_veto_savednext"));
	}
	trap_Cvar_Set("vg_veto_series", "");
	trap_Cvar_Set("vg_veto_seriespos", "");
	trap_Cvar_Set("vg_veto_savednext", "");
}

/** Status of veto and series into ent's console. */
static void vg_cup_vetoStatus(gentity_t *ent)
{
	char series[MAX_STRING_CHARS];
	int  i;

	if (s_cup.vetoActive)
	{
		int team = vg_Veto_Team(&s_cup.veto);

		/* "<team> to <action>" (fix in v0.24.1): v0.24.0 printed
		 * "Allies's turn to ban" (wrong possessive for a plural
		 * noun). This form needs no possessive at all and German
		 * keeps its label form "am Zug: Alliierte (bannen)". */
		vg_cup_reply(ent, vg_Tr("^3Map veto^7 (%s): %s to %s.", s_cup.format, vg_cup_teamName(team),
		                        vg_Veto_Action(&s_cup.veto) == VG_VETO_PICK ? vg_TrStr(VG_N_("pick")) : vg_TrStr(VG_N_("ban"))));
		for (i = 0; i < s_cup.veto.numMaps; i++)
		{
			switch (s_cup.veto.status[i])
			{
			case VG_VETO_BANNED:
				/* "by the <team>" as one segment (v0.24.1, vg_cup_teamBy) */
				vg_cup_reply(ent, vg_Tr("  ^1%-20s^7 banned %s", s_cup.veto.maps[i], vg_cup_teamBy(s_cup.veto.by[i])));
				break;
			case VG_VETO_PICKED:
				vg_cup_reply(ent, vg_Tr("  ^2%-20s^7 picked %s", s_cup.veto.maps[i], vg_cup_teamBy(s_cup.veto.by[i])));
				break;
			default:
				vg_cup_reply(ent, va("  %s", s_cup.veto.maps[i]));
				break;
			}
		}
	}
	else
	{
		const char *pool = vg_cup_cvar("vg_veto_pool");

		vg_cup_reply(ent, vg_Tr("^7No map veto is running. Pool: %s, format: %s.", pool[0] ? pool : "-", vg_veto_format.string));
	}
	Q_strncpyz(series, vg_cup_cvar("vg_veto_series"), sizeof(series));
	if (series[0])
	{
		vg_cup_reply(ent, vg_Tr("^7Veto series: %s (map %d of %d).", series, Q_atoi(vg_cup_cvar("vg_veto_seriespos")) + 1,
		                        vg_Veto_SeriesCount(series)));
	}
}

/** Act on a map typed by a player or referee. */
static void vg_cup_vetoActText(gentity_t *ent, int team, const char *verb, const char *text)
{
	int idx, action;

	if (!s_cup.vetoActive)
	{
		vg_cup_reply(ent, vg_Tr("^3No map veto is running."));
		return;
	}
	action = vg_Veto_Action(&s_cup.veto);
	if (verb && !Q_stricmp(verb, "ban") && action != VG_VETO_BAN)
	{
		vg_cup_reply(ent, vg_Tr("^3This step is a pick, not a ban."));
		return;
	}
	if (verb && !Q_stricmp(verb, "pick") && action != VG_VETO_PICK)
	{
		vg_cup_reply(ent, vg_Tr("^3This step is a ban, not a pick."));
		return;
	}
	if (team != vg_Veto_Team(&s_cup.veto))
	{
		vg_cup_reply(ent, vg_Tr("^3It is not your team's turn."));
		return;
	}
	idx = vg_Veto_Find(&s_cup.veto, text);
	if (idx == VG_VETO_ERR_AMBIG)
	{
		vg_cup_reply(ent, vg_Tr("^3'%s' matches several maps - type more of the name.", text));
		return;
	}
	if (idx < 0)
	{
		vg_cup_reply(ent, vg_Tr("^3No map of the pool matches '%s'.", text));
		vg_cup_vetoStatus(ent);
		return;
	}
	if (s_cup.veto.status[idx] != VG_VETO_FREE)
	{
		vg_cup_reply(ent, vg_Tr("^3%s is already banned or picked.", s_cup.veto.maps[idx]));
		return;
	}
	vg_cup_vetoAct(team, idx, VG_VETO_BY_TEAM);
}

/** One frame of veto + series. */
static void vg_cup_vetoFrame(void)
{
	char series[MAX_STRING_CHARS];

	if (s_cup.vetoActive && s_cup.stepEnd && level.time >= s_cup.stepEnd)
	{
		vg_cup_vetoAct(vg_Veto_Team(&s_cup.veto), vg_Veto_AutoIndex(&s_cup.veto, rand()), VG_VETO_BY_TIMEOUT);
	}
	if (s_cup.mapAt && level.time >= s_cup.mapAt)
	{
		s_cup.mapAt = 0;
		G_LogPrintf("VG_Veto: map %s\n", s_cup.mapTo);
		trap_SendConsoleCommand(EXEC_APPEND, va("map %s\n", s_cup.mapTo));
	}

	/* Series: keep nextmap on the next map of the series. ExitLevel runs
	 * "vstr nextmap" after EVERY stopwatch round; after the first round
	 * (g_currentRound already toggled to 1 by then) the same map must
	 * restart for round two. */
	Q_strncpyz(series, vg_cup_cvar("vg_veto_series"), sizeof(series));
	if (series[0] && !s_cup.mapAt)
	{
		char     cur[MAX_QPATH], next[VG_VETO_MAP_LEN], want[MAX_STRING_CHARS];
		int      idx, count = vg_Veto_SeriesCount(series);
		qboolean secondRound;

		trap_Cvar_VariableStringBuffer("mapname", cur, sizeof(cur));
		idx = vg_Veto_SeriesFind(series, cur);
		if (idx < 0)
		{
			/* The veto just finished on another map and the change is
			 * pending, or somebody is mid-change: nothing to manage. */
			return;
		}
		secondRound = (g_gametype.integer == GT_WOLF_STOPWATCH && trap_Cvar_VariableIntegerValue("g_currentRound") == 1) ? qtrue : qfalse;

		/* Match over (intermission of its last round): the series moves
		 * on, or ends after its last map. */
		if (g_gamestate.integer == GS_INTERMISSION && !secondRound && !s_cup.matchEndSeen && idx == count - 1)
		{
			vg_cup_printAll(vg_Tr("^3Veto series finished.^7 The server returns to its normal map rotation."));
			G_LogPrintf("VG_Veto: series finished\n");
			vg_cup_seriesClear();
			return;
		}

		if (secondRound)
		{
			Q_strncpyz(want, "map_restart 0", sizeof(want));
		}
		else if (idx + 1 < count && vg_Veto_SeriesMap(series, idx + 1, next, sizeof(next)))
		{
			Com_sprintf(want, sizeof(want), "map %s", next);
		}
		else
		{
			Q_strncpyz(want, vg_cup_cvar("vg_veto_savednext"), sizeof(want));
		}
		if (strcmp(want, vg_cup_cvar("nextmap")))
		{
			trap_Cvar_Set("nextmap", want);
		}
	}
}

/* ------------------------------------------------------------------ */
/* Configstring for the HUD                                           */
/* ------------------------------------------------------------------ */

/*
 * CS_VG_CUP, an info string (src/cgame/cg_vg_cup.c reads it):
 *   k   "<phase> <winner> <endTime> <axis standing> <allies standing>"
 *       knife round (phase VG_KNIFE_*, endTime = server time of FIGHT
 *       in PREFIGHT, of the time limit / choice deadline otherwise)
 *   v   the running or just finished veto, vg_Veto_Pack form
 *   vt  server time the current veto step runs out (0 = no limit)
 *   vf  the veto's format word
 *   vm  "<server time> <map>" of the pending map change
 *   vs  "<index>|<series>" of a running veto series
 * Empty keys are left out; an empty string = nothing to show.
 */
static void vg_cup_updateCS(void)
{
	char cs[sizeof(s_cup.cs)], buf[VG_VETO_PACK_MAX], series[MAX_STRING_CHARS];

	cs[0] = '\0';
	if (s_cup.phase != VG_KNIFE_OFF)
	{
		Q_strcat(cs, sizeof(cs), va("\\k\\%d %d %d %d %d", s_cup.phase, s_cup.winner,
		                            s_cup.phase == VG_KNIFE_PREFIGHT ? s_cup.fightTime : s_cup.endTime,
		                            s_cup.alive[TEAM_AXIS], s_cup.alive[TEAM_ALLIES]));
	}
	if ((s_cup.vetoActive || s_cup.mapAt) && vg_Veto_Pack(&s_cup.veto, buf, sizeof(buf)) && buf[0])
	{
		Q_strcat(cs, sizeof(cs), va("\\v\\%s\\vt\\%d\\vf\\%s", buf, s_cup.vetoActive ? s_cup.stepEnd : 0, s_cup.format));
		if (s_cup.mapAt)
		{
			Q_strcat(cs, sizeof(cs), va("\\vm\\%d %s", s_cup.mapAt, s_cup.mapTo));
		}
	}
	Q_strncpyz(series, vg_cup_cvar("vg_veto_series"), sizeof(series));
	if (series[0])
	{
		char cur[MAX_QPATH];
		int  idx;

		trap_Cvar_VariableStringBuffer("mapname", cur, sizeof(cur));
		idx = vg_Veto_SeriesFind(series, cur);
		if (idx >= 0)
		{
			Q_strcat(cs, sizeof(cs), va("\\vs\\%d|%s", idx, series));
		}
	}
	if (strcmp(cs, s_cup.cs))
	{
		Q_strncpyz(s_cup.cs, cs, sizeof(s_cup.cs));
		trap_SetConfigstring(CS_VG_CUP, cs);
	}
}

/* ------------------------------------------------------------------ */
/* Init / frame / hooks                                               */
/* ------------------------------------------------------------------ */

void vg_Cup_Init(int levelTime, int restart)
{
	char state[MAX_STRING_CHARS];

	/* The game module stays loaded through a map_restart: the statics
	 * would keep the last map's round. Rebuild from the cvars. */
	Com_Memset(&s_cup, 0, sizeof(s_cup));
	trap_SetConfigstring(CS_VG_CUP, "");

	if (!restart)
	{
		char series[MAX_STRING_CHARS], cur[MAX_QPATH];
		int  idx;

		/* A new map: a new match, a new knife round. A veto that was
		 * still running on the old map is void (the teams may change). */
		trap_Cvar_Set("vg_kniferound_state", "");
		trap_Cvar_Set("vg_veto_progress", "");
		trap_Cvar_Set("vg_veto_progressfmt", "");

		/* Veto series: on its next map, or was the map changed by hand? */
		Q_strncpyz(series, vg_cup_cvar("vg_veto_series"), sizeof(series));
		if (series[0])
		{
			trap_Cvar_VariableStringBuffer("mapname", cur, sizeof(cur));
			idx = vg_Veto_SeriesFind(series, cur);
			if (idx < 0)
			{
				G_Printf("VG_Veto: series ended, %s is not one of its maps (%s)\n", cur, series);
				G_LogPrintf("VG_Veto: series ended (map changed by hand)\n");
				vg_cup_seriesClear();
			}
			else
			{
				trap_Cvar_Set("vg_veto_seriespos", va("%d", idx));
				G_LogPrintf("VG_Veto: series map %d of %d: %s\n", idx + 1, vg_Veto_SeriesCount(series), cur);
			}
		}
		return;
	}

	/* map_restart: continue what was running. Only in warmup: a restart
	 * into the match (countdown over) with a stale "round" would give
	 * the match knives only. */
	Q_strncpyz(state, vg_cup_cvar("vg_kniferound_state"), sizeof(state));
	/* the cvar itself, not g_gamestate: G_InitGame may have just set it
	 * and the vmCvar is only updated with the next G_UpdateCvars */
	if (trap_Cvar_VariableIntegerValue("gamestate") == GS_WARMUP)
	{
		if (!Q_stricmp(state, "round"))
		{
			s_cup.phase     = VG_KNIFE_PREFIGHT;
			s_cup.fightTime = levelTime + VG_KNIFE_PREFIGHT_MS;
			G_LogPrintf("VG_Knife: countdown\n");
		}
		else if (!Q_stricmpn(state, "choose ", 7))
		{
			/* A restart in the middle of the choice (rare: a referee
			 * command): the winners get a fresh timer. */
			s_cup.phase      = VG_KNIFE_CHOOSE;
			s_cup.winner     = Q_atoi(state + 7) == TEAM_ALLIES ? TEAM_ALLIES : TEAM_AXIS;
			s_cup.endTime    = levelTime + vg_cup_clamp(vg_kniferound_choosetime.integer, 5, 300) * 1000;
			s_cup.nextRemind = levelTime + 3000;
		}

		/* A veto that was running before the restart continues. */
		if (vg_Veto_Unpack(vg_cup_cvar("vg_veto_progress"), &s_cup.veto) && !vg_Veto_Done(&s_cup.veto))
		{
			s_cup.vetoActive = qtrue;
			Q_strncpyz(s_cup.format, vg_cup_cvar("vg_veto_progressfmt"), sizeof(s_cup.format));
			s_cup.stepEnd = vg_cup_vetoStepSecs() ? levelTime + vg_cup_vetoStepSecs() * 1000 + 5000 : 0;
		}
	}
	else if (!Q_stricmp(state, "round") || !Q_stricmpn(state, "choose ", 7))
	{
		trap_Cvar_Set("vg_kniferound_state", "");
	}
	if (!s_cup.vetoActive)
	{
		trap_Cvar_Set("vg_veto_progress", "");
		trap_Cvar_Set("vg_veto_progressfmt", "");
	}
}

void vg_Cup_Frame(void)
{
	if (s_cup.restartAt && level.time >= s_cup.restartAt)
	{
		s_cup.restartAt       = 0;
		s_cup.restartQueued   = qtrue;
		s_cup.restartQueuedAt = level.time;
		trap_SendConsoleCommand(EXEC_APPEND, va("map_restart 0 %i\n", GS_RESET));   /* GS_RESET: see vg_cup_knifeStart */
	}

	/* The match is over (intermission of its last round): the next
	 * match - also a replay of this map via map_restart - gets a new
	 * knife round. */
	if (g_gamestate.integer == GS_INTERMISSION && !s_cup.matchEndSeen
	    && !(g_gametype.integer == GT_WOLF_STOPWATCH && trap_Cvar_VariableIntegerValue("g_currentRound") == 1))
	{
		vg_cup_vetoFrame();   /* the series looks at the match end first */
		s_cup.matchEndSeen = qtrue;
		if (vg_cup_cvar("vg_kniferound_state")[0])
		{
			trap_Cvar_Set("vg_kniferound_state", "");
		}
	}
	else
	{
		vg_cup_vetoFrame();
	}

	/* Safety net: a map_restart the engine refused (it never reaches
	 * vg_Cup_Init, which clears the flag) must not hold warmup forever. */
	if (s_cup.restartQueued && level.time - s_cup.restartQueuedAt > 5000)
	{
		G_Printf("VG_Knife: map_restart did not happen, warmup continues\n");
		s_cup.restartQueued = qfalse;
	}

	if (!s_cup.restartQueued)
	{
		/* A running knife round ends when the game leaves warmup (ref
		 * "allready" + countdown can not happen - warmup is held - but
		 * a "map" or "ref reset" can). */
		if (s_cup.phase != VG_KNIFE_OFF && g_gamestate.integer != GS_WARMUP)
		{
			s_cup.phase = VG_KNIFE_OFF;
		}
		vg_cup_knifeFrame();
	}
	vg_cup_updateCS();
}

qboolean vg_Cup_WarmupHold(void)
{
	return (s_cup.restartQueued || s_cup.restartAt || s_cup.phase != VG_KNIFE_OFF
	        || s_cup.vetoActive || s_cup.mapAt) ? qtrue : qfalse;
}

qboolean vg_Cup_StartKnifeInstead(void)
{
	if (!vg_kniferound.integer || !g_doWarmup.integer || vg_cup_cvar("vg_kniferound_state")[0])
	{
		return qfalse;
	}
	if (!vg_cup_knifeAllowed(NULL))
	{
		return qfalse;
	}
	vg_cup_knifeStart();
	return qtrue;
}

qboolean vg_Cup_ReadyBlocked(gentity_t *ent)
{
	if (s_cup.phase != VG_KNIFE_OFF || s_cup.restartQueued || s_cup.restartAt)
	{
		CP(va("cpm \"%s\n\"", vg_Tr("^3The knife round is running:^7 /ready comes after the side choice.")));
		return qtrue;
	}
	if (s_cup.vetoActive || s_cup.mapAt)
	{
		CP(va("cpm \"%s\n\"", vg_Tr("^3A map veto is running:^7 /ready comes after it.")));
		return qtrue;
	}
	return qfalse;
}

/* ------------------------------------------------------------------ */
/* Commands                                                           */
/* ------------------------------------------------------------------ */

void vg_Cup_SideCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	char arg[MAX_TOKEN_CHARS];
	int  side;

	(void)dwCommand;
	(void)value;
	if (s_cup.phase != VG_KNIFE_CHOOSE)
	{
		CP(va("print \"%s\n\"", vg_Tr("^3No side choice is open right now.")));
		return;
	}
	if (ent->client->sess.sessionTeam != s_cup.winner)
	{
		CP(va("print \"%s\n\"", vg_Tr("^3Only the team that won the knife round chooses the side.")));
		return;
	}
	trap_Argv(1, arg, sizeof(arg));
	side = vg_Knife_ParseSide(arg);
	if (side == VG_SIDE_INVALID)
	{
		CP(va("print \"%s\n\"", vg_Tr("^7Usage: ^3/side stay|swap|axis|allies|attack|defence")));
		return;
	}
	if (side == VG_SIDE_ATTACK || side == VG_SIDE_DEFENCE)
	{
		if (!vg_cup_defender())
		{
			CP(va("print \"%s\n\"", vg_Tr("^3This map has no defending side:^7 choose stay, swap, axis or allies.")));
			return;
		}
	}
	G_LogPrintf("VG_Knife: /side %s by %d\n", vg_Knife_SideName(side), (int)(ent - g_entities));
	vg_cup_knifeApply(side, qfalse);
}

void vg_Cup_VetoCmd(gentity_t *ent, unsigned int dwCommand, int value)
{
	char a1[MAX_TOKEN_CHARS], a2[MAX_TOKEN_CHARS];
	int  team = ent->client->sess.sessionTeam;

	(void)dwCommand;
	(void)value;
	trap_Argv(1, a1, sizeof(a1));
	trap_Argv(2, a2, sizeof(a2));

	if (!a1[0] || !Q_stricmp(a1, "status"))
	{
		vg_cup_vetoStatus(ent);
		return;
	}
	if (!Q_stricmp(a1, "start"))
	{
		int other;

		if (!vg_veto.integer)
		{
			CP(va("print \"%s\n\"", vg_Tr("^3The map veto is off on this server^7 (vg_veto 0; a referee can still start one).")));
			return;
		}
		if (team != TEAM_AXIS && team != TEAM_ALLIES)
		{
			CP(va("print \"%s\n\"", vg_Tr("^3Join a team to take part in the map veto.")));
			return;
		}
		if (s_cup.vetoActive || s_cup.mapAt)
		{
			CP(va("print \"%s\n\"", vg_Tr("^3A map veto is already running.")));
			return;
		}
		if (g_gamestate.integer != GS_WARMUP)
		{
			CP(va("print \"%s\n\"", vg_Tr("^3A map veto is only possible in warmup.")));
			return;
		}
		/* Both teams must agree: one team alone could otherwise start a
		 * veto the other one never wanted. */
		other = (team == TEAM_AXIS) ? TEAM_ALLIES : TEAM_AXIS;
		if (!s_cup.request[team])
		{
			s_cup.request[team] = 1;
			G_LogPrintf("VG_Veto: request team=%d\n", team);
		}
		if (!s_cup.request[other])
		{
			/* "requested by the <team>" (fix in v0.24.1): "Allies
			 * asks" was wrong English and German had "gewünscht
			 * von Alliierte"; the second team stays a label (the
			 * addressee before the colon), which fits both. */
			vg_cup_announce(vg_Tr("^3Map veto requested %s^7 (%s). ^3%s^7: type ^3/veto start^7 to agree.",
			                      vg_cup_teamBy(team), vg_veto_format.string, vg_cup_teamName(other)));
			return;
		}
		vg_cup_vetoStart(NULL, NULL);
		if (s_cup.vetoActive)
		{
			return;
		}
		/* could not start: tell the one who asked (the reason went to
		 * the console), and forget the requests */
		s_cup.request[TEAM_AXIS] = s_cup.request[TEAM_ALLIES] = 0;
		CP(va("print \"%s\n\"", vg_Tr("^3The map veto could not start^7 - see the server message above.")));
		return;
	}
	if (team != TEAM_AXIS && team != TEAM_ALLIES)
	{
		CP(va("print \"%s\n\"", vg_Tr("^3Join a team to take part in the map veto.")));
		return;
	}
	if (!Q_stricmp(a1, "ban") || !Q_stricmp(a1, "pick"))
	{
		vg_cup_vetoActText(ent, team, a1, a2);
		return;
	}
	vg_cup_vetoActText(ent, team, NULL, a1);
}

qboolean vg_Cup_RefCmd(gentity_t *ent, const char *cmd)
{
	char a2[MAX_TOKEN_CHARS], a3[MAX_TOKEN_CHARS];

	trap_Argv(2, a2, sizeof(a2));
	trap_Argv(3, a3, sizeof(a3));

	if (!Q_stricmp(cmd, "kniferound") || !Q_stricmp(cmd, "knife"))
	{
		const char *why = NULL;

		if (!Q_stricmp(a2, "start") || !Q_stricmp(a2, "restart"))
		{
			/* Force: whatever vg_kniferound and the ready state say. */
			if (!vg_cup_knifeAllowed(&why))
			{
				vg_cup_reply(ent, why);
				return qtrue;
			}
			G_LogPrintf("VG_Knife: referee start\n");
			vg_cup_knifeStart();
		}
		else if (!Q_stricmp(a2, "skip"))
		{
			/* No knife round for this match: the next ready-up starts it. */
			vg_cup_announce(vg_Tr("^3The referee skipped the knife round.^7 Ready up to start the match."));
			G_LogPrintf("VG_Knife: referee skip\n");
			vg_cup_knifeStop(qtrue);
		}
		else if (!Q_stricmp(a2, "cancel"))
		{
			vg_cup_announce(vg_Tr("^3The referee cancelled the knife round."));
			G_LogPrintf("VG_Knife: referee cancel\n");
			vg_cup_knifeStop(qfalse);
		}
		else if (!Q_stricmp(a2, "winner"))
		{
			int w = !Q_stricmp(a3, "axis") ? TEAM_AXIS : (!Q_stricmp(a3, "allies") ? TEAM_ALLIES : 0);

			if (!w || (s_cup.phase != VG_KNIFE_PREFIGHT && s_cup.phase != VG_KNIFE_FIGHT && s_cup.phase != VG_KNIFE_CHOOSE))
			{
				vg_cup_reply(ent, vg_Tr("^7Usage: ^3ref kniferound winner axis|allies^7 (while a knife round runs)"));
				return qtrue;
			}
			G_LogPrintf("VG_Knife: referee winner=%d\n", w);
			vg_cup_knifeWinner(w, qfalse);
		}
		else if (!Q_stricmp(a2, "side"))
		{
			int side = vg_Knife_ParseSide(a3);

			if (s_cup.phase != VG_KNIFE_CHOOSE || side == VG_SIDE_INVALID)
			{
				vg_cup_reply(ent, vg_Tr("^7Usage: ^3ref kniferound side stay|swap|axis|allies|attack|defence^7 (during the side choice)"));
				return qtrue;
			}
			G_LogPrintf("VG_Knife: referee side=%s\n", vg_Knife_SideName(side));
			vg_cup_knifeApply(side, qfalse);
		}
		else
		{
			vg_cup_reply(ent, vg_Tr("^7Knife round: vg_kniferound %d, state '%s'.", vg_kniferound.integer, vg_cup_cvar("vg_kniferound_state")));
			vg_cup_reply(ent, vg_Tr("^7Usage: ^3ref kniferound start|skip|cancel|winner <axis|allies>|side <choice>"));
		}
		return qtrue;
	}

	if (!Q_stricmp(cmd, "veto"))
	{
		if (!Q_stricmp(a2, "start"))
		{
			vg_cup_vetoStart(ent, a3[0] ? a3 : NULL);
		}
		else if (!Q_stricmp(a2, "stop") || !Q_stricmp(a2, "cancel"))
		{
			if (!s_cup.vetoActive && !s_cup.mapAt)
			{
				vg_cup_reply(ent, vg_Tr("^3No map veto is running."));
				return qtrue;
			}
			vg_cup_vetoStop();
			vg_cup_announce(vg_Tr("^3The referee cancelled the map veto."));
		}
		else if (!Q_stricmp(a2, "skip"))
		{
			if (!s_cup.vetoActive)
			{
				vg_cup_reply(ent, vg_Tr("^3No map veto is running."));
				return qtrue;
			}
			vg_cup_vetoAct(vg_Veto_Team(&s_cup.veto), vg_Veto_AutoIndex(&s_cup.veto, rand()), VG_VETO_BY_SKIP);
		}
		else if (!Q_stricmp(a2, "clear"))
		{
			if (s_cup.vetoActive || s_cup.mapAt)
			{
				vg_cup_vetoStop();
			}
			vg_cup_seriesClear();
			G_LogPrintf("VG_Veto: series cleared\n");
			vg_cup_announce(vg_Tr("^3The referee ended the map veto series.^7 nextmap is back to the normal rotation."));
		}
		else if (!Q_stricmp(a2, "ban") || !Q_stricmp(a2, "pick"))
		{
			/* The referee acts for the team whose turn it is. */
			vg_cup_vetoActText(ent, s_cup.vetoActive ? vg_Veto_Team(&s_cup.veto) : 0, a2, a3);
		}
		else if (a2[0] && Q_stricmp(a2, "status"))
		{
			vg_cup_vetoActText(ent, s_cup.vetoActive ? vg_Veto_Team(&s_cup.veto) : 0, NULL, a2);
		}
		else
		{
			vg_cup_vetoStatus(ent);
			vg_cup_reply(ent, vg_Tr("^7Usage: ^3ref veto start [format]|stop|skip|clear|status|<map>"));
		}
		return qtrue;
	}
	return qfalse;
}

void vg_Cup_RefHelp(gentity_t *ent)
{
	if (ent)
	{
		CP("print \"^5kniferound ^7start|skip|cancel|winner|side  ^5veto ^7start|stop|skip|clear|<map>\n\"");
	}
	else
	{
		G_Printf("kniferound start|skip|cancel|winner|side  veto start|stop|skip|clear|<map>\n");
	}
}
