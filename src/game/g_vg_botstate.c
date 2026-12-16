/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */
/**
 * @file g_vg_botstate.c
 * @brief Crash-safe copy of the Omni-bot settings a game mode saved
 *        (backlog fix batch 1).
 *
 * Hide 'n Seek and Zombie switch Omni-bot's team balancing off while
 * they run ("bot balanceteams 0") and keep the operator's old values in
 * a CVAR_TEMP (vg_hns_botstate, vg_zombie_botstate) so they can be
 * restored when the mode ends. A CVAR_TEMP survives map changes but not
 * the server process. Omni-bot itself writes every "bot balanceteams"
 * into its own omni-bot.cfg at once. So when the server was killed in
 * the middle of such a mode (crash, SIGKILL, host restart), the next
 * start read balanceteams 0 from omni-bot.cfg, the mod had forgotten
 * that the 0 was its own, and balancing stayed off for good.
 *
 * Fix: every change of the CVAR_TEMP is mirrored into a small file in
 * the server's mod directory, vgstate/botstate_<mode>_<port>.txt
 * (fs_homepath/<fs_game>/...; the port keeps two servers that share a
 * homepath apart). The file holds exactly the cvar's value; an empty
 * file = nothing saved (the game API has no delete trap). At game init,
 * when the CVAR_TEMP is empty (= a fresh process) but the file is not,
 * the previous process died while the mode managed the bots: the value
 * goes back into the CVAR_TEMP, and the mode's normal bookkeeping does
 * the rest at its next bot check - it restores the old values when the
 * mode is no longer selected, or keeps managing (and restores later)
 * when it still is. Nothing new is decided here; only the lost memory
 * comes back.
 *
 * Only fixed words and integers are stored (the modes format them), and
 * the recovered text goes only into the mode's own cvar, which the mode
 * parses with atoi/sscanf as before.
 */

#include "g_local.h"
#include "g_vg_botstate.h"
#include "bg_vg_mode.h"     /* vg_Mode_BotStateBalance / _DropBalance: both state formats (v0.22.0) */

/* Longest value a mode stores: HnS "want minbots maxbots balance". */
#define VG_BOTSTATE_MAX 64

/**
 * @brief The state file of one mode for this server's port.
 */
static void vg_BotState_Path(char *out, int size, const char *mode)
{
	Com_sprintf(out, size, "vgstate/botstate_%s_%d.txt", mode, trap_Cvar_VariableIntegerValue("net_port"));
}

void vg_BotState_Save(const char *mode, const char *value)
{
	char         path[MAX_QPATH];
	fileHandle_t f;
	int          len = (int)strlen(value);

	vg_BotState_Path(path, sizeof(path), mode);
	if (trap_FS_FOpenFile(path, &f, FS_WRITE) < 0 || !f)
	{
		/* Not fatal: the mode still works, only the crash recovery of
		 * this one change is missing (logged once per change). */
		G_LogPrintf("VG_BotState: cannot write %s\n", path);
		return;
	}
	if (len > 0)
	{
		trap_FS_Write(value, len, f);
	}
	trap_FS_FCloseFile(f);
}

void vg_BotState_Recover(const char *mode, const char *cvarName, const char *current)
{
	char         path[MAX_QPATH];
	char         buf[VG_BOTSTATE_MAX];
	fileHandle_t f;
	int          len, i;

	/* The CVAR_TEMP still holds a value: same process, normal map
	 * change - the cvar is the truth, the file agrees with it. */
	if (current[0])
	{
		return;
	}
	vg_BotState_Path(path, sizeof(path), mode);
	len = trap_FS_FOpenFile(path, &f, FS_READ);
	if (len <= 0 || !f)
	{
		if (f)
		{
			trap_FS_FCloseFile(f);
		}
		return;   /* no file or empty: nothing was saved */
	}
	if (len >= (int)sizeof(buf))
	{
		trap_FS_FCloseFile(f);
		G_LogPrintf("VG_BotState: %s is too long (%d bytes), ignored\n", path, len);
		return;
	}
	trap_FS_Read(buf, len, f);
	trap_FS_FCloseFile(f);
	buf[len] = '\0';
	/* Only digits, '-' and spaces are ever written: anything else is a
	 * hand-edited or broken file, not ours to act on. */
	for (i = 0; i < len; i++)
	{
		if (!(buf[i] == '-' || buf[i] == ' ' || (buf[i] >= '0' && buf[i] <= '9')))
		{
			G_LogPrintf("VG_BotState: %s has unexpected content, ignored\n", path);
			return;
		}
	}
	trap_Cvar_Set(cvarName, buf);
	G_LogPrintf("VG_BotState: recovered %s=\"%s\" from %s (the server stopped while %s managed Omni-bot)\n",
	            cvarName, buf, path, mode);
}

