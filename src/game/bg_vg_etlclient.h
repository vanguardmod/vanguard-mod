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
 * bg_vg_etlclient.h - SDK-free detection of an ET: Legacy CLIENT ENGINE
 * for cgame and ui (cg.etLegacyClient, uiInfo.etLegacyClient). Used by
 * MOD_CHECK_ETLEGACY in src/qcommon/q_shared.h, pinned by
 * tests/etlclient.
 *
 * The bug this replaces (found 2026-12-13)
 * ---------------------------------------
 * Upstream's MOD_CHECK_ETLEGACY compared the first 13 characters of the
 * engine cvar etVersion ("ET Legacy v2.86.2 linux-x86_64 Oct 11 2026")
 * with "ET Legacy " + the MOD's own version (ETLEGACY_VERSION). In
 * upstream the mod and the engine come from one version line, so those
 * 13 characters ("ET Legacy v2.") mean "an ET: Legacy 2.x engine".
 * VanguardMod numbers its releases itself (v0.x): the mod side read
 * "ET Legacy v0.2", never matched, and etLegacyClient stayed 0 for every
 * player. Every feature upstream gates on it therefore ran the vanilla
 * 2.60b fallback even on an ET: Legacy client (Unicode fonts, the demo
 * controls, the ETLEGACY menu define, the engine's window aspect,
 * cg_customFont1/2; list in docs/RELEASE_NOTES.md).
 *
 * How it decides now
 * ------------------
 * 1. etVersion is parsed on its own, never against the mod version:
 *    "ET Legacy v<major>.<minor>[.<patch>][-<commits>-g<hash>] <platform>
 *    <date>" (src/qcommon/version.c: PRODUCT_LABEL " " ETL_BUILD_VERSION
 *    " " CPUSTRING " " __DATE__). The label is compared case-sensitively,
 *    like the engine's own Com_ParseUA (common.c). Vanilla 2.60b has no
 *    etVersion cvar at all (the read gives ""), other engines use other
 *    labels: anything that does not parse is "not ET: Legacy" (0).
 * 2. Major version 2 only - the same family upstream's "ET Legacy v2."
 *    accepted. A future ET: Legacy 3.x is unknown: it keeps the vanilla
 *    path (which every ET: Legacy engine supports for 2.60b mods) until
 *    someone has tested it and moves VG_ETL_NEXT_MAJOR.
 * 3. At least VG_ETL_MIN_CLIENT (2.77.0). Why 2.77: it is the first
 *    release whose engine hands the cgame / ui the 9-digit version
 *    integer this file decodes (cmake VERSION_INT, see below); 2.75 and
 *    2.76 passed "275" / "276". Upstream's version gates compare that
 *    integer (UI_AdjustedMenuCommand's 282010335 = 2.82.1 commit 335),
 *    so an older engine cannot be graded and stays on the fallback it
 *    had before this fix. 2.77 is from 2021; current clients are 2.83+.
 * 4. Cross-check with the engine's VM argument (CG_INIT / UI_INIT pass
 *    ETLEGACY_VERSION_INT, cl_cgame.c / cl_ui.c): its major.minor must
 *    equal the parsed one. Why: vanilla 2.60b passes fewer VM arguments,
 *    the rest are garbage (upstream's note in q_shared.h), and a player
 *    can create an etVersion cvar by hand on any engine ("set etVersion
 *    ..."). Only a real ET: Legacy engine delivers a matching string AND
 *    a matching integer, so an ETL-only path (demo info pointer, the
 *    extended font struct) is never taken on a 2.60b client. Patch and
 *    commit are not compared: cmake packs an "rc1" tag into the patch
 *    field of the integer, the string keeps it as text.
 *
 * Result: the engine's own version integer (upstream's meaning of
 * etLegacyClient: "0 (vanilla client) or a version integer", compared by
 * IS_FUNC_SUPPORTED() and UI_AdjustedMenuCommand()), or 0.
 *
 * The integer format
 * ------------------
 * ETLEGACY_VERSION_INT is decimal: major, minor (2 digits), patch
 * (2 digits), commits since the tag (4 digits) - cmake/ETLVersion.cmake
 * VERSION_INT. 2.86.2 = 286020000, 2.83.2-45-gabc = 283020045. Not to
 * be mixed up with q_shared.h's ETL_VERSION() macro, which is a
 * bit-packed form only the engine's Com_ParseUA uses.
 *
 * SDK-free (no q_shared.h): C90, compiled into cgame and ui (and, by
 * qagame's glob over every src/game C file, unused into qagame), so
 * tests/etlclient can build it alone with -std=c90 -pedantic -Werror,
 * 64 and 32 bit.
 */

#ifndef BG_VG_ETLCLIENT_H
#define BG_VG_ETLCLIENT_H

/* the decimal ETLEGACY_VERSION_INT packing (cmake VERSION_INT) */
#define VG_ETL_VERSION_INT(major, minor, patch, commit) \
	((major) * 100000000 + (minor) * 1000000 + (patch) * 10000 + (commit))

/* one minor version step in that packing: x / VG_ETL_MINOR_UNIT is
 * major * 100 + minor, the part the cross-check compares */
#define VG_ETL_MINOR_UNIT 1000000

/* oldest engine graded as ET: Legacy (point 3 above) */
#define VG_ETL_MIN_CLIENT VG_ETL_VERSION_INT(2, 77, 0, 0)

/* first engine version NOT graded any more (point 2 above) */
#define VG_ETL_NEXT_MAJOR VG_ETL_VERSION_INT(3, 0, 0, 0)

/**
 * @brief Decode the version in an etVersion string.
 * @param[in] etVersion the engine cvar etVersion (may be NULL or "")
 * @return the version in the ETLEGACY_VERSION_INT packing, or 0 when the
 * string is not "ET Legacy [v]<major>.<minor>..." or a number is out of
 * its field (major 0..20 so the result fits an int, minor and patch
 * 0..99). Commits above 9999 are clamped to 9999 (the field's width).
 * Text after the numbers ("rc1", "-dirty", the platform) is ignored. No
 * family or minimum check: that is BG_VG_EtlClientVersion's job.
 */
int BG_VG_EtlParseVersion(const char *etVersion);

/**
 * @brief The value for cg.etLegacyClient / uiInfo.etLegacyClient.
 * @param[in] etVersion the engine cvar etVersion
 * @param[in] clientVersion the CG_INIT / UI_INIT argument (garbage on
 * vanilla 2.60b)
 * @return clientVersion when the client engine is ET: Legacy 2.x, at
 * least VG_ETL_MIN_CLIENT, and clientVersion agrees with the string on
 * major.minor; else 0. Rules and reasons: file header.
 */
int BG_VG_EtlClientVersion(const char *etVersion, int clientVersion);

#endif /* BG_VG_ETLCLIENT_H */
