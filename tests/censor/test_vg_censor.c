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


/* Unit test of g_vg_censor_core.c. */

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "g_vg_censor_core.h"

static int s_n, s_bad;

static vg_cen_list_t s_words, s_allow;

/** Filter in with the lists set by lists() and compare. */
static void is(const char *in, const char *want, int tolerant)
{
	char buf[512], first[64];
	int  hits;

	strcpy(buf, in);
	hits = vg_Cen_Filter(buf, &s_words, &s_allow, tolerant, first, sizeof(first));
	s_n++;
	if (strcmp(buf, want) || (hits > 0) != (strcmp(in, want) != 0) || (hits > 0) != (first[0] != 0))
	{
		s_bad++;
		printf("FAIL tolerant=%d \"%s\" -> \"%s\", want \"%s\" (hits %d, first \"%s\")\n", tolerant, in, buf, want, hits, first);
	}
}

static void num(int got, int want, const char *what)
{
	s_n++;
	if (got != want)
	{
		s_bad++;
		printf("FAIL %s: %d, want %d\n", what, got, want);
	}
}

static void lists(const char *bad, const char *allow)
{
	vg_Cen_Parse(bad, &s_words);
	vg_Cen_Parse(allow, &s_allow);
}

int main(void)
{
	char    big[4000], text[600];
	int     i;
	clock_t t0;
	double  ms;

	/* whole words */
	lists("ass, Fuck,shit", "");
	num(s_words.count, 3, "three entries");
	is("you ass", "you ***", 0);
	is("you ASS!", "you ***!", 0);
	is("assassin", "assassin", 0);
	is("assassin", "assassin", 1);
	is("pass the class, bass", "pass the class, bass", 1);
	is("compass assist massive grass", "compass assist massive grass", 1);
	is("a^1s^2s hole", "*^1*^2* hole", 0);      /* colours do not hide it */
	is("a$$", "a$$", 0);                         /* exact mode */
	is("", "", 1);

	/* tolerant */
	is("a$$", "***", 1);
	is("@$$ hat", "@$$ hat", 1);                 /* no real letter: left alone */
	is("a55", "***", 1);
	is("a.s.s", "*****", 1);
	is("a-s_s!", "*****!", 1);
	is("asssss", "******", 1);
	is("a s s", "* * *", 1);
	is("you a s s now", "you * * * now", 1);
	is("as so on", "as so on", 1);
	is("as s", "as s", 1);
	is("was so", "was so", 1);
	is("i a m b a d", "i a m b a d", 1);
	is("$hit happens", "**** happens", 1);
	is("sh1t sh!t 5hit", "**** **** ****", 1);
	is("fuuuuck fvck f.u.c.k", "******* **** *******", 1);
	is("f u c k", "* * * *", 1);
	is("shi tty", "shi tty", 1);
	/* numbers are numbers */
	is("i have 455 hp", "i have 455 hp", 1);
	is("455", "455", 1);
	is("5.5 455 5417", "5.5 455 5417", 1);

	/* stars and question marks */
	lists("*ass*", "class, pass, assassin, grass");
	is("dumbass", "*******", 0);
	is("asshole", "*******", 1);
	is("class pass Assassin grass", "class pass Assassin grass", 1);
	is("^1cl^2ass", "^1cl^2ass", 1);
	is("class, dumbass", "class, *******", 1);
	is("c1a55", "*****", 1);                     /* disguised: not the allowed word */
	lists("fag*, b?tch, *8*8*", "");
	is("faggot fag flag", "****** *** flag", 1);
	is("bitch batch btch", "***** ***** btch", 0);
	is("i 88 you 1488", "i ** you ****", 1);     /* digits in the entry itself */
	is("80", "80", 1);
	lists("go home, *", "");
	num(s_words.count, 1, "a lone star is refused");
	num(s_words.skipped, 1, "and counted");
	is("please go home now", "please ******* now", 0);
	lists("???, *?*", "");
	num(s_words.count, 0, "only wildcards refused");
	lists(" , ,, x ,", "");
	num(s_words.count, 1, "empty entries ignored");
	is("x marks", "* marks", 0);
	is("ax xa", "ax xa", 1);
	lists("^1bad^7", "");
	is("bad", "***", 0);
	/* a non-English letter is part of a word */
	lists("sau", "");
	is("sau\xc3\xa4", "sau\xc3\xa4", 1);
	is("du sau", "du ***", 1);
	/* nothing to do */
	lists("", "");
	is("anything ass", "anything ass", 1);
	num(vg_Cen_Filter(NULL, &s_words, NULL, 1, NULL, 0), 0, "NULL text");

	/* limits */
	lists("abcdefghijklmnopqrstuvwxyzabcd, abcdefghijklmnopqrstuvwxyzabcde", "");
	num(s_words.count, 1, "30 letters fit");
	num(s_words.skipped, 1, "31 do not");
	is("abcdefghijklmnopqrstuvwxyzabcd", "******************************", 1);
	big[0] = '\0';
	for (i = 0; i < 140; i++)
	{
		sprintf(big + strlen(big), "%sword%c%c", i ? "," : "", 'a' + i / 26, 'a' + i % 26);
	}
	lists(big, "");
	num(s_words.count, VG_CEN_MAX_WORDS, "list full");
	num(s_words.skipped, 140 - VG_CEN_MAX_WORDS, "the rest counted");
	is("wordaa", "******", 0);

	/* The worst line for the worst list: patterns that would send a
	 * backtracking matcher into the billions of steps. */
	big[0] = '\0';
	for (i = 0; i < 120; i++)
	{
		sprintf(big + strlen(big), "%s*a*a*a*a*a*a*a*%c", i ? "," : "", 'b' + i % 20);
	}
	lists(big, "");
	for (i = 0; i < 500; i++)
	{
		text[i] = (i & 1) ? '.' : 'a';           /* every "a" is a start */
	}
	text[500] = '\0';
	t0 = clock();
	for (i = 0; i < 20; i++)
	{
		char copy[600];

		strcpy(copy, text);
		vg_Cen_Filter(copy, &s_words, &s_allow, 1, NULL, 0);
	}
	ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC / 20.0;
	printf("worst case: %.2f ms per line\n", ms);
	s_n++;
	if (ms > 100.0)   /* far above a slow CI machine, far below a hang */
	{
		s_bad++;
		printf("FAIL: too slow\n");
	}

	printf("censor: %d checks, %d failed\n", s_n, s_bad);
	return s_bad != 0;
}
