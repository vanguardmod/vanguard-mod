/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version. See <https://www.gnu.org/licenses/>.
 *
 * g_vg_admin_custom.c - custom admin commands (v0.25.8), game glue.
 *
 * The operator writes his own "!" commands into vg_admincmds.cfg
 * (docs/ADMIN.md "Custom commands"). A command has a name, one server
 * console line (exec) and the admin levels that may use it. Parser and
 * safe expansion: g_vg_admin_custom_core.c.
 *
 * Built-in commands always win: a custom "kick" is reported at load
 * time and ignored, so the file can never replace a protected command.
 * Everything a player can influence (his name, his arguments) goes
 * through vg_Acc_Clean before it reaches the console.
 */

#include "g_vg_admin_local.h"
#include "g_vg_admin_custom_core.h"

#define VG_ACC_FILE "vg_admincmds.cfg"

static vg_acc_file_t s_acc;

/* Written once when the file is missing, so the operator finds a
 * working example. Every line is a comment: nothing is active. */
static const char *const s_accExample[] =
{
	"// VanguardMod: your own admin commands. Load changes with !readconfig.",
	"// Eigene Admin-Befehle. Aenderungen laden mit !readconfig.",
	"//",
	"// exec   = one server console line / eine Zeile fuer die Serverkonsole",
	"// levels = admin levels that may use it / Level, die ihn benutzen duerfen",
	"// [n] = name of the player who typed it, [i] = his slot",
	"// [1] .. [9] = what he typed after the command, [1?] = matching player name",
	"// Put [n] and [1] inside quotes. / [n] und [1] immer in Anfuehrungszeichen.",
	"//",
	"// [command]",
	"// command = pizza",
	"// exec    = cp \"[n] ^7orders a big pizza for everyone!\"",
	"// desc    = order a pizza",
	"// levels  = 1 2 3 4 5",
	"//",
	"// [command]",
	"// command = hug",
	"// exec    = cp \"[n] ^7hugs [1?]^7!\"",
	"// desc    = hug a player",
	"// syntax  = <player>",
	"// levels  = 1 2 3 4 5",
	NULL
};

/* Open the file on disk only, homepath first, then basepath. NOT through
 * the engine's file system: that also looks into pk3 files, and before
 * the loose files, so a downloaded map pk3 could bring its own
 * vg_admincmds.cfg and with it run any server console command. */
FILE *vg_Admin_OpenOwnFile(const char *name)
{
	static const char *const roots[] = { "fs_homepath", "fs_basepath" };
	char                     root[MAX_OSPATH], game[MAX_QPATH];
	int                      i;

	trap_Cvar_VariableStringBuffer("fs_game", game, sizeof(game));
	for (i = 0; i < 2; i++)
	{
		FILE *f;

		trap_Cvar_VariableStringBuffer(roots[i], root, sizeof(root));
		if (root[0] && game[0] && (f = fopen(va("%s/%s/%s", root, game, name), "r")))
		{
			return f;
		}
	}
	return NULL;
}

void vg_AdminCustom_Load(void)
{
	FILE         *in;
	fileHandle_t f;
	int          i;
	char         line[600];

	vg_Acc_Begin(&s_acc);
	in = vg_Admin_OpenOwnFile(VG_ACC_FILE);
	if (!in)
	{
		if (trap_FS_FOpenFile(VG_ACC_FILE, &f, FS_WRITE) >= 0 && f)
		{
			for (i = 0; s_accExample[i]; i++)
			{
				trap_FS_Write(s_accExample[i], (int)strlen(s_accExample[i]), f);
				trap_FS_Write("\n", 1, f);
			}
			trap_FS_FCloseFile(f);
			G_Printf("vg_admin: wrote an example to %s\n", VG_ACC_FILE);
		}
		return;
	}
	/* A line longer than the buffer arrives in pieces; the parser refuses
	 * the first one as too long and the rest as "no key = value". */
	while (fgets(line, sizeof(line), in))
	{
		vg_Acc_Line(&s_acc, line);
	}
	vg_Acc_End(&s_acc);
	fclose(in);

	/* Built-in names win: drop the clash and say so. */
	for (i = 0; i < s_acc.num; )
	{
		if (vg_Admin_IsBuiltin(s_acc.cmds[i].name))
		{
			G_Printf("^3vg_admin: %s: !%s is a built-in command, entry ignored\n", VG_ACC_FILE, s_acc.cmds[i].name);
			s_acc.cmds[i] = s_acc.cmds[--s_acc.num];
			continue;
		}
		i++;
	}
	if (s_acc.errors)
	{
		G_Printf("^3vg_admin: %s: %d problem(s), first: %s\n", VG_ACC_FILE, s_acc.errors, s_acc.firstError);
	}
	G_Printf("vg_admin: %d custom command(s) from %s\n", s_acc.num, VG_ACC_FILE);
}

