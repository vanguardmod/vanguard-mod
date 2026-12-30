/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * g_vg_botlimits.c - limits for the classes and weapons of the BOTS, per
 * team (vg_bot_max_soldier ... vg_bot_max_fg42). -1 = no limit = stock,
 * 0 = never, n = at most n bots of a team. docs/ADMIN.md "Bot limits".
 *
 * Why own cvars: team_maxPanzers and its relatives count everybody. With
 * them a bot that takes the one Panzerfaust takes it from the players;
 * here only bots are counted and only bots are held back.
 *
 * Two places. ClientSpawn decides: whatever chose the class (Omni-bot, a
 * script, a changed cvar), no bot spawns beyond a limit. The second place
 * is Omni-bot's choice itself: it kills a bot shortly before the next
 * spawn when it wants another class or weapon (botSuicide), and it would
 * do that again and again for a choice that is refused at the spawn.
 *
 * A changed limit therefore works from the bots' next spawn on; no bot is
 * killed for it.
 */

#include "g_local.h"
#include "g_vg_botlimits.h"

static const char *const s_blCvar[VG_BL_COUNT] =
{
	"vg_bot_max_soldier", "vg_bot_max_medic", "vg_bot_max_engineer", "vg_bot_max_fieldops", "vg_bot_max_covertops",
	"vg_bot_max_panzer",  "vg_bot_max_flamer", "vg_bot_max_mg", "vg_bot_max_mortar",
	"vg_bot_max_riflegrenade", "vg_bot_max_sniper", "vg_bot_max_fg42"
};

void vg_BotLimits_Init(void)
{
	int i;

	for (i = 0; i < VG_BL_COUNT; i++)
	{
		trap_Cvar_Register(NULL, s_blCvar[i], "-1", CVAR_ARCHIVE);
	}
}

void vg_BotLimits_Get(int *limits)
{
	char buf[32];
	int  i;

	for (i = 0; i < VG_BL_COUNT; i++)
	{
		trap_Cvar_VariableStringBuffer(s_blCvar[i], buf, sizeof(buf));
		limits[i] = vg_BotLimits_Parse(buf);
	}
}

void vg_BotLimits_Set(int index, int value)
{
	if (index >= 0 && index < VG_BL_COUNT)
	{
		trap_Cvar_Set(s_blCvar[index], va("%d", value < 0 ? VG_BL_NOLIMIT : value > VG_BL_MAX ? VG_BL_MAX : value));
	}
}

/* The limit a primary weapon falls under, -1 = none (the SMGs). */
static int vg_bl_weapon(int weapon)
{
	switch (weapon)
	{
	case WP_PANZERFAUST:
	case WP_BAZOOKA:
		return VG_BL_PANZER;
	case WP_FLAMETHROWER:
		return VG_BL_FLAMER;
	case WP_MOBILE_MG42:
	case WP_MOBILE_BROWNING:
		return VG_BL_MG;
	case WP_MORTAR:
	case WP_MORTAR2:
		return VG_BL_MORTAR;
	case WP_KAR98:
	case WP_CARBINE:
		return VG_BL_RIFLE;
	case WP_K43:
	case WP_GARAND:
		return VG_BL_SNIPER;
	case WP_FG42:
		return VG_BL_FG42;
	default:
		return -1;
	}
}

static qboolean vg_bl_alive(const gclient_t *cl)
{
	return cl->ps.stats[STAT_HEALTH] > 0 && !(cl->ps.pm_flags & PMF_LIMBO) ? qtrue : qfalse;
}

/* The other bots of the team per limit. A living bot counts for what it
 * is, one that waits for its spawn for what it will be. both = count a
 * living bot for its next choice too: used while bots still choose, so
 * two of them do not both get the last place and die for it. */
static void vg_bl_count(const gentity_t *ent, qboolean both, int *counts)
{
	int i, k, w;

	memset(counts, 0, VG_BL_COUNT * sizeof(*counts));
	for (i = 0; i < level.numConnectedClients; i++)
	{
		const int       num = level.sortedClients[i];
		const gclient_t *cl = &level.clients[num];
		int             cls[2], weap[2], n = 1;

		if (&g_entities[num] == ent || !(g_entities[num].r.svFlags & SVF_BOT)
		    || cl->sess.sessionTeam != ent->client->sess.sessionTeam)
		{
			continue;
		}
		cls[0]  = cl->sess.latchPlayerType;
		weap[0] = cl->sess.latchPlayerWeapon;
		if (vg_bl_alive(cl))
		{
			cls[both ? 1 : 0]  = cl->sess.playerType;
			weap[both ? 1 : 0] = cl->sess.playerWeapon;
			n                  = both ? 2 : 1;
		}
		for (k = 0; k < n; k++)
		{
			if ((k == 0 || cls[1] != cls[0]) && cls[k] >= 0 && cls[k] < VG_BL_CLASSES)
			{
				counts[cls[k]]++;
			}
			w = vg_bl_weapon(weap[k]);
			if (w >= 0 && (k == 0 || w != vg_bl_weapon(weap[0])))
			{
				counts[w]++;
			}
		}
	}
}

