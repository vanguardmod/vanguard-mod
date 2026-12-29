/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_ref_console.c — regression test for referee commands sent from the
 * SERVER CONSOLE (rcon "ref <vote> [arg]"), v0.25.0.
 *
 * Why: on stable v0.24.1 "rcon ref referee <name>" killed the server
 * (SIGSEGV in qagame, 2026-12-14). The console path is
 * Svcmd_Ref_f -> G_ref_cmd(NULL) -> Cmd_CallVote_f(NULL, 0, qtrue) ->
 * G_voteCmdCheck(NULL, ...) -> the vote handler with ent == NULL. Stock
 * ET: Legacy's G_Referee_v, G_Unreferee_v and G_Surrender_v read
 * ent->client unguarded; every other handler guards with "ent && ...".
 *
 * How: this file #includes the REAL src/game/g_vote.c (so the static
 * vote table aVoteInfo is visible) and replaces everything it links
 * against (engine traps, cvars, level, other game files) with small
 * stubs below. Then it
 *   1. sweeps EVERY vote of the table from the console (ent == NULL) with
 *      no argument, a name, a slot and "?", every vote_allow_* off and
 *      on, in warmup and in a running match, and runs the pass action
 *      like Cmd_CallVote_f does - a NULL dereference anywhere is caught
 *      by the SIGSEGV handler and named;
 *   2. pins the console results the fix promises (referee / unreferee by
 *      name work, bare forms print the "players" hint, surrender is
 *      refused with a message);
 *   3. pins that a PLAYER's referee / surrender votes behave exactly as
 *      in stock ET: Legacy (the fix must not open or close anything).
 *
 * Not covered here: "mode" (vg_Mode_Vote, g_vg_mode.c, stubbed below; it
 * is NULL-safe by design and has its own tests in tests/modes), and the
 * non-vote referee commands of g_referee.c (putallies, mute, warn, ...),
 * which were checked on the rig and guard ent themselves.
 */

#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>

#include "../../src/game/g_vote.c"

/* ------------------------------------------------------------------ */
/* Stubs: globals g_vote.c reads                                       */
/* ------------------------------------------------------------------ */

level_locals_t   level;
gentity_t        g_entities[MAX_GENTITIES];
static gclient_t s_clients[MAX_CLIENTS];
g_campaignInfo_t g_campaigns[MAX_CAMPAIGNS];
const char       *gameNames[GT_MAX_GAME_TYPE];

const voteType_t voteToggles[] = { { "vote_allow_map", 0 } };
int              numVotesAvailable = 1;

vmCvar_t g_antilag, g_balancedteams, g_friendlyFire, g_gamestate, g_gametype,
         g_mapVoteFlags, g_maxMapsVotedFor, g_minMapAge, g_timelimit,
         match_minplayers, match_mutespecs, match_warmupDamage, voteFlags;

vmCvar_t vote_allow_antilag, vote_allow_balancedteams, vote_allow_cointoss,
         vote_allow_config, vote_allow_friendlyfire, vote_allow_gametype,
         vote_allow_kick, vote_allow_map, vote_allow_maprestart,
         vote_allow_matchreset, vote_allow_mutespecs, vote_allow_muting,
         vote_allow_nextcampaign, vote_allow_nextmap, vote_allow_poll,
         vote_allow_referee, vote_allow_restartcampaign,
         vote_allow_shuffleteams, vote_allow_shuffleteams_norestart,
         vote_allow_surrender, vote_allow_swapteams, vote_allow_timelimit,
         vote_allow_warmupdamage;

/* every vote_allow_* cvar, so the sweep can switch them all at once */
static vmCvar_t *s_allowCvars[] =
{
	&vote_allow_antilag, &vote_allow_balancedteams, &vote_allow_cointoss,
	&vote_allow_config, &vote_allow_friendlyfire, &vote_allow_gametype,
	&vote_allow_kick, &vote_allow_map, &vote_allow_maprestart,
	&vote_allow_matchreset, &vote_allow_mutespecs, &vote_allow_muting,
	&vote_allow_nextcampaign, &vote_allow_nextmap, &vote_allow_poll,
	&vote_allow_referee, &vote_allow_restartcampaign,
	&vote_allow_shuffleteams, &vote_allow_shuffleteams_norestart,
	&vote_allow_surrender, &vote_allow_swapteams, &vote_allow_timelimit,
	&vote_allow_warmupdamage
};

