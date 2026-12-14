"""Values by handle through the parameter table (task VE3 of the value engine, alengine 1.42). Any machine; the engine on its
null device.

    python3 tools/native-lab/nb_pv_check.py build/alengine build/albus [outdir]

'pmap' gives every parameter a handle, 'pv' then sends values by handle only; the audio thread that owns the track reads them
from a mailbox table at its next quantum (no lock, no allocation, no text there). Checks: every kind of handle (a volume, a
pan, an effect's knob, an instrument's knob, the master, a master effect, a send) reaches the sound in a few milliseconds
with no reload; handles that do not resolve are named; stale and unknown values are counted, never applied; 'ph' is stored;
a project load lets the table go; a ramped effect knob is taken in pieces; and THE SAME SONG WITH THE SAME VALUES, sent once
with 'params' and once with 'pv' (raw values, and through a scale map), plays sample for sample the same (no handle ramped
there: a ramp is four steps where 'params' makes one, so it is meant to differ).
"""
import json, os, statistics, struct, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())   # absolute: songs name their clips by full path
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]   # engine_project_test's helpers read argv when imported: import only the class
src = open(os.path.join(HERE, "engine_project_test.py")).read()
helpers = src[:src.index("results = []")]
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(helpers, "engine_project_test_helpers", "exec"), g)
Engine, wav_floats = g["Engine"], g["wav_floats"]

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json")))
scene["frames"] = 48000 * 30
# a return with a send from the pad, so a send's level is a handle too
scene["nodes"].append({"id": "ret", "kind": "return", "vol": 1, "pan": 0, "fx": []})
scene["inputs"]["@master"] = scene["inputs"].get("@master", []) + [{"from": "ret"}]
scene["inputs"]["ret"] = [{"from": "pad", "send": 0.2}]
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))

MAP = [round(1.5 * (i / 64.0) ** 2, 9) for i in range(65)]   # a volume's scale, sampled as the page samples a knob's
def map_at(v):
    x = max(0.0, min(1.0, v)) * 64; i = min(63, int(x)); return MAP[i] + (MAP[i + 1] - MAP[i]) * (x - i)
HANDLES = [{"h": 0, "n": "pad", "k": "vol"},
           {"h": 1, "n": "acid", "k": "pan"},
           {"h": 2, "n": "pad", "k": "fx", "i": 0, "key": "freq"},
           {"h": 3, "n": "acid", "k": "inst", "key": "cut"},
           {"h": 4, "n": "@master", "k": "gain"},
           {"h": 5, "n": "@master", "k": "fx", "i": 0, "key": "ceil"},
           {"h": 6, "n": "ret", "k": "send", "from": "pad"},
           {"h": 7, "n": "bass", "k": "vol", "map": MAP},
           {"h": 8, "n": "acid", "k": "fx", "i": 0, "key": "feedback", "ramp": 1},
           {"h": 9, "n": "nosuch", "k": "vol"},
           {"h": 10, "n": "pad", "k": "fx", "i": 7, "key": "freq"},
           {"h": 11, "n": "pad", "k": "control", "key": "m1"},
           {"h": 12, "n": "ret", "k": "send", "from": "kick"}]
def F32(v): return struct.unpack("f", struct.pack("f", v))[0]   # the table keeps base as a 32-bit float
def ev(*t):   # the 'pv' command's list: h base raw, raw None = through the handle's map
    return " ".join("%d %r %s" % (h, b, "-" if raw is None else repr(raw)) for h, b, raw in t)

def engine(rec):
    for f in os.listdir(out):
        if f.startswith(os.path.basename(rec)): os.remove(os.path.join(out, f))
    g["REC"] = rec
    E = Engine(); time.sleep(0.2)
    return E
def pv(E):
    return E.cmd(cmd="status").get("pv", {})
def wait(E, f, ms=2000):
    t0 = time.perf_counter()
    while True:
        st = E.cmd(cmd="status")
        if f(st) or (time.perf_counter() - t0) * 1000 > ms: return st, (time.perf_counter() - t0) * 1000

