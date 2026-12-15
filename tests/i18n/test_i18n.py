#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 wahke
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
"""test_i18n.py - catalogue tests for VanguardMod's own strings.

  * the extractor's msgid rule == the C encoder's (shared case table
    tests/i18n/msgid_cases.tsv; the C side is test_vg_i18n.c),
  * assets/locale/vanguard.pot is up to date and every msgid has a
    German msgstr with intact placeholders (tools/vg_i18n_extract.py
    --check) - CI fails on a missing translation,
  * the check really fails for a missing / empty / fuzzy / broken
    translation (negative tests on a temp copy),
  * the merged in-game catalogue (ETLegacy's locale/mod/<lang>.po + our
    file, as the pk3 ships it) stays inside the limits of
    src/qcommon/i18n.c (I18N_MAX_ENTRIES, I18N_MAX_CATALOG_BYTES).

Standard library only. Run: python3 tests/i18n/test_i18n.py
"""

import io
import os
import re
import shutil
import sys
import tempfile
import unittest
from contextlib import redirect_stdout

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# No tools/__pycache__ litter in the working tree.
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(ROOT, "tools"))
import vg_i18n_extract as ex  # noqa: E402


def i18n_limit(name):
    """Read a #define from src/qcommon/i18n.c so the test follows it."""
    with open(os.path.join(ROOT, "src", "qcommon", "i18n.c"), encoding="utf-8") as f:
        return int(re.search(r"#define\s+%s\s+(\d+)" % name, f.read()).group(1))


class MsgidRule(unittest.TestCase):
    def test_case_table(self):
        n = 0
        with open(os.path.join(ROOT, "tests", "i18n", "msgid_cases.tsv"), encoding="utf-8") as f:
            for line in f:
                line = line.rstrip("\n")
                if not line or line.startswith("#"):
                    continue
                fmt, sent, want = line.split("\t")
                n += 1
                self.assertEqual(ex.is_sentence(fmt), sent == "1", fmt)
                got = ex.msgid_rule(fmt)
                if want == "-":
                    self.assertIsNone(got, fmt)
                else:
                    self.assertEqual(got, want, fmt)
        self.assertGreaterEqual(n, 10)

    def test_macro_and_concatenation(self):
        text = '#define PFX "^3!%s:^7 "\nvg_Admin_Reply(ctx, PFX "no %s" " here", "x", y);\n'
        macros = ex.collect_macros([text])
        pos = ex.skip_first_arg(text, text.index("(") + 1)
        self.assertEqual(ex.read_string_arg(text, pos, macros), "^3!%s:^7 no %s here")

    def test_non_literal_skipped(self):
        self.assertIsNone(ex.read_string_arg("(fmt, a)", 1, {}))
        self.assertIsNone(ex.read_string_arg('("a" + b)', 1, {}))

    def test_trstr_literal_extracted(self):
        # vg_TrStr("literal") sends the literal as a segment, so the
        # extractor must pick it up like VG_N_("literal"); a bare
        # vg_TrStr("none") once had no msgid and stayed English in
        # German clients (QA 2026-12-06). A non-literal argument (a
        # variable or a VG_N_ marker) yields nothing from this rule.
        def strs(text):
            out = []
            for pat, mode, skip in ex.SERVER_CALLS:
                if mode != "str":
                    continue
                for m in pat.finditer(text):
                    s = ex.read_string_arg(text, m.end(), {})
                    if s is not None:
                        out.append(s)
            return out

        self.assertEqual(strs('x = vg_TrStr("none");'), ["none"])
        self.assertEqual(strs('x = vg_TrStr(name);'), [])
        # the VG_N_ rule finds the marked literal, the vg_TrStr rule not
        self.assertEqual(strs('x = vg_TrStr(VG_N_("off"));'), ["off"])
        # ... and the repository catalogue carries the /vg_funinfo word.
        self.assertIn("none", ex.extract([]))

    def test_comments_ignored(self):
        text = '/* vg_Tr("in a comment") */ x; // vg_Tr("also")\nvg_Tr("real")'
        stripped = ex.strip_comments(text)
        self.assertNotIn("comment", stripped)
        self.assertIn('vg_Tr("real")', stripped)
        self.assertEqual(stripped.count("\n"), text.count("\n"))


