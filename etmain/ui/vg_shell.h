/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/* vg_shell.h - the frame ("shell") and the building blocks of the
 * redesigned in-game menus (owner-approved mockups, stage 1, 2026-12-07):
 * the ESC menu, the vote pages and the options pages.
 *
 * The look is the one of the v0.17.0 "server hub" main menu (main.menu):
 * same palette, fonts, textures (ui/assets/vanguardmod/hub_*), the same
 * top bar and the same left rail. Every page of stage 1 is ONE menuDef
 * that draws the whole screen: backdrop, top bar, rail, its own content
 * and the key hints at the bottom. Why one menu per page and not a shell
 * menu with content menus on top: in ETL only the focused menu gets keys
 * and clicks, and a click outside its rect has to travel through
 * Menus_HandleOOBClick to another open menu - with one full-screen menu
 * per page there is no focus hand-over at all, ESC always belongs to the
 * page, and the menus.txt order cannot change what is drawn on top.
 *
 * Two shells, picked when the menus are loaded (ui_main.c defines FUI
 * while the client is not connected, i.e. for the main menu):
 *
 *   - in game: top bar with the match chip (server, map, mission time,
 *     players per team) and the player block, rail LIMBO MENU / VOTE /
 *     SERVER INFO / OPTIONS / ADMIN + FAVORITE / CHANGELOG / DISCONNECT /
 *     EXIT - the entries and actions of the old ingame_main.menu.
 *   - main menu (FUI): top bar of the hub, rail PLAY / HOST / REPLAYS /
 *     OPTIONS + PROFILE / MODS / CHANGELOG / CREDITS / EXIT - the entries
 *     and actions of main.menu. Used by the options pages and the
 *     changelog, which are reached from both places.
 *
 * Live texts come from src/ui/ui_vg_ingame.c (ownerdraws UI_VG_IG_* in
 * menudef.h, cvars ui_vgig_*) and src/cgame/cg_vg_ingame.c (mission time,
 * ping and weapon, which only the cgame knows). Design notes:
 * docs/INGAME_MENU.md.
 *
 * Coordinates: virtual 640x480 with the width stretched to the screen
 * (__WINDOW_WIDTH, 853 at 16:9), like main.menu: the rail grows a little
 * with the width, the content column takes the rest. The mockups are
 * 1920x1080, i.e. 2.25 mockup pixels per virtual unit.
 *
 * Items here carry no "group": nothing in these pages shows or hides
 * groups, and the macros take everything they need as arguments.
 *
 * Accelerators: ETL turns the "^_" letter of an item text into a hotkey
 * when the menu opens (Menus_ActivateByName). A later item overrides an
 * earlier one with the same letter, so the page's own buttons (declared
 * after the shell) win over the rail where both use a letter, e.g. V on
 * an options page opens VIEW, not VOTE. Decorations never carry "^_":
 * their (empty) action would clear the hotkey. Since the fixes after
 * v0.19.0 an item that its cvarTest hides when the key is pressed
 * (ADMIN without an admin level) does not take the key (src/ui/ui_menu.c,
 * Menu_AcceleratorItem), but the rail's letters must still differ in every
 * language - the hidden entry is visible to someone (German ADMIN is
 * AD^_MIN because ^_ABSTIMMEN has A). tests/i18n MenuShortcutsPerPage
 * checks the preprocessed pages: rail letters unique, page letters
 * unique, a page button may only override a rail letter.
 */

#ifndef VG_SHELL_H
#define VG_SHELL_H

/* ------------------------------------------------------------------ */
/* layout                                                              */
/* ------------------------------------------------------------------ */

#define VG_W			__WINDOW_WIDTH

/* Filler for the EXTRA argument of the button macros when a button needs
 * no extra keyword: the menu precompiler warns about an empty macro
 * argument ("too few define parms"), so an empty slot gets this harmless
 * keyword instead (every item is visible anyway). */
#define VG_NOEXTRA		visible 1

/* top bar (same height as main.menu's) */
#define VG_TOP_H		40

/* left rail: the hub's numbers (main.menu RAIL_*, BIG_*, SMALL_*) so the
 * main menu and these pages switch without a jump. In game there are five
 * big entries (hub: four), so the small ones start one step lower. */
#define VG_RAIL_X		14
#define VG_RAIL_W		(110+(VG_W-640)*.12)
#define VG_BIG_Y		58
#define VG_BIG_H		26
#define VG_BIG_STEP		29
#define VG_SMALL_H		19
#define VG_SMALL_STEP	21
#define VG_IG_SMALL_Y	207		/* in game: below 5 big entries (mockup 466 px) */
#define VG_HUB_SMALL_Y	184		/* main menu: below 4 big entries (= main.menu) */

/* content column: from the rail to 14 units before the right edge */
#define VG_CX			(VG_RAIL_X+VG_RAIL_W+16)
#define VG_CW			(VG_W-14-VG_CX)
#define VG_CR			(VG_W-14)				/* right edge of the content */

/* page head: crumb line, big title, optional tab row */
#define VG_CRUMB_Y		55
#define VG_TITLE_Y		64
#define VG_TABS_Y		91
#define VG_TABS_H		23
/* body: below the tabs (pages with tabs) or below the title (pages
 * without), down to the button row */
#define VG_BODY_Y		137
#define VG_BODY_Y_NOTAB	92
#define VG_BODY_B		421
#define VG_BUTTONS_Y	429
#define VG_BUTTON_H		18

/* two body columns (options, vote misc, server info) */
#define VG_COL_GAP		11
#define VG_COL_W		((VG_CW-VG_COL_GAP)*.5)
#define VG_COL_X(N)		(VG_CX+(N)*(VG_COL_W+VG_COL_GAP))

/* form rows inside a column panel: 18 units a row (mockup 40 px),
 * section heads 18 units, 11 units padding left and right */
/* A page with many rows (options) may define VG_ROW_H before it
 * includes this file: the mockup's 17.8 (40 px at 1080p) fits ~14 rows
 * per column, the long option pages use 14.5 and split into pages. */
#ifndef VG_ROW_H
#define VG_ROW_H		17.8
#endif
#define VG_ROW_PAD		11
#define VG_ROW_IN_W		(VG_COL_W-2*VG_ROW_PAD)
/* the value column (box, slider, key cap) starts at 58 % of the row,
 * like the mockup's 270 px boxes in a 690 px row */
#define VG_VALUE_X		(VG_ROW_IN_W*.6)

/* ------------------------------------------------------------------ */
/* palette (mockup base.css, the same numbers as main.menu)            */
/* ------------------------------------------------------------------ */

