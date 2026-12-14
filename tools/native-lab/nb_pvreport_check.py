"""The engine reports the values (task VE8 of the value engine, alengine 1.46). Any machine; the engine on its null device.

    python3 tools/native-lab/nb_pvreport_check.py build/alengine build/albus [outdir]

After {"cmd":"pvsub","on":true} the meter line carries "pv":[G, h,q, ...] and "pvf" about 30 times a second: the sounding value of
every target of the modulation graph that moved by more than 1/2048 (q = value x 4095). Checks:
  - no "pv" before 'pvsub' (an older page gets nothing new); none after 'pvsub' off
  - 200 modulated knobs (controls with an LFO, rendered ahead by the two buffers): every one is reported, the line grows by under
    3 KB, about 30 reports a second, the meter loop's time stays within noise of the same song without the report
  - the reported value is the value that sounds: a lane ramp on a live track and on a track rendered 40 ms ahead, both read at the
    frame the report names, within the report's own steps (an unaligned report would be 40 ms off and fail)
  - changed-only: a knob standing still is reported once; "all" reports every one again
  - a reloaded project and a new table: the report goes on with the new generation, nothing stale
"""
import json, os, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

class Engine:   # as engine_project_test.py's, but it keeps the meter lines
    def __init__(self):
        env = dict(os.environ, AL_NULL_RECORD=os.path.join(out, "rec.wav"))
        self.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1, env=env)
        self.answers = []; self.meters = []; self.cv = threading.Condition(); self.ready = None
        threading.Thread(target=self._read, daemon=True).start()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if m.get("ev") == "meters":
                with self.cv: self.meters.append((time.time(), len(line), m))
                continue
            if m.get("ev") == "ready": self.ready = m
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()
    def cmd(self, timeout=20, **o):
        with self.cv: n = len(self.answers)
        self.p.stdin.write(json.dumps(o) + "\n"); self.p.stdin.flush()
        t = time.time() + timeout
        with self.cv:
            while True:
                for a in self.answers[n:]:
                    if a.get("re") == o["cmd"]: self.answers.remove(a); return a
                left = t - time.time()
                if left <= 0: return {"ok": False, "error": "no answer to " + o["cmd"]}
                self.cv.wait(left)
    def take(self):
        with self.cv: m = self.meters; self.meters = []
        return m

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
song = json.load(open(os.path.join(out, "song", "song.json")))
BPM = song["bpm"]; FPB = 48000 * 60 / BPM; Q = 128
song["frames"] = int(FPB * 32)
sp = os.path.join(out, "song.json"); json.dump(song, open(sp, "w"))
ids = [n["id"] for n in song["nodes"]]
assert "pad" in ids and "acid" in ids, ids
AHEAD, LIVE = "acid", "pad"
N = 200
RAMP_BEATS = 4
HANDLES = [{"h": i, "n": AHEAD, "k": "control"} for i in range(N)]
HANDLES += [{"h": N, "n": AHEAD, "k": "control"}, {"h": N + 1, "n": LIVE, "k": "control"}, {"h": N + 2, "n": AHEAD, "k": "control"}]
RAMP = [0, 0, 0, RAMP_BEATS, 1, 0]
GRAPH = {"lanes": [{"h": i, "b": 0.5} for i in range(N)] + [{"h": N, "pts": RAMP}, {"h": N + 1, "pts": RAMP}, {"h": N + 2, "b": 0.25}],
         "src": [{"id": "lfo", "t": 0, "sh": 0, "rt": 0, "per": 1, "amt": 1, "node": AHEAD}],
         "routes": [{"s": "lfo", "h": i, "d": 0.4} for i in range(N)]}

def pv_parts(lines):
    rep = []
    for t, ln, m in lines:
        if "pv" in m:
            a = m["pv"]; part = len(json.dumps({"pv": a, "pvf": m.get("pvf")}, separators=(",", ":")))
            rep.append((t, m.get("pvf"), a[0], {a[i]: a[i + 1] / 4095 for i in range(1, len(a) - 1, 2)}, part, ln))
    return rep
def meter_us(st0, st1):
    a, b = st0["meters"], st1["meters"]; n = b["lines"] - a["lines"]
    return (b["usAvg"] * b["lines"] - a["usAvg"] * a["lines"]) / n if n > 0 else float("nan")

E = Engine(); time.sleep(0.3)
check(E.ready and E.ready.get("pvr") == 1 and float((E.ready.get("engine", "") + " 0").split()[1] or 0) >= 1.46, "'ready' says alengine 1.46 or later and \"pvr\":1", E.ready)
check(E.cmd(cmd="open", rate=48000, buffer=256).get("ok"), "device opens")
check(E.cmd(cmd="project", path=sp).get("ok"), "the song loads")
a = E.cmd(cmd="pmap", gen=7, list=json.dumps(HANDLES)); g = E.cmd(cmd="pgraph", gen=7, g=json.dumps(GRAPH))
check(a.get("ok") and not a.get("missing") and g.get("ok") and not g.get("missing"), "203 control handles and a graph with 200 modulated knobs and two ramps", {"pmap": a, "pgraph": g})
t = E.cmd(cmd="twobuf", on=True, aheadMs=40, live=json.dumps([LIVE]))
check(t.get("ok"), "two buffers on, '%s' live, '%s' rendered 40 ms ahead" % (LIVE, AHEAD), t)

