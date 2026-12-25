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
 * ui_vg_ingame.c - live data and drawing of the redesigned in-game menus
 * (owner-approved mockups, stage 1: ESC menu, vote pages, options pages).
 *
 * The pages are plain menu script (etmain/ui/vg_shell.h + the page
 * files); this file feeds them what menu script cannot do:
 *
 *   - the match data of the top bar and of the ESC overview: server
 *     name, map, game type, players per team, the player's own team and
 *     class, all from the config strings the client already has
 *     (CS_SERVERINFO, CS_PLAYERS); mission time, ping and weapon from
 *     the cvars ui_vgig_time / _ping / _weapon that the cgame writes
 *     while a menu is open (src/cgame/cg_vg_ingame.c - only the cgame
 *     knows the server time and the snapshot);
 *   - right-aligned or measured texts and small graphics as ownerdraws
 *     (UI_VG_IG_*, menudef.h): the match chip, the player block, the
 *     levelshot card, the YOU panel, the key hints, ...;
 *   - a few cvars for plain text items: ui_vgig_where ("server · map"
 *     for the disconnect dialog), ui_vgig_fav ("server · address" for
 *     the favourite dialogs), ui_vgig_vote (the running vote);
 *   - text fitting: German labels are longer than English ones; a text
 *     that does not fit its box is shrunk (down to 60 %), like the main
 *     menu does it (ui_vg_hub.c, UI_VgHub_FitTexts);
 *   - stale hover: a button the mouse left in the same frame it entered
 *     keeps its red hover look in ETL; the hover is taken off again
 *     (as UI_VgHub_ClearStaleHover does for the main menu).
 *
 * Nothing here sends anything to the server. All data is refreshed four
 * times a second while a menu is open (VG_IG_REFRESH_MS) and only read
 * while drawing; nothing runs while no menu is open.
 *
 * State lives in one file-scope struct (the ui module's pattern, see
 * ui_vg_hub.c / ui_vg_admin.c); UI_VgIg_Init clears it on every ui start.
 */

#include "ui_local.h"
#include "ui_vg_ingame.h"
#include "ui_vg_admin.h"   /* stage 3: admin level name, selected player (admin pages) */
#include "ui_vg_hub.h"
#include "ui_vg_hub_core.h"
#include "ui_cvars.h"           /* ui_netGameType, ui_currentNetMap/-Campaign (vote maps tab) */

#define VG_IG_REFRESH_MS    250     /* data refresh while a menu is open */
#define VG_IG_MAX_FIT       1024    /* text items the fit pass tracks (all pages together; stage 3 added the six admin pages, ~400 more) */

typedef struct
{
	qboolean registered;          /* textures registered in this ui instance */
	int nextRefresh;              /* realTime of the next data refresh */

	/* --- serverinfo --- */
	char host[96];                /* sv_hostname, colour codes kept */
	char hostClean[96];           /* without colour codes, for the crumb */
	char map[64];
	char gameName[32];
	char modVersion[32];
	char modUrl[64];
	int gametype;
	int maxClients;
	int timelimit;                /* minutes, may be fractional on the server; shown rounded */
	qboolean needPass;
	char address[96];             /* cl_currentServerAddress */

	/* --- players (CS_PLAYERS) --- */
	int players;                  /* all slots in use, bots count (as the browser) */
	int axis, allies, spec;
	int myTeam;                   /* TEAM_* of the local client */
	int myClass;                  /* PC_* */
	int clientNum;

	/* --- from the cgame (cg_vg_ingame.c) --- */
	char time[16];                /* "21:30", "WARMUP" (translated there) */
	char ping[16];                /* "34 ms" */
	char weapon[48];              /* current weapon name */

	/* --- official server (ui/vg_official_servers.txt) --- */
	qboolean official;
	char tag[16];
	vec4_t tagColor;
	char desc[128];

	/* (the map picture lives in the shared cache of ui_vg_hub.c,
	 * UI_VgHub_MapShot - no copy here) */

	/* --- textures (assets-source/hub/gen_hub_textures.py, stock ET) --- */
	qhandle_t shFade;
	qhandle_t shAvatar;
	qhandle_t shClass[NUM_PLAYER_CLASSES];

	/* --- text fitting (UI_VgIg_FitTexts) --- */
	itemDef_t *fitItem[VG_IG_MAX_FIT];
	float fitBase[VG_IG_MAX_FIT];
	int numFit;
	float lastCursorX, lastCursorY;
} vgIngame_t;

static vgIngame_t vg_ig;

/* palette (vg_shell.h / mockup base.css) */
static vec4_t vgIgText    = { .91f, .89f, .86f, 1.f };
static vec4_t vgIgLabel   = { .79f, .76f, .72f, 1.f };
static vec4_t vgIgMuted   = { .54f, .52f, .48f, 1.f };
static vec4_t vgIgDim     = { .36f, .33f, .30f, 1.f };
static vec4_t vgIgRed     = { .90f, .28f, .30f, 1.f };
static vec4_t vgIgRedSoft = { .95f, .55f, .51f, 1.f };
static vec4_t vgIgBorder  = { .17f, .15f, .14f, 1.f };
static vec4_t vgIgMid     = { .29f, .27f, .24f, 1.f };
static vec4_t vgIgLine    = { .10f, .09f, .08f, 1.f };
static vec4_t vgIgChip    = { .04f, .035f, .03f, .8f };
static vec4_t vgIgCap     = { .055f, .047f, .04f, .85f };
static vec4_t vgIgAxis    = { .95f, .40f, .40f, 1.f };
static vec4_t vgIgAllies  = { .45f, .66f, 1.f, 1.f };
static vec4_t vgIgWhite   = { 1.f, 1.f, 1.f, 1.f };

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
/* ------------------------------------------------------------------ */

static fontHelper_t *UI_VgIg_Font(int font)
{
	return &uiInfo.uiDC.Assets.fonts[font];
}

/**
 * @brief Draw a text, returns its width (virtual units).
 */
static float UI_VgIg_Text(float x, float y, float sc, vec4_t color, const char *text, int font)
{
	fontHelper_t *f = UI_VgIg_Font(font);

	Text_Paint_Ext(x, y, sc, sc, color, text, 0, 0, 0, f);
	return (float)Text_Width_Ext(text, sc, 0, f);
}

static float UI_VgIg_Width(const char *text, float sc, int font)
{
	return (float)Text_Width_Ext(text, sc, 0, UI_VgIg_Font(font));
}

/**
 * @brief Draw a text right-aligned so it ends at x.
 */
static void UI_VgIg_TextRight(float x, float y, float sc, vec4_t color, const char *text, int font)
{
	UI_VgIg_Text(x - UI_VgIg_Width(text, sc, font), y, sc, color, text, font);
}

/**
 * @brief Shrink sc so text fits into maxW (not below 60 %), the rule of
 * UI_VgHub_FitTexts for one text.
 */
static float UI_VgIg_FitScale(const char *text, float sc, int font, float maxW)
{
	float w = UI_VgIg_Width(text, sc, font);

	if (w > maxW && w > 0)
	{
		float s = sc * maxW / w;

		return s < sc * .6f ? sc * .6f : s;
	}
	return sc;
}

static void UI_VgIg_Pic(float x, float y, float w, float h, float s0, float t0, float s1, float t1, qhandle_t sh)
{
	UI_AdjustFrom640(&x, &y, &w, &h);
	trap_R_DrawStretchPic(x, y, w, h, s0, t0, s1, t1, sh);
}

