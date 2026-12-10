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
 * test_vg_browser.c - unit tests of the server browser's SDK-free core
 * (src/ui/ui_vg_browser_core.c, design in docs/MAIN_MENU.md "Server
 * browser"): the MOD column (every mod gets a name, never a blank),
 * ping bars, IPv6 detection, ports, the CONNECT TO IP console line (the
 * IPv6 fix "-4" and the injection guard) and the player name copy.
 * Run by tests/hub/run_tests.sh.
 */

#include <stdio.h>
#include <string.h>

#include "ui_vg_browser_core.h"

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

/* owner rule: every mod has a visible name in the MOD column */
static void test_modname(void)
{
	char out[16];

	vg_BrModName("vanguard", out, sizeof(out));
	checkStr(out, "vanguard", "mod: vanguard");
	vg_BrModName("NiTMoD", out, sizeof(out));
	checkStr(out, "nitmod", "mod: lower case");
	vg_BrModName("", out, sizeof(out));
	checkStr(out, "etmain", "mod: empty game is etmain");
	vg_BrModName(NULL, out, sizeof(out));
	checkStr(out, "etmain", "mod: missing game is etmain");
	vg_BrModName("averyveryverylongmodname", out, 6);
	checkStr(out, "avery", "mod: cut to size-1");
	check(vg_BrIsVanguard("vanguard") && vg_BrIsVanguard("VANGUARD"), "vanguard detected, any case");
	check(!vg_BrIsVanguard("legacy") && !vg_BrIsVanguard("") && !vg_BrIsVanguard(NULL), "other mods are not vanguard");
	check(!vg_BrIsVanguard("vanguardx"), "no prefix match");
}

static void test_ping(void)
{
	check(vg_BrPingBars(0) == 0 && vg_BrPingBars(-1) == 0, "no answer: 0 bars");
	check(vg_BrPingBars(1) == 4 && vg_BrPingBars(59) == 4, "below 60: 4 bars");
	check(vg_BrPingBars(60) == 3 && vg_BrPingBars(99) == 3, "60-99: 3 bars");
	check(vg_BrPingBars(100) == 2 && vg_BrPingBars(149) == 2, "100-149: 2 bars");
	check(vg_BrPingBars(150) == 1 && vg_BrPingBars(999) == 1, "150+: 1 bar");
}

static void test_addr(void)
{
	check(vg_BrIsIPv6("[2a01:4f8::1]:27960"), "bracketed IPv6");
	check(vg_BrIsIPv6("2a01:4f8::1"), "bare IPv6");
	check(!vg_BrIsIPv6("1.2.3.4:27960"), "IPv4 is not IPv6");
	check(!vg_BrIsIPv6("fun.vanguardmod.com:27961"), "host name is not IPv6");
	check(vg_BrPort("1.2.3.4:27961") == 27961, "IPv4 port");
	check(vg_BrPort("[::1]:27962") == 27962, "IPv6 port");
	check(vg_BrPort("fun.vanguardmod.com") == 0, "no port");
	check(vg_BrPort("2a01:4f8::1") == 0, "bare IPv6 has no port");
}

static void test_connect(void)
{
	char out[128];

	check(vg_BrConnectLine("fun.vanguardmod.com:27961", out, sizeof(out)), "host name accepted");
	checkStr(out, "connect -4 fun.vanguardmod.com:27961\n", "host name connects over IPv4");
	check(vg_BrConnectLine("  1.2.3.4:27960 ", out, sizeof(out)), "blanks trimmed");
	checkStr(out, "connect -4 1.2.3.4:27960\n", "IPv4 line");
	check(vg_BrConnectLine("[::1]:27960", out, sizeof(out)), "IPv6 accepted");
	checkStr(out, "connect [::1]:27960\n", "IPv6 typed is used as typed");
	check(!vg_BrConnectLine("1.2.3.4;quit", out, sizeof(out)) && !out[0], "';' rejected (second command)");
	check(!vg_BrConnectLine("1.2.3.4\nquit", out, sizeof(out)) && !out[0], "newline rejected");
	check(!vg_BrConnectLine("a b", out, sizeof(out)), "inner blank rejected");
	check(!vg_BrConnectLine("", out, sizeof(out)) && !vg_BrConnectLine("   ", out, sizeof(out)), "empty rejected");
	check(!vg_BrConnectLine(NULL, out, sizeof(out)), "NULL rejected");
	check(!vg_BrConnectLine("fun.vanguardmod.com:27961", out, 10), "too small buffer rejected");
}

static void test_names(void)
{
	char out[32];

	check(vg_BrPlayerName("\"^1Ace\"", out, sizeof(out)) == 5, "quoted name length");
	checkStr(out, "^1Ace", "quotes dropped, colours kept");
	vg_BrPlayerName("Plain", out, sizeof(out));
	checkStr(out, "Plain", "unquoted name");
	vg_BrPlayerName("\"abcdefgh\"", out, 5);
	checkStr(out, "abcd", "cut to size-1");
	vg_BrPlayerName(NULL, out, sizeof(out));
	checkStr(out, "", "NULL gives empty");
}

int main(void)
{
	test_modname();
	test_ping();
	test_addr();
	test_connect();
	test_names();
	printf("%s: %d checks, %d failed\n", fails ? "FAILED" : "all ok", checks, fails);
	return fails ? 1 : 0;
}
