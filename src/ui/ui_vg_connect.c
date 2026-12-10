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
 * ui_vg_connect.c - the connect / download screen in the server hub look
 * (menu redesign stage 2, owner-approved mockup "connect.png").
 *
 * Upstream drew a 4:3 campaign-map picture with a narrow text column
 * ("Connecting to: ... Awaiting challenge...3 ..."); on 16:9 the sides
 * were filled with a tile pattern. This screen uses the full width:
 *
 *   top bar   emblem, VANGUARD^1MOD, "CONNECTING // <address>"
 *   left      CONNECTING... / DOWNLOADING..., the server's name big, a
 *             "map · game type · players" line (when known), the
 *             download box (file, bytes, bar, rate, time left, percent)
 *             and the four connection steps with state dots
 *   right     NEWS (newest entry of changelogs/news.txt, like the main
 *             menu) and COMMUNITY (vanguardmod.com/discord)
 *   bottom    "ESC cancel"
 *
 * Every upstream information stays: the packet counters of "Awaiting
 * connection/challenge", the engine's message string (errors such as
 * "Server is full"), the update server's motd, the "client outdated"
 * notice and the disconnected download (ui_dl_running). The ownerdraw
 * mode (UI_LOADPANEL as background of popup_password / popup_server-
 * redirect) still draws no status, like upstream: the popup on top
 * shows what matters.
 *
 * What the server is: during the connect the client only knows the
 * address (serverinfo comes with the gamestate). The name, map and
 * players are taken from what the ui already knows about that address:
 * a QUICK JOIN card of the hub (ui_vg_hub.c) or an entry of the server
 * browser's lists. Neither found = the address is the title.
 */

#include "ui_local.h"
#include "ui_shared.h"
#include "ui_vg_hub.h"

#define VG_CN_LOOKUP_MS 1000   /* retry interval while the server is not found in any list */

/* palette (etmain/ui/vg_hubpage.h, mockup base.css) */
static vec4_t vg_cnBack    = { .039f, .035f, .031f, 1.f };
static vec4_t vg_cnBar     = { .055f, .047f, .04f, .92f };
static vec4_t vg_cnCard    = { .055f, .047f, .04f, .86f };
static vec4_t vg_cnBorder  = { .17f, .15f, .14f, 1.f };
static vec4_t vg_cnText    = { .91f, .89f, .86f, 1.f };
static vec4_t vg_cnMuted   = { .54f, .52f, .48f, 1.f };
static vec4_t vg_cnDim     = { .36f, .33f, .30f, 1.f };
static vec4_t vg_cnMid     = { .29f, .27f, .24f, 1.f };
static vec4_t vg_cnRed     = { .90f, .28f, .30f, 1.f };
static vec4_t vg_cnRedDark = { .6f, .11f, .11f, 1.f };
static vec4_t vg_cnRedSoft = { .95f, .55f, .51f, 1.f };
static vec4_t vg_cnGreen   = { .40f, .84f, .35f, 1.f };
static vec4_t vg_cnTrack   = { .13f, .12f, .11f, 1.f };

/* what is known about the server being connected to (cached per address) */
static struct
{
	char for_[MAX_STRING_CHARS];   /* cstate.servername the data belongs to */
	int nextLookup;                /* realTime of the next retry, 0 = found */
	qboolean found;
	char title[MAX_SERVER_NAME_LENGTH];
	char map[64];
	int gametype;                  /* -1 = unknown */
	int players, maxPlayers;       /* -1 = unknown */
	qhandle_t shot;                /* map picture (own levelshot or placeholder), 0 = server unknown */
} vg_cn;

/**
 * @brief Picture in virtual (widened 640x480) coordinates, optional tint.
 */
static void UI_VgConnect_Pic(float x, float y, float w, float h, float s0, float t0, float s1, float t1, qhandle_t sh, const float *tint)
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

static void UI_VgConnect_Box(float x, float y, float w, float h)
{
	UI_FillRect(x, y, w, h, vg_cnCard);
	UI_FillRect(x, y, w, .5f, vg_cnBorder);
	UI_FillRect(x, y + h - .5f, w, .5f, vg_cnBorder);
	UI_FillRect(x, y, .5f, h, vg_cnBorder);
	UI_FillRect(x + w - .5f, y, .5f, h, vg_cnBorder);
}

