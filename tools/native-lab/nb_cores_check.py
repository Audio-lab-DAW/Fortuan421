"""The song on several processor cores (engine/mix/node_pool.h). Any machine; the engine on its null device.

    python3 tools/native-lab/nb_cores_check.py build/alengine build/albus [outdir]

Checks:
  an export of a song with 48 tracks gives the same bytes on 1, 2, 3 and 4 threads; the playback path gives the device the
  same sound, sample for sample, with "Processing threads" at 1, 2 and 4; the setting is kept, and changing it while the
  song plays goes on playing; a song that is too much for one core has fewer gaps on more (only with 4 cores or more,
  and only when this machine is slow enough to make the gaps); a gap names the track that costs the most.
"""
import copy, json, os, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
wav_floats = g["wav_floats"]
SLOW = float(os.environ.get("AL_TEST_SLOW", "1"))

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

class Engine(g["Engine"]):
    def __init__(self, name):
        self.rec = os.path.join(out, name + ".wav")
        if os.path.exists(self.rec): os.remove(self.rec)
        g["REC"] = self.rec; self.events = []
        super().__init__()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if "ev" in m:
                if m["ev"] == "dropout": self.events.append(m)
                continue
            with self.cv: self.answers.append(m); self.cv.notify_all()
    def two(self): return self.cmd(cmd="status").get("twoBuf", {})
    def end(self):
        self.cmd(cmd="close"); self.cmd(cmd="quit"); self.p.wait(20)
        return wav_floats(self.rec)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
base = json.load(open(os.path.join(out, "song", "song.json")))

def big(times, secs):
    """the song `times` times over: every copy with its own tracks, sidechains and returns, all into the one master"""
    ids = {n["id"] for n in base["nodes"]}
    s = copy.deepcopy(base); s["nodes"] = []; s["inputs"] = {"@master": []}; s["frames"] = int(48000 * secs)
    def ren(v, k):
        if isinstance(v, dict): return {(a + "_" + str(k) if a in ids else a): (ren(b, k) if a not in ("kind", "type", "inst") else b) for a, b in v.items()}
        if isinstance(v, list): return [ren(x, k) for x in v]
        return v + "_" + str(k) if isinstance(v, str) and v in ids else v
    for k in range(times):
        s["nodes"] += [ren(n, k) for n in base["nodes"]]
        for to, fr in base["inputs"].items():
            fr = ren(fr, k)
            if to == "@master":
                for f in fr: f["gain"] = f.get("gain", 1) / times
                s["inputs"]["@master"] += fr
            else: s["inputs"][to + "_" + str(k)] = fr
    return s

def write(name, s):
    p = os.path.join(out, name + ".json"); json.dump(s, open(p, "w")); return p

# exports
want = 48 // len(base["nodes"]) + 1
p48 = write("big", big(want, 6))
files, took = {}, {}
for n in (1, 2, 3, 4):
    w = os.path.join(out, "x%d.wav" % n); t = time.time()
    r = subprocess.run([albus, p48, w, "--threads", str(n)], capture_output=True, text=True); took[n] = round(time.time() - t, 2)
    files[n] = open(w, "rb").read() if r.returncode == 0 else r.stderr[-300:]
check(isinstance(files[1], bytes) and all(files[n] == files[1] for n in files), "an export of %d tracks is the same file on 1, 2, 3 and 4 threads" % (want * len(base["nodes"])), {"seconds": took})

# playback
ps = write("play", big(10, 6)); rw = os.path.join(out, "ref.wav"); subprocess.run([albus, ps, rw], check=True, capture_output=True); ref = wav_floats(rw)
def first(x): return next((i for i in range(0, len(x), 2) if x[i] or x[i + 1]), None)
for n in (1, 2, 4):
    E = Engine("p%d" % n); E.cmd(cmd="open", rate=48000, buffer=128)
    a = E.cmd(cmd="twobuf", threads=n); b = E.cmd(cmd="project", path=ps); c = E.cmd(cmd="twobuf", on=True, aheadMs=100)
    E.cmd(cmd="play", beat=0, inMs=100); time.sleep(3 * SLOW); t = E.two(); late = t.get("late"); E.cmd(cmd="stop"); time.sleep(0.2); rec = E.end()
    check(a.get("ok") and b.get("ok") and c.get("ok") and t.get("threads") == n, "Processing threads %d: set before the song, kept" % n, {"threads": t.get("threads"), "used": t.get("threadsUsed"), "work": t.get("work")})
    i, j = first(rec), first(ref); m = min(len(ref) - j, len(rec) - i, 2 * 48000 * 2)
    bad = next((k for k in range(m) if rec[i + k] != ref[j + k]), None)
    check(m > 48000 and (bad is None or late), "Processing threads %d: the device got the export's sound, sample for sample" % n, {"compared": m, "firstDifference": bad, "late": late})

