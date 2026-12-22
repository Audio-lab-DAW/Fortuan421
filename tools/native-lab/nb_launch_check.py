"""task NB launch (alengine 0.56, FT-F8b's 'NB needs'): the clip launcher's switch in 421Brain without a reload.

    python3 tools/native-lab/nb_launch_check.py build/alengine build/albus [outdir]

The 'clips' command gives one track new clips while the song plays; the thread that renders the track swaps them in before the
quantum that holds the launch point (task SPB; the old clips play until there, also when the new list has nothing before it). Checks (the engine on its null device, its output recorded): a launch sent before its point plays exactly like a
song that had the new clips from the start (sample for sample), with no reload; without it the song differs after the point;
a note the new clips no longer hold ends at once (nothing hangs); a launch sent after its point is counted late; an audio track
swaps its clips by the page's key; a track with slides or pressure, an unknown track or a missing sound is refused with
"reload":true (the page then sends the project); a reload drops what still waits; the offline render is unchanged.
"""
import json, math, os, struct, subprocess, sys, tempfile, time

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
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

SR, BPM = 48000, 120
rms = lambda x: math.sqrt(sum(v * v for v in x) / max(1, len(x)))
def beats(p, a, b, l=0.5): return [{"p": p, "s": float(s), "l": l, "v": 0.8} for s in range(a, b)]
# the page's way (ftF8bEff): the old clip until the launch point (beat 8), the new one from there (ids and cuts are the page's business)
OLD = [{"s": 0, "l": 64, "off": 0, "notes": beats(60, 0, 64)}]
NEW = [{"s": 0, "l": 8, "off": 0, "notes": beats(60, 0, 8)}, {"s": 8, "l": 56, "off": 0, "notes": [dict(n, s=n["s"]) for n in beats(67, 0, 56, 0.25)]}]

def scene(name, clips, extra_nodes=()):
    sc = {"sr": SR, "quantum": 128, "bpm": BPM, "frames": SR * 40, "master": 1, "masterFx": [],
          "nodes": [{"id": "lead", "kind": "midi", "inst": {"preset": "pad"}, "clips": clips, "vol": 0.5, "pan": 0, "fx": []}] + list(extra_nodes),
          "inputs": {"@master": [{"from": "lead"}] + [{"from": n["id"]} for n in extra_nodes]}}
    p = os.path.join(out, name + ".json"); json.dump(sc, open(p, "w")); return p

def session(name, sp, steps, secs, two=False):
    g["REC"] = os.path.join(out, name + ".wav")
    if os.path.exists(g["REC"]): os.remove(g["REC"])
    E = Engine(); time.sleep(0.2)
    E.cmd(cmd="open", rate=SR, buffer=128); r = E.cmd(cmd="project", path=sp)
    if not r.get("ok"): raise SystemExit("project: %s" % r)
    if two: E.cmd(cmd="twobuf", on=True, aheadMs=40)   # H26: the track on the playback path (its own thread swaps it)
    t0 = time.time(); E.cmd(cmd="play", beat=0)
    res = steps(E, t0) if steps else None
    while time.time() - t0 < secs: time.sleep(0.05)
    st = E.cmd(cmd="status"); E.cmd(cmd="stop"); time.sleep(0.2); E.cmd(cmd="quit"); time.sleep(0.5)
    rec = list(wav_floats(g["REC"])) if os.path.exists(g["REC"]) else []
    return rec, res, st

def first_sound(x):
    for i, v in enumerate(x):
        if abs(v) > 1e-9: return i - (i % 2)
    return -1
def aligned(a, b, frames):
    ia, ib = first_sound(a), first_sound(b)
    if ia < 0 or ib < 0: return None, None
    return a[ia:ia + 2 * frames], b[ib:ib + 2 * frames]

def at_time(t0, sec):
    while time.time() - t0 < sec: time.sleep(0.01)

