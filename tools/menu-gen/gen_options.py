from common import *
import os
ORIG = os.path.join(HERE, 'orig', '')   # the stock ETLegacy option windows the pages are converted from
from menuparse import parse, ROWS   # own parser (named so it does not shadow the stdlib optparse)
import re

ROW_H, SEC_H, GAP = 14.5, 17.0, 6.0
# VANGUARD chat text size: height of the preview box under the slider.
# 56 units hold two B rows even at the largest size (2 x 24) and two A
# rows up to 1.5; bigger sizes show one row, like the chat itself.
CHATPREVIEW_H = 56.0
TOP, BOTTOM = 124.0, 424.0
CAP = BOTTOM - TOP

def resolve_etlegacy(ents):
    """ETLEGACY is always defined for this mod's ui (ETL client); drop the
    #else branch of '#ifdef ETLEGACY' blocks, keep other directives."""
    out, stack = [], []   # stack of (kind, keep)
    for e in ents:
        if e[0] == 'dir':
            d = e[1]
            if d.startswith('#if'):
                if d.split()[1:2] == ['ETLEGACY'] and d.startswith('#ifdef'):
                    stack.append(('etl', True)); continue
                stack.append(('other', True)); out.append(e); continue
            if d.startswith('#else'):
                k = stack[-1]
                if k[0] == 'etl':
                    stack[-1] = ('etl', False); continue
                out.append(e); continue
            if d.startswith('#endif'):
                k = stack.pop()
                if k[0] == 'etl':
                    continue
                out.append(e); continue
        if all(k[1] for k in stack):
            out.append(e)
    return out

def units(ents, crosshair=False):
    """sections: [(col, title, [unit])]; unit = ('row', kind, args) | ('label', args)
    | ('btn', args) | ('cond', [(dir, [units])]) | ('crosshair',)"""
    secs, cur = [], None
    condstack = []
    def add(u):
        if condstack:
            condstack[-1][1][-1][1].append(u)
        else:
            cur[2].append(u)
    for e in ents:
        k = e[0]
        if k == 'SUBWINDOW':
            cur = [1 if 'X2' in e[1][0] else 0, e[1][4], []]
            secs.append(cur)
        elif k == 'dir':
            d = e[1]
            if d.startswith('#if'):
                condstack.append([d, [(d, [])]])
            elif d.startswith('#else'):
                condstack[-1][1].append(('#else', []))
            else:
                c = condstack.pop()
                add(('cond', c[1]))
        elif k in ROWS:
            add(('row', k, e[1]))
        elif k in ('LABEL', 'LABELWHITE'):
            add(('label', e[1]))
        elif k == 'BUTTON' and cur is not None and 'WINDOW_HEIGHT' not in e[1][1]:
            add(('btn', e[1]))
            if crosshair:
                pass
    return secs

def uheight(u):
    if u[0] == 'row':
        return ROW_H
    if u[0] == 'label':
        return float(u[1][3].strip()) * 1.15 + 2  # room for a third line in German
    if u[0] == 'btn':
        return 18.0
    if u[0] == 'crosshair':
        return 46.0
    if u[0] == 'chatpreview':
        return CHATPREVIEW_H + 6.0
    if u[0] == 'cond':
        return max(sum(uheight(x) for x in br[1]) for br in u[1])
    return 0

def paginate(secs):
    """pack sections in order into pages of two columns; split a section
    that does not fit when at least 3 rows still fit"""
    pages = [[[], []]]
    col, used = 0, 0.0
    def nextcol():
        nonlocal col, used
        if col == 0:
            col = 1
        else:
            pages.append([[], []]); col = 0
        used = 0.0
    for c, title, us in secs:
        us = list(us)
        cont = False
        while us:
            need = SEC_H + sum(uheight(u) for u in us) + GAP
            room = CAP - used
            if need <= room:
                pages[-1][col].append((title, us, cont)); used += need; us = []
                continue
            # how many fit?
            h, n = SEC_H + GAP, 0
            for u in us:
                if h + uheight(u) > room:
                    break
                h += uheight(u); n += 1
            if n >= 3:
                pages[-1][col].append((title, us[:n], cont)); us = us[n:]; cont = True
            nextcol()
    return pages

def textarg(a):
    return a

