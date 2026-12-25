"""The modulators Weather, Web and Morph pad inside the engine (25 Dec 2026). Any machine; the engine on its null device.

    python3 tools/native-lab/nb_move_check.py build/alengine build/albus [outdir]

On the pad alone: each moves the volume without a step a glide would not make, the same in every export;
a Morph pad's finger on a lane gives the numbers of its formula; a choice that it switches changes the
sound without a click, and both sides of the switch are the device's own sound with that choice.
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


def cut(name, lanes, frm, to, path=None):
    o = os.path.join(out, name + ".wav")
    a = E.cmd(timeout=120, cmd="bounce", scene=path or pp, out=o, **{"from": frm, "to": to}, auto=json.dumps(lanes))
    return a, (wav_floats(o)[0::2] if a.get("ok") and os.path.exists(o) else [])
def gain(L):   # against the pad alone, where it is loud enough
    return [(i, L[i] / ref[i]) for i in range(min(len(L), len(ref))) if abs(ref[i]) > 0.02]
def vol(mod, b=0.5): return [{"n": "pad", "k": "vol", "pts": [], "b": b, "map": [0, 1], "mods": [dict(mod, d=1)]}]
def steps(G): return max([abs(G[k + 1][1] - G[k][1]) for k in range(len(G) - 1) if G[k + 1][0] == G[k][0] + 1] or [9])

a, plain = cut("plain", [], 0, 7)
s0 = next((i for i, x in enumerate(plain) if x != 0), 0); r0 = next((i for i, x in enumerate(ref) if x != 0), 0)
check(a.get("ok") and s0 == r0, "an export begins where the pad begins", {"at": s0})

WEATHER = {"t": "weather", "per": 2, "sd": 30, "ph": 0, "dg": .25, "dl": .4, "sto": 1, "rn": .6, "gu": .5, "px": .5, "py": .4, "val": 0, "ah": 0, "oc": 0, "od": .4, "amt": 1, "lb": 64, "m": "w"}
WEB = {"t": "web", "per": 1, "net": 0, "n": 8, "kn": 0, "val": 0, "oc": 0, "od": .4, "sw": 4, "ho": .5, "wi": .5, "pl": 1, "pg": 1, "pk": -1, "gk": 0, "gx": 0, "gy": 0, "amt": 1, "m": "n"}
for name, mod in (("Weather", WEATHER), ("Web", WEB)):
    a, L = cut(name, vol(mod), 0, 7)
    G = gain(L)
    span = max(g for _, g in G) - min(g for _, g in G) if G else 0
    check(a.get("ok") and span > .05, name + " moves the volume", {"span": round(span, 3)})
    check(steps(G) < .004, name + ": no step a glide would not make", {"largest": round(steps(G), 6)})
    a, again = cut(name + "2", vol(mod), 0, 7)
    check(len(L) and list(L) == list(again), name + ": the same export twice, bit for bit")

# the finger from left to right over eight beats, two dots
PAD = {"t": "morph", "pt": [0, .5, 1, .5], "mv": [.2, .9], "mo": .5, "px": 0, "py": .5, "amt": 1, "lb": 64,
       "pm": [{"k": "px", "pts": [0, 0, 0, 8, 1, 0], "lo": 0, "hi": 1}]}
a, L = cut("morph", vol(PAD), 0, 7)
G = gain(L)
err = [abs(g - (.2 + .7 * i / FPB / 8)) for i, g in G if i > Q * 4]
check(a.get("ok") and err and max(err) < .003, "Morph pad: half way between two dots gives the middle, all along the lane", {"worst": round(max(err), 5) if err else None})

# a choice: a filter that changes its kind when the finger passes the middle, at beat 4
FX = {"type": "afilt", "p": {"type": "lp", "freq": 900, "q": 1, "mix": 100}}
cat = json.load(open(os.path.join(HERE, "..", "..", "native", "app", "devices", "catalog.json")))
d = next(x for x in cat["fx"] if x["type"] == "afilt")
FX["p"] = dict(next(p for p in d["presets"])["v"])
opts = [o[0] for o in next(s for s in d["sel"] if s["k"] == "type")["o"]]
A, B = opts[0], next(o for o in opts if o != opts[0])
def withKind(v, name):
    sc = json.loads(json.dumps(pad))
    for n in sc["nodes"]:
        if n["id"] == "pad": n["fx"] = [{"type": "afilt", "p": dict(FX["p"], type=v)}]
    p = os.path.join(out, name + ".json"); json.dump(sc, open(p, "w")); return p
pa, pb = withKind(A, "kindA"), withKind(B, "kindB")
pick = [{"n": "pad", "k": "fx", "i": 0, "key": "type", "pts": [], "b": 0, "mods": [{k: v for k, v in dict(PAD, val=1, d=1).items() if k not in ("mv", "mo")}], "vals": [A, B]}]
a1, one = cut("kindA", [], 0, 7, pa); a2, two = cut("kindB", [], 0, 7, pb); a3, both = cut("switch", pick, 0, 7, pa)
check(a1.get("ok") and a2.get("ok") and a3.get("ok"), "the three exports of the choice render", a3)
at = int(FPB * 4)
def apart(x, y, i, j):
    e = sum((x[k] - y[k]) ** 2 for k in range(i, j)); w = sum(y[k] ** 2 for k in range(i, j)); return 10 * math.log10((e + 1e-12) / (w + 1e-12))
if len(both) > at + int(FPB):
    before, after, other = apart(both, one, int(FPB), at - 4 * Q), apart(both, two, at + int(FPB), int(FPB * 6.5)), apart(one, two, at + int(FPB), int(FPB * 6.5))
    check(before < -80, "before the middle it is " + str(A), {"dB": round(before, 1)})
    check(after < other - 20, "after it, it is " + str(B), {"dB": round(after, 1), "the two apart": round(other, 1)})
    def rough(x, i, j): return max(abs(x[k + 1] - 2 * x[k] + x[k - 1]) for k in range(i, j))
    jump, calm = rough(both, at - 8 * Q, at + 8 * Q), max(rough(one, at - 8 * Q, at + 8 * Q), rough(two, at - 8 * Q, at + 8 * Q))
    check(jump < calm * 1.5 + 1e-4, "and no click where it changes", {"there": round(jump, 6), "without": round(calm, 6)})
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
print(json.dumps({"passed": sum(1 for x in results if x[0]), "of": len(results)}))
sys.exit(0 if all(x[0] for x in results) else 1)
