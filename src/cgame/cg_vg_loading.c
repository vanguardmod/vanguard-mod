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
 * cg_vg_loading.c - the map loading screen in the server hub look (menu
 * redesign stage 2, owner-approved mockup "loading.png").
 *
 * Upstream showed a 4:3 campaign map with pins, a small levelshot top
 * left and a narrow paper column with the briefing; on 16:9 the sides
 * stayed black. This screen uses the full width:
 *
 *   backdrop   the map's levelshot over the whole screen, dimmed by a
 *              vertical gradient (dark at the bottom, where the text is)
 *   top left   the VanguardMod emblem
 *   left       "LOADING // <GAME TYPE>" (+ campaign and "map n of m"),
 *              the map's long name big, the briefing
 *   right      SERVER box: host name, address, "VanguardMod <version>
 *              · fun mode on", "Built on ETLegacy <engine>", the
 *              server's MOTD lines and upstream's rule icons (friendly
 *              fire, limited lives, bots, heavy weapons, antilag,
 *              balanced teams)
 *   bottom     LOADING + percent, progress bar, the asset being loaded
 *
 * What upstream showed and is gone: the campaign map with its pins (the
 * full-screen levelshot replaces it; the campaign progress is the "map
 * n of m" in the kicker line). Everything else is still shown.
 *
 * Why the mod version is ETL_BUILD_VERSION and not ETLEGACY_VERSION
 * (moved here from cg_loadpanel.c, v0.3.2): ETLEGACY_VERSION points to
 * the runtime global etlegacy_version[] (src/qcommon/version.c), which
 * the engine, cgame and qagame each carry. When the engine dlopen()s the
 * cgame, the dynamic linker unifies the symbol and the EXECUTABLE's copy
 * wins, so inside cgame it is the engine's version (on a Pterodactyl
 * host e.g. "2.83-dirty"). ETL_BUILD_VERSION is a literal #define from
 * version_generated.h, inlined at compile time: always our release.
 *
 * Correction (fix in v0.19.0): the "symbol unification" above does not
 * happen. ETLegacy's executables are not linked with -rdynamic, so they
 * export no etlegacy_version[] and the cgame always resolves its OWN
 * copy - which holds the MOD version. The "Built on ETLegacy" line
 * therefore said "Built on ETLegacy v0.18.0" (our release, not the
 * engine). The engine's real version reaches the cgame only through
 * the client cvar "etVersion" (CVAR_ROM, cl_cvars.c: "ET Legacy v2.83.2
 * linux-x86_64 <date>"); CG_VgLoading_EngineVersion reads the version
 * word from it. It is the PLAYER's engine (the cgame runs in the
 * client); the server's engine is not in the serverinfo ("version" is
 * the fake "ET 2.60b ..." string for old browsers). An engine without
 * that cvar or with an unexpected format gets no line at all - better
 * than a wrong one.
 */

#include "cg_local.h"
#include "cg_vg_loading.h"
#include <version_generated.h>

/* palette (etmain/ui/vg_hubpage.h, mockup base.css) */
static vec4_t vg_ldText   = { .91f, .89f, .86f, 1.f };
static vec4_t vg_ldBrief  = { .85f, .82f, .78f, 1.f };   /* mockup #d8d1c7 */
static vec4_t vg_ldMuted  = { .54f, .52f, .48f, 1.f };
static vec4_t vg_ldDim    = { .36f, .33f, .30f, 1.f };
static vec4_t vg_ldRed    = { .90f, .28f, .30f, 1.f };
static vec4_t vg_ldCard   = { .039f, .035f, .031f, .82f };
static vec4_t vg_ldBorder = { .17f, .15f, .14f, 1.f };
static vec4_t vg_ldTrack  = { .13f, .12f, .11f, 1.f };
static vec4_t vg_ldBack   = { .039f, .035f, .031f, 1.f };