/**
 * @brief 1 px (virtual) frame inside a rect.
 */
static void UI_VgIg_Outline(float x, float y, float w, float h, const vec4_t color)
{
	UI_FillRect(x, y, w, .5f, color);
	UI_FillRect(x, y + h - .5f, w, .5f, color);
	UI_FillRect(x, y, .5f, h, color);
	UI_FillRect(x + w - .5f, y, .5f, h, color);
}

/**
 * @brief Upper case copy without colour codes (crumb line, mockup style).
 */
static void UI_VgIg_Upper(char *out, int size, const char *in)
{
	int i;

	Q_strncpyz(out, in, size);
	Q_CleanStr(out);
	for (i = 0; out[i]; i++)
	{
		if (out[i] >= 'a' && out[i] <= 'z')
		{
			out[i] = (char)(out[i] - ('a' - 'A'));
		}
	}
}

/**
 * @brief Translated team name; colour for it in *color.
 */
static const char *UI_VgIg_TeamName(int team, vec4_t **color)
{
	switch (team)
	{
	case TEAM_AXIS:
		*color = &vgIgAxis;
		return __("AXIS");
	case TEAM_ALLIES:
		*color = &vgIgAllies;
		return __("ALLIES");
	default:
		*color = &vgIgMuted;
		return __("SPECTATOR");
	}
}

/**
 * @brief Translated class name ("Soldier" ... "Covert Ops"); ETL's own
 * German catalogue has these words already.
 */
static const char *UI_VgIg_ClassName(int cls)
{
	switch (cls)
	{
	case PC_SOLDIER:
		return __("Soldier");
	case PC_MEDIC:
		return __("Medic");
	case PC_ENGINEER:
		return __("Engineer");
	case PC_FIELDOPS:
		return __("Field Ops");
	case PC_COVERTOPS:
		return __("Covert Ops");
	default:
		return "-";
	}
}

/**
 * @brief Long game type name for the SERVER box and the server info page.
 */
static const char *UI_VgIg_GametypeName(int gt)
{
	switch (gt)
	{
	case GT_WOLF:
		return __("Objective");
	case GT_WOLF_STOPWATCH:
		return __("Stopwatch");
	case GT_WOLF_CAMPAIGN:
		return __("Campaign");
	case GT_WOLF_LMS:
		return __("Last Man Standing");
	case GT_WOLF_MAPVOTE:
		return __("Map Voting");
	default:
		return "-";
	}
}

/* ------------------------------------------------------------------ */
/* data                                                                */
/* ------------------------------------------------------------------ */

static void UI_VgIg_Register(void)
{
	static const char *classIcon[NUM_PLAYER_CLASSES] =
	{
		"gfx/limbo/ic_soldier", "gfx/limbo/ic_medic", "gfx/limbo/ic_engineer",
		"gfx/limbo/ic_fieldops", "gfx/limbo/ic_covertops"
	};
	int i;

	vg_ig.registered = qtrue;
	vg_ig.shFade     = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_fade");
	vg_ig.shAvatar   = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_avatar");
	/* the limbo menu's class icons (stock ET assets, pak0) */
	for (i = 0; i < NUM_PLAYER_CLASSES; i++)
	{
		vg_ig.shClass[i] = trap_R_RegisterShaderNoMip(classIcon[i]);
	}
	/* official server list + news of the main menu (no network query) */
	UI_VgHub_EnsureLoaded();
}

/**
 * @brief Read everything the pages show from config strings and cvars.
 * Four times a second while a menu is open; cheap (string lookups).
 */
static void UI_VgIg_Refresh(void)
{
	uiClientState_t cs;
	char            info[MAX_INFO_STRING];
	char            buf[MAX_CVAR_VALUE_STRING];
	int             n;

	trap_GetClientState(&cs);
	vg_ig.clientNum = cs.clientNum;

	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));
	Q_strncpyz(vg_ig.host, Info_ValueForKey(info, "sv_hostname"), sizeof(vg_ig.host));
	Q_strncpyz(vg_ig.hostClean, vg_ig.host, sizeof(vg_ig.hostClean));
	Q_CleanStr(vg_ig.hostClean);
	Q_strncpyz(vg_ig.map, Info_ValueForKey(info, "mapname"), sizeof(vg_ig.map));
	Q_strncpyz(vg_ig.gameName, Info_ValueForKey(info, "gamename"), sizeof(vg_ig.gameName));
	Q_strncpyz(vg_ig.modVersion, Info_ValueForKey(info, "mod_version"), sizeof(vg_ig.modVersion));
	Q_strncpyz(vg_ig.modUrl, Info_ValueForKey(info, "mod_url"), sizeof(vg_ig.modUrl));
	vg_ig.gametype   = Q_atoi(Info_ValueForKey(info, "g_gametype"));
	vg_ig.maxClients = Q_atoi(Info_ValueForKey(info, "sv_maxclients"));
	vg_ig.timelimit  = Q_atoi(Info_ValueForKey(info, "timelimit"));
	vg_ig.needPass   = Q_atoi(Info_ValueForKey(info, "g_needpass")) ? qtrue : qfalse;
	if (vg_ig.maxClients <= 0 || vg_ig.maxClients > MAX_CLIENTS)
	{
		vg_ig.maxClients = MAX_CLIENTS;
	}

	/* players per team, own team and class */
	vg_ig.players = vg_ig.axis = vg_ig.allies = vg_ig.spec = 0;
	vg_ig.myTeam  = TEAM_SPECTATOR;
	vg_ig.myClass = -1;
	for (n = 0; n < vg_ig.maxClients; n++)
	{
		int team;

		trap_GetConfigString(CS_PLAYERS + n, info, sizeof(info));
		if (!info[0])
		{
			continue;
		}
		vg_ig.players++;
		team = Q_atoi(Info_ValueForKey(info, "t"));
		if (team == TEAM_AXIS)
		{
			vg_ig.axis++;
		}
		else if (team == TEAM_ALLIES)
		{
			vg_ig.allies++;
		}
		else
		{
			vg_ig.spec++;
		}
		if (n == cs.clientNum)
		{
			vg_ig.myTeam  = team;
			vg_ig.myClass = Q_atoi(Info_ValueForKey(info, "c"));
		}
	}

	/* cgame side (cg_vg_ingame.c) */
	trap_Cvar_VariableStringBuffer("ui_vgig_time", vg_ig.time, sizeof(vg_ig.time));
	trap_Cvar_VariableStringBuffer("ui_vgig_ping", vg_ig.ping, sizeof(vg_ig.ping));
	trap_Cvar_VariableStringBuffer("ui_vgig_weapon", vg_ig.weapon, sizeof(vg_ig.weapon));

	/* official server? (tag badge, description) */
	trap_Cvar_VariableStringBuffer("cl_currentServerAddress", vg_ig.address, sizeof(vg_ig.address));
	vg_ig.official = UI_VgHub_FindOfficial(vg_ig.address, vg_ig.tag, sizeof(vg_ig.tag), vg_ig.tagColor, vg_ig.desc, sizeof(vg_ig.desc));
	if (!vg_ig.official)
	{
		vg_ig.tag[0]  = '\0';
		vg_ig.desc[0] = '\0';
	}

	/* the map picture is not registered here any more: the card asks
	 * the shared resolver (ui_vg_hub.c UI_VgHub_MapShot) when it draws */

	/* plain cvars for text items */
	Com_sprintf(buf, sizeof(buf), "%s^7  ·  %s", vg_ig.host, vg_ig.map);
	trap_Cvar_Set("ui_vgig_where", buf);
	Com_sprintf(buf, sizeof(buf), "%s^7  ·  %s", vg_ig.host, vg_ig.address);
	trap_Cvar_Set("ui_vgig_fav", buf);

	/* running vote (CS_VOTE_*): "<vote>  ·  yes N : no M" or "-" */
	trap_GetConfigString(CS_VOTE_TIME, info, sizeof(info));
	if (Q_atoi(info))
	{
		char yes[16], no[16], str[MAX_INFO_STRING];

		trap_GetConfigString(CS_VOTE_STRING, str, sizeof(str));
		trap_GetConfigString(CS_VOTE_YES, yes, sizeof(yes));
		trap_GetConfigString(CS_VOTE_NO, no, sizeof(no));
		Com_sprintf(buf, sizeof(buf), "%s^7  ·  %s %s : %s %s", str, __("yes"), yes, __("no"), no);
		trap_Cvar_Set("ui_vgig_vote", buf);
		trap_Cvar_Set("ui_vgig_voting", "1");
	}
	else
	{
		trap_Cvar_Set("ui_vgig_vote", __("No vote is running."));
		trap_Cvar_Set("ui_vgig_voting", "0");
	}
}

