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
 * g_vg_admin_custom_core.c - custom admin commands (v0.25.8), the part
 * without game headers: see g_vg_admin_custom_core.h.
 *
 * Clean-room note: a [command] block with exec / desc / levels is known
 * from silEnT and N!tmod. Only their public manuals were used.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "g_vg_admin_custom_core.h"

static int vg_acc_lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

static int vg_acc_same(const char *a, const char *b)
{
	for (; *a && *b; a++, b++)
	{
		if (vg_acc_lower((unsigned char)*a) != vg_acc_lower((unsigned char)*b))
		{
			return 0;
		}
	}
	return *a == *b;
}

static void vg_acc_copy(char *out, const char *in, int size)
{
	int n = 0;

	while (in[n] && n < size - 1)
	{
		out[n] = in[n];
		n++;
	}
	out[n] = '\0';
}

/* Remember the first problem with its line number; the glue prints it. */
static void vg_acc_error(vg_acc_file_t *f, const char *what)
{
	if (!f->errors++)
	{
		sprintf(f->firstError, "line %d: %.100s", f->line, what);
	}
}

/* a-z and 0-9, 1 to 20 characters: the same alphabet the client
 * accepts for its tab completion. */
static int vg_acc_validName(const char *s)
{
	int n;

	for (n = 0; s[n]; n++)
	{
		if (!((s[n] >= 'a' && s[n] <= 'z') || (s[n] >= '0' && s[n] <= '9')))
		{
			return 0;
		}
	}
	return n >= 1 && n < VG_ACC_NAME_MAX;
}

static void vg_acc_close(vg_acc_file_t *f)
{
	if (!f->open)
	{
		return;
	}
	f->open = 0;
	if (!vg_acc_validName(f->cur.name))
	{
		vg_acc_error(f, "block without a valid 'command' (a-z, 0-9, up to 20)");
	}
	else if (!f->cur.exec[0])
	{
		vg_acc_error(f, "block without 'exec'");
	}
	else if (vg_Acc_Find(f, f->cur.name) >= 0)
	{
		vg_acc_error(f, "command defined twice");
	}
	else if (f->num >= VG_ACC_MAX)
	{
		vg_acc_error(f, "too many commands");
	}
	else
	{
		f->cmds[f->num++] = f->cur;
	}
}

void vg_Acc_Begin(vg_acc_file_t *f)
{
	memset(f, 0, sizeof(*f));
}

void vg_Acc_End(vg_acc_file_t *f)
{
	vg_acc_close(f);
}

static void vg_acc_levels(vg_acc_file_t *f, const char *v)
{
	f->cur.numLevels = 0;
	while (*v)
	{
		char *end;
		long l;

		while (*v == ' ' || *v == '\t' || *v == ',')
		{
			v++;
		}
		if (!*v)
		{
			break;
		}
		l = strtol(v, &end, 10);
		if (end == v || l < 0 || l > 999999)
		{
			vg_acc_error(f, "'levels' must be numbers");
			return;
		}
		if (f->cur.numLevels >= VG_ACC_LEVELS_MAX)
		{
			vg_acc_error(f, "too many levels");
			return;
		}
		f->cur.levels[f->cur.numLevels++] = (int)l;
		v = end;
	}
}

