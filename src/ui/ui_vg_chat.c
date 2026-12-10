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
 * ui_vg_chat.c - keyboard side of the redesigned chat input. Why the
 * work is split between ui and cgame: ui_vg_chat.h. User guide:
 * docs/CHAT.md.
 */

#include "ui_local.h"
#include "ui_vg_chat.h"

/* the item name of the invisible edit field in ingame_messagemode.menu */
#define VG_CHAT_ITEM     "vgChatInput"

/* sent messages kept for UP / DOWN. The ui module lives for the whole
 * session (unlike the cgame, which restarts every map), so the history
 * survives map changes, like a shell history. */
#define VG_CHAT_HIST     16
#define VG_CHAT_LINE     512

static char vg_chatHist[VG_CHAT_HIST][VG_CHAT_LINE];
static int  vg_chatHistCount;               /* lines ever stored */
static int  vg_chatHistPos = -1;            /* -1 = the line being written, 0 = newest sent, ... */
static char vg_chatDraft[VG_CHAT_LINE];     /* the unsent line, back on DOWN past the newest */

/* @name completion: what the last TAB completed, so the next TAB on the
 * same word moves on to the next matching player */
static char vg_chatMentionNeedle[64];
static char vg_chatMentionDone[64];
static int  vg_chatMentionIndex = -1;

/**
 * @brief Is this item the chat input?
 */
static qboolean UI_VgChat_IsInput(itemDef_t *item)
{
	return item && item->window.name && !Q_stricmp(item->window.name, VG_CHAT_ITEM);
}

qboolean UI_VgChat_Paint(itemDef_t *item)
{
	static int     lastCursor = -2, lastMax = -2;
	editFieldDef_t *edit;

	if (!UI_VgChat_IsInput(item))
	{
		return qfalse;
	}
	edit = (editFieldDef_t *)item->typeData;
	/* only on change: a cvar write per frame would be wasted, and the
	 * cgame reads the cvar every frame anyway */
	if (item->cursorPos != lastCursor || (edit && edit->maxChars != lastMax))
	{
		lastCursor = item->cursorPos;
		lastMax    = edit ? edit->maxChars : 0;
		DC->setCVar("ui_vgchat_cursor", va("%i %i", lastCursor, lastMax));
	}
	return qtrue;
}

/**
 * @brief Put a new text into the field being edited and the cursor to
 * the character position cursor (UTF-8 characters, like cursorPos).
 */
static void UI_VgChat_SetText(itemDef_t *item, const char *text, int cursor)
{
	editFieldDef_t *edit = (editFieldDef_t *)item->typeData;
	char           buf[VG_CHAT_LINE];
	int            len;

	Q_strncpyz(buf, text, sizeof(buf));
	/* respect the field's limit like typing would */
	if (edit && edit->maxChars > 0 && (int)Q_UTF8_Strlen(buf) > edit->maxChars)
	{
		buf[Q_UTF8_ByteOffset(buf, edit->maxChars)] = '\0';
	}
	len = (int)Q_UTF8_Strlen(buf);
	DC->setCVar(EDITFIELD_TEMP_CVAR, buf);
	item->cursorPos = (cursor < 0 || cursor > len) ? len : cursor;
	if (edit)
	{
		edit->paintOffset = 0;
	}
}

/**
 * @brief Remember a sent line (no empty lines, no direct repeats).
 */
static void UI_VgChat_Remember(const char *line)
{
	if (!line[0])
	{
		return;
	}
	if (vg_chatHistCount > 0 && !strcmp(vg_chatHist[(vg_chatHistCount - 1) % VG_CHAT_HIST], line))
	{
		return;
	}
	Q_strncpyz(vg_chatHist[vg_chatHistCount % VG_CHAT_HIST], line, VG_CHAT_LINE);
	vg_chatHistCount++;
}

/**
 * @brief UP (older = qtrue) / DOWN through the sent lines.
 */
