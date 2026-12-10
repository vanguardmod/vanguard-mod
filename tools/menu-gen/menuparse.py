import re
ROWS = {'YESNO', 'MULTI', 'SLIDER', 'BIND', 'EDITFIELD', 'NUMERICFIELD', 'MULTIACTION', 'YESNOACTION', 'COMBO', 'CHECKBOXALIGNX', 'CHECKBOXALIGNXACTION'}

def split_args(s):
    out, depth, cur, q = [], 0, '', False
    for ch in s:
        if q:
            cur += ch
            if ch == '"':
                q = False
            continue
        if ch == '"':
            q = True; cur += ch; continue
        if ch in '({':
            depth += 1
        elif ch in ')}':
            depth -= 1
        if ch == ',' and depth == 0:
            out.append(cur.strip()); cur = ''
        else:
            cur += ch
    out.append(cur.strip())
    return out

# Literal fixes of the stock windows in orig/ (upstream ETLegacy text,
# kept verbatim there so a diff against upstream stays readable).
# Upstream's options_system.menu labels the anisotropic level 8 as
# "High (SUBWINDOW_OPTION_X1_START)": a search-and-replace of the
# coordinate 8 into the macro name that also hit the string. The menu
# preprocessor does not expand macros inside quotes, so the select box
# showed the macro name, and the text could not be translated in a
# sensible way. The generated page gets the intended "High (8)"
# (backlog fix batch 1, assets/locale/upstream_overrides.txt has the
# German "Hoch (8)").
ORIG_FIXES = [
    ('"High (SUBWINDOW_OPTION_X1_START)"', '"High (8)"'),
]

def parse(path):
    """-> list of entries in file order (only the WINDOW body)"""
    text = open(path).read()
    for bad, good in ORIG_FIXES:
        text = text.replace(bad, good)
    ents = []
    # join continuation lines of multi-line macro calls
    lines = text.split('\n')
    i = 0
    while i < len(lines):
        ln = lines[i]
        st = ln.strip()
        m = re.match(r'([A-Z_]+)\s*\((.*)$', st)
        if st.startswith('#if') or st.startswith('#else') or st.startswith('#endif'):
            ents.append(('dir', st)); i += 1; continue
        if m and (m.group(1) in ROWS or m.group(1) in ('SUBWINDOW', 'LABEL', 'LABELWHITE', 'BUTTON', 'CVARFLOATLABEL')):
            call = st
            while call.count('(') > call.count(')'):
                i += 1; call += ' ' + lines[i].strip()
            name = m.group(1)
            inner = call[call.index('(') + 1: call.rindex(')')]
            ents.append((name, split_args(inner)))
        i += 1
    return ents

if __name__ == '__main__':
    import os, sys, glob
    for f in sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'etmain', 'ui', 'options_*.menu'))):
        e = parse(f)
        cols = {0: [0, 0], 1: [0, 0]}
        col = 0
        for x in e:
            if x[0] == 'SUBWINDOW':
                col = 1 if 'X2' in x[1][0] else 0
                cols[col][0] += 1
            elif x[0] in ROWS:
                cols[col][1] += 1
        print(f.split('/')[-1], cols)