/* Name of custom command i this level may use, NULL = not allowed,
 * "" = end of the list. */
const char *vg_AdminCustom_Name(int i, int level, qboolean console)
{
	if (i < 0 || i >= s_acc.num)
	{
		return "";
	}
	return (console || vg_Acc_Allowed(&s_acc.cmds[i], level)) ? s_acc.cmds[i].name : NULL;
}

qboolean vg_AdminCustom_Help(vg_admin_ctx_t *ctx, const char *name)
{
	int i = vg_Acc_Find(&s_acc, name);

	if (i < 0 || !(vg_Admin_IsConsole(ctx) || vg_Acc_Allowed(&s_acc.cmds[i], ctx->level)))
	{
		return qfalse;
	}
	vg_Admin_Reply(ctx, "^3!%s^7 %s", s_acc.cmds[i].name, s_acc.cmds[i].syntax);
	if (s_acc.cmds[i].desc[0])
	{
		vg_Admin_Reply(ctx, "  %s", s_acc.cmds[i].desc);
	}
	return qtrue;
}

qboolean vg_AdminCustom_Exists(const char *name)
{
	return vg_Acc_Find(&s_acc, name) >= 0 ? qtrue : qfalse;
}

void vg_AdminCustom_Run(vg_admin_ctx_t *ctx)
{
	const vg_acc_cmd_t *c = &s_acc.cmds[vg_Acc_Find(&s_acc, ctx->args.argv[0])];
	vg_acc_vars_t      v;
	char               names[9][VG_ADMIN_NAME_MAX];
	char               out[VG_ACC_OUT_MAX];
	int                i;

	if (!vg_Admin_IsConsole(ctx) && !vg_Acc_Allowed(c, ctx->level))
	{
		vg_Admin_Reply(ctx, "^3!%s:^7 you do not have permission for this command (see !help)", c->name);
		vg_Admin_Log(ctx, "denied", -1, vg_Admin_ArgsRest(&ctx->args, 1));
		return;
	}
	memset(&v, 0, sizeof(v));
	v.name = ctx->name;
	v.slot = ctx->clientNum;
	v.argc = ctx->args.argc - 1 > 9 ? 9 : ctx->args.argc - 1;
	for (i = 0; i < v.argc; i++)
	{
		v.argv[i] = ctx->args.argv[i + 1];
	}
	for (i = 0; i < 9; i++)
	{
		int t;

		if (!vg_Acc_WantsPlayer(c, i + 1))
		{
			continue;
		}
		if (i >= v.argc)
		{
			vg_Admin_Reply(ctx, "^3usage:^7 !%s %s", c->name, c->syntax);
			return;
		}
		t = vg_Admin_Resolve(ctx, i + 1, qtrue);   /* prints "no match" itself */
		if (t < 0)
		{
			return;
		}
		vg_Admin_SlotName(t, names[i], sizeof(names[i]));
		v.player[i] = names[i];
	}
	if (!vg_Acc_Expand(c, &v, out, sizeof(out) - 2))
	{
		vg_Admin_Reply(ctx, "^3!%s:^7 the text is too long", c->name);
		return;
	}
	trap_SendConsoleCommand(EXEC_APPEND, va("%s\n", out));
	vg_Admin_Log(ctx, "ok", -1, vg_Admin_ArgsRest(&ctx->args, 1));
}
