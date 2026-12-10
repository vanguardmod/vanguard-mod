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
 * ui_vg_hubpage.c - C side of the hub page frame (menu redesign stage 2).
 *
 * The pages reached from the main menu's rail (server browser, HOST,
 * REPLAYS, PROFILE, MODS, CREDITS) are drawn with the server hub's frame
 * from etmain/ui/vg_hubpage.h. Two things a menu script cannot do are
 * done here:
 *
 *   - German labels are longer ("SERVER ERSTELLEN", "WIEDERHOLUNGEN"):
 *     the main menu's fit pass (UI_VgHub_FitTexts) runs for every
 *     visible page too, so the same rail looks the same on every page
 *     and no button text runs out of its box.
 *   - The key hints bottom right ("ESC back  ENTER select") are right-
 *     aligned and translated; a menu text item measures its width once
 *     and would sit wrong after a language change, so they are an
 *     ownerdraw (UI_VG_HP_KEYS).
 */

#include "ui_local.h"
#include "ui_vg_hub.h"
#include "ui_vg_hubpage.h"

#define VG_HP_FIT_INTERVAL_MS 250   /* same rhythm as the main menu's fit pass */

/* Menus that use the hub frame. A page added later only needs its name
 * here (and the frame macros in its .menu file). Popups are not listed:
 * they sit over a page and use fixed English-or-German-proof sizes. */
static const char *vg_hubPages[] =
{
	"playonline",
	"hostgame",
	"viewreplay",
	"mods",
	"profile",
	"credits_vanguardmod",
	NULL
};

/* Popups over the pages: their centred buttons are fitted too (see
 * UI_VgHubPage_FitCentered), the left-aligned texts keep their size. */
static const char *vg_hubPopups[] =
{
	"playonline_connecttoip",
	"playonline_serverinfo",
	"playonline_deletefavs",
	"playonline_filters",
	NULL
};

static int vg_hpNextFit;

/* parsed scale of every centred button seen, the upper bound of the fit */
#define VG_HP_MAX_CENTERED 256
static itemDef_t *vg_hpCenItem[VG_HP_MAX_CENTERED];
static float     vg_hpCenBase[VG_HP_MAX_CENTERED];
static float     vg_hpCenAlignY[VG_HP_MAX_CENTERED];   /* parsed textaligny */
static int       vg_hpNumCen;

/**
 * @brief Shrink centred button texts that do not fit their button.
 *
 * Why: UI_VgHub_FitTexts only fits left-aligned texts, because a centred
 * text's x comes from a width the menu code measures once and caches
 * (Item_SetTextExtents). The page buttons are centred, and German labels
 * ("LISTE AKTUALISIEREN", "AKTUALISIEREN") ran over their borders. Here
 * the scale is lowered to fit (never above the parsed one) and the cached
 * width is cleared (textRect.w = 0) so the menu code centres the text
 * again with the new scale. The baseline (textaligny) moves up by half
 * of the height the text lost, so a shrunk label stays vertically
 * centred instead of sinking to the bottom border.
 */
static void UI_VgHubPage_FitCentered(menuDef_t *menu)
{
	int i, j;

	for (i = 0; i < menu->itemCount; i++)
	{
		itemDef_t    *item = menu->items[i];
		fontHelper_t *font;
		float        base = 0, alignY = 0, avail, width, scale;

		if (item->type != ITEM_TYPE_BUTTON || item->textalignment != ITEM_ALIGN_CENTER
		    || !item->text || !item->text[0] || item->font < 0 || item->font >= UI_FONT_COUNT)
		{
			continue;
		}
		for (j = 0; j < vg_hpNumCen; j++)
		{
			if (vg_hpCenItem[j] == item)
			{
				base   = vg_hpCenBase[j];
				alignY = vg_hpCenAlignY[j];
				break;
			}
		}
		if (j == vg_hpNumCen)
		{
			if (vg_hpNumCen >= VG_HP_MAX_CENTERED)
			{
				continue;
			}
			vg_hpCenItem[j] = item;
			vg_hpCenBase[j]   = base = item->textscale;
			vg_hpCenAlignY[j] = alignY = item->textaligny;
			vg_hpNumCen++;
		}
		/* 6 units kept free: the text never touches the button border */
		avail = item->window.rect.w - 6;
		if (avail <= 0)
		{
			continue;
		}
		font  = &uiInfo.uiDC.Assets.fonts[item->font];
		width = Text_Width_Ext(item->text, base, 0, font);
		scale = width > avail ? base * avail / width : base;
		if (scale != item->textscale)
		{
			float lost = Text_Height_Ext(item->text, base, 0, font) - Text_Height_Ext(item->text, scale, 0, font);

			item->textscale  = scale;
			item->textaligny = alignY - lost * .5f;
			item->textRect.w = 0;   /* centre again with the new width */
		}
	}
}

