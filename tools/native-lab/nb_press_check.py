"""The Pressure modulator in the engine: pressing harder on a pad or key moves a knob. Any machine; the engine on its null device.

    python3 tools/native-lab/nb_press_check.py build/alengine build/albus [outdir]

A Pressure source on the pad's volume, the song played live, with 'live' "press" commands: at rest the volume is the lane's, pressed
it goes up by depth times pressure without a jump, let go it comes back.
"""
import json, os, subprocess, sys, tempfile, time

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
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json")))
BPM = scene["bpm"]; FPB = 48000 * 60 / BPM
for n in scene["nodes"]: n["vol"] = 1 if n["id"] == "pad" else 0
scene["masterFx"] = []; scene["master"] = 1; scene["frames"] = int(FPB * 8)
pp = os.path.join(out, "pad.json"); json.dump(scene, open(pp, "w"))
r = subprocess.run([albus, pp, os.path.join(out, "ref.wav")], capture_output=True, text=True)
ref = wav_floats(os.path.join(out, "ref.wav"))[0::2]

for f in os.listdir(out):
    if f.startswith("rec.wav"): os.remove(os.path.join(out, f))
E = Engine(); time.sleep(0.2)
E.cmd(cmd="open", rate=48000, buffer=128); E.cmd(cmd="project", path=pp)
a = E.cmd(cmd="auto", list=json.dumps([{"n": "pad", "k": "vol", "pts": [0, 0.3, 0], "map": [0, 1], "mods": [{"t": "press", "sh": 1, "rl": 30, "amt": 1, "d": 0.5, "on": "pad"}]}]))
check(a.get("ok") and a.get("lanes") == 1 and not a.get("missing"), "the engine takes a Pressure source", a)
E.cmd(cmd="reset"); E.cmd(cmd="play", beat=0)
def lean(v):   # 'live' answers only a line with "req"
    E.p.stdin.write(json.dumps({"cmd": "live", "n": "pad", "t": "press", "v": v}) + "\n"); E.p.stdin.flush()
time.sleep(1.2); lean(1); time.sleep(1.2); lean(0); time.sleep(1.0)
E.cmd(cmd="stop"); time.sleep(0.2)
st = E.cmd(cmd="status"); check(st.get("protect", {}).get("nonFinite", 1) == 0, "no NaN")
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
rec = wav_floats(REC)[0::2]
s0 = next(i for i, x in enumerate(rec) if x != 0) - next(i for i, x in enumerate(ref) if x != 0)
G = [(i / 48000, rec[s0 + i] / ref[i]) for i in range(1000, min(len(ref), len(rec) - s0)) if abs(ref[i]) > 0.02]
med = lambda a, b: (lambda v: v[len(v) // 2] if v else None)(sorted(x for t, x in G if a < t < b))
rest, full, back = med(.3, .9), med(1.7, 2.2), med(2.9, 3.2)
check(rest and abs(rest - .3) < .01, "at rest the volume is the lane's", rest)
check(full and abs(full - .8) < .02, "pressed all the way it is up by the depth", full)
check(back and abs(back - .3) < .02, "let go it is back", back)
jumps = [abs(G[k + 1][1] - G[k][1]) for k in range(len(G) - 1) if G[k + 1][0] - G[k][0] < 1.5 / 48000 and .3 < G[k][0] < 3.2]
check(jumps and max(jumps) < .01, "no jump on the way", round(max(jumps), 5) if jumps else None)
print(json.dumps({"passed": sum(results), "of": len(results)}))
sys.exit(0 if all(results) else 1)