# 1. a launch sent before its point (beat 8 = 4 s) plays like the new clips from the start
ref, _, _ = session("ref", scene("ref", NEW), None, 7)
def launch(E, t0):
    at_time(t0, 1.0); l0 = E.cmd(cmd="status").get("projectLoads", 0)
    a = E.cmd(cmd="clips", n="lead", node=json.dumps({"clips": NEW}), at=8)
    time.sleep(0.3); w = E.cmd(cmd="status").get("launch") or {}
    at_time(t0, 4.6); st = E.cmd(cmd="status")
    return {"answer": a, "reloads": st.get("projectLoads", 0) - l0, "launch": st.get("launch"), "waits": w}
sw, res, st = session("swap", scene("old", OLD), launch, 7)
old, _, _ = session("old", scene("old2", OLD), None, 7)
check(res["answer"].get("ok") and res["answer"].get("notes", 0) > 0, "the clips command is taken", res["answer"])
check(res["reloads"] == 0, "no reload", res)
L = res["launch"] or {}
check(L.get("applied") == 1 and L.get("late") == 0 and L.get("waiting") == 0, "it is swapped in once, at its point", L)
check(res["waits"].get("waiting") == 1 and res["waits"].get("applied") == 0, "until then it waits and the old clips play", res["waits"])
A, B = aligned(ref, sw, SR * 6)
same = A is not None and len(A) == len(B) == 2 * SR * 6 and A == B
check(same, "a launch before its point plays sample for sample like the new clips from the start (6 s, past the point)",
      {"maxDiff": max((abs(x - y) for x, y in zip(A, B)), default=None) if A else None, "rms": rms(A) if A else None})
A2, C = aligned(ref, old, SR * 6)
check(A2 is not None and A2[:2 * SR * 4 - 4096] == C[:2 * SR * 4 - 4096] and A2[2 * SR * 5:] != C[2 * SR * 5:],
      "without it the song is the same before the point and differs after it (the check can see a switch)")

sw2, res2, _ = session("swap2", scene("old3", OLD), launch, 7, two=True)
A, B = aligned(ref, sw2, SR * 6)
check(A is not None and len(A) == len(B) and A == B and (res2["launch"] or {}).get("applied") == 1,
      "the same with two buffers (H26: the playback path's thread swaps it)", {"launch": res2["launch"]})

# 2. a note the new clips no longer hold ends at once; a launch after its point is counted late
HELD = [{"s": 0, "l": 64, "off": 0, "notes": [{"p": 48, "s": 1, "l": 60, "v": 0.9}]}]
def cut(E, t0):
    at_time(t0, 2.0)
    a = E.cmd(cmd="clips", n="lead", node=json.dumps({"clips": []}), at=2)
    time.sleep(0.3); return {"answer": a, "launch": E.cmd(cmd="status").get("launch")}
hd, res, _ = session("held", scene("held", HELD), cut, 6.5)
L = res["launch"] or {}
check(res["answer"].get("ok") and L.get("ended") == 1, "the held note the new clips do not hold is ended", L)
check(L.get("late") == 1, "a launch sent after its point is counted late", L)
i0 = first_sound(hd)
seg = lambda a, b: hd[i0 + 2 * int(a * SR): i0 + 2 * int(b * SR)]
check(rms(seg(0.8, 1.4)) > 1e-3 and rms(seg(4.5, 5.5)) < 1e-5, "it sounded before and nothing hangs after (still playing)", {"before": rms(seg(0.8, 1.4)), "after": rms(seg(4.5, 5.5))})

# 3. an audio track swaps its clips by the page's key; refusals
def wav(path, secs, f):
    n = int(SR * secs); d = b"".join(struct.pack("<ff", 0.3 * math.sin(2 * math.pi * f * i / SR), 0.3 * math.sin(2 * math.pi * f * i / SR)) for i in range(n))
    h = b"RIFF" + struct.pack("<I", 36 + len(d)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 3, 2, SR, SR * 8, 8, 32) + b"data" + struct.pack("<I", len(d))
    open(path, "wb").write(h + d)
