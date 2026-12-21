#!/usr/bin/env python3
"""task PNO (21 Dec 2026): measures a piano note in a WAV file, to compare the Piano ('pno') with recordings of real pianos.
For each file: the partials' frequencies (and the stiffness B they imply), the decay of the fundamental and of the whole note in
two stages (prompt 0.1-0.6 s, aftersound 1.5-5 s, dB per second), the spectral centroid of the attack and after 1 s, how much of
the energy is above 2 kHz in the attack, and the level.
  python3 tools/native-lab/pno_analyse.py KEY FILE.wav [KEY FILE.wav ...]      (KEY: MIDI note number; needs numpy, soundfile)"""
import sys
import numpy as np
import soundfile as sf


def analyse(key, path):
    x, sr = sf.read(path, always_2d=True)
    x = x.mean(axis=1)
    on = int(np.argmax(np.abs(x) > np.abs(x).max() * .05))
    x = x[max(0, on - int(.002 * sr)):]
    f0 = 440 * 2 ** ((key - 69) / 12)
    # partials: a long window from 0.05 s
    a, b = int(.05 * sr), int(min(len(x), .05 * sr + max(1.0, 40 / f0) * sr))
    seg = x[a:b] * np.hanning(b - a)
    nfft = 1 << int(np.ceil(np.log2(len(seg) * 8)))
    S = np.abs(np.fft.rfft(seg, nfft)); fr = np.fft.rfftfreq(nfft, 1 / sr)
    parts = []
    guess = f0
    for k in range(1, 17):
        c = k * guess if k == 1 else parts[0] * k * np.sqrt(1 + Best * k * k) if len(parts) > 1 else k * parts[0]
        if c > sr * .45 or c > 9000:
            break
        lo, hi = np.searchsorted(fr, c * .97), np.searchsorted(fr, c * 1.03)
        if hi <= lo:
            break
        i = lo + int(np.argmax(S[lo:hi]))
        parts.append(fr[i])
        if k == 1:
            Best = 0.0
        else:
            ks = np.arange(1, len(parts) + 1)
            r = (np.array(parts) / (ks * parts[0])) ** 2 - 1
            Best = max(0.0, float(np.polyfit(ks[1:] ** 2, r[1:], 1)[0])) if len(parts) > 2 else max(0.0, float(r[-1] / (k * k - 1)))
    # envelopes
    hop = int(.01 * sr)
    n = len(x) // hop
    rms = np.array([np.sqrt(np.mean(x[i * hop:(i + 1) * hop] ** 2) + 1e-20) for i in range(n)])
    db = 20 * np.log10(rms + 1e-12)
    t = np.arange(n) * .01

    def slope(t0, t1, d, tt=None):
        tt = t if tt is None else tt
        m = (tt >= t0) & (tt <= t1)
        if m.sum() < 5:
            return float('nan')
        return float(np.polyfit(tt[m], d[m], 1)[0])
    # the fundamental's band over time (STFT bin power)
    win = int(.08 * sr); fb = []
    for i in range(0, len(x) - win, hop * 5):
        w = x[i:i + win] * np.hanning(win)
        F = np.abs(np.fft.rfft(w, 1 << 15)); ff = np.fft.rfftfreq(1 << 15, 1 / sr)
        lo, hi = np.searchsorted(ff, parts[0] * .97 if parts else f0 * .97), np.searchsorted(ff, parts[0] * 1.03 if parts else f0 * 1.03)
        fb.append(20 * np.log10(F[lo:hi].max() + 1e-12))
    fb = np.array(fb); tf = np.arange(len(fb)) * .05

    def cent(t0, t1):
        s = x[int(t0 * sr):int(t1 * sr)]
        if len(s) < 64:
            return float('nan'), float('nan')
        F = np.abs(np.fft.rfft(s * np.hanning(len(s)))) ** 2; ff = np.fft.rfftfreq(len(s), 1 / sr)
        return float((F * ff).sum() / F.sum()), float(10 * np.log10(F[ff > 2000].sum() / F.sum() + 1e-12))
    ca, ha = cent(0, .08)
    cl, hl = cent(1.0, 1.3)
    B = Best if len(parts) > 2 else float('nan')
    return dict(key=key, file=path.split('/')[-1], f0=parts[0] if parts else 0, cents=1200 * np.log2(parts[0] / f0) if parts else 0, B=B, n=len(parts),
                pk=20 * np.log10(np.abs(x).max() + 1e-12), prompt=slope(.1, .6, db), after=slope(1.5, 5, db),
                fprompt=slope(.1, .6, fb, tf), fafter=slope(1.5, 5, fb, tf),
                cA=ca, hA=ha, c1=cl, h1=hl)


def main():
    a = sys.argv[1:]
    print('%-14s %4s %8s %6s %9s %6s %7s %7s %7s %7s %7s %6s %7s %6s' % ('file', 'key', 'f0', 'cents', 'B', 'peak', 'prompt', 'after', 'fprmt', 'faftr', 'cA', 'hA', 'c1s', 'h1s'))
    for i in range(0, len(a) - 1, 2):
        r = analyse(int(a[i]), a[i + 1])
        print('%-14s %4d %8.2f %6.1f %9.2e %6.1f %7.1f %7.1f %7.1f %7.1f %7.0f %6.1f %7.0f %6.1f' % (r['file'][:14], r['key'], r['f0'], r['cents'], r['B'], r['pk'], r['prompt'], r['after'], r['fprompt'], r['fafter'], r['cA'], r['hA'], r['c1'], r['h1']))


if __name__ == '__main__':
    main()
