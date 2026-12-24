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
 * g_vg_censor.c - word filter for chat and player names.
 *
 * Server settings (docs/ADMIN.md "Word filter"), all empty / off by
 * default. This is not a fun feature: a cup server may want clean chat
 * too, so vg_fun does not switch it off. Only the penalties that change
 * the match (kill, gib, burn, XP) are left out there.
 *
 * The matching, and why it cannot be used to hang the server, is in
 * g_vg_censor_core.c.
 *
 * Order of things: the text is cleaned before anybody gets it, the
 * penalty follows in the next server frame. Doing both at once would kill
 * or drop a client in the middle of his own command.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_censor_core.h"
#include "bg_vg_i18n.h"

static vmCvar_t vg_censor_tolerant;
static vmCvar_t vg_censor_penalty;
static vmCvar_t vg_censor_mutetime;
static vmCvar_t vg_censor_xp;

/* The three lists. Not vmCvar_t: that holds 256 characters, and the
 * engine stops the server when a longer value is read into one. */
enum { CEN_CHAT = 0, CEN_NAMES, CEN_ALLOW, CEN_LISTS };

static const char *const s_cenCvar[CEN_LISTS] = { "vg_censor", "vg_censor_names", "vg_censor_allow" };

static struct
{
	char          text[CEN_LISTS][MAX_STRING_CHARS];   /* what list[] was read from */
	vg_cen_list_t list[CEN_LISTS];
	int           nextRead;
	int           pending[MAX_CLIENTS];     /* VG_CEN_* to carry out next frame */
	int           unmuteAt[MAX_CLIENTS];    /* level time, 0 = not our mute     */
	char          lastName[MAX_CLIENTS][MAX_NETNAME];   /* bad name already punished */
} s_cen;

/** Read the settings; the lists are only parsed again when they changed. */
static void vg_Censor_Read(void)
{
	char buf[MAX_STRING_CHARS];
	int  i;

	trap_Cvar_Update(&vg_censor_tolerant);
	trap_Cvar_Update(&vg_censor_penalty);
	trap_Cvar_Update(&vg_censor_mutetime);
	trap_Cvar_Update(&vg_censor_xp);
	for (i = 0; i < CEN_LISTS; i++)
	{
		trap_Cvar_VariableStringBuffer(s_cenCvar[i], buf, sizeof(buf));
		if (!strcmp(buf, s_cen.text[i]))
		{
			continue;
		}
		Q_strncpyz(s_cen.text[i], buf, sizeof(s_cen.text[i]));
		vg_Cen_Parse(buf, &s_cen.list[i]);
		if (s_cen.list[i].skipped)
		{
			G_Printf("^3WARNING:^7 %s: %d entries are not used (too long, only wildcards, or more than %d)\n",
			         s_cenCvar[i], s_cen.list[i].skipped, VG_CEN_MAX_WORDS);
		}
	}
	s_cen.nextRead = level.time + 1000;
}

void vg_Censor_Init(void)
{
	int i;

	for (i = 0; i < CEN_LISTS; i++)
	{
		trap_Cvar_Register(NULL, s_cenCvar[i], "", CVAR_ARCHIVE);
	}
	trap_Cvar_Register(&vg_censor_tolerant, "vg_censor_tolerant", "1", CVAR_ARCHIVE);
	trap_Cvar_Register(&vg_censor_penalty, "vg_censor_penalty", "0", CVAR_ARCHIVE);
	trap_Cvar_Register(&vg_censor_mutetime, "vg_censor_mutetime", "60", CVAR_ARCHIVE);
	trap_Cvar_Register(&vg_censor_xp, "vg_censor_xp", "5", CVAR_ARCHIVE);
	/* qagame can stay loaded over a map change, level.time does not. */
	Com_Memset(s_cen.pending, 0, sizeof(s_cen.pending));
	Com_Memset(s_cen.unmuteAt, 0, sizeof(s_cen.unmuteAt));
	Com_Memset(s_cen.lastName, 0, sizeof(s_cen.lastName));
	vg_Censor_Read();
}