static void UI_VgChat_History(itemDef_t *item, const char *current, qboolean older)
{
	int avail = MIN(vg_chatHistCount, VG_CHAT_HIST);

	if (!avail)
	{
		return;
	}
	if (older)
	{
		if (vg_chatHistPos < 0)
		{
			Q_strncpyz(vg_chatDraft, current, sizeof(vg_chatDraft));
		}
		if (vg_chatHistPos + 1 >= avail)
		{
			return;     /* already at the oldest */
		}
		vg_chatHistPos++;
	}
	else
	{
		if (vg_chatHistPos < 0)
		{
			return;
		}
		vg_chatHistPos--;
	}
	UI_VgChat_SetText(item, vg_chatHistPos < 0 ? vg_chatDraft :
	                  vg_chatHist[(vg_chatHistCount - 1 - vg_chatHistPos) % VG_CHAT_HIST], -1);
}

/**
 * @brief The colour-free name of player slot i, "" when the slot is free
 * (the player config strings, like the cgame reads them).
 */
static void UI_VgChat_PlayerName(int i, char *out, int size)
{
	char cs[MAX_INFO_STRING];

	out[0] = '\0';
	if (!DC->getConfigString(CS_PLAYERS + i, cs, sizeof(cs)) || !cs[0])
	{
		return;
	}
	Q_strncpyz(out, Info_ValueForKey(cs, "n"), size);
	Q_CleanStr(out);
}

/**
 * @brief TAB on a word "@part": complete it to "@Name" of the first
 * player (from the last completed one on: TAB again = next player) whose
 * name contains part. The receiver's chat marks a line with "@name"
 * (stock cg_teamChatMention). Returns qfalse when the word before the
 * cursor is no "@word" (then TAB switches the channel).
 */
static qboolean UI_VgChat_Mention(itemDef_t *item, const char *buf)
{
	int        cb    = Q_UTF8_ByteOffset(buf, item->cursorPos);
	int        start = cb;
	char       word[64];
	const char *needle;
	int        i, tries;

	while (start > 0 && buf[start - 1] != ' ')
	{
		start--;
	}
	if (buf[start] != '@' || cb - start < 2 || cb - start >= (int)sizeof(word))
	{
		return qfalse;
	}
	Q_strncpyz(word, buf + start + 1, cb - start);   /* without '@' */

	/* the same word again = the result of the last TAB: go on with the
	 * needle the player typed, from the next player */
	if (vg_chatMentionIndex >= 0 && !Q_stricmp(word, vg_chatMentionDone))
	{
		needle = vg_chatMentionNeedle;
	}
	else
	{
		Q_strncpyz(vg_chatMentionNeedle, word, sizeof(vg_chatMentionNeedle));
		vg_chatMentionIndex = -1;
		needle              = vg_chatMentionNeedle;
	}

	for (tries = 1; tries <= MAX_CLIENTS; tries++)
	{
		char name[64], lname[64], lneedle[64];

		i = (vg_chatMentionIndex + tries + MAX_CLIENTS) % MAX_CLIENTS;
		UI_VgChat_PlayerName(i, name, sizeof(name));
		if (!name[0])
		{
			continue;
		}
		Q_strncpyz(lname, name, sizeof(lname));
		Q_strncpyz(lneedle, needle, sizeof(lneedle));
		Q_strlwr(lname);
		Q_strlwr(lneedle);
		if (strstr(lname, lneedle))
		{
			char out[VG_CHAT_LINE];
			char pre[VG_CHAT_LINE];

			/* text before the word + "@Name", then the text after the
			 * cursor; the cursor lands behind the name */
			Q_strncpyz(pre, buf, start + 1);
			Q_strcat(pre, sizeof(pre), "@");
			Q_strcat(pre, sizeof(pre), name);
			Com_sprintf(out, sizeof(out), "%s%s", pre, buf + cb);
			vg_chatMentionIndex = i;
			Q_strncpyz(vg_chatMentionDone, name, sizeof(vg_chatMentionDone));
			UI_VgChat_SetText(item, out, (int)Q_UTF8_Strlen(pre));
			return qtrue;
		}
	}
	return qtrue;   /* an @word without a matching player: TAB does nothing */
}

