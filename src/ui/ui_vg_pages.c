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
 * ui_vg_pages.c - ownerdraws and one feeder column for the HOST, REPLAYS
 * and MODS hub pages (menu redesign stage 2, owner-approved mockups
 * host.png / replays.png / mods.png, 2026-12-07). See ui_vg_pages.h.
 *
 * Why C and not menu script:
 *   - The HOST preview crops the levelshot (the stock one stretches
 *     it) and, like the replay panel, shows the NAME of what is
 *     selected in a listbox. A menu item can only show a cvar, and the
 *     stock code keeps those selections as indices (ui_currentNetMap,
 *     uiInfo.demos.index, uiInfo.modIndex).
 *   - A replay file carries its map only in its name
 *     ("2026-12-06-064258-oasis"); reading it needs string work.
 *   - Texts are drawn with Text_Paint_Ext like the browser's detail panel
 *     (ui_vg_browser.c), so both panels look the same.
 *
 * Nothing here changes what the pages DO: every action is still the
 * stock uiScript of the page (StartServer, RunDemo, deleteDemo, RunMod).
 */

#include "ui_local.h"
#include "ui_vg_pages.h"
#include "ui_vg_branding.h"
#include "ui_vg_hub.h"           /* UI_VgHub_DrawMapShot: the shared map picture */
#include "ui_cvars.h"           /* ui_currentNetMap, ui_netGameType */

/* palette of vg_hubpage.h / ui_vg_browser.c (mockup base.css) */
static vec4_t vg_pgText  = { .91f, .89f, .86f, 1.f };
static vec4_t vg_pgMuted = { .54f, .52f, .48f, 1.f };
static vec4_t vg_pgDim   = { .36f, .33f, .30f, 1.f };
static vec4_t vg_pgGreen = { .45f, .78f, .42f, 1.f };   /* folder rows: stock "^2" */
static vec4_t vg_pgShade = { .04f, .035f, .03f, 1.f };  /* empty preview area */

/**
 * @brief Paint text cut to a width (characters dropped from the end until
 * it fits). Same rule as the browser's detail panel: long replay file
 * names must not run out of the panel.
 */
static void UI_VgPages_PaintFit(float x, float y, float scale, const float *color, const char *text, float maxW, fontHelper_t *font)
{
	char buf[MAX_OSPATH];
	int  len;

	Q_strncpyz(buf, text, sizeof(buf));
	len = (int)strlen(buf);
	while (len > 0 && Text_Width_Ext(buf, scale, 0, font) > maxW)
	{
		buf[--len] = '\0';
		/* never end on a lone '^' (colour escape without its colour) */
		if (len > 0 && buf[len - 1] == Q_COLOR_ESCAPE)
		{
			buf[--len] = '\0';
		}
	}
	Text_Paint_Ext(x, y, scale, scale, (float *)color, buf, 0, 0, 0, font);
}

/* Map pictures (HOST preview, REPLAYS detail) come from the shared
 * resolver ui_vg_hub.c UI_VgHub_DrawMapShot: own levelshot / command map
 * cropped to the box (minus the 6 % photo border several stock
 * levelshots have, which showed as a white stripe at the panel's edge), else VanguardMod's placeholder with "NO PREVIEW". The
 * former local helpers (UI_VgPages_Shot / _LevelShot, stock
 * "unknownmap" fallback) are gone. */

/* the dark bottom fade of the browser's preview (same texture), so the
 * caption on the picture stays readable */
static qhandle_t UI_VgPages_Fade(void)
{
	static qhandle_t fade = -1;

	if (fade == -1)
	{
		fade = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_fade");
	}
	return fade;
}

/* ------------------------------------------------------------------ */
/* HOST: map preview with caption                                     */
/* ------------------------------------------------------------------ */

/* the stock preview painter (ui_main.c, not static, no prototype in a
 * header): used as is for the Campaign game type, whose preview is the
 * campaign map with its pins */
void UI_DrawMapPreview(rectDef_t *rect, float scale, vec4_t color, qboolean net);

/**
 * @brief The HOST page's preview (mockup host.png): the selected map's
 * levelshot filling the wide panel, "PREVIEW · <name>" on its bottom
 * edge.
 *
 * Why not the stock UI_MAPPREVIEW: it stretches the square levelshot to
 * the item rect, and the mockup's preview is about 5:3. Here the shot is
 * cropped instead. The Campaign game type keeps the stock painter (a
 * campaign map with a pin per map, positioned relative to the rect), in
 * a square in the middle of the panel so the pins stay on their maps.
 * Same selection (ui_currentNetMap, ui_netGameType) as the stock code,
 * so the picture always matches the list.
 */
