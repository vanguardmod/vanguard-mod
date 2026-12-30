/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * g_vg_botlimits_core.h - the decisions of the bot limits (vg_bot_max_*):
 * how many bots of a team may play a class or carry a weapon. No SDK
 * types, so tests/botlimits can check them. Glue: g_vg_botlimits.c.
 */
#ifndef VANGUARD_GAME_G_VG_BOTLIMITS_CORE_H
#define VANGUARD_GAME_G_VG_BOTLIMITS_CORE_H

/* The limits. The classes come first and in the order of the game's PC_*
 * numbers, so a class number is its own index. The order is also the one
 * of "!bot limit all ..." and of the vgadm_botlim line: append only. */
enum
{
	VG_BL_SOLDIER = 0,
	VG_BL_MEDIC,
	VG_BL_ENGINEER,
	VG_BL_FIELDOPS,
	VG_BL_COVERTOPS,
	VG_BL_CLASSES,                    /* number of classes               */
	VG_BL_PANZER = VG_BL_CLASSES,     /* Panzerfaust and Bazooka         */
	VG_BL_FLAMER,
	VG_BL_MG,                         /* MG 42 and Browning              */
	VG_BL_MORTAR,
	VG_BL_RIFLE,                      /* engineer's rifle with grenades  */
	VG_BL_SNIPER,                     /* scoped K43 and Garand           */
	VG_BL_FG42,
	VG_BL_COUNT
};

#define VG_BL_NOLIMIT  -1             /* stock                           */
#define VG_BL_MAX      32             /* more bots than this per team do
                                       * not fit on a server             */

/** @brief A cvar's text as a limit: empty, no number or below 0 = no limit. */
int vg_BotLimits_Parse(const char *text);

/** @brief 1 if one more bot fits: count = the OTHER bots of the team that have it. */
int vg_BotLimits_Free(int limit, int count);

/**
 * @brief The class a bot may really play.
 *
 * The wanted one while it has room; otherwise the class with the fewest
 * bots among those with room (at a tie: engineer, medic, field ops, covert
 * ops, soldier - what a team needs most). If there are more bots than
 * places, no bot is left out: the class that is exceeded least, but never
 * one with limit 0 unless all are 0 (then the wanted class).
 *
 * @param limits the limits of the classes (at least VG_BL_CLASSES values)
 * @param counts the other bots of the team per class
 * @param want   class 0..VG_BL_CLASSES-1
 */
int vg_BotLimits_PickClass(const int *limits, const int *counts, int want);

#endif /* VANGUARD_GAME_G_VG_BOTLIMITS_CORE_H */
