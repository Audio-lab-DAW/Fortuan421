#!/usr/bin/env python3
"""The sung clips of the Fractals test song (vox/fractals_vox_01.flac to 10): a computed voice, nothing recorded.

  python3 tools/test-songs/make_vox.py        (needs numpy and ffmpeg)

A buzzing source with vibrato and breath goes through the resonances of a vowel. Each clip sings a few notes of A minor;
the notes were written for this file. Lengths and loudness stay fixed, so the song's clips fit and the tests see waves
of the usual size. The seed is fixed: the same samples every time.
"""
import os
import subprocess

import numpy as np

SR = 22050
HERE = os.path.dirname(os.path.abspath(__file__))
BEAT = 60 / 145
VOWELS = {  # frequency, width (Hz) and level of the first four resonances
    'a': ((800, 80, 1.0), (1150, 90, .5), (2900, 120, .16), (3900, 130, .06)),
    'e': ((400, 60, 1.0), (1700, 80, .28), (2600, 100, .2), (3500, 120, .08)),
    'i': ((300, 50, 1.0), (2150, 90, .22), (2900, 100, .2), (3700, 120, .08)),
    'o': ((450, 70, 1.0), (800, 80, .4), (2800, 100, .1), (3600, 130, .05)),
    'u': ((325, 50, 1.0), (700, 60, .25), (2550, 170, .06), (3500, 180, .03)),
}
# samples, mean level (dB), then (start beat, beats, MIDI note, vowels it glides through)
CLIPS = [
    (583945, -15.6, [(b, 3.4, n, v) for b, n, v in (
        (0, 57, 'uo'), (4, 60, 'oa'), (8, 64, 'ae'), (12, 62, 'ei'), (16, 60, 'ia'), (20, 57, 'ao'), (24, 55, 'ou'), (28, 57, 'ua'),
        (32, 69, 'ae'), (36, 67, 'eo'), (40, 64, 'oa'), (44, 62, 'ai'), (48, 60, 'ie'), (52, 64, 'ea'), (56, 62, 'ao'), (60, 57, 'ou'))]),
    (72993, -27.8, [(0, 1.5, 64, 'ae'), (2, 1.5, 67, 'eo'), (4, 3.2, 62, 'oa')]),
    (36497, -25.3, [(0, .8, 69, 'a'), (1, 2.4, 64, 'ai')]),
    (36497, -26.9, [(0, 1.8, 57, 'ou'), (2, 1.6, 60, 'ua')]),
    (109490, -31.0, [(0, 2.5, 72, 'io'), (4, 2.5, 69, 'oa'), (8, 3.2, 64, 'au')]),
    (36497, -24.2, [(0, 3.4, 62, 'aie')]),
    (36497, -21.1, [(0, .7, 57, 'e'), (1, .7, 57, 'a'), (2, 1.6, 64, 'o')]),
    (72993, -23.9, [(0, 2.6, 67, 'oa'), (3, .8, 65, 'e'), (4, 3.2, 64, 'ea')]),
    (109490, -22.1, [(0, 3.4, 60, 'ua'), (4, 3.4, 64, 'ae'), (8, 3.4, 69, 'ei')]),
    (109490, -25.8, [(0, 1.6, 69, 'ao'), (2, 1.6, 67, 'oe'), (4, 3.4, 62, 'ea'), (8, 3.4, 57, 'au')]),
]


def sing(beats, note, vowels, rng):
    n = int(beats * BEAT * SR)
    t = np.arange(n) / SR
    vib = .25 * np.clip((t - .15) / .3, 0, 1) * np.sin(2 * np.pi * 5.4 * t)
    f = 440 * 2 ** ((note - 69 + vib - 1.2 * np.exp(-t / .035)) / 12)
    ph = 2 * np.pi * np.cumsum(f) / SR
    pos = np.linspace(0, len(vowels) - 1, n) if len(vowels) > 1 else np.zeros(n)
    shape = lambda fr: sum(  # the vowel's gain at the frequency fr, gliding from vowel to vowel
        np.clip(1 - np.abs(pos - i), 0, 1) * sum(g / np.sqrt(1 + ((fr - c) / w) ** 2) for c, w, g in VOWELS[v])
        for i, v in enumerate(vowels))
    y = np.zeros(n)
    for h in range(1, int(9000 / f.min()) + 1):
        fr = f * h
        y += np.where(fr < 9500, shape(fr) / h ** .8, 0) * np.sin(ph * h + h * h * .7)
    breath = rng.standard_normal(n)
    y += .02 * np.append(0, np.diff(breath)) * (1 + 3 * np.exp(-t / .03))
    return y * np.clip(t / .03, 0, 1) * np.clip((t[-1] - t) / .09, 0, 1)


def main():
    rng = np.random.default_rng(421)
    os.makedirs(os.path.join(HERE, 'vox'), exist_ok=True)
    for i, (n, db, notes) in enumerate(CLIPS, 1):
        y = np.zeros(n)
        for start, beats, note, vowels in notes:
            s = sing(beats, note, vowels, rng)
            a = int(start * BEAT * SR)
            s = s[:n - a]
            y[a:a + len(s)] += s
        y *= 10 ** (db / 20) / np.sqrt(np.mean(y * y))
        y = .97 * np.tanh(y / .97)
        out = os.path.join(HERE, 'vox', 'fractals_vox_%02d.flac' % i)
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(SR), '-ac', '1', '-i', '-', '-map_metadata', '-1',
                        '-fflags', '+bitexact', '-flags:a', '+bitexact', '-compression_level', '12', out],
                       input=np.round(y * 32767).astype('<i2').tobytes(), check=True)


if __name__ == '__main__':
    main()
