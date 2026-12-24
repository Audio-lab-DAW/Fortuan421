#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds native/dsp/al_stage_ears.h: the listener's ears for the Stage's headphone sound.

From the MIT KEMAR dummy-head measurements (Bill Gardner and Keith Martin, MIT Media Lab, 1994, Technical Report 280:
"This HRTF data is Copyright 1994 by the MIT Media Lab. It is provided without any usage restrictions. We request that
you cite the authors when using this data for research or commercial applications."), the "normal pinna" set as a SOFA
file (710 directions, 44.1 kHz, 512 samples).

  python3 -I tools/stage/make_ears.py MIT_KEMAR_normal_pinna.sofa native/dsp/al_stage_ears.h

What it does, and why:
  1. Takes the left ear (the right ear is its mirror picture: one ear, both sides).
  2. Divides every direction's spectrum by the average over the middle of the stage in front of the listener (within
     20 degrees of ahead, smoothed over a third of an octave): what is common to those directions (the ear canal's
     resonance, the measuring loudspeaker) is the headphone's job, not the room's. One equalisation for all
     directions, so every direction differs from the others as it does at a real head. Why this average: a song has
     most of its sound in the middle and some at the sides. Against the average over ALL directions (the usual
     choice) the middle would lose 4 dB between 4 and 8 kHz when Space is switched to headphones; against straight
     ahead alone, every sound a little to the side would gain 3 to 6 dB there. With this one the middle loses about
     2 dB there, the sides gain a little, and the song as a whole keeps its tone.
     (Not done on purpose: making the two ears' summed level flat for every direction. That is patented: US 8,885,834,
     US 9,635,484, US 9,918,179.)
  3. Makes each filter minimum-phase and short (64 samples at 48 kHz): the delay between the ears is put back at run
     time from the head's size, so filters of neighbouring directions can be mixed smoothly while a sound moves.
  4. Puts them on an even grid: every 5 degrees around, every 10 degrees from 40 below to straight above.
