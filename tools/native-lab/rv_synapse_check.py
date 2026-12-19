#!/usr/bin/env python3
"""task RV-E1 (19 Dec 2026, alengine 1.60): Synapse ('snps') in 421Thalamus.
   (1) synapse_check: the stream against the lab's PyTorch output (tools/synapse-lab/refs/*.cxref), built-in = file, refusals,
       the instrument (block size, wake and sleep, report), CPU per instance (printed);
   (2) the scene path (albus): an audio track with Synapse in its chain plays with no NaN and a sane level; at Mix 0 the output
       is the input exactly 367 frames late (the page's fxLat); two renders are byte-identical; a model switch by name works;
       a missing model renders silence at Mix 100 and the song still renders.
   python3 tools/native-lab/rv_synapse_check.py build/alengine build/albus [outdir]   (in ci_local)"""
import json, math, os, struct, subprocess, sys, tempfile
eng = sys.argv[1] if len(sys.argv) > 1 else 'build/alengine'
albus = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else 'build/albus')
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
root = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
res = []
def check(ok, what, x=None): res.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if x is None else "  " + json.dumps(x)[:300]), flush=True)

exe = os.path.join(os.path.dirname(eng) or '.', 'instruments', 'synapse_check')
if not os.path.exists(exe):
    check(False, 'synapse_check is built (target synapse_check)', exe)
else:
    p = subprocess.run([exe, os.path.join(root, 'tools', 'synapse-lab', 'refs')], capture_output=True, text=True, timeout=900)
    txt = p.stdout + p.stderr; open(os.path.join(out, 'synapse_check.txt'), 'w').write(txt)
    for l in txt.splitlines():
        if 'CPU' in l or l.startswith('FAIL') or 'max error' in l: print('     ' + l)
    check(p.returncode == 0 and 'synapse_check: all passed' in txt, 'synapse_check (reference bundles, device, CPU)', txt.strip().splitlines()[-1] if txt.strip() else 'no output')

SR = 48000
# the input: a little drum-like pattern and a chord, 3 s (its own file next to the scene, as the page writes an audio clip)
x = []
for i in range(SR * 3):
    t = i / SR; b = t % 0.5
    v = 0.6 * math.exp(-b * 30) * math.sin(2 * math.pi * 55 * b * (1 + 2 * math.exp(-b * 40)))
    v += 0.08 * sum(math.sin(2 * math.pi * f * t) for f in (220, 277.2, 329.6)) * (1 if t > 1 else 0)
    x.append(v)
xin = [struct.unpack('<f', struct.pack('<f', v))[0] for v in x]   # the engine reads 32-bit float WAV (as the shell writes clips)
data = struct.pack('<%df' % len(xin), *xin)
with open(os.path.join(out, 'in.wav'), 'wb') as w:
    w.write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 1, SR, SR * 4, 4, 32) + b'data' + struct.pack('<I', len(data)) + data)
nr = [0]
def render(p, raw=False):
    nr[0] += 1; sp = os.path.join(out, 's%d.json' % nr[0]); wp = os.path.join(out, 's%d.wav' % nr[0])
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "frames": SR * 4, "master": 1, "masterFx": [],
          "nodes": [{"id": "a", "kind": "audio", "in": "in.wav", "vol": 1, "pan": 0, "fx": [{"type": "snps", "id": "d1", "p": p}]}],
          "inputs": {"@master": [{"from": "a"}]}}
    json.dump(sc, open(sp, 'w'))
    r = subprocess.run([albus, sp, wp], capture_output=True, text=True)
    if r.returncode: check(False, 'albus renders the scene', r.stderr[-400:]); return b'' if raw else []
    b = open(wp, 'rb').read()
    if raw: return b
    i = b.index(b'data'); n = int.from_bytes(b[i + 4:i + 8], 'little'); y = struct.unpack('<%df' % (n // 4), b[i + 8:i + 8 + n]); return list(y[0::2])

for m in ('proxima', 'drums', 'quasar'):
    L = render({"m": m})
    if L:
        pk = max(abs(v) for v in L); fin = all(math.isfinite(v) for v in L)
        check(fin and .01 < pk < 2, "an audio track through Synapse (%s) plays (no NaN, sane level)" % m, {"peak": round(pk, 3)})
D = render({"m": "proxima", "mix": 0})
if D:
    d = max(abs(D[i + 367] - xin[i]) for i in range(len(xin)) if i + 367 < len(D))
    check(d < 1e-6, "Mix 0: the input exactly 367 frames late (fxLat)", {"maxdiff": d})
a = render({"m": "drums"}, True); b = render({"m": "drums"}, True)
check(a and a == b, "two renders are byte-identical")
Z = render({"m": "no-such-model"})
check(Z and max(abs(v) for v in Z) == 0, "a missing model: silence at Mix 100, the song still renders")
print('rv_synapse_check: %d of %d passed' % (sum(res), len(res)))
sys.exit(0 if all(res) else 1)
