#!/usr/bin/env python3
# for: task AGC-1
# Proxima Centauri ('acen'): the numbers of tools/as-lab/reference.json that acen_check.cpp (R4b) does NOT compare:
# rms, length, centroid, share below 150 Hz, share on the note, left/right match, click. (acen_check already holds the peak.)
# Uses the same 20 presets, notes and lengths as R4b: tools/native-lab/as_ref_dump.cpp renders them with the engine, this reads them.
#
# Usage (repository's root):
#   1. build as_ref_dump like acen_check: copy its CMake lines (native/instruments/CMakeLists.txt, target acen_check) with
#      tools/native-lab/as_ref_dump.cpp as the source and the name as_ref_dump  [NB adds the target; AGC cannot touch native/]
#   2. build/instruments/as_ref_dump OUTDIR            (writes OUTDIR/index.json and one .f32 per preset)
#   3. python3 tools/native-lab/as_ref_more.py OUTDIR  (needs numpy and scipy, like the lab)
# Tolerances are the file's own 'how_to_compare'. Engine has 6.0206 dB of headroom the lab lacks: added back to peak and rms.
# Exit 1 when a metric is off on more than 5 of the 20 presets (the R4b peak rule: at least 15 of 20 near).
import json, os, sys
import numpy as np
from scipy import signal

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
HEADROOM = 6.0206
NOTE_AT = 0.01  # as_ref_dump.cpp starts every note at 0.01 s: cut that lead-in so length and click count from the note (API 7 Dec)
d = sys.argv[1] if len(sys.argv) > 1 else 'out-asref'
idx = json.load(open(os.path.join(d, 'index.json')))
ref = json.load(open(os.path.join(ROOT, 'tools', 'as-lab', 'reference.json')))['presets']
pj = json.load(open(os.path.join(ROOT, 'docs', 'alpha-centauri-presets.json')))
sets = {p['name']: dict(pj['defaults'], **p['set']) for p in pj['presets']}


def numbers(L, R, f0, sr):
    y = 0.5 * (L + R); pk = max(np.abs(L).max(), np.abs(R).max()); e = np.maximum(np.abs(L), np.abs(R))
    last = np.nonzero(e > pk * 1e-3)[0][-1]
    n = 1 << int(np.ceil(np.log2(len(y)))); X = np.abs(np.fft.rfft(y, n)) ** 2; f = np.fft.rfftfreq(n, 1 / sr)
    o = dict(rms_db=10 * np.log10(np.mean(y[:last + 1] ** 2)) + HEADROOM, length_ms=(last + 1) / sr * 1000,
             centroid_hz=(f * X).sum() / X.sum(), below_150_hz=X[f < 150].sum() / X.sum(),
             on_the_note=X[(f > f0 * 0.8) & (f < f0 * 1.25)].sum() / X.sum(),
             left_right_match=float(np.corrcoef(L, R)[0, 1]) if np.abs(L - R).max() > 1e-9 else 1.0)
    return o


def click_db(L, sr):
    h = signal.sosfilt(signal.butter(4, 3000, 'high', fs=sr, output='sos'), L)[:int(0.004 * sr)]
    return 20 * np.log10(np.abs(h).max() / np.abs(L).max() + 1e-12)


bad = {}; tot = {}; lines = []
for it in idx:
    name = it['name']; sr = it['sr']; N = it['frames']
    a = np.fromfile(os.path.join(d, it['file']), dtype=np.float32).astype(np.float64)
    L, R = a[:N], a[N:2 * N]
    k0 = int(round(NOTE_AT * sr)); L, R = L[k0:], R[k0:]
    t = ref[name]['test']; rn = ref[name]['numbers']; s = sets[name]
    f0 = 440.0 * 2 ** ((t['key'] - 69) / 12.0) * it['f0mul']
    g = numbers(L, R, f0, sr)
    checks = {}
    checks['rms_db'] = abs(g['rms_db'] - rn['rms_db']) <= 2.0
    ring = s.get('mode') != 'Pulse' or s.get('space', 0) > 0
    checks['length_ms'] = abs(g['length_ms'] - rn['length_ms']) <= (0.15 * rn['length_ms'] if ring else 0.5)
    ct = 0.35 if (s.get('stab', 100) < 100 or s.get('fus', 0) > 50) else 0.20
    checks['centroid_hz'] = abs(g['centroid_hz'] - rn['centroid_hz']) <= ct * rn['centroid_hz']
    checks['below_150_hz'] = abs(g['below_150_hz'] - rn['below_150_hz']) <= 0.08
    checks['on_the_note'] = abs(g['on_the_note'] - rn['on_the_note']) <= 0.10
    checks['left_right_match'] = (g['left_right_match'] >= 0.999) if rn['left_right_match'] >= 1.0 else abs(g['left_right_match'] - rn['left_right_match']) <= 0.1
    if 'click_db' in rn:
        g['click_db'] = click_db(L, sr); checks['click_db'] = abs(g['click_db'] - rn['click_db']) <= 4.0
    for k, v in checks.items():
        tot[k] = tot.get(k, 0) + 1
        if not v:
            bad[k] = bad.get(k, 0) + 1
            lines.append('  off %-18s %-14s engine %.3f, lab %.3f' % (k, name, g[k], rn[k]))
for k in tot:
    print('%-4s %-18s %d of %d presets within the lab tolerance' % ('ok' if bad.get(k, 0) <= 5 else 'FAIL', k, tot[k] - bad.get(k, 0), tot[k]))
print('\n'.join(lines))
fails = sum(1 for k in tot if bad.get(k, 0) > 5)
print('as_ref_more: ' + ('PASS' if not fails else 'FAIL %d' % fails))
sys.exit(1 if fails else 0)
