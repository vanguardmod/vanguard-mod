/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * g_vg_subnet_core.h - subnet bans (!subnetban): a table of address ranges
 * and its text format. No game header, so tests/admin/test_vg_subnet.c
 * compiles it alone. File I/O and the commands: g_vg_admin_subnet.c.
 *
 * Why a file of its own and not a section of the admin database: an older
 * build that reads the database must not stumble over it.
 */

#ifndef VANGUARD_GAME_G_VG_SUBNET_CORE_H
#define VANGUARD_GAME_G_VG_SUBNET_CORE_H

#include "g_vg_admin_core.h"
#include "g_vg_ipaddr.h"

#define VG_SUB_MAX       256
#define VG_SUB_LINE_MAX  320

/* What "ban this player's network" means, and the widest range an admin
 * can type. /24 is one block of a provider. An IPv6 customer usually has
 * a /56 and may pick any address in it, so a /64 would be left at once.
 * The limits stop a typo from shutting out a whole country. */
#define VG_SUB_PREFIX4   24
#define VG_SUB_PREFIX6   56
#define VG_SUB_WIDEST4   16
#define VG_SUB_WIDEST6   32

typedef struct
{
	int num;
	vg_ipaddr_t net;                 /* family, network address, prefix   */
	int created;
	int expires;                     /* Unix time, 0 = permanent          */
	char by[VG_ADMIN_NAME_MAX];
	char reason[VG_ADMIN_REASON_MAX];
} vg_sub_t;

typedef struct
{
	vg_sub_t s[VG_SUB_MAX];
	int num;
	int nextNum;
} vg_sub_table_t;

/* Results of vg_Sub_Range. */
#define VG_SUB_OK        0
#define VG_SUB_BAD       1   /* not an address or range                   */
#define VG_SUB_TOO_WIDE  2

/**
 * @brief "a.b.c.d", "a.b.c.d/16-32", IPv6 the same with /32-128, or a
 *        client address with a port. Without "/n" the default prefix.
 *        out gets the network address, the host bits cleared.
 */
int vg_Sub_Range(const char *text, vg_ipaddr_t *out);

/** @brief 1 if addr (a client address) lies in net. */
int vg_Sub_Matches(const vg_ipaddr_t *net, const vg_ipaddr_t *addr);

/** @brief First ban in force that covers this client address, or -1. */
int vg_Sub_Find(const vg_sub_table_t *t, const char *ip, int now);

/** @brief Index of ban number num, or -1. */
int vg_Sub_FindNum(const vg_sub_table_t *t, int num);

/** @brief Add a ban, or renew the one with the same range.
 *  @return its number, -1 = table full */
int vg_Sub_Add(vg_sub_table_t *t, const vg_ipaddr_t *net, const char *reason, const char *by, int now, int expires);

void vg_Sub_Remove(vg_sub_table_t *t, int i);

/** @brief Drop expired bans. @return how many */
int vg_Sub_Prune(vg_sub_table_t *t, int now);

/** @brief Read one line of the file into t. @return 1 if taken */
int vg_Sub_ParseLine(vg_sub_table_t *t, const char *line);

/** @brief The line of one ban, with the line break. */
void vg_Sub_Format(const vg_sub_t *s, char out[VG_SUB_LINE_MAX]);

#endif /* VANGUARD_GAME_G_VG_SUBNET_CORE_H */
