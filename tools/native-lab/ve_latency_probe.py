"""task VE0 (value engine, docs/perf/value-engine-design.md section 1.9): knob to engine latency, the baseline VE3/VE4 must beat.

    python3 tools/native-lab/ve_latency_probe.py build/alengine build/albus [outdir]

On a playing project (the native test song) it sends one value at a time and waits until the engine says it is in the sound:
  'params' (today's path): the time from the command to status.paramsDone, for a track volume, a pan, an effect knob, an instrument
  knob and the master. 20 values each, 40 ms apart (a knob drag). Then the same targets as a 1-point 'auto' lane swap (the time
  until status.autoSeq advances, when the engine reports it), and 'pv' (VE3) when the engine answers it: it is listed as 'skip' until then.
The numbers are engine-side only (command written to the engine's stdin until the quantum that applies it): the page's own wait
(nbKnobs checks every 25 ms, up to 200 ms for sources it cannot see; design 1.9) is added on top today and is what VE4 removes.
Prints a table and one JSON line {"ve_latency": {path: {target: {"median": ms, "p95": ms, "max": ms}}}, "quantumMs": 2.67}. Exit 0
unless the engine does not answer; VE3/VE4 turn the 'pv' row into an assert (median <= 6 ms)."""
import json, os, statistics, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine = g["Engine"]
r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json"))); scene["frames"] = 48000 * 30
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
E = Engine(); time.sleep(0.2)
ok = E.cmd(cmd="open", rate=48000, buffer=128).get("ok") and E.cmd(cmd="project", path=sp).get("ok")
if not ok: raise SystemExit("the engine did not open or load the song")
E.cmd(cmd="play", beat=0); time.sleep(1.0)
TARGETS = {"volume": lambda v: {"n": "pad", "k": "vol", "v": 0.2 + 0.6 * v},
           "pan": lambda v: {"n": "acid", "k": "pan", "v": -0.5 + v},
           "effect knob": lambda v: {"n": "pad", "k": "fx", "i": 0, "p": {"freq": 300 + 1500 * v}},
           "instrument knob": lambda v: {"n": "acid", "k": "inst", "p": {"cut": 0.2 + 0.6 * v}},
           "master": lambda v: {"n": "@master", "k": "gain", "v": 0.6 + 0.3 * v}}
seq = [0]
def one(entry):
    seq[0] += 1; s = seq[0]; t0 = time.perf_counter()
    E.cmd(cmd="params", seq=s, list=json.dumps([entry]))
    while True:
        st = E.cmd(cmd="status")
        if st.get("paramsDone", 0) >= s or time.perf_counter() - t0 > 2: break
    return (time.perf_counter() - t0) * 1000
res = {"params": {}}
print("%-16s %-8s %8s %8s %8s" % ("target", "path", "median", "p95", "max") + "   (ms, command to value in the sound, engine side)")
for name, mk in TARGETS.items():
    ms = []
    for i in range(20):
        ms.append(one(mk((i % 10) / 10 + .05))); time.sleep(0.04)
    ms.sort(); row = {"median": round(statistics.median(ms), 2), "p95": round(ms[int(len(ms) * .95) - 1], 2), "max": round(ms[-1], 2)}
    res["params"][name] = row
    print("%-16s %-8s %8.2f %8.2f %8.2f" % (name, "params", row["median"], row["p95"], row["max"]))
a = E.cmd(cmd="pmap", gen=0, list="[]")
print("%-16s %-8s skip (VE3: the engine says: %s)" % ("all", "pv", str(a.get("error"))[:50]) if not a.get("ok") else "the engine answers pmap: add the 'pv' rows here")
E.cmd(cmd="stop"); E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
print(json.dumps({"ve_latency": res, "quantumMs": round(128 / 48, 2)}))
