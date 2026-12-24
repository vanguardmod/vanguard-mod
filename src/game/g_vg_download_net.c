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
 * g_vg_download_net.c - see g_vg_download_net.h.
 *
 * One thread, one loop, no locks held while it works: the game thread hands
 * new files and limits over in s_in and reads a copy of the numbers from
 * s_out. It can therefore never have to wait for a disk or a slow player.
 *
 * The engine unloads this library at every map change. No thread may be left
 * then, but a socket belongs to the process, not to the library. So the
 * thread ends, the sockets and files stay open, and their numbers wait in an
 * environment variable until the next load picks them up. The player's
 * download only pauses while the map loads. (Pointers never travel that way:
 * a damaged text can at worst end a download.)
 */

#if defined(_WIN32)
/* WSAPoll and GetTickCount64 */
#	if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0600
#		undef _WIN32_WINNT
#		define _WIN32_WINNT 0x0600
#	endif
#	include <winsock2.h>
#	include <ws2tcpip.h>
#	include <windows.h>
#	include <process.h>
#else
#	if defined(__linux__) && !defined(_GNU_SOURCE)
#		define _GNU_SOURCE
#	endif
#	include <sys/types.h>
#	include <sys/socket.h>
#	include <sys/stat.h>
#	include <sys/time.h>
#	include <sys/resource.h>
#	include <netinet/in.h>
#	include <netinet/ip.h>
#	include <errno.h>
#	include <fcntl.h>
#	include <poll.h>
#	include <pthread.h>
#	include <signal.h>
#	include <time.h>
#	include <unistd.h>
#	if defined(__linux__)
#		include <sys/syscall.h>
#	endif
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "g_vg_download_net.h"

/* ---- what the systems call differently --------------------------------- */

#if defined(_WIN32)
typedef SOCKET vg_dlSock_t;
typedef HANDLE vg_dlFd_t;
typedef int vg_dlLen_t;
typedef CRITICAL_SECTION vg_dlMutex_t;
#	define VG_NOSOCK        INVALID_SOCKET
#	define VG_NOFILE        INVALID_HANDLE_VALUE
#	define vg_CloseSock(s)  closesocket(s)
#	define vg_CloseFile(f)  CloseHandle(f)
#	define vg_Poll(p, n, t) WSAPoll((p), (ULONG)(n), (t))
#	define vg_Lock(m)       EnterCriticalSection(m)
#	define vg_Unlock(m)     LeaveCriticalSection(m)
#	define VG_SENDFLAGS     0
#	define VG_SHUT_WR       SD_SEND
typedef WSAPOLLFD vg_dlPoll_t;
#else
typedef int vg_dlSock_t;
typedef int vg_dlFd_t;
typedef socklen_t vg_dlLen_t;
typedef pthread_mutex_t vg_dlMutex_t;
#	define VG_NOSOCK        (-1)
#	define VG_NOFILE        (-1)
#	define vg_CloseSock(s)  close(s)
#	define vg_CloseFile(f)  close(f)
#	define vg_Poll(p, n, t) poll((p), (nfds_t)(n), (t))
#	define vg_Lock(m)       pthread_mutex_lock(m)
#	define vg_Unlock(m)     pthread_mutex_unlock(m)
#	ifdef MSG_NOSIGNAL
#		define VG_SENDFLAGS MSG_NOSIGNAL
#	else
#		define VG_SENDFLAGS 0
#	endif
#	define VG_SHUT_WR       SHUT_WR
typedef struct pollfd vg_dlPoll_t;
#endif

#define VG_DL_ENV       "VANGUARD_DL"
#define VG_DL_ENVNOTE   "VANGUARD_DL_NOTE"
#define VG_DL_CONNS     (VG_DL_ACTIVE + 64)   /* 64 may be asking at a time   */
#define VG_DL_PERIP     64                    /* connections of one address   */
#define VG_DL_BLOCK     65536
#define VG_DL_ASKTIME   10000                 /* ms for a complete request    */
#define VG_DL_SLOWTIME  60000                 /* ms in which ...              */
#define VG_DL_SLOWBYTES 16384                 /* ... this much has to go out  */
#define VG_DL_ENDTIME   10000                 /* ms for the player to hang up */

typedef unsigned long long vg_dlMs_t;

static vg_dlMs_t vg_DLN_Now(void)
{
#if defined(_WIN32)
	return (vg_dlMs_t)GetTickCount64();
#else
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (vg_dlMs_t)t.tv_sec * 1000u + (vg_dlMs_t)(t.tv_nsec / 1000000);
#endif
}

static int vg_DLN_Again(void)
{
#if defined(_WIN32)
	return WSAGetLastError() == WSAEWOULDBLOCK;
#else
	return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
#endif
}

static void vg_DLN_PrepareSock(vg_dlSock_t s)
{
#if defined(_WIN32)
	u_long on = 1;

	ioctlsocket(s, FIONBIO, &on);
#else
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
	fcntl(s, F_SETFD, FD_CLOEXEC);
#	ifdef SO_NOSIGPIPE
	{
		int on = 1;

		setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
	}
#	endif
#endif
}