/**
 * @brief Paint text cut at the end until it fits maxW (colour codes
 * have no width). A long server name must not run into the news box.
 */
static void UI_VgConnect_PaintFit(float x, float y, float scale, const float *color, const char *text, float maxW, fontHelper_t *font)
{
	char buf[MAX_STRING_CHARS];
	int  len;

	Q_strncpyz(buf, text, sizeof(buf));
	len = (int)strlen(buf);
	while (len > 0 && Text_Width_Ext(buf, scale, 0, font) > maxW)
	{
		buf[--len] = '\0';
		if (len > 0 && buf[len - 1] == Q_COLOR_ESCAPE)
		{
			buf[--len] = '\0';
		}
	}
	Text_Paint_Ext(x, y, scale, scale, (float *)color, buf, 0, 0, 0, font);
}

/**
 * @brief Paint text wrapped to width w, at most maxLines lines; returns
 * the number of lines drawn. BG_FitTextToWidth_Ext inserts the line
 * breaks (the same helper upstream's panel used).
 */
static int UI_VgConnect_PaintWrapped(float x, float y, float lineH, float scale, const float *color, const char *text, float w, int maxLines, fontHelper_t *font)
{
	char buf[1024];
	char *p, *start;
	int  lines = 0;

	Q_strncpyz(buf, text, sizeof(buf));
	BG_FitTextToWidth_Ext(buf, scale, w, sizeof(buf), font);
	start = p = buf;
	for (;; p++)
	{
		if (*p == '\n' || *p == '\0')
		{
			qboolean end = (*p == '\0') ? qtrue : qfalse;

			*p = '\0';
			if (*start && lines < maxLines)
			{
				Text_Paint_Ext(x, y + lines * lineH, scale, scale, (float *)color, start, 0, 0, 0, font);
				lines++;
			}
			if (end)
			{
				break;
			}
			start = p + 1;
		}
	}
	return lines;
}

/**
 * @brief Find what the ui knows about the server at addr: an official
 * card first (has a title from the list file), then the browser lists
 * (internet, favourites, LAN). Runs once per address; a miss is retried
 * every second (the browser may still be filling in the entry).
 */
static void UI_VgConnect_Lookup(const char *addr)
{
	static const int sources[3] = { AS_GLOBAL, AS_FAVORITES, AS_LOCAL };
	char             info[MAX_STRING_CHARS];
	int              s, i;

	if (Q_stricmp(vg_cn.for_, addr))
	{
		Com_Memset(&vg_cn, 0, sizeof(vg_cn));
		Q_strncpyz(vg_cn.for_, addr, sizeof(vg_cn.for_));
		vg_cn.gametype = vg_cn.players = vg_cn.maxPlayers = -1;
	}
	if (vg_cn.found || uiInfo.uiDC.realTime < vg_cn.nextLookup)
	{
		return;
	}
	vg_cn.nextLookup = uiInfo.uiDC.realTime + VG_CN_LOOKUP_MS;

	if (UI_VgHub_ServerForAddress(addr, vg_cn.title, sizeof(vg_cn.title), vg_cn.map, sizeof(vg_cn.map),
	                              &vg_cn.gametype, &vg_cn.players, &vg_cn.maxPlayers))
	{
		vg_cn.found = qtrue;
	}
	for (s = 0; s < 3 && !vg_cn.found; s++)
	{
		int count = trap_LAN_GetServerCount(sources[s]);

		for (i = 0; i < count; i++)
		{
			char a[MAX_ADDRESSLENGTH];

			trap_LAN_GetServerAddressString(sources[s], i, a, sizeof(a));
			if (Q_stricmp(a, addr))
			{
				continue;
			}
			trap_LAN_GetServerInfo(sources[s], i, info, sizeof(info));
			if (Q_atoi(Info_ValueForKey(info, "ping")) <= 0)
			{
				continue;   /* never answered: no name / map to show */
			}
			Q_strncpyz(vg_cn.title, Info_ValueForKey(info, "hostname"), sizeof(vg_cn.title));
			Q_strncpyz(vg_cn.map, Info_ValueForKey(info, "mapname"), sizeof(vg_cn.map));
			vg_cn.gametype   = Q_atoi(Info_ValueForKey(info, "gametype"));
			vg_cn.players    = Q_atoi(Info_ValueForKey(info, "clients"));
			vg_cn.maxPlayers = Q_atoi(Info_ValueForKey(info, "sv_maxclients"));
			vg_cn.found      = qtrue;
			break;
		}
	}
}

