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
 * ui_vg_browser.c - the hub-style server browser (menu redesign stage 2,
 * owner-approved mockup "browser.png", 2026-12-07).
 *
 * The page itself is etmain/ui/playonline.menu; the server list stays
 * ETLegacy's (master query, LAN, favourites, filters, sorting all
 * unchanged in ui_main.c). This file adds what the mockup needs on top:
 *
 *   - a row painter for the list (DC->listBoxRowPaint): favourite star,
 *     server name with OFFICIAL / VG badges, a MOD column, players with a
 *     fill bar, game type, ping bars. The stock listbox can only draw one
 *     text per column in one font and colour.
 *   - the detail panel of the selected server (UI_VG_BR_DETAIL):
 *     levelshot, tag, name, address, players / ping / type, the player
 *     names (getstatus, the same request the SERVER INFO popup sends),
 *     the server's settings as the stock filter icons.
 *   - "official first" sorting and sorting by MOD (UI_VgBrowser_Compare).
 *   - the IPv6 join fix (UI_VgBrowser_JoinLine).
 *
 * OWNER RULE (critical): the browser lists the servers of EVERY mod -
 * etpro, etmain, nitmod, jaymod, legacy, silent, noquarter and any
 * other. The MOD filter defaults to "All" and nothing here hides a
 * server; VanguardMod servers are only highlighted (VG badge, gold mod
 * name) and the official ones sorted first. See UI_VgBrowser_Init for
 * the upstream default that used to hide other mods.
 */

#include "ui_local.h"
#include "ui_cvars.h"
#include "ui_vg_hub.h"
#include "ui_vg_browser.h"
#include "ui_vg_browser_core.h"

/* not in a header upstream (ui_main.c) */
void UI_ServersSort(int column, qboolean force);
/* ui_main.c: UI_BuildServerDisplayList(qtrue) (static there) */
void UI_VgBrowser_RebuildList(void);
void UI_VgBrowser_RequestStatus(int server);

/* the listbox of playonline.menu this file paints; any other listbox
 * keeps the stock painter */
#define VG_BR_LISTNAME "vgServerList"

static struct
{
	qboolean registered;          /* textures registered for this ui instance */
	qhandle_t star;               /* hub_star: filled favourite star */
	qhandle_t starOutline;        /* hub_star_o: not a favourite */
	qhandle_t fade;               /* hub_fade: shade under the "map:" line */
	vmCvar_t officialFirst;       /* ui_vgBrowserOfficialFirst */
	int statusFor;                /* server whose status was asked last, -2 = none */
} vg_br;

/* palette (vg_hubpage.h / mockup base.css) */
static vec4_t vg_brText    = { .91f, .89f, .86f, 1.f };
static vec4_t vg_brLabel   = { .79f, .76f, .72f, 1.f };
static vec4_t vg_brMuted   = { .54f, .52f, .48f, 1.f };
static vec4_t vg_brDim     = { .36f, .33f, .30f, 1.f };
static vec4_t vg_brGold    = { .84f, .66f, .25f, 1.f };
static vec4_t vg_brRed     = { .90f, .28f, .30f, 1.f };
static vec4_t vg_brSep     = { .10f, .09f, .078f, 1.f };
static vec4_t vg_brTrack   = { .13f, .12f, .11f, 1.f };
static vec4_t vg_brBarGrey = { .45f, .42f, .38f, 1.f };
static vec4_t vg_brWhite   = { 1.f, 1.f, 1.f, 1.f };

/* ------------------------------------------------------------------ */
/* setup                                                               */
/* ------------------------------------------------------------------ */

void UI_VgBrowser_Init(void)
{
	char done[8];

	Com_Memset(&vg_br, 0, sizeof(vg_br));
	vg_br.statusFor = -2;

	/* "official first" is a sort preference, on by default (the owner's
	 * mockup), archived like the other browser settings */
	trap_Cvar_Register(&vg_br.officialFirst, "ui_vgBrowserOfficialFirst", "1", CVAR_ARCHIVE);
	/* written every frame by UI_VgBrowser_Frame for the ADD / REMOVE
	 * FAVORITE button pair (cvarTest) */
	trap_Cvar_Register(NULL, "ui_vgbr_isfav", "0", CVAR_TEMP);

	/* One-time migration (OWNER RULE: list every mod).
	 *
	 * Upstream ETLegacy registers ui_browserShowHumans with the default
	 * "1" ("With humans...") and its Reset* scripts set it back to 1.
	 * That filter skips every server whose version string is not
	 * ETLegacy's and every non-"legacy" mod unless a settings bit is set
	 * (ui_main.c, UI_BuildServerDisplayList) - so out of the box the
	 * browser showed almost no etpro / etmain / jaymod / nitmod / ...
	 * server. VanguardMod's default is 0 (filter off) now, but the cvar
	 * is archived: a player who ever ran the client has "1" in his
	 * config. So once per client (marker cvar, archived) the humans
	 * filter and the mod filter are reset to "show everything". After
	 * that the player's own choice is kept. */
	trap_Cvar_Register(NULL, "ui_vgBrowserAllMods", "0", CVAR_ARCHIVE);
	trap_Cvar_VariableStringBuffer("ui_vgBrowserAllMods", done, sizeof(done));
	if (Q_atoi(done) < 1)
	{
		trap_Cvar_Set("ui_browserShowHumans", "0");
		trap_Cvar_Set("ui_browserModFilter", "0");
		trap_Cvar_Set("ui_vgBrowserAllMods", "1");
	}
}

