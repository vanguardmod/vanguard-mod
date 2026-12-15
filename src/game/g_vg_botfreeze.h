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
 * g_vg_botfreeze.h — bot freeze (cvar vg_bot_freeze), the game glue.
 *
 * A TEST / PRACTICE switch: frozen bots stand still, hold fire and/or
 * keep their view, as targets for aim tests. Off by default; changed by
 * rcon ("set vg_bot_freeze 3"), "!bot freeze ..." (permission bot) or
 * the admin menu's BOT FREEZE page. Every change is announced to all
 * players (English / German) and written to the server log. The
 * decisions are in the SDK-free g_vg_botfreeze_core.{c,h}; this file
 * connects them to the engine. Design: docs/ADMIN.md "Bot freeze".
 *
 * Qagame only (needs gentity_t / usercmd_t): include after g_local.h.
 */

#ifndef VANGUARD_GAME_G_VG_BOTFREEZE_H
#define VANGUARD_GAME_G_VG_BOTFREEZE_H

/**
 * @brief Map start (G_InitGame): forget every bot's frozen view (slots
 *        and lives start over) and take the cvar's value as the current
 *        state without announcing it again. A freeze that is still on
 *        from the last map goes into the server log once, so a log of
 *        a test session says from the first line that bots were frozen.
 */
void vg_BotFreeze_Init(void);

/**
 * @brief Every server frame, after G_UpdateCvars: notices a change of
 *        vg_bot_freeze from any source (rcon, server.cfg, a vote script),
 *        writes a clamped value back, and announces + logs the change.
 */
void vg_BotFreeze_Frame(void);

/**
 * @brief The mask in force right now (0..7). Read by !bot status and the
 *        BOTS / BOT FREEZE admin pages (vgadm_bot).
 */
int vg_BotFreeze_Mask(void);

/**
 * @brief Set the mask from the admin system (!bot freeze, the admin
 *        page): sets the cvar, applies it at once and announces "... by
 *        <who>" and logs it, so the frame watcher does not announce the
 *        same change a second time without the name.
 * @param mask  0..7 (clamped)
 * @param who   the admin's name as the admin system shows it
 */
void vg_BotFreeze_Set(int mask, const char *who);

/**
 * @brief Filter a bot's command before the game runs it (ClientThink,
 *        right after trap_GetUsercmd). Does nothing for humans and while
 *        vg_bot_freeze is 0. May set the bot's view, cancel a pending
 *        shot and dismount it (see vg_BotFreeze_Filter).
 */
void vg_BotFreeze_Usercmd(gentity_t *ent, usercmd_t *cmd);

/**
 * @brief qtrue if g_inactivity must treat this client as active: a
 *        living bot that the freeze keeps from moving or shooting.
 */
qboolean vg_BotFreeze_ClientActive(gclient_t *client);

/**
 * @brief 1 if a client command Omni-bot issues for this bot is dropped
 *        (its "kill" when it thinks a frozen bot is stuck). Called from
 *        the Omni-bot glue (BotCommand), C linkage.
 */
int vg_BotFreeze_BotCommand(gentity_t *bot, const char *cmd);

#endif /* VANGUARD_GAME_G_VG_BOTFREEZE_H */
