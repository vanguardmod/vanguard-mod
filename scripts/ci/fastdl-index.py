#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
"""fastdl-index.py — build the index.html of the FastDL web space root.

Usage:
    scripts/ci/fastdl-index.py --out index.html --pk3-root DIR
        [--logo emblem.png] [--generated "2026-12-08 18:00 UTC"] TAG...

    DIR/<TAG>/*.pk3 are the mod pk3s of each release kept on the web space
    (the workflow unpacks every kept release's client ZIP there). TAGs come
    newest first, in the order .github/workflows/fastdl.yml keeps them; the
    first one is labelled "newest". A TAG without a folder or without a mod
    pk3 is skipped with a warning instead of failing the upload: the page
    is a convenience, the pk3s are what game servers need.

WHY a generated page at all: dl.vanguardmod.com showed Plesk's "Domain
Default page", which loads JavaScript from a third-party host and tells a
player or admin who opens the URL nothing. This page says what the host
is, lists the files with size and SHA-256 (so an admin can check a pk3 he
copied by hand) and shows the server settings.

WHY these rules for the page:
  * self-contained (inline CSS, the emblem as a data: URI, no JS, no web
    fonts, no external requests): nothing to track players, nothing that
    breaks when another host is down, and index.html stays the ONLY
    non-pk3 file the workflow writes (scripts/ci/fastdl.sh, safety rules);
  * English and German on the same page (owner rule: user-facing text
    bilingual), switched with plain anchors, no JS;
  * deterministic except for ONE line that carries the marker
    "data-fastdl-generated": fastdl.sh compares the new page with the live
    one without that line and uploads only when something real changed,
    so a re-run stays a no-op ("nothing to change").

Python standard library only (no new dependency on the runner).
"""

import argparse
import base64
import hashlib
import html
import os
import re
import sys

# Same naming rule as MOD_RE in scripts/ci/fastdl.sh: only our own release
# pk3s are listed (a stray file in the ZIP never becomes a link).
MOD_RE = re.compile(r'^(vanguard_|zzz_vanguard_modules_)(v[0-9A-Za-z.+-]+)[.]pk3$')
TAG_RE = re.compile(r'^v[0-9A-Za-z.+-]+$')

BASE_URL = 'https://dl.vanguardmod.com'

# Brand tokens of the website (vanguardmod/website resources/css/app.css):
# background #0a0908, surface #0e0c0a, border #221f1c, text #e8e3dc,
# muted #8a847b, logo red #981C1C (fills only, 2.4:1 on the background) and
# its AA-safe text shade #E5484D for links and accents. Kept in sync by
# hand; the site's contrast test checks the same pairs.
CSS = """
:root{color-scheme:dark}
*{box-sizing:border-box}
body{margin:0;background:#0a0908;color:#e8e3dc;font:15px/1.6 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
a{color:#E5484D}a:hover{color:#F28B82}
.wrap{max-width:60rem;margin:0 auto;padding:1.5rem 1rem 3rem}
header{display:flex;align-items:center;gap:1rem;border-bottom:3px solid #981C1C;padding-bottom:1rem;flex-wrap:wrap}
header img{width:64px;height:64px}
h1{font-size:1.6rem;margin:0;line-height:1.2}
h1 small{display:block;font-size:.85rem;font-weight:400;color:#8a847b}
.lang{margin-left:auto;display:flex;gap:.5rem}
.lang a{border:1px solid #4a443d;padding:.2rem .7rem;text-decoration:none;color:#e8e3dc;font-size:.85rem}
.lang a:hover{border-color:#E5484D}
section{border:1px solid #221f1c;background:#0e0c0a;padding:1rem 1.25rem;margin-top:1.5rem}
h2{font-size:1.25rem;margin:.2rem 0 .6rem;color:#e8e3dc}
h3{font-size:1rem;margin:1.2rem 0 .4rem;color:#E5484D;text-transform:uppercase;letter-spacing:.05em}
table{width:100%;border-collapse:collapse;font-size:.9rem}
th,td{text-align:left;padding:.45rem .5rem;border-bottom:1px solid #221f1c;vertical-align:top}
th{color:#8a847b;font-weight:600}
td.size{white-space:nowrap}
td.sha code{word-break:break-all;font-size:.8rem;color:#8a847b}
code,pre{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
pre{background:#0a0908;border:1px solid #2b2723;padding:.75rem;overflow-x:auto;font-size:.85rem;scrollbar-color:#4a443d #0a0908}
.tag{display:inline-block;background:#981C1C;color:#e8e3dc;font-size:.7rem;padding:0 .4rem;margin-left:.3rem;vertical-align:middle}
.muted,footer{color:#8a847b}
footer{margin-top:2rem;font-size:.85rem;border-top:1px solid #221f1c;padding-top:1rem}
@media (max-width:640px){
 thead{display:none}
 table,tbody,tr,td{display:block;width:100%}
 tr{border-bottom:1px solid #2b2723;padding:.4rem 0}
 td{border:0;padding:.1rem 0}
 td[data-l]::before{content:attr(data-l) ": ";color:#8a847b}
 .lang{margin-left:0}
}
"""


