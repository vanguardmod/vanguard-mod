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
 * uipool_host.c - a tiny headless "engine" that loads a built ui module
 * (ui.mp.<arch>.so), runs its real UI_Init - which parses EVERY menu
 * file through the engine's own precompiler (src/botlib/l_precomp.c,
 * linked in here) - and prints everything the ui prints.
 *
 * Why it exists (v0.19.1 hotfix): v0.19.0's redesigned menus overflowed
 * the 4 MB ui memory pool of 32-bit builds ("UI_Alloc: Failure. UI out
 * of memory!", the 32-bit Windows client closed itself after joining a
 * server). All our rigs are 64-bit, so nobody saw it. With this host
 * the ui can be initialised for ANY architecture the build machine can
 * run (x86_64 and, with -m32, i386 - the same pool size and nearly the
 * same struct sizes as win-x86) without a renderer, a display or game
 * assets, in well under a second. tests/uipool/run_tests.sh parses the
 * "VanguardMod: ui memory pool ..." line (UI_MemoryReport, ui_shared.c)
 * and fails above 75 %.
 *
 * Usage: uipool_host <ui.so> <root> [<root>...]
 *   Files are looked up in the roots in order (the repo's etmain/ is
 *   enough: it holds ui/*.menu, ui/menus.txt and gameinfo.txt). Writes
 *   go nowhere. The engine side is stubbed: no shaders, fonts, sounds,
 *   keys, servers - only cvars, files, the precompiler and the console
 *   command "ui_report" (vmMain(UI_CONSOLE_COMMAND) after init, so also
 *   OLD ui builds without UI_MemoryReport print their pool usage).
 *   Environment (v0.25.0-dev4, the i18n load check): UIPOOL_LANG sets
 *   cl_lang before UI_Init, UIPOOL_CMD runs one more console command
 *   after "ui_report". UIPOOL_CLIENT=etl makes the host an ET: Legacy
 *   2.86.2 client (etVersion + version integer), anything else a 2.60b
 *   client (see main()).
 *   Exit status: 0 ui initialised, 2 the ui called trap_Error,
 *   3 load / setup problems.
 */

#include <dlfcn.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../../src/qcommon/q_shared.h"
#include "../../src/renderercommon/tr_types.h"
#include "../../src/ui/ui_public.h"
#include "../../src/botlib/botlib.h"
#include "../../src/botlib/l_precomp.h"

/* ---- what l_precomp.c / l_script.c / q_shared.c need from an engine --- */

botlib_import_t botimport;

void *GetMemory(size_t size)
{
	void *p = malloc(size ? size : 1);

	if (!p)
	{
		fprintf(stderr, "uipool_host: out of host memory\n");
		exit(3);
	}
	return p;
}

void *GetClearedMemory(size_t size)
{
	void *p = GetMemory(size);

	memset(p, 0, size ? size : 1);
	return p;
}

void FreeMemory(void *ptr)
{
	free(ptr);
}

void QDECL Com_Printf(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vprintf(fmt, ap);
	va_end(ap);
}

void QDECL Com_DPrintf(const char *fmt, ...)
{
	(void)fmt;
}

void QDECL Com_Error(int code, const char *fmt, ...)
{
	va_list ap;

	(void)code;
	va_start(ap, fmt);
	fputs("uipool_host: Com_Error: ", stdout);
	vprintf(fmt, ap);
	va_end(ap);
	fputs("\n", stdout);
	exit(3);
}

/* ---- files --------------------------------------------------------- */

#define MAX_ROOTS 8
#define MAX_FILES 64

static const char *roots[MAX_ROOTS];
static int        numRoots;
static FILE       *files[MAX_FILES];

/* refuse ".." and absolute paths: the menus only use relative qpaths */
static FILE *OpenInRoots(const char *qpath, long *len)
{
	char path[1024];
	int  i;

	if (!qpath || !*qpath || qpath[0] == '/' || strstr(qpath, ".."))
	{
		return NULL;
	}
	for (i = 0; i < numRoots; i++)
	{
		FILE *f;

		snprintf(path, sizeof(path), "%s/%s", roots[i], qpath);
		f = fopen(path, "rb");
		if (f)
		{
			fseek(f, 0, SEEK_END);
			*len = ftell(f);
			fseek(f, 0, SEEK_SET);
			return f;
		}
	}
	return NULL;
}

static int FS_FOpen(const char *qpath, fileHandle_t *handle, fsMode_t mode)
{
	long len = -1;
	FILE *f;
	int  i;

	if (handle)
	{
		*handle = 0;
	}
	if (mode != FS_READ)
	{
		return -1;   /* writes go nowhere: the test must not touch the tree */
	}
	f = OpenInRoots(qpath, &len);
	if (!f)
	{
		return -1;
	}
	if (!handle)   /* "does it exist / how long": engine semantics */
	{
		fclose(f);
		return (int)len;
	}
	for (i = 1; i < MAX_FILES; i++)
	{
		if (!files[i])
		{
			files[i] = f;
			*handle  = i;
			return (int)len;
		}
	}
	fclose(f);
	return -1;
}

static int FS_Rd(void *buf, int len, fileHandle_t h)
{
	if (h < 1 || h >= MAX_FILES || !files[h] || len <= 0)
	{
		return 0;
	}
	return (int)fread(buf, 1, (size_t)len, files[h]);
}

static void FS_Close(fileHandle_t h)
{
	if (h >= 1 && h < MAX_FILES && files[h])
	{
		fclose(files[h]);
		files[h] = NULL;
	}
}

/* names (no path) of the files in <root>/<dir> ending in ext, '\0'-separated */
static int FS_List(const char *dir, const char *ext, char *buf, int size)
{
	int  r, n = 0, used = 0;
	char path[1024];

	if (size > 0)
	{
		buf[0] = '\0';
	}
	if (!dir || strstr(dir, ".."))
	{
		return 0;
	}
	for (r = 0; r < numRoots; r++)
	{
		DIR           *d;
		struct dirent *e;

		snprintf(path, sizeof(path), "%s/%s", roots[r], dir);
		d = opendir(path);
		if (!d)
		{
			continue;
		}
		while ((e = readdir(d)) != NULL)
		{
			size_t nl = strlen(e->d_name), el = ext ? strlen(ext) : 0;

			if (e->d_name[0] == '.' || (el && (nl < el || strcmp(e->d_name + nl - el, ext))))
			{
				continue;
			}
			if (used + (int)nl + 1 >= size)
			{
				break;
			}
			memcpy(buf + used, e->d_name, nl + 1);
			used += (int)nl + 1;
			n++;
		}
		closedir(d);
	}
	return n;
}

static void QDECL BotPrint(int type, char *fmt, ...)
{
	va_list ap;

	(void)type;
	va_start(ap, fmt);
	vprintf(fmt, ap);
	va_end(ap);
}

/* ---- cvars --------------------------------------------------------- */

#define MAX_HOST_CVARS 2048

typedef struct
{
	char name[MAX_CVAR_VALUE_STRING];
	char value[MAX_CVAR_VALUE_STRING];
	int  modified;
} hostCvar_t;

static hostCvar_t cvars[MAX_HOST_CVARS];
static int        numCvars;

static hostCvar_t *CvarFind(const char *name, const char *def)
{
	int i;

	if (!name)
	{
		return NULL;
	}
	for (i = 0; i < numCvars; i++)
	{
		if (!Q_stricmp(cvars[i].name, name))
		{
			return &cvars[i];
		}
	}
	if (!def || numCvars >= MAX_HOST_CVARS)
	{
		return NULL;
	}
	Q_strncpyz(cvars[numCvars].name, name, sizeof(cvars[0].name));
	Q_strncpyz(cvars[numCvars].value, def, sizeof(cvars[0].value));
	return &cvars[numCvars++];
}

static void CvarFill(vmCvar_t *vc, hostCvar_t *c)
{
	if (!vc || !c)
	{
		return;
	}
	vc->handle            = (cvarHandle_t)(c - cvars);
	vc->modificationCount = c->modified;
	vc->value             = (float)atof(c->value);
	vc->integer           = atoi(c->value);
	Q_strncpyz(vc->string, c->value, sizeof(vc->string));
}

static void CvarSet(const char *name, const char *value)
{
	hostCvar_t *c = CvarFind(name, value ? value : "");

	if (c && value)
	{
		Q_strncpyz(c->value, value, sizeof(c->value));
		c->modified++;
	}
}

static void CopyOut(char *dst, int size, const char *src)
{
	if (dst && size > 0)
	{
		Q_strncpyz(dst, src ? src : "", size);
	}
}

/* ---- the syscall entry the ui gets in dllEntry ------------------------ */

static const char *consoleCmd = "";
static int        errors;

static intptr_t QDECL HostSyscall(intptr_t cmd, ...)
{
	intptr_t a[13];
	va_list  ap;
	int      i;

	va_start(ap, cmd);
	for (i = 1; i < 13; i++)
	{
		a[i] = va_arg(ap, intptr_t);
	}
	va_end(ap);

#define ARG_P(n) ((void *)a[n])
#define ARG_S(n) ((const char *)a[n])

	switch (cmd)
	{
	case UI_ERROR:
		printf("uipool_host: trap_Error: %s\n", ARG_S(1));
		errors++;
		exit(2);
	case UI_PRINT:
		fputs(ARG_S(1), stdout);
		return 0;
	case UI_MILLISECONDS:
	{
		struct timespec ts;

		clock_gettime(CLOCK_MONOTONIC, &ts);
		return (intptr_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
	}
	case UI_CVAR_REGISTER:
	{
		hostCvar_t *c = CvarFind(ARG_S(2), ARG_S(3) ? ARG_S(3) : "");

		CvarFill((vmCvar_t *)ARG_P(1), c);
		return 0;
	}
	case UI_CVAR_UPDATE:
	{
		vmCvar_t *vc = (vmCvar_t *)ARG_P(1);

		if (vc && vc->handle >= 0 && vc->handle < numCvars)
		{
			CvarFill(vc, &cvars[vc->handle]);
		}
		return 0;
	}
	case UI_CVAR_SET:
		CvarSet(ARG_S(1), ARG_S(2));
		return 0;
	case UI_CVAR_SETVALUE:
	{
		floatint_t fi;
		char       buf[64];

		fi.i = (int)a[2];
		snprintf(buf, sizeof(buf), "%g", (double)fi.f);
		CvarSet(ARG_S(1), buf);
		return 0;
	}
	case UI_CVAR_CREATE:
		CvarFind(ARG_S(1), ARG_S(2) ? ARG_S(2) : "");
		return 0;
	case UI_CVAR_RESET:
		return 0;
	case UI_CVAR_VARIABLEVALUE:
	{
		hostCvar_t *c = CvarFind(ARG_S(1), NULL);
		floatint_t fi;

		fi.f = c ? (float)atof(c->value) : 0.f;
		return fi.i;
	}
	case UI_CVAR_VARIABLESTRINGBUFFER:
	case UI_CVAR_LATCHEDVARIABLESTRINGBUFFER:
	{
		hostCvar_t *c = CvarFind(ARG_S(1), NULL);

		CopyOut((char *)ARG_P(2), (int)a[3], c ? c->value : "");
		return 0;
	}
	case UI_CVAR_INFOSTRINGBUFFER:
		CopyOut((char *)ARG_P(2), (int)a[3], "");
		return 0;
	case UI_ARGC:
		return consoleCmd[0] ? 1 : 0;
	case UI_ARGV:
		CopyOut((char *)ARG_P(2), (int)a[3], a[1] == 0 ? consoleCmd : "");
		return 0;
	case UI_FS_FOPENFILE:
		return FS_FOpen(ARG_S(1), (fileHandle_t *)ARG_P(2), (fsMode_t)a[3]);
	case UI_FS_READ:
		FS_Rd(ARG_P(1), (int)a[2], (fileHandle_t)a[3]);
		return 0;
	case UI_FS_FCLOSEFILE:
		FS_Close((fileHandle_t)a[1]);
		return 0;
	case UI_FS_GETFILELIST:
		return FS_List(ARG_S(1), ARG_S(2), (char *)ARG_P(3), (int)a[4]);
	case UI_R_REGISTERMODEL:
	case UI_R_REGISTERSKIN:
	case UI_R_REGISTERSHADERNOMIP:
	case UI_S_REGISTERSOUND:
		return 1;   /* a valid-looking handle: menus only store it */
	case UI_KEY_KEYNUMTOSTRINGBUF:
	case UI_KEY_GETBINDINGBUF:
		CopyOut((char *)ARG_P(2), (int)a[3], "");
		return 0;
	case UI_KEY_BINDINGTOKEYS:
		if (ARG_P(2))
		{
			*(int *)ARG_P(2) = -1;
		}
		if (ARG_P(3))
		{
			*(int *)ARG_P(3) = -1;
		}
		return 0;
	case UI_GETCLIPBOARDDATA:
		CopyOut((char *)ARG_P(1), (int)a[2], "");
		return 0;
	case UI_GETGLCONFIG:
	{
		glconfig_t *gl = (glconfig_t *)ARG_P(1);

		memset(gl, 0, sizeof(*gl));
		gl->vidWidth     = 1280;
		gl->vidHeight    = 720;
		gl->windowAspect = 1280.f / 720.f;
		return 0;
	}
	case UI_GETCLIENTSTATE:
	{
		uiClientState_t *cs = (uiClientState_t *)ARG_P(1);

		memset(cs, 0, sizeof(*cs));
		cs->connState = CA_DISCONNECTED;
		return 0;
	}
	case UI_GETCONFIGSTRING:
		CopyOut((char *)ARG_P(2), (int)a[3], "");
		return 0;
	case UI_LAN_GETSERVERADDRESSSTRING:
	case UI_LAN_GETSERVERINFO:
		CopyOut((char *)ARG_P(3), (int)a[4], "");
		return 0;
	case UI_MEMORY_REMAINING:
		return 64 * 1024 * 1024;
	case UI_PC_ADD_GLOBAL_DEFINE:
		return PC_AddGlobalDefine(ARG_S(1));
	case UI_PC_REMOVE_ALL_GLOBAL_DEFINES:
		PC_RemoveAllGlobalDefines();
		return 0;
	case UI_PC_LOAD_SOURCE:
		return PC_LoadSourceHandle(ARG_S(1));
	case UI_PC_FREE_SOURCE:
		return PC_FreeSourceHandle((int)a[1]);
	case UI_PC_READ_TOKEN:
		return PC_ReadTokenHandle((int)a[1], (pc_token_t *)ARG_P(2));
	case UI_PC_SOURCE_FILE_AND_LINE:
		return PC_SourceFileAndLine((int)a[1], (char *)ARG_P(2), (int *)ARG_P(3));
	case UI_PC_UNREAD_TOKEN:
		PC_UnreadLastTokenHandle((int)a[1]);
		return 0;
	case UI_REAL_TIME:
		if (ARG_P(1))
		{
			memset(ARG_P(1), 0, sizeof(qtime_t));
		}
		return 0;
	case UI_CL_TRANSLATE_STRING:
		CopyOut((char *)ARG_P(2), MAX_STRING_CHARS, ARG_S(1));
		return 0;
	case UI_GETHUNKDATA:
		if (ARG_P(1))
		{
			*(int *)ARG_P(1) = 0;
		}
		if (ARG_P(2))
		{
			*(int *)ARG_P(2) = 0;
		}
		return 0;
	case UI_TRAP_GETVALUE:
		return 0;   /* no engine extensions: the ui must cope (old engines) */
	default:
		return 0;   /* drawing, sound, keys, servers: nothing to do headless */
	}
}

typedef void (*dllEntry_t)(intptr_t (QDECL *syscall)(intptr_t, ...));
typedef intptr_t (*vmMain_t)(intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t,
                             intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t);

int main(int argc, char **argv)
{
	void       *lib;
	dllEntry_t entry;
	vmMain_t   vmMain;
	int        i;

	if (argc < 3)
	{
		fprintf(stderr, "usage: %s <ui.so> <root> [<root>...]\n", argv[0]);
		return 3;
	}
	for (i = 2; i < argc && numRoots < MAX_ROOTS; i++)
	{
		roots[numRoots++] = argv[i];
	}
	setvbuf(stdout, NULL, _IOLBF, 0);

	botimport.Print         = BotPrint;
	botimport.FS_FOpenFile  = FS_FOpen;
	botimport.FS_Read       = FS_Rd;
	botimport.FS_FCloseFile = FS_Close;

	lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
	if (!lib)
	{
		fprintf(stderr, "uipool_host: dlopen: %s\n", dlerror());
		return 3;
	}
	*(void **)&entry  = dlsym(lib, "dllEntry");
	*(void **)&vmMain = dlsym(lib, "vmMain");
	if (!entry || !vmMain)
	{
		fprintf(stderr, "uipool_host: dllEntry / vmMain missing\n");
		return 3;
	}
	/* v0.25.0-dev4, the i18n load check of run_tests.sh: UIPOOL_LANG
	 * presets cl_lang (the ui reads it latched, like the engine's
	 * profile language), so UI_Init loads locale/mod/<lang>.po from the
	 * roots through the ui's own catalogue code (src/qcommon/i18n.c,
	 * compiled into the ui with MODLIB=1) - exactly what a player's
	 * client does. */
	{
		const char *lang = getenv("UIPOOL_LANG");

		if (lang && *lang)
		{
			CvarFind("cl_lang", lang);
		}
	}
	entry(HostSyscall);
	if (vmMain(UI_GETAPIVERSION, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) != UI_API_VERSION)
	{
		fprintf(stderr, "uipool_host: ui API version mismatch\n");
		return 3;
	}
	/* Which client engine the ui sees (v0.25.0-dev4, UIPOOL_CLIENT):
	 * since the etLegacyClient fix (src/game/bg_vg_etlclient.h) an
	 * ET: Legacy client parses the menus WITH the ETLEGACY define (more
	 * items: language and window-mode combos, replay chips, ...) and a
	 * 2.60b client without it. Before the fix every client took the
	 * 2.60b path, so only that one was ever measured; run_tests.sh now
	 * runs both and both must fit the pool.
	 *   etl     - like CL_InitUI of ET: Legacy 2.86.2: not in-game, the
	 *             etVersion cvar and the engine's version integer
	 *             (286020000; the 2860200 this host passed before was
	 *             not the engine's packing).
	 *   vanilla - 2.60b: no etVersion cvar, no ETL arguments. */
	{
		const char *client = getenv("UIPOOL_CLIENT");
		int        etl     = client && !strcmp(client, "etl");

		if (etl)
		{
			CvarSet("etVersion", "ET Legacy v2.86.2 linux-x86_64 Oct 11 2026");
		}
		vmMain(UI_INIT, 0, etl ? 1 : 0, etl ? 286020000 : 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
		/* proof that the ui took the intended path: it registers
		 * cg_customFont1 only for an ET: Legacy client (UI_Init) */
		printf("uipool_host: client %s, ui detected ET: Legacy: %s\n", etl ? "etl" : "vanilla",
		       CvarFind("cg_customFont1", NULL) ? "yes" : "no");
	}
	consoleCmd = "ui_report";
	vmMain(UI_CONSOLE_COMMAND, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
	/* v0.25.0-dev4: one more console command (UIPOOL_CMD), e.g.
	 * "vg_adminmenu": not connected, it prints a translated sentence,
	 * which shows whether the catalogue was loaded. */
	{
		const char *extra = getenv("UIPOOL_CMD");

		if (extra && *extra)
		{
			consoleCmd = extra;
			vmMain(UI_CONSOLE_COMMAND, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
		}
	}
	printf("uipool_host: ui initialised (%d-bit host)\n", (int)(sizeof(void *) * 8));
	return errors ? 2 : 0;
}