/* g_vg_admin_bot.c: Omni-bot's minbots / maxbots / balanceteams
 * (1 = read, 0 = values unknown, -1 = Omni-bot not running). */
int vg_AdminBot_ReadCounts(int *minBots, int *maxBots, int *balance);

/*
 * Hand-over between modes (found on the OITC rig, v0.22.0): "!mode duel"
 * while One in the Chamber ran logged, in the same second,
 *     VG_Duel: bots saved balance=0
 *     VG_OITC: bots restore balance=1
 * Duel saved the value One in the Chamber had switched off (0) and One
 * in the Chamber then switched balancing back on under the running
 * duel; when the duel ended it "restored" 0 and the operator's 1 was
 * gone for good. The modes therefore hand the saved values over instead
 * of reading Omni-bot's current ones:
 *   1. another mode still holds saved values: take them over and clear
 *      them there, so its restore finds nothing to do;
 *   2. another mode restored its values moments ago: its "bot ..."
 *      commands are only queued (EXEC_APPEND), Omni-bot still reports
 *      what that mode had set - use the queued values.
 *
 * Two state formats take part (bg_vg_mode.h, "HnS format"):
 *   - Duel, Zombie, One in the Chamber: the bare balanceteams value,
 *     through vg_BotState_ManageBalance;
 *   - Hide 'n Seek and Trickjump: "<want> <minbots> <maxbots> <balance>"
 *     (they may also kick the bots: want 0 = minbots / maxbots -1 +
 *     kickall), through vg_BotState_TakeOverCounts / _NoteRestore.
 * The first version of the hand-over (vanguard#174) only knew the bare
 * format, so "!mode oitc" straight from Hide 'n Seek (or Trickjump) still
 * saved the 0 the old mode had set (v0.22.0 follow-up). Rules now:
 *   - a bare-format mode takes only the balance out of an HnS-format
 *     state and leaves VG_BOTSTATE_BAL_HANDED there: the old mode still
 *     restores the bot counts it changed, but leaves balanceteams alone;
 *   - an HnS-format mode takes everything an HnS-format state holds
 *     (and clears it): it restores all of it when it ends. If the old
 *     mode had kicked the bots (want 0) and the new one does not, the
 *     new one puts minbots / maxbots back at once - the old mode's
 *     restore will not run any more;
 *   - from a bare-format state an HnS-format mode takes the balance
 *     (its own minbots / maxbots read from Omni-bot are right: the bare
 *     modes never touch them).
 */
static const struct
{
	const char *mode;
	const char *cvar;
	int        hnsFormat;   /* 1 = "<want> <min> <max> <balance>" (bg_vg_mode.h) */
} s_vg_botBalModes[] =
{
	{ "duel",      "vg_duel_botstate",   0 },
	{ "hns",       "vg_hns_botstate",    1 },
	{ "oitc",      "vg_oitc_botstate",   0 },
	{ "trickjump", "vg_tj_botstate",     1 },
	{ "zombie",    "vg_zombie_botstate", 0 },
};

/* What the last restore queued and when (level.time); -2 = nothing /
 * unknown. Module statics start fresh on every map (the game module
 * reloads). */
static int s_vg_botBalRestored   = -2;
static int s_vg_botMinRestored   = -2;
static int s_vg_botMaxRestored   = -2;
static int s_vg_botBalRestoredAt = 0;

/* A queued restore older than this has run (the console buffer is
 * executed every server frame). */
#define VG_BOTBAL_PENDING_MS 3000

void vg_BotState_NoteRestore(int minBots, int maxBots, int balance)
{
	/* Case 2 of the hand-over note. -2 (unknown / not restored) for a
	 * value the restore left alone. */
	s_vg_botMinRestored   = minBots >= -1 ? minBots : -2;
	s_vg_botMaxRestored   = maxBots >= -1 ? maxBots : -2;
	s_vg_botBalRestored   = balance >= 0 ? balance : -2;
	s_vg_botBalRestoredAt = level.time;
}

/** Is the last noted restore still queued (case 2)? */
static int vg_BotState_RestorePending(void)
{
	return level.time >= s_vg_botBalRestoredAt && level.time - s_vg_botBalRestoredAt < VG_BOTBAL_PENDING_MS
	       && (s_vg_botBalRestored >= 0 || s_vg_botMinRestored >= -1 || s_vg_botMaxRestored >= -1);
}

