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
 * g_vg_download.c - fast downloads straight from the game server.
 *
 * Every client since ET 2.60b can load a missing pk3 over HTTP when the
 * server names an address (sv_wwwDownload, sv_wwwBaseURL). Normally that is
 * a web space the admin has to keep up to date. With vg_download the game
 * server answers these requests itself, on the TCP port with the same number
 * as its game port. The work is done in a thread (g_vg_download_net.c); this
 * file decides whether to offer it, what is offered and under which address.
 *
 * The two engine settings are only borrowed: what the admin had in there is
 * put back when the service stops, at every map change and at the end.
 *
 * What can go wrong is a port that is closed for a player: his game waits
 * (some 20 seconds on Windows, two minutes on Linux) or is turned away, and
 * loads that file the normal way. With a second missing file it is worse:
 * the engine then starts over with the first one, for ever. The server cannot
 * find out by itself whether its port is open, a call to its own address
 * proves nothing. So it watches: somebody who has been connecting for a while
 * and never showed up at the service probably cannot. As long as he is there
 * nobody is sent to the service, which gets him in. And if nobody at all has
 * ever come in from outside, it stays that way for some minutes before the
 * next try.
 */

#include "g_local.h"
#include "g_vanguard.h"
#include "g_vg_download.h"
#include "g_vg_download_net.h"

enum
{
	VG_DLV_MODE = 0,
	VG_DLV_ADDRESS,
	VG_DLV_PORT,
	VG_DLV_RATE,
	VG_DLV_RATE_CLIENT,
	VG_DLV_MAX,
	VG_DLV_MAX_IP,
	VG_DLV_COUNT
};

static const struct
{
	const char *cvar;
	const char *def;
} s_dlDef[VG_DLV_COUNT] =
{
	{ "vg_download",             "0"     },
	{ "vg_download_address",     ""      },
	{ "vg_download_port",        "0"     },
	{ "vg_download_rate",        "10000" },   /* 80 of 100 Mbit/s: the rest is for the game */
	{ "vg_download_rate_client", "0"     },
	{ "vg_download_max",         "64"    },
	{ "vg_download_max_ip",      "8"     }
};

#define VG_DL_SAVED     "vg_download_saved"   /* what the admin had, in case we crash */
#define VG_DL_WAITNEW   25000                 /* ms a player may take to show up while
                                               * nobody has come in yet ...           */
#define VG_DL_WAIT      40000                 /* ... and when others have              */
#define VG_DL_HOLD      300000                /* longest that one player holds it up   */
#define VG_DL_PAUSE     600000                /* until the next try, then twice that   */

static struct
{
	char text[VG_DLV_COUNT][128];
	int value[VG_DLV_COUNT];
	int nextCheck;

	char url[256];                   /* ours, "" = no usable address        */
	vg_dlIp_t kind;                  /* of the address in it                */
	char why[200];                   /* why it is not offered, for vg_downloads */

	int taken;                       /* the engine settings are ours now    */
	int savedOn;
	char savedUrl[256];
	char names[8192];                /* the engine's list, as handed over   */
	char last[8192];                 /* the one of the map before           */

	int seen, suspended;
	int since[MAX_CLIENTS];          /* when he began to connect, 0 = is not */
	int held;                        /* not offered while a player waits    */
	int again, pauses;               /* when to try again, tries so far     */
	int timeout, timeoutBase;        /* sv_dl_timeout while a long one runs */
	int retry;
	vg_dlStats_t st;
} s_dl;

static void vg_DL_Read(void)
{
	int i;

	for (i = 0; i < VG_DLV_COUNT; i++)
	{
		trap_Cvar_VariableStringBuffer(s_dlDef[i].cvar, s_dl.text[i], sizeof(s_dl.text[i]));
		s_dl.value[i] = Q_atoi(s_dl.text[i]);
	}
}

