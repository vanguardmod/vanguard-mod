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
 * g_vg_house.c - house rules of a server: private messages, limits
 * against spam and abuse, XP that wears off, votes, settings by number of
 * players, notices, watermark, a menu of the server's own.
 *
 * Everything is off by default. The settings are read twice a second into
 * one table; the hooks in the stock code ask it. Decisions that can be
 * tested without the game are in g_vg_house_core.c.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_admin_local.h"
#include "g_vg_mode.h"
#include "g_vg_house.h"
#include "g_vg_house_core.h"
#include "g_vg_maps.h"
#include "g_vg_admin_custom_core.h"
#include "bg_vg_i18n.h"

/* Name, stock value; the order is vg_house_t. A cvar that holds a text is
 * read with vg_House_Text. */
static const struct
{
	const char *cvar;
	const char *def;
} s_hsDef[VG_HS_COUNT] =
{
	{ "vg_privatemsg",          "0"   },
	{ "vg_ignore_max",          "-1"  },
	{ "vg_rename_max",          "-1"  },
	{ "vg_mute_rename",         "1"   },
	{ "vg_ip_max",              "0"   },
	{ "vg_level_min",           "0"   },
	{ "vg_kick_ban",            "0"   },
	{ "vg_teamhits_kick",       "0"   },
	{ "vg_teamhits_min",        "6"   },
	{ "vg_teamhits_ban",        "0"   },
	{ "vg_uneven_diff",         "0"   },
	{ "vg_uneven_time",         "30"  },
	{ "vg_xp_max",              "0"   },
	{ "vg_xp_warn",             "90%" },
	{ "vg_xp_max_bots",         "0"   },
	{ "vg_xp_decay",            "0"   },
	{ "vg_xp_decay_floor",      "0"   },
	{ "vg_xp_decay_class",      "1"   },
	{ "vg_xp_decay_keep",       "0"   },
	{ "vg_vote_block",          ""    },
	{ "vg_vote_wait",           "0"   },
	{ "vg_vote_mute",           "0"   },
	{ "vg_vote_teams",          "0"   },
	{ "vg_vote_custom",         "0"   },
	{ "vg_mapvote_include",     ""    },
	{ "vg_maps",                "0"   },
	{ "vg_maps_rotation",       "0"   },
	{ "vg_maps_rate",           "0"   },
	{ "vg_playercfg",           ""    },
	{ "vg_playercfg_bots",      "1"   },
	{ "vg_inactive_follow",     "0"   },
	{ "vg_inactive_always",     "0"   },
	{ "vg_inactive_admins",     "0"   },
	{ "vg_mine_notice",         "0"   },
	{ "vg_objective_notice",    "0"   },
	{ "vg_obituary",            "1"   },
	{ "vg_gib_notice",          "0"   },
	{ "vg_watermark",           ""    },
	{ "vg_watermark_time",      "0 0" },
	{ "vg_dropmsg",             ""    },
	{ "vg_admin_hidden",        ""    },
	{ "vg_servermenu",          "0"   },
	{ "vg_lastkill",            "0"   },
	{ "vg_start_sound",         ""    },
	{ "vg_balance",             "0"   },
	{ "vg_balance_time",        "30"  },
	{ "vg_chat_shortcuts",      "0"   },
	{ "vg_name_min",            "0"   },
	{ "vg_teamchange_wait",     "0"   },
	{ "vg_empty_time",          "0"   },
	{ "vg_empty_exec",          ""    },
	{ "vg_xp_idle",             "0"   },
	{ "vg_vote_timelimit_max",  "0"   },
	{ "vg_mine_charge",         "1"   }
};

qboolean G_ClientIsFlooding(gentity_t *ent);   /* g_cmds_ext.c */
qboolean G_IsOnFireteam(int entityNum, fireteamData_t **teamNum);   /* g_fireteams.c */

#define VG_SM_FILE "vg_servermenu.cfg"
#define VG_CV_FILE "vg_votes.cfg"

/* g_vg_admin_custom.c: a file on the disk only, never one out of a pk3 -
 * a downloaded map must not bring its own commands along. */
FILE *vg_Admin_OpenOwnFile(const char *name);

/** Per player; cleared when somebody else takes the slot. */
typedef struct
{
	int enterTime;
	int ignores, renames;
	int lastVote;                    /* level time his last vote was called  */
	float hitsAll, hitsTeam;         /* vg_teamhits_kick                      */
	int kick;                        /* carry the kick out next frame         */
	int reply;                       /* slot + 1 of who wrote last            */
	int minesFound, mineTime;        /* vg_mine_notice summary                */
	int spree, bestSpree;
	int xpWarned;
	int renameTold;                  /* when he last read that he may not     */
	int begun;                       /* watermark sent                        */
	int voteTeam;                    /* 1 yes, 2 no in the running vote       */
	int followFt;                    /* cg_vgFollowFireteam of this player    */
} vg_housePlayer_t;

static struct
{
	char text[VG_HS_COUNT][256];
	int value[VG_HS_COUNT];
	int nextRead;
	int nextUneven, nextSecond;
	int players;                     /* what vg_playercfg last ran for, -1    */
	int playersNew, playersSince;
	char mark[300];                  /* watermark command everybody has       */
	int numMenu;
	vg_smItem_t menu[VG_SM_MAX];
	vg_housePlayer_t pl[MAX_CLIENTS];
} s_hs;

static vg_housePlayer_t *vg_HS_Player(gentity_t *ent)
{
	vg_housePlayer_t *p = &s_hs.pl[ent - g_entities];

	if (p->enterTime != ent->client->pers.enterTime)
	{
		Com_Memset(p, 0, sizeof(*p));
		p->enterTime = ent->client->pers.enterTime;
	}
	return p;
}

int vg_House(int rule)
{
	return s_hs.value[rule];
}

