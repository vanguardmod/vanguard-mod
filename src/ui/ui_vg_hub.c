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
 * ui_vg_hub.c - live data of the "server hub" main menu (main.menu).
 *
 * The menu itself is plain menu script; this file feeds it:
 *
 *   - QUICK JOIN cards: the official servers from
 *     ui/vg_official_servers.txt (pk3). Every 30 s while the menu is open
 *     each server is queried with the engine's own server browser
 *     machinery: "ping <addr>" (the ping queue, trap_LAN_GetPing*) for
 *     the round trip time and trap_LAN_ServerStatus ("getstatus") for
 *     map, players, game type and mod version. Texts go to cvars
 *     ui_vghub<N>_* that the menu shows; levelshot, tag badge and fill
 *     bar are ownerdraws (UI_VG_HUB_*, menudef.h).
 *   - UPDATE AVAILABLE badge: newest release number seen on any official
 *     server that runs VanguardMod (vg_HubIsVanguardStatus: serverinfo
 *     "vanguard_dev" / "vg_fun"; another mod's "mod_version", e.g. the
 *     legacy mod's v2.82.1, is ignored) - its serverinfo "vg_latest" if
 *     set, else its "mod_version" - compared with the running ui's
 *     ETLEGACY_VERSION (the mod's git describe; a dev build
 *     "v0.18.0-12-gabc" counts as v0.18.0, so it never sees v0.18.0 as
 *     an update).
 *     The client cannot do HTTPS from the menu, and the official servers
 *     auto-update to the latest release (Pterodactyl egg), so what they
 *     run is the best "latest release" signal the menu can get without a
 *     new protocol. No answer = no badge.
 *   - STATUS box: official servers online, players summed, master server
 *     reachable ("globalservers" once per 5 minutes, like the browser).
 *   - NEWS panel: the newest entries of changelogs/news.txt, generated
 *     with the in-game changelogs by tools/gen_changelogs.py from
 *     docs/RELEASE_NOTES.md, in the player's language (cl_lang).
 *
 * DNS: the official servers have names (fun.vanguardmod.com:27961).
 * Every engine call that takes an address string resolves it again
 * (NET_StringToAdr, blocking getaddrinfo), and trap_LAN_ServerStatus has
 * to be polled every frame for its answer. So the name is resolved ONCE
 * per refresh: "ping <name>" (EXEC_NOW) resolves it and puts the numeric
 * address into the ping queue, where trap_LAN_GetPing reads it back; all
 * polling then uses that numeric "ip:port" (no lookup). A name that does
 * not resolve is tried again only after VG_HUB_RESOLVE_RETRY_MS, so a
 * broken DNS costs one lookup per two minutes, not one per frame. The
 * one lookup still blocks the frame it runs in (the engine has no
 * asynchronous resolver for the ui); docs/MAIN_MENU.md has the timing.
 *
 * Network load: per refresh and server one getinfo and one getstatus
 * (the engine resends getstatus every cl_serverStatusResendTime while
 * unanswered, at most VG_HUB_TIMEOUT_MS). Nothing runs while the menu is
 * closed or the client is connected.
 *
 * State lives in one file-scope struct (the ui module's own pattern, see
 * ui_vg_admin.c); UI_VgHub_Init() clears it when the ui restarts.
 */

#include "ui_local.h"
#include "ui_vg_hub.h"
#include "ui_vg_hub_core.h"
#include "ui_vg_zipshot.h"
#include "../qcommon/puff.h"

#define VG_HUB_FILE                 "ui/vg_official_servers.txt"
#define VG_HUB_NEWS_FILE            "changelogs/news.txt"
#define VG_HUB_MAX_SERVERS          3        /* cards in main.menu */
#define VG_HUB_MAX_NEWS             2        /* rows in the NEWS panel */
#define VG_HUB_REFRESH_MS           30000    /* server query interval while the menu is open */
#define VG_HUB_MIN_REFRESH_MS       5000     /* reopening the menu / "refresh" cannot query faster */
#define VG_HUB_TIMEOUT_MS           4000     /* no getstatus answer by then = offline */
#define VG_HUB_RESOLVE_RETRY_MS     120000   /* a name that did not resolve waits this long */
#define VG_HUB_MASTER_INTERVAL_MS   300000   /* master server check interval */
#define VG_HUB_MASTER_WAIT_MS       4000     /* time the master gets to answer */
#define VG_HUB_SLOW_LOOKUP_MS       250      /* a lookup slower than this is always logged */
/* text items the fit pass tracks: main.menu has ~50; since the menu
 * redesign stage 2 the hub pages (server browser, HOST, REPLAYS, ...,
 * ui_vg_hubpage.c) use the same pass, so the table holds all of them */
#define VG_HUB_MAX_FIT              512
#define VG_HUB_FIT_INTERVAL_MS      250      /* fit pass interval: cvar texts change, widths are cheap */

/* Card states, also the value of cvar ui_vghub<N>_state that main.menu
 * tests (cvarTest / showCvar) to pick what a card shows. */
#define VG_HUB_STATE_SOON           1        /* no address, or announced but unreachable */
#define VG_HUB_STATE_QUERY          2        /* first query running */
#define VG_HUB_STATE_ONLINE         3        /* answered: data valid, JOIN active */
#define VG_HUB_STATE_OFFLINE        4        /* no answer / name did not resolve */

/* Master server check states (cvar ui_vghub_master shows them). */
#define VG_HUB_MASTER_CHECKING      0
#define VG_HUB_MASTER_ONLINE        1
#define VG_HUB_MASTER_OFFLINE       2

typedef struct
{
	/* --- from ui/vg_official_servers.txt --- */
	char tag[16];                 /* badge text */
	char title[64];               /* card title, shown as written */
	char desc[128];               /* English msgid, translated on publish */
	char address[128];            /* "host:port" as configured, JOIN uses it */
	vec4_t color;                 /* badge + bar colour */
	qboolean soon;                /* unreachable -> COMING SOON, not OFFLINE */
	qboolean configured;          /* address present and sane */

	/* --- live state --- */
	int state;                    /* VG_HUB_STATE_* */
	char resolved[64];            /* numeric "ip:port" from the ping queue */
	int nextResolve;              /* realTime before which a failed name is not retried */
	int pingSlot;                 /* our ping queue slot, -1 = none */
	qboolean pingPending;         /* getinfo sent, no answer read yet */
	qboolean statusPending;       /* getstatus sent, no answer yet */
	int sendMsec;                 /* trap_Milliseconds() when getstatus was sent */
	int deadline;                 /* realTime when an unanswered query counts as offline */
	int ping;                     /* ms, -1 = unknown */
	qboolean pingFromQueue;       /* ping came from the ping queue (exact), not the getstatus round trip */
	int players;
	int maxPlayers;
	int gametype;
	char map[64];
	char version[32];             /* release this server reports (vg_latest or mod_version) */
} vgHubServer_t;

typedef struct
{
	char version[16];
	char title[96];
	char text[256];
} vgHubNews_t;

typedef struct
{
	qboolean loaded;              /* list + news read for this ui instance */
	qboolean active;              /* the main menu was visible last frame */
	int numServers;
	vgHubServer_t servers[VG_HUB_MAX_SERVERS];
	int nextRefresh;              /* realTime of the next server query */
	int lastRefresh;              /* realTime of the last one, 0 = never (rate limit) */

	int masterState;              /* VG_HUB_MASTER_* */
	int masterAsked;              /* realTime the master was asked, 0 = no check running */
	int nextMaster;               /* realTime of the next master check */

	char update[32];              /* newer release seen, "" = no badge */

	int numNews;
	vgHubNews_t news[VG_HUB_MAX_NEWS];

	/* text fitting (UI_VgHub_FitTexts): the scale each item was parsed
	 * with, so a shrunk text can grow back when its value gets shorter */
	int numFit;
	itemDef_t *fitItem[VG_HUB_MAX_FIT];
	float fitBase[VG_HUB_MAX_FIT];
	int nextFit;                  /* realTime of the next fit pass */

	float lastCursorX, lastCursorY; /* cursor of the last frame (UI_VgHub_ClearStaleHover) */

	/* textures (assets-source/hub/gen_hub_textures.py) */
	qhandle_t shStripes;
	qhandle_t shFade;
	qhandle_t shDot;
	qhandle_t shAvatar;
} vgHub_t;

static vgHub_t vg_hub;

/* getstatus answers can be long (every serverinfo cvar plus one line per
 * player); the engine keeps BIG_INFO_STRING. Static: too big for the
 * stack of a per-frame function. */
static char vg_hubStatus[BIG_INFO_STRING];

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Set a per-card cvar ui_vghub<card>_<key>. Own name buffer: the
 * value is often a va() result, and nesting va() twice is fragile.
 */
static void UI_VgHub_SetCardCvar(int card, const char *key, const char *value)
{
	char name[64];

	Com_sprintf(name, sizeof(name), "ui_vghub%i_%s", card, key);
	trap_Cvar_Set(name, value);
}

/**
 * @brief The running mod's version as the badge compares it.
 * ETLEGACY_VERSION of the ui module is the mod's git describe
 * ("v0.16.0", "v0.16.0-4-gabc1234", cmake/ETLVersion.cmake).
 */
static const char *UI_VgHub_MyVersion(void)
{
	return ETLEGACY_VERSION;
}

/* ------------------------------------------------------------------ */
/* loading: server list and news                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Parse one "server { ... }" block of ui/vg_official_servers.txt.
 * Unknown keys are reported and skipped (only single-value keys can be
 * skipped safely, which is all a future key should be).
 */
static qboolean UI_VgHub_ParseServer(int handle, vgHubServer_t *s)
{
	pc_token_t token;

	if (!trap_PC_ReadToken(handle, &token) || Q_stricmp(token.string, "{"))
	{
		return qfalse;
	}
	while (trap_PC_ReadToken(handle, &token))
	{
		if (!Q_stricmp(token.string, "}"))
		{
			return qtrue;
		}
		if (!Q_stricmp(token.string, "tag") || !Q_stricmp(token.string, "title")
		    || !Q_stricmp(token.string, "desc") || !Q_stricmp(token.string, "address"))
		{
			char       key[16];
			pc_token_t value;

			Q_strncpyz(key, token.string, sizeof(key));
			if (!trap_PC_ReadToken(handle, &value))
			{
				return qfalse;
			}
			if (!Q_stricmp(key, "tag"))
			{
				Q_strncpyz(s->tag, value.string, sizeof(s->tag));
			}
			else if (!Q_stricmp(key, "title"))
			{
				Q_strncpyz(s->title, value.string, sizeof(s->title));
			}
			else if (!Q_stricmp(key, "desc"))
			{
				Q_strncpyz(s->desc, value.string, sizeof(s->desc));
			}
			else
			{
				Q_strncpyz(s->address, value.string, sizeof(s->address));
			}
		}
		else if (!Q_stricmp(token.string, "color"))
		{
			if (!PC_Float_Parse(handle, &s->color[0]) || !PC_Float_Parse(handle, &s->color[1])
			    || !PC_Float_Parse(handle, &s->color[2]))
			{
				return qfalse;
			}
			s->color[3] = 1.0f;
		}
		else if (!Q_stricmp(token.string, "soon"))
		{
			int soon;

			if (!PC_Int_Parse(handle, &soon))
			{
				return qfalse;
			}
			s->soon = soon ? qtrue : qfalse;
		}
		else
		{
			pc_token_t skip;

			Com_Printf(S_COLOR_YELLOW "%s: unknown key '%s' ignored\n", VG_HUB_FILE, token.string);
			if (!trap_PC_ReadToken(handle, &skip))
			{
				return qfalse;
			}
		}
	}
	return qfalse;    /* end of file inside a block */
}

/**
 * @brief Read ui/vg_official_servers.txt. A missing or broken file leaves
 * cards that show COMING SOON - never a broken menu.
 */
static void UI_VgHub_LoadServers(void)
{
	pc_token_t token;
	int        handle, i;

	vg_hub.numServers = 0;
	handle            = trap_PC_LoadSource(VG_HUB_FILE);
	if (!handle)
	{
		Com_Printf(S_COLOR_YELLOW "%s not found: the main menu shows no official servers\n", VG_HUB_FILE);
		return;
	}
	while (trap_PC_ReadToken(handle, &token))
	{
		vgHubServer_t *s;

		if (Q_stricmp(token.string, "server"))
		{
			Com_Printf(S_COLOR_YELLOW "%s: expected 'server', got '%s'\n", VG_HUB_FILE, token.string);
			break;
		}
		if (vg_hub.numServers >= VG_HUB_MAX_SERVERS)
		{
			Com_Printf(S_COLOR_YELLOW "%s: more than %d servers, the rest is ignored\n", VG_HUB_FILE, VG_HUB_MAX_SERVERS);
			break;
		}
		s = &vg_hub.servers[vg_hub.numServers];
		Com_Memset(s, 0, sizeof(*s));
		Vector4Set(s->color, .6f, .6f, .6f, 1.f);
		if (!UI_VgHub_ParseServer(handle, s))
		{
			Com_Printf(S_COLOR_YELLOW "%s: broken server block, stopped reading\n", VG_HUB_FILE);
			break;
		}
		vg_hub.numServers++;
	}
	trap_PC_FreeSource(handle);

	for (i = 0; i < vg_hub.numServers; i++)
	{
		vgHubServer_t *s = &vg_hub.servers[i];

		s->pingSlot = -1;
		s->ping     = -1;
		/* "" = server does not exist yet. Anything that could break the
		 * console command line ("ping <addr>", "connect <addr>") is
		 * refused here, see vg_HubAddressOk. */
		s->configured = vg_HubAddressOk(s->address) ? qtrue : qfalse;
		if (s->address[0] && !s->configured)
		{
			Com_Printf(S_COLOR_YELLOW "%s: address '%s' of %s is not a host:port, card shows COMING SOON\n",
			           VG_HUB_FILE, s->address, s->tag);
		}
		s->state = s->configured ? VG_HUB_STATE_QUERY : VG_HUB_STATE_SOON;
	}
}

/**
 * @brief Read the newest VG_HUB_MAX_NEWS entries of changelogs/news.txt
 * in the player's language. The file lists entries newest first, "en"
 * and "de" lines mixed; a language without entries falls back to "en".
 */
static void UI_VgHub_LoadNews(void)
{
	static char  buf[16384];
	static char  work[sizeof(buf)];
	fileHandle_t f;
	int          len, pass;
	char         lang[MAX_CVAR_VALUE_STRING];
	const char   *want;

	vg_hub.numNews = 0;
	len            = trap_FS_FOpenFile(VG_HUB_NEWS_FILE, &f, FS_READ);
	if (len <= 0 || !f)
	{
		if (f)
		{
			trap_FS_FCloseFile(f);
		}
		return;
	}
	if (len >= (int)sizeof(buf))
	{
		len = (int)sizeof(buf) - 1;
	}
	trap_FS_Read(buf, len, f);
	buf[len] = '\0';
	trap_FS_FCloseFile(f);

	/* the catalogue the ui translates with is chosen by cl_lang too
	 * ("de", "de_DE", ...): German for every "de*", English otherwise.
	 * LATCHED value, like the translation code (qcommon/i18n.c
	 * I18N_GetLanguage, cg_servercmds.c): cl_lang is CVAR_LATCH, so a
	 * language switch at runtime (OPTIONS language list, "/cl_lang de"
	 * + vid_restart) only sets the latched string while the plain value
	 * stays the old one until the engine re-registers the cvar. Reading
	 * the plain value gave a German menu with the ENGLISH news panel;
	 * trap_Cvar_LatchedVariableStringBuffer returns the latched string
	 * if there is one, else the value - always the language the menus
	 * are translated into. */
	trap_Cvar_LatchedVariableStringBuffer("cl_lang", lang, sizeof(lang));
	want = !Q_stricmpn(lang, "de", 2) ? "de" : "en";

	for (pass = 0; pass < 2 && !vg_hub.numNews; pass++)
	{
		char *line;

		if (pass == 1)
		{
			if (!Q_stricmp(want, "en"))
			{
				break;
			}
			want = "en";
		}
		Q_strncpyz(work, buf, sizeof(work));
		line = work;
		while (line && *line && vg_hub.numNews < VG_HUB_MAX_NEWS)
		{
			char *next = strchr(line, '\n');
			char *l, *v, *t, *x;

			if (next)
			{
				*next++ = '\0';
			}
			if (vg_HubSplitNewsLine(line, &l, &v, &t, &x) && !Q_stricmp(l, want))
			{
				vgHubNews_t *n = &vg_hub.news[vg_hub.numNews++];

				Q_strncpyz(n->version, v, sizeof(n->version));
				Q_strncpyz(n->title, t, sizeof(n->title));
				Q_strncpyz(n->text, x, sizeof(n->text));
			}
			line = next;
		}
	}
}

/* ------------------------------------------------------------------ */
/* publishing to the menu                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Write one card's cvars (texts the menu shows) from its state.
 */
static void UI_VgHub_PublishCard(int card)
{
	vgHubServer_t *s = card < vg_hub.numServers ? &vg_hub.servers[card] : NULL;
	char          tmp[128];

	if (!s)
	{
		/* fewer than three servers configured: an empty COMING SOON card */
		UI_VgHub_SetCardCvar(card, "state", va("%i", VG_HUB_STATE_SOON));
		UI_VgHub_SetCardCvar(card, "title", "");
		UI_VgHub_SetCardCvar(card, "desc", "");
		UI_VgHub_SetCardCvar(card, "players", "-");
		UI_VgHub_SetCardCvar(card, "ping", "-");
		UI_VgHub_SetCardCvar(card, "mode", "-");
		return;
	}

	UI_VgHub_SetCardCvar(card, "state", va("%i", s->state));
	UI_VgHub_SetCardCvar(card, "title", s->title);
	/* desc is an English msgid (marked _() in the file, German in
	 * assets/locale/de.po); copy the translation before the next __() */
	Q_strncpyz(tmp, s->desc[0] ? __(s->desc) : "", sizeof(tmp));
	UI_VgHub_SetCardCvar(card, "desc", tmp);

	if (s->state == VG_HUB_STATE_ONLINE)
	{
		UI_VgHub_SetCardCvar(card, "players", va("%i/%i", s->players, s->maxPlayers));
		UI_VgHub_SetCardCvar(card, "ping", s->ping >= 0 ? va("%i ms", s->ping) : "-");
		UI_VgHub_SetCardCvar(card, "mode", vg_HubModeLabel(s->gametype));
	}
	else
	{
		UI_VgHub_SetCardCvar(card, "players", "-");
		UI_VgHub_SetCardCvar(card, "ping", "-");
		UI_VgHub_SetCardCvar(card, "mode", "-");
	}
}

/**
 * @brief Status box, update badge and master line.
 */
static void UI_VgHub_PublishStatus(void)
{
	int        i, online = 0, players = 0;
	const char *best = NULL;
	char       tmp[128];

	for (i = 0; i < vg_hub.numServers; i++)
	{
		vgHubServer_t *s = &vg_hub.servers[i];

		if (s->state != VG_HUB_STATE_ONLINE)
		{
			continue;
		}
		online++;
		players += s->players;
		if (s->version[0] && (!best || vg_HubIsNewer(best, s->version)))
		{
			best = s->version;
		}
	}

	/* badge: only a version that parses AND is newer than ours */
	vg_hub.update[0] = '\0';
	if (best && vg_HubIsNewer(UI_VgHub_MyVersion(), best))
	{
		Q_strncpyz(vg_hub.update, best, sizeof(vg_hub.update));
	}

	/* "2/3 official servers": online / configured, the cards show which */
	Q_strncpyz(tmp, va(__("%i/%i official servers"), online, vg_hub.numServers), sizeof(tmp));
	trap_Cvar_Set("ui_vghub_servers", tmp);
	Q_strncpyz(tmp, va(__("^2%i^9 players online"), players), sizeof(tmp));
	trap_Cvar_Set("ui_vghub_players", tmp);

	switch (vg_hub.masterState)
	{
	case VG_HUB_MASTER_ONLINE:
		Q_strncpyz(tmp, __("master: online"), sizeof(tmp));
		break;
	case VG_HUB_MASTER_OFFLINE:
		Q_strncpyz(tmp, __("master: offline"), sizeof(tmp));
		break;
	default:
		Q_strncpyz(tmp, __("master: checking..."), sizeof(tmp));
		break;
	}
	trap_Cvar_Set("ui_vghub_master", tmp);
}

/**
 * @brief NEWS panel cvars ui_vghub_news<N>_{ver,title,text} and the
 * entry count (the menu hides empty rows).
 */
static void UI_VgHub_PublishNews(void)
{
	int  i;
	char name[64];

	trap_Cvar_Set("ui_vghub_news_count", va("%i", vg_hub.numNews));
	for (i = 0; i < VG_HUB_MAX_NEWS; i++)
	{
		const vgHubNews_t *n = i < vg_hub.numNews ? &vg_hub.news[i] : NULL;

		Com_sprintf(name, sizeof(name), "ui_vghub_news%i_ver", i);
		trap_Cvar_Set(name, n ? n->version : "");
		Com_sprintf(name, sizeof(name), "ui_vghub_news%i_title", i);
		trap_Cvar_Set(name, n ? n->title : "");
		Com_sprintf(name, sizeof(name), "ui_vghub_news%i_text", i);
		trap_Cvar_Set(name, n ? n->text : "");
	}
}

/* --- accessors for the connect screen (ui_vg_connect.c, menu redesign
 * stage 2, fork B). Placed here next to the news code on purpose: the
 * in-game menu work (stage 1) appends its own accessors at the end of
 * this file, so the two branches do not touch the same lines. --- */

/**
 * @brief Newest NEWS entry (version, title, text) in the menu language,
 * for the NEWS box of the connect screen. qfalse when there is none.
 *
 * Why reuse the hub's news: it is the same "what is new" text the main
 * menu shows (changelogs/news.txt, generated from the release notes), so
 * the connect screen needs no second source and no extra release step.
 */
qboolean UI_VgHub_LatestNews(const char **version, const char **title, const char **text)
{
	/* The connect screen may come before the main menu was ever shown
	 * in this ui instance (client started with +connect): then the hub
	 * files are read once on demand. Same loader as the in-game menus
	 * (UI_VgHub_EnsureLoaded, stage 1): one load path, and it sets
	 * vg_hub.loaded, so the main menu does not read the files again. */
	UI_VgHub_EnsureLoaded();
	if (vg_hub.numNews <= 0)
	{
		return qfalse;
	}
	*version = vg_hub.news[0].version;
	*title   = vg_hub.news[0].title;
	*text    = vg_hub.news[0].text;
	return qtrue;
}

/**
 * @brief What the hub knows about the official server at an address
 * (as typed for "connect": the configured name or the resolved
 * "ip:port"): its title and - if the last query answered - map, game
 * type and players. qfalse when the address is no official card.
 *
 * Why: while connecting, the client knows nothing about the server but
 * its address (the serverinfo arrives with the gamestate). A QUICK JOIN
 * card already queried it, so the connect screen can show the server's
 * name and map at once instead of a bare address.
 */
qboolean UI_VgHub_ServerForAddress(const char *addr, char *title, int titleSize, char *map, int mapSize,
                                   int *gametype, int *players, int *maxPlayers)
{
	int i;

	if (!addr || !addr[0])
	{
		return qfalse;
	}
	for (i = 0; i < vg_hub.numServers; i++)
	{
		const vgHubServer_t *s = &vg_hub.servers[i];

		if (!s->configured
		    || (Q_stricmp(s->address, addr) && (!s->resolved[0] || Q_stricmp(s->resolved, addr))))
		{
			continue;
		}
		Q_strncpyz(title, s->title, titleSize);
		if (s->state == VG_HUB_STATE_ONLINE)
		{
			Q_strncpyz(map, s->map, mapSize);
			*gametype   = s->gametype;
			*players    = s->players;
			*maxPlayers = s->maxPlayers;
		}
		else
		{
			map[0]      = '\0';
			*gametype   = -1;
			*players    = -1;
			*maxPlayers = -1;
		}
		return qtrue;
	}
	return qfalse;
}

/* ------------------------------------------------------------------ */
/* querying                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Free our ping queue slot, but only while it still holds our
 * server (the browser may have taken it over in the meantime).
 */
static void UI_VgHub_ReleasePing(vgHubServer_t *s)
{
	if (s->pingSlot >= 0)
	{
		char adr[64];
		int  t;

		trap_LAN_GetPing(s->pingSlot, adr, sizeof(adr), &t);
		if (s->resolved[0] && !Q_stricmp(adr, s->resolved))
		{
			trap_LAN_ClearPing(s->pingSlot);
		}
	}
	s->pingSlot    = -1;
	s->pingPending = qfalse;
}

/**
 * @brief "-4 " for a host name or IPv4 address, "" for an explicit IPv6
 * address ("[::1]:27960").
 *
 * Why: the game server only accepts IPv4 clients - ClientConnect checks
 * the "ip" userinfo key with an IPv4-only parser (GetParsedIP in
 * g_client.c, upstream) and drops an IPv6 client with "Malformed IP in
 * userinfo". "connect <name>" picks whatever the resolver returns first,
 * which is the IPv6 address for "localhost" and for any official host
 * name that ever gets an AAAA record. Seen on the rig: JOIN on a name
 * that resolved to [::1] connected and was dropped at once. So the hub
 * resolves and connects with "-4" (ping and connect both take it),
 * unless the list file gives an IPv6 address on purpose.
 * v0.23.0: VanguardMod servers now accept IPv6 clients (g_vg_ipaddr.c),
 * but "-4" stays: IPv4 works on every server, also on older VanguardMod
 * and other ETLegacy servers, and the hub cannot know a server's
 * version before it connects.
 */
static const char *UI_VgHub_Family(const vgHubServer_t *s)
{
	return s->address[0] == '[' ? "" : "-4 ";
}

/**
 * @brief Card number of the official server at a numeric address, or -1.
 *
 * Why here: the server browser (ui_vg_browser.c) marks official servers
 * (OFFICIAL badge, "official first" sort). The list file names them by
 * host name, the browser knows only the numeric "ip:port" the master
 * gave it - and the hub already resolved every name once per refresh
 * (s->resolved, see UI_VgHub_Ping). Comparing with that costs no DNS
 * lookup in the browser. A server the hub has not resolved yet (main
 * menu never shown, name did not resolve) is simply not marked: no
 * guessing by host name, which any server could copy.
 */
int UI_VgHub_OfficialIndex(const char *numericAddr)
{
	int i;

	if (!numericAddr || !numericAddr[0])
	{
		return -1;
	}
	for (i = 0; i < vg_hub.numServers; i++)
	{
		const vgHubServer_t *s = &vg_hub.servers[i];

		if (s->configured && s->resolved[0] && !Q_stricmp(s->resolved, numericAddr))
		{
			return i;
		}
	}
	return -1;
}

/**
 * @brief Tag text ("FUN") and badge colour of an official card, for the
 * browser's detail panel. qfalse for an index that is not a card.
 */
qboolean UI_VgHub_OfficialTag(int card, const char **tag, float *color)
{
	if (card < 0 || card >= vg_hub.numServers)
	{
		return qfalse;
	}
	*tag = vg_hub.servers[card].tag;
	Vector4Copy(vg_hub.servers[card].color, color);
	return qtrue;
}

/**
 * @brief Resolve the server's name and send a getinfo ping in one go.
 *
 * "ping <address>" runs at once (EXEC_NOW): NET_StringToAdr resolves the
 * name (the only DNS lookup of this refresh), the request takes a slot
 * of the ping queue and the numeric address can be read back with
 * trap_LAN_GetPing. Before/after snapshots of the 16 slots find that
 * slot (vg_HubPingSlotChanged). No changed slot = the name did not
 * resolve (the command returns silently, the engine prints
 * "Error resolving").
 *
 * @return qtrue with s->resolved set, qfalse if the name did not resolve
 */
static qboolean UI_VgHub_Ping(vgHubServer_t *s)
{
	char before[MAX_PINGREQUESTS][64];
	int  beforeTime[MAX_PINGREQUESTS];
	char adr[64];
	int  i, t, start, took;

	UI_VgHub_ReleasePing(s);
	for (i = 0; i < MAX_PINGREQUESTS; i++)
	{
		trap_LAN_GetPing(i, before[i], sizeof(before[i]), &beforeTime[i]);
	}

	start = trap_Milliseconds();
	trap_Cmd_ExecuteText(EXEC_NOW, va("ping %s%s", UI_VgHub_Family(s), s->address));
	took = trap_Milliseconds() - start;

	for (i = 0; i < MAX_PINGREQUESTS; i++)
	{
		trap_LAN_GetPing(i, adr, sizeof(adr), &t);
		if (vg_HubPingSlotChanged(before[i], beforeTime[i], adr, t))
		{
			Q_strncpyz(s->resolved, adr, sizeof(s->resolved));
			s->pingSlot      = i;
			s->pingPending   = qtrue;
			s->pingFromQueue = qfalse;
			if (took > VG_HUB_SLOW_LOOKUP_MS)
			{
				Com_Printf(S_COLOR_YELLOW "main menu: looking up %s took %i ms\n", s->address, took);
			}
			else
			{
				Com_DPrintf("main menu: %s is %s (lookup %i ms)\n", s->address, s->resolved, took);
			}
			return qtrue;
		}
	}

	/* The developer line is how the lookup time of a failing name was
	 * measured for docs/MAIN_MENU.md; slow failures are always logged. */
	if (took > VG_HUB_SLOW_LOOKUP_MS)
	{
		Com_Printf(S_COLOR_YELLOW "main menu: %s did not resolve (%i ms), next try in %i s\n",
		           s->address, took, VG_HUB_RESOLVE_RETRY_MS / 1000);
	}
	else
	{
		Com_DPrintf("main menu: %s did not resolve (%i ms)\n", s->address, took);
	}
	s->resolved[0] = '\0';
	return qfalse;
}

/* ------------------------------------------------------------------ */
/* Map preview: ONE resolver + painter for every map picture          */
/* ------------------------------------------------------------------ */

/*
 * Every VanguardMod screen that shows a map picture (server browser
 * detail panel, quick-join cards, connect screen backdrop, ESC NOW
 * PLAYING card, vote MAPS preview, HOST preview, REPLAYS detail) asks
 * UI_VgHub_MapShot / UI_VgHub_DrawMapShot. Before (v0.17), each had its
 * own variant: some registered "levelshots/<map>" blindly, some only for
 * installed maps, some fell back to the stock "unknownmap" picture, some
 * to stripes, the browser to nothing at all (an empty black box for a
 * custom map like uje_goldrush that the client does not have).
 *
 * How ETLegacy finds a levelshot: there is no "levelshot" key in .arena
 * files (ui_gameinfo.c reads map, longname, briefing, type, ...), the
 * stock ui and the loading screen register "levelshots/<map>" and the
 * renderer tries <name>.png/.tga/.jpg/.jpeg (renderercommon
 * imageLoaders) - or a shader script entry of that name. The command map
 * is "levelshots/<map>_cc" (cgame CG_RegisterGraphics); a lot of custom
 * maps ship only that one, so it is the second choice here
 * (vg_HubMapShotCandidate). Both come from the map's OWN pk3 - nothing
 * third-party is bundled; without them our own placeholder
 * (hub_noshot.tga, assets-source/hub/gen_hub_textures.py) is shown with
 * a translated label.
 *
 * Why files are checked before anything is registered: the renderer
 * remembers a failed register as a "default shader" under that name
 * (R_FindShader hashes it) and hands the same failure back later, even
 * after the map's pk3 arrived by download. So a name is only registered
 * once one of its image files exists.
 *
 * Cache: a found picture is kept for the life of the ui instance
 * (shader handles stay valid until a vid_restart, which restarts the ui
 * and clears this table in UI_VgHub_Init). A MISS is never kept across
 * a filesystem restart: ETLegacy restarts filesystem, renderer AND ui
 * when a download completes and on every disconnect (seen on the rig:
 * "Client download complete - restarting", then a fresh ui), which
 * empties this table. On top of that a miss is looked up again after
 * VG_MAPSHOT_RECHECK_MS as a safety net (a few trap_FS_FOpenFile calls,
 * no renderer work; each prints a "Can't find" line with developer 1,
 * hence not more often).
 *
 * Downloaded maps (rig, 2026-12-07): ETLegacy stores a downloaded map
 * pk3 in <homepath>/etmain/dlcache/<pack>.pk3 (FS_CONTAINER, files.c
 * FS_AddContainerDirectory) and, with pak isolation, puts dlcache pk3s
 * into the search path only while a server references them. In the menu
 * - after the disconnect and after a client restart - such a map is not
 * installed for the ui, so "levelshots/<map>" cannot be loaded.
 * The engine still lets the ui READ that pk3 as a plain file: it is a
 * loose file below etmain/ (a directory of the search path), and loose
 * reads are only restricted while connected to a pure server
 * (FS_FOpenFileReadDir, fs_numServerPaks). So for a map that is not
 * installed, UI_VgHub_MapShotFromDlcache opens dlcache/<map>.pk3, finds
 * levelshots/<map>[_cc].* in its zip directory (ui_vg_zipshot.c, a
 * strict reader for an untrusted file), inflates it with the engine
 * tree's puff.c and writes the picture ONCE as a loose file
 * vanguard/vgcache/levelshots/<map>.<ext> in the homepath, which the
 * renderer then loads by that exact name. Next time (also after a
 * restart) the cached file is found first and the pk3 is not touched.
 */

#define VG_MAPSHOT_CACHE        32       /* maps remembered (LRU) */
#define VG_MAPSHOT_RECHECK_MS   10000    /* a miss is looked up again after this (safety net) */
#define VG_MAPSHOT_INSET        .06f     /* border cut off a map's own picture (photo frames) */

typedef struct
{
	char map[VG_HUB_MAPNAME_MAX];  /* as asked for (case kept, compared without case) */
	int state;                     /* VG_MAPSHOT_* */
	qhandle_t shot;                /* the map's own picture, 0 = placeholder */
	int checkedAt;                 /* trap_Milliseconds() of the last lookup (misses expire) */
	int usedAt;                    /* trap_Milliseconds() of the last use (LRU eviction) */
	long dlcacheSig;               /* sizes of the dlcache pk3s last tried (0 = none):
	                                * packs that gave nothing are not read again on
	                                * every recheck, only when they changed */
} vgMapShot_t;

static vgMapShot_t vg_mapShots[VG_MAPSHOT_CACHE];
static qhandle_t   vg_mapShotPlaceholder;   /* hub_noshot, registered on first use */

/**
 * @brief Forget every cached map picture (the ui restarted: the old
 * shader handles belong to the previous renderer instance).
 */
static void UI_VgHub_MapShotReset(void)
{
	Com_Memset(vg_mapShots, 0, sizeof(vg_mapShots));
	vg_mapShotPlaceholder = 0;
}

/**
 * @brief Does a file exist in the search path? (pk3s and loose files)
 *
 * trap_FS_FOpenFile, not a renderer call: no warning, no "default
 * shader" left behind for a name that does not exist yet.
 */
static qboolean UI_VgHub_FileExists(const char *name)
{
	fileHandle_t f   = 0;
	int          len = trap_FS_FOpenFile(name, &f, FS_READ);

	if (f)
	{
		trap_FS_FCloseFile(f);
	}
	return len > 0 ? qtrue : qfalse;
}

/* ---- levelshot out of a downloaded (dlcache) pk3 ------------------ */

/*
 * Buffers for one extraction. Static (bss, no file size): the ui has no
 * general heap, the sizes are fixed by the reader's caps, and only one
 * extraction runs at a time (the ui is single threaded).
 *   in:  the zip tail (EOCD + central directory), later the local header
 *        plus the stored data of the one entry
 *   out: the unpacked picture; also the scratch buffer for skipping
 */
#define VG_ZIP_IN_SIZE  (VG_ZIP_MAX_DATA + VG_ZIP_LOCAL_HEADER + 2L * 65535L)
static unsigned char vg_zipIn[VG_ZIP_IN_SIZE > VG_ZIP_TAIL_MAX ? VG_ZIP_IN_SIZE : VG_ZIP_TAIL_MAX];
static unsigned char vg_zipOut[VG_ZIP_MAX_DATA];

/* pk3s bigger than this are not opened (no real map pk3 comes close) */
#define VG_DLCACHE_MAX_PK3 (512L * 1024L * 1024L)

/**
 * @brief Adapter from the reader's inflate callback to the engine tree's
 * puff() (src/qcommon/puff.c, linked into the ui module: small, no
 * zlib dependency in a mod module, and it never writes more than
 * *dstLen bytes - a stream that wants more is an error).
 */
static int UI_VgHub_Puff(unsigned char *dst, unsigned long *dstLen, const unsigned char *src, unsigned long *srcLen)
{
	uint32_t d = (uint32_t)*dstLen;
	uint32_t n = (uint32_t)*srcLen;
	int32_t  r = puff(dst, &d, (uint8_t *)src, &n);   /* puff does not write to its source */

	*dstLen = d;
	*srcLen = n;
	return (int)r;
}

/**
 * @brief Read and drop n bytes: the ui has no seek call (UI_FS_* has
 * open / read / write / close only), so getting to the end of a pk3
 * means reading through it. Once per map (the result is cached on disk).
 */
static void UI_VgHub_FSkip(fileHandle_t f, long n)
{
	while (n > 0)
	{
		int chunk = n > (long)sizeof(vg_zipOut) ? (int)sizeof(vg_zipOut) : (int)n;

		trap_FS_Read(vg_zipOut, chunk, f);
		n -= chunk;
	}
}

/**
 * @brief Read a byte range [off, off + len) of a file into vg_zipIn.
 * @return qfalse if the file is gone or not that big any more
 */
static qboolean UI_VgHub_ReadRange(const char *path, long off, long len)
{
	fileHandle_t f    = 0;
	long         size = trap_FS_FOpenFile(path, &f, FS_READ);

	if (!f || size <= 0 || off < 0 || len < 0 || len > (long)sizeof(vg_zipIn) || off > size - len)
	{
		if (f)
		{
			trap_FS_FCloseFile(f);
		}
		return qfalse;
	}
	UI_VgHub_FSkip(f, off);
	trap_FS_Read(vg_zipIn, (int)len, f);
	trap_FS_FCloseFile(f);
	return qtrue;
}

/**
 * @brief Pull map's picture out of one pk3 and store it in vgcache/.
 *
 * @param[in] pk3  qpath of the pk3 ("dlcache/<name>.pk3")
 * @param[in] size its length (from trap_FS_FOpenFile)
 * @param[out] out cache file name written ("vgcache/levelshots/...")
 * @return qtrue if a picture was written to out
 */
static qboolean UI_VgHub_ExtractShot(const char *map, const char *pk3, long size, char *out, int outSize)
{
	vgZipShot_t   shot;
	long          tailLen, hdrLen, got;
	unsigned long skip;
	fileHandle_t  f     = 0;
	int           start = trap_Milliseconds();   /* logged: the read blocks one frame */

	if (size < 22 || size > VG_DLCACHE_MAX_PK3)
	{
		return qfalse;
	}
	/* 1) the tail: EOCD + central directory */
	tailLen = size < (long)VG_ZIP_TAIL_MAX ? size : (long)VG_ZIP_TAIL_MAX;
	if (!UI_VgHub_ReadRange(pk3, size - tailLen, tailLen)
	    || !vg_ZipFindShot(vg_zipIn, (unsigned long)tailLen, (unsigned long)size, map, &shot))
	{
		return qfalse;
	}
	/* 2) local header (30 + name + extra, each at most 64K) + data in
	 *    one read; the reader checked localOffset + compSize < size */
	hdrLen = (long)(VG_ZIP_LOCAL_HEADER + 2L * 65535L + (long)shot.compSize);
	if (hdrLen > size - (long)shot.localOffset)
	{
		hdrLen = size - (long)shot.localOffset;
	}
	if (!UI_VgHub_ReadRange(pk3, (long)shot.localOffset, hdrLen)
	    || !vg_ZipLocalData(vg_zipIn, (unsigned long)hdrLen, &shot, map, &skip)
	    || skip > (unsigned long)hdrLen || shot.compSize > (unsigned long)hdrLen - skip)
	{
		return qfalse;
	}
	/* 3) unpack (size + CRC-32 checked), check the picture's magic */
	got = vg_ZipExtract(&shot, vg_zipIn + skip, shot.compSize, vg_zipOut, sizeof(vg_zipOut), UI_VgHub_Puff);
	if (got <= 0 || !vg_ZipShotMagicOk(&shot, vg_zipOut, (unsigned long)got)
	    || !vg_ZipShotCacheName(map, shot.candidate, shot.ext, out, outSize))
	{
		return qfalse;
	}
	/* 4) write the loose file into <homepath>/<mod>/vgcache/levelshots/
	 *    (FS_WRITE goes to fs_gamedir; the engine refuses .pk3 / library
	 *    names anyway, ours are image extensions only) */
	if (trap_FS_FOpenFile(out, &f, FS_WRITE) < 0 || !f)
	{
		return qfalse;
	}
	trap_FS_Write(vg_zipOut, (int)got, f);
	trap_FS_FCloseFile(f);
	/* trap_FS_Write reports nothing: read the size back, a short file
	 * (disk full) is deleted instead of being shown half */
	if (trap_FS_FOpenFile(out, &f, FS_READ) != got)
	{
		if (f)
		{
			trap_FS_FCloseFile(f);
		}
		trap_FS_Delete(out);
		return qfalse;
	}
	trap_FS_FCloseFile(f);
	Com_Printf("^7VanguardMod: map preview for %s taken from %s (%d ms)\n", map, pk3, trap_Milliseconds() - start);
	return qtrue;
}

/**
 * @brief A not-installed map's picture from the vgcache or, once, from
 * its downloaded pk3. Sets e->shot / e->state on success.
 *
 * Which pk3: dlcache/<map>.pk3 first (the server's pack name; for most
 * custom maps it equals the bsp name), then dlcache pk3s whose name
 * starts with the map name (e.g. "te_valhalla_b2.pk3"), at most 4 - a
 * pk3 with an unrelated name is not searched (that would mean reading
 * every downloaded pk3 for every unknown map). The cached picture is
 * not refreshed when a pack of the same name changes later (a new map
 * version normally gets a new pk3 name); deleting vanguard/vgcache/
 * rebuilds it.
 */
static void UI_VgHub_MapShotFromDlcache(vgMapShot_t *e)
{
	static const char *const exts[] = { "jpg", "jpeg", "tga", "png" };
	char                     name[MAX_QPATH];
	char                     list[4096];
	struct
	{
		char path[MAX_QPATH];
		long size;
	}                        cand[5];
	char                     *p;
	int                      c, i, n, pass, nCand = 0;
	long                     sig = 0;
	fileHandle_t             f;

	/* already extracted earlier (this run or a previous one)? One
	 * directory listing instead of eight trap_FS_FOpenFile probes: a
	 * listing is silent, each failed open prints "Can't find" with
	 * developer 1 - on every recheck of every unknown map */
	n = trap_FS_GetFileList("vgcache/levelshots", "", list, sizeof(list));
	for (c = 0; c < 2 && n > 0; c++)
	{
		for (i = 0; i < (int)ARRAY_LEN(exts); i++)
		{
			const char *base;
			int         k;
			qboolean    listed = qfalse;

			if (!vg_ZipShotCacheName(e->map, c, exts[i], name, sizeof(name)))
			{
				continue;
			}
			base = name + strlen("vgcache/levelshots/");
			for (p = list, k = 0; k < n && p < list + sizeof(list); k++, p += strlen(p) + 1)
			{
				if (!strcmp(p, base))
				{
					listed = qtrue;
					break;
				}
			}
			if (listed && UI_VgHub_FileExists(name))
			{
				/* with extension: the file IS this name (a map name may
				 * contain dots, which an extension-less lookup would cut) */
				e->shot  = trap_R_RegisterShaderNoMip(name);
				e->state = e->shot ? VG_MAPSHOT_OWN : e->state;
				return;
			}
		}
	}

	/* candidate packs from ONE listing of dlcache/ (silent, unlike a
	 * failed open): "<map>.pk3" first, then up to 4 "<map>*.pk3" */
	n = trap_FS_GetFileList("dlcache", ".pk3", list, sizeof(list));
	for (pass = 0; pass < 2; pass++)
	{
		for (p = list, i = 0; i < n && p < list + sizeof(list) && nCand < (int)ARRAY_LEN(cand); i++, p += strlen(p) + 1)
		{
			qboolean exact = Q_stricmp(p, va("%s.pk3", e->map)) == 0;

			if ((pass == 0) != exact || Q_stricmpn(p, e->map, (int)strlen(e->map))
			    || strchr(p, '/') || strchr(p, '\\') || strlen(p) + strlen("dlcache/") >= sizeof(cand[0].path))
			{
				continue;
			}
			Com_sprintf(cand[nCand].path, sizeof(cand[nCand].path), "dlcache/%s", p);
			f                 = 0;
			cand[nCand].size  = trap_FS_FOpenFile(cand[nCand].path, &f, FS_READ);
			if (f)
			{
				trap_FS_FCloseFile(f);
			}
			if (cand[nCand].size > 0)
			{
				sig += cand[nCand].size + nCand;
				nCand++;
			}
		}
	}
	/* the same packs (count and sizes) gave nothing last time: do not
	 * read them through again on every recheck */
	if (!nCand || sig == e->dlcacheSig)
	{
		return;
	}
	e->dlcacheSig = sig;
	for (i = 0; i < nCand; i++)
	{
		if (UI_VgHub_ExtractShot(e->map, cand[i].path, cand[i].size, name, sizeof(name)))
		{
			e->shot  = trap_R_RegisterShaderNoMip(name);
			e->state = e->shot ? VG_MAPSHOT_OWN : e->state;
			return;
		}
	}
}

/**
 * @brief Look a map's picture up (no cache): sets e->state and e->shot.
 *
 * Order: levelshots/<map> then levelshots/<map>_cc, each only if one of
 * its image files exists. For an installed map that has none of them,
 * one last blind register of levelshots/<map> catches a levelshot that a
 * shader script of the map defines (the name is not a file then); for an
 * installed map the result cannot change later, so the "default shader"
 * this may leave behind does no harm.
 */
static void UI_VgHub_MapShotResolve(vgMapShot_t *e)
{
	static const char *const exts[] = { ".png", ".tga", ".jpg", ".jpeg" };
	char                     name[MAX_QPATH];
	qboolean                 installed;
	int                      n, i;

	e->shot  = 0;
	e->state = VG_MAPSHOT_NONAME;
	if (!vg_HubMapNameOk(e->map))
	{
		return;
	}
	installed = UI_VgHub_FileExists(va("maps/%s.bsp", e->map));
	for (n = 0; n < VG_HUB_MAPSHOT_CANDIDATES && !e->shot; n++)
	{
		if (!vg_HubMapShotCandidate(e->map, n, name, sizeof(name)))
		{
			continue;
		}
		for (i = 0; i < (int)ARRAY_LEN(exts); i++)
		{
			if (UI_VgHub_FileExists(va("%s%s", name, exts[i])))
			{
				/* without extension: the renderer picks the file in its
				 * own order, like the stock ui does */
				e->shot = trap_R_RegisterShaderNoMip(name);
				break;
			}
		}
	}
	if (!e->shot && installed && vg_HubMapShotCandidate(e->map, 0, name, sizeof(name)))
	{
		e->shot = trap_R_RegisterShaderNoMip(name);
	}
	if (e->shot)
	{
		e->state = VG_MAPSHOT_OWN;
	}
	else
	{
		e->state = installed ? VG_MAPSHOT_NOSHOT : VG_MAPSHOT_MISSING;
	}
	if (!e->shot && !installed)
	{
		/* downloaded but isolated in dlcache/: see the block comment */
		UI_VgHub_MapShotFromDlcache(e);
	}
}

/**
 * @brief The picture to show for a map: its own levelshot / command map
 * or the placeholder. See the block comment above.
 *
 * @param[in]  map   map name as the server / demo / arena reports it
 * @param[out] state VG_MAPSHOT_* (may be NULL)
 * @return a shader handle, never 0 once the placeholder is registered
 */
qhandle_t UI_VgHub_MapShot(const char *map, int *state)
{
	vgMapShot_t *e   = NULL;
	/* trap_Milliseconds, not uiDC.realTime: the connect screen is drawn
	 * outside UI_Refresh, where realTime stands still - a miss would
	 * never expire during a download */
	int         now  = trap_Milliseconds();
	int         i;

	if (!vg_mapShotPlaceholder)
	{
		vg_mapShotPlaceholder = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_noshot");
	}
	if (!map || !vg_HubMapNameOk(map))
	{
		/* empty or unsafe name: never cached, never near the filesystem */
		if (state)
		{
			*state = VG_MAPSHOT_NONAME;
		}
		return vg_mapShotPlaceholder;
	}
	for (i = 0; i < VG_MAPSHOT_CACHE; i++)
	{
		if (vg_mapShots[i].map[0] && !Q_stricmp(vg_mapShots[i].map, map))
		{
			e = &vg_mapShots[i];
			break;
		}
	}
	if (!e)
	{
		/* free slot, else the least recently used one */
		e = &vg_mapShots[0];
		for (i = 0; i < VG_MAPSHOT_CACHE; i++)
		{
			if (!vg_mapShots[i].map[0])
			{
				e = &vg_mapShots[i];
				break;
			}
			if (vg_mapShots[i].usedAt < e->usedAt)
			{
				e = &vg_mapShots[i];
			}
		}
		Com_Memset(e, 0, sizeof(*e));
		Q_strncpyz(e->map, map, sizeof(e->map));
		UI_VgHub_MapShotResolve(e);
		e->checkedAt = now;
	}
	else if (e->state != VG_MAPSHOT_OWN && now - e->checkedAt >= VG_MAPSHOT_RECHECK_MS)
	{
		/* a miss expires: the map may have been downloaded meanwhile */
		UI_VgHub_MapShotResolve(e);
		e->checkedAt = now;
	}
	e->usedAt = now;
	if (state)
	{
		*state = e->state;
	}
	return e->shot ? e->shot : vg_mapShotPlaceholder;
}

/**
 * @brief Paint the "NO PREVIEW" label (and for a map that is not
 * installed a second, smaller line) centred over a placeholder.
 *
 * The placeholder art has no text in it, so the label is translated
 * (__(), assets/locale/<lang>.po). Scales follow the box height so the
 * label fits a small quick-join card and a big browser panel alike; the
 * second line is left out in boxes too low for two lines and shrinks to
 * the box width (the German text is longer).
 */
static void UI_VgHub_MapShotLabel(float x, float y, float w, float h, int state, int flags)
{
	static vec4_t title   = { .91f, .89f, .86f, .95f };   /* #e8e3dc, hub text */
	static vec4_t muted   = { .62f, .59f, .55f, 1.f };    /* a touch above #8a847b: on the dark band */
	fontHelper_t  *bold   = &uiInfo.uiDC.Assets.fonts[UI_FONT_ARIBLK_16];
	fontHelper_t  *mono   = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	float         ts      = h * .0021f, ss, tw, sw, th, maxW = w - 12;
	char          line1[64], line2[96], line3[96];

	/* copies: __() hands out rotating buffers. ASCII "-" in the second
	 * line, no em dash: the ET fonts are Latin-1 only, U+2014 painted a
	 * wrong glyph ("x") on the rig. */
	Q_strncpyz(line1, __("NO PREVIEW"), sizeof(line1));
	line2[0] = '\0';
	if (state == VG_MAPSHOT_MISSING && h >= 56)
	{
		Q_strncpyz(line2, (flags & VG_MAPSHOT_F_JOINHINT) ? __("map not installed - downloads on join") : __("map not installed"),
		           sizeof(line2));
	}
	ts = ts < .13f ? .13f : (ts > .26f ? .26f : ts);
	/* the small line's size follows the box, not the (maybe shrunk)
	 * title: "KEINE VORSCHAU" shrinking on a card must not take the
	 * second line down with it */
	ss = ts * .6f;
	tw = Text_Width_Ext(line1, ts, 0, bold);
	if (tw > maxW && tw > 0)
	{
		ts *= maxW / tw;
		tw  = maxW;
	}
	th = Text_Height_Ext(line1, ts, 0, bold);
	ss = ss < .12f ? .12f : ss;   /* below that the mono font is hard to read at 1080p */
	/* a second line that does not fit (the German "Map nicht
	 * installiert - wird beim Beitreten geladen" on a quick-join card)
	 * is split at its " - " into two lines instead of shrinking, so it
	 * stays readable */
	line3[0] = '\0';
	sw       = line2[0] ? Text_Width_Ext(line2, ss, 0, mono) : 0;
	if (sw > maxW)
	{
		char *dash = strstr(line2, " - ");

		if (dash)
		{
			Q_strncpyz(line3, dash + 3, sizeof(line3));
			*dash = '\0';
			sw    = Text_Width_Ext(line2, ss, 0, mono);
			if (Text_Width_Ext(line3, ss, 0, mono) > sw)
			{
				sw = Text_Width_Ext(line3, ss, 0, mono);
			}
		}
	}
	if (sw > maxW && sw > 0)
	{
		ss *= maxW / sw;
	}
	/* the placeholder's shield sits just above the middle; the title's
	 * baseline goes a bit below it, the small line(s) under the title */
	{
		float by = y + h * .5f + th * .5f + (line2[0] ? 2.f : 0.f);
		float lh = line2[0] ? Text_Height_Ext(line2, ss, 0, mono) + 5.f : 0.f;

		Text_Paint_Ext(x + (w - tw) * .5f, by, ts, ts, title, line1, 0, 0, ITEM_TEXTSTYLE_SHADOWED, bold);
		if (line2[0])
		{
			Text_Paint_Ext(x + (w - Text_Width_Ext(line2, ss, 0, mono)) * .5f, by + lh, ss, ss, muted, line2, 0, 0,
			               ITEM_TEXTSTYLE_SHADOWED, mono);
		}
		if (line3[0])
		{
			Text_Paint_Ext(x + (w - Text_Width_Ext(line3, ss, 0, mono)) * .5f, by + 2.f * lh - 1.f, ss, ss, muted, line3, 0, 0,
			               ITEM_TEXTSTYLE_SHADOWED, mono);
		}
	}
}

/**
 * @brief Paint a map's picture into a box: cropped to the box's aspect
 * (levelshots, command maps and the placeholder are square; never
 * stretched; an own picture loses 6 % on every edge, its photo
 * frame), then an optional overlay over the whole box (e.g. the
 * hub_fade bottom shade under a "map:" caption), then - only for the
 * placeholder - the translated label. Captions, badges and frames stay
 * with the caller.
 *
 * @param[in] map     map name (any source; unsafe names get the placeholder)
 * @param[in] flags   VG_MAPSHOT_F_* (ui_vg_hub.h)
 * @param[in] overlay shader drawn over the picture before the label, 0 = none
 * @return the VG_MAPSHOT_* state, so a caller can skip its own extras
 */
int UI_VgHub_DrawMapShot(float x, float y, float w, float h, const char *map, int flags, qhandle_t overlay)
{
	int       state;
	qhandle_t sh  = UI_VgHub_MapShot(map, &state);
	/* 6 % off every edge of a map's own picture: several stock
	 * levelshots (goldrush, oasis, ...) have a light photo border that
	 * showed as a white stripe at the box's edge; the placeholder has no
	 * border and is shown whole */
	float     in  = state == VG_MAPSHOT_OWN ? VG_MAPSHOT_INSET : 0.f;
	float     r   = 1.f - 2.f * in;   /* usable texture range */
	float     s0  = in, s1 = 1.f - in, t0 = in, t1 = 1.f - in;
	float     px  = x, py = y, pw = w, ph = h;

	if (w <= 0 || h <= 0)
	{
		return state;
	}
	if (w >= h)
	{
		t0 = .5f - r * .5f * h / w;
		t1 = .5f + r * .5f * h / w;
	}
	else
	{
		s0 = .5f - r * .5f * w / h;
		s1 = .5f + r * .5f * w / h;
	}
	if (sh)
	{
		UI_AdjustFrom640(&px, &py, &pw, &ph);
		trap_R_DrawStretchPic(px, py, pw, ph, s0, t0, s1, t1, sh);
	}
	if (overlay)
	{
		px = x; py = y; pw = w; ph = h;
		UI_AdjustFrom640(&px, &py, &pw, &ph);
		trap_R_DrawStretchPic(px, py, pw, ph, 0, 0, 1, 1, overlay);
	}
	if (state != VG_MAPSHOT_OWN)
	{
		UI_VgHub_MapShotLabel(x, y, w, h, state, flags);
	}
	return state;
}

/**
 * @brief A getstatus answer arrived: take map, players, game type and
 * version from it.
 */
static void UI_VgHub_ReadStatus(vgHubServer_t *s, const char *status)
{
	char val[64];
	int  maxc, priv, i;

	vg_HubInfoValue(status, "mapname", val, sizeof(val));
	/* map names go into a file path: keep them plain */
	for (i = 0; val[i]; i++)
	{
		char c = val[i];

		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
		{
			val[i] = '\0';
			break;
		}
	}
	Q_strncpyz(s->map, val, sizeof(s->map));
	Q_strlwr(s->map);
	vg_HubInfoValue(status, "g_gametype", val, sizeof(val));
	s->gametype = Q_atoi(val);
	vg_HubInfoValue(status, "sv_maxclients", val, sizeof(val));
	maxc = Q_atoi(val);
	vg_HubInfoValue(status, "sv_privateClients", val, sizeof(val));
	priv = Q_atoi(val);
	/* the public slots, like getinfo's sv_maxclients (SVC_Info) */
	s->maxPlayers = maxc - priv > 0 ? maxc - priv : maxc;
	s->players    = vg_HubCountPlayers(status);

	/* Only a VanguardMod server's numbers count for the update badge.
	 * Why: "mod_version" is set by every ETLegacy-based mod, and the
	 * legacy mod reports its own release ("v2.82.1"). An address in the
	 * official list that answers with another mod (a test list, DNS
	 * pointing at an old box, a server between reinstalls) made the hub
	 * show "UPDATE AVAILABLE: v2.82.1" - an ETLegacy version, not ours,
	 * and always "newer" than v0.x. The card itself (map, players, ping)
	 * still shows such a server; only its version is ignored. */
	s->version[0] = '\0';
	if (!vg_HubIsVanguardStatus(status))
	{
		return;
	}

	/* vg_latest: optional serverinfo key an official server can set
	 * ("sets vg_latest v0.17.0", e.g. from the egg's update check) to
	 * announce a release it does not run yet; else the version it runs */
	if (!vg_HubInfoValue(status, "vg_latest", s->version, sizeof(s->version)) || !s->version[0])
	{
		vg_HubInfoValue(status, "mod_version", s->version, sizeof(s->version));
	}
}

/**
 * @brief Start a refresh: one ping + one getstatus per configured server.
 */
static void UI_VgHub_StartRefresh(void)
{
	int i, now = uiInfo.uiDC.realTime;

	vg_hub.lastRefresh = now ? now : 1;
	vg_hub.nextRefresh = now + VG_HUB_REFRESH_MS;

	/* The engine keeps one answered getstatus per address and returns it
	 * forever (CL_ServerStatus does not ask again once a slot holds an
	 * answer); resetting all slots is the only way to get fresh data.
	 * The browser's server info popup uses the same slots, but it is not
	 * open while the main menu is. */
	trap_LAN_ServerStatus(NULL, NULL, 0);

	for (i = 0; i < vg_hub.numServers; i++)
	{
		vgHubServer_t *s = &vg_hub.servers[i];

		if (!s->configured)
		{
			continue;
		}
		if (now < s->nextResolve || !UI_VgHub_Ping(s))
		{
			if (now >= s->nextResolve)
			{
				s->nextResolve = now + VG_HUB_RESOLVE_RETRY_MS;
			}
			s->statusPending = qfalse;
			s->state         = s->soon ? VG_HUB_STATE_SOON : VG_HUB_STATE_OFFLINE;
			UI_VgHub_PublishCard(i);
			continue;
		}
		s->nextResolve = 0;
		/* first call sends "getstatus" and returns 0 (nothing cached) */
		trap_LAN_ServerStatus(s->resolved, vg_hubStatus, sizeof(vg_hubStatus));
		s->sendMsec      = trap_Milliseconds();
		s->deadline      = now + VG_HUB_TIMEOUT_MS;
		s->statusPending = qtrue;
		/* an online card keeps its data during the refresh (no flicker) */
		if (s->state != VG_HUB_STATE_ONLINE)
		{
			s->state = VG_HUB_STATE_QUERY;
			UI_VgHub_PublishCard(i);
		}
	}
	UI_VgHub_PublishStatus();
}

/**
 * @brief Collect answers (every frame while the menu is open; cheap when
 * nothing is pending).
 */
static void UI_VgHub_Poll(void)
{
	int      i, now = uiInfo.uiDC.realTime;
	qboolean any = qfalse;

	for (i = 0; i < vg_hub.numServers; i++)
	{
		vgHubServer_t *s      = &vg_hub.servers[i];
		qboolean      changed = qfalse;

		/* exact round trip from the ping queue (getinfo answer)
		 *
		 * fix in v0.19.0 (server browser row lost its name and ping after
		 * ui_load / a language switch): a non-empty info text does NOT
		 * mean "answered". CL_Ping_f reuses a slot without clearing its
		 * info, so right after "ping <addr>" the slot still holds the
		 * text of whatever server used it before. The old code then
		 * called GetPing (time 0 = no answer yet) and freed the slot.
		 * Two engine side effects made that visible in the browser:
		 * CL_GetPing copies the slot into every server list entry of
		 * that address (here: the stale text and ping 0), and a freed
		 * slot drops the real answer when it arrives. The official
		 * server's browser row - first row, selected by default - was
		 * left with ping 0 for good: drawn as its bare address with
		 * "...", and gone from the list after the next rebuild.
		 * Now the slot is kept until GetPing reports a real time; the
		 * answer then fills the browser entry too (same CL_GetPing
		 * call). Only the timeout below frees an unanswered slot. */
		if (s->pingPending && s->pingSlot >= 0)
		{
			char info[MAX_INFO_STRING];
			char adr[64];
			int  t;

			trap_LAN_GetPingInfo(s->pingSlot, info, sizeof(info));
			if (info[0])
			{
				trap_LAN_GetPing(s->pingSlot, adr, sizeof(adr), &t);
				if (Q_stricmp(adr, s->resolved))
				{
					/* the browser's ping pass took the answer over (it
					 * reads and frees every answered slot, and that read
					 * filled the browser entry); the slot is not ours */
					s->pingSlot    = -1;
					s->pingPending = qfalse;
				}
				else if (t > 0)
				{
					/* CL_GetPing also reports a time for a getinfo that
					 * timed out (cl_maxPing passed without an answer).
					 * If the getstatus round trip already gave a much
					 * smaller value, that one is the truth: keep it. */
					if (s->statusPending || s->ping < 0 || t <= s->ping + 500)
					{
						s->ping          = t;
						s->pingFromQueue = qtrue;
						changed          = qtrue;
					}
					UI_VgHub_ReleasePing(s);
				}
				/* t == 0: stale text, no answer yet - keep waiting */
			}
		}

		if (s->statusPending)
		{
			if (trap_LAN_ServerStatus(s->resolved, vg_hubStatus, sizeof(vg_hubStatus)))
			{
				s->statusPending = qfalse;
				UI_VgHub_ReadStatus(s, vg_hubStatus);
				if (!s->pingFromQueue)
				{
					/* getinfo not answered (yet): the getstatus round
					 * trip (+ up to one frame) is the next best value */
					s->ping = trap_Milliseconds() - s->sendMsec;
				}
				s->state = VG_HUB_STATE_ONLINE;
				changed  = qtrue;
			}
			else if (now > s->deadline)
			{
				s->statusPending = qfalse;
				UI_VgHub_ReleasePing(s);
				s->state = s->soon ? VG_HUB_STATE_SOON : VG_HUB_STATE_OFFLINE;
				s->ping  = -1;
				changed  = qtrue;
			}
		}
		if (changed)
		{
			UI_VgHub_PublishCard(i);
			any = qtrue;
		}
	}
	if (any)
	{
		UI_VgHub_PublishStatus();
	}
}

/**
 * @brief Master server check: the same "globalservers" request the
 * server browser sends. The engine sets the global server count to -1
 * when it asks and to the number of servers (>= 0) when a master
 * answers; after VG_HUB_MASTER_WAIT_MS the count tells online/offline.
 * The answer also fills the browser's list.
 */
static void UI_VgHub_Master(void)
{
	int now = uiInfo.uiDC.realTime;

	if (vg_hub.masterAsked)
	{
		if (now - vg_hub.masterAsked >= VG_HUB_MASTER_WAIT_MS)
		{
			vg_hub.masterAsked = 0;
			vg_hub.masterState = trap_LAN_GetServerCount(AS_GLOBAL) >= 0 ? VG_HUB_MASTER_ONLINE : VG_HUB_MASTER_OFFLINE;
			UI_VgHub_PublishStatus();
		}
		return;
	}
	if (vg_hub.nextMaster && now < vg_hub.nextMaster)
	{
		return;
	}
	vg_hub.nextMaster = now + VG_HUB_MASTER_INTERVAL_MS;
	if (!UI_Cvar_VariableString("sv_master1")[0] && !UI_Cvar_VariableString("sv_master2")[0]
	    && !UI_Cvar_VariableString("sv_master3")[0] && !UI_Cvar_VariableString("sv_master4")[0]
	    && !UI_Cvar_VariableString("sv_master5")[0])
	{
		/* no master configured: nothing to ask, nothing is online */
		vg_hub.masterState = VG_HUB_MASTER_OFFLINE;
		UI_VgHub_PublishStatus();
		return;
	}
	/* "0" = every configured master (CL_GlobalServers_f) */
	trap_Cmd_ExecuteText(EXEC_APPEND, va("globalservers 0 %i empty full\n", (int)trap_Cvar_VariableValue("protocol")));
	vg_hub.masterAsked = now ? now : 1;
}

/* ------------------------------------------------------------------ */
/* text fitting                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Shrink every left-aligned text of the main menu that would not
 * fit its rect, and grow it back (up to the scale main.menu gives it)
 * once it fits again.
 *
 * Why: the hub is laid out for 4:3 up to 21:9 (__WINDOW_WIDTH), and the
 * same rect holds "PLAY" and "SPIELEN", "OPTIONS" and "EINSTELLUNGEN",
 * "Join our Discord" and "Komm in unseren Discord", or a server title
 * from the list file of any length. A fixed scale either looks tiny in
 * English at 16:9 or runs into the next column in German at 4:3. The
 * menu language has no auto-fit, so the ui does it here: it only changes
 * item->textscale, nothing else, and keeps the parsed scale as the
 * upper bound. Centred and right-aligned items are left alone (their
 * x position comes from a cached width, see Item_SetTextExtents), and
 * so are autowrapped texts (they wrap instead).
 */
void UI_VgHub_FitTexts(menuDef_t *menu)
{
	char value[MAX_CVAR_VALUE_STRING];
	int  i, j;

	for (i = 0; i < menu->itemCount; i++)
	{
		itemDef_t    *item = menu->items[i];
		const char   *text;
		fontHelper_t *font;
		float        avail, scale, base = 0;
		int          width;

		if ((item->type != ITEM_TYPE_TEXT && item->type != ITEM_TYPE_BUTTON)
		    || item->textalignment != ITEM_ALIGN_LEFT
		    || (item->window.flags & WINDOW_AUTOWRAPPED)
		    || item->font < 0 || item->font >= UI_FONT_COUNT)
		{
			continue;
		}
		if (item->cvar)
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

		/* the parsed scale: remembered the first time the item is seen */
		for (j = 0; j < vg_hub.numFit; j++)
		{
			if (vg_hub.fitItem[j] == item)
			{
				base = vg_hub.fitBase[j];
				break;
			}
		}
		if (j == vg_hub.numFit)
		{
			if (vg_hub.numFit >= VG_HUB_MAX_FIT)
			{
				continue;
			}
			vg_hub.fitItem[j] = item;
			vg_hub.fitBase[j] = base = item->textscale;
			vg_hub.numFit++;
		}

		/* room right of the text start, 3 units kept free so a text never
		 * touches the border of its button or box */
		avail = item->window.rect.w - item->textalignx - 3;
		if (avail <= 0)
		{
			continue;
		}
		font  = &uiInfo.uiDC.Assets.fonts[item->font];
		width = Text_Width_Ext(text, base, 0, font);
		scale = base;
		if (width > avail)
		{
			scale = base * avail / width;
			/* below ~60 % the text gets unreadable; better clip than shrink
			 * a very long title from the list file to dust */
			if (scale < base * .6f)
			{
				scale = base * .6f;
			}
		}
		item->textscale = scale;
	}

	/* The rail buttons are two groups (big, small) that must keep one
	 * look: a lone smaller "SERVER ERSTELLEN" under a big "SPIELEN", or
	 * big buttons with smaller text than the small ones, looks broken.
	 * So every rail button ("bttn_*") is shrunk by the same factor, the
	 * smallest one any of them needed; the big:small ratio of main.menu
	 * stays. */
	{
		float ratio = 1.f;

		for (i = 0; i < vg_hub.numFit; i++)
		{
			const char *name = vg_hub.fitItem[i]->window.name;

			if (name && !Q_strncmp(name, "bttn_", 5) && vg_hub.fitBase[i] > 0
			    && vg_hub.fitItem[i]->textscale / vg_hub.fitBase[i] < ratio)
			{
				ratio = vg_hub.fitItem[i]->textscale / vg_hub.fitBase[i];
			}
		}
		for (i = 0; i < vg_hub.numFit; i++)
		{
			const char *name = vg_hub.fitItem[i]->window.name;

			if (name && !Q_strncmp(name, "bttn_", 5))
			{
				vg_hub.fitItem[i]->textscale = vg_hub.fitBase[i] * ratio;
			}
		}
	}
}

/**
 * @brief Take the hover look off buttons the mouse has left.
 *
 * Why: a rail button / JOIN shows its hover look from mouseEnter AND
 * onFocus, and takes it off on mouseExit / leaveFocus. When the mouse
 * crosses several items in one frame, the menu code can give an item the
 * focus after its mouseExit already ran (Menu_HandleMouseMove: pass 0
 * leaves, pass 1 focuses), and the leaveFocus only comes when another
 * item takes the focus - so a button stayed red after the mouse moved
 * on (seen on the rig with fast moves). Only while the cursor moves (=
 * the mouse is in use; keyboard focus does not move the cursor), every
 * hub button the cursor is not over runs its own mouseExit script again.
 * The scripts only set colours and hide an item, so running them twice
 * changes nothing.
 */
void UI_VgHub_ClearStaleHover(menuDef_t *menu)
{
	float x = uiInfo.uiDC.cursorx, y = uiInfo.uiDC.cursory;
	int   i;

	if (x == vg_hub.lastCursorX && y == vg_hub.lastCursorY)
	{
		return;
	}
	vg_hub.lastCursorX = x;
	vg_hub.lastCursorY = y;
	for (i = 0; i < menu->itemCount; i++)
	{
		itemDef_t  *item = menu->items[i];
		const char *name = item->window.name;

		/* "hpb_": the page buttons of the hub pages (vg_hubpage.h
		 * VGHP_BTN / VGHP_BTN_RED) have the same hover scripts */
		if (!name || !item->mouseExit || item->type != ITEM_TYPE_BUTTON
		    || (Q_strncmp(name, "bttn_", 5) && Q_strncmp(name, "join", 4) && Q_strncmp(name, "hpb_", 4)))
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

void UI_VgHub_Init(void)
{
	Com_Memset(&vg_hub, 0, sizeof(vg_hub));
	/* map pictures: handles of the previous renderer are void now */
	UI_VgHub_MapShotReset();
}

/**
 * @brief First frame of a visible main menu in this ui instance: load
 * the files, register textures, publish the static texts.
 */
static void UI_VgHub_Load(void)
{
	int i;

	vg_hub.loaded = qtrue;
	UI_VgHub_LoadServers();
	UI_VgHub_LoadNews();
	vg_hub.shStripes = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_stripes");
	vg_hub.shFade    = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_fade");
	vg_hub.shDot     = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_dot");
	vg_hub.shAvatar  = trap_R_RegisterShaderNoMip("ui/assets/vanguardmod/hub_avatar");
	for (i = 0; i < VG_HUB_MAX_SERVERS; i++)
	{
		UI_VgHub_PublishCard(i);
	}
	UI_VgHub_PublishNews();
	UI_VgHub_PublishStatus();
}

void UI_VgHub_Frame(void)
{
	menuDef_t       *menu = Menus_FindByName("main");
	uiClientState_t cstate;
	qboolean        visible;

	trap_GetClientState(&cstate);
	visible = (menu && (menu->window.flags & WINDOW_VISIBLE) && cstate.connState <= CA_DISCONNECTED) ? qtrue : qfalse;
	if (!visible)
	{
		vg_hub.active = qfalse;
		return;
	}
	if (!vg_hub.loaded)
	{
		UI_VgHub_Load();
	}
	if (!vg_hub.active)
	{
		/* menu (re)opened: query at once unless the last refresh is
		 * younger than the rate limit (closing and reopening the menu
		 * must not spam the servers) */
		vg_hub.active = qtrue;
		if (!vg_hub.lastRefresh || uiInfo.uiDC.realTime - vg_hub.lastRefresh >= VG_HUB_MIN_REFRESH_MS)
		{
			vg_hub.nextRefresh = uiInfo.uiDC.realTime;
		}
	}
	if (uiInfo.uiDC.realTime >= vg_hub.nextRefresh)
	{
		UI_VgHub_StartRefresh();
	}
	UI_VgHub_Poll();
	UI_VgHub_Master();
	UI_VgHub_ClearStaleHover(menu);
	if (uiInfo.uiDC.realTime >= vg_hub.nextFit)
	{
		vg_hub.nextFit = uiInfo.uiDC.realTime + VG_HUB_FIT_INTERVAL_MS;
		UI_VgHub_FitTexts(menu);
	}
}

void UI_VgHub_Script(char **args)
{
	const char *action;

	if (!String_Parse(args, &action))
	{
		return;
	}
	if (!Q_stricmp(action, "join"))
	{
		int           card;
		vgHubServer_t *s;

		if (!Int_Parse(args, &card) || card < 0 || card >= vg_hub.numServers)
		{
			return;
		}
		s = &vg_hub.servers[card];
		/* the menu only shows an active JOIN for online cards; check
		 * again here, a stale click must not connect to nowhere */
		if (s->state != VG_HUB_STATE_ONLINE || !s->configured)
		{
			return;
		}
		/* same steps as the browser's "JoinServer" (ui_main.c); the
		 * configured name, not the resolved ip, so the connect screen
		 * shows the name and a changed DNS entry is followed */
		Menus_CloseAll();
		trap_Cvar_Set("ui_connecting", "1");
		trap_Cvar_Set("cg_thirdPerson", "0");
		trap_Cmd_ExecuteText(EXEC_APPEND, va("connect %s%s\n", UI_VgHub_Family(s), s->address));
	}
	else if (!Q_stricmp(action, "refresh"))
	{
		if (!vg_hub.lastRefresh || uiInfo.uiDC.realTime - vg_hub.lastRefresh >= VG_HUB_MIN_REFRESH_MS)
		{
			vg_hub.nextRefresh = uiInfo.uiDC.realTime;
		}
	}
}

/* ------------------------------------------------------------------ */
/* ownerdraws                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Draw a part of a texture: virtual 640x480 rect, texture coords.
 */
static void UI_VgHub_Pic(float x, float y, float w, float h, float s0, float t0, float s1, float t1, qhandle_t sh)
{
	UI_AdjustFrom640(&x, &y, &w, &h);
	trap_R_DrawStretchPic(x, y, w, h, s0, t0, s1, t1, sh);
}

/**
 * @brief Tile the 64x64 stripe texture over a rect by hand: 2D shaders
 * of RegisterShaderNoMip clamp, so texture coordinates above 1 would
 * smear the edge instead of repeating. Partial tiles at the right and
 * bottom edge use the matching part of the texture.
 */
static void UI_VgHub_Stripes(float x, float y, float w, float h)
{
	const float tile = 24.f;   /* virtual units per texture repeat */
	float       ty, tx;

	for (ty = 0; ty < h; ty += tile)
	{
		float th = (h - ty < tile) ? h - ty : tile;

		for (tx = 0; tx < w; tx += tile)
		{
			float tw = (w - tx < tile) ? w - tx : tile;

			UI_VgHub_Pic(x + tx, y + ty, tw, th, 0, 0, tw / tile, th / tile, vg_hub.shStripes);
		}
	}
}

/**
 * @brief 1 px (virtual) frame inside a rect.
 */
static void UI_VgHub_Outline(float x, float y, float w, float h, const vec4_t color)
{
	UI_FillRect(x, y, w, .5f, color);
	UI_FillRect(x, y + h - .5f, w, .5f, color);
	UI_FillRect(x, y, .5f, h, color);
	UI_FillRect(x + w - .5f, y, .5f, h, color);
}

/**
 * @brief Card picture: for an online server the map picture of
 * UI_VgHub_DrawMapShot (own levelshot cropped to the card, or the
 * labelled placeholder), else the stripe pattern; the shade for the
 * "map:" line, the state text, the tag badge and the "map:" line.
 */
static void UI_VgHub_DrawShot(int card, float x, float y, float w, float h)
{
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	static vec4_t text   = { .91f, .89f, .86f, 1.f };
	static vec4_t dim    = { .45f, .42f, .38f, 1.f };
	fontHelper_t  *mono  = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	fontHelper_t  *bold  = &uiInfo.uiDC.Assets.fonts[UI_FONT_ARIBLK_16];
	vgHubServer_t *s     = (card >= 0 && card < vg_hub.numServers) ? &vg_hub.servers[card] : NULL;
	int           state  = s ? s->state : VG_HUB_STATE_SOON;
	const char    *label = NULL;
	char          buf[64];

	if (s && state == VG_HUB_STATE_ONLINE)
	{
		/* online: the map's own levelshot, else the placeholder with
		 * "NO PREVIEW" (+ "downloads on join" when the client does not
		 * have the map) - the shared painter, same as the browser */
		UI_VgHub_DrawMapShot(x, y, w, h, s->map, VG_MAPSHOT_F_JOINHINT, vg_hub.shFade);
	}
	else
	{
		/* coming soon / offline / still asking: no map to show, the
		 * stripes stay the "no data" pattern of the cards */
		UI_VgHub_Stripes(x, y, w, h);
		UI_VgHub_Pic(x, y, w, h, 0, 0, 1, 1, vg_hub.shFade);
	}

	switch (state)
	{
	case VG_HUB_STATE_SOON:
		label = __("COMING SOON");
		break;
	case VG_HUB_STATE_OFFLINE:
		label = __("OFFLINE");
		break;
	case VG_HUB_STATE_QUERY:
		label = "...";
		break;
	default:
		break;
	}
	if (label)
	{
		float sc = .2f;
		float tw;

		Q_strncpyz(buf, label, sizeof(buf));
		tw = Text_Width_Ext(buf, sc, 0, mono);
		Text_Paint_Ext(x + (w - tw) * .5f, y + h * .5f + 3, sc, sc, dim, buf, 0, 0, 0, mono);
	}

	if (s && s->tag[0])
	{
		float sc = .19f;
		float tw = Text_Width_Ext(s->tag, sc, 0, bold);

		UI_FillRect(x + 7, y + 7, tw + 10, 14, s->color);
		Text_Paint_Ext(x + 12, y + 18, sc, sc, white, s->tag, 0, 0, 0, bold);
	}

	if (s && state == VG_HUB_STATE_ONLINE && s->map[0])
	{
		Com_sprintf(buf, sizeof(buf), __("map: %s"), s->map);
		Text_Paint_Ext(x + 8, y + h - 6, .19f, .19f, text, buf, 0, 0, ITEM_TEXTSTYLE_SHADOWED, mono);
	}
}

/**
 * @brief Fill bar: players / max in the card's colour on a dark track.
 */
static void UI_VgHub_DrawBar(int card, float x, float y, float w, float h)
{
	static vec4_t track = { .11f, .098f, .086f, 1.f };
	vgHubServer_t *s    = (card >= 0 && card < vg_hub.numServers) ? &vg_hub.servers[card] : NULL;

	UI_FillRect(x, y, w, h, track);
	if (s && s->state == VG_HUB_STATE_ONLINE && s->maxPlayers > 0 && s->players > 0)
	{
		float f = (float)s->players / (float)s->maxPlayers;

		UI_FillRect(x, y, w * (f > 1.f ? 1.f : f), h, s->color);
	}
}

/**
 * @brief "UPDATE AVAILABLE: v0.17.0 - you have v0.16.0", centred in the
 * item rect; nothing while no newer release is known.
 */
static void UI_VgHub_DrawBadge(float x, float y, float w, float h)
{
	static vec4_t back   = { .596f, .11f, .11f, .18f };
	static vec4_t border = { .596f, .11f, .11f, 1.f };
	static vec4_t soft   = { .95f, .545f, .51f, 1.f };
	static vec4_t white  = { 1.f, 1.f, 1.f, 1.f };
	fontHelper_t  *mono  = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	const float   sc     = .17f;
	char          head[64], tail[96];
	float         wHead, wVer, wTail, total, bx, tx, base;

	if (!vg_hub.update[0])
	{
		return;
	}
	Q_strncpyz(head, __("UPDATE AVAILABLE:"), sizeof(head));
	Q_strncpyz(tail, __("you have %s"), sizeof(tail));
	Q_strncpyz(tail, va("  ·  %s", va(tail, UI_VgHub_MyVersion())), sizeof(tail));
	wHead = Text_Width_Ext(head, sc, 0, mono);
	wVer  = Text_Width_Ext(vg_hub.update, sc, 0, mono);
	wTail = Text_Width_Ext(tail, sc, 0, mono);
	total = 8 + 9 + 6 + wHead + 5 + wVer + wTail + 8;   /* pad, dot, gap, texts, pad */
	if (total > w)
	{
		total = w;
	}
	bx = x + (w - total) * .5f;
	UI_FillRect(bx, y, total, h, back);
	UI_VgHub_Outline(bx, y, total, h, border);
	UI_VgHub_Pic(bx + 6, y + h * .5f - 4.5f, 9, 9, 0, 0, 1, 1, vg_hub.shDot);
	base = y + h * .5f + 3.f;
	tx   = bx + 8 + 9 + 6;
	Text_Paint_Ext(tx, base, sc, sc, soft, head, 0, 0, 0, mono);
	tx += wHead + 5;
	Text_Paint_Ext(tx, base, sc, sc, white, vg_hub.update, 0, 0, 0, mono);
	tx += wVer;
	Text_Paint_Ext(tx, base, sc, sc, soft, tail, 0, 0, 0, mono);
}

/**
 * @brief Player block of the top bar: "PLAYER" and the name (colour
 * codes kept) right-aligned, then the avatar box (h x h at the right end
 * of the rect) with the first letter or digit of the name without colour
 * codes ("^1V^7GTester" -> "V"). An ownerdraw because the name is
 * right-aligned and can change while the menu is open (/name), which a
 * menu text item would not re-measure.
 */
static void UI_VgHub_DrawAvatar(float x, float y, float w, float h)
{
	static vec4_t frame  = { .29f, .267f, .24f, 1.f };
	static vec4_t letter = { .54f, .52f, .48f, 1.f };
	static vec4_t dim    = { .36f, .33f, .30f, 1.f };
	static vec4_t text   = { .91f, .89f, .86f, 1.f };
	fontHelper_t  *bold  = &uiInfo.uiDC.Assets.fonts[UI_FONT_ARIBLK_27];
	fontHelper_t  *mono  = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	char          name[MAX_CVAR_VALUE_STRING];
	char          label[32];
	char          initial[2];
	float         bx = x + w - h, tw;
	int           i;

	initial[0] = initial[1] = '\0';
	UI_VgHub_Pic(bx, y, h, h, 0, 0, 1, 1, vg_hub.shAvatar);
	UI_VgHub_Outline(bx, y, h, h, frame);

	trap_Cvar_VariableStringBuffer("name", name, sizeof(name));
	Q_strncpyz(label, __("PLAYER"), sizeof(label));
	tw = Text_Width_Ext(label, .14f, 0, mono);
	Text_Paint_Ext(bx - 8 - tw, y + 8, .14f, .14f, dim, label, 0, 0, 0, mono);
	tw = Text_Width_Ext(name, .25f, 0, bold);
	Text_Paint_Ext(bx - 8 - tw, y + 25, .25f, .25f, text, name, 0, 0, 0, bold);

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
		float sc = .32f;
		float tw = Text_Width_Ext(initial, sc, 0, bold);
		float th = Text_Height_Ext(initial, sc, 0, bold);

		Text_Paint_Ext(bx + (h - tw) * .5f, y + (h + th) * .5f, sc, sc, letter, initial, 0, 0, 0, bold);
	}
}

qboolean UI_VgHub_OwnerDraw(int ownerDraw, int special, float x, float y, float w, float h)
{
	if (ownerDraw < UI_VG_HUB_SHOT || ownerDraw > UI_VG_HUB_AVATAR)
	{
		return qfalse;
	}
	if (!vg_hub.loaded)
	{
		/* painted before the first UI_VgHub_Frame of this ui instance:
		 * no textures yet, draw nothing for this one frame */
		return qtrue;
	}
	switch (ownerDraw)
	{
	case UI_VG_HUB_SHOT:
		UI_VgHub_DrawShot(special, x, y, w, h);
		break;
	case UI_VG_HUB_BAR:
		UI_VgHub_DrawBar(special, x, y, w, h);
		break;
	case UI_VG_HUB_BADGE:
		UI_VgHub_DrawBadge(x, y, w, h);
		break;
	default:
		UI_VgHub_DrawAvatar(x, y, w, h);
		break;
	}
	return qtrue;
}

/* ------------------------------------------------------------------ */
/* VANGUARD (in-game menu redesign, stage 1): accessors for            */
/* ui_vg_ingame.c. Kept at the end of the file on purpose (the hub     */
/* pages of stage 2 add their own lookup in the middle of the file).   */
/* ------------------------------------------------------------------ */

/**
 * @brief Load the official server list and the news once in this ui
 * instance, without the main menu being open.
 *
 * Why: the ESC menu shows the NEWS of the main menu and the tag badge
 * ("FUN") of an official server, but a player who joined with +connect
 * or from the server browser never had the main menu open in this ui
 * instance (the ui restarts on connect), so nothing was loaded yet.
 * Loading only reads two small files from the pk3 and registers four
 * textures; no network query starts (that needs the main menu, see
 * UI_VgHub_Frame). The news cvars ui_vghub_news* are written as a side
 * effect - the ESC menu shows exactly those.
 */
void UI_VgHub_EnsureLoaded(void)
{
	if (!vg_hub.loaded)
	{
		UI_VgHub_Load();
	}
}

/**
 * @brief Is this address one of the official servers of
 * ui/vg_official_servers.txt? Fills tag, colour and the translated
 * description of the matching card.
 *
 * The address is cl_currentServerAddress, i.e. what the player connected
 * to: the configured name for a hub JOIN ("fun.vanguardmod.com:27961"),
 * often a numeric address from the server browser. Both are compared
 * case-insensitively with the configured address and with the numeric
 * address a refresh of the main menu resolved (if any). No DNS lookup
 * here: this runs every few frames while a menu is open.
 *
 * @param[in] address   "host:port" the client is connected to
 * @param[out] tag      badge text ("FUN"), may be NULL
 * @param[out] color    badge colour, may be NULL
 * @param[out] desc     translated one-line description, may be NULL
 * @return qtrue if an official server matched
 */
qboolean UI_VgHub_FindOfficial(const char *address, char *tag, int tagSize, vec4_t color, char *desc, int descSize)
{
	int i;

	if (!address || !address[0])
	{
		return qfalse;
	}
	UI_VgHub_EnsureLoaded();
	for (i = 0; i < vg_hub.numServers; i++)
	{
		vgHubServer_t *s = &vg_hub.servers[i];

		if (!s->configured)
		{
			continue;
		}
		if (Q_stricmp(address, s->address) && (!s->resolved[0] || Q_stricmp(address, s->resolved)))
		{
			continue;
		}
		if (tag)
		{
			Q_strncpyz(tag, s->tag, tagSize);
		}
		if (color)
		{
			Vector4Copy(s->color, color);
		}
		if (desc)
		{
			Q_strncpyz(desc, s->desc[0] ? __(s->desc) : "", descSize);
		}
		return qtrue;
	}
	return qfalse;
}
