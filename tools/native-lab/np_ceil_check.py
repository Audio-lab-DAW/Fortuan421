"""Task NP 18 (lane V, alengine 0.65): the safety limiter's ceiling in 421Brain. Any machine; the engine on its null device.

    python3 tools/native-lab/np_ceil_check.py build/alengine build/albus [outdir]

A song plays a loud 220 Hz tone on the left (peak 0.95) and a quiet 1000 Hz tone on the right (peak 0.3) while 'listen' changes
every 0.8 s: no ceiling, -1 dBFS, -6 dBFS, -1 dBFS with Mono check, off again. Checks: 'caps' answers listenCeil, a bad ceiling is
refused, null is off; renders, no NaN, not silent, sane level; each ceiling holds the loud tone under it and bends only its peaks
(the sound below the knee is the song sample for sample); the quiet tone stays the song bit for bit; off = the song bit for bit;
no click at any change (no step larger than the tones' own).
"""
import json, math, os, struct, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
REC = os.path.join(out, "rec.wav")
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats = g["Engine"], g["wav_floats"]
SR = 48000

results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:300]), flush=True)

n = 10 * SR
f32 = lambda v: struct.unpack("<f", struct.pack("<f", v))[0]
Lin = [f32(.95 * math.sin(2 * math.pi * 220 * i / SR)) for i in range(n)]
Rin = [f32(.3 * math.sin(2 * math.pi * 1000 * i / SR)) for i in range(n)]
data = struct.pack("<%df" % (2 * n), *[v for p in zip(Lin, Rin) for v in p]); fmt = struct.pack("<HHIIHH", 3, 2, SR, SR * 8, 8, 32)
tone = os.path.join(out, "tone.wav")
open(tone, "wb").write(b"RIFF" + struct.pack("<I", 4 + 8 + len(fmt) + 8 + len(data)) + b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data)
scene = {"sr": SR, "quantum": 128, "bpm": 60, "master": 1, "masterFx": [], "frames": n,
         "nodes": [{"id": "mix", "kind": "audio", "vol": 1, "pan": 0, "fx": [], "aclips": [{"file": tone, "at": 0, "off": 0, "dur": 10, "gain": 1}]}],
         "inputs": {"@master": [{"from": "mix"}]}}
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
for f in os.listdir(out):
    if f.startswith("rec.wav"): os.remove(os.path.join(out, f))
P = dict(mode="stereo", mono=False, swap=False, bal=0, dim=False, dc=False)
STEPS = [("off", {}), ("-1", {"ceil": -1}), ("-6", {"ceil": -6}), ("-1 mono", {"ceil": -1, "mono": True}), ("off again", {"ceil": None})]
E = Engine(); time.sleep(0.2)
check(E.cmd(cmd="open", rate=SR, buffer=128).get("ok"), "device opens (128 frames)")
caps = E.cmd(cmd="caps")
check(caps.get("ok") and caps.get("listenCeil") is True and caps.get("listen") is True, "'caps' answers listenCeil (alengine 0.65)", caps)
b1 = E.cmd(cmd="listen", ceil=3); b2 = E.cmd(cmd="listen", ceil="loud"); b3 = E.cmd(cmd="listen", ceil=-30)
check(b1.get("ok") is False and b2.get("ok") is False and b3.get("ok") is False, "a ceiling above 0 dB, below -24 dB or not a number is refused", [b1, b2, b3])
a0 = E.cmd(cmd="listen", **P); a1 = E.cmd(cmd="listen", ceil=None, **P)
check(a0.get("ok") and a0.get("ceil") is None and a1.get("ok") and a1.get("ceil") is None, "left out or null: off", [a0, a1])
check(E.cmd(cmd="project", path=sp).get("ok"), "the song loads")
loads0 = E.cmd(cmd="status").get("projectLoads")
E.cmd(cmd="play", beat=0); time.sleep(0.8)
answers = []
for name, d in STEPS[1:]:
    q = dict(P); q.update(d); answers.append(E.cmd(cmd="listen", **q)); time.sleep(0.8)
