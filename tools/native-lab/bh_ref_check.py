#!/usr/bin/env python3
# for: task API-BHREF (7 Dec 2026)
"""Black Hole ('bhole') in 421Thalamus against the lab's reference numbers (tools/bh-lab/reference.json, BH1 run 5).
The six settings of make_reference.py on its test signal (two hits of 12 partials on 110 Hz), Live, 44.1 kHz, 120 BPM,
rendered by albus; every setting gets the LAB's whole default set (the app's defaults moved later: shift 7, bend 1.5,
pfade 12), so the numbers compare like for like. Checks per the reference's 'tolerance': the 50 ms level within 2 dB where
the reference is above -50 dB (else the engine under -44 dB), the centroid within 12 % where the reference is above -40 dB,
the tail within 15 % or 15 ms; 'space_after' 3 dB and 20 %. A report, not a gate: prints each setting's worst windows.
  python3 tools/native-lab/bh_ref_check.py build/albus [outdir]      (numpy needed)"""
import json, os, subprocess, sys
import numpy as np
H = os.path.dirname(os.path.abspath(__file__)); LAB = os.path.join(H, '..', 'bh-lab'); sys.path.insert(0, LAB)
import make_reference as MR, bhall as A
ALBUS = sys.argv[1] if len(sys.argv) > 1 else 'build/albus'
OUT = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else '/tmp/bh_ref'); os.makedirs(OUT, exist_ok=True)
REF = json.load(open(os.path.join(LAB, 'reference.json'))); SR = REF['sample_rate']

def wav_write(p, x):
    import struct
    d = np.repeat(x.astype('<f4'), 2).tobytes()
    open(p, 'wb').write(b'RIFF' + struct.pack('<I', 36 + len(d)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(d)) + d)
def wav_read(p):
    import struct
    d = open(p, 'rb').read(); i = 12
    while i < len(d):
        cid, sz = d[i:i + 4], struct.unpack('<I', d[i + 4:i + 8])[0]
        if cid == b'data': y = np.frombuffer(d[i + 8:i + 8 + sz], '<f4').astype(float); return np.vstack([y[0::2], y[1::2]])
        i += 8 + sz + (sz & 1)

x = MR.test_signal(); src = os.path.join(OUT, 'bh_ref_src.wav'); wav_write(src, x)
base = {k: v for k, v in A.DEFAULTS.items() if k != 'b'}
fails = []; rows = []
for st in REF['settings']:
    name = st['name']; P = dict(base); P.update(st['p'])
    sc = {"sr": SR, "quantum": 128, "bpm": REF['bpm'], "frames": len(x), "master": 1, "masterFx": [],
          "nodes": [{"id": "a", "kind": "audio", "in": src, "vol": 1, "pan": 0, "fx": [{"type": "bhole", "p": P}]}],
          "inputs": {"@master": [{"from": "a"}]}}
    pj = os.path.join(OUT, name + '.json'); pw = os.path.join(OUT, name + '.wav'); json.dump(sc, open(pj, 'w'))
    r = subprocess.run([ALBUS, pj, pw], capture_output=True, text=True)
    if r.returncode: print('FAIL', name, 'albus:', r.stderr[:300]); fails.append(name); continue
    y = wav_read(pw)
    if not np.all(np.isfinite(y)): print('FAIL', name, 'not finite'); fails.append(name); continue
    n = MR.numbers(y[:, :len(x)])
    sp = name == 'space_after'; tl = 3.0 if sp else 2.0; tc = 0.20 if sp else 0.12
    bl = []; bc = []
    for i, (a, b) in enumerate(zip(st['rms_db'], n['rms_db'])):
        if a > -50 and abs(a - b) > tl: bl.append((i, a, b))
        if a <= -50 and b > -44: bl.append((i, a, b))
    for i, (a, b) in enumerate(zip(st['centroid_hz'], n['centroid_hz'])):
        if a is None or st['rms_db'][i] <= -40: continue
        if b is None or abs(b - a) > tc * a: bc.append((i, a, b))
    tok = True
    if st['tail_s'] is not None:
        d = abs(n['tail_s'] - st['tail_s']); tok = d <= max((0.20 if sp else 0.15) * st['tail_s'], 0.015)
    nl = sum(1 for a in st['rms_db'] if a > -50) or 1; nc = sum(1 for i, a in enumerate(st['centroid_hz']) if a is not None and st['rms_db'][i] > -40) or 1
    ok = not bl and not bc and tok
    print(('ok   ' if ok else 'FAIL ') + '%-16s level windows off %d/%d, centroid off %d/%d, tail %s vs %s' % (name, len(bl), nl, len(bc), nc, n['tail_s'], st['tail_s']))
    if bl: print('       level (window, ref dB, engine dB):', bl[:5])
    if bc: print('       centroid (window, ref Hz, engine Hz):', bc[:5])
    rows.append(dict(name=name, ok=ok, level_off=len(bl), centroid_off=len(bc), tail=n['tail_s'], tail_ref=st['tail_s']))
    if not ok: fails.append(name)
json.dump(rows, open(os.path.join(OUT, 'bh_ref.json'), 'w'), indent=1)
print('bh_ref: %d/%d settings within the reference' % (len(REF['settings']) - len(fails), len(REF['settings'])))
sys.exit(1 if fails else 0)