const char *vg_House_Text(int rule)
{
	return s_hs.text[rule];
}

static void vg_HS_Read(void)
{
	char buf[MAX_STRING_CHARS];
	int  i;

	for (i = 0; i < VG_HS_COUNT; i++)
	{
		trap_Cvar_VariableStringBuffer(s_hsDef[i].cvar, buf, sizeof(buf));
		Q_strncpyz(s_hs.text[i], buf, sizeof(s_hs.text[i]));
		s_hs.value[i] = Q_atoi(buf);
	}
}

/**
 * @brief One of the operator's files, from the disk only.
 * @param example  written when the file is missing (and then used), or NULL
 * @return length, -1 = there is none
 */
static int vg_HS_ReadFile(const char *name, const char *example, char *text, int size)
{
	FILE         *in;
	fileHandle_t f;
	int          n;

	/* A plain file name next to the server's other files. */
	if (strstr(name, "..") || strchr(name, '\\') || strchr(name, ':') || name[0] == '/')
	{
		G_Printf("^3vg_house: file name not allowed: %s\n", name);
		return -1;
	}
	in = vg_Admin_OpenOwnFile(name);
	if (in)
	{
		n = (int)fread(text, 1, (size_t)size - 1, in);
		if (n == size - 1 && fgetc(in) != EOF)
		{
			G_Printf("^3vg_house: %s is too long, the rest is ignored\n", name);
		}
		fclose(in);
		text[n] = 0;
		return n;
	}
	if (!example)
	{
		return -1;
	}
	if (trap_FS_FOpenFile(name, &f, FS_WRITE) >= 0 && f)
	{
		trap_FS_Write(example, (int)strlen(example), f);
		trap_FS_FCloseFile(f);
		G_Printf("vg_house: wrote an example to %s\n", name);
	}
	Q_strncpyz(text, example, size);
	return (int)strlen(text);
}

/** @brief The server's own menu, read at map start. */
static void vg_HS_LoadMenu(void)
{
	static const char example[] =
		"# The server's own menu: /servermenu, up to nine lines \"text | command\".\n"
		"# The command goes to this server as if the player had typed it, for\n"
		"# example !records, callvote nextmap or say hello. Set vg_servermenu 1.\n"
		"Records of this map | !records\n"
		"My statistics | !stats\n"
		"Play the next map | callvote nextmap\n";
	static char text[4096];
	char        *line, *next;

	s_hs.numMenu = 0;
	if (!vg_House(VG_HS_SERVERMENU))
	{
		return;
	}
	vg_HS_ReadFile(VG_SM_FILE, example, text, sizeof(text));
	for (line = text; line && *line && s_hs.numMenu < VG_SM_MAX; line = next)
	{
		next = strchr(line, '\n');
		if (next)
		{
			*next++ = 0;
		}
		if (vg_HS_MenuLine(line, &s_hs.menu[s_hs.numMenu]))
		{
			s_hs.numMenu++;
		}
		else if (strchr(line, '|') && line[0] != '#' && line[0] != '/')
		{
			G_Printf("^3vg_house: %s: not usable: %s\n", VG_SM_FILE, line);
		}
	}
}

static vg_acc_file_t s_votes;

/** @brief The server's own votes, the same kind of file as the own admin commands. */
static void vg_HS_LoadVotes(void)
{
	static const char example[] =
		"// The server's own votes: /callvote custom <command>. Set vg_vote_custom 1.\n"
		"// exec   = one server console line, run when the vote passes\n"
		"// desc   = what the players read while they vote\n"
		"// levels = admin levels that may call it; without the line everybody may\n"
		"//\n"
		"// [command]\n"
		"// command = panzer\n"
		"// exec    = set team_maxRockets 0\n"
		"// desc    = No more panzerfausts\n";
	static char text[8192];
	char        *line, *next;

	vg_Acc_Begin(&s_votes);
	if (!vg_House(VG_HS_VOTE_CUSTOM))
	{
		return;
	}
	vg_HS_ReadFile(VG_CV_FILE, example, text, sizeof(text));
	for (line = text; line && *line; line = next)
	{
		next = strchr(line, '\n');
		if (next)
		{
			*next++ = 0;
		}
		vg_Acc_Line(&s_votes, line);
	}
	vg_Acc_End(&s_votes);
	G_Printf("vg_house: %d own votes from %s\n", s_votes.num, VG_CV_FILE);
	if (s_votes.errors)
	{
		G_Printf("^3vg_house: %s: %d problem(s), first: %s\n", VG_CV_FILE, s_votes.errors, s_votes.firstError);
	}
}

void vg_House_Init(void)
{
	int i;

	Com_Memset(&s_hs, 0, sizeof(s_hs));
	s_hs.players    = -1;
	s_hs.playersNew = -1;
	for (i = 0; i < VG_HS_COUNT; i++)
	{
		trap_Cvar_Register(NULL, s_hsDef[i].cvar, s_hsDef[i].def, CVAR_ARCHIVE);
	}
	vg_HS_Read();
	vg_HS_LoadMenu();
	vg_HS_LoadVotes();
	vg_HouseMore_Init();
}

/* ------------------------------------------------------------------ */
/* Coming and going                                                    */
/* ------------------------------------------------------------------ */