void vg_Acc_Line(vg_acc_file_t *f, const char *line)
{
	char       buf[512];
	char       *s = buf, *eq, *k;
	int        n;
	const char *v;

	f->line++;
	if ((int)strlen(line) >= (int)sizeof(buf))
	{
		vg_acc_error(f, "line too long");
		return;
	}
	vg_acc_copy(buf, line, sizeof(buf));
	while (*s == ' ' || *s == '\t')
	{
		s++;
	}
	n = (int)strlen(s);
	while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n'))
	{
		s[--n] = '\0';
	}
	if (!s[0] || s[0] == '#' || (s[0] == '/' && s[1] == '/'))
	{
		return;
	}
	if (s[0] == '[')
	{
		vg_acc_close(f);
		if (!vg_acc_same(s, "[command]"))
		{
			vg_acc_error(f, "only [command] blocks belong into this file");
			return;
		}
		memset(&f->cur, 0, sizeof(f->cur));
		f->open = 1;
		return;
	}
	eq = strchr(s, '=');
	if (!f->open || !eq)
	{
		vg_acc_error(f, f->open ? "expected 'key = value'" : "text outside of a [command] block");
		return;
	}
	v = eq + 1;
	while (*v == ' ' || *v == '\t')
	{
		v++;
	}
	*eq = '\0';
	k   = eq;
	while (k > s && (k[-1] == ' ' || k[-1] == '\t'))
	{
		*--k = '\0';
	}

	if (vg_acc_same(s, "command"))
	{
		for (n = 0; v[n] && n < VG_ACC_NAME_MAX - 1; n++)
		{
			f->cur.name[n] = (char)vg_acc_lower((unsigned char)v[n]);
		}
		f->cur.name[n] = '\0';
		if (v[n])
		{
			f->cur.name[0] = '\0';   /* too long: refused at the block end */
		}
	}
	else if (vg_acc_same(s, "exec"))
	{
		if ((int)strlen(v) >= VG_ACC_EXEC_MAX)
		{
			vg_acc_error(f, "'exec' too long");
			return;                  /* never keep half a command         */
		}
		vg_acc_copy(f->cur.exec, v, VG_ACC_EXEC_MAX);
	}
	else if (vg_acc_same(s, "desc"))
	{
		vg_acc_copy(f->cur.desc, v, VG_ACC_TEXT_MAX);
	}
	else if (vg_acc_same(s, "syntax"))
	{
		vg_acc_copy(f->cur.syntax, v, VG_ACC_TEXT_MAX);
	}
	else if (vg_acc_same(s, "levels"))
	{
		vg_acc_levels(f, v);
	}
	else
	{
		vg_acc_error(f, "unknown key");
	}
}

int vg_Acc_Find(const vg_acc_file_t *f, const char *name)
{
	int i;

	for (i = 0; i < f->num; i++)
	{
		if (vg_acc_same(f->cmds[i].name, name))
		{
			return i;
		}
	}
	return -1;
}

int vg_Acc_Allowed(const vg_acc_cmd_t *c, int level)
{
	int i;

	for (i = 0; i < c->numLevels; i++)
	{
		if (c->levels[i] == level)
		{
			return 1;
		}
	}
	return 0;
}

int vg_Acc_WantsPlayer(const vg_acc_cmd_t *c, int n)
{
	char tag[8];

	sprintf(tag, "[%d?]", n < 0 || n > 9 ? 0 : n);
	return strstr(c->exec, tag) != NULL;
}

void vg_Acc_Clean(const char *in, char *out, int size)
{
	int n = 0;

	for (; in && *in && n < size - 1; in++)
	{
		if ((*in >= 'a' && *in <= 'z') || (*in >= 'A' && *in <= 'Z') || (*in >= '0' && *in <= '9')
		    || strchr(" .,:!?()[]{}<>|=+-_@#&'~^", *in))
		{
			out[n++] = *in;
		}
	}
	out[n] = '\0';
}

int vg_Acc_Expand(const vg_acc_cmd_t *c, const vg_acc_vars_t *v, char *out, int size)
{
	const char *s = c->exec;
	int        n  = 0;

	while (*s)
	{
		char part[256];
		int  len = 1;

		part[0] = *s;
		part[1] = '\0';
		if (!strncmp(s, "[n]", 3))
		{
			vg_Acc_Clean(v->name, part, sizeof(part));
			len = 3;
		}
		else if (!strncmp(s, "[i]", 3))
		{
			sprintf(part, "%d", v->slot);
			len = 3;
		}
		else if (s[0] == '[' && s[1] >= '1' && s[1] <= '9')
		{
			int i = s[1] - '1';

			if (s[2] == ']')
			{
				vg_Acc_Clean(i < v->argc ? v->argv[i] : "", part, sizeof(part));
				len = 3;
			}
			else if (s[2] == '?' && s[3] == ']')
			{
				vg_Acc_Clean(v->player[i], part, sizeof(part));
				len = 4;
			}
		}
		if (n + (int)strlen(part) >= size)
		{
			out[0] = '\0';
			return 0;
		}
		strcpy(out + n, part);
		n += (int)strlen(part);
		s += len;
	}
	out[n] = '\0';
	return 1;
}