# changed while it plays
E = Engine("change"); E.cmd(cmd="open", rate=48000, buffer=128); E.cmd(cmd="project", path=ps); E.cmd(cmd="twobuf", on=True, aheadMs=100); E.cmd(cmd="play", beat=0, inMs=50); time.sleep(1)
seen = []
for n in (4, 1, 3, 0):
    E.cmd(cmd="twobuf", threads=n); time.sleep(0.4 * SLOW); t = E.two(); seen.append((n, t.get("threads"), t.get("state"), t.get("quanta")))
auto = t.get("threadsAuto"); E.end()
check([s[1] for s in seen] == [4, 1, 3, auto] and all(s[2] == "run" for s in seen), "changing the setting while the song plays: it goes on", seen)

# a gap says which track costs the most: one track with many reverbs, the others light
hv = big(1, 60); heavy = hv["nodes"][0]
fx = next(f for n in base["nodes"] for f in n.get("fx", []) if f)
one = next((f for n in base["nodes"] for f in n.get("fx", []) if f.get("type") == "reverb"), fx); light = heavy.get("fx", [])
count = int(os.environ.get("AL_HEAVY", "600"))
for _ in range(5):   # a quick machine plays the first try without a gap: twice as many until there is one
    heavy["fx"] = light + [copy.deepcopy(one) for _ in range(count)]
    ph = write("heavy", hv)
    E = Engine("gap"); E.cmd(cmd="open", rate=48000, buffer=128); E.cmd(cmd="meters", on=True); E.cmd(cmd="project", path=ph); E.cmd(cmd="twobuf", on=True, aheadMs=20); E.cmd(cmd="play", beat=0, inMs=50); time.sleep(3 * SLOW)
    t = E.two(); E.cmd(cmd="stop"); ev = E.events[:]; E.end()
    if t.get("late", 0) > 0: break
    count *= 2
check(t.get("late", 0) > 0 and ev and ev[-1]["track"] == heavy["id"] and ev[-1]["share"] > 50, "a gap names the track that costs the most", {"want": heavy["id"], "late": t.get("late"), "devices": count, "events": ev[-2:], "n": len(ev)})
check(len(ev) <= 3 * SLOW * 2 + 2, "gaps are told at most twice a second", len(ev))

# too much for one core
cores = os.cpu_count() or 1
def load(times, n):
    p = write("load", big(times, 60)); E = Engine("load"); E.cmd(cmd="open", rate=48000, buffer=128); E.cmd(cmd="project", path=p); E.cmd(cmd="twobuf", on=True, aheadMs=40, threads=n)
    E.cmd(cmd="play", beat=0, inMs=50); time.sleep(3); t = E.two(); E.cmd(cmd="stop"); E.end(); return t
if cores >= 4 and SLOW == 1:
    t = load(8, 1); times = max(8, int(8 * 1.6 / max(0.02, t["work"])))
    if times <= 200:
        one, more = load(times, 1), load(times, 3)
        check(one["late"] > 0 and more["late"] < one["late"] / 2, "%d copies are too much for one core and play on three" % times, {"one": [one["late"], one["work"], one["state"], one["quanta"]], "three": [more["late"], more["work"], more["threadsUsed"]]})
    else: print("note this machine is too quick for the too-heavy song (%d copies)" % times)

bad = [w for ok, w in results if not ok]
print("PASS" if not bad else "FAIL: " + "; ".join(bad)); sys.exit(1 if bad else 0)
