#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
#
# VanguardMod is free software: you can redistribute it and/or modify it
# under the terms of the GNU General Public License as published by the
# Free Software Foundation, either version 3 of the License, or (at your
# option) any later version. It is distributed WITHOUT ANY WARRANTY; see
# the GNU General Public License (COPYING.txt) for details.

"""gen_changelogs.py - build the in-game CHANGELOG files from the release notes.

The main menu's CHANGELOG popup (etmain/ui/changelog.menu, loader in
src/ui/ui_main_changelog.c) lists every ``*.changelog`` file under
``etmain/changelogs/`` that the build packs into the mod pk3. This script
owns that directory: it writes one file per released VanguardMod version,
taken from the matching ``## vX.Y.Z`` section of docs/RELEASE_NOTES.md,
plus one short "ETLegacy base" file that points at the upstream history.
Every other file in the directory is deleted, so a renamed or dropped
release cannot leave a stale entry in the pk3.

Usage (python3, standard library only):

    tools/gen_changelogs.py           # rewrite etmain/changelogs/
    tools/gen_changelogs.py --check   # exit 1 if the directory is stale
                                      # (CI runs this, see ci.yml)

Which sections count as "released":
    every ``## v<digits>(.<digits>)+[letter]`` heading WITHOUT a
    pre-release suffix (``-rc1`` etc.). ``## Unreleased`` is skipped on
    purpose: changes pending for the next release live there, and the
    file for that release appears automatically once the release step
    renames the section to ``## vX.Y.Z`` and this script is re-run.
    Git tags are deliberately NOT consulted: CI checks out shallow clones,
    and the notes file is the single source the release process already
    edits (docs/RELEASE_PROCESS.md).

The file format the loader expects (read from ui_main_changelog.c and the
ETLegacy files this replaces):
    * plain text, one list row per line (LF or CRLF), no wrapping by the
      UI - a too long line is simply clipped by the 540 px wide listbox
      at text scale .2, so we wrap at WIDTH visible characters (the
      upstream files wrap at 80-85);
    * ET colour codes ``^X``: the listbox forecolor is grey (.6), the
      upstream files use ``^d`` for top headings (we use ``^3``, see
      COL_H3), ``^f`` for sub
      headings, ``^8`` (orange) for cvars/commands and ``^9`` (grey) to
      return to body text, ``^7`` (white) for emphasis - we keep that
      convention so our files look like the ones players know;
    * every line is drawn on its own, so a colour does NOT carry over to
      the next line - wrapped lines re-open the active colour;
    * ASCII only: the UI fonts have no glyphs for most Unicode
      punctuation the notes use (em dash, arrows, check marks...);
    * loader limits (static buffers in the UI VM): 256 files, 2048 lines
      and 131072 bytes per file, 64 byte file names (MAX_QPATH) and an
      8192 byte buffer for the whole directory listing. The script
      refuses to write output that would be truncated in game.

Besides the .changelog files the script writes ``news.txt``: the newest
entries for the NEWS panel of the main menu (src/ui/ui_vg_hub.c,
docs/MAIN_MENU.md), one line per entry and language,
``<lang> TAB <version> TAB <title> TAB <text>``, newest first, at most
NEWS_PER_LANG per language ("en" and "de"). The CHANGELOG popup ignores
it (it lists ``*.changelog`` only). Where an entry comes from, per
released section:
    * ``<!-- news: Title | One or two sentences -->`` and
      ``<!-- news-de: Titel | Text -->`` comment lines (invisible on
      GitHub and in the changelog files) - written by the release step,
      they win;
    * otherwise English: every ``###`` heading except the German summary
      and generic ones ("Fixes", "New", ...) with the first sentence of
      the text below it; German: every bullet of ``### Deutsch
      (Kurzfassung)``, the bold lead as title, the first sentence of the
      rest as text; a section without a German summary repeats the
      English entries.
So the panel needs nothing per release in the code or menus.

The popup title is built from the file name: the loader strips the
``.changelog`` extension and turns ``_`` into spaces, so
``VanguardMod_v0.9.0.changelog`` reads "CHANGELOG - VanguardMod v0.9.0".
The loader sorts entries newest first with a natural (numeric-aware)
order, so v0.10.0 will sort above v0.9.0 and the ETLegacy base file
(``E`` < ``V``) stays at the bottom.
"""

import argparse
import re
import sys
import unicodedata
from pathlib import Path

# Repository layout, relative to this file (tools/ sits in the repo root).
REPO = Path(__file__).resolve().parent.parent
NOTES = REPO / "docs" / "RELEASE_NOTES.md"
OUTDIR = REPO / "etmain" / "changelogs"

