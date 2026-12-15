#!/usr/bin/env python3
"""task CX-E1 (15 Dec 2026, alengine 1.50; CX-E2 to CX-E4 1.51 to 1.53): Cortex in 421Thalamus.
   (1) cortex_check: the decoder, controls, harmonic bank and noise layer against the lab's reference bundles
       (tools/cortex-lab/refs/*.cxref) within docs/cortex-dsp.md section 5, built-in models = the repository's files, refusals,
       the instrument (notes, release, block size, report rate), CPU per voice (printed);
   (2) the scene path (albus): a 'cortex' track plays its notes with no NaN and a sane level, silent before the first note and
       after the release; two renders are byte-identical; a project's own model file ("mafile", next to the scene) plays the
       same samples as the built-in model of the same file; a missing model is silent and the song still renders.
   python3 tools/native-lab/cx_cortex_check.py build/alengine build/albus [outdir]   (in ci_local)"""
import json, math, os, shutil, struct, subprocess, sys, tempfile
eng = sys.argv[1] if len(sys.argv) > 1 else 'build/alengine'
albus = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else 'build/albus')
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
root = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
res = []
def check(ok, what, x=None): res.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if x is None else "  " + json.dumps(x)[:300]), flush=True)

exe = os.path.join(os.path.dirname(eng) or '.', 'instruments', 'cortex_check')
if not os.path.exists(exe):
    check(False, 'cortex_check is built (target cortex_check)', exe)
else:
    p = subprocess.run([exe, os.path.join(root, 'tools', 'cortex-lab', 'refs')], capture_output=True, text=True, timeout=600)
    txt = p.stdout + p.stderr; open(os.path.join(out, 'cortex_check.txt'), 'w').write(txt)
    for l in txt.splitlines():
        if l.startswith('cpu') or l.startswith('FAIL') or l.startswith('cortex_check: kernel'): print('     ' + l)
    check(p.returncode == 0 and 'cortex_check: PASS' in txt, 'cortex_check (reference bundles, instrument, CPU)', txt.strip().splitlines()[-1] if txt.strip() else 'no output')