static void vg_DL_GetLimits(vg_dlLimits_t *l)
{
	/* Below these a download would look like a dead one (see VG_DL_SLOWBYTES). */
	l->rate       = s_dl.value[VG_DLV_RATE] > 0 ? Com_Clamp(64, 1000000, s_dl.value[VG_DLV_RATE]) : 0;
	l->rateClient = s_dl.value[VG_DLV_RATE_CLIENT] > 0 ? Com_Clamp(16, 1000000, s_dl.value[VG_DLV_RATE_CLIENT]) : 0;
	l->max        = Com_Clamp(1, VG_DL_ACTIVE, s_dl.value[VG_DLV_MAX]);
	l->maxIp      = Com_Clamp(1, VG_DL_ACTIVE, s_dl.value[VG_DLV_MAX_IP]);
}

/* ------------------------------------------------------------------ */
/* The two engine settings                                             */
/* ------------------------------------------------------------------ */

/** What the admin has set for his own web space, also while ours is in there. */
static void vg_DL_Admins(int *on, char *url, int size)
{
	if (s_dl.taken)
	{
		*on = s_dl.savedOn;
		Q_strncpyz(url, s_dl.savedUrl, size);
		return;
	}
	*on = trap_Cvar_VariableIntegerValue("sv_wwwDownload");
	trap_Cvar_VariableStringBuffer("sv_wwwBaseURL", url, size);
	if (vg_DL_OwnUrl(url))
	{
		/* Ours, from a server that ended without saying goodbye. */
		char old[300];

		trap_Cvar_VariableStringBuffer(VG_DL_SAVED, old, sizeof(old));
		*on = Q_atoi(old);
		Q_strncpyz(url, strchr(old, ' ') ? strchr(old, ' ') + 1 : "", size);
	}
}

static void vg_DL_Take(void)
{
	if (!s_dl.taken)
	{
		vg_DL_Admins(&s_dl.savedOn, s_dl.savedUrl, sizeof(s_dl.savedUrl));
		trap_Cvar_Set(VG_DL_SAVED, va("%d %s", s_dl.savedOn, s_dl.savedUrl));
		s_dl.taken = 1;
	}
	trap_Cvar_Set("sv_wwwBaseURL", s_dl.url);
	trap_Cvar_Set("sv_wwwDownload", "1");
}

static void vg_DL_GiveBack(void)
{
	int  on;
	char url[256];

	trap_Cvar_VariableStringBuffer("sv_wwwBaseURL", url, sizeof(url));
	if (vg_DL_OwnUrl(url))                    /* else the admin has changed it meanwhile */
	{
		vg_DL_Admins(&on, url, sizeof(url));
		trap_Cvar_Set("sv_wwwBaseURL", url);
		trap_Cvar_Set("sv_wwwDownload", va("%d", on));
		trap_Cvar_Set(VG_DL_SAVED, "");
	}
	s_dl.taken = 0;
}

/**
 * The engine drops a player whose download takes longer than sv_dl_timeout
 * (300 seconds), however well it runs. With a full server on one line that is
 * possible. So the limit grows with the oldest download that is really moving;
 * the thread itself ends the ones that do not.
 */
static void vg_DL_Timeout(void)
{
	int          i, need = 0, now;
	char         buf[32];

	trap_Cvar_VariableStringBuffer("sv_dl_timeout", buf, sizeof(buf));
	if (!buf[0])
	{
		return;                              /* an engine without it */
	}
	now = Q_atoi(buf);
	for (i = 0; i < s_dl.st.running; i++)
	{
		need = MAX(need, (int)(s_dl.st.run[i].age / 1000));
	}
	if (!s_dl.timeout)
	{
		if (need < now - 60)
		{
			return;
		}
		s_dl.timeoutBase = now;
	}
	need = s_dl.st.running && need > s_dl.timeoutBase - 90 ? need + 120 : s_dl.timeoutBase;
	if (need == s_dl.timeoutBase)
	{
		trap_Cvar_Set("sv_dl_timeout", va("%d", s_dl.timeoutBase));
		s_dl.timeout = 0;
	}
	else if (need > s_dl.timeout || need < s_dl.timeout - 60)
	{
		s_dl.timeout = need + 60;
		trap_Cvar_Set("sv_dl_timeout", va("%d", s_dl.timeout));
	}
}