def human_size(n):
    """Size as players read it (MB with one decimal, KB below 1 MB)."""
    if n >= 1024 * 1024:
        return f'{n / (1024 * 1024):.1f} MB'
    return f'{max(1, round(n / 1024))} KB'


def collect(root, tags):
    """[(tag, [(name, size, sha256)])] for every tag that has mod pk3s."""
    out = []
    for tag in tags:
        if not TAG_RE.match(tag):
            sys.exit(f'fastdl-index: invalid tag: {tag}')
        d = os.path.join(root, tag)
        files = []
        if os.path.isdir(d):
            for name in sorted(os.listdir(d)):
                p = os.path.join(d, name)
                if not (MOD_RE.match(name) and os.path.isfile(p)):
                    continue
                h = hashlib.sha256()
                with open(p, 'rb') as f:
                    for chunk in iter(lambda: f.read(1 << 20), b''):
                        h.update(chunk)
                files.append((name, os.path.getsize(p), h.hexdigest()))
        if not files:
            # ::warning:: so it shows in the Actions summary; the page is
            # still built for the other releases.
            print(f'::warning::fastdl-index: no mod pk3 for {tag}; not listed on the page')
            continue
        # Main pk3 first, modules pk3 (backfill) after it.
        files.sort(key=lambda f: (f[0].startswith('zzz_'), f[0]))
        out.append((tag, files))
    return out


def files_table(releases, lang):
    """The pk3 table; column labels in the section's language."""
    e = html.escape
    L = {
        'en': ('Version', 'File', 'Size', 'SHA-256', 'newest'),
        'de': ('Version', 'Datei', 'Größe', 'SHA-256', 'neueste'),
    }[lang]
    rows = []
    for i, (tag, files) in enumerate(releases):
        for name, size, sha in files:
            badge = f'<span class="tag">{L[4]}</span>' if i == 0 else ''
            rows.append(
                f'<tr><td data-l="{L[0]}">{e(tag)}{badge}</td>'
                f'<td data-l="{L[1]}"><a href="vanguard/{e(name)}">{e(name)}</a></td>'
                f'<td class="size" data-l="{L[2]}" title="{size} bytes">{e(human_size(size))}</td>'
                f'<td class="sha" data-l="{L[3]}"><code>{sha}</code></td></tr>')
    if not rows:
        none = {'en': 'No release files listed yet.', 'de': 'Noch keine Release-Dateien gelistet.'}[lang]
        return f'<p class="muted">{none}</p>'
    return (f'<table><thead><tr><th>{L[0]}</th><th>{L[1]}</th><th>{L[2]}</th>'
            f'<th>{L[3]}</th></tr></thead><tbody>\n' + '\n'.join(rows) + '\n</tbody></table>')


