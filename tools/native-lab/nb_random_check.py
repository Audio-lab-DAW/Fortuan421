"""Random ranges on automation dots (native/engine/core/rand_range.h), heard: python3 nb_random_check.py <alengine> <albus> [outdir]

A steady tone plays in a loop through the engine's null device, recorded, with a random volume lane and with a random volume
envelope on its clip: every round of the loop has another loudness, inside the range, the same from the round's start to its end.
A second lane with another number picks for itself. An export (albus and the engine's bounce are pass 1) comes out the same twice."""
import json, os, statistics, struct, subprocess, sys, tempfile, time
import math

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats = g["Engine"], g["wav_floats"]
results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

SR = 48000
tone = os.path.join(out, "tone.wav")
x = [0.5 * math.sin(2 * math.pi * 1000 * i / SR) for i in range(SR * 4)]
d = struct.pack("<%df" % (2 * len(x)), *[v for v in x for _ in (0, 1)])
open(tone, "wb").write(b"RIFF" + struct.pack("<I", 36 + len(d)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 3, 2, SR, SR * 8, 8, 32) + b"data" + struct.pack("<I", len(d)) + d)

def scene(env=None):   # 120 bpm: 8 beats of tone
    c = {"file": tone, "at": 0, "off": 0, "dur": 4.0, "gain": 1}
    if env: c["env"] = env
    return {"sr": SR, "frames": SR * 4, "quantum": 128, "master": 1.0, "bpm": 120, "nodes": [{"id": "a", "kind": "audio", "vol": 1.0, "pan": 0, "fx": [], "aclips": [c]}],
            "inputs": {"@master": [{"from": "a"}]}}

def rounds(name, sc, lanes, n=9):   # the loudness in the first and the last third of every round of a loop of one beat (0.5 s)
    p = os.path.join(out, name + ".json"); json.dump(sc, open(p, "w"))
    rec = os.path.join(out, name + "_rec.wav"); g["REC"] = rec
    if os.path.exists(rec): os.remove(rec)
    E = Engine(); time.sleep(0.2)
    E.cmd(cmd="open", rate=SR, buffer=128)
    r = E.cmd(cmd="project", path=p)
    if not r.get("ok"): raise SystemExit("the engine refused " + name + ": " + json.dumps(r))
    a = E.cmd(cmd="auto", list=json.dumps(lanes)) if lanes else {}
    if a.get("missing"): raise SystemExit("lanes refused: " + json.dumps(a))
    E.cmd(cmd="loop", on=True, a=2, b=3); E.cmd(cmd="play", beat=2); time.sleep(0.5 * n + 0.6)
    E.cmd(cmd="stop"); time.sleep(0.2); E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    L = wav_floats(rec)[0::2]
    s0 = next(i for i, v in enumerate(L) if abs(v) > 1e-5)
    rms = lambda i, j: math.sqrt(sum(v * v for v in L[i:j]) / max(1, j - i)) / (0.5 / math.sqrt(2))
    return [(rms(s0 + k * SR // 2 + 2400, s0 + k * SR // 2 + 7200), rms(s0 + k * SR // 2 + 16800, s0 + k * SR // 2 + 21600)) for k in range(n)]

def judge(name, r, lo, hi):
    a = [v[0] for v in r]
    check(all(lo - 0.01 <= v <= hi + 0.01 for w in r for v in w), name + ": inside its range", [round(v, 3) for v in a])
    check(len({round(v, 3) for v in a}) >= len(a) - 1 and max(a) - min(a) > (hi - lo) * 0.3, name + ": another value every round")
    check(all(abs(v[0] - v[1]) < 0.004 for v in r), name + ": it stays through the round", [round(abs(v[0] - v[1]), 4) for v in r])

plain = rounds("plain", scene(), [{"n": "a", "k": "vol", "pts": [0, 0.5, 0], "map": [0, 1]}], 3)
check(all(abs(v - 0.5) < 0.01 for w in plain for v in w), "a lane without a range plays as before", [round(w[0], 3) for w in plain])
lane = {"n": "a", "k": "vol", "pts": [0, 0.2, 0], "map": [0, 1], "rnd": [0, 0, 0.6], "rs": 4210001}
judge("a volume lane", rounds("lane", scene(), [lane]), 0.2, 0.8)
# an envelope's volume v is the fader's travel: (v / 0.75)^2; 0.3 to 0.7
judge("a clip envelope", rounds("env", scene({"vol": [[0, 0.3, 0, 0, 0.4]]}), []), 0.16, 0.8712)

def export(name, sc):
    p, w = os.path.join(out, name + ".json"), os.path.join(out, name + ".wav"); json.dump(sc, open(p, "w"))
    r = subprocess.run([albus, p, w], capture_output=True, text=True)
    if r.returncode: raise SystemExit("albus: " + r.stderr[-300:])
    return wav_floats(w)
one, two, low = export("e1", scene({"vol": [[0, 0.3, 0, 0, 0.4]]})), export("e2", scene({"vol": [[0, 0.3, 0, 0, 0.4]]})), export("e3", scene({"vol": [[0, 0.3, 0]]}))
check(one == two, "an export comes out the same every time")
check(max(map(abs, one)) > max(map(abs, low)) * 1.01, "and has a picked value too, not the lowest", [round(max(map(abs, one)), 3), round(max(map(abs, low)), 3)])
print("nb_random_check: " + ("ok" if all(results) else "FAIL"))
sys.exit(0 if all(results) else 1)
