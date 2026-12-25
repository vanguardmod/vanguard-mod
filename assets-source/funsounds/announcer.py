#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
"""Makes the sounds of the kill announcements (vg_fun_sprees_sounds) from
nothing but arithmetic: drum, brass and bell, no recording, no sample.

They are stand-ins until spoken lines replace them: same file names, WAV,
mono, 16 bit (8 works, too), at most about 1.3 s, or the next one starts on
top of it (ANN_GAP_MS in cg_vg_announcer.c). Every higher stage is longer,
higher and fuller, so one hears how far it went without reading.
Run it without arguments; it always gives the same bytes.
"""
import math
import os
import random

import make
from make import RATE, curve

make.OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                        '..', '..', 'etmain', 'sound', 'vanguard', 'announcer')

C, D, EB, E, F, G, AB, A, BB, B = (261.63, 293.66, 311.13, 329.63, 349.23,
                                   392.0, 415.3, 440.0, 466.16, 493.88)


def drum(buf, at, gain=1.0, deep=52, rng=random.Random(5)):
    low = 0.0
    phase = 0.0
    for i in range(min(int(0.5 * RATE), len(buf) - int(at * RATE))):
        t = i / RATE
        low += 0.2 * (rng.random() * 2 - 1 - low)
        phase += (deep + 90 * math.exp(-t / 0.025)) / RATE
        buf[int(at * RATE) + i] += gain * (math.sin(2 * math.pi * phase) * math.exp(-t / 0.13)
                                           + 1.2 * low * math.exp(-t / 0.05)) * min(1.0, i / 20)


def brass(buf, at, dur, hz, gain=0.3, bend=1.0):
    """A row of harmonics; the high ones come in later and leave earlier."""
    phase = 0.0
    n = min(int(dur * RATE), len(buf) - int(at * RATE))
    for i in range(n):
        x = i / n
        t = i / RATE
        f = hz * curve([(0, 0.97), (0.06, 1), (0.6, 1), (1, bend)], x) * (1 + 0.004 * math.sin(35 * t))
        phase += f / RATE
        bright = curve([(0, 1.5), (0.12, 7), (0.6, 5), (1, 1.5)], x)
        s = sum(math.exp(-(k - 1) / bright) / k ** 0.4 * math.sin(2 * math.pi * k * phase)
                for k in range(1, 13) if k * f < 9000)
        buf[int(at * RATE) + i] += gain * s * min(1.0, i / (0.012 * RATE), (n - i) / (0.09 * RATE))


def bell(buf, at, hz, gain=0.5, long=0.35):
    for i in range(len(buf) - int(at * RATE)):
        t = i / RATE
        buf[int(at * RATE) + i] += gain * min(1.0, i / 15) * sum(
            g * math.sin(2 * math.pi * hz * m * t) * math.exp(-t / (long * d))
            for m, g, d in ((1, 1, 1), (2.0, 0.5, 0.7), (2.76, 0.35, 0.45), (5.4, 0.2, 0.2)))