/**
 * @brief Long game type name ("Objective") from the ui's gametype table.
 */
static const char *UI_VgConnect_GameName(int gametype)
{
	int i;

	for (i = 0; i < uiInfo.numGameTypes; i++)
	{
		if (uiInfo.gameTypes[i].gtEnum == gametype)
		{
			/* the table holds the English names (gametypes.txt); the
			 * catalogue has them from upstream's menus ("Objective" =
			 * "Ziele"), so translate at runtime */
			return __(uiInfo.gameTypes[i].gameType);
		}
	}
	return NULL;
}

/**
 * @brief The download box: file, bytes, bar, rate, time left, percent.
 * Returns the box height.
 */
static float UI_VgConnect_DrawDownload(float x, float y, float w, const char *name)
{
	fontHelper_t *mono  = &uiInfo.uiDC.Assets.bg_loadscreenfont2;
	int          size   = (int)trap_Cvar_VariableValue("cl_downloadSize");
	int          count  = (int)trap_Cvar_VariableValue("cl_downloadCount");
	int          start  = (int)trap_Cvar_VariableValue("cl_downloadTime");
	const float  h      = 52, pad = 11;
	char         a[32], b[32], line[128], left[64];
	float        tw, frac = 0;

	UI_VgConnect_Box(x, y, w, h);
	UI_ReadableSize(a, sizeof(a), count);
	UI_ReadableSize(b, sizeof(b), size);
	if (size > 0)
	{
		Com_sprintf(line, sizeof(line), "%s / %s", a, b);
		frac = (float)count / (float)size;
		frac = frac > 1.f ? 1.f : (frac < 0.f ? 0.f : frac);
	}
	else
	{
		Q_strncpyz(line, a, sizeof(line));
	}
	tw = Text_Width_Ext(line, .17f, 0, mono);
	UI_VgConnect_PaintFit(x + pad, y + 15, .17f, vg_cnText, name, w - 2 * pad - tw - 10, mono);
	Text_Paint_Ext(x + w - pad - tw, y + 15, .17f, .17f, vg_cnText, line, 0, 0, 0, mono);

	UI_FillRect(x + pad, y + 23, w - 2 * pad, 4, vg_cnTrack);
	if (frac > 0)
	{
		UI_FillRect(x + pad, y + 23, (w - 2 * pad) * frac, 4, vg_cnRedDark);
		UI_FillRect(x + pad + (w - 2 * pad) * frac * .5f, y + 23, (w - 2 * pad) * frac * .5f, 4, vg_cnRed);
	}

	/* rate and time left: upstream waits for 4 KB and a start time
	 * before it estimates, so do we ("estimating...") */
	if (count >= 4096 && start && uiInfo.uiDC.realTime - start >= 1000)
	{
		int rate = count / ((uiInfo.uiDC.realTime - start) / 1000);

		UI_ReadableSize(a, sizeof(a), rate);
		if (rate > 0 && size > count)
		{
			UI_PrintTime(b, sizeof(b), (size - count) / rate);
			Com_sprintf(left, sizeof(left), __("about %s left"), b);
		}
		else
		{
			left[0] = '\0';
		}
		Com_sprintf(line, sizeof(line), "%s/%s%s%s", a, __("sec"), left[0] ? "  ·  " : "", left);
	}
	else
	{
		Com_sprintf(line, sizeof(line), "%s...", __("estimating"));
	}
	Text_Paint_Ext(x + pad, y + 41, .16f, .16f, vg_cnMuted, line, 0, 0, 0, mono);
	if (size > 0)
	{
		Com_sprintf(line, sizeof(line), "%i%%", (int)(frac * 100.f));
		tw = Text_Width_Ext(line, .16f, 0, mono);
		Text_Paint_Ext(x + w - pad - tw, y + 41, .16f, .16f, vg_cnMuted, line, 0, 0, 0, mono);
	}
	return h;
}

/**
 * @brief The four connection steps with state dots: done = green, the
 * running one = red with a glow, not yet = an empty ring. active = index
 * of the running step (4 = all done).
 */
