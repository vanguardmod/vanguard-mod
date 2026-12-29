/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/* vg_adminpage.h - the shared parts of the admin pages in the in-game
 * shell (menu/UI redesign stage 3, owner-approved mockups adm-*):
 *
 *   vg_admin.menu            ADMIN MENU   player list, actions, match, maps
 *   vg_adminpanel.menu       INFO PANEL   RESULTS / BANS / ADMIN CHAT
 *   vg_adminfun.menu         FUN          fun commands, weapon war, insanity
 *   vg_adminbots.menu        BOTS         Omni-bot control
 *   vg_adminbotfreeze.menu   BOT FREEZE   bot freeze test switch + bot basics
 *                                         (v0.25.0-dev4)
 *   vg_adminbanners.menu     BANNERS      server banner editor
 *   vg_adminlevels.menu      LEVELS       admin level editor
 *   vg_adminmaps.menu        MAPS         which maps are played, when
 *
 * Before stage 3 these were 608x448 windows of the old ET look, each
 * with its own BACK / CLOSE buttons. Now every one is a full-screen page
 * like the ESC menu's (etmain/ui/vg_shell.h: one menuDef per page, the
 * rail on the left with ADMIN marked, the match chip on top) with a tab
 * row that replaces the old buttons that led from one window to the
 * other (INFO PANEL, FUN ..., BOTS ..., BANNERS ..., LEVELS ..., BACK).
 *
 * What did NOT change, on purpose (nothing may be lost, docs/ADMIN.md):
 *   - the menu names (C opens them by name: ui_vg_admin.c,
 *     ui_vg_admin_pages.c, /vg_adminmenu [fun|banners|levels|freeze],
 *     /vg_adminpanel [results|bans|chat]);
 *   - the item names C looks for (listboxes vgAdminPlayers,
 *     vgAdminResults, vgPanelResults, vgPanelChat, vgFunResults,
 *     vgBotResults, vgBnrResults, vgLvlResults, vgBnrList, vgLvlList ...:
 *     UI_VgAdmin_ScrollEnd and Menu_SetFeederSelection find them);
 *   - every uiScript, feeder, cvar and tooltip of the old buttons;
 *   - the permission twins (a live button and a greyed twin on the same
 *     rect, picked by the server-sent ui_vg_admp_* / ui_vg_admf_* /
 *     ui_vg_admb_any / ... cvars): see VGA_PBTN;
 *   - the hotkeys (B = BOTS, and the page's own ^_ letters);
 *   - ESC: the admin menu closes the menus, every other admin page goes
 *     back to the admin menu - as before.
 *
 * Include after ui/vg_shell.h. Coordinates: vg_shell.h's virtual
 * 640x480 widened to the screen (VG_CX / VG_CW = content column); all
 * page layouts are fractions of VG_CW so 4:3 (486 units of content)
 * and 16:9 (673 units) both fit.
 */

#ifndef VG_ADMINPAGE_H
#define VG_ADMINPAGE_H

/* ------------------------------------------------------------------ */
/* sizes                                                               */
/* ------------------------------------------------------------------ */

#define VGA_BTN_H		17		/* buttons: mockup 40 px at 1080p */
#define VGA_STEP		21		/* button grid step (mockup 48 px) */
#define VGA_SC			.15		/* button text scale (Arial Black 16) */
#define VGA_IN_H		14		/* input / selector boxes */
#define VGA_LBL_SC		.15		/* form labels */

/* ------------------------------------------------------------------ */
/* building blocks                                                     */
/* ------------------------------------------------------------------ */

/* A greyed twin: the same rect and text as its live button, dim face,
 * no hover look - but a real button, not a decoration like VG_GHOST:
 * its tooltip says why it is grey, and a click (or Enter while it has
 * the keyboard focus) runs DENYACTION, which prints the reason
 * (uiScript vgAdmin denied / fundenied / botsdenied / ...). Since
 * v0.11.1 every admin button works like that (see the history at the
 * top of vg_admin.menu). Shown while the gate cvar is anything but "1". */
// Opaque face (stage 3): at alpha .7 the HUD behind the in-game menu
// (e.g. the round timer) showed through a greyed button.
#define VGA_TWIN(NAME, X, Y, WD, HT, TEXT, SCALE, GATE, DENYTIP, DENYACTION)	\
	itemDef {																\
		name		"vgoff" ## NAME											\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_BUTTON										\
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
		cvarTest	GATE													\
		hideCvar	{ "1" }													\
		tooltip		DENYTIP													\
		action		{ DENYACTION }											\
	}