qboolean UI_VgChat_Key(itemDef_t *item, int key)
{
	char buf[VG_CHAT_LINE];

	if (!UI_VgChat_IsInput(item) || (key & K_CHAR_FLAG))
	{
		return qfalse;  /* typed characters: the stock handling */
	}
	DC->getCVarString(EDITFIELD_TEMP_CVAR, buf, sizeof(buf));

	switch (key)
	{
	case K_TAB:
		/* "@part" + TAB completes a name; otherwise TAB is the channel
		 * (all -> team -> fireteam), decided by the cgame because only it
		 * knows the fireteams */
		if (!UI_VgChat_Mention(item, buf))
		{
			DC->executeText(EXEC_APPEND, "vg_chatchannel next\n");
		}
		return qtrue;
	case K_UPARROW:
	case K_KP_UPARROW:
		UI_VgChat_History(item, buf, qtrue);
		return qtrue;
	case K_DOWNARROW:
	case K_KP_DOWNARROW:
		UI_VgChat_History(item, buf, qfalse);
		return qtrue;
	case K_PGUP:
	case K_KP_PGUP:
		DC->executeText(EXEC_APPEND, "vg_chattab prev\n");
		return qtrue;
	case K_PGDN:
	case K_KP_PGDN:
		DC->executeText(EXEC_APPEND, "vg_chattab next\n");
		return qtrue;
	default:
		/* ENTER / ESC never get here: the menu's onEnter / onESC run
		 * first (UI_VgChat_Script "sent" / "open" do the bookkeeping) */
		return qfalse;
	}
}

void UI_VgChat_Script(char **args)
{
	const char *action = NULL;

	if (!String_Parse(args, &action) || !action)
	{
		return;
	}
	if (!Q_stricmp(action, "sent"))
	{
		char line[VG_CHAT_LINE];

		/* still in edit mode: the text is the edit buffer; else the cvar
		 * the field writes back to */
		if (g_editingField && g_editItem && UI_VgChat_IsInput(g_editItem))
		{
			DC->getCVarString(EDITFIELD_TEMP_CVAR, line, sizeof(line));
		}
		else
		{
			DC->getCVarString("cg_messageText", line, sizeof(line));
		}
		UI_VgChat_Remember(line);
	}
	/* "open" and "sent": the next typing starts at the new line */
	vg_chatHistPos      = -1;
	vg_chatMentionIndex = -1;
	vg_chatDraft[0]     = '\0';
}

/* ---- text size preview (Options -> View -> CHAT) -------------------- */

/* The same limits and default as the cgame (cg_vg_chat.c
 * CG_VgChat_FontScale, cg_cvars.c): the ui cannot call the cgame, and
 * in the main menu no cgame runs at all. */
#define VG_CHATPV_MIN     0.75f
#define VG_CHATPV_MAX     2.0f
#define VG_CHATPV_DEFAULT 1.25f

/* colours of the cgame's chat (cg_vg_chat.c, mockup chat-common.css):
 * ALL / TEAM badge text, border, fill and bar, team name colours, the
 * text and the A row background. Copied, not shared: the two modules
 * are separate libraries. */
static const vec4_t vg_chatPvBadgeText[2] = { { .79f, .76f, .72f, 1.f }, { .56f, .76f, 1.f, 1.f } };
static const vec4_t vg_chatPvBadgeLine[2] = { { .29f, .27f, .24f, 1.f }, { .17f, .35f, .56f, 1.f } };
static const vec4_t vg_chatPvBadgeFill[2] = { { 0.f, 0.f, 0.f, .45f }, { .17f, .35f, .56f, .30f } };
static const vec4_t vg_chatPvBar[2]       = { { 1.f, .48f, .43f, 1.f }, { .36f, .64f, 1.f, 1.f } };
static const vec4_t vg_chatPvName[2]      = { { 1.f, .48f, .43f, 1.f }, { .50f, .71f, 1.f, 1.f } };
static const vec4_t vg_chatPvText         = { .91f, .89f, .86f, 1.f };
static const vec4_t vg_chatPvRowBg        = { .039f, .035f, .031f, .78f };
static const vec4_t vg_chatPvScene        = { .16f, .17f, .15f, 1.f };

