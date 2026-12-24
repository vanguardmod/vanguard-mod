/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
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
 * g_vg_house_core.c - see g_vg_house_core.h.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "g_vg_house_core.h"

static int hs_lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

/** Case-insensitive compare of n characters of a with the whole of b. */
static int hs_same(const char *a, int n, const char *b)
{
	int i;

	for (i = 0; i < n; i++)
	{
		if (!b[i] || hs_lower((unsigned char)a[i]) != hs_lower((unsigned char)b[i]))
		{
			return 0;
		}
	}
	return !b[n];
}

static int hs_sep(int c)
{
	return c == ' ' || c == ',' || c == '\t';
}

int vg_HS_VoteBlocked(const char *list, const char *vote, int elapsed)
{
	int any = 0;

	while (list && *list)
	{
		const char *name = list;
		int        n     = 0, secs;

		while (hs_sep(*name))
		{
			name++;
		}
		while (name[n] && name[n] != '=' && !hs_sep(name[n]))
		{
			n++;
		}
		list = name + n;
		if (*list != '=')
		{
			continue;   /* a word without a time says nothing */
		}
		secs = atoi(list + 1);
		while (*list && !hs_sep(*list))
		{
			list++;
		}
		if (hs_same(name, n, vote))
		{
			return secs > elapsed ? secs - elapsed : 0;
		}
		if (n == 1 && name[0] == '*')
		{
			any = secs;
		}
	}
	return any > elapsed ? any - elapsed : 0;
}

int vg_HS_Seconds(const char *text)
{
	long v;
	char *end;
	int  mul;

	if (!text || text[0] < '0' || text[0] > '9')
	{
		return -1;
	}
	v = strtol(text, &end, 10);
	switch (hs_lower((unsigned char)*end))
	{
	case 0:
	case 's': mul = 1; break;
	case 'm': mul = 60; break;
	case 'h': mul = 3600; break;
	case 'd': mul = 86400; break;
	case 'w': mul = 604800; break;
	default: return -1;
	}
	if ((*end && end[1]) || v > 315360000L / mul)
	{
		return -1;   /* junk behind it, or more than ten years */
	}
	return (int)v * mul;
}

int vg_HS_XpWarn(int max, const char *warn)
{
	int v, n;

	if (max <= 0 || !warn || !warn[0])
	{
		return 0;
	}
	v = atoi(warn);
	n = (int)strlen(warn);
	if (warn[n - 1] == '%')
	{
		v = v < 0 ? max + max / 100 * v : max / 100 * v + max % 100 * v / 100;
	}
	else if (v < 0)
	{
		v = max + v;
	}
	return (v <= 0 || v >= max) ? 0 : v;
}

int vg_HS_TeamHits(float team, float all, int minAll, int percent)
{
	if (percent <= 0 || all < (float)minAll || all <= 0.0f)
	{
		return 0;
	}
	return team * 100.0f >= all * (float)percent;
}

int vg_HS_InList(const char *list, const char *word)
{
	if (!word || !word[0])
	{
		return 0;
	}
	while (list && *list)
	{
		int n = 0;

		while (hs_sep(*list))
		{
			list++;
		}
		while (list[n] && !hs_sep(list[n]))
		{
			n++;
		}
		if (n && hs_same(list, n, word))
		{
			return 1;
		}
		list += n;
	}
	return 0;
}

/* ------------------------------------------------------------------ */

void vg_HS_CfgBegin(vg_playercfg_t *c, int players)
{
	memset(c, 0, sizeof(*c));
	c->players = players;
	c->active  = 1;
}

static void hs_error(vg_playercfg_t *c, const char *what)
{
	if (!c->errors++)
	{
		sprintf(c->firstError, "line %d: %.60s", c->line, what);
	}
}

int vg_HS_CfgLine(vg_playercfg_t *c, const char *line)
{
	int lo, hi, n = 0;
	char star = 0;

	c->line++;
	while (*line == ' ' || *line == '\t')
	{
		line++;
	}
	if (!*line || *line == '\r' || *line == '\n' || (line[0] == '/' && line[1] == '/'))
	{
		return 0;
	}
	if (line[0] != '[')
	{
		return c->active;
	}
	/* A new block also ends the one before. */
	if (!strncmp(line, "[/players]", 10))
	{
		c->inBlock = 0;
		c->active  = 1;
		return 0;
	}
	if (sscanf(line, "[players %d-%d]%n", &lo, &hi, &n) == 2 && n)
	{
		star = 0;
	}
	else
	{
		n = 0;
		if (sscanf(line, "[players %d-%c]%n", &lo, &star, &n) != 2 || !n || star != '*')
		{
			/* Better no setting than the wrong one: skip what follows. */
			hs_error(c, "expected [players 0-10], [players 11-*] or [/players]");
			c->inBlock = 1;
			c->active  = 0;
			return 0;
		}
		hi = 0;
	}
	c->inBlock = 1;
	c->active  = c->players >= lo && (star || c->players <= hi);
	return 0;
}

