"""Task NP 23 (lane V, alengine 0.77): live MPE in 421Thalamus. Any machine; the engine on its null device, its output
recorded (AL_NULL_RECORD), one engine run per case.

    python3 tools/native-lab/np_mpe_check.py build/alengine build/albus [outdir]

Checks: 'caps' answers mpe; a held MPE note bent +12 semitones climbs an octave; with two fingers down, bending one leaves the
other's pitch alone; pressure lowers that note's level (pressure squared) without a click; a track without live lanes
("npmpe") still plays the note on its own instrument (no bend); more fingers than lanes all sound and all end; Panic ends
them; bad messages are refused; a scene with live lanes renders bit for bit like one without (idle lanes cost nothing);
no NaN, no overload.
"""
import json, math, os, shutil, struct, subprocess, sys, tempfile, time
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats, REC = g["Engine"], g["wav_floats"], g["REC"]
SR, BUF = 48000, 128

results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:300]), flush=True)

def scene(lanes, frames=SR * 30, slide=None):
    n = {"id": "t", "kind": "midi", "inst": {"preset": "analog"}, "clips": [], "vol": .8, "pan": 0, "fx": []}
    if lanes: n["npmpe"] = lanes
    if slide: n["slide"] = slide
    return {"sr": SR, "quantum": 128, "bpm": 120, "frames": frames, "master": .8, "masterFx": [], "nodes": [n], "inputs": {"@master": [{"from": "t"}]}}

def run(name, lanes, steps, slide=None):
    """steps: [(seconds to wait before, message dict)]; returns the recorded left channel (numpy) from the first sound"""
    sp = os.path.join(out, name + ".json"); json.dump(scene(lanes, slide=slide), open(sp, "w"))
    if os.path.exists(REC): os.remove(REC)
    E = Engine(); time.sleep(0.2)
    ok = E.cmd(cmd="open", rate=SR, buffer=BUF).get("ok") and E.cmd(cmd="project", path=sp).get("ok")
    if not ok: check(False, name + ": the engine opens and loads"); E.cmd(cmd="quit"); return None, E
    time.sleep(0.4)
    for wait, m in steps:
        time.sleep(wait)
        if m.get("cmd") in ("mpe", "live"):   # fire and forget, as the page sends them
            E.p.stdin.write(json.dumps(m) + "\n"); E.p.stdin.flush()
        else: E.answers_last = E.cmd(**m)
    time.sleep(0.3)
    E.cmd(cmd="quit"); time.sleep(0.5)
    rec = wav_floats(REC) if os.path.exists(REC) else []
    shutil.copy(REC, os.path.join(out, name + ".wav")) if os.path.exists(REC) else None
    x = np.array(rec[0::2], dtype=np.float64)
    allf = np.array(rec, dtype=np.float64)
    check(len(x) > SR and np.all(np.isfinite(allf)) and np.max(np.abs(allf)) <= 1.0, name + ": recorded, no NaN, no overload",
          {"frames": len(x), "peak": float(np.max(np.abs(allf))) if len(allf) else None})
    on = np.argmax(np.abs(x) > 1e-3) if np.any(np.abs(x) > 1e-3) else None
    return (x[on:] if on is not None else None), E

def seg(x, a, b): return x[int(a * SR):int(b * SR)]
def rms(v): return float(np.sqrt(np.mean(v * v))) if len(v) else 0.0
def pitch(v, lo=60, hi=500):   # normalised autocorrelation, 40 ms
    w = int(.04 * SR); a0, a1 = int(SR / hi), int(SR / lo); s = v[:w + a1 + 2]
    if len(s) < w + a1 + 2: return 0.0
    sc = np.array([np.dot(s[:w], s[l:l + w]) / math.sqrt(np.dot(s[l:l + w], s[l:l + w]) + 1e-12) for l in range(a0, a1 + 2)])
    k = int(np.argmax(sc[1:-1])) + 1; y0, y1, y2 = sc[k - 1], sc[k], sc[k + 1]; den = y0 - 2 * y1 + y2
    d = .5 * (y0 - y2) / den if abs(den) > 1e-12 else 0
    return SR / (a0 + k + d)
