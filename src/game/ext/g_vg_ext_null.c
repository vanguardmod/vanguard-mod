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
 *   - no status output is produced,
 *   - the startup banner is a neutral one: the mod name and version,
 *     the website and the cup/fun mode (since v0.25.0-dev2, see
 *     VG_Ext_PrintStartupBanner below).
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
#include "g_vanguard.h"   /* vg_Fun_ModeString: "cup" / "fun" for the banner */

/*
 * The default startup banner (v0.25.0-dev2).
 *
 * WHY: until the public split the server console opened every map with
 * a big VanguardMod banner. That banner sat in the code an optional
 * add-on now replaces, and the no-op provider printed nothing, so plain
 * servers lost the one line that tells an operator at a glance which
 * mod build is running. This prints a neutral banner instead: the mod
 * name and version, a rule, the website, and the mode the server came
 * up in.
 *
 * It stays a pure DEFAULT: an add-on built with VG_EXTENSION_DIR /
 * VG_EXTENSION_SOURCE (cmake/ETLBuildMod.cmake) replaces this whole
 * file, banner included, so nothing here may be needed by the rest of
 * the mod. It only reads values that exist without any extension:
 *   - ETLEGACY_VERSION_SHORT: inside the mod build this is the mod's own
 *     release tag (cmake/ETLVersion.cmake: git describe or the
 *     VANGUARD_VERSION file), e.g. "v0.25.0-dev2" - the same name the
 *     mod pk3 carries;
 *   - vg_Fun_ModeString(): "cup" or "fun" from the latched vg_fun.
 *     G_InitGame registers the game cvars (G_RegisterCvars) long before
 *     it calls this hook, so vg_fun already holds this map's value.
 *
 * G_Printf, not Com_Printf: the banner goes to the console AND, through
 * the engine, into the server's console log like the other init lines.
 * Plain ASCII and no colour codes, so log readers and panels (e.g. a
 * Pterodactyl console) show it as written. 56 columns wide, the width
 * of the old banner (docs/TESTING.md, "What working looks like").
 */
void VG_Ext_PrintStartupBanner(void)
{
	G_Printf("========================================================\n");
	G_Printf("  VANGUARDMOD %s\n", ETLEGACY_VERSION_SHORT);
	G_Printf("--------------------------------------------------------\n");
	G_Printf("  Info: https://vanguardmod.com\n");
	G_Printf("  Mode: %s\n", vg_Fun_ModeString());
	G_Printf("========================================================\n");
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
