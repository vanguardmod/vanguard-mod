/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke <info@wahke.lu> (https://wahke.lu)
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
 * g_vg_ext_null.c — the neutral no-op VanguardMod extension provider.
 *
 * This is the default implementation of the VG_Ext_* hook ABI declared
 * in g_vg_ext.h and the ONLY one shipped in this GPL tree. Every hook
 * does nothing; the game runs exactly as if no extension were present:
 *   - ClientConnect is always accepted (returns NULL),
 *   - every entity stays visible (SnapshotFilter returns qtrue),
 *   - no server-console command is claimed (ConsoleCommand qfalse),
 *   - no banner or status output is produced.
 *
 * WHY a separate file (not empty inline stubs): the extension boundary
 * is selectable at build time. A separate add-on can replace THIS file
 * with its own VG_Ext_* implementation by configuring the mod with
 * VG_EXTENSION_DIR / VG_EXTENSION_SOURCE (see cmake/ETLBuildMod.cmake).
 * Keeping the no-op in its own translation unit makes that swap a clean
 * one-file substitution and keeps the GPL tree free of any provider
 * logic. The (void) casts silence unused-parameter warnings under the
 * project's warning flags while documenting that the argument is
 * deliberately ignored.
 *
 * SDK note: compiled into qagame only (server side). Needs g_local.h
 * for the game types in the hook signatures.
 */

#include "g_local.h"
#include "g_vg_ext.h"

void VG_Ext_PrintStartupBanner(void)
{
	/* No extension linked: print nothing. */
}

void VG_Ext_Init(int levelTime, int restart)
{
	(void)levelTime;
	(void)restart;
}

void VG_Ext_Shutdown(int restart)
{
	(void)restart;
}

void VG_Ext_Frame(int levelTime)
{
	(void)levelTime;
}

void VG_Ext_RoundEnd(void)
{
}

void VG_Ext_Usercmd(gentity_t *ent, const usercmd_t *ucmd)
{
	(void)ent;
	(void)ucmd;
}

char *VG_Ext_ClientConnect(int clientNum, const char *userinfo, qboolean firstTime,
                           qboolean isBot)
{
	(void)clientNum;
	(void)userinfo;
	(void)firstTime;
	(void)isBot;
	return NULL;    /* accept: the no-op provider never rejects a client */
}

void VG_Ext_ClientSessionStart(int clientNum, qboolean firstTime, qboolean isBot)
{
	(void)clientNum;
	(void)firstTime;
	(void)isBot;
}

void VG_Ext_ClientBegin(int clientNum)
{
	(void)clientNum;
}

void VG_Ext_ClientUserinfoChanged(int clientNum, const char *userinfo)
{
	(void)clientNum;
	(void)userinfo;
}

void VG_Ext_ClientDisconnect(int clientNum)
{
	(void)clientNum;
}

void VG_Ext_ClientCommand(int clientNum, const char *cmd)
{
	(void)clientNum;
	(void)cmd;
}

void VG_Ext_WeaponFire(gentity_t *ent, const vec3_t muzzle)
{
	(void)ent;
	(void)muzzle;
}

void VG_Ext_Damage(gentity_t *targ, gentity_t *attacker, meansOfDeath_t mod, int damage,
                   hitRegion_t hr)
{
	(void)targ;
	(void)attacker;
	(void)mod;
	(void)damage;
	(void)hr;
}

qboolean VG_Ext_ConsoleCommand(const char *cmd)
{
	(void)cmd;
	return qfalse;    /* not handled: let the caller return "unknown command" */
}

qboolean VG_Ext_SnapshotFilter(int entityNum, int clientNum)
{
	(void)entityNum;
	(void)clientNum;
	return qtrue;    /* always visible: the no-op provider vetoes nothing */
}

void VG_Ext_PrintStatus(void)
{
	/* No extension linked: print nothing. */
}