# Visible characters per line. Upstream ETLegacy files go up to 85; 80
# leaves some margin for wide glyphs (W, M) in the proportional font.
WIDTH = 80

# Mirrors of the static limits in src/ui/ui_main_changelog.c. If you raise
# them there, raise them here too (and the other way round).
MAX_FILES = 256
MAX_LINES = 2048
MAX_TEXT = 131072 - 1   # one byte is kept for the terminator
MAX_QPATH = 64          # includes the terminator
MAX_LISTING = 8192      # trap_FS_GetFileList buffer, NUL-separated names

# ET colour codes, same roles as in the upstream ETLegacy changelogs.
COL_BODY = "^9"    # back to grey body text
COL_CODE = "^8"    # `inline code`: cvars, commands, file names
COL_BOLD = "^7"    # **bold** and the title line
# ### section heading. Upstream uses ^d (= ^D, blue 0/.5/1); on the
# popup's black background that blue was the dimmest colour on the page,
# so section headings did not stand out from the grey body text
# (v0.11.1 menu review). Yellow is the brightest code that is not
# already taken by a role here (white = bold, orange = code).
COL_H3 = "^3"
COL_H4 = "^f"      # #### sub heading

# The ETLegacy release VanguardMod is built on (see README.md / NOTICE).
ETL_BASE_VERSION = "2.83.2"
BASE_FILE = "ETLegacy_%s_base.changelog" % ETL_BASE_VERSION

# Text of the base file. It replaces the 38 id Software / ETLegacy
# changelogs (ET 1.0 ... ETLegacy 2.84) that came with the fork: they are
# upstream documentation, still published upstream, and showing them in
# our menu suggested they were VanguardMod changes. Kept ASCII and
# pre-wrapped below WIDTH.
BASE_TEXT = """^7ET: Legacy base^9

VanguardMod is based on ^7ET: Legacy %(v)s^9 (GPL-3.0), which in turn is based
on the Wolfenstein: Enemy Territory GPL source release by id Software.

The ET: Legacy and Enemy Territory changelogs that this menu showed before
(Enemy Territory 1.0 up to the ET: Legacy 2.84 work in progress) are upstream
history, not VanguardMod changes, so they are no longer shipped with the mod.
They are still available upstream:

  ^7https://github.com/etlegacy/etlegacy/releases^9

The entries above this one list the VanguardMod releases, newest first.
""" % {"v": ETL_BASE_VERSION}

# A released version heading: "## v0.9.0 - title" / "## v0.3.8a - ...".
# A pre-release suffix ("-rc2") makes the regex fail on purpose: release
# candidates are not listed in game.
RE_VERSION_HEADING = re.compile(r"^## (v\d+(?:\.\d+)+[a-z]?)(?![\w.-])(.*)$")

# Unicode punctuation found in the notes, mapped to readable ASCII. Anything
# not listed falls back to NFKD decomposition, then to "?".
TRANSLIT = {
    "—": "-",      # em dash
    "–": "-",      # en dash
    "→": "->",     # rightwards arrow
    "←": "<-",
    "↔": "<->",
    "≥": ">=",
    "≤": "<=",
    "≈": "~",
    "≠": "!=",
    "×": "x",      # multiplication sign
    "·": "-",      # middle dot (used as a separator)
    "…": "...",
    "§": "Sec. ",
    "±": "+/-",
    "²": "2",      # superscript two ("m2")
    "µ": "u",      # micro ("us")
    "α": "alpha",
    "π": "pi",
    "∈": " in ",
    "⊃": " contains ",
    "✅": "[OK]",
    "✓": "[OK]",
    "✔": "[OK]",
    "‘": "'",
    "’": "'",
    "“": '"',
    "”": '"',
    " ": " ",
    # German summary of the release notes (since v0.14.0). The NFKD
    # fallback below would turn "für" into "fur" and the German low
    # opening quote into "?"; the usual German ASCII spelling keeps the
    # text readable for German players in the in-game CHANGELOG.
    "\u00e4": "ae",   # a umlaut
    "\u00f6": "oe",   # o umlaut
    "\u00fc": "ue",   # u umlaut
    "\u00c4": "Ae",
    "\u00d6": "Oe",
    "\u00dc": "Ue",
    "\u00df": "ss",   # sharp s
    "\u201e": '"',    # German low opening quote
}


