"""task VE0 (value engine, docs/perf/value-engine-design.md section 4 and 3): 'old = new' harness for parameter paths.

    python3 tools/native-lab/ve_same_check.py build/alengine build/albus [outdir] [--song]

The same parameter values reach the sound by different paths; their exports must null against the reference (an export of the project
with the values written in). Paths on the engine today: 'project' (values in the scene), 'auto' (a lane given with
the export), 'params' (a live 'params' command, then the export). 'pv' (VE3) and 'pgraph' (VE7) are listed as 'skip' until the engine
answers them (status.protocol or the command itself); when they exist the same table runs them and VE3/VE7 must show 0 difference.
Scene: the Fractals demo as the page exports it (the audio-clip tracks left out); --song or no browser = the native test song of
song_check.py. Targets: the first MIDI track's volume, its pan, the master gain. Prints a baseline table and one JSON line:
{"ve_same": {path: {"worst": max abs sample difference, "rmsDb": ...}}}. Exit 1 only for harness faults (an export fails, the
reference is not repeatable or does not differ from the unchanged song): the old paths' differences are the baseline, not a failure. VE3 and VE7 turn
their rows into asserts (worst <= 1e-6): done for 'pv' and 'pgraph' given with the export (task VE7, alengine 1.44)."""
import json, math, os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
args = [a for a in sys.argv[1:] if not a.startswith("--")]
exe, albus = args[0], args[1]
out = os.path.abspath(args[2] if len(args) > 2 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
use_song = "--song" in sys.argv
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats = g["Engine"], g["wav_floats"]
TOL = 1e-6   # what VE3 and VE7 must reach
results = []
def check(ok, what, extra=None):
    results.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:300]), flush=True)

scene, source = None, "song_check"
if not use_song:
    try:
        sys.path.insert(0, HERE); import ve_page
        al = ve_page.open_page()
        try: scene, dropped = ve_page.fractals_scene(al); source = "fractals (page export; left out: %s)" % ", ".join(dropped)
        finally: al.stop()
    except Exception as e:
        print("no browser or no Fractals export (%s): using the native test song" % str(e)[:120]); scene = None
if scene is None:
    r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
    if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
    scene = json.load(open(os.path.join(out, "song", "song.json"))); source = "song_check"
FPB = 48000 * 60 / scene["bpm"]
def first_note(n):
    return min((c["s"] + x["s"] for c in n.get("clips", []) for x in c.get("notes", [])), default=1e9)
