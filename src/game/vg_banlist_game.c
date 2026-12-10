/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * vg_banlist_game.c — game glue of the signed global VanguardMod ban
 * list. Contract and key model: vg_banlist.h. On-disk helpers:
 * vg_banlist_io.h. Overview: vg_banlist_game.h.
 *
 * The public mod does NOT download the list. It loads a signed file an
 * operator (or an optional add-on) places on disk and verifies its
 * Ed25519 signature; the signature, not any transport, is the
 * integrity guarantee. Enforcement is self-contained here (format the
 * ban message, refuse at connect, drop listed players) so the ban list
 * depends on no removed anti-cheat module.
 *
 * Cvars:
 *   vg_banlist          1 = enforce the list (default), 0 = off.
 *                       Archived; takes effect within a second.
 *   vg_bl               serverinfo (ROM): serial of the enforced list,
 *                       "none" (no valid list) or "off".
 *   vg_banlist_testroot ONLY in builds configured with
 *                       -DVG_BANLIST_TEST_ROOT=ON (never the release
 *                       workflows): 64 hex chars of an extra TEST root
 *                       key for the headless tests.
 *
 * File (fs_homepath/<fs_game>/vanguardmod/):
 *   banlist.txt     the signed list, byte for byte as the website signed
 *                   it (re-verified at every map start and on refresh)
 *   banlist.serial  the highest serial ever accepted (rollback guard)
 *
 * Console / rcon: vg_banlist_status, vg_banlist_refresh (and
 * "vg_banlist refresh"; see the console commands at the end). "Refresh"
 * re-reads the file from disk — there is no network fetch to trigger.
 */

#include <time.h>

#include "g_local.h"
#include "vg_hash.h"              /* VG_GuidSha256Hex, VG_HexDecode, VG_FormatUtc(Ceil) */
#include "vg_banlist.h"
#include "vg_banlist_io.h"
#include "vg_banlist_game.h"
#include "vg_banlist_keys.h"      /* the compiled-in ROOT public keys   */

/* Where an appeal is filed. Neutral default (the public bans page). */
#define VG_BL_APPEAL_BASE  "https://vanguardmod.com/bans/"

typedef struct
{
	int            inited;

	vmCvar_t       enable;     /* vg_banlist */

	vg_bl_list_t   list;       /* the enforced list (or empty)            */
	char           lastSerial[VG_BL_SERIAL_SIZE]; /* highest ever accepted */

	int            loadedFromDisk;
	int            expiredWarned;
	int            lastEnabled;
	int            nextTick;   /* level.time of the next 1 s housekeeping  */

	char           dir[VG_BLIO_PATH_MAX];
	char           listPath[VG_BLIO_PATH_MAX];
	char           serialPath[VG_BLIO_PATH_MAX];

	vg_bl_rootkey_t roots[VG_BLIO_MAX_ROOTS];
	int            nRoots;
	int            testRoot;   /* 1 = a TEST root is trusted (test build)  */
} vg_blg_state_t;

static vg_blg_state_t s_blg;

static void vg_BlgReload(void);

static unsigned long vg_BlgNow(void)
{
	return (unsigned long)time(NULL);
}

/* ------------------------------------------------------------------ */
/* Serverinfo and texts                                                */
/* ------------------------------------------------------------------ */

static void vg_BlgPublish(void)
{
	const char *v;

	if (!s_blg.enable.integer)
	{
		v = "off";
	}
	else if (VG_Bl_Active(&s_blg.list, vg_BlgNow()))
	{
		v = s_blg.list.serial;
	}
	else
	{
		v = "none";   /* not loaded yet, or expired: nothing is enforced */
	}
	trap_Cvar_Set("vg_bl", v);
}

/* Format the player-visible ban message into out. tier is the file's
 * 'G' (global) or 'T' (temporary) letter; until is the Unix end time
 * (0 = no end). No anti-cheat branding — only the neutral ban wording
 * and the public appeal URL. */
static void vg_BlgBanText(char tier, const char *banId, unsigned long until, char *out, int size)
{
	char when[20];
	int  haveId = (banId && banId[0]) ? 1 : 0;

	if (tier == VG_BL_TIER_GLOBAL)
	{
		Q_strncpyz(out, "Banned from all VanguardMod servers.", size);
	}
	else
	{
		VG_FormatUtcCeil(until, when, sizeof(when));
		Com_sprintf(out, size, "Banned from this server until %s UTC.", when);
	}
	if (haveId)
	{
		Q_strcat(out, size, va(" Ban ID %s. Appeal: %s%s", banId, VG_BL_APPEAL_BASE, banId));
	}
	else
	{
		Q_strcat(out, size, " Ban ID pending. See " VG_BL_APPEAL_BASE);
	}
}

