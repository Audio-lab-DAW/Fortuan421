"""task NP 25 (lane V, alengine 0.89): the Voice device's Live button in 421Thalamus. 'vxin' is 'monitor' that also takes mode
"add": the input times gain is added to the track's own sound before its chain, on audio and instrument tracks alike.

    python3 tools/native-lab/np_voicein_check.py build/alengine build/albus [outdir]

The null device's input is a 220 Hz sine (AL_NULL_INPUT_TONE, -12 dBFS); the output is recorded (REC). Checks: 'caps' says
voiceIn; plain 'monitor' skips "add" (unchanged); before, the tracks are silent; a Voice (Pitch +7) on an audio track turns
the live input into 329.6 Hz (a fifth up; +12 on a pure sine cancels in PSOLA, so +7) (the feature changes the sound), not silent, no NaN, a sane level; a plain track with gain 0.5 adds
exactly half the input; a Sing Synth track in mode "add" hears the raw input and its own tracker does NOT get it (no saw
overtones); after an empty list everything falls silent; no click when the input comes in (a 64-frame fade).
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
VX = {"preset": "vxsyn", "ks": "minor", "kr": 9, "rt": 0, "lat": "fast", "w1": "saw", "cut": 3000, "rev": 0, "dly": 0}
VOICE = {"type": "voice", "id": "v1", "p": {"ch": "none", "corr": 0, "spd": 40, "pitch": 7, "fm": 0, "nv": 1, "spr": 0, "det": 0, "fsp": 0, "wd": 80, "dbl": 0, "mix": 100, "tune": 0, "harm": "uni", "keep": True, "key": 0, "scaleN": "chrom", "rg": "n"}}
def scene(path):
    ms = {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": SR * 120,
          "nodes": [{"id": "vox", "kind": "audio", "vol": 1, "pan": 0, "fx": [dict(VOICE)]},
                    {"id": "plain", "kind": "audio", "vol": 1, "pan": 0, "fx": []},
                    {"id": "sing", "kind": "midi", "inst": dict(VX), "clips": [], "vol": 1, "pan": 0, "fx": []}],
          "inputs": {"@master": [{"from": "vox"}, {"from": "plain"}, {"from": "sing"}]}}
    json.dump(ms, open(path, "w"))

def run(tracks_in, name):
    rec = os.path.join(out, name + ".wav"); g["REC"] = rec
    sp = os.path.join(out, name + ".json"); scene(sp)
    E = Engine(); time.sleep(0.2)
    E.cmd(cmd="open", rate=SR, buffer=128); t0 = time.time(); E.cmd(cmd="project", path=sp)
    caps = E.cmd(cmd="caps"); marks = {}
    def phase(n, secs=1.4):
        a = time.time() - t0; time.sleep(secs); marks[n] = (a + 0.4, time.time() - t0 - 0.15)
    r_mon = E.cmd(cmd="monitor", tracks=json.dumps(tracks_in))   # plain 'monitor': "add" is skipped
    phase("before")
    r_in = E.cmd(cmd="vxin", tracks=json.dumps(tracks_in)); t_on = time.time() - t0
    phase("on", 1.8)
    r_off = E.cmd(cmd="vxin", tracks="[]")
    time.sleep(0.4); phase("after", 1.0)
    E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    x = wav_floats(rec) if os.path.exists(rec) else []
    return caps, r_mon, r_in, r_off, marks, list(x[0::2]), t_on

def seg(x, a, b): return x[int(a * SR):int(b * SR)]
def peak(v): return max((abs(s) for s in v), default=-1)
def goertzel(v, hz):
    if len(v) < 4800: return -1
    c = 2 * math.cos(2 * math.pi * hz / SR); s0 = s1 = 0.0
    for s in v: s0, s1 = s + c * s0 - s1, s0
    return math.sqrt(max(0.0, s0 * s0 + s1 * s1 - c * s0 * s1)) * 2 / len(v)
def jump(v): return max((abs(v[i] - v[i - 1]) for i in range(1, len(v))), default=-1)

os.environ["AL_NULL_INPUT_TONE"] = "220"
caps, r_mon, r_in, r_off, mk, x, t_on = run([{"id": "vox", "ch": [0], "mode": "add", "gain": 1}], "voicein1")
_, _, r_in2, _, mk2, x2, t_on2 = run([{"id": "plain", "ch": [0], "mode": "add", "gain": 0.5}], "voicein2")
_, _, r_in3, _, mk3, x3, _ = run([{"id": "sing", "ch": [0], "mode": "add", "gain": 1}], "voicein3")
os.environ.pop("AL_NULL_INPUT_TONE", None)

check(caps.get("ok") and caps.get("voiceIn") is True, "'caps' answers voiceIn (alengine 0.89)", caps)
check(r_mon.get("ok") and r_mon.get("monitoring") == 0, "plain 'monitor' skips mode \"add\" (its message is unchanged)", r_mon)
check(r_in.get("ok") and r_in.get("monitoring") == 1 and r_off.get("ok"), "'vxin' takes the track in mode \"add\"", r_in)
b, on, af = seg(x, *mk["before"]), seg(x, *mk["on"]), seg(x, *mk["after"])
check(len(x) > SR * 3 and all(s == s and abs(s) < 4 for s in x + x2 + x3), "the recordings are there, no NaN, no runaway", {"secs": round(len(x) / SR, 2)})
check(0 <= peak(b) < 1e-5, "before 'vxin' the Voice track is silent", {"peak": peak(b)})
pk = peak(on); f5, f220 = goertzel(on, 220 * 2 ** (7 / 12)), goertzel(on, 220)
check(0.03 < pk < 1.2, "with the input added the Voice plays at a sane level", {"peak": round(pk, 4)})
check(f5 > 0.03 and f5 > 3 * f220, "the Voice (Pitch +7) turns the live 220 Hz into 329.6 Hz: the device changes the sound", {"329.6": round(f5, 4), "220": round(f220, 4)})
check(0 <= peak(af) < 1e-3, "after an empty list the Voice track falls silent", {"peak": peak(af)})
on2 = seg(x2, *mk2["on"]); a2 = goertzel(on2, 220)
check(r_in2.get("monitoring") == 1 and abs(a2 - 0.125) < 0.012 and goertzel(on2, 440) < 0.002, "a plain track with gain 0.5 adds exactly half the input (-18 dBFS sine)", {"220": round(a2, 4)})
st = next((i for i, s in enumerate(x2) if abs(s) > 1e-4 and i > int(t_on2 * SR) - SR), -1)
head = jump(x2[max(0, st - 64):st + 256]) if st >= 0 else -1; held = jump(on2)
check(st >= 0 and 0 < head <= held * 1.05, "the input comes in without a click (64-frame fade: no step bigger than the held sine's)", {"onset step": round(head, 5), "held step": round(held, 5)})
on3 = seg(x3, *mk3["on"]); a3 = goertzel(on3, 220); h3 = goertzel(on3, 440)
check(r_in3.get("monitoring") == 1 and abs(a3 - 0.25) < 0.03 and h3 < 0.002, "a Sing Synth in mode \"add\" hears the raw input; its own tracker does not get it (no saw overtone)", {"220": round(a3, 4), "440": round(h3, 4)})
bad = [w for ok, w in results if not ok]
print(json.dumps({"checks": len(results), "failed": bad}))
sys.exit(1 if bad else 0)