def emit_unit(u, col, y, out):
    """-> height"""
    if u[0] == 'row':
        k, a = u[1], u[2]
        N = col
        if k == 'YESNO':
            out.append('\tVG_YESNO(%d, %.1f, %s, %s, %s)\n' % (N, y, a[4], a[7], a[8]))
        elif k == 'MULTI':
            out.append('\tVG_MULTI(%d, %.1f, %s, %s, %s, %s)\n' % (N, y, a[4], a[7], a[8], a[9]))
        elif k == 'MULTIACTION':
            out.append('\tVG_MULTIACTION(%d, %.1f, %s, %s, %s, %s, %s)\n' % (N, y, a[4], a[7], a[8], a[9], a[10]))
        elif k == 'COMBO':
            # a combo box becomes a MULTI row with the same list and action
            act = a[9] if a[9].strip() != 'none' else 'clearFocus'
            out.append('\tVG_MULTIACTION(%d, %.1f, %s, %s, %s, %s, %s)\n' % (N, y, a[4], a[7], a[8], act, a[10]))
        elif k == 'YESNOACTION':
            out.append('\tVG_YESNOACTION(%d, %.1f, %s, %s, %s, %s)\n' % (N, y, a[4], a[7], a[8], a[9]))
        elif k == 'CHECKBOXALIGNX':
            out.append('\tVG_YESNO(%d, %.1f, %s, %s, %s)\n' % (N, y, a[4], a[8], a[9]))
        elif k == 'CHECKBOXALIGNXACTION':
            out.append('\tVG_YESNOACTION(%d, %.1f, %s, %s, %s, %s)\n' % (N, y, a[4], a[8], a[9], a[10]))
        elif k == 'SLIDER':
            cv = a[7].split()[0]
            out.append('\tVG_SLIDER(%d, %.1f, %s, %s, %s, %s)\n' % (N, y, a[4], a[7], cv, a[8]))
        elif k == 'BIND':
            out.append('\tVG_BIND(%d, %.1f, %s, %s, %s)\n' % (N, y, a[4], a[7], a[8]))
        elif k == 'EDITFIELD':
            out.append('\tVG_EDIT(%d, %.1f, %s, %s, %s, %s, %s)\n' % (N, y, a[4], a[7], a[8], a[9], a[10]))
        elif k == 'NUMERICFIELD':
            out.append('\tVG_NUMERIC(%d, %.1f, %s, %s, %s, %s)\n' % (N, y, a[4], a[7], a[8], a[9]))
        else:
            raise Exception(k)
        return ROW_H
    if u[0] == 'label':
        h = uheight(u)
        out.append(wrapped('VG_ROWX(%d)' % col, '%.1f' % y, 'VG_ROW_IN_W', '%.1f' % h, u[1][4], '.15', 'VG_COL_MUTED', 'UI_FONT_ARIBLK_16'))
        return h
    if u[0] == 'btn':
        a = u[1]
        out.append(button('vgb_rowbtn', 'VG_ROWX(%d)+VG_ROW_IN_W*.25' % col, '%.1f' % (y + 1), 'VG_ROW_IN_W*.5', 15, a[4], a[7], 'VG_NOEXTRA', '.16'))
        return 18.0
    if u[0] == 'crosshair':
        out.append('''	itemDef {
		name		"crosshair_select"
		rect		$evalfloat(VG_ROWX(%d)+VG_VALUE_X+4) %.1f 40 40
		style		WINDOW_STYLE_FILLED
		ownerdraw	UI_CROSSHAIR
		backcolor	.04 .035 .03 .9
		border		WINDOW_BORDER_FULL
		bordercolor	VG_COL_MID
		visible		1
		tooltip		_("Set crosshair type")
		mouseEnter { setitemcolor "crosshair_select" bordercolor VG_COL_RED }
		mouseExit { setitemcolor "crosshair_select" bordercolor VG_COL_MID }
	}
''' % (col, y + 2))
        return 46.0
    if u[0] == 'chatpreview':
        # VANGUARD chat text size: live preview of cg_vgChatFontScale
        # under its slider (ownerdraw UI_VG_IG_CHATPREVIEW, ui_vg_chat.c
        # UI_VgChat_DrawPreview). A decoration: it must not take the
        # focus or a key, the slider above does the work.
        out.append('''	itemDef {
		name		"vgChatPreview"
		rect		$evalfloat(VG_ROWX(%d)) %.1f $evalfloat(VG_ROW_IN_W) %.1f
		ownerdraw	UI_VG_IG_CHATPREVIEW
		visible		1
		decoration
	}
''' % (col, y + 3, CHATPREVIEW_H))
        return CHATPREVIEW_H + 6.0
    if u[0] == 'cond':
        maxh = 0
        for d, br in u[1]:
            out.append(d + '\n')
            yy = y
            for x in br:
                yy += emit_unit(x, col, yy, out)
            maxh = max(maxh, yy - y)
        out.append('#endif\n')
        return maxh
    raise Exception(u)