# Letters the NEWS panel keeps as they are (UTF-8 in news.txt). Why only
# there: the main menu draws its text with the UI fonts' UTF-8 support -
# the same screen shows the German button "ÄNDERUNGEN" and the card text
# "Doppelsprung · Messer" from the translation catalogue - so news.txt can
# carry the German letters, and "Blindgaenger" next to "ÄNDERUNGEN" looked
# broken (v0.17.0 shot). The CHANGELOG popup's .changelog files stay ASCII
# (loader limits and fonts documented above). Everything else (dashes,
# arrows, quotes) is still transliterated for the news, as before.
NEWS_KEEP = frozenset("\u00e4\u00f6\u00fc\u00c4\u00d6\u00dc\u00df")


def to_ascii(text, keep=frozenset()):
    """Return text with every non-ASCII character replaced (see TRANSLIT),
    except the characters in keep (NEWS_KEEP for news.txt)."""
    out = []
    for i, ch in enumerate(text):
        if ord(ch) < 128 or ch in keep:
            out.append(ch)
        elif ch in TRANSLIT:
            rep = TRANSLIT[ch]
            # An upper-case umlaut inside an all-caps word ("NÄCHSTE MAP"
            # in the v0.11.1 notes) becomes "AE", not "Ae": "NAECHSTE"
            # reads right, "NAeCHSTE" does not.
            if ch.isupper() and len(rep) > 1 and i + 1 < len(text) and text[i + 1].isupper():
                rep = rep.upper()
            out.append(rep)
        else:
            # e.g. accented letters: "e" from "e-acute"; unknown -> "?"
            plain = unicodedata.normalize("NFKD", ch).encode("ascii", "ignore")
            out.append(plain.decode("ascii") or "?")
    return "".join(out)


def is_colour_code(text, i):
    """True if text[i:i+2] is an ET colour code (same rule as
    Q_IsColorString: '^' followed by a printable non-'^' character)."""
    return (text[i] == "^" and i + 1 < len(text)
            and text[i + 1] != "^" and text[i + 1].isprintable()
            and not text[i + 1].isspace())


def visible_len(text):
    """Length as drawn in game: colour codes take no space."""
    n = 0
    i = 0
    while i < len(text):
        if is_colour_code(text, i):
            i += 2
            continue
        n += 1
        i += 1
    return n


def last_colour(text, start):
    """The colour active at the end of text, given the colour at its start."""
    col = start
    i = 0
    while i < len(text):
        if is_colour_code(text, i):
            col = text[i:i + 2]
            i += 2
            continue
        i += 1
    return col


def render_inline(text, base):
    """Convert one block's markdown inline syntax into ET colour codes.

    base is the colour of the surrounding block (body grey, heading
    colour...). Handles `code`, **bold**, *italic* (markers dropped,
    there is no italic font), [links](url) (link text only: URLs of
    repository docs mean nothing in game) and backslash escapes.

    ET colour codes written literally in the notes (e.g. `^8Vanguard^7Mod`
    where the notes describe the branding) must stay visible as text, not
    silently recolour the line. ET has no real escape for '^', but the
    renderer draws a '^' that is followed by another '^' as a glyph
    (Q_IsColorString is false for "^^"), so "^^88" draws "^8": a literal
    caret, then the colour code "^8" (consumed), then the character "8"
    in that colour. See escape_colour_codes().
    """
    out = []
    bold = False
    i = 0

    def current():
        # Colour to return to after a code span / at the end of bold.
        return COL_BOLD if bold else base

    while i < len(text):
        ch = text[i]
        if ch == "\\" and i + 1 < len(text) and not text[i + 1].isalnum():
            out.append(text[i + 1])   # markdown escape, e.g. backslash-star -> star
            i += 2
            continue
        if ch == "`":
            m = re.match(r"(`+)(.+?)\1(?!`)", text[i:])
            if m:
                out.append(COL_CODE + escape_colour_codes(m.group(2), COL_CODE) + current())
                i += m.end()
                continue
        if text.startswith("**", i):
            bold = not bold
            out.append(current())
            i += 2
            continue
        if ch == "*":
            m = re.match(r"\*([^*\s][^*]*?)\*", text[i:])
            if m:
                out.append(render_inline(m.group(1), current()))
                i += m.end()
                continue
        if ch == "[":
            m = re.match(r"\[([^\]]+)\]\(([^)\s]*)\)", text[i:])
            if m:
                out.append(render_inline(m.group(1), current()))
                i += m.end()
                continue
        if ch == "<":
            # <https://...> autolink -> the bare URL
            m = re.match(r"<(https?://[^>\s]+)>", text[i:])
            if m:
                out.append(m.group(1))
                i += m.end()
                continue
        if is_colour_code(text, i):
            out.append(escape_colour_codes(text[i:i + 2], current()))
            i += 2
            continue
        out.append(ch)
        i += 1

    rendered = "".join(out)
    # Drop colour codes that are immediately overridden ("^9^7" -> "^7") so
    # the files stay readable when somebody opens them in an editor.
    return collapse_codes(rendered)


