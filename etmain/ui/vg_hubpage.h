/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/* vg_hubpage.h - the "server hub" look shared by the main menu
 * (main.menu) and every page reached from its rail: server browser,
 * HOST, REPLAYS, PROFILE, MODS, CREDITS and their popups (menu
 * redesign stage 2, owner-approved mockups 2026-12-06).
 *
 * Why one header: until v0.17.0 the hub's palette and widget macros
 * lived inside main.menu, and every sub-page still used the old
 * ETLegacy window look (grey title bars, BACK buttons). The pages now
 * keep the hub frame - top bar, left rail with the page's own entry
 * lit, version and key hints at the bottom - so the player never leaves
 * the hub visually. Defining the frame once keeps the nine pages in
 * step: a colour or a rail position changes here, not nine times.
 *
 * Use (before including): define W as __WINDOW_WIDTH and GROUP_NAME.
 * Every page then writes
 *
 *     VGHP_BACKDROP
 *     VGHP_TOPBAR(_("SERVER HUB ^1//^9 HOST"))
 *     VGHP_RAIL_PLAY("hostgame")  ... one line per rail entry, the
 *     VGHP_RAIL_ACTIVE_BIG(1, _("MSGID_MENU_MAIN_HOST"))   page's own
 *                                     entry as VGHP_RAIL_ACTIVE_*
 *     VGHP_FOOTER(0)
 *     VGHP_HEADER(_("HOST ^1//^9 START A LOCAL SERVER"), _("HOST"))
 *
 * and its content inside CX .. CR (content column) below HEAD_BOTTOM.
 * The frame is laid out in the virtual 640x480 screen widened to
 * __WINDOW_WIDTH (640 at 4:3, 853 at 16:9), like main.menu: the rail
 * keeps its size, the content column takes the rest. Mockup pixels at
 * 1920x1080 map to virtual units with the factor 0.444 (both axes at
 * 16:9).
 *
 * Shared with stage 1 (in-game menus): nothing. Stage 1 has its own
 * etmain/ui/vg_shell.h with VG_* macros; the names here are HUB_* (the
 * ones main.menu always used) and VGHP_*, so the two never clash. */

#ifndef VG_HUBPAGE_H
#define VG_HUBPAGE_H

// top bar
#define TOP_H			40

// left rail: 110 wide at 4:3, 136 at 16:9 (room for "SERVER ERSTELLEN";
// ui_vg_hub.c shrinks the rail texts further only if still needed)
#define RAIL_X			14
#define RAIL_W			(110+(W-640)*.12)
#define BIG_Y			58			// first big button
#define BIG_H			26
#define BIG_STEP		29
#define SMALL_Y			184			// first small button
#define SMALL_H			19
#define SMALL_STEP		21

// content column of the sub-pages (main.menu has its own cards + side
// column inside the same span)
#define CX				(RAIL_X+RAIL_W+14)
#define CR				(W-14)
#define CWID			(CR-CX)
#define HEAD_Y			55			// kicker line ("HOST // START A LOCAL SERVER")
#define HEAD_BOTTOM		96			// first free line under the page title
#define FOOT_Y			450			// version (left) and key hints (right)
#define BTN_H			18			// page buttons (JOIN SERVER, START SERVER, ...)

// palette (mockup base.css)
#define COL_TEXT		.91 .89 .86 1		// #e8e3dc
#define COL_LABEL		.79 .76 .72 1		// #c9c2b8 form labels
#define COL_MUTED		.54 .52 .48 1		// #8a847b
#define COL_DIM			.36 .33 .30 1		// #5c554c
#define COL_RED			.90 .28 .30 1		// #E5484D
#define COL_REDSOFT		.95 .55 .51 1		// #F28B82
#define COL_REDFILL		.6 .11 .11 .85		// #981C1C, hover / primary button
#define COL_GOLD		.84 .66 .25 1		// VanguardMod highlight (VG badge, mod name)
#define COL_BORDER		.17 .15 .14 1		// #2b2723
#define COL_MID			.29 .27 .24 1		// #4a443d
#define COL_SURFACE		.055 .047 .04 .92	// #0e0c0a, 92 %
#define COL_FIELD		.082 .07 .059 1	// #15120f value boxes
#define COL_SEP			.1 .09 .078 1		// #1a1714 row separators