#define VG_COL_TEXT		.91 .89 .86 1		/* #e8e3dc */
#define VG_COL_LABEL	.79 .76 .72 1		/* #c9c2b8 form labels */
#define VG_COL_MUTED	.54 .52 .48 1		/* #8a847b */
#define VG_COL_DIM		.36 .33 .30 1		/* #5c554c */
#define VG_COL_RED		.90 .28 .30 1		/* #E5484D */
#define VG_COL_REDSOFT	.95 .55 .51 1		/* #F28B82 */
#define VG_COL_BORDER	.17 .15 .14 1		/* #2b2723 */
#define VG_COL_MID		.29 .27 .24 1		/* #4a443d */
#define VG_COL_LINE		.10 .09 .08 1		/* #1a1714 row separators */
#define VG_COL_BTN		.06 .052 .045 1	/* button face, opaque (covers its greyed twin) */
#define VG_COL_BTNHOV	.55 .10 .10 1		/* button face under the mouse */
#define VG_COL_BTNRED	.52 .09 .09 1		/* primary button face (OK, APPLY, YES) */
#define VG_COL_WHITE	1 1 1 1

/* ------------------------------------------------------------------ */
/* plain building blocks                                               */
/* ------------------------------------------------------------------ */

/* A fixed text (translated when the menu loads). Name from the text, like
 * main.menu's HUB_TEXT; ALIGNX is the text offset inside the rect. */