def collapse_codes(text):
    """Remove colour codes that are overridden by the very next code.

    Uses the same colour-code test as the renderer, so the "^^XX" escapes
    of escape_colour_codes() are left alone.
    """
    out = []
    i = 0
    while i < len(text):
        if (is_colour_code(text, i) and i + 2 < len(text)
                and is_colour_code(text, i + 2)
                and not (i > 0 and text[i - 1] == "^")):
            i += 2      # overridden by the next code: drop it
            continue
        out.append(text[i])
        i += 1
    return "".join(out)


def escape_colour_codes(text, restore):
    """Make every ET colour code in text print as text.

    "^X" becomes "^^XX" + restore: the first '^' is drawn as a glyph, "^X"
    is consumed as a colour code, the second X is drawn (tinted in colour
    X - unavoidable, there is no way to draw a digit after '^' without the
    renderer reading a code), then restore returns to the span colour.
    """
    out = []
    i = 0
    while i < len(text):
        if is_colour_code(text, i):
            out.append("^^" + text[i + 1] + text[i + 1] + restore)
            i += 2
            continue
        out.append(text[i])
        i += 1
    return "".join(out)


def split_long_word(word, room, width):
    """Hard-split a word that is wider than a whole line (long paths/URLs).

    Splits at visible characters only, never inside a colour code. The
    first piece fills the room left on the current line.
    """
    pieces = []
    cur = []
    n = 0
    limit = room
    i = 0
    while i < len(word):
        if is_colour_code(word, i):
            cur.append(word[i:i + 2])
            i += 2
            continue
        if n >= limit:
            pieces.append("".join(cur))
            cur = []
            n = 0
            limit = width
        cur.append(word[i])
        n += 1
        i += 1
    pieces.append("".join(cur))
    return pieces


def wrap(text, first_prefix, cont_prefix, base, width=WIDTH):
    """Greedy word wrap on visible width, carrying colours across lines.

    Every list row is drawn separately and starts in the listbox
    forecolor, so when a line ends inside a coloured span the next line
    re-opens that colour after its indent prefix.
    """
    words = text.split()
    lines = []
    line = first_prefix
    line_vis = visible_len(first_prefix)
    has_word = False
    colour = base

    def flush():
        nonlocal line, line_vis, has_word, colour
        lines.append(line.rstrip())
        colour = last_colour(line, colour)
        reopen = colour if colour != base else ""
        line = cont_prefix + reopen
        line_vis = len(cont_prefix)
        has_word = False

    for word in words:
        wlen = visible_len(word)
        sep = 1 if has_word else 0
        if line_vis + sep + wlen <= width:
            line += (" " if has_word else "") + word
            line_vis += sep + wlen
            has_word = True
            continue
        if has_word:
            flush()
        if line_vis + wlen <= width:
            line += word
            line_vis += wlen
            has_word = True
            continue
        # Wider than a full line: split it.
        pieces = split_long_word(word, width - line_vis, width - len(cont_prefix))
        for k, piece in enumerate(pieces):
            line += piece
            line_vis += visible_len(piece)
            has_word = True
            if k + 1 < len(pieces):
                flush()
    if has_word or not lines:
        lines.append(line.rstrip())
    return [collapse_codes(l) for l in lines]


RE_LIST = re.compile(r"^(\s*)([-*+]|\d+[.)])\s+(.*)$")
RE_TABLE_SEP = re.compile(r"^\|?\s*:?-{2,}:?\s*(\|\s*:?-{2,}:?\s*)*\|?\s*$")


def table_cells(line):
    """Split a markdown table row into stripped cells (no escaped pipes in
    our notes, so a plain split is enough)."""
    row = line.strip()
    if row.startswith("|"):
        row = row[1:]
    if row.endswith("|"):
        row = row[:-1]
    return [c.strip() for c in row.split("|")]