wav(os.path.join(out, "nbA_1.wav"), 1.0, 220); wav(os.path.join(out, "nbB_2.wav"), 1.0, 330)
AUD = {"id": "drums", "kind": "audio", "vol": 1, "pan": 0, "fx": [], "aclips": [{"file": "nbA_1.wav", "at": 0, "off": 0, "dur": 1.0}]}
SLIDE = {"id": "slide", "kind": "midi", "inst": {"preset": "pad"}, "vol": 0.5, "pan": 0, "fx": [],
         "clips": [{"s": 0, "l": 8, "off": 0, "notes": [{"p": 60, "s": 0, "l": 1, "v": 0.8, "nex": {"ps": [[0, 0], [1, 2]]}}]}]}
def audio(E, t0):
    at_time(t0, 0.3)
    r = {"aud": E.cmd(cmd="clips", n="drums", node=json.dumps({"aclips": [{"key": "nbA_1", "at": 0, "off": 0, "dur": 1.0}, {"key": "nbB:2", "at": 4, "off": 0, "dur": 1.0}]}), at=4)}
    r["slide"] = E.cmd(cmd="clips", n="slide", node=json.dumps({"clips": []}))
    r["nex"] = E.cmd(cmd="clips", n="lead", node=json.dumps({"clips": SLIDE["clips"]}))
    r["unknown"] = E.cmd(cmd="clips", n="nobody", node=json.dumps({"clips": []}))
    r["missing"] = E.cmd(cmd="clips", n="drums", node=json.dumps({"aclips": [{"key": "not-here", "at": 0}]}))
    time.sleep(0.3); r["launch"] = E.cmd(cmd="status").get("launch")
    return r
au, res, _ = session("audio", scene("audio", [], [AUD, SLIDE]), audio, 3.2)
check(res["aud"].get("ok") and res["aud"].get("audioClips") == 2, "an audio track's clips swap by the page's key (the shell's safeKey rule)", res["aud"])
refused = all(res[k].get("ok") is False and res[k].get("reload") is True for k in ("slide", "nex", "unknown", "missing"))
check(refused, "a track with slides, clips with slides, an unknown track, a missing sound: refused with reload", {k: res[k] for k in ("slide", "nex", "unknown", "missing")})
check((res["launch"] or {}).get("refused") == 4, "the refusals are counted", res["launch"])
i0 = first_sound(au); s2 = au[i0 + 2 * int(2.05 * SR): i0 + 2 * int(2.9 * SR)]
check(rms(s2) > 0.1, "the new audio clip plays at beat 4", {"rms": rms(s2)})

# 4. a reload drops a swap that still waits (stopped: nothing renders, so it waits), and the export is unchanged
E = Engine(); time.sleep(0.2); E.cmd(cmd="open", rate=SR, buffer=128); sp = scene("drop", OLD); E.cmd(cmd="project", path=sp)
a = E.cmd(cmd="clips", n="lead", node=json.dumps({"clips": NEW}), at=8)
w1 = (E.cmd(cmd="status").get("launch") or {}).get("waiting")
E.cmd(cmd="project", path=sp); L = E.cmd(cmd="status").get("launch") or {}
check(a.get("ok") and w1 == 1 and L.get("waiting") == 0 and L.get("dropped") == 1, "stopped, a swap waits; a reload drops it", {"w1": w1, "launch": L})
def bounce(path):
    r = E.cmd(timeout=120, cmd="bounce", out=path, to=12, tail=0.5); time.sleep(0.2); return r
b1 = bounce(os.path.join(out, "b1.wav"))
r = subprocess.run([albus, sp, os.path.join(out, "albus.wav")], capture_output=True, text=True)
E.cmd(cmd="quit")
check(b1.get("ok") and r.returncode == 0, "the export and albus run", {"bounce": b1, "albus": r.stderr[-300:]})
bb = list(wav_floats(os.path.join(out, "b1.wav"))); ab = list(wav_floats(os.path.join(out, "albus.wav")))
check(len(bb) > 0 and bb == ab[:len(bb)], "the offline render of the old clips is unchanged (export = albus, sample for sample)", {"n": len(bb), "m": len(ab)})

bad = [w for ok, w in results if not ok]
print("nb_launch_check: %d/%d ok" % (len(results) - len(bad), len(results)))
sys.exit(1 if bad else 0)
