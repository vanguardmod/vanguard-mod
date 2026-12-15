/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * test_vg_etlclient.c - pins the ET: Legacy client engine detection
 * (src/game/bg_vg_etlclient.c) that sets cg.etLegacyClient and
 * uiInfo.etLegacyClient. Why each rule exists: bg_vg_etlclient.h.
 *
 * What is pinned and why:
 *   - real etVersion strings of ET: Legacy 2.83 and 2.86.2 (release and
 *     git snapshot forms) are detected and give the engine's own
 *     integer: the bug was that NO ETL client was ever detected;
 *   - vanilla 2.60b ("" - it has no etVersion cvar - and its "version"
 *     text), ETPro-like and other engines' strings are not ET: Legacy:
 *     an ETL-only path on such a client reads garbage (demo info
 *     pointer, extended font struct);
 *   - a hand-made etVersion on a 2.60b client (garbage VM argument) is
 *     rejected by the cross-check;
 *   - ETL older than 2.77 (3-digit version integer) and an untested
 *     major (3.x) keep the vanilla fallback;
 *   - garbage, empty and NULL never crash and give 0;
 *   - the integer layout matches cmake's VERSION_INT, which upstream's
 *     gates compare (UI_AdjustedMenuCommand's 282010335).
 */

#include <stdio.h>
#include <string.h>

#include "bg_vg_etlclient.h"

static int s_pass, s_fail;

static void check_int(int got, int want, const char *what)
{
	if (got == want)
	{
		s_pass++;
		printf("ok   %s\n", what);
	}
	else
	{
		s_fail++;
		printf("FAIL %s: got %d, want %d\n", what, got, want);
	}
}

/* parse + detect in one line of the table below */
typedef struct
{
	const char *etVersion;
	int        clientVersion;    /* the VM argument the engine passes */
	int        parsed;           /* BG_VG_EtlParseVersion */
	int        detected;         /* BG_VG_EtlClientVersion */
	const char *what;
} etlCase_t;

static const etlCase_t cases[] =
{
	/* real ET: Legacy clients (src/qcommon/version.c: PRODUCT_LABEL " "
	 * ETL_BUILD_VERSION " " CPUSTRING " " __DATE__) */
	{ "ET Legacy v2.86.2 linux-x86_64 Oct 11 2026",       286020000, 286020000, 286020000, "ETL 2.86.2 linux x86_64 (the rig client)"   },
	{ "ET Legacy v2.86.2 win-x86 Oct 11 2026",            286020000, 286020000, 286020000, "ETL 2.86.2 win x86"                         },
	{ "ET Legacy v2.86.2 macos-aarch64 Oct 11 2026",      286020000, 286020000, 286020000, "ETL 2.86.2 macOS"                           },
	{ "ET Legacy v2.83.2 linux-x86_64 Dec  7 2024",       283020000, 283020000, 283020000, "ETL 2.83.2 (two blanks in __DATE__)"        },
	{ "ET Legacy v2.83.0 linux-i386 Jan  5 2025",         283000000, 283000000, 283000000, "ETL 2.83.0 i386"                            },
	{ "ET Legacy v2.83.2-45-g1a2b3c4 linux-x86_64 Feb  1 2025", 283020045, 283020045, 283020045, "ETL 2.83.2 snapshot, 45 commits"         },
	{ "ET Legacy v2.86.2-1-gabcdef0 linux-x86_64 Nov  1 2026",  286020001, 286020001, 286020001, "ETL 2.86.2 snapshot, 1 commit"           },
	{ "ET Legacy v2.82.1-335-gdeadbee linux-x86_64 Mar  3 2024", 282010335, 282010335, 282010335, "ETL 2.82.1-335 (UI menu renumbering edge)" },
	{ "ET Legacy v2.80rc1 linux-x86_64 Jan  1 2022",      280010000, 280000000, 280010000, "ETL 2.80rc1 (cmake packs rc1 as the patch)"  },
	{ "ET Legacy v2.77 linux-x86_64 Jan  1 2021",         277000000, 277000000, 277000000, "ETL 2.77 (oldest graded)"                   },
	{ "ET Legacy 2.83-dirty linux-x86_64 Dec  7 2024",    283020000, 283000000, 283020000, "ETL built without git (no 'v', -dirty)"     },
	{ "ET Legacy v2.86.2-123456-gabc linux-x86_64 x",     286029999, 286029999, 286029999, "commits clamp to the 4-digit field"         },
	{ "ET Legacy v2.86.2-12345-gabc linux-x86_64 x",      286029999, 286029999, 286029999, "commits clamp: 5 digits"                    },
	{ "ET Legacy v2.86.2-9999-gabc linux-x86_64 x",       286029999, 286029999, 286029999, "commits: 9999 is the last exact value"      },
	{ "ET Legacy v2.86.2-12 linux-x86_64 x",              286020000, 286020000, 286020000, "lone -12 without -g<hash> is no commit count" },

	/* ET: Legacy, but not graded: older integer format or untested major */
	{ "ET Legacy v2.76 linux-x86_64 Jan  1 2020",         276,       276000000, 0,         "ETL 2.76 (3-digit VM integer)"              },
	{ "ET Legacy v2.75 linux-x86_64 Jan  1 2019",         275,       275000000, 0,         "ETL 2.75"                                   },
	{ "ET Legacy v2.76 linux-x86_64 Jan  1 2020",         276000000, 276000000, 0,         "ETL 2.76 even with a 9-digit integer"       },
	{ "ET Legacy v3.0.0 linux-x86_64 Jan  1 2030",        300000000, 300000000, 0,         "ETL 3.0 (untested major)"                   },
	{ "ET Legacy v0.7.2.3-3-g236916d linux-x86_64 Dec  4 2026", 7020003, 7020000, 0,       "engine built from the VanguardMod tree"     },

	/* the VM argument disagrees: garbage from a 2.60b engine or a spoof */
	{ "ET Legacy v2.86.2 linux-x86_64 Oct 11 2026",       0,         286020000, 0,         "ETL string, VM argument 0"                  },
	{ "ET Legacy v2.86.2 linux-x86_64 Oct 11 2026",       -1,        286020000, 0,         "ETL string, VM argument -1"                 },
	{ "ET Legacy v2.86.2 linux-x86_64 Oct 11 2026",       134513152, 286020000, 0,         "hand-made etVersion on 2.60b (garbage arg)" },
	{ "ET Legacy v2.86.2 linux-x86_64 Oct 11 2026",       285000000, 286020000, 0,         "VM argument names another minor"            },
	{ "ET Legacy v2.86.2 linux-x86_64 Oct 11 2026",       2860200,   286020000, 0,         "VM argument in the wrong packing"           },

	/* vanilla 2.60b and other engines */
	{ "",                                                 286020000, 0,         0,         "2.60b: no etVersion cvar (empty read)"      },
	{ "ET 2.60b linux-i386 May  8 2006",                  286020000, 0,         0,         "2.60b version text"                         },
	{ "ET 2.60d OSX-universal JAN 20 2007",               286020000, 0,         0,         "2.60d macOS version text"                   },
	{ "ETPro 3.2.6 linux-i386 May  8 2006",               286020000, 0,         0,         "ETPro-like text"                            },
	{ "etpro v2.86.2",                                    286020000, 0,         0,         "ETPro-like text with an ETL number"         },
	{ "ETe v2.86.2 linux-x86_64",                         286020000, 0,         0,         "other engine label"                         },
	{ "ET: Legacy v2.86.2 linux-x86_64",                  286020000, 0,         0,         "label with a colon"                         },
	{ "et legacy v2.86.2 linux-x86_64",                   286020000, 0,         0,         "label in lower case (engine: case-sensitive)" },
	{ " ET Legacy v2.86.2 linux-x86_64",                  286020000, 0,         0,         "leading blank"                              },
	{ "ETLegacy v2.86.2 linux-x86_64",                    286020000, 0,         0,         "label without the blank"                    },

	/* garbage */
	{ "ET Legacy",                                        286020000, 0,         0,         "label only"                                 },
	{ "ET Legacy ",                                       286020000, 0,         0,         "label and blank only"                       },
	{ "ET Legacy v",                                      286020000, 0,         0,         "no number"                                  },
	{ "ET Legacy v2",                                     286020000, 0,         0,         "major only"                                 },
	{ "ET Legacy v2.",                                    286020000, 0,         0,         "no minor"                                   },
	{ "ET Legacy v.86.2",                                 286020000, 0,         0,         "no major"                                   },
	{ "ET Legacy vX.Y.Z",                                 286020000, 0,         0,         "letters"                                    },
	{ "ET Legacy v123.4.5",                               286020000, 0,         0,         "3-digit major"                              },
	{ "ET Legacy v21.0",                                  286020000, 0,         0,         "major beyond the int range margin"          },
	{ "ET Legacy v2.123",                                 286020000, 0,         0,         "3-digit minor"                              },
	{ "ET Legacy v2.86.123",                              286020000, 0,         0,         "3-digit patch"                              },
	{ "ET Legacy v-2.86",                                 286020000, 0,         0,         "negative"                                   },
	{ "ET Legacy v2,86,2",                                286020000, 0,         0,         "commas"                                     },
	{ "\xff\xfe\x01garbage",                              286020000, 0,         0,         "binary garbage"                             },
};

int main(void)
{
	char   what[160];
	char   longStr[512];
	size_t i;

	for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		sprintf(what, "parse:  %s", cases[i].what);
		check_int(BG_VG_EtlParseVersion(cases[i].etVersion), cases[i].parsed, what);
		sprintf(what, "detect: %s", cases[i].what);
		check_int(BG_VG_EtlClientVersion(cases[i].etVersion, cases[i].clientVersion), cases[i].detected, what);
	}

	/* NULL never crashes (the cvar read always gives a string, but the
	 * helper is public) */
	check_int(BG_VG_EtlParseVersion(NULL), 0, "parse:  NULL");
	check_int(BG_VG_EtlClientVersion(NULL, 286020000), 0, "detect: NULL");

	/* a long string (the engine buffer is 128 bytes, MAX_CVAR_VALUE_STRING
	 * 256): only the leading version word counts */
	memset(longStr, 'x', sizeof(longStr) - 1);
	longStr[sizeof(longStr) - 1] = '\0';
	memcpy(longStr, "ET Legacy v2.86.2 ", 18);
	check_int(BG_VG_EtlClientVersion(longStr, 286020000), 286020000, "detect: long string after the version");

	/* the packing is cmake's VERSION_INT, which upstream's gates use */
	check_int(VG_ETL_VERSION_INT(2, 86, 2, 0), 286020000, "packing: 2.86.2");
	check_int(VG_ETL_VERSION_INT(2, 82, 1, 335), 282010335, "packing: UI_AdjustedMenuCommand's 282010335");
	check_int(VG_ETL_MIN_CLIENT, 277000000, "minimum: 2.77.0");

	/* the gates that follow from a detected 2.86.2 (ui_main.c, q_unicode.h) */
	check_int(BG_VG_EtlClientVersion("ET Legacy v2.86.2 linux-x86_64 Oct 11 2026", 286020000) > 282010335, 1,
	          "gate: 2.86.2 passes menu 16 through (new menu numbering)");
	check_int(BG_VG_EtlClientVersion("ET Legacy v2.86.2 linux-x86_64 Oct 11 2026", 286020000) >= 273, 1,
	          "gate: 2.86.2 gets Unicode fonts (UNICODE_SUPPORT_VERSION 273)");
	check_int(BG_VG_EtlClientVersion("ET 2.60b linux-i386 May  8 2006", 0) >= 273, 0,
	          "gate: 2.60b gets vanilla fonts");

	printf("%d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
