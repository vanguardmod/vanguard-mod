#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 wahke
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
"""test_menu_dialogs.py - every dialog a menu page opens is drawn above it.

Fix in v0.19.2: in game, ESC -> EXIT (German BEENDEN) "did nothing".
The EXIT dialog (ui/quit.menu, menuDef "quit") DID open and had the
keyboard focus, but nobody could see it: the ui paints the open menus
in the order ui/menus.txt loads them (src/ui/ui_menu.c Menu_PaintAll),
quit.menu is loaded long before the in-game pages, and since the
in-game redesign (stage 1) the page under the dialog stays open and
covers the whole screen. So ingame_main was painted OVER the dialog.
The main menu was fine (main.menu is loaded before quit.menu); the same
trap hid ADD / REMOVE FAVORITE over every in-game page, DISCONNECT over
the bot vote page, DEFAULT CONTROLS over the second CONTROLS page and the
"HUD editor is only available in-game" note over most option pages.

The dialogs now carry the menu keyword "alwaysontop" (painted after all
other menus, tools/menu-gen gen_dialogs.py / gen_optroot.py). This test
reads the menus as the game builds them - every file of ui/menus.txt in
load order, through the C preprocessor (the ui's precompiler takes the
same #include / #define / #ifdef syntax), once in game and once with FUI
defined (main menu, src/ui/ui_main.c UI_LoadMenus) - and asserts for
every item action of every menu:

  * each "open <menu>" names a menu that the same menu set loads
    (a typo or a menu that only exists in the other set opens nothing);
  * when the action opens a menu WITHOUT closing its own page first
    (the page stays open under it, e.g. "clearFocus ; open quit"), the
    opened menu is drawn above the page: loaded after it, or
    "alwaysontop".

Needs a C compiler's preprocessor ($CC, default cc). Standard library
only. Run: python3 tests/menugen/test_menu_dialogs.py
"""

import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# same tokenizer as tests/i18n/test_i18n.py MenuShortcutsPerPage
TOK = re.compile(r'"(?:[^"\\]|\\.)*"|[{}()]|[^\s{}()"]+')