/* "N min ago" / "N h ago" for the status line. */
static void vg_BlgAgo(unsigned long t, char *out, int size)
{
	unsigned long now = vg_BlgNow(), d;

	if (!t)
	{
		Q_strncpyz(out, "never", size);
		return;
	}
	d = now > t ? now - t : 0;
	if (d < 7200)
	{
		Com_sprintf(out, size, "%lu min ago", d / 60);
	}
	else
	{
		Com_sprintf(out, size, "%lu h ago", d / 3600);
	}
}

void VG_Banlist_PrintStatus(void)
{
	char          when[20];
	unsigned long now = vg_BlgNow();

	if (!s_blg.inited)
	{
		G_Printf("^7  Global ban list: not loaded\n");
		return;
	}
	if (!s_blg.enable.integer)
	{
		G_Printf("^7  Global ban list: off (vg_banlist 0) - nothing from the list is enforced\n");
	}
	else if (VG_Bl_Active(&s_blg.list, now))
	{
		VG_FormatUtc(s_blg.list.expires, when, sizeof(when));
		G_Printf("^7  Global ban list: serial %s, %lu entries (expires %s UTC)\n",
		         s_blg.list.serial, s_blg.list.n, when);
	}
	else if (s_blg.list.serial[0])
	{
		G_Printf("^7  Global ban list: ^3expired^7 (serial %s) - not enforced until a fresh "
		         "list is placed on disk\n", s_blg.list.serial);
	}
	else
	{
		G_Printf("^7  Global ban list: not loaded\n");
	}
	G_Printf("^7  Ban list source: %s/banlist.txt (signed; refresh with vg_banlist_refresh)\n",
	         s_blg.dir);
#ifdef VG_BANLIST_TEST_ROOT
	if (s_blg.testRoot)
	{
		G_Printf("^1  Ban list:        TEST BUILD - a test root key is trusted "
		         "(vg_banlist_testroot)\n");
	}
#endif
}

/* ------------------------------------------------------------------ */
/* Lookup and enforcement                                              */
/* ------------------------------------------------------------------ */

/* The live ban entry for a cl_guid, or 0. */
static int vg_BlgLookup(const char *clGuid, vg_bl_entry_t *out)
{
	char                hex[65];
	unsigned char       h[32];
	const vg_bl_entry_t *e;

	if (!s_blg.inited || !s_blg.enable.integer || !s_blg.list.n || !clGuid
	    || VG_GuidSha256Hex(clGuid, hex) != 0 || VG_HexDecode(hex, 64, h, 32) != 0)
	{
		return 0;
	}
	e = VG_Bl_Find(&s_blg.list, h, vg_BlgNow());
	if (!e)
	{
		return 0;
	}
	*out = *e;
	return 1;
}

char *VG_Banlist_ClientConnect(int clientNum, int isBot)
{
	static char   msg[256];
	vg_bl_entry_t e;

	if (isBot || clientNum < 0 || clientNum >= level.maxclients
	    || (g_entities[clientNum].r.svFlags & SVF_BOT))
	{
		return NULL;
	}
	if (!vg_BlgLookup(level.clients[clientNum].pers.cl_guid, &e))
	{
		return NULL;
	}
	vg_BlgBanText(e.tier, e.banId, e.until, msg, sizeof(msg));
	return msg;
}

/* A (re)loaded list: drop everyone already on the server who is on it.
 * Bots are never acted on. */
static void vg_BlgKickListed(void)
{
	int  i, kicked = 0;
	char msg[256];

	for (i = 0; i < level.maxclients; i++)
	{
		gclient_t     *cl = &level.clients[i];
		vg_bl_entry_t e;

		if (cl->pers.connected == CON_DISCONNECTED || (g_entities[i].r.svFlags & SVF_BOT))
		{
			continue;
		}
		if (vg_BlgLookup(cl->pers.cl_guid, &e))
		{
			vg_BlgBanText(e.tier, e.banId, e.until, msg, sizeof(msg));
			trap_DropClient(i, msg, 0);
			kicked++;
		}
	}
	if (kicked)
	{
		G_LogPrintf("VanguardMod: global ban list: removed %d listed player(s)\n", kicked);
	}
}

/* ------------------------------------------------------------------ */
/* Load from disk                                                      */
/* ------------------------------------------------------------------ */

static void vg_BlgPaths(void)
{
	char home[MAX_OSPATH], game[MAX_QPATH];

	/* The mod's own directory in the server's home path, one per game
	 * directory. '/' works as a separator on Windows too. */
	trap_Cvar_VariableStringBuffer("fs_homepath", home, sizeof(home));
	trap_Cvar_VariableStringBuffer("fs_game", game, sizeof(game));
	Com_sprintf(s_blg.dir, sizeof(s_blg.dir), "%s/%s/vanguardmod", home[0] ? home : ".",
	            game[0] ? game : "etmain");
	Com_sprintf(s_blg.listPath, sizeof(s_blg.listPath), "%s/banlist.txt", s_blg.dir);
	Com_sprintf(s_blg.serialPath, sizeof(s_blg.serialPath), "%s/banlist.serial", s_blg.dir);
}

