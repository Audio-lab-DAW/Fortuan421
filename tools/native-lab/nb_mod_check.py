"""Envelope and Sidechain modulators, and modulators on a knob without a lane (22 Dec 2026, Fortuan Native). Any machine; the
engine on its null device.

    python3 tools/native-lab/nb_mod_check.py build/alengine build/albus [outdir]

An 'auto' entry with "b" (the knob's own value) needs no points. Checks: a volume without a lane follows its LFO around "b" in an
export; an Envelope follows the clip's notes (attack, decay, sustain, release) sample for sample with the formula, to a quantum's
glide; a Sidechain on another track ducks only while that track sounds; 'autobase' moves the base live; a send can carry the
modulators of its sending track; played live the Envelope makes the same sound as the export.
"""
import json, math, os, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
REC = os.path.join(out, "rec.wav")
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats = g["Engine"], g["wav_floats"]

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json")))
BPM = scene["bpm"]; FPB = 48000 * 60 / BPM; Q = 128; SR = 48000

def save(name, vols):
    s = json.loads(json.dumps(scene))
    for n in s["nodes"]: n["vol"] = vols.get(n["id"], 0)
    s["masterFx"] = []; s["master"] = 1; s["frames"] = int(FPB * 8)
    p = os.path.join(out, name + ".json"); json.dump(s, open(p, "w")); return p, s
pp, pad = save("pad", {"pad": 1})
node = next(n for n in pad["nodes"] if n["id"] == "pad")
print("nodes", [n["id"] for n in pad["nodes"]])

E = Engine(); time.sleep(0.2)
E.cmd(cmd="open", rate=48000, buffer=128)
def bounce(p, lanes, name):
    o = os.path.join(out, name + ".wav")
    a = E.cmd(timeout=120, cmd="bounce", scene=p, out=o, **{"from": 0, "to": 7}, auto=json.dumps(lanes))
    return a, (wav_floats(o)[0::2] if a.get("ok") and os.path.exists(o) else [])
check(E.cmd(cmd="project", path=pp).get("ok"), "the pad loads")
a, ref = bounce(pp, [], "ref")
check(a.get("ok") and max(map(abs, ref)) > 0.05, "the reference renders", {"frames": len(ref)})
lat = a.get("latencyFrames", 0)
def gains(L, base=None): return [(i, L[i] / ref[i]) for i in range(min(len(ref), len(L))) if abs(ref[i]) > 0.02]

# 1 no lane, only the knob's own value and an LFO
lfo = {"t": 0, "sh": 0, "per": 1, "amt": 1, "d": 0.4, "rt": 0}
a, L = bounce(pp, [{"n": "pad", "k": "vol", "pts": [], "b": 0.5, "map": [0, 1], "mods": [lfo]}], "base")
G = [x for x in gains(L) if x[0] > Q * 8]
err = [min(abs(v - (0.5 + 0.4 * math.sin(2 * math.pi * (i + k * lat) / FPB))) for k in (0, 1, -1)) for i, v in G]
check(a.get("ok") and not a.get("autoMissing") and err and max(err) < 0.4 * 2 * math.pi * (Q + lat) / FPB + 0.003, "a knob without a lane follows its LFO around its own value", {"worst": round(max(err), 4) if err else None, "points": len(err)})

# 2 an Envelope: the clips' notes
ons = []
for c in node.get("clips", []):
    for n in c.get("notes", []):
        s = c["s"] + n["s"] - c.get("off", 0)
        if c["s"] - 1e-9 <= s < c["s"] + c["l"]: ons.append((s, min(s + n["l"], c["s"] + c["l"])))
ons.sort()
def env(at, dc, su, rl, frames):
    """the engine's quantum by quantum value"""
    v, stg, gate, o = 0.0, 0, -1, []
    dt = 1000.0 * Q / SR; N = [(round(s * FPB), round(e * FPB)) for s, e in ons]
    for q in range(0, frames, Q):
        new = [x for x in N if q <= x[0] < q + Q]
        for x in new: gate = max(gate, x[1])
        if new: stg = 1
        elif not q < gate and 1 <= stg <= 3: stg = 4
        if stg == 1:
            v += dt / at
            if v >= 1: v, stg = 1, 2
        elif stg == 2:
            v -= (1 - su) * dt / dc
            if v <= su: v, stg = su, 3
        elif stg == 3: v = su
        elif stg == 4: v *= math.exp(-3 * dt / rl)
        else: v = 0
        o.append(v)
    return o
