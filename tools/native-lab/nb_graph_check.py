"""The modulation graph (task VE7 of the value engine, alengine 1.45). Any machine; the engine on its null device.

    python3 tools/native-lab/nb_graph_check.py build/alengine build/albus [outdir]

'pgraph' gives lanes, sources, routes and macros by handle; one value law per quantum (core/mod_graph.h):
base = the hand's value when it holds the knob, there is no lane or the song stands, else the lane; a macro drives; modulation
adds; clamp; the knob's scale. Checks:
  exports (exact):  the same lanes and modulators by 'auto' and by 'pgraph' give the same samples; a base with modulation equals a
                    one-point lane with the same modulators, also after the base moved ('pv'); a macro's lane drives two targets
                    sample-equal to direct lanes; a modulated macro; a scaled, inverted drive; twice byte for byte the same.
  live (the pad over its reference): a held knob is not pulled back by its lane and the lane returns on release (lanes by
                    'pgraph', and by 'auto' with handles found at 'pmap'); a value without a hold does not disturb a playing lane;
                    a modulated knob moved by 'pv' keeps its modulation; an external source ('px') glides in, no click; the same
                    graph sent again while playing changes no sample; the song standing: the hand, and an idle graph's sources;
                    two buffers with a macro on the other thread; a reloaded project keeps table and graph; stale and unknown
                    things are named, never applied.
"""
import json, math, os, struct, subprocess, sys, tempfile, time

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
def F32(v): return struct.unpack("f", struct.pack("f", v))[0]   # the table keeps a base as a 32-bit float

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json")))
BPM = scene["bpm"]; FPB = 48000 * 60 / BPM; SPB = 60 / BPM; Q = 128
song = json.loads(json.dumps(scene)); song["frames"] = int(FPB * 16)
sp = os.path.join(out, "song.json"); json.dump(song, open(sp, "w"))
pad = json.loads(json.dumps(scene))
for n in pad["nodes"]: n["vol"] = 1 if n["id"] == "pad" else 0
pad["masterFx"] = []; pad["master"] = 1; pad["frames"] = int(FPB * 8)
pp = os.path.join(out, "pad.json"); json.dump(pad, open(pp, "w"))
rw = os.path.join(out, "pad_ref.wav")
r = subprocess.run([albus, pp, rw], capture_output=True, text=True)
ref = wav_floats(rw)[0::2] if r.returncode == 0 else []
check(len(ref) > FPB * 6, "the reference renders", {"frames": len(ref)})

def engine(rec):
    for f in os.listdir(out):
        if f.startswith(os.path.basename(rec)): os.remove(os.path.join(out, f))
    g["REC"] = rec
    E = Engine(); time.sleep(0.2)
    return E
def fire(E, **kw):   # fire and forget, as the editor sends values
    E.p.stdin.write(json.dumps(kw) + "\n"); E.p.stdin.flush()
def diff(x, y):
    n = min(len(x), len(y)); w = 0.0
    for i in range(n):
        a = abs(x[i] - y[i])
        if a > w: w = a
    return w if n and abs(len(x) - len(y)) < 4 else 9.0