static void UI_VgBrowser_Register(void)
{
	if (vg_br.registered)
	{
		return;
	}
	vg_br.registered  = qtrue;
	vg_br.star        = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_star");
	vg_br.starOutline = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_star_o");
	vg_br.fade        = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_fade");
}

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief The selected server's slot in the current source, or -1.
 */
static int UI_VgBrowser_SelectedServer(void)
{
	int cur = uiInfo.serverStatus.currentServer;

	if (cur < 0 || cur >= uiInfo.serverStatus.numDisplayServers)
	{
		return -1;
	}
	return uiInfo.serverStatus.displayServers[cur];
}

/**
 * @brief Draw a texture tinted (NULL = untinted) in a virtual rect.
 */
static void UI_VgBrowser_Pic(float x, float y, float w, float h, float s0, float t0, float s1, float t1, qhandle_t sh, const float *tint)
{
	if (!sh)
	{
		return;
	}
	UI_AdjustFrom640(&x, &y, &w, &h);
	trap_R_SetColor(tint);
	trap_R_DrawStretchPic(x, y, w, h, s0, t0, s1, t1, sh);
	trap_R_SetColor(NULL);
}

static void UI_VgBrowser_Outline(float x, float y, float w, float h, const float *color)
{
	UI_FillRect(x, y, w, .5f, color);
	UI_FillRect(x, y + h - .5f, w, .5f, color);
	UI_FillRect(x, y, .5f, h, color);
	UI_FillRect(x + w - .5f, y, .5f, h, color);
}

/**
 * @brief Paint text cut to a width: characters are dropped from the end
 * until it fits (colour codes count as zero width, Text_Width_Ext knows
 * them). Server names can be 64 characters with colour codes; the stock
 * list cut them by a character count, which overlapped the next column
 * in a wide font.
 */
static void UI_VgBrowser_PaintFit(float x, float y, float scale, const float *color, const char *text, float maxW, fontHelper_t *font)
{
	char buf[MAX_SERVER_NAME_LENGTH];
	int  len;

	Q_strncpyz(buf, text, sizeof(buf));
	len = (int)strlen(buf);
	while (len > 0 && Text_Width_Ext(buf, scale, 0, font) > maxW)
	{
		buf[--len] = '\0';
		/* never end on a dangling '^' (it would colour nothing but eat
		 * the measured width of the next glyph) */
		if (len > 0 && buf[len - 1] == Q_COLOR_ESCAPE)
		{
			buf[--len] = '\0';
		}
	}
	Text_Paint_Ext(x, y, scale, scale, (float *)color, buf, 0, 0, 0, font);
}

/**
 * @brief Paint a value at a scale that fits a width: the scale shrinks
 * (never grows) until the text fits. For the detail panel's PLAYERS /
 * PING / TYPE values: "0(+20)/20" at .25 is wider than its third of the
 * panel and ran into the PING value ("...ms" painted over it). Cutting
 * like PaintFit would drop the max players, so the text gets smaller.
 */
static void UI_VgBrowser_PaintShrink(float x, float y, float scale, const float *color, const char *text, float maxW, fontHelper_t *font)
{
	float tw = Text_Width_Ext(text, scale, 0, font);

	if (tw > maxW && tw > 0.f && maxW > 0.f)
	{
		scale *= maxW / tw;
	}
	Text_Paint_Ext(x, y, scale, scale, (float *)color, text, 0, 0, 0, font);
}

/**
 * @brief Small badge: filled (OFFICIAL, red) or outlined (VG, gold).
 * Returns its width.
 */
static float UI_VgBrowser_Badge(float x, float midY, const char *text, const float *color, qboolean filled, qboolean draw)
{
	fontHelper_t *mono = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	const float  sc    = .12f;
	float        tw    = Text_Width_Ext(text, sc, 0, mono);
	float        bw    = tw + 7, bh = 7;

	if (draw)
	{
		if (filled)
		{
			UI_FillRect(x, midY - bh * .5f, bw, bh, color);
			Text_Paint_Ext(x + 3.5f, midY + 2.2f, sc, sc, vg_brWhite, text, 0, 0, 0, mono);
		}
		else
		{
			UI_VgBrowser_Outline(x, midY - bh * .5f, bw, bh, color);
			Text_Paint_Ext(x + 3.5f, midY + 2.2f, sc, sc, (float *)color, text, 0, 0, 0, mono);
		}
	}
	return bw;
}

/**
 * @brief Game type short name ("OBJ", "SW", ...) from the ui's gametype
 * table, "???" like upstream for an unknown one.
 */