char *vg_House_ClientConnect(int slot, qboolean isBot)
{
	gclient_t *cl = &level.clients[slot];

	if (isBot || cl->pers.localClient)
	{
		return NULL;
	}
	if (vg_House(VG_HS_LEVEL_MIN) > 0 && vg_Admin_SlotLevel(slot) < vg_House(VG_HS_LEVEL_MIN))
	{
		G_LogPrintf("vg_house: refused client %d (level below vg_level_min)\n", slot);
		return "This server is for registered players only.";
	}
	if (vg_House(VG_HS_IP_MAX) > 0)
	{
		int i, n = 0;

		for (i = 0; i < level.maxclients; i++)
		{
			if (i != slot && level.clients[i].pers.connected != CON_DISCONNECTED && !(g_entities[i].r.svFlags & SVF_BOT)
			    && level.clients[i].pers.client_ip[0] && vg_IP_SameHost(level.clients[i].pers.client_ip, cl->pers.client_ip) == 1)
			{
				n++;
			}
		}
		if (n >= vg_House(VG_HS_IP_MAX))
		{
			G_LogPrintf("vg_house: refused client %d (vg_ip_max)\n", slot);
			return "Too many players from your address are on this server.";
		}
	}
	return NULL;
}

void vg_House_ClientDisconnect(int slot)
{
	int i;

	Com_Memset(&s_hs.pl[slot], 0, sizeof(s_hs.pl[slot]));
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (s_hs.pl[i].reply == slot + 1)
		{
			s_hs.pl[i].reply = 0;   /* never answer whoever comes next */
		}
	}
}

const char *vg_House_DropText(const char *reason)
{
	/* %s in the operator's text would be read as a format further on. */
	static char text[512];
	char        *c;

	if (!vg_House_Text(VG_HS_DROPMSG)[0])
	{
		return reason;
	}
	Com_sprintf(text, sizeof(text), "%s %s", reason, vg_House_Text(VG_HS_DROPMSG));
	for (c = text; *c; c++)
	{
		if (*c == '"' || *c == '%')
		{
			*c = ' ';
		}
	}
	return text;
}

qboolean vg_House_Hidden(int slot)
{
	char sid[VG_ADMIN_SHORTID_LEN + 1];

	if (!vg_House_Text(VG_HS_HIDDEN)[0] || !vg_Admin_SlotId(slot)[0])
	{
		return qfalse;
	}
	vg_Admin_ShortId(vg_Admin_SlotId(slot), sid);
	return vg_HS_InList(vg_House_Text(VG_HS_HIDDEN), sid) ? qtrue : qfalse;
}

void vg_House_Name(int slot, const char *oldName, char *name, int size)
{
	gentity_t        *ent = &g_entities[slot];
	vg_housePlayer_t *p;
	const char       *why = NULL;

	/* On the way in there is no old name to go back to. */
	if (!oldName[0] && !(ent->r.svFlags & SVF_BOT) && vg_HS_NameShort(name, vg_House(VG_HS_NAME_MIN)))
	{
		Com_sprintf(name, (size_t)size, "Player %d", slot + 1);
		return;
	}
	if (!ent->client || ent->client->pers.connected != CON_CONNECTED || (ent->r.svFlags & SVF_BOT) || !oldName[0]
	    || !strcmp(oldName, name) || (vg_House(VG_HS_RENAME_MAX) < 0 && vg_House(VG_HS_MUTE_RENAME) && vg_House(VG_HS_NAME_MIN) <= 0))
	{
		return;
	}
	p = vg_HS_Player(ent);
	if (vg_HS_NameShort(name, vg_House(VG_HS_NAME_MIN)))
	{
		why = vg_Tr("Names need at least %d characters here", vg_House(VG_HS_NAME_MIN));
	}
	else if (!vg_House(VG_HS_MUTE_RENAME) && ent->client->sess.muted)
	{
		why = vg_Tr("You cannot change your name while muted");
	}
	else if (vg_House(VG_HS_RENAME_MAX) >= 0 && p->renames >= vg_House(VG_HS_RENAME_MAX) && !vg_Admin_SlotHasPerm(slot, "rename"))
	{
		why = vg_Tr("You cannot change your name again on this map");
	}
	if (!why)
	{
		p->renames++;
		return;
	}
	Q_strncpyz(name, oldName, size);
	/* The client keeps sending the name he wants: tell him once a while. */
	if (!p->renameTold || level.time - p->renameTold > 5000)
	{
		p->renameTold = level.time;
		trap_SendServerCommand(slot, va("cp \"%s\"", why));
	}
}

qboolean vg_House_IgnoreOk(gentity_t *ent)
{
	vg_housePlayer_t *p = vg_HS_Player(ent);

	if (vg_House(VG_HS_IGNORE_MAX) >= 0 && p->ignores >= vg_House(VG_HS_IGNORE_MAX))
	{
		trap_SendServerCommand(ent - g_entities, va("print \"%s\n\"", vg_Tr("You cannot ignore more players on this map")));
		return qfalse;
	}
	p->ignores++;
	return qtrue;
}

/* ------------------------------------------------------------------ */
/* Private messages                                                    */
/* ------------------------------------------------------------------ */

static void vg_HS_Private(gentity_t *ent, gentity_t *to, const char *text)
{
	/* A chat line, so the client's own chat options and the ignore list
	 * work for it. The sender's name is marked: this is not for all. */
	trap_SendServerCommand(to - g_entities, va("chat \"^3>> ^7%s^3: ^5%s\" %d", ent->client->pers.netname, text, (int)(ent - g_entities)));
	vg_HS_Player(to)->reply = (int)(ent - g_entities) + 1;
}