#define VG_TEXT(X, Y, WD, HT, TEXT, FONT, SCALE, ALIGN, ALIGNX, COLOR)		\
	itemDef {																\
		name		"vgt" ## TEXT												\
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

/* A text that shows a cvar (live values from ui_vg_ingame.c). Left
 * aligned on purpose: the menu code caches a text's width once, so a
 * right-aligned cvar text keeps the width of its first value (see
 * main.menu). Right-aligned live values are ownerdraws. */
#define VG_CVARTEXT(X, Y, WD, HT, CVAR, FONT, SCALE, COLOR)					\
	itemDef {																\
		name		"vgc" ## CVAR												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_TEXT											\
		textfont	FONT													\
		textscale	SCALE													\
		textalignx	0														\
		textaligny	$evalfloat(HT-2)										\
		forecolor	COLOR													\
		cvar		CVAR													\
		visible		1														\
		decoration															\
	}

/* A panel: dark surface (hub_card texture) with a 1 px border. */
#define VG_PANEL(X, Y, WD, HT)												\
	itemDef {																\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_card"						\
		border		WINDOW_BORDER_FULL										\
		bordercolor	VG_COL_BORDER											\
		visible		1														\
		decoration															\
	}

/* A filled rectangle (lines, separators, dim overlays). */
#define VG_FILL(X, Y, WD, HT, COLOR)											\
	itemDef {																\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	COLOR													\
		visible		1														\
		decoration															\
	}

/* An ownerdraw of ui_vg_ingame.c (UI_VG_IG_* in menudef.h). */
#define VG_OWNERDRAW(X, Y, WD, HT, ID, SPECIAL)								\
	itemDef {																\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		ownerdraw	ID														\
		special		SPECIAL													\
		visible		1														\
		decoration															\
	}

/* Section head inside a panel ("PLAYER", "CHAT", ...): letter-spaced
 * mono caps in the muted colour over a 1 px line, like the mockup. */
#define VG_SECTION(X, Y, WD, TEXT)											\
	VG_TEXT(X, Y+5, WD, 9, TEXT, UI_FONT_COURBD_21, .145, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED) \
	VG_FILL(X, Y+15.5, WD, .6, VG_COL_BORDER)

/* ------------------------------------------------------------------ */
/* buttons                                                             */
/* ------------------------------------------------------------------ */

/* A button in the hub look: dark face, mid-grey frame, white text on a
 * red face under the mouse / keyboard focus. NAME must be unique in the
 * page (it is the target of the colour scripts); variants of one button
 * that are never shown together (referee/rcon twins) may share it.
 * EXTRA takes item keywords (cvarTest/showCvar, voteFlag, settingEnabled,
 * ownerdrawFlag, tooltip ...) or nothing. The face is opaque so a
 * button covers its greyed twin (VG_GHOST) exactly. */
#define VG_BUTTON(NAME, X, Y, WD, HT, TEXT, SCALE, ACTION, EXTRA)			\
	itemDef {																\
		name		NAME													\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_BUTTON										\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	SCALE													\
		textalign	ITEM_ALIGN_CENTER										\
		textalignx	$evalfloat((WD)*.5)										\
		textaligny	$evalfloat((HT)*.5+SCALE*21)							\
		style		WINDOW_STYLE_FILLED										\
		backcolor	VG_COL_BTN												\
		border		WINDOW_BORDER_FULL										\
		bordercolor	VG_COL_MID												\
		forecolor	VG_COL_TEXT												\
		visible		1														\
		EXTRA																\
		mouseEnter { setitemcolor NAME backcolor VG_COL_BTNHOV ; setitemcolor NAME bordercolor VG_COL_RED ; setitemcolor NAME forecolor VG_COL_WHITE }	\
		mouseExit { setitemcolor NAME backcolor VG_COL_BTN ; setitemcolor NAME bordercolor VG_COL_MID ; setitemcolor NAME forecolor VG_COL_TEXT }	\
		onFocus { setitemcolor NAME backcolor VG_COL_BTNHOV ; setitemcolor NAME bordercolor VG_COL_RED ; setitemcolor NAME forecolor VG_COL_WHITE }	\
		leaveFocus { setitemcolor NAME backcolor VG_COL_BTN ; setitemcolor NAME bordercolor VG_COL_MID ; setitemcolor NAME forecolor VG_COL_TEXT }	\
		action {															\
			setitemcolor NAME backcolor VG_COL_BTN ;							\
			setitemcolor NAME bordercolor VG_COL_MID ;						\
			setitemcolor NAME forecolor VG_COL_TEXT ;						\
			play "sound/menu/select.wav" ;									\
			ACTION															\
		}																	\
	}

/* The primary button of a page or dialog (OK, APPLY, YES): red face. */
#define VG_BUTTONRED(NAME, X, Y, WD, HT, TEXT, SCALE, ACTION, EXTRA)		\
	itemDef {																\
		name		NAME													\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_BUTTON										\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	SCALE													\
		textalign	ITEM_ALIGN_CENTER										\
		textalignx	$evalfloat((WD)*.5)										\
		textaligny	$evalfloat((HT)*.5+SCALE*21)							\
		style		WINDOW_STYLE_FILLED										\
		backcolor	VG_COL_BTNRED											\
		border		WINDOW_BORDER_FULL										\
		bordercolor	VG_COL_RED												\
		forecolor	VG_COL_WHITE											\
		visible		1														\
		EXTRA																\
		mouseEnter { setitemcolor NAME backcolor .68 .13 .13 1 }			\
		mouseExit { setitemcolor NAME backcolor VG_COL_BTNRED }				\
		onFocus { setitemcolor NAME backcolor .68 .13 .13 1 }				\
		leaveFocus { setitemcolor NAME backcolor VG_COL_BTNRED }			\
		action {															\
			setitemcolor NAME backcolor VG_COL_BTNRED ;						\
			play "sound/menu/select.wav" ;									\
			ACTION															\
		}																	\
	}

/* The greyed-out twin of a button: same rect and text, dim, no action.
 * ETL does not paint an item whose vote flag (voteFlag) or server
 * setting (settingEnabled/settingDisabled) says no - the button simply
 * vanished. The mockup shows such a vote greyed instead, so every vote
 * button sits on its ghost: allowed = the button covers the ghost,
 * not allowed = only the ghost shows. TEXT must not contain "^_". */
// Opaque face (stage 3): at alpha .7 the HUD behind the in-game menu
// (e.g. the round timer) showed through a greyed button.
#define VG_GHOST(X, Y, WD, HT, TEXT, SCALE)									\
	itemDef {																\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_TEXT											\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	SCALE													\
		textalign	ITEM_ALIGN_CENTER										\
		textalignx	$evalfloat((WD)*.5)										\
		textaligny	$evalfloat((HT)*.5+SCALE*21)							\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.04 .035 .03 1											\
		border		WINDOW_BORDER_FULL										\
		bordercolor	VG_COL_BORDER											\
		forecolor	VG_COL_DIM												\
		visible		1														\
		decoration															\
	}

/* The greyed-out twin of a form value (stage 3 fix): the value box of
 * a vote row whose vote the server switched off. A form item with a
 * voteFlag (the time limit field, the warm-up damage and game type
 * lists of VOTE -> MISC) is not painted at all when the vote is off, so
 * the row showed its label and a grey OK but no value box - it looked
 * broken ("Time Limit" on servers with vote_allow_timelimit 0, the ETL
 * default). The ghost sits under the item at the same value column
 * (box from VALX-4 to the item's right edge, like Item_VgPaintValueBox
 * in ui_menuitem.c): an allowed vote paints its own box over it, a
 * switched-off one leaves this dim box with a dash. X, Y, WD, HT = the
 * item's rect, VALX its vgValueX. */
// Opaque face (stage 3): at alpha .7 the HUD behind the in-game menu
// (e.g. the round timer) showed through a greyed button.
#define VG_VALUEGHOST(X, Y, WD, HT, VALX)										\
	itemDef {																\
		rect		$evalfloat((X)+(VALX)-4) $evalfloat(Y) $evalfloat((WD)-(VALX)+4) $evalfloat(HT)	\
		type		ITEM_TYPE_TEXT											\
		text		"-"														\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	.165													\
		textalign	ITEM_ALIGN_LEFT											\
		textalignx	4														\
		textaligny	10														\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.04 .035 .03 1											\
		border		WINDOW_BORDER_FULL										\
		bordercolor	VG_COL_BORDER											\
		forecolor	VG_COL_DIM												\
		visible		1														\
		decoration															\
	}

/* ------------------------------------------------------------------ */
/* rail                                                                */
/* ------------------------------------------------------------------ */

/* A rail entry, main.menu's HUB_RAILBUTTON: the hover look (red gradient
 * with a bright left edge, hub_hover texture) is a hidden decoration that
 * the button shows on mouseEnter / focus. NAME starts with "vgr_" so
 * ui_vg_ingame.c can take a stale hover off (UI_VgIg_ClearStaleHover)
 * and shrink all rail texts by one factor (UI_VgIg_FitTexts). EXTRA as
 * in VG_BUTTON. */
#define VG_RAILBUTTON(NAME, Y, HT, TEXT, SCALE, ACTION, EXTRA)				\
	itemDef {																\
		name		NAME ## "_hov"												\
		rect		VG_RAIL_X $evalfloat(Y) $evalfloat(VG_RAIL_W) $evalfloat(HT)	\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_hover"						\
		visible		0														\
		decoration															\
	}																		\
	itemDef {																\
		name		NAME													\
		rect		VG_RAIL_X $evalfloat(Y) $evalfloat(VG_RAIL_W) $evalfloat(HT)	\
		type		ITEM_TYPE_BUTTON										\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_27										\
		textscale	SCALE													\
		textalign	ITEM_ALIGN_LEFT											\
		textalignx	13														\
		textaligny	$evalfloat((HT)*.5+SCALE*22)							\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.055 .047 .04 .6										\
		forecolor	VG_COL_TEXT												\
		visible		1														\
		EXTRA																\
		mouseEnter { show NAME ## "_hov" ; setitemcolor NAME forecolor VG_COL_WHITE }	\
		mouseExit { hide NAME ## "_hov" ; setitemcolor NAME forecolor VG_COL_TEXT }	\
		onFocus { show NAME ## "_hov" ; setitemcolor NAME forecolor VG_COL_WHITE }	\
		leaveFocus { hide NAME ## "_hov" ; setitemcolor NAME forecolor VG_COL_TEXT }	\
		action {															\
			hide NAME ## "_hov" ;												\
			setitemcolor NAME forecolor VG_COL_TEXT ;						\
			play "sound/menu/select.wav" ;									\
			ACTION															\
		}																	\
	}

/* The marker of the page the player is on: the hover look, always shown
 * (drawn before the rail, so the entry's text sits on it). */
/* No rail entry marked (the ESC overview): an empty item, because a
 * macro argument must not be empty (precompiler warning). */
#define VG_NOMARK															\
	itemDef {																\
		rect		0 0 0 0													\
		visible		0														\
		decoration															\
	}

/* The mark of the page's own rail entry. It is the MARK argument of the
 * shell macros, so it is drawn before the rail buttons and their texts
 * stay on top of it (drawn after them it covered the text). */
#define VG_RAILMARK(Y, HT)													\
	itemDef {																\
		rect		VG_RAIL_X $evalfloat(Y) $evalfloat(VG_RAIL_W) $evalfloat(HT)	\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_hover"						\
		visible		1														\
		decoration															\
	}

/* Rows of the rails, for VG_RAILMARK. */
#define VG_IG_LIMBO_Y		VG_BIG_Y
#define VG_IG_VOTE_Y		(VG_BIG_Y+VG_BIG_STEP)
#define VG_IG_INFO_Y		(VG_BIG_Y+2*VG_BIG_STEP)
#define VG_IG_OPTIONS_Y		(VG_BIG_Y+3*VG_BIG_STEP)
#define VG_IG_ADMIN_Y		(VG_BIG_Y+4*VG_BIG_STEP)
#define VG_IG_FAVORITE_Y	VG_IG_SMALL_Y
#define VG_IG_CHANGELOG_Y	(VG_IG_SMALL_Y+VG_SMALL_STEP)
#define VG_IG_DISCONNECT_Y	(VG_IG_SMALL_Y+2*VG_SMALL_STEP)
#define VG_IG_EXIT_Y		(VG_IG_SMALL_Y+3*VG_SMALL_STEP)
#define VG_HUB_OPTIONS_Y	(VG_BIG_Y+3*VG_BIG_STEP)
#define VG_HUB_CHANGELOG_Y	(VG_HUB_SMALL_Y+2*VG_SMALL_STEP)

/* Mark the rail entry of this page, in game or in the main menu.
 * VG_MARK_OPTIONS / VG_MARK_CHANGELOG work in both shells. */
#define VG_MARK_BIG(Y)		VG_RAILMARK(Y, VG_BIG_H)
#define VG_MARK_SMALL(Y)	VG_RAILMARK(Y, VG_SMALL_H)
#ifdef FUI
#define VG_MARK_OPTIONS		VG_MARK_BIG(VG_HUB_OPTIONS_Y)
#define VG_MARK_CHANGELOG	VG_MARK_SMALL(VG_HUB_CHANGELOG_Y)
#else
#define VG_MARK_OPTIONS		VG_MARK_BIG(VG_IG_OPTIONS_Y)
#define VG_MARK_CHANGELOG	VG_MARK_SMALL(VG_IG_CHANGELOG_Y)
#endif

/* ------------------------------------------------------------------ */
/* the shells                                                          */
/* ------------------------------------------------------------------ */

/* Backdrop in game: the game stays visible, darker on the left where the
 * rail is (hub_shade: opaque under the rail, 55 % on the right) plus an
 * even 50 % dim, so the right side ends near the mockup's 78 %. */
#define VG_BACKDROP_INGAME													\
	VG_FILL(0, 0, VG_W, 480, .04 .035 .03 .5)								\
	itemDef {																\
		rect		0 0 $evalfloat(VG_W) 480									\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_shade"						\
		visible		1														\
		decoration															\
	}

/* Backdrop in the main menu: main.menu's glow + shade (background_1,
 * opened by main_opener, stays under it). */
#define VG_BACKDROP_HUB														\
	itemDef {																\
		rect		0 0 $evalfloat(VG_W) 480									\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_glow"						\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		rect		0 0 $evalfloat(VG_W) 480									\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_shade"						\
		visible		1														\
		decoration															\
	}

/* Top bar, both shells: bar, red line, emblem, VANGUARD^1MOD and the
 * crumb under it (SUB, e.g. _("IN GAME ^1//^9 OPTIONS")). */
#define VG_TOPBAR(SUB)														\
	VG_FILL(0, 0, VG_W, VG_TOP_H, .055 .047 .04 .94)							\
	itemDef {																\
		rect		0 VG_TOP_H $evalfloat(VG_W) .6							\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_redline"						\
		visible		1														\
		decoration															\
	}																		\
	itemDef {																\
		rect		14 5 30 30												\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/logo_small"						\
		visible		1														\
		decoration															\
	}																		\
	VG_TEXT(52, 6, 160, 18, "VANGUARD^1MOD", UI_FONT_ARIBLK_27, .3, ITEM_ALIGN_LEFT, 0, VG_COL_TEXT) \
	VG_TEXT(53, 25, 200, 9, SUB, UI_FONT_COURBD_21, .14, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED)

/* Bottom: version left, key hints right (ownerdraw, measured and
 * translated in ui_vg_ingame.c). HINTS: 0 = ESC back to game + ENTER
 * select, 1 = ESC back + arrows change + ENTER select, 2 = ESC back +
 * ENTER select. */
#define VG_FOOTER(HINTS)														\
	VG_TEXT(VG_RAIL_X, 450, VG_RAIL_W+40, 12, ETLEGACY_VERSION, UI_FONT_COURBD_21, .19, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED) \
	VG_OWNERDRAW(VG_W-14-300, 453, 300, 12, UI_VG_IG_KEYS, HINTS)

/* In-game rail. MENU is the page's own menu name (closed by every entry
 * that leaves the page). Entries and actions as in the old
 * ingame_main.menu, with two changes that the one-menu-per-page model
 * needs: VOTE simply opens the vote page (the page itself shows the
 * "voting is disabled" box, ingame_vote.menu onOpen), and every entry
 * that leaves the page closes it first. FAVORITE, DISCONNECT and EXIT
 * open their dialog over the page, which stays open behind it. ADMIN
 * (players with an admin level only, ui_vg_adminlevel from
 * ui_vg_admin.c) runs /vg_adminmenu, which closes every menu itself. */
#define VG_SHELL_INGAME(MENU, SUB, MARK)												\
	VG_BACKDROP_INGAME														\
	VG_TOPBAR(SUB)															\
	MARK																	\
	VG_OWNERDRAW(VG_W*.5-180, 8, 360, 24, UI_VG_IG_MATCH, 0)				\
	VG_OWNERDRAW(VG_W-14-200, 5, 200, 30, UI_VG_IG_PLAYER, 0)				\
	VG_RAILBUTTON("vgr_limbo", VG_IG_LIMBO_Y, VG_BIG_H, _("MSGID_MENU_INGAME_LIMBO_MENU"), .24, exec "openlimbomenu" ; close MENU, tooltip _("Select your team, class, weapon and spawnpoint")) \
	VG_RAILBUTTON("vgr_vote", VG_IG_VOTE_Y, VG_BIG_H, _("MSGID_MENU_INGAME_VOTE"), .24, close MENU ; open ingame_vote, cvarTest "authLevel" showCVar { RL_NONE }) \
	VG_RAILBUTTON("vgr_vote", VG_IG_VOTE_Y, VG_BIG_H, _("MSGID_MENU_INGAME_REFEREE"), .24, close MENU ; open ingame_vote, cvarTest "authLevel" showCVar { RL_REFEREE }) \
	VG_RAILBUTTON("vgr_vote", VG_IG_VOTE_Y, VG_BIG_H, _("MSGID_MENU_INGAME_RCON"), .24, close MENU ; open ingame_vote, cvarTest "authLevel" showCVar { RL_RCON }) \
	VG_RAILBUTTON("vgr_info", VG_IG_INFO_Y, VG_BIG_H, _("MSGID_MENU_INGAME_SERVER_INFO"), .24, close MENU ; open ingame_serverinfo, tooltip _("Print all server info")) \
	VG_RAILBUTTON("vgr_options", VG_IG_OPTIONS_Y, VG_BIG_H, _("MSGID_MENU_INGAME_OPTIONS"), .24, close MENU ; open options, tooltip _("Set available game options")) \
	VG_RAILBUTTON("vgr_admin", VG_IG_ADMIN_Y, VG_BIG_H, _("^_ADMIN"), .24, exec "vg_adminmenu", tooltip _("Admin menu: players, admin actions and the admin panel") cvarTest "ui_vg_adminlevel" hideCvar { "0" ; "" }) \
	VG_OWNERDRAW(VG_RAIL_X+VG_RAIL_W-40, VG_IG_ADMIN_Y+8, 32, 10, UI_VG_IG_ADMINCHIP, 0) \
	VG_RAILBUTTON("vgr_favorite", VG_IG_FAVORITE_Y, VG_SMALL_H, _("MSGID_MENU_INGAME_FAVORITE"), .18, uiScript clientCheckFavorite ; conditionalScript cg_ui_favorite 0 ( "open popupRemoveFavorite" ) ( "open popupAddFavorite" ), tooltip _("Set or unset this server as favorite")) \
	VG_RAILBUTTON("vgr_changelog", VG_IG_CHANGELOG_Y, VG_SMALL_H, _("MSGID_MENU_INGAME_CHANGELOG"), .18, setcvar ui_changelog_ingame 1 ; close MENU ; open changelog_popup, tooltip _("Browse changelog files")) \
	VG_RAILBUTTON("vgr_disconnect", VG_IG_DISCONNECT_Y, VG_SMALL_H, _("MSGID_MENU_INGAME_DISCONNECT"), .18, clearFocus ; open ingame_disconnect, tooltip _("Disconnect your connection from current server")) \
	VG_RAILBUTTON("vgr_exit", VG_IG_EXIT_Y, VG_SMALL_H, _("MSGID_MENU_INGAME_EXIT"), .18, clearFocus ; open quit, tooltip _("Don't press this. Be warned!"))

/* Main-menu rail (main.menu's buttons and actions). Every entry that
 * leaves the page closes it AND main: the changelog page is opened from
 * main.menu while main stays open (its old popup behaviour), and the
 * next menu must not land on top of a still open main. */
#define VG_SHELL_HUB(MENU, SUB, MARK)												\
	VG_BACKDROP_HUB															\
	VG_TOPBAR(SUB)															\
	MARK																	\
	itemDef {																\
		rect		$evalfloat(VG_W-14-200) 5 200 30							\
		ownerdraw	UI_VG_HUB_AVATAR										\
		visible		1														\
		decoration															\
	}																		\
	VG_RAILBUTTON("vgr_play", VG_BIG_Y, VG_BIG_H, _("MSGID_MENU_MAIN_PLAY"), .24, close MENU ; close main ; uiScript UpdateFilter ; uiScript ServerSort 2 ; open playonline, VG_NOEXTRA) \
	VG_HUB_HOSTBUTTON_M(MENU)												\
	VG_RAILBUTTON("vgr_replays", VG_BIG_Y+2*VG_BIG_STEP, VG_BIG_H, _("MSGID_MENU_MAIN_REPLAYS"), .24, close MENU ; close main ; open viewreplay, VG_NOEXTRA) \
	VG_RAILBUTTON("vgr_options", VG_BIG_Y+3*VG_BIG_STEP, VG_BIG_H, _("MSGID_MENU_MAIN_OPTIONS"), .24, close MENU ; close main ; open options, VG_NOEXTRA) \
	VG_RAILBUTTON("vgr_profile", VG_HUB_SMALL_Y, VG_SMALL_H, _("MSGID_MENU_MAIN_PROFILE"), .18, close MENU ; close main ; open profile, VG_NOEXTRA) \
	VG_RAILBUTTON("vgr_mods", VG_HUB_SMALL_Y+VG_SMALL_STEP, VG_SMALL_H, _("MSGID_MENU_MAIN_MODS"), .18, close MENU ; close main ; open mods, VG_NOEXTRA) \
	VG_RAILBUTTON("vgr_changelog", VG_HUB_SMALL_Y+2*VG_SMALL_STEP, VG_SMALL_H, _("MSGID_MENU_MAIN_CHANGELOG"), .18, close MENU ; open main ; setcvar ui_changelog_ingame 0 ; open changelog_popup, VG_NOEXTRA) \
	VG_RAILBUTTON("vgr_credits", VG_HUB_SMALL_Y+3*VG_SMALL_STEP, VG_SMALL_H, _("MSGID_MENU_MAIN_CREDITS"), .18, close MENU ; close main ; open credits_vanguardmod, VG_NOEXTRA) \
	VG_RAILBUTTON("vgr_exit", VG_HUB_SMALL_Y+4*VG_SMALL_STEP, VG_SMALL_H, _("MSGID_MENU_MAIN_QUIT"), .18, clearFocus ; open quit, VG_NOEXTRA)

/* HOST needs MENU too but is left out on Android (as in main.menu): a
 * macro with the menu name as argument, empty on Android. */
#ifdef ANDROID
#define VG_HUB_HOSTBUTTON_M(MENU)
#else
#define VG_HUB_HOSTBUTTON_M(MENU)	VG_RAILBUTTON("vgr_host", VG_BIG_Y+VG_BIG_STEP, VG_BIG_H, _("MSGID_MENU_MAIN_HOST"), .24, close MENU ; close main ; uiScript loadArenas ; uiScript initHostGameFeatures ; open hostgame, VG_NOEXTRA)
#endif

/* The shell of a page that exists in both places (options, changelog):
 * picked by FUI at load time. */
#ifdef FUI
#define VG_SHELL(MENU, SUB_INGAME, SUB_HUB, MARK)	VG_SHELL_HUB(MENU, SUB_HUB, MARK)
#else
#define VG_SHELL(MENU, SUB_INGAME, SUB_HUB, MARK)	VG_SHELL_INGAME(MENU, SUB_INGAME, MARK)
#endif

/* ------------------------------------------------------------------ */
/* page head                                                           */
/* ------------------------------------------------------------------ */

/* Crumb ("OPTIONS ^1//^9 GAME") and big title of a page. */
#define VG_PAGEHEAD(CRUMB, TITLE)												\
	VG_TEXT(VG_CX, VG_CRUMB_Y, VG_CW, 9, CRUMB, UI_FONT_COURBD_21, .145, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED) \
	VG_TEXT(VG_CX, VG_TITLE_Y, VG_CW, 20, TITLE, UI_FONT_ARIBLK_27, .34, ITEM_ALIGN_LEFT, 0, VG_COL_TEXT)

/* Tab row: the 1 px line under the tabs, then VG_TAB / VG_TABON per tab.
 * X = left edge of the tab (relative to the content column), WD its
 * width. The active tab is a decoration with the red underline and a
 * faint red glow; the others are buttons that switch the page. */
#define VG_TABLINE															\
	VG_FILL(VG_CX, VG_TABS_Y+VG_TABS_H, VG_CW, .6, VG_COL_BORDER)

#define VG_TAB(NAME, X, WD, TEXT, ACTION)										\
	itemDef {																\
		name		NAME													\
		rect		$evalfloat(VG_CX+X) VG_TABS_Y $evalfloat(WD) VG_TABS_H		\
		type		ITEM_TYPE_BUTTON										\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	.2														\
		textalign	ITEM_ALIGN_CENTER										\
		textalignx	$evalfloat((WD)*.5)										\
		textaligny	16														\
		forecolor	VG_COL_MUTED											\
		visible		1														\
		mouseEnter { setitemcolor NAME forecolor VG_COL_WHITE }				\
		mouseExit { setitemcolor NAME forecolor VG_COL_MUTED }				\
		onFocus { setitemcolor NAME forecolor VG_COL_WHITE }				\
		leaveFocus { setitemcolor NAME forecolor VG_COL_MUTED }				\
		action {															\
			setitemcolor NAME forecolor VG_COL_MUTED ;						\
			play "sound/menu/select.wav" ;									\
			ACTION															\
		}																	\
	}

#define VG_TABON(X, WD, TEXT)													\
	VG_FILL(VG_CX+X, VG_TABS_Y, WD, VG_TABS_H, .6 .11 .11 .16)				\
	VG_FILL(VG_CX+X, VG_TABS_Y+VG_TABS_H-1.2, WD, 1.4, VG_COL_RED)			\
	VG_TEXT(VG_CX+X, VG_TABS_Y, WD, 18, TEXT, UI_FONT_ARIBLK_16, .2, ITEM_ALIGN_CENTER, (WD)*.5, VG_COL_WHITE)

/* ------------------------------------------------------------------ */
/* form rows (options pages)                                           */
/* ------------------------------------------------------------------ */

/* A form row inside column N (0 left, 1 right) at row Y (absolute).
 * Label left in the label colour, value at the fixed value column
 * (vgValueX, see itemDef_t.vgValueX in src/ui/ui_shared.h), a separator
 * line under the row. The value box, slider track and key cap are drawn
 * by the item itself (ui_menuitem.c). Names: "vgf" + label, the same
 * pattern as menumacros.h's "yn"/"multi"/... prefixes. */
#define VG_ROWX(N)		(VG_COL_X(N)+VG_ROW_PAD)
#define VG_ROWLINE(N, Y)	VG_FILL(VG_ROWX(N), Y+VG_ROW_H-.5, VG_ROW_IN_W, .5, VG_COL_LINE)

#define VG_FORMITEM(PREFIX, TYPE, N, Y, TEXT, BODY, TOOLTIP)					\
	itemDef {																\
		name		PREFIX ## TEXT											\
		rect		$evalfloat(VG_ROWX(N)) $evalfloat(Y+1.5) $evalfloat(VG_ROW_IN_W) $evalfloat(VG_ROW_H-3)	\
		type		TYPE													\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	.165													\
		textalign	ITEM_ALIGN_LEFT											\
		textalignx	0														\
		textaligny	$evalfloat(VG_ROW_H*.5+2.5)													\
		vgValueX	$evalfloat(VG_VALUE_X+4)									\
		forecolor	VG_COL_LABEL											\
		visible		1														\
		BODY																\
		tooltip		TOOLTIP													\
		mouseEnter { setitemcolor PREFIX ## TEXT forecolor VG_COL_WHITE }	\
		mouseExit { setitemcolor PREFIX ## TEXT forecolor VG_COL_LABEL }		\
		action { play "sound/menu/filter.wav" }								\
	}																		\
	VG_ROWLINE(N, Y)

/* YESNO / MULTI / MULTIACTION / SLIDER / BIND / EDITFIELD rows. The
 * cvars, value lists, ranges, actions and tooltips are the ones of the
 * upstream rows they replace (menumacros.h YESNO, MULTI, ...). */
#define VG_YESNO(N, Y, TEXT, CVAR, TOOLTIP)									\
	VG_FORMITEM("vgf", ITEM_TYPE_YESNO, N, Y, TEXT, cvar CVAR, TOOLTIP)

#define VG_MULTI(N, Y, TEXT, CVAR, LIST, TOOLTIP)								\
	VG_FORMITEM("vgf", ITEM_TYPE_MULTI, N, Y, TEXT, cvar CVAR LIST, TOOLTIP)

/* MULTI with an action after the value changed (vid settings etc.) */
#define VG_MULTIACTION(N, Y, TEXT, CVAR, LIST, ACTION, TOOLTIP)				\
	itemDef {																\
		name		"vgf" ## TEXT											\
		rect		$evalfloat(VG_ROWX(N)) $evalfloat(Y+1.5) $evalfloat(VG_ROW_IN_W) $evalfloat(VG_ROW_H-3)	\
		type		ITEM_TYPE_MULTI											\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	.165													\
		textalign	ITEM_ALIGN_LEFT											\
		textalignx	0														\
		textaligny	$evalfloat(VG_ROW_H*.5+2.5)													\
		vgValueX	$evalfloat(VG_VALUE_X+4)									\
		forecolor	VG_COL_LABEL											\
		cvar		CVAR													\
		LIST																\
		visible		1														\
		tooltip		TOOLTIP													\
		mouseEnter { setitemcolor "vgf" ## TEXT forecolor VG_COL_WHITE }		\
		mouseExit { setitemcolor "vgf" ## TEXT forecolor VG_COL_LABEL }		\
		action { play "sound/menu/filter.wav" ; ACTION }						\
	}																		\
	VG_ROWLINE(N, Y)

/* YESNO with an action (upstream YESNOACTION) */
#define VG_YESNOACTION(N, Y, TEXT, CVAR, ACTION, TOOLTIP)						\
	itemDef {																\
		name		"vgf" ## TEXT											\
		rect		$evalfloat(VG_ROWX(N)) $evalfloat(Y+1.5) $evalfloat(VG_ROW_IN_W) $evalfloat(VG_ROW_H-3)	\
		type		ITEM_TYPE_YESNO											\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	.165													\
		textalign	ITEM_ALIGN_LEFT											\
		textalignx	0														\
		textaligny	$evalfloat(VG_ROW_H*.5+2.5)													\
		vgValueX	$evalfloat(VG_VALUE_X+4)									\
		forecolor	VG_COL_LABEL											\
		cvar		CVAR													\
		visible		1														\
		tooltip		TOOLTIP													\
		mouseEnter { setitemcolor "vgf" ## TEXT forecolor VG_COL_WHITE }		\
		mouseExit { setitemcolor "vgf" ## TEXT forecolor VG_COL_LABEL }		\
		action { play "sound/menu/filter.wav" ; ACTION }						\
	}																		\
	VG_ROWLINE(N, Y)

/* SLIDER: CVARFLOAT = "cvar" default min max, as upstream; the number at
 * the right end of the row is the cvar shown by a text item (upstream's
 * CVARFLOATLABEL next to every slider). NUMCVAR is that cvar. */
#define VG_SLIDER(N, Y, TEXT, CVARFLOAT, NUMCVAR, TOOLTIP)					\
	VG_FORMITEM("vgs", ITEM_TYPE_SLIDER, N, Y, TEXT, cvarFloat CVARFLOAT, TOOLTIP) \
	itemDef {																\
		rect		$evalfloat(VG_ROWX(N)+VG_ROW_IN_W-40) $evalfloat(Y+1.5) 40 $evalfloat(VG_ROW_H-3)	\
		type		ITEM_TYPE_TEXT											\
		textfont	UI_FONT_COURBD_21										\
		textscale	.16														\
		textalign	ITEM_ALIGN_RIGHT										\
		textalignx	40														\
		textaligny	$evalfloat(VG_ROW_H*.5+2.5)													\
		forecolor	VG_COL_TEXT												\
		cvar		NUMCVAR													\
		textasfloat															\
		visible		1														\
		decoration															\
	}

#define VG_BIND(N, Y, TEXT, CMD, TOOLTIP)										\
	VG_FORMITEM("vgk", ITEM_TYPE_BIND, N, Y, TEXT, cvar CMD, TOOLTIP)

/* EDITFIELD: MAXCHARS / MAXPAINT as upstream */
#define VG_EDIT(N, Y, TEXT, CVAR, MAXCHARS, MAXPAINT, TOOLTIP)				\
	VG_FORMITEM("vge", ITEM_TYPE_EDITFIELD, N, Y, TEXT, cvar CVAR maxChars MAXCHARS maxPaintChars MAXPAINT, TOOLTIP)

/* NUMERICFIELD (digits only) */
#define VG_NUMERIC(N, Y, TEXT, CVAR, MAXCHARS, TOOLTIP)						\
	VG_FORMITEM("vge", ITEM_TYPE_NUMERICFIELD, N, Y, TEXT, cvar CVAR maxChars MAXCHARS, TOOLTIP)

/* A column panel for form rows, from VG_BODY_Y to VG_BODY_B. */
#define VG_COLPANEL(N)		VG_PANEL(VG_COL_X(N), VG_BODY_Y, VG_COL_W, VG_BODY_B-VG_BODY_Y)

/* Y of form row R (0-based) counted from a section start S: section
 * head 20 units, then VG_ROW_H per row. Pages chain sections:
 * NEXT = START + 20 + ROWS*VG_ROW_H. */
#define VG_SEC_ROW(S, R)	((S)+20+(R)*VG_ROW_H)
#define VG_SEC_END(S, ROWS)	((S)+20+(ROWS)*VG_ROW_H+2)
#define VG_BODY_TOP		(VG_BODY_Y+5)

/* ------------------------------------------------------------------ */
/* dialogs (disconnect, exit, favorite, tap out, vote disabled, warn)  */
/* ------------------------------------------------------------------ */

/* Dialog frame centred on the screen, over a dim veil that leaves the
 * page behind visible (mockup esc-disconnect): panel, title, red line
 * under the title. The page behind stays open; closing the dialog
 * returns to it. */
#define VG_DLG_W		320
#define VG_DLG_X		((VG_W-VG_DLG_W)*.5)
#define VG_DLG_Y(HT)	((480-(HT))*.5)

#define VG_DIALOG(HT, TITLE)													\
	VG_FILL(0, 0, VG_W, 480, .02 .018 .015 .72)								\
	itemDef {																\
		rect		$evalfloat(VG_DLG_X) $evalfloat(VG_DLG_Y(HT)) VG_DLG_W $evalfloat(HT)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.055 .047 .04 .98										\
		border		WINDOW_BORDER_FULL										\
		bordercolor	VG_COL_MID												\
		visible		1														\
		decoration															\
	}																		\
	VG_TEXT(VG_DLG_X+12, VG_DLG_Y(HT)+8, VG_DLG_W-24, 16, TITLE, UI_FONT_ARIBLK_27, .25, ITEM_ALIGN_LEFT, 0, VG_COL_TEXT) \
	itemDef {																\
		rect		$evalfloat(VG_DLG_X) $evalfloat(VG_DLG_Y(HT)+28) VG_DLG_W .8	\
		style		WINDOW_STYLE_SHADER										\
		background	"ui/assets/vanguardmod/hub_redline"						\
		visible		1														\
		decoration															\
	}

/* The two buttons at the bottom right of a dialog: NO (plain) left of
 * YES (red), like the mockup. */
#define VG_DLG_BTN_W	80
#define VG_DLG_BTNS(HT, NOTEXT, NOACTION, YESTEXT, YESACTION)				\
	VG_BUTTON("vgd_no", VG_DLG_X+VG_DLG_W-12-2*VG_DLG_BTN_W-6, VG_DLG_Y(HT)+(HT)-34, VG_DLG_BTN_W, 22, NOTEXT, .19, NOACTION, VG_NOEXTRA) \
	VG_BUTTONRED("vgd_yes", VG_DLG_X+VG_DLG_W-12-VG_DLG_BTN_W, VG_DLG_Y(HT)+(HT)-34, VG_DLG_BTN_W, 22, YESTEXT, .19, YESACTION, VG_NOEXTRA)

/* ------------------------------------------------------------------ */
/* options pages                                                       */
/* ------------------------------------------------------------------ */

/* HUD EDITOR tab: the HUD editor runs only in game (uiScript edithud
 * closes the menu and starts it); in the main menu the tab shows the
 * "only available in-game" dialog over the page, as the old OPTIONS
 * window did. */
#ifdef FUI
#define VG_OPT_HUDEDITOR(MENU)	open options_customise_hudeditor_fui
#else
#define VG_OPT_HUDEDITOR(MENU)	uiScript edithud ; close MENU
#endif

/* ------------------------------------------------------------------ */
/* vote pages (ingame_vote*.menu)                                      */
/* ------------------------------------------------------------------ */

/* A tab with item keywords (EXTRA: cvarTest/showCvar, voteFlag): the
 * vote tabs exist per auth level, like the old vote menu's buttons. */
#define VG_TABX(NAME, X, WD, TEXT, ACTION, EXTRA)								\
	itemDef {																\
		name		NAME													\
		rect		$evalfloat(VG_CX+X) VG_TABS_Y $evalfloat(WD) VG_TABS_H		\
		type		ITEM_TYPE_BUTTON										\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	.2														\
		textalign	ITEM_ALIGN_CENTER										\
		textalignx	$evalfloat((WD)*.5)										\
		textaligny	16														\
		forecolor	VG_COL_MUTED											\
		visible		1														\
		EXTRA																\
		mouseEnter { setitemcolor NAME forecolor VG_COL_WHITE }				\
		mouseExit { setitemcolor NAME forecolor VG_COL_MUTED }				\
		onFocus { setitemcolor NAME forecolor VG_COL_WHITE }				\
		leaveFocus { setitemcolor NAME forecolor VG_COL_MUTED }				\
		action {															\
			setitemcolor NAME forecolor VG_COL_MUTED ;						\
			play "sound/menu/select.wav" ;									\
			ACTION															\
		}																	\
	}

/* Head of every vote page: crumb, the title by auth level (VOTE /
 * REFEREE / RCON, the old vote window's three titles), the running vote
 * with the F1 / F2 reminder at the right. (The VOTE rail mark is the
 * shell's MARK argument.) */
#define VG_VOTE_TITLE(TEXT, LEVELS)											\
	itemDef {																\
		name		"vgt_votetitle"											\
		rect		$evalfloat(VG_CX) VG_TITLE_Y 300 20						\
		type		ITEM_TYPE_TEXT											\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_27										\
		textscale	.34														\
		textaligny	18														\
		forecolor	VG_COL_TEXT												\
		cvarTest	"authLevel"												\
		showCVar	LEVELS													\
		visible		1														\
		decoration															\
	}

#define VG_VOTE_HEAD(CRUMB)													\
	VG_TEXT(VG_CX, VG_CRUMB_Y, VG_CW, 9, CRUMB, UI_FONT_COURBD_21, .145, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED) \
	VG_VOTE_TITLE(_("VOTE"), { RL_NONE })									\
	VG_VOTE_TITLE(_("REFEREE"), { RL_REFEREE })								\
	VG_VOTE_TITLE(_("RCON"), { RL_RCON })									\
	VG_OWNERDRAW(VG_CR-320, VG_TITLE_Y+8, 320, 10, UI_VG_IG_VOTESTATUS, 0)

/* The tab row of the vote pages: MISC / MAPS / PLAYERS for everybody,
 * BOTS for referees (the old ingame_vote.menu's buttons, same targets,
 * same auth-level and vote-flag rules). MENU is the page's own name. The
 * page draws VG_TABON over its own tab. */
/* Stage 3: the MISC tab got its own, wider width (VG_VOTE_TAB_WM): the
 * German "SONSTIGES" (stage 3 wording, was upstream's "DIVERSE") did not
 * fit the 52 units of "MISC" and ran out of its tab on the left. */
#define VG_VOTE_TAB_MISC_X		0
#define VG_VOTE_TAB_MAPS_X		70
#define VG_VOTE_TAB_PLAYERS_X	126
#define VG_VOTE_TAB_BOTS_X		196
#define VG_VOTE_TAB_W			52
#define VG_VOTE_TAB_WM			66
#define VG_VOTE_TAB_WP			66

#define VG_VOTE_TABS(MENU)														\
	VG_TABLINE																\
	VG_TABX("vgb_tabmisc", VG_VOTE_TAB_MISC_X, VG_VOTE_TAB_WM, _("MISC"), close MENU ; open ingame_vote_misc, cvarTest "authLevel" showCVar { RL_NONE }) \
	VG_TABX("vgb_tabmisc", VG_VOTE_TAB_MISC_X, VG_VOTE_TAB_WM, _("MISC"), close MENU ; open ingame_vote_misc_refrcon, cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }) \
	VG_TABX("vgb_tabmaps", VG_VOTE_TAB_MAPS_X, VG_VOTE_TAB_W, _("MAPS"), close MENU ; open ingame_vote_map, cvarTest "authLevel" showCVar { RL_NONE } voteflag CV_SVF_MAP) \
	VG_TABX("vgb_tabmaps", VG_VOTE_TAB_MAPS_X, VG_VOTE_TAB_W, _("MAPS"), close MENU ; open ingame_vote_map, cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }) \
	VG_TABX("vgb_tabplayers", VG_VOTE_TAB_PLAYERS_X, VG_VOTE_TAB_WP, _("PLAYERS"), close MENU ; open ingame_vote_players, cvarTest "authLevel" showCVar { RL_NONE } voteFlag $evalint(CV_SVF_KICK + CV_SVF_REFEREE + CV_SVF_MUTING)) \
	VG_TABX("vgb_tabplayers", VG_VOTE_TAB_PLAYERS_X, VG_VOTE_TAB_WP, _("PLAYERS"), close MENU ; open ingame_vote_players, cvarTest "authLevel" showCVar { RL_REFEREE RL_RCON }) \
	VG_TABX("vgb_tabbots", VG_VOTE_TAB_BOTS_X, VG_VOTE_TAB_W, _("BOTS"), close MENU ; open ingame_vote_bot, cvarTest "authLevel" showCVar { RL_REFEREE })

#endif /* VG_SHELL_H */
