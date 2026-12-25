#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
"""Draws the six small icons of the kinds of mines and smoke grenades
(weapon list on the screen, src/cgame/cg_vg_weaponlist.c).

Everything is a sum of circles, boxes and lines written down below, so the
pictures are ours. In the list an icon is about 12 to 20 pixels high, which
is why the shapes are plain and each kind has a sign of its own: arrow =
bounces, green cloud = gas, wire = trip mine. White with a dark edge, to be
seen on sand and snow. Run it without arguments; it rewrites
etmain/icons/vg_kind_*.tga and always gives the same bytes.
"""
import math
import os
import struct

N = 64          # size in pixels
SS = 3          # samples per pixel and axis
EDGE = 3.0      # width of the dark edge
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'etmain', 'icons')

WHITE = (255, 255, 255)
GREEN = (120, 225, 70)


def box(x0, y0, x1, y1, r=0.0):
    cx, cy, hx, hy = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2 - r, (y1 - y0) / 2 - r

    def d(x, y):
        a, b = abs(x - cx) - hx, abs(y - cy) - hy
        return math.hypot(max(a, 0), max(b, 0)) + min(max(a, b), 0) - r
    return d


def disc(cx, cy, r):
    return lambda x, y: math.hypot(x - cx, y - cy) - r


def line(x0, y0, x1, y1, w):
    dx, dy = x1 - x0, y1 - y0

    def d(x, y):
        t = max(0.0, min(1.0, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)))
        return math.hypot(x - x0 - t * dx, y - y0 - t * dy) - w / 2
    return d


def cloud(cx, cy, s):
    return [disc(cx - 13 * s, cy + 3 * s, 8 * s), disc(cx, cy - 4 * s, 12 * s),
            disc(cx + 13 * s, cy + 2 * s, 9 * s), box(cx - 14 * s, cy, cx + 14 * s, cy + 11 * s, 4 * s)]


def mine(top):
    """A mine from the side; top = y of its upper edge."""
    return [box(9, top, 55, 60, 5), box(24, top - 6, 40, top + 4, 2)]


def can(x):
    """A smoke grenade: can, neck and lever."""
    return [box(x - 11, 26, x + 11, 60, 4), box(x - 5, 17, x + 5, 28, 1), line(x + 4, 18, x + 15, 32, 5)]


ICONS = {
    # three prongs on top, as the mine in the game has them
    'landmine': [(WHITE, mine(36) + [line(32, 32, 32, 12, 5), line(30, 30, 18, 15, 5), line(34, 30, 46, 15, 5)])],
    'bounce': [(WHITE, [box(9, 48, 55, 60, 5), line(32, 42, 32, 14, 8), line(32, 8, 18, 23, 8), line(32, 8, 46, 23, 8)])],
    'gasmine': [(WHITE, [box(9, 48, 55, 60, 5)]), (GREEN, cloud(32, 24, 1.35))],
    'trip': [(WHITE, [box(4, 14, 20, 50, 4), box(54, 14, 60, 50, 1), line(20, 32, 28, 32, 5), line(33, 32, 41, 32, 5),
                      line(46, 32, 54, 32, 5)])],
    'smoke': [(WHITE, can(20) + cloud(44, 14, 0.85))],
    'gas': [(WHITE, can(20)), (GREEN, cloud(44, 14, 0.85) + [disc(43, 38, 4.5), disc(53, 47, 4.5), disc(42, 54, 4.5)])],
}


def pixel(parts, px, py):
    r = g = b = a = 0.0
    for sy in range(SS):
        for sx in range(SS):
            x, y = px + (sx + 0.5) / SS, py + (sy + 0.5) / SS
            near, col = 1e9, None
            for c, shapes in parts:
                d = min(s(x, y) for s in shapes)
                if d < near:
                    near, col = d, c
            if near <= 0:
                r, g, b, a = r + col[0], g + col[1], b + col[2], a + 1
            elif near < EDGE:
                a += 0.8 * (1 - near / EDGE) ** 0.5
    n = SS * SS
    if not a:
        return 0, 0, 0, 0
    return tuple(int(round(v / a)) for v in (r, g, b)) + (int(round(255 * a / n)),)


def main():
    for name, parts in ICONS.items():
        # Bottom row first (descriptor 0x08): the ET 2.60b client ignores the
        # "top row first" flag of a TGA and shows such an icon upside down.
        data = bytearray(struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, N, N, 32, 0x08))
        for y in range(N - 1, -1, -1):
            for x in range(N):
                r, g, b, a = pixel(parts, x, y)
                data += bytes((b, g, r, a))
        with open(os.path.join(OUT, 'vg_kind_%s.tga' % name), 'wb') as f:
            f.write(data)
        print(name)


if __name__ == '__main__':
    main()
