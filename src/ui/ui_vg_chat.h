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
 * ui_vg_chat.h - the keyboard side of the redesigned chat input (chat
 * makeover, docs/CHAT.md).
 *
 * Why split between ui and cgame: messagemode is a ui menu
 * (ingame_messagemode.menu) - only a ui edit field gets the typed
 * characters, cursor keys, clipboard and the overstrike mode. The new
 * look, however, must sit where the HUD editor put the chat and use the
 * chat's channel colours, which only the cgame knows. So the menu keeps
 * an INVISIBLE edit field (item name "vgChatInput") and this file:
 *
 *   - publishes the field's cursor and limit in the cvar
 *     ui_vgchat_cursor ("<cursor> <maxChars>"); the cgame reads the text
 *     from the edit buffer ui_textfield_temp and draws input bar, text
 *     and cursor (src/cgame/cg_vg_chat.c, CG_VgChat_DrawTyping);
 *   - handles the keys the new view adds: TAB (channel, or @name
 *     completion), UP / DOWN (sent-message history), PGUP / PGDN (filter
 *     tab of the C window).
 *
 * Compiled into the ui only (the hooks in ui_menuitem.c are #ifdef UIDLL:
 * that file is shared with the cgame's HUD menus).
 */

#ifndef VANGUARD_UI_UI_VG_CHAT_H
#define VANGUARD_UI_UI_VG_CHAT_H

#include "ui_shared.h"

/**
 * @brief Item_TextField_Paint hook: for the chat input, publish cursor
 * and limit and return qtrue (nothing is painted: the cgame draws).
 * Every other edit field: qfalse.
 */
qboolean UI_VgChat_Paint(itemDef_t *item);

/**
 * @brief Item_TextField_HandleKey hook: the chat input's own keys.
 * Returns qtrue when the key was used here (the stock handling is
 * skipped), qfalse for every other key (typing, cursor, ENTER, ESC).
 */
qboolean UI_VgChat_Key(itemDef_t *item, int key);

/**
 * @brief "uiScript vgChat open|sent" of ingame_messagemode.menu. open:
 * start at the line being written (history position, @name cycle).
 * sent: remember the line for UP. Why a script and not the ENTER key in
 * UI_VgChat_Key: the menu's onEnter runs before the item sees the key
 * (Menu_HandleKey), so the edit field never gets ENTER.
 */
void UI_VgChat_Script(char **args);

/**
 * @brief Live preview of the chat text size on the CHAT options page
 * (ownerdraw UI_VG_IG_CHATPREVIEW, Options -> View -> CHAT): two sample
 * messages in the look of cg_vgChatStyle at the size of
 * cg_vgChatFontScale, redrawn every frame, so moving the slider shows
 * the new size at once. Why in the ui: in game the options window
 * covers the chat, and in the main menu no cgame runs. The sizes are
 * the cgame's (cg_vg_chat.c) at the HUD editor's chat scale 100 %.
 * Returns qfalse for every other ownerdraw.
 */
qboolean UI_VgChat_OwnerDraw(int ownerDraw, float x, float y, float w, float h);

#endif /* VANGUARD_UI_UI_VG_CHAT_H */
