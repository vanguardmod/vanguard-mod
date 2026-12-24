/*
 * SPDX-License-Identifier: GPL-3.0-or-later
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
 * test_vg_house.c - the texts and decisions of the house rules of a server
 * (src/game/g_vg_house_core.c).
 */

#include <stdio.h>
#include <string.h>

#include "g_vg_house_core.h"

static int checks, failed;

static void check(int ok, const char *what)
{
	checks++;
	if (!ok)
	{
		failed++;
		printf("FAILED: %s\n", what);
	}
}

static void testVotes(void)
{
	const char *l = "nextmap=300, map=600 *=60";

	check(vg_HS_VoteBlocked("", "map", 0) == 0 && vg_HS_VoteBlocked(NULL, "map", 0) == 0, "empty list");
	check(vg_HS_VoteBlocked(l, "nextmap", 0) == 300 && vg_HS_VoteBlocked(l, "NextMap", 299) == 1 && vg_HS_VoteBlocked(l, "nextmap", 300) == 0, "named");
	check(vg_HS_VoteBlocked(l, "map", 100) == 500, "a name is not a part of another");
	check(vg_HS_VoteBlocked(l, "kick", 10) == 50 && vg_HS_VoteBlocked(l, "kick", 60) == 0, "star");
	check(vg_HS_VoteBlocked("*=60 kick=0", "kick", 10) == 0, "0 lifts the star");
	check(vg_HS_VoteBlocked("map", "map", 0) == 0 && vg_HS_VoteBlocked("=5", "map", 0) == 0 && vg_HS_VoteBlocked("map=x", "map", 0) == 0, "nonsense blocks nothing");
}

static void testSeconds(void)
{
	check(vg_HS_Seconds("90") == 90 && vg_HS_Seconds("90s") == 90 && vg_HS_Seconds("15m") == 900 && vg_HS_Seconds("3H") == 10800
	      && vg_HS_Seconds("2d") == 172800 && vg_HS_Seconds("1w") == 604800 && vg_HS_Seconds("0") == 0, "times");
	check(vg_HS_Seconds("") == -1 && vg_HS_Seconds("x") == -1 && vg_HS_Seconds("-5") == -1 && vg_HS_Seconds("5x") == -1
	      && vg_HS_Seconds("5mm") == -1 && vg_HS_Seconds("99999999w") == -1 && vg_HS_Seconds(NULL) == -1, "no times");
}

static void testXp(void)
{
	check(vg_HS_XpWarn(1000, "90%") == 900 && vg_HS_XpWarn(1000, "950") == 950 && vg_HS_XpWarn(1000, "-75") == 925 && vg_HS_XpWarn(1000, "-2%") == 980, "warn at");
	check(vg_HS_XpWarn(1000, "0") == 0 && vg_HS_XpWarn(1000, "") == 0 && vg_HS_XpWarn(0, "90%") == 0 && vg_HS_XpWarn(1000, "2000") == 0
	      && vg_HS_XpWarn(1000, "-5000") == 0, "never");
	check(vg_HS_XpWarn(2000000000, "90%") == 1800000000, "no overflow");
}

static void testTeamHits(void)
{
	check(!vg_HS_TeamHits(6.0f, 6.0f, 6, 0), "off");
	check(!vg_HS_TeamHits(5.0f, 5.0f, 6, 50), "too few hits");
	check(vg_HS_TeamHits(6.0f, 6.0f, 6, 50) && vg_HS_TeamHits(5.0f, 10.0f, 6, 50) && !vg_HS_TeamHits(4.9f, 10.0f, 6, 50), "limit");
	check(!vg_HS_TeamHits(0.0f, 0.0f, 0, 50), "no hits at all");
}

static void testList(void)
{
	check(vg_HS_InList("oasis, goldrush radar", "GoldRush") && vg_HS_InList("a b c", "c") && vg_HS_InList("a", "a"), "in");
	check(!vg_HS_InList("oasis2", "oasis") && !vg_HS_InList("", "a") && !vg_HS_InList(NULL, "a") && !vg_HS_InList("a", "") && !vg_HS_InList(" , ,", ","), "out");
}

/* Runs a file and writes down the numbers of the lines that run. */
static void cfg(const char *const *lines, int players, const char *want, int errors)
{
	vg_playercfg_t c;
	char           got[64];
	int            i;

	got[0] = 0;
	vg_HS_CfgBegin(&c, players);
	for (i = 0; lines[i]; i++)
	{
		if (vg_HS_CfgLine(&c, lines[i]))
		{
			sprintf(got + strlen(got), "%d ", i);
		}
	}
	if (strcmp(got, want) || c.errors != errors)
	{
		printf("players %d: got \"%s\" errors %d\n", players, got, c.errors);
	}
	check(!strcmp(got, want) && c.errors == errors, "lines for the players");
}