/**
 * @brief Font scale whose capital "A" is capH units high (the cgame's
 * CG_VgChat_Scale). Measured at scale 10: Text_Height_Ext returns an
 * int, at scale 1 the rounding would be a few percent.
 */
static float UI_VgChat_PvScale(fontHelper_t *font, float capH)
{
	float h = Text_Height_Ext("A", 10.f, 0, font) / 10.f;

	return h > 0.f ? capH / h : capH * .05f;
}

/**
 * @brief Number of characters of text that fit into maxW (colour codes
 * are free), for Text_Paint_Ext's limit: the preview box must not be
 * overdrawn at 200 %.
 */
static int UI_VgChat_PvFit(const char *text, float scale, float maxW, fontHelper_t *font)
{
	int n = 0, len = Q_UTF8_Strlen(text);

	while (n < len && Text_Width_Ext(text, scale, n + 1, font) <= maxW)
	{
		n++;
	}
	return n;
}

/**
 * @brief One sample message in the look of cg_vgChatStyle (sizes of
 * cg_vg_chat.c CG_VgChat_GetLook, times k), bottom at yBottom. Returns
 * the row height, 0 when it does not fit above top (then nothing is
 * drawn - like the real chat, a big text shows fewer lines).
 */
static float UI_VgChat_PvRow(float x, float w, float yBottom, float top, float k, int style, int team,
                             const char *badge, const char *name, const char *text)
{
	fontHelper_t *body  = &uiInfo.uiDC.Assets.limboFont1;
	fontHelper_t *small = &uiInfo.uiDC.Assets.limboFont2;
	qboolean     minimal = (style == 2);
	float        padY   = minimal ? 1.4f : (style == 1 ? 3.4f : 1.6f);
	float        lineH  = minimal ? 9.2f : 9.4f;
	float        bar    = minimal ? .9f : 1.3f;
	float        bcap   = (minimal ? 2.9f : 3.1f) * k;
	float        bsp    = .9f * k;
	float        bs     = UI_VgChat_PvScale(body, 5.6f * k);
	float        ss     = UI_VgChat_PvScale(small, bcap);
	float        h      = (padY * 2.f + lineH) * k;
	float        y      = yBottom - h;
	float        base   = y + padY * k + lineH * k * .5f + 5.6f * k * .5f;
	float        cx     = x + bar * k + 4.f * k;
	float        bw     = Text_Width_Ext(badge, ss, 0, small) + bsp * (float)Q_PrintStrlen(badge) + 4.f * k;
	float        bh     = bcap + 3.4f * k;
	float        by     = base - 5.6f * k * .5f - bh * .5f - .4f * k;
	int          style2 = minimal ? ITEM_TEXTSTYLE_SHADOWED : ITEM_TEXTSTYLE_NORMAL;
	char         line[96];

	if (y < top)
	{
		return 0.f;
	}
	/* A: the dark row behind the message (with cg_vgChatBackground) */
	if (style == 1 && DC->getCVarValue("cg_vgChatBackground") != 0.f)
	{
		UI_FillRect(x, y, w, h, vg_chatPvRowBg);
	}
	UI_FillRect(x, (style == 1) ? y : y + padY * k * .5f, bar * k, (style == 1) ? h : h - padY * k, vg_chatPvBar[team]);

	UI_FillRect(cx, by, bw, bh, vg_chatPvBadgeFill[team]);
	UI_FillRect(cx, by, bw, 1.f, vg_chatPvBadgeLine[team]);
	UI_FillRect(cx, by + bh - 1.f, bw, 1.f, vg_chatPvBadgeLine[team]);
	UI_FillRect(cx, by, 1.f, bh, vg_chatPvBadgeLine[team]);
	UI_FillRect(cx + bw - 1.f, by, 1.f, bh, vg_chatPvBadgeLine[team]);
	Text_Paint_Ext(cx + 2.f * k + bsp * .5f, by + bh * .5f + bcap * .5f, ss, ss, (float *)vg_chatPvBadgeText[team],
	               badge, bsp, 0, ITEM_TEXTSTYLE_NORMAL, small);
	cx += bw + 3.f * k;

	Com_sprintf(line, sizeof(line), "%s:", name);
	Text_Paint_Ext(cx, base, bs, bs, (float *)vg_chatPvName[team], line, 0, UI_VgChat_PvFit(line, bs, x + w - cx, body),
	               style2, body);
	cx += Text_Width_Ext(line, bs, 0, body) + 3.f * k;
	if (cx < x + w - 4.f * k)
	{
		Text_Paint_Ext(cx, base, bs, bs, (float *)vg_chatPvText, text, 0, UI_VgChat_PvFit(text, bs, x + w - 4.f * k - cx, body),
		               style2, body);
	}
	return h;
}

