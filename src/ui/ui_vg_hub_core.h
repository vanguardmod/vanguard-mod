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
 * ui_vg_hub_core.h - the SDK-free logic of the "server hub" main menu
 * (src/ui/ui_vg_hub.c): version compare for the update badge, parsing of
 * a getstatus answer, address sanity check, news file lines and the ping
 * queue slot detection. Only <string.h>, no engine calls, so
 * tests/hub/run_tests.sh can build and test it with a plain C compiler.
 */

#ifndef VANGUARD_UI_UI_VG_HUB_CORE_H
#define VANGUARD_UI_UI_VG_HUB_CORE_H

/* "v0.16.0.1": at most four numeric parts are compared. */
#define VG_HUB_VERSION_PARTS 4

/* Parse "v0.16.0", "0.16.0", "v0.7.2.3", "v0.16.0-12-gabc1234" or
 * "v0.16.0-dirty" into out[] (missing parts 0). Anything after the last
 * number (a git describe suffix, "-rc1", a letter like "v0.3.8a") is
 * ignored: the badge only compares release numbers. Returns 1 on
 * success, 0 if the string does not start with a number (after an
 * optional 'v'). */
int vg_HubParseVersion(const char *s, int out[VG_HUB_VERSION_PARTS]);

/* <0, 0, >0 like strcmp, part by part. */
int vg_HubCompareVersion(const int a[VG_HUB_VERSION_PARTS], const int b[VG_HUB_VERSION_PARTS]);

/* 1 if both parse and other is a newer release than mine. A version
 * that does not parse never shows the badge (hide rather than guess). */
int vg_HubIsNewer(const char *mine, const char *other);

/* 1 if addr is safe to put on a console command line and looks like
 * "host:port", "1.2.3.4:27960" or "[::1]:27960": only letters, digits
 * and ". : - _ [ ]", 1..127 characters. The address goes into
 * "ping <addr>" and "connect <addr>"; a ';' or a quote would start a
 * second command, so the check is strict. */
int vg_HubAddressOk(const char *addr);

/* Look up key (case-insensitive, like Info_ValueForKey) in the info
 * part of a getstatus answer "\k\v\k\v...". The search stops at the
 * player list (see vg_HubCountPlayers). Copies the value into out
 * (always terminated) and returns 1, or returns 0 and out = "". */
int vg_HubInfoValue(const char *status, const char *key, char *out, int size);

/* 1 if a getstatus answer comes from a VanguardMod server: its info
 * part carries one of the serverinfo keys only VanguardMod's qagame
 * registers ("vanguard_dev", g_vanguard.c, every release since v0.1;
 * "vg_fun", g_cvars.c). Why: the update badge compares release numbers,
 * and "mod_version" of a server running another mod (ETLegacy's own
 * "legacy" mod reports e.g. "v2.82.1") is not a VanguardMod release -
 * an official-list address that points at such a server (DNS moved,
 * test list, a server between reinstalls) must not show "UPDATE
 * AVAILABLE: v2.82.1". "gamename" cannot tell them apart (both
 * "legacy", MODNAME) and fs_game is not in getstatus. */
int vg_HubIsVanguardStatus(const char *status);

/* Number of player lines in a getstatus answer as the engine stores it
 * (CL_ServerStatusResponse): the info string, one '\', then one
 * "\<score> <ping> \"<name>\"" per player - so the player list starts at
 * the first "\\" pair (info values are never empty: an empty value
 * removes the key). Bots count, like the server browser's "clients". */
int vg_HubCountPlayers(const char *status);

/* Short label for the MODE column: 2 OBJ, 3 SW (stopwatch), 4 CAMP
 * (campaign), 5 LMS, 6 VOTE (map voting), anything else "-". */
const char *vg_HubModeLabel(int gametype);

/* Split one line of changelogs/news.txt (tools/gen_changelogs.py):
 * "<lang>\t<version>\t<title>\t<text>". Works in place (tabs and the
 * line end become '\0'). Returns 1 and the four fields, or 0 for a
 * comment ('#'), an empty or a malformed line. */
int vg_HubSplitNewsLine(char *line, char **lang, char **version, char **title, char **text);

/* Detect the slot "ping <addr>" took in the engine's ping queue.
 * Before/after snapshots of one slot (address string from
 * trap_LAN_GetPing and its time). The command fills a free slot or
 * takes over the oldest one, so the slot is ours if the address
 * changed, or if the same address now shows time 0 (a fresh, unanswered
 * request) where it showed an answer before. A timed-out slot keeps
 * counting up, so a mere time change is not ours. */
int vg_HubPingSlotChanged(const char *beforeAdr, int beforeTime, const char *afterAdr, int afterTime);

/* Map preview (feat/map-preview-fallback, ui_vg_hub.c UI_VgHub_MapShot).
 *
 * A map name that may become part of a file path ("levelshots/<map>",
 * "maps/<map>.bsp"). Map names come from other machines (server info,
 * getstatus answers, demo headers), so only plain names pass: 1 to
 * VG_HUB_MAPNAME_MAX - 1 characters out of A-Z a-z 0-9 _ - . , not
 * starting with '.', no "..". That excludes every path separator,
 * drive letter, colour code and space, i.e. no way out of levelshots/.
 * Upper case is allowed (some servers report "UJE_Goldrush"); pk3
 * lookups ignore case anyway. Returns 1 if the name is safe. */
#define VG_HUB_MAPNAME_MAX 64
int vg_HubMapNameOk(const char *map);

/* The n-th picture name tried for a map's preview, without extension
 * (the renderer tries .png/.tga/.jpg itself; ui_vg_hub.c checks the
 * files): 0 = "levelshots/<map>" (the levelshot every map pk3 should
 * carry, what the stock UI and the loading screen use), 1 =
 * "levelshots/<map>_cc" (the command map: many custom maps ship only
 * this one, it is required for the in-game command map). Returns 0 when
 * n is past the list or the name is not safe (vg_HubMapNameOk). */
#define VG_HUB_MAPSHOT_CANDIDATES 2
int vg_HubMapShotCandidate(const char *map, int n, char *out, int size);

#endif /* VANGUARD_UI_UI_VG_HUB_CORE_H */
