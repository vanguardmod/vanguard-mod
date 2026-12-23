/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * g_vg_admin_subnet.c - !subnetban, !subnets, !rmsubnetban: keep a whole
 * network out, for the player who comes back with a new GUID and a new
 * address of the same provider. The rules and the file format are in
 * g_vg_subnet_core.c, the player docs in docs/ADMIN.md "Subnet bans".
 *
 * It also hits neighbours, so: stored admins (level above 0) always get
 * in, the range is never wider than vg_Sub_Range allows, and nobody can
 * shut out his own network. Only ranges are stored, never the address of
 * a player.
 */

#include "g_vg_admin_local.h"
#include "g_vg_subnet_core.h"

#define VG_SUB_FILE     "vg_subnetbans.txt"
#define VG_SUB_PER_PAGE 10

static vg_sub_table_t s_sub;
static qboolean       s_subWritable;   /* qfalse: the file could not be read, do not overwrite it */

static const char *vg_sub_ip(int slot)
{
	return level.clients[slot].pers.client_ip;
}

/* At map start and by !readconfig. */
void vg_Subnet_Load(void)
{
	fileHandle_t f;
	int          len, done = 0, n = 0, lineNo = 0, i;
	char         chunk[1024], line[VG_SUB_LINE_MAX];

	memset(&s_sub, 0, sizeof(s_sub));
	s_subWritable = qtrue;
	len           = trap_FS_FOpenFile(VG_SUB_FILE, &f, FS_READ);
	if (len < 0 || !f)
	{
		return;   /* no file: no bans yet */
	}
	/* <=: the end of the file also ends a last line without line break. */
	while (done <= len)
	{
		int want = len - done > (int)sizeof(chunk) ? (int)sizeof(chunk) : len - done;

		if (want)
		{
			trap_FS_Read(chunk, want, f);
		}
		else
		{
			chunk[0] = '\n';
			want     = 1;
		}
		done += want;
		for (i = 0; i < want; i++)
		{
			if (chunk[i] == '\n')
			{
				line[n] = '\0';
				lineNo++;
				if (n && !vg_Sub_ParseLine(&s_sub, line))
				{
					/* Hand edited? Keep the file until it is repaired. */
					G_Printf("^3vg_admin: %s line %d is not a subnet ban, the file will not be changed until it is fixed\n", VG_SUB_FILE, lineNo);
					s_subWritable = qfalse;
				}
				n = 0;
			}
			else if (chunk[i] != '\r' && n < (int)sizeof(line) - 1)
			{
				line[n++] = chunk[i];
			}
		}
	}
	trap_FS_FCloseFile(f);
	if (s_sub.num)
	{
		G_Printf("vg_admin: %d subnet bans loaded\n", s_sub.num);
	}
}

static qboolean vg_sub_save(void)
{
	fileHandle_t f;
	int          i;
	qboolean     ok = qtrue;
	char         line[VG_SUB_LINE_MAX];

	if (!s_subWritable || trap_FS_FOpenFile(VG_SUB_FILE ".tmp", &f, FS_WRITE) < 0 || !f)
	{
		G_Printf("^3vg_admin: could not write %s\n", VG_SUB_FILE);
		return qfalse;
	}
	for (i = 0; i < s_sub.num && ok; i++)
	{
		int len;

		vg_Sub_Format(&s_sub.s[i], line);
		len = (int)strlen(line);
		ok  = trap_FS_Write(line, len, f) == len ? qtrue : qfalse;
	}
	trap_FS_FCloseFile(f);
	if (!ok)
	{
		G_Printf("^3vg_admin: could not write %s (disk full?)\n", VG_SUB_FILE);
		return qfalse;
	}
	/* Temp file and rename: a crash leaves the old list intact. */
	trap_FS_Rename(VG_SUB_FILE ".tmp", VG_SUB_FILE);
	return qtrue;
}