static vg_dlFd_t vg_DLN_OpenFile(const char *path)
{
#if defined(_WIN32)
	wchar_t   w[1024];
	vg_dlFd_t f;
	/* The engine keeps paths in UTF-8. Everything shared, so that the
	 * admin can replace or delete the file while we have it open. */
	DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

	if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, w, 1024))
	{
		f = CreateFileW(w, GENERIC_READ, share, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	}
	else
	{
		f = CreateFileA(path, GENERIC_READ, share, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	}
	return f;
#else
	/* O_NONBLOCK: a fifo with that name must not hang the server. */
	return open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
#endif
}

/** Size of an ordinary file, -1 = something else, empty or too big. The id
 * tells whether two opened files are the same one. */
static int vg_DLN_FileSize(vg_dlFd_t f, unsigned long long id[2])
{
#if defined(_WIN32)
	BY_HANDLE_FILE_INFORMATION i;

	if (GetFileType(f) != FILE_TYPE_DISK || !GetFileInformationByHandle(f, &i)
	    || (i.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || i.nFileSizeHigh || i.nFileSizeLow > 0x7fffffffu)
	{
		return -1;
	}
	id[0] = ((unsigned long long)i.nFileIndexHigh << 32) | i.nFileIndexLow;
	id[1] = ((unsigned long long)i.ftLastWriteTime.dwHighDateTime << 32) | i.ftLastWriteTime.dwLowDateTime;
	return i.nFileSizeLow ? (int)i.nFileSizeLow : -1;
#else
	struct stat st;

	if (fstat(f, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 1 || st.st_size > 2147483647)
	{
		return -1;
	}
	id[0] = (unsigned long long)st.st_ino ^ ((unsigned long long)st.st_dev << 40);
	id[1] = (unsigned long long)st.st_mtime;
	return (int)st.st_size;
#endif
}

static int vg_DLN_ReadAt(vg_dlFd_t f, void *buf, int len, int at)
{
#if defined(_WIN32)
	OVERLAPPED o;
	DWORD      got = 0;

	memset(&o, 0, sizeof(o));
	o.Offset = (DWORD)at;
	return ReadFile(f, buf, (DWORD)len, &got, &o) ? (int)got : -1;
#else
	int n;

	do
	{
		n = (int)pread(f, buf, (size_t)len, (off_t)at);
	}
	while (n < 0 && errno == EINTR);
	return n;
#endif
}

/* ---- the thread's own things ------------------------------------------- */

typedef struct
{
	vg_dlFd_t fd;
	int size;
	int refs;                        /* downloads that read it            */
	int offered;                     /* 0 = only until the last one ends  */
	unsigned long long id[2];
	char name[VG_DL_NAME];
} vg_dlFile_t;

typedef enum { VG_DLC_FREE = 0, VG_DLC_ASK, VG_DLC_WAIT, VG_DLC_SEND, VG_DLC_END } vg_dlState_t;

typedef struct
{
	vg_dlState_t state;
	vg_dlSock_t sock;
	unsigned int ip;
	int file;                        /* -1 = headers (and a text) only */
	int first, pos, end;
	int len, sent;                   /* of buf                         */
	int counted;                     /* a download, not an error page  */
	double tokens;                   /* bytes it may send right now    */
	vg_dlMs_t since;                 /* start of the request           */
	vg_dlMs_t mark;                  /* start of the window ...        */
	int markPos;                     /* ... and pos then               */
	char *buf;                       /* request, then response headers */
	vg_dlReq_t req;                  /* while it waits                 */
} vg_dlConn_t;

static struct
{
	vg_dlSock_t listener;
	int port;
	unsigned int bindIp;
	vg_dlConn_t conn[VG_DL_CONNS];
	vg_dlFile_t file[VG_DL_FILES * 2];   /* offered + replaced but in use */
	vg_dlLimits_t lim;
	double tokens;
	vg_dlMs_t last;                      /* when tokens were given out    */
	vg_dlMs_t deafUntil;                 /* accept failed: wait           */
	int turn;                            /* who is served first           */
	int ready;                           /* there was a list of files     */
	vg_dlStats_t st;
	char block[VG_DL_BLOCK];
} s_t;

/* ---- between the threads; only under s_lock ---------------------------- */

static vg_dlMutex_t s_lock;
static int          s_lockReady;

static struct
{
	int stop;
	int newLimits, newFiles;
	vg_dlLimits_t lim;
	int files;
	vg_dlFile_t file[VG_DL_FILES];
} s_in;

#define VG_DL_LINES 32

static struct
{
	vg_dlStats_t st;
	char line[VG_DL_LINES][256];
	int lineFirst, lineCount, lost;
} s_out;

static int s_running;                    /* main thread only */
static int s_wsa;                        /* main thread only */

#if defined(_WIN32)
static HANDLE s_thread;
#else
static pthread_t s_thread;
#endif

static void vg_DLN_Say(const char *line)
{
	vg_Lock(&s_lock);
	if (s_out.lineCount >= VG_DL_LINES)
	{
		s_out.lost++;
	}
	else
	{
		char *to = s_out.line[(s_out.lineFirst + s_out.lineCount++) % VG_DL_LINES];

		strncpy(to, line, sizeof(s_out.line[0]) - 1);
		to[sizeof(s_out.line[0]) - 1] = '\0';
	}
	vg_Unlock(&s_lock);
}

static void vg_DLN_IpText(unsigned int ip, char *out)
{
	sprintf(out, "%u.%u.%u.%u", ip >> 24 & 255u, ip >> 16 & 255u, ip >> 8 & 255u, ip & 255u);
}

static void vg_DLN_FreeFile(int i)
{
	vg_dlFile_t *f = &s_t.file[i];

	if (f->fd != VG_NOFILE && !f->offered && f->refs <= 0)
	{
		vg_CloseFile(f->fd);
		f->fd = VG_NOFILE;
	}
}

static void vg_DLN_Hangup(vg_dlConn_t *c)
{
	if (c->state == VG_DLC_FREE)
	{
		return;
	}
	vg_CloseSock(c->sock);
	if (c->file >= 0)
	{
		s_t.file[c->file].refs--;
		vg_DLN_FreeFile(c->file);
	}
	free(c->buf);
	memset(c, 0, sizeof(*c));
	c->file = -1;
}

/** A download is over, well or badly: count it, write a line. */
static void vg_DLN_Finished(vg_dlConn_t *c, const char *why)
{
	char         line[256], ip[20];
	double       mb, secs;

	if (!c->counted)
	{
		return;
	}
	c->counted = 0;
	vg_DLN_IpText(c->ip, ip);
	mb   = (c->pos - c->first) / 1048576.0;
	secs = (double)(vg_DLN_Now() - c->since) / 1000.0;
	if (why)
	{
		s_t.st.broken++;
		sprintf(line, "%s: %s stopped after %.1f MB (%s)", ip, s_t.file[c->file].name, mb, why);
	}
	else
	{
		s_t.st.done++;
		sprintf(line, "%s: %s, %.1f MB in %.1f s", ip, s_t.file[c->file].name, mb, secs);
	}
	vg_DLN_Say(line);
}

/** Take new files and limits from the main thread. @return 1 = stop */
static int vg_DLN_TakeOrders(void)
{
	static vg_dlFile_t fresh[VG_DL_FILES];   /* only this thread */
	int                i, j, n = -1, stop;

	vg_Lock(&s_lock);
	stop = s_in.stop;
	if (s_in.newLimits)
	{
		s_t.lim        = s_in.lim;
		s_in.newLimits = 0;
	}
	if (s_in.newFiles)
	{
		n = s_in.files;
		memcpy(fresh, s_in.file, (size_t)n * sizeof(fresh[0]));
		s_in.newFiles = 0;
		s_in.files    = 0;
	}
	vg_Unlock(&s_lock);
	if (n < 0)
	{
		return stop;
	}
	s_t.ready = 1;
	for (i = 0; i < VG_DL_FILES * 2; i++)
	{
		s_t.file[i].offered = 0;
	}
	s_t.st.files = 0;
	for (j = 0; j < n; j++)
	{
		int empty = -1;

		for (i = 0; i < VG_DL_FILES * 2; i++)
		{
			if (s_t.file[i].fd == VG_NOFILE)
			{
				empty = empty < 0 ? i : empty;
			}
			else if (!strcmp(s_t.file[i].name, fresh[j].name) && s_t.file[i].size == fresh[j].size
			         && s_t.file[i].id[0] == fresh[j].id[0] && s_t.file[i].id[1] == fresh[j].id[1])
			{
				break;
			}
		}
		if (i < VG_DL_FILES * 2)                /* the one we have */
		{
			vg_CloseFile(fresh[j].fd);
		}
		else if (empty >= 0)
		{
			i           = empty;
			s_t.file[i] = fresh[j];
		}
		else
		{
			vg_CloseFile(fresh[j].fd);
			continue;
		}
		s_t.file[i].offered = 1;
		s_t.st.files++;
	}
	for (i = 0; i < VG_DL_FILES * 2; i++)
	{
		vg_DLN_FreeFile(i);
	}
	return stop;
}

static void vg_DLN_Publish(vg_dlMs_t now)
{
	int i, n = 0;

	for (i = 0; i < VG_DL_CONNS; i++)
	{
		const vg_dlConn_t *c = &s_t.conn[i];

		if (c->state == VG_DLC_SEND && c->counted && n < VG_DL_ACTIVE)
		{
			vg_dlRunning_t *r = &s_t.st.run[n++];

			r->ip    = c->ip;
			r->first = c->first;
			r->pos   = c->pos;
			r->end   = c->end;
			r->age   = (unsigned int)(now - c->since);
			r->waits = 0;
			strcpy(r->name, s_t.file[c->file].name);
		}
		else if (c->state == VG_DLC_WAIT && n < VG_DL_ACTIVE)
		{
			vg_dlRunning_t *r = &s_t.st.run[n++];

			memset(r, 0, sizeof(*r));
			r->ip    = c->ip;
			r->age   = (unsigned int)(now - c->since);
			r->waits = 1;
			strcpy(r->name, c->req.name);
		}
	}
	s_t.st.running = n;
	vg_Lock(&s_lock);
	s_out.st = s_t.st;
	vg_Unlock(&s_lock);
}

/** Downloads that run, of one address or (anyIp) of all. */
static int vg_DLN_Active(unsigned int ip, int anyIp)
{
	int i, n = 0;

	for (i = 0; i < VG_DL_CONNS; i++)
	{
		n += s_t.conn[i].state == VG_DLC_SEND && s_t.conn[i].counted && (anyIp || s_t.conn[i].ip == ip);
	}
	return n;
}

static void vg_DLN_Accept(vg_dlMs_t now)
{
	int round, i;

	/* Not endless: a flood must not keep the loop from sending. */
	for (round = 0; round < 32; round++)
	{
		struct sockaddr_in a;
		vg_dlLen_t         len = sizeof(a);
		vg_dlSock_t        s;
		vg_dlConn_t        *c = NULL, *oldest = NULL;
		int                same = 0;
		int                tos  = 8;   /* "throughput": behind the game's own packets */

		memset(&a, 0, sizeof(a));
		s = accept(s_t.listener, (struct sockaddr *)&a, &len);
		if (s == VG_NOSOCK)
		{
			if (!vg_DLN_Again())
			{
				s_t.deafUntil = now + 500;   /* out of file handles, most likely */
			}
			return;
		}
		vg_DLN_PrepareSock(s);
		setsockopt(s, IPPROTO_IP, IP_TOS, (const char *)&tos, sizeof(tos));
		for (i = 0; i < VG_DL_CONNS; i++)
		{
			vg_dlConn_t *k = &s_t.conn[i];

			same += k->state != VG_DLC_FREE && k->ip == ntohl(a.sin_addr.s_addr);
			if (k->state == VG_DLC_FREE)
			{
				c = c ? c : k;
			}
			else if ((k->state == VG_DLC_ASK || k->state == VG_DLC_END) && (!oldest || k->since < oldest->since))
			{
				oldest = k;
			}
		}
		if (same >= VG_DL_PERIP)
		{
			s_t.st.refused++;
			vg_CloseSock(s);
			continue;
		}
		if (!c && oldest)                    /* all taken: whoever dawdles the longest goes */
		{
			vg_DLN_Hangup(oldest);
			c = oldest;
		}
		if (!c || (c->buf = (char *)malloc(VG_DL_REQ)) == NULL)
		{
			s_t.st.refused++;
			vg_CloseSock(s);
			continue;
		}
		c->state = VG_DLC_ASK;
		c->sock  = s;
		c->ip    = ntohl(a.sin_addr.s_addr);
		c->file  = -1;
		c->since = now;
	}
}

static const char *vg_DLN_Reason(int code)
{
	switch (code)
	{
	case 200: return "OK";
	case 206: return "Partial Content";
	case 404: return "Not Found";
	case 405: return "Method Not Allowed";
	case 414: return "URI Too Long";
	case 416: return "Range Not Satisfiable";
	case 431: return "Request Header Fields Too Large";
	default:  return "Bad Request";
	}
}

/** @return index of an offered file, -1 = no such one */
static int vg_DLN_Find(const char *name)
{
	int i;

	for (i = 0; i < VG_DL_FILES * 2; i++)
	{
		if (s_t.file[i].fd != VG_NOFILE && s_t.file[i].offered && !strcmp(s_t.file[i].name, name))
		{
			return i;
		}
	}
	return -1;
}

/** The request is complete or wrong: build the headers, start sending. */
static void vg_DLN_Answer(vg_dlConn_t *c, int code, const vg_dlReq_t *req, vg_dlMs_t now)
{
	static const char *page = "The VanguardMod download service works: this server can be reached.\n";
	const char        *body = NULL;
	int               i, from = 0, end = 0;

	c->file = -1;
	if (code == 200 && !req->root)
	{
		i = vg_DLN_Find(req->name);
		if (i < 0)
		{
			code = 404;
		}
		else
		{
			code = vg_DL_Range(req, s_t.file[i].size, &from, &end);
			if (code != 416)
			{
				c->file = i;
				s_t.file[i].refs++;
			}
		}
	}
	else if (code == 200)
	{
		body = page;
	}
	if (code >= 400)
	{
		s_t.st.refused++;
	}
	sprintf(c->buf, "HTTP/1.1 %d %s\r\nServer: VanguardMod\r\nConnection: close\r\n", code, vg_DLN_Reason(code));
	if (c->file >= 0)
	{
		sprintf(c->buf + strlen(c->buf), "Content-Type: application/octet-stream\r\nAccept-Ranges: bytes\r\nContent-Length: %d\r\n", end - from);
		if (code == 206)
		{
			sprintf(c->buf + strlen(c->buf), "Content-Range: bytes %d-%d/%d\r\n", from, end - 1, s_t.file[c->file].size);
		}
		c->counted = !req->head;
	}
	else
	{
		sprintf(c->buf + strlen(c->buf), "Content-Type: text/plain\r\nContent-Length: %d\r\n", body ? (int)strlen(body) : 0);
	}
	strcat(c->buf, "\r\n");
	if (body && !req->head)
	{
		strcat(c->buf, body);
	}
	if (req->head)
	{
		end = from;                          /* headers only */
	}
	c->len    = (int)strlen(c->buf);
	c->sent   = 0;
	c->first  = c->pos = c->markPos = from;
	c->end    = end;
	c->since  = c->mark = now;
	c->tokens = VG_DL_BLOCK;
	c->state  = VG_DLC_SEND;
}

static void vg_DLN_Seen(unsigned int ip)
{
	int i, n = s_t.st.peers < VG_DL_PEERS ? s_t.st.peers : VG_DL_PEERS;

	for (i = 0; i < n; i++)
	{
		if (s_t.st.peer[i] == ip)
		{
			return;
		}
	}
	s_t.st.peer[s_t.st.peers % VG_DL_PEERS] = ip;
	s_t.st.peers = s_t.st.peers + 1 < VG_DL_PEERS * 2 ? s_t.st.peers + 1 : VG_DL_PEERS;
}

static void vg_DLN_ReadRequest(vg_dlConn_t *c, vg_dlMs_t now)
{
	vg_dlReq_t req;
	int        n = (int)recv(c->sock, c->buf + c->len, (size_t)(VG_DL_REQ - 1 - c->len), 0), code;

	if (n <= 0)
	{
		if (n == 0 || !vg_DLN_Again())
		{
			vg_DLN_Hangup(c);
		}
		return;
	}
	c->len        += n;
	c->buf[c->len] = '\0';
	code           = vg_DL_Parse(c->buf, c->len, &req);
	if (code == 0 && c->len >= VG_DL_REQ - 1)
	{
		code = 431;
	}
	if (code)
	{
		vg_DLN_Seen(c->ip);
		if (code == 200 && !req.root && !req.head && vg_DLN_Find(req.name) >= 0)
		{
			c->req   = req;
			c->state = VG_DLC_WAIT;          /* vg_DLN_Next decides when */
			c->since = now;
		}
		else
		{
			vg_DLN_Answer(c, code, &req, now);
		}
	}
}

/**
 * Whoever waits the longest may start when there is room. To turn a player
 * away would be worse than to let him wait: with several missing files the
 * engine then begins with the first one again. His game has no time limit.
 */
static void vg_DLN_Next(vg_dlMs_t now)
{
	int round, i;

	for (round = 0; round < VG_DL_CONNS && vg_DLN_Active(0, 1) < s_t.lim.max; round++)
	{
		vg_dlConn_t *c = NULL;

		for (i = 0; i < VG_DL_CONNS; i++)
		{
			vg_dlConn_t *k = &s_t.conn[i];

			if (k->state == VG_DLC_WAIT && (!c || k->since < c->since) && vg_DLN_Active(k->ip, 0) < s_t.lim.maxIp)
			{
				c = k;
			}
		}
		if (!c)
		{
			return;
		}
		vg_DLN_Answer(c, 200, &c->req, now);
	}
}

/** Send as much as the budget and the socket take. @return bytes of the file */
static int vg_DLN_Send(vg_dlConn_t *c, int budget)
{
	int n, want, got;

	if (c->sent < c->len)
	{
		n = (int)send(c->sock, c->buf + c->sent, (size_t)(c->len - c->sent), VG_SENDFLAGS);
		if (n < 0)
		{
			if (!vg_DLN_Again())
			{
				vg_DLN_Finished(c, "the player hung up");
				vg_DLN_Hangup(c);
			}
			return 0;
		}
		c->sent += n;
		if (c->sent < c->len)
		{
			return 0;
		}
	}
	got = 0;
	if (c->pos < c->end)
	{
		want = c->end - c->pos;
		want = want > budget ? budget : want;
		want = want > VG_DL_BLOCK ? VG_DL_BLOCK : want;
		if (want < 1)
		{
			return 0;
		}
		n = vg_DLN_ReadAt(s_t.file[c->file].fd, s_t.block, want, c->pos);
		if (n <= 0)                          /* the file shrank under us */
		{
			vg_DLN_Finished(c, "the file cannot be read");
			vg_DLN_Hangup(c);
			return 0;
		}
		got = (int)send(c->sock, s_t.block, (size_t)n, VG_SENDFLAGS);
		if (got < 0)
		{
			if (!vg_DLN_Again())
			{
				vg_DLN_Finished(c, "the player hung up");
				vg_DLN_Hangup(c);
			}
			return 0;
		}
		c->pos       += got;
		s_t.st.bytes += got;
	}
	if (c->pos >= c->end)
	{
		/* Say "that was all" and wait until the other side hangs up. To
		 * close at once could cut off what is still on its way. */
		vg_DLN_Finished(c, NULL);
		shutdown(c->sock, VG_SHUT_WR);
		c->state = VG_DLC_END;
		c->since = vg_DLN_Now();
	}
	return got;
}

/** One round of the loop. */
static void vg_DLN_Round(void)
{
	static vg_dlPoll_t p[VG_DL_CONNS + 1];
	static int         who[VG_DL_CONNS + 1];
	int                i, n = 0, senders = 0, wait = 100, k;
	double             perMs, share, piece = 16384.0;
	vg_dlMs_t          now = vg_DLN_Now(), passed = now - s_t.last;

	/* Give out what may be sent since the last round. The store is small
	 * (50 ms worth), so a pause is never followed by a burst. */
	s_t.last = now;
	passed   = passed > 1000 ? 1000 : passed;
	if (s_t.lim.rate > 0)
	{
		perMs       = s_t.lim.rate * 1.024;
		s_t.tokens += perMs * (double)passed;
		if (s_t.tokens > perMs * 50.0)
		{
			s_t.tokens = perMs * 50.0;
		}
		/* Whole pieces for a few rather than crumbs for all: many small
		 * packets cost a lot more time. Everybody gets his turn. */
		piece = perMs * 25.0 < piece ? perMs * 25.0 : piece;
	}
	for (i = 0; i < VG_DL_CONNS; i++)
	{
		vg_dlConn_t *c = &s_t.conn[i];

		if (c->state == VG_DLC_SEND)
		{
			senders++;
			if (s_t.lim.rateClient > 0)
			{
				perMs      = s_t.lim.rateClient * 1.024;
				c->tokens += perMs * (double)passed;
				c->tokens  = c->tokens > perMs * 50.0 ? perMs * 50.0 : c->tokens;
			}
		}
	}

	/* Right after a map change nobody is answered before the files are
	 * known, else he would hear "not found". */
	if (s_t.listener != VG_NOSOCK && s_t.ready && now >= s_t.deafUntil)
	{
		p[n].fd      = s_t.listener;
		p[n].events  = POLLIN;
		p[n].revents = 0;
		who[n++]     = -1;
	}
	for (k = 0; k < VG_DL_CONNS; k++)
	{
		vg_dlConn_t *c;

		i = (s_t.turn + k) % VG_DL_CONNS;    /* somebody else first each time */
		c = &s_t.conn[i];
		if (c->state == VG_DLC_FREE || (c->state <= VG_DLC_WAIT && !s_t.ready))
		{
			continue;
		}
		p[n].fd      = c->sock;
		p[n].events  = POLLIN;
		p[n].revents = 0;
		if (c->state == VG_DLC_SEND)
		{
			if ((s_t.lim.rate > 0 && s_t.tokens < piece) || (s_t.lim.rateClient > 0 && c->tokens < 1024.0))
			{
				p[n].events = 0;             /* its turn comes in a moment */
				wait        = 5;
			}
			else
			{
				p[n].events = POLLOUT;
			}
		}
		who[n++] = i;
	}

	if (n == 0)
	{
#if defined(_WIN32)
		Sleep(4);
#else
		poll(NULL, 0, 4);
#endif
		return;
	}
	if (vg_Poll(p, n, wait) < 0)
	{
#if defined(_WIN32)
		Sleep(4);                            /* never spin on an error */
#else
		poll(NULL, 0, 4);
#endif
		return;
	}
	now   = vg_DLN_Now();
	share = s_t.lim.rate > 0 ? s_t.tokens / (senders ? senders : 1) : VG_DL_BLOCK;
	share = share < piece ? piece : share;
	for (i = 0; i < n; i++)
	{
		vg_dlConn_t *c;
		int         ev = p[i].revents;

		if (who[i] < 0)
		{
			if (ev)
			{
				vg_DLN_Accept(now);
			}
			continue;
		}
		c = &s_t.conn[who[i]];
		if (c->state == VG_DLC_FREE || c->sock != p[i].fd)
		{
			continue;                        /* made room for a new one just now */
		}
		if (c->state == VG_DLC_ASK)
		{
			if (ev)
			{
				vg_DLN_ReadRequest(c, now);
			}
			else if (now - c->since > VG_DL_ASKTIME)
			{
				vg_DLN_Hangup(c);
			}
		}
		else if (c->state == VG_DLC_WAIT)
		{
			char more[64];
			int  got = ev ? (int)recv(c->sock, more, sizeof(more), 0) : 1;

			/* Has he left? What else he says is of no interest. */
			if (got == 0 || (got < 0 && !vg_DLN_Again()))
			{
				vg_DLN_Hangup(c);
			}
		}
		else if (c->state == VG_DLC_SEND)
		{
			if (ev & (POLLERR | POLLHUP | POLLNVAL))
			{
				vg_DLN_Finished(c, "the player hung up");
				vg_DLN_Hangup(c);
			}
			else if (ev & POLLOUT)
			{
				double budget = share;

				if (s_t.lim.rate > 0 && budget > s_t.tokens)
				{
					budget = s_t.tokens;
				}
				if (s_t.lim.rateClient > 0 && budget > c->tokens)
				{
					budget = c->tokens;
				}
				if (budget >= 1.0 && (s_t.lim.rate <= 0 || s_t.tokens >= piece))
				{
					int sent = vg_DLN_Send(c, budget > VG_DL_BLOCK ? VG_DL_BLOCK : (int)budget);

					s_t.turn    = (who[i] + 1) % VG_DL_CONNS;
					s_t.tokens -= s_t.lim.rate > 0 ? sent : 0;
					c->tokens  -= s_t.lim.rateClient > 0 && c->state != VG_DLC_FREE ? sent : 0;
				}
			}
			if (c->state == VG_DLC_SEND && now - c->mark > VG_DL_SLOWTIME)
			{
				if (c->pos - c->markPos < VG_DL_SLOWBYTES)
				{
					vg_DLN_Finished(c, "too slow");
					vg_DLN_Hangup(c);
				}
				else
				{
					c->mark    = now;
					c->markPos = c->pos;
				}
			}
		}
		else if (ev || now - c->since > VG_DL_ENDTIME)      /* VG_DLC_END */
		{
			char rest[512];
			int  got = ev & POLLIN ? (int)recv(c->sock, rest, sizeof(rest), 0) : 0;

			if (got == 0 || (got < 0 && !vg_DLN_Again()) || now - c->since > VG_DL_ENDTIME)
			{
				vg_DLN_Hangup(c);
			}
		}
	}
}

static void vg_DLN_Loop(void)
{
	vg_dlMs_t shown = 0;

	s_t.last = vg_DLN_Now();
	while (!vg_DLN_TakeOrders())
	{
		vg_dlMs_t now;

		vg_DLN_Round();
		now = vg_DLN_Now();
		if (s_t.ready)
		{
			vg_DLN_Next(now);
		}
		if (now - shown >= 50)
		{
			vg_DLN_Publish(now);
			shown = now;
		}
	}
}

#if defined(_WIN32)
static unsigned __stdcall vg_DLN_Thread(void *unused)
{
	(void)unused;
	/* The game goes first when the machine is busy. */
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
	vg_DLN_Loop();
	return 0;
}
#else
static void *vg_DLN_Thread(void *unused)
{
	(void)unused;
#	if defined(__linux__) && defined(SYS_gettid)
	/* The game goes first when the machine is busy. On Linux this is per thread. */
	(void)!setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 5);
#	endif
	vg_DLN_Loop();
	return NULL;
}
#endif

/* ---- main thread ------------------------------------------------------- */

static void vg_DLN_Wsa(void)
{
#if defined(_WIN32)
	WSADATA d;

	/* Never cleaned up on purpose: the count belongs to the process and
	 * our sockets have to survive the library. */
	if (!s_wsa)
	{
		WSAStartup(MAKEWORD(2, 2), &d);
	}
#endif
	s_wsa = 1;
}

static void vg_DLN_SetEnv(const char *name, const char *text)
{
#if defined(_WIN32)
	SetEnvironmentVariableA(name, text);
#else
	if (text)
	{
		setenv(name, text, 1);
	}
	else
	{
		unsetenv(name);
	}
#endif
}

static void vg_DLN_Env(const char *text)
{
	vg_DLN_SetEnv(VG_DL_ENV, text);
}

void vg_DLN_Note(const char *text)
{
	vg_DLN_SetEnv(VG_DL_ENVNOTE, text);
}

int vg_DLN_ReadNote(char *text, int size)
{
#if defined(_WIN32)
	DWORD n = GetEnvironmentVariableA(VG_DL_ENVNOTE, text, (DWORD)size);

	if (n == 0 || n >= (DWORD)size)
	{
		text[0] = '\0';
	}
#else
	const char *t = getenv(VG_DL_ENVNOTE);

	text[0] = '\0';
	if (t && strlen(t) < (size_t)size)
	{
		strcpy(text, t);
	}
#endif
	return text[0] != '\0';
}

static int vg_DLN_ReadLeft(vg_dlKeep_t *k)
{
#if defined(_WIN32)
	char  *text = (char *)malloc(VG_DL_KEEP_TEXT);
	DWORD n;
	int   ok = 0;

	if (text)
	{
		n  = GetEnvironmentVariableA(VG_DL_ENV, text, VG_DL_KEEP_TEXT);
		ok = n > 0 && n < VG_DL_KEEP_TEXT && vg_DL_KeepRead(text, k);
		free(text);
	}
	return ok;
#else
	const char *text = getenv(VG_DL_ENV);

	return text && vg_DL_KeepRead(text, k);
#endif
}

/** Is that number still a TCP socket of this process? */
static int vg_DLN_IsSock(vg_dlSock_t s)
{
	int        type = 0;
	vg_dlLen_t len  = sizeof(type);

	return getsockopt(s, SOL_SOCKET, SO_TYPE, (char *)&type, &len) == 0 && type == SOCK_STREAM;
}

/** Take over the open downloads. wanted 0: close them all. */
static void vg_DLN_Adopt(int wanted, unsigned int bindIp, int port)
{
	vg_dlKeep_t *k = (vg_dlKeep_t *)malloc(sizeof(*k));
	vg_dlMs_t   now = vg_DLN_Now();
	int         i, map[VG_DL_KEEP_FILES], used = 0;

	if (!k || !vg_DLN_ReadLeft(k))
	{
		free(k);
		vg_DLN_Env(NULL);
		return;
	}
	vg_DLN_Env(NULL);
	if (k->listener >= 0 && vg_DLN_IsSock((vg_dlSock_t)k->listener))
	{
		if (wanted && k->port == port && k->bindIp == bindIp)
		{
			s_t.listener = (vg_dlSock_t)k->listener;
		}
		else
		{
			vg_CloseSock((vg_dlSock_t)k->listener);
		}
	}
	s_t.st.peers = k->peers;
	memcpy(s_t.st.peer, k->peer, sizeof(s_t.st.peer));
	for (i = 0; i < k->files; i++)
	{
		vg_dlFile_t *f = &s_t.file[used];
		vg_dlFd_t   fd = (vg_dlFd_t)(size_t)k->file[i].fd;

		map[i]  = -1;
		f->size = vg_DLN_FileSize(fd, f->id);
		if (f->size != k->file[i].size)
		{
			continue;                        /* not our file any more: hands off */
		}
		if (!wanted)
		{
			vg_CloseFile(fd);
			continue;
		}
		f->fd      = fd;
		f->refs    = 0;
		f->offered = 0;
		strcpy(f->name, k->file[i].name);
		map[i] = used++;
	}
	for (i = 0; i < k->conns; i++)
	{
		const vg_dlKeepConn_t *o = &k->conn[i];
		vg_dlConn_t           *c = &s_t.conn[i];
		vg_dlSock_t           s  = (vg_dlSock_t)o->sock;
		struct sockaddr_in    a;
		vg_dlLen_t            len = sizeof(a);

		if (!vg_DLN_IsSock(s))
		{
			continue;
		}
		if (!wanted || (o->file >= 0 && !o->waits && map[o->file] < 0) || getpeername(s, (struct sockaddr *)&a, &len) != 0
		    || (c->buf = (char *)malloc(VG_DL_REQ)) == NULL)
		{
			vg_CloseSock(s);
			continue;
		}
		c->sock = s;
		c->ip   = ntohl(a.sin_addr.s_addr);
		if (o->file < 0)                     /* had not asked for anything yet */
		{
			c->state = VG_DLC_ASK;
			c->since = now;
			continue;
		}
		if (o->waits)
		{
			c->state   = VG_DLC_WAIT;
			c->since   = now - o->age;
			c->req.from = c->req.to = -1;
			strcpy(c->req.name, k->file[o->file].name);
			continue;
		}
		c->state   = VG_DLC_SEND;
		c->file    = map[o->file];
		c->first   = o->first;
		c->pos     = c->markPos = o->pos;
		c->end     = o->end;
		c->counted = 1;
		c->since   = now - o->age;
		c->mark    = now;
		c->tokens  = VG_DL_BLOCK;
		s_t.file[c->file].refs++;
	}
	for (i = 0; i < used; i++)
	{
		vg_DLN_FreeFile(i);
	}
	free(k);
}

static vg_dlSock_t vg_DLN_Listen(unsigned int ip, int port, char *err, int errSize)
{
	struct sockaddr_in a;
	vg_dlSock_t        s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	int                on = 1;

	if (s != VG_NOSOCK)
	{
#if defined(_WIN32)
		setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&on, sizeof(on));
#else
		/* Else a restarted server could not have its port back for a minute. */
		setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
#endif
		vg_DLN_PrepareSock(s);
		memset(&a, 0, sizeof(a));
		a.sin_family      = AF_INET;
		a.sin_addr.s_addr = htonl(ip);
		a.sin_port        = htons((unsigned short)port);
		if (bind(s, (struct sockaddr *)&a, sizeof(a)) == 0 && listen(s, 128) == 0)
		{
			return s;
		}
	}
#if defined(_WIN32)
	sprintf(err, "TCP port %d is not free (error %d)", port, WSAGetLastError());
#else
	sprintf(err, "TCP port %d: %.80s", port, strerror(errno));
#endif
	(void)errSize;
	if (s != VG_NOSOCK)
	{
		vg_CloseSock(s);
	}
	return VG_NOSOCK;
}

int vg_DLN_Running(void)
{
	return s_running;
}

static void vg_DLN_CloseAll(void)
{
	int i;

	for (i = 0; i < VG_DL_CONNS; i++)
	{
		vg_DLN_Hangup(&s_t.conn[i]);
	}
	for (i = 0; i < VG_DL_FILES * 2; i++)
	{
		s_t.file[i].offered = 0;
		vg_DLN_FreeFile(i);
	}
	if (s_t.listener != VG_NOSOCK)
	{
		vg_CloseSock(s_t.listener);
		s_t.listener = VG_NOSOCK;
	}
}

int vg_DLN_Start(unsigned int bindIp, int port, const vg_dlLimits_t *lim, char *err, int errSize)
{
	int i, ok;

	if (s_running || errSize < 160)
	{
		return s_running;
	}
	vg_DLN_Wsa();
	if (!s_lockReady)
	{
#if defined(_WIN32)
		InitializeCriticalSection(&s_lock);
#else
		pthread_mutex_init(&s_lock, NULL);
#endif
		s_lockReady = 1;
	}
	memset(&s_t, 0, sizeof(s_t));
	memset(&s_in, 0, sizeof(s_in));
	memset(&s_out, 0, sizeof(s_out));
	s_t.listener = VG_NOSOCK;
	s_t.lim      = *lim;
	for (i = 0; i < VG_DL_CONNS; i++)
	{
		s_t.conn[i].file = -1;
	}
	for (i = 0; i < VG_DL_FILES * 2; i++)
	{
		s_t.file[i].fd = VG_NOFILE;
	}
	vg_DLN_Adopt(1, bindIp, port);
	if (s_t.listener == VG_NOSOCK)
	{
		s_t.listener = vg_DLN_Listen(bindIp, port, err, errSize);
	}
	if (s_t.listener == VG_NOSOCK)
	{
		vg_DLN_CloseAll();
		return 0;
	}
	s_t.port   = port;
	s_t.bindIp = bindIp;
#if defined(_WIN32)
	s_thread = (HANDLE)_beginthreadex(NULL, 262144, vg_DLN_Thread, NULL, 0, NULL);
	ok       = s_thread != 0;
#else
	{
		pthread_attr_t at;
		sigset_t       all, old;

		/* Signals are the engine's business, on its own thread. */
		sigfillset(&all);
		pthread_sigmask(SIG_SETMASK, &all, &old);
		pthread_attr_init(&at);
		pthread_attr_setstacksize(&at, 262144);
		ok = pthread_create(&s_thread, &at, vg_DLN_Thread, NULL) == 0;
		pthread_attr_destroy(&at);
		pthread_sigmask(SIG_SETMASK, &old, NULL);
	}
#endif
	if (!ok)
	{
		vg_DLN_CloseAll();
		strcpy(err, "no thread to be had");
		return 0;
	}
	s_running = 1;
	return 1;
}

void vg_DLN_Stop(int keep, int seen, int suspended)
{
	vg_dlKeep_t *k;
	char        *text;
	int         i, map[VG_DL_FILES * 2];

	if (!s_running)
	{
		return;
	}
	vg_Lock(&s_lock);
	s_in.stop = 1;
	vg_Unlock(&s_lock);
#if defined(_WIN32)
	WaitForSingleObject(s_thread, INFINITE);
	CloseHandle(s_thread);
#else
	pthread_join(s_thread, NULL);
#endif
	/* From here on nobody but us touches s_t. */
	s_running = 0;
	for (i = 0; s_in.newFiles && i < s_in.files; i++)
	{
		vg_CloseFile(s_in.file[i].fd);       /* handed over, never taken */
	}
	s_in.newFiles = 0;

	k    = keep ? (vg_dlKeep_t *)calloc(1, sizeof(*k)) : NULL;
	text = keep ? (char *)malloc(VG_DL_KEEP_TEXT) : NULL;
	if (k && text)
	{
		k->listener  = (long long)s_t.listener;
		k->port      = s_t.port;
		k->bindIp    = s_t.bindIp;
		k->seen      = !!seen;
		k->suspended = !!suspended;
		k->peers     = s_t.st.peers < VG_DL_PEERS ? s_t.st.peers : VG_DL_PEERS;
		memcpy(k->peer, s_t.st.peer, sizeof(k->peer));
		for (i = 0; i < VG_DL_FILES * 2; i++)
		{
			vg_dlFile_t *f = &s_t.file[i];
			int         j, waited = 0;

			map[i] = -1;
			for (j = 0; j < VG_DL_CONNS && !waited; j++)
			{
				waited = f->fd != VG_NOFILE && f->offered && s_t.conn[j].state == VG_DLC_WAIT && !strcmp(s_t.conn[j].req.name, f->name);
			}
			if (f->fd != VG_NOFILE && (f->refs > 0 || waited) && k->files < VG_DL_KEEP_FILES)
			{
				k->file[k->files].fd   = (long long)(size_t)f->fd;
				k->file[k->files].size = f->size;
				strcpy(k->file[k->files].name, f->name);
				map[i] = k->files++;
			}
		}
		for (i = 0; i < VG_DL_CONNS; i++)
		{
			vg_dlConn_t     *c = &s_t.conn[i];
			vg_dlKeepConn_t *o = &k->conn[k->conns];

			if (k->conns >= VG_DL_KEEP_CONNS)
			{
				break;
			}
			o->sock = (long long)c->sock;
			if (c->state == VG_DLC_ASK && c->len == 0)
			{
				o->file = -1;                /* connected, the request is still on its way */
				k->conns++;
				continue;
			}
			if (c->state == VG_DLC_WAIT && !c->req.range)
			{
				int j;

				for (j = 0; j < VG_DL_FILES * 2 && (map[j] < 0 || strcmp(s_t.file[j].name, c->req.name)); j++)
				{
				}
				if (j < VG_DL_FILES * 2)
				{
					o->file  = map[j];
					o->waits = 1;
					o->age   = (unsigned int)(vg_DLN_Now() - c->since);
					k->conns++;
				}
				continue;
			}
			if (c->state != VG_DLC_SEND || !c->counted || c->sent < c->len || map[c->file] < 0)
			{
				continue;
			}
			o->file  = map[c->file];
			o->first = c->first;
			o->pos   = c->pos;
			o->end   = c->end;
			o->age   = (unsigned int)(vg_DLN_Now() - c->since);
			k->conns++;
		}
		if (vg_DL_KeepWrite(k, text, VG_DL_KEEP_TEXT))
		{
			/* These belong to the next load now: forget them without closing. */
			vg_DLN_Env(text);
			s_t.listener = VG_NOSOCK;
			for (i = 0; i < VG_DL_CONNS; i++)
			{
				vg_dlConn_t *c = &s_t.conn[i];
				int         j;

				for (j = 0; j < k->conns; j++)
				{
					if (c->state != VG_DLC_FREE && k->conn[j].sock == (long long)c->sock)
					{
						free(c->buf);
						memset(c, 0, sizeof(*c));
						c->file = -1;
						break;
					}
				}
			}
			for (i = 0; i < VG_DL_FILES * 2; i++)
			{
				if (map[i] >= 0)
				{
					s_t.file[i].fd = VG_NOFILE;
				}
			}
		}
	}
	free(k);
	free(text);
	vg_DLN_CloseAll();
}

int vg_DLN_Left(int *seen, int *suspended, int drop)
{
	vg_dlKeep_t *k = (vg_dlKeep_t *)malloc(sizeof(*k));
	int         ok = k && vg_DLN_ReadLeft(k);

	*seen      = ok && k->seen;
	*suspended = ok && k->suspended;
	free(k);
	if (ok && drop && !s_running)
	{
		vg_DLN_Wsa();
		vg_DLN_Adopt(0, 0, 0);
	}
	return ok;
}

int vg_DLN_Offer(const vg_dlOffer_t *offer, int count, char *bad, int badSize)
{
	static vg_dlFile_t f[VG_DL_FILES];       /* main thread only */
	int                i, j, n = 0;

	bad[0] = '\0';
	for (i = 0; i < count && n < VG_DL_FILES; i++)
	{
		unsigned char head[4];

		memset(&f[n], 0, sizeof(f[n]));
		f[n].fd = VG_NOFILE;
		for (j = 0; j < 2 && f[n].fd == VG_NOFILE; j++)
		{
			if (offer[i].path[j])
			{
				f[n].fd = vg_DLN_OpenFile(offer[i].path[j]);
			}
		}
		/* A link to a pk3 is fine, many admins have one. But whatever is
		 * behind the name has to be an ordinary file that starts like one. */
		if (f[n].fd != VG_NOFILE)
		{
			f[n].size = vg_DLN_FileSize(f[n].fd, f[n].id);
			if (vg_DL_NameOk(offer[i].name) && f[n].size > 0
			    && vg_DL_IsZip(head, vg_DLN_ReadAt(f[n].fd, head, 4, 0)))
			{
				strcpy(f[n].name, offer[i].name);
				n++;
				continue;
			}
			vg_CloseFile(f[n].fd);
		}
		if (!bad[0])
		{
			strncpy(bad, offer[i].name, (size_t)badSize - 1);
			bad[badSize - 1] = '\0';
		}
	}
	vg_Lock(&s_lock);
	for (i = 0; s_in.newFiles && i < s_in.files; i++)
	{
		vg_CloseFile(s_in.file[i].fd);       /* a newer list, before the last one was taken */
	}
	memcpy(s_in.file, f, (size_t)n * sizeof(f[0]));
	s_in.files    = n;
	s_in.newFiles = 1;
	vg_Unlock(&s_lock);
	return n;
}

void vg_DLN_Limits(const vg_dlLimits_t *lim)
{
	vg_Lock(&s_lock);
	s_in.lim       = *lim;
	s_in.newLimits = 1;
	vg_Unlock(&s_lock);
}

void vg_DLN_Stats(vg_dlStats_t *out)
{
	if (!s_running)
	{
		memset(out, 0, sizeof(*out));
		return;
	}
	vg_Lock(&s_lock);
	*out = s_out.st;
	vg_Unlock(&s_lock);
}

int vg_DLN_Log(char *line, int size)
{
	int got = 0;

	if (!s_lockReady || size < 2)
	{
		return 0;
	}
	vg_Lock(&s_lock);
	if (s_out.lineCount > 0)
	{
		strncpy(line, s_out.line[s_out.lineFirst], (size_t)size - 1);
		line[size - 1]  = '\0';
		s_out.lineFirst = (s_out.lineFirst + 1) % VG_DL_LINES;
		s_out.lineCount--;
		got = 1;
	}
	else if (s_out.lost && size >= 64)
	{
		sprintf(line, "(%d more)", s_out.lost);
		s_out.lost = 0;
		got        = 1;
	}
	vg_Unlock(&s_lock);
	return got;
}

unsigned int vg_DLN_OwnIp(void)
{
	struct sockaddr_in a;
	vg_dlLen_t         len = sizeof(a);
	unsigned int       ip  = 0;
	vg_dlSock_t        s;

	vg_DLN_Wsa();
	s = socket(AF_INET, SOCK_DGRAM, 0);
	if (s == VG_NOSOCK)
	{
		return 0;
	}
	/* "Connecting" a UDP socket only looks up the route. The address is from
	 * the block reserved for documentation and belongs to nobody. */
	memset(&a, 0, sizeof(a));
	a.sin_family      = AF_INET;
	a.sin_addr.s_addr = htonl(0xC6336401u);   /* 198.51.100.1 */
	a.sin_port        = htons(9);
	if (connect(s, (struct sockaddr *)&a, sizeof(a)) == 0 && getsockname(s, (struct sockaddr *)&a, &len) == 0)
	{
		ip = ntohl(a.sin_addr.s_addr);
	}
	vg_CloseSock(s);
	return ip;
}
