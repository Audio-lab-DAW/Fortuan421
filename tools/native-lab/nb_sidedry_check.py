#!/usr/bin/env python3
# task NB (10 Dec, alengine 1.37; task GEM's Sidechain manual note): the Sidechain's dry stops at 0. Punch and Sustain both
#     at -100% took it to 1 - 0.6 - 0.5 = -0.1 (the input came out phase flipped); now it is silent, never inverted. Punch -100%
#     alone keeps its dry at 0.4 (same sign as the input), and default knobs are unchanged.
# Usage (ci_local's form): nb_sidedry_check.py ENGINE ALBUS OUTDIR
import json, math, os, struct, subprocess, sys
ALBUS = sys.argv[2] if len(sys.argv) > 2 else 'build/albus'
OUT = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else 'out-sidedry'); os.makedirs(OUT, exist_ok=True)
SR = 48000; N = SR; res = []
def check(ok, what, x=None): res.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if x is None else "  " + json.dumps(x)), flush=True)
def wav_write(path, L):
    data = struct.pack('<%df' % (2 * len(L)), *[v for v in L for _ in (0, 1)])
    open(path, 'wb').write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(data)) + data)
def wav_read(path):
    d = open(path, 'rb').read(); i = 12
    while i < len(d):
        cid, sz = d[i:i + 4], struct.unpack('<I', d[i + 4:i + 8])[0]
        if cid == b'data': return list(struct.unpack('<%df' % (sz // 4), d[i + 8:i + 8 + sz]))
        i += 8 + sz + (sz & 1)

def render(name, src, fx, bpm=120):
    sc = {"sr": SR, "quantum": 128, "bpm": bpm, "frames": N, "master": 1, "masterFx": [],
          "nodes": [{"id": "a", "kind": "audio", "in": src, "vol": 1, "pan": 0, "fx": [fx]}], "inputs": {"@master": [{"from": "a"}]}}
    j = os.path.join(OUT, name + '.json'); w = os.path.join(OUT, name + '.wav'); json.dump(sc, open(j, 'w'))
    r = subprocess.run([ALBUS, j, w], capture_output=True, text=True)
    if r.returncode: print('FAIL albus: ' + r.stderr[-300:]); sys.exit(1)
    return wav_read(w)
saw = os.path.join(OUT, 'saw.wav'); wav_write(saw, [0.3 * (((i * 220 / SR) % 1) * 2 - 1) for i in range(N)])
def cho(rate, sync): return {"type": "chorus", "p": {"mode": "flanger", "rate": rate, "sync": sync, "depth": 80, "delay": 4, "fb": 50, "width": 80, "mix": 100, "shape": "sine"}}
tone = os.path.join(OUT, 'tone.wav'); wav_write(tone, [0.5 * math.sin(2 * math.pi * 200 * i / SR) for i in range(N)])
src = wav_read(tone)[0::2]
def side(pu, su): return {"type": "side", "p": {"depth": 0, "shape": 50, "punch": pu, "sustain": su, "sync": "1/4"}}
def dot(y): L = y[0::2]; return sum(a * b for a, b in zip(L, src))
def peak(y): return max(abs(v) for v in y)
both, pun, plain = render('both', tone, side(-100, -100)), render('punch', tone, side(-100, 0)), render('plain', tone, side(0, 0))
check(all(math.isfinite(v) for v in both + pun + plain), "no NaN")
check(dot(both) >= 0, "Punch and Sustain -100%: never phase flipped", round(dot(both), 3))
check(peak(both[2 * 4800:]) < 1e-4, "Punch and Sustain -100%: the dry is at 0 (silent)", peak(both[2 * 4800:]))
check(dot(pun) > 0 and peak(pun[2 * 4800:]) > 0.05, "Punch -100% alone: the dry keeps the input's sign", round(dot(pun), 3))
check(dot(plain) > 0, "default Punch and Sustain: plays the input", round(dot(plain), 3))
print("nb_sidedry_check: " + ("PASS" if all(res) else "FAIL") + " %d/%d" % (sum(res), len(res)))
sys.exit(0 if all(res) else 1)