/* ------------------------------------------------------------------ */
/* Stubs: the command line (trap_Argc / trap_Argv)                     */
/* ------------------------------------------------------------------ */

static const char *s_argv[4];
static int        s_argc;

/* "ref <a1> [a2]" as G_ref_cmd sees it from the console */
static void set_args(const char *a1, const char *a2)
{
	s_argv[0] = "ref";
	s_argv[1] = a1;
	s_argv[2] = a2 ? a2 : "";
	s_argc    = a2 ? 3 : 2;
}

int trap_Argc(void)
{
	return s_argc;
}

void trap_Argv(int n, char *buffer, int bufferLength)
{
	const char *s = (n >= 0 && n < s_argc) ? s_argv[n] : "";

	strncpy(buffer, s, bufferLength - 1);
	buffer[bufferLength - 1] = '\0';
}

/* ------------------------------------------------------------------ */
/* Stubs: output (recorded so the tests can look at it)                */
/* ------------------------------------------------------------------ */

static char      s_lastRefPrint[1024];
static gentity_t *s_lastRefPrintEnt;
static int       s_refPrints;
static int       s_userinfoChanged = -1;

void G_refPrintf(gentity_t *ent, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsprintf(s_lastRefPrint, fmt, ap);   /* our messages are short */
	va_end(ap);
	s_lastRefPrintEnt = ent;
	s_refPrints++;
}

void QDECL G_Printf(const char *fmt, ...)
{
	(void)fmt;
}

void trap_SendServerCommand(int clientNum, const char *text)
{
	(void)clientNum;
	(void)text;
}

void ClientUserinfoChanged(int clientNum)
{
	s_userinfoChanged = clientNum;
}

/* ------------------------------------------------------------------ */
/* Stubs: q_shared helpers (libc versions are good enough here)        */
/* ------------------------------------------------------------------ */

int QDECL Com_sprintf(char *dest, unsigned int size, const char *fmt, ...)
{
	va_list ap;
	char    big[8192];
	int     len;

	va_start(ap, fmt);
	len = vsprintf(big, fmt, ap);
	va_end(ap);
	strncpy(dest, big, size - 1);
	dest[size - 1] = '\0';
	return len;
}

char *QDECL va(const char *format, ...)
{
	static char buf[4][4096];
	static int  idx;
	va_list     ap;

	idx = (idx + 1) & 3;
	va_start(ap, format);
	vsprintf(buf[idx], format, ap);
	va_end(ap);
	return buf[idx];
}

int Q_stricmp(const char *s1, const char *s2)
{
	if (!s1 || !s2)
	{
		return s1 == s2 ? 0 : (s1 ? 1 : -1);
	}
	while (*s1 && tolower((unsigned char)*s1) == tolower((unsigned char)*s2))
	{
		s1++;
		s2++;
	}
	return tolower((unsigned char)*s1) - tolower((unsigned char)*s2);
}

void Q_strncpyz(char *dest, const char *src, size_t destsize)
{
	strncpy(dest, src, destsize - 1);
	dest[destsize - 1] = '\0';
}

void Q_strcat(char *dest, size_t size, const char *src)
{
	size_t l = strlen(dest);

	if (l + 1 < size)
	{
		Q_strncpyz(dest + l, src, size - l);
	}
}

char *Info_ValueForKey(const char *s, const char *key)
{
	(void)s;
	(void)key;
	return "";
}

void Info_SetValueForKey(char *s, const char *key, const char *value)
{
	(void)s;
	(void)key;
	(void)value;
}

char *ConcatArgs(int start)
{
	(void)start;
	return "";
}

/* ------------------------------------------------------------------ */
/* Stubs: engine traps and other game files                            */
/* ------------------------------------------------------------------ */

void trap_Cvar_Set(const char *varName, const char *value)
{
	(void)varName;
	(void)value;
}