static float UI_VgConnect_DrawSteps(float x, float y, float w, int active, int packets, qboolean downloading)
{
	static qhandle_t disc, dot;
	fontHelper_t     *mono = &uiInfo.uiDC.Assets.bg_loadscreenfont2;
	const float      rowH  = 17.8f, pad = 11, h = 4 * rowH + 10;
	const char       *labels[4];
	int              i;

	if (!disc)
	{
		disc = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_disc");
		dot  = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_dot");
	}
	/* upstream's own msgids, so the German catalogue already has them */
	labels[0] = __("Awaiting connection...%i");
	labels[1] = __("Awaiting challenge...%i");
	labels[2] = __("DOWNLOADING...");
	labels[3] = __("Awaiting gamestate...");

	UI_VgConnect_Box(x, y, w, h);
	for (i = 0; i < 4; i++)
	{
		float       cy    = y + 5 + i * rowH + rowH * .5f;
		const float *col  = vg_cnText;
		char        text[128];

		if (i < 2)
		{
			/* the packet count only on the running step, like upstream */
			if (i == active)
			{
				Com_sprintf(text, sizeof(text), labels[i], packets);
			}
			else
			{
				Q_strncpyz(text, labels[i], sizeof(text));
				if (strlen(text) >= 2 && !Q_stricmp(text + strlen(text) - 2, "%i"))
				{
					text[strlen(text) - 2] = '\0';
				}
			}
		}
		else
		{
			Q_strncpyz(text, labels[i], sizeof(text));
		}

		if (i < active)
		{
			UI_VgConnect_Pic(x + pad, cy - 3.1f, 6.2f, 6.2f, 0, 0, 1, 1, disc, vg_cnGreen);
		}
		else if (i == active)
		{
			UI_VgConnect_Pic(x + pad - 3, cy - 6.1f, 12.2f, 12.2f, 0, 0, 1, 1, dot, NULL);
		}
		else
		{
			UI_VgConnect_Pic(x + pad, cy - 3.1f, 6.2f, 6.2f, 0, 0, 1, 1, disc, vg_cnMid);
			UI_VgConnect_Pic(x + pad + .6f, cy - 2.5f, 5.f, 5.f, 0, 0, 1, 1, disc, vg_cnBack);
			col = vg_cnDim;
		}
		/* no download on this connect: the step is passed, say so */
		if (i == 2 && !downloading && active > 2)
		{
			Q_strncpyz(text, __("Downloads: none needed"), sizeof(text));
		}
		Text_Paint_Ext(x + pad + 13, cy + 2.6f, .17f, .17f, (float *)col, text, 0, 0, 0, mono);
	}
	return h;
}

/**
 * @brief "ESC cancel" bottom right (same look as the hub pages' hints).
 */
static void UI_VgConnect_DrawHint(float right, float y)
{
	fontHelper_t *mono = &uiInfo.uiDC.Assets.bg_loadscreenfont2;
	const char   *word = __("cancel");
	float        ww    = Text_Width_Ext(word, .15f, 0, mono);
	float        kw    = Text_Width_Ext("ESC", .15f, 0, mono) + 8;
	float        x     = right - ww;

	Text_Paint_Ext(x, y + 8.8f, .15f, .15f, vg_cnMuted, (char *)word, 0, 0, 0, mono);
	x -= 5 + kw;
	UI_VgConnect_Box(x, y, kw, 12);
	Text_Paint_Ext(x + 4, y + 8.8f, .15f, .15f, vg_cnText, "ESC", 0, 0, 0, mono);
}

/**
 * @brief Draw the whole connect screen.
 * @param[in] ownerdraw  qtrue = background of a popup (no status), as upstream
 */
