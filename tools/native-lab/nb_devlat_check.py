"""task NB 0.91 (BH2 E3c's 'NB needs'): a built-in device whose latency follows a knob (Black Hole in White: the look-ahead is
Horizon) gets the playing project's delay compensation again, about a quarter second after the knob stops; no reload, the
sound goes on, the other tracks stay in time. Any machine; the engine on its null device.

    python3 tools/native-lab/nb_devlat_check.py build/alengine build/albus [outdir]
"""
import json, os, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Base = g["Engine"]

class Engine(Base):   # also keeps the 'devlatency' events
    def _read(self):
        self.evs = getattr(self, "evs", [])
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if m.get("ev") == "devlatency": self.evs.append((time.time(), m)); continue
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()

results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:300]), flush=True)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json")))
scene["frames"] = 48000 * 30
BH = dict(mass=60, depth=-90, sense=6, hold=20, tex=80, hor=180, plunge=70, edge=50, trig="Onsets", grain=32, q="Live", mix=100, level=0, pol="White")
pad = [n for n in scene["nodes"] if n["id"] == "pad"][0]
pad["fx"].append({"type": "bhole", "p": BH}); fxi = len(pad["fx"]) - 1
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))

E = Engine(); time.sleep(0.2)
E.evs = getattr(E, "evs", [])
check(E.cmd(cmd="open", rate=48000, buffer=128).get("ok"), "device opens (128 frames)")
a = E.cmd(cmd="project", path=sp)
lat0 = a.get("latencyFrames", -1)
check(a.get("ok") and lat0 >= 8640, "the song loads with Black Hole in White on the pad: the look-ahead (Horizon 180 ms = 8640 frames) is in the delay compensation", {"latencyFrames": lat0})
E.cmd(cmd="play", beat=0); time.sleep(0.8)
loads0 = E.cmd(cmd="status").get("projectLoads")

def knob(v, seq):
    return E.cmd(cmd="params", seq=seq, list=json.dumps([{"n": "pad", "k": "fx", "i": fxi, "p": {"hor": v}}]))

# a drag: 10 values in 0.5 s, ending at 100 ms; one new compensation after it stops, none while it moves
n0 = len(E.evs); t_end = None
for k, v in enumerate([170, 160, 150, 140, 130, 120, 115, 110, 105, 100]):
    knob(v, 10 + k); time.sleep(0.05)
t_end = time.time()
time.sleep(1.2)
evs = [m for (t, m) in E.evs[n0:]]
check(len(evs) == 1, "a knob drag gives ONE new delay compensation, after it stops", {"events": evs})
lat1 = evs[-1]["latencyFrames"] if evs else -1
check(lat1 == lat0 - 3840, "the new compensation follows Horizon 100 ms (3840 frames less)", {"before": lat0, "after": lat1})
check(evs and evs[-1].get("nodes", 0) >= 4, "the other tracks' delays changed with it (they stay in time with the pad)", evs[-1] if evs else None)
st = E.cmd(cmd="status")
check(st.get("projectLoads") == loads0, "no project reload", {"loads": [loads0, st.get("projectLoads")]})
f1 = st.get("projectQuanta", 0); time.sleep(0.3); f2 = E.cmd(cmd="status").get("projectQuanta", 0)
check(f2 > f1, "it keeps playing", {"frames": [f1, f2]})

# a knob that does not change the latency (Mix) gives none
n1 = len(E.evs)
E.cmd(cmd="params", seq=40, list=json.dumps([{"n": "pad", "k": "fx", "i": fxi, "p": {"mix": 80}}])); time.sleep(0.8)
check(len(E.evs) == n1, "a knob that keeps the latency gives no new compensation", {"events": [m for (t, m) in E.evs[n1:]]})

# Black: no look-ahead at all
E.cmd(cmd="params", seq=41, list=json.dumps([{"n": "pad", "k": "fx", "i": fxi, "p": {"pol": "Black"}}])); time.sleep(0.8)
evs = [m for (t, m) in E.evs[n1:]]
base = E.cmd(cmd="project", path=os.path.join(out, "song", "song.json")).get("latencyFrames", -2)   # the song without Black Hole
check(len(evs) == 1 and evs[-1]["latencyFrames"] == base, "Polarity Black drops the look-ahead from the compensation (back to the song's own)", {"events": evs, "song": base})

a = E.cmd(cmd="project", path=sp)
check(a.get("ok") and a.get("latencyFrames") == lat0, "a reload counts the knob's value from the file again", {"latencyFrames": a.get("latencyFrames")})
E.cmd(cmd="quit")
print("nb_devlat_check: " + ("PASS" if all(results) else "FAIL %d" % results.count(False)))
sys.exit(0 if all(results) else 1)