/* The trusted roots: the compiled-in production keys, plus - only in a
 * test build - the key from vg_banlist_testroot. */
static void vg_BlgRoots(void)
{
	int i;

	s_blg.nRoots = 0;
	for (i = 0; i < VG_BL_NUM_ROOTKEYS && s_blg.nRoots < VG_BLIO_MAX_ROOTS; i++)
	{
		s_blg.roots[s_blg.nRoots++] = vg_bl_rootKeys[i];
	}
#ifdef VG_BANLIST_TEST_ROOT
	/* Test builds only (CMake option VG_BANLIST_TEST_ROOT, OFF by
	 * default and never set by the release workflows): lets the headless
	 * test serve lists signed by a throw-away root. The cvar does not
	 * even exist in production builds. */
	{
		char hex[80];

		trap_Cvar_Register(NULL, "vg_banlist_testroot", "", CVAR_INIT);
		trap_Cvar_VariableStringBuffer("vg_banlist_testroot", hex, sizeof(hex));
		if (hex[0] && s_blg.nRoots < VG_BLIO_MAX_ROOTS)
		{
			vg_bl_rootkey_t *r = &s_blg.roots[s_blg.nRoots];

			r->name = "TEST";
			if (strlen(hex) == 64 && VG_HexDecode(hex, 64, r->pub, 32) == 0)
			{
				s_blg.nRoots++;
				s_blg.testRoot = 1;
				G_LogPrintf("VanguardMod: [ALERT] TEST BUILD: the global ban list trusts the test "
				            "root key from vg_banlist_testroot - never run this build in "
				            "production\n");
			}
			else
			{
				G_LogPrintf("VanguardMod: [warn] vg_banlist_testroot is not 64 hex characters "
				            "(32-byte Ed25519 public key)\n");
			}
		}
	}
#endif
}

/* Read + verify the signed file on disk; install it if valid and not a
 * rollback. Logs one line on a problem. */
static void vg_BlgLoadDisk(void)
{
	char          *buf = NULL;
	size_t        len  = 0;
	char          stored[VG_BL_SERIAL_SIZE], err[160], when[20];
	vg_bl_list_t  l;
	int           rc;
	unsigned long now = vg_BlgNow();

	VG_BlIo_ReadSerial(s_blg.serialPath, stored);
	Q_strncpyz(s_blg.lastSerial, stored, sizeof(s_blg.lastSerial));

	rc = VG_BlIo_ReadFile(s_blg.listPath, VG_BL_MAX_BYTES, &buf, &len);
	if (rc == 1)
	{
		return;   /* no file on disk yet (the normal first start) */
	}
	if (rc < 0)
	{
		G_LogPrintf("VanguardMod: [warn] global ban list: %s is unreadable or larger than 4 MiB - "
		            "ignored\n", s_blg.listPath);
		return;
	}
	VG_Bl_Init(&l);
	/* Re-verified in full every load: the file could have been edited or
	 * damaged; only a list that passes every check (roots trusted NOW)
	 * is enforced. */
	rc = VG_Bl_Parse(buf, len, s_blg.roots, s_blg.nRoots, now, &l, err, sizeof(err));
	free(buf);
	if (rc == VG_BL_OK || rc == VG_BL_E_EXPIRED)
	{
		if (VG_Bl_SerialCmp(l.serial, stored) < 0)
		{
			G_LogPrintf("VanguardMod: [warn] global ban list: file serial %s is older than the "
			            "accepted serial %s (rollback) - ignored\n", l.serial, stored);
			VG_Bl_Free(&l);
			return;
		}
		Q_strncpyz(s_blg.lastSerial, l.serial, sizeof(s_blg.lastSerial));
		if (rc == VG_BL_E_EXPIRED)
		{
			VG_FormatUtc(l.expires, when, sizeof(when));
			G_LogPrintf("VanguardMod: [warn] global ban list: file serial %s expired at %s UTC - "
			            "not enforced until a fresh list is placed on disk\n", l.serial, when);
			s_blg.expiredWarned = 1;
		}
		else
		{
			/* Persist the accepted serial so a later older file is caught
			 * as a rollback even across a restart. A write failure is not
			 * fatal (the list is still enforced in memory). */
			char serialLine[VG_BL_SERIAL_SIZE + 2], serr[VG_BLIO_ERR_MAX];

			Com_sprintf(serialLine, sizeof(serialLine), "%s\n", l.serial);
			if (VG_BlIo_WriteAtomic(s_blg.dir, s_blg.serialPath, serialLine, strlen(serialLine),
			                        serr, sizeof(serr)) != 0)
			{
				G_LogPrintf("VanguardMod: [warn] global ban list: serial not persisted: %s\n", serr);
			}
			VG_FormatUtc(l.expires, when, sizeof(when));
			G_LogPrintf("VanguardMod: global ban list serial %s loaded (%lu entries, key %s, "
			            "expires %s UTC)\n", l.serial, l.n, l.keyId, when);
		}
		VG_Bl_Move(&s_blg.list, &l);
		s_blg.loadedFromDisk = 1;
		return;
	}
	VG_Bl_Free(&l);
	G_LogPrintf("VanguardMod: [warn] global ban list: file on disk ignored: %s\n", err);
}

