from common import *
o = HEAD + '''
/* VANGUARD: options - the OPTIONS start page, redesigned (mockups
 * opt-root / hub-options, in-game menu redesign stage 1): one card per
 * part (GAME, VIEW, HUD EDITOR, CONTROLS, SYSTEM, OPEN HOME) with what it
 * holds, same targets as the old window's buttons. Same page in the main
 * menu and in game (VG_SHELL by FUI); ESC goes back to the main menu /
 * the ESC overview, as before. */

#define CARD_W			((VG_CW-18)/3)
#define CARD_H			((VG_BODY_B-VG_BODY_Y_NOTAB-9)*.5)
#define CARD_X(N)		(VG_CX+(N)*(CARD_W+9))
#define CARD_Y(R)		(VG_BODY_Y_NOTAB+(R)*(CARD_H+9))

#ifdef FUI
#define VG_OPT_BACK		open main
#else
#define VG_OPT_BACK		open ingame_main
#endif // FUI

menuDef {
	name		"options"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY

	onESC {
		close options ;
		VG_OPT_BACK
	}

	VG_SHELL(options, _("IN GAME ^1//^9 OPTIONS"), _("SERVER HUB ^1//^9 OPTIONS"), VG_MARK_OPTIONS)
	VG_PAGEHEAD(_("OPTIONS"), _("OPTIONS"))

'''
cards = [
    ('01', '_("GAME")', '_("Player name, auto pickup, weapons, scope, chat, sounds and more.")', 'close options ; open options_customise_game'),
    ('02', '_("VIEW")', '_("HUD, compass, crosshair, blood, field of view and what is shown in game.")', 'close options ; open options_customise_hud'),
    ('03', '_("HUD EDITOR")', '_("Move and resize the HUD elements (in game only).")', 'VG_OPT_HUDEDITOR(options)'),
    ('04', '_("CONTROLS")', '_("Key bindings, mouse and joystick, and the VanguardMod keys (fun mode, hider cam, admin).")', 'close options ; open options_controls'),
    ('05', '_("SYSTEM")', '_("Graphics, audio, language, network and downloads.")', 'close options ; open options_system'),
    ('06', '_("OPEN HOME")', '_("Open the folder with your config, screenshots and demos.")', 'uiScript open_homepath'),
]
for i, (num, title, desc, act) in enumerate(cards):
    c, r = i % 3, i // 3
    X, Y = 'CARD_X(%d)' % c, 'CARD_Y(%d)' % r
    # the whole card is the button; texts are decorations on top
    o += button('vgb_opt%d' % i, X, Y, 'CARD_W', 'CARD_H', '""', act, 'VG_NOEXTRA', '.2')
    o += '\tVG_TEXT(%s+12, %s+9, 40, 9, "%s", UI_FONT_COURBD_21, .13, ITEM_ALIGN_LEFT, 0, VG_COL_DIM)\n' % (X, Y, num)
    o += '\tVG_TEXT(%s+12, %s+22, CARD_W-24, 18, %s, UI_FONT_ARIBLK_27, .27, ITEM_ALIGN_LEFT, 0, VG_COL_TEXT)\n' % (X, Y, title)
    o += wrapped(X + '+12', Y + '+48', 'CARD_W-24', 50, desc, '.155')
o += '''
	VG_FOOTER(2)
}
'''
write('options.menu', o)

o = HEAD + '''
/* VANGUARD: options_customise_hudeditor_fui - "HUD editor is only
 * available in-game" as a dialog of the redesign (main menu only, opened
 * by the HUD EDITOR tab / card over the options page, which stays open).
 * DLG_H 90 (fix in v0.19.3, was 84): the text line ended exactly where the
 * BACK button began: no gap, descenders (y, g) touched the button
 * (VG_DLG_MIN_GAP in gen_dialogs.py,
 * tests/menugen/test_menu_dialogs.py). */

#define DLG_H	90

menuDef {
	name		"options_customise_hudeditor_fui"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY
	popup
	alwaysontop	// over the page that stays open under it, see gen_dialogs.py

	onESC {
		close options_customise_hudeditor_fui
	}

	VG_DIALOG(DLG_H, _("HUD EDITOR"))
	VG_TEXT(VG_DLG_X+12, VG_DLG_Y(DLG_H)+38, VG_DLG_W-24, 12, _("HUD editor is only available in-game."), UI_FONT_ARIBLK_16, .18, ITEM_ALIGN_LEFT, 0, VG_COL_TEXT)
	VG_BUTTONRED("vgd_yes", VG_DLG_X+VG_DLG_W-12-VG_DLG_BTN_W, VG_DLG_Y(DLG_H)+DLG_H-34, VG_DLG_BTN_W, 22, _("MSGID_MENU_BACK"), .19, close options_customise_hudeditor_fui, VG_NOEXTRA)
}
'''
write('options_customise_hudeditor_fui.menu', o)

o = HEAD + '''
/* VANGUARD: options_controls_default - "Reset controls to default?" as a
 * dialog of the redesign, over the CONTROLS page (which stays open). YES
 * resets as before (uiScript defaultControls). */

#define DLG_H	90

menuDef {
	name		"options_controls_default"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY
	popup
	alwaysontop	// over the page that stays open under it, see gen_dialogs.py

	onESC {
		close options_controls_default
	}

	VG_DIALOG(DLG_H, _("DEFAULT CONTROLS"))
	VG_TEXT(VG_DLG_X+12, VG_DLG_Y(DLG_H)+38, VG_DLG_W-24, 12, _("Reset controls to default?"), UI_FONT_ARIBLK_16, .18, ITEM_ALIGN_LEFT, 0, VG_COL_TEXT)
	VG_DLG_BTNS(DLG_H, _("MSGID_MENU_NO"), close options_controls_default, _("MSGID_MENU_YES"), close options_controls_default ; uiScript defaultControls)
}
'''
write('options_controls_default.menu', o)
print('root ok')
