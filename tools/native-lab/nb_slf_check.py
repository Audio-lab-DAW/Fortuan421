"""Smooth LFOs in the engine (task SLF, alengine 1.38, Ilja 10 Dec 2026: "let's have smooth LFOs"). Any machine; the engine on
its null device.

    python3 tools/native-lab/nb_slf_check.py build/alengine build/albus [outdir]

An 'auto' lane can carry "mods" (the page's LFO, Random and Steps modulators that move that knob). Checks, on the pad alone:
an export with a sine LFO on the volume follows the page's formula (sin(2 pi beat/per) * depth + base) to the quantum's glide,
with no frame-to-frame step bigger than the line itself makes (no zipper); Steps, Random (smooth) and Free match the page's
formulas too; a lane without mods renders bit for bit as before (the same file with and without the change: the old lane);
a modulator with a bad number is named; played live on the device's thread the LFO moves the sound the same way.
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

# ---- the page's formulas (task MLF: mlH, mlSm, modVal), copied ----
def mlH(k, sd):
    x = math.sin(k * 12.9898 + sd * 78.233) * 43758.5453
    return (x - math.floor(x)) * 2 - 1
def mlSm(c, sd):
    k = math.floor(c); ph = c - k; a = mlH(k - 1, sd); z = mlH(k, sd)
    return a + (z - a) * (.5 - .5 * math.cos(ph * math.pi))
def modv(M, beat, fs, bpm):
    per = M.get("per", 0); rate = bpm / 60 / per if per > 0 else M.get("hz", 1)
    rt = M.get("rt", 0)
    x = fs * rate if rt == 2 else (beat / per if per > 0 else fs * rate)
    if M["t"] == 2:
        n = max(2, min(16, M.get("n", 16))); k = math.floor(x); fr = x - k; i = int(k) % n; st = M["st"]; gl = M.get("gl", 0)
        a = st[i]; nx = st[(i + 1) % n]
        v = a if (fr < 1 - gl or not gl) else a + (nx - a) * ((fr - (1 - gl)) / gl)
        if M.get("bi"): v = v * 2 - 1
    else:
        c = x + M.get("ph", 0); k = math.floor(c); ph = c - k; sd = M.get("sd", 0)
        if M["t"] == 0:
            sh = M.get("sh", 0)
            v = [lambda: math.sin(ph * 6.2832), lambda: 1 - 4 * abs(ph - .5), lambda: ph * 2 - 1, lambda: 1 - ph * 2,
                 lambda: 1 if ph < .5 else -1, lambda: mlH(k, sd), lambda: mlSm(c, sd)][sh]()
        else:
            md = M.get("mode", 1)
            v = mlH(k, sd) if md == 0 else mlSm(c, sd) if md == 1 else max(-1, min(1, .65 * mlSm(c, sd) + .45 * mlSm(c * 2.71 + 17.3, sd + 7)))
        if M.get("uni"): v = v * .5 + .5
    return v * M.get("amt", 1)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json")))
BPM = scene["bpm"]; FPB = 48000 * 60 / BPM; Q = 128; SR = 48000
pad = json.loads(json.dumps(scene))
for n in pad["nodes"]:
    n["vol"] = 1 if n["id"] == "pad" else 0
pad["masterFx"] = []; pad["master"] = 1; pad["frames"] = int(FPB * 8)
pp = os.path.join(out, "pad.json"); json.dump(pad, open(pp, "w"))
rw = os.path.join(out, "pad_ref.wav")
r = subprocess.run([albus, pp, rw], capture_output=True, text=True)
ref = wav_floats(rw)[0::2] if r.returncode == 0 else []
check(len(ref) > FPB * 6, "the reference renders", {"frames": len(ref)})

E = Engine(); time.sleep(0.2)
check(E.cmd(cmd="open", rate=48000, buffer=128).get("ok"), "device opens (128 frames)")
check(E.cmd(cmd="project", path=pp).get("ok"), "the pad loads")

def bounce(lanes, name):
    o = os.path.join(out, name + ".wav")
    a = E.cmd(timeout=120, cmd="bounce", scene=pp, out=o, **{"from": 0, "to": 7}, auto=json.dumps(lanes))
    return a, (wav_floats(o)[0::2] if a.get("ok") and os.path.exists(o) else [])

def gains(L):
    s0 = next((i for i, x in enumerate(L) if x != 0), None); r0 = next((i for i, x in enumerate(ref) if x != 0), None)
    G = []
    if s0 is None or r0 is None: return G
    a0 = s0 - r0
    for i in range(r0, min(len(ref), len(L) - a0, int(FPB * 6.8))):
        if abs(ref[i]) > 0.02: G.append((i, L[a0 + i] / ref[i]))
    return G

def follow(lane, mods, name, tol, fsOf=lambda i: 0.0):
    a, L = bounce([dict(lane, mods=mods)], name)
    G = gains(L)
    def want(i):   # the lane's value: volume glides over the quantum to its value at the quantum's end
        q = (i // Q) * Q; b1 = (q + Q) / FPB; fs = fsOf(q + Q)
        v = max(0, min(1, lane["pts"][1] + sum(modv(M, b1, fs, BPM) * M["d"] for M in mods)))
        return v
    err = [abs(gv - want(i)) for i, gv in G if i > Q * 4]
    return a, G, err

# 1 a sine LFO, one beat, depth 0.4 around 0.5 on the volume
sine = {"t": 0, "sh": 0, "per": 1, "amt": 1, "d": 0.4, "rt": 0}
a, G, err = follow({"n": "pad", "k": "vol", "pts": [0, 0.5, 0], "map": [0, 1]}, [sine], "sine", 0.02)
check(a.get("ok") and G, "an export with a sine LFO on the volume renders", a)
# the volume glides from the last quantum's value to this one's: within a quantum's change of the line
check(err and max(err) < 0.4 * 2 * math.pi * Q / FPB + 0.003, "the sine follows the page's formula (within one quantum's glide)", {"worst": round(max(err), 4) if err else None, "points": len(err)})
mid = [abs(gv - (0.5 + 0.4 * math.sin(2 * math.pi * i / FPB))) for i, gv in G if i > Q * 4]
check(mid and max(mid) < 0.4 * 2 * math.pi * Q / FPB * 1.05 + 0.003, "and the sine of the song position itself, to one quantum", {"worst": round(max(mid), 4) if mid else None})
jumps = [abs(G[k + 1][1] - G[k][1]) for k in range(len(G) - 1) if G[k + 1][0] - G[k][0] == 1]
slope = 0.4 * 2 * math.pi / FPB
check(jumps and max(jumps) < slope * 1.6 + 1e-4, "no zipper: no frame-to-frame step bigger than the sine's own slope", {"largestStep": round(max(jumps), 6), "sineSlopePerFrame": round(slope, 6)})

# 2 Steps (8 steps of 1/16, glide 0.2, bipolar off), Random smooth, LFO triangle with phase and Uni, all at once on one lane
steps = {"t": 2, "n": 8, "per": 0.25, "gl": 0.2, "bi": 0, "st": [1, .3, .6, .3, 1, 0, .5, .8], "amt": 0.8, "d": 0.3, "rt": 0}
rnd = {"t": 1, "mode": 1, "per": 0.5, "sd": 4242, "uni": 0, "amt": 1, "d": 0.15, "rt": 0}
tri = {"t": 0, "sh": 1, "per": 2, "ph": 0.25, "uni": 1, "amt": 0.5, "d": -0.3, "rt": 0}
a, G, err = follow({"n": "pad", "k": "vol", "pts": [0, 0.45, 0], "map": [0, 1]}, [steps, rnd, tri], "mix", 0.02)
big = [abs(G[k + 1][1] - G[k][1]) for k in range(len(G) - 1) if G[k + 1][0] - G[k][0] == 1]
# away from a step's own jump (no glide part), the error is a quantum's glide at most
check(G and sorted(err)[int(len(err) * 0.97)] < 0.02, "Steps + Random + Triangle together follow the page's formulas (97% within 0.02)", {"p97": round(sorted(err)[int(len(err) * 0.97)], 4) if err else None, "points": len(err)})
check(big and max(big) < 0.3 * 0.8 * 1 / Q * 1.5 + 0.01, "a Steps jump glides over one quantum (no click)", {"largestStep": round(max(big), 5)})

# 3 Free at 3 Hz from the export's start
free = {"t": 0, "sh": 0, "per": 0, "hz": 3, "amt": 1, "d": 0.3, "rt": 2}
a, G, err = follow({"n": "pad", "k": "vol", "pts": [0, 0.5, 0], "map": [0, 1]}, [free], "free", 0.02, fsOf=lambda f: f / SR)
check(err and max(err) < 0.3 * 2 * math.pi * 3 * Q / SR + 0.003, "Free (3 Hz) counts seconds from the start", {"worst": round(max(err), 4) if err else None})

# 4 a lane without mods: bit for bit the same as the plain lane (old projects play identically)
LANE = [0, 1, 0, 2, 1, 0, 2, 0.3, 0, 4, 0.3, 0, 6, 1, 0]
a1, L1 = bounce([{"n": "pad", "k": "vol", "pts": LANE, "map": [0, 1]}], "plain1")
a2, L2 = bounce([{"n": "pad", "k": "vol", "pts": LANE, "map": [0, 1], "mods": []}], "plain2")
check(L1 and list(L1) == list(L2), "a lane with no modulators renders bit for bit as before", {"frames": len(L1)})

# 5 bad numbers are named, the lane still plays
a = E.cmd(cmd="auto", list=json.dumps([{"n": "pad", "k": "vol", "pts": [0, .5, 0], "map": [0, 1], "mods": [{"t": 99, "d": 1}, dict(sine)]}]))
check(a.get("ok") and a.get("lanes") == 1 and len(a.get("missing", [])) == 1, "a modulator the engine cannot play is named, the others play", a)

# 6 live: the device's thread plays the LFO (a two-beat sine on the volume) from the play position
for f in os.listdir(out):
    if f.startswith("rec.wav"): os.remove(os.path.join(out, f))
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
E = Engine(); time.sleep(0.2)
E.cmd(cmd="open", rate=48000, buffer=128); E.cmd(cmd="project", path=pp)
s2 = dict(sine, per=2)
a = E.cmd(cmd="auto", list=json.dumps([{"n": "pad", "k": "vol", "pts": [0, 0.5, 0], "map": [0, 1], "mods": [s2]}]))
check(a.get("ok") and a.get("lanes") == 1, "the live lane is taken", a)
E.cmd(cmd="reset"); E.cmd(cmd="play", beat=0); time.sleep(6 * 60 / BPM + 0.5)
E.cmd(cmd="stop"); time.sleep(0.2)
st = E.cmd(cmd="status")
check(st.get("protect", {}).get("nonFinite", 1) == 0, "no NaN", st.get("protect"))
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
rec = wav_floats(REC) if os.path.exists(REC) else []
G = gains(rec[0::2])
err = [abs(gv - (0.5 + 0.4 * math.sin(2 * math.pi * i / FPB / 2))) for i, gv in G if i > Q * 4]
check(err and max(err) < 0.4 * math.pi * Q / FPB * 1.05 + 0.003, "played live, the LFO follows the song position to one quantum", {"worst": round(max(err), 4) if err else None, "points": len(err)})
jumps = [abs(G[k + 1][1] - G[k][1]) for k in range(len(G) - 1) if G[k + 1][0] - G[k][0] == 1]
check(jumps and max(jumps) < 0.4 * math.pi / FPB * 1.6 + 1e-4, "played live: no zipper", {"largestStep": round(max(jumps), 6) if jumps else None})
print(json.dumps({"passed": sum(1 for x in results if x[0]), "of": len(results)}))
sys.exit(0 if all(x[0] for x in results) else 1)