def convert_section(version, heading_rest, body_lines):
    """Turn one RELEASE_NOTES section into the text of a .changelog file."""
    out = []

    # Title line: "VanguardMod v0.9.0 - <subtitle> (date)". The heading
    # rest starts with a separator dash (em dash in most sections).
    subtitle = to_ascii(heading_rest).strip()
    subtitle = re.sub(r"^[-:\s]+", "", subtitle)
    title = COL_BOLD + "VanguardMod " + version + COL_BODY
    if subtitle:
        title += " - " + render_inline(subtitle, COL_BODY)
    out.extend(wrap(title, "", "", COL_BODY))

    # Block parser state. A "block" is a paragraph or one list item whose
    # source lines are joined before wrapping.
    block = None          # (first_prefix, cont_prefix, [text parts])
    in_fence = False
    fence_indent = 0      # indentation of the opening ``` (stripped from code)
    table_header = None
    # Source indentation of the open list levels. The notes are not
    # consistent (some sections start top-level bullets at column 2), so
    # nesting is derived from relative indentation, and top-level bullets
    # always start at column 0 like in the upstream files.
    list_stack = []
    item_cont = None      # continuation prefix of the last list item

    def blank():
        # At most one empty row in a row, never at the very top.
        if out and out[-1] != "":
            out.append("")

    def end_block():
        nonlocal block
        if block is not None:
            first, cont, parts = block
            text = render_inline(" ".join(parts), COL_BODY)
            out.extend(wrap(text, first, cont, COL_BODY))
            block = None

    def leave_list():
        # A heading, table or unindented paragraph ends any open list.
        nonlocal item_cont
        del list_stack[:]
        item_cont = None

    for raw in body_lines:
        line = to_ascii(raw.rstrip("\n").rstrip()).replace("\t", "    ")
        lead = len(line) - len(line.lstrip())

        # ``` fenced code: copied verbatim (no inline markup), indented
        # under the list item it belongs to, hard-wrapped only if it would
        # otherwise be clipped. Each row re-opens the code colour because
        # rows are drawn separately.
        if line.lstrip().startswith("```"):
            end_block()
            in_fence = not in_fence
            fence_indent = lead
            continue
        if in_fence:
            code = line[min(fence_indent, lead):]
            indent = (item_cont or "") + "  "
            for piece in split_long_word(code, WIDTH - len(indent), WIDTH - len(indent)):
                out.append((indent + COL_CODE + piece).rstrip())
            continue

        stripped = line.strip()

        if not stripped:
            end_block()
            table_header = None
            blank()
            continue

        if stripped.startswith("<!--") or re.match(r"^(-{3,}|\*{3,}|_{3,})$", stripped):
            # HTML comments / horizontal rules have no in-game equivalent.
            end_block()
            continue

        m = re.match(r"^(#{3,6})\s+(.*)$", stripped)
        if m:
            end_block()
            leave_list()
            blank()
            colour = COL_H3 if len(m.group(1)) == 3 else COL_H4
            heading = render_inline(m.group(2).strip(), colour)
            out.extend(wrap(colour + heading, "", "", colour))
            blank()
            continue

        if stripped.startswith("|"):
            end_block()
            leave_list()
            cells = table_cells(stripped)
            if RE_TABLE_SEP.match(stripped):
                continue
            if table_header is None:
                # The first row is the header: it names the columns used
                # to label the values of the data rows below.
                table_header = cells
                continue
            # A table does not fit 80 columns; turn each data row into a
            # bullet: "* <first cell> - Header2: cell2; Header3: cell3".
            parts = [cells[0]]
            labelled = []
            for h, c in zip(table_header[1:], cells[1:]):
                if c:
                    labelled.append(("%s: %s" % (h, c)) if h else c)
            if labelled:
                parts.append("- " + "; ".join(labelled))
            text = render_inline(" ".join(parts), COL_BODY)
            out.extend(wrap(text, "* ", "  ", COL_BODY))
            continue

        m = RE_LIST.match(line)
        if m:
            end_block()
            while list_stack and list_stack[-1] > lead:
                list_stack.pop()
            if not list_stack or list_stack[-1] < lead:
                list_stack.append(lead)
            indent = "  " * (len(list_stack) - 1)
            if not indent:
                # One empty row between top-level bullets (v0.11.1): the
                # notes' bullets are long multi-line paragraphs and the
                # popup draws them in a fixed 10-11 px row grid, so
                # without a gap the page read as one wall of text.
                # blank() never doubles an empty row; nested bullets stay
                # tight under their parent.
                blank()
            marker = "*" if m.group(2) in "-*+" else m.group(2)
            first = indent + marker + " "
            item_cont = " " * len(first)
            block = (first, item_cont, [m.group(3)])
            continue

        if stripped.startswith(">"):
            # Block quote (the release summary): a plain paragraph.
            text = stripped.lstrip(">").strip()
            if block is not None and block[0] == "" and block[1] == "":
                block[2].append(text)
            else:
                end_block()
                leave_list()
                if text:
                    block = ("", "", [text])
            continue

        if block is not None:
            # Lazy continuation of the current paragraph / list item.
            block[2].append(stripped)
        elif lead > 0 and item_cont is not None:
            # Indented paragraph after a blank line or a code block: it
            # still belongs to the last list item, keep its indentation.
            block = (item_cont, item_cont, [stripped])
        else:
            leave_list()
            block = ("", "", [stripped])
    end_block()
    while out and out[-1] == "":
        out.pop()
    return "\n".join(out) + "\n"