# ---- part 0: the table alone under two reader threads, setNum and the ramp (native/tests/pv_stress.cpp; with ThreadSanitizer:
# g++ -std=c++17 -O1 -g -fsanitize=thread -ffp-contract=off -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include
#     -DLIBC_NAMESPACE=__llvm_libc_al native/tests/pv_stress.cpp -o pvstress_tsan -lpthread) ----
stress = os.path.join(os.path.dirname(os.path.abspath(exe)), "alpvstress")
if os.path.exists(stress):
    r = subprocess.run([stress, "2"], capture_output=True, text=True, timeout=120)
    bad = [l for l in r.stdout.splitlines() if l.startswith("FAIL")]
    check(r.returncode == 0 and not bad, "the table under two reader threads, setNum and the ramp (alpvstress)", (bad[:3] or r.stdout.splitlines()[-1:]))
else: check(False, "alpvstress is built next to the engine (cmake --build build --target alpvstress)")

# ---- part 1: every kind of handle, while the song plays ----
E = engine(os.path.join(out, "rec1.wav"))
check(E.cmd(cmd="open", rate=48000, buffer=128).get("ok"), "device opens (128 frames)")
check(E.cmd(cmd="project", path=sp).get("ok"), "the song loads")
st0 = E.cmd(cmd="status")
check(isinstance(st0.get("pv"), dict) and st0["pv"].get("handles") == 0 and st0["pv"].get("maps") == 0, "status has the pv counters; no table until a pmap arrives", st0.get("pv"))
a = E.cmd(cmd="pv", req=1, gen=1, e=ev((0, 0.5, 0.3)))
check(a.get("stale") and pv(E).get("stale") == 1 and pv(E).get("applied") == 0, "a value before any pmap is stale: counted, not applied", a)
E.cmd(cmd="play", beat=0); time.sleep(0.8)
a = E.cmd(cmd="pmap", gen=5, list=json.dumps(HANDLES))
check(a.get("ok") and a.get("gen") == 5 and a.get("handles") == 13 and a.get("resolved") == 10 and a.get("missing") == [9, 10, 12], "pmap resolves the handles (a control too, since task VE7) and names the ones it cannot", a)
loads0 = E.cmd(cmd="status").get("projectLoads")
cases = [("a track's volume", (0, 0.5, 0.3)), ("a track's pan", (1, 0.3, -0.4)), ("an effect's knob (the pad's Filter)", (2, 0.4, 900.0)),
         ("an instrument's knob (Acid cutoff)", (3, 0.3, 0.3)), ("the master volume", (4, 0.7, 0.7)), ("a master effect (the Limiter)", (5, 0.5, -1.5)),
         ("a send's level", (6, 0.5, 0.5)), ("a volume through its scale map", (7, 0.61, None))]
alls = []
for what, t in cases:
    ms_list = []; ok = True
    for k in range(10):
        b = round(min(1.0, t[1] + 0.01 * k), 6); raw = None if t[2] is None else t[2] * (1 + 0.01 * k)
        n0 = pv(E).get("applied", 0); t0 = time.perf_counter()
        E.p.stdin.write(json.dumps({"cmd": "pv", "gen": 5, "e": ev((t[0], b, raw))}) + "\n"); E.p.stdin.flush()   # fire and forget, as the page sends it
        st, _ = wait(E, lambda s: s.get("pv", {}).get("applied", 0) > n0)
        ms = (time.perf_counter() - t0) * 1000; ms_list.append(ms)
        ok = ok and st["pv"]["applied"] == n0 + 1 and st.get("projectLoads") == loads0
    alls += ms_list
    check(ok and max(ms_list) < 50, "pv: " + what + " reaches the sound without a reload", {"msMedian": round(statistics.median(ms_list), 2), "msMax": round(max(ms_list), 2)})
p0 = pv(E)
a = E.cmd(cmd="pv", req=2, gen=5, e=ev((0, 0.2, 0.2), (1, 0.5, 0.0), (9, 0.5, 1.0), (40, 0.5, 1.0), (6, 0.5, None)) + " 3 0.5 nan 2 x")
st, _ = wait(E, lambda s: s["pv"]["applied"] >= p0["applied"] + 2)
p1 = st["pv"]
check(a.get("values") == 2 and a.get("unknown") == 2 and a.get("bad") == 3 and p1["applied"] == p0["applied"] + 2 and p1["unknown"] == p0["unknown"] + 2,
      "one pv with several values: the good ones applied, unknown handles and unreadable values counted", {"answer": a, "pv": p1})