/* ------------------------------------------------------------------ */
/* text fitting and stale hover (all open menus)                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Is this item one of ours? All stage-1 items are named "vg..."
 * (vg_shell.h: vgr_ rail, vgb_ buttons, vgf/vgs/vgk/vge form rows, vgt
 * texts, vgc cvar texts, vgd_ dialog buttons). Upstream items and the
 * main menu's are left alone.
 */
static qboolean UI_VgIg_IsOurs(const itemDef_t *item)
{
	const char *name = item->window.name;

	return (name && name[0] == 'v' && name[1] == 'g') ? qtrue : qfalse;
}

/**
 * @brief Shrink texts that do not fit their box (German is longer).
 *
 * The rule of the main menu (UI_VgHub_FitTexts): only left-aligned,
 * not wrapped texts and buttons; the parsed scale is the upper bound;
 * not below 60 %. Form rows (vgValueX) may use the room up to their
 * value column. The rail entries ("vgr_") shrink together by the
 * smallest factor any of them needed, so the rail keeps one look.
 */
static void UI_VgIg_FitMenu(menuDef_t *menu)
{
	char  value[MAX_CVAR_VALUE_STRING];
	float railRatio = 1.f;
	int   i, j;

	for (i = 0; i < menu->itemCount; i++)
	{
		itemDef_t  *item = menu->items[i];
		const char *text;
		float      avail, scale, base = 0;
		int        width;

		/* Stage 3: centred texts too (the admin pages' buttons and tabs,
		 * "MAP NEU STARTEN" in a 4:3 grid cell): shrinking keeps them
		 * centred, because ITEM_ALIGN_CENTER places the text by its
		 * width around textalignx. Right-aligned texts stay as they are
		 * (their x would move). */
		if (!UI_VgIg_IsOurs(item)
		    || (item->textalignment != ITEM_ALIGN_LEFT && item->textalignment != ITEM_ALIGN_CENTER)
		    || (item->window.flags & WINDOW_AUTOWRAPPED)
		    || item->font < 0 || item->font >= UI_FONT_COUNT)
		{
			continue;
		}
		if (item->type == ITEM_TYPE_TEXT && item->cvar)
		{
			trap_Cvar_VariableStringBuffer(item->cvar, value, sizeof(value));
			text = value;
		}
		else
		{
			text = item->text;
		}
		if (!text || !text[0])
		{
			continue;
		}

		for (j = 0; j < vg_ig.numFit; j++)
		{
			if (vg_ig.fitItem[j] == item)
			{
				base = vg_ig.fitBase[j];
				break;
			}
		}
		if (j == vg_ig.numFit)
		{
			if (vg_ig.numFit >= VG_IG_MAX_FIT)
			{
				continue;
			}
			vg_ig.fitItem[j] = item;
			vg_ig.fitBase[j] = base = item->textscale;
			vg_ig.numFit++;
		}

		if (item->textalignment == ITEM_ALIGN_CENTER)
		{
			/* centred: the whole box minus a little air on both sides */
			avail = item->window.rect.w - 6.f;
		}
		else
		{
			avail = (item->vgValueX > 0.f ? item->vgValueX - 10.f : item->window.rect.w - 3.f) - item->textalignx;
		}
		if (avail <= 0)
		{
			continue;
		}
		width = Text_Width_Ext(text, base, 0, UI_VgIg_Font(item->font));
		scale = base;
		if (width > avail)
		{
			scale = base * avail / width;
			if (scale < base * .6f)
			{
				scale = base * .6f;
			}
		}
		item->textscale = scale;
		if (!Q_strncmp(item->window.name, "vgr_", 4) && scale / base < railRatio)
		{
			railRatio = scale / base;
		}
	}

	/* one factor for the whole rail */
	for (i = 0; i < menu->itemCount; i++)
	{
		itemDef_t *item = menu->items[i];

		if (item->window.name && !Q_strncmp(item->window.name, "vgr_", 4) && item->type == ITEM_TYPE_BUTTON)
		{
			for (j = 0; j < vg_ig.numFit; j++)
			{
				if (vg_ig.fitItem[j] == item)
				{
					item->textscale = vg_ig.fitBase[j] * railRatio;
					break;
				}
			}
		}
	}
}

/**
 * @brief Run the mouseExit script of our buttons the cursor is not over
 * (see UI_VgHub_ClearStaleHover for why). Only while the cursor moves.
 */
static void UI_VgIg_ClearStaleHover(menuDef_t *menu)
{
	float x = uiInfo.uiDC.cursorx, y = uiInfo.uiDC.cursory;
	int   i;

	for (i = 0; i < menu->itemCount; i++)
	{
		itemDef_t *item = menu->items[i];

		if (!UI_VgIg_IsOurs(item) || !item->mouseExit || item->type != ITEM_TYPE_BUTTON)
		{
			continue;
		}
		if (!Rect_ContainsPoint(&item->window.rect, x, y))
		{
			Item_RunScript(item, NULL, item->mouseExit);
		}
	}
}

/* ------------------------------------------------------------------ */
/* public entry points                                                 */
/* ------------------------------------------------------------------ */

void UI_VgIg_Init(void)
{
	Com_Memset(&vg_ig, 0, sizeof(vg_ig));
}

void UI_VgIg_Frame(void)
{
	uiClientState_t cs;
	qboolean        cursorMoved;
	int             i;

	if (Menu_Count() <= 0)
	{
		return;
	}
	if (!vg_ig.registered)
	{
		UI_VgIg_Register();
	}

	trap_GetClientState(&cs);
	if (cs.connState == CA_ACTIVE && uiInfo.uiDC.realTime >= vg_ig.nextRefresh)
	{
		vg_ig.nextRefresh = uiInfo.uiDC.realTime + VG_IG_REFRESH_MS;
		UI_VgIg_Refresh();
	}

	cursorMoved = (uiInfo.uiDC.cursorx != vg_ig.lastCursorX || uiInfo.uiDC.cursory != vg_ig.lastCursorY) ? qtrue : qfalse;
	vg_ig.lastCursorX = uiInfo.uiDC.cursorx;
	vg_ig.lastCursorY = uiInfo.uiDC.cursory;

	for (i = 0; i < menuCount; i++)
	{
		menuDef_t *menu = &Menus[i];

		if (!(menu->window.flags & WINDOW_VISIBLE))
		{
			continue;
		}
		/* cheap enough to run every frame for the one or two open menus:
		 * a text width per item; a changed cvar text (server name) is
		 * fitted again at once */
		UI_VgIg_FitMenu(menu);
		if (cursorMoved)
		{
			UI_VgIg_ClearStaleHover(menu);
		}
	}
}