/** @brief /m <player> <text>, /mt (team mates only), /r <text> (answer). */
static void vg_HS_PrivateCmd(gentity_t *ent, const char *cmd)
{
	int              slot = (int)(ent - g_entities);
	int              pids[MAX_CLIENTS + 1];
	int              i, n = 0, sent = 0, from = 2;
	char             who[MAX_NAME_LENGTH], text[MAX_SAY_TEXT], names[256];
	vg_housePlayer_t *p = vg_HS_Player(ent);

	if (!vg_House(VG_HS_PRIVATEMSG))
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("Private messages are off on this server")));
		return;
	}
	if (ent->client->sess.muted)
	{
		trap_SendServerCommand(slot, "print \"Can't chat - you are muted\n\"");
		return;
	}
	if (G_ClientIsFlooding(ent))
	{
		trap_SendServerCommand(slot, va("print \"^1Flood protection: ^7command ^3%s ^7ignored.\n\"", cmd));
		return;
	}
	if (!Q_stricmp(cmd, "r"))
	{
		if (!p->reply)
		{
			trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("Nobody wrote to you yet")));
			return;
		}
		pids[0] = p->reply - 1;
		n       = 1;
		from    = 1;
	}
	else
	{
		trap_Argv(1, who, sizeof(who));
		if (who[0])
		{
			n = G_ClientNumbersFromString(who, pids);
		}
	}
	Q_strncpyz(text, ConcatArgs(from), sizeof(text));
	for (i = 0; text[i]; i++)
	{
		if (text[i] == '"' || text[i] == '\n' || text[i] == '\r')
		{
			text[i] = '\'';
		}
	}
	if (!text[0] || (from == 2 && !who[0]))
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("usage: /m <player> <text>, /mt <team mate> <text>, /r <text> to answer")));
		return;
	}
	/* The same word filter as in the chat; the text itself is in no log. */
	vg_Censor_Chat(ent, text, sizeof(text));
	names[0] = 0;
	for (i = 0; i < n; i++)
	{
		gentity_t *to = &g_entities[pids[i]];

		if (!to->inuse || !to->client || to->client->pers.connected != CON_CONNECTED || to == ent || (to->r.svFlags & SVF_BOT)
		    || (!Q_stricmp(cmd, "mt") && !OnSameTeam(ent, to)))
		{
			continue;
		}
		/* Spectators who may not talk to players may not whisper either. */
		if (match_mutespecs.integer > 0 && !ent->client->sess.referee && ent->client->sess.sessionTeam == TEAM_SPECTATOR
		    && to->client->sess.sessionTeam != TEAM_SPECTATOR)
		{
			continue;
		}
		if (!COM_BitCheck(to->client->sess.ignoreClients, slot))
		{
			vg_HS_Private(ent, to, text);
		}
		/* Being ignored is not told: it would only start an argument. */
		sent++;
		if (strlen(names) + strlen(to->client->pers.netname) + 8 < sizeof(names))
		{
			Q_strcat(names, sizeof(names), va("%s%s^7", names[0] ? ", " : "", to->client->pers.netname));
		}
	}
	if (!sent)
	{
		trap_SendServerCommand(slot, va("print \"%s\n\"", vg_Tr("No player to write to")));
		return;
	}
	trap_SendServerCommand(slot, va("chat \"^3-> ^7%s^3: ^5%s\" %d", names, text, slot));
}

/* ------------------------------------------------------------------ */
/* Commands of the players                                             */
/* ------------------------------------------------------------------ */

static void vg_HS_MenuCmd(gentity_t *ent)
{
	char msg[MAX_STRING_CHARS];
	int  i;

	if (!vg_House(VG_HS_SERVERMENU) || !s_hs.numMenu)
	{
		trap_SendServerCommand(ent - g_entities, va("print \"%s\n\"", vg_Tr("This server has no menu of its own")));
		return;
	}
	Q_strncpyz(msg, "vgsm", sizeof(msg));
	for (i = 0; i < s_hs.numMenu; i++)
	{
		const char *add = va(" \"%s\" \"%s\"", s_hs.menu[i].label, s_hs.menu[i].cmd);

		if (strlen(msg) + strlen(add) >= sizeof(msg) - 1)
		{
			break;
		}
		Q_strcat(msg, sizeof(msg), add);
	}
	trap_SendServerCommand(ent - g_entities, msg);
}

qboolean vg_House_ClientCommand(gentity_t *ent, const char *cmd)
{
	if (!Q_stricmp(cmd, "m") || !Q_stricmp(cmd, "mt") || !Q_stricmp(cmd, "r"))
	{
		vg_HS_PrivateCmd(ent, cmd);
		return qtrue;
	}
	if (!Q_stricmp(cmd, "servermenu"))
	{
		vg_HS_MenuCmd(ent);
		return qtrue;
	}
	if (!Q_stricmp(cmd, "vgwm_sync"))
	{
		/* cgame started (again): it needs the watermark. */
		vg_HS_Player(ent)->begun = 0;
		vg_Maps_Resync(ent - g_entities);
		return qtrue;
	}
	if (!Q_stricmp(cmd, "vgft"))
	{
		/* His cg_vgFollowFireteam, sent at the start and on a change. */
		char arg[8];

		trap_Argv(1, arg, sizeof(arg));
		vg_HS_Player(ent)->followFt = (int)Com_Clamp(0, 2, Q_atoi(arg));
		return qtrue;
	}
	if (!Q_stricmp(cmd, "teamhits"))
	{
		vg_housePlayer_t *p = vg_HS_Player(ent);

		trap_SendServerCommand(ent - g_entities, va("print \"%s\n\"", vg_Tr("Hits: %d, of these on team mates: %d (%d percent)", (int)p->hitsAll,
		                                                                    (int)p->hitsTeam, p->hitsAll > 0.f ? (int)(p->hitsTeam * 100.f / p->hitsAll) : 0)));
		return qtrue;
	}
	return qfalse;
}

int vg_House_FollowFireteam(gentity_t *ent, int dir)
{
	int            mode = vg_HS_Player(ent)->followFt, slot = ent->client->sess.spectatorClient, i;
	fireteamData_t *mine, *his;

	if (!mode || !(ent->client->ps.pm_flags & PMF_LIMBO) || ent->client->sess.sessionTeam == TEAM_SPECTATOR
	    || !G_IsOnFireteam(ent - g_entities, &mine))
	{
		return -1;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		slot = (slot + dir + level.maxclients) % level.maxclients;
		if (slot != ent - g_entities && level.clients[slot].pers.connected == CON_CONNECTED && !(level.clients[slot].ps.pm_flags & PMF_LIMBO)
		    && level.clients[slot].sess.sessionTeam == ent->client->sess.sessionTeam && G_IsOnFireteam(slot, &his) && his == mine)
		{
			return slot;
		}
	}
	return mode == 2 ? -2 : -1;
}

