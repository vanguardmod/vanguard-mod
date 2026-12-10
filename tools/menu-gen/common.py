# shared helpers of the menu generators (tools/menu-gen, see README.md)
import os
HERE = os.path.dirname(os.path.abspath(__file__))
# where the .menu files are written: etmain/ui of this checkout, or the
# folder in VG_MENUGEN_OUT (run_all.py --check writes to a temp folder
# and compares)
UI = os.path.join(os.environ.get('VG_MENUGEN_OUT') or os.path.join(HERE, '..', '..', 'etmain', 'ui'), '')

HEAD = '''#include "ui/menudef.h"
#include "ui/menumacros.h"
#include "ui/vg_shell.h"
'''

def button(name, x, y, w, h, text, action, extra='VG_NOEXTRA', scale='.17', red=False):
    m = 'VG_BUTTONRED' if red else 'VG_BUTTON'
    return '\t%s("%s", %s, %s, %s, %s, %s, %s, %s, %s)\n' % (m, name, x, y, w, h, text, scale, action, extra)

def ghost(x, y, w, h, text, scale='.17', extra=''):
    """dim twin under a button whose vote flag / setting may hide it.
    Opaque (stage 3): with alpha .7 the HUD behind the in-game menu (round
    timer) showed through a greyed button."""
    return '''\titemDef {
\t\trect\t\t$evalfloat(%s) $evalfloat(%s) $evalfloat(%s) $evalfloat(%s)
\t\ttype\t\tITEM_TYPE_TEXT
\t\ttext\t\t%s
\t\ttextfont\tUI_FONT_ARIBLK_16
\t\ttextscale\t%s
\t\ttextalign\tITEM_ALIGN_CENTER
\t\ttextalignx\t$evalfloat((%s)*.5)
\t\ttextaligny\t$evalfloat((%s)*.5+%s*21)
\t\tstyle\t\tWINDOW_STYLE_FILLED
\t\tbackcolor\t.04 .035 .03 1
\t\tborder\t\tWINDOW_BORDER_FULL
\t\tbordercolor\tVG_COL_BORDER
\t\tforecolor\tVG_COL_DIM
\t\t%s
\t\tvisible\t\t1
\t\tdecoration
\t}
''' % (x, y, w, h, text, scale, w, h, scale, extra)

def wrapped(x, y, w, h, text, scale='.16', color='VG_COL_MUTED', font='UI_FONT_ARIBLK_16', extra=''):
    return '''\titemDef {
\t\trect\t\t$evalfloat(%s) $evalfloat(%s) $evalfloat(%s) $evalfloat(%s)
\t\ttype\t\tITEM_TYPE_TEXT
\t\ttext\t\t%s
\t\ttextfont\t%s
\t\ttextscale\t%s
\t\ttextaligny\t9
\t\tforecolor\t%s
\t\tautowrapped
\t\t%s
\t\tvisible\t\t1
\t\tdecoration
\t}
''' % (x, y, w, h, text, font, scale, color, extra)

def listbox(name, x, y, w, h, feeder, visible='1', extra='', elementheight=14, columns=None):
    cols = columns or '1 4 $evalfloat(%s-24) 40' % w
    return '''\titemDef {
\t\tname\t\t\t"%s"
\t\trect\t\t\t$evalfloat(%s) $evalfloat(%s) $evalfloat(%s) $evalfloat(%s)
\t\ttype\t\t\tITEM_TYPE_LISTBOX
\t\ttextfont\t\tUI_FONT_ARIBLK_16
\t\ttextscale\t\t.18
\t\ttextaligny\t\t-3
\t\tforecolor\t\tVG_COL_LABEL
\t\toutlinecolor\t.55 .10 .10 .55
\t\tstyle\t\t\tWINDOW_STYLE_FILLED
\t\tbackcolor\t\t.035 .03 .025 .85
\t\tborder\t\t\tWINDOW_BORDER_FULL
\t\tbordercolor\t\tVG_COL_BORDER
\t\tfeeder\t\t\t%s
\t\telementtype\t\tLISTBOX_TEXT
\t\telementwidth\t200
\t\telementheight\t%s
\t\tcolumns\t\t\t%s
\t\t%s
\t\tvisible\t\t\t%s
\t}
''' % (name, x, y, w, h, feeder, elementheight, cols, extra, visible)

def write(name, text):
    open(UI + name, 'w').write(text)