def mag(v, f):   # level of one frequency (Hann window), dB
    w = np.hanning(len(v)); sp = np.abs(np.fft.rfft(v * w)); fr = np.fft.rfftfreq(len(v), 1 / SR)
    i = int(np.argmin(np.abs(fr - f))); return 20 * math.log10(float(np.max(sp[max(0, i - 2):i + 3])) + 1e-12)
def st(f, f0): return 12 * math.log2(max(f, 1e-6) / f0)

A2, E3 = 110.0, 440 * 2 ** ((52 - 69) / 12)
# caps and refusals
E = Engine(); time.sleep(0.2); E.cmd(cmd="open", rate=SR, buffer=BUF)
caps = E.cmd(cmd="caps"); check(caps.get("ok") and caps.get("mpe") is True, "'caps' answers mpe (alengine 0.77)", caps)
b1 = E.cmd(cmd="mpe", n="t", t="wiggle", c=1, req=1); check(not b1.get("ok"), "an unknown kind is refused", b1)
b2 = E.cmd(cmd="mpe", n="t", t="on", c=16, p=60, req=2); check(not b2.get("ok"), "a channel past 15 is refused", b2)
b3 = E.cmd(cmd="mpe", n="t", t="on", c=1, p=60, req=3); check(b3.get("ok"), "a good one is taken (with req)", b3)
n0 = len(E.answers); E.p.stdin.write(json.dumps({"cmd": "mpe", "n": "t", "t": "off", "c": 1}) + "\n"); E.p.stdin.flush()
E.cmd(cmd="status"); check(not any(a.get("re") == "mpe" for a in E.answers[n0:]), "no answer without req (fire and forget)")
E.cmd(cmd="quit"); time.sleep(0.4)

M = lambda t, c, p=0, v=0: {"cmd": "mpe", "n": "t", "t": t, "c": c, "p": p, "v": v}
# 1. one finger bent an octave
x, _ = run("bend", 4, [(0, M("on", 1, 45, .8)), (.7, M("bend", 1, 0, 12)), (.7, M("off", 1, 45))])
if x is not None:
    f1, f2 = pitch(seg(x, .25, .6)), pitch(seg(x, 1.0, 1.3))
    check(abs(st(f1, A2)) < .3, "the MPE note plays its pitch (A2)", {"hz": round(f1, 2)})
    check(abs(st(f2, A2) - 12) < .3, "bend +12 on its channel: an octave up", {"hz": round(f2, 2)})
    check(rms(seg(x, 2.4, 2.8)) < 1e-3, "its key-up ends it", {"rms": rms(seg(x, 2.4, 2.8))})
# 2. two fingers, only one bends
x, _ = run("two", 4, [(0, M("on", 1, 45, .8)), (0, M("on", 2, 52, .8)), (.7, M("bend", 1, 0, 12)), (.7, M("off", 1, 45)), (0, M("off", 2, 52))])
if x is not None:
    pre, post = seg(x, .2, .6), seg(x, .95, 1.35)
    d110, dE = mag(post, A2) - mag(pre, A2), mag(post, E3) - mag(pre, E3)
    check(d110 < -15, "the bent finger leaves A2", {"dB": round(d110, 1)})
    check(abs(dE) < 3, "the other finger's E3 stays where it was", {"dB": round(dE, 1)})
# 3. pressure: quieter by pressure squared, no click
x, _ = run("press", 4, [(0, M("on", 1, 45, .8)), (0, M("press", 1, 0, 1)), (.7, M("press", 1, 0, .25)), (.7, M("off", 1, 45))])
if x is not None:
    r1, r2 = rms(seg(x, .25, .6)), rms(seg(x, 1.0, 1.3)); db = 20 * math.log10(max(r2, 1e-9) / max(r1, 1e-9))
    check(-28 < db < -20, "pressure 0.25: about 24 dB quieter (0.25 squared)", {"dB": round(db, 1)})
    body = seg(x, .55, 1.0); dx = np.abs(np.diff(body)); steady = np.abs(np.diff(seg(x, .25, .6)))
    check(float(np.max(dx)) <= float(np.max(steady)) * 1.25 + 1e-6, "no click when the pressure changes", {"maxStep": float(np.max(dx)), "steady": float(np.max(steady))})
