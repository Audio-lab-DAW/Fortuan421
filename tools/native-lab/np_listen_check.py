"""Task NP 15b (lane V, alengine 0.62): the listening stage in 421Brain. Any machine; the engine on its null device.

    python3 tools/native-lab/np_listen_check.py build/alengine build/albus [outdir]

A song of two tones plays (left 220 Hz, right 1000 Hz, master 0.8) while the page's 'listen' settings change every 0.8 s: plain,
Mono check, the panel's Side, Swap, Dim, balance right, Sub only, Small speaker, plain again. Each steady stretch of the recording
is fitted as out = a*left + b*right per channel. Then (Mixer part 3, Match loudness) "trim": 6 dB quieter by itself and together
with Dim. Checks: 'caps' answers listen, bad settings refused; renders, no NaN, not
silent, sane level; every setting changes the sound as named (in order); Sub and Small speaker are mono and filtered; plain is the
song bit for bit (the stage touches nothing); no click at any switch (no step larger than the tones' own).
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

n = 12 * SR
f32 = lambda v: struct.unpack("<f", struct.pack("<f", v))[0]
Lin = [f32(.3 * math.sin(2 * math.pi * 220 * i / SR)) for i in range(n)]
Rin = [f32(.3 * math.sin(2 * math.pi * 1000 * i / SR)) for i in range(n)]
data = struct.pack("<%df" % (2 * n), *[v for p in zip(Lin, Rin) for v in p]); fmt = struct.pack("<HHIIHH", 3, 2, SR, SR * 8, 8, 32)
tone = os.path.join(out, "tone.wav")
open(tone, "wb").write(b"RIFF" + struct.pack("<I", 4 + 8 + len(fmt) + 8 + len(data)) + b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data)
scene = {"sr": SR, "quantum": 128, "bpm": 60, "master": 0.8, "masterFx": [], "frames": n,
         "nodes": [{"id": "mix", "kind": "audio", "vol": 1, "pan": 0, "fx": [], "aclips": [{"file": tone, "at": 0, "off": 0, "dur": 12, "gain": 1}]}],
         "inputs": {"@master": [{"from": "mix"}]}}
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
for f in os.listdir(out):
    if f.startswith("rec.wav"): os.remove(os.path.join(out, f))
P = dict(mode="stereo", mono=False, swap=False, bal=0, dim=False, dc=False)
STEPS = [("plain", {}), ("mono check", {"mono": True}), ("side", {"mode": "side"}), ("swap", {"swap": True}), ("dim", {"dim": True}),
         ("balance right 50", {"bal": 50}), ("sub", {"mode": "sub"}), ("small", {"mode": "small"}), ("trim -6", {"trim": -6}), ("dim and trim -6", {"dim": True, "trim": -6}), ("plain again", {})]
E = Engine(); time.sleep(0.2)
check(E.cmd(cmd="open", rate=SR, buffer=128).get("ok"), "device opens (128 frames)")
caps = E.cmd(cmd="caps")
check(caps.get("ok") and caps.get("listen") is True, "'caps' answers listen (alengine 0.62)", caps)
b1 = E.cmd(cmd="listen", mode="wide"); b2 = E.cmd(cmd="listen", mode="mono", bal=300)
check(b1.get("ok") is False and b2.get("ok") is False, "a bad mode or balance is refused", [b1, b2])
b3 = E.cmd(cmd="listen", trim=3); b4 = E.cmd(cmd="listen", trim=-30); t1 = E.cmd(cmd="listen", trim=-6.5); t2 = E.cmd(cmd="listenstate"); t3 = E.cmd(cmd="listen"); t4 = E.cmd(cmd="listenstate")
check(b3.get("ok") is False and b4.get("ok") is False, "a trim above 0 or below -24 dB is refused", [b3, b4])
check(t1.get("ok") and t1.get("trim") == -6.5 and t2.get("trim") == -650 and t3.get("trim") == 0 and t4.get("trim") == 0, "a trim is answered and kept; left out: none", [t1, t2, t3, t4])
check(E.cmd(cmd="listen", **P).get("ok"), "plain accepted")
check(E.cmd(cmd="project", path=sp).get("ok"), "the song loads")
loads0 = E.cmd(cmd="status").get("projectLoads")
E.cmd(cmd="play", beat=0); time.sleep(0.8)
answers = []
for name, d in STEPS[1:]:
    q = dict(P); q.update(d); answers.append(E.cmd(cmd="listen", **q).get("ok")); time.sleep(0.8)
E.cmd(cmd="stop"); time.sleep(0.2)
st = E.cmd(cmd="status")
check(all(answers) and st.get("projectLoads") == loads0, "every switch answered, no reload", answers)
check(st.get("protect", {}).get("nonFinite", 1) == 0, "no NaN in the engine", st.get("protect"))
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
rec = wav_floats(REC) if os.path.exists(REC) else []
L, R = rec[0::2], rec[1::2]
check(len(L) > 6 * SR, "the play is recorded", len(L))
if len(L) > 6 * SR:
    check(all(math.isfinite(v) for v in rec), "no NaN")
    pk = max(abs(v) for v in rec)
    check(.1 < pk < 1, "not silent, sane level", round(pk, 4))
    f0 = next(i for i, v in enumerate(R) if abs(v) > 1e-6)   # the right tone's first sample (sin(0) = 0 is the frame before)
    best = None
    for o in range(f0 - 4, f0 + 4):   # the song's frame 0 in the recording
        e = sum(abs(R[o + i] - .8 * Rin[i]) for i in range(1, 2000) if o + i >= 0)
        if best is None or e < best[0]: best = (e, o)
    off = best[1]
    W = 1024
    def fit(y, i0):
        xs = [Lin[i0 - off + k] for k in range(W)]; zs = [Rin[i0 - off + k] for k in range(W)]
        sxx = sum(a * a for a in xs); szz = sum(a * a for a in zs); sxz = sum(a * b for a, b in zip(xs, zs))
        sxy = sum(a * b for a, b in zip(xs, y)); szy = sum(a * b for a, b in zip(zs, y)); d = sxx * szz - sxz * sxz
        a = (sxy * szz - szy * sxz) / d; b = (szy * sxx - sxy * sxz) / d
        res = math.sqrt(sum((y[k] - a * xs[k] - b * zs[k]) ** 2 for k in range(W)) / W)
        return a, b, res
    EXP = {"plain": (.8, 0, 0, .8), "mono check": (.4, .4, .4, .4), "side": (.4, -.4, .4, -.4), "swap": (0, .8, .8, 0),
           "dim": (.8 * .178, 0, 0, .8 * .178), "balance right 50": (.4, 0, 0, .8)}
    G6 = 10 ** (-6 / 20)   # Mixer part 3: the trim, by itself (the path that touches nothing else) and with Dim (the other path)
    EXP["trim -6"] = (.8 * G6, 0, 0, .8 * G6); EXP["dim and trim -6"] = (.8 * .178 * G6, 0, 0, .8 * .178 * G6)
    seq = []
    for i0 in range(off + W, min(len(L), off + n) - W, W):
        aL, bL, rL = fit(L[i0:i0 + W], i0); aR, bR, rR = fit(R[i0:i0 + W], i0)
        lab = None
        if rL < 2e-3 and rR < 2e-3:
            for k, v in EXP.items():
                if max(abs(x - y) for x, y in zip((aL, bL, aR, bR), v)) < 4e-3: lab = k
        elif max(abs(L[i0 + k] - R[i0 + k]) for k in range(W)) < 1e-7 and rL > 2e-3:
            lab = "filtered mono"
        if not seq or seq[-1][0] != lab: seq.append([lab, 1, i0])
        else: seq[-1][1] += 1
    steady = [s for s in seq if s[0] is not None and s[1] >= 10]
    names = [s[0] for s in steady]
    want = ["plain", "mono check", "side", "swap", "dim", "balance right 50", "filtered mono", "trim -6", "dim and trim -6", "plain"]
    check(names == want, "each setting changes the sound as named, in order (Sub and Small speaker: mono, filtered)", names)
    # Sub only and Small speaker: two filtered mono stretches, sub keeps mostly the 220 Hz, small mostly the 1000 Hz
    def goertzel(y, f):
        w = 2 * math.pi * f / SR; c = 2 * math.cos(w); s1 = s2 = 0
        for v in y: s1, s2 = v + c * s1 - s2, s1
        return math.sqrt(max(0, s1 * s1 + s2 * s2 - c * s1 * s2)) / len(y) * 2
    fm = [s for s in steady if s[0] == "filtered mono"]
    if fm:
        st0 = fm[0][2]; ln = fm[0][1] * W
        a = L[st0 + W:st0 + ln // 2 - W]; b = L[st0 + ln // 2 + 2 * W:st0 + ln - W]
        sub = (goertzel(a, 220), goertzel(a, 1000)); small = (goertzel(b, 220), goertzel(b, 1000))
        check(sub[0] > 3 * sub[1] and sub[0] > .002 and small[1] > 3 * small[0] and small[1] > .05,
              "Sub only keeps the low tone, Small speaker the 1 kHz tone (both audible)", {"sub": [round(x, 4) for x in sub], "small": [round(x, 4) for x in small]})
    if steady and steady[0][0] == "plain" and steady[-1][0] == "plain":
        i0 = steady[-1][2] + 4 * W   # past the tail of the trim's glide back to none
        same = all(abs(L[i0 + k] - .8 * Lin[i0 - off + k]) < 2e-7 and abs(R[i0 + k] - .8 * Rin[i0 - off + k]) < 2e-7 for k in range(8 * W))
        check(same, "plain again: the song as it is (the stage touches nothing)")
    toneStep = .8 * .3 * 2 * math.pi * 1000 / SR
    mx = max(max(abs(L[i] - L[i - 1]), abs(R[i] - R[i - 1])) for i in range(off + 1, min(len(L), off + n)))
    check(mx < toneStep * 1.2, "no click at any switch (the largest step is the tones' own)", {"maxStep": round(mx, 5), "toneStep": round(toneStep, 5)})
print("%d/%d" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