# ================= part 1: exports, exact =================
MAP = [round(1.5 * (i / 64.0) ** 2, 9) for i in range(65)]
FMAP = [200, 1000, 5000, 12000]
LFO = {"t": 0, "sh": 0, "rt": 0, "per": 1, "amt": 1}
RND = {"t": 1, "mode": 1, "rt": 2, "hz": 3, "sd": 5, "amt": 1}
STP = {"t": 2, "rt": 0, "per": 0.5, "n": 4, "st": [0, 1, 0.5, 0.25], "gl": 0.2, "amt": 1}
P_VOL = [0, 0.5, 0, 8, 0.8, 0]; P_CUT = [0, 0.3, 0, 8, 0.9, -0.5]; P_GAIN = [0, 0.6, 0, 4, 0.9, 0.3, 8, 0.7, 0]; P_FREQ = [0, 0.2, 0, 8, 0.9, 0.5]; P_SEND = [0, 0.1, 0, 6, 0.6, 0]
# a return with a send from the pad, so a send is a target too
song["nodes"].append({"id": "ret", "kind": "return", "vol": 1, "pan": 0, "fx": []})
song["inputs"]["@master"] = song["inputs"].get("@master", []) + [{"from": "ret"}]
song["inputs"]["ret"] = [{"from": "pad", "send": 0.2}]
json.dump(song, open(sp, "w"))
HANDLES = [{"h": 0, "n": "pad", "k": "vol", "map": MAP},
           {"h": 1, "n": "acid", "k": "inst", "key": "cut", "map": [0, 1]},
           {"h": 2, "n": "@master", "k": "gain", "map": [0, 1]},
           {"h": 3, "n": "pad", "k": "fx", "i": 0, "key": "freq", "map": FMAP},
           {"h": 4, "n": "ret", "k": "send", "from": "pad", "map": [0, 1]},
           {"h": 5, "n": "acid", "k": "pan", "map": [-1, 1]},
           {"h": 6, "n": "pad", "k": "control", "key": "m1"},
           {"h": 7, "n": "acid", "k": "control", "key": "m2"},
           {"h": 8, "n": "bass", "k": "vol", "map": [0, 1]}]
def m(q, d): return dict(q, d=d)
AUTO1 = [{"n": "pad", "k": "vol", "pts": P_VOL, "map": MAP, "mods": [m(LFO, 0.25), m(RND, 0.1), m(STP, 0.15)]},
         {"n": "acid", "k": "inst", "key": "cut", "pts": P_CUT, "map": [0, 1], "mods": [m(LFO, 0.2)]},
         {"n": "@master", "k": "gain", "pts": P_GAIN, "map": [0, 1]},
         {"n": "pad", "k": "fx", "i": 0, "key": "freq", "pts": P_FREQ, "map": FMAP, "mods": [m(STP, 0.3)]},
         {"n": "ret", "k": "send", "from": "pad", "pts": P_SEND, "map": [0, 1], "mods": [m(RND, 0.2)]},
         {"n": "acid", "k": "pan", "pts": [0, 0.5, 0], "map": [-1, 1], "mods": [m(LFO, 0.4)]}]
SRC = [dict(LFO, id="lfo", node="pad"), dict(RND, id="rnd", node="pad"), dict(STP, id="stp", node="pad")]
GRAPH1 = {"lanes": [{"h": 0, "pts": P_VOL}, {"h": 1, "pts": P_CUT}, {"h": 2, "pts": P_GAIN}, {"h": 3, "pts": P_FREQ}, {"h": 4, "pts": P_SEND}, {"h": 5, "b": 0.5}],
          "src": SRC,
          "routes": [{"s": "lfo", "h": 0, "d": 0.25}, {"s": "rnd", "h": 0, "d": 0.1}, {"s": "stp", "h": 0, "d": 0.15}, {"s": "lfo", "h": 1, "d": 0.2},
                     {"s": "stp", "h": 3, "d": 0.3}, {"s": "rnd", "h": 4, "d": 0.2}, {"s": "lfo", "h": 5, "d": 0.4}]}
E = engine(os.path.join(out, "rec0.wav"))
check(E.cmd(cmd="open", rate=48000, buffer=128).get("ok"), "device opens")
check(E.cmd(cmd="project", path=sp).get("ok"), "the song loads")
st = E.cmd(cmd="status")
check(isinstance(st.get("pg"), dict) and st["pg"].get("on") is False and st["pg"].get("targets") == 0, "status has the graph's counters; no graph yet", st.get("pg"))
BEATS = 8
def export(name, **kw):
    o = os.path.join(out, name + ".wav")
    for k in ("auto", "pmap", "pgraph"):
        if k in kw and not isinstance(kw[k], str): kw[k] = json.dumps(kw[k])
    b = E.cmd(cmd="bounce", out=o, to=BEATS, tail=0.25, timeout=300, **kw)
    return (wav_floats(o), o) if b.get("ok") else (None, b)