def parse_notes(text):
    """Yield (version, heading_rest, body_lines) for released sections, in
    file order (newest first in RELEASE_NOTES.md)."""
    sections = []
    current = None
    for line in text.splitlines():
        if line.startswith("## "):
            current = None
            m = RE_VERSION_HEADING.match(line)
            if m:
                current = (m.group(1), m.group(2), [])
                sections.append(current)
            continue
        if current is not None:
            current[2].append(line)
    return sections


def file_name(version):
    """Changelog file name for a version; the loader turns it into the
    popup title "CHANGELOG - VanguardMod vX.Y.Z"."""
    return "VanguardMod_%s.changelog" % version


# ---------------------------------------------------------------------
# NEWS panel of the main menu (news.txt)
# ---------------------------------------------------------------------

NEWS_FILE = "news.txt"
NEWS_PER_LANG = 4          # the main menu shows 2; spare lines cost nothing
NEWS_TITLE_MAX = 60        # characters; the panel draws the title on one line
NEWS_TEXT_MAX = 170        # characters; the panel wraps the text on two lines
# Byte limits of the loader (src/ui/ui_vg_hub.c, vgHubNews_t title[96] /
# text[256], published as cvars of at most MAX_CVAR_VALUE_STRING 256 bytes
# incl. the NUL). Checked in bytes because the kept German letters take two
# bytes in UTF-8: 170 characters can exceed 255 bytes, and Q_strncpyz
# would cut a letter in half.
NEWS_TITLE_MAX_BYTES = 95
NEWS_TEXT_MAX_BYTES = 255


def encoding_of(name):
    """news.txt is UTF-8 (German letters kept, see NEWS_KEEP); every
    .changelog file stays plain ASCII."""
    return "utf-8" if name == NEWS_FILE else "ascii"
# Explicit entry: "<!-- news: Title | Text -->" / "<!-- news-de: ... -->".
RE_NEWS = re.compile(r"^<!--\s*news(-de)?\s*:\s*(.*?)\s*-->\s*$")
# ### headings that are no feature name: no news entry of their own.
NEWS_SKIP_HEADINGS = re.compile(
    r"^(deutsch\b|fixes\b|fixed\b|new\b|upgrade\b|for players\b|"
    r"for server admins\b|downloads\b|polish\b|menus\b)", re.I)


def plain_text(md):
    """Markdown inline text -> plain one-liner for the NEWS panel (no colour
    codes: the panel draws title and text in fixed colours). ASCII except
    the German letters in NEWS_KEEP, which the panel renders (UTF-8)."""
    t = re.sub(r"\[([^\]]+)\]\([^)]*\)", r"\1", md)     # [text](url) -> text
    t = re.sub(r"`+([^`]*)`+", r"\1", t)                  # `code` -> code
    t = t.replace("**", "").replace("\\", "")
    t = re.sub(r"(?<![*\w])\*([^*\s][^*]*?)\*", r"\1", t)  # *italic*
    t = to_ascii(t, NEWS_KEEP).replace("\t", " ")
    t = re.sub(r"\^(?=[^\s^])", "", t)    # a literal "^8" must not recolour the panel
    return " ".join(t.split())


def first_sentence(text, limit=NEWS_TEXT_MAX):
    """The first sentence (up to ". " / "; ") of text, cut at a word
    boundary with "..." if it is still longer than limit."""
    m = re.search(r"^(.{10,}?[.;!?])(\s|$)", text)
    if m:
        text = m.group(1)
        if text.endswith(";"):
            text = text[:-1] + "."
    if len(text) > limit:
        text = text[:limit - 3].rsplit(" ", 1)[0].rstrip(",;:- ") + "..."
    return text