int trap_Cvar_VariableIntegerValue(const char *varName)
{
	(void)varName;
	return 0;
}

void trap_Cvar_VariableStringBuffer(const char *varName, char *buffer, int bufsize)
{
	(void)varName;
	if (bufsize > 0)
	{
		buffer[0] = '\0';
	}
}

void trap_GetConfigstring(int num, char *buffer, int bufferSize)
{
	(void)num;
	if (bufferSize > 0)
	{
		buffer[0] = '\0';
	}
}

void trap_GetServerinfo(char *buffer, int bufferSize)
{
	if (bufferSize > 0)
	{
		buffer[0] = '\0';
	}
}

void trap_SendConsoleCommand(int exec_when, const char *text)
{
	(void)exec_when;
	(void)text;
}

void trap_SetConfigstring(int num, const char *string)
{
	(void)num;
	(void)string;
}

/* slot number or exact name of a connected client, like the real one */
int G_ClientNumberFromString(gentity_t *to, char *s)
{
	int i;

	(void)to;
	if (s[0] >= '0' && s[0] <= '9')
	{
		i = atoi(s);
		return (i < MAX_CLIENTS && s_clients[i].pers.connected == CON_CONNECTED) ? i : -1;
	}
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (s_clients[i].pers.connected == CON_CONNECTED && !Q_stricmp(s_clients[i].pers.netname, s))
		{
			return i;
		}
	}
	return -1;
}

void G_LogExit(const char *string)
{
	(void)string;
}

void G_PrintConfigs(gentity_t *ent)
{
	(void)ent;
}

qboolean G_configSet(const char *configname)
{
	(void)configname;
	return qtrue;
}

qboolean G_isValidConfig(gentity_t *ent, const char *configname)
{
	(void)ent;
	(void)configname;
	return qfalse;
}

void G_printFull(const char *str, gentity_t *ent)
{
	(void)str;
	(void)ent;
}

void G_refAllReady_cmd(gentity_t *ent)
{
	(void)ent;
}

void Svcmd_ResetMatch_f(qboolean fDoReset, qboolean fDoRestart)
{
	(void)fDoReset;
	(void)fDoRestart;
}

void Svcmd_ShuffleTeamsXP_f(qboolean restart)
{
	(void)restart;
}

void Svcmd_SwapTeams_f(void)
{
}

/* g_vg_mode.c is not part of this test (see the header comment) */
int vg_Mode_MapVoteOn(void)
{
	return g_gametype.integer == GT_WOLF_MAPVOTE;   /* no game mode here */
}

int vg_Mode_Vote(struct gentity_s *ent, unsigned int dwVoteIndex, char *arg, char *arg2, int fRefereeCmd)
{
	(void)ent;
	(void)dwVoteIndex;
	(void)arg;
	(void)arg2;
	(void)fRefereeCmd;
	return G_INVALID;
}
/* House rules (g_vg_house.c), called from the vote functions. */
qboolean vg_House_TimelimitOk(gentity_t *ent, const char *minutes)
{
	(void)ent;
	(void)minutes;
	return qtrue;
}
void vg_House_VotedMute(int slot)
{
	(void)slot;
}
int vg_House_CustomVote(gentity_t *ent, char *arg, char *arg2)
{
	(void)ent;
	(void)arg;
	(void)arg2;
	return G_INVALID;
}

/* Switched-off maps (g_vg_maps.c) and the texts for the players. */
static const char *s_blockedMap = "";
qboolean vg_Maps_Blocked(const char *name)
{
	return !Q_stricmp(name, s_blockedMap) ? qtrue : qfalse;
}
const char *vg_Tr(const char *fmt, ...)
{
	return fmt;
}

/* ------------------------------------------------------------------ */
/* Test helpers                                                        */
/* ------------------------------------------------------------------ */

static int s_pass, s_fail;

static void check(int ok, const char *what)
{
	if (ok)
	{
		s_pass++;
	}
	else
	{
		s_fail++;
		printf("FAIL %s\n", what);
	}
}

/* the vote being run, named by the SIGSEGV handler */
static const char *volatile s_current = "(none)";

