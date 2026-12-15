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
 * test_vg_hub.c - pins the SDK-free part of the server hub main menu
 * (src/ui/ui_vg_hub_core.c): the update badge's version compare, the
 * getstatus parsing (info keys, player count), the address check that
 * guards the console command line, the news file format and the ping
 * queue slot detection. Run by run_tests.sh.
 */

#include <stdio.h>
#include <string.h>

#include "ui_vg_hub_core.h"

static int fails  = 0;
static int checks = 0;

static void check(int cond, const char *what)
{
	checks++;
	printf("%s %s\n", cond ? "ok  " : "FAIL", what);
	if (!cond)
	{
		fails++;
	}
}

static void checkStr(const char *got, const char *want, const char *what)
{
	checks++;
	if (!strcmp(got, want))
	{
		printf("ok   %s\n", what);
	}
	else
	{
		printf("FAIL %s: got \"%s\", want \"%s\"\n", what, got, want);
		fails++;
	}
}

static void test_versions(void)
{
	int v[VG_HUB_VERSION_PARTS];

	check(vg_HubParseVersion("v0.16.0", v) && v[0] == 0 && v[1] == 16 && v[2] == 0 && v[3] == 0, "parse v0.16.0");
	check(vg_HubParseVersion("0.7.2.3", v) && v[1] == 7 && v[2] == 2 && v[3] == 3, "parse without v, four parts");
	check(vg_HubParseVersion("v0.16.0-12-gabc1234", v) && v[1] == 16 && v[2] == 0 && v[3] == 0, "git describe suffix ignored");
	check(vg_HubParseVersion("v0.16.0-dirty", v) && v[1] == 16, "dirty suffix ignored");
	check(vg_HubParseVersion("v0.3.8a", v) && v[2] == 8, "letter suffix ignored");
	check(vg_HubParseVersion("v1.2", v) && v[0] == 1 && v[1] == 2 && v[2] == 0, "missing parts are 0");
	check(!vg_HubParseVersion("vanguard", v), "no number: refused");
	check(!vg_HubParseVersion("", v), "empty: refused");
	check(!vg_HubParseVersion(NULL, v), "NULL: refused");
	check(vg_HubParseVersion("2.83.2 linux", v) && v[0] == 2 && v[2] == 2, "trailing text after the numbers ignored");

	check(vg_HubIsNewer("v0.16.0", "v0.16.1"), "patch newer");
	check(vg_HubIsNewer("v0.9.0", "v0.10.0"), "numeric, not alphabetic (0.10 > 0.9)");
	check(vg_HubIsNewer("v0.16.0", "v1.0.0"), "major newer");
	check(vg_HubIsNewer("v0.7.2", "v0.7.2.1"), "hotfix part newer");
	check(!vg_HubIsNewer("v0.16.0", "v0.16.0"), "same version: no badge");
	check(!vg_HubIsNewer("v0.16.0-4-gabc", "v0.16.0"), "dev build of the same release: no badge");
	check(!vg_HubIsNewer("v0.18.0-12-gd4b414c", "v0.18.0"), "dev build after the latest release: no badge");
	check(!vg_HubIsNewer("v0.17.0", "v0.16.0"), "server older than client: no badge");
	check(!vg_HubIsNewer("v0.16.0", "garbage"), "unparsable server version: no badge");
	check(!vg_HubIsNewer("weird", "v0.17.0"), "unparsable own version: no badge");
}

static void test_addresses(void)
{
	check(vg_HubAddressOk("fun.vanguardmod.com:27961"), "host:port ok");
	check(vg_HubAddressOk("127.0.0.1:27960"), "ipv4 ok");
	check(vg_HubAddressOk("[::1]:27960"), "ipv6 ok");
	check(vg_HubAddressOk("my_server-1.example:1"), "dash and underscore ok");
	check(!vg_HubAddressOk(""), "empty refused (= coming soon)");
	check(!vg_HubAddressOk(NULL), "NULL refused");
	check(!vg_HubAddressOk("a.b:1;quit"), "';' refused (second console command)");
	check(!vg_HubAddressOk("a.b:1 +set"), "space refused");
	check(!vg_HubAddressOk("\"a.b\""), "quote refused");
	check(!vg_HubAddressOk("a\nb"), "newline refused");
	{
		char longAddr[200];

		memset(longAddr, 'a', sizeof(longAddr) - 1);
		longAddr[sizeof(longAddr) - 1] = '\0';
		check(!vg_HubAddressOk(longAddr), "too long refused");
	}
}