# key, button text (upstream msgid, with its ^_ key), x, width, target.
# The active tab and the page title are decorations: they use the plain
# words, because a decoration whose text has a ^_ key would take that key
# over with no action (ui_menu.c registers every item's key).
PLAIN = {'GAME': '_("GAME")', 'VIEW': '_("VIEW")', 'HUD': '_("HUD EDITOR")', 'CONTROLS': '_("CONTROLS")', 'SYSTEM': '_("SYSTEM")'}
TABS = [('GAME', 'MSGID_MENU_OPTION_GAME', 0, 52, 'options_customise_game'),
        ('VIEW', 'MSGID_MENU_OPTION_VIEW', 56, 52, 'options_customise_hud'),
        ('HUD', 'MSGID_MENU_OPTION_HUD_EDITOR', 112, 84, None),
        ('CONTROLS', 'MSGID_MENU_OPTION_CONTROLS', 200, 80, 'options_controls'),
        ('SYSTEM', 'MSGID_MENU_OPTION_SYSTEM', 284, 64, 'options_system')]

def tabs(menu, active, leave=''):
    o = '\tVG_TABLINE\n'
    for key, msg, x, w, target in TABS:
        if key == active:
            continue
        if target:
            act = '%sclose %s ; open %s' % (leave, menu, target)
        else:
            act = '%sVG_OPT_HUDEDITOR(%s)' % (leave, menu)
        o += '\tVG_TAB("vgb_tab%s", %d, %d, _("%s"), %s)\n' % (key.lower(), x, w, msg, act)
    for key, msg, x, w, target in TABS:
        if key == active:
            o += '\tVG_TABON(%d, %d, %s)\n' % (x, w, PLAIN[key])
    o += button('vgb_openhome', 'VG_CR-84', 'VG_TABS_Y+2', 84, 18, '_("MSGID_MENU_OPTION_OPEN_HOME")', 'uiScript open_homepath', 'VG_NOEXTRA', '.15')
    return o

