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
 * cg_vg_chat.h - the redesigned in-game chat (chat makeover, owner
 * approved 2026-12-07; docs/CHAT.md).
 *
 * Why a module of its own: the stock chat (CG_AddToTeamChat /
 * CG_DrawTeamInfo) keeps only pre-formatted, pre-wrapped text lines, so
 * it cannot tell the channel, the sender's team / class or the time of a
 * line - exactly what the new looks show (channel badge, coloured bar,
 * HH:MM, class letter, name in team colour). This module keeps its own
 * small history of whole messages WITH that metadata and draws it in one
 * of three selectable looks (cg_vgChatStyle, owner: "man soll es
 * einstellen koennen"):
 *
 *   0 classic  the stock ETLegacy lines (CG_DrawTeamInfo, untouched)
 *   1 A rows   every message its own dark row fading to the right,
 *              coloured left bar, channel badge, time, class letter
 *   2 B minimal text with shadow, thin colour bar, small badge (default)
 *   3 C window one chat window with ALL / TEAM / FIRETEAM / ADMIN tabs
 *
 * The stock history is still filled (debriefing chat, classic look), so
 * nothing that reads it changes. The typing view (messagemode) is drawn
 * here too: the ui menu ingame_messagemode.menu only owns the keyboard
 * (an invisible edit field, src/ui/ui_vg_chat.c) and publishes the
 * cursor; channel tabs, input bar, counter and key hints are cgame.
 */

#ifndef VANGUARD_CGAME_CG_VG_CHAT_H
#define VANGUARD_CGAME_CG_VG_CHAT_H

#include "cg_local.h"

/* channel of a message: decides badge text, colours and the tab of the
 * C window it shows under. ADMIN = VanguardMod admin system lines (the
 * server marks them, g_vg_admin.c), SERVER = every other line without a
 * player (console say, game messages, HQ voice lines). */
typedef enum
{
	VG_CHAT_ALL = 0,
	VG_CHAT_TEAM,
	VG_CHAT_FIRETEAM,
	VG_CHAT_ADMIN,
	VG_CHAT_SERVER,
	VG_CHAT_CHANNELS
} vg_chatChannel_t;

/* the look values of cg_vgChatStyle / cg_vgChatStyleTyping */
#define VG_CHATSTYLE_CLASSIC 0
#define VG_CHATSTYLE_ROWS    1
#define VG_CHATSTYLE_MINIMAL 2
#define VG_CHATSTYLE_WINDOW  3

/**
 * @brief Describe the NEXT line that reaches CG_AddToTeamChat: the
 * call sites in cg_servercmds.c know the channel, sender, location and
 * the bare message text; CG_AddToTeamChat only gets the formatted line.
 * text without the "name: " prefix; loc may be NULL or "".
 */
void CG_VgChat_Hint(int channel, int clientNum, const char *loc, const char *text, qboolean mention);

/**
 * @brief The message part of a player's "chat" line. The server sends
 * "^7NAME^7: ^2text" (G_Say); this returns the part after the name and
 * its ": ", or the whole line when it does not look like that.
 */
const char *CG_VgChat_AfterName(const char *line, int clientNum);

/**
 * @brief Store a chat line (called first thing in CG_AddToTeamChat, so
 * every path that shows a chat line - also the HUD editor's sample
 * lines - lands here). Uses the hint of CG_VgChat_Hint when one is
 * pending, else keeps the whole line as text of an ALL (player) or
 * SERVER (clientNum -1) message.
 */
void CG_VgChat_Capture(const char *str, int clientNum);

/**
 * @brief Draw the chat for the HUD component "chat" (called from
 * CG_DrawTeamInfo). Returns qfalse when the classic look is selected:
 * the caller then draws the stock lines.
 */
qboolean CG_VgChat_DrawHud(hudComponent_t *comp);

/**
 * @brief Draw the typing view (history, channel tabs, input bar, key
 * hints) while the messagemode menu is open. Called from CG_Draw2D on
 * every path (also with cg_draw2D 0 and at the intermission), because
 * the input must stay visible while a player types.
 */
void CG_VgChat_DrawTyping(void);

/**
 * @brief qtrue while the messagemode menu is open (ui sets
 * ui_vgchat_open and owns the keyboard).
 */
qboolean CG_VgChat_Typing(void);

/**
 * @brief The player's chat text size cg_vgChatFontScale, clamped to
 * 0.75..2.0. A factor on the HUD editor's chat scale (both multiply).
 */
float CG_VgChat_FontScale(void);

/**
 * @brief A copy of the HUD component "chat" for the classic look at the
 * player's text size: scale times cg_vgChatFontScale, the box grown
 * upwards (bottom fixed) and wider by the same factor, so the stock code
 * keeps the same number of lines and characters per line. Used by every
 * place that sizes the stock lines (CG_DrawTeamInfo, the typing view's
 * classic history and CG_AddToTeamChat's wrapping), so storing and
 * drawing always agree on the line count (the stock history is a ring
 * indexed modulo that count).
 */
void CG_VgChat_ClassicComp(const hudComponent_t *in, hudComponent_t *out);

/**
 * @brief /vg_chatchannel [next|all|team|fireteam]: the channel of the
 * message being typed (cg_messageType). TAB in the typing view runs
 * "vg_chatchannel next"; fireteam only when the player is in one.
 */
void CG_VgChat_Channel_f(void);

/**
 * @brief /vg_chattab [next|prev|all|team|fireteam|admin]: the filter
 * tab of the C window (cg_vgChatTab). PGUP / PGDN while typing.
 */
void CG_VgChat_Tab_f(void);

#endif /* VANGUARD_CGAME_CG_VG_CHAT_H */