static void on_segv(int sig)
{
	const char *a = "CRASH (NULL dereference?) in: ";

	(void)sig;
	/* write(2) only: this runs inside a signal handler */
	if (write(2, a, strlen(a)) < 0 || write(2, s_current, strlen(s_current)) < 0 || write(2, "\n", 1) < 0)
	{
		_exit(2);
	}
	_exit(2);
}

/* the rig of the bug report: one connected player "Runner" in slot 0 on
 * Axis, nobody is a referee, stock defaults (vote_allow_referee 0) */
static void reset_world(void)
{
	int i;

	memset(&level, 0, sizeof(level));
	memset(g_entities, 0, sizeof(g_entities));
	memset(s_clients, 0, sizeof(s_clients));
	level.clients    = s_clients;
	level.maxclients = MAX_CLIENTS;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		g_entities[i].client = &s_clients[i];
		g_entities[i].s.number = i;
	}
	s_clients[0].pers.connected    = CON_CONNECTED;
	s_clients[0].sess.sessionTeam  = TEAM_AXIS;
	Q_strncpyz(s_clients[0].pers.netname, "Runner", sizeof(s_clients[0].pers.netname));
	s_clients[1].pers.connected    = CON_CONNECTED;
	s_clients[1].sess.sessionTeam  = TEAM_ALLIES;
	Q_strncpyz(s_clients[1].pers.netname, "Other", sizeof(s_clients[1].pers.netname));
	level.numPlayingClients = 1;
	level.numConnectedClients = 2;
	level.sortedClients[0] = 0;
	level.sortedClients[1] = 1;
	for (i = 0; i < (int)(sizeof(s_allowCvars) / sizeof(s_allowCvars[0])); i++)
	{
		s_allowCvars[i]->integer = 0;
	}
	g_gamestate.integer = GS_WARMUP;
	g_gametype.integer  = GT_WOLF;
	s_lastRefPrint[0]   = '\0';
	s_lastRefPrintEnt   = NULL;
	s_refPrints         = 0;
	s_userinfoChanged   = -1;
}

/* one "ref <a1> [a2]" by <ent> (NULL = console), the way G_ref_cmd and
 * Cmd_CallVote_f run it: request, and on G_OK the pass action */
static int run_ref(gentity_t *ent, const char *a1, const char *a2, char *arg2out)
{
	char arg[VOTE_MAXSTRING], arg2[VOTE_MAXSTRING];
	int  r;

	set_args(a1, a2);
	Q_strncpyz(arg, a1, sizeof(arg));
	Q_strncpyz(arg2, a2 ? a2 : "", sizeof(arg2));
	r = G_voteCmdCheck(ent, arg, arg2, qtrue);
	if (arg2out)
	{
		Q_strncpyz(arg2out, arg2, VOTE_MAXSTRING);
	}
	if (r == G_OK && level.voteInfo.vote_fn)
	{
		level.voteInfo.vote_fn(NULL, 0, NULL, NULL, qfalse);
	}
	return r;
}

/* ------------------------------------------------------------------ */
/* 1. every vote from the console, every shape                         */
/* ------------------------------------------------------------------ */

static void test_console_sweep(void)
{
	static const char *args[] = { NULL, "Runner", "0", "?", "1" };
	unsigned int      i, a;
	int               allow, gs, runs = 0, votes = 0;
	char              what[128];

	for (i = 0; i < sizeof(aVoteInfo) / sizeof(aVoteInfo[0]); i++)
	{
		/* the table ends with an empty { 0, NULL, ... } entry */
		if (!aVoteInfo[i].pszVoteName)
		{
			continue;
		}
		votes++;
		for (a = 0; a < sizeof(args) / sizeof(args[0]); a++)
		{
			for (allow = 0; allow < 2; allow++)
			{
				for (gs = 0; gs < 2; gs++)
				{
					int k;

					reset_world();
					for (k = 0; k < (int)(sizeof(s_allowCvars) / sizeof(s_allowCvars[0])); k++)
					{
						s_allowCvars[k]->integer = allow;
					}
					g_gamestate.integer = gs ? GS_PLAYING : GS_WARMUP;
					sprintf(what, "rcon ref %s %s (vote_allow %d, %s)", aVoteInfo[i].pszVoteName,
					        args[a] ? args[a] : "", allow, gs ? "playing" : "warmup");
					s_current = what;
					(void)run_ref(NULL, aVoteInfo[i].pszVoteName, args[a], NULL);
					runs++;
				}
			}
		}
	}
	s_current = "(none)";
	/* reaching this line is the test: no handler dereferenced ent */
	check(votes > 25 && runs == votes * 5 * 2 * 2, "console sweep ran every vote");
	printf("console sweep: %d votes, %d console calls, no crash\n", votes, runs);
}

