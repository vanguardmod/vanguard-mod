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
 * bg_vg_etlclient.c - ET: Legacy client engine detection for cgame and
 * ui. What and why: bg_vg_etlclient.h.
 */

#include <string.h>

#include "bg_vg_etlclient.h"

/* PRODUCT_LABEL (q_shared.h) plus the blank before the version word.
 * Spelled out because this file is SDK-free; tests/etlclient pins it
 * against the real etVersion strings of 2.83 and 2.86.2. */
#define VG_ETL_LABEL     "ET Legacy "
#define VG_ETL_LABEL_LEN ((int)sizeof(VG_ETL_LABEL) - 1)

/* largest major that still fits an int in the packing (21 * 10^8 would
 * too, 22 * 10^8 not; 20 leaves a margin and is far beyond any engine) */
#define VG_ETL_MAX_MAJOR 20

/* the commits field of the packing is 4 digits wide */
#define VG_ETL_MAX_COMMIT 9999

static int vg_EtlIsDigit(char c)
{
	/* no <ctype.h>: isdigit() is locale-dependent and takes an int that
	 * must be an unsigned char value - a plain range check is neither */
	return c >= '0' && c <= '9';
}

/**
 * @brief Read an unsigned decimal number of 1..maxDigits digits at *p.
 * @return 1 and the value in *out, *p moved past the digits; 0 when
 * there is no digit or more than maxDigits (then *p is undefined for
 * the caller, which gives up anyway).
 */
static int vg_EtlNumber(const char **p, int maxDigits, int *out)
{
	int n = 0;
	int v = 0;

	while (vg_EtlIsDigit(**p))
	{
		if (n == maxDigits)
		{
			return 0;   /* "v123.4", "v2.860": not a version we know */
		}
		v = v * 10 + (**p - '0');
		(*p)++;
		n++;
	}
	*out = v;
	return n > 0;
}

int BG_VG_EtlParseVersion(const char *etVersion)
{
	const char *p;
	int        major;
	int        minor;
	int        patch  = 0;
	int        commit = 0;

	if (!etVersion || strncmp(etVersion, VG_ETL_LABEL, VG_ETL_LABEL_LEN) != 0)
	{
		return 0;   /* vanilla 2.60b (""), other engines, NULL */
	}
	p = etVersion + VG_ETL_LABEL_LEN;

	/* every git-tagged build writes "v2.86.2"; an engine built without
	 * git metadata writes the bare number ("2.83-dirty", see the header
	 * of cg_vg_loading.c). Both are real engines; the VM-argument
	 * cross-check in BG_VG_EtlClientVersion vouches for either. */
	if (*p == 'v')
	{
		p++;
	}

	/* major '.' minor are required: "v2" alone or "v.86" is no version */
	if (!vg_EtlNumber(&p, 2, &major) || major > VG_ETL_MAX_MAJOR || *p != '.')
	{
		return 0;
	}
	p++;
	if (!vg_EtlNumber(&p, 2, &minor))
	{
		return 0;
	}

	/* optional ".patch" (release tags have it since 2.78.0) */
	if (*p == '.' && vg_EtlIsDigit(p[1]))
	{
		p++;
		if (!vg_EtlNumber(&p, 2, &patch))
		{
			return 0;   /* "v2.86.123" */
		}
	}

	/* optional git describe suffix "-<commits>-g<hash>": the commits
	 * count only when the second '-' follows, exactly like the regex in
	 * cmake/ETLVersion.cmake; "-dirty" or a lone "-12" give 0. The count
	 * saturates instead of overflowing: a far-off dev snapshot is still
	 * that version's family. */
	if (p[0] == '-' && vg_EtlIsDigit(p[1]))
	{
		const char *q = p + 1;
		int        c  = 0;

		while (vg_EtlIsDigit(*q))
		{
			c = (c >= VG_ETL_MAX_COMMIT) ? VG_ETL_MAX_COMMIT : c * 10 + (*q - '0');
			q++;
		}
		if (*q == '-')
		{
			commit = (c > VG_ETL_MAX_COMMIT) ? VG_ETL_MAX_COMMIT : c;
		}
	}

	/* the rest of the word ("rc1", "-dirty") and the platform / date
	 * after it carry nothing the gates need */
	return VG_ETL_VERSION_INT(major, minor, patch, commit);
}

int BG_VG_EtlClientVersion(const char *etVersion, int clientVersion)
{
	const int parsed = BG_VG_EtlParseVersion(etVersion);

	/* not ET: Legacy, older than the 9-digit integer, or a major we have
	 * not tested (bg_vg_etlclient.h, points 1 to 3) */
	if (parsed < VG_ETL_MIN_CLIENT || parsed >= VG_ETL_NEXT_MAJOR)
	{
		return 0;
	}

	/* point 4: the engine's own integer must name the same major.minor.
	 * A negative garbage value can never equal the positive quotient. */
	if (clientVersion / VG_ETL_MINOR_UNIT != parsed / VG_ETL_MINOR_UNIT)
	{
		return 0;
	}

	return clientVersion;
}
