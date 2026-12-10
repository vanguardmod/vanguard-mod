#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# This file is part of VanguardMod.
"""gen_hub_textures.py - draw the textures of the "server hub" main menu.

The main menu (etmain/ui/main.menu, live data in src/ui/ui_vg_hub.c)
uses a handful of small textures: gradients, a stripe pattern for cards
without a levelshot, a glowing dot for the update badge. They are drawn
here from numbers only (clean room: no image from another mod or game is
read), so they can be regenerated, tweaked and reviewed as code.

Usage (python3, standard library only - no PIL needed):

    assets-source/hub/gen_hub_textures.py          # (re)write the .tga files
    assets-source/hub/gen_hub_textures.py --check  # exit 1 if they differ

Output: etmain/ui/assets/vanguardmod/hub_*.tga (uncompressed 32-bit TGA,
the format every ET renderer loads). The palette follows the approved
mockup ("design 3, Server hub"): background #0a0908, surface #0e0c0a,
red #981C1C, bright red #E5484D.

Why TGA files and no shader scripts: an image that is registered with
RegisterShaderNoMip / a menu "background" gets ET's implicit 2D shader,
which alpha-blends; no scripts/*.shader entry is needed (and none can
collide with a map's shader names).
"""

import argparse
import math
import struct
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent.parent
OUTDIR = REPO / "etmain" / "ui" / "assets" / "vanguardmod"

# Palette of the approved mockup (menu-mockups/src/base.css).
BG = (10, 9, 8)
RED = (152, 28, 28)
RED_TXT = (229, 72, 77)


def lerp(a, b, t):
    return a + (b - a) * t


def tga(width, height, pixel):
    """Encode an image as uncompressed 32-bit TGA.

    pixel(x, y) returns (r, g, b, a) floats 0..255 with y = 0 at the TOP.
    TGA stores rows bottom-up by default (descriptor bit 5 clear), so the
    rows are written in reverse; 8 alpha bits (descriptor 0x08).
    """
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0,
                         width, height, 32, 0x08)
    rows = []
    for y in range(height - 1, -1, -1):
        row = bytearray()
        for x in range(width):
            r, g, b, a = pixel(x, y)
            row += bytes((clamp(b), clamp(g), clamp(r), clamp(a)))
        rows.append(bytes(row))
    return header + b"".join(rows)


def clamp(v):
    return max(0, min(255, int(round(v))))


# ---------------------------------------------------------------------
# The textures. Each entry: file name -> (width, height, pixel function)
# ---------------------------------------------------------------------

def hover(x, y, w=256):
    """Rail button hover: a 3 px bright red edge on the left (mockup:
    border-left 3px #E5484D), then red fading from 90 % to 15 % alpha
    (linear-gradient(90deg, rgba(152,28,28,.9), rgba(152,28,28,.15)))."""
    if x < 6:   # 6 of 256 texels = about 3 px on a 133 px wide button at 1080p
        return RED_TXT + (255,)
    t = (x - 6) / (w - 7)
    return RED + (255 * lerp(0.9, 0.15, t),)


def fade(x, y, h=128):
    """Bottom shade of a card's levelshot so the "map:" line stays
    readable on bright shots: clear for the top 45 %, then to 90 % of
    the background colour (mockup: transparent 45 %, rgba(10,9,8,.9))."""
    t = y / (h - 1)
    a = 0.0 if t < 0.45 else (t - 0.45) / 0.55 * 0.9
    return BG + (255 * a,)


def stripes(x, y):
    """Fallback pattern of a card without a levelshot: 45 degree stripes
    #15120f / #1a1613 (mockup .ph). Period 32 texels along x+y, so the 64x64
    tile repeats seamlessly; ui_vg_hub.c tiles it by hand."""
    dark = ((x + y) % 32) < 16
    c = (21, 18, 15) if dark else (26, 22, 19)
    return c + (255,)


def shade(x, y, w=256):
    """Darkening layer over the classic ET menu backdrop (background_1
    stays open below main.menu because the other menus need it): opaque
    background on the left under the rail, 85 % at 30 %, 55 % on the
    right (mockup .shade)."""
    t = x / (w - 1)
    if t < 0.3:
        a = lerp(1.0, 0.85, t / 0.3)
    else:
        a = lerp(0.85, 0.55, (t - 0.3) / 0.7)
    return BG + (255 * a,)