plain, _ = export("plain", auto=[])
xa, fa = export("auto1", auto=AUTO1)
xg, fg = export("graph1", pmap=HANDLES, pgen=3, pgraph=GRAPH1)
xg2, fg2 = export("graph1b", pmap=HANDLES, pgen=3, pgraph=GRAPH1)
check(xa is not None and xg is not None and plain is not None, "exports with 'auto' and with 'pmap' + 'pgraph' run", None if xg is not None else fg)
if xa is not None and xg is not None and plain is not None:
    check(diff(xa, plain) > 1e-3, "the lanes and modulators change the sound (the check can see them)", {"worst": diff(xa, plain)})
    check(diff(xa, xg) == 0, "lanes with LFO, Random and Steps on volume, instrument, master, effect, send and pan: 'pgraph' = 'auto', sample for sample", {"worst": diff(xa, xg)})
    check(xg2 is not None and open(fg, "rb").read() == open(fg2, "rb").read(), "a 'pgraph' export twice: byte for byte the same")
# base + offset: no lane, a base and modulation = a one-point lane with the same modulators
A2 = [{"n": "pad", "k": "vol", "pts": [0, 0.5, 0], "map": MAP, "mods": [m(LFO, 0.25), m(STP, 0.15)]}]
G2 = {"lanes": [{"h": 0, "b": 0.5}], "src": SRC, "routes": [{"s": "lfo", "h": 0, "d": 0.25}, {"s": "stp", "h": 0, "d": 0.15}]}
xa, _ = export("auto2", auto=A2); xg, er = export("graph2", pmap=HANDLES, pgraph=G2)
check(xa is not None and xg is not None and diff(xa, xg) == 0, "base + modulation (no lane) = a one-point lane with the same modulators, sample for sample", er if xg is None else {"worst": diff(xa, xg)})
B7 = F32(0.7)
A2[0]["pts"] = [0, B7, 0]
xa7, _ = export("auto2b", auto=A2); xg7, er = export("graph2b", pmap=HANDLES, pv="0 %r -" % B7, pgraph=G2)
check(xa7 is not None and xg7 is not None and diff(xa7, xg7) == 0 and diff(xg7, xg) > 1e-3, "the base moved by 'pv': the modulation stays on it (= the lane at the new base, sample for sample)", er if xg7 is None else {"worst": diff(xa7, xg7), "moved": diff(xg7, xg)})
# a value by handle alone reaches an export (no graph)
vscene = json.loads(json.dumps(song))
for n in vscene["nodes"]:
    if n["id"] == "bass": n["vol"] = 0.37
vp = os.path.join(out, "song_v.json"); json.dump(vscene, open(vp, "w"))
xv, er = export("pvonly", pmap=HANDLES, pv="8 0.37 0.37", auto=[]); xr, _ = export("pvref", scene=vp, auto=[])
check(xv is not None and xr is not None and diff(xv, xr) == 0 and diff(xv, plain) > 1e-4, "an export takes values by handle ('pmap' + 'pv'): the same samples as the value written in the project", er if xv is None else {"worst": diff(xv, xr)})
# a macro: its lane drives two targets, sample-equal to direct lanes
P_M = [0, 0.2, 0, 3, 0.9, 0.4, 5, 0.4, 0, 8, 0.7, -0.3]
GD = {"lanes": [{"h": 0, "pts": P_M}, {"h": 1, "pts": P_M}]}
GM = {"lanes": [{"h": 6, "pts": P_M}], "macros": [{"h": 6, "routes": [{"h": 0, "a": 0, "b": 1}, {"h": 1, "a": 0, "b": 1}]}]}
AD = [{"n": "pad", "k": "vol", "pts": P_M, "map": MAP}, {"n": "acid", "k": "inst", "key": "cut", "pts": P_M, "map": [0, 1]}]
xd, _ = export("direct", pmap=HANDLES, pgraph=GD); xm, er = export("macro", pmap=HANDLES, pgraph=GM); xo, _ = export("direct_auto", auto=AD)
check(xd is not None and xm is not None and xo is not None and diff(xd, xm) == 0 and diff(xo, xm) == 0 and diff(xm, plain) > 1e-3,
      "a macro's lane drives a volume and an instrument's knob sample-equal to direct lanes (by 'pgraph' and by 'auto')", er if xm is None else {"macroVsDirect": diff(xd, xm), "macroVsAuto": diff(xo, xm)})