static void UI_VgPages_HostPreview(float x, float y, float w, float h)
{
	fontHelper_t *mono = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	int          map   = ui_currentNetMap.integer;
	const char   *name = NULL;
	char         buf[128];

	UI_FillRect(x, y, w, h, vg_pgShade);
	if (ui_netGameType.integer == GT_WOLF_CAMPAIGN)
	{
		rectDef_t sq;

		sq.w = h;
		sq.h = h;
		sq.x = x + (w - h) * .5f;
		sq.y = y;
		UI_DrawMapPreview(&sq, .2f, vg_pgText, qtrue);
		if (map >= 0 && map < uiInfo.campaignCount)
		{
			name = uiInfo.campaignList[map].campaignName;
		}
	}
	else if (map >= 0 && map < uiInfo.mapCount)
	{
		UI_VgHub_DrawMapShot(x, y, w, h, uiInfo.mapList[map].mapLoadName, 0, 0);
		name = uiInfo.mapList[map].mapName;
	}
	if (!name || !name[0])
	{
		return;
	}
	/* the fade under the caption: only the bottom strip, the picture
	 * stays clear */
	{
		float     fx = x, fy = y + h - 26, fw = w, fh = 26;
		qhandle_t fade = UI_VgPages_Fade();

		if (fade)
		{
			UI_AdjustFrom640(&fx, &fy, &fw, &fh);
			trap_R_DrawStretchPic(fx, fy, fw, fh, 0, 0, 1, 1, fade);
		}
	}
	Com_sprintf(buf, sizeof(buf), "%s  ·  %s", __("PREVIEW"), name);
	UI_VgPages_PaintFit(x + 10, y + h - 7, .17f, vg_pgText, buf, w - 20, mono);
}

/* ------------------------------------------------------------------ */
/* REPLAYS: map column and detail panel                               */
/* ------------------------------------------------------------------ */

/**
 * @brief Is the name a token boundary at position i (start, end or one
 * of the separators the engine and players put into demo names)?
 */
static qboolean UI_VgPages_IsSep(char c)
{
	return (c == '\0' || c == '-' || c == '_' || c == '.' || c == ' ') ? qtrue : qfalse;
}

/**
 * @brief The map of a replay, read from its file name (no extension).
 *
 * 1. The automatic demo name "YYYY-MM-DD-HHMMSS-<map>": everything after
 *    the 18-character time stamp.
 * 2. Any other name: the longest installed map name (uiInfo.mapList)
 *    that stands as its own token in the name ("goldrush_final" ->
 *    goldrush, "sw_goldrush_te_cup" -> sw_goldrush_te).
 * 3. Otherwise "". Folders ("^2name") have no map.
 * Reading the demo header would be exact but means opening every file
 * each time the list is drawn; the name is free.
 */
static void UI_VgPages_DemoMap(const char *file, char *out, int size)
{
	int i, n, best = 0;
	int len;

	out[0] = '\0';
	if (!file || !file[0] || file[0] == Q_COLOR_ESCAPE)
	{
		return;
	}
	len = (int)strlen(file);

	/* 1. YYYY-MM-DD-HHMMSS- */
	if (len > 18)
	{
		static const char *pattern = "dddd-dd-dd-dddddd-";
		qboolean          match    = qtrue;

		for (i = 0; i < 18; i++)
		{
			if (pattern[i] == 'd' ? !(file[i] >= '0' && file[i] <= '9') : file[i] != '-')
			{
				match = qfalse;
				break;
			}
		}
		if (match)
		{
			Q_strncpyz(out, file + 18, size);
			return;
		}
	}

	/* 2. longest installed map name standing as a token */
	for (n = 0; n < uiInfo.mapCount; n++)
	{
		const char *map = uiInfo.mapList[n].mapLoadName;
		int        ml;

		if (!map || !map[0])
		{
			continue;
		}
		ml = (int)strlen(map);
		if (ml <= best || ml > len)
		{
			continue;
		}
		for (i = 0; i + ml <= len; i++)
		{
			if ((i == 0 || UI_VgPages_IsSep(file[i - 1]))
			    && UI_VgPages_IsSep(file[i + ml])
			    && !Q_stricmpn(file + i, map, ml))
			{
				Q_strncpyz(out, map, size);
				best = ml;
				break;
			}
		}
	}
}

/* Per-row cache of the MAP column: the listbox asks for every visible
 * row in every frame; the map search (2.) walks the whole map list. The
 * key is the row's name pointer (String_Alloc'd by UI_LoadDemos, so a
 * reload with other files gives other pointers). */