/* ------------------------------------------------------------------ */
/* Hits on team mates, kill streaks                                    */
/* ------------------------------------------------------------------ */

void vg_House_Hit(gentity_t *targ, gentity_t *attacker, qboolean sameTeam, int mod)
{
	vg_housePlayer_t *p;
	float            w = 1.0f;

	if (vg_House(VG_HS_TEAMHITS_KICK) <= 0 || g_gamestate.integer != GS_PLAYING || !targ->client || !attacker || !attacker->client
	    || attacker == targ || (attacker->r.svFlags & SVF_BOT) || targ->health <= 0 || vg_Mode_Selected())
	{
		return;
	}
	/* The flame hits many times a second, a mine is no aimed shot. */
	if (mod == MOD_FLAMETHROWER)
	{
		w = 0.1f;
	}
	else if (mod == MOD_LANDMINE || mod == MOD_VG_TRIPMINE)
	{
		w = 0.5f;
	}
	p           = vg_HS_Player(attacker);
	p->hitsAll += w;
	if (!sameTeam)
	{
		return;
	}
	p->hitsTeam += w;
	if (vg_HS_TeamHits(p->hitsTeam, p->hitsAll, vg_House(VG_HS_TEAMHITS_MIN), vg_House(VG_HS_TEAMHITS_KICK))
	    && !vg_Admin_SlotHasPerm(attacker - g_entities, "immune"))
	{
		p->kick = 1;   /* next frame: not in the middle of his own shot */
	}
}

void vg_House_Revived(gentity_t *medic)
{
	vg_housePlayer_t *p = vg_HS_Player(medic);

	/* Who helps gets two hits forgiven (tk and revive is how some heal). */
	p->hitsTeam = MAX(0.f, p->hitsTeam - 2.f);
}

void vg_House_Killed(gentity_t *victim, gentity_t *attacker)
{
	if (g_gamestate.integer != GS_PLAYING || !victim->client)
	{
		return;
	}
	vg_HS_Player(victim)->spree = 0;
	if (attacker && attacker->client && attacker != victim && !OnSameTeam(attacker, victim))
	{
		vg_housePlayer_t *p = vg_HS_Player(attacker);

		p->spree++;
		p->bestSpree = MAX(p->bestSpree, p->spree);
	}
}

int vg_House_BestSpree(int slot)
{
	return s_hs.pl[slot].bestSpree;
}

/** @brief !spree: the streaks that run right now, longest first, and your own. */
void vg_admin_cmdSpree(vg_admin_ctx_t *ctx)
{
	int  done[MAX_CLIENTS], i, k, shown = 0;
	char nm[VG_ADMIN_NAME_MAX];

	Com_Memset(done, 0, sizeof(done));
	for (k = 0; k < 5; k++)
	{
		int best = -1;

		for (i = 0; i < level.maxclients; i++)
		{
			if (!done[i] && level.clients[i].pers.connected == CON_CONNECTED && s_hs.pl[i].enterTime == level.clients[i].pers.enterTime
			    && s_hs.pl[i].spree > 0 && (best < 0 || s_hs.pl[i].spree > s_hs.pl[best].spree))
			{
				best = i;
			}
		}
		if (best < 0)
		{
			break;
		}
		done[best] = 1;
		if (!shown++)
		{
			vg_Admin_Reply(ctx, "^3!spree:^7 kills since the last death (best of this map)");
		}
		vg_Admin_SlotName(best, nm, sizeof(nm));
		vg_Admin_Reply(ctx, "  %3d (%d)  %s", s_hs.pl[best].spree, s_hs.pl[best].bestSpree, nm);
	}
	if (!shown)
	{
		vg_Admin_Reply(ctx, "^3!spree:^7 nobody is on a streak right now");
	}
	if (!vg_Admin_IsConsole(ctx))
	{
		vg_Admin_Reply(ctx, "  you: %d (%d)", vg_HS_Player(ctx->ent)->spree, vg_HS_Player(ctx->ent)->bestSpree);
	}
}

/* ------------------------------------------------------------------ */
/* Votes                                                               */
/* ------------------------------------------------------------------ */

qboolean vg_House_VoteOk(gentity_t *ent, const char *vote)
{
	vg_housePlayer_t *p = vg_HS_Player(ent);
	int              left;

	if (ent->client->sess.referee || !vote[0])
	{
		return qtrue;
	}
	left = g_gamestate.integer == GS_PLAYING ? vg_HS_VoteBlocked(vg_House_Text(VG_HS_VOTE_BLOCK), vote, (level.time - level.startTime) / 1000) : 0;
	if (left > 0)
	{
		trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", vg_Tr("This vote is possible in %d seconds", left)));
		return qfalse;
	}
	if (vg_House(VG_HS_VOTE_WAIT) > 0 && p->lastVote && (left = vg_House(VG_HS_VOTE_WAIT) - (level.time - p->lastVote) / 1000) > 0)
	{
		trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", vg_Tr("You can call your next vote in %d seconds", left)));
		return qfalse;
	}
	return qtrue;
}

void vg_House_VoteStart(gentity_t *ent, qboolean yes)
{
	int i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		s_hs.pl[i].voteTeam = 0;
	}
	if (ent && ent->client)
	{
		vg_HS_Player(ent)->lastVote = level.time;
		if (yes)
		{
			vg_House_VoteCast(ent, qtrue);
		}
	}
}