/** Admins with the permission "immune" may say what they want. */
static qboolean vg_Censor_Immune(int slot)
{
	return vg_Admin_SlotHasPerm(slot, "immune") ? qtrue : qfalse;
}

/** Remember the penalty for vg_Censor_Frame and leave a line in the log. */
static void vg_Censor_Punish(int slot, qboolean isName, const char *word, const char *text)
{
	int p = vg_censor_penalty.integer;

	/* With the original text: whoever looks into a complaint needs it. */
	G_LogPrintf("vg_censor: %s client=%d word=\"%s\" text=\"%s\"\n", isName ? "name" : "chat", slot, word, text);
	if (g_entities[slot].r.svFlags & SVF_BOT)
	{
		return;   /* Omni-bot repeats what its scripts say */
	}
	if (!isName)
	{
		p &= ~VG_CEN_KICK;
	}
	s_cen.pending[slot] |= p;
}

qboolean vg_Censor_Chat(gentity_t *ent, char *text, int size)
{
	char orig[MAX_STRING_CHARS], word[64];
	int  slot = (int)(ent - g_entities);

	(void)size;   /* stars replace letters one by one: never longer */
	if (!s_cen.list[CEN_CHAT].count || !text[0] || vg_Censor_Immune(slot))
	{
		return qfalse;
	}
	Q_strncpyz(orig, text, sizeof(orig));
	if (!vg_Cen_Filter(text, &s_cen.list[CEN_CHAT], &s_cen.list[CEN_ALLOW], vg_censor_tolerant.integer, word, sizeof(word)))
	{
		return qfalse;
	}
	vg_Censor_Punish(slot, qfalse, word, orig);
	return qtrue;
}

void vg_Censor_Name(int slot, char *name, int size)
{
	char orig[MAX_NETNAME], word[64];

	(void)size;
	if (!s_cen.list[CEN_NAMES].count || (g_entities[slot].r.svFlags & SVF_BOT) || vg_Censor_Immune(slot))
	{
		return;
	}
	Q_strncpyz(orig, name, sizeof(orig));
	if (!vg_Cen_Filter(name, &s_cen.list[CEN_NAMES], &s_cen.list[CEN_ALLOW], vg_censor_tolerant.integer, word, sizeof(word)))
	{
		s_cen.lastName[slot][0] = '\0';
		return;
	}
	/* The client keeps sending his own name with every userinfo change
	 * (team, class, settings): one bad name is one offence. */
	if (strcmp(s_cen.lastName[slot], orig))
	{
		Q_strncpyz(s_cen.lastName[slot], orig, sizeof(s_cen.lastName[slot]));
		vg_Censor_Punish(slot, qtrue, word, orig);
	}
}

void vg_Censor_ClientDisconnect(int slot)
{
	if (slot >= 0 && slot < MAX_CLIENTS)
	{
		s_cen.pending[slot]     = 0;
		s_cen.unmuteAt[slot]    = 0;
		s_cen.lastName[slot][0] = '\0';
	}
}

/**
 * Take the points where the player has most to lose. G_LoseSkillPoints
 * works on one skill and never below the level already reached, so the
 * loss may have to be spread, and may end up smaller than asked for.
 */
static void vg_Censor_LoseXP(gentity_t *ent, float points)
{
	int k, i;

	for (k = 0; k < SK_NUM_SKILLS && points > 0.f; k++)
	{
		float room, most = 0.f, before;
		int   best = -1;

		for (i = 0; i < SK_NUM_SKILLS; i++)
		{
			int lvl = ent->client->sess.skill[i];

			room = ent->client->sess.skillpoints[i];
			if (lvl > 0 && GetSkillTableData(i)->skillLevels[lvl] > 0)
			{
				room -= GetSkillTableData(i)->skillLevels[lvl];
			}
			if (room > most)
			{
				most = room;
				best = i;
			}
		}
		if (best < 0)
		{
			return;
		}
		before = ent->client->sess.skillpoints[best];
		G_LoseSkillPoints(ent, (skillType_t)best, MIN(points, most), "bad language");
		if (ent->client->sess.skillpoints[best] >= before)
		{
			return;   /* refused (warmup, LMS, ...) */
		}
		points -= before - ent->client->sess.skillpoints[best];
	}
}

