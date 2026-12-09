#!/usr/bin/env python3
# task NB (9 Dec, alengine 1.34; task GEM's Tape Stop / Stutter manual note): the page sends the Tape Stop's own params
# (rate '1/4', slen '1/16', steps, no run / bpm / t0). The 16-step pattern must play in 421Thalamus on the song's beats:
# (1) Reverse on step 2 only (Step size 1/4, 120 bpm): beat 0 untouched, beat 1 changed, beats 2 and 3 untouched;
# (2) at 90 bpm the step moves with the tempo (beat 1 = 0.667 s to 1.333 s); (3) Step size 1/8: step 2 is 0.25 s to 0.5 s;
# (4) Stutter with Stutter size 1/16 repeats a 125 ms slice; (5) no steps and no Trigger = bit for bit the input;
# (6) the worklet's translated fields (numeric rate, run, bpm, t0) still play as before.
# Usage (ci_local's form): nb_tstop_check.py ENGINE ALBUS OUTDIR
import json, math, os, struct, subprocess, sys
ALBUS = sys.argv[2] if len(sys.argv) > 2 else 'build/albus'
OUT = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else 'out-tstop'); os.makedirs(OUT, exist_ok=True)
SR = 48000; N = 3 * SR; res = []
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
    return []
def render(name, src, fxs, bpm=120):
    sc = {"sr": SR, "quantum": 128, "bpm": bpm, "frames": N, "master": 1, "masterFx": [],
          "nodes": [{"id": "a", "kind": "audio", "in": src, "vol": 1, "pan": 0, "fx": fxs}], "inputs": {"@master": [{"from": "a"}]}}
    j = os.path.join(OUT, name + '.json'); w = os.path.join(OUT, name + '.wav'); json.dump(sc, open(j, 'w'))
    r = subprocess.run([ALBUS, j, w], capture_output=True, text=True)
    if r.returncode: print('FAIL albus: ' + r.stderr[-300:]); sys.exit(1)
    return wav_read(w)[0::2]
# a rising tone (each moment differs from the others, so reversed or repeated audio is easy to see)
src = os.path.join(OUT, 'src.wav'); ph = 0; xs = []
for i in range(N): ph += 2 * math.pi * (200 + 400 * i / N) / SR; xs.append(0.4 * math.sin(ph))
wav_write(src, xs)
dry = render('dry', src, [])
def diff(a, b, t0, t1):   # rms of a-b between t0 and t1 seconds (a few ms in from each edge)
    i0, i1 = int(t0 * SR) + 480, int(t1 * SR) - 480
    return math.sqrt(sum((a[i] - b[i]) ** 2 for i in range(i0, i1)) / max(1, i1 - i0))
def tps(fx, steps, rate='1/4', slen='1/16', hold=False):
    st = [0] * 16
    for k in steps: st[k] = 1
    return {"type": "tstop", "p": {"stop": 400, "fx": fx, "rate": rate, "slen": slen, "steps": st, "hold": hold}}
y = render('rev120', src, [tps('rev', [1])])
check(all(math.isfinite(v) for v in y), "no NaN")
d = [round(diff(y, dry, b * .5, b * .5 + .5), 4) for b in range(4)]
check(d[0] < 1e-6 and d[1] > .05 and d[2] < .02 and d[3] < 1e-6, "Reverse on step 2 at 120 bpm: only beat 1 (0.5 s to 1 s) changes", d)
y = render('rev90', src, [tps('rev', [1])], 90)
d = [round(diff(y, dry, b * 2 / 3, b * 2 / 3 + 2 / 3), 4) for b in range(3)]
check(d[0] < 1e-6 and d[1] > .05 and d[2] < .02, "at 90 bpm the step follows the tempo (0.667 s to 1.333 s)", d)
y = render('rev8th', src, [tps('rev', [1], rate='1/8')])
d = [round(diff(y, dry, b * .25, b * .25 + .25), 4) for b in range(4)]
check(d[0] < 1e-6 and d[1] > .05 and d[3] < .02, "Step size 1/8: step 2 is 0.25 s to 0.5 s", d)
y = render('stut', src, [tps('stutter', list(range(16)), rate='1/4', slen='1/16')])
a0 = int(0.6 * SR); L = int(0.125 * SR)
rep = math.sqrt(sum((y[a0 + i] - y[a0 + L + i]) ** 2 for i in range(2000)) / 2000)
check(rep < 1e-4 and diff(y, dry, .5, 1) > .05, "Stutter 1/16 repeats a 125 ms slice", round(rep, 6))
y = render('none', src, [tps('rev', [])])
check(y == dry, "no steps and no Trigger: bit for bit the input")
y = render('hold', src, [tps('half', [], hold=True)])
check(diff(y, dry, .2, 2.8) > .05, "Trigger (hold) still engages", round(diff(y, dry, .2, 2.8), 4))
old = {"type": "tstop", "p": {"fx": "rev", "stop": 400, "len": .25, "bpm": 120, "t0": 0, "run": True, "steps": [0, 1] + [0] * 14, "rate": 1, "hold": False}}
y = render('old', src, [old])
d = [round(diff(y, dry, b * .5, b * .5 + .5), 4) for b in range(4)]
check(d[0] < 1e-6 and d[1] > .05 and d[3] < 1e-6, "the worklet's translated fields still play as before", d)
print("nb_tstop_check: %d/%d" % (sum(res), len(res)))
sys.exit(0 if all(res) else 1)