def glow(x, y, w=256, h=128):
    """Full-screen backdrop of the hub: a warm, dark radial glow right of
    centre (mockup .bg: radial-gradient at 62 % 45 %, #1d1613 -> #0a0908).
    Opaque, drawn first."""
    dx = (x / (w - 1) - 0.62) / 0.6
    dy = (y / (h - 1) - 0.45) / 0.65
    d = min(1.0, math.sqrt(dx * dx + dy * dy))
    t = (1.0 - d) ** 1.6
    return (lerp(BG[0], 29, t), lerp(BG[1], 22, t), lerp(BG[2], 19, t), 255)


def redline(x, y, w=256):
    """Red line under the top bar, fading out at 60 % of the width
    (mockup .top .red)."""
    t = x / (w - 1)
    a = 0.0 if t >= 0.6 else 1.0 - t / 0.6
    return RED + (255 * a,)


def dot(x, y, size=32):
    """Glowing dot of the UPDATE AVAILABLE badge: a solid 10 px disc with
    a soft glow around it (mockup .upd .dot with box-shadow)."""
    c = (size - 1) / 2.0
    d = math.hypot(x - c, y - c)
    core = size * 0.16
    if d <= core:
        a = 1.0
    elif d <= core + 1:
        a = 1.0 - (d - core) * 0.5           # anti-aliased rim
    else:
        a = max(0.0, 0.5 * (1.0 - (d - core) / (c - core))) ** 2
    return RED_TXT + (255 * a,)


def avatar(x, y, s=64):
    """Avatar box of the player block: diagonal #2b2723 -> #14110f
    (mockup .av, linear-gradient(135deg))."""
    t = (x + y) / (2.0 * (s - 1))
    return (lerp(43, 20, t), lerp(39, 17, t), lerp(35, 15, t), 255)


def card(x, y, h=256):
    """Body of a quick-join card and of the side boxes: near-opaque
    surface colour, a touch lighter at the top so the cards do not look
    flat on the dark backdrop (mockup surface rgba(14,12,10,.92))."""
    t = y / (h - 1)
    return (lerp(20, 13, t), lerp(17, 11, t), lerp(15, 9, t), 255 * 0.94)


def _star_points(size, inner=0.45):
    """Corners of a five-pointed star filling a size x size square,
    first point up (mockup favourite star)."""
    c = (size - 1) / 2.0
    r_out = size * 0.48
    pts = []
    for i in range(10):
        r = r_out if i % 2 == 0 else r_out * inner
        a = -math.pi / 2 + i * math.pi / 5
        pts.append((c + r * math.cos(a), c + r * math.sin(a) + size * 0.03))
    return pts


def _inside(px, py, pts):
    """Even-odd point-in-polygon test."""
    inside = False
    j = len(pts) - 1
    for i in range(len(pts)):
        xi, yi = pts[i]
        xj, yj = pts[j]
        if (yi > py) != (yj > py) and px < (xj - xi) * (py - yi) / (yj - yi) + xi:
            inside = not inside
        j = i
    return inside


def _seg_dist(px, py, a, b):
    ax, ay = a
    bx, by = b
    dx, dy = bx - ax, by - ay
    t = max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy)))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))


def star(x, y, size=64, outline=False):
    """Favourite star of the server browser (menu redesign stage 2):
    white, tinted at draw time (gold = favourite, dim = not). Filled or a
    thin outline; 4x4 supersampling for smooth edges."""
    pts = _star_points(size)
    hits = 0
    for sy in range(4):
        for sx in range(4):
            px, py = x + (sx + 0.5) / 4, y + (sy + 0.5) / 4
            if outline:
                d = min(_seg_dist(px, py, pts[i], pts[(i + 1) % 10]) for i in range(10))
                hits += d <= size * 0.045
            else:
                hits += _inside(px, py, pts)
    return (255, 255, 255, 255 * hits / 16.0)


def vshade(x, y, h=128):
    """Dimming layer of the map loading screen (menu redesign stage 2)
    over the full-screen levelshot: 35 % background colour at the top,
    75 % at 55 % height, opaque at the bottom where the map name, the
    briefing and the progress bar sit (mockup loading.html:
    linear-gradient(0deg, #0a0908 0, .75 45 %, .35 100 %))."""
    t = y / (h - 1)
    if t < 0.55:
        a = lerp(0.35, 0.75, t / 0.55)
    else:
        a = lerp(0.75, 1.0, (t - 0.55) / 0.45)
    return BG + (255 * a,)