/* Called for everybody who connects, bots excepted. NULL = welcome. */
char *vg_Subnet_Refuse(int clientNum, int level)
{
	static char msg[MAX_STRING_CHARS];
	char        until[40];
	int         i;

	if (level > 0)
	{
		return NULL;
	}
	i = vg_Sub_Find(&s_sub, vg_sub_ip(clientNum), vg_Admin_Now());
	if (i < 0)
	{
		return NULL;
	}
	Q_strncpyz(until, "permanently", sizeof(until));
	if (s_sub.s[i].expires)
	{
		char t[32];

		/* A minute more, never less: FormatDate cuts the seconds off. */
		vg_Admin_FormatDate(vg_Admin_ExpiryFrom(s_sub.s[i].expires, 59), t, sizeof(t));
		Com_sprintf(until, sizeof(until), "until %s UTC", t);
	}
	Com_sprintf(msg, sizeof(msg), "Your network is banned from this server (subnet ban #%d) %s.%s%s", s_sub.s[i].num, until,
	            s_sub.s[i].reason[0] ? " Reason: " : "", s_sub.s[i].reason);
	G_LogPrintf("vg_admin: refused client %d (subnet ban #%d)\n", clientNum, s_sub.s[i].num);
	return msg;
}

void vg_admin_cmdSubnetban(vg_admin_ctx_t *ctx)
{
	int         t = -1, secs = 0, kind = -1, reasonArg = 2, num, i, now = vg_Admin_Now(), dropped = 0;
	vg_ipaddr_t net, own;
	char        reason[VG_ADMIN_REASON_MAX], range[VG_IP_STRLEN + 8], dur[32], nm[VG_ADMIN_NAME_MAX];

	if (ctx->args.argc < 2)
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !subnetban <player|address[/bits]> [duration] [reason]   duration: 30m 2h 7d 1w ... or perm");
		return;
	}
	if (ctx->args.argc > 2)
	{
		kind = vg_Admin_ParseDuration(ctx->args.argv[2], &secs);
		/* As !ban: "7 cheating" is a forgotten unit, not a reason. */
		if (kind < 0 && ctx->args.argv[2][0] >= '0' && ctx->args.argv[2][0] <= '9')
		{
			vg_Admin_Reply(ctx, "^3!subnetban:^7 a duration needs a unit: 30m, 2h, 7d, 1w (or perm)");
			return;
		}
		if (kind >= 0)
		{
			reasonArg = 3;
		}
	}
	kind = kind < 0 ? 1 : kind;
	if (kind == 1 && !vg_Admin_Has(ctx, VG_PERM_PERMBAN))
	{
		vg_Admin_Reply(ctx, "^3!subnetban:^7 you may only ban for a limited time: !subnetban <player> <duration> [reason]");
		vg_Admin_Log(ctx, "denied", -1, "permanent subnet ban without permban");
		return;
	}

	/* An address has a dot or a colon and starts like one; everything
	 * else is a player (slot, name or #id). */
	switch (vg_Sub_Range(ctx->args.argv[1], &net))
	{
	case VG_SUB_TOO_WIDE:
		vg_Admin_Reply(ctx, "^3!subnetban:^7 that range is too big (at most /%d, IPv6 /%d)", VG_SUB_WIDEST4, VG_SUB_WIDEST6);
		return;
	case VG_SUB_OK:
		break;
	default:
		if (strchr(ctx->args.argv[1], '/'))
		{
			vg_Admin_Reply(ctx, "^3!subnetban:^7 that is not an address range, for example 192.0.2.0/24");
			return;
		}
		if ((t = vg_Admin_Target(ctx, 1, qfalse)) < 0)
		{
			return;
		}
		if (vg_Sub_Range(vg_sub_ip(t), &net) != VG_SUB_OK)
		{
			vg_Admin_Reply(ctx, "^3!subnetban:^7 that player has no network address (a bot or a local player)");
			return;
		}
		if (vg_Admin_SlotLevel(t) > 0)
		{
			vg_Admin_Reply(ctx, "^3!subnetban:^7 players with an admin level always get in; use !ban");
			return;
		}
		break;
	}
	if (ctx->clientNum >= 0 && vg_IP_Parse(vg_sub_ip(ctx->clientNum), &own) && vg_Sub_Matches(&net, &own))
	{
		vg_Admin_Reply(ctx, "^3!subnetban:^7 you are in that network yourself");
		return;
	}

	Q_strncpyz(reason, vg_Admin_ArgsRest(&ctx->args, reasonArg), sizeof(reason));
	vg_Sub_Prune(&s_sub, now);
	num = vg_Sub_Add(&s_sub, &net, reason, ctx->name, now, kind == 1 ? 0 : vg_Admin_ExpiryFrom(now, secs));
	if (num < 0)
	{
		vg_Admin_Reply(ctx, "^3!subnetban:^7 the list is full (%d); remove old ones with !rmsubnetban", VG_SUB_MAX);
		return;
	}
	vg_IP_Format(&net, 1, range, sizeof(range));
	vg_Admin_FormatDuration(kind == 1 ? 0 : secs, dur, sizeof(dur));
	vg_Admin_Log(ctx, "ok", t, va("subnet #%d %s %s", num, range, dur));
	if (!vg_sub_save())
	{
		vg_Admin_Reply(ctx, "^3!subnetban:^7 the ban works until the end of the map, but the file could not be written (see the server console)");
	}
	/* Only the admin sees the range, the chat never does. */
	vg_Admin_Reply(ctx, "^3!subnetban:^7 network %s is banned (%s), number %d", range, kind == 1 ? vg_TrStr(VG_N_("permanent")) : dur, num);

	for (i = 0; i < level.maxclients; i++)
	{
		vg_ipaddr_t a;

		if (level.clients[i].pers.connected == CON_DISCONNECTED || (g_entities[i].r.svFlags & SVF_BOT)
		    || vg_Admin_SlotLevel(i) > 0 || !vg_IP_Parse(vg_sub_ip(i), &a) || !vg_Sub_Matches(&net, &a))
		{
			continue;
		}
		vg_Admin_SlotName(i, nm, sizeof(nm));
		vg_Admin_Announce("^3ban:^7 the network of %s^7 was banned by %s", nm, ctx->name);
		trap_DropClient(i, va("your network is banned from this server (subnet ban #%d)", num), 0);
		dropped++;
	}
	if (t < 0 && !dropped)
	{
		vg_Admin_Reply(ctx, "  nobody from that network is here now");
	}
}