a = E.cmd(cmd="pv", req=3, gen=4, e=ev((0, 0.9, 0.9))); time.sleep(0.1); p2 = pv(E)
check(a.get("stale") and p2["stale"] == p1["stale"] + 1 and p2["applied"] == p1["applied"], "a value of another generation is stale: counted, not applied", a)
a1 = E.cmd(cmd="ph", req=4, gen=5, h=2, on=1); h1 = pv(E).get("held"); a2 = E.cmd(cmd="ph", req=5, gen=5, h=2, on=0); h2 = pv(E).get("held"); a3 = E.cmd(cmd="ph", req=6, gen=5, h=9, on=1)
check(a1.get("ok") and h1 == 1 and a2.get("ok") and h2 == 0 and a3.get("unknown"), "ph: the hand takes and lets go of a parameter (stored for the value law)", {"held": [h1, h2]})
# a ramped effect knob: taken with the block, in pieces
r0 = pv(E).get("ramps", 0)
for k in range(8):
    E.p.stdin.write(json.dumps({"cmd": "pv", "gen": 5, "e": ev((8, 0.5, 20.0 + 8 * k))}) + "\n"); E.p.stdin.flush(); time.sleep(0.03)
st, _ = wait(E, lambda s: s["pv"].get("ramps", 0) >= r0 + 8, 500)
check(st["pv"].get("ramps", 0) >= r0 + 6, "a ramped effect knob (the Delay's feedback) goes in with its block, in steps", {"ramps": st["pv"].get("ramps", 0) - r0})
# the two buffers (task NB H26): the pad on the live path, the others rendered ahead on the playback thread; each thread takes
# the values of its own tracks, the master the device's thread
E.cmd(cmd="stop"); time.sleep(0.2)
t = E.cmd(cmd="twobuf", on=True, aheadMs=40, live=json.dumps(["pad"]))
E.cmd(cmd="play", beat=0); time.sleep(0.6)
tb = E.cmd(cmd="status").get("twoBuf", {})
n0 = pv(E)["applied"]; sent = 0
for k in range(40):
    E.p.stdin.write(json.dumps({"cmd": "pv", "gen": 5, "e": ev((0, 0.5, 0.3 + 0.002 * k), (2, 0.4, 900.0 + k), (1, 0.3, -0.4 + 0.01 * k), (3, 0.3, 0.3 + 0.005 * k), (4, 0.7, 0.7), (6, 0.5, 0.4))}) + "\n"); E.p.stdin.flush(); sent += 6
    time.sleep(0.005)
time.sleep(0.3)
last = ev((0, 0.5, 0.3), (2, 0.4, 900.0), (1, 0.3, -0.4), (3, 0.3, 0.3), (4, 0.7, 0.7), (6, 0.5, 0.5))
n1 = pv(E)["applied"]; E.cmd(cmd="pv", req=9, gen=5, e=last)
st, ms = wait(E, lambda s: s["pv"]["applied"] >= n1 + 6, 1000)
check(t.get("ok") and tb.get("state") == "run" and st["pv"]["applied"] == n1 + 6 and n1 > n0 and n1 - n0 <= sent,
      "two buffers: the live path and the playback path each take their own tracks' values (the last one always lands)", {"state": tb.get("state"), "sent": sent, "taken": n1 - n0, "lastSixMs": round(ms, 1)})
E.cmd(cmd="stop"); time.sleep(0.2); E.cmd(cmd="twobuf", on=False); E.cmd(cmd="play", beat=0); time.sleep(0.3)
# the old command still works beside the table
a = E.cmd(cmd="params", seq=1, list=json.dumps([{"n": "pad", "k": "vol", "v": 0.25}]))
st, _ = wait(E, lambda s: s.get("paramsDone", 0) >= 1)
check(a.get("ok") and a.get("queued") == 1 and st.get("paramsDone", 0) >= 1, "'params' still works beside the table", a)
b0 = E.cmd(cmd="status").get("beat", 0); time.sleep(0.4); st = E.cmd(cmd="status")
check(st.get("beat", 0) > b0 and st.get("protect", {}).get("nonFinite", 1) == 0, "it keeps playing through the changes, no NaN", {"beat": [b0, st.get("beat")]})
check(st["pv"].get("slow", 9) <= 1, "values go in where the number is kept (at most the instrument's first number takes the old way)", {"slow": st["pv"].get("slow")})
# a second map replaces the first; a project load lets every table go
a = E.cmd(cmd="pmap", gen=6, list=json.dumps(HANDLES[:3]))
s6 = E.cmd(cmd="pv", req=7, gen=5, e=ev((0, 0.5, 0.3)))
check(a.get("ok") and a.get("handles") == 3 and s6.get("stale") and pv(E).get("gen") == 6, "a new pmap replaces the table; the old generation's values are stale", a)
check(E.cmd(cmd="project", path=sp).get("ok") and pv(E).get("handles") == 0 and E.cmd(cmd="pv", req=8, gen=6, e=ev((0, 0.5, 0.3))).get("stale"), "a project load lets the table go (the editor sends pmap with the project)", pv(E))
E.cmd(cmd="stop"); E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)