/* ------------------------------------------------------------------ */
/* ownerdraws                                                          */
/* ------------------------------------------------------------------ */

/* Where the emblem and "VANGUARDMOD" of VG_TOPBAR (vg_shell.h) end. */
#define VG_IG_MARK_END 190.f

/**
 * @brief Match chip in the top bar (mockup .match): [tag] SERVER, MAP,
 * MISSION TIME, AXIS : ALLIES - boxes side by side, centred in the rect,
 * each with a small mono label over a bold value.
 */
static void UI_VgIg_DrawMatch(float x, float y, float w, float h)
{
	const float lsc = .115f, vsc = .19f, pad = 8.f;
	char        label[4][32], value[4][96], counts[32];
	float       segW[4], total = 0, cx, tagW = 0;
	int         i;

	if (!vg_ig.host[0])
	{
		return;
	}
	Q_strncpyz(label[0], __("SERVER"), sizeof(label[0]));
	Q_strncpyz(label[1], __("MAP"), sizeof(label[1]));
	Q_strncpyz(label[2], __("MISSION TIME"), sizeof(label[2]));
	Q_strncpyz(label[3], __("AXIS : ALLIES"), sizeof(label[3]));
	Q_strncpyz(value[0], vg_ig.host, sizeof(value[0]));
	Q_strncpyz(value[1], vg_ig.map, sizeof(value[1]));
	Q_strncpyz(value[2], vg_ig.time[0] ? vg_ig.time : "-", sizeof(value[2]));
	Com_sprintf(counts, sizeof(counts), "%i : %i", vg_ig.axis, vg_ig.allies);
	Q_strncpyz(value[3], counts, sizeof(value[3]));

	for (i = 0; i < 4; i++)
	{
		float lw = UI_VgIg_Width(label[i], lsc, UI_FONT_COURBD_21);
		float vw = UI_VgIg_Width(value[i], vsc, UI_FONT_ARIBLK_16);

		/* a long server name must not push the chip out of the bar */
		if (i == 0 && vw > 150)
		{
			vw = 150;
		}
		segW[i] = (lw > vw ? lw : vw) + 2 * pad;
		total  += segW[i];
	}
	if (vg_ig.tag[0])
	{
		tagW   = UI_VgIg_Width(vg_ig.tag, .17f, UI_FONT_ARIBLK_16) + 10 + 2 * pad;
		total += tagW;
	}
	/* On a 4:3 screen the rect reaches under the word mark on the left; the
	 * boxes covered "MOD" there. Start behind it, and when the room is too
	 * small the server name gives way first (it is scaled down to fit). */
	if (x < VG_IG_MARK_END)
	{
		w -= VG_IG_MARK_END - x;
		x  = VG_IG_MARK_END;
	}
	if (total > w)
	{
		float less = total - w;

		if (less > segW[0] - 2 * pad - 50)
		{
			less = segW[0] - 2 * pad - 50;
		}
		if (less > 0)
		{
			segW[0] -= less;
			total   -= less;
		}
	}
	cx = x + (total < w ? (w - total) * .5f : 0);
	UI_FillRect(cx, y, total, h, vgIgChip);
	UI_VgIg_Outline(cx, y, total, h, vgIgBorder);

	if (vg_ig.tag[0])
	{
		float tw = tagW - 2 * pad;

		UI_FillRect(cx + pad, y + h * .5f - 6.5f, tw, 13, vg_ig.tagColor);
		UI_VgIg_Text(cx + pad + 5, y + h * .5f + 4, .17f, vgIgWhite, vg_ig.tag, UI_FONT_ARIBLK_16);
		cx += tagW;
		UI_FillRect(cx, y, .5f, h, vgIgBorder);
	}
	for (i = 0; i < 4; i++)
	{
		vec4_t *col = &vgIgText;

		UI_VgIg_Text(cx + pad, y + 8, lsc, vgIgDim, label[i], UI_FONT_COURBD_21);
		if (i == 3)
		{
			/* axis count red, allies count blue, like the mockup */
			float tx = cx + pad;

			tx += UI_VgIg_Text(tx, y + 20, vsc, vgIgAxis, va("%i", vg_ig.axis), UI_FONT_ARIBLK_16);
			tx += UI_VgIg_Text(tx, y + 20, vsc, vgIgText, " : ", UI_FONT_ARIBLK_16);
			UI_VgIg_Text(tx, y + 20, vsc, vgIgAllies, va("%i", vg_ig.allies), UI_FONT_ARIBLK_16);
		}
		else
		{
			float sc = (i == 0) ? UI_VgIg_FitScale(value[i], vsc, UI_FONT_ARIBLK_16, segW[i] - 2 * pad) : vsc;

			UI_VgIg_Text(cx + pad, y + 20, sc, *col, value[i], UI_FONT_ARIBLK_16);
		}
		cx += segW[i];
		if (i < 3)
		{
			UI_FillRect(cx, y, .5f, h, vgIgBorder);
		}
	}
}

/**
 * @brief Player block of the in-game top bar: "PLAYER", the name and
 * "TEAM · CLASS" right-aligned, then the avatar box (h x h) with the
 * first letter or digit of the name (the hub's avatar, ui_vg_hub.c).
 */
static void UI_VgIg_DrawPlayer(float x, float y, float w, float h)
{
	char       name[MAX_CVAR_VALUE_STRING];
	char       initial[2];
	char       label[32];
	char       cls[48];
	const char *team;
	vec4_t     *teamColor;
	float      bx = x + w - h, tx, sc;
	int        i;

	UI_VgIg_Pic(bx, y, h, h, 0, 0, 1, 1, vg_ig.shAvatar);
	UI_VgIg_Outline(bx, y, h, h, vgIgMid);

	Q_strncpyz(label, __("PLAYER"), sizeof(label));
	UI_VgIg_TextRight(bx - 8, y + 6, .12f, vgIgDim, label, UI_FONT_COURBD_21);

	trap_Cvar_VariableStringBuffer("name", name, sizeof(name));
	sc = UI_VgIg_FitScale(name, .23f, UI_FONT_ARIBLK_27, w - h - 12);
	UI_VgIg_TextRight(bx - 8, y + 20, sc, vgIgText, name, UI_FONT_ARIBLK_27);

	/* "ALLIES · SOLDIER": team in its colour, class muted */
	team = UI_VgIg_TeamName(vg_ig.myTeam, &teamColor);
	Q_strncpyz(cls, (vg_ig.myTeam == TEAM_AXIS || vg_ig.myTeam == TEAM_ALLIES) ? va("  ·  %s", UI_VgIg_ClassName(vg_ig.myClass)) : "", sizeof(cls));
	UI_VgIg_Upper(cls, sizeof(cls), cls);
	tx = bx - 8 - UI_VgIg_Width(cls, .12f, UI_FONT_COURBD_21);
	UI_VgIg_Text(tx, y + 29, .12f, vgIgMuted, cls, UI_FONT_COURBD_21);
	UI_VgIg_TextRight(tx, y + 29, .12f, *teamColor, team, UI_FONT_COURBD_21);

	/* avatar letter */
	initial[0] = initial[1] = '\0';
	Q_CleanStr(name);
	for (i = 0; name[i]; i++)
	{
		char c = name[i];

		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
		{
			initial[0] = (c >= 'a' && c <= 'z') ? (char)(c - ('a' - 'A')) : c;
			break;
		}
	}
	if (initial[0])
	{
		float tw = UI_VgIg_Width(initial, .3f, UI_FONT_ARIBLK_27);
		float th = (float)Text_Height_Ext(initial, .3f, 0, UI_VgIg_Font(UI_FONT_ARIBLK_27));

		UI_VgIg_Text(bx + (h - tw) * .5f, y + (h + th) * .5f, .3f, vgIgMuted, initial, UI_FONT_ARIBLK_27);
	}
}

