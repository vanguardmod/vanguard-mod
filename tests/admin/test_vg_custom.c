/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * test_vg_custom.c - custom admin commands (g_vg_admin_custom_core.c):
 * file parser, level check and, most important, that no player name or
 * argument can leave its place in the server console line.
 */
#include <stdio.h>
#include <string.h>
#include "g_vg_admin_custom_core.h"

static int fails, total;

static void check(int ok, const char *what)
{
	total++;
	if (!ok)
	{
		fails++;
		printf("FAIL %s\n", what);
	}
}

static vg_acc_file_t f;

static void load(const char *const *l)
{
	vg_Acc_Begin(&f);
	for (; *l; l++)
	{
		vg_Acc_Line(&f, *l);
	}
	vg_Acc_End(&f);
}

int main(void)
{
	static const char *const good[] = {
		"// comment", "", "[command]", "command = Pizza", "exec = cp \"[n] ^7orders pizza\"\r",
		"desc = pizza", "levels = 1 2, 5", "[command]", "  command=hug", "exec = cp \"[n] hugs [1?] [2]\"", "syntax = <player>",
		"levels = 0", NULL
	};
	static const char *const bad[] = {
		"[level]", "x = 1", "[command]", "command = a;b", "exec = x", "[command]", "command = noexec",
		"[command]", "command = dup", "exec = a", "[command]", "command = DUP", "exec = b",
		"[command]", "command = lv", "exec = c", "levels = 1 x", "wrong = 1", "no key", NULL
	};
	vg_acc_vars_t v;
	char          out[VG_ACC_OUT_MAX], tiny[8], big[600];
	int           i;

	load(good);
	check(f.num == 2 && !f.errors, "two commands, no error");
	check(vg_Acc_Find(&f, "PIZZA") == 0 && vg_Acc_Find(&f, "hug") == 1 && vg_Acc_Find(&f, "x") < 0, "find");
	check(vg_Acc_Allowed(&f.cmds[0], 5) && !vg_Acc_Allowed(&f.cmds[0], 3) && vg_Acc_Allowed(&f.cmds[1], 0), "levels");
	check(!strcmp(f.cmds[0].exec, "cp \"[n] ^7orders pizza\""), "exec without the line end");
	check(vg_Acc_WantsPlayer(&f.cmds[1], 1) && !vg_Acc_WantsPlayer(&f.cmds[1], 2), "[1?] needs a player");

	memset(&v, 0, sizeof(v));
	v.name = "wa\";quit;\"hke\n$x\\/*%s";
	v.slot = 3;
	v.argc = 2;
	v.argv[0]   = "[n]";
	v.argv[1]   = "a\"; rconpassword x; \"";
	v.player[0] = "[2]";
	check(vg_Acc_Expand(&f.cmds[1], &v, out, sizeof(out)) == 1, "expand");
	check(!strcmp(out, "cp \"waquithkexs hugs [2] a rconpassword x \""), "no quote, ';' or second expansion from a player");
	for (i = 0; i < 4; i++)
	{
		vg_Acc_Clean(i == 0 ? "a//b" : i == 1 ? "a/*b" : i == 2 ? "\x80\xff\x01z" : "a\r\nb", out, sizeof(out));
		check(!strpbrk(out, "\";\\/*$%\r\n"), "clean");
	}
	check(!vg_Acc_Expand(&f.cmds[1], &v, tiny, sizeof(tiny)) && !tiny[0], "too long: nothing, never half a command");
	v.argc = 0;
	v.player[0] = NULL;
	check(vg_Acc_Expand(&f.cmds[1], &v, out, sizeof(out)) && strstr(out, "hugs  \""), "missing argument is empty");

	load(bad);
	check(f.num == 2 && !strcmp(f.cmds[0].name, "dup") && !strcmp(f.cmds[0].exec, "a") && f.errors >= 7, "bad blocks refused, first of a double wins");
	check(!strncmp(f.firstError, "line 1:", 7), "first error with its line");

	memset(big, 'a', sizeof(big) - 1);
	big[sizeof(big) - 1] = 0;
	vg_Acc_Begin(&f);
	vg_Acc_Line(&f, "[command]");
	vg_Acc_Line(&f, "command = big");
	vg_Acc_Line(&f, big);
	vg_Acc_End(&f);
	check(f.num == 0 && f.errors == 2, "over-long line refused");

	vg_Acc_Begin(&f);
	for (i = 0; i < VG_ACC_MAX + 3; i++)
	{
		sprintf(out, "command = c%d", i);
		vg_Acc_Line(&f, "[command]");
		vg_Acc_Line(&f, out);
		vg_Acc_Line(&f, "exec = x");
	}
	vg_Acc_End(&f);
	check(f.num == VG_ACC_MAX && f.errors == 3, "table limit");

	printf("custom commands: %d checks, %d failed\n", total, fails);
	return fails != 0;
}
