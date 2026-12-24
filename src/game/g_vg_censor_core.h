/*
 * SPDX-License-Identifier: GPL-3.0-or-later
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
 * g_vg_censor_core.h - the word filter's matching, without engine types
 * (unit test: tests/censor). Settings and penalties: g_vg_censor.c.
 *
 * An entry of the word list matches a whole word: "ass" hits "ass!" but
 * not "assassin". In an entry
 *     *   stands for any letters or none ("*ass*" hits "class" too),
 *     ?   for exactly one letter.
 *
 * With "tolerant" on, an entry also finds the usual disguises: other
 * symbols and digits for letters (a55, $hit), repeated letters (asss),
 * dots and dashes in between (a.s.s) and the word spelled out (a s s).
 *
 * Why not regular expressions: chat text comes from strangers, and a
 * backtracking engine can be made to hang the server with one line. Here
 * every entry is a small state machine whose states fit into one
 * integer. The work per line is at most starts x characters x entries,
 * whatever the text is; tests/censor measures the worst case.
 */

#ifndef VANGUARD_GAME_G_VG_CENSOR_CORE_H
#define VANGUARD_GAME_G_VG_CENSOR_CORE_H

#define VG_CEN_MAX_WORDS  128
#define VG_CEN_MAX_LEN    30       /* letters per entry: states 0..30 fit 32 bits */
#define VG_CEN_MAX_TEXT   256      /* longer text is not looked at beyond this    */

typedef struct
{
	int len;                             /* letters                          */
	unsigned int star;                   /* bit i: '*' before letter i       */
	unsigned char hasDigit;              /* the entry itself contains digits */
	unsigned char any[VG_CEN_MAX_LEN];   /* 1 = '?'                          */
	unsigned char ch[VG_CEN_MAX_LEN];    /* lower case                       */
	char word[VG_CEN_MAX_LEN * 2 + 2];   /* as written, for the log          */
} vg_cen_word_t;

typedef struct
{
	int count;
	int skipped;                         /* too long, too many, or only '*'  */
	vg_cen_word_t w[VG_CEN_MAX_WORDS];
} vg_cen_list_t;

/** @brief Read a comma-separated list. Colour codes in it are ignored. */
void vg_Cen_Parse(const char *text, vg_cen_list_t *out);

/**
 * @brief Replace every hit in text by '*' (in place, same length; colour
 *        codes stay).
 * @param bad   the words to find
 * @param allow words that are fine although an entry of bad hits them
 * @param first receives the first entry that hit, "" when none; may be NULL
 * @return number of hits
 */
int vg_Cen_Filter(char *text, const vg_cen_list_t *bad, const vg_cen_list_t *allow, int tolerant,
                  char *first, int firstSize);

/* vg_censor_penalty, a sum */
#define VG_CEN_KILL  1
#define VG_CEN_KICK  2     /* names only                              */
#define VG_CEN_GIB   4     /* like KILL, but no revive                */
#define VG_CEN_MUTE  8     /* for vg_censor_mutetime seconds          */
#define VG_CEN_XP    16    /* lose vg_censor_xp                       */
#define VG_CEN_BURN  32

/** The penalties that change the match: not on a cup server (vg_fun 0). */
#define VG_CEN_GAMEPLAY (VG_CEN_KILL | VG_CEN_GIB | VG_CEN_XP | VG_CEN_BURN)

#endif /* VANGUARD_GAME_G_VG_CENSOR_CORE_H */