static void test_status(void)
{
	/* exactly what CL_ServerStatusResponse stores: info, "\", then one
	 * "\<line>" per player */
	const char *two   = "\\sv_hostname\\Fun\\mapname\\oasis\\sv_maxclients\\20\\sv_privateClients\\4\\g_gametype\\2\\mod_version\\v0.16.0\\"
	                    "\\0 0 \"[BOT]Alpha\"\\12 48 \"VGTester\"";
	const char *none  = "\\sv_hostname\\Empty\\mapname\\supply\\";
	const char *latest = "\\mod_version\\v0.16.0\\vg_latest\\v0.17.0\\";
	char       val[64];

	check(vg_HubCountPlayers(two) == 2, "two player lines");
	check(vg_HubCountPlayers(none) == 0, "no players");
	check(vg_HubCountPlayers("") == 0 && vg_HubCountPlayers(NULL) == 0, "empty / NULL status");

	check(vg_HubInfoValue(two, "mapname", val, sizeof(val)), "mapname found");
	checkStr(val, "oasis", "mapname value");
	check(vg_HubInfoValue(two, "SV_PRIVATECLIENTS", val, sizeof(val)), "key lookup ignores case");
	checkStr(val, "4", "private clients value");
	check(vg_HubInfoValue(two, "mod_version", val, sizeof(val)), "last info key found");
	checkStr(val, "v0.16.0", "mod_version value");
	check(!vg_HubInfoValue(two, "VGTester", val, sizeof(val)) && !val[0], "player list is not searched");
	check(!vg_HubInfoValue(two, "map", val, sizeof(val)), "prefix of a key is not the key");
	check(vg_HubInfoValue(none, "mapname", val, sizeof(val)), "key before the trailing separator");
	checkStr(val, "supply", "value before the trailing separator");
	check(vg_HubInfoValue(latest, "vg_latest", val, sizeof(val)), "vg_latest found");
	checkStr(val, "v0.17.0", "vg_latest value");
	check(vg_HubInfoValue(two, "sv_hostname", val, 3), "small buffer");
	checkStr(val, "Fu", "value cut to the buffer");

	/* update badge source: only VanguardMod servers count. The legacy
	 * line is the real getstatus of a public ETLegacy server (legacy mod
	 * 2.82.1) that made the hub show "UPDATE AVAILABLE: v2.82.1". */
	{
		const char *legacy = "\\gamename\\legacy\\mod_url\\www.etlegacy.com\\mod_version\\v2.82.1\\"
		                     "\\0 0 \"[BOT]Alpha\"";
		const char *vgFun  = "\\vg_fun\\1\\mod_version\\v0.18.0\\";
		const char *inList = "\\mod_version\\v2.82.1\\\\0 0 \"vanguard_dev\"";

		check(!vg_HubIsVanguardStatus(legacy), "legacy mod server is not VanguardMod");
		/* v0.25.0: the "vanguard_dev" key no longer marks a VanguardMod
		 * server (that cvar was a dev function and is gone from stable);
		 * vg_fun, which every VanguardMod server sends, is the marker. */
		check(vg_HubIsVanguardStatus(vgFun), "vg_fun marks VanguardMod");
		check(!vg_HubIsVanguardStatus(inList), "a player named like the key does not count");
		check(!vg_HubIsVanguardStatus("") && !vg_HubIsVanguardStatus(NULL), "empty / NULL status");
	}

	checkStr(vg_HubModeLabel(2), "OBJ", "gametype 2");
	checkStr(vg_HubModeLabel(3), "SW", "gametype 3");
	checkStr(vg_HubModeLabel(4), "CAMP", "gametype 4");
	checkStr(vg_HubModeLabel(5), "LMS", "gametype 5");
	checkStr(vg_HubModeLabel(6), "VOTE", "gametype 6");
	checkStr(vg_HubModeLabel(99), "-", "unknown gametype");
}

