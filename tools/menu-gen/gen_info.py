from common import *
o = HEAD + '''
/* VANGUARD: ingame_serverinfo - SERVER INFO as a page, redesigned
 * (mockup esc-serverinfo, in-game menu redesign stage 1): the server's
 * facts as a table on the left (UI_VG_IG_SRVTABLE, from the serverinfo
 * config string, ui_vg_ingame.c), the full server status on the right
 * (the old window's list: FEEDER_SERVERSTATUS, uiScript
 * InGameServerStatus, REFRESH = uiScript ServerStatus). FAVORITE as
 * before (dialog over this page). ESC goes back to the ESC overview. */

menuDef {
	name		"ingame_serverinfo"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY

	onOpen {
		setcvar ui_serverBrowser 0 ;
		uiScript InGameServerStatus
	}

	onESC {
		close ingame_serverinfo ;
		open ingame_main
	}

	VG_SHELL_INGAME(ingame_serverinfo, _("IN GAME ^1//^9 SERVER INFO"), VG_MARK_BIG(VG_IG_INFO_Y))
	VG_PAGEHEAD(_("SERVER INFO"), _("SERVER INFO"))

// Facts //
	VG_PANEL(VG_COL_X(0), VG_BODY_Y_NOTAB, VG_COL_W, VG_BODY_B-VG_BODY_Y_NOTAB)
	VG_SECTION(VG_ROWX(0), VG_BODY_Y_NOTAB+2, VG_ROW_IN_W, _("SERVER"))
	VG_OWNERDRAW(VG_ROWX(0), VG_BODY_Y_NOTAB+22, VG_ROW_IN_W, 175, UI_VG_IG_SRVTABLE, 0)

// Full server status (rules and players) //
	VG_PANEL(VG_COL_X(1), VG_BODY_Y_NOTAB, VG_COL_W, VG_BODY_B-VG_BODY_Y_NOTAB)
	VG_SECTION(VG_ROWX(1), VG_BODY_Y_NOTAB+2, VG_ROW_IN_W, _("SERVER STATUS"))
	itemDef {
		name			"serverInfo"
		rect			$evalfloat(VG_ROWX(1)) $evalfloat(VG_BODY_Y_NOTAB+22) $evalfloat(VG_ROW_IN_W) $evalfloat(VG_BODY_B-VG_BODY_Y_NOTAB-28)
		type			ITEM_TYPE_LISTBOX
		textfont		UI_FONT_COURBD_21
		textscale		.16
		textaligny		-3
		forecolor		VG_COL_LABEL
		outlinecolor	0 0 0 0
		feeder			FEEDER_SERVERSTATUS
		elementtype		LISTBOX_TEXT
		elementwidth	$evalfloat(VG_ROW_IN_W)
		elementheight	12
		columns			4	0	60	20
							60	60	10
							135	60	10
							200	60	20
		visible			1
		notselectable
	}

// Buttons //
'''
o += button('vgb_refresh', 'VG_CR-2*110-6', 'VG_BUTTONS_Y-4', 110, 20, '_("MSGID_MENU_INGAME_SERVER_INFO_REFRESH")', 'uiScript ServerStatus', 'VG_NOEXTRA', '.18')
o += button('vgb_fav', 'VG_CR-110', 'VG_BUTTONS_Y-4', 110, 20, '_("MSGID_MENU_INGAME_SERVER_INFO_FAVORITE")',
            'clearFocus ; uiScript clientCheckFavorite ; conditionalScript cg_ui_favorite 0 ( "open popupRemoveFavorite" ) ( "open popupAddFavorite" )', 'VG_NOEXTRA', '.18', red=True)
o += '''
	VG_FOOTER(2)
}
'''
write('ingame_serverinfo.menu', o)
print('info ok')