# ---- part 2: the same values by 'params' and by 'pv': the same samples ----
VALS = [(0, 0.5, 0.31), (1, 0.3, -0.4), (2, 0.4, 900.0), (3, 0.3, 0.3), (4, 0.7, 0.7), (5, 0.5, -1.5), (6, 0.5, 0.45), (7, 0.61, None), (8, 0.5, 55.0)]
PAR = [{"n": "pad", "k": "vol", "v": 0.31}, {"n": "acid", "k": "pan", "v": -0.4}, {"n": "pad", "k": "fx", "i": 0, "p": {"freq": 900.0}},
       {"n": "acid", "k": "inst", "p": {"cut": 0.3}}, {"n": "@master", "k": "gain", "v": 0.7}, {"n": "@master", "k": "fx", "i": 0, "p": {"ceil": -1.5}},
       {"n": "ret", "k": "send", "from": "pad", "v": 0.45}, {"n": "bass", "k": "vol", "v": map_at(F32(0.61))}, {"n": "acid", "k": "fx", "i": 0, "p": {"feedback": 55.0}}]
def play(name, how):
    rec = os.path.join(out, name + ".wav")
    E = engine(rec)
    ok = E.cmd(cmd="open", rate=48000, buffer=128).get("ok") and E.cmd(cmd="project", path=sp).get("ok")
    time.sleep(0.2)
    if how == "params":
        a = E.cmd(cmd="params", seq=1, list=json.dumps(PAR)); st, _ = wait(E, lambda s: s.get("paramsDone", 0) >= 1)
        ok = ok and a.get("ok") and a.get("queued") == len(PAR) and st.get("paramsDone", 0) >= 1
    elif how == "pv":
        a = E.cmd(cmd="pmap", gen=1, list=json.dumps([dict(h, ramp=0) for h in HANDLES])); b = E.cmd(cmd="pv", req=1, gen=1, e=ev(*VALS)); st, _ = wait(E, lambda s: s["pv"]["applied"] >= len(VALS))
        ok = ok and a.get("ok") and b.get("values") == len(VALS) and st["pv"]["applied"] == len(VALS)
    time.sleep(0.2)
    E.cmd(cmd="play", beat=0); time.sleep(2.2); E.cmd(cmd="stop"); time.sleep(0.2)
    E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    x = wav_floats(rec) if os.path.exists(rec) else []
    i0 = next((i for i, v in enumerate(x) if v != 0), None)
    return ok, (x[i0 - (i0 % 2):] if i0 is not None else [])
def same(a, b, n=48000 * 2 * 3 // 2):
    if len(a) < n or len(b) < n: return False, {"frames": [len(a) // 2, len(b) // 2]}
    d = max(abs(a[i] - b[i]) for i in range(n))
    return d == 0, {"framesCompared": n // 2, "maxDiff": d, "peak": round(max(abs(v) for v in a[:n]), 4)}
okA, A = play("null-params", "params"); okA2, A2 = play("null-params2", "params"); okB, B = play("null-pv", "pv"); okC, C = play("null-plain", "none")
check(okA and okA2 and okB and okC, "the three ways load and take their values (stopped, before Play)")
s0, x0 = same(A, A2); check(s0, "'params' twice: the same samples (the check's own ground)", x0)
s1, x1 = same(A, B); check(s1, "the same values by 'pv' (raw, and through a map) and by 'params': sample for sample the same", x1)
s2, x2 = same(A, C); check(not s2 and len(C) > 0, "and they differ from the song without the values (the values are heard)", x2)
summary = {"pvMsMedian": round(statistics.median(alls), 2), "pvMsMax": round(max(alls), 2), "quantumMs": round(128 / 48, 2), "note": "the time includes the status polls that watch for it"}
print(json.dumps(summary))
print(json.dumps({"passed": sum(1 for x in results if x[0]), "of": len(results)}))
sys.exit(0 if all(x[0] for x in results) else 1)
