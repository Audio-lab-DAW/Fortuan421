"""Task NB (alengine 0.79, QS2's 'NB needs'): instruments report for their displays (Instrument::drRead): the meter line
carries "di":{"<track id>":[n, v...]}. Any machine.

    python3 tools/native-lab/nb_instdr_check.py build/alengine build/albus [outdir]

A Quasar track playing two held notes, a Wavetable track (no report) and a bypassed Quasar, live on the null device.
Checks: 'caps' answers instDr; only the playing Quasar reports, under its track id; its report says 2 voices and a
peak above 0 while the notes sound; the window counts add up to 2048-frame windows; the device reports ("dr") are not
mixed in; after stop the reports stop; an export reports nothing.
"""
import json, os, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else sys.argv[1]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Base = g["Engine"]

class Engine(Base):
    def __init__(self):
        self.ev = []; super().__init__()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if m.get("ev") == "meters": self.ev.append((time.time(), m)); continue
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()

results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

SR = 48000; T = 8.0
def scene(path):
    notes = [{"s": 0, "l": 14, "p": 45, "v": .9}, {"s": 0, "l": 14, "p": 52, "v": .9}]
    def tr(nid, inst): return {"id": nid, "kind": "audio", "vol": .3, "pan": 0, "fx": [{"type": "comp", "id": "fx_" + nid, "p": {"threshold": -30}}] if nid == "q" else [],
                               "inst": inst, "clips": [{"s": 0, "l": 16, "off": 0, "notes": notes}]}
    nodes = [tr("q", {"preset": "quasar"}), tr("w", {"preset": "wtab"}), tr("b", {"preset": "quasar", "byp": True})]
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": int(T * SR), "nodes": nodes,
          "inputs": {"@master": [{"from": n["id"]} for n in nodes]}}
    json.dump(sc, open(path, "w"))

E = Engine(); time.sleep(.2)
caps = E.cmd(cmd="caps")
check(caps.get("ok") and caps.get("instDr") is True, "'caps' answers instDr (alengine 0.79)", caps)
check(caps.get("drMax") == 64, "'caps' answers drMax 64: display reports carry up to 64 numbers (alengine 0.81)", caps)
sp = os.path.join(out, "live.json"); scene(sp)
E.cmd(cmd="open", rate=SR, buffer=128); r = E.cmd(cmd="project", path=sp)
check(r.get("ok"), "the project loads", r)
t0 = time.time(); E.cmd(cmd="play", beat=0); time.sleep(4.2); t1 = time.time(); E.cmd(cmd="stop"); time.sleep(.6)
D = {}; R = {}; frames = 0
for t, m in E.ev:
    if 0.0 <= t - t0 <= 4.0:
        frames += m.get("n", 0)
        for k, v in (m.get("di") or {}).items(): D.setdefault(k, []).append(v)
        for k, v in (m.get("dr") or {}).items(): R.setdefault(k, []).append(v)
print("di ids", sorted(D), "dr ids", sorted(R), "frames", frames)
check(set(D) == {"q"}, "only the playing Quasar reports, under its track id (Wavetable has no report, the bypassed one says nothing)", sorted(D))
check("q" not in R and "fx_q" in R, "the instruments' reports stay out of 'dr' (the track's Compressor still reports there)", sorted(R))
got = sum(v[0] for v in D.get("q", [])); want = frames / 2048
check(want > 0 and abs(got - want) <= .12 * want + 2, "%d windows in %.0f frames (2048-frame reports: %.1f)" % (got, frames, want), {"got": got, "want": want})
A = [v[1:] for v in D.get("q", [])]
check(A and all(len(a) >= 2 for a in A) and max(a[0] for a in A) == 2 and min(a[0] for a in A) >= 0 and 0 < max(a[1] for a in A) < 8,
      "the report (2 numbers, 14 since QS2 G4): 2 voices at most (the notes ring out on the default Fate), a peak above 0 while they sound", A[:3] + A[-2:])
check(max([v[0] for vs in D.values() for v in vs] or [0]) <= 16, "no entry says more than 16 windows")
time.sleep(.3); after = [m for t, m in E.ev if t > t1 + .4 and m.get("di")]
check(len(after) <= 2, "after stop the reports stop", len(after))
n0 = len(E.ev); bo = os.path.join(out, "b.wav")
r = E.cmd(timeout=120, cmd="bounce", scene=sp, out=bo, **{"from": 0}, to=3, tail=0, rate=SR, auto="[]")
time.sleep(.4)
check(r.get("ok") and not any(m.get("di") for t, m in E.ev[n0:]), "an export reports nothing", r)
E.cmd(cmd="quit")
print("nb_instdr_check: %d/%d" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