class Catalogue(unittest.TestCase):
    def run_check(self):
        buf = io.StringIO()
        with redirect_stdout(buf):
            rc = ex.main_check()
        return rc, buf.getvalue()

    def test_repository_catalogue_complete(self):
        rc, out = self.run_check()
        self.assertEqual(rc, 0, out)

    def test_check_detects_problems(self):
        tmp = tempfile.mkdtemp()
        try:
            de = os.path.join(tmp, "de.po")
            shutil.copy(os.path.join(ex.PO_DIR, "de.po"), de)
            entries = ex.extract([])
            with open(de, encoding="utf-8") as f:
                good = f.read()
            server = next(k for k, v in entries.items() if v["kind"] == "server" and "{1}" in k)
            client = next(k for k, v in entries.items() if v["kind"] == "client" and "%s" in k)

            def problems_for(text):
                with open(de, "w", encoding="utf-8") as f:
                    f.write(text)
                probs = []
                ex.check_language(de, entries, probs)
                return probs

            self.assertEqual(problems_for(good), [])
            # empty msgstr
            bad = re.sub(r'(msgid "%s"\nmsgstr )".*"' % re.escape(server), r'\1""', good)
            self.assertTrue(any("empty msgstr" in p for p in problems_for(bad)))
            # missing entry
            bad = re.sub(r'\nmsgid "%s"\nmsgstr ".*"\n' % re.escape(server), "\n", good)
            self.assertTrue(any("missing msgid" in p for p in problems_for(bad)))
            # lost placeholder
            bad = re.sub(r'(msgid "%s"\nmsgstr ".*?)\{1\}' % re.escape(server), r"\1", good)
            self.assertTrue(any("placeholders differ" in p for p in problems_for(bad)))
            # broken printf conversion
            bad = re.sub(r'(msgid "%s"\nmsgstr ".*?)%%s' % re.escape(client), r"\1%d", good)
            self.assertTrue(any("printf conversions differ" in p for p in problems_for(bad)))
            # fuzzy
            bad = good.replace('msgid "%s"' % server, '#, fuzzy\nmsgid "%s"' % server, 1)
            self.assertTrue(any("fuzzy" in p for p in problems_for(bad)))
            # obsolete
            bad = good + '\nmsgid "no longer in the source"\nmsgstr "weg"\n'
            self.assertTrue(any("obsolete" in p for p in problems_for(bad)))
        finally:
            shutil.rmtree(tmp)

    def test_merged_catalogue_limits(self):
        max_entries = i18n_limit("I18N_MAX_ENTRIES")
        max_bytes = i18n_limit("I18N_MAX_CATALOG_BYTES")
        for path in ex.glob.glob(os.path.join(ex.PO_DIR, "*.po")):
            lang = os.path.basename(path)
            upstream = os.path.join(ROOT, "etmain", "locale", "mod", lang)
            size = os.path.getsize(path) + (os.path.getsize(upstream) if os.path.exists(upstream) else 0)
            # Count like the engine (src/qcommon/i18n.c I18N_InsertEntry):
            # an entry with an empty msgstr is skipped and a msgid that
            # comes again (our overrides, appended after upstream's file)
            # replaces the earlier entry instead of taking a new slot.
            # The plain sum of both files counted every override twice
            # and every untranslated upstream line once and failed the
            # margin with the German polish overrides (v0.18.0) although
            # the engine stores only ~2850 of its 4096 entries.
            stored = set()
            for po in ([upstream] if os.path.exists(upstream) else []) + [path]:
                stored.update(e["msgid"] for e in ex.parse_po(po) if e["msgid"] and e["msgstr"])
            count = len(stored)
            # cgame and ui load the file into a fixed buffer and table
            # (src/qcommon/i18n.c, compiled into both with MODLIB=1) and
            # refuse the whole catalogue when it overflows: keep a margin.
            # v0.25.0-dev4: the limits were raised there (8192 entries,
            # 768 KiB) when the catalogue reached 3670 / 4096; the margin
            # stays 10 %.
            self.assertLess(size, max_bytes * 0.9, lang)
            self.assertLess(count, max_entries * 0.9, lang)