# Server settings, identical in both languages. Verified against the
# ETLegacy source in this repo (src/server/sv_init.c registers all four;
# sv_client.c) and the manual (chapter "Installation", section "FastDL"):
# sv_allowDownload 1 is required, sv_wwwDlDisconnected 1 is recommended
# (players were dropped with 0 during the 20+ MB download, v0.16.0).
# sv_wwwFallbackURL is deliberately NOT set: a client whose HTTP download
# failed would get that URL opened in a browser and its game would quit
# (cl_parse.c, DL_FLAG_URL) instead of falling back to the UDP download.
CVARS = f'''set sv_allowDownload     "1"
set sv_wwwDownload       "1"
set sv_wwwBaseURL        "{BASE_URL}"
set sv_wwwDlDisconnected "1"'''

MANUAL_URL = 'https://github.com/vanguardmod/vanguard-manual/releases/latest'
EGG_URL = 'https://github.com/vanguardmod/vanguard-egg#fastdl-fast-downloads'


def section_en(table):
    return f'''<section id="en" lang="en">
<h2>What is this?</h2>
<p>This is the <strong>FastDL</strong> host of <a href="https://vanguardmod.com">VanguardMod</a>, a
Wolfenstein: Enemy Territory mod for ETLegacy. When you join a VanguardMod server and your game
misses the mod's pk3 (or a custom map), it downloads the file from here over HTTPS, much faster
than from the game server itself. <strong>Players have nothing to do</strong>: it happens
automatically while connecting.</p>
<h3>Mod files</h3>
<p>The pk3s of the newest releases stay here, so a server that has not restarted into
the latest version yet still gets its own version to its players.</p>
{table}
<h3>For server admins</h3>
<p>Point your server at this host (in <code>server.cfg</code>, or set <code>FASTDL_URL</code> in the
<a href="{EGG_URL}">VanguardMod Pterodactyl egg</a>, which writes these settings itself):</p>
<pre>{html.escape(CVARS)}</pre>
<ul>
<li>No trailing <code>/</code> in <code>sv_wwwBaseURL</code>.</li>
<li>Leave <code>sv_wwwFallbackURL</code> empty: it would open a web page and quit the player's game
instead of falling back to the normal download.</li>
<li>Details: the manual (<a href="{MANUAL_URL}">PDF/HTML</a>), chapter "Installation", section
"FastDL".</li>
</ul>
<h3>Custom maps</h3>
<p>Maps live in <code>etmain/</code>; <a href="etmain/maps.txt"><code>etmain/maps.txt</code></a> lists
them with their SHA-256. The Pterodactyl egg reads that list at every start and copies missing or
changed maps to the game server. A map is only offered if the game server has the identical file;
for maps of your own, use your own web space (manual, section "FastDL").</p>
</section>'''