/**
 * @brief Picture of the running map (UI_VgHub_DrawMapShot: own
 * levelshot cropped, never stretched, or the labelled placeholder), the
 * shade, the tag badge and "map: <name>" (the main menu's card picture,
 * ui_vg_hub.c UI_VgHub_DrawShot).
 */
static void UI_VgIg_DrawShot(float x, float y, float w, float h)
{
	char buf[96];

	/* the shared map picture (ui_vg_hub.c): the running map's own
	 * levelshot / command map cropped to the card, else the placeholder
	 * with "NO PREVIEW" (the map is installed - we are playing it - so
	 * no "not installed" line); hub_fade under the "map:" line */
	UI_VgHub_DrawMapShot(x, y, w, h, vg_ig.map, 0, vg_ig.shFade);

	if (vg_ig.tag[0])
	{
		float tw = UI_VgIg_Width(vg_ig.tag, .19f, UI_FONT_ARIBLK_16);

		UI_FillRect(x + 7, y + 7, tw + 10, 14, vg_ig.tagColor);
		UI_VgIg_Text(x + 12, y + 18, .19f, vgIgWhite, vg_ig.tag, UI_FONT_ARIBLK_16);
	}
	if (vg_ig.map[0])
	{
		Com_sprintf(buf, sizeof(buf), __("map: %s"), vg_ig.map);
		Text_Paint_Ext(x + 8, y + h - 6, .19f, .19f, vgIgText, buf, 0, 0, ITEM_TEXTSTYLE_SHADOWED, UI_VgIg_Font(UI_FONT_COURBD_21));
	}
}

/**
 * @brief Right part of the NOW PLAYING card: title, description, the
 * PLAYERS / PING / MODE / MISSION TIME columns, the fill bar and the
 * three team boxes.
 */
static void UI_VgIg_DrawStats(float x, float y, float w, float h)
{
	char        label[4][32], value[4][32];
	const char  *teamLabel[3];
	int         teamCount[3];
	vec4_t      *barColor = vg_ig.official ? &vg_ig.tagColor : &vgIgRed;
	float       colX, colW = w / 4.f, sc, boxW, by;
	int         i;
	const char  *sub;

	sc = UI_VgIg_FitScale(vg_ig.host, .23f, UI_FONT_ARIBLK_16, w);
	UI_VgIg_Text(x, y + 12, sc, vgIgText, vg_ig.host, UI_FONT_ARIBLK_16);
	/* description: the official server's line, else the game type */
	sub = vg_ig.desc[0] ? vg_ig.desc : UI_VgIg_GametypeName(vg_ig.gametype);
	UI_VgIg_Text(x, y + 24, UI_VgIg_FitScale(sub, .14f, UI_FONT_COURBD_21, w), vgIgMuted, sub, UI_FONT_COURBD_21);

	Q_strncpyz(label[0], __("PLAYERS"), sizeof(label[0]));
	Q_strncpyz(label[1], __("PING"), sizeof(label[1]));
	Q_strncpyz(label[2], __("MODE"), sizeof(label[2]));
	Q_strncpyz(label[3], __("MISSION TIME"), sizeof(label[3]));
	Com_sprintf(value[0], sizeof(value[0]), "%i/%i", vg_ig.players, vg_ig.maxClients);
	Q_strncpyz(value[1], vg_ig.ping[0] ? vg_ig.ping : "-", sizeof(value[1]));
	Q_strncpyz(value[2], vg_HubModeLabel(vg_ig.gametype), sizeof(value[2]));
	Q_strncpyz(value[3], vg_ig.time[0] ? vg_ig.time : "-", sizeof(value[3]));
	for (i = 0; i < 4; i++)
	{
		colX = x + i * colW;
		UI_VgIg_Text(colX, y + 46, UI_VgIg_FitScale(label[i], .115f, UI_FONT_COURBD_21, colW - 4), vgIgMuted, label[i], UI_FONT_COURBD_21);
		UI_VgIg_Text(colX, y + 62, UI_VgIg_FitScale(value[i], .24f, UI_FONT_ARIBLK_16, colW - 4), vgIgText, value[i], UI_FONT_ARIBLK_16);
	}

	/* fill bar: players / max */
	UI_FillRect(x, y + 71, w, 2.2f, vgIgBorder);
	if (vg_ig.maxClients > 0 && vg_ig.players > 0)
	{
		float f = (float)vg_ig.players / (float)vg_ig.maxClients;

		UI_FillRect(x, y + 71, w * (f > 1.f ? 1.f : f), 2.2f, *barColor);
	}

	/* team boxes */
	teamLabel[0] = __("AXIS");
	teamLabel[1] = __("ALLIES");
	teamLabel[2] = __("SPECTATORS");
	teamCount[0] = vg_ig.axis;
	teamCount[1] = vg_ig.allies;
	teamCount[2] = vg_ig.spec;
	boxW         = (w - 2 * 4.5f) / 3.f;
	by           = y + 85;
	for (i = 0; i < 3; i++)
	{
		float bx = x + i * (boxW + 4.5f);

		UI_VgIg_Outline(bx, by, boxW, 30, vgIgMid);
		UI_VgIg_Text(bx + 7, by + 10, UI_VgIg_FitScale(teamLabel[i], .115f, UI_FONT_COURBD_21, boxW - 10), vgIgMuted, teamLabel[i], UI_FONT_COURBD_21);
		UI_VgIg_Text(bx + 7, by + 25, .23f, vgIgText, va("%i", teamCount[i]), UI_FONT_ARIBLK_16);
	}
}

/**
 * @brief One "label ...... value" row of the YOU panel.
 */
static void UI_VgIg_KvRow(float x, float y, float w, const char *label, const char *value, vec4_t color, qhandle_t icon)
{
	float vw;

	UI_VgIg_Text(x, y + 9, .165f, vgIgLabel, label, UI_FONT_ARIBLK_16);
	vw = UI_VgIg_Width(value, .16f, UI_FONT_COURBD_21);
	UI_VgIg_Text(x + w - vw, y + 9, .16f, color, value, UI_FONT_COURBD_21);
	if (icon)
	{
		UI_VgIg_Pic(x + w - vw - 14, y + .5f, 10, 10, 0, 0, 1, 1, icon);
	}
	UI_FillRect(x, y + 15, w, .5f, vgIgLine);
}

/**
 * @brief YOU panel: portrait (class icon), name, slot and GUID, then
 * Team / Class / Weapon / Admin level.
 */