/* ------------------------------------------------------------------ */
/* Address                                                             */
/* ------------------------------------------------------------------ */

static int vg_DL_Port(void)
{
	int port = s_dl.value[VG_DLV_PORT];

	if (port <= 0 || port > 65535)
	{
		port = trap_Cvar_VariableIntegerValue("net_port");
	}
	return port > 0 && port < 65536 ? port : 27960;
}

/** Only that address when the game itself is bound to one. */
static unsigned int vg_DL_BindIp(void)
{
	char         buf[64];
	unsigned int ip;

	trap_Cvar_VariableStringBuffer("net_ip", buf, sizeof(buf));
	return vg_DL_IpKind(buf, &ip) == VG_DL_IP_NONE ? 0 : ip;
}

static const char *vg_DL_IpText(unsigned int ip)
{
	return va("%u.%u.%u.%u", ip >> 24 & 255u, ip >> 16 & 255u, ip >> 8 & 255u, ip & 255u);
}

/**
 * Under which address do the players reach us? The setting, the address the
 * server is bound to, the one a hosting panel announces (SERVER_IP), the one
 * this machine uses for the internet. Nobody outside is asked. An address
 * from behind a router is of no use to players on the internet.
 */
static void vg_DL_FindUrl(void)
{
	char         host[128], buf[128];
	const char   *env = getenv("SERVER_IP");
	unsigned int ip = 0, other;
	int          port;
	vg_dlIp_t    kind;

	s_dl.url[0] = '\0';
	s_dl.kind   = VG_DL_IP_NONE;
	if (s_dl.text[VG_DLV_ADDRESS][0])
	{
		if (!vg_DL_Address(s_dl.text[VG_DLV_ADDRESS], host, sizeof(host), &port))
		{
			Q_strncpyz(s_dl.why, "vg_download_address is not an address (\"1.2.3.4\", \"name\" or \"name:port\")", sizeof(s_dl.why));
			return;
		}
		kind      = vg_DL_IpKind(host, &ip);
		s_dl.kind = kind == VG_DL_IP_NONE ? VG_DL_IP_PUBLIC : kind;   /* a name */
		Com_sprintf(s_dl.url, sizeof(s_dl.url), "http://%s:%d%s", host, port ? port : vg_DL_Port(), VG_DL_MARK);
		return;
	}

	trap_Cvar_VariableStringBuffer("net_ip", buf, sizeof(buf));
	kind = vg_DL_IpKind(buf, &ip);
	if (kind != VG_DL_IP_PUBLIC && kind != VG_DL_IP_LOOP && env && vg_DL_IpKind(env, &other) == VG_DL_IP_PUBLIC)
	{
		kind = VG_DL_IP_PUBLIC;
		ip   = other;
	}
	if (kind == VG_DL_IP_NONE)
	{
		ip   = vg_DLN_OwnIp();
		kind = vg_DL_IpKind(vg_DL_IpText(ip), &ip);
	}
	if (kind == VG_DL_IP_NONE)
	{
		Q_strncpyz(s_dl.why, "this server's address is unknown, set vg_download_address", sizeof(s_dl.why));
		return;
	}
	if (kind == VG_DL_IP_PRIVATE && trap_Cvar_VariableIntegerValue("dedicated") == 2)
	{
		Com_sprintf(s_dl.why, sizeof(s_dl.why), "%s is behind a router: set vg_download_address to the address players connect to, and forward TCP port %d", vg_DL_IpText(ip), vg_DL_Port());
		return;
	}
	s_dl.kind = kind;
	Com_sprintf(s_dl.url, sizeof(s_dl.url), "http://%s:%d%s", vg_DL_IpText(ip), vg_DL_Port(), VG_DL_MARK);
}