static const char *UI_VgBrowser_GameShort(int gametype)
{
	int i;

	for (i = 0; i < uiInfo.numGameTypes; i++)
	{
		if (uiInfo.gameTypes[i].gtEnum == gametype)
		{
			return uiInfo.gameTypes[i].gameTypeShort;
		}
	}
	return "???";
}

/**
 * @brief Players text as the stock list shows it: an ETLegacy server
 * that reports humans gets "humans(+bots)/max" (bots grey), every other
 * server "clients/max"; private slots as "+N" in yellow.
 */
static void UI_VgBrowser_PlayersText(const char *info, char *out, int size)
{
	int clients = Q_atoi(Info_ValueForKey(info, "clients"));
	int humans  = Q_atoi(Info_ValueForKey(info, "humans"));
	int maxc    = Q_atoi(Info_ValueForKey(info, "sv_maxclients"));
	int priv    = Q_atoi(Info_ValueForKey(info, "sv_privateclients"));
	/* same test as upstream's SORT_CLIENTS column: only an ETLegacy
	 * engine reports "humans" reliably */
	qboolean etl = (strstr(Info_ValueForKey(info, "version"), PRODUCT_LABEL) != NULL
	                && ((ui_serverBrowserSettings.integer & UI_BROWSER_ALLOW_HUMANS_COUNT)
	                    || Q_stristr(Info_ValueForKey(info, "game"), "legacy") != NULL
	                    || vg_BrIsVanguard(Info_ValueForKey(info, "game")))) ? qtrue : qfalse;

	if (etl && clients > humans)
	{
		Com_sprintf(out, size, "%i^9(+%i)^7/%i", humans, clients - humans, maxc);
	}
	else
	{
		Com_sprintf(out, size, "%i/%i", clients, maxc);
	}
	if (priv > 0)
	{
		Q_strcat(out, size, va("^3+%i", priv));
	}
}

/**
 * @brief Official card of a server slot (via its numeric address), -1.
 */
static int UI_VgBrowser_Official(int source, int n)
{
	char addr[MAX_ADDRESSLENGTH];

	trap_LAN_GetServerAddressString(source, n, addr, sizeof(addr));
	return UI_VgHub_OfficialIndex(addr);
}

/* ------------------------------------------------------------------ */
/* list rows                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Four ping bars (lit by vg_BrPingBars) and the ping number.
 */
static void UI_VgBrowser_PingCell(float x, float midY, int ping, fontHelper_t *mono)
{
	static vec4_t colors[5] =
	{
		{ .36f, .33f, .30f, 1.f },   /* unused (0 bars) */
		{ .90f, .28f, .30f, 1.f },   /* 1: red */
		{ .93f, .55f, .25f, 1.f },   /* 2: orange */
		{ .91f, .76f, .27f, 1.f },   /* 3: yellow */
		{ .40f, .84f, .35f, 1.f },   /* 4: green (mockup --ok) */
	};
	static vec4_t off = { .22f, .2f, .18f, 1.f };
	int           bars = vg_BrPingBars(ping), i;
	char          num[16];

	if (bars == 0)
	{
		Text_Paint_Ext(x, midY + 2.5f, .17f, .17f, vg_brDim, "...", 0, 0, 0, mono);
		return;
	}
	for (i = 0; i < 4; i++)
	{
		UI_FillRect(x + i * 2.6f, midY - 3.2f, 1.6f, 6.4f, i < bars ? colors[bars] : off);
	}
	Com_sprintf(num, sizeof(num), "%i", ping);
	Text_Paint_Ext(x + 13, midY + 2.6f, .17f, .17f, vg_brText, num, 0, 0, 0, mono);
}

