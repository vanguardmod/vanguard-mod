/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 wahke
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */
/**
 * @file g_vg_botstate.h
 * @brief Crash-safe copy of the Omni-bot settings a game mode saved in
 *        its CVAR_TEMP (vg_hns_botstate, vg_zombie_botstate, ...) and
 *        the hand-over of those settings between modes; see
 *        g_vg_botstate.c for why.
 */

#ifndef VANGUARD_GAME_G_VG_BOTSTATE_H
#define VANGUARD_GAME_G_VG_BOTSTATE_H

/**
 * @brief Mirror the mode's saved bot state ("" = nothing saved) into
 *        vgstate/botstate_<mode>_<port>.txt. Call at every change of
 *        the CVAR_TEMP.
 */
void vg_BotState_Save(const char *mode, const char *value);

/**
 * @brief At cvar registration: if the CVAR_TEMP is empty (fresh server
 *        process) but the file holds a value, the previous process
 *        died while the mode managed Omni-bot - put the value back into
 *        cvarName so the mode restores the operator's settings.
 * @param current the CVAR_TEMP's value right after registering it
 */
void vg_BotState_Recover(const char *mode, const char *cvarName, const char *current);

/**
 * @brief The "balancing off while the mode runs" bookkeeping of 1v1
 *        Duel, Zombie and One in the Chamber (v0.22.0, shared instead of
 *        copied). Omni-bot's own team balancing ("bot balanceteams 1")
 *        keeps sending "team" commands to even the teams out; a mode
 *        whose teams do not matter (free-for-all, a duel) refuses them
 *        during a round, so every balance check would be one refused
 *        team command per bot, or a bot moved at the wrong moment.
 *        want 1: save Omni-bot's balanceteams value in cvarName (a
 *        CVAR_TEMP the mode registered, mirrored by vg_BotState_Save)
 *        and switch balancing off, once. want 0 while a value is
 *        saved: restore it and forget it. Logs
 *        "<logTag>: bots saved balance=N" / "... bots restore balance=N".
 *        Call at most about once a second (it reads Omni-bot's state).
 */
/*        Switching from one of these modes straight to another hands the
 *        saved value over ("... saved balance=N (taken over from <mode>)"),
 *        see the note in g_vg_botstate.c. Zombie uses it too since
 *        v0.22.0.
 */
void vg_BotState_ManageBalance(const char *mode, const char *cvarName, int want, const char *logTag);

/**
 * @brief For the modes with the "<want> <minbots> <maxbots> <balance>"
 *        bookkeeping, Hide 'n Seek and Trickjump (v0.22.0): when they
 *        start managing the bots, take over what another mode still
 *        holds (its state is cleared) or what a restore queued moments
 *        ago, instead of reading Omni-bot's current values (the ones the
 *        other mode set). Call it after reading Omni-bot: it overwrites
 *        only the values it has. See the hand-over note in
 *        g_vg_botstate.c, also for the bot counts of a mode that had
 *        kicked the bots.
 * @param cvarName   the caller's own CVAR_TEMP (skipped)
 * @param takerKicks 1 when the caller kicks the bots itself (its want 0)
 * @param fromMode   receives the mode name, "" for a queued restore
 * @return 1 when something was taken over, 0 = keep the values read
 */
int vg_BotState_TakeOverCounts(const char *cvarName, int takerKicks, int *minBots, int *maxBots, int *balance,
                               const char **fromMode);

/**
 * @brief A mode queued its restore ("bot minbots / maxbots /
 *        balanceteams"): remember the values for a mode that starts in
 *        the same moment (Omni-bot still reports the old ones until the
 *        commands run). -2 = a value the restore left alone.
 */
void vg_BotState_NoteRestore(int minBots, int maxBots, int balance);

/**
 * @brief True once per game init; lastLevel is the caller's own memory
 *        (start it with -1). Omni-bot reads its omni-bot.cfg again at
 *        every game init, so a mode that manages the bots has to repeat
 *        its commands then (reason in g_vg_botstate.c).
 */
qboolean vg_BotState_NewLevel(int *lastLevel);

#endif /* VANGUARD_GAME_G_VG_BOTSTATE_H */