def out(name, buf):
    # a little room, then the same loudness for all of them (not the same peak)
    for delay, g in ((0.037, 0.22), (0.061, 0.16), (0.089, 0.11)):
        d = int(delay * RATE)
        for i in range(len(buf) - 1, d - 1, -1):
            buf[i] += g * buf[i - d]
    fade = int(0.06 * RATE)
    for i in range(fade):
        buf[-1 - i] *= i / fade
    top = max(abs(v) for v in buf)
    buf = [math.tanh(1.4 * v / top) for v in buf]
    win = int(0.3 * RATE)
    loud = max(math.sqrt(sum(v * v for v in buf[i:i + win]) / win)
               for i in range(0, max(1, len(buf) - win), win // 4))
    make.save(name + '.wav', buf, min(0.9, max(abs(v) for v in buf) * 0.22 / loud))


def new(seconds):
    return [0.0] * int(seconds * RATE)


def multikills():
    # n quick strokes for n kills, then a chord that grows
    chords = ((G, 2 * D), (G, B, 2 * D), (A, 2 * C, 2 * E), (B, 2 * D, 2 * F, 2 * A), (C, G, 2 * C, 2 * E, 2 * G))
    for n, (name, chord) in enumerate(zip(('doublekill', 'triplekill', 'multikill', 'megakill', 'monsterkill'), chords), 2):
        step = 0.13 if n < 4 else 0.10
        end = step * (n - 1)
        buf = new(end + 0.55 + 0.05 * n)
        for k in range(n):
            drum(buf, k * step, 0.7 + 0.1 * k)
        for hz in chord:
            brass(buf, end, 0.42 + 0.05 * n, hz, 0.75 / len(chord) + 0.1)
        if n == 6:
            brass(buf, end, 0.7, C / 2, 0.4)
        out(name, buf)


def sprees():
    # a call that climbs one more step on every stage
    ladder = (C, EB, F, G, BB, 2 * C, 2 * EB)
    for n, name in enumerate(('killingspree', 'rampage', 'dominating', 'unstoppable', 'godlike', 'legendary'), 1):
        step = 0.15 if n < 4 else 0.12
        notes = ladder[max(0, n - 4):n + 1]
        end = step * (len(notes) - 1)
        buf = new(end + 0.6)
        drum(buf, 0, 1.0)
        for k, hz in enumerate(notes):
            last = k == len(notes) - 1
            brass(buf, k * step, 0.55 if last else step + 0.03, hz, 0.45)
            if last:
                drum(buf, end, 1.0)
                if n > 2:
                    brass(buf, end, 0.55, hz / 2, 0.3)
                if n > 4:
                    brass(buf, end, 0.55, hz * 1.5, 0.25)
                    bell(buf, end, hz * 2, 0.3)
        out(name, buf)


def others():
    buf = new(1.15)                      # first blood: two dark strokes, a cold chord
    drum(buf, 0, 1.2, 44)
    drum(buf, 0.22, 1.2, 44)
    for hz in (C / 2, EB, G, 2 * D):
        brass(buf, 0.22, 0.8, hz, 0.28, 0.97)
    out('firstblood', buf)

    buf = new(0.8)                       # first headshot: a ricochet, then a bell
    drum(buf, 0, 0.8, 70)
    bell(buf, 0.04, 1568.0, 0.8, 0.28)
    bell(buf, 0.16, 2093.0, 0.5, 0.22)
    out('firstheadshot', buf)

    buf = new(0.95)                      # revenge: down, and back up again
    for at, hz, d in ((0, G, 0.14), (0.14, EB, 0.14), (0.30, 2 * C, 0.5)):
        brass(buf, at, d, hz, 0.5)
    drum(buf, 0.30, 1.1)
    out('revenge', buf)

    buf = new(0.9)                       # stopped by an enemy: a hit and a fall
    drum(buf, 0, 1.3, 48)
    brass(buf, 0.02, 0.75, G, 0.4, 0.5)
    brass(buf, 0.02, 0.75, EB, 0.4, 0.5)
    out('spreestopped', buf)

    buf = new(1.0)                       # over by his own fault: it just sinks
    for at, hz in ((0, F), (0.2, EB), (0.4, C)):
        brass(buf, at, 0.2 if at < 0.4 else 0.5, hz, 0.4, 0.94)
    out('spreeover', buf)

    buf = new(0.95)                      # revives: friendly bells, upwards
    for k, hz in enumerate((2 * C, 2 * E, 2 * G, 4 * C)):
        bell(buf, k * 0.1, hz, 0.5, 0.3)
    out('revivespree', buf)

    buf = new(1.3)                       # bad luck: the sad trombone
    for at, d, hz, bend in ((0, 0.24, BB / 2, 1), (0.26, 0.24, A / 2, 1), (0.52, 0.72, AB / 2, 0.88)):
        brass(buf, at, d, hz, 0.5, bend)
    out('badluck', buf)


if __name__ == '__main__':
    multikills()
    sprees()
    others()
