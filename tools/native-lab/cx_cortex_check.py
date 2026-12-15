#!/usr/bin/env python3
"""task CX-E1 (15 Dec 2026, alengine 1.50): Cortex in 421Thalamus.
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
own = render({"preset": "cortex", "ma": "my-own", "mafile": "mine.cortex"}, notes, True)
bi = render({"preset": "cortex", "ma": "psy-bass"}, notes, True)
check(own and own == bi, "a project's own model file (mafile, next to the scene) plays like the built-in copy of the same file")
z = render({"preset": "cortex", "ma": "no-such-model"}, notes)
check(z and max(abs(v) for v in z) == 0, "a missing model: the track is silent and the song still renders")
print('cx_cortex_check: %d/%d' % (sum(res), len(res)))
sys.exit(0 if all(res) else 1)
