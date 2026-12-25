#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
"""(The kill announcements have a file of their own: announcer.py.)
Makes the sounds of !crybaby, !chicken, the danger zones and the shotgun
from nothing but arithmetic.

No recording and no foreign sample is involved, so the files are ours.
A voice is a row of harmonics of one gliding base tone, each as loud as
two or three "formants" (resonances of a mouth) let it be, plus breath
noise. Run it without arguments; it rewrites the WAV files (mono,
16 bit, 22050 Hz) and always gives the same bytes.
"""
import math
import os
import random
import struct
import wave

RATE = 22050
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                   '..', '..', 'etmain', 'sound', 'vanguard', 'fun')


def curve(points, x):
    """Straight lines between (position 0..1, value) points."""
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        if x <= x1:
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0)
    return points[-1][1]


def voice(buf, start, dur, pitch, loud, formants, rng, noise=0.05, vib=(0, 0), rough=0.0):
    """Add one cry to buf. formants(x) -> [(Hz, width, gain), ...]"""
    phase = 0.0
    n = int(dur * RATE)
    at = int(start * RATE)
    for i in range(n):
        x = i / n
        t = i / RATE
        f0 = curve(pitch, x) * (1 + vib[1] * math.sin(2 * math.pi * vib[0] * t))
        phase += f0 / RATE
        s = 0.0
        fs = formants(x)
        k = 1
        while k * f0 < 8000:
            f = k * f0
            g = sum(a / (1 + ((f - c) / w) ** 2) for c, w, a in fs)
            s += g / k ** 0.35 * math.sin(2 * math.pi * k * phase)
            k += 1
        # a rough voice: every second swing of the vocal cords is weaker
        s *= 1 - rough * (0.5 + 0.5 * math.sin(math.pi * phase))
        s += noise * (rng.random() * 2 - 1)
        # 8 ms in and out, no clicks
        edge = min(1.0, i / (0.008 * RATE), (n - i) / (0.008 * RATE))
        if at + i < len(buf):
            buf[at + i] += s * curve(loud, x) * edge


def save(name, buf, level=0.85):
    """level = loudest point of the file, 1.0 = as loud as a file can be"""
    top = max(abs(v) for v in buf)
    os.makedirs(OUT, exist_ok=True)
    with wave.open(os.path.join(OUT, name), 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b''.join(struct.pack('<h', int(v / top * level * 32767)) for v in buf))


def crybaby():
    rng = random.Random(1)
    buf = [0.0] * int(2.3 * RATE)

    def mouth(x):
        # "w-aaa-h": the mouth opens, stays open, closes a little
        o = curve([(0, 0), (0.12, 1), (0.8, 1), (1, 0.4)], x)
        return [(500 + 650 * o, 220, 1.0), (1300 + 500 * o, 300, 0.7), (3600, 600, 0.5)]

    for start, dur, top in ((0.0, 0.85, 520), (1.05, 1.15, 560)):
        voice(buf, start, dur, [(0, top * 0.72), (0.18, top), (0.6, top * 0.95), (1, top * 0.62)],
              [(0, 0.2), (0.1, 1), (0.7, 0.9), (1, 0)], mouth, rng, 0.06, (6.5, 0.025), 0.25)
    # the gasp between the two
    for i in range(int(0.14 * RATE)):
        buf[int(0.89 * RATE) + i] += 0.35 * (rng.random() * 2 - 1) * math.sin(math.pi * i / (0.14 * RATE))
    save('crybaby.wav', buf)


