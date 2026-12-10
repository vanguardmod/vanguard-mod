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
 * ui_vg_browser_core.c - SDK-free helpers of the hub-style server
 * browser. Contracts in ui_vg_browser_core.h, tests in tests/hub/.
 * C90 on purpose: the ui module and the unit test build it as C90.
 */

#include <string.h>

#include "ui_vg_browser_core.h"
#include "ui_vg_hub_core.h"

/* Lower-case one ASCII letter; everything else unchanged. Own helper:
 * <ctype.h> depends on the locale, the browser text must not. */
static char vg_BrLower(char c)
{
	return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

void vg_BrModName(const char *game, char *out, int size)
{
	int i = 0;

	if (!out || size <= 0)
	{
		return;
	}
	/* no "game" key = the base game: name it, never leave the column
	 * empty (an empty MOD cell reads like "unknown / hidden") */
	if (!game || !game[0])
	{
		game = "etmain";
	}
	for (; game[i] && i < size - 1; i++)
	{
		out[i] = vg_BrLower(game[i]);
	}
	out[i] = '\0';
}

int vg_BrIsVanguard(const char *game)
{
	const char *v = VG_BR_VANGUARD_GAME;
	int        i;

	if (!game)
	{
		return 0;
	}
	for (i = 0; v[i]; i++)
	{
		if (vg_BrLower(game[i]) != v[i])
		{
			return 0;
		}
	}
	return game[i] == '\0';
}

int vg_BrPingBars(int ping)
{
	/* thresholds of the mockup: green up to ~60, yellow up to ~100,
	 * orange up to ~150, red above; "..." (no answer) shows no bar */
	if (ping <= 0)
	{
		return 0;
	}
	if (ping < 60)
	{
		return 4;
	}
	if (ping < 100)
	{
		return 3;
	}
	if (ping < 150)
	{
		return 2;
	}
	return 1;
}

int vg_BrIsIPv6(const char *addr)
{
	int colons = 0;

	if (!addr || !addr[0])
	{
		return 0;
	}
	if (addr[0] == '[')
	{
		return 1;
	}
	for (; *addr; addr++)
	{
		if (*addr == ':')
		{
			colons++;
		}
	}
	/* "host:port" and "1.2.3.4:port" have one ':' at most */
	return colons >= 2;
}

int vg_BrPort(const char *addr)
{
	const char *p;
	int        port = 0;

	if (!addr)
	{
		return 0;
	}
	if (addr[0] == '[')
	{
		p = strchr(addr, ']');
		if (!p || p[1] != ':')
		{
			return 0;
		}
		p += 2;
	}
	else
	{
		if (vg_BrIsIPv6(addr))
		{
			return 0;   /* bare IPv6: the last group is no port */
		}
		p = strchr(addr, ':');
		if (!p)
		{
			return 0;
		}
		p++;
	}
	for (; *p >= '0' && *p <= '9'; p++)
	{
		port = port * 10 + (*p - '0');
		if (port > 65535)
		{
			return 0;
		}
	}
	return *p ? 0 : port;
}

int vg_BrConnectLine(const char *typed, char *out, int size)
{
	char addr[128];
	int  start = 0, end, len;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (!typed)
	{
		return 0;
	}
	while (typed[start] == ' ' || typed[start] == '\t')
	{
		start++;
	}
	end = (int)strlen(typed);
	while (end > start && (typed[end - 1] == ' ' || typed[end - 1] == '\t'))
	{
		end--;
	}
	len = end - start;
	if (len <= 0 || len >= (int)sizeof(addr))
	{
		return 0;
	}
	memcpy(addr, typed + start, (size_t)len);
	addr[len] = '\0';
	if (!vg_HubAddressOk(addr))
	{
		return 0;
	}
	/* "connect " + "-4 " + addr + "\n" + NUL */
	if ((int)(8 + 3 + len + 2) > size)
	{
		return 0;
	}
	strcpy(out, "connect ");
	if (!vg_BrIsIPv6(addr))
	{
		strcat(out, "-4 ");
	}
	strcat(out, addr);
	strcat(out, "\n");
	return 1;
}

int vg_BrPlayerName(const char *raw, char *out, int size)
{
	int n = 0;

	if (!out || size <= 0)
	{
		return 0;
	}
	if (raw)
	{
		if (*raw == '"')
		{
			raw++;
		}
		for (; raw[n] && n < size - 1; n++)
		{
			out[n] = raw[n];
		}
		/* closing quote of the engine's "\"name\"" */
		if (n > 0 && out[n - 1] == '"' && raw[n] == '\0')
		{
			n--;
		}
	}
	out[n] = '\0';
	return n;
}