em = {"t": "env", "a": 100, "dc": 200, "su": 0.5, "rl": 150, "amt": 1, "d": 0.9, "on": "pad"}
a, LE = bounce(pp, [{"n": "pad", "k": "vol", "pts": [], "b": 0.05, "map": [0, 1], "mods": [em]}], "env")
W = env(100, 200, 0.5, 150, len(ref) + Q)
G = [x for x in gains(LE) if x[0] > Q * 4]
err = [min(abs(v - (0.05 + 0.9 * W[j])) for j in range(max(0, i // Q - 2), min(len(W), i // Q + 2))) for i, v in G]
check(a.get("ok") and not a.get("autoMissing") and err and sorted(err)[int(len(err) * .99)] < 0.03, "the Envelope opens the volume on the pad's notes", {"p99": round(sorted(err)[int(len(err) * .99)], 4) if err else None, "notes": len(ons), "answer": a.get("autoMissing")})
check(G and max(v for _, v in G) > 0.85 and min(v for _, v in G) < 0.3, "from its rest to the top of its attack", {"max": round(max(v for _, v in G), 3), "min": round(min(v for _, v in G), 3)})

# 3 a Sidechain: the pad ducks under another track (the sum minus that track alone)
other = next((i for i in ("kick", "drums", "drum", "bass", "lead", "keys") if any(n["id"] == i and n.get("clips") for n in scene["nodes"])), next(n["id"] for n in scene["nodes"] if n["id"] != "pad" and n.get("clips")))
p2, _ = save("two", {"pad": 1, other: 1}); p3, _ = save("one", {other: 1})
_, K = bounce(p3, [], "key")
sd = {"t": "side", "src": other, "th": -40, "at": 5, "rl": 60, "inv": 1, "amt": 1, "d": 1.0, "on": "pad"}
a, B = bounce(p2, [{"n": "pad", "k": "vol", "pts": [], "b": 1, "map": [0, 1], "mods": [sd]}], "side")
D = [x - y for x, y in zip(B, K)]
def rms(X, i, n=960): return math.sqrt(sum(x * x for x in X[i:i + n]) / n)
loud, quiet = [], []
for i in range(4800, min(len(D), len(ref)) - 960, 960):
    p = rms(ref, i)
    if p < 0.01: continue
    k = max(rms(K, j) for j in range(max(0, i - 9600), i + 1, 960))
    (loud if rms(K, i) > 0.08 and rms(K, i - 960) > 0.08 else quiet if k < 0.001 else []).append(rms(D, i) / p)
check(a.get("ok") and not a.get("autoMissing") and loud and sorted(loud)[len(loud) // 2] < 0.6, "the Sidechain ducks the pad while " + other + " sounds", {"median gain": round(sorted(loud)[len(loud) // 2], 3) if loud else None, "n": len(loud), "missing": a.get("autoMissing")})
if quiet: check(sorted(quiet)[len(quiet) // 2] > 0.95, "and leaves it alone while " + other + " is silent", {"median gain": round(sorted(quiet)[len(quiet) // 2], 3), "n": len(quiet)})
a = E.cmd(cmd="auto", list=json.dumps([{"n": "pad", "k": "vol", "pts": [], "b": 1, "map": [0, 1], "mods": [dict(sd, src="nobody")]}]))
check(a.get("ok") and len(a.get("missing", [])) == 1, "a Sidechain from a track that is not there is named", a)

# 4 a send carries its track's modulators
conn = next(((n["id"], i["from"]) for n in scene["nodes"] for i in n.get("in", []) if "send" in i), None)
if conn:
    a = E.cmd(cmd="auto", list=json.dumps([{"n": conn[0], "k": "send", "from": conn[1], "pts": [], "b": 0.2, "mods": [dict(em, on=conn[1]), dict(lfo, on=conn[1], rt=1)]}]))
    check(a.get("ok") and a.get("lanes") == 1 and not a.get("missing"), "a send is moved by an Envelope and a Note LFO of the sending track", a)

# 5 live: the same Envelope, and the hand on the modulated knob
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
if os.path.exists(REC): os.remove(REC)
E = Engine(); time.sleep(0.2)
E.cmd(cmd="open", rate=48000, buffer=128); E.cmd(cmd="project", path=pp)
a = E.cmd(cmd="auto", list=json.dumps([{"n": "pad", "k": "vol", "pts": [], "b": 0.05, "map": [0, 1], "mods": [em]}]))
E.cmd(cmd="reset"); E.cmd(cmd="play", beat=0); time.sleep(4 * 60 / BPM)
E.cmd(timeout=0.1, cmd="autobase", n="pad", k="vol", b=0.0)   # answers only a line with "req"
time.sleep(1.5 * 60 / BPM); E.cmd(cmd="stop"); time.sleep(0.2); st = E.cmd(cmd="status")
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
rec = wav_floats(REC)[0::2] if os.path.exists(REC) else []
s0 = next((i for i, x in enumerate(rec) if x != 0), 0); r0 = next((i for i, x in enumerate(LE) if x != 0), 0)
n = int(FPB * 3.5); diff = [abs(rec[s0 + i] - LE[r0 + i]) for i in range(n)] if len(rec) > s0 + n else []
check(diff and max(diff) < 0.02, "played live the Envelope makes the sound of the export", {"worst": round(max(diff), 5) if diff else None})
late = [(rec[s0 + i], LE[r0 + i], ref[r0 + i]) for i in range(int(FPB * 4.4), int(FPB * 5.2)) if s0 + i < len(rec) and abs(ref[r0 + i]) > .02]
dg = sorted((y - x) / z for x, y, z in late)
check(dg and abs(dg[len(dg) // 2] - 0.05) < 0.01, "the hand's value is the new middle (0.05 lower)", {"median": round(dg[len(dg) // 2], 4) if dg else None})
check(st.get("protect", {}).get("nonFinite", 1) == 0, "no NaN", st.get("protect"))
print(json.dumps({"passed": sum(1 for x in results if x[0]), "of": len(results)}))
sys.exit(0 if all(x[0] for x in results) else 1)