def short_title(title):
    """A heading as panel title: the part before a ":" ("Trip mines:
    engineer only, ..." -> "Trip mines"), cut at a word if still long."""
    if ":" in title and title.index(":") >= 8:
        title = title.split(":", 1)[0]
    if len(title) > NEWS_TITLE_MAX:
        title = title[:NEWS_TITLE_MAX - 3].rsplit(" ", 1)[0].rstrip(",;:- ") + "..."
    return title


def capitalise(text):
    """German summary bullets continue the bold lead in lower case
    ("**Verstecken:** ein Team ..."); as a stand-alone text the first
    letter is upper case."""
    return text[:1].upper() + text[1:]


def news_from_section(body):
    """(english, german, explicit_en, explicit_de) entry lists of one
    released section; each entry is (title, text)."""
    en, de, xen, xde = [], [], [], []
    heading = None          # current ### heading
    para = None             # collected text under it, None = not started
    in_german = False
    bullet = None           # current German summary bullet

    def close_para():
        nonlocal heading, para
        if heading is not None and para:
            en.append((heading, first_sentence(plain_text(" ".join(para)))))
            heading = None
        para = None

    def close_bullet():
        nonlocal bullet
        if bullet:
            raw = " ".join(bullet)
            m = re.match(r"^\*\*(.+?)\*\*\s*(.*)$", raw)
            if m:
                title = plain_text(m.group(1)).rstrip(":").strip()
                title = re.sub(r"\s*\(.*?\)\s*$", "", title)   # "Verstecken (Fun-Modus, ...)"
                text = plain_text(m.group(2))
                if title and text:
                    de.append((short_title(title), first_sentence(capitalise(text))))
        bullet = None

    for raw in body:
        line = raw.rstrip()
        stripped = line.strip()
        m = RE_NEWS.match(stripped)
        if m:
            parts = m.group(2).split("|", 1)
            if len(parts) != 2 or not parts[0].strip() or not parts[1].strip():
                raise SystemExit("error: news comment needs 'Title | Text': %s" % stripped)
            title, text = plain_text(parts[0]), plain_text(parts[1])
            if len(title) > NEWS_TITLE_MAX or len(text) > NEWS_TEXT_MAX:
                raise SystemExit("error: news entry too long (title <= %d, text <= %d characters): %s"
                                 % (NEWS_TITLE_MAX, NEWS_TEXT_MAX, stripped))
            (xde if m.group(1) else xen).append((title, text))
            continue
        if stripped.startswith("<!--"):
            continue
        h = re.match(r"^###\s+(.*)$", stripped)
        if h:
            close_para()
            close_bullet()
            name = plain_text(h.group(1))
            in_german = name.lower().startswith("deutsch")
            heading = None if (in_german or NEWS_SKIP_HEADINGS.match(name)) else short_title(name)
            continue
        if stripped.startswith("#"):
            close_para()
            close_bullet()
            heading = None
            continue
        if in_german:
            b = RE_LIST.match(line)
            if b and not line.startswith((" ", "\t")):
                close_bullet()
                bullet = [b.group(3)]
            elif bullet is not None and stripped:
                bullet.append(stripped)
            elif not stripped:
                close_bullet()
            continue
        if heading is None:
            continue
        if not stripped:
            if para:
                close_para()
            continue
        b = RE_LIST.match(line)
        text = b.group(3) if b else stripped.lstrip(">").strip()
        if para is None and b:
            # "- **Engineer only:** only engineers ..." -> the bold lead
            # repeats the heading's topic; the text after it is the news
            text = re.sub(r"^\*\*[^*]{1,60}?:\*\*\s*", "", text)
            text = capitalise(text)
        if para is None:
            # a pointer like "Details in docs/X.md (...)" is no news text
            if text.lower().startswith("details in"):
                continue
            para = [text]
        elif b:
            close_para()        # the first bullet / paragraph is enough
        else:
            para.append(text)
    close_para()
    close_bullet()
    return en, de, xen, xde


def build_news(sections):
    """Text of news.txt from the parsed released sections (newest first)."""
    out = {"en": [], "de": []}
    for version, _rest, body in sections:
        en, de, xen, xde = news_from_section(body)
        en = xen or en
        de = xde or de or en
        for lang, entries in (("en", en), ("de", de)):
            for title, text in entries:
                if len(out[lang]) < NEWS_PER_LANG:
                    out[lang].append((version, title, text))
        if all(len(v) >= NEWS_PER_LANG for v in out.values()):
            break
    lines = [
        "# GENERATED by tools/gen_changelogs.py from docs/RELEASE_NOTES.md - do not edit.",
        "# NEWS panel of the main menu (src/ui/ui_vg_hub.c): newest first,",
        "# <lang> TAB <version> TAB <title> TAB <text>",
    ]
    for lang in ("en", "de"):
        for version, title, text in out[lang]:
            lines.append("\t".join((lang, version, title, text)))
    return "\n".join(lines) + "\n"


