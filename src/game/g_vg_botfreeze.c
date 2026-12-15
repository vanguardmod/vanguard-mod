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
 * g_vg_botfreeze.c — bot freeze (cvar vg_bot_freeze), the game glue.
 *
 * TEST / PRACTICE feature (owner request 2026-12-13: "bots that do not
 * move and do not shoot", as targets for aim tests). Off by default, so
 * it is harmless on every server; it is not a match setting. Design and
 * the reasons behind every rule: g_vg_botfreeze_core.h (the SDK-free
 * decisions, unit-tested in tests/botfreeze) and docs/ADMIN.md "Bot
 * freeze".
 *
 * Where it hooks in, and why there:
 *   - ClientThink (g_active.c), right after trap_GetUsercmd: every bot
 *     command - Omni-bot's trap_BotUserCommand calls ClientThink
 *     synchronously - passes here before antiwarp, pmove or the
 *     activate handlers see it. Omni-bot keeps running untouched, so
 *     "set vg_bot_freeze 0" resumes normal play at once.
 *   - BotCommand (etbot/g_etbot_interface.cpp): Omni-bot's "kill" for a
 *     bot it thinks is stuck (goal_checkstuck.gm) is dropped while the
 *     bots may not move - otherwise they would kill themselves every
 *     ~5 s.
 *   - ClientInactivityTimer (g_active.c): frozen bots are not idle.
 *   - G_RunFrame (g_main.c): the cvar watcher (announce + log).
 *
 * Bots stay ordinary players otherwise: they take damage, die, get
 * revived, tap out and respawn as always - and a respawned bot is
 * frozen again at once, because the filter runs on every command.
 *
 * Cup servers (vg_fun 0): allowed, like !bot itself. It is server
 * administration that only rcon or an admin with the "bot" permission
 * can switch, every change is announced to all players and logged,
 * and it is off unless someone turns it on.
 */

#include "g_local.h"
#include "bg_vg_i18n.h"
#include "g_vg_botfreeze_core.h"
#include "g_vg_botfreeze.h"
#include "g_vg_mode.h"   /* vg_ModeBlueprint_HoldsPlayers: the countdown hold of Blueprint */

/* The core repeats the engine's button bits so it needs no SDK header;
 * if the engine ever changes one, the build must fail here instead of
 * the filter silently clearing the wrong button. C90 compile-time
 * check: an array of negative size does not compile. */
typedef char vg_bf_bitcheck_t[
	(VG_BF_BUTTON_ATTACK == BUTTON_ATTACK && VG_BF_BUTTON_WALKING == BUTTON_WALKING
	 && VG_BF_BUTTON_SPRINT == BUTTON_SPRINT && VG_BF_BUTTON_ACTIVATE == BUTTON_ACTIVATE
	 && VG_BF_WBUTTON_ATTACK2 == WBUTTON_ATTACK2 && VG_BF_WBUTTON_RELOAD == WBUTTON_RELOAD
	 && VG_BF_WBUTTON_LEANLEFT == WBUTTON_LEANLEFT && VG_BF_WBUTTON_LEANRIGHT == WBUTTON_LEANRIGHT
	 && VG_BF_WBUTTON_PRONE == WBUTTON_PRONE) ? 1 : -1];

/* Per client slot: the core's state (the frozen view of this life) and
 * the enterTime of the client it belongs to - a new client in the same
 * slot (a bot kicked and another added) starts with a clean state even
 * if its spawn count happens to be the same. Module-private and reset
 * on every map start, like the admin system's state caches. */
typedef struct
{
	vg_bf_state_t core;
	int           enterTime;
} vg_bf_slot_t;

static vg_bf_slot_t vg_bf_slots[MAX_CLIENTS];

/* The mask in force and the cvar modification count it was read at. */
static int vg_bf_mask;
static int vg_bf_modCount;

int vg_BotFreeze_Mask(void)
{
	return vg_bf_mask;
}

/* Who changed it, for the server log line when the change did not come
 * from the admin system. */
#define VG_BF_BY_CONSOLE "server console / rcon"

/* Announce and log one change. Announced as a chat line with the ADMIN
 * badge (the same channel as the !bot announcements), translated by
 * every player's cgame (docs/I18N.md); the server log gets the English
 * text plus a fixed "VG_BotFreeze:" line that scripts can grep. */
static void vg_bf_announce(int oldMask, int mask, const char *who)
{
	char        msg[512];
	const char *text;
	int         i;

	if (mask)
	{
		text = who ? vg_Tr("^3bot:^7 Bots frozen (%s) by %s^7", vg_TrStr(vg_BotFreeze_Phrase(mask)), who)
		           : vg_Tr("^3bot:^7 Bots frozen (%s)", vg_TrStr(vg_BotFreeze_Phrase(mask)));
	}
	else
	{
		text = who ? vg_Tr("^3bot:^7 Bot freeze off: bots move and fight normally again (by %s^7)", who)
		           : vg_Tr("^3bot:^7 Bot freeze off: bots move and fight normally again");
	}
	Q_strncpyz(msg, text, sizeof(msg));
	/* The line goes inside chat "...": a quote in a name would end the
	 * argument early (same last line of defence as vg_Admin_Announce). */
	for (i = 0; msg[i]; i++)
	{
		if (msg[i] == '"')
		{
			msg[i] = '\'';
		}
	}
	trap_SendServerCommand(-1, va("chat \"%s\" -1 vgadmin", msg));
	G_LogPrintf("VG_BotFreeze: %d -> %d (%s) by %s\n", oldMask, mask,
	            mask ? vg_BotFreeze_Phrase(mask) : "off", who ? who : VG_BF_BY_CONSOLE);
}

void vg_BotFreeze_Init(void)
{
	/* New map: no client has a frozen view yet (every bot spawns anew),
	 * and slot ownership starts over. */
	memset(vg_bf_slots, 0, sizeof(vg_bf_slots));
	vg_bf_mask     = vg_BotFreeze_Normalize(vg_bot_freeze.integer);
	vg_bf_modCount = vg_bot_freeze.modificationCount;
	/* The cvar keeps its value across maps (not archived: a server
	 * restart clears it). Not announced - no player is connected yet
	 * while the map loads - but logged, so a test session's log shows
	 * the freeze from its first line. */
	if (vg_bf_mask)
	{
		G_LogPrintf("VG_BotFreeze: %d (%s) still on at map start\n", vg_bf_mask, vg_BotFreeze_Phrase(vg_bf_mask));
	}
}

/* Take the cvar's current value; announce when the mask changed. */
static void vg_bf_take(const char *who)
{
	int  mask = vg_BotFreeze_Normalize(vg_bot_freeze.integer);
	char want[8];

	vg_bf_modCount = vg_bot_freeze.modificationCount;
	/* Write a clamped / non-canonical value back ("9" -> "7", "-1" or
	 * "abc" -> "0"), so the cvar always shows what is in force. That
	 * set bumps the modification count again; the next frame then
	 * reads the same mask and stays quiet. */
	Com_sprintf(want, sizeof(want), "%d", mask);
	if (strcmp(vg_bot_freeze.string, want))
	{
		G_Printf("vg_bot_freeze: '%s' is not 0..7, using %d\n", vg_bot_freeze.string, mask);
		trap_Cvar_Set("vg_bot_freeze", want);
	}
	if (mask != vg_bf_mask)
	{
		int old = vg_bf_mask;

		vg_bf_mask = mask;
		vg_bf_announce(old, mask, who);
	}
}

void vg_BotFreeze_Frame(void)
{
	/* G_UpdateCvars (just before this call in G_RunFrame) has read the
	 * cvar; only a new modification count can mean a change. */
	if (vg_bot_freeze.modificationCount != vg_bf_modCount)
	{
		vg_bf_take(NULL);
	}
}

void vg_BotFreeze_Set(int mask, const char *who)
{
	mask = vg_BotFreeze_Normalize(mask);
	trap_Cvar_Set("vg_bot_freeze", va("%d", mask));
	/* Read it back now and announce with the admin's name; the frame
	 * watcher then finds the modification count taken and stays quiet
	 * (no second, nameless announcement). */
	trap_Cvar_Update(&vg_bot_freeze);
	vg_bf_take(who && *who ? who : NULL);
}

/* Alive for the freeze: in a team, not dead / wounded, not in limbo.
 * Dead and wounded bots keep their input so they can tap out, respawn
 * and be revived as always. */
static int vg_bf_alive(const gentity_t *ent)
{
	const gclient_t *cl = ent->client;

	return (cl->sess.sessionTeam == TEAM_AXIS || cl->sess.sessionTeam == TEAM_ALLIES)
	       && cl->ps.pm_type == PM_NORMAL && !(cl->ps.pm_flags & PMF_LIMBO)
	       && cl->ps.stats[STAT_HEALTH] > 0 ? 1 : 0;
}

/* On a gun the stock "use" can release: an emplaced MG42 / AA gun
 * (ent->active with the heavy-weapon slot set), or a tank whose map
 * lets players get off. Cmd_Activate_f takes exactly these two
 * branches for such a player. */
static int vg_bf_mounted(const gentity_t *ent)
{
	const gclient_t *cl = ent->client;

	if (ent->active && cl->ps.persistant[PERS_HWEAPON_USE])
	{
		return 1;
	}
	if ((cl->ps.eFlags & EF_MOUNTEDTANK) && (ent->s.eFlags & EF_MOUNTEDTANK) && ent->tankLink && !level.disableTankExit)
	{
		return 1;
	}
	return 0;
}

void vg_BotFreeze_Usercmd(gentity_t *ent, usercmd_t *cmd)
{
	vg_bf_slot_t *slot;
	vg_bf_in_t    in;
	vg_bf_cmd_t   c;
	vg_bf_out_t   out;
	int           n;

	/* Cheap exits first: the call runs for every command of every
	 * client. Humans are never filtered. */
	if (!vg_bf_mask || !ent->client || !(ent->r.svFlags & SVF_BOT))
	{
		return;
	}
	n = (int)(ent - g_entities);
	if (n < 0 || n >= MAX_CLIENTS)
	{
		return;
	}
	slot = &vg_bf_slots[n];
	if (slot->enterTime != ent->client->pers.enterTime)
	{
		memset(slot, 0, sizeof(*slot));
		slot->enterTime = ent->client->pers.enterTime;
	}

	memset(&in, 0, sizeof(in));
	in.isBot       = 1;
	in.alive       = vg_bf_alive(ent);
	in.prone       = (ent->client->ps.eFlags & EF_PRONE) ? 1 : 0;
	in.mounted     = vg_bf_mounted(ent);
	in.shotPending = (ent->client->ps.weaponDelay > 0 || ent->client->ps.grenadeTimeLeft > 0) ? 1 : 0;
	in.life        = ent->client->ps.persistant[PERS_SPAWN_COUNT];
	/* The view Omni-bot just asked for: its UpdateBotInput sets it with
	 * SetClientViewAngle right before trap_BotUserCommand. */
	VectorCopy(ent->client->ps.viewangles, in.view);
	/* The view of the last frame: ClientEndFrame (and ClientSpawn for a
	 * new life) copy the view into s.apos.trBase unsnapped - what the
	 * other players saw, i.e. the view at the moment the freeze began. */
	VectorCopy(ent->s.apos.trBase, in.lastView);

	c.buttons     = cmd->buttons;
	c.wbuttons    = cmd->wbuttons;
	c.forwardmove = cmd->forwardmove;
	c.rightmove   = cmd->rightmove;
	c.upmove      = cmd->upmove;
	c.doubleTap   = cmd->doubleTap;

	vg_BotFreeze_Filter(vg_bf_mask, &in, &c, &slot->core, &out);
	if (!out.filtered)
	{
		return;
	}

	cmd->buttons     = (byte)c.buttons;
	cmd->wbuttons    = (byte)c.wbuttons;
	cmd->forwardmove = (signed char)c.forwardmove;
	cmd->rightmove   = (signed char)c.rightmove;
	cmd->upmove      = (signed char)c.upmove;
	cmd->doubleTap   = (byte)c.doubleTap;

	if (out.cancelShot)
	{
		/* The shot / throw that was already on its way: with the delay
		 * at 0 and the button released, PM_Weapon's "check for fire"
		 * branch sets the weapon back to ready and idle - no shot, no
		 * ammo or charge used (both are taken only when it fires). */
		ent->client->ps.weaponDelay     = 0;
		ent->client->ps.grenadeTimeLeft = 0;
	}
	if (out.dismount)
	{
		/* The stock dismount ("use" on the gun / tank): puts the bot
		 * back on its feet with the gun's heat and timers saved, as if
		 * it had pressed the key itself. */
		Cmd_Activate_f(ent);
	}
	if (out.setView)
	{
		vec3_t v;

		VectorCopy(out.view, v);
		/* Bot commands carry no angles (Omni-bot's glue zeroes them),
		 * so delta_angles alone decide the view pmove computes. */
		SetClientViewAngle(ent, v);
	}
}

qboolean vg_BotFreeze_ClientActive(gclient_t *client)
{
	gentity_t *ent;

	if (!vg_bf_mask || !client)
	{
		return qfalse;
	}
	ent = &g_entities[client - level.clients];
	if (!ent->client)
	{
		return qfalse;
	}
	return vg_BotFreeze_KeepsActive(vg_bf_mask, (ent->r.svFlags & SVF_BOT) ? 1 : 0, vg_bf_alive(ent)) ? qtrue : qfalse;
}

int vg_BotFreeze_BotCommand(gentity_t *bot, const char *cmd)
{
	/* Blueprint holds every player in place during its 15 s countdown
	 * (vg_BP_PreMove). Omni-bot's stuck check sends "kill" for a bot
	 * that wants to move and has not moved for ~5 s, so a held bot
	 * would kill itself in every countdown: the same refusal as for a
	 * movement freeze of vg_bot_freeze, only while the hold lasts. */
	int mask = vg_bf_mask | (vg_ModeBlueprint_HoldsPlayers() ? VG_BF_MOVE : 0);

	if (!vg_BotFreeze_BlockCommand(mask, cmd))
	{
		return 0;
	}
	/* Only for a living bot: a dead one has nothing to be stuck with,
	 * and Omni-bot's own scripts never "kill" a dead bot anyway. */
	if (!bot || !bot->client || !(bot->r.svFlags & SVF_BOT) || !vg_bf_alive(bot))
	{
		return 0;
	}
	return 1;
}