static void vg_Censor_Mute(int slot)
{
	gclient_t *cl   = &level.clients[slot];
	int       secs = vg_censor_mutetime.integer;

	if (secs <= 0 || cl->sess.muted)
	{
		return;   /* never shorten what an admin gave him */
	}
	/* The admin system's own mute lasts over a reconnect and ends by
	 * itself. Without it (vg_admin 0, no player id, table full) the mute
	 * is this map's business: unmuteAt, and vg_Censor_Shutdown. */
	if (vg_Admin_StoreMute(slot, secs, "bad language", "word filter") != 1)
	{
		s_cen.unmuteAt[slot] = level.time + MIN(secs, 86400) * 1000;
	}
	cl->sess.muted = qtrue;
	ClientUserinfoChanged(slot);
	trap_SendServerCommand(slot, va("cpm \"%s\"", vg_Tr("^3You are muted for %d seconds: mind your language", secs)));
}

static void vg_Censor_CarryOut(int slot, int p)
{
	gentity_t *ent = &g_entities[slot];

	if (!vg_Fun_IsActive())
	{
		p &= ~VG_CEN_GAMEPLAY;
	}
	if (p & VG_CEN_KICK)
	{
		G_LogPrintf("vg_censor: kick client=%d\n", slot);
		trap_DropClient(slot, "please choose another name", 0);
		return;
	}
	if (p & VG_CEN_MUTE)
	{
		vg_Censor_Mute(slot);
	}
	if ((p & VG_CEN_XP) && vg_censor_xp.integer > 0)
	{
		vg_Censor_LoseXP(ent, (float)vg_censor_xp.integer);
	}
	if (g_gamestate.integer != GS_PLAYING || level.intermissiontime || level.match_pause != PAUSE_NONE
	    || ent->health <= 0 || (ent->client->ps.pm_flags & PMF_LIMBO)
	    || (ent->client->sess.sessionTeam != TEAM_AXIS && ent->client->sess.sessionTeam != TEAM_ALLIES))
	{
		return;
	}
	if (p & (VG_CEN_KILL | VG_CEN_GIB))
	{
		/* Like !gib: nobody's kill, and the spawn shield does not help. */
		ent->client->ps.powerups[PW_INVULNERABLE] = 0;
		G_Damage(ent, NULL, NULL, NULL, NULL, (p & VG_CEN_GIB) ? GIB_DAMAGE(ent->health) : ent->health,
		         DAMAGE_NO_PROTECTION, MOD_UNKNOWN);
	}
	else if (p & VG_CEN_BURN)
	{
		G_BurnMeGood(ent, ent, NULL, qtrue);
	}
}

void vg_Censor_Frame(void)
{
	int i;

	if (level.time >= s_cen.nextRead || level.time < s_cen.nextRead - 1000)
	{
		vg_Censor_Read();
	}
	for (i = 0; i < level.maxclients; i++)
	{
		if (level.clients[i].pers.connected != CON_CONNECTED)
		{
			continue;   /* a bad name waits until he has arrived */
		}
		if (s_cen.unmuteAt[i] && level.time >= s_cen.unmuteAt[i])
		{
			s_cen.unmuteAt[i] = 0;
			if (level.clients[i].sess.muted)
			{
				level.clients[i].sess.muted = qfalse;
				ClientUserinfoChanged(i);
				trap_SendServerCommand(i, va("cpm \"%s\"", vg_Tr("^2Your mute has expired")));
			}
		}
		if (s_cen.pending[i])
		{
			int p = s_cen.pending[i];

			s_cen.pending[i] = 0;
			vg_Censor_CarryOut(i, p);
		}
	}
}

void vg_Censor_Shutdown(void)
{
	int i;

	/* The mute flag goes into the session data and would come back on the
	 * next map without anybody left to lift it. */
	for (i = 0; i < level.maxclients; i++)
	{
		if (s_cen.unmuteAt[i])
		{
			s_cen.unmuteAt[i]           = 0;
			level.clients[i].sess.muted = qfalse;
		}
	}
}
