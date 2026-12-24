/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/* service.c - runs the download service the way the game does: from a library
 * that is loaded, unloaded and loaded again ("map change"). Driven by
 * test_service.py over stdin:
 *   swap MS   map change that takes MS milliseconds
 *   limits RATE RATECLIENT MAX MAXIP
 *   offer NAME PATH ...   | stats | log | off | quit
 * argv: library port rate rateClient max maxIp [name path]... */

#include "g_vg_download_net.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static struct
{
	void *h;
	int (*start)(unsigned int, int, const vg_dlLimits_t *, char *, int);
	void (*stop)(int, int, int);
	int (*left)(int *, int *, int);
	int (*offer)(const vg_dlOffer_t *, int, char *, int);
	void (*limits)(const vg_dlLimits_t *);
	void (*stats)(vg_dlStats_t *);
	int (*log)(char *, int);
} l;

static const char *lib;
static int        port;
static vg_dlLimits_t lim;
static vg_dlOffer_t  files[64];
static int           nfiles;

static void *sym(const char *n)
{
	void *p = dlsym(l.h, n);

	if (!p)
	{
		puts(dlerror());
		exit(2);
	}
	return p;
}

static void load(void)
{
	char err[200] = "", bad[VG_DL_NAME];
	int  seen, susp, was;

	l.h = dlopen(lib, RTLD_NOW);
	if (!l.h)
	{
		puts(dlerror());
		exit(2);
	}
	*(void **)&l.start  = sym("vg_DLN_Start");
	*(void **)&l.stop   = sym("vg_DLN_Stop");
	*(void **)&l.left   = sym("vg_DLN_Left");
	*(void **)&l.offer  = sym("vg_DLN_Offer");
	*(void **)&l.limits = sym("vg_DLN_Limits");
	*(void **)&l.stats  = sym("vg_DLN_Stats");
	*(void **)&l.log    = sym("vg_DLN_Log");
	was = l.left(&seen, &susp, 0);
	if (!l.start(0x7f000001u, port, &lim, err, sizeof(err)))
	{
		printf("start failed: %s\n", err);
		fflush(stdout);
		return;
	}
	printf("started left=%d seen=%d suspended=%d offered=%d", was, seen, susp, l.offer(files, nfiles, bad, sizeof(bad)));
	printf(" bad=%s\n", bad);
	fflush(stdout);
}

static void nap(int ms)
{
	struct timespec t;

	t.tv_sec  = ms / 1000;
	t.tv_nsec = ms % 1000 * 1000000L;
	nanosleep(&t, NULL);
}

int main(int argc, char **argv)
{
	static char         line[65536];
	static vg_dlStats_t st;
	char                text[256];
	int                 i;

	lib            = argv[1];
	port           = atoi(argv[2]);
	lim.rate       = atoi(argv[3]);
	lim.rateClient = atoi(argv[4]);
	lim.max        = atoi(argv[5]);
	lim.maxIp      = atoi(argv[6]);
	for (i = 7; i + 1 < argc; i += 2)
	{
		files[nfiles].name      = argv[i];
		files[nfiles++].path[0] = argv[i + 1];
	}
	load();
	while (fgets(line, sizeof(line), stdin))
	{
		line[strcspn(line, "\n")] = 0;
		if (!strncmp(line, "swap ", 5))
		{
			l.stop(1, 1, 0);
			dlclose(l.h);
			if (dlopen(lib, RTLD_NOW | RTLD_NOLOAD))
			{
				puts("STILL LOADED");        /* then this test would prove nothing */
			}
			nap(atoi(line + 5));
			load();
		}
		else if (!strncmp(line, "limits ", 7))
		{
			sscanf(line + 7, "%d %d %d %d", &lim.rate, &lim.rateClient, &lim.max, &lim.maxIp);
			l.limits(&lim);
			puts("ok");
		}
		else if (!strncmp(line, "offer", 5))
		{
			static char copy[65536];
			char        *p, bad[VG_DL_NAME];

			strcpy(copy, line + 5);
			nfiles = 0;
			for (p = strtok(copy, " "); p; p = strtok(NULL, " "))
			{
				files[nfiles].name      = p;
				files[nfiles++].path[0] = strtok(NULL, " ");
			}
			printf("offered=%d", l.offer(files, nfiles, bad, sizeof(bad)));
			printf(" bad=%s\n", bad);
		}
		else if (!strcmp(line, "stats"))
		{
			l.stats(&st);
			printf("files=%d running=%d done=%u broken=%u refused=%u bytes=%.0f peers=%d\n", st.files, st.running, st.done, st.broken, st.refused, st.bytes, st.peers);
		}
		else if (!strcmp(line, "log"))
		{
			while (l.log(text, sizeof(text)))
			{
				printf("%s | ", text);
			}
			puts("");
		}
		else if (!strcmp(line, "off"))
		{
			l.stop(1, 0, 1);
			dlclose(l.h);
			l.h                 = dlopen(lib, RTLD_NOW);
			*(void **)&l.left = sym("vg_DLN_Left");
			{
				int a, b, c, d, e, was = l.left(&a, &b, 1);

				c = l.left(&d, &e, 1);
				printf("dropped %d seen=%d suspended=%d again=%d\n", was, a, b, c);
			}
			dlclose(l.h);
			load();
		}
		else if (!strcmp(line, "quit"))
		{
			break;
		}
		fflush(stdout);
	}
	l.stop(0, 0, 0);
	dlclose(l.h);
	return 0;
}