static void test_news(void)
{
	char line1[] = "en\tv0.16.0\tHide 'n Seek\tHiders get a head start.\n";
	char line2[] = "de\tv0.16.0\tVerstecken\tText\r\n";
	char bad1[]  = "# comment";
	char bad2[]  = "en\tv0.16.0\tonly three";
	char bad3[]  = "en\tv1\tt\tx\textra";
	char bad4[]  = "";
	char *l, *v, *t, *x;

	check(vg_HubSplitNewsLine(line1, &l, &v, &t, &x), "news line splits");
	checkStr(l, "en", "lang");
	checkStr(v, "v0.16.0", "version");
	checkStr(t, "Hide 'n Seek", "title");
	checkStr(x, "Hiders get a head start.", "text without line end");
	check(vg_HubSplitNewsLine(line2, &l, &v, &t, &x), "CRLF line splits");
	checkStr(x, "Text", "CRLF stripped");
	check(!vg_HubSplitNewsLine(bad1, &l, &v, &t, &x), "comment skipped");
	check(!vg_HubSplitNewsLine(bad2, &l, &v, &t, &x), "three fields refused");
	check(!vg_HubSplitNewsLine(bad3, &l, &v, &t, &x), "five fields refused");
	check(!vg_HubSplitNewsLine(bad4, &l, &v, &t, &x), "empty line skipped");
}

static void test_pingslot(void)
{
	check(vg_HubPingSlotChanged("", 0, "1.2.3.4:27961", 0), "free slot taken");
	check(vg_HubPingSlotChanged("5.6.7.8:27960", 33, "1.2.3.4:27961", 0), "other server's slot taken over");
	check(vg_HubPingSlotChanged("1.2.3.4:27961", 41, "1.2.3.4:27961", 0), "same address, answered -> fresh request");
	check(!vg_HubPingSlotChanged("1.2.3.4:27961", 41, "1.2.3.4:27961", 41), "untouched slot");
	check(!vg_HubPingSlotChanged("1.2.3.4:27961", 812, "1.2.3.4:27961", 813), "timed-out slot counting up is not ours");
	check(!vg_HubPingSlotChanged("1.2.3.4:27961", 0, "1.2.3.4:27961", 0), "pending slot unchanged");
	check(!vg_HubPingSlotChanged("1.2.3.4:27961", 12, "", 0), "cleared slot is not ours");
}

/* map preview names: only plain map names reach the filesystem */
static void test_mapshot(void)
{
	char buf[96];
	char longName[80];
	int  i;

	check(vg_HubMapNameOk("oasis"), "stock map ok");
	check(vg_HubMapNameOk("uje_goldrush"), "custom map ok");
	check(vg_HubMapNameOk("UJE_Goldrush"), "upper case ok");
	check(vg_HubMapNameOk("sw_battery-b2.1"), "dash, dot, digits ok");
	check(!vg_HubMapNameOk(""), "empty refused");
	check(!vg_HubMapNameOk(NULL), "NULL refused");
	check(!vg_HubMapNameOk("../../etkey"), "traversal refused");
	check(!vg_HubMapNameOk("a..b"), "double dot refused");
	check(!vg_HubMapNameOk(".hidden"), "leading dot refused");
	check(!vg_HubMapNameOk("maps/oasis"), "slash refused");
	check(!vg_HubMapNameOk("maps\\oasis"), "backslash refused");
	check(!vg_HubMapNameOk("c:oasis"), "colon refused");
	check(!vg_HubMapNameOk("^1oasis"), "colour code refused");
	check(!vg_HubMapNameOk("my map"), "space refused");
	for (i = 0; i < 64; i++)
	{
		longName[i] = 'a';
	}
	longName[64] = '\0';
	check(!vg_HubMapNameOk(longName), "64+ chars refused");
	longName[63] = '\0';
	check(vg_HubMapNameOk(longName), "63 chars ok");

	check(vg_HubMapShotCandidate("oasis", 0, buf, sizeof(buf)), "candidate 0");
	checkStr(buf, "levelshots/oasis", "levelshot name");
	check(vg_HubMapShotCandidate("uje_goldrush", 1, buf, sizeof(buf)), "candidate 1");
	checkStr(buf, "levelshots/uje_goldrush_cc", "command map name");
	check(!vg_HubMapShotCandidate("oasis", 2, buf, sizeof(buf)), "no third candidate");
	checkStr(buf, "", "cleared past the list");
	check(!vg_HubMapShotCandidate("../x", 0, buf, sizeof(buf)), "unsafe name gives no candidate");
	check(!vg_HubMapShotCandidate("oasis", 0, buf, 16), "too small buffer refused");
	check(vg_HubMapShotCandidate("oasis", 0, buf, 17), "exact fit ok");
	checkStr(buf, "levelshots/oasis", "exact fit content");
}

int main(void)
{
	test_versions();
	test_addresses();
	test_status();
	test_news();
	test_pingslot();
	test_mapshot();
	printf("%s: %d checks, %d failed\n", fails ? "FAILED" : "all ok", checks, fails);
	return fails ? 1 : 0;
}