qboolean UI_VgBrowser_PaintRow(itemDef_t *item, int index, float x, float y, float w, float h, qboolean selected)
{
	static char  info[MAX_STRING_CHARS];
	listBoxDef_t *lp;
	fontHelper_t *bold = &uiInfo.uiDC.Assets.fonts[UI_FONT_ARIBLK_16];
	fontHelper_t *mono = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	columnInfo_t *col;
	char         buf[MAX_SERVER_NAME_LENGTH];
	char         mod[24];
	float        midY = y + h * .5f, cx, cw;
	int          n, ping, official, clients, maxc;
	qboolean     vanguard, fav;

	if (!item || item->special != FEEDER_SERVERS || !item->window.name
	    || Q_stricmp(item->window.name, VG_BR_LISTNAME))
	{
		return qfalse;
	}
	lp = (listBoxDef_t *)item->typeData;
	if (!lp || lp->numColumns <= VG_SORT_MOD || index < 0 || index >= uiInfo.serverStatus.numDisplayServers)
	{
		return qfalse;
	}
	UI_VgBrowser_Register();
	col = lp->columnInfo;

	n = uiInfo.serverStatus.displayServers[index];
	trap_LAN_GetServerInfo(ui_netSource.integer, n, info, sizeof(info));
	ping     = Q_atoi(Info_ValueForKey(info, "ping"));
	vanguard = vg_BrIsVanguard(Info_ValueForKey(info, "game")) ? qtrue : qfalse;
	official = UI_VgBrowser_Official(ui_netSource.integer, n);
	fav      = trap_LAN_ServerIsInFavoriteList(ui_netSource.integer, n);

	/* row: selected = red wash with a bright left edge (mockup), all
	 * rows a hairline at the bottom */
	if (selected)
	{
		static vec4_t wash = { .6f, .11f, .11f, .38f };

		UI_FillRect(x, y, w, h, wash);
		UI_FillRect(x, y, 1.2f, h, vg_brRed);
	}
	UI_FillRect(x, y + h - .5f, w, .5f, vg_brSep);

	/* favourite star (a click on this column toggles it, upstream's
	 * UI_FeederSelectionClick reads the same column rect) */
	cx = x + col[SORT_FAVOURITES].pos;
	cw = col[SORT_FAVOURITES].width;
	UI_VgBrowser_Pic(cx + (cw - 8) * .5f, midY - 4, 8, 8, 0, 0, 1, 1,
	                 fav ? vg_br.star : vg_br.starOutline, fav ? vg_brGold : vg_brDim);

	/* name + badges. No answer yet: the address, like the stock list */
	cx = x + col[SORT_HOST].pos + 4;
	cw = col[SORT_HOST].width - 8;
	if (ping <= 0)
	{
		UI_VgBrowser_PaintFit(cx, midY + 3, .19f, vg_brMuted, Info_ValueForKey(info, "addr"), cw, bold);
	}
	else
	{
		float badges = 0, nameW;

		if (official >= 0)
		{
			badges += UI_VgBrowser_Badge(0, 0, __("OFFICIAL"), vg_brRed, qtrue, qfalse) + 3;
		}
		if (vanguard)
		{
			badges += UI_VgBrowser_Badge(0, 0, "VG", vg_brGold, qfalse, qfalse) + 3;
		}
		if (ui_netSource.integer == AS_LOCAL)
		{
			/* LAN entries name their net type like the stock list */
			/* ui_main.c's netnames table is static: same three names */
			static const char *nets[] = { "???", "UDP", "IPX" };
			int                nt     = Q_atoi(Info_ValueForKey(info, "nettype"));

			Com_sprintf(buf, sizeof(buf), "%s [%s]", Info_ValueForKey(info, "hostname"), nets[(nt >= 0 && nt < 3) ? nt : 0]);
		}
		else
		{
			Q_strncpyz(buf, Info_ValueForKey(info, "hostname"), sizeof(buf));
		}
		Q_TrimStr(buf);
		UI_VgBrowser_PaintFit(cx, midY + 3, .19f, vg_brText, buf, cw - badges, bold);
		nameW = Text_Width_Ext(buf, .19f, 0, bold);
		if (nameW > cw - badges)
		{
			nameW = cw - badges;
		}
		cx += nameW + 5;
		if (official >= 0)
		{
			cx += UI_VgBrowser_Badge(cx, midY, __("OFFICIAL"), vg_brRed, qtrue, qtrue) + 3;
		}
		if (vanguard)
		{
			UI_VgBrowser_Badge(cx, midY, "VG", vg_brGold, qfalse, qtrue);
		}
	}

	/* MOD: every mod named, VanguardMod in gold */
	vg_BrModName(Info_ValueForKey(info, "game"), mod, sizeof(mod));
	UI_VgBrowser_PaintFit(x + col[VG_SORT_MOD].pos + 4, midY + 3, .18f, vanguard ? vg_brGold : vg_brLabel, mod, col[VG_SORT_MOD].width - 6, bold);

	/* MAP */
	UI_VgBrowser_PaintFit(x + col[SORT_MAP].pos + 4, midY + 2.5f, .17f, vg_brLabel, Info_ValueForKey(info, "mapname"), col[SORT_MAP].width - 6, mono);

	/* PLAYERS + fill bar (official: its card colour, VanguardMod: gold,
	 * others: grey) */
	UI_VgBrowser_PlayersText(info, buf, sizeof(buf));
	cx = x + col[SORT_CLIENTS].pos + 4;
	cw = col[SORT_CLIENTS].width - 12;
	UI_VgBrowser_PaintFit(cx, midY + 1, .17f, vg_brText, buf, cw, mono);
	clients = Q_atoi(Info_ValueForKey(info, "clients"));
	maxc    = Q_atoi(Info_ValueForKey(info, "sv_maxclients"));
	UI_FillRect(cx, midY + 4.5f, cw, 1.4f, vg_brTrack);
	if (maxc > 0 && clients > 0)
	{
		float       f = (float)clients / (float)maxc;
		const char  *tag;
		vec4_t      tagColor;
		const float *barColor = vanguard ? vg_brGold : vg_brBarGrey;

		if (official >= 0 && UI_VgHub_OfficialTag(official, &tag, tagColor))
		{
			barColor = tagColor;
		}
		UI_FillRect(cx, midY + 4.5f, cw * (f > 1.f ? 1.f : f), 1.4f, barColor);
	}

	/* TYPE */
	if (ping > 0)
	{
		Text_Paint_Ext(x + col[SORT_GAME].pos + 4, midY + 2.5f, .15f, .15f, vg_brLabel,
		               UI_VgBrowser_GameShort(Q_atoi(Info_ValueForKey(info, "gametype"))), 0, 0, 0, mono);
	}

	/* PING */
	UI_VgBrowser_PingCell(x + col[SORT_PING].pos + 4, midY, ping, mono);
	return qtrue;
}