SR, BPM = 48000, 120
nr = [0]
def render(inst, notes, raw=False, secs=4):
    nr[0] += 1; p = os.path.join(out, 'c%d.json' % nr[0]); w = os.path.join(out, 'c%d.wav' % nr[0])
    sc = {"sr": SR, "quantum": 128, "bpm": BPM, "frames": SR * secs, "master": 1, "masterFx": [],
          "nodes": [{"id": "c", "kind": "midi", "inst": inst, "clips": [{"s": 0, "l": 64, "off": 0, "notes": notes}], "vol": 1, "pan": 0, "fx": []}],
          "inputs": {"@master": [{"from": "c"}]}}
    json.dump(sc, open(p, 'w'))
    r = subprocess.run([albus, p, w], capture_output=True, text=True)
    if r.returncode: check(False, 'albus renders the scene', r.stderr[-400:]); return b'' if raw else []
    b = open(w, 'rb').read()
    if raw: return b
    i = b.index(b'data'); n = int.from_bytes(b[i + 4:i + 8], 'little'); x = struct.unpack('<%df' % (n // 4), b[i + 8:i + 8 + n]); return list(x[0::2])

notes = [{"p": 57, "s": 1, "l": 1, "v": .9}, {"p": 64, "s": 1.5, "l": 1, "v": .7}, {"p": 69, "s": 2, "l": 1.5, "v": .8}]   # beats (0.5 s each)
base = {"preset": "cortex", "ma": "proxima-beam", "mb": "none", "voices": 4}
L = render(base, notes)
if L:
    pk = max(abs(v) for v in L); fin = all(math.isfinite(v) for v in L)
    pre = max(abs(v) for v in L[:int(.5 * SR)]); tail = max(abs(v) for v in L[int(3.6 * SR):])
    check(fin and .02 < pk < 1.5, "a Cortex track plays its notes (no NaN, sane level)", {"peak": round(pk, 3)})
    check(pre == 0 and tail < 1e-6, "silent before the first note and after the release", {"before": pre, "after": tail})
a = render(base, notes, True); b = render(base, notes, True)
check(a and a == b, "two renders are byte-identical")
shutil.copy(os.path.join(root, 'tools', 'cortex-lab', 'models', 'psy-bass.cortex'), os.path.join(out, 'mine.cortex'))
# task CX-E3: a file's performer sits next to it (<name>.perf.cortex); the built-in psy-bass plays with psy-bass.perf
shutil.copy(os.path.join(root, 'tools', 'cortex-lab', 'models', 'v2', 'psy-bass.perf.cortex'), os.path.join(out, 'mine.perf.cortex'))
own = render({"preset": "cortex", "ma": "my-own", "mafile": "mine.cortex"}, notes, True)
bi = render({"preset": "cortex", "ma": "psy-bass"}, notes, True)
check(own and own == bi, "a project's own model file (mafile, next to the scene) plays like the built-in copy of the same file")
z = render({"preset": "cortex", "ma": "no-such-model"}, notes)
check(z and max(abs(v) for v in z) == 0, "a missing model: the track is silent and the song still renders")

# ---- task CX-E3 (alengine 1.52): v2 layers, performer, the map with a project's own model in corner C ----
v2 = render({"preset": "cortex", "ma": "psy-bass-v2", "voices": 4}, notes)
if v2:
    pk = max(abs(v) for v in v2); tail = max(abs(v) for v in v2[int(3.9 * SR):])
    check(all(math.isfinite(v) for v in v2) and .005 < pk < 1.5 and tail < 1e-6, "a v2 model (wavetable, shaper, performer) plays and ends", {"peak": round(pk, 3), "after": tail})
for f in ('strings.cortex', 'strings.perf.cortex'):
    shutil.copy(os.path.join(root, 'tools', 'cortex-lab', 'models', 'v2', f), os.path.join(out, f))
c1 = render({"preset": "cortex", "ma": "proxima-beam-v2", "mc": "strings", "mcfile": "strings.cortex", "mapx": 0, "mapy": 100}, notes, True)
c2 = render({"preset": "cortex", "ma": "proxima-beam-v2", "mc": "strings", "mcfile": "strings.cortex", "mapx": 0, "mapy": 100}, notes, True)
c0 = render({"preset": "cortex", "ma": "proxima-beam-v2", "mc": "none", "mapx": 0, "mapy": 100}, notes, True)
check(c1 and c1 == c2 and c1 != c0, "the map: Model C from the project's own file (mcfile) sounds at the bottom left corner, byte-identical twice")

# ---- task CX-E4 (alengine 1.53): body and room through the scene path ----
dr = render({"preset": "cortex", "ma": "proxima-beam-v2", "room": 0}, notes, secs=5)
wr = render({"preset": "cortex", "ma": "proxima-beam-v2", "room": 100}, notes, secs=5)
bo = render({"preset": "cortex", "ma": "proxima-beam-v2", "room": 0, "body": 100, "btype": "Bell", "bdec": 1.0}, notes, secs=5)
def last(x): return max([i for i, v in enumerate(x) if abs(v) > 1e-7] or [0]) / SR
if dr and wr and bo:
    ok = all(math.isfinite(v) for v in wr + bo) and max(abs(v) for v in wr + bo) < 1.5
    check(ok and last(wr) > last(dr) + 0.005 and last(bo) > last(dr) + 0.05 and max(abs(v) for v in wr[int(4.5 * SR):] + bo[int(4.5 * SR):]) == 0,
          "the room and a Bell body ring on after the notes, then stop", {"dry": round(last(dr), 2), "room": round(last(wr), 2), "body": round(last(bo), 2)})

# ---- task CX-E2 (alengine 1.51): Cortex as an effect on an audio track (Effect mode: the track's own sound is its input) ----
def wav_write(path, x):
    d = struct.pack('<%df' % (2 * len(x)), *[v for v in x for _ in (0, 1)])
    open(path, 'wb').write(b'RIFF' + struct.pack('<I', 36 + len(d)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32) + b'data' + struct.pack('<I', len(d)) + d)
def render_audio(inst, src, secs=3):
    nr[0] += 1; p = os.path.join(out, 'a%d.json' % nr[0]); w = os.path.join(out, 'a%d.wav' % nr[0])
    sc = {"sr": SR, "quantum": 128, "bpm": BPM, "frames": SR * secs, "master": 1, "masterFx": [],
          "nodes": [{"id": "a", "kind": "audio", "inst": inst, "in": src, "vol": 1, "pan": 0, "fx": []}], "inputs": {"@master": [{"from": "a"}]}}
    json.dump(sc, open(p, 'w'))
    r = subprocess.run([albus, p, w], capture_output=True, text=True)
    if r.returncode: check(False, 'albus renders the audio-track scene', r.stderr[-400:]); return []
    b = open(w, 'rb').read(); i = b.index(b'data'); n = int.from_bytes(b[i + 4:i + 8], 'little'); x = struct.unpack('<%df' % (n // 4), b[i + 8:i + 8 + n]); return list(x[0::2])
N = SR * 3; hz = 220.0
sig = [0.0] * N
for i in range(int(.5 * SR), int(2.0 * SR)):
    t = i / SR; e = min(1.0, (t - .5) / .02) * min(1.0, (2.0 - t) / .05)
    sig[i] = .15 * e * sum(math.sin(2 * math.pi * k * hz * t) / k for k in range(1, 8))
wav_write(os.path.join(out, 'voice.wav'), sig)
eff = {"preset": "cortex", "ma": "proxima-beam", "src": "Audio", "lat": "Live", "mix": 100}
A = render_audio(eff, 'voice.wav')
if A:
    pk = max(abs(v) for v in A); fin = all(math.isfinite(v) for v in A)
    seg = A[int(1.0 * SR):int(1.5 * SR)]; z = sum(1 for i in range(1, len(seg)) if (seg[i - 1] < 0) != (seg[i] < 0)) / 2 / .5
    check(fin and .01 < pk < 1.5, "Cortex on an audio track plays from the track's sound (Effect mode)", {"peak": round(pk, 3)})
    check(max(abs(v) for v in A[:int(.45 * SR)]) < 1e-4 and max(abs(v) for v in A[int(2.6 * SR):]) < 1e-3, "silent before the sound and after it")
    check(abs(1200 * math.log2(max(z, 1) / hz)) < 50, "it plays the track's pitch (zero crossings)", {"Hz": round(z, 1)})
D = render_audio(dict(eff, mix=0), 'voice.wav')
if D:
    lag = next((i for i, v in enumerate(D) if abs(v) > 1e-9), -1) - next(i for i, v in enumerate(sig) if abs(v) > 1e-9)
    check(lag >= 0 and abs(lag - 213) <= 2 and max(abs(D[i + lag] - sig[i]) for i in range(N - lag)) < 1e-6, "Mix 0 = the track's sound, delayed by the reported latency (213 samples, Live at 48 kHz)", {"lag": lag})
print('cx_cortex_check: %d/%d' % (sum(res), len(res)))
sys.exit(0 if all(res) else 1)