/* ------------------------------------------------------------------ */

int vg_HS_MenuCmdOk(const char *cmd)
{
	/* What a player types to play on the server. cgame sends the text to
	 * the server and never runs it itself, so nothing else would work
	 * anyway; the list tells the operator early. */
	static const char *const ok[] =
	{
		"say", "say_team", "callvote", "vote", "team", "class", "follow", "kill", "ready", "notready",
		"players", "obj", "ac", "m", "mt", "r", "vg_funinfo", "vg_drop", "vg_dogtags", "vg_playdead"
	};
	const char *e;
	int        n = 0, i;

	for (e = cmd; *e; e++)
	{
		if ((unsigned char)*e < ' ' || *e == ';' || *e == '"' || *e == '$' || *e == '%' || *e == '\\' || *e == '|')
		{
			return 0;
		}
	}
	while (cmd[n] && cmd[n] != ' ')
	{
		n++;
	}
	if (n > 1 && cmd[0] == '!')
	{
		return 1;   /* an admin command, checked by the server */
	}
	for (i = 0; i < (int)(sizeof(ok) / sizeof(ok[0])); i++)
	{
		if (hs_same(cmd, n, ok[i]))
		{
			return 1;
		}
	}
	return 0;
}

/** Copy without blanks at the ends; 0 when empty or too long. */
static int hs_trim(const char *from, int n, char *to, int size)
{
	while (n > 0 && (unsigned char)from[0] <= ' ')
	{
		from++;
		n--;
	}
	while (n > 0 && (unsigned char)from[n - 1] <= ' ')
	{
		n--;
	}
	if (n < 1 || n >= size)
	{
		return 0;
	}
	memcpy(to, from, (size_t)n);
	to[n] = 0;
	return 1;
}

int vg_HS_MenuLine(const char *line, vg_smItem_t *item)
{
	const char *bar = strchr(line, '|');
	char       *c;

	while (*line == ' ' || *line == '\t')
	{
		line++;
	}
	if (!bar || line[0] == '#' || (line[0] == '/' && line[1] == '/'))
	{
		return 0;
	}
	if (!hs_trim(line, (int)(bar - line), item->label, sizeof(item->label))
	    || !hs_trim(bar + 1, (int)strlen(bar + 1), item->cmd, sizeof(item->cmd)) || !vg_HS_MenuCmdOk(item->cmd))
	{
		return 0;
	}
	for (c = item->label; *c; c++)
	{
		/* Characters that would end the server command. */
		if (*c == '"' || *c == ';' || *c == '%' || *c == '\\')
		{
			*c = ' ';
		}
	}
	return 1;
}

int vg_HS_NameShort(const char *name, int min)
{
	int n = 0;

	while (*name)
	{
		if (name[0] == '^' && name[1] && name[1] != '^')
		{
			name += 2;
			continue;
		}
		if (*name != ' ')
		{
			n++;
		}
		name++;
	}
	return min > 0 && n < min;
}

void vg_HS_Shortcuts(char *text, int size, const char *(*value)(void *ctx, char letter), void *ctx)
{
	char out[1024];
	int  n = 0;
	char *in = text;

	if (size > (int)sizeof(out))
	{
		size = (int)sizeof(out);
	}
	while (*in && n < size - 1)
	{
		const char *put = NULL;

		if (in[0] == '[' && in[1] && in[2] == ']')
		{
			put = value(ctx, in[1]);
		}
		if (!put)
		{
			out[n++] = *in++;
			continue;
		}
		while (*put && n < size - 1)
		{
			out[n++] = *put++;
		}
		in += 3;
	}
	out[n] = 0;
	memcpy(text, out, (size_t)n + 1);
}

int vg_HS_MineCharge(int rule, int sameMan)
{
	/* 1 = stock: whoever takes it. 2 = only who threw it. 0 = nobody. */
	return rule == 1 || (rule == 2 && sameMan);
}