/* ------------------------------------------------------------------ */
/* 2. the console results the fix promises                             */
/* ------------------------------------------------------------------ */

static void test_console_referee(void)
{
	char arg2[VOTE_MAXSTRING];
	int  r;

	/* the bug report: vote_allow_referee 0, one playing client */
	reset_world();
	r = run_ref(NULL, "referee", "Runner", arg2);
	check(r == G_OK, "rcon ref referee Runner: accepted");
	check(!strcmp(level.voteInfo.vote_value, "0"), "rcon ref referee Runner: slot 0 chosen");
	check(!strcmp(arg2, "Runner"), "rcon ref referee Runner: vote text names the player");
	check(s_clients[0].sess.referee == RL_REFEREE, "rcon ref referee Runner: Runner IS referee");
	check(s_userinfoChanged == 0, "rcon ref referee Runner: userinfo refreshed");

	/* by slot number too */
	reset_world();
	check(run_ref(NULL, "referee", "1", NULL) == G_OK && s_clients[1].sess.referee == RL_REFEREE,
	      "rcon ref referee 1: slot 1 is referee");

	/* bare "ref referee": the players hint on the console, nothing done */
	reset_world();
	r = run_ref(NULL, "referee", NULL, NULL);
	check(r == G_INVALID, "rcon ref referee (no arg): refused");
	check(s_lastRefPrintEnt == NULL && strstr(s_lastRefPrint, "players") != NULL,
	      "rcon ref referee (no arg): players hint on the console");
	check(s_clients[0].sess.referee == RL_NONE && s_clients[1].sess.referee == RL_NONE,
	      "rcon ref referee (no arg): nobody became referee");

	/* unknown name: refused, no crash */
	reset_world();
	check(run_ref(NULL, "referee", "Nobody", NULL) == G_INVALID, "rcon ref referee Nobody: refused");

	/* already referee */
	reset_world();
	s_clients[0].sess.referee = RL_REFEREE;
	check(run_ref(NULL, "referee", "Runner", NULL) != G_OK, "rcon ref referee <a referee>: refused");
}

static void test_console_unreferee(void)
{
	int r;

	reset_world();
	s_clients[0].sess.referee = RL_REFEREE;
	r = run_ref(NULL, "unreferee", "Runner", NULL);
	check(r == G_OK, "rcon ref unreferee Runner: accepted");
	check(s_clients[0].sess.referee == RL_NONE, "rcon ref unreferee Runner: referee status removed");

	reset_world();
	s_clients[0].sess.referee = RL_REFEREE;
	r = run_ref(NULL, "unreferee", NULL, NULL);
	check(r == G_INVALID && strstr(s_lastRefPrint, "players") != NULL,
	      "rcon ref unreferee (no arg): players hint");
	check(s_clients[0].sess.referee == RL_REFEREE, "rcon ref unreferee (no arg): nothing changed");

	/* rcon referees keep their status, as before */
	reset_world();
	s_clients[0].sess.referee = RL_RCON;
	check(run_ref(NULL, "unreferee", "Runner", NULL) == G_INVALID && s_clients[0].sess.referee == RL_RCON,
	      "rcon ref unreferee <rcon referee>: refused");
}

