from common import *

# Space (menu units, 480 = screen height) that must stay free between the
# bottom of the last text item of a dialog and the top of its buttons.
# Why (fix in v0.19.3): the German EXIT dialog's second line ("etwas
# Besseres zu tun hättest!") touched the top of the NEIN button. quit.menu
# had DLG_H 96: the line's rect ended at y 64 and the buttons began at
# 96-34 = 62, so the text reached INTO the button row and only the glyph
# shapes decided whether it showed. The English line has no tall
# letters there, so nobody saw it. dialog() now refuses a height that
# leaves less than this gap (the generator stops, run_all.py fails), so a
# new line or a smaller DLG_H cannot bring the overlap back unnoticed.
# 4 units are about 9 px at 1080p - enough for descenders (g, p, y) and
# the button border.
VG_DLG_MIN_GAP = 4

def dialog(fname, menu, why, h, title, lines, cvar, no, yes, onesc, onenter=None, onopen=None, yesname=None):
    o = HEAD + '\n/* VANGUARD: %s */\n\n#define DLG_H\t%d\n\nmenuDef {\n\tname\t\t"%s"\n\tvisible\t\t0\n\tfullscreen\t0\n\trect\t\t0 0 $evalint(VG_W) 480\n\tstyle\t\tWINDOW_STYLE_EMPTY\n\tpopup\n' % (why, h, menu)
    # alwaysontop (fix in v0.19.2): the ui paints open menus in the
    # order ui/menus.txt loads them (ui_menu.c Menu_PaintAll), and the
    # page a dialog opens over stays open and fills the screen. quit.menu
    # and the favourite popups are loaded BEFORE the in-game pages, so
    # ingame_main covered them: ESC -> EXIT opened an invisible dialog
    # that took the keys ("EXIT does nothing"). alwaysontop paints the
    # dialog after every other menu, whatever the load order
    # (tests/menugen/test_menu_dialogs.py).
    o += '\talwaysontop\n'
    if onopen:
        o += '\n\tonOpen {\n\t\t%s\n\t}\n' % onopen
    if onenter:
        o += '\n\tonEnter {\n%s\n\t}\n' % onenter
    o += '\n\tonESC {\n%s\n\t}\n\n\tVG_DIALOG(DLG_H, %s)\n' % (onesc, title)
    y = 38
    # bottom edge of the lowest text item, checked against the buttons below
    bottom = y
    for text, wrap in lines:
        if wrap:
            o += wrapped('VG_DLG_X+12', 'VG_DLG_Y(DLG_H)+%d' % y, 'VG_DLG_W-24', 28, text, '.17', 'VG_COL_TEXT')
            bottom = y + 28
            y += 28
        else:
            o += '\tVG_TEXT(VG_DLG_X+12, VG_DLG_Y(DLG_H)+%d, VG_DLG_W-24, 12, %s, UI_FONT_ARIBLK_16, .18, ITEM_ALIGN_LEFT, 0, VG_COL_TEXT)\n' % (y, text)
            bottom = y + 12
            y += 14
    if cvar:
        o += '\tVG_CVARTEXT(VG_DLG_X+12, VG_DLG_Y(DLG_H)+%d, VG_DLG_W-24, 11, "%s", UI_FONT_COURBD_21, .15, VG_COL_MUTED)\n' % (y + 2, cvar)
        bottom = y + 2 + 11
    # the buttons start 34 units above the dialog's bottom edge
    # (VG_DLG_BTNS in vg_shell.h, and the yesname branch below)
    if bottom + VG_DLG_MIN_GAP > h - 34:
        raise SystemExit('%s: DLG_H %d too small - text ends at %d, buttons start at %d, need %d units between'
                         % (fname, h, bottom, h - 34, VG_DLG_MIN_GAP))
    if yesname:
        # the yes button keeps its old item name (setfocus target)
        o += '\tVG_BUTTON("vgd_no", VG_DLG_X+VG_DLG_W-12-2*VG_DLG_BTN_W-6, VG_DLG_Y(DLG_H)+DLG_H-34, VG_DLG_BTN_W, 22, %s, .19, %s, VG_NOEXTRA)\n' % no
        o += '\tVG_BUTTONRED("%s", VG_DLG_X+VG_DLG_W-12-VG_DLG_BTN_W, VG_DLG_Y(DLG_H)+DLG_H-34, VG_DLG_BTN_W, 22, %s, .19, %s, VG_NOEXTRA)\n' % (yesname, yes[0], yes[1])
    else:
        o += '\tVG_DLG_BTNS(DLG_H, %s, %s, %s, %s)\n' % (no[0], no[1], yes[0], yes[1])
    o += '}\n'
    write(fname, o)

YES, NO = '_("MSGID_MENU_YES")', '_("MSGID_MENU_NO")'