# a modulated macro = the modulation on the target itself
GMM = {"lanes": [{"h": 6, "pts": P_M}], "src": SRC, "routes": [{"s": "lfo", "h": 6, "d": 0.2}], "macros": [{"h": 6, "routes": [{"h": 0, "a": 0, "b": 1}]}]}
GDM = {"lanes": [{"h": 0, "pts": P_M}], "src": SRC, "routes": [{"s": "lfo", "h": 0, "d": 0.2}]}
xmm, er = export("macro_mod", pmap=HANDLES, pgraph=GMM); xdm, _ = export("direct_mod", pmap=HANDLES, pgraph=GDM)
check(xmm is not None and xdm is not None and diff(xmm, xdm) == 0, "a macro with its own LFO drives the target as the LFO on the target would", er if xmm is None else {"worst": diff(xmm, xdm)})
# a scaled and an inverted drive, the macro at a base (no lane)
GS = {"lanes": [{"h": 7, "b": 0.25}], "macros": [{"h": 7, "routes": [{"h": 0, "a": 0.2, "b": 0.6}, {"h": 1, "a": 0, "b": 1, "inv": 1}]}]}
GSD = {"lanes": [{"h": 0, "b": F32(0.2 + 0.4 * F32(0.25))}, {"h": 1, "b": F32(0.75)}]}
xs, er = export("macro_scaled", pmap=HANDLES, pgraph=GS); xsd, _ = export("macro_scaled_ref", pmap=HANDLES, pgraph=GSD)
check(xs is not None and xsd is not None and diff(xs, xsd) <= 1e-6 and diff(xs, plain) > 1e-3, "a macro at a base drives a + (b - a) * value, and 1 - value when inverted (within 1e-6 of the bases written out)", er if xs is None else {"worst": diff(xs, xsd)})

# ---- the command's answers ----
a = E.cmd(cmd="pgraph", gen=1, g=json.dumps(GRAPH1))
check(a.get("stale"), "a 'pgraph' with no table of its generation is stale", a)
a = E.cmd(cmd="pmap", gen=4, list=json.dumps(HANDLES + [{"h": 9, "n": "nosuch", "k": "vol"}]))
check(a.get("ok") and a.get("resolved") == 9 and a.get("missing") == [9], "pmap knows control handles (macros)", a)
bad = json.loads(json.dumps(GRAPH1)); bad["lanes"] += [{"h": 9, "pts": [0, 1, 0]}, {"h": 0, "pts": [2, 1, 0, 1, 0, 0]}]
bad["routes"] += [{"s": "nosuch", "h": 0, "d": 1}]; bad["src"] += [{"id": "lfo", "t": 0}, {"id": "e9", "t": "x"}]
bad["macros"] = [{"h": 0, "routes": []}, {"h": 6, "routes": [{"h": 7, "a": 0, "b": 1}, {"h": 8}]}, {"h": 7, "routes": [{"h": 8}]}]
a = E.cmd(cmd="pgraph", gen=4, g=json.dumps(bad))
check(a.get("ok") and a.get("targets") == 9 and a.get("lanes") == 5 and a.get("sources") == 3 and a.get("routes") == 7 and a.get("controls") == 2 and len(a.get("missing", [])) == 8,
      "pgraph takes what resolves and names the rest (an unknown handle, points out of order, an unknown or doubled source, a macro on a knob, a driven macro, a second driver)", a)
