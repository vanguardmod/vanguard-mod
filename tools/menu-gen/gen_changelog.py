from common import *
o = HEAD + '''
/* VANGUARD: changelog_popup - the CHANGELOG as a page, redesigned
 * (mockups esc-changelog / hub-changelog, in-game menu redesign stage 1).
 *
 * One menu for both places: the shell is picked when the menus load
 * (vg_shell.h VG_SHELL: main-menu rail while disconnected, in-game rail
 * in game). The release list on the left (FEEDER_VG_CHANGELOGFILES, new
 * in ui_main_changelog.c) picks the file shown on the right; NEWER /
 * OLDER step through the same list as before. The old popup's rules stay:
 * ChangelogInit on open (the file list follows the pk3s), ESC returns to
 * the ESC overview in game (ui_changelog_ingame 1) or to the main menu,
 * which stays open under this page (popup + modal), and the disable
 * colour keeps a disabled NEWER / OLDER readable (v0.11.1). The old
 * opaque backing is not needed: the page backdrop covers the HUD. */

#define LIST_W			118
#define TEXT_X			(VG_CX+LIST_W+10)
#define TEXT_W			(VG_CR-TEXT_X)

menuDef {
	name		"changelog_popup"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY
	popup
	// Restore the previously focused menu on close so the main menu music
	// does not restart when returning from the changelog browser.
	modal
	disablecolor .35 .35 .35 1

	onOpen {
		// Refresh file list every time the page opens so VFS changes are reflected.
		uiScript ChangelogInit
	}

	onEsc {
		conditionalscript ui_changelog_ingame 0
			( "close changelog_popup ; open ingame_main" )
			( "close changelog_popup" )
	}

	VG_SHELL(changelog_popup, _("IN GAME ^1//^9 CHANGELOG"), _("SERVER HUB ^1//^9 CHANGELOG"), VG_MARK_CHANGELOG)
	VG_TEXT(VG_CX, VG_CRUMB_Y, VG_CW, 9, _("CHANGELOG"), UI_FONT_COURBD_21, .145, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED)
	// title of the shown file ("VanguardMod v0.17.1"), set by ui_main_changelog.c
	VG_CVARTEXT(VG_CX, VG_TITLE_Y, VG_CW, 20, "ui_changelog_title", UI_FONT_ARIBLK_27, .3, VG_COL_TEXT)

// Release list //
	VG_TEXT(VG_CX, VG_BODY_Y_NOTAB, LIST_W, 9, _("RELEASES"), UI_FONT_COURBD_21, .13, ITEM_ALIGN_LEFT, 0, VG_COL_MUTED)
'''
o += listbox('changelogFiles', 'VG_CX', 'VG_BODY_Y_NOTAB+13', 'LIST_W', 'VG_BODY_B-VG_BODY_Y_NOTAB-13', 'FEEDER_VG_CHANGELOGFILES', '1', '', 15, '1 4 110 18')
o += '''
// Release notes //
	VG_PANEL(TEXT_X, VG_BODY_Y_NOTAB, TEXT_W, VG_BODY_B-VG_BODY_Y_NOTAB)
	itemDef {
		name            "changelogContent"
		rect            $evalfloat(TEXT_X+8) $evalfloat(VG_BODY_Y_NOTAB+6) $evalfloat(TEXT_W-14) $evalfloat(VG_BODY_B-VG_BODY_Y_NOTAB-10)
		type            ITEM_TYPE_LISTBOX
		textfont        UI_FONT_COURBD_21
		textscale       .2
		textaligny      -3
		forecolor       VG_COL_LABEL
		outlinecolor    0 0 0 0
		feeder          FEEDER_CHANGELOG
		elementtype     LISTBOX_TEXT
		elementwidth    540
		// 11 high (v0.11.1): one pixel of leading for the dense notes
		elementheight   11
		columns         1 0 540 0
		visible         1
		notselectable
	}

// NEWER / OLDER //
'''
o += button('vgb_newer', 'VG_CR-2*110-6', 'VG_BUTTONS_Y-4', 110, 20, '_("MSGID_MENU_CHANGELOG_NEWER")', 'uiScript ChangelogNext', 'cvarTest "ui_changelog_has_prev" disableCvar { 0 }', '.18')
o += button('vgb_older', 'VG_CR-110', 'VG_BUTTONS_Y-4', 110, 20, '_("MSGID_MENU_CHANGELOG_OLDER")', 'uiScript ChangelogPrevious', 'cvarTest "ui_changelog_has_next" disableCvar { 0 }', '.18')
o += '''
	VG_FOOTER(2)
}
'''
write('changelog.menu', o)
print('changelog ok')