/* The limits, or qfalse when this is no playing bot or none is set. */
static qboolean vg_bl_active(const gentity_t *ent, int *limits)
{
	int i;

	if (!ent || !ent->client || !(ent->r.svFlags & SVF_BOT)
	    || (ent->client->sess.sessionTeam != TEAM_AXIS && ent->client->sess.sessionTeam != TEAM_ALLIES))
	{
		return qfalse;
	}
	vg_BotLimits_Get(limits);
	for (i = 0; i < VG_BL_COUNT; i++)
	{
		if (limits[i] >= 0)
		{
			return qtrue;
		}
	}
	return qfalse;
}

static void vg_bl_apply(gentity_t *ent, qboolean choosing)
{
	int                    limits[VG_BL_COUNT], counts[VG_BL_COUNT];
	clientSession_t        *sess;
	const bg_playerclass_t *info;
	int                    i, w;

	if (!vg_bl_active(ent, limits))
	{
		return;   /* stock */
	}
	sess = &ent->client->sess;
	vg_bl_count(ent, choosing, counts);

	i = sess->latchPlayerType;
	if (i >= 0 && i < VG_BL_CLASSES && !vg_BotLimits_Free(limits[i], counts[i]))
	{
		/* A living bot that may stay what it is stays: the refused wish
		 * costs it nothing. */
		if (choosing && vg_bl_alive(ent->client) && sess->playerType >= 0 && sess->playerType < VG_BL_CLASSES
		    && vg_BotLimits_Free(limits[sess->playerType], counts[sess->playerType]))
		{
			sess->latchPlayerType    = sess->playerType;
			sess->latchPlayerWeapon  = sess->playerWeapon;
			sess->latchPlayerWeapon2 = sess->playerWeapon2;
		}
		else
		{
			i = vg_BotLimits_PickClass(limits, counts, i);
			if (i != sess->latchPlayerType)
			{
				/* The weapons belonged to the other class. */
				info                     = BG_GetPlayerClassInfo(sess->sessionTeam, i);
				sess->latchPlayerType    = i;
				sess->latchPlayerWeapon  = info->classPrimaryWeapons[0].weapon;
				sess->latchPlayerWeapon2 = info->classSecondaryWeapons[0].weapon;
			}
		}
	}

	w = vg_bl_weapon(sess->latchPlayerWeapon);
	if (w >= 0 && !vg_BotLimits_Free(limits[w], counts[w]))
	{
		/* The first weapon of a class is its SMG, which has no limit. */
		sess->latchPlayerWeapon = BG_GetPlayerClassInfo(sess->sessionTeam, sess->latchPlayerType)->classPrimaryWeapons[0].weapon;
	}
}

void vg_BotLimits_Spawn(gentity_t *ent)
{
	vg_bl_apply(ent, qfalse);
}

void vg_BotLimits_Choice(gentity_t *ent)
{
	vg_bl_apply(ent, qtrue);
}

qboolean vg_BotLimits_PickRefused(gentity_t *ent, int oldWeapon)
{
	int             limits[VG_BL_COUNT], counts[VG_BL_COUNT];
	clientSession_t *sess;
	int             w;

	if (!vg_bl_active(ent, limits))
	{
		return qfalse;
	}
	sess = &ent->client->sess;
	w    = vg_bl_weapon(sess->latchPlayerWeapon);
	if (w < 0)
	{
		return qfalse;
	}
	vg_bl_count(ent, qtrue, counts);
	if (vg_BotLimits_Free(limits[w], counts[w]))
	{
		return qfalse;
	}
	/* Keep the old weapon if it still belongs to the bot's class and has
	 * room itself, otherwise the SMG. */
	w = vg_bl_weapon(oldWeapon);
	if (!vg_bl_alive(ent->client) || oldWeapon == WP_NONE || sess->latchPlayerType != sess->playerType
	    || (w >= 0 && !vg_BotLimits_Free(limits[w], counts[w])))
	{
		oldWeapon = BG_GetPlayerClassInfo(sess->sessionTeam, sess->latchPlayerType)->classPrimaryWeapons[0].weapon;
	}
	sess->playerWeapon      = (weapon_t)oldWeapon;
	sess->latchPlayerWeapon = (weapon_t)oldWeapon;
	return qtrue;
}