/* ------------------------------------------------------------------ */
/* sorting                                                             */
/* ------------------------------------------------------------------ */

int UI_VgBrowser_Compare(int source, int sortKey, int sortDir, int s1, int s2)
{
	if (vg_br.officialFirst.handle)
	{
		trap_Cvar_Update(&vg_br.officialFirst);
	}
	/* official servers on top, whatever column is sorted (owner's
	 * mockup); among themselves in card order */
	if (vg_br.officialFirst.integer)
	{
		int o1 = UI_VgBrowser_Official(source, s1);
		int o2 = UI_VgBrowser_Official(source, s2);

		if ((o1 >= 0) != (o2 >= 0))
		{
			return o1 >= 0 ? -1 : 1;
		}
		if (o1 >= 0 && o1 != o2)
		{
			return o1 < o2 ? -1 : 1;
		}
	}
	if (sortKey == VG_SORT_MOD)
	{
		char i1[MAX_STRING_CHARS], i2[MAX_STRING_CHARS];
		char m1[24], m2[24];
		int  res;

		trap_LAN_GetServerInfo(source, s1, i1, sizeof(i1));
		trap_LAN_GetServerInfo(source, s2, i2, sizeof(i2));
		vg_BrModName(Info_ValueForKey(i1, "game"), m1, sizeof(m1));
		vg_BrModName(Info_ValueForKey(i2, "game"), m2, sizeof(m2));
		res = strcmp(m1, m2);
		if (res == 0)
		{
			/* same mod: by player count, like the default sort */
			return trap_LAN_CompareServers(source, SORT_CLIENTS, sortDir, s1, s2);
		}
		res = res < 0 ? -1 : 1;
		return sortDir ? -res : res;
	}
	return trap_LAN_CompareServers(source, sortKey, sortDir, s1, s2);
}

/* ------------------------------------------------------------------ */
/* selection, favourites, join                                         */
/* ------------------------------------------------------------------ */

void UI_VgBrowser_Selected(void)
{
	/* ui_main.c already started the status request (it needs its
	 * static UI_BuildServerStatus); remember the server so the frame
	 * check below does not ask it a second time */
	vg_br.statusFor = UI_VgBrowser_SelectedServer();
}

void UI_VgBrowser_JoinLine(const char *addr, char *out, int size)
{
	char twin[MAX_ADDRESSLENGTH];

	twin[0] = '\0';
	/* IPv6 FIX (ROADMAP "IPv6 clients are dropped by the game server").
	 * ETLegacy game servers - VanguardMod before v0.23.0 included - check the client's
	 * "ip" userinfo with an IPv4-only parser and drop IPv6 clients with
	 * "Malformed IP in userinfo". A server that listens on both families
	 * shows up twice (LAN: IPv4 broadcast + IPv6 multicast, internet:
	 * IPv6 master). Joining its IPv6 entry got the player kicked at once.
	 * So: for an IPv6 entry look for an IPv4 entry of the same server
	 * (same host name and port) in the same list and connect there. An
	 * IPv6-only server has no twin and is joined as listed (VanguardMod
	 * v0.23.0 servers accept IPv6, g_vg_ipaddr.c; the twin rule stays
	 * because the list mixes servers of every mod and version). */
	if (vg_BrIsIPv6(addr))
	{
		char info[MAX_STRING_CHARS];
		char host[MAX_SERVER_NAME_LENGTH];
		int  count = trap_LAN_GetServerCount(ui_netSource.integer);
		int  port  = vg_BrPort(addr);
		int  i;

		host[0] = '\0';
		for (i = 0; i < count; i++)
		{
			char a[MAX_ADDRESSLENGTH];

			trap_LAN_GetServerAddressString(ui_netSource.integer, i, a, sizeof(a));
			if (!Q_stricmp(a, addr))
			{
				trap_LAN_GetServerInfo(ui_netSource.integer, i, info, sizeof(info));
				Q_strncpyz(host, Info_ValueForKey(info, "hostname"), sizeof(host));
				break;
			}
		}
		for (i = 0; host[0] && i < count; i++)
		{
			char a[MAX_ADDRESSLENGTH];

			trap_LAN_GetServerAddressString(ui_netSource.integer, i, a, sizeof(a));
			if (vg_BrIsIPv6(a) || vg_BrPort(a) != port)
			{
				continue;
			}
			trap_LAN_GetServerInfo(ui_netSource.integer, i, info, sizeof(info));
			if (!strcmp(Info_ValueForKey(info, "hostname"), host))
			{
				Q_strncpyz(twin, a, sizeof(twin));
				Com_Printf("^3server browser: joining %s (IPv4) instead of %s - the server drops IPv6 clients\n", twin, addr);
				break;
			}
		}
	}
	Com_sprintf(out, size, "connect %s\n", twin[0] ? twin : addr);
}