def disc(x, y, size=32):
    """Plain white disc with an anti-aliased rim: the step dots of the
    connect screen (menu redesign stage 2), tinted at draw time (green =
    done, red = running). hub_dot cannot be used: its red is baked in,
    and tinting only darkens a colour."""
    c = (size - 1) / 2.0
    d = math.hypot(x - c, y - c)
    r = size * 0.45
    a = max(0.0, min(1.0, r - d + 0.5))
    return (255, 255, 255, 255 * a)


# ---------------------------------------------------------------------
# Map preview placeholder (feat/map-preview-fallback)
# ---------------------------------------------------------------------

def _shield_dist(px, py, cx, cy, s):
    """Signed-ish distance helper for the placeholder's shield: returns
    (inside, distance to the outline) for a heater shield of height s
    centred on (cx, cy). The shape is a flat top, straight sides down to
    55 % of the height, then two arcs meeting in a point - the outline of
    our own header emblem's shield, drawn from numbers (no image read)."""
    w = s * 0.84
    top = cy - s * 0.5
    side_end = cy - s * 0.02
    tip = cy + s * 0.5
    pts = [(cx - w / 2, top), (cx + w / 2, top), (cx + w / 2, side_end)]
    # the lower edge: one quadratic Bezier per side (control point below
    # the side's end) as a 12-step polyline, enough at 512 px
    for i in range(1, 13):
        t = i / 12.0
        p0, p1, p2 = (cx + w / 2, side_end), (cx + w / 2, cy + s * 0.32), (cx, tip)
        pts.append(((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0],
                    (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1]))
    for i in range(1, 12):
        t = i / 12.0
        p0, p1, p2 = (cx, tip), (cx - w / 2, cy + s * 0.32), (cx - w / 2, side_end)
        pts.append(((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0],
                    (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1]))
    pts.append((cx - w / 2, side_end))
    inside = _inside(px, py, pts)
    d = min(_seg_dist(px, py, pts[i], pts[(i + 1) % len(pts)]) for i in range(len(pts)))
    return inside, d