/**
 * @brief The engine's version word ("v2.83.2", "v2.83.2-12-gabcdef") from
 * the client cvar etVersion ("ET Legacy v2.83.2 linux-x86_64 Dec  7
 * 2026", cl_cvars.c). Why not ETLEGACY_VERSION: in the cgame that is the
 * mod's own release (file header). qfalse when the cvar is missing or
 * does not start with PRODUCT_LABEL - the caller then drops the line.
 */
static qboolean CG_VgLoading_EngineVersion(char *out, int size)
{
	char       raw[MAX_CVAR_VALUE_STRING];
	const char *p;
	int        prefix = (int)strlen(PRODUCT_LABEL);
	int        n      = 0;

	out[0] = '\0';
	trap_Cvar_VariableStringBuffer("etVersion", raw, sizeof(raw));
	if (Q_stricmpn(raw, PRODUCT_LABEL, prefix) || raw[prefix] != ' ')
	{
		return qfalse;
	}
	p = raw + prefix + 1;
	while (*p == ' ')
	{
		p++;
	}
	/* the version is the first word; the platform and date follow */
	while (p[n] && p[n] != ' ' && n < size - 1)
	{
		out[n] = p[n];
		n++;
	}
	out[n] = '\0';
	return n > 0 ? qtrue : qfalse;
}

static qhandle_t vg_ldShot, vg_ldShade, vg_ldLogo;
static qhandle_t vg_ldFilter[6];
static qboolean  vg_ldInit;

/**
 * @brief Register the textures once per cgame instance (the cgame is
 * loaded anew for every map, so the levelshot is always the current one).
 */
static void CG_VgLoading_Init(void)
{
	static const char *filters[6] =
	{
		"ui/assets/filter_ff",    "ui/assets/filter_lives", "ui/assets/filter_bots",
		"ui/assets/filter_weap",  "ui/assets/filter_antilag", "ui/assets/filter_balance"
	};
	int i;

	vg_ldShade = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_vshade");
	vg_ldLogo  = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/logo_main");
	for (i = 0; i < 6; i++)
	{
		vg_ldFilter[i] = trap_R_RegisterShaderNoMip(filters[i]);
	}
	vg_ldInit = qtrue;
}

static void CG_VgLoading_Box(float x, float y, float w, float h)
{
	CG_FillRect(x, y, w, h, vg_ldCard);
	CG_FillRect(x, y, w, .5f, vg_ldBorder);
	CG_FillRect(x, y + h - .5f, w, .5f, vg_ldBorder);
	CG_FillRect(x, y, .5f, h, vg_ldBorder);
	CG_FillRect(x + w - .5f, y, .5f, h, vg_ldBorder);
}

/**
 * @brief Paint text cut at the end until it fits maxW (a host name with
 * 30 characters of decoration must not leave the server box).
 */
static void CG_VgLoading_PaintFit(float x, float y, float scale, vec4_t color, const char *text, float maxW, fontHelper_t *font)
{
	char buf[MAX_STRING_CHARS];
	int  len;

	Q_strncpyz(buf, text, sizeof(buf));
	len = (int)strlen(buf);
	while (len > 0 && CG_Text_Width_Ext_Float(buf, scale, 0, font) > maxW)
	{
		buf[--len] = '\0';
		if (len > 0 && buf[len - 1] == Q_COLOR_ESCAPE)
		{
			buf[--len] = '\0';
		}
	}
	CG_Text_Paint_Ext(x, y, scale, scale, color, buf, 0, 0, 0, font);
}

/**
 * @brief Which of upstream's six rule icons apply (same serverinfo
 * tests as upstream's loading panel). Returns the count, fills idx.
 */