static void UI_VgBrowser_ToggleFavorite(void)
{
	char info[MAX_STRING_CHARS];
	char addr[MAX_ADDRESSLENGTH];
	char name[MAX_SERVER_NAME_LENGTH];
	int  n = UI_VgBrowser_SelectedServer();

	if (n < 0)
	{
		return;
	}
	trap_LAN_GetServerInfo(ui_netSource.integer, n, info, sizeof(info));
	Q_strncpyz(addr, Info_ValueForKey(info, "addr"), sizeof(addr));
	Q_strncpyz(name, Info_ValueForKey(info, "hostname"), sizeof(name));
	if (!addr[0])
	{
		return;
	}
	/* same calls as upstream's star-column click (ui_main.c,
	 * UI_FeederSelectionClick), as a button for keyboard players */
	if (trap_LAN_ServerIsInFavoriteList(ui_netSource.integer, n))
	{
		trap_LAN_RemoveServer(AS_FAVORITES, addr);
		/* on the FAVORITES tab the entry has to leave the list now */
		if (ui_netSource.integer == AS_FAVORITES)
		{
			UI_VgBrowser_RebuildList();
		}
	}
	else if (name[0])
	{
		int res = trap_LAN_AddServer(AS_FAVORITES, name, addr);

		if (res == -1)
		{
			Com_Printf("%s", __("Favorite list full\n"));
		}
	}
}

void UI_VgBrowser_Script(char **args)
{
	const char *action;

	if (!String_Parse(args, &action))
	{
		return;
	}
	if (!Q_stricmp(action, "togglefav"))
	{
		UI_VgBrowser_ToggleFavorite();
	}
	else if (!Q_stricmp(action, "officialfirst"))
	{
		trap_Cvar_Set("ui_vgBrowserOfficialFirst", vg_br.officialFirst.integer ? "0" : "1");
		trap_Cvar_Update(&vg_br.officialFirst);
		UI_ServersSort(uiInfo.serverStatus.sortKey, qtrue);
	}
	else if (!Q_stricmp(action, "search"))
	{
		/* typing a name means "show servers with this name": switch the
		 * name filter on, but keep "exclude" (2) if the player chose it
		 * in the FILTERS popup */
		if (trap_Cvar_VariableValue("ui_browserServerNameFilterCheckBox") == 0.f)
		{
			trap_Cvar_Set("ui_browserServerNameFilterCheckBox", "1");
		}
	}
}

void UI_VgBrowser_Frame(void)
{
	menuDef_t *menu = Menus_FindByName("playonline");
	int       n;

	if (!menu || !(menu->window.flags & WINDOW_VISIBLE))
	{
		vg_br.statusFor = -2;   /* page closed: ask again when it opens */
		return;
	}
	n = UI_VgBrowser_SelectedServer();
	/* "-1" with no server selected: neither ADD nor REMOVE FAVORITE is
	 * shown (showCvar "0" / "1"), a button without a target is noise */
	trap_Cvar_Set("ui_vgbr_isfav", n < 0 ? "-1" : (trap_LAN_ServerIsInFavoriteList(ui_netSource.integer, n) ? "1" : "0"));

	/* a selection that did not come from a click (UpdateFilter picks
	 * row 0 before the page is visible, a list rebuild moves it) still
	 * gets its status answer for the player list; a click already asked
	 * (UI_FeederSelection), so the same server is not asked twice */
	if (n != vg_br.statusFor)
	{
		vg_br.statusFor = n;
		if (n >= 0)
		{
			UI_VgBrowser_RequestStatus(n);
		}
	}
}

/* ------------------------------------------------------------------ */
/* detail panel                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Players of the selected server from the status answer the
 * ui already parsed (uiInfo.serverStatusInfo, filled by the request
 * ui_main.c starts on selection). Names joined with " · ", wrapped on
 * up to three lines, the rest as "+N". Returns the y under the text.
 */
static float UI_VgBrowser_DrawPlayers(float x, float y, float w, const char *addr)
{
	fontHelper_t       *mono = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	serverStatusInfo_t *si   = &uiInfo.serverStatusInfo;
	const float        sc    = .15f, lineH = 10.f;
	char               line[256], name[64];
	int                i, start = -1, total = 0, shown = 0, lines = 0;
	float              lw    = 0;

	if (Q_stricmp(si->address, addr) || si->numLines <= 0)
	{
		Text_Paint_Ext(x, y + 7, sc, sc, vg_brDim, "...", 0, 0, 0, mono);
		return y + lineH;
	}
	for (i = 0; i < si->numLines; i++)
	{
		if (si->lines[i][0] && !Q_stricmp(si->lines[i][0], "num"))
		{
			start = i + 1;
			break;
		}
	}
	if (start < 0 || start >= si->numLines)
	{
		Text_Paint_Ext(x, y + 7, sc, sc, vg_brDim, __("no players"), 0, 0, 0, mono);
		return y + lineH;
	}
	total   = si->numLines - start;
	line[0] = '\0';
	for (i = start; i < si->numLines && lines < 3; i++)
	{
		char  piece[80];
		float pw;

		vg_BrPlayerName(si->lines[i][3], name, sizeof(name));
		Com_sprintf(piece, sizeof(piece), "%s%s", line[0] ? " ^9·^7 " : "", name);
		pw = Text_Width_Ext(piece, sc, 0, mono);
		if (lw + pw > w && line[0])
		{
			Text_Paint_Ext(x, y + 7 + lines * lineH, sc, sc, vg_brText, line, 0, 0, 0, mono);
			lines++;
			line[0] = '\0';
			lw      = 0;
			if (lines >= 3)
			{
				break;
			}
			Q_strncpyz(piece, name, sizeof(piece));
			pw = Text_Width_Ext(piece, sc, 0, mono);
		}
		Q_strcat(line, sizeof(line), piece);
		lw += pw;
		shown++;
	}
	if (shown < total)
	{
		Q_strcat(line, sizeof(line), va(" ^9· +%i", total - shown));
	}
	if (line[0] && lines < 3)
	{
		Text_Paint_Ext(x, y + 7 + lines * lineH, sc, sc, vg_brText, line, 0, 0, 0, mono);
		lines++;
	}
	return y + lines * lineH;
}