class InsanityLabels(unittest.TestCase):
    """v0.15.0 (v0.14.0 release QA): the !insanity announcement showed the
    raw command word ("switched killercam on") to every player, German
    ones too, because it printed vg_ins_feature_t.name instead of a
    translatable label. These checks keep the root cause from coming
    back: every whitelist row carries a VG_N_ label with a German
    msgstr, and the announcement / map-override reply send that label
    through vg_TrStr, never the bare command word."""

    FUNWAR = os.path.join(ex.ROOT, "src", "game", "bg_vg_funwar.c")
    WARCMDS = os.path.join(ex.ROOT, "src", "game", "g_vg_fun_warcmds.c")

    def rows(self):
        with open(self.FUNWAR, encoding="utf-8") as f:
            text = f.read()
        start = text.index("vg_ins_features[] =")
        table = text[start:text.index("};", start)]
        return re.findall(r'^\s*\{\s*"(\w+)",.*$', table, re.M), table

    def test_every_feature_has_translated_label(self):
        names, table = self.rows()
        self.assertGreaterEqual(len(names), 13)
        labels = re.findall(r'VG_N_\("([^"]+)"\)\s*\}', table)
        self.assertEqual(len(labels), len(names), "every !insanity row needs a VG_N_ label")
        de = ex.parse_po(os.path.join(ex.PO_DIR, "de.po"))
        msgstr = {e["msgid"]: e["msgstr"] for e in de if not e.get("obsolete")}
        for name, label in zip(names, labels):
            self.assertNotEqual(label, name, "label must not be the raw command word")
            self.assertTrue(msgstr.get(label), "no German msgstr for !insanity label %r" % label)

    def test_announcement_sends_label(self):
        with open(self.WARCMDS, encoding="utf-8") as f:
            src = ex.strip_comments(f.read())
        body = src[src.index("void vg_admin_cmdInsanity"):src.index("void vg_FunWar_SendState")]
        announces = re.findall(r"vg_Admin_Announce\((.*?)\);", body, re.S)
        self.assertEqual(len(announces), 2, "on + off announcement")
        for call in announces:
            self.assertIn("vg_TrStr(f->label)", call)
            self.assertNotIn("f->name", call)
        override = re.search(r'"this map\'s settings keep %s as it is"(.*?)\);', body, re.S)
        self.assertIsNotNone(override)
        self.assertIn("vg_TrStr(f->label)", override.group(1))


class MenuAccelerators(unittest.TestCase):
    """fix in v0.19.0: German menus had no letter shortcuts. The ui takes a
    button's accelerator from the "^_" in its TRANSLATED text
    (src/ui/ui_menu.c, Menus_Activate -> menu->onKey); upstream's en.po
    has "^_BACK", "PL^_AY", ..., its de.po has none. Every menu text
    whose English form has a shortcut must keep one in German
    (assets/locale/de.po, partly as upstream overrides), and the German
    letters of one menu file must differ - the last button with a
    letter would win the key. Hub pages that draw the left rail
    (VGHP_RAIL_* macros of ui/vg_hubpage.h) also carry its buttons
    (MSGID_MENU_MAIN_*), whose letters count on every one of them; a
    popup over a page is a menu of its own (own keys)."""

    TEXT = re.compile(r'_\("((?:[^"\\]|\\.)*)"\)')
    RAIL = ["MSGID_MENU_MAIN_%s" % k for k in
            ("PLAY", "HOST", "REPLAYS", "OPTIONS", "PROFILE", "MODS", "CHANGELOG", "CREDITS", "QUIT")]

    @staticmethod
    def catalogue(*paths):
        out = {}
        for path in paths:
            for e in ex.parse_po(path):
                if e["msgid"] and e["msgstr"] and not e.get("obsolete"):
                    out[e["msgid"]] = e["msgstr"]
        return out

    @staticmethod
    def letter(text):
        i = text.find("^_")
        return text[i + 2].lower() if 0 <= i < len(text) - 2 else None

    def test_german_shortcuts(self):
        mod = os.path.join(ROOT, "etmain", "locale", "mod")
        en = self.catalogue(os.path.join(mod, "en.po"))
        # merged like the pk3 ships it: upstream first, our block wins
        de = self.catalogue(os.path.join(mod, "de.po"), os.path.join(ex.PO_DIR, "de.po"))
        checked = 0
        for path in sorted(ex.glob.glob(os.path.join(ROOT, "etmain", "ui", "*.menu"))):
            with open(path, encoding="utf-8", errors="replace") as f:
                text = f.read()
            msgids = list(dict.fromkeys(m.group(1) for m in self.TEXT.finditer(text)))
            if "VGHP_RAIL_" in text:
                msgids = list(dict.fromkeys(msgids + self.RAIL))
            used = {}
            for msgid in msgids:
                english = en.get(msgid, msgid)
                german = de.get(msgid, msgid)
                if not self.letter(english):
                    continue
                checked += 1
                key = self.letter(german)
                name = os.path.basename(path)
                self.assertIsNotNone(key, "%s: %r has an English shortcut but no German one" % (name, msgid))
                self.assertTrue("a" <= key <= "z", "%s: %r German shortcut %r is not a plain letter" % (name, msgid, key))
                self.assertNotIn(key, used, "%s: German shortcut %r of %r is taken by %r" % (name, key, msgid, used.get(key)))
                used[key] = msgid
        self.assertGreater(checked, 50)