void VG_Banlist_Init(void)
{
	if (s_blg.inited)
	{
		return;
	}
	memset(&s_blg, 0, sizeof(s_blg));
	trap_Cvar_Register(&s_blg.enable, "vg_banlist", "1", CVAR_ARCHIVE);
	trap_Cvar_Register(NULL, "vg_bl", "", CVAR_SERVERINFO | CVAR_ROM);
	VG_Bl_Init(&s_blg.list);
	vg_BlgPaths();
	vg_BlgRoots();
	s_blg.lastEnabled = s_blg.enable.integer;
	s_blg.inited      = 1;
	if (s_blg.enable.integer)
	{
		vg_BlgLoadDisk();
	}
	vg_BlgPublish();
}

void VG_Banlist_Shutdown(void)
{
	VG_Bl_Free(&s_blg.list);
	s_blg.inited = 0;
}

/* ------------------------------------------------------------------ */
/* Housekeeping                                                        */
/* ------------------------------------------------------------------ */

void VG_Banlist_Frame(void)
{
	unsigned long now;

	if (!s_blg.inited)
	{
		return;
	}
	if (level.time < s_blg.nextTick)
	{
		return;
	}
	s_blg.nextTick = level.time + 1000;
	trap_Cvar_Update(&s_blg.enable);
	if (!Q_stricmp(s_blg.enable.string, "refresh"))
	{
		/* "vg_banlist refresh" typed as a command: the engine SETS the
		 * cvar to "refresh" (it resolves the cvar name before the game
		 * sees the line). Restore the value 1 and do what was meant, so
		 * the intuitive spelling works and can never disable the list. */
		trap_Cvar_Set("vg_banlist", "1");
		trap_Cvar_Update(&s_blg.enable);
		s_blg.lastEnabled = 1;
		vg_BlgReload();
		return;
	}
	now = vg_BlgNow();
	if (s_blg.enable.integer != s_blg.lastEnabled)
	{
		s_blg.lastEnabled = s_blg.enable.integer;
		G_LogPrintf("VanguardMod: global ban list %s (vg_banlist %d)\n",
		            s_blg.enable.integer ? "enabled" : "disabled", s_blg.enable.integer);
		if (s_blg.enable.integer && !s_blg.list.serial[0])
		{
			vg_BlgLoadDisk();
		}
		vg_BlgPublish();
		if (s_blg.enable.integer)
		{
			vg_BlgKickListed();   /* players who joined while it was off */
		}
		return;
	}
	if (!s_blg.enable.integer)
	{
		return;
	}
	/* A list that runs out while the server is up: stop enforcing it and
	 * say so once. */
	if (s_blg.list.serial[0] && !VG_Bl_Active(&s_blg.list, now) && !s_blg.expiredWarned)
	{
		s_blg.expiredWarned = 1;
		G_LogPrintf("VanguardMod: [warn] global ban list serial %s expired - not enforced until a "
		            "fresh list is placed on disk\n", s_blg.list.serial);
		vg_BlgPublish();
	}
}

/* ------------------------------------------------------------------ */
/* Console commands                                                    */
/* ------------------------------------------------------------------ */

/* Re-read the signed file from disk (an operator updated it) and drop
 * any listed player who is already here. */
static void vg_BlgReload(void)
{
	if (!s_blg.inited || !s_blg.enable.integer)
	{
		G_Printf("vg_banlist: the global ban list is off (vg_banlist 0)\n");
		return;
	}
	s_blg.expiredWarned = 0;
	vg_BlgLoadDisk();
	vg_BlgPublish();
	vg_BlgKickListed();
	G_Printf("vg_banlist: reloaded from %s/banlist.txt\n", s_blg.dir);
}

void VG_Banlist_StatusCmd(void)
{
	VG_Banlist_PrintStatus();
}

void VG_Banlist_RefreshCmd(void)
{
	vg_BlgReload();
}