/* ------------------------------------------------------------------ */
/* basic widgets (moved here from main.menu, unchanged)                */
/* ------------------------------------------------------------------ */

/* A rail button. The hover look (red gradient bar with a bright left
 * edge, white text) is a hidden decoration item shown on mouseEnter /
 * keyboard focus and hidden on mouseExit / leaveFocus: the button's own
 * background cannot be a gradient that is only there on hover.
 * NAME = item name (also the prefix of the hover item), TEXT = label,
 * SCALE = text scale, ACTION = the old menu's action, unchanged.
 * The "bttn_" name prefix matters: ui_vg_hub.c shrinks all rail texts
 * by one common factor (German) and clears stale hovers by that prefix. */
#define HUB_RAILBUTTON(NAME, X, Y, WD, HT, TEXT, SCALE, ACTION)				\
	itemDef {																\
		name		NAME ## "_hov"												\
		group		GROUP_NAME												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_hover"						\
		visible		0														\
		decoration															\
	}																		\
	itemDef {																\
		name		NAME													\
		group		GROUP_NAME												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_BUTTON										\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_27										\
		textscale	SCALE													\
		textalign	ITEM_ALIGN_LEFT											\
		textalignx	13														\
		textaligny	$evalfloat(HT*.5+SCALE*22)								\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.055 .047 .04 .6										\
		forecolor	COL_TEXT												\
		visible		1														\
		mouseEnter { show NAME ## "_hov" ; setitemcolor NAME forecolor 1 1 1 1 }	\
		mouseExit { hide NAME ## "_hov" ; setitemcolor NAME forecolor COL_TEXT }	\
		onFocus { show NAME ## "_hov" ; setitemcolor NAME forecolor 1 1 1 1 }	\
		leaveFocus { hide NAME ## "_hov" ; setitemcolor NAME forecolor COL_TEXT }	\
		action {															\
			hide NAME ## "_hov" ;												\
			setitemcolor NAME forecolor COL_TEXT ;							\
			play "sound/menu/select.wav" ;									\
			ACTION															\
		}																	\
	}

/* A text item that shows a cvar (the hub's live texts). */
#define HUB_CVARTEXT(X, Y, WD, HT, CVAR, FONT, SCALE, ALIGN, ALIGNX, COLOR)	\
	itemDef {																\
		name		"txt_" ## CVAR												\
		group		GROUP_NAME												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_TEXT											\
		textfont	FONT													\
		textscale	SCALE													\
		textalign	ALIGN													\
		textalignx	$evalfloat(ALIGNX)										\
		textaligny	$evalfloat(HT-2)										\
		forecolor	COLOR													\
		cvar		CVAR													\
		visible		1														\
		decoration															\
	}

/* A fixed text (translated when the menu loads). */
#define HUB_TEXT(X, Y, WD, HT, TEXT, FONT, SCALE, ALIGN, ALIGNX, COLOR)		\
	itemDef {																\
		name		"lbl" ## TEXT												\
		group		GROUP_NAME												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_TEXT											\
		text		TEXT													\
		textfont	FONT													\
		textscale	SCALE													\
		textalign	ALIGN													\
		textalignx	$evalfloat(ALIGNX)										\
		textaligny	$evalfloat(HT-2)										\
		forecolor	COLOR													\
		visible		1														\
		decoration															\
	}

/* A panel: surface colour with a 1 px border (cards, news, side boxes). */
#define HUB_PANEL(NAME, X, Y, WD, HT)											\
	itemDef {																\
		name		NAME													\
		group		GROUP_NAME												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_card"						\
		border		WINDOW_BORDER_FULL										\
		bordercolor	COL_BORDER												\
		visible		1														\
		decoration															\
	}

/* A plain filled rect (separators, field backgrounds, badges). */
#define VGHP_FILL(NAME, X, Y, WD, HT, COLOR)									\
	itemDef {																\
		name		NAME													\
		group		GROUP_NAME												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	COLOR													\
		visible		1														\
		decoration															\
	}

/* ------------------------------------------------------------------ */
/* the frame of a hub page                                             */
/* ------------------------------------------------------------------ */

/* Backdrop: the hub's dark glow and left-to-right shade over the classic
 * background_1 (main_opener keeps it open under every hub page). */
#define VGHP_BACKDROP															\
	itemDef {																\
		name		"hub_glow"												\
		rect		0 0 $evalfloat(W) 480									\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_glow"						\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		name		"hub_shade"												\
		rect		0 0 $evalfloat(W) 480									\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_shade"						\
		visible		1														\
		decoration															\
	}

/* Top bar: emblem, VANGUARD^1MOD, the crumb under it ("SERVER HUB //
 * PLAY": one msgid per page, so German can reorder it), the player
 * block (ownerdraw, right-aligned name + avatar). CRUMB = _("...").
 * The UPDATE AVAILABLE badge stays a main-menu-only element: the pages
 * are one click away from it and their own titles need the room. */
#define VGHP_TOPBAR(CRUMB)														\
	itemDef {																\
		name		"top_bar"												\
		rect		0 0 $evalfloat(W) TOP_H									\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.055 .047 .04 .92										\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		name		"top_line"												\
		rect		0 TOP_H $evalfloat(W) .6									\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_redline"						\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		name		"top_emblem"											\
		rect		14 5 30 30												\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/logo_small"						\
		visible		1														\
		decoration															\
	}																		\
	HUB_TEXT(52, 6, 160, 18, "VANGUARD^1MOD", UI_FONT_ARIBLK_27, .3, ITEM_ALIGN_LEFT, 0, COL_TEXT)	\
	HUB_TEXT(53, 25, 260, 9, CRUMB, UI_FONT_COURBD_21, .14, ITEM_ALIGN_LEFT, 0, COL_DIM)			\
	itemDef {																\
		name		"top_avatar"											\
		rect		$evalfloat(W-14-200) 5 200 30							\
		ownerdraw	UI_VG_HUB_AVATAR										\
		visible		1														\
		decoration															\
	}

/* Rail entries. Same actions as main.menu's rail; MENU is the page
 * that is open (closed first, like main.menu closes "main"). Each page
 * lists all nine entries and uses VGHP_RAIL_ACTIVE_* for its own one,
 * which is a lit decoration and no button: clicking the page you are
 * on must not reset it (HOST would reload the map list and forget the
 * settings). Changelog and Exit are popups over the page, so they do
 * not close it. Cleanup a page needs when it is left (the browser's
 * sort / join state) belongs in its onClose, which also runs for these. */
#define VGHP_RAIL_PLAY(MENU)	HUB_RAILBUTTON("bttn_play", RAIL_X, BIG_Y, RAIL_W, BIG_H, _("MSGID_MENU_MAIN_PLAY"), .24, close MENU ; uiScript UpdateFilter ; uiScript ServerSort 2 ; open playonline)
#ifndef ANDROID
#define VGHP_RAIL_HOST(MENU)	HUB_RAILBUTTON("bttn_host", RAIL_X, BIG_Y+BIG_STEP, RAIL_W, BIG_H, _("MSGID_MENU_MAIN_HOST"), .24, close MENU ; uiScript loadArenas ; uiScript initHostGameFeatures ; open hostgame)
#else
#define VGHP_RAIL_HOST(MENU)
#endif
#define VGHP_RAIL_REPLAYS(MENU)	HUB_RAILBUTTON("bttn_replays", RAIL_X, BIG_Y+2*BIG_STEP, RAIL_W, BIG_H, _("MSGID_MENU_MAIN_REPLAYS"), .24, close MENU ; open viewreplay)
#define VGHP_RAIL_OPTIONS(MENU)	HUB_RAILBUTTON("bttn_options", RAIL_X, BIG_Y+3*BIG_STEP, RAIL_W, BIG_H, _("MSGID_MENU_MAIN_OPTIONS"), .24, close MENU ; open options)
#define VGHP_RAIL_PROFILE(MENU)	HUB_RAILBUTTON("bttn_profile", RAIL_X, SMALL_Y, RAIL_W, SMALL_H, _("MSGID_MENU_MAIN_PROFILE"), .18, close MENU ; open profile)
#define VGHP_RAIL_MODS(MENU)	HUB_RAILBUTTON("bttn_mods", RAIL_X, SMALL_Y+SMALL_STEP, RAIL_W, SMALL_H, _("MSGID_MENU_MAIN_MODS"), .18, close MENU ; open mods)
#define VGHP_RAIL_CHANGELOG(MENU)	HUB_RAILBUTTON("bttn_changelog", RAIL_X, SMALL_Y+2*SMALL_STEP, RAIL_W, SMALL_H, _("MSGID_MENU_MAIN_CHANGELOG"), .18, setcvar ui_changelog_ingame 0 ; open changelog_popup)
#define VGHP_RAIL_CREDITS(MENU)	HUB_RAILBUTTON("bttn_credits", RAIL_X, SMALL_Y+3*SMALL_STEP, RAIL_W, SMALL_H, _("MSGID_MENU_MAIN_CREDITS"), .18, close MENU ; open credits_vanguardmod)
#define VGHP_RAIL_EXIT(MENU)	HUB_RAILBUTTON("bttn_exit", RAIL_X, SMALL_Y+4*SMALL_STEP, RAIL_W, SMALL_H, _("MSGID_MENU_MAIN_QUIT"), .18, clearFocus ; open quit)

/* The lit entry of the page that is open: the hover bar shown for good
 * plus the label in white. N = position (0 = PLAY .. 3 = OPTIONS for
 * BIG, 0 = PROFILE .. 4 = EXIT for SMALL), TEXT = the same msgid as the
 * rail button. Named "bttn_on*" so the common rail text fit treats it
 * like the other rail labels. A TEXT item, not a button: no action. */
#define VGHP_RAIL_ACTIVE(Y, HT, TEXT, SCALE)									\
	itemDef {																\
		name		"bttn_on_bar"											\
		group		GROUP_NAME												\
		rect		$evalfloat(RAIL_X) $evalfloat(Y) $evalfloat(RAIL_W) $evalfloat(HT)	\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_hover"						\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		name		"bttn_on"												\
		group		GROUP_NAME												\
		rect		$evalfloat(RAIL_X) $evalfloat(Y) $evalfloat(RAIL_W) $evalfloat(HT)	\
		type		ITEM_TYPE_TEXT											\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_27										\
		textscale	SCALE													\
		textalign	ITEM_ALIGN_LEFT											\
		textalignx	13														\
		textaligny	$evalfloat(HT*.5+SCALE*22)								\
		forecolor	1 1 1 1													\
		visible		1														\
		decoration															\
	}
#define VGHP_RAIL_ACTIVE_BIG(N, TEXT)	VGHP_RAIL_ACTIVE(BIG_Y+(N)*BIG_STEP, BIG_H, TEXT, .24)
#define VGHP_RAIL_ACTIVE_SMALL(N, TEXT)	VGHP_RAIL_ACTIVE(SMALL_Y+(N)*SMALL_STEP, SMALL_H, TEXT, .18)

/* Bottom line: version left (as on main.menu), key hints right. The
 * hints are an ownerdraw (UI_VG_HP_KEYS, ui_vg_hubpage.c) because they
 * are right-aligned and their German words are longer - a menu text
 * item measures its width once and could not follow the language.
 * SET: 0 = ESC back / ENTER select, 1 = ESC cancel (popups, connect). */
#define VGHP_FOOTER(SET)														\
	HUB_TEXT(RAIL_X, FOOT_Y, RAIL_W+40, 12, ETLEGACY_VERSION, UI_FONT_COURBD_21, .19, ITEM_ALIGN_LEFT, 0, COL_MUTED)	\
	itemDef {																\
		name		"foot_keys"												\
		rect		$evalfloat(W-14-260) $evalfloat(FOOT_Y) 260 12			\
		ownerdraw	UI_VG_HP_KEYS											\
		special		SET														\
		visible		1														\
		decoration															\
	}

/* Page head: kicker in small spaced mono ("PLAY // SERVER BROWSER"),
 * the page title in big letters under it. Both are msgids. */
#define VGHP_HEADER(KICKER, TITLE)												\
	HUB_TEXT(CX, HEAD_Y, CWID*.6, 9, KICKER, UI_FONT_COURBD_21, .15, ITEM_ALIGN_LEFT, 0, COL_MUTED)	\
	HUB_TEXT(CX, HEAD_Y+11, CWID*.6, 20, TITLE, UI_FONT_ARIBLK_27, .34, ITEM_ALIGN_LEFT, 0, COL_TEXT)

/* Section label inside a panel ("SETTINGS", "FEATURES", "DETAILS"):
 * spaced mono caps with a hairline under it. */
#define VGHP_SECTION(X, Y, WD, TEXT)											\
	HUB_TEXT(X, Y, WD, 9, TEXT, UI_FONT_COURBD_21, .145, ITEM_ALIGN_LEFT, 0, COL_MUTED)		\
	VGHP_FILL("sec" ## TEXT, X, Y+12, WD, .5, COL_BORDER)

/* ------------------------------------------------------------------ */
/* buttons                                                             */
/* ------------------------------------------------------------------ */

/* Outlined page button; hover = red fill like the hub's JOIN. The "hpb_"
 * name prefix lets ui_vg_hub.c clear a stale hover look the same way it
 * does for the rail. NAME must be a quoted string ("join": the menu
 * precompiler can only paste strings to strings) and unique in the menu. */
#define VGHP_BTN(NAME, X, Y, WD, HT, TEXT, ACTION)								\
	itemDef {																\
		name		"hpb_" ## NAME											\
		group		GROUP_NAME												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_BUTTON										\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	.2														\
		textalign	ITEM_ALIGN_CENTER										\
		textalignx	$evalfloat(.5*(WD))										\
		textaligny	$evalfloat(.5*(HT)+4.4)									\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.055 .047 .04 .6										\
		border		WINDOW_BORDER_FULL										\
		bordercolor	COL_MID													\
		forecolor	COL_TEXT												\
		visible		1														\
		mouseEnter { setitemcolor "hpb_" ## NAME backcolor COL_REDFILL ; setitemcolor "hpb_" ## NAME bordercolor COL_RED ; setitemcolor "hpb_" ## NAME forecolor 1 1 1 1 }	\
		mouseExit { setitemcolor "hpb_" ## NAME backcolor .055 .047 .04 .6 ; setitemcolor "hpb_" ## NAME bordercolor COL_MID ; setitemcolor "hpb_" ## NAME forecolor COL_TEXT }	\
		onFocus { setitemcolor "hpb_" ## NAME backcolor COL_REDFILL ; setitemcolor "hpb_" ## NAME bordercolor COL_RED ; setitemcolor "hpb_" ## NAME forecolor 1 1 1 1 }	\
		leaveFocus { setitemcolor "hpb_" ## NAME backcolor .055 .047 .04 .6 ; setitemcolor "hpb_" ## NAME bordercolor COL_MID ; setitemcolor "hpb_" ## NAME forecolor COL_TEXT }	\
		action {															\
			play "sound/menu/select.wav" ;									\
			ACTION															\
		}																	\
	}

/* The page's main action (JOIN SERVER, START SERVER, VIEW, ...): red
 * gradient fill (hub_hover texture, the rail's lit look) with a red
 * border; hover brightens the border and text. */
#define VGHP_BTN_RED(NAME, X, Y, WD, HT, TEXT, ACTION)							\
	itemDef {																\
		name		"hpr_" ## NAME ## "_bg"									\
		group		GROUP_NAME												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.6 .11 .11 .9											\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		name		"hpb_" ## NAME											\
		group		GROUP_NAME												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_BUTTON										\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	.2														\
		textalign	ITEM_ALIGN_CENTER										\
		textalignx	$evalfloat(.5*(WD))										\
		textaligny	$evalfloat(.5*(HT)+4.4)									\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_hover"						\
		border		WINDOW_BORDER_FULL										\
		bordercolor	.72 .11 .11 1											\
		forecolor	.96 .94 .92 1											\
		visible		1														\
		mouseEnter { setitemcolor "hpb_" ## NAME bordercolor COL_RED ; setitemcolor "hpb_" ## NAME forecolor 1 1 1 1 }	\
		mouseExit { setitemcolor "hpb_" ## NAME bordercolor .72 .11 .11 1 ; setitemcolor "hpb_" ## NAME forecolor .96 .94 .92 1 }	\
		onFocus { setitemcolor "hpb_" ## NAME bordercolor COL_RED ; setitemcolor "hpb_" ## NAME forecolor 1 1 1 1 }	\
		leaveFocus { setitemcolor "hpb_" ## NAME bordercolor .72 .11 .11 1 ; setitemcolor "hpb_" ## NAME forecolor .96 .94 .92 1 }	\
		action {															\
			play "sound/menu/select.wav" ;									\
			ACTION															\
		}																	\
	}

/* ------------------------------------------------------------------ */
/* form rows (HOST, profile create, popups)                            */
/* ------------------------------------------------------------------ */

/* Row layout of the mockups: label left in the row, a value box of
 * width BOXW at the right end, a hairline under the row. The value is
 * the item itself (empty item text, see below); the label is a
 * separate text item, which
 * keeps the box position independent of the label length (German).
 *
 * The value items carry an EMPTY text (text ""), not none: ETLegacy's
 * painters measure the item text first and draw the value after it.
 * With no text at all an edit field paints the cvar value as its "text"
 * and then the value again behind it ("ETLHostETLHost"), and a multi
 * never sets its text position and draws its value at 0,0 (invisible).
 * With "" the edit field draws the value at textalignx (no 8-unit gap,
 * Item_TextField_Paint only adds it for a non-empty text); a multi
 * still adds 8 units after the text (value at 8, textalignx 0). */
#define VGHP_ROWLABEL(X, Y, WD, HT, LABEL)										\
	HUB_TEXT(X, Y, WD, HT, LABEL, UI_FONT_ARIBLK_16, .17, ITEM_ALIGN_LEFT, 0, COL_LABEL)	\
	VGHP_FILL("rowsep" ## LABEL, X, Y+HT+3, WD, .5, COL_SEP)

/* Text input: dark box with a mid border. */
#define VGHP_ROW_EDIT(X, Y, WD, HT, BOXW, LABEL, CVAR, MAXCHARS, MAXPAINT)	\
	VGHP_ROWLABEL(X, Y, WD, HT, LABEL)											\
	itemDef {																\
		name		"efbox" ## LABEL											\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-BOXW) $evalfloat(Y-1) $evalfloat(BOXW) $evalfloat(HT+2)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.043 .039 .035 1										\
		border		WINDOW_BORDER_FULL										\
		bordercolor	COL_MID													\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		name		"ef" ## LABEL											\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-BOXW) $evalfloat(Y-1) $evalfloat(BOXW) $evalfloat(HT+2)	\
		type		ITEM_TYPE_EDITFIELD										\
		text		""														\
		textfont	UI_FONT_COURBD_21										\
		textscale	.17														\
		textalign	ITEM_ALIGN_LEFT											\
		textalignx	5														\
		textaligny	$evalfloat(HT-1)										\
		forecolor	COL_TEXT												\
		cvar		CVAR													\
		maxChars	MAXCHARS												\
		maxPaintChars MAXPAINT												\
		visible		1														\
		mouseEnter { setitemcolor "efbox" ## LABEL bordercolor COL_RED }	\
		mouseExit { setitemcolor "efbox" ## LABEL bordercolor COL_MID }	\
	}

/* Choice: value box with "< >" at its right end; a click cycles like
 * every ETLegacy multi item. LIST = cvarFloatList { ... } / cvarStrList.
 * ACTION runs after the change (use "clearFocus" for none). */
/* The multi item has an empty text, not none: Item_Multi_Paint places
 * the value from textRect, which is only measured when a text exists
 * (without one the value is drawn at the screen's 0,0). No comments
 * inside macro bodies: the menu precompiler mangles them. */
#define VGHP_ROW_MULTI(X, Y, WD, HT, BOXW, LABEL, CVAR, LIST, ACTION)		\
	VGHP_ROWLABEL(X, Y, WD, HT, LABEL)											\
	itemDef {																\
		name		"mlbox" ## LABEL											\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-BOXW) $evalfloat(Y-1) $evalfloat(BOXW) $evalfloat(HT+2)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	COL_FIELD												\
		border		WINDOW_BORDER_FULL										\
		bordercolor	COL_BORDER												\
		visible		1														\
		decoration															\
	}																		\
	HUB_TEXT(X+WD-22, Y, 18, HT, "< >", UI_FONT_COURBD_21, .15, ITEM_ALIGN_LEFT, 0, COL_DIM)	\
	itemDef {																\
		name		"ml" ## LABEL											\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-BOXW) $evalfloat(Y-1) $evalfloat(BOXW) $evalfloat(HT+2)	\
		type		ITEM_TYPE_MULTI											\
		text		""														\
		textfont	UI_FONT_COURBD_21										\
		textscale	.17														\
		textalign	ITEM_ALIGN_LEFT											\
		textalignx	0														\
		textaligny	$evalfloat(HT-1)										\
		forecolor	COL_TEXT												\
		cvar		CVAR													\
		LIST																\
		visible		1														\
		mouseEnter { setitemcolor "mlbox" ## LABEL bordercolor COL_RED }	\
		mouseExit { setitemcolor "mlbox" ## LABEL bordercolor COL_BORDER }	\
		action {															\
			play "sound/menu/filter.wav" ;									\
			ACTION															\
		}																	\
	}

/* On/off box at the right end of the row: red filled when the cvar is
 * set, an empty dark square when not. The ETLegacy checkbox item does
 * the toggling (and draws its stock image); the two decorations on top
 * give it the mockup look. A non-zero value other than 1 still counts
 * as "on" for the item, so the red box tests for "0" (hide) instead of
 * "1" (show). */
#define VGHP_ROW_CHECK(X, Y, WD, HT, LABEL, CVAR, ACTION)						\
	VGHP_ROWLABEL(X, Y, WD, HT, LABEL)											\
	itemDef {																\
		name		"cb" ## LABEL											\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-HT) $evalfloat(Y) $evalfloat(HT) $evalfloat(HT)	\
		type		ITEM_TYPE_CHECKBOX										\
		cvar		CVAR													\
		visible		1														\
		mouseEnter { setitemcolor "cbo" ## LABEL bordercolor COL_RED }		\
		mouseExit { setitemcolor "cbo" ## LABEL bordercolor COL_MID }		\
		action {															\
			play "sound/menu/filter.wav" ;									\
			ACTION															\
		}																	\
	}																		\
	itemDef {																\
		name		"cbo" ## LABEL											\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-HT) $evalfloat(Y) $evalfloat(HT) $evalfloat(HT)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.043 .039 .035 1										\
		border		WINDOW_BORDER_FULL										\
		bordercolor	COL_MID													\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		name		"cbx" ## LABEL											\
		group		GROUP_NAME												\
		rect		$evalfloat(X+WD-HT+.5) $evalfloat(Y+.5) $evalfloat(HT-1) $evalfloat(HT-1)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.72 .14 .14 1											\
		cvarTest	CVAR													\
		hideCvar	{ "0" }													\
		visible		1														\
		decoration															\
	}

/* ------------------------------------------------------------------ */
/* popups                                                              */
/* ------------------------------------------------------------------ */

/* A hub popup: the page behind it dimmed, a panel of WD x HT in the
 * middle of the screen with a title line in spaced caps. Items of the
 * popup use MX / MY (define them in the popup's menu file as the panel's
 * top left: (W-WD)/2 and (480-HT)/2) and draw below MY+24. */
#define VGHP_MODAL(MX, MY, WD, HT, TITLE)										\
	itemDef {																\
		name		"modal_dim"												\
		rect		0 0 $evalfloat(W) 480									\
		style		WINDOW_STYLE_FILLED										\
		backcolor	0 0 0 .62												\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		name		"modal_panel"											\
		rect		$evalfloat(MX) $evalfloat(MY) $evalfloat(WD) $evalfloat(HT)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.055 .047 .04 .98										\
		border		WINDOW_BORDER_FULL										\
		bordercolor	COL_MID													\
		visible		1														\
		decoration															\
	}																		\
	HUB_TEXT(MX+12, MY+8, WD-24, 10, TITLE, UI_FONT_ARIBLK_16, .18, ITEM_ALIGN_LEFT, 0, COL_TEXT)	\
	VGHP_FILL("modal_line", MX, MY+22, WD, .5, COL_BORDER)

#endif /* VG_HUBPAGE_H */
