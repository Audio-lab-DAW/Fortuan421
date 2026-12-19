"""task SNG5 / SNG6 (alengine 1.62): Sing's harmony voices and Drums mode in 421Thalamus. The null device's 220 Hz input tone
   (A3) is "sung" into a monitored instrument track whose Sing has harmony on; the recording must hold the harmony notes the page's
   sg5Harm gives (A minor: third and fifth = C4 and E4; Chord lane with hc = F major: the next chord tones above A3 = C4 and F4) and
   Drums mode must play nothing.
    python3 tools/native-lab/sng8_sing_harmony_check.py build/alengine build/albus [outdir]"""
import os, sys, json, math, time, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats = g["Engine"], g["wav_floats"]

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

SR = 48000
def scene(path, sing):
    ms = {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": SR * 120,
          "nodes": [{"id": "s", "kind": "midi", "inst": {"preset": "pad"}, "clips": [], "vol": 1, "pan": 0, "fx": [sing]}],
          "inputs": {"@master": [{"from": "s"}]}}
    json.dump(ms, open(path, "w"))

def run(sing, name):
    rec = os.path.join(out, name + ".wav"); g["REC"] = rec
    sp = os.path.join(out, name + ".json"); scene(sp, sing)
    E = Engine(); time.sleep(0.2)
    E.cmd(cmd="open", rate=SR, buffer=128); t0 = time.time(); E.cmd(cmd="project", path=sp)
    caps = E.cmd(cmd="caps")
    marks = {}
    def phase(n, secs=1.4):
        a = time.time() - t0; time.sleep(secs); marks[n] = (a + 0.4, time.time() - t0 - 0.15)
    phase("before")
    r_in = E.cmd(cmd="monitor", tracks=json.dumps([{"id": "s", "ch": [0], "mode": "in"}]))
    phase("on")
    E.cmd(cmd="monitor", tracks="[]")
    time.sleep(1.5); phase("after", 1.0)   # the pad's release dies away first
    E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    x = wav_floats(rec) if os.path.exists(rec) else []
    return caps, r_in, marks, list(x[0::2])

def seg(x, a, b): return x[int(a * SR):int(b * SR)]
def peak(v): return max((abs(s) for s in v), default=-1)
def goertzel(v, hz):
    if len(v) < 4800: return -1
    c = 2 * math.cos(2 * math.pi * hz / SR); s0 = s1 = 0.0
    for s in v: s0, s1 = s + c * s0 - s1, s0
    return math.sqrt(max(0.0, s0 * s0 + s1 * s1 - c * s0 * s1)) * 2 / len(v)

os.environ["AL_NULL_INPUT_TONE"] = "220"
AMIN = sum(1 << pc for pc in [0, 2, 3, 5, 7, 8, 10])   # the scale from its root, as the page's km
FMAJ = sum(1 << pc for pc in [5, 9, 0])                  # pitch classes, as the page's hc
base = {"resp": "fast", "key": "free", "range": "mid", "glide": 0, "oct": 0, "gate": -48, "vel": 100, "rel": 60}
caps, r_in, mk, x = run({"type": "sing", "id": "h1", "p": dict(base, harm="35", hlev=100, km=AMIN, kr=9)}, "harm35")
_, _, mk2, x2 = run({"type": "sing", "id": "h2", "p": dict(base, harm="chord", hlev=100, km=AMIN, kr=9, hc=FMAJ, hcl="")}, "harmchord")
_, _, mk3, x3 = run({"type": "sing", "id": "h3", "p": dict(base, mode="drums")}, "drums")
_, _, mk4, x4 = run({"type": "sing", "id": "h4", "p": dict(base, harm="off")}, "off")
os.environ.pop("AL_NULL_INPUT_TONE", None)
hz = lambda m: 440 * 2 ** ((m - 69) / 12)
late = lambda mk: ((mk["on"][0] + mk["on"][1]) / 2, mk["on"][1])   # the pad swells in: measure the later half
check(caps.get("ok") and caps.get("singh") is True, "'caps' answers singh (alengine 1.62)", caps)
on = seg(x, *late(mk)); A, C, E, D = goertzel(on, hz(57)), goertzel(on, hz(60)), goertzel(on, hz(64)), goertzel(on, hz(62))
check(A > .002 and C > .002 and E > .002 and min(C, E) > 3 * D, "Third and fifth in A minor: A3 plays with C4 and E4 (not D4)", {"A3": round(A, 4), "C4": round(C, 4), "E4": round(E, 4), "D4": round(D, 4)})
check(0 <= peak(seg(x, *mk["after"])) < 1e-3, "monitoring off: the harmony ends with the note", {"peak": peak(seg(x, *mk["after"]))})
on2 = seg(x2, *late(mk2)); C2, F2, E2 = goertzel(on2, hz(60)), goertzel(on2, hz(65)), goertzel(on2, hz(64))
check(C2 > .002 and F2 > .002 and F2 > 3 * E2, "Chord lane (F major at the playhead): A3 plays with C4 and F4", {"C4": round(C2, 4), "F4": round(F2, 4), "E4": round(E2, 4)})
check(0 <= peak(seg(x3, *mk3["on"])) < 1e-5, "Drums mode: the engine's front plays nothing", {"peak": peak(seg(x3, *mk3["on"]))})
on4 = seg(x4, *late(mk4)); A4, C4 = goertzel(on4, hz(57)), goertzel(on4, hz(60))
check(A4 > .002 and A4 > 6 * C4, "Harmony off: only the sung note", {"A3": round(A4, 4), "C4": round(C4, 4)})
bad = [w for ok, w in results if not ok]
print(json.dumps({"checks": len(results), "failed": bad}))
sys.exit(1 if bad else 0)