a = E.cmd(cmd="pgraph", gen=4, g="[1,2]")
check(a.get("ok") is False and "error" in a, "a 'pgraph' that is not an object is refused", a)
check(E.cmd(cmd="pgraph", gen=4, g=json.dumps(GRAPH1)).get("ok") and E.cmd(cmd="status")["pg"].get("on") is True, "the graph is on")
# a reloaded project keeps the table and the graph (found again by name)
pr = E.cmd(cmd="project", path=sp); st = E.cmd(cmd="status")
check(pr.get("ok") and st["pg"].get("on") and st["pg"].get("targets") == 6 and st["pv"].get("handles") == 10 and st["pv"].get("gen") == 4, "a reloaded 'pgraph' project keeps its table and graph", {"pg": st["pg"], "pv": st["pv"]})
# the two buffers: a macro on a track rendered ahead drives a knob of a live track (and one of its own)
E.cmd(cmd="pmap", gen=5, list=json.dumps(HANDLES))
G2B = {"lanes": [{"h": 7, "pts": [0, 0.2, 0, 8, 1, 0]}, {"h": 5, "b": 0.5}], "src": [dict(LFO, id="l2", node="acid", rt=1)],
       "routes": [{"s": "l2", "h": 5, "d": 0.3}, {"s": "l2", "h": 7, "d": 0.1}], "macros": [{"h": 7, "routes": [{"h": 0, "a": 0.2, "b": 0.9}, {"h": 1, "a": 0, "b": 1}]}]}
a = E.cmd(cmd="pgraph", gen=5, g=json.dumps(G2B))
t = E.cmd(cmd="twobuf", on=True, aheadMs=40, live=json.dumps(["pad"]))
E.cmd(cmd="play", beat=0); time.sleep(1.2)
for k in range(20): fire(E, cmd="pv", gen=5, e="5 %r -" % (0.3 + 0.01 * k)); time.sleep(0.01)
time.sleep(0.3); st = E.cmd(cmd="status")
check(a.get("ok") and not a.get("missing") and t.get("ok") and st.get("twoBuf", {}).get("state") == "run" and st.get("playing") and st["protect"]["nonFinite"] == 0 and st["pg"].get("noBase") == 0,
      "two buffers: a macro on the playback thread drives a live track's knob; it plays, no NaN", {"pg": st["pg"], "twoBuf": st.get("twoBuf", {}).get("state")})
E.cmd(cmd="stop"); time.sleep(0.2); E.cmd(cmd="twobuf", on=False)
# 'auto' still replaces everything
a = E.cmd(cmd="auto", list=json.dumps(AUTO1)); st = E.cmd(cmd="status")
check(a.get("ok") and a.get("lanes") == 6 and st["pg"].get("on") is False and st.get("autoLanes") == 6 and st["pg"].get("sources") == 7, "'auto' is converted into the same graph (6 lanes, their 7 modulators as sources)", st.get("pg"))
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)

# ================= part 2: live, the pad over its reference =================
def gains(rec_path, to_beat=7.5):
    rec = wav_floats(rec_path) if os.path.exists(rec_path) else []
    L = rec[0::2]
    s0 = next((i for i, x in enumerate(L) if x != 0), None); r0 = next((i for i, x in enumerate(ref) if x != 0), None)
    gs = []
    if s0 is not None and r0 is not None:
        a0 = s0 - r0
        for i in range(r0, min(len(ref), len(L) - a0, int(FPB * to_beat))):
            if abs(ref[i]) > 0.01: gs.append((i, L[a0 + i] / ref[i]))
    return gs, L