/**
 * @brief Detail panel of the selected server (mockup right column).
 */
static void UI_VgBrowser_DrawDetail(float x, float y, float w, float h)
{
	static char  info[MAX_STRING_CHARS];
	fontHelper_t *bold  = &uiInfo.uiDC.Assets.fonts[UI_FONT_ARIBLK_16];
	fontHelper_t *mono  = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	float        shotH  = w * .48f, pad = 9, cy, colW;
	char         buf[128], addr[MAX_ADDRESSLENGTH];
	const char   *tag   = NULL, *mapname;
	vec4_t       tagColor;
	int          n      = UI_VgBrowser_SelectedServer(), official, ping;
	qhandle_t    filters[6];
	int          i, nf = 0;

	UI_VgBrowser_Register();
	if (n < 0)
	{
		Q_strncpyz(buf, __("No server selected"), sizeof(buf));
		Text_Paint_Ext(x + (w - Text_Width_Ext(buf, .17f, 0, mono)) * .5f, y + h * .4f, .17f, .17f, vg_brDim, buf, 0, 0, 0, mono);
		return;
	}
	trap_LAN_GetServerInfo(ui_netSource.integer, n, info, sizeof(info));
	trap_LAN_GetServerAddressString(ui_netSource.integer, n, addr, sizeof(addr));
	ping     = Q_atoi(Info_ValueForKey(info, "ping"));
	official = UI_VgHub_OfficialIndex(addr);
	mapname  = Info_ValueForKey(info, "mapname");

	/* map picture: the shared resolver (ui_vg_hub.c UI_VgHub_DrawMapShot)
	 * - the map's own levelshot or command map cropped to the panel, else
	 * the placeholder with "NO PREVIEW" / "map not installed - downloads
	 * on join". Not the stock uiInfo.serverStatus.currentServerPreview any
	 * more: that is "unknownmap" for every map the client lacks and was
	 * an empty black box when the shader did not load. */
	UI_VgHub_DrawMapShot(x + .5f, y + .5f, w - 1, shotH, mapname, VG_MAPSHOT_F_JOINHINT, vg_br.fade);

	/* tag: the official card's tag ("FUN") in its colour, "VG" for any
	 * other VanguardMod server */
	if (official >= 0 && UI_VgHub_OfficialTag(official, &tag, tagColor) && tag[0])
	{
		float tw = Text_Width_Ext(tag, .19f, 0, bold);

		UI_FillRect(x + 7, y + 7, tw + 10, 14, tagColor);
		Text_Paint_Ext(x + 12, y + 18, .19f, .19f, vg_brWhite, tag, 0, 0, 0, bold);
	}
	else if (vg_BrIsVanguard(Info_ValueForKey(info, "game")))
	{
		UI_VgBrowser_Badge(x + 7, y + 13, "VG", vg_brGold, qfalse, qtrue);
	}
	if (mapname[0])
	{
		Com_sprintf(buf, sizeof(buf), __("map: %s"), mapname);
		Text_Paint_Ext(x + 8, y + shotH - 6, .19f, .19f, vg_brText, buf, 0, 0, ITEM_TEXTSTYLE_SHADOWED, mono);
	}

	/* name, address · mod */
	cy = y + shotH + 18;
	UI_VgBrowser_PaintFit(x + pad, cy, .22f, vg_brText, ping > 0 ? Info_ValueForKey(info, "hostname") : addr, w - 2 * pad, bold);
	{
		char modname[24];

		vg_BrModName(Info_ValueForKey(info, "game"), modname, sizeof(modname));
		Com_sprintf(buf, sizeof(buf), "%s  ·  %s", addr, modname);
		UI_VgBrowser_PaintFit(x + pad, cy + 10, .14f, vg_brMuted, buf, w - 2 * pad, mono);
	}

	/* PLAYERS / PING / TYPE */
	cy  += 24;
	colW = (w - 2 * pad) / 3;
	Text_Paint_Ext(x + pad, cy, .13f, .13f, vg_brMuted, __("PLAYERS"), 0, 0, 0, mono);
	Text_Paint_Ext(x + pad + colW, cy, .13f, .13f, vg_brMuted, __("PING"), 0, 0, 0, mono);
	Text_Paint_Ext(x + pad + 2 * colW, cy, .13f, .13f, vg_brMuted, __("TYPE"), 0, 0, 0, mono);
	/* each value stays inside its column (4 units gap to the next) */
	UI_VgBrowser_PlayersText(info, buf, sizeof(buf));
	UI_VgBrowser_PaintShrink(x + pad, cy + 14, .25f, vg_brText, buf, colW - 4, bold);
	Com_sprintf(buf, sizeof(buf), ping > 0 ? "%i ms" : "...", ping);
	UI_VgBrowser_PaintShrink(x + pad + colW, cy + 14, .25f, vg_brText, buf, colW - 4, bold);
	if (ping > 0)
	{
		UI_VgBrowser_PaintShrink(x + pad + 2 * colW, cy + 14, .25f, vg_brText, UI_VgBrowser_GameShort(Q_atoi(Info_ValueForKey(info, "gametype"))), colW - 4, bold);
	}

	/* PLAYERS (names) */
	cy += 26;
	Text_Paint_Ext(x + pad, cy, .13f, .13f, vg_brMuted, __("PLAYER LIST"), 0, 0, 0, mono);
	cy = UI_VgBrowser_DrawPlayers(x + pad, cy + 3, w - 2 * pad, addr);

	/* SETTINGS: the stock filter icons of this server (password, friendly
	 * fire, max lives, weapon limits, anti-lag, balanced teams) - the old
	 * list had them in a FILTERS column */
	if (ping > 0)
	{
		if (Q_atoi(Info_ValueForKey(info, "needpass")))
		{
			filters[nf++] = uiInfo.passwordFilter;
		}
		if (Q_atoi(Info_ValueForKey(info, "friendlyFire")))
		{
			filters[nf++] = uiInfo.friendlyFireFilter;
		}
		if (Q_atoi(Info_ValueForKey(info, "maxlives")))
		{
			filters[nf++] = uiInfo.maxLivesFilter;
		}
		if (Q_atoi(Info_ValueForKey(info, "weaprestrict")) < 100)
		{
			filters[nf++] = uiInfo.weaponRestrictionsFilter;
		}
		if (Q_atoi(Info_ValueForKey(info, "g_antilag")))
		{
			filters[nf++] = uiInfo.antiLagFilter;
		}
		if (Q_atoi(Info_ValueForKey(info, "balancedteams")))
		{
			filters[nf++] = uiInfo.teamBalanceFilter;
		}
		if (nf > 0 && cy + 22 < y + h - 28)
		{
			cy += 8;
			Text_Paint_Ext(x + pad, cy, .13f, .13f, vg_brMuted, __("SETTINGS"), 0, 0, 0, mono);
			for (i = 0; i < nf; i++)
			{
				UI_VgBrowser_Pic(x + pad + i * 12, cy + 4, 9, 9, 0, 0, 1, 1, filters[i], NULL);
			}
		}
	}
}