/* ------------------------------------------------------------------ */
/* Files                                                               */
/* ------------------------------------------------------------------ */

/**
 * The engine tells the clients which pk3s they need in
 * sv_referencedPakNames ("vanguard/x etmain/map"). Exactly these are
 * offered, without the game's own paks. The engine fills the cvar after the
 * map has loaded, so it is looked at every frame.
 *
 * The files of the map before stay in: whoever is loading while the map
 * changes works off his old list first, and a "not found" would send him to
 * the slow way.
 */
static void vg_DL_Files(void)
{
	static char         names[sizeof(s_dl.names) + sizeof(s_dl.last)], store[VG_DL_FILES][VG_DL_NAME];
	static char         path[VG_DL_FILES][2][MAX_OSPATH + VG_DL_NAME];
	static vg_dlOffer_t offer[VG_DL_FILES];
	char                home[MAX_OSPATH], base[MAX_OSPATH], bad[VG_DL_NAME];
	char                *p, *token;
	int                 n = 0, got, i;

	trap_Cvar_VariableStringBuffer("sv_referencedPakNames", names, sizeof(s_dl.names));
	if (!strcmp(names, s_dl.names))
	{
		return;
	}
	Q_strncpyz(s_dl.names, names, sizeof(s_dl.names));
	Q_strcat(names, sizeof(names), " ");
	Q_strcat(names, sizeof(names), s_dl.last);
	trap_Cvar_VariableStringBuffer("fs_homepath", home, sizeof(home));
	trap_Cvar_VariableStringBuffer("fs_basepath", base, sizeof(base));
	p = names;
	while (n < VG_DL_FILES)
	{
		token = COM_ParseExt(&p, qtrue);
		if (!token[0])
		{
			break;
		}
		if (strlen(token) > VG_DL_NAME - 8)
		{
			continue;
		}
		Com_sprintf(store[n], sizeof(store[n]), "%s.pk3", token);
		if (vg_DL_IdPak(store[n]) || !vg_DL_NameOk(store[n]))
		{
			continue;
		}
		for (i = 0; i < n && strcmp(store[i], store[n]); i++)
		{
		}
		if (i < n)
		{
			continue;                        /* needed by both maps */
		}
		/* the engine looks in the same two places in the same order */
		Com_sprintf(path[n][0], sizeof(path[n][0]), "%s/%s", home, store[n]);
		Com_sprintf(path[n][1], sizeof(path[n][1]), "%s/%s", base, store[n]);
		offer[n].name    = store[n];
		offer[n].path[0] = home[0] ? path[n][0] : NULL;
		offer[n].path[1] = base[0] ? path[n][1] : NULL;
		n++;
	}
	got = vg_DLN_Offer(offer, n, bad, sizeof(bad));
	if (got < n)
	{
		G_Printf("^3vg_download: %s cannot be offered (not found or not a pk3); players get it the normal way\n", bad);
	}
}

/* ------------------------------------------------------------------ */
/* Does anybody get through?                                           */
/* ------------------------------------------------------------------ */

static qboolean vg_DL_CameIn(unsigned int ip)
{
	int i, n = MIN(s_dl.st.peers, VG_DL_PEERS);

	for (i = 0; i < n; i++)
	{
		if (s_dl.st.peer[i] == ip)
		{
			return qtrue;
		}
	}
	for (i = 0; i < s_dl.st.running; i++)    /* the list of visitors is short */
	{
		if (s_dl.st.run[i].ip == ip)
		{
			return qtrue;
		}
	}
	return qfalse;
}