static const char *vg_pgDemoKey[MAX_DEMOS];
static char       vg_pgDemoMap[MAX_DEMOS][MAX_QPATH];

static const char *UI_VgPages_DemoMapCached(int index)
{
	if (index < 0 || index >= (int)uiInfo.demos.count || index >= MAX_DEMOS)
	{
		return "";
	}
	if (vg_pgDemoKey[index] != uiInfo.demos.items[index].path)
	{
		vg_pgDemoKey[index] = uiInfo.demos.items[index].path;
		if (uiInfo.demos.items[index].file)
		{
			UI_VgPages_DemoMap(uiInfo.demos.items[index].path, vg_pgDemoMap[index], sizeof(vg_pgDemoMap[index]));
		}
		else
		{
			vg_pgDemoMap[index][0] = '\0';
		}
	}
	return vg_pgDemoMap[index];
}

const char *UI_VgPages_DemoMapColumn(int index)
{
	/* the listbox draws all columns in its one forecolor; "^9" (grey)
	 * gives the MAP column the muted look of the mockup next to the
	 * white file name */
	static char buf[MAX_QPATH + 2];
	const char  *map = UI_VgPages_DemoMapCached(index);

	if (!map[0])
	{
		return "";
	}
	Com_sprintf(buf, sizeof(buf), "^9%s", map);
	return buf;
}

/* the selected replay's file size, read once per selection (opening the
 * file is the only way to get it through the ui traps) */
static const char *vg_pgSizeKey;
static int        vg_pgSize = -1;

static int UI_VgPages_DemoSize(int index)
{
	const char   *path = uiInfo.demos.items[index].path;
	fileHandle_t f;

	if (path != vg_pgSizeKey)
	{
		char full[MAX_OSPATH];

		vg_pgSizeKey = path;
		if (uiInfo.demos.path[0])
		{
			Com_sprintf(full, sizeof(full), "demos/%s/%s.dm_%d", uiInfo.demos.path, path, (int)trap_Cvar_VariableValue("protocol"));
		}
		else
		{
			Com_sprintf(full, sizeof(full), "demos/%s.dm_%d", path, (int)trap_Cvar_VariableValue("protocol"));
		}
		vg_pgSize = trap_FS_FOpenFile(full, &f, FS_READ);
		if (f)
		{
			trap_FS_FCloseFile(f);
		}
	}
	return vg_pgSize;
}

/**
 * @brief The REPLAYS detail panel (mockup replays.png): the map's
 * levelshot with "map: <name>" on it, then the date and map in big
 * letters, the file name and size in mono. A folder shows its name and
 * how to open it.
 */
static void UI_VgPages_ReplayDetail(float x, float y, float w, float h)
{
	fontHelper_t *bold = &uiInfo.uiDC.Assets.fonts[UI_FONT_ARIBLK_16];
	fontHelper_t *mono = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	float        shotH = w * .56f, pad = 10, cy;
	int          index = (int)uiInfo.demos.index;
	const char   *file, *map;
	mapInfo      *mi   = NULL;
	char         buf[MAX_OSPATH];

	if (!uiInfo.demos.count || index < 0 || index >= (int)uiInfo.demos.count)
	{
		Q_strncpyz(buf, __("No replays found"), sizeof(buf));
		Text_Paint_Ext(x + (w - Text_Width_Ext(buf, .17f, 0, mono)) * .5f, y + h * .4f, .17f, .17f, vg_pgDim, buf, 0, 0, 0, mono);
		return;
	}
	file = uiInfo.demos.items[index].path;

	/* folder (stock "^2name", "^2.." = parent) */
	if (!uiInfo.demos.items[index].file)
	{
		UI_FillRect(x + .5f, y + .5f, w - 1, shotH, vg_pgShade);
		UI_VgPages_PaintFit(x + pad, y + shotH + 20, .22f, vg_pgGreen, file + 2, w - 2 * pad, bold);
		UI_VgPages_PaintFit(x + pad, y + shotH + 32, .15f, vg_pgMuted,
		                    !strcmp(file + 2, "..") ? __("back to the parent folder") : __("folder - VIEW opens it"),
		                    w - 2 * pad, mono);
		return;
	}

	map = UI_VgPages_DemoMapCached(index);
	if (map[0])
	{
		mi = UI_FindMapInfoByMapname(map);
	}

	/* the replay's map picture (shared resolver): own levelshot of an
	 * installed map, else the placeholder - "NO PREVIEW", plus "map not
	 * installed" when the demo's map is not on this client (no "downloads
	 * on join" hint: a replay joins nothing) - with the browser's bottom
	 * fade under the "map:" caption */
	UI_FillRect(x + .5f, y + .5f, w - 1, shotH, vg_pgShade);
	UI_VgHub_DrawMapShot(x + .5f, y + .5f, w - 1, shotH, map, 0, UI_VgPages_Fade());
	if (map[0])
	{
		Com_sprintf(buf, sizeof(buf), __("map: %s"), map);
		UI_VgPages_PaintFit(x + 8, y + shotH - 7, .19f, vg_pgText, buf, w - 16, mono);
	}

	/* title: "2026-12-06 06:42 · oasis" for automatic names, the file
	 * name otherwise */
	cy = y + shotH + 20;
	{
		int len = (int)strlen(file);

		if (len > 18 && file[4] == '-' && file[10] == '-' && file[17] == '-')
		{
			Com_sprintf(buf, sizeof(buf), "%.10s %.2s:%.2s  ·  %s", file, file + 11, file + 13, mi ? mi->mapName : map);
		}
		else
		{
			Q_strncpyz(buf, mi ? mi->mapName : file, sizeof(buf));
		}
	}
	UI_VgPages_PaintFit(x + pad, cy, .22f, vg_pgText, buf, w - 2 * pad, bold);

	/* file name and size */
	Com_sprintf(buf, sizeof(buf), "%s.dm_%d", file, (int)trap_Cvar_VariableValue("protocol"));
	UI_VgPages_PaintFit(x + pad, cy + 12, .15f, vg_pgMuted, buf, w - 2 * pad, mono);
	{
		int size = UI_VgPages_DemoSize(index);

		if (size > 0)
		{
			if (size >= 1024 * 1024)
			{
				Com_sprintf(buf, sizeof(buf), "%s  %.1f MB", __("size:"), size / (1024.f * 1024.f));
			}
			else
			{
				Com_sprintf(buf, sizeof(buf), "%s  %d KB", __("size:"), (size + 1023) / 1024);
			}
			UI_VgPages_PaintFit(x + pad, cy + 22, .15f, vg_pgMuted, buf, w - 2 * pad, mono);
		}
	}
}