def gen_page(base, cfg):
    secs = units(resolve_etlegacy(parse(ORIG + base + '.menu')))
    if base == 'options_customise_hud_extended':
        # the crosshair preview (ownerdraw UI_CROSSHAIR) after the crosshair type row
        for s in secs:
            if 'CROSSHAIR' in s[1] and 'CUSTOM' not in s[1]:
                s[2].insert(min(10, len(s[2])), ('crosshair',))
    if base == 'options_customise_chat':
        # the text size preview right under the "Text Size:" slider
        for s in secs:
            for i, u in enumerate(s[2]):
                if u[0] == 'row' and u[1] == 'SLIDER' and 'cg_vgChatFontScale' in u[2][7]:
                    s[2].insert(i + 1, ('chatpreview',))
                    break
    pages = paginate(secs)
    names = [base] + ['%s_%d' % (base, i + 1) for i in range(1, len(pages))]
    for pi, pg in enumerate(pages):
        m = names[pi]
        o = HEAD.replace('#include "ui/vg_shell.h"', '#define VG_ROW_H\t\t%.1f\n#include "ui/vg_shell.h"' % ROW_H)
        o += '\n/* VANGUARD: %s - %s, redesigned (in-game menu redesign stage 1,\n' % (m, cfg['what'])
        o += ''' * mockups opt-*, hub-options). The rows are the old window's rows,
 * converted one by one: same cvars, value lists, ranges, actions and
 * tooltips (vg_shell.h VG_YESNO / VG_MULTI / VG_SLIDER / VG_BIND / ...).
 * A combo box became a MULTI row with the same list and action; a check
 * box a YES / NO row. The page has more rows than fit one screen in the
 * new look, so it is split into %d page(s): %s.
 * Same shell in the main menu and in game (VG_SHELL, by FUI). */
''' % (len(pages), ', '.join(names))
        o += '''
menuDef {
	name		"%s"
	visible		0
	fullscreen	0
	rect		0 0 $evalint(VG_W) 480
	style		WINDOW_STYLE_EMPTY
''' % m
        onopen = cfg.get('onopen')
        if onopen and pi == 0:
            o += '\n\tonOpen {\n%s\n\t}\n' % onopen
        o += '\n\tonESC {\n%s\n\t}\n\n' % cfg['esc'].replace('{m}', m)
        o += '\tVG_SHELL(%s, _("IN GAME ^1//^9 OPTIONS"), _("SERVER HUB ^1//^9 OPTIONS"), VG_MARK_OPTIONS)\n' % m
        o += '\tVG_PAGEHEAD(%s, %s)\n' % (cfg['crumb'], cfg['title'])
        o += tabs(m, cfg['tab'], cfg.get('leave', ''))
        if len(pages) > 1:
            # page switch, right of the tabs: 1 / 2
            for i, n in enumerate(names):
                x = 'VG_CW-84-8-%d*22' % (len(names) - i)
                if i == pi:
                    o += '\tVG_FILL(VG_CX+%s, VG_TABS_Y+2, 20, 18, VG_COL_BTNRED)\n' % x
                    o += '\tVG_TEXT(VG_CX+%s, VG_TABS_Y+2, 20, 16, "%d", UI_FONT_ARIBLK_16, .17, ITEM_ALIGN_CENTER, 10, VG_COL_WHITE)\n' % (x, i + 1)
                else:
                    o += button('vgb_page%d' % i, 'VG_CX+' + x, 'VG_TABS_Y+2', 20, 18, '"%d"' % (i + 1), '%sclose %s ; open %s' % (cfg.get('pageswitch', ''), m, n), 'VG_NOEXTRA', '.17')
        out = []
        for col in (0, 1):
            if not pg[col]:
                continue
            out.append('\tVG_PANEL(VG_COL_X(%d), %.1f, VG_COL_W, %.1f)\n' % (col, TOP - 4, BOTTOM - TOP + 6))
            y = TOP
            for title, us, cont in pg[col]:
                out.append('\tVG_SECTION(VG_ROWX(%d), %.1f, VG_ROW_IN_W, %s)\n' % (col, y - 4, title))
                y += SEC_H
                for u in us:
                    y += emit_unit(u, col, y, out)
                y += GAP
        o += '\n// Rows //\n' + ''.join(out)
        o += '\n// Buttons //\n'
        bx = 'VG_CR'
        for i, (text, act, red) in enumerate(reversed(cfg.get('buttons', []))):
            o += button('vgb_b%d' % i, 'VG_CR-%d*116+6', 'VG_BUTTONS_Y-4', 110, 20, text, act.replace('{m}', m), 'VG_NOEXTRA', '.18', red=red)
            o = o.replace('VG_CR-%d*116+6', 'VG_CR-%d' % ((i + 1) * 116 - 6), 1)
        o += '\n\tVG_FOOTER(1)\n}\n'
        write(m + '.menu', o)
    return names