void UI_VgHubPage_Frame(void)
{
	int i;

	if (uiInfo.uiDC.realTime < vg_hpNextFit)
	{
		return;
	}
	vg_hpNextFit = uiInfo.uiDC.realTime + VG_HP_FIT_INTERVAL_MS;
	for (i = 0; vg_hubPages[i]; i++)
	{
		menuDef_t *menu = Menus_FindByName(vg_hubPages[i]);

		if (menu && (menu->window.flags & WINDOW_VISIBLE))
		{
			UI_VgHub_FitTexts(menu);
			UI_VgHub_ClearStaleHover(menu);
			UI_VgHubPage_FitCentered(menu);
		}
	}
	for (i = 0; vg_hubPopups[i]; i++)
	{
		menuDef_t *menu = Menus_FindByName(vg_hubPopups[i]);

		if (menu && (menu->window.flags & WINDOW_VISIBLE))
		{
			UI_VgHubPage_FitCentered(menu);
		}
	}
}

/**
 * @brief One key hint: the key in a small outlined box, then its word.
 * Drawn from right to left; returns the x where the next (left) hint
 * ends.
 */
static float UI_VgHubPage_KeyHint(float right, float y, float h, const char *key, const char *word)
{
	static vec4_t keyText  = { .91f, .89f, .86f, 1.f };
	static vec4_t wordText = { .54f, .52f, .48f, 1.f };
	static vec4_t frame    = { .29f, .267f, .24f, 1.f };
	static vec4_t back     = { .055f, .047f, .04f, .8f };
	fontHelper_t  *mono    = &uiInfo.uiDC.Assets.fonts[UI_FONT_COURBD_21];
	const float   sc       = .15f;
	float         wWord    = Text_Width_Ext(word, sc, 0, mono);
	float         wKey     = Text_Width_Ext(key, sc, 0, mono);
	float         box      = wKey + 8 < 16 ? 16 : wKey + 8;
	float         base     = y + h * .5f + 2.8f;
	float         x;

	x = right - wWord;
	Text_Paint_Ext(x, base, sc, sc, wordText, word, 0, 0, 0, mono);
	x -= 5 + box;
	UI_FillRect(x, y, box, h, back);
	UI_FillRect(x, y, box, .5f, frame);
	UI_FillRect(x, y + h - .5f, box, .5f, frame);
	UI_FillRect(x, y, .5f, h, frame);
	UI_FillRect(x + box - .5f, y, .5f, h, frame);
	Text_Paint_Ext(x + (box - wKey) * .5f, base, sc, sc, keyText, key, 0, 0, 0, mono);
	return x - 12;
}

qboolean UI_VgHubPage_OwnerDraw(int ownerDraw, int special, float x, float y, float w, float h)
{
	float right = x + w;

	if (ownerDraw != UI_VG_HP_KEYS)
	{
		return qfalse;
	}
	/* key names stay English (they are the key caps), the words are
	 * translated */
	if (special == 1)
	{
		UI_VgHubPage_KeyHint(right, y, h, "ESC", __("cancel"));
	}
	else
	{
		right = UI_VgHubPage_KeyHint(right, y, h, "ENTER", __("select"));
		UI_VgHubPage_KeyHint(right, y, h, "ESC", __("back"));
	}
	return qtrue;
}