dialog('ingame_disconnect.menu', 'ingame_disconnect',
 '''the DISCONNECT dialog, redesigned (mockup esc-disconnect, in-game
 * menu redesign stage 1): server and map under the question
 * (ui_vgig_where from ui_vg_ingame.c). It opens over the page it was
 * called from, which stays open: NO / ESC only close the dialog. YES /
 * ENTER leave the server as before (uiScript leave).
 * DLG_H 120 (fix in v0.19.3, was 112): the server/map line reached 1 unit
 * into the button row (VG_DLG_MIN_GAP in gen_dialogs.py).''', 120,
 '_("DISCONNECT")', [('_("Do you want to disconnect")', False), ('_("from the server?")', False)], 'ui_vgig_where',
 (NO, 'close ingame_disconnect'), (YES, 'close ingame_disconnect ; close main ; uiScript leave'),
 '\t\tclose ingame_disconnect', '\t\tclose ingame_disconnect ;\n\t\tclose main ;\n\t\tuiScript leave')

dialog('quit.menu', 'quit',
 '''the EXIT dialog of the main menu and of the ESC menu, redesigned
 * (mockups hub-exit / esc-exit, in-game menu redesign stage 1). It opens
 * over the page it was called from, which stays open: NO / ESC only close
 * the dialog (the old window reopened main / ingame_main because it was
 * opened in place of them). YES / ENTER quit as before; the FUI branch
 * picks which menu YES closes (main or ingame_main), as before.
 * DLG_H 104 (fix in v0.19.3, was 96): the second line reached into the
 * button row; in German ("etwas Besseres zu tun hättest!") it touched the
 * top of the NEIN button (VG_DLG_MIN_GAP in gen_dialogs.py).''', 104,
 '_("EXIT GAME")', [('_("Yeah, right, like YOU have")', False), ('_("anything better to do!")', False)], None,
 (NO, 'close quit'),
 (YES, 'close quit ; VG_QUIT_CLOSE ; uiScript Quit'),
 '\t\tclose quit', '\t\tclose quit ;\n\t\tVG_QUIT_CLOSE ;\n\t\tuiScript Quit')

dialog('popup_addfavorite.menu', 'popupAddFavorite',
 '''ADD FAVORITE, redesigned (mockup esc-favorite, in-game menu
 * redesign stage 1): server name and address under the question
 * (ui_vgig_fav from ui_vg_ingame.c). Opens over the ESC page, which stays
 * open: both buttons and ESC only close the dialog. The favourite itself
 * is written as before (uiScript createFavoriteIngame, cl_currentServerIP).''', 104,
 '_("ADD FAVORITE")', [('_("Add this server to your favorites?")', False)], 'ui_vgig_fav',
 (NO, 'close popupAddFavorite'), (YES, 'uiScript createFavoriteIngame ; close popupAddFavorite'),
 '\t\tclose popupAddFavorite')

dialog('popup_removefavorite.menu', 'popupRemoveFavorite',
 '''REMOVE FAVORITE, redesigned like ADD FAVORITE (in-game menu
 * redesign stage 1); uiScript removeFavoriteIngame as before.''', 104,
 '_("REMOVE FAVORITE")', [('_("Remove this server from your favorites?")', False)], 'ui_vgig_fav',
 (NO, 'close popupRemoveFavorite'), (YES, 'uiScript removeFavoriteIngame ; close popupRemoveFavorite'),
 '\t\tclose popupRemoveFavorite')

dialog('ingame_tapout.menu', 'tapoutmsg',
 '''the tap-out question on Max Lives servers, redesigned (mockup
 * esc-tapout, in-game menu redesign stage 1). Opened by the cgame over
 * the game; YES taps out as before (forcetapout) and has the focus.''', 104,
 '_("RESPAWNING")', [('_("This server has Max Lives enabled. Tapping out now will lose a life. Are you sure?")', True)], None,
 (NO, 'close tapoutmsg'), (YES, 'exec forcetapout ; close tapoutmsg'),
 '\t\tclose tapoutmsg', onopen='setfocus tapoutyesbtn', yesname='tapoutyesbtn')

dialog('ingame_tapoutlms.menu', 'tapoutmsglms',
 '''the tap-out question in Last Man Standing, redesigned like the
 * Max Lives one (in-game menu redesign stage 1). ESC closes this dialog
 * (upstream closed "tapoutmsg", the other one, so ESC did nothing here).''', 104,
 '_("RESPAWNING")', [('_("In Last Man Standing mode you will not respawn if you tap out now. Are you sure?")', True)], None,
 (NO, 'close tapoutmsglms'), (YES, 'exec forcetapout ; close tapoutmsglms'),
 '\t\tclose tapoutmsglms', onopen='setfocus tapoutyesbtnlms', yesname='tapoutyesbtnlms')

# quit: which menu YES closes, by FUI (as before)
q = open(UI + 'quit.menu').read()
q = q.replace('#define DLG_H', '''#ifdef FUI
#define VG_QUIT_CLOSE	close main
#else
#define VG_QUIT_CLOSE	close ingame_main
#endif // FUI

#define DLG_H''', 1)
open(UI + 'quit.menu', 'w').write(q)
print('dialogs ok')