static void vg_DL_Suspend(int now, const char *why)
{
	s_dl.suspended = 1;
	s_dl.again     = now + (VG_DL_PAUSE << MIN(s_dl.pauses, 4));
	s_dl.pauses++;
	Q_strncpyz(s_dl.why, why, sizeof(s_dl.why));
	G_LogPrintf("vg_download: switched off for now, %s\n", why);
}

static void vg_DL_Watch(int now)
{
	char         info[MAX_INFO_STRING];
	unsigned int ip;
	vg_dlIp_t    kind;
	int          i, waited;

	for (i = 0; i < MIN(s_dl.st.peers, VG_DL_PEERS) && !s_dl.seen; i++)
	{
		kind = vg_DL_IpKind(vg_DL_IpText(s_dl.st.peer[i]), &ip);
		if (kind == VG_DL_IP_PUBLIC || s_dl.kind == VG_DL_IP_LOOP || (s_dl.kind == VG_DL_IP_PRIVATE && kind == VG_DL_IP_PRIVATE))
		{
			s_dl.seen = 1;
		}
	}
	s_dl.held = 0;
	for (i = 0; i < level.maxclients; i++)
	{
		gclient_t *cl = &level.clients[i];

		if (cl->pers.connected != CON_CONNECTING || (g_entities[i].r.svFlags & SVF_BOT)
		    || (kind = vg_DL_IpKind(cl->pers.client_ip, &ip)) == VG_DL_IP_NONE || kind == VG_DL_IP_LOOP)
		{
			s_dl.since[i] = 0;
			continue;
		}
		if (!s_dl.since[i])
		{
			s_dl.since[i] = now | 1;
		}
		if (vg_DL_CameIn(ip))
		{
			s_dl.seen = 1;                   /* also behind a proxy that hides the real addresses */
			continue;
		}
		waited = now - s_dl.since[i];
		if (s_dl.kind == VG_DL_IP_PRIVATE && kind == VG_DL_IP_PUBLIC && !s_dl.suspended && s_dl.url[0])
		{
			vg_DL_Suspend(now, "a player from the internet cannot use an address from behind a router; set vg_download_address");
			continue;
		}
		if (waited < (s_dl.seen ? VG_DL_WAIT : VG_DL_WAITNEW) || waited > VG_DL_HOLD)
		{
			continue;
		}
		trap_GetUserinfo(i, info, sizeof(info));
		if (!Q_atoi(Info_ValueForKey(info, "cl_wwwDownload")))
		{
			continue;                        /* wants the normal download anyway */
		}
		s_dl.held = 1;
		if (!s_dl.seen && !s_dl.suspended && s_dl.url[0])
		{
			vg_DL_Suspend(now, va("no player gets through to TCP port %d. Open it at the host or router, then call %s in a browser", vg_DL_Port(), s_dl.url));
		}
	}
	if (s_dl.suspended && s_dl.seen)
	{
		s_dl.suspended = 0;
		G_LogPrintf("vg_download: somebody got through, downloads are offered again\n");
	}
	else if (s_dl.suspended && now - s_dl.again > 0 && !s_dl.held)
	{
		s_dl.suspended = 0;                  /* perhaps he was only slow, or it is open now */
	}
}

/* ------------------------------------------------------------------ */
/* Together                                                            */
/* ------------------------------------------------------------------ */

/** @return 1 when the settings ask for our own service. */
static int vg_DL_Wanted(void)
{
	int  on;
	char url[256];

	if (s_dl.value[VG_DLV_MODE] <= 0)
	{
		Q_strncpyz(s_dl.why, "vg_download is 0", sizeof(s_dl.why));
		return 0;
	}
	if (!trap_Cvar_VariableIntegerValue("sv_allowDownload"))
	{
		Q_strncpyz(s_dl.why, "sv_allowDownload is 0", sizeof(s_dl.why));
		return 0;
	}
	vg_DL_Admins(&on, url, sizeof(url));
	if (s_dl.value[VG_DLV_MODE] == 1 && on && url[0])
	{
		Com_sprintf(s_dl.why, sizeof(s_dl.why), "your FastDL %.120s is used (vg_download 2 would replace it)", url);
		return 0;
	}
	return 1;
}