void vg_House_VoteCast(gentity_t *ent, qboolean yes)
{
	vg_HS_Player(ent)->voteTeam = yes ? 1 : 2;
}

void vg_House_VoteEnd(qboolean passed)
{
	int count[2][3], i;

	(void)passed;
	if (!vg_House(VG_HS_VOTE_TEAMS))
	{
		return;
	}
	Com_Memset(count, 0, sizeof(count));
	for (i = 0; i < level.maxclients; i++)
	{
		int t = level.clients[i].sess.sessionTeam == TEAM_AXIS ? 0 : 1;

		if (level.clients[i].pers.connected == CON_CONNECTED && s_hs.pl[i].voteTeam)
		{
			count[t][s_hs.pl[i].voteTeam]++;
		}
	}
	for (i = 0; i < level.maxclients; i++)
	{
		if (level.clients[i].pers.connected == CON_CONNECTED && !(g_entities[i].r.svFlags & SVF_BOT)
		    && (vg_House(VG_HS_VOTE_TEAMS) > 1 || level.clients[i].sess.referee || vg_Admin_SlotHasPerm(i, "cancelvote")))
		{
			trap_SendServerCommand(i, va("print \"%s\n\"", vg_Tr("Votes: Axis %d yes, %d no; Allies %d yes, %d no",
			                                                     count[0][1], count[0][2], count[1][1], count[1][2])));
		}
	}
}

int vg_House_CustomVote(gentity_t *ent, char *arg, char *arg2)
{
	int           i;
	vg_acc_vars_t v;
	char          out[VG_ACC_OUT_MAX];

	if (!arg)
	{
		/* Passed: vote_value is the name that was checked at the start. */
		i = vg_Acc_Find(&s_votes, level.voteInfo.vote_value);
		if (i < 0)
		{
			return G_INVALID;
		}
		Com_Memset(&v, 0, sizeof(v));
		v.name = "vote";
		v.slot = -1;
		if (vg_Acc_Expand(&s_votes.cmds[i], &v, out, sizeof(out) - 2))
		{
			trap_SendConsoleCommand(EXEC_APPEND, va("%s\n", out));
		}
		G_LogPrintf("vg_house: own vote passed: %s\n", s_votes.cmds[i].name);
		return G_OK;
	}
	i = arg2 && arg2[0] ? vg_Acc_Find(&s_votes, arg2) : -1;
	if (i >= 0 && ent && !ent->client->sess.referee && s_votes.cmds[i].numLevels
	    && !vg_Acc_Allowed(&s_votes.cmds[i], vg_Admin_SlotLevel(ent - g_entities)))
	{
		G_refPrintf(ent, "%s", vg_Tr("You may not call this vote"));
		return G_INVALID;
	}
	if (i < 0)
	{
		if (!s_votes.num)
		{
			G_refPrintf(ent, "%s", vg_Tr("This server has no votes of its own"));
			return G_INVALID;
		}
		G_refPrintf(ent, "%s", vg_Tr("The votes of this server (callvote custom <name>):"));
		for (i = 0; i < s_votes.num; i++)
		{
			G_refPrintf(ent, "  ^3%s^7  %s", s_votes.cmds[i].name, s_votes.cmds[i].desc);
		}
		return G_INVALID;
	}
	Com_sprintf(level.voteInfo.vote_value, VOTE_MAXSTRING, "%s", s_votes.cmds[i].name);
	Com_sprintf(arg2, VOTE_MAXSTRING, "%s", s_votes.cmds[i].desc[0] ? s_votes.cmds[i].desc : s_votes.cmds[i].name);
	return G_OK;
}

void vg_House_VotedMute(int slot)
{
	int secs = vg_HS_Seconds(vg_House_Text(VG_HS_VOTE_MUTE));

	/* 0 = stock: until the end of his visit. */
	if (secs > 0 && vg_Admin_StoreMute(slot, secs, "muted by a vote", "vote") == 1)
	{
		trap_SendServerCommand(slot, va("cpm \"%s\"", vg_Tr("Your mute ends in %d minutes", (secs + 59) / 60)));
	}
}

/* ------------------------------------------------------------------ */
/* Inactivity, notices                                                 */
/* ------------------------------------------------------------------ */

qboolean vg_House_InactiveOk(gclient_t *client)
{
	int slot = (int)(client - level.clients);

	if (vg_House(VG_HS_INACTIVE_FOLLOW) && client->sess.sessionTeam == TEAM_SPECTATOR && client->sess.spectatorState == SPECTATOR_FOLLOW)
	{
		return qtrue;
	}
	return (vg_House(VG_HS_INACTIVE_ADMINS) && vg_Admin_SlotHasPerm(slot, "immune")) ? qtrue : qfalse;
}

qboolean vg_House_MineFound(gentity_t *spotter)
{
	vg_housePlayer_t *p = vg_HS_Player(spotter);

	if (vg_House(VG_HS_MINE_NOTICE) & 1)
	{
		p->minesFound++;
	}
	p->mineTime = level.time;
	/* 0 each one, 1 only the sum, 2 none, 3 both */
	return (vg_House(VG_HS_MINE_NOTICE) == 0 || vg_House(VG_HS_MINE_NOTICE) == 3) ? qtrue : qfalse;
}

/** @brief The sum of the mines found in one go, for the team. */
static void vg_HS_MineSum(gentity_t *ent, vg_housePlayer_t *p)
{
	int i;

	/* Still looking through the binoculars: more may come. */
	if (!p->minesFound || (ent->client->ps.eFlags & EF_ZOOMING) || level.time - p->mineTime < 1000)
	{
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		if (level.clients[i].pers.connected == CON_CONNECTED && OnSameTeam(ent, &g_entities[i]))
		{
			trap_SendServerCommand(i, va("cpm \"%s\"", p->minesFound == 1 ? vg_Tr("%s^7 found a landmine", ent->client->pers.netname)
			                                                              : vg_Tr("%s^7 found %d landmines", ent->client->pers.netname, p->minesFound)));
		}
	}
	p->minesFound = 0;
}