def build(notes_text):
    """Return {file name: content} for the whole changelogs directory."""
    files = {}
    for version, rest, body in parse_notes(notes_text):
        name = file_name(version)
        if name in files:
            raise SystemExit("error: duplicate release notes section for %s" % version)
        files[name] = convert_section(version, rest, body)
    files[BASE_FILE] = BASE_TEXT
    files[NEWS_FILE] = build_news(parse_notes(notes_text))
    validate(files)
    return files


def validate(files):
    """Refuse output the in-game loader would truncate or mis-render."""
    errors = []
    if len(files) > MAX_FILES:
        errors.append("%d files, loader keeps only %d" % (len(files), MAX_FILES))
    listing = sum(len(n) + 1 for n in files)
    if listing > MAX_LISTING:
        errors.append("file list needs %d bytes, loader buffer is %d" % (listing, MAX_LISTING))
    for name, content in files.items():
        if len(name) >= MAX_QPATH:
            errors.append("%s: name longer than MAX_QPATH" % name)
        # raises on a character the file may not carry: a bug here
        data = content.encode(encoding_of(name))
        if len(data) > MAX_TEXT:
            errors.append("%s: %d bytes > %d" % (name, len(data), MAX_TEXT))
        if name == NEWS_FILE:
            # not a list file: one long tab-separated line per entry; the
            # character limits are checked by news_from_section, the byte
            # limits of the loader's buffers here
            for no, line in enumerate(content.split("\n"), 1):
                cols = line.split("\t")
                if line.startswith("#") or len(cols) != 4:
                    continue
                if len(cols[2].encode("utf-8")) > NEWS_TITLE_MAX_BYTES:
                    errors.append("%s:%d: title longer than %d bytes" % (name, no, NEWS_TITLE_MAX_BYTES))
                if len(cols[3].encode("utf-8")) > NEWS_TEXT_MAX_BYTES:
                    errors.append("%s:%d: text longer than %d bytes" % (name, no, NEWS_TEXT_MAX_BYTES))
                if any(ord(c) > 127 and c not in NEWS_KEEP for c in line):
                    errors.append("%s:%d: non-ASCII character other than the German letters" % (name, no))
            continue
        lines = content.split("\n")
        if len(lines) > MAX_LINES:
            errors.append("%s: %d lines > %d" % (name, len(lines), MAX_LINES))
        for no, line in enumerate(lines, 1):
            if visible_len(line) > WIDTH:
                errors.append("%s:%d: %d visible chars > %d" % (name, no, visible_len(line), WIDTH))
    if errors:
        raise SystemExit("error: changelog output violates loader limits:\n  " + "\n  ".join(errors))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--check", action="store_true",
                    help="do not write; exit 1 if etmain/changelogs/ is out of date")
    ap.add_argument("--notes", type=Path, default=NOTES, help=argparse.SUPPRESS)
    ap.add_argument("--outdir", type=Path, default=OUTDIR, help=argparse.SUPPRESS)
    args = ap.parse_args(argv)

    wanted = build(args.notes.read_text(encoding="utf-8"))
    present = {p.name: p for p in args.outdir.iterdir()} if args.outdir.is_dir() else {}

    stale = sorted(n for n in present if n not in wanted)
    changed = sorted(n for n, c in wanted.items()
                     if n not in present or present[n].read_bytes() != c.encode(encoding_of(n)))

    if args.check:
        if stale or changed:
            for n in changed:
                print("out of date: %s" % n, file=sys.stderr)
            for n in stale:
                print("not generated from RELEASE_NOTES.md: %s" % n, file=sys.stderr)
            print("etmain/changelogs/ does not match docs/RELEASE_NOTES.md - "
                  "run tools/gen_changelogs.py and commit the result.", file=sys.stderr)
            return 1
        print("etmain/changelogs/ is up to date (%d files)" % len(wanted))
        return 0

    args.outdir.mkdir(parents=True, exist_ok=True)
    for n in stale:
        present[n].unlink()
    for n in changed:
        # newline="\n": identical bytes on every OS, so --check is stable.
        with open(args.outdir / n, "w", encoding=encoding_of(n), newline="\n") as f:
            f.write(wanted[n])
    print("wrote %d, removed %d, %d files total" % (len(changed), len(stale), len(wanted)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