/** Clear another mode's saved state (cvar and file). */
static void vg_BotState_Clear(int i)
{
	trap_Cvar_Set(s_vg_botBalModes[i].cvar, "");
	vg_BotState_Save(s_vg_botBalModes[i].mode, "");
}

int vg_BotState_TakeOverCounts(const char *cvarName, int takerKicks, int *minBots, int *maxBots, int *balance,
                               const char **fromMode)
{
	char   other[VG_BOTSTATE_MAX];
	int    w, mn, mx, bal;
	size_t i;

	for (i = 0; i < sizeof(s_vg_botBalModes) / sizeof(s_vg_botBalModes[0]); i++)
	{
		if (!Q_stricmp(s_vg_botBalModes[i].cvar, cvarName))
		{
			continue;
		}
		trap_Cvar_VariableStringBuffer(s_vg_botBalModes[i].cvar, other, sizeof(other));
		if (!other[0])
		{
			continue;
		}
		if (s_vg_botBalModes[i].hnsFormat)
		{
			if (!vg_Mode_BotStateCounts(other, &w, &mn, &mx, &bal))
			{
				continue;
			}
			/* The whole state moves; a balance another mode already
			 * took (-3) is "unknown" here. */
			*minBots = mn;
			*maxBots = mx;
			*balance = bal >= 0 ? bal : -2;
			if (w == 0 && !takerKicks)
			{
				/* The old mode kicked the bots (minbots / maxbots -1);
				 * its restore will not run now, so put the counts back
				 * here or the new mode would run without bots. */
				/* maxbots BEFORE minbots (v0.22.0): Omni-bot refuses a minbots
				 * above the current maxbots, and while the bots are kicked
				 * maxbots is -1 - minbots first stayed at -1 for good (seen on
				 * the release rig after Trickjump: no bots came back). */
				if (mx >= -1)
				{
					trap_SendConsoleCommand(EXEC_APPEND, va("bot maxbots %d\n", mx));
				}
				if (mn >= -1)
				{
					trap_SendConsoleCommand(EXEC_APPEND, va("bot minbots %d\n", mn));
				}
			}
		}
		else
		{
			bal = vg_Mode_BotStateBalance(other, 0);
			if (bal == VG_BOTSTATE_BAL_UNKNOWN)
			{
				continue;
			}
			*balance = bal;   /* -1 = unknown when saved, kept as such */
		}
		vg_BotState_Clear((int)i);
		*fromMode = s_vg_botBalModes[i].mode;
		return 1;
	}
	if (vg_BotState_RestorePending())
	{
		if (s_vg_botMinRestored >= -1)
		{
			*minBots = s_vg_botMinRestored;
		}
		if (s_vg_botMaxRestored >= -1)
		{
			*maxBots = s_vg_botMaxRestored;
		}
		if (s_vg_botBalRestored >= 0)
		{
			*balance = s_vg_botBalRestored;
		}
		*fromMode = "";
		return 1;
	}
	return 0;
}

/**
 * @brief Cases 1 and 2 for a bare-format mode (only balanceteams).
 * @return 1 and *bal / *fromMode set ("" = a queued restore), 0 = none
 */
static int vg_BotState_HandOverBalance(const char *cvarName, int *bal, const char **fromMode)
{
	char   other[VG_BOTSTATE_MAX], dropped[VG_BOTSTATE_MAX];
	int    v;
	size_t i;

	for (i = 0; i < sizeof(s_vg_botBalModes) / sizeof(s_vg_botBalModes[0]); i++)
	{
		if (!Q_stricmp(s_vg_botBalModes[i].cvar, cvarName))
		{
			continue;
		}
		trap_Cvar_VariableStringBuffer(s_vg_botBalModes[i].cvar, other, sizeof(other));
		if (!other[0])
		{
			continue;
		}
		v = vg_Mode_BotStateBalance(other, s_vg_botBalModes[i].hnsFormat);
		if (v == VG_BOTSTATE_BAL_UNKNOWN)
		{
			continue;
		}
		if (s_vg_botBalModes[i].hnsFormat)
		{
			/* Hide 'n Seek / Trickjump keep their state (they still
			 * have bot counts to restore); only the balance leaves. */
			if (!vg_Mode_BotStateDropBalance(other, dropped, sizeof(dropped)))
			{
				continue;
			}
			trap_Cvar_Set(s_vg_botBalModes[i].cvar, dropped);
			vg_BotState_Save(s_vg_botBalModes[i].mode, dropped);
		}
		else
		{
			vg_BotState_Clear((int)i);
		}
		*bal      = v;
		*fromMode = s_vg_botBalModes[i].mode;
		return 1;
	}
	if (vg_BotState_RestorePending() && s_vg_botBalRestored >= 0)
	{
		*bal      = s_vg_botBalRestored;
		*fromMode = "";
		return 1;
	}
	return 0;
}