static void testCfg(void)
{
	static const char *const a[] =
	{
		"set a 0", "// note", "", "[players 0-10]", "set b 1", "[/players]", "set c 1", "[players 11-*]", "  set d 1", "[players 5-6]", "set e 1", "[/players]", "\r", NULL
	};
	static const char *const b[] = { "[players]", "set x 1", "[players 3-x]", "set x 2", "[/players]", "set y 1", "[players 9]", "set z 1", NULL };

	cfg(a, 0, "0 4 6 ", 0);
	cfg(a, 5, "0 4 6 10 ", 0);
	cfg(a, 10, "0 4 6 ", 0);
	cfg(a, 11, "0 6 8 ", 0);
	cfg(a, 64, "0 6 8 ", 0);
	cfg(b, 3, "5 ", 3);   /* a broken head skips its block */
}

static void testMenu(void)
{
	static const char *const bad[] =
	{
		"", "# x | say a", "// x | say a", "no bar", " | say a", "a | ", "a | quit", "a | set x 1", "a | say a;quit", "a | say \"a\"", "a | say $x",
		"a | say 100%", "a | bind x y", "a | !", "a | exec x", "a | sayx", "a | say a\\b", NULL
	};
	vg_smItem_t it;
	char        longLine[400];
	int         i;

	check(vg_HS_MenuLine("  Records  |  !records oasis \r", &it) && !strcmp(it.label, "Records") && !strcmp(it.cmd, "!records oasis"), "admin command");
	check(vg_HS_MenuLine("Next|callvote nextmap", &it) && !strcmp(it.cmd, "callvote nextmap"), "vote");
	check(vg_HS_MenuLine("a\"b;c%d|say hi", &it) && !strcmp(it.label, "a b c d"), "label cleaned");
	for (i = 0; bad[i]; i++)
	{
		if (vg_HS_MenuLine(bad[i], &it))
		{
			printf("accepted: %s\n", bad[i]);
		}
		check(!vg_HS_MenuLine(bad[i], &it), "refused");
	}
	memset(longLine, 'a', sizeof(longLine));
	longLine[sizeof(longLine) - 1] = 0;
	longLine[60]                   = '|';
	check(!vg_HS_MenuLine(longLine, &it), "too long");
}

static const char *letters(void *ctx, char c)
{
	(void)ctx;
	return c == 'h' ? "100" : (c == 'l' ? "a very long place name" : NULL);
}

static void testMore(void)
{
	char t[32];

	check(!vg_HS_NameShort("", 0) && !vg_HS_NameShort("a", 0), "no rule");
	check(vg_HS_NameShort("^1a^2b", 3) && !vg_HS_NameShort("^1a^2bc", 3), "colours do not count");
	check(vg_HS_NameShort("a   b", 3) && vg_HS_NameShort("^7^7^7", 1) && vg_HS_NameShort("", 1), "blanks do not count");
	check(!vg_HS_NameShort("^^", 2) && vg_HS_NameShort("a^", 3), "single carets");

	strcpy(t, "I have [h] HP [x] [ [h");
	vg_HS_Shortcuts(t, sizeof(t), letters, NULL);
	check(!strcmp(t, "I have 100 HP [x] [ [h"), t);
	strcpy(t, "[h][h]");
	vg_HS_Shortcuts(t, sizeof(t), letters, NULL);
	check(!strcmp(t, "100100"), t);
	strcpy(t, "[l] [l] [l] [l]");
	vg_HS_Shortcuts(t, sizeof(t), letters, NULL);
	check(strlen(t) == sizeof(t) - 1 && !strncmp(t, "a very long place name a very l", 31), "cut at the end");

	check(vg_HS_MineCharge(1, 0) && vg_HS_MineCharge(1, 1), "stock: whoever takes it");
	check(!vg_HS_MineCharge(2, 0) && vg_HS_MineCharge(2, 1), "only who threw it");
	check(!vg_HS_MineCharge(0, 0) && !vg_HS_MineCharge(0, 1), "nobody");
}

int main(void)
{
	testVotes();
	testSeconds();
	testXp();
	testTeamHits();
	testList();
	testCfg();
	testMenu();
	testMore();
	printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