void UI_VgChat_DrawPreview(float x, float y, float w, float h)
{
	float      fs    = DC->getCVarValue("cg_vgChatFontScale");
	int        style = (int)DC->getCVarValue("cg_vgChatStyle");
	float      yb    = y + h - 3.f;
	float      rh;
	const char *sample;

	/* an unset cvar reads 0 (main menu before the first game): the
	 * default; else the cgame's clamp, so the preview never shows a size
	 * the chat would not use */
	fs = (fs <= 0.f) ? VG_CHATPV_DEFAULT : Com_Clamp(VG_CHATPV_MIN, VG_CHATPV_MAX, fs);
	sample = va(__("Chat text size %i %%"), (int)(fs * 100.f + .5f));

	/* a plain "game scene" behind the lines: the chat is read over the
	 * map, not over the menu's dark panel */
	UI_FillRect(x, y, w, h, vg_chatPvScene);

	if (style == 0)
	{
		/* classic: the stock lines (courbd, HUD chat hardScale .2 at
		 * 100 %, line height 1.75 x the capital, cg_draw.c) */
		fontHelper_t *font = &uiInfo.uiDC.Assets.limboFont2;
		float        sc    = .2f * fs;
		float        lh    = Text_Height_Ext("A", sc * 10.f, 0, font) / 10.f * 1.75f;
		const char   *l1   = va("%s^7: %s", UI_Cvar_VariableString("name"), sample);
		const char   *l2   = va("Sniper^7: %s", __("Can everyone read the chat now?"));

		if (yb - 2.f * lh >= y)
		{
			Text_Paint_Ext(x + 4.f, yb - lh - 1.f, sc, sc, (float *)vg_chatPvText, l2, 0, UI_VgChat_PvFit(l2, sc, w - 8.f, font),
			               ITEM_TEXTSTYLE_SHADOWED, font);
		}
		Text_Paint_Ext(x + 4.f, yb - 1.f, sc, sc, (float *)vg_chatPvText, l1, 0, UI_VgChat_PvFit(l1, sc, w - 8.f, font),
		               ITEM_TEXTSTYLE_SHADOWED, font);
		return;
	}
	/* newest at the bottom, like the chat: the own line (ALL, Axis red
	 * here) under a TEAM line; at a big size only what fits */
	rh = UI_VgChat_PvRow(x + 3.f, w - 6.f, yb, y + 2.f, fs, style, 0, __("ALL"), UI_Cvar_VariableString("name"), sample);
	if (rh > 0.f)
	{
		UI_VgChat_PvRow(x + 3.f, w - 6.f, yb - rh - (style == 1 ? 2.f * fs : 0.f), y + 2.f, fs, style, 1, __("TEAM"), "Sniper",
		                __("Can everyone read the chat now?"));
	}
}

qboolean UI_VgChat_OwnerDraw(int ownerDraw, float x, float y, float w, float h)
{
	if (ownerDraw != UI_VG_IG_CHATPREVIEW)
	{
		return qfalse;
	}
	UI_VgChat_DrawPreview(x, y, w, h);
	return qtrue;
}
