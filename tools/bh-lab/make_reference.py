# task BH1 run 5: reference numbers for the engine's checks (BH2): six fixed settings on one fixed test signal.
#   python3 tools/bh-lab/make_reference.py   -> tools/bh-lab/reference.json
# The signal is a formula (test_signal below, numpy only, any sample rate), so the engine's check can make the same one.
# Numbers per setting, on the mono mix m = (left + right) / 2 of the device's output, Live, 44.1 kHz, 120 BPM:
#   rms_db[i]      level of window i (50 ms, no overlap, window i starts at i x 50 ms), in dB re full scale, floor -120
#   centroid_hz[i] spectral centroid of the same window (Hann window, sum(f |X|) / sum(|X|)), null under -70 dB
#   tail_s         seconds from the first hit (0.1 s) until the 10 ms RMS stays more than 40 dB under that hit's peak level,
#                  looked for up to 20 ms before the second hit (measure.tail_len); null with Trigger Grid (the grid
#                  cuts the ringing hit into stabs, there is no single tail)
# How close the engine should be (it steps its control law at 6 kHz and has its own smoothers): see 'tolerance'.
import json, os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import bhall as A, measure as M

SR = 44100; BPM = 120.0; DUR = 3.0; HITS = (0.1, 1.6)


def test_signal(sr=SR, dur=DUR):
    """Two hits (0.1 s and 1.6 s) of 12 slightly stretched partials on 110 Hz, each partial k with level 1 / k and a
    decay time of 1.2 s / k^0.3, a 2 ms linear fade-in, plus a 2 kHz click that dies in 3 ms. Peak about 0.5."""
    n = int(dur * sr); t = np.arange(n) / sr; x = np.zeros(n)
    for t0 in HITS:
        u = t - t0; on = u >= 0; u = np.where(on, u, 0.0)
        s = np.zeros(n)
        for k in range(1, 13):
            s += np.sin(2 * np.pi * 110.0 * k ** 1.02 * u) / k * np.exp(-u / (1.2 / k ** 0.3))
        s = s * np.minimum(1.0, u / 0.002) + 0.8 * np.sin(2 * np.pi * 2000.0 * u) * np.exp(-u / 0.003)
        x += np.where(on, s, 0.0)
    return 0.25 * x


SETTINGS = [  # name, the ids that differ from the defaults (Turbulence is 0 everywhere: it is random)
    ('defaults', dict(turb=0)),
    ('gate', dict(turb=0, mass=100, hor=80, plunge=20, shift=0, dim=0, dilate=0, smear=0)),
    ('deep_redshift', dict(turb=0, mass=100, hor=600, shift=24, bend=1.0, dim=100, dilate=60)),
    ('tidal', dict(turb=0, mass=100, hor=300, tilt=100, tstr=3, smear=60)),
    ('grid_ring_orbit', dict(turb=0, trig='Grid', gnote='1/8', gsync='Note', mass=100, hor=120, ring=6, orbits=3, pgap=40, pfade=13.6,
                             cap=60, osync='Note', onote='1/8', odec=3, insp=50)),
    ('space_after', dict(turb=0, mass=100, hor=150, sp=50, place='After', curve=40, exp=50)),
]


def numbers(y, sr=SR):
    m = 0.5 * (y[0] + y[1]); w = int(0.05 * sr); nw = len(m) // w; f = np.fft.rfftfreq(w, 1 / sr); rms = []; cen = []
    for i in range(nw):
        seg = m[i * w:(i + 1) * w]; r = 20 * np.log10(max(np.sqrt(np.mean(seg ** 2)), 1e-6))
        s = np.abs(np.fft.rfft(seg * np.hanning(w)))
        rms.append(round(float(r), 1)); cen.append(round(float(np.sum(f * s) / np.sum(s))) if r > -70 else None)
    return dict(rms_db=rms, centroid_hz=cen, tail_s=round(float(M.tail_len(m, HITS[0], HITS[1] - 0.02)), 3))


def main():
    x = test_signal()
    out = dict(made_by='task BH1 run 5, tools/bh-lab/make_reference.py', sample_rate=SR, bpm=BPM, seconds=DUR, window_ms=50, engine='Live',
               signal='test_signal() in make_reference.py: two hits at 0.1 and 1.6 s, 12 partials on 110 Hz, mono, played on both channels',
               tolerance=dict(rms_db='within 2 dB in every window where the reference is above -50 dB; under -50 dB the engine must be under -44 dB',
                              centroid_hz='within 12 % in every window where the reference level is above -40 dB',
                              tail_s='within 15 % or 15 ms, whichever is more',
                              space_after='the reverb has its own drift phases: 3 dB and 20 % for that setting'),
               source=numbers(np.vstack([x, x])), settings=[])
    for name, P in SETTINGS:
        y = A.device(x, P, bpm=BPM)
        assert np.all(np.isfinite(y))
        out['settings'].append(dict(name=name, p=P, **numbers(y)))
        if P.get('trig') == 'Grid':
            out['settings'][-1]['tail_s'] = None
        print(name, 'tail', out['settings'][-1]['tail_s'], 'peak %.1f dB' % M.db(np.max(np.abs(y))), flush=True)
    s = json.dumps(out, indent=1)
    import re
    s = re.sub(r'\[\s+([^\[\]{}]*?)\s+\]', lambda g: '[' + re.sub(r'\s+', ' ', g.group(1)) + ']', s)   # number lists on one line
    open(os.path.join(HERE, 'reference.json'), 'w').write(s + '\n')
    print('source tail %.3f s' % out['source']['tail_s'])


if __name__ == '__main__':
    main()
