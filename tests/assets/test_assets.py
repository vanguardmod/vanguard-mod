#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
"""Check pictures and sounds of the mod pk3 against what ET 2.60b can read.

TGA: the 2.60b loader knows types 2, 3 and 10 with 8/24/32 bits, sizes that
are powers of two, and always reads the bottom row first. It ignores the
"top row first" flag (0x20) without a message: until v0.25.8 our logos and in
the v0.25.9 dev builds the mine icons stood on their head there.
JPG: baseline only, a progressive file stops the client.
WAV: PCM, mono, 8 or 16 bit; the 2.60b sound loader refuses anything else.
"""
import os
import struct
import sys


def tga(b):
    kind, desc = b[2], b[17]
    w, h, bits = struct.unpack('<HHB', b[12:17])
    if kind not in (2, 3, 10):
        return 'type %d' % kind
    if bits not in ((8,) if kind == 3 else (24, 32)):
        return '%d bits' % bits
    if desc & 0x30:
        return 'not stored bottom row first (descriptor 0x%02x)' % desc
    if not w or not h or w & (w - 1) or h & (h - 1):
        return 'size %dx%d is not a power of two' % (w, h)
    return None


def jpg(b):
    i = 2
    while i + 4 <= len(b):
        if b[i] != 0xff:
            return 'damaged'
        if 0xc0 <= b[i + 1] <= 0xcf and b[i + 1] not in (0xc4, 0xc8, 0xcc):
            return None if b[i + 1] in (0xc0, 0xc1) else 'progressive'
        i += 2 + struct.unpack('>H', b[i + 2:i + 4])[0]
    return 'no picture in it'


def wav(b):
    if b[:4] != b'RIFF' or b[8:12] != b'WAVE':
        return 'no WAV'
    i, fmt, data = 12, None, None
    while i + 8 <= len(b):
        n = struct.unpack('<I', b[i + 4:i + 8])[0]
        if b[i:i + 4] == b'fmt ':
            fmt = struct.unpack('<HHIIHH', b[i + 8:i + 24])
        elif b[i:i + 4] == b'data':
            data = n
        i += 8 + n + (n & 1)
    if fmt is None or not data:
        return 'no sound in it'
    if fmt[0] != 1 or fmt[1] != 1 or fmt[5] not in (8, 16):
        return 'needs PCM mono 8/16 bit, is format %d, %d channels, %d bit' % (fmt[0], fmt[1], fmt[5])
    return None


CHECK = {'.tga': tga, '.jpg': jpg, '.wav': wav}


def main(root):
    seen = bad = 0
    for folder, _, files in sorted(os.walk(root)):
        for name in sorted(files):
            check = CHECK.get(os.path.splitext(name)[1].lower())
            if not check:
                continue
            path = os.path.join(folder, name)
            with open(path, 'rb') as f:
                error = check(f.read())
            seen += 1
            if error:
                bad += 1
                print('FAIL %s: %s' % (os.path.relpath(path, root), error))
    print('assets: %d files, %d bad' % (seen, bad))
    return 1 if bad or seen < 100 else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1]))