# 3b. the slide on the pad: a dial of its note alone, no click; two fingers, one slides
S = {"k": "cutoff", "a": 1, "lo": 80, "hi": 18000, "log": True}
x, _ = run("slide", 4, [(0, M("on", 1, 45, .8)), (0, M("on", 2, 52, .8)), (.7, M("slide", 1, 0, 0)), (.7, M("off", 1, 45)), (0, M("off", 2, 52))], S)
if x is not None:
    pre, post = seg(x, .2, .6), seg(x, .95, 1.35)
    d1, d2 = mag(post, A2 * 8) - mag(pre, A2 * 8), mag(post, E3 * 5) - mag(pre, E3 * 5)
    check(d1 < -12, "a finger at the foot of its pad: its note gets dark", {"dB": round(d1, 1)})
    check(abs(d2) < 1.5, "the other finger's note stays as bright", {"dB": round(d2, 1)})
    body = seg(x, .55, 1.0); check(float(np.max(np.abs(np.diff(body)))) <= float(np.max(np.abs(np.diff(pre)))) * 1.25 + 1e-6, "no click when it slides")
# 4. no live lanes: the track's own instrument plays it, without bend
x, _ = run("nolanes", 0, [(0, M("on", 1, 45, .8)), (.7, M("bend", 1, 0, 12)), (.7, M("off", 1, 45))])
if x is not None:
    f2 = pitch(seg(x, 1.0, 1.3))
    check(rms(seg(x, .25, .6)) > 1e-3, "without lanes the note still sounds", {"rms": rms(seg(x, .25, .6))})
    check(abs(st(f2, A2)) < .3, "without lanes the bend is not applied (no other note moves)", {"hz": round(f2, 2)})
    check(rms(seg(x, 2.4, 2.8)) < 1e-3, "and its key-up ends it", {"rms": rms(seg(x, 2.4, 2.8))})
# 5. more fingers than lanes: all sound, all end; then Panic
x, _ = run("many", 2, [(0, M("on", 1, 45, .7)), (0, M("on", 2, 49, .7)), (0, M("on", 3, 52, .7)), (.7, M("off", 1, 45)), (0, M("off", 2, 49)), (0, M("off", 3, 52)),
                       (1.5, M("on", 4, 57, .7)), (.5, {"cmd": "live", "n": "t", "t": "panic"})])
if x is not None:
    pre = seg(x, .2, .6)
    lv = [mag(pre, 440 * 2 ** ((p - 69) / 12)) - mag(pre, 70.0) for p in (45, 49, 52)]
    check(min(lv) > 15, "three fingers on two lanes: all three sound", {"dBoverFloor": [round(v, 1) for v in lv]})
    check(rms(seg(x, 1.6, 2.0)) < 1e-3, "all three end", {"rms": rms(seg(x, 1.6, 2.0))})
    check(rms(seg(x, 2.4, 2.6)) > 1e-3 and rms(seg(x, 3.4, 3.8)) < 1e-3, "Panic ends a held MPE note", {"held": rms(seg(x, 2.4, 2.6)), "after": rms(seg(x, 3.4, 3.8))})
# 6. idle lanes: bit for bit (offline render)
outs = []
for k, lanes in (("plain", 0), ("lanes", 4)):
    sc = scene(lanes, SR * 4); sc["nodes"][0]["clips"] = [{"s": 0, "l": 4, "off": 0, "notes": [{"p": 45, "s": 0, "l": 2, "v": .8}, {"p": 52, "s": 1, "l": 2, "v": .8}]}]
    sp = os.path.join(out, "bit-" + k + ".json"); json.dump(sc, open(sp, "w")); w = os.path.join(out, "bit-" + k + ".wav")
    r = subprocess.run([albus, sp, w], capture_output=True, text=True); outs.append(open(w, "rb").read() if r.returncode == 0 else b"")
check(outs[0] and outs[0] == outs[1], "a song with live lanes and no MPE playing renders bit for bit like one without")

print("\n%d/%d checks passed" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
