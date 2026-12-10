/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * vg_banlist_keys.h — the ROOT public keys every VanguardMod server trusts
 * for the signed global VanguardMod ban list (vg_banlist.h).
 *
 * WHAT: Ed25519 PUBLIC keys only. The matching private keys were
 * generated offline with the key tool and never leave
 * the key owner's machine; they are not in this repository and never
 * will be. A list is accepted only if its banlist key is certified
 * (keycert) by one of the keys below.
 *
 * WHY AN ARRAY: root key rotation. To replace a root key, a release
 * first ships the successor NEXT to the current key (both trusted);
 * once that release is widespread, the website switches its keycert to
 * the new root, and a later release drops the old entry. A server
 * that has not updated keeps working throughout.
 *
 * Production builds trust exactly these keys. Test keys are NEVER
 * added here: the unit test passes its own test root to VG_Bl_Parse,
 * and the optional test cvar vg_banlist_testroot exists only in builds
 * configured with -DVG_BANLIST_TEST_ROOT=ON (vg_banlist_game.c), which
 * the release workflows never set.
 *
 * Included by exactly one file (vg_banlist_game.c), so the static
 * table below exists once per module.
 */

#ifndef VANGUARD_GAME_VG_BANLIST_KEYS_H
#define VANGUARD_GAME_VG_BANLIST_KEYS_H

#include "vg_banlist.h"   /* vg_bl_rootkey_t */

static const vg_bl_rootkey_t vg_bl_rootKeys[] =
{
	/* vg-root-1, generated 2026-12-05.
	 * base64: QLx6pHTS0uxmt0QVnfTm02R72KwrKi2GTEubTCrImFg=
	 * keyid (first 8 bytes of SHA-256): b441dc9adce1a5f3 */
	{
		"vg-root-1",
		{
			0x40, 0xbc, 0x7a, 0xa4, 0x74, 0xd2, 0xd2, 0xec, 0x66, 0xb7, 0x44, 0x15, 0x9d, 0xf4, 0xe6, 0xd3,
			0x64, 0x7b, 0xd8, 0xac, 0x2b, 0x2a, 0x2d, 0x86, 0x4c, 0x4b, 0x9b, 0x4c, 0x2a, 0xc8, 0x98, 0x58
		}
	}
};

#define VG_BL_NUM_ROOTKEYS ((int)(sizeof(vg_bl_rootKeys) / sizeof(vg_bl_rootKeys[0])))

#endif /* VANGUARD_GAME_VG_BANLIST_KEYS_H */