static int CG_VgLoading_Filters(const char *info, int *idx)
{
	int        n = 0;
	const char *s;

	if (Q_atoi(Info_ValueForKey(info, "g_friendlyfire")))
	{
		idx[n++] = 0;
	}
	if (Q_atoi(Info_ValueForKey(info, "g_gametype")) != GT_WOLF_LMS
	    && (Q_atoi(Info_ValueForKey(info, "g_maxlives")) || Q_atoi(Info_ValueForKey(info, "g_alliedmaxlives"))
	        || Q_atoi(Info_ValueForKey(info, "g_axismaxlives"))))
	{
		idx[n++] = 1;
	}
	if (Q_atoi(Info_ValueForKey(info, "omnibot_playing")))
	{
		idx[n++] = 2;
	}
	s = Info_ValueForKey(info, "g_heavyWeaponRestriction");
	if (*s && Q_atoi(s) != 100)
	{
		idx[n++] = 3;
	}
	if (Q_atoi(Info_ValueForKey(info, "g_antilag")))
	{
		idx[n++] = 4;
	}
	if (Q_atoi(Info_ValueForKey(info, "g_balancedteams")))
	{
		idx[n++] = 5;
	}
	return n;
}

/**
 * @brief The SERVER box (right). Grows with the MOTD lines.
 */
static void CG_VgLoading_DrawServer(float x, float y, float w)
{
	fontHelper_t *bold = &cgs.media.bg_loadscreenfont1;
	fontHelper_t *mono = &cgs.media.bg_loadscreenfont2;
	char         info[MAX_INFO_STRING];
	char         addr[MAX_CVAR_VALUE_STRING];
	char         line[256];
	const char   *motd[MAX_MOTDLINES];
	const float  pad = 11;
	int          filters[6], nf, nm = 0, i;
	float        h, ty;

	Q_strncpyz(info, CG_ConfigString(CS_SERVERINFO), sizeof(info));
	if (!info[0])
	{
		return;   /* no serverinfo yet: nothing to show (upstream neither) */
	}
	for (i = 0; i < MAX_MOTDLINES; i++)
	{
		const char *m = CG_ConfigString(CS_CUSTMOTD + i);

		if (!m || !*m)
		{
			break;
		}
		motd[nm++] = m;
	}
	h = 72 + (nm ? 4 + nm * 9 : 0);
	CG_VgLoading_Box(x, y, w, h);

	/* header row: SERVER left, the rule icons right */
	CG_Text_Paint_Ext(x + pad, y + 14, .13f, .13f, vg_ldMuted, __("SERVER"), 0, 0, 0, mono);
	nf = CG_VgLoading_Filters(info, filters);
	for (i = 0; i < nf; i++)
	{
		CG_DrawPic(x + w - pad - (nf - i) * 11 + 1, y + 6, 10, 10, vg_ldFilter[filters[i]]);
	}

	{
		const char *host = Info_ValueForKey(info, "sv_hostname");

		CG_VgLoading_PaintFit(x + pad, y + 31, .22f, vg_ldText, *host ? host : "ETHost", w - 2 * pad, bold);
	}
	ty = y + 44;
	/* the address the player typed / clicked (engine cvar); a listen
	 * server or demo has none */
	trap_Cvar_VariableStringBuffer("cl_currentServerAddress", addr, sizeof(addr));
	if (addr[0])
	{
		CG_VgLoading_PaintFit(x + pad, ty, .15f, vg_ldMuted, addr, w - 2 * pad, mono);
	}
	ty += 10;
	Com_sprintf(line, sizeof(line), "VanguardMod %s%s", ETL_BUILD_VERSION, ETLEGACY_VERSION_IS_DEVELOPMENT_BUILD ? " DEV" : "");
	if (Q_atoi(Info_ValueForKey(info, "vg_fun")))
	{
		Q_strcat(line, sizeof(line), va("  ·  %s", __("fun mode on")));
	}
	CG_VgLoading_PaintFit(x + pad, ty, .15f, vg_ldMuted, line, w - 2 * pad, mono);
	ty += 10;
	/* engine line: upstream's string (already in the catalogue), its
	 * ^0 colour removed - black on the dark box would be invisible.
	 * The version is the engine's (cvar etVersion, see the header),
	 * not ETLEGACY_VERSION, which is the mod's own release in here. */
	{
		char built[128];
		char engine[64];

		if (CG_VgLoading_EngineVersion(engine, sizeof(engine)))
		{
			Q_strncpyz(built, va(__("^0Built on ETLegacy %s"), engine), sizeof(built));
			Q_CleanStr(built);
			CG_VgLoading_PaintFit(x + pad, ty, .13f, vg_ldDim, built, w - 2 * pad, mono);
		}
	}
	ty += 4;
	for (i = 0; i < nm; i++)
	{
		ty += 9;
		CG_VgLoading_PaintFit(x + pad, ty, .14f, vg_ldText, motd[i], w - 2 * pad, mono);
	}
}

