"""task SNG3 (alengine 1.54): the Sing device in 421Thalamus. A monitored instrument track whose chain holds an on Sing device
('sing') hands its input to Sing's front (Cortex tracker + the page's note finder in C++), whose notes play the track's instrument.

    python3 tools/native-lab/sng3_sing_check.py build/alengine build/albus [outdir]

The null device's input is a 220 Hz sine (AL_NULL_INPUT_TONE, -12 dBFS = A3); the output is recorded. Checks: 'caps' says sing;
before monitoring the track is silent; with 'monitor' In it plays A3 (220 Hz, not a semitone off); Octave +1 plays A4 (440 Hz);
after an empty 'monitor' list it falls silent (the note ends); a Sing device that is off plays nothing; the raw voice is not heard
on the instrument track (only the instrument).
"""
import json, math, os, sys, tempfile, time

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
base = {"resp": "fast", "key": "free", "range": "mid", "glide": 0, "oct": 0, "gate": -48, "vel": 100, "rel": 60}
caps, r_in, mk, x = run({"type": "sing", "id": "sg1", "p": dict(base)}, "sing1")
_, _, mk2, x2 = run({"type": "sing", "id": "sg2", "p": dict(base, oct=1)}, "sing2")
_, _, mk3, x3 = run({"type": "sing", "id": "sg3", "on": False, "p": dict(base)}, "sing3")
os.environ.pop("AL_NULL_INPUT_TONE", None)

check(caps.get("ok") and caps.get("sing") is True, "'caps' answers sing (alengine 1.54)", caps)
check(r_in.get("ok"), "'monitor' takes the Sing track", r_in)
b, on, af = seg(x, *mk["before"]), seg(x, *mk["on"]), seg(x, *mk["after"])
check(len(x) > SR * 3 and all(s == s and abs(s) < 4 for s in x), "the recording is there, no NaN, no runaway", {"secs": round(len(x) / SR, 2)})
check(0 <= peak(b) < 1e-5, "before monitoring the track is silent", {"peak": peak(b)})
pk = peak(on)
check(0.01 < pk < 1.5, "with the input monitored the instrument plays at a sane level", {"peak": round(pk, 4)})
f220, f233, f208 = goertzel(on, 220), goertzel(on, 233.08), goertzel(on, 207.65)
check(f220 > 0.002 and f220 > 4 * max(f233, f208), "it plays the sung pitch (A3 = 220 Hz), not a semitone off", {"220": round(f220, 4), "233": round(f233, 4), "208": round(f208, 4)})
check(0 <= peak(af) < 1e-3, "after monitoring stops the note ends and the track falls silent", {"peak": peak(af)})
on2 = seg(x2, *mk2["on"]); a440, a220 = goertzel(on2, 440), goertzel(on2, 220)
check(a440 > 0.002 and a440 > 2 * a220, "Octave +1 plays A4 (440 Hz)", {"440": round(a440, 4), "220": round(a220, 4)})
on3 = seg(x3, *mk3["on"])
check(0 <= peak(on3) < 1e-5, "a Sing device that is off plays nothing (and the raw voice is not heard on the instrument track)", {"peak": peak(on3)})
bad = [w for ok, w in results if not ok]
print(json.dumps({"checks": len(results), "failed": bad}))
sys.exit(1 if bad else 0)