void vg_admin_cmdSubnets(vg_admin_ctx_t *ctx)
{
	int page = 1, pages, i, now = vg_Admin_Now();

	if (ctx->args.argc > 1 && (vg_Admin_ParseInt(ctx->args.argv[1], &page) != 0 || page < 1))
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !subnets [page]");
		return;
	}
	vg_Sub_Prune(&s_sub, now);
	if (!s_sub.num)
	{
		vg_Admin_Reply(ctx, "^3!subnets:^7 no network is banned");
		return;
	}
	pages = (s_sub.num + VG_SUB_PER_PAGE - 1) / VG_SUB_PER_PAGE;
	page  = page > pages ? pages : page;
	vg_Admin_Reply(ctx, "^3!subnets:^7 banned networks, page %d/%d", page, pages);
	for (i = (page - 1) * VG_SUB_PER_PAGE; i < s_sub.num && i < page * VG_SUB_PER_PAGE; i++)
	{
		const vg_sub_t *s = &s_sub.s[i];
		char           range[VG_IP_STRLEN + 8], left[32];

		vg_IP_Format(&s->net, 1, range, sizeof(range));
		vg_Admin_FormatDuration(s->expires ? s->expires - now : 0, left, sizeof(left));
		vg_Admin_Reply(ctx, "  #%-3d %-18s %-10s by %s^7: %s", s->num, range, s->expires ? left : vg_TrStr(VG_N_("permanent")), s->by, s->reason);
	}
}

void vg_admin_cmdRmsubnetban(vg_admin_ctx_t *ctx)
{
	int  num, i;
	char range[VG_IP_STRLEN + 8];

	if (ctx->args.argc < 2 || vg_Admin_ParseInt(ctx->args.argv[1][0] == '#' ? ctx->args.argv[1] + 1 : ctx->args.argv[1], &num) != 0)
	{
		vg_Admin_Reply(ctx, "^3usage:^7 !rmsubnetban <number>   (numbers: !subnets)");
		return;
	}
	if ((i = vg_Sub_FindNum(&s_sub, num)) < 0)
	{
		vg_Admin_Reply(ctx, "^3!rmsubnetban:^7 there is no subnet ban #%d", num);
		return;
	}
	vg_IP_Format(&s_sub.s[i].net, 1, range, sizeof(range));
	vg_Sub_Remove(&s_sub, i);
	vg_Admin_Log(ctx, "ok", -1, va("subnet #%d %s removed", num, range));
	vg_Admin_Reply(ctx, "^3!rmsubnetban:^7 network %s is no longer banned", range);
	if (!vg_sub_save())
	{
		vg_Admin_Reply(ctx, "^3!rmsubnetban:^7 but the file could not be written (see the server console)");
	}
}
