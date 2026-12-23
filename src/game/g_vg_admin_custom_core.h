/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * g_vg_admin_custom_core.h - custom admin commands (v0.25.8): file
 * parser and safe text expansion, without any game header, so
 * tests/admin can check them on their own. Glue: g_vg_admin_custom.c.
 */
#ifndef VANGUARD_GAME_G_VG_ADMIN_CUSTOM_CORE_H
#define VANGUARD_GAME_G_VG_ADMIN_CUSTOM_CORE_H

#define VG_ACC_MAX        32    /* commands per file                     */
#define VG_ACC_NAME_MAX   21    /* 20 characters + NUL                   */
#define VG_ACC_EXEC_MAX   400
#define VG_ACC_TEXT_MAX   128   /* desc / syntax                         */
#define VG_ACC_LEVELS_MAX 32    /* level numbers per command             */
#define VG_ACC_OUT_MAX    900   /* expanded console line                 */

typedef struct
{
	char name[VG_ACC_NAME_MAX];
	char exec[VG_ACC_EXEC_MAX];
	char desc[VG_ACC_TEXT_MAX];
	char syntax[VG_ACC_TEXT_MAX];
	int  levels[VG_ACC_LEVELS_MAX];
	int  numLevels;
} vg_acc_cmd_t;

typedef struct
{
	vg_acc_cmd_t cmds[VG_ACC_MAX];
	int          num;
	int          open;             /* inside a [command] block           */
	vg_acc_cmd_t cur;
	int          line;             /* line counter for messages          */
	int          errors;
	char         firstError[160];
} vg_acc_file_t;

/* What the placeholders stand for. */
typedef struct
{
	const char *name;              /* [n] the player who typed it        */
	int        slot;               /* [i] his slot, -1 = console         */
	int        argc;               /* arguments after the command name   */
	const char *argv[9];           /* [1] .. [9]                         */
	const char *player[9];         /* [1?] .. [9?]: matched name or NULL */
} vg_acc_vars_t;

/** @brief Start reading a file: forget everything. */
void vg_Acc_Begin(vg_acc_file_t *f);
/** @brief One line of the file. */
void vg_Acc_Line(vg_acc_file_t *f, const char *line);
/** @brief End of the file: close the last block. */
void vg_Acc_End(vg_acc_file_t *f);

/** @brief Index of a command by name (case-insensitive), -1 = none. */
int vg_Acc_Find(const vg_acc_file_t *f, const char *name);
/** @brief Whether a level is listed for the command. */
int vg_Acc_Allowed(const vg_acc_cmd_t *c, int level);
/** @brief Whether exec uses [<n>?], n = 1..9 (needs a player match). */
int vg_Acc_WantsPlayer(const vg_acc_cmd_t *c, int n);

/**
 * @brief Make text safe to insert into a server console line: only
 *        letters, digits, blanks and harmless punctuation stay. Quotes,
 *        ';', '$', '\\', '/', '*', '%', control and non-ASCII bytes are
 *        dropped, so nobody can end the quotes, start a second console
 *        command or open a comment through a name or an argument.
 */
void vg_Acc_Clean(const char *in, char *out, int size);

/**
 * @brief Expand exec into out.
 * @return 1, or 0 when the result does not fit (out is then empty: a
 *         command that was cut in the middle must never run)
 */
int vg_Acc_Expand(const vg_acc_cmd_t *c, const vg_acc_vars_t *v, char *out, int size);

#endif /* VANGUARD_GAME_G_VG_ADMIN_CUSTOM_CORE_H */