class MenuDialogsOnTop(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        # The menus include ui/version_generated.h, which CMake writes at
        # build time; a stub from its template (every @VAR@ -> 0) does.
        cls.work = tempfile.mkdtemp()
        os.makedirs(os.path.join(cls.work, "ui"))
        with open(os.path.join(ROOT, "cmake", "version_generated.h.in"), encoding="utf-8") as f:
            stub = re.sub(r"@[A-Z_]+@", "0", f.read())
        with open(os.path.join(cls.work, "ui", "version_generated.h"), "w", encoding="utf-8") as f:
            f.write(stub)
        with open(os.path.join(ROOT, "etmain", "ui", "menus.txt"), encoding="utf-8") as f:
            # comments end with the line; a loadMenu inside one is not loaded
            text = re.sub(r"//[^\n]*", "", f.read())
        cls.loaded = re.findall(r'loadMenu\s*\{\s*"([^"]+)"', text)
        cls.sets = {fui: cls.menu_set(fui) for fui in (False, True)}

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    @classmethod
    def preprocess(cls, rel, fui):
        cmd = [os.environ.get("CC", "cc"), "-E", "-P", "-x", "c",
               "-I", os.path.join(ROOT, "etmain"), "-I", cls.work]
        cmd += ["-DFUI"] if fui else []
        # No check=True: the ui's precompiler pastes string literals
        # ("vgr_exit" ## "_hov"), which cpp reports as an error but still
        # writes out side by side - harmless for reading names and actions.
        return subprocess.run(cmd + [os.path.join(ROOT, "etmain", rel)],
                              capture_output=True, text=True).stdout

    @staticmethod
    def parse(text):
        """-> [(menu name, menu keywords, [item action, ...])] in file order."""
        toks = TOK.findall(text)
        res, i = [], 0
        while i < len(toks):
            if toks[i] != "menuDef" or toks[i + 1] != "{":
                i += 1
                continue
            depth, j, name, flags, actions = 0, i + 1, None, set(), []
            while j < len(toks):
                t = toks[j]
                if t == "{":
                    depth += 1
                elif t == "}":
                    depth -= 1
                    if depth == 0:
                        break
                elif depth == 1 and t == "name" and name is None:
                    name = toks[j + 1].strip('"')
                elif depth == 1 and t in ("popup", "alwaysontop"):
                    flags.add(t)
                elif depth == 2 and t == "action" and toks[j + 1] == "{":
                    k, d, body = j + 2, 1, []
                    while d:
                        d += {"{": 1, "}": -1}.get(toks[k], 0)
                        if d:
                            body.append(toks[k])
                        k += 1
                    # quotes off: conditionalScript carries "open X" in a string
                    actions.append(" ".join(body).replace('"', " "))
                    j = k - 1
                j += 1
            res.append((name, flags, actions))
            i = j
        return res

    @classmethod
    def menu_set(cls, fui):
        """-> (menu names in load order, {name: (keywords, actions)})."""
        order, info = [], {}
        for rel in cls.loaded:
            for name, flags, actions in cls.parse(cls.preprocess(rel, fui)):
                order.append(name)
                info[name] = (flags, actions)
        return order, info

    def where(self, fui):
        return "main menu" if fui else "in game"

    def test_menus_loaded(self):
        for fui, (order, info) in self.sets.items():
            for name in ("main", "ingame_main", "quit", "ingame_disconnect",
                         "popupAddFavorite", "popupRemoveFavorite"):
                self.assertIn(name, info, "%s: %s not loaded" % (self.where(fui), name))
            self.assertGreater(len(order), 80)

    def test_open_targets_exist(self):
        problems = []
        for fui, (order, info) in self.sets.items():
            for page in order:
                for action in info[page][1]:
                    for target in re.findall(r"\bopen\s+(\w+)", action):
                        if target not in info:
                            problems.append("%s: %s opens unknown menu %r"
                                            % (self.where(fui), page, target))
        self.assertEqual(problems, [], "\n".join(sorted(set(problems))))

    def test_dialogs_drawn_over_their_page(self):
        problems, checked = [], 0
        for fui, (order, info) in self.sets.items():
            for page in order:
                for action in info[page][1]:
                    if re.search(r"\bclose\s+%s\b" % re.escape(page), action):
                        continue    # the page goes away, nothing to cover
                    for target in re.findall(r"\bopen\s+(\w+)", action):
                        if target not in info or target == page:
                            # unknown: test_open_targets_exist reports it;
                            # itself: a page that re-opens itself (profile)
                            continue
                        checked += 1
                        if order.index(target) > order.index(page) or "alwaysontop" in info[target][0]:
                            continue
                        problems.append("%s: %s opens %s, which is painted UNDER it "
                                        "(loaded earlier in ui/menus.txt, no alwaysontop)"
                                        % (self.where(fui), page, target))
        self.assertEqual(problems, [], "\n".join(sorted(set(problems))))
        self.assertGreater(checked, 50)

    def test_esc_exit_regression(self):
        """The bug itself: ESC menu -> EXIT opens "quit" over ingame_main,
        and quit is painted above it."""
        order, info = self.sets[False]
        actions = " | ".join(info["ingame_main"][1])
        self.assertRegex(actions, r"\bopen quit\b")
        self.assertTrue("alwaysontop" in info["quit"][0]
                        or order.index("quit") > order.index("ingame_main"))


class DialogTextClearOfButtons(unittest.TestCase):
    """Fix in v0.19.3: the German EXIT dialog's second line ("etwas
    Besseres zu tun hättest!") touched the top of the NEIN button.

    Every dialog of the redesign (vg_shell.h VG_DIALOG) puts its buttons
    at VG_DLG_Y(DLG_H)+DLG_H-34 and its text items at fixed offsets
    VG_DLG_Y(DLG_H)+N with a rect height. quit.menu had DLG_H 96: its
    second line spanned 52..64, the buttons began at 62. The overlap was
    in the layout, only the glyphs decided whether it showed (English has
    no descenders there). This test reads every committed page that uses
    VG_DIALOG - generated or not - and asserts that each text item ends
    at least MIN_GAP units above the buttons (the same rule
    tools/menu-gen/gen_dialogs.py enforces as VG_DLG_MIN_GAP)."""

    MIN_GAP = 4
    # a VG_TEXT / VG_CVARTEXT macro: X, Y, WIDTH, HEIGHT - Y relative to
    # the dialog, HEIGHT a number
    MACRO = re.compile(r"VG_(?:CVAR)?TEXT\([^,]+,\s*VG_DLG_Y\(DLG_H\)\+(\d+),\s*[^,]+,\s*(\d+),")
    # an itemDef rect: rect $evalfloat(X) $evalfloat(VG_DLG_Y(DLG_H)+N) $evalfloat(W) H,
    # H plain or as $evalfloat(H) (common.py wrapped())
    RECT = re.compile(r"rect\s+\S+\s+\$evalfloat\(VG_DLG_Y\(DLG_H\)\+(\d+)\)\s+\S+\s+(?:\$evalfloat\()?(\d+)")

    def test_text_ends_above_buttons(self):
        ui = os.path.join(ROOT, "etmain", "ui")
        problems, checked = [], 0
        for fn in sorted(os.listdir(ui)):
            if not fn.endswith(".menu"):
                continue
            with open(os.path.join(ui, fn), encoding="utf-8") as f:
                text = f.read()
            if "VG_DIALOG(DLG_H" not in text:
                continue
            h = int(re.search(r"#define DLG_H\s+(\d+)", text).group(1))
            items = self.MACRO.findall(text) + self.RECT.findall(text)
            self.assertTrue(items, "%s: no text item found - layout changed?" % fn)
            bottom = max(int(y) + int(ht) for y, ht in items)
            checked += 1
            if bottom + self.MIN_GAP > h - 34:
                problems.append("%s: text ends at %d, buttons start at %d (DLG_H %d), need %d units between"
                                % (fn, bottom, h - 34, h, self.MIN_GAP))
        self.assertEqual(problems, [], "\n".join(problems))
        # quit, disconnect, 2 favourites, 2 tap-outs, vote disabled, warn,
        # HUD editor, default controls
        self.assertGreaterEqual(checked, 10)


if __name__ == "__main__":
    unittest.main(verbosity=1)