static void vg_DL_StopService(void)
{
	vg_DL_GiveBack();
	if (vg_DLN_Running())
	{
		vg_DLN_Stop(0, 0, 0);
		G_Printf("vg_download: stopped, %s\n", s_dl.why);
	}
	s_dl.names[0] = '\0';
	Com_Memset(&s_dl.st, 0, sizeof(s_dl.st));
}

/** Settings changed or first time: start, stop or change the service. */
static void vg_DL_Apply(int now, qboolean first)
{
	vg_dlLimits_t lim;
	char          err[200];
	int           wanted = vg_DL_Wanted(), again;

	if (!wanted)
	{
		vg_DL_StopService();
		if (first)
		{
			vg_DLN_Left(&s_dl.seen, &s_dl.suspended, 1);   /* from the last map: hang up */
			s_dl.seen = s_dl.suspended = 0;
		}
		return;
	}
	vg_DL_GetLimits(&lim);
	if (!vg_DLN_Running())
	{
		if (!first && now < s_dl.retry)
		{
			return;
		}
		s_dl.retry = now + 60000;
		again      = vg_DLN_Left(&s_dl.seen, &s_dl.suspended, 0);
		if (s_dl.suspended)
		{
			s_dl.again = now + VG_DL_PAUSE;
			Q_strncpyz(s_dl.why, "no player got through last time", sizeof(s_dl.why));
		}
		if (!vg_DLN_Start(vg_DL_BindIp(), vg_DL_Port(), &lim, err, sizeof(err)))
		{
			Com_sprintf(s_dl.why, sizeof(s_dl.why), "%s", err);
			vg_DL_GiveBack();
			G_LogPrintf("vg_download: not possible, %s\n", err);
			return;
		}
		s_dl.names[0] = '\0';
		vg_DL_FindUrl();
		if (!s_dl.url[0])
		{
			G_LogPrintf("vg_download: not offered, %s\n", s_dl.why);
		}
		else if (!again)                     /* once is enough, not at every map */
		{
			G_LogPrintf("vg_download: players load missing files from %s\n", s_dl.url);
		}
	}
	else
	{
		vg_DLN_Limits(&lim);
	}
}

void vg_Download_Init(void)
{
	int i;

	Com_Memset(&s_dl, 0, sizeof(s_dl));
	for (i = 0; i < VG_DLV_COUNT; i++)
	{
		trap_Cvar_Register(NULL, s_dlDef[i].cvar, s_dlDef[i].def, CVAR_ARCHIVE);
	}
	trap_Cvar_Register(NULL, VG_DL_SAVED, "", CVAR_ARCHIVE);
	vg_DL_Read();
	vg_DLN_ReadNote(s_dl.last, sizeof(s_dl.last));
	vg_DLN_Note(NULL);
	vg_DL_Apply(trap_Milliseconds(), qtrue);
	if (vg_DLN_Running())
	{
		vg_DL_Files();                       /* still the last map's; they are what is asked for now */
	}
}