/* A permission button: greyed twin first, then the live VG_BUTTON on the
 * same rect, shown only while GATE is "1". Twin first because ETL
 * registers the "^_" letter of EVERY item text as a hotkey when the menu
 * opens (shown or not) and the LAST item with a letter wins: the live
 * button's action must win, its C side checks the gate again where that
 * matters (botsopen ...). The live face is opaque and covers the twin;
 * only one of them is ever visible, so the shared rect never gives two
 * mouse targets. Purely cosmetic like before: the server checks every
 * command again. */
#define VGA_PBTN(NAME, X, Y, WD, HT, TEXT, SCALE, ACTION, GATE, TIP, DENYTIP, DENYACTION)	\
	VGA_TWIN(NAME, X, Y, WD, HT, TEXT, SCALE, GATE, DENYTIP, DENYACTION)	\
	VG_BUTTON(NAME, X, Y, WD, HT, TEXT, SCALE, ACTION, tooltip TIP cvarTest GATE showCvar { "1" })

/* The common case: gated by the admin level's permission for one
 * command (ui_vg_admp_<command>), twin says "not allowed", its click
 * prints that (uiScript vgAdmin denied). The old VGBTN. */
#define VGA_BTN(NAME, X, Y, WD, TEXT, ACTION, CVAR, TIP)						\
	VGA_PBTN(NAME, X, Y, WD, VGA_BTN_H, TEXT, VGA_SC, ACTION, CVAR, TIP, _("Not allowed at your admin level"), uiScript vgAdmin denied)

/* A plain admin button without a gate (REFRESH, CLEAR, page arrows). */
#define VGA_PLAIN(NAME, X, Y, WD, TEXT, ACTION, TIP)							\
	VG_BUTTON(NAME, X, Y, WD, VGA_BTN_H, TEXT, VGA_SC, ACTION, tooltip TIP)

/* Form label in front of a field ("Reason:", "Team:"): the label colour
 * of the options rows, left-aligned (UI_VgIg_FitMenu shrinks a German
 * label that would run into its field). */
#define VGA_LABEL(X, Y, WD, TEXT)												\
	VG_TEXT(X, Y, WD, VGA_IN_H, TEXT, UI_FONT_ARIBLK_16, VGA_LBL_SC, ITEM_ALIGN_LEFT, 0, VG_COL_LABEL)

/* Small mono hint text (wrapped): the notes under the forms. */
#define VGA_NOTE(X, Y, WD, HT, TEXT)											\
	itemDef {																\
		name		"vgn" ## TEXT												\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type		ITEM_TYPE_TEXT											\
		text		TEXT													\
		textfont	UI_FONT_COURBD_21										\
		textscale	.13														\
		textalignx	0														\
		textaligny	8														\
		forecolor	VG_COL_MUTED											\
		autowrapped															\
		visible		1														\
		decoration															\
	}

/* The dark box behind an input or selector (mockup: #0b0a09 face, mid
 * border) - a decoration under the field; the field brightens its
 * border on mouse over (setitemcolor on BOXNAME). */
#define VGA_BOX(BOXNAME, X, Y, WD, HT)											\
	itemDef {																\
		name		BOXNAME													\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.043 .039 .035 .92										\
		border		WINDOW_BORDER_FULL										\
		bordercolor	VG_COL_MID												\
		visible		1														\
		decoration															\
	}

/* One-line text input in a framed box. CVAR, MAX (maxChars), PAINT
 * (maxPaintChars) as the old pages had them. */