def win(gs, b0, b1): return [gv for i, gv in gs if b0 * FPB < i < b1 * FPB]
def mean(v): return sum(v) / len(v) if v else float("nan")
def jumps(gs): return [abs(gs[k + 1][1] - gs[k][1]) for k in range(len(gs) - 1) if gs[k + 1][0] - gs[k][0] == 1]
LANE = [0, 1, 0, 2, 1, 0, 2, 0.3, 0, 4, 0.3, 0, 6, 1, 0]
def lane(b): return 1.0 if b < 2 else 0.3 if b < 4 else 0.3 + 0.7 * (b - 4) / 2 if b < 6 else 1.0
PH = [{"h": 0, "n": "pad", "k": "vol", "map": [0, 1]}]
def at_beat(t0, b):
    d = t0 + b * SPB - time.perf_counter()
    if d > 0: time.sleep(d)

def run_hold(name, by_auto):
    rec = os.path.join(out, name + ".wav"); E = engine(rec)
    ok = E.cmd(cmd="open", rate=48000, buffer=128).get("ok") and E.cmd(cmd="project", path=pp).get("ok")
    if by_auto:   # the lane the old way, then the table: the lane finds its handle
        a = E.cmd(cmd="auto", list=json.dumps([{"n": "pad", "k": "vol", "pts": LANE, "map": [0, 1]}])); b = E.cmd(cmd="pmap", gen=1, list=json.dumps(PH))
    else:
        b = E.cmd(cmd="pmap", gen=1, list=json.dumps(PH)); a = E.cmd(cmd="pgraph", gen=1, g=json.dumps({"lanes": [{"h": 0, "pts": LANE}]}))
    ok = ok and a.get("ok") and b.get("ok")
    E.cmd(cmd="reset"); E.cmd(cmd="play", beat=0); t0 = time.perf_counter()
    at_beat(t0, 1.0); fire(E, cmd="ph", gen=1, h=0, on=1); fire(E, cmd="pv", gen=1, e="0 0.8 -")     # the hand takes the fader at beat 1 and puts it at 0.8
    at_beat(t0, 1.5); held = E.cmd(cmd="status")["pg"].get("held")
    at_beat(t0, 3.2); fire(E, cmd="ph", gen=1, h=0, on=0)                                            # lets go after the lane's step at beat 2
    at_beat(t0, 5.0); fire(E, cmd="pv", gen=1, e="0 0.05 -")                                         # a value without a hold while the lane plays
    at_beat(t0, 8.3); E.cmd(cmd="stop"); time.sleep(0.2)
    st = E.cmd(cmd="status"); E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    gs, _ = gains(rec)
    w = "lanes by 'auto', handles found at 'pmap'" if by_auto else "lanes by 'pgraph'"
    check(ok and held == 1 and st["pg"].get("heldQuanta", 0) > 50, "%s: the hold is seen by the value law" % w, {"held": held, "heldQuanta": st["pg"].get("heldQuanta")})
    a, b2, c = win(gs, 0.2, 0.8), win(gs, 2.2, 3.0), win(gs, 3.5, 3.9)
    check(a and abs(mean(a) - 1) < 0.01, "%s: before the hand, the lane (1)" % w, {"gain": round(mean(a), 4)})
    check(b2 and max(abs(x - 0.8) for x in b2) < 0.01, "%s: a held knob stays where the hand put it (0.8) through the lane's step to 0.3" % w, {"gain": [round(min(b2), 4), round(max(b2), 4)] if b2 else None})
    check(c and max(abs(x - 0.3) for x in c) < 0.01, "%s: on release the lane is back (0.3)" % w, {"gain": [round(min(c), 4), round(max(c), 4)] if c else None})
    err = [abs(gv - lane(i / FPB)) for i, gv in gs if 4.1 * FPB < i < 5.9 * FPB]
    check(err and max(err) < 0.003, "%s: a value sent without a hold does not disturb the playing lane (the ramp within 0.003)" % w, {"worst": round(max(err), 4) if err else None})
    j = jumps(gs)
    check(j and max(j) < 0.7 / Q * 1.5 + 0.002, "%s: no click at the take, the release or the step" % w, {"largestGainStepPerFrame": round(max(j), 4) if j else None})