def section_de(table):
    return f'''<section id="de" lang="de">
<h2>Was ist das?</h2>
<p>Das ist der <strong>FastDL</strong>-Host von <a href="https://vanguardmod.com">VanguardMod</a>,
einem Mod für Wolfenstein: Enemy Territory auf Basis von ETLegacy. Wenn du einem VanguardMod-Server beitrittst
und deinem Spiel die pk3 des Mods (oder eine eigene Map) fehlt, lädt es die Datei per HTTPS von
hier, viel schneller als vom Gameserver selbst. <strong>Spieler müssen nichts tun</strong>: Das
passiert automatisch beim Verbinden.</p>
<h3>Mod-Dateien</h3>
<p>Die pk3s der neuesten Releases bleiben hier liegen, damit ein Server, der noch nicht
auf die neueste Version neu gestartet wurde, seinen Spielern weiterhin seine eigene Version
liefert.</p>
{table}
<h3>Für Server-Admins</h3>
<p>Richte deinen Server auf diesen Host aus (in der <code>server.cfg</code>, oder setze
<code>FASTDL_URL</code> im <a href="{EGG_URL}">VanguardMod-Pterodactyl-Egg</a>, das diese
Einstellungen selbst schreibt):</p>
<pre>{html.escape(CVARS)}</pre>
<ul>
<li>Kein <code>/</code> am Ende von <code>sv_wwwBaseURL</code>.</li>
<li><code>sv_wwwFallbackURL</code> leer lassen: Sonst öffnet sich beim Spieler eine Webseite und
sein Spiel beendet sich, statt auf den normalen Download zurückzufallen.</li>
<li>Details: das Handbuch (<a href="{MANUAL_URL}">PDF/HTML</a>), Kapitel „Installation“,
Abschnitt „FastDL“.</li>
</ul>
<h3>Eigene Maps</h3>
<p>Maps liegen in <code>etmain/</code>; <a href="etmain/maps.txt"><code>etmain/maps.txt</code></a>
listet sie mit ihrer SHA-256. Das Pterodactyl-Egg liest die Liste bei jedem Start und kopiert
fehlende oder geänderte Maps auf den Gameserver. Eine Map wird nur angeboten, wenn der Gameserver
die identische Datei hat; für eigene Maps nimm deinen eigenen Webspace (Handbuch, Abschnitt
„FastDL“).</p>
</section>'''


def build(releases, logo, generated):
    logo_tag = ''
    icon = ''
    if logo:
        with open(logo, 'rb') as f:
            data = base64.b64encode(f.read()).decode('ascii')
        uri = f'data:image/png;base64,{data}'
        # alt="" : decorative, the heading next to it carries the name.
        logo_tag = f'<img src="{uri}" alt="" width="64" height="64">'
        icon = f'<link rel="icon" type="image/png" href="{uri}">\n'
    # Every page from the same input is byte-identical apart from this ONE
    # line (marker data-fastdl-generated, see the module docstring).
    gen = (f'<p data-fastdl-generated>Generated / Erstellt: {html.escape(generated)} · '
           'updated automatically by the release workflow / '
           'wird vom Release-Workflow automatisch aktualisiert</p>')
    return f'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>VanguardMod FastDL</title>
<meta name="description" content="FastDL download host for VanguardMod game servers / FastDL-Download-Host für VanguardMod-Gameserver">
<meta name="referrer" content="no-referrer">
{icon}<style>{CSS}</style>
</head>
<body>
<div class="wrap">
<header>
{logo_tag}
<h1>VanguardMod FastDL<small>dl.vanguardmod.com</small></h1>
<nav class="lang" aria-label="Language / Sprache"><a href="#en" hreflang="en">English</a><a href="#de" hreflang="de">Deutsch</a></nav>
</header>
{section_en(files_table(releases, 'en'))}
{section_de(files_table(releases, 'de'))}
<footer>
<p><a href="https://vanguardmod.com">vanguardmod.com</a> · <a href="https://vanguardmod.com/discord">Discord</a> · <a href="https://github.com/vanguardmod">GitHub</a></p>
{gen}
</footer>
</div>
</body>
</html>
'''


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n', 1)[0])
    ap.add_argument('--out', required=True)
    ap.add_argument('--pk3-root', required=True)
    ap.add_argument('--logo')
    ap.add_argument('--generated', default='')
    ap.add_argument('tags', nargs='+')
    a = ap.parse_args()
    releases = collect(a.pk3_root, a.tags)
    page = build(releases, a.logo, a.generated or 'unknown')
    # Temp file + rename: a half-written page is never handed to fastdl.sh.
    tmp = a.out + '.tmp'
    with open(tmp, 'w', encoding='utf-8', newline='\n') as f:
        f.write(page)
    os.replace(tmp, a.out)
    print(f'fastdl-index: {a.out}: {len(releases)} release(s), '
          f'{sum(len(f) for _, f in releases)} pk3(s), {len(page)} bytes')


if __name__ == '__main__':
    main()
