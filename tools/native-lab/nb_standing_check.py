"""Task OVS (14 Dec 2026, bench B1 on Ilja's Intel MacBook: +308 overloads after Stop, 8.7 ms per 5.3 ms block, then the shell's
watchdog killed 421Thalamus three times and gave up). Any machine; the engine on its null device, its output recorded.

    python3 tools/native-lab/nb_standing_check.py build/alengine build/albus [outdir]

A heavy song (the test song six times over: 30 tracks, an EQ, a compressor and on half of them a reverb), Dual buffer on at 256.
Checks:
  1. a key while the song stands renders only that track and what it feeds (status standing.nodesAvg), and costs well under
     half of the old whole-graph render (the same run with AL_OVS_OFF=1);
  2. the key sounds either way, as loud (the test song alone, where both ways keep up; recordings aligned at the first sound);
  3. 'ping' is answered at once, also while a project loads (before the load's own answer), with the device's callbacks.
"""
import copy, json, os, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats, REC = g["Engine"], g["wav_floats"], g["REC"]

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
base = json.load(open(os.path.join(out, "song", "song.json")))
sc = copy.deepcopy(base); sc["nodes"] = []; sc["inputs"] = {"@master": []}
for k in range(6):
    for n in base["nodes"]:
        m = copy.deepcopy(n); m["id"] = n["id"] + str(k)
        for f in m["fx"]:
            if f["type"] == "duck": f["p"]["src"] = "kick" + str(k)
        m["fx"] += [{"type": "eq", "p": {}}, {"type": "comp", "p": {}}] + ([{"type": "reverb", "p": {}}] if k % 2 == 0 else [])
        sc["nodes"].append(m); sc["inputs"]["@master"].append({"from": m["id"]})
sc["frames"] = 48000 * 60
sp = os.path.join(out, "heavy.json"); json.dump(sc, open(sp, "w"))
lp = os.path.join(out, "light.json"); json.dump(base, open(lp, "w"))   # the test song alone: both ways keep up on any machine
N = len(sc["nodes"])

SR, BUF = 48000, 256
def run(off, sp, ping=False, key="pad0"):
    for f in os.listdir(out):
        if f.startswith("rec.wav"): os.remove(os.path.join(out, f))
    if off: os.environ["AL_OVS_OFF"] = "1"
    else: os.environ.pop("AL_OVS_OFF", None)
    E = Engine(); time.sleep(0.2)
    o = {"open": E.cmd(cmd="open", rate=SR, buffer=BUF).get("ok"), "load": E.cmd(cmd="project", path=sp, timeout=60).get("ok"),
         "twobuf": E.cmd(cmd="twobuf", on=True, aheadMs=40).get("ok")}
    time.sleep(0.5); E.cmd(cmd="reset")
    E.cmd(cmd="live", n=key, t="on", p=60, v=0.8, req=1); time.sleep(0.4); E.cmd(cmd="live", n=key, t="off", p=60, req=2); time.sleep(1.6)
    o["st"] = E.cmd(cmd="status")
    if ping:   # 3. ping, alone and while a project loads
        t = time.time(); p1 = E.cmd(cmd="ping", req=7); o["pingMs"] = (time.time() - t) * 1000; o["ping"] = p1
        with E.cv: n0 = len(E.answers)
        E.p.stdin.write(json.dumps({"cmd": "project", "path": sp, "req": 8}) + "\n"); E.p.stdin.write(json.dumps({"cmd": "ping", "req": 9}) + "\n"); E.p.stdin.flush()
        t = time.time()
        while time.time() - t < 60:
            with E.cv:
                got = [a.get("re") for a in E.answers[n0:]]
            if "project" in got and "ping" in got: break
            time.sleep(0.01)
        with E.cv: o["order"] = [a.get("re") for a in E.answers[n0:] if a.get("re") in ("project", "ping")]; o["busyPing"] = next((a for a in E.answers[n0:] if a.get("re") == "ping"), {})
    E.cmd(cmd="quit"); time.sleep(0.5)
    o["rec"] = wav_floats(REC) if os.path.exists(REC) else []
    return o

a, b = run(False, sp, True), run(True, sp)
la, lb = run(False, lp, key="pad"), run(True, lp, key="pad")   # the sound: on the light song (on the heavy one the old way overloads, the null device then drops time)
check(a["open"] and a["load"] and a["twobuf"] and b["load"], "the heavy song loads with Dual buffer on (%d tracks)" % N)
sa, sb = a["st"], b["st"]
std = sa.get("standing", {})
check(std.get("quanta", 0) > 100 and 0 < std.get("nodesAvg", 99) <= 3, "a key while stopped renders only its track (and the master's inputs it feeds)", std)
ca, cb = sa.get("renderAvgMicroseconds", 0), sb.get("renderAvgMicroseconds", 1)
check(ca < cb * 0.5, "it costs well under half of rendering every node (AL_OVS_OFF=1)", {"us": ca, "offUs": cb, "overloads": sa.get("overloads"), "offOverloads": sb.get("overloads")})
def first(x, th=1e-4):
    for i in range(0, len(x), 2):
        if abs(x[i]) > th or abs(x[i + 1]) > th: return i // 2
    return -1
fa, fb = first(la["rec"]), first(lb["rec"])
check(fa >= 0 and fb >= 0, "the key sounds in both runs", {"first": [fa, fb]})
if fa >= 0 and fb >= 0:   # the key's timing follows the real clock (and the pad's free-running motion), so the level is compared, not the bits
    import math
    L = int(SR * 0.3)   # the held part of the key (it is let go 0.4 s after it is sent)
    def rms(x, f): seg = x[2 * f:2 * (f + L)]; return math.sqrt(sum(v * v for v in seg) / max(1, len(seg)))
    ra, rb = rms(la["rec"], fa), rms(lb["rec"], fb)
    db = 20 * math.log10(max(ra, 1e-9) / max(rb, 1e-9))
    check(abs(db) < 0.5, "the key is as loud as with the whole-graph render (0.3 s from the first sound)", {"dB": round(db, 3), "rms": [ra, rb]})
p = a.get("ping", {})
check(p.get("ok") and p.get("callbacks", 0) > 0 and "inCbMs" in p and p.get("stuck") is False and a["pingMs"] < 200, "ping answers at once with the device's callbacks", {"ms": round(a["pingMs"], 1), "ping": p})
check(a.get("order", [])[:1] == ["ping"], "ping is answered before a project load that was sent first", {"order": a.get("order"), "ping": a.get("busyPing")})
bad = [w for ok, w in results if not ok]
print("%d/%d checks passed" % (len(results) - len(bad), len(results)))
sys.exit(1 if bad else 0)