void vg_House_ObjectiveDone(gentity_t *ent, vg_houseDid_t did, const char *place)
{
	char       clean[64];
	char       *c;
	const char *name, *text;

	if (!vg_House(VG_HS_OBJECTIVE_NOTICE) || !ent || !ent->client || g_gamestate.integer != GS_PLAYING)
	{
		return;
	}
	Q_strncpyz(clean, place ? place : "", sizeof(clean));
	for (c = clean; *c; c++)
	{
		if (*c == '"')
		{
			*c = '\'';
		}
	}
	name = ent->client->pers.netname;
	switch (did)
	{
	case VG_HS_DID_BUILD:
		text = vg_Tr("%s^7 built: %s", name, clean);
		break;
	case VG_HS_DID_PLANT:
		text = vg_Tr("%s^7 planted dynamite: %s", name, clean);
		break;
	case VG_HS_DID_DEFUSE:
		text = vg_Tr("%s^7 defused the dynamite: %s", name, clean);
		break;
	default:
		text = vg_Tr("%s^7 destroyed: %s", name, clean);
		break;
	}
	trap_SendServerCommand(-1, va("cpm \"%s\"", text));
}

void vg_House_Gibbed(gentity_t *victim, gentity_t *attacker)
{
	if (!vg_House(VG_HS_GIB_NOTICE) || !victim->client || !attacker || !attacker->client || victim == attacker
	    || g_gamestate.integer != GS_PLAYING)
	{
		return;
	}
	trap_SendServerCommand(-1, va("cpm \"%s\"", vg_Tr("%s^7 was gibbed by %s", victim->client->pers.netname, attacker->client->pers.netname)));
}

/* ------------------------------------------------------------------ */
/* Every frame                                                         */
/* ------------------------------------------------------------------ */

static float vg_HS_TotalXp(const gclient_t *cl)
{
	float sum = 0.f;
	int   i;

	for (i = 0; i < SK_NUM_SKILLS; i++)
	{
		sum += cl->sess.skillpoints[i];
	}
	return sum;
}

/** @brief vg_xp_max: start again from 0, with a warning before. */
static void vg_HS_XpMax(gentity_t *ent, vg_housePlayer_t *p)
{
	int   max = vg_House((ent->r.svFlags & SVF_BOT) ? VG_HS_XP_MAX_BOTS : VG_HS_XP_MAX);
	int   warn;
	float xp;

	if (max <= 0)
	{
		return;
	}
	xp = vg_HS_TotalXp(ent->client);
	if (xp >= (float)max)
	{
		/* Alive he keeps a legal loadout; dead he gets it at the spawn. */
		if (ent->health > 0 && !(ent->client->ps.pm_flags & PMF_LIMBO))
		{
			G_ResetXP(ent);
			p->xpWarned = 0;
			if (!(ent->r.svFlags & SVF_BOT))
			{
				trap_SendServerCommand(ent - g_entities, va("cp \"%s\"", vg_Tr("You reached %d XP - your XP start again from 0", max)));
			}
		}
		return;
	}
	warn = vg_HS_XpWarn(max, vg_House_Text(VG_HS_XP_WARN));
	if (warn && xp >= (float)warn && !(ent->r.svFlags & SVF_BOT) && (!p->xpWarned || level.time - p->xpWarned > 30000))
	{
		p->xpWarned = level.time;
		trap_SendServerCommand(ent - g_entities, va("cpm \"%s\"", vg_Tr("Your XP will be reset at %d XP", max)));
	}
}

/** @brief vg_xp_decay: XP per minute that every skill loses while playing. */
static void vg_HS_XpDecay(gentity_t *ent)
{
	float rate  = (float)Q_atof(vg_House_Text(VG_HS_XP_DECAY)) / 60.f;
	float floor = (float)Q_atof(vg_House_Text(VG_HS_XP_DECAY_FLOOR));
	int   i;

	if (rate <= 0.f)
	{
		return;
	}
	for (i = 0; i < SK_NUM_SKILLS; i++)
	{
		float *xp = &ent->client->sess.skillpoints[i];

		if ((vg_House(VG_HS_XP_DECAY_KEEP) & (1 << i)) || *xp <= floor
		    || (!vg_House(VG_HS_XP_DECAY_CLASS) && (int)BG_ClassSkillForClass(ent->client->sess.playerType) == i))
		{
			continue;
		}
		*xp = MAX(floor, *xp - rate);
		/* The level follows; the weapons he already holds stay until the
		 * next spawn. */
		G_SetPlayerSkill(ent->client, (skillType_t)i);
	}
	ent->client->ps.stats[STAT_XP] = (int)vg_HS_TotalXp(ent->client);
}

/** @brief Players that count for vg_playercfg. */
static int vg_HS_CountPlayers(void)
{
	int i, n = 0;

	for (i = 0; i < level.maxclients; i++)
	{
		if (level.clients[i].pers.connected == CON_CONNECTED && level.clients[i].sess.sessionTeam != TEAM_SPECTATOR
		    && (vg_House(VG_HS_PLAYERCFG_BOTS) || !(g_entities[i].r.svFlags & SVF_BOT)))
		{
			n++;
		}
	}
	return n;
}