def chicken():
    rng = random.Random(2)
    buf = [0.0] * int(2.1 * RATE)

    def beak(x):
        return [(900, 250, 1.0), (1900, 350, 0.8), (3300, 600, 0.35)]

    # bok, bok, bok ...
    for start in (0.0, 0.27, 0.50, 0.80, 1.02):
        d = 0.085 + rng.random() * 0.02
        voice(buf, start, d, [(0, 330), (0.35, 470), (1, 300)],
              [(0, 0.5), (0.2, 0.75), (1, 0)], beak, rng, 0.10, (0, 0), 0.5)
    # ... b'GAWK
    voice(buf, 1.27, 0.07, [(0, 380), (1, 430)], [(0, 0.7), (1, 0.4)], beak, rng, 0.1, (0, 0), 0.5)
    voice(buf, 1.36, 0.62, [(0, 520), (0.15, 880), (0.45, 820), (1, 430)],
          [(0, 0.6), (0.15, 1), (0.6, 0.8), (1, 0)],
          lambda x: [(1150, 300, 1.0), (2300, 400, 0.9), (3700, 600, 0.4)], rng, 0.10, (22, 0.03), 0.45)
    save('chicken.wav', buf)


def dangerzone():
    # Two short falling tones, twice: heard through gunfire, but nothing
    # like a hit sound or a grenade warning.
    buf = [0.0] * int(0.62 * RATE)
    for start in (0.0, 0.30):
        for at, hz in ((0.0, 988.0), (0.12, 740.0)):
            n = int(0.11 * RATE)
            for i in range(n):
                t = i / RATE
                edge = min(1.0, i / (0.004 * RATE), (n - i) / (0.03 * RATE))
                buf[int((start + at) * RATE) + i] += edge * (
                    math.sin(2 * math.pi * hz * t) + 0.35 * math.sin(6 * math.pi * hz * t))
    # A steady tone is much louder to the ear than a shot with the same peak.
    # At 0.85 it was 5-8 dB over the other sounds played straight to the
    # player (hit sounds, medic call); 0.42 puts it among them.
    save('dangerzone.wav', buf, 0.42)


def shotgun_fire():
    # A hard crack, a deep push of air under it, and the room answering.
    rng = random.Random(97)
    n = int(1.1 * RATE)
    buf = []
    low = lower = 0.0
    for i in range(n):
        t = i / RATE
        r = rng.random() * 2 - 1
        low += 0.30 * (r - low)          # noise without its hiss
        lower += 0.05 * (r - lower)      # only the rumble
        v = 1.0 * r * math.exp(-t / 0.012)
        v += 1.6 * low * math.exp(-t / 0.07)
        v += 3.0 * lower * math.exp(-t / 0.22)
        v += 1.1 * math.sin(2 * math.pi * (55 + 70 * math.exp(-t / 0.03)) * t) * math.exp(-t / 0.09)
        # the pump, back and forward
        for at, hz in ((0.46, 1500), (0.60, 1150)):
            if t > at:
                d = t - at
                v += 0.16 * (r * 0.8 + math.sin(2 * math.pi * hz * d)) * math.exp(-d / 0.014)
        # 0.4 ms in: starting at full level is a click of its own.
        # Level like the stock rifles, which use the whole range.
        buf.append(math.tanh(1.5 * v) * min(1.0, i / (0.0004 * RATE), (n - i) / (0.05 * RATE)))
    save('shotgun_fire.wav', buf, 0.97)


def shotgun_shell():
    # A shell pushed into the tube: a scrape and two small clicks.
    rng = random.Random(12)
    n = int(0.26 * RATE)
    buf = []
    low = 0.0
    for i in range(n):
        t = i / RATE
        r = rng.random() * 2 - 1
        low += 0.45 * (r - low)
        v = 0.35 * (r - low) * curve([(0, 0), (0.2, 1), (0.55, 0.6), (0.7, 0), (1, 0)], i / n)
        for at, hz, g in ((0.02, 2300, 0.5), (0.165, 1400, 1.0)):
            if t > at:
                d = t - at
                v += g * (0.7 * r + math.sin(2 * math.pi * hz * d)) * math.exp(-d / 0.007)
        # tanh flattens the two clicks, so the scrape between them is heard
        # about as well as the stock reload sounds.
        buf.append(math.tanh(2.2 * v) * min(1.0, (n - i) / (0.02 * RATE)))
    save('shotgun_shell.wav', buf, 0.7)


if __name__ == '__main__':
    crybaby()
    chicken()
    dangerzone()
    shotgun_fire()
    shotgun_shell()