/**
 * @brief "Filtered/Total: n/m" (upstream's cvar text) right-aligned.
 */
static void UI_VgBrowser_DrawCount(float x, float y, float w, float h)
{
	fontHelper_t *mono = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	char         buf[256];
	float        tw;

	trap_Cvar_VariableStringBuffer("ui_tmp_ServersFiltered", buf, sizeof(buf));
	tw = Text_Width_Ext(buf, .15f, 0, mono);
	Text_Paint_Ext(x + w - tw, y + h * .5f + 2.8f, .15f, .15f, vg_brMuted, buf, 0, 0, 0, mono);
}

/**
 * @brief Placeholder "SERVER NAME" in the empty search field (mockup).
 * A menu text item cannot do it: "showCvar { "" }" never matches, the
 * menu parser drops the empty string from the list, so the hint stayed
 * hidden. Drawn only while ui_browserMapFilter is empty.
 */
static void UI_VgBrowser_DrawSearchHint(float x, float y, float w, float h)
{
	fontHelper_t *mono = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	char         buf[8];

	(void)w;
	trap_Cvar_VariableStringBuffer("ui_browserMapFilter", buf, sizeof(buf));
	if (buf[0])
	{
		return;
	}
	Text_Paint_Ext(x + 7, y + h * .5f + 2.6f, .14f, .14f, vg_brDim, __("SERVER NAME"), 0, 0, 0, mono);
}

qboolean UI_VgBrowser_OwnerDraw(int ownerDraw, int special, float x, float y, float w, float h)
{
	(void)special;
	switch (ownerDraw)
	{
	case UI_VG_BR_DETAIL:
		UI_VgBrowser_DrawDetail(x, y, w, h);
		return qtrue;
	case UI_VG_BR_COUNT:
		UI_VgBrowser_DrawCount(x, y, w, h);
		return qtrue;
	case UI_VG_BR_HINT:
		UI_VgBrowser_DrawSearchHint(x, y, w, h);
		return qtrue;
	default:
		return qfalse;
	}
}