/* Level the balance setting was last repeated in (vg_BotState_NewLevel). */
static int s_vg_botBalLevel = -1;

/**
 * @brief True once per game init (map change or map_restart).
 *
 * Omni-bot reads BalanceTeams, MinBots and MaxBots from its omni-bot.cfg
 * again at every game init. With SaveConfigChanges = 0 (our official
 * servers) a "bot balanceteams 0" is never written there, so it was gone
 * from the second map on while the mode's CVAR_TEMP still said "managed".
 * Omni-bot then moved the bots back two seconds after each round start
 * (found live 2026-12-16: Hide 'n Seek 4 seekers became 2). A mode that is
 * already managing therefore repeats its commands once per level.
 *
 * @param[in,out] lastLevel the caller's own memory, start it with -1
 */
qboolean vg_BotState_NewLevel(int *lastLevel)
{
	if (*lastLevel == level.startTime)
	{
		return qfalse;
	}
	*lastLevel = level.startTime;
	return qtrue;
}

void vg_BotState_ManageBalance(const char *mode, const char *cvarName, int want, const char *logTag)
{
	char       saved[VG_BOTSTATE_MAX];
	int        old = -1, mn, mx, bal = -2, r;
	const char *from = "";

	/* Moved here from 1v1 Duel in v0.22.0 so One in the Chamber shares
	 * it instead of a copy (Duel calls this now too, same log lines).
	 * The CVAR_TEMP is read by name: this file has no vmCvar_t of the
	 * mode, and the call comes at most once a second. */
	trap_Cvar_VariableStringBuffer(cvarName, saved, sizeof(saved));
	if (saved[0])
	{
		old = Q_atoi(saved);
	}
	if (!want && saved[0])
	{
		/* The mode ended (or the process restarted after a crash and
		 * vg_BotState_Recover put the value back): give the operator his
		 * value back. -1 = it was unknown when saved, leave it alone. */
		if (old >= 0)
		{
			trap_SendConsoleCommand(EXEC_APPEND, va("bot balanceteams %d\n", old));
			/* For a mode that starts managing in the same moment (2. in
			 * the hand-over note above). */
			vg_BotState_NoteRestore(-2, -2, old);
		}
		G_LogPrintf("%s: bots restore balance=%d%s\n", logTag, old, old < 0 ? " (unknown value left as it is)" : "");
		trap_Cvar_Set(cvarName, "");
		vg_BotState_Save(mode, "");
		return;
	}
	if (want && saved[0] && vg_BotState_NewLevel(&s_vg_botBalLevel))
	{
		/* Still managing after a map change: say it again, see
		 * vg_BotState_NewLevel. The saved value stays as it is. */
		trap_SendConsoleCommand(EXEC_APPEND, "bot balanceteams 0\n");
		return;
	}
	if (want && !saved[0])
	{
		/* 1. / 2. of the hand-over note (Hide 'n Seek and Trickjump
		 * included since the v0.22.0 follow-up). */
		if (vg_BotState_HandOverBalance(cvarName, &bal, &from))
		{
			trap_Cvar_Set(cvarName, va("%d", bal));
			vg_BotState_Save(mode, va("%d", bal));
			trap_SendConsoleCommand(EXEC_APPEND, "bot balanceteams 0\n");
			if (from[0])
			{
				G_LogPrintf("%s: bots saved balance=%d (taken over from %s)\n", logTag, bal, from);
			}
			else
			{
				G_LogPrintf("%s: bots saved balance=%d (restored by the previous mode a moment ago)\n", logTag, bal);
			}
			return;
		}
		r = vg_AdminBot_ReadCounts(&mn, &mx, &bal);
		if (r < 0)
		{
			return;   /* Omni-bot not running: nothing to manage */
		}
		if (r == 0)
		{
			bal = -1;
		}
		trap_Cvar_Set(cvarName, va("%d", bal));
		vg_BotState_Save(mode, va("%d", bal));
		trap_SendConsoleCommand(EXEC_APPEND, "bot balanceteams 0\n");
		G_LogPrintf("%s: bots saved balance=%d\n", logTag, bal);
	}
}