#define VGA_EDIT(NAME, X, Y, WD, CVAR, MAX, PAINT, TIP)						\
	VGA_BOX(NAME ## "box", X, Y, WD, VGA_IN_H)								\
	itemDef {																\
		name		NAME													\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) VGA_IN_H		\
		type		ITEM_TYPE_EDITFIELD										\
		text		""														\
		textfont	UI_FONT_COURBD_21										\
		textscale	.16														\
		textalignx	4														\
		textaligny	10														\
		forecolor	VG_COL_TEXT												\
		cvar		CVAR													\
		maxChars	MAX														\
		maxPaintChars	PAINT												\
		visible		1														\
		tooltip		TIP														\
		mouseEnter	{ setitemcolor NAME ## "box" bordercolor VG_COL_RED }	\
		mouseExit	{ setitemcolor NAME ## "box" bordercolor VG_COL_MID }	\
	}

/* Cycling selector (ITEM_TYPE_MULTI) in a framed box with the mockup's
 * "‹ ›" hint at the right: click = next value, right-click = previous
 * (ETL's MULTI keys). LIST is the cvarStrList block; display entries in
 * _() are translated at parse time, the values (sent to the server)
 * are not. */
#define VGA_SEL(NAME, X, Y, WD, CVAR, LIST, TIP)								\
	VGA_BOX(NAME ## "box", X, Y, WD, VGA_IN_H)								\
	VG_TEXT((X)+(WD)-24, Y, 22, VGA_IN_H, "<  >", UI_FONT_COURBD_21, .14, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED) \
	itemDef {																\
		name		NAME													\
		rect		$evalfloat(X) $evalfloat(Y) $evalfloat(WD) VGA_IN_H		\
		type		ITEM_TYPE_MULTI											\
		text		""														\
		textfont	UI_FONT_COURBD_21										\
		textscale	.16														\
		textalignx	4														\
		textaligny	10														\
		forecolor	VG_COL_TEXT												\
		cvar		CVAR													\
		cvarStrList	LIST													\
		visible		1														\
		tooltip		TIP														\
		mouseEnter	{ setitemcolor NAME ## "box" bordercolor VG_COL_RED }	\
		mouseExit	{ setitemcolor NAME ## "box" bordercolor VG_COL_MID }	\
		action		{ play "sound/menu/filter.wav" }						\
	}

/* The dark result / chat lists (mockup "LAST RESULTS": #070606 face).
 * NAME is the listbox's name that UI_VgAdmin_ScrollEnd looks up; FEEDER
 * FEEDER_VG_ADMINOUT (rows wrapped at 108 characters),
 * FEEDER_VG_ADMINOUT_NARROW (58) or FEEDER_VG_ADMINCHAT; COLCHARS the
 * listbox column's cut (the wrap width, so nothing is lost). Not
 * selectable: the rows are output, not choices. */
#define VGA_OUTLIST(NAME, X, Y, WD, HT, FEEDER, COLCHARS)						\
	itemDef {																\
		name			NAME												\
		rect			$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type			ITEM_TYPE_LISTBOX									\
		textfont		UI_FONT_COURBD_21									\
		textscale		.13													\
		textaligny		-2													\
		forecolor		VG_COL_LABEL										\
		style			WINDOW_STYLE_FILLED									\
		backcolor		.027 .024 .024 .9									\
		border			WINDOW_BORDER_FULL									\
		bordercolor		VG_COL_BORDER										\
		feeder			FEEDER												\
		elementtype		LISTBOX_TEXT										\
		elementwidth	$evalfloat(WD)										\
		elementheight	10													\
		columns			1 4 $evalfloat((WD)-12) COLCHARS					\
		notselectable														\
		visible			1													\
	}

/* A selectable table (players, bans, banners, levels): the vote page's
 * player-list look. COLUMNS is the old "columns" line (count, then
 * position / width / max characters per column). */
#define VGA_TABLE(NAME, X, Y, WD, HT, FEEDER, ROWH, SCALE, COLUMNS, EXTRA)		\
	itemDef {																\
		name			NAME												\
		rect			$evalfloat(X) $evalfloat(Y) $evalfloat(WD) $evalfloat(HT)	\
		type			ITEM_TYPE_LISTBOX									\
		textfont		UI_FONT_COURBD_21									\
		textscale		SCALE												\
		textaligny		-3													\
		forecolor		VG_COL_LABEL										\
		outlinecolor	.55 .10 .10 .55										\
		style			WINDOW_STYLE_FILLED									\
		backcolor		.035 .03 .025 .85									\
		border			WINDOW_BORDER_FULL									\
		bordercolor		VG_COL_BORDER										\
		feeder			FEEDER												\
		elementtype		LISTBOX_TEXT										\
		elementwidth	$evalfloat(WD)										\
		elementheight	ROWH												\
		columns			COLUMNS												\
		visible			1													\
		EXTRA																\
	}

/* Column head over a table: small mono caps in the muted colour. */
#define VGA_HEAD(X, Y, WD, TEXT)												\
	VG_TEXT(X, Y, WD, 9, TEXT, UI_FONT_COURBD_21, .12, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED)

/* ------------------------------------------------------------------ */
/* page head and tabs                                                  */
/* ------------------------------------------------------------------ */

/* Shell + head of an admin page: rail with ADMIN marked, crumb
 * "IN GAME // ADMIN", the page crumb ("ADMIN // FUN") and title, the
 * admin level line at the right (ownerdraw UI_VG_IG_ADMLEVEL) and the
 * key hints (HINTS: 4 on the admin menu, 3 on the other pages, see
 * UI_VgIg_DrawKeys). */
#define VGA_PAGE(MENU, CRUMB, TITLE, HINTS)									\
	VG_SHELL_INGAME(MENU, _("IN GAME ^1//^9 ADMIN"), VG_MARK_BIG(VG_IG_ADMIN_Y))	\
	VG_PAGEHEAD(CRUMB, TITLE)												\
	VG_OWNERDRAW(VG_CR-300, VG_TITLE_Y+10, 300, 10, UI_VG_IG_ADMLEVEL, 0)	\
	VG_FOOTER(HINTS)

/* Tab x / width (relative to VG_CX). Eight tabs in the 486 units of a 4:3
 * screen: the words are close to their width, UI_VgIg_FitMenu makes the
 * longer German ones ("ADMIN-MENÜ", "EINFRIEREN") a little smaller. */
#define VGA_TAB0_X		0
#define VGA_TAB0_W		74
#define VGA_TAB1_X		76
#define VGA_TAB1_W		72
#define VGA_TAB2_X		150
#define VGA_TAB2_W		40
#define VGA_TAB3_X		192
#define VGA_TAB3_W		44
#define VGA_TAB7_X		238
#define VGA_TAB7_W		46
#define VGA_TAB4_X		286
#define VGA_TAB4_W		62
#define VGA_TAB5_X		350
#define VGA_TAB5_W		52
/* v0.25.0-dev4: BOT FREEZE */
#define VGA_TAB6_X		404
#define VGA_TAB6_W		80

/* A tab that is greyed while its gate cvar is not "1" (FUN, BOTS): the
 * twin is a tab-styled button in the dim colour whose click explains
 * (fundenied / botsdenied), the live tab is VG_TABX with showCvar. Twin
 * first for the hotkey rule of VGA_PBTN. */
#define VGA_GATETAB(NAME, X, WD, TEXT, ACTION, GATE, DENYTIP, DENYACTION)	\
	itemDef {																\
		name		"vgoff" ## NAME											\
		rect		$evalfloat(VG_CX+X) VG_TABS_Y $evalfloat(WD) VG_TABS_H		\
		type		ITEM_TYPE_BUTTON										\
		text		TEXT													\
		textfont	UI_FONT_ARIBLK_16										\
		textscale	.18														\
		textalign	ITEM_ALIGN_CENTER										\
		textalignx	$evalfloat((WD)*.5)										\
		textaligny	16														\
		forecolor	VG_COL_DIM												\
		visible		1														\
		cvarTest	GATE													\
		hideCvar	{ "1" }													\
		tooltip		DENYTIP													\
		action		{ DENYACTION }											\
	}																		\
	VG_TABX(NAME, X, WD, TEXT, ACTION, cvarTest GATE showCvar { "1" })

/* The tab row of every admin page. MENU = the page's own menu (closed
 * before the next one opens). The targets and gates are those of the
 * old buttons:
 *   ADMIN MENU  open vg_admin (its onOpen refreshes the list);
 *   INFO PANEL  open vg_adminpanel_results (the panel's first tab);
 *   FUN         "uiScript vgAdmin funopen" writes the Target line and
 *               asks for the fun flags; live only while ui_vg_admf_any
 *               is 1 (vg_fun 1 + vg_fun_tyranny 1 + one fun command at
 *               this level), else the twin explains (fundenied);
 *   BOTS        "uiScript vgAdmin botsopen" checks Omni-bot + the bot
 *               permission itself and opens the page (hotkey B, as the
 *               old BOTS ... button); greyed while ui_vg_admb_any is 0;
 *   BANNERS /   "uiScript vgAdmin bannersopen / levelsopen / mapsopen"
 *   LEVELS /    ask the
 *   MAPS        server for fresh data and open the page; always live,
 *               the page shows what the level may do;
 *   BOT FREEZE  (v0.25.0-dev4) "uiScript vgAdmin botfreezeopen": the
 *               bot freeze page (vg_bot_freeze, a test / practice
 *               switch) - its own tab because the owner wanted it as a
 *               menu of its own; same gate as BOTS (ui_vg_admb_any:
 *               permission "bot" + Omni-bot running), same denial.
 *               While the freeze is on, a green bar over the tab says
 *               so on every admin page (VGA_FREEZEMARK) - a forgotten
 *               test switch must be hard to miss.
 * ui_vg_admin.c opens bots / banners / levels with Menus_CloseAll, so
 * those tabs need no "close MENU". The page's own tab is drawn over by
 * VG_TABON (VGA_TABON_* below). */
#define VGA_TABS(MENU)															\
	VG_TABLINE																\
	VG_TAB("vga_tabmenu", VGA_TAB0_X, VGA_TAB0_W, _("ADMIN MENU"), close MENU ; open vg_admin)	\
	VG_TAB("vga_tabpanel", VGA_TAB1_X, VGA_TAB1_W, _("INFO PANEL"), close MENU ; open vg_adminpanel_results)	\
	VGA_GATETAB("vga_tabfun", VGA_TAB2_X, VGA_TAB2_W, _("FUN"), uiScript vgAdmin funopen ; close MENU ; open vg_adminfun, "ui_vg_admf_any", _("Fun commands: off on this server, or not allowed at your admin level"), uiScript vgAdmin fundenied)	\
	VGA_GATETAB("vga_tabbots", VGA_TAB3_X, VGA_TAB3_W, _("^_BOTS"), uiScript vgAdmin botsopen, "ui_vg_admb_any", _("Bot control: Omni-bot is off here, or not allowed at your level"), uiScript vgAdmin botsdenied)	\
	VG_TAB("vga_tabmaps", VGA_TAB7_X, VGA_TAB7_W, _("MAPS"), uiScript vgAdmin mapsopen)	\
	VG_TAB("vga_tabbanners", VGA_TAB4_X, VGA_TAB4_W, _("BANNERS"), uiScript vgAdmin bannersopen)	\
	VG_TAB("vga_tablevels", VGA_TAB5_X, VGA_TAB5_W, _("LEVELS"), uiScript vgAdmin levelsopen)	\
	VGA_GATETAB("vga_tabfreeze", VGA_TAB6_X, VGA_TAB6_W, _("BOT FREEZE"), uiScript vgAdmin botfreezeopen, "ui_vg_admb_any", _("Bot freeze: Omni-bot is off here, or not allowed at your level"), uiScript vgAdmin botsdenied)	\
	VGA_FREEZEMARK

/* v0.25.0-dev4: the "bots are frozen" mark over the BOT FREEZE tab - a
 * 2-unit green bar along its top edge, shown while ui_vg_admbot_frzon
 * is "1". The UI sets it from vgadm_bot, which every admin gets when an
 * admin page opens (vgadm_perms) and levels with the "bot" permission
 * also live on every change - so it is shown to admins without that
 * permission too (the state is no secret: every change is announced to
 * all players). A decoration, so it never takes a click from the tab. */
#define VGA_FREEZEMARK															\
	itemDef {																\
		rect		$evalfloat(VG_CX+VGA_TAB6_X) VG_TABS_Y $evalfloat(VGA_TAB6_W) 2	\
		style		WINDOW_STYLE_FILLED										\
		backcolor	.40 .84 .35 1											\
		visible		1														\
		cvarTest	"ui_vg_admbot_frzon"									\
		showCvar	{ "1" }													\
		decoration															\
	}

#define VGA_TABON_MENU		VG_TABON(VGA_TAB0_X, VGA_TAB0_W, _("ADMIN MENU"))
#define VGA_TABON_PANEL		VG_TABON(VGA_TAB1_X, VGA_TAB1_W, _("INFO PANEL"))
#define VGA_TABON_FUN		VG_TABON(VGA_TAB2_X, VGA_TAB2_W, _("FUN"))
#define VGA_TABON_BOTS		VG_TABON(VGA_TAB3_X, VGA_TAB3_W, _("BOTS"))
#define VGA_TABON_MAPS		VG_TABON(VGA_TAB7_X, VGA_TAB7_W, _("MAPS"))
#define VGA_TABON_BANNERS	VG_TABON(VGA_TAB4_X, VGA_TAB4_W, _("BANNERS"))
#define VGA_TABON_LEVELS	VG_TABON(VGA_TAB5_X, VGA_TAB5_W, _("LEVELS"))
#define VGA_TABON_FREEZE	VG_TABON(VGA_TAB6_X, VGA_TAB6_W, _("BOT FREEZE")) VGA_FREEZEMARK

/* "LAST RESULTS" head + the dark result list, full width or a column.
 * NAME = the listbox UI_VgAdmin_ScrollEnd scrolls to the newest row. */
#define VGA_RESULTS(NAME, X, Y, WD, HT)										\
	VG_SECTION(X, Y, WD, _("LAST RESULTS"))									\
	VGA_OUTLIST(NAME, X, (Y)+19, WD, (HT)-19, FEEDER_VG_ADMINOUT, 108)

#endif /* VG_ADMINPAGE_H */