/**
 * @brief The briefing text, wrapped, '*' = line break (the .arena /
 * .campaign convention upstream used). Returns nothing; at most maxLines.
 */
static void CG_VgLoading_DrawBriefing(float x, float y, float w, int maxLines)
{
	fontHelper_t *bold = &cgs.media.bg_loadscreenfont1;
	const char   *cs   = NULL;
	char         buf[1024], *s, *p;
	int          lines = 0;

	if (cgs.gametype == GT_WOLF_CAMPAIGN)
	{
		cs = cgDC.descriptionForCampaign();
	}
	else if (cgs.arenaInfoLoaded)
	{
		cs = cgs.gametype == GT_WOLF_LMS ? cgs.arenaData.lmsdescription : cgs.arenaData.description;
	}
	if (!cs || !*cs)
	{
		return;
	}
	Q_strncpyz(buf, cs, sizeof(buf));
	while ((s = strchr(buf, '*')))
	{
		*s = '\n';
	}
	BG_FitTextToWidth_Ext(buf, .17f, w, sizeof(buf), bold);
	s = p = buf;
	for (;; p++)
	{
		if (*p == '\n' || *p == '\0')
		{
			qboolean end = *p == '\0' ? qtrue : qfalse;

			*p = '\0';
			if (*s && lines < maxLines)
			{
				CG_Text_Paint_Ext(x, y + lines * 12.4f, .17f, .17f, vg_ldBrief, s, 0, 0, 0, bold);
				lines++;
			}
			else if (!*s && lines > 0 && lines < maxLines)
			{
				lines++;   /* an empty line ('**') keeps its gap */
			}
			if (end)
			{
				break;
			}
			s = p + 1;
		}
	}
}

/**
 * @brief Draw the whole loading screen (called by CG_DrawConnectScreen).
 */