void UI_VgConnect_Draw(qboolean ownerdraw)
{
	static qhandle_t shGlow, shShade, shLine, shLogo;
	uiClientState_t  cstate;
	fontHelper_t     *bold = &uiInfo.uiDC.Assets.bg_loadscreenfont1;
	fontHelper_t     *mono = &uiInfo.uiDC.Assets.bg_loadscreenfont2;
	char             downloadName[MAX_INFO_VALUE];
	char             buf[MAX_STRING_CHARS];
	const char       *addr, *motd, *nv, *nt, *nx;
	float            W, lx, lw, rx, rw, y, cy;
	qboolean         downloading;

	if (!shGlow)
	{
		shGlow  = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_glow");
		shShade = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_shade");
		shLine  = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_redline");
		shLogo  = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/logo_small");
	}

	/* the virtual screen is 640x480 widened to the aspect (like
	 * __WINDOW_WIDTH of the menus): the layout uses all of it */
	W  = 640.f + 2.f * Cui_WideXoffset();
	lx = W * .0625f;
	lw = W * .52f;
	rx = W * .646f;
	rw = W * .292f;

	trap_GetClientState(&cstate);
	addr = cstate.servername;
	trap_Cvar_VariableStringBuffer("cl_downloadName", downloadName, sizeof(downloadName));
	downloading = downloadName[0] ? qtrue : qfalse;
	UI_VgConnect_Lookup(addr);
	/* the map picture: asked every frame from the shared resolver
	 * (ui_vg_hub.c, cached, so this is a table lookup), not once per
	 * lookup - a map that finishes downloading during this screen then
	 * switches from the placeholder to its own levelshot. The resolver
	 * checks the files first: an unknown map logs no "missing levelshot"
	 * warning (why the old code asked for maps/<map>.bsp) and no name is
	 * registered before its file exists. */
	vg_cn.shot = (vg_cn.found && vg_cn.map[0]) ? UI_VgHub_MapShot(vg_cn.map, NULL) : 0;

	/* backdrop: the target map's picture (cropped to fill, darkened) when
	 * the server is known - its own levelshot, or for a map the client
	 * does not have yet the placeholder art (no label: it is a
	 * backdrop, the map line below names the map) - else the hub's glow */
	UI_FillRect(0, 0, W, 480, vg_cnBack);
	if (vg_cn.shot)
	{
		float aspect = W / 480.f;   /* levelshots are square: show the middle band */

		UI_VgConnect_Pic(0, 0, W, 480, 0, .5f - .5f / aspect, 1, .5f + .5f / aspect, vg_cn.shot, NULL);
		{
			static vec4_t veil = { .039f, .035f, .031f, .74f };

			UI_FillRect(0, 0, W, 480, veil);
		}
	}
	else
	{
		UI_VgConnect_Pic(0, 0, W, 480, 0, 0, 1, 1, shGlow, NULL);
	}
	UI_VgConnect_Pic(0, 0, W, 480, 0, 0, 1, 1, shShade, NULL);

	/* top bar */
	UI_FillRect(0, 0, W, 40, vg_cnBar);
	UI_VgConnect_Pic(0, 40, W, .6f, 0, 0, 1, 1, shLine, NULL);
	UI_VgConnect_Pic(14, 5, 30, 30, 0, 0, 1, 1, shLogo, NULL);
	Text_Paint_Ext(52, 22, .3f, .3f, vg_cnText, "VANGUARD^1MOD", 0, 0, 0, bold);
	Com_sprintf(buf, sizeof(buf), "%s ^1//^9 %s", __("CONNECTING"), addr);
	UI_VgConnect_PaintFit(53, 32, .14f, vg_cnDim, buf, W * .6f, mono);

	/* left: state, server name, map line */
	y = 89;
	Text_Paint_Ext(lx, y + 7, .15f, .15f, vg_cnMuted, downloading ? __("DOWNLOADING...") : __("CONNECTING..."), 0, 0, 0, mono);
	UI_VgConnect_PaintFit(lx, y + 36, .48f, vg_cnText, vg_cn.title[0] ? vg_cn.title : addr, lw, bold);
	y += 53;   /* below the descenders of the big name */
	if (vg_cn.found && vg_cn.map[0])
	{
		const char *gt = UI_VgConnect_GameName(vg_cn.gametype);

		Q_strncpyz(buf, vg_cn.map, sizeof(buf));
		if (gt)
		{
			Q_strcat(buf, sizeof(buf), va("  ·  %s", gt));
		}
		if (vg_cn.maxPlayers > 0)
		{
			Q_strcat(buf, sizeof(buf), "  ·  ");
			Q_strcat(buf, sizeof(buf), va(__("%i/%i players"), vg_cn.players, vg_cn.maxPlayers));
		}
		UI_VgConnect_PaintFit(lx, y, .17f, vg_cnMuted, buf, lw, mono);
	}
	y += 4;
	/* the update server's message of the day (upstream showed it too) */
	motd = Info_ValueForKey(cstate.updateInfoString, "motd");
	if (motd && motd[0])
	{
		UI_VgConnect_PaintFit(lx, y + 9, .15f, vg_cnDim, motd, lw, mono);
	}
	y += 20;

	if (!ownerdraw)
	{
		int  active = 0, packets = cstate.connectPacketCount;
		qboolean dlRun = trap_Cvar_VariableValue("ui_dl_running") != 0.f ? qtrue : qfalse;

		/* which step runs: the same states upstream's text switched on */
		switch (cstate.connState)
		{
		case CA_CONNECTING:
			active = 0;
			break;
		case CA_CHALLENGING:
			active = 1;
			break;
		case CA_DISCONNECTED:
		case CA_CONNECTED:
			active = (downloading || dlRun || cstate.connState == CA_DISCONNECTED) ? 2 : 3;
			if (cstate.connState == CA_DISCONNECTED && !downloading && !dlRun)
			{
				active = 0;   /* "connect" typed, engine not started yet (ui_connecting) */
			}
			break;
		case CA_LOADING:
		case CA_PRIMED:
		default:
			active = 4;
			break;
		}

		if (downloading)
		{
			y += UI_VgConnect_DrawDownload(lx, y, lw, downloadName) + 9;
		}
		y += UI_VgConnect_DrawSteps(lx, y, lw, active, packets, downloading) + 9;

		/* engine message (refused, full, banned, ...) - upstream showed
		 * it under the status; it is the one line that explains a failure */
		if (cstate.connState < CA_CONNECTED && cstate.messageString[0])
		{
			y += 10 * UI_VgConnect_PaintWrapped(lx, y + 8, 10, .17f, vg_cnRedSoft, cstate.messageString, lw, 4, mono);
		}
		if (trap_Cvar_VariableValue("com_updateavailable") != 0.f)
		{
			UI_VgConnect_PaintWrapped(lx, y + 10, 9, .15f, vg_cnMuted,
			                          __("Your ET: Legacy client is outdated. New update is available for download at www.etlegacy.com"), lw, 2, mono);
		}
	}

	/* right: news + community (community right below the news box,
	 * whose height follows the text) */
	cy = 89;
	if (UI_VgHub_LatestNews(&nv, &nt, &nx))
	{
		float ny = 89, nh;
		char  head[64];
		int   lines;

		Com_sprintf(head, sizeof(head), "%s ^1//^9 %s", __("NEWS"), nv);
		/* measure the text first: the box grows with it (max 4 lines) */
		Q_strncpyz(buf, nx, sizeof(buf));
		BG_FitTextToWidth_Ext(buf, .16f, rw - 22, sizeof(buf), bold);
		for (lines = 1, nh = 0; buf[(int)nh]; nh++)
		{
			if (buf[(int)nh] == '\n' && buf[(int)nh + 1])
			{
				lines++;
			}
		}
		if (lines > 4)
		{
			lines = 4;
		}
		nh = 40 + lines * 10;
		UI_VgConnect_Box(rx, ny, rw, nh);
		Text_Paint_Ext(rx + 11, ny + 14, .14f, .14f, vg_cnMuted, head, 0, 0, 0, mono);
		UI_VgConnect_PaintFit(rx + 11, ny + 29, .2f, vg_cnText, nt, rw - 22, bold);
		UI_VgConnect_PaintWrapped(rx + 11, ny + 41, 10, .16f, vg_cnMuted, nx, rw - 22, 4, bold);
		cy = ny + nh + 9;
	}
	UI_VgConnect_Box(rx, cy, rw, 37);
	Text_Paint_Ext(rx + 11, cy + 14, .14f, .14f, vg_cnMuted, __("COMMUNITY"), 0, 0, 0, mono);
	/* the central Discord link: the invite itself lives on the website */
	Text_Paint_Ext(rx + 11, cy + 28, .17f, .17f, vg_cnRedSoft, "vanguardmod.com/discord", 0, 0, 0, mono);

	if (!ownerdraw)
	{
		UI_VgConnect_DrawHint(W - 14, 452);
	}
}