static void UI_VgIg_DrawYou(float x, float y, float w, float h)
{
	char       name[MAX_CVAR_VALUE_STRING], guid[MAX_CVAR_VALUE_STRING], line[64], lvl[16];
	const char *team;
	vec4_t     *teamColor;
	qhandle_t  icon = 0;
	float      ry;
	int        i;

	UI_VgIg_Text(x, y + 8, .13f, vgIgMuted, __("YOU"), UI_FONT_COURBD_21);

	/* portrait box: the class icon of the limbo menu on a dark tile */
	if (vg_ig.myClass >= 0 && vg_ig.myClass < NUM_PLAYER_CLASSES && (vg_ig.myTeam == TEAM_AXIS || vg_ig.myTeam == TEAM_ALLIES))
	{
		icon = vg_ig.shClass[vg_ig.myClass];
	}
	UI_VgIg_Pic(x, y + 16, 30, 38, 0, 0, 1, 1, vg_ig.shAvatar);
	UI_VgIg_Outline(x, y + 16, 30, 38, vgIgMid);
	if (icon)
	{
		UI_VgIg_Pic(x + 3, y + 23, 24, 24, 0, 0, 1, 1, icon);
	}

	trap_Cvar_VariableStringBuffer("name", name, sizeof(name));
	UI_VgIg_Text(x + 38, y + 36, UI_VgIg_FitScale(name, .25f, UI_FONT_ARIBLK_16, w - 40), vgIgText, name, UI_FONT_ARIBLK_16);
	/* "#<slot> · <first 8 GUID characters>": what an admin asks for */
	trap_Cvar_VariableStringBuffer("cl_guid", guid, sizeof(guid));
	for (i = 0; guid[i]; i++)
	{
		if (guid[i] >= 'A' && guid[i] <= 'Z')
		{
			guid[i] = (char)(guid[i] + ('a' - 'A'));
		}
	}
	guid[8] = '\0';
	Com_sprintf(line, sizeof(line), "#%i  ·  %s", vg_ig.clientNum, guid[0] ? guid : "-");
	UI_VgIg_Text(x + 38, y + 47, .135f, vgIgMuted, line, UI_FONT_COURBD_21);

	ry   = y + 64;
	team = UI_VgIg_TeamName(vg_ig.myTeam, &teamColor);
	UI_VgIg_KvRow(x, ry, w, __("Team"), team, *teamColor, 0);
	ry += 18;
	UI_VgIg_KvRow(x, ry, w, __("Class"), (vg_ig.myTeam == TEAM_AXIS || vg_ig.myTeam == TEAM_ALLIES) ? UI_VgIg_ClassName(vg_ig.myClass) : "-", vgIgText, icon);
	ry += 18;
	UI_VgIg_KvRow(x, ry, w, __("Weapon"), vg_ig.weapon[0] ? vg_ig.weapon : "-", vgIgText, 0);
	ry += 18;
	trap_Cvar_VariableStringBuffer("ui_vg_adminlevel", lvl, sizeof(lvl));
	UI_VgIg_KvRow(x, ry, w, __("Admin level"), (lvl[0] && Q_atoi(lvl) > 0) ? lvl : "-", Q_atoi(lvl) > 0 ? vgIgRedSoft : vgIgMuted, 0);
}

/**
 * @brief SERVER box: address, mod version, game type and map.
 */
static void UI_VgIg_DrawServer(float x, float y, float w, float h)
{
	const float sc = .14f;
	char        line[160];

	UI_VgIg_Text(x, y + 8, .13f, vgIgMuted, __("SERVER"), UI_FONT_COURBD_21);
	Com_sprintf(line, sizeof(line), "%s %s", __("address"), vg_ig.address[0] ? vg_ig.address : "-");
	UI_VgIg_Text(x, y + 24, UI_VgIg_FitScale(line, sc, UI_FONT_COURBD_21, w), vgIgLabel, line, UI_FONT_COURBD_21);
	Com_sprintf(line, sizeof(line), "%s %s %s", __("mod"), vg_ig.gameName[0] ? vg_ig.gameName : "-", vg_ig.modVersion);
	UI_VgIg_Text(x, y + 35, UI_VgIg_FitScale(line, sc, UI_FONT_COURBD_21, w), vgIgLabel, line, UI_FONT_COURBD_21);
	Com_sprintf(line, sizeof(line), "%s %s  ·  %s", __("gametype"), UI_VgIg_GametypeName(vg_ig.gametype), vg_ig.map);
	UI_VgIg_Text(x, y + 46, UI_VgIg_FitScale(line, sc, UI_FONT_COURBD_21, w), vgIgLabel, line, UI_FONT_COURBD_21);
}

/**
 * @brief Key hints at the bottom right: key caps and what they do,
 * right-aligned (mockup .keys). special: 0 = ESC back to game + ENTER
 * select, 1 = ESC back + arrows change + ENTER select, 2 = ESC back +
 * ENTER select.
 */
static void UI_VgIg_DrawKeys(int special, float x, float y, float w, float h)
{
	const char *key[3], *what[3];
	int        n = 0, i;
	float      sc = .13f, total = 0, tx;

	/* Stage 3 adds three sets for the admin pages (mockup adm-*): 3 = ESC
	 * back + ENTER run (FUN, BOTS, BANNERS, LEVELS, whose ESC returns to
	 * the admin menu), 4 = ESC back to game + ENTER run + UP/DOWN player
	 * (the admin menu itself: ESC closes the menus, the arrow keys move
	 * through the player list once it has the focus), 5 = ESC back to
	 * game + ENTER run (INFO PANEL, whose ESC always closed the menus).
	 * "run", not "select": Enter on a focused admin button runs its
	 * command at once. */
	key[n]  = "ESC";
	what[n] = (special == 0 || special == 4 || special == 5) ? __("back to game") : __("back");
	n++;
	if (special == 1)
	{
		key[n]  = "<- ->";
		what[n] = __("change");
		n++;
	}
	key[n]  = "ENTER";
	what[n] = (special >= 3 && special <= 5) ? __("run") : __("select");
	n++;
	if (special == 4)
	{
		key[n]  = __("UP/DOWN");
		what[n] = __("player");
		n++;
	}

	for (i = 0; i < n; i++)
	{
		total += UI_VgIg_Width(key[i], sc, UI_FONT_COURBD_21) + 8 + 5 + UI_VgIg_Width(what[i], sc, UI_FONT_COURBD_21) + (i < n - 1 ? 12 : 0);
	}
	tx = x + w - total;
	for (i = 0; i < n; i++)
	{
		float kw = UI_VgIg_Width(key[i], sc, UI_FONT_COURBD_21);

		UI_FillRect(tx, y, kw + 8, h, vgIgCap);
		UI_VgIg_Outline(tx, y, kw + 8, h, vgIgMid);
		UI_VgIg_Text(tx + 4, y + h - 3, sc, vgIgText, key[i], UI_FONT_COURBD_21);
		tx += kw + 8 + 5;
		tx += UI_VgIg_Text(tx, y + h - 3, sc, vgIgMuted, what[i], UI_FONT_COURBD_21) + 12;
	}
}

/**
 * @brief "LVL 5" chip right on the ADMIN rail entry; nothing for a
 * player without an admin level.
 */
static void UI_VgIg_DrawAdminChip(float x, float y, float w, float h)
{
	char  lvl[16], text[32];
	float tw;

	trap_Cvar_VariableStringBuffer("ui_vg_adminlevel", lvl, sizeof(lvl));
	if (Q_atoi(lvl) <= 0)
	{
		return;
	}
	Com_sprintf(text, sizeof(text), "%s %i", __("LVL"), Q_atoi(lvl));
	tw = UI_VgIg_Width(text, .12f, UI_FONT_COURBD_21);
	UI_VgIg_Outline(x + w - tw - 8, y, tw + 8, h, vgIgRed);
	UI_VgIg_Text(x + w - tw - 4, y + h - 2.5f, .12f, vgIgRedSoft, text, UI_FONT_COURBD_21);
}