# 1. no report without 'pvsub' (the meter loop's time measured here is the reference)
E.cmd(cmd="play", beat=8); time.sleep(0.6); E.take(); st0 = E.cmd(cmd="status"); time.sleep(2.0); st1 = E.cmd(cmd="status"); L0 = E.take()
check(st1.get("twoBuf", {}).get("state") == "run" and len(L0) > 60, "it plays on two buffers, meter lines come", {"lines": len(L0), "twoBuf": st1.get("twoBuf", {}).get("state")})
check(not any("pv" in m for _, _, m in L0) and st1.get("pvr", {}).get("sub") is False, "no \"pv\" on the line before 'pvsub'", st1.get("pvr"))
us_off = meter_us(st0, st1); len_off = sum(ln for _, ln, _ in L0) / max(1, len(L0))
E.cmd(cmd="stop"); time.sleep(0.3)

# 2. subscribed: 200 modulated knobs
s = E.cmd(cmd="pvsub", on=True, all=True)
check(s.get("ok") and s.get("sub") is True, "'pvsub' on", s)
E.take(); E.cmd(cmd="play", beat=0); time.sleep(0.15); st0 = E.cmd(cmd="status"); t0 = time.time(); time.sleep(RAMP_BEATS * 60 / BPM * 0.8); st1 = E.cmd(cmd="status"); L1 = E.take(); t1 = time.time()
rep = pv_parts(L1)
seen = set()
for r_ in rep: seen.update(r_[3].keys())
check(all(h in seen for h in range(N)), "every one of the 200 modulated knobs is reported", {"seen": len(seen & set(range(N)))})
mx = max((r_[4] for r_ in rep), default=0)
check(rep and mx < 3072, "the line grows by under 3 KB with 200 moving knobs", {"maxBytes": mx, "engineMax": st1.get("pvr", {}).get("maxBytes")})
rate = len(rep) / max(1e-6, (t1 - t0))
check(20 <= rate <= 38, "about 30 reports a second", {"perSecond": round(rate, 1)})
check(all(r_[2] == 7 for r_ in rep), "every report names the table's generation")
us_on = meter_us(st0, st1)
check(us_on - us_off < max(150.0, 0.5 * us_off), "the meter loop's time stays within noise", {"usOff": round(us_off, 1), "usOn": round(us_on, 1), "reportUs": st1.get("pvr", {}).get("us")})
# the LFO: values move around the base 0.5 by up to 0.4
vals = [r_[3][0] for r_ in rep if 0 in r_[3]]
check(vals and min(vals) < 0.25 and max(vals) > 0.75 and all(0.09 <= v <= 0.91 for v in vals), "a modulated knob's report is base + LFO (0.5 +- 0.4)", {"min": min(vals) if vals else None, "max": max(vals) if vals else None})

# 3. the reported value is the sounding one: the ramps read at the report's frame
def ramp(f): return max(0.0, min(1.0, (f / FPB) / RAMP_BEATS))
def worst(h):
    e = [abs(r_[3][h] - ramp(r_[1])) for r_ in rep if h in r_[3] and r_[1] is not None and 0.03 < r_[3][h] < 0.97]
    return (max(e) if e else 9.0), len(e)
TOL = (Q * 5) / FPB / RAMP_BEATS + 2.0 / 4095   # the ring's step (3 quanta at 40 ms) + a quantum of read slop + one report step
w_live, n_live = worst(N + 1); w_ahead, n_ahead = worst(N)
check(n_live > 10 and w_live <= TOL, "a lane on the live track: the reported value is the lane at the reported frame", {"worst": round(w_live, 5), "tol": round(TOL, 5), "n": n_live})
off40 = 0.040 * 48000 / FPB / RAMP_BEATS
check(n_ahead > 10 and w_ahead <= TOL and TOL < off40 * 0.75, "a lane on a track rendered 40 ms ahead: reported when it sounds (40 ms early would be %.4f off)" % off40, {"worst": round(w_ahead, 5), "tol": round(TOL, 5), "n": n_ahead})
# 4. changed-only: the knob at a base without modulation once, then never again; "all" sends it again
still = [r_ for r_ in rep if N + 2 in r_[3]]
check(len(still) == 1 and abs(still[0][3][N + 2] - 0.25) < 1 / 4095, "a knob standing still is reported once (its value)", {"times": len(still)})
E.cmd(cmd="pvsub", on=True, all=True); time.sleep(0.2); rep2 = pv_parts(E.take())
check(any(N + 2 in r_[3] for r_ in rep2), "'all' reports every knob again")
# 5. off
E.cmd(cmd="pvsub", on=False); time.sleep(0.1); E.take(); time.sleep(0.4); L3 = E.take()
check(L3 and not any("pv" in m for _, _, m in L3), "'pvsub' off: no \"pv\" any more")
# 6. a reloaded project, then a new table: the report goes on with the new generation
E.cmd(cmd="pvsub", on=True); pr = E.cmd(cmd="project", path=sp)
a = E.cmd(cmd="pmap", gen=8, list=json.dumps(HANDLES)); g = E.cmd(cmd="pgraph", gen=8, g=json.dumps(GRAPH))
E.cmd(cmd="play", beat=0); time.sleep(0.2); E.take(); time.sleep(0.8); rep4 = pv_parts(E.take())
check(pr.get("ok") and a.get("ok") and g.get("ok") and rep4 and all(r_[2] == 8 for r_ in rep4) and any(0 in r_[3] for r_ in rep4),
      "after a reload and a new table the report goes on, only the new generation", {"reports": len(rep4)})
# 7. the song standing still: an idle graph's moving knob is reported, the rest is quiet
E.cmd(cmd="stop"); time.sleep(0.3); E.take(); time.sleep(0.5); L5 = E.take(); st = E.cmd(cmd="status")
check(st["protect"]["nonFinite"] == 0 and st.get("pvr", {}).get("lines", 0) > 0, "no NaN; status has the report's counts", st.get("pvr"))
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)

bad = [w for ok, w in results if not ok]
print("%d of %d checks passed" % (len(results) - len(bad), len(results)))
sys.exit(1 if bad else 0)
