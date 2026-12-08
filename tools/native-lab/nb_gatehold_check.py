#!/usr/bin/env python3
# task NB (8 Dec, alengine 1.27; task GEM's Gate manual note): the Gate's Hold at exactly 0 ms holds 0 ms (it fell back to 40 ms
# through p.hold||40). A tone at -6 dB for 0.3 s, then the same tone at -60 dB (under the threshold, over the floor): with Hold 0 the
# gate is closed 30 to 45 ms after the drop, with Hold 40 it is still open there; no Hold knob = 40 ms as before; no NaN.
# Usage (ci_local's form): nb_gatehold_check.py ENGINE ALBUS OUTDIR
import json, math, os, struct, subprocess, sys
ALBUS = sys.argv[2] if len(sys.argv) > 2 else 'build/albus'
OUT = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else 'out-gatehold'); os.makedirs(OUT, exist_ok=True)
SR = 48000; N = SR; DROP = int(.3 * SR); res = []
def check(ok, what, x=None): res.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if x is None else "  " + json.dumps(x)), flush=True)
def wav_write(path, L):
    data = struct.pack('<%df' % (2 * len(L)), *[v for v in L for _ in (0, 1)])
    open(path, 'wb').write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(data)) + data)
def wav_read(path):
    d = open(path, 'rb').read(); i = 12
    while i < len(d):
        cid, sz = d[i:i + 4], struct.unpack('<I', d[i + 4:i + 8])[0]
        if cid == b'data': x = struct.unpack('<%df' % (sz // 4), d[i + 8:i + 8 + sz]); return list(x[0::2])
        i += 8 + sz + (sz & 1)
    return []
src = os.path.join(OUT, 'drop.wav')
wav_write(src, [(0.5 if i < DROP else 0.0005) * math.sin(2 * math.pi * 440 * i / SR) for i in range(N)])
def render(name, extra):
    p = {"thr": -40, "hyst": 4, "floor": -80, "att": .05, "rel": 1, "look": 0, "hpf": 20, "lpf": 20000, "mode": "gate"}; p.update(extra)
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "frames": N, "master": 1, "masterFx": [],
          "nodes": [{"id": "a", "kind": "audio", "in": src, "vol": 1, "pan": 0, "fx": [{"type": "gate", "p": p}]}], "inputs": {"@master": [{"from": "a"}]}}
    j = os.path.join(OUT, name + '.json'); w = os.path.join(OUT, name + '.wav'); json.dump(sc, open(j, 'w'))
    r = subprocess.run([ALBUS, j, w], capture_output=True, text=True)
    if r.returncode: print('FAIL albus: ' + r.stderr[-300:]); sys.exit(1)
    return wav_read(w)
def rms(L, a, b): x = L[DROP + int(a * SR / 1000):DROP + int(b * SR / 1000)]; return math.sqrt(sum(v * v for v in x) / max(1, len(x)))
quiet = 0.0005 / math.sqrt(2)
db = lambda v: round(20 * math.log10(max(v, 1e-12) / quiet), 1)
h0, h40, hd = render('hold0', {"hold": 0}), render('hold40', {"hold": 40}), render('holddef', {})
check(all(math.isfinite(v) for v in h0 + h40 + hd), "no NaN")
check(db(rms(h0, 30, 45)) < -20, "Hold 0: the gate is closed 30 to 45 ms after the drop", db(rms(h0, 30, 45)))
check(abs(db(rms(h40, 30, 45))) < 3, "Hold 40: the gate is still open 30 to 45 ms after the drop", db(rms(h40, 30, 45)))
check(db(rms(h40, 85, 120)) < -20, "Hold 40: closed again 85 to 120 ms after the drop", db(rms(h40, 85, 120)))
check(hd == h40, "no Hold knob = 40 ms as before (bit for bit)")
print("nb_gatehold_check: %d/%d" % (sum(res), len(res)))
sys.exit(0 if all(res) else 1)
