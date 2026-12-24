"""Sing in 421Thalamus as the app uses it (instruments/sing_tell.h, instruments/vx_hits.h): what it hears comes back to the app,
   and its Drums mode plays the track's instrument with the Mouth Kit's ear.

    python3 tools/native-lab/sing_plays_check.py build/alengine build/albus [outdir]

Melody: the null device's 220 Hz input tone (A3) is "sung" into a track with a pad and Sing with harmony. The lines "vxp" must hold
the pitch, the note, its harmony and the level about 50 times a second, count one note, and end with a silent line when the input
stops listening. A Sing without a name ("tn") tells nothing. Drums: mouth sounds every 250 ms (AL_NULL_INPUT_HITS) with the built-in
examples must play the drum kit on time and be told as hits of this track; without an app's settings it stays silent; with
Loudness 0 every hit is as loud as the others."""
import json, os, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Base, wav_floats = g["Engine"], g["wav_floats"]

class Engine(Base):
    def __init__(self):
        self.ev = []; super().__init__()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if m.get("ev") in ("vxp", "vxk"): self.ev.append(m); continue
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

SR = 48000
SING = {"resp": "fast", "key": "free", "range": "mid", "glide": 0, "oct": 0, "gate": -48, "vel": 100, "rel": 60, "tn": "s"}
def run(name, inst, cfg=None, secs=1.6, **p):
    rec = os.path.join(out, name + ".wav"); g["REC"] = rec
    sp = os.path.join(out, name + ".json")
    json.dump({"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": SR * 120,
               "nodes": [{"id": "s", "kind": "midi", "inst": {"preset": inst}, "clips": [], "vol": 1, "pan": 0,
                          "fx": [{"type": "sing", "id": "x1", "p": dict(SING, **p)}]}],
               "inputs": {"@master": [{"from": "s"}]}}, open(sp, "w"))
    E = Engine(); time.sleep(0.2)
    E.cmd(cmd="open", rate=SR, buffer=128); t0 = time.time(); E.cmd(cmd="project", path=sp)
    if cfg is not None: E.cmd(cmd="vxk", track="s", cfg=json.dumps(cfg))
    time.sleep(0.4)
    E.cmd(cmd="monitor", tracks=json.dumps([{"id": "s", "ch": [0], "mode": "in"}])); on = time.time() - t0
    time.sleep(secs); off = time.time() - t0
    E.cmd(cmd="monitor", tracks="[]"); time.sleep(0.6)
    E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    return E.ev, list(wav_floats(rec)[0::2]) if os.path.exists(rec) else [], on, off
def seg(x, a, b): return x[int(a * SR):int(b * SR)]
def peak(v): return max((abs(s) for s in v), default=-1)

# ---- a melody
os.environ["AL_NULL_INPUT_TONE"] = "220"
AMIN = sum(1 << pc for pc in [0, 2, 3, 5, 7, 8, 10])
ev, x, on, off = run("sing_tells", "pad", harm="35", hlev=100, km=AMIN, kr=9)
sung = [m for m in ev if m["ev"] == "vxp" and m["c"] > 0]
check(35 <= len(sung) / 1.6 <= 70, "what it hears comes back about 50 times a second", {"lines": len(sung)})
check(sung and all(m["n"] == "s" and abs(m["r"] - 57) < .1 and m["c"] == 57 and m["h"] == [60, 64] and m["k"] == 1 and m["v"] > .2 and m["m"] > -40 for m in sung[1:]),
      "with the pitch, the note, its harmony, one note begun and the level", sung[1:3])
check(sung and max(m["ago"] for m in sung) < 60, "and soon", {"max ms": max((m["ago"] for m in sung), default=None)})
last = [m for m in ev if m["ev"] == "vxp"][-1:]
check(last and last[0]["c"] == 0 and last[0]["h"] == [] and last[0]["m"] <= -119, "the last line is silent", last)
ev, _, _, _ = run("sing_no_name", "pad", secs=.8, tn="")
check(not ev, "without a name it tells nothing", {"lines": len(ev)})
os.environ.pop("AL_NULL_INPUT_TONE")

# ---- Drums
os.environ["AL_NULL_INPUT_HITS"] = "250"
CFG = {"thr": -48, "D": 20, "teach": 0, "play": 1, "lo": -42, "hi": -12, "def": [0, 1, 2, 3], "ex": []}
ev, x, on, off = run("sing_drums", "drums", CFG, secs=3.2, mode="drums")
hits = [m for m in ev if m["ev"] == "vxk" and "cls" in m]
check(len(hits) >= 9 and all(m["n"] == "s" and m["played"] is True for m in hits), "Drums: every mouth sound is a hit of this track", {"pads": [m["cls"] for m in hits]})
check(len({m["cls"] for m in hits}) >= 2, "a boom and a ts are not the same pad", sorted({m["cls"] for m in hits}))
check(0.03 < peak(seg(x, on + .2, off)) < 1.5 and all(s == s for s in x), "the drum kit of the track plays them", {"peak": round(peak(seg(x, on + .2, off)), 3)})
i, end, onsets, gate = int((on + .1) * SR), int(off * SR), [], .01
while i < min(end, len(x)):
    if abs(x[i]) > gate: onsets.append(i); i += int(.2 * SR)
    else: i += 1
check(len(onsets) >= 9, "one sound for every hit", {"gaps": [round((b - a) / SR, 3) for a, b in zip(onsets, onsets[1:])]})
check(not [m for m in ev if m["ev"] == "vxp" and m["c"]], "and no melody beside them")
ev2, x2, on2, off2 = run("sing_drums_quiet", "drums", None, mode="drums")
check(peak(x2) < 1e-5, "without the app's settings Drums plays nothing", {"peak": peak(x2)})
ev3, x3, on3, off3 = run("sing_drums_even", "drums", CFG, secs=3.2, mode="drums", vel=0)
def tops(x, on, off):   # the loudest sample of every hit of the same sound (three in turn)
    o, i = [], int((on + .1) * SR)
    while i < min(int(off * SR), len(x)):
        if abs(x[i]) > gate: o.append(peak(x[i:i + int(.15 * SR)])); i += int(.2 * SR)
        else: i += 1
    return o
check(len(tops(x3, on3, off3)) >= 9 and peak(x3) > peak(x) * .8, "Loudness 0 plays them all the same", {"peaks": [round(t, 2) for t in tops(x3, on3, off3)]})
os.environ.pop("AL_NULL_INPUT_HITS")

bad = [w for ok, w in results if not ok]
print(json.dumps({"checks": len(results), "failed": bad}))
sys.exit(1 if bad else 0)