class MenuShortcutsPerPage(unittest.TestCase):
    """Fix after v0.19.0: in the German ESC menu ABSTIMMEN ("^_ABSTIMMEN",
    key A) did not react to A, because the in-game rail's ADMIN entry
    below it was "^_ADMIN" in German too. ADMIN is hidden for players
    without an admin level, but Menus_Activate registered its letter all
    the same, and the later item wins (the ui now skips hidden items when
    the key is pressed, src/ui/ui_menu.c Menu_AcceleratorItem; the
    letters must still be unique for the players who see them). MenuAccelerators above did not see
    it: it reads the _("...") texts of each .menu file, and the in-game
    rail lives in the VG_SHELL_INGAME macro of ui/vg_shell.h.

    This test therefore looks at the pages as the game builds them: every
    etmain/ui/*.menu goes through the C preprocessor (the ui's own
    precompiler takes the same #include / #define / #ifdef syntax), once
    in game and once with FUI defined (main menu, src/ui/ui_main.c), and
    each menuDef's itemDefs are read with their text. For English
    (ETLegacy's locale/mod/en.po, else the msgid) and German (merged like
    the pk3 ships it) it asserts, per menuDef and counting HIDDEN items
    (cvarTest/showCvar/hideCvar: a hidden item depends on the player's
    rights, the letter must still be unique for the player who sees it):

      * the rail's own entries (items named "vgr_*" from VG_RAILBUTTON,
        "bttn_*" from the hub-page rail of ui/vg_hubpage.h) never share a
        letter - every rail entry is on every page that draws the rail;
      * the page's own buttons never share a letter;
      * a page button MAY take a rail letter only if it comes after the
        rail (it then wins the key on that page, the documented design
        of vg_shell.h, e.g. V opens VIEW on an options page, not VOTE).

    The same label twice (one button in two show/hide states) counts
    once. Needs a C compiler's preprocessor ($CC, default cc), which
    tests/i18n/run_tests.sh needs anyway."""

    TOK = re.compile(r'"(?:[^"\\]|\\.)*"|[{}()]|[^\s{}()"]+')
    HUB_RAIL = {"bttn_" + k for k in
                ("play", "host", "replays", "options", "profile", "mods", "changelog", "credits", "exit")}

    @classmethod
    def setUpClass(cls):
        # The menus include ui/version_generated.h, which CMake writes at
        # build time; a stub from its template (every @VAR@ -> 0) is
        # enough, the version strings carry no shortcut.
        cls.work = tempfile.mkdtemp()
        os.makedirs(os.path.join(cls.work, "ui"))
        with open(os.path.join(ROOT, "cmake", "version_generated.h.in"), encoding="utf-8") as f:
            stub = re.sub(r"@[A-Z_]+@", "0", f.read())
        with open(os.path.join(cls.work, "ui", "version_generated.h"), "w", encoding="utf-8") as f:
            f.write(stub)
        mod = os.path.join(ROOT, "etmain", "locale", "mod")
        cls.langs = (("en", MenuAccelerators.catalogue(os.path.join(mod, "en.po"))),
                     ("de", MenuAccelerators.catalogue(os.path.join(mod, "de.po"),
                                                       os.path.join(ex.PO_DIR, "de.po"))))

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    def preprocess(self, path, fui):
        import subprocess
        cmd = [os.environ.get("CC", "cc"), "-E", "-P", "-x", "c",
               "-I", os.path.join(ROOT, "etmain"), "-I", self.work]
        cmd += ["-DFUI"] if fui else []
        # No check=True: the ui's precompiler pastes string literals
        # ("vgr_vote" ## "_hov"), which cpp reports as an error but still
        # writes out side by side - harmless for reading texts.
        out = subprocess.run(cmd + [path], capture_output=True, text=True).stdout
        self.assertIn("menuDef", out, "%s: preprocessing failed" % os.path.basename(path))
        return out

    def menus(self, text):
        """-> [(menu name, [(item name, text), ...])] in file order."""
        toks = self.TOK.findall(text)
        res, i = [], 0
        while i < len(toks):
            if toks[i] != "menuDef" or toks[i + 1] != "{":
                i += 1
                continue
            depth, j, name, items, cur, idepth = 0, i + 1, None, [], None, 0
            while j < len(toks):
                t = toks[j]
                if t == "{":
                    depth += 1
                elif t == "}":
                    depth -= 1
                    if cur is not None and depth < idepth:
                        items.append(tuple(cur))
                        cur = None
                    if depth == 0:
                        break
                elif t == "itemDef" and toks[j + 1] == "{":
                    cur, idepth = [None, None], depth + 1
                elif cur is None and depth == 1 and t == "name" and name is None:
                    name = toks[j + 1].strip('"')
                elif cur is not None and depth == idepth:
                    if t == "name" and cur[0] is None:
                        cur[0] = toks[j + 1].strip('"')
                    elif t == "text":
                        # text "X" or text _("X"); adjacent literals join
                        k = j + 3 if toks[j + 1] == "_" else j + 1
                        s = ""
                        while toks[k].startswith('"'):
                            s += toks[k][1:-1]
                            k += 1
                        cur[1] = s
                j += 1
            res.append((name, items))
            i = j
        return res

    def is_rail(self, item):
        return bool(item) and (item.startswith("vgr_") or item in self.HUB_RAIL)

    def test_unique_shortcuts_per_page(self):
        letter = MenuAccelerators.letter
        problems, checked = [], 0
        for path in sorted(ex.glob.glob(os.path.join(ROOT, "etmain", "ui", "*.menu"))):
            for fui in (False, True):
                for menu, items in self.menus(self.preprocess(path, fui)):
                    for lang, cat in self.langs:
                        rail, page = {}, {}
                        for item, msgid in items:
                            key = letter(cat.get(msgid, msgid)) if msgid else None
                            if not key:
                                continue
                            checked += 1
                            where = "%s %s %s (%s)" % (os.path.basename(path), menu, lang,
                                                       "main menu" if fui else "in game")
                            if self.is_rail(item):
                                if rail.get(key, msgid) != msgid:
                                    problems.append("%s: rail %r and %r share %r" % (where, rail[key], msgid, key))
                                if page.get(key, msgid) != msgid:
                                    problems.append("%s: rail %r comes after page button %r, both %r"
                                                    % (where, msgid, page[key], key))
                                rail[key] = msgid
                            else:
                                if page.get(key, msgid) != msgid:
                                    problems.append("%s: %r and %r share %r" % (where, page[key], msgid, key))
                                page[key] = msgid
        self.assertEqual(problems, [], "\n".join(sorted(set(problems))))
        self.assertGreater(checked, 500)

    def test_hidden_admin_entry_counted(self):
        """The regression itself: the ESC menu's rail carries the hidden
        ADMIN entry, and its German letter differs from ABSTIMMEN's."""
        text = self.preprocess(os.path.join(ROOT, "etmain", "ui", "ingame_main.menu"), False)
        items = dict(next(m for m in self.menus(text) if m[0] == "ingame_main")[1])
        self.assertEqual(items.get("vgr_admin"), "^_ADMIN")
        de = dict(self.langs)["de"]
        self.assertNotEqual(MenuAccelerators.letter(de["^_ADMIN"]),
                            MenuAccelerators.letter(de["MSGID_MENU_INGAME_VOTE"]))


if __name__ == "__main__":
    unittest.main(verbosity=1)