midi = sorted((n for n in scene["nodes"] if n.get("kind") == "midi" and first_note(n) < 1e9), key=first_note)
T = midi[0]["id"]                      # the track that sounds first: the export starts a bar before its first note
START = int(first_note(midi[0]) // 4) * 4; BEATS = START + 8; TAIL = 0.25
scene["frames"] = round(BEATS * FPB) + 48000
print("scene:", source, "| nodes:", len(scene["nodes"]), "| bpm:", scene["bpm"], "| track", T, "first note at beat", first_note(midi[0]), "| export to beat", BEATS)
VOL, PAN, GAIN = 0.37, -0.25, (0.8 if abs(scene.get("master", 1) - 0.8) > 0.05 else 0.6)   # task VE3: never the value the song already has (the test song's master is 0.8)

TARGETS = {   # name: (how the scene holds it, the lane, the live params entry)
    "vol":    (lambda s, n: n.update(vol=VOL) if n["id"] == T else None, {"n": T, "k": "vol", "pts": [0, VOL, 0], "map": [0, 1]}, {"n": T, "k": "vol", "v": VOL}),
    "pan":    (lambda s, n: n.update(pan=PAN) if n["id"] == T else None, {"n": T, "k": "pan", "pts": [0, (PAN + 1) / 2, 0], "map": [-1, 1]}, {"n": T, "k": "pan", "v": PAN}),
    "master": (lambda s, n: s.update(master=GAIN), {"n": "@master", "k": "gain", "pts": [0, GAIN, 0], "map": [0, 1]}, {"n": "@master", "k": "gain", "v": GAIN}),
}
def baked(names):
    s = json.loads(json.dumps(scene))
    for nm in names:
        for n in s["nodes"]: TARGETS[nm][0](s, n)
    return s
def write(name, s):
    p = os.path.join(out, name + ".json"); json.dump(s, open(p, "w")); return p
sp = write("orig", scene)

def diff(x, ref):
    n = min(len(x), len(ref)); w = 0.0; s = 0.0
    for i in range(n):
        d = x[i] - ref[i]; a = abs(d); s += d * d
        if a > w: w = a
    return w, (10 * math.log10(s / max(n, 1) + 1e-30))

E = Engine()
check(E.cmd(cmd="open", rate=48000, buffer=128).get("ok"), "device opens")
proto = E.cmd(cmd="status").get("protocol")
def export(name, project, pre=None, auto=None, extra=None):
    E.cmd(cmd="auto", list="[]")
    pr = E.cmd(cmd="project", path=project)
    if not pr.get("ok"): return None, pr
    if pre: pre()
    o = os.path.join(out, name + ".wav")
    kw = dict(cmd="bounce", out=o, to=BEATS, tail=TAIL, timeout=300)
    if auto is not None: kw["auto"] = json.dumps(auto)
    if extra: kw.update(extra)   # task VE7: "pmap", "pv", "pgraph" given with the export
    b = E.cmd(**kw)
    E.cmd(cmd="auto", list="[]")
    return (wav_floats(o), o) if b.get("ok") else (None, b)
base, _ = export("orig", sp)
HAS_PV = bool(E.cmd(cmd="pmap", gen=0, list="[]").get("ok"))   # task VE3: an older engine has no 'pmap'
HAS_PG = HAS_PV and "pg" in E.cmd(cmd="status")   # task VE7: an older engine has no 'pgraph' (status has no "pg")
check(base is not None, "the unchanged song exports")
paths = {}
for names in (["vol"], ["pan"], ["master"], ["vol", "pan", "master"]):
    key = "+".join(names)
    ref, rf = export("ref_" + key, write("ref_" + key, baked(names)))
    ref2, rf2 = export("ref2_" + key, os.path.join(out, "ref_" + key + ".json"))
    check(ref is not None and ref2 is not None and open(rf, "rb").read() == open(rf2, "rb").read(), "%s: the reference (values written in the project) exports twice byte for byte the same" % key)
    if ref is None: continue
    check(diff(base, ref)[0] > 1e-4, "%s: the reference differs from the unchanged song (the check can see the change)" % key)
    lanes = [TARGETS[nm][1] for nm in names]; par = [TARGETS[nm][2] for nm in names]
    row = {}
    for name, project, pre, auto in (("auto", sp, None, lanes), ("params", sp, lambda: E.cmd(cmd="params", seq=1, list=json.dumps(par)), None)):
        x, _ = export("%s_%s" % (name, key), project, pre, auto)
        if x is None: check(False, "%s: path '%s' exports" % (key, name), _); continue
        w, db = diff(x, ref); row[name] = {"worst": round(w, 6), "rmsDb": round(db, 1)}
        print("     %-18s %-7s worst %.3g   rms %.1f dB against the reference" % (key, name, w, db))
    # task VE3 (alengine 1.42): the same values by handle ('pmap' + 'pv'). A LIVE value, like 'params', acts on the playing graph: an
    # export loads the project's own file, so neither reaches it (row 'pvlive': exactly what 'params' gives, every value taken; that
    # the two sound the same while playing is nb_pv_check.py).
    # task VE7 (alengine 1.44): an export takes its own "pmap" with "pv" values (row 'pv') or a "pgraph" (row 'pgraph', the values
    # as lanes by handle): the same value law as live. Both must null against the reference: worst <= TOL.
    if HAS_PV:
        HK = {"vol": {"n": T, "k": "vol"}, "pan": {"n": T, "k": "pan"}, "master": {"n": "@master", "k": "gain"}}
        RAW = {"vol": VOL, "pan": PAN, "master": GAIN}
        took = {}
        def pre_pv():
            a = E.cmd(cmd="pmap", gen=7, list=json.dumps([dict(HK[nm], h=i) for i, nm in enumerate(names)]))
            n0 = E.cmd(cmd="status").get("pv", {}).get("applied", 0)
            b = E.cmd(cmd="pv", req=1, gen=7, e=" ".join("%d 0.5 %r" % (i, RAW[nm]) for i, nm in enumerate(names)))
            for _ in range(200):
                st = E.cmd(cmd="status").get("pv", {})
                if st.get("applied", 0) >= n0 + len(names): break
            took.update(ok=bool(a.get("ok")) and not a.get("missing") and b.get("values") == len(names) and st.get("applied", 0) == n0 + len(names), pv=st)
        x, _ = export("pv_" + key, sp, pre_pv, None)
        xp, _ = export("params2_" + key, sp, lambda: E.cmd(cmd="params", seq=2, list=json.dumps(par)), None)
        if x is None or xp is None: check(False, "%s: path 'pv' exports" % key, _)
        else:
            w, db = diff(x, ref); row["pvlive"] = {"worst": round(w, 6), "rmsDb": round(db, 1)}
            print("     %-18s %-7s worst %.3g   rms %.1f dB against the reference" % (key, "pvlive", w, db))
            check(took.get("ok"), "%s: 'pmap' resolves the handles and the engine takes every 'pv' value" % key, took.get("pv"))
            check(diff(x, xp)[0] == 0, "%s: 'pv' gives exactly what 'params' gives (sample for sample)" % key, {"worst": diff(x, xp)[0]})
        if HAS_PG:
            LN = {"vol": ([0, 1], VOL), "pan": ([-1, 1], (PAN + 1) / 2), "master": ([0, 1], GAIN)}
            pm = json.dumps([dict(HK[nm], h=i, map=LN[nm][0]) for i, nm in enumerate(names)])
            for name, extra in (("pv", {"pmap": pm, "pgen": 9, "pv": " ".join("%d 0.5 %r" % (i, RAW[nm]) for i, nm in enumerate(names))}),
                                ("pgraph", {"pmap": pm, "pgen": 9, "pgraph": json.dumps({"lanes": [{"h": i, "pts": [0, LN[nm][1], 0]} for i, nm in enumerate(names)]})})):
                x, _ = export("%s_%s" % (name, key), sp, None, None, extra)
                if x is None: check(False, "%s: path '%s' exports" % (key, name), _); continue
                w, db = diff(x, ref); row[name] = {"worst": round(w, 9), "rmsDb": round(db, 1)}
                print("     %-18s %-7s worst %.3g   rms %.1f dB against the reference" % (key, name, w, db))
                check(w <= TOL, "%s: path '%s' (given with the export) nulls against the reference (worst <= %g)" % (key, name, TOL), {"worst": w})
    paths[key] = row
if not HAS_PG: print("     pgraph   skip (VE7: this engine has no pgraph)")
if not HAS_PV: print("     pv       skip (VE3: this engine has no pmap)")
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
# what the old paths do today is the baseline (printed). Later tasks: every path that exists must show worst <= TOL.
print(json.dumps({"ve_same": paths, "scene": source, "protocol": proto}))
print(json.dumps({"passed": sum(results), "of": len(results)}))
sys.exit(0 if all(results) else 1)