run_hold("rec_hold_pg", False)
run_hold("rec_hold_auto", True)

# a modulated knob moved by 'pv' keeps its modulation; then an external source glides in
rec = os.path.join(out, "rec_mod.wav"); E = engine(rec)
ok = E.cmd(cmd="open", rate=48000, buffer=128).get("ok") and E.cmd(cmd="project", path=pp).get("ok")
E.cmd(cmd="pmap", gen=2, list=json.dumps(PH))
GLIVE = {"lanes": [{"h": 0, "b": 0.5}], "src": [dict(LFO, id="l", per=0.5), {"id": "e", "t": "x", "x": 0}, {"id": "e3", "t": "x", "x": 3}], "routes": [{"s": "l", "h": 0, "d": 0.2}, {"s": "e", "h": 0, "d": 1}]}
a = E.cmd(cmd="pgraph", gen=2, g=json.dumps(GLIVE))
E.cmd(cmd="reset"); E.cmd(cmd="play", beat=0); t0 = time.perf_counter()
at_beat(t0, 3.0); fire(E, cmd="pv", gen=2, e="0 0.3 -")
at_beat(t0, 5.5); b = E.cmd(cmd="px", req=1, gen=2, e="0 0.4 1 0.9 3 0.1"); c = E.cmd(cmd="px", req=2, gen=1, e="0 1")
at_beat(t0, 8.3); E.cmd(cmd="stop"); time.sleep(0.2)
st = E.cmd(cmd="status"); E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
gs, _ = gains(rec)
def lfo(b): return 0.2 * math.sin((b / 0.5 % 1) * 6.2832)
e1 = [abs(gv - (0.5 + lfo(i / FPB))) for i, gv in gs if 0.5 * FPB < i < 2.8 * FPB]
e2 = [abs(gv - (0.3 + lfo(i / FPB))) for i, gv in gs if 3.3 * FPB < i < 5.3 * FPB]
e3 = [abs(gv - (0.7 + lfo(i / FPB))) for i, gv in gs if 6.2 * FPB < i < 7.4 * FPB]
check(ok and a.get("ok") and not a.get("missing") and e1 and max(e1) < 0.02, "a base with an LFO on it: base + depth * source, at every quantum", {"worst": round(max(e1), 4) if e1 else None})
check(e2 and max(e2) < 0.02, "a modulated knob moved by 'pv' keeps its modulation around the new base (0.5 -> 0.3)", {"worst": round(max(e2), 4) if e2 else None})
check(b.get("values") == 2 and b.get("unknown") == 1 and c.get("stale") and e3 and max(e3) < 0.02, "an external source ('px') adds its number (0.4): base + LFO + px; unknown and stale ones are counted", {"px": b, "worst": round(max(e3), 4) if e3 else None})
j = jumps(gs)
check(j and max(j) < 0.006, "no click: the moved base and the external number glide in", {"largestGainStepPerFrame": round(max(j), 5) if j else None})
check(st["pg"]["px"].get("values") == 2 and st["protect"]["nonFinite"] == 0, "the px counters; no NaN", st["pg"].get("px"))

# the same graph sent again while playing: not one sample changes (the state goes on into the new graph)
GRE = {"lanes": [{"h": 0, "pts": LANE}], "src": [dict(LFO, id="l", per=0.5), dict(RND, id="r", node="pad", rt=1, hz=2), dict(STP, id="s", rt=2, hz=4)],
       "routes": [{"s": "l", "h": 0, "d": 0.1}, {"s": "r", "h": 0, "d": 0.1}, {"s": "s", "h": 0, "d": 0.05}]}
