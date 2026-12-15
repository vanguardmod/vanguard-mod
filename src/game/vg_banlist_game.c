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
 * The public mod does NOT download the list. It loads a signed file
 * that a fetcher outside the game keeps current (the Pterodactyl egg's
 * start script every 5 minutes, vanguard-tools' banlist/fetch-banlist.sh
 * from cron / a systemd timer, or an operator by hand) and verifies its
 * Ed25519 signature; the signature, not any transport, is the
 * integrity guarantee. Enforcement is self-contained here (format the
 * ban message, refuse at connect, drop listed players) so the ban list
 * depends on no removed anti-cheat module.
 *
 * WHEN THE FILE IS READ: at every map start, on vg_banlist_refresh, and
 * - so a new ban applies within about a minute without a map change -
 * whenever the once-a-minute on-disk re-check (VG_BLG_RECHECK_MS) sees
 * the file's stamp move (VG_BlIo_Stamp: size / times / file id). Every
 * read goes through the same VG_BlIo_Load (verify + VG_Bl_Adopt + the
 * last-good copy), so a broken, missing, replayed (older serial) or
 * stale (expired) file never unbans anyone the enforced list keeps out
 * - while the server runs (memory) and after a map change or restart
 * (banlist.good); after a successful re-read, players on the new list
 * who are already here are dropped with the normal ban message.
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
 *                   it (re-verified at every map start, on refresh and
 *                   within 60 s after it changes on disk)
 *   banlist.serial  the highest serial ever accepted (rollback guard)
 *   banlist.good    the mod's own copy of the last fully valid list,
 *                   used (after full re-verification) only when nothing
 *                   is enforced and banlist.txt is missing / bad / older
 *                   - i.e. after a map change or restart - so a bad file
 *                   from the fetcher can never leave the server without
 *                   its list (VG_BlIo_Load)
 *
 * Console / rcon: vg_banlist_status, vg_banlist_refresh (and
 * "vg_banlist refresh"; see the console commands at the end). "Refresh"
 * re-reads the file from disk at once — there is no network fetch to
 * trigger; without it the change is picked up by the 60 s re-check.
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

/* How often the list file on disk is checked for a change (level.time
 * milliseconds). 60 s: the outside fetchers poll the website every
 * 5 minutes, so a new ban reaches a running server within ~6 minutes
 * worst case, and one stat call a minute costs nothing. Not a cvar on
 * purpose: there is nothing to tune, and vg_banlist_refresh applies a
 * hand-placed file at once anyway. */
#define VG_BLG_RECHECK_MS  60000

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
	int            nextCheck;  /* level.time of the next on-disk re-check  */
	vg_blio_stamp_t stamp;     /* banlist.txt as last read (any outcome)   */

	char           dir[VG_BLIO_PATH_MAX];
	char           listPath[VG_BLIO_PATH_MAX];
	char           serialPath[VG_BLIO_PATH_MAX];
	char           copyPath[VG_BLIO_PATH_MAX];  /* banlist.good (last good list) */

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
	G_Printf("^7  Ban list source: %s/banlist.txt (signed; re-checked every %d s, "
	         "vg_banlist_refresh reads it at once)\n", s_blg.dir, VG_BLG_RECHECK_MS / 1000);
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
	Com_sprintf(s_blg.copyPath, sizeof(s_blg.copyPath), "%s/banlist.good", s_blg.dir);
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

/* Read + verify the signed file on disk and, if VG_Bl_Adopt allows it,
 * make it the enforced list; with nothing enforced (map start, restart)
 * a bad banlist.txt falls back to the verified last-good copy. All
 * decisions are made in VG_BlIo_Load (SDK-free, unit-tested); this
 * function only logs and installs. Logs one line per problem. Returns 1
 * when a list was installed (the caller then drops listed players),
 * else 0 (the enforced list - possibly empty - is left as it was).
 *
 * The file's stamp is taken BEFORE reading: if the fetcher replaces the
 * file while we read it, the next 60 s re-check sees a newer stamp and
 * reads again, so an update can never be missed (at worst a file is
 * read twice). The stamp is recorded for every outcome, so a broken
 * file is reported once, not every minute. */