/* ------------------------------------------------------------------ */
/* MODS: side panel                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Name of the selected mod (the list's branded text, colour codes
 * kept) centred, its folder under it (mockup mods.png). The logo above
 * is a plain menu item.
 */
static void UI_VgPages_ModDetail(float x, float y, float w, float h)
{
	fontHelper_t *bold = &uiInfo.uiDC.Assets.fonts[UI_FONT_ARIBLK_16];
	fontHelper_t *mono = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	int          index = uiInfo.modIndex;
	const char   *name;
	char         buf[128];
	float        tw;

	(void)h;
	if (index < 0 || index >= uiInfo.modCount)
	{
		return;
	}
	/* the same three tiers as the list's text (UI_FeederItemText,
	 * FEEDER_MODS): VG_Branding table, description.txt, folder name.
	 * Not by calling the feeder: with vanguard_diag_branding set it
	 * prints a line per call, and this runs every frame. */
	name = VG_Branding_GetModDisplay(uiInfo.modList[index].modName);
	if (!name)
	{
		name = (uiInfo.modList[index].modDescr && *uiInfo.modList[index].modDescr)
		       ? uiInfo.modList[index].modDescr : uiInfo.modList[index].modName;
	}
	tw = Text_Width_Ext(name, .25f, 0, bold);
	if (tw > w - 16)
	{
		UI_VgPages_PaintFit(x + 8, y + 12, .25f, vg_pgText, name, w - 16, bold);
	}
	else
	{
		Text_Paint_Ext(x + (w - tw) * .5f, y + 12, .25f, .25f, vg_pgText, (char *)name, 0, 0, 0, bold);
	}
	Com_sprintf(buf, sizeof(buf), "%s %s", __("folder:"), uiInfo.modList[index].modName);
	tw = Text_Width_Ext(buf, .15f, 0, mono);
	Text_Paint_Ext(x + (w - tw) * .5f, y + 25, .15f, .15f, vg_pgMuted, buf, 0, 0, 0, mono);
}

qboolean UI_VgPages_OwnerDraw(int ownerDraw, int special, float x, float y, float w, float h)
{
	(void)special;
	switch (ownerDraw)
	{
	case UI_VG_HOST_PREVIEW:
		UI_VgPages_HostPreview(x, y, w, h);
		return qtrue;
	case UI_VG_RP_DETAIL:
		UI_VgPages_ReplayDetail(x, y, w, h);
		return qtrue;
	case UI_VG_MOD_DETAIL:
		UI_VgPages_ModDetail(x, y, w, h);
		return qtrue;
	default:
		return qfalse;
	}
}
