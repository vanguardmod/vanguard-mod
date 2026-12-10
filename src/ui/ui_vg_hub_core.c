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
 * ui_vg_hub_core.c - SDK-free helpers of the server hub main menu.
 * See ui_vg_hub_core.h for the contracts; tests in tests/hub/.
 * C90, no engine headers: the ui module and the unit test both
 * compile this file unchanged.
 */

#include <string.h>

#include "ui_vg_hub_core.h"

/* Own ASCII helpers instead of <ctype.h>: the result must not depend
 * on the C library's locale (the game sets none, a test might). */
static int vg_HubIsDigit(char c)
{
	return c >= '0' && c <= '9';
}

static int vg_HubLower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

int vg_HubParseVersion(const char *s, int out[VG_HUB_VERSION_PARTS])
{
	int n;

	for (n = 0; n < VG_HUB_VERSION_PARTS; n++)
	{
		out[n] = 0;
	}
	if (!s)
	{
		return 0;
	}
	if (*s == 'v' || *s == 'V')
	{
		s++;
	}
	if (!vg_HubIsDigit(*s))
	{
		return 0;
	}
	for (n = 0; n < VG_HUB_VERSION_PARTS; n++)
	{
		int value = 0;

		if (!vg_HubIsDigit(*s))
		{
			break;
		}
		while (vg_HubIsDigit(*s))
		{
			/* cap instead of overflowing on a silly "v99999999999" */
			if (value < 100000)
			{
				value = value * 10 + (*s - '0');
			}
			s++;
		}
		out[n] = value;
		/* only a '.' followed by a digit continues the version; the rest
		 * ("-12-gabc", "-dirty", "a") is a suffix we ignore */
		if (*s == '.' && vg_HubIsDigit(s[1]))
		{
			s++;
			continue;
		}
		break;
	}
	return 1;
}

int vg_HubCompareVersion(const int a[VG_HUB_VERSION_PARTS], const int b[VG_HUB_VERSION_PARTS])
{
	int i;

	for (i = 0; i < VG_HUB_VERSION_PARTS; i++)
	{
		if (a[i] != b[i])
		{
			return a[i] < b[i] ? -1 : 1;
		}
	}
	return 0;
}

int vg_HubIsNewer(const char *mine, const char *other)
{
	int a[VG_HUB_VERSION_PARTS], b[VG_HUB_VERSION_PARTS];

	if (!vg_HubParseVersion(mine, a) || !vg_HubParseVersion(other, b))
	{
		return 0;
	}
	return vg_HubCompareVersion(b, a) > 0;
}

int vg_HubAddressOk(const char *addr)
{
	int len = 0;

	if (!addr || !addr[0])
	{
		return 0;
	}
	for (; addr[len]; len++)
	{
		char c = addr[len];

		if (len >= 127)
		{
			return 0;
		}
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || vg_HubIsDigit(c)
		    || c == '.' || c == ':' || c == '-' || c == '_' || c == '[' || c == ']')
		{
			continue;
		}
		return 0;
	}
	return 1;
}

/* Compare key with the n characters at s, ignoring case. */
static int vg_HubKeyIs(const char *s, int n, const char *key)
{
	int i;

	for (i = 0; i < n; i++)
	{
		if (!key[i] || vg_HubLower((unsigned char)s[i]) != vg_HubLower((unsigned char)key[i]))
		{
			return 0;
		}
	}
	return key[n] == '\0';
}

int vg_HubInfoValue(const char *status, const char *key, char *out, int size)
{
	const char *p = status;

	if (size > 0)
	{
		out[0] = '\0';
	}
	if (!p || !key || size <= 0)
	{
		return 0;
	}
	while (*p == '\\')
	{
		const char *k = p + 1, *v, *end;

		/* "\\" = end of the info part, the player list follows */
		if (*k == '\\' || *k == '\0')
		{
			return 0;
		}
		v = strchr(k, '\\');
		if (!v)
		{
			return 0;
		}
		v++;
		end = strchr(v, '\\');
		if (!end)
		{
			end = v + strlen(v);
		}
		if (vg_HubKeyIs(k, (int)(v - 1 - k), key))
		{
			int n = (int)(end - v);

			if (n > size - 1)
			{
				n = size - 1;
			}
			memcpy(out, v, (size_t)n);
			out[n] = '\0';
			return 1;
		}
		p = end;
	}
	return 0;
}