def noshot(x, y, size=512):
    """Placeholder of every map picture whose map is not installed or has
    no levelshot of its own (ui_vg_hub.c UI_VgHub_MapShot): browser
    detail panel, quick-join cards, ESC NOW PLAYING card, vote / host /
    replay previews, connect and loading backdrops.

    Clean room, drawn from numbers only, NO text baked in (the label
    "NO PREVIEW" / "KEINE VORSCHAU" is painted over it by the ui so it
    can be translated). Layers, back to front:
      - the hub backdrop: warm radial glow #1d1613 -> #0a0908 (glow());
      - the 45 degree stripes of the old card fallback, very faint, so
        the hub's "no picture" language stays recognisable;
      - a tactical grid (64 px) and procedural "contour lines" - the
        idea of a map without showing any real one;
      - a dark band through the middle where the label goes, so the text
        stays readable on every crop;
      - a faint shield outline with a red chevron (the emblem's shape,
        no letters) as a watermark in the centre.
    Square like the stock levelshots, so every caller's square-crop code
    works unchanged; everything important sits in the middle 40 % (the
    widest crop, the browser panel at about 2:1, keeps 48 %). Opaque."""
    u = x / (size - 1.0)
    v = y / (size - 1.0)
    # base glow, centred (glow() is off-centre for the hub backdrop)
    d = min(1.0, math.hypot((u - 0.5) / 0.7, (v - 0.5) / 0.7))
    t = (1.0 - d) ** 1.4
    r, g, b = lerp(BG[0], 29, t), lerp(BG[1], 22, t), lerp(BG[2], 19, t)
    # stripes (period 32 px like hub_stripes, +3 levels only)
    if ((x + y) % 32) < 16:
        r, g, b = r + 2, g + 2, b + 2
    # contour lines: a smooth height field from a few waves, a line
    # wherever it crosses a multiple of 1/6; anti-aliased by the
    # field's numeric gradient so the lines are about 1.3 px wide
    def field(px, py):
        return (math.sin(px * 0.011 + 0.7) * math.cos(py * 0.009 - 0.4)
                + 0.6 * math.sin((px + py) * 0.006 + 1.9)
                + 0.35 * math.cos(px * 0.019 - py * 0.013))
    f = field(x, y)
    gx = field(x + 1, y) - f
    gy = field(x, y + 1) - f
    grad = math.hypot(gx, gy) or 1e-6
    k = f * 6.0
    dist = abs(k - round(k)) / 6.0 / grad
    a = max(0.0, 1.0 - dist / 1.3)
    r, g, b = lerp(r, 58, a * 0.35), lerp(g, 52, a * 0.35), lerp(b, 46, a * 0.35)
    # grid every 64 px (1 px lines, #2b2723 at 45 %)
    if x % 64 == 0 or y % 64 == 0:
        r, g, b = lerp(r, 43, 0.45), lerp(g, 39, 0.45), lerp(b, 35, 0.45)
    # dark band for the label: 0 at |v-.5| >= .2, 55 % in the middle
    band = max(0.0, 1.0 - abs(v - 0.5) / 0.2) ** 1.5 * 0.55
    r, g, b = lerp(r, BG[0], band), lerp(g, BG[1], band), lerp(b, BG[2], band)
    # vignette on the edges (35 %)
    e = max(abs(u - 0.5), abs(v - 0.5)) * 2.0
    vig = max(0.0, (e - 0.7) / 0.3) * 0.35
    r, g, b = lerp(r, BG[0], vig), lerp(g, BG[1], vig), lerp(b, BG[2], vig)
    # shield watermark (2x2 supersampled outline + chevron fill), ABOVE
    # the centre: the ui paints the label in the middle of the box, the
    # shield sits over it (v .29 - .47, inside the widest crop's band)
    c = size / 2.0
    cy = size * 0.38
    s = size * 0.18
    if abs(x - c) < s * 0.48 and abs(y - cy) < s * 0.56:
        edge = 0
        chev = 0
        for sy in range(2):
            for sx in range(2):
                px, py = x + (sx + 0.5) / 2, y + (sy + 0.5) / 2
                inside, dd = _shield_dist(px, py, c, cy, s)
                edge += dd <= size * 0.005
                # chevron: a "V" band inside the shield (two thick
                # strokes from the upper corners to the lower middle)
                if inside:
                    a1 = _seg_dist(px, py, (c - s * 0.24, cy - s * 0.22), (c, cy + s * 0.16))
                    a2 = _seg_dist(px, py, (c + s * 0.24, cy - s * 0.22), (c, cy + s * 0.16))
                    chev += min(a1, a2) <= s * 0.06
        ea = edge / 4.0 * 0.7
        ca = chev / 4.0 * 0.6
        r, g, b = lerp(r, 74, ea), lerp(g, 68, ea), lerp(b, 61, ea)
        r, g, b = lerp(r, RED[0], ca), lerp(g, RED[1], ca), lerp(b, RED[2], ca)
    return (r, g, b, 255)


TEXTURES = {
    "hub_hover.tga": (256, 16, lambda x, y: hover(x, y)),
    "hub_fade.tga": (4, 128, lambda x, y: fade(x, y)),
    "hub_stripes.tga": (64, 64, stripes),
    "hub_shade.tga": (256, 4, lambda x, y: shade(x, y)),
    "hub_glow.tga": (256, 128, lambda x, y: glow(x, y)),
    "hub_redline.tga": (256, 4, lambda x, y: redline(x, y)),
    "hub_dot.tga": (32, 32, lambda x, y: dot(x, y)),
    "hub_avatar.tga": (64, 64, lambda x, y: avatar(x, y)),
    "hub_card.tga": (4, 256, lambda x, y: card(x, y)),
    "hub_star.tga": (64, 64, lambda x, y: star(x, y)),
    "hub_star_o.tga": (64, 64, lambda x, y: star(x, y, outline=True)),
    "hub_disc.tga": (32, 32, lambda x, y: disc(x, y)),
    "hub_vshade.tga": (4, 128, lambda x, y: vshade(x, y)),
    # map preview placeholder: square like a stock levelshot (see noshot)
    "hub_noshot.tga": (512, 512, lambda x, y: noshot(x, y)),
}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--check", action="store_true", help="verify instead of writing")
    args = ap.parse_args(argv)
    stale = []
    for name, (w, h, fn) in TEXTURES.items():
        data = tga(w, h, fn)
        path = OUTDIR / name
        if args.check:
            if not path.is_file() or path.read_bytes() != data:
                stale.append(name)
            continue
        OUTDIR.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    if args.check:
        for n in stale:
            print("out of date: %s" % n, file=sys.stderr)
        return 1 if stale else 0
    print("wrote %d textures to %s" % (len(TEXTURES), OUTDIR.relative_to(REPO)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