static int vg_BlgLoadDisk(void)
{
	char           stored[VG_BL_SERIAL_SIZE], when[20];
	vg_bl_list_t   l;
	vg_blio_load_t res;
	unsigned long  now = vg_BlgNow();

	VG_BlIo_Stamp(s_blg.listPath, &s_blg.stamp);
	VG_BlIo_ReadSerial(s_blg.serialPath, stored);
	/* lastSerial = the highest serial accepted so far: the persisted one
	 * or, if writing banlist.serial failed earlier, the one in memory. */
	if (VG_Bl_SerialCmp(s_blg.list.serial, stored) > 0)
	{
		Q_strncpyz(s_blg.lastSerial, s_blg.list.serial, sizeof(s_blg.lastSerial));
	}
	else
	{
		Q_strncpyz(s_blg.lastSerial, stored, sizeof(s_blg.lastSerial));
	}

	VG_Bl_Init(&l);
	VG_BlIo_Load(s_blg.dir, s_blg.listPath, s_blg.copyPath, s_blg.roots, s_blg.nRoots, now, stored,
	             &s_blg.list, &l, &res);

	/* One line about banlist.txt itself when it was not taken. A missing
	 * file is silent: the normal first start, or the fetcher has not
	 * written one yet (and a list already enforced stays enforced). */
	switch (res.mainAdopt)
	{
	case VG_BLIO_UNREADABLE:
		G_LogPrintf("VanguardMod: [warn] global ban list: %s is unreadable or larger than 4 MiB - "
		            "ignored\n", s_blg.listPath);
		break;
	case VG_BL_ADOPT_INVALID:
		G_LogPrintf("VanguardMod: [warn] global ban list: file on disk ignored: %s\n", res.err);
		break;
	case VG_BL_ADOPT_ROLLBACK:
		G_LogPrintf("VanguardMod: [warn] global ban list: file serial %s is older than the "
		            "accepted serial %s (rollback) - ignored\n", res.mainSerial, s_blg.lastSerial);
		break;
	case VG_BL_ADOPT_STALE:
		VG_FormatUtc(res.mainExpires, when, sizeof(when));
		G_LogPrintf("VanguardMod: [warn] global ban list: file serial %s expired at %s UTC - "
		            "keeping the enforced serial %s until it expires\n", res.mainSerial, when,
		            s_blg.list.serial);
		break;
	default:
		break;
	}
	if (res.copyFailed)
	{
		/* Not fatal: the list is enforced; only the map-change fallback
		 * has to wait for the next successful copy. */
		G_LogPrintf("VanguardMod: [warn] global ban list: last-good copy not saved: %s\n",
		            res.copyErr);
	}
	if (!res.install)
	{
		VG_Bl_Free(&l);
		return 0;
	}
	if (res.fromCopy)
	{
		if (res.mainAdopt == VG_BL_ADOPT_INSTALL)
		{
			/* banlist.txt verified but is expired (otherwise it would have
			 * been installed itself): say why it was passed over. */
			VG_FormatUtc(res.mainExpires, when, sizeof(when));
			G_LogPrintf("VanguardMod: [warn] global ban list: file serial %s expired at %s UTC - "
			            "ignored\n", res.mainSerial, when);
		}
		G_LogPrintf("VanguardMod: global ban list: using the last good copy %s (serial %s) until "
		            "a valid banlist.txt arrives\n", s_blg.copyPath, l.serial);
	}

	Q_strncpyz(s_blg.lastSerial, l.serial, sizeof(s_blg.lastSerial));
	if (res.installRc == VG_BL_E_EXPIRED)
	{
		/* Only reached when nothing is enforced anyway (VG_Bl_Adopt). */
		VG_FormatUtc(l.expires, when, sizeof(when));
		G_LogPrintf("VanguardMod: [warn] global ban list: file serial %s expired at %s UTC - "
		            "not enforced until a fresh list is placed on disk\n", l.serial, when);
		s_blg.expiredWarned = 1;
	}
	else
	{
		/* Persist the accepted serial so a later older file is caught
		 * as a rollback even across a restart. A write failure is not
		 * fatal (the list is still enforced in memory, and VG_Bl_Adopt
		 * also compares against the serial in memory). */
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
		/* A fresh, active list: its own expiry is worth one new warning. */
		s_blg.expiredWarned = 0;
	}
	VG_Bl_Move(&s_blg.list, &l);
	s_blg.loadedFromDisk = 1;
	return 1;
}

/* The once-a-minute on-disk re-check (VG_Banlist_Frame). One stat call;
 * only when the stamp moved is the file read, verified and - if
 * VG_Bl_Adopt allows it - installed, and then everyone already on the
 * server who is on the new list is dropped with the normal ban message.
 * This is what makes a ban the website issued reach a running server
 * within minutes, without a map change or an rcon command. */
static void vg_BlgRecheck(void)
{
	vg_blio_stamp_t now;

	VG_BlIo_Stamp(s_blg.listPath, &now);
	if (VG_BlIo_StampSame(&now, &s_blg.stamp))
	{
		return;   /* unchanged: the common case, nothing else is done */
	}
	if (!now.exists)
	{
		/* The file went away (operator cleanup, a broken fetcher). Keep
		 * enforcing what we have; remember the state so this is logged
		 * once, and a file that comes back is read at the next check. */
		s_blg.stamp = now;
		if (s_blg.list.serial[0])
		{
			G_LogPrintf("VanguardMod: [warn] global ban list: %s is gone - still enforcing serial "
			            "%s\n", s_blg.listPath, s_blg.list.serial);
		}
		return;
	}
	G_LogPrintf("VanguardMod: global ban list file changed on disk - verifying\n");
	if (vg_BlgLoadDisk())
	{
		vg_BlgPublish();
		vg_BlgKickListed();
	}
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
		/* No kick pass here: every client - also one carried over from
		 * the previous map - passes the ClientConnect gate after
		 * G_InitGame, which refuses listed players. */
		(void)vg_BlgLoadDisk();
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
			(void)vg_BlgLoadDisk();   /* the kick pass follows below anyway */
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
	/* The on-disk re-check, once every VG_BLG_RECHECK_MS. nextCheck
	 * starts at 0, so the first check runs on the first housekeeping
	 * tick of a map; it finds the stamp Init just recorded and does
	 * nothing. level.time restarts with every map, together with this
	 * state (VG_Banlist_Init), so the comparison never wraps. */
	if (level.time >= s_blg.nextCheck)
	{
		s_blg.nextCheck = level.time + VG_BLG_RECHECK_MS;
		vg_BlgRecheck();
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
	(void)vg_BlgLoadDisk();   /* same verify + adoption rule as the re-check */
	vg_BlgPublish();
	vg_BlgKickListed();
	/* The manual refresh also restarts the 60 s re-check window: the file
	 * was just read, its stamp is current. */
	s_blg.nextCheck = level.time + VG_BLG_RECHECK_MS;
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