/**
 * @brief Admin pages (stage 3): "Your admin level: 5 · Server Owner",
 * right-aligned at the right edge of the rect, like the mockups' line
 * under the top bar. The level is ui_vg_adminlevel (from the server's
 * vgadm_perms); the name is known only once the LEVELS page loaded the
 * level table (UI_VgPages_LevelName), until then the number stands
 * alone. Nothing for a player without a level (the page cannot be open
 * then anyway, but the cvar can be stale for a moment after a
 * vid_restart).
 */
static void UI_VgIg_DrawAdmLevel(float x, float y, float w, float h)
{
	char       lvl[16], num[16];
	const char *name;
	float      sc = .14f, tw, tx;
	int        level;

	trap_Cvar_VariableStringBuffer("ui_vg_adminlevel", lvl, sizeof(lvl));
	level = Q_atoi(lvl);
	if (level <= 0)
	{
		return;
	}
	name = UI_VgPages_LevelName(level);
	Com_sprintf(num, sizeof(num), "%i", level);
	/* measure the three parts, then draw them from the left so the
	 * whole line ends at the right edge */
	tw = UI_VgIg_Width(__("Your admin level:"), sc, UI_FONT_COURBD_21) + 4 + UI_VgIg_Width(num, sc, UI_FONT_COURBD_21);
	if (name && name[0])
	{
		tw += UI_VgIg_Width(va(" · %s", name), sc, UI_FONT_COURBD_21);
	}
	tx  = x + w - tw;
	tx += UI_VgIg_Text(tx, y + h - 2, sc, vgIgMuted, __("Your admin level:"), UI_FONT_COURBD_21) + 4;
	tx += UI_VgIg_Text(tx, y + h - 2, sc, vgIgRed, num, UI_FONT_COURBD_21);
	if (name && name[0])
	{
		/* the level name may carry colour codes from vg_adminlevels.cfg:
		 * drawn in the soft red unless it sets its own */
		UI_VgIg_Text(tx, y + h - 2, sc, vgIgRedSoft, va(" · %s", name), UI_FONT_COURBD_21);
	}
}

/**
 * @brief Admin menu (stage 3): "PLAYER // [BOT]GEORGE" over the action
 * column - the player the buttons will act on (UI_VgAdmin_SelectedName,
 * the same row UI_VgAdmin_Script reads the slot from). Mono caps like a
 * VG_SECTION head, the name in its own colours; "PLAYER" alone while the
 * list is empty.
 */
static void UI_VgIg_DrawAdmSel(float x, float y, float w, float h)
{
	const char *name = UI_VgAdmin_SelectedName();
	float      sc    = .145f, tx;

	tx = x + UI_VgIg_Text(x, y + h - 1, sc, vgIgMuted, __("PLAYER"), UI_FONT_COURBD_21);
	if (name[0])
	{
		tx += UI_VgIg_Text(tx, y + h - 1, sc, vgIgRed, "  //  ", UI_FONT_COURBD_21);
		UI_VgIg_Text(tx, y + h - 1, UI_VgIg_FitScale(name, sc, UI_FONT_COURBD_21, x + w - tx), vgIgText, name, UI_FONT_COURBD_21);
	}
	/* the 1 px line of VG_SECTION under the head */
	UI_FillRect(x, y + h + 2.5f, w, .6f, vgIgBorder);
}

/**
 * @brief Crumb of the ESC overview: "NOW PLAYING // <SERVER NAME>".
 */
static void UI_VgIg_DrawCrumb(float x, float y, float w, float h)
{
	char  host[96];
	float tx;

	UI_VgIg_Upper(host, sizeof(host), vg_ig.host);
	tx  = x + UI_VgIg_Text(x, y + h - 1, .145f, vgIgMuted, __("NOW PLAYING"), UI_FONT_COURBD_21);
	tx += UI_VgIg_Text(tx, y + h - 1, .145f, vgIgRed, "  //  ", UI_FONT_COURBD_21);
	UI_VgIg_Text(tx, y + h - 1, UI_VgIg_FitScale(host, .145f, UI_FONT_COURBD_21, x + w - tx), vgIgMuted, host, UI_FONT_COURBD_21);
}

/**
 * @brief Vote page, players tab: "SELECTED" and the selected player's
 * name (feeder FEEDER_PLAYER_LIST, uiInfo.playerIndex).
 */
static void UI_VgIg_DrawSelPlayer(float x, float y, float w, float h)
{
	const char *name = "-";

	if (uiInfo.playerIndex >= 0 && uiInfo.playerIndex < uiInfo.playerCount)
	{
		name = uiInfo.playerNames[uiInfo.playerIndex];
	}
	UI_VgIg_Text(x, y + 8, .13f, vgIgMuted, __("SELECTED"), UI_FONT_COURBD_21);
	UI_VgIg_Text(x, y + 26, UI_VgIg_FitScale(name, .27f, UI_FONT_ARIBLK_16, w), vgIgText, name, UI_FONT_ARIBLK_16);
}

/**
 * @brief Vote page, maps tab: preview, name and file of the map (or the
 * campaign) selected in the list.
 *
 * The list (FEEDER_ALLMAPS) stores the pick in ui_currentNetMap; while
 * the page lists campaigns (ui_netgametype 4, campaign servers) that
 * number is an index into the campaign list, as in UI_DrawMapCinematic.
 * upstream's UI_NETMAPPREVIEW ownerdraw cannot be used here: it shows
 * the server browser's preview, not the list's pick. The picture is
 * cropped to the box (levelshots are 4:3 or square), never stretched;
 * the last 30 units of the rect hold the two text lines.
 */
static void UI_VgIg_DrawMapInfo(float x, float y, float w, float h)
{
	const char *title = "", *file = "";
	qhandle_t  shot   = 0;
	int        n      = ui_currentNetMap.integer;
	float      ph     = h - 30.f;

	if (ui_netGameType.integer == GT_WOLF_CAMPAIGN)
	{
		if (n >= 0 && n < uiInfo.campaignCount)
		{
			campaignInfo_t *c = &uiInfo.campaignList[n];

			title = c->campaignName;
			file  = c->campaignShortName;
			if (c->campaignShot == -1 && c->campaignShotName && c->campaignShotName[0])
			{
				c->campaignShot = trap_R_RegisterShaderNoMip(c->campaignShotName);
			}
			shot = c->campaignShot > 0 ? c->campaignShot : 0;
		}
	}
	else if (n >= 0 && n < uiInfo.mapCount)
	{
		mapInfo *m = &uiInfo.mapList[n];

		title = m->mapName;
		file  = m->mapLoadName;
		/* the picture comes from the shared resolver below, by the bsp
		 * name (mapList[].imageName is never filled by ui_gameinfo.c:
		 * the .arena files have no levelshot key) */
	}
	if (!title || !title[0])
	{
		return;
	}
	if (ph > 20.f)
	{
		if (ui_netGameType.integer == GT_WOLF_CAMPAIGN && shot)
		{
			/* a campaign's own picture (its .campaign "mapTC" shot) */
			float aspect = w / ph, s0 = 0, s1 = 1, t0 = 0, t1 = 1;

			if (aspect >= 1.f)
			{
				t0 = .5f - .5f / aspect;
				t1 = .5f + .5f / aspect;
			}
			else
			{
				s0 = .5f - .5f * aspect;
				s1 = .5f + .5f * aspect;
			}
			UI_VgIg_Pic(x, y, w, ph, s0, t0, s1, t1, shot);
		}
		else
		{
			/* a map: the shared resolver (own levelshot / command map,
			 * else the placeholder with "NO PREVIEW"); a campaign
			 * without a picture gets the placeholder too (no name to
			 * look up -> the NONAME state, same label) */
			UI_VgHub_DrawMapShot(x, y, w, ph, ui_netGameType.integer == GT_WOLF_CAMPAIGN ? "" : file, 0, 0);
		}
		UI_VgIg_Outline(x, y, w, ph, vgIgBorder);
		y += ph + 2.f;
	}
	UI_VgIg_Text(x, y + 13, UI_VgIg_FitScale(title, .24f, UI_FONT_ARIBLK_16, w), vgIgText, title, UI_FONT_ARIBLK_16);
	if (file && file[0])
	{
		UI_VgIg_Text(x, y + 26, .14f, vgIgMuted, va("%s %s", __("file:"), file), UI_FONT_COURBD_21);
	}
}