E.cmd(cmd="stop"); time.sleep(0.2)
st = E.cmd(cmd="status")
check(all(a.get("ok") for a in answers) and [a.get("ceil") for a in answers] == [-1, -6, -1, None] and st.get("projectLoads") == loads0,
      "every change answered with its ceiling, no reload", [a.get("ceil") for a in answers])
check(st.get("protect", {}).get("nonFinite", 1) == 0, "no NaN in the engine", st.get("protect"))
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
rec = wav_floats(REC) if os.path.exists(REC) else []
L, R = rec[0::2], rec[1::2]
check(len(L) > 4 * SR, "the play is recorded", len(L))
if len(L) > 4 * SR:
    check(all(math.isfinite(v) for v in rec), "no NaN")
    pk = max(abs(v) for v in rec)
    check(.3 < pk <= .951, "not silent, sane level", round(pk, 4))
    f0 = next(i for i, v in enumerate(R) if abs(v) > 1e-6)
    best = None
    for o in range(f0 - 4, f0 + 4):
        e = sum(abs(R[o + i] - Rin[i]) for i in range(1, 2000) if o + i >= 0)
        if best is None or e < best[0]: best = (e, o)
    off = best[1]
    end = min(len(L), off + n)
    # stretches by their loudest left sample, per 2400 frames (11 cycles of 220 Hz)
    W = 2400
    seq = []
    for i0 in range(off, end - W, W):
        m = max(abs(L[i0 + k]) for k in range(W)); mono = all(abs(L[i0 + k] - R[i0 + k]) < 1e-7 for k in range(0, W, 7))
        lab = "mono" if mono else "off" if abs(m - .95) < 2e-3 else "-1" if abs(m - .891) < .02 else "-6" if abs(m - .501) < .02 else None
        if not seq or seq[-1][0] != lab: seq.append([lab, 1, i0])
        else: seq[-1][1] += 1
    steady = [s for s in seq if s[0] is not None and s[1] >= 8]
    names = [s[0] for s in steady]
    check(names == ["off", "-1", "-6", "mono", "off"], "each ceiling holds the loud tone under it, in order (then Mono check, then off)", names)
    def stretch(lab, j=0):
        c = [s for s in steady if s[0] == lab]; s = c[j] if len(c) > j else None
        return (s[2] + 2 * W, s[2] + (s[1] - 1) * W) if s else (0, 0)
    for lab, c in (("-1", 10 ** (-1 / 20)), ("-6", 10 ** (-6 / 20))):
        a, b = stretch(lab); k = .82 * c
        if b > a:
            under = max(abs(L[i]) for i in range(a, b)) <= c + 1e-6
            below = all(L[i] == Lin[i - off] for i in range(a, b) if abs(Lin[i - off]) <= k * .999)
            bent = sum(1 for i in range(a, b) if abs(Lin[i - off]) > k * 1.01 and abs(L[i]) < abs(Lin[i - off]) - 1e-4)
            quiet = all(R[i] == Rin[i - off] for i in range(a, b))
            check(under and below and bent > 100 and quiet, "%s dBFS: never past the ceiling, below its knee the song sample for sample, the peaks bent, the quiet tone untouched" % lab,
                  {"under": under, "below": below, "bent": bent, "quiet": quiet})
    a, b = stretch("off", 1)
    if b > a:
        check(all(L[i] == Lin[i - off] and R[i] == Rin[i - off] for i in range(a, b)), "off again: the song bit for bit (the stage touches nothing)")
    a, b = stretch("off", 0)
    if b > a:
        check(all(L[i] == Lin[i - off] and R[i] == Rin[i - off] for i in range(a, b)), "off at the start: the song bit for bit")
    toneStep = max(.95 * 2 * math.pi * 220 / SR, .3 * 2 * math.pi * 1000 / SR)   # the steeper tone's own largest step (Mono check mixes them)
    mx = max(max(abs(L[i] - L[i - 1]), abs(R[i] - R[i - 1])) for i in range(off + 1, end))
    check(mx < toneStep * 1.2, "no click at any change (the largest step is the tones' own; a jump of the ceiling would be 0.39)", {"maxStep": round(mx, 5), "toneStep": round(toneStep, 5)})
print("%d/%d" % (sum(results), len(results)))
