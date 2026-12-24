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
 * g_vg_download_core.h - the part of the built-in download service that
 * needs neither the game nor a socket: reading a request, which file names
 * may be asked for, what an IPv4 address is, and the text that carries
 * running downloads over a map change. Tested alone in tests/download.
 */
#ifndef INCLUDE_G_VG_DOWNLOAD_CORE_H
#define INCLUDE_G_VG_DOWNLOAD_CORE_H

#include <stddef.h>

#define VG_DL_NAME   128     /* "folder/file.pk3" with the closing zero      */
#define VG_DL_REQ    2048    /* a request with its headers; more is refused  */
#define VG_DL_MARK   "/vgdl" /* ends our own base URL, so that a server that
                              * crashed does not take it for the admin's      */

typedef struct
{
	int head;                /* HEAD: headers only                            */
	int root;                /* "/" or the mark alone: the "it works" page    */
	char name[VG_DL_NAME];   /* "folder/file.pk3", only for comparing         */
	int range;               /* one byte range was asked for                  */
	int from;                /* -1 = the last "to" bytes                      */
	int to;                  /* -1 = up to the end                            */
} vg_dlReq_t;

/** 0 = not complete yet, 200 = out is filled, else the HTTP error. */
int vg_DL_Parse(const char *buf, int len, vg_dlReq_t *out);

/** 200 whole file, 206 part, 416 impossible; fills first byte and the byte
 * after the last one. */
int vg_DL_Range(const vg_dlReq_t *req, int size, int *from, int *end);

/** 1 when the service may ever offer a file of that name. */
int vg_DL_NameOk(const char *name);

/** 1 for the game's own paks, which nobody may hand out. */
int vg_DL_IdPak(const char *name);

/** 1 when the bytes look like the start of a pk3 (zip). */
int vg_DL_IsZip(const unsigned char *b, int len);

typedef enum
{
	VG_DL_IP_NONE = 0,       /* no address, or 0.0.0.0 */
	VG_DL_IP_LOOP,           /* this machine only      */
	VG_DL_IP_PRIVATE,        /* behind a router        */
	VG_DL_IP_PUBLIC
} vg_dlIp_t;

/** Reads "1.2.3.4" (":port" behind it is ignored). */
vg_dlIp_t vg_DL_IpKind(const char *text, unsigned int *ip);

/** vg_download_address: "name" or "name:port". 0 = not usable in a URL. */
int vg_DL_Address(const char *text, char *host, int hostSize, int *port);

/** 1 when that base URL is one of ours. */
int vg_DL_OwnUrl(const char *url);

/* What survives the unloading of the library: numbers of sockets and files,
 * never pointers. Every one is checked again before it is used. */
typedef struct
{
	long long sock;
	int file;                /* which vg_dlKeepFile_t, -1 = has not asked yet */
	int waits;               /* asked, is in line                             */
	int first, pos, end;     /* bytes of the file     */
	unsigned int age;        /* milliseconds          */
} vg_dlKeepConn_t;

typedef struct
{
	long long fd;
	int size;
	char name[VG_DL_NAME];
} vg_dlKeepFile_t;

#define VG_DL_PEERS      64      /* addresses remembered */
#define VG_DL_KEEP_CONNS 128
#define VG_DL_KEEP_FILES 64
#define VG_DL_KEEP_TEXT  30000   /* Windows allows 32767 characters */

typedef struct
{
	long long listener;      /* -1 = none */
	int port;
	unsigned int bindIp;
	int seen, suspended;     /* what is known about the way from outside */
	int files, conns, peers;
	unsigned int peer[VG_DL_PEERS];   /* who has been here */
	vg_dlKeepFile_t file[VG_DL_KEEP_FILES];
	vg_dlKeepConn_t conn[VG_DL_KEEP_CONNS];
} vg_dlKeep_t;

int vg_DL_KeepWrite(const vg_dlKeep_t *k, char *text, int size);   /* 0 = too long */
int vg_DL_KeepRead(const char *text, vg_dlKeep_t *k);              /* 0 = not ours or damaged */

#endif