void vg_Download_Frame(void)
{
	char line[256];
	int  now = trap_Milliseconds();

	if (vg_DLN_Running())
	{
		while (vg_DLN_Log(line, sizeof(line)))
		{
			G_Printf("vg_download: %s\n", line);
		}
		vg_DL_Files();
	}
	if (now < s_dl.nextCheck && s_dl.nextCheck - now <= 500)
	{
		return;
	}
	s_dl.nextCheck = now + 500;

	{
		char old[VG_DLV_COUNT][128], url[256];
		int  i, on;

		Com_Memcpy(old, s_dl.text, sizeof(old));
		vg_DL_Read();
		if (s_dl.taken)
		{
			/* Did somebody set a web space of his own meanwhile? */
			trap_Cvar_VariableStringBuffer("sv_wwwBaseURL", url, sizeof(url));
			on = trap_Cvar_VariableIntegerValue("sv_wwwDownload");
			if (!vg_DL_OwnUrl(url))
			{
				Q_strncpyz(s_dl.savedUrl, url, sizeof(s_dl.savedUrl));
				s_dl.savedOn = on;
				trap_Cvar_Set(VG_DL_SAVED, va("%d %s", on, url));
			}
		}
		for (i = VG_DLV_ADDRESS; i <= VG_DLV_PORT; i++)
		{
			if (strcmp(old[i], s_dl.text[i]))
			{
				/* another address: start afresh, also with what we know */
				Q_strncpyz(s_dl.why, "new address", sizeof(s_dl.why));
				vg_DL_StopService();
				s_dl.seen  = s_dl.suspended = s_dl.pauses = 0;
				s_dl.retry = 0;
				break;
			}
		}
		if (strcmp(old[VG_DLV_MODE], s_dl.text[VG_DLV_MODE]))
		{
			s_dl.retry = 0;
		}
	}
	vg_DL_Apply(now, qfalse);
	if (!vg_DLN_Running())
	{
		return;
	}
	vg_DLN_Stats(&s_dl.st);
	vg_DL_Watch(now);
	vg_DL_Timeout();
	/* Offer it only once there is something behind it. */
	if (s_dl.url[0] && !s_dl.suspended && !s_dl.held && s_dl.names[0])
	{
		vg_DL_Take();
	}
	else if (s_dl.taken)
	{
		vg_DL_GiveBack();
	}
}

void vg_Download_Shutdown(int restart)
{
	vg_DL_GiveBack();
	if (vg_DLN_Running())
	{
		/* a restart (end of the warmup) is still the same map */
		vg_DLN_Note(restart ? s_dl.last : s_dl.names);
	}
	if (s_dl.timeout)
	{
		trap_Cvar_Set("sv_dl_timeout", va("%d", s_dl.timeoutBase));
	}
	/* Whether this is a map change or the end cannot be told from here; at
	 * the end the sockets go with the process. */
	vg_DLN_Stop(1, s_dl.seen, s_dl.suspended);
}

void vg_Download_StatusCmd(void)
{
	int          i;
	vg_dlStats_t *st = &s_dl.st;

	if (!vg_DLN_Running())
	{
		G_Printf("vg_downloads: off, %s\n", s_dl.why);
		return;
	}
	vg_DLN_Stats(st);
	if (s_dl.url[0] && !s_dl.suspended)
	{
		G_Printf("vg_downloads: on, %s\n", s_dl.url);
		G_Printf("  %s\n", s_dl.held ? "one player seems not to get through, all get the normal download until he is in" : s_dl.seen ? "players get through" : "nobody came in from outside yet; to test it, call that address in a browser");
	}
	else
	{
		G_Printf("vg_downloads: not offered, %s\n", s_dl.why);
	}
	G_Printf("  %d files; since the map started %u done, %u stopped, %u refused, %.1f MB\n", st->files, st->done, st->broken, st->refused, st->bytes / 1048576.0);
	for (i = 0; i < st->running; i++)
	{
		vg_dlRunning_t *r  = &st->run[i];
		double         sec = r->age / 1000.0 + 0.001;

		if (r->waits)
		{
			G_Printf("  %-15s %s waits since %.0f s\n", vg_DL_IpText(r->ip), r->name, sec);
			continue;
		}
		G_Printf("  %-15s %s %d%% of %.1f MB, %.0f KB/s\n", vg_DL_IpText(r->ip), r->name, (int)(100.0 * (r->pos - r->first) / MAX(1, r->end - r->first)),
		         (r->end - r->first) / 1048576.0, (r->pos - r->first) / 1024.0 / sec);
	}
}