def play_re(name, again):
    rec = os.path.join(out, name + ".wav"); E = engine(rec)
    ok = E.cmd(cmd="open", rate=48000, buffer=128).get("ok") and E.cmd(cmd="project", path=pp).get("ok")
    E.cmd(cmd="pmap", gen=1, list=json.dumps(PH)); ok = ok and E.cmd(cmd="pgraph", gen=1, g=json.dumps(GRE)).get("ok")
    E.cmd(cmd="reset"); E.cmd(cmd="play", beat=0); t0 = time.perf_counter()
    for k in range(12):
        at_beat(t0, 0.5 + 0.5 * k)
        if again: ok = ok and E.cmd(cmd="pgraph", gen=1, g=json.dumps(GRE)).get("ok")
    at_beat(t0, 7.0); E.cmd(cmd="stop"); time.sleep(0.2)
    st = E.cmd(cmd="status"); E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    L = wav_floats(rec)[0::2]; s0 = next((i for i, x in enumerate(L) if x != 0), 0)
    return ok, L[s0:s0 + int(6 * FPB)], st
ok1, one, _ = play_re("rec_once", False); ok2, many, st = play_re("rec_again", True)
check(ok1 and ok2 and len(one) > 5 * FPB and one == many and st["pg"].get("sets") == 13, "the same graph sent 12 more times while playing: sample for sample the same sound (no click, no restart of a Note or Free source)", {"worst": diff(one, many), "sets": st["pg"].get("sets")})

# the song standing: the hand's value reaches a graph target, a macro drives, an idle graph's sources run under a held key
E = engine(os.path.join(out, "rec_stand.wav"))
ok = E.cmd(cmd="open", rate=48000, buffer=128).get("ok") and E.cmd(cmd="project", path=sp).get("ok")
E.cmd(cmd="pmap", gen=1, list=json.dumps(HANDLES))
a = E.cmd(cmd="pgraph", gen=1, g=json.dumps({"lanes": [{"h": 0, "pts": P_VOL}, {"h": 6, "b": 0.5}], "src": SRC, "routes": [{"s": "lfo", "h": 0, "d": 0.2}], "macros": [{"h": 6, "routes": [{"h": 1, "a": 0, "b": 1}]}], "idle": 1}))
fire(E, cmd="live", n="acid", t="on", p=48, v=0.8); time.sleep(0.3)
s0 = E.cmd(cmd="status"); fire(E, cmd="pv", gen=1, e="0 0.4 - 6 0.9 -"); time.sleep(0.3); s1 = E.cmd(cmd="status")
fire(E, cmd="live", n="acid", t="off", p=48, v=0)
check(ok and a.get("ok") and a.get("idle") and s1["pg"].get("standQuanta", 0) > s0["pg"].get("standQuanta", 0) > 0 and s1["pv"].get("applied") == s0["pv"].get("applied", 0) + 2 and s1["pg"].get("noBase") == 0 and s1["protect"]["nonFinite"] == 0,
      "the song stands, a key is held: the value law runs (the hand's base, the macro's drive, an idle graph's sources), no NaN", {"standQuanta": [s0["pg"].get("standQuanta"), s1["pg"].get("standQuanta")], "applied": s1["pv"].get("applied")})
E.cmd(cmd="play", beat=0); time.sleep(0.5); st = E.cmd(cmd="status")
check(st.get("playing") and st.get("autoQuanta", 0) > 50 and st["protect"]["nonFinite"] == 0, "and it plays on from there", {"autoQuanta": st.get("autoQuanta")})
E.cmd(cmd="stop"); E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)

print(json.dumps({"passed": sum(1 for x in results if x[0]), "of": len(results)}))
sys.exit(0 if all(x[0] for x in results) else 1)
