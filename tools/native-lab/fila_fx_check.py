#!/usr/bin/env python3
"""Filament as an effect (native/engine/core/dev_fila.h): a drum loop rings the string or tube, rendered by albus and compared with
samples of the old web engine's 'al-fila-fx' (ref/fila_fx.json: every 97th frame of the left and right channel, made on 22 Dec 2026
from the last web version, commit 8264f85b, for the same input). One case rests 3 s after the input stops and wakes up again.
Standard library only.
  python3 tools/native-lab/fila_fx_check.py build/albus [outdir]
"""
import array, json, math, os, struct, subprocess, sys

ALBUS = sys.argv[1] if len(sys.argv) > 1 else 'build/albus'
OUT = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else 'out/fila-fx')
REF = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'ref', 'fila_fx.json')
SR, STEP = 48000, 97
D = {'body': 'String', 'bodyr': 'None', 'bpres': 50, 'bright': 60, 'bspd': 50, 'exc': 'Audio', 'fine': 0, 'glide': 0, 'hard': 50, 'knote': 'C3',
     'ksrc': 'Fixed', 'len': 'Real', 'loss': 4, 'mix': 100, 'mode': 'Effect', 'noise': -90, 'nonlin': 0, 'pick': 20, 'pwid': 50, 'stiff': 0,
     'strike': 23, 'symp': -90, 'syset': 'Fifths', 'tune': 0, 'voices': 4}
CASES = {'default': D, 'kick through string': {**D, 'bright': 45, 'knote': 'C2', 'loss': 2.5, 'mix': 60},
         'stiff string': {**D, 'body': 'Stiff string', 'stiff': 45, 'bodyr': 'Violin', 'symp': -15, 'nonlin': 60, 'knote': 'A1', 'tune': 3},
         'reed tube': {**D, 'body': 'Tube (reed)', 'knote': 'C2', 'noise': -35, 'mix': 80},
         'rests and wakes': {**D, 'bodyr': 'Guitar', 'symp': -20, 'loss': 30}}

def drum(gap):
    n = SR * (8 if gap else 2); x = array.array('f', bytes(8 * n)); seed = 7
    for b in range(8):
        t = (b if not gap or b < 4 else b + 20) * SR // 4
        for k in range(min(SR // 8, n - t)):
            seed = (seed * 1103515245 + 12345) & 0x7fffffff
            s = 0.8 * math.sin(2 * math.pi * 60 * k / SR) * math.exp(-k / 4300) if b % 2 == 0 else 0.4 * (seed / 0x3fffffff - 1) * math.exp(-k / 2400)
            x[2 * (t + k)] = s; x[2 * (t + k) + 1] = 0.6 * s
    return x

def render(name, p):
    x = drum(name == 'rests and wakes'); b = x.tobytes(); f = os.path.join(OUT, name.replace(' ', '_'))
    with open(f + '.in.wav', 'wb') as w:
        w.write(b'RIFF' + struct.pack('<I', 36 + len(b)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(b)) + b)
    n = len(x) // 2
    s = {'sr': SR, 'quantum': 128, 'bpm': 120, 'frames': n, 'master': 1, 'masterFx': [], 'inputs': {'@master': [{'from': 'a'}]},
         'nodes': [{'id': 'a', 'kind': 'audio', 'vol': 1, 'pan': 0, 'fx': [{'id': 'f', 'type': 'fila', 'p': p}] if p else [],
                    'aclips': [{'file': f + '.in.wav', 'at': 0, 'off': 0, 'dur': n / SR, 'gain': 1}]}]}
    json.dump(s, open(f + '.json', 'w'))
    subprocess.run([ALBUS, f + '.json', f + '.wav'], check=True, capture_output=True)
    d = open(f + '.wav', 'rb').read(); a = array.array('f'); a.frombytes(d[d.index(b'data') + 8:][:8 * n]); return a

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True); ref = json.load(open(REF)); bad = 0
    for name, p in CASES.items():
        a = render(name, p); r = ref[name]; got = [a[2 * i + c] for i in range(0, len(a) // 2, STEP) for c in (0, 1)]
        pk = max(abs(v) for v in r); er = max(abs(u - v) for u, v in zip(got, r)); db = 20 * math.log10(max(er, 1e-12) / pk)
        ok = len(got) == len(r) and all(map(math.isfinite, a)) and db < -100; bad += not ok
        print('ok  ' if ok else 'FAIL', name, 'peak %.3f, difference from the old web engine %.0f dB' % (pk, db))
    a, b = render('dry', None), render('mix 0', {**D, 'mix': 0}); er = max(abs(u - v) for u, v in zip(a, b)); mono = max(abs((a[i] + a[i + 1]) / 2 - b[i]) for i in range(0, len(a), 2))
    ok = mono < 1e-6; bad += not ok; print('ok  ' if ok else 'FAIL', 'Mix 0 is the sound itself, in mono (as before)')
    print('PASS' if not bad else 'FAIL: %d' % bad); sys.exit(1 if bad else 0)