Needs numpy, scipy and h5py.
"""
import sys
import numpy as np
from scipy import signal
import h5py

TAPS = 64
RATE = 48000
AZ_STEP, EL_MIN, EL_STEP, EL_N = 5, -40, 10, 14


def smooth_fraction_octave(f, mag2, frac):
    """power spectrum smoothed over 1/frac octave"""
    out = np.empty_like(mag2)
    for i, fc in enumerate(f):
        if fc <= 0:
            out[i] = mag2[i]
            continue
        lo, hi = fc * 2 ** (-0.5 / frac), fc * 2 ** (0.5 / frac)
        m = (f >= lo) & (f <= hi)
        out[i] = mag2[m].mean() if m.any() else mag2[i]
    return out


def min_phase(mag, n_fft):
    """a minimum-phase impulse response with the magnitude `mag` (n_fft/2+1 points), by the real cepstrum"""
    full = np.concatenate([mag, mag[-2:0:-1]])
    cep = np.fft.ifft(np.log(np.maximum(full, 1e-6))).real
    w = np.zeros(n_fft)
    w[0] = 1
    w[1:n_fft // 2] = 2
    w[n_fft // 2] = 1
    return np.fft.ifft(np.exp(np.fft.fft(cep * w))).real


def main():
    src, dst = sys.argv[1], sys.argv[2]
    f5 = h5py.File(src, 'r')
    ir = np.array(f5['Data.IR'], dtype=np.float64)           # directions x ears x samples
    pos = np.array(f5['SourcePosition'], dtype=np.float64)   # azimuth (0 front, 90 left), elevation, distance
    sr = float(np.array(f5['Data.SamplingRate'])[0])
    left = ir[:, 0, :]
    n_dir, n = left.shape
    az, el = pos[:, 0] % 360, pos[:, 1]

    # the delay between the ears, to check the head size used at run time (Woodworth: a/c (angle + sin angle))
    def onset(h):
        up = signal.resample_poly(h, 8, 1)
        e = np.abs(up)
        return np.argmax(e > 0.15 * e.max()) / 8.0
    itd, lat = [], []
    for i in range(n_dir):
        if abs(el[i]) > 0.1:
            continue
        j = np.argmin(np.abs(((360 - az[i]) % 360) - az) + 1000 * (np.abs(el - el[i]) > 0.1))
        itd.append((onset(left[j]) - onset(left[i])) / sr)      # the left ear hears a sound on the left first
        lat.append(np.radians(az[i] if az[i] <= 180 else az[i] - 360))
    itd, lat = np.array(itd), np.array(lat)
    th = np.arcsin(np.sin(lat))
    model = (th + np.sin(th))
    radius = 343.0 * (itd * model).sum() / (model * model).sum()

    # spectra, a little smoothed (a twelfth of an octave: takes the measuring noise away, keeps the ear's notches)
    n_fft = 1024
    f = np.fft.rfftfreq(n_fft, 1 / sr)
    mag2 = np.abs(np.fft.rfft(left, n_fft, axis=1)) ** 2
    mag2 = np.array([smooth_fraction_octave(f, m, 12) for m in mag2])

    # the average over all directions (each ring of the measuring grid counts for its share of the sphere): for the report
    wgt = np.zeros(n_dir)
    for e in sorted(set(el.round(1))):
        ring = np.abs(el - e) < 0.1
        lo, hi = np.radians(max(-90, e - 5)), np.radians(min(90, e + 5))
        wgt[ring] = (np.sin(hi) - np.sin(lo)) / ring.sum()
    below = np.sin(np.radians(-45)) + 1          # nothing was measured below 40 degrees down: the lowest ring stands in for it
    wgt[np.abs(el + 40) < 0.1] += below / (np.abs(el + 40) < 0.1).sum()
    wgt /= wgt.sum()
    diffuse = smooth_fraction_octave(f, (mag2 * wgt[:, None]).sum(0), 3)
    # the reference every direction is divided by: the middle of the stage in front of the listener (all directions
    # within 20 degrees of ahead and 10 of ear height, both ears, smoothed over a third of an octave)
    ahead = ((az <= 20.5) | (az >= 339.5)) & (np.abs(el) <= 10.5)
    ref = smooth_fraction_octave(f, mag2[ahead].mean(0), 3)
    eq2 = mag2 / ref[None, :]
    # below 250 Hz the head does nothing (and the measurement is noise): level 1, blended in up to 500 Hz; the same above 20 kHz
    blend = np.clip((np.log2(np.maximum(f, 1) / 250.0)), 0, 1)
    eq2 = 1 + (eq2 - 1) * blend[None, :]
    top = np.clip((21000 - f) / 2000, 0, 1)
    eq2 = eq2[:, [np.argmin(np.abs(f - 19000))]] * (1 - top[None, :]) + eq2 * top[None, :]
    eq2 = np.clip(eq2, 10 ** -4.0, 10 ** 2.0)

    # minimum phase at 48 kHz, 64 samples
    f48 = np.fft.rfftfreq(n_fft, 1 / RATE)
    taps = np.zeros((n_dir, TAPS))
    fade = np.ones(TAPS)
    fade[-12:] = 0.5 * (1 + np.cos(np.pi * (np.arange(12) + 1) / 13))
    worst = 0
    for i in range(n_dir):
        mag = np.sqrt(np.interp(f48, f, eq2[i]))
        h = min_phase(mag, n_fft)[:TAPS] * fade
        h += (mag[0] - h.sum()) / TAPS * 0          # (the lows come out right without help: see the check below)
        taps[i] = h
        got = np.abs(np.fft.rfft(h, n_fft))
        band = (f48 > 100) & (f48 < 16000)
        err = 20 * np.log10(np.sqrt(smooth_fraction_octave(f48[band], (got[band] / mag[band]) ** 2, 3)))
        worst = max(worst, np.abs(err).max())

    # the even grid
    n_az = 360 // AZ_STEP
    grid = np.zeros((EL_N, n_az, TAPS))
    for k in range(EL_N):
        e = EL_MIN + k * EL_STEP
        ring = np.nonzero(np.abs(el - e) < 0.1)[0]
        ring = ring[np.argsort(az[ring])]
        a = az[ring]
        for j in range(n_az):
            want = j * AZ_STEP
            if len(ring) == 1:
                grid[k, j] = taps[ring[0]]
                continue
            hi = np.searchsorted(a, want, side='right') % len(a)
            lo = (hi - 1) % len(a)
            span = (a[hi] - a[lo]) % 360
            t = ((want - a[lo]) % 360) / span if span > 0 else 0
            grid[k, j] = taps[ring[lo]] * (1 - t) + taps[ring[hi]] * t
    peak = np.abs(grid).max()
    scale = peak / 32000.0
    q = np.round(grid / scale).astype(np.int16)

    # checks, printed and written into the header's comment
    lv = (q.astype(np.float64) * scale)
    energy = (lv ** 2).sum(-1)
    front = lv[4, 0]
    info = [
        'head radius fitted to the measured delay between the ears: %.1f mm (largest delay %.0f microseconds)' % (radius * 1000, np.abs(itd).max() * 1e6),
        'short filters against the full spectra, 100 Hz to 16 kHz in thirds of an octave: within %.2f dB' % worst,
        'level straight ahead %.2f dB, at the left ear from the left %.2f dB, from the right %.2f dB, from behind %.2f dB' % (10 * np.log10(energy[4, 0]), 10 * np.log10(energy[4, 18]), 10 * np.log10(energy[4, 54]), 10 * np.log10(energy[4, 36])),
        'all directions together against the middle of the stage, 1 to 4 kHz %+.1f dB, 4 to 8 kHz %+.1f dB, 8 to 14 kHz %+.1f dB' % tuple(10 * np.log10((diffuse / ref)[(f >= a) & (f < b)].mean()) for a, b in [(1000, 4000), (4000, 8000), (8000, 14000)]),
        'sum of the taps straight ahead (the lows) %.3f' % front.sum(),
    ]
    for s in info:
        print(s)

    with open(dst, 'w') as out:
        out.write('// SPDX-License-Identifier: GPL-3.0-or-later\n')
        out.write('// The listener\'s ears for the Stage\'s headphone sound. MADE BY tools/stage/make_ears.py: do not edit by hand.\n')
        out.write('//\n// From the MIT KEMAR dummy-head measurements by Bill Gardner and Keith Martin (MIT Media Lab, 1994, Technical\n')
        out.write('// Report 280, "HRTF Measurements of a KEMAR Dummy-Head Microphone"): Copyright 1994 by the MIT Media Lab, provided\n')
        out.write('// without any usage restrictions; the authors ask to be cited. The left ear with the normal pinna, both sides by\n')
        out.write('// mirroring; every direction against the average of the middle of the stage in front; minimum phase; %d samples at %d Hz; every %d degrees\n' % (TAPS, RATE, AZ_STEP))
        out.write('// around (0 = ahead, counting to the left) on %d rings from %d degrees to straight above.\n' % (EL_N, EL_MIN))
        for s in info:
            out.write('//   ' + s + '\n')
        out.write('#pragma once\n#include <cstdint>\n\nnamespace al { namespace stage { namespace eardata {\n\n')
        out.write('constexpr int kTaps = %d, kRate = %d, kAz = %d, kEl = %d, kAzStep = %d, kElMin = %d, kElStep = %d;\n' % (TAPS, RATE, n_az, EL_N, AZ_STEP, EL_MIN, EL_STEP))
        out.write('constexpr float kScale = %.9gf;        // a tap is its number times this\n' % scale)
        out.write('constexpr double kHeadRadius = %.5f;   // metres, fitted to the measured delay between the ears\n\n' % radius)
        out.write('// [ring][direction][tap]\ninline const int16_t kLeft[kEl][kAz][kTaps] = {\n')
        for k in range(EL_N):
            out.write('{\n')
            for j in range(n_az):
                out.write('{' + ','.join(str(int(v)) for v in q[k, j]) + '},\n')
            out.write('},\n')
        out.write('};\n\n}}}  // namespace al::stage::eardata\n')


if __name__ == '__main__':
    main()