int vg_HubIsVanguardStatus(const char *status)
{
	char val[8];

	/* presence is what counts, not the value: "vanguard_dev 0" is the
	 * normal production setting (an empty value would remove the key,
	 * so a present key always has one) */
	return vg_HubInfoValue(status, "vanguard_dev", val, sizeof(val))
	       || vg_HubInfoValue(status, "vg_fun", val, sizeof(val));
}

int vg_HubCountPlayers(const char *status)
{
	const char *p;
	int        count = 0;

	if (!status)
	{
		return 0;
	}
	/* the info starts with a single '\'; the first "\\" pair is the
	 * separator the engine writes before the player lines */
	p = strstr(status, "\\\\");
	if (!p)
	{
		return 0;
	}
	p += 1;    /* now at the '\' that opens the first player line */
	while (*p == '\\')
	{
		const char *line = p + 1;

		p = strchr(line, '\\');
		if (!p)
		{
			p = line + strlen(line);
		}
		if (p > line)
		{
			count++;
		}
	}
	return count;
}

const char *vg_HubModeLabel(int gametype)
{
	switch (gametype)
	{
	case 2:
		return "OBJ";
	case 3:
		return "SW";
	case 4:
		return "CAMP";
	case 5:
		return "LMS";
	case 6:
		return "VOTE";
	default:
		return "-";
	}
}

int vg_HubSplitNewsLine(char *line, char **lang, char **version, char **title, char **text)
{
	char *field[4];
	char *p;
	int  n;

	/* cut the line end (LF or CRLF) */
	for (p = line; *p; p++)
	{
		if (*p == '\r' || *p == '\n')
		{
			*p = '\0';
			break;
		}
	}
	if (!line[0] || line[0] == '#')
	{
		return 0;
	}
	field[0] = line;
	p        = line;
	for (n = 1; n < 4; n++)
	{
		p = strchr(p, '\t');
		if (!p)
		{
			return 0;
		}
		*p++     = '\0';
		field[n] = p;
	}
	/* a fifth field is not part of the format: refuse the line rather
	 * than show a text with a tab in it */
	if (strchr(field[3], '\t') || !field[0][0] || !field[2][0])
	{
		return 0;
	}
	*lang    = field[0];
	*version = field[1];
	*title   = field[2];
	*text    = field[3];
	return 1;
}

int vg_HubPingSlotChanged(const char *beforeAdr, int beforeTime, const char *afterAdr, int afterTime)
{
	if (!afterAdr || !afterAdr[0])
	{
		return 0;
	}
	if (!beforeAdr || strcmp(beforeAdr, afterAdr) != 0)
	{
		return 1;
	}
	return afterTime == 0 && beforeTime != 0;
}

/*
 * Map preview names (see ui_vg_hub_core.h). Why so strict: the name goes
 * into trap_FS_FOpenFile / trap_R_RegisterShaderNoMip paths and comes
 * from any server on the master list, so "../" or "x/y" must never reach
 * the filesystem. Real map names only ever use these characters.
 */
int vg_HubMapNameOk(const char *map)
{
	int i;

	if (!map || !map[0] || map[0] == '.')
	{
		return 0;
	}
	for (i = 0; map[i]; i++)
	{
		char c = map[i];

		if (i >= VG_HUB_MAPNAME_MAX - 1)
		{
			return 0;   /* too long for the cache / path buffers */
		}
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
		      || c == '_' || c == '-' || c == '.'))
		{
			return 0;
		}
		if (c == '.' && map[i + 1] == '.')
		{
			return 0;   /* no ".." even though '/' is already refused */
		}
	}
	return 1;
}

int vg_HubMapShotCandidate(const char *map, int n, char *out, int size)
{
	static const char *const suffix[VG_HUB_MAPSHOT_CANDIDATES] = { "", "_cc" };
	int                      len;

	if (!out || size <= 0)
	{
		return 0;
	}
	out[0] = '\0';
	if (n < 0 || n >= VG_HUB_MAPSHOT_CANDIDATES || !vg_HubMapNameOk(map))
	{
		return 0;
	}
	/* "levelshots/" + map + suffix + '\0' must fit, else no name at all
	 * (a cut name could match another map's picture) */
	len = (int)(strlen("levelshots/") + strlen(map) + strlen(suffix[n]));
	if (len >= size)
	{
		return 0;
	}
	strcpy(out, "levelshots/");
	strcat(out, map);
	strcat(out, suffix[n]);
	return 1;
}