/**
 * @brief Vote status, right-aligned: the running vote or "no vote
 * running", then the F1 / F2 reminder.
 */
static void UI_VgIg_DrawVoteStatus(float x, float y, float w, float h)
{
	char text[MAX_CVAR_VALUE_STRING];
	char voting[8];

	trap_Cvar_VariableStringBuffer("ui_vgig_voting", voting, sizeof(voting));
	if (voting[0] == '1')
	{
		trap_Cvar_VariableStringBuffer("ui_vgig_vote", text, sizeof(text));
	}
	else
	{
		Q_strncpyz(text, __("no vote running"), sizeof(text));
	}
	Q_strcat(text, sizeof(text), va("^7  ·  F1 %s  ·  F2 %s", __("yes"), __("no")));
	UI_VgIg_TextRight(x + w, y + h - 2, UI_VgIg_FitScale(text, .14f, UI_FONT_COURBD_21, w), vgIgMuted, text, UI_FONT_COURBD_21);
}

/**
 * @brief Server info page, left table: the facts of the server, one
 * "key  value" row each (mockup esc-serverinfo).
 */
static void UI_VgIg_DrawServerTable(float x, float y, float w, float h)
{
	/* The translated keys are copied: __() hands out one of only
	 * TRANSLATION_BUFFERS (8) rotating buffers, so ten translated keys
	 * kept as pointers overwrote each other (the table showed "Mod
	 * version" for the name, "Mod URL" for the address, ...). */
	char       key[10][48];
	char       value[10][96];
	int        i, n = 0;
	float      ry = y;

	Q_strncpyz(key[n], __("Name"), sizeof(key[0]));
	Q_strncpyz(value[n++], vg_ig.host, sizeof(value[0]));
	Q_strncpyz(key[n], __("Address"), sizeof(key[0]));
	Q_strncpyz(value[n++], vg_ig.address[0] ? vg_ig.address : "-", sizeof(value[0]));
	Q_strncpyz(key[n], __("Game name"), sizeof(key[0]));
	Q_strncpyz(value[n++], vg_ig.gameName[0] ? vg_ig.gameName : "-", sizeof(value[0]));
	Q_strncpyz(key[n], __("Game type"), sizeof(key[0]));
	Q_strncpyz(value[n++], UI_VgIg_GametypeName(vg_ig.gametype), sizeof(value[0]));
	Q_strncpyz(key[n], __("Map"), sizeof(key[0]));
	Q_strncpyz(value[n++], vg_ig.map, sizeof(value[0]));
	Q_strncpyz(key[n], __("Time limit"), sizeof(key[0]));
	Com_sprintf(value[n++], sizeof(value[0]), "%i", vg_ig.timelimit);
	Q_strncpyz(key[n], __("Players"), sizeof(key[0]));
	Com_sprintf(value[n++], sizeof(value[0]), "%i / %i", vg_ig.players, vg_ig.maxClients);
	Q_strncpyz(key[n], __("Mod version"), sizeof(key[0]));
	Q_strncpyz(value[n++], vg_ig.modVersion[0] ? vg_ig.modVersion : "-", sizeof(value[0]));
	Q_strncpyz(key[n], __("Mod URL"), sizeof(key[0]));
	Q_strncpyz(value[n++], vg_ig.modUrl[0] ? vg_ig.modUrl : "-", sizeof(value[0]));
	Q_strncpyz(key[n], __("Password"), sizeof(key[0]));
	Q_strncpyz(value[n++], vg_ig.needPass ? __("yes") : __("no"), sizeof(value[0]));

	for (i = 0; i < n; i++)
	{
		UI_VgIg_Text(x, ry + 11, .15f, vgIgMuted, key[i], UI_FONT_COURBD_21);
		UI_VgIg_Text(x + w * .45f, ry + 11, UI_VgIg_FitScale(value[i], .15f, UI_FONT_COURBD_21, w * .55f), vgIgText, value[i], UI_FONT_COURBD_21);
		UI_FillRect(x, ry + 16.5f, w, .5f, vgIgLine);
		ry += 17;
	}
}

qboolean UI_VgIg_OwnerDraw(int ownerDraw, int special, float x, float y, float w, float h)
{
	if (ownerDraw < UI_VG_IG_MATCH || ownerDraw > UI_VG_IG_ADMSEL)
	{
		return qfalse;
	}
	if (!vg_ig.registered)
	{
		/* painted before the first UI_VgIg_Frame of this ui instance:
		 * no textures yet, draw nothing for this one frame */
		return qtrue;
	}
	switch (ownerDraw)
	{
	case UI_VG_IG_MATCH:
		UI_VgIg_DrawMatch(x, y, w, h);
		break;
	case UI_VG_IG_PLAYER:
		UI_VgIg_DrawPlayer(x, y, w, h);
		break;
	case UI_VG_IG_SHOT:
		UI_VgIg_DrawShot(x, y, w, h);
		break;
	case UI_VG_IG_STATS:
		UI_VgIg_DrawStats(x, y, w, h);
		break;
	case UI_VG_IG_YOU:
		UI_VgIg_DrawYou(x, y, w, h);
		break;
	case UI_VG_IG_SERVER:
		UI_VgIg_DrawServer(x, y, w, h);
		break;
	case UI_VG_IG_KEYS:
		UI_VgIg_DrawKeys(special, x, y, w, h);
		break;
	case UI_VG_IG_ADMINCHIP:
		UI_VgIg_DrawAdminChip(x, y, w, h);
		break;
	case UI_VG_IG_CRUMB:
		UI_VgIg_DrawCrumb(x, y, w, h);
		break;
	case UI_VG_IG_SELPLAYER:
		UI_VgIg_DrawSelPlayer(x, y, w, h);
		break;
	case UI_VG_IG_MAPINFO:
		UI_VgIg_DrawMapInfo(x, y, w, h);
		break;
	case UI_VG_IG_VOTESTATUS:
		UI_VgIg_DrawVoteStatus(x, y, w, h);
		break;
	case UI_VG_IG_ADMLEVEL:
		UI_VgIg_DrawAdmLevel(x, y, w, h);
		break;
	case UI_VG_IG_ADMSEL:
		UI_VgIg_DrawAdmSel(x, y, w, h);
		break;
	default:
		UI_VgIg_DrawServerTable(x, y, w, h);
		break;
	}
	return qtrue;
}