void CG_VgLoading_Draw(void)
{
	fontHelper_t *bold = &cgs.media.bg_loadscreenfont1;
	fontHelper_t *mono = &cgs.media.bg_loadscreenfont2;
	const float  W     = 640.f + 2.f * cgs.wideXoffset;
	const float  L     = W * .03125f;   /* 60 px of 1920 */
	char         kick[256];
	const char   *name;
	int          used, expected;
	float        frac = 0;

	if (!vg_ldInit)
	{
		CG_VgLoading_Init();
	}

	/* backdrop: the map's picture over the full width. Levelshots are
	 * square: show the middle band of the right height instead of
	 * stretching. Same order as the ui's shared resolver (ui_vg_hub.c
	 * UI_VgHub_MapShot, docs/MAIN_MENU.md "Map pictures"): the map's own
	 * levelshots/<map>, else its command map levelshots/<map>_cc (many
	 * custom maps ship only that), else VanguardMod's placeholder art
	 * instead of upstream's "unknownmap" picture. No label here: it is a
	 * backdrop and the screen names the map in big letters anyway. The
	 * map is being loaded, so it is installed: registering the names
	 * directly is safe (a miss stays a miss for this map). */
	CG_FillRect(0, 0, W, 480, vg_ldBack);
	if (*cgs.rawmapname && !vg_ldShot)
	{
		vg_ldShot = trap_R_RegisterShaderNoMip(va("levelshots/%s", cgs.rawmapname));
		if (!vg_ldShot)
		{
			vg_ldShot = trap_R_RegisterShaderNoMip(va("levelshots/%s_cc", cgs.rawmapname));
		}
		if (!vg_ldShot)
		{
			vg_ldShot = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_noshot");
		}
	}
	if (vg_ldShot)
	{
		/* 6 % off every edge first, like the ui's map pictures
		 * (ui_vg_hub.c UI_VgHub_DrawMapShot): several stock levelshots
		 * have a light photo frame that showed as white bars at the
		 * screen's left and right edge */
		const float in   = .06f;
		float       band = (1.f - 2.f * in) * 480.f / W;

		CG_DrawPicST(0, 0, W, 480, in, .5f - band * .5f, 1.f - in, .5f + band * .5f, vg_ldShot);
	}
	CG_DrawPic(0, 0, W, 480, vg_ldShade);
	CG_DrawPic(L, 22.2f, 42.7f, 42.7f, vg_ldLogo);

	/* kicker: LOADING // OBJECTIVE  (campaign: // <NAME> · MAP 1 OF 3) */
	Com_sprintf(kick, sizeof(kick), "%s ^1//^9 %s", __("LOADING"), CG_LoadPanel_GameTypeName(cgs.gametype));
	if (cgs.gametype == GT_WOLF_CAMPAIGN)
	{
		const char *cn = cgDC.nameForCampaign();

		if (cn && *cn)
		{
			Q_strcat(kick, sizeof(kick), va(" ^1//^9 %s  ·  ", cn));
			Q_strcat(kick, sizeof(kick), va(__("map %i of %i"), cgs.currentCampaignMap + 1, cgs.campaignData.mapCount));
		}
	}
	Q_strupr(kick);
	CG_Text_Paint_Ext(L, 254, .14f, .14f, vg_ldMuted, kick, 0, 0, 0, mono);

	/* the map's long name; the bsp name until the .arena is read */
	name = cgs.arenaInfoLoaded && cgs.arenaData.longname[0] ? cgs.arenaData.longname : cgs.rawmapname;
	CG_VgLoading_PaintFit(L, 289, .62f, vg_ldText, name, W * .6f, bold);
	CG_VgLoading_DrawBriefing(L, 309, W * .51f, 6);

	CG_VgLoading_DrawServer(W * .677f, 267, W * .2917f);

	/* progress: hunk used / expected, as upstream's bar */
	trap_GetHunkData(&used, &expected);
	if (expected > 0)
	{
		frac = used / (float)expected;
		frac = frac < 0.f ? 0.f : (frac > 1.f ? 1.f : frac);
	}
	CG_Text_Paint_Ext(L, 431, .16f, .16f, vg_ldText, __("LOADING"), 0, 0, 0, mono);
	if (expected > 0)
	{
		const char *pct = va("%i%%", (int)(frac * 100.f));

		CG_Text_Paint_Ext(W - L - CG_Text_Width_Ext_Float(pct, .16f, 0, mono), 432, .16f, .16f, vg_ldText, pct, 0, 0, 0, mono);
	}
	CG_FillRect(L, 440, W - 2 * L, 2.7f, vg_ldTrack);
	if (expected > 0)
	{
		CG_FillRect(L, 440, (W - 2 * L) * frac, 2.7f, vg_ldRed);
	}
	else
	{
		/* first load of a map on this install: the engine has no hunk
		 * estimate yet (hunkusage.dat is written after the load), so
		 * there is no percent. Upstream's bar then stayed empty and the
		 * screen looked stuck; a segment that moves with every redraw
		 * shows that loading goes on. */
		float seg = (W - 2 * L) * .2f;
		float pos = (float)(trap_Milliseconds() % 2000) / 2000.f * (W - 2 * L - seg);

		CG_FillRect(L + pos, 440, seg, 2.7f, vg_ldRed);
	}
	/* what is being loaded right now (cg.infoScreenText, upstream's
	 * text inside the bar) */
	CG_VgLoading_PaintFit(L, 452, .13f, vg_ldDim, cg.infoScreenText, W - 2 * L, mono);
}