static void test_console_surrender(void)
{
	reset_world();
	vote_allow_surrender.integer = 1;   /* the stock default */
	g_gamestate.integer          = GS_PLAYING;
	check(run_ref(NULL, "surrender", NULL, NULL) == G_INVALID, "rcon ref surrender (match running): refused");
	check(s_lastRefPrintEnt == NULL && strstr(s_lastRefPrint, "console") != NULL,
	      "rcon ref surrender: explained on the console");
}

/* ------------------------------------------------------------------ */
/* 3. players: stock behaviour unchanged                               */
/* ------------------------------------------------------------------ */

static void test_player_paths(void)
{
	gentity_t *runner = &g_entities[0];
	char      arg2[VOTE_MAXSTRING];
	int       i;

	/* non-referee player, referee votes disabled (stock default) */
	reset_world();
	check(run_ref(runner, "referee", "Other", NULL) == G_INVALID && s_lastRefPrintEnt == runner
	      && strstr(s_lastRefPrint, "disabled") != NULL, "player: referee vote disabled message");

	/* allowed, but fewer than three playing clients */
	reset_world();
	vote_allow_referee.integer = 1;
	check(run_ref(runner, "referee", "Other", NULL) == G_INVALID && strstr(s_lastRefPrint, "not enough") != NULL,
	      "player: not enough clients");

	/* allowed, enough clients, no argument = nominate oneself */
	reset_world();
	vote_allow_referee.integer = 1;
	level.numPlayingClients    = 3;
	check(run_ref(runner, "referee", NULL, NULL) == G_OK && !strcmp(level.voteInfo.vote_value, "0"),
	      "player: bare referee vote nominates the caller");

	/* a referee player: bare form = players hint, named form works even
	 * with referee votes disabled and one playing client */
	reset_world();
	s_clients[0].sess.referee = RL_REFEREE;
	check(run_ref(runner, "referee", NULL, NULL) == G_INVALID && strstr(s_lastRefPrint, "players") != NULL,
	      "referee player: bare form = players hint");
	reset_world();
	s_clients[0].sess.referee = RL_REFEREE;
	check(run_ref(runner, "referee", "Other", NULL) == G_OK && s_clients[1].sess.referee == RL_REFEREE,
	      "referee player: ref referee Other works");
	reset_world();
	s_clients[0].sess.referee = RL_REFEREE;
	s_clients[1].sess.referee = RL_REFEREE;
	check(run_ref(runner, "unreferee", "Other", NULL) == G_OK && s_clients[1].sess.referee == RL_NONE,
	      "referee player: ref unreferee Other works");

	/* a map an admin has switched off (vg_maps): not for players, but for
	 * referees and the console, and every other map as before */
	s_blockedMap = "off_map";
	for (i = 0; i < 4; i++)
	{
		char arg[VOTE_MAXSTRING];

		reset_world();
		vote_allow_map.integer    = 1;
		s_clients[0].sess.referee = i == 2 ? RL_REFEREE : RL_NONE;
		Q_strncpyz(arg, "map", sizeof(arg));
		Q_strncpyz(arg2, i == 1 ? "radar" : "off_map", sizeof(arg2));
		set_args("map", arg2);
		check(G_voteCmdCheck(i == 3 ? NULL : runner, arg, arg2, i >= 2) == (i ? G_OK : G_INVALID), "callvote map: switched-off map");
	}
	s_blockedMap = "";

	/* a player's surrender still names the caller's team */
	reset_world();
	vote_allow_surrender.integer = 1;
	g_gamestate.integer          = GS_PLAYING;
	set_args("surrender", NULL);
	{
		char arg[VOTE_MAXSTRING];

		Q_strncpyz(arg, "surrender", sizeof(arg));
		arg2[0] = '\0';
		check(G_voteCmdCheck(runner, arg, arg2, qfalse) == G_OK && !strcmp(arg2, "[AXIS]"),
		      "player: surrender vote names the caller's team");
	}
}

int main(void)
{
	int i;

	signal(SIGSEGV, on_segv);
	for (i = 0; i < GT_MAX_GAME_TYPE; i++)
	{
		gameNames[i] = "gametype";
	}

	test_console_sweep();
	test_console_referee();
	test_console_unreferee();
	test_console_surrender();
	test_player_paths();

	printf("%d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
