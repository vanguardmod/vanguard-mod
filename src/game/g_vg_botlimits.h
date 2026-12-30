/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * g_vg_botlimits.h - hooks of g_vg_botlimits.c (vg_bot_max_*). They only
 * ever touch bots, and nothing at all while no limit is set.
 */
#ifndef VANGUARD_GAME_G_VG_BOTLIMITS_H
#define VANGUARD_GAME_G_VG_BOTLIMITS_H

#include "g_vg_botlimits_core.h"

/** @brief Register the cvars (G_InitGame). */
void vg_BotLimits_Init(void);

/** @brief The limits as they are now, VG_BL_COUNT values. */
void vg_BotLimits_Get(int *limits);

/** @brief Write one limit to its cvar (-1 = no limit). */
void vg_BotLimits_Set(int index, int value);

/** @brief ClientSpawn, before the chosen class and weapon become real. */
void vg_BotLimits_Spawn(gentity_t *ent);

/** @brief Omni-bot has chosen a class or weapon for a later spawn. */
void vg_BotLimits_Choice(gentity_t *ent);

/**
 * @brief Omni-bot has just asked for another primary weapon
 *        (ET_MSG_PICKWEAPON) and it is written into the session.
 * @param oldWeapon the bot's weapon before
 * @return qtrue if a limit refuses it: the choice is taken back, and the
 *         bot must not die for it
 */
qboolean vg_BotLimits_PickRefused(gentity_t *ent, int oldWeapon);

#endif /* VANGUARD_GAME_G_VG_BOTLIMITS_H */