/** @brief vg_playercfg: run the lines of the file that fit the number of players. */
static void vg_HS_PlayerCfg(void)
{
	static char    text[16384];
	vg_playercfg_t c;
	char           *line, *next;
	int            len, n, ran = 0;

	if (!vg_House_Text(VG_HS_PLAYERCFG)[0] || g_gamestate.integer == GS_INTERMISSION)
	{
		return;
	}
	n = vg_HS_CountPlayers();
	if (n != s_hs.playersNew)
	{
		s_hs.playersNew   = n;
		s_hs.playersSince = level.time;
	}
	/* Ten seconds the same: no back and forth while people change teams. */
	if (n == s_hs.players || level.time - s_hs.playersSince < (s_hs.players < 0 ? 3000 : 10000))
	{
		return;
	}
	s_hs.players = n;
	len          = vg_HS_ReadFile(vg_House_Text(VG_HS_PLAYERCFG), NULL, text, sizeof(text));
	if (len < 0)
	{
		G_Printf("^3vg_playercfg: %s not found\n", vg_House_Text(VG_HS_PLAYERCFG));
		return;
	}
	vg_HS_CfgBegin(&c, n);
	for (line = text; line && *line; line = next)
	{
		next = strchr(line, '\n');
		if (next)
		{
			*next++ = 0;
		}
		if (vg_HS_CfgLine(&c, line))
		{
			trap_SendConsoleCommand(EXEC_APPEND, va("%s\n", line));
			ran++;
		}
	}
	G_Printf("vg_playercfg: %d players, %d lines of %s\n", n, ran, vg_House_Text(VG_HS_PLAYERCFG));
	if (c.errors)
	{
		G_Printf("^3vg_playercfg: %d problem(s), first: %s\n", c.errors, c.firstError);
	}
}

static void vg_HS_Uneven(void)
{
	int n[2] = { 0, 0 }, i, d;

	if (vg_House(VG_HS_UNEVEN_DIFF) <= 0 || g_gamestate.integer != GS_PLAYING || vg_Mode_FreeForAll()
	    || (level.time < s_hs.nextUneven && s_hs.nextUneven - level.time <= 600000))
	{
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
	d = n[0] - n[1];
	if (abs(d) < vg_House(VG_HS_UNEVEN_DIFF))
	{
		return;
	}
	s_hs.nextUneven = level.time + (int)Com_Clamp(5, 600, vg_House(VG_HS_UNEVEN_TIME)) * 1000;
	trap_SendServerCommand(-1, va("cpm \"%s\"", d > 0 ? vg_Tr("The teams are uneven: %d Axis, %d Allies", n[0], n[1])
	                                                 : vg_Tr("The teams are uneven: %d Allies, %d Axis", n[1], n[0])));
}

/** @brief The watermark, for everybody who does not know it yet. */
static void vg_HS_Watermark(void)
{
	char msg[300], path[MAX_QPATH];
	int  i, after = 0, fade = 0, i2;
	qboolean changed;

	Q_strncpyz(path, vg_House_Text(VG_HS_WATERMARK), sizeof(path));
	for (i2 = 0; path[i2]; i2++)
	{
		if (path[i2] == '"' || path[i2] == ';' || path[i2] == '\\' || path[i2] == ' ')
		{
			path[i2] = '_';
		}
	}
	sscanf(vg_House_Text(VG_HS_WATERMARK_TIME), "%d %d", &after, &fade);
	Com_sprintf(msg, sizeof(msg), "vgwm \"%s\" %d %d", path, after, fade);
	changed = strcmp(msg, s_hs.mark) ? qtrue : qfalse;
	if (changed)
	{
		/* Nothing set and nothing ever sent: stay quiet. */
		if (!path[0] && !s_hs.mark[0])
		{
			return;
		}
		Q_strncpyz(s_hs.mark, msg, sizeof(s_hs.mark));
	}
	if (!s_hs.mark[0])
	{
		return;
	}
	for (i = 0; i < level.maxclients; i++)
	{
		if (level.clients[i].pers.connected == CON_CONNECTED && !(g_entities[i].r.svFlags & SVF_BOT)
		    && (changed || !vg_HS_Player(&g_entities[i])->begun))
		{
			vg_HS_Player(&g_entities[i])->begun = 1;
			trap_SendServerCommand(i, msg);
		}
	}
}

void vg_House_Frame(void)
{
	int      i;
	qboolean second = qfalse;

	/* A smaller level.time means a new map has started. */
	if (level.time >= s_hs.nextRead || s_hs.nextRead - level.time > 500)
	{
		s_hs.nextRead = level.time + 500;
		vg_HS_Read();
		vg_HS_Watermark();
	}
	if (level.time >= s_hs.nextSecond || s_hs.nextSecond - level.time > 1000)
	{
		s_hs.nextSecond = level.time + 1000;
		second          = qtrue;
		vg_HS_PlayerCfg();
		vg_HS_Uneven();
	}
	vg_HouseMore_Frame();
	for (i = 0; i < level.maxclients; i++)
	{
		gentity_t        *ent = &g_entities[i];
		vg_housePlayer_t *p;

		if (!ent->inuse || !ent->client || ent->client->pers.connected != CON_CONNECTED)
		{
			continue;
		}
		p = vg_HS_Player(ent);
		if (p->kick)
		{
			int ban = vg_HS_Seconds(vg_House_Text(VG_HS_TEAMHITS_BAN));

			p->kick = 0;
			G_LogPrintf("vg_house: kicked client %d (hits on team mates)\n", i);
			trap_DropClient(i, vg_House_DropText("kicked for hitting team mates."), MAX(ban, 0));
			continue;
		}
		if (!second || ent->client->sess.sessionTeam == TEAM_SPECTATOR)
		{
			continue;
		}
		vg_HS_MineSum(ent, p);
		if (g_gamestate.integer == GS_PLAYING && g_gametype.integer != GT_WOLF_LMS && !vg_Mode_Selected())
		{
			vg_HS_XpDecay(ent);
			vg_HS_XpMax(ent, p);
		}
	}
}
