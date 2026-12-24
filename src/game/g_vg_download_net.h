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
 * g_vg_download_net.h - the thread of the built-in download service: it
 * answers HTTP requests for the pk3s it was told about and for nothing
 * else. Knows nothing of the game; the game talks to it only through these
 * functions, from the main thread. The rest is in g_vg_download.c.
 */
#ifndef INCLUDE_G_VG_DOWNLOAD_NET_H
#define INCLUDE_G_VG_DOWNLOAD_NET_H

#include "g_vg_download_core.h"

#define VG_DL_FILES  256     /* offered at the same time          */
#define VG_DL_ACTIVE 128     /* the most vg_download_max can be   */

typedef struct
{
	int rate;                /* KB/s for all together, 0 = no limit */
	int rateClient;          /* KB/s for one download, 0 = no limit */
	int max;                 /* downloads at the same time          */
	int maxIp;               /* of these for one address            */
} vg_dlLimits_t;

typedef struct
{
	unsigned int ip;
	char name[VG_DL_NAME];
	int first, pos, end;
	unsigned int age;        /* ms since the request */
	int waits;               /* in line, not started */
} vg_dlRunning_t;

typedef struct
{
	int files;                       /* offered now                       */
	int running;                     /* entries in run[], also who waits  */
	vg_dlRunning_t run[VG_DL_ACTIVE];
	unsigned int done, broken, refused;
	double bytes;                    /* sent since the start of the thread */
	int peers;                       /* addresses that got here, a ring   */
	unsigned int peer[VG_DL_PEERS];
} vg_dlStats_t;

typedef struct
{
	const char *name;                /* "folder/file.pk3"  */
	const char *path[2];             /* tried in this order */
} vg_dlOffer_t;

/**
 * Listens and starts the thread. Takes over what the library left behind
 * when it was unloaded for a map change.
 * @param bindIp 0 = every address
 * @return 1, or 0 with a reason in err
 */
int vg_DLN_Start(unsigned int bindIp, int port, const vg_dlLimits_t *lim, char *err, int errSize);

/** Stops the thread and waits for its end. keep: leave the sockets open for
 * the next load of the library, with what is known about the way in. */
void vg_DLN_Stop(int keep, int seen, int suspended);

/** What the last vg_DLN_Stop(1) knew; also closes everything it left when
 * the service is not started again. 0 = nothing was left. */
int vg_DLN_Left(int *seen, int *suspended, int drop);

/** @return how many of them could be opened; bad gets the first that could not. */
int vg_DLN_Offer(const vg_dlOffer_t *offer, int count, char *bad, int badSize);

/** A text for the next load of the library, NULL = forget it. */
void vg_DLN_Note(const char *text);
int  vg_DLN_ReadNote(char *text, int size);

void vg_DLN_Limits(const vg_dlLimits_t *lim);
void vg_DLN_Stats(vg_dlStats_t *out);
int  vg_DLN_Log(char *line, int size);      /* 0 = no more lines */
int  vg_DLN_Running(void);

/** The address this machine would use to reach the internet. No packet is
 * sent. 0 = unknown. */
unsigned int vg_DLN_OwnIp(void);

#endif