CFG = {
    'options_customise_game': dict(what='the GAME options', tab='GAME', crumb='_("OPTIONS ^1//^9 GAME")', title='_("GAME")',
                                   esc='\t\tclose {m} ;\n\t\topen options'),
    'options_customise_hud': dict(what='the VIEW options', tab='VIEW', crumb='_("OPTIONS ^1//^9 VIEW")', title='_("VIEW")',
                                  esc='\t\tclose {m} ;\n\t\topen options',
                                  # VANGUARD chat makeover: CHAT opens the chat options page
                                  # (options_customise_chat, VanguardMod's own window in orig/)
                                  buttons=[('_("CHAT")', 'close {m} ; open options_customise_chat', False),
                                           ('_("MSGID_MENU_EXTENDED")', 'close {m} ; open options_customise_hud_extended', False)]),
    # VANGUARD chat makeover: Options -> View -> CHAT (cg_vg_chat.c cvars, docs/CHAT.md)
    'options_customise_chat': dict(what='the CHAT options (chat makeover: looks A / B / C, typing look, time, lines, fading)',
                                   tab='VIEW', crumb='_("OPTIONS ^1//^9 VIEW ^1//^9 CHAT")', title='_("VIEW")',
                                   esc='\t\tclose {m} ;\n\t\topen options_customise_hud',
                                   buttons=[('_("MSGID_MENU_BACK")', 'close {m} ; open options_customise_hud', False)]),
    'options_customise_hud_extended': dict(what='the extended VIEW options', tab='VIEW', crumb='_("OPTIONS ^1//^9 VIEW ^1//^9 EXTENDED")', title='_("VIEW")',
                                           esc='\t\tclose {m} ;\n\t\topen options_customise_hud',
                                           buttons=[('_("MSGID_MENU_BACK")', 'close {m} ; open options_customise_hud', False)]),
    'options_controls': dict(what='the CONTROLS', tab='CONTROLS', crumb='_("OPTIONS ^1//^9 CONTROLS")', title='_("CONTROLS")',
                             esc='\t\tclose {m} ;\n\t\topen options',
                             buttons=[('_("MSGID_MENU_ADVANCED")', 'close {m} ; open options_controls_advanced', False),
                                      # "VANGUARD^_MOD" = key M (fix after v0.19.0): "^_VANGUARDMOD"
                                      # took V, and as the later item it stole V from the VIEW tab
                                      # of the same page (tests/i18n MenuShortcutsPerPage).
                                      ('_("VANGUARD^_MOD")', 'close {m} ; open options_controls_vanguard', False),
                                      ('_("MSGID_MENU_DEFAULT")', 'open options_controls_default', False)]),
    'options_controls_advanced': dict(what='the advanced CONTROLS', tab='CONTROLS', crumb='_("OPTIONS ^1//^9 CONTROLS ^1//^9 ADVANCED")', title='_("CONTROLS")',
                                      esc='\t\tclose {m} ;\n\t\topen options_controls',
                                      buttons=[('_("MSGID_MENU_BACK")', 'close {m} ; open options_controls', False)]),
    'options_controls_vanguard': dict(what="VanguardMod's own key bindings (fun mode, info and cameras incl. the Hide 'n Seek hider cam vg_hidecam on F5, admin, Trickjump save/load)",
                                      tab='CONTROLS', crumb='_("OPTIONS ^1//^9 CONTROLS ^1//^9 VANGUARDMOD")', title='_("CONTROLS")',
                                      esc='\t\tclose {m} ;\n\t\topen options_controls',
                                      buttons=[('_("MSGID_MENU_BACK")', 'close {m} ; open options_controls', False)]),
    'options_system': dict(what='the SYSTEM options', tab='SYSTEM', crumb='_("OPTIONS ^1//^9 SYSTEM")', title='_("SYSTEM")',
                           # ui_vgopt_keep: switching between the two SYSTEM pages must not
                           # read the cvars again (that would drop the changes not applied yet)
                           onopen='''		conditionalScript ui_vgopt_keep 0
			( "setcvar ui_vgopt_keep 0" )
			( "uiScript systemCvarsGet ; uiScript vidSave ; uiScript glCustom ; uiScript parseglPreset" )''',
                           esc='\t\tuiScript systemCvarsReset ;\n\t\tuiScript vidReset ;\n\t\tclose {m} ;\n\t\topen options',
                           leave='uiScript vidReset ; ', pageswitch='setcvar ui_vgopt_keep 1 ; ',
                           buttons=[('_("MSGID_MENU_EXTENDED")', 'close {m} ; open options_system_extended', False),
                                    ('_("MSGID_MENU_APPLY")', 'conditionalScript vidrestartIsRequired 2 ( "open vid_restart" ) ( "uiScript systemCvarsApply ; close {m} ; open options" )', True)]),
    'options_system_extended': dict(what='the extended SYSTEM options', tab='SYSTEM', crumb='_("OPTIONS ^1//^9 SYSTEM ^1//^9 EXTENDED")', title='_("SYSTEM")',
                                    esc='\t\tclose {m} ;\n\t\topen options_system',
                                    buttons=[('_("MSGID_MENU_BACK")', 'close {m} ; open options_system', False)]),
}

if __name__ == '__main__':
    allnames = []
    for base, cfg in CFG.items():
        allnames += gen_page(base, cfg)
    print(allnames)
