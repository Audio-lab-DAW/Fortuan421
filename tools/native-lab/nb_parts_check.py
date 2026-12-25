"""Live with parts in 421Thalamus (alengine 1.78, native/engine/thalamus/parts/live.inc). Any machine; null device, about 60 s.

    python3 tools/native-lab/nb_parts_check.py build/alengine build/albus [outdir]

The song's parts are played in another order than they stand: the part that plays goes round, a waiting one takes over at a point of
the bar, tracks are held. What the device played is compared sample for sample with an offline render of a song in which the same
parts are written out one after the other. With the playback path off and on (two buffers). Beats are 24000 frames, no multiple of
the 128 a quantum has, so nearly every seam lies inside one.
  - a part three times, then the next, then one from beside the song, then back: same sound; nothing loaded, nothing late
  - a held track goes on round its own part while the others switch; let go it plays with them again
  - a take-over on a named bar in the middle of a part; "now"; 100 take-overs without a load
  - "stop": everything rests at the part's end; leaving goes on with the song; the clock says part, round and beat
  - an edit (a track more) while Live runs and a track is held: same sound
  - a recording cut in the middle leaves no step
"""
import json, os, re, subprocess, sys, tempfile, threading, time
import numpy as np

exe, albus = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
HERE = os.path.dirname(os.path.abspath(__file__)); sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Base = g["Engine"]; wav = lambda p: np.array(g["wav_floats"](p), dtype=np.float64).reshape(-1, 2)
results, lock = [], threading.Lock()
def check(ok, what, extra=None):
    with lock: results.append((bool(ok), what)); print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:500]), flush=True)

SR, FPB = 48000, 24000
def note(p, s, l, v=0.8): return {"p": p, "s": s, "l": l, "v": v}
# the song: part A 0..4, part B 4..12, part C 16..19 beside the song. Notes reach over the ends of the parts
NOTES = {
    "keys": [note(60 + 2 * i, i * 0.5, 0.75) for i in range(8)] + [note(72 - i, 4 + i, 1.5) for i in range(8)] + [note(50 + i, 16 + i * 0.25, 0.3) for i in range(12)],
    "bass": [note(36, 0, 3.9), note(38, 4, 2), note(43, 6, 7), note(33, 16, 1), note(35, 17.5, 1.5)],
    "hits": [note(48, i * 0.25, 0.1) for i in range(76) if i < 48 or i >= 64],
}
PARTS = {"A": (0, 4), "B": (4, 12), "C": (16, 19), "D": (5.3, 7), "E": (8.1, 10)}
SOUND = os.path.join(out, "tone.wav")
def write_wav(p, x):
    import struct
    d = np.asarray(x, dtype="<f4").tobytes(); n = len(x[0]) if x.ndim > 1 else 1
    open(p, "wb").write(b"RIFF" + struct.pack("<I", 36 + len(d)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 3, n, SR, SR * 4 * n, 4 * n, 32) + b"data" + struct.pack("<I", len(d)) + d)
t = np.arange(SR * 12) / SR
write_wav(SOUND, np.stack([0.3 * np.sin(2 * np.pi * 111 * t), 0.3 * np.cos(2 * np.pi * 93 * t)], 1).astype("<f4"))
ACLIPS = [(0, 3, 0.5), (4, 8, 2.0), (16.5, 2, 1.0)]   # at, len (beats), where in the file (s)

def scene(name, notes, aclips, extra=0, frames=SR * 40):
    N = [{"id": "keys", "kind": "midi", "inst": {"preset": "pad"}, "vol": 0.5, "pan": -0.2, "fx": [{"type": "delay", "id": "d", "p": {}}], "clips": [{"s": 0, "l": 400, "off": 0, "notes": notes["keys"]}]},
         {"id": "bass", "kind": "midi", "inst": {"preset": "psyb"}, "vol": 0.6, "pan": 0, "fx": [], "clips": [{"s": 0, "l": 400, "off": 0, "notes": notes["bass"]}]},
         {"id": "hits", "kind": "midi", "inst": {"preset": "pluck"}, "vol": 0.5, "pan": 0.3, "fx": [{"type": "reverb", "id": "r", "p": {}}], "clips": [{"s": 0, "l": 400, "off": 0, "notes": notes["hits"]}]},
         {"id": "tape", "kind": "audio", "vol": 0.5, "pan": 0, "fx": [], "aclips": [{"file": SOUND, "at": a, "off": o, "dur": l * FPB / SR, "gain": 0.8} for a, l, o in aclips]}]
    for i in range(extra): N.append({"id": "new%d" % i, "kind": "audio", "vol": 0.5, "pan": 0, "fx": []})
    s = {"sr": SR, "quantum": 128, "bpm": 120, "frames": frames, "master": 0.8, "masterFx": [], "nodes": N, "inputs": {"@master": [{"from": n["id"]} for n in N]}}
    p = os.path.join(out, name + ".json"); json.dump(s, open(p, "w")); return p
SOLO = os.environ.get("SOLO")
if SOLO: NOTES = {k: v if k == SOLO else [] for k, v in NOTES.items()}; ACLIPS = ACLIPS if SOLO == "tape" else []
SONG, SONG2, NOTAPE, TAPE = scene("song", NOTES, ACLIPS), scene("song2", NOTES, ACLIPS, 1), scene("notape", NOTES, []), scene("tape", {k: [] for k in NOTES}, ACLIPS)

# rounds: [(from beat, to beat)] in the order they sound, for all tracks or one by its id ("tape" and the notes cut at the ends)
def written(name, rounds, own={}, beats=80, tape=True):
    def lay(segs, items, make):
        res, at = [], 0.0
        for a, b in segs:
            for x in items: res += make(x, a, b, at)
            at += b - a
        return res
    def nt(x, a, b, at):
        if not a <= x["s"] < b: return []
        return [note(x["p"], x["s"] - a + at, min(x["l"], b - x["s"]), x["v"])]
    def ac(x, a, b, at):
        s, e = max(x[0], a), min(x[0] + x[1], b)
        return [(s - a + at, e - s, x[2] + (s - x[0]) * FPB / SR)] if e > s else []
    p = scene(name, {k: lay(own.get(k, rounds), v, nt) for k, v in NOTES.items()}, lay(own.get("tape", rounds), ACLIPS if tape else [], ac), 0, int(beats * FPB))
    w = os.path.join(out, name + ".wav"); r = subprocess.run([albus, p, w], capture_output=True, text=True)
    if r.returncode: raise SystemExit("albus: " + r.stderr[-1000:])
    return wav(w)

class Live:
    def __init__(self, name, two, song=None):
        self.rec = os.path.join(out, name + "-rec.wav")
        if os.path.exists(self.rec): os.remove(self.rec)
        E = Base.__new__(Base); E.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1, env=dict(os.environ, AL_NULL_RECORD=self.rec))
        E.answers = []; E.cv = threading.Condition(); threading.Thread(target=E._read, daemon=True).start(); time.sleep(0.2)
        self.E, self.id, self.hold = E, 0, []
        E.cmd(cmd="open", rate=SR, buffer=128); r = E.cmd(cmd="project", path=song or SONG)
        if not r.get("ok"): raise SystemExit("project: %s" % r)
        if two: E.cmd(cmd="twobuf", on=True, aheadMs=40)
    def part(self, p): a, b = PARTS[p]; return {"a": a, "b": b}
    def send(self, cur, nxt=None, **k):
        s = {"on": 1, "id": self.id, **self.part(cur), "hold": self.hold}
        if nxt: s["next"] = {"id": self.id + 1, **(self.part(nxt) if nxt in PARTS else {}), **k}
        r = self.E.cmd(cmd="parts", list=json.dumps(s))
        if not r.get("ok"): raise SystemExit("parts: %s" % r)
    def start(self, cur, nxt=None, **k): self.id += 1; self.send(cur, nxt, **k); self.E.cmd(cmd="play", beat=PARTS[cur][0], inMs=100)
    def now(self): return self.E.cmd(cmd="status").get("parts", {})
    def taken(self, secs=20):   # waits until the waiting part has taken over; it is the one that plays now
        t0 = time.time()
        while time.time() - t0 < secs:
            if self.now().get("made") == self.id + 1: self.id += 1; return True
            time.sleep(0.02)
        return False
    def end(self): st = self.E.cmd(cmd="status"); self.E.cmd(cmd="stop"); time.sleep(0.15); self.E.cmd(cmd="close"); self.E.cmd(cmd="quit"); self.E.p.wait(10); return wav(self.rec), st

def same(rec, ref, secs):
    f = lambda x: int(np.argmax(np.abs(x).max(1) > 1e-9)); a, b = f(rec), f(ref); n = min(len(rec) - a, len(ref) - b, int(secs * SR))
    d = np.abs(rec[a:a + n] - ref[b:b + n]).max(1); w = float(d.max()) if n else 9.0; bad = np.nonzero(d > 2e-6)[0]
    return n >= int(secs * SR) and w <= 2e-6, {"compared_s": round(n / SR, 2), "worst": w, "first_at_beat": round(float(bad[0]) / FPB, 4) if len(bad) else None}
def calm(st): return st.get("loads", 1) <= 1 and st.get("protect", {}).get("nonFinite", 1) == 0 and st.get("twoBuf", {}).get("late", 0) == 0

def order(two):
    tag = "two buffers: " if two else "one path: "; L = Live("order%d" % two, two)
    L.start("A", "B", **{"pass": 3}); ok = L.taken(); L.send("B", "C", **{"pass": 1}); ok &= L.taken(); L.send("C", "A", **{"pass": 2}); ok &= L.taken(); L.send("A"); time.sleep(2.5)
    now = L.now(); rec, st = L.end(); A, B, C = PARTS["A"], PARTS["B"], PARTS["C"]
    good, how = same(rec, written("order%d" % two, [A, A, A, B, C, C, A, A]), 14.5)
    check(ok and good, tag + "A three times, B, C from beside the song twice, A: the written-out song, sample for sample", how); check(calm(st), tag + "nothing loaded, nothing late", {"loads": st.get("loads"), "twoBuf": st.get("twoBuf", {}).get("late")})
    check(now.get("on") and now.get("id") == L.id and now.get("round", 0) >= 1 and 0 <= now.get("beat", -1) < 4, tag + "the clock says part, round and beat", now)

def held(two):
    tag = "two buffers: " if two else "one path: "; L = Live("held%d" % two, two); A, B, C = PARTS["A"], PARTS["B"], PARTS["C"]
    L.start("C", "A", **{"pass": 1}); time.sleep(0.4); L.hold = [{"n": k, "a": 16, "b": 19} for k in ("hits", "bass", "tape")]; L.send("C", "A", **{"pass": 1}); ok = L.taken(); L.send("A", "B", **{"pass": 2}); ok &= L.taken(); L.send("B"); time.sleep(2)
    L.hold = L.hold[:1]; L.send("B"); time.sleep(1.5); rec, st = L.end(); H = [C] * 12
    good, how = same(rec, written("held%d" % two, [C, A, A, B, B], {"hits": H, "bass": H, "tape": H}), 6.9)
    check(ok and good, tag + "three held tracks go on round their 3 beats while the others play 4 and 8", how); check(calm(st), tag + "held: nothing loaded, nothing late")

def bars(two):
    tag = "two buffers: " if two else "one path: "; L = Live("bars%d" % two, two, NOTAPE); A, B, C = PARTS["A"], PARTS["B"], PARTS["C"]
    L.start("B", "C", at=[8]); ok = L.taken(); L.send("C", "B", at=[18]); ok &= L.taken(); L.send("B"); time.sleep(2)
    L.send("B", "x", stop=1); t0 = time.time()
    while time.time() - t0 < 8 and not L.now().get("rest"): time.sleep(0.02)
    rest = L.now(); L.id += 1; time.sleep(1.2); rec, st = L.end()
    w = written("bars%d" % two, [(4, 8), (16, 18), B], beats=24, tape=False); good, how = same(rec, w, 7.9)
    check(ok and good, tag + "the next part takes over at beat 8 of B and at beat 18 of C, not at their ends; then the stop: what rings goes on", how); check(rest.get("rest") and calm(st), tag + "the rule 'stop' rests", rest)

def edit(two):
    tag = "two buffers: " if two else "one path: "; L = Live("edit%d" % two, two); A, B, C = PARTS["A"], PARTS["B"], PARTS["C"]
    L.start("C", "A", **{"pass": 1}); time.sleep(0.4); L.hold = [{"n": "hits", "a": 16, "b": 19}]; L.send("C", "A", **{"pass": 1}); ok = L.taken(); L.send("A", "B", **{"pass": 2}); time.sleep(0.7); r = L.E.cmd(cmd="project", path=SONG2); ok &= L.taken(); L.send("B"); time.sleep(2.2); rec, st = L.end()
    good, how = same(rec, written("edit%d" % two, [C, A, A, B, B], {"hits": [C] * 12}), 6.9); check(ok and good, tag + "a track added while one is held: the same sound", dict(how, way=r.get("way")))

def many(two):
    tag = "two buffers: " if two else "one path: "; L = Live("many%d" % two, two); L.start("A", "B", now=1); n = 0; names = ["B", "C", "A"]
    for i in range(100):
        if not L.taken(2): break
        n += 1; L.send(names[i % 3], names[(i + 1) % 3], now=1)
    time.sleep(0.3); L.E.cmd(cmd="parts", list=json.dumps({"on": 0, "to": 0})); time.sleep(1.2); now = L.now(); beat = L.E.cmd(cmd="status").get("beat", 99); rec, st = L.end()
    x = np.abs(np.diff(rec, axis=0)).max(); check(n == 100 and calm(st), tag + "100 take-overs at once, none loads the song, nothing late", {"n": n, "loads": st.get("loads"), "biggestStep": round(float(x), 3)})
    check(not now.get("on") and 1.5 < beat < 4, tag + "Live off: the song plays on from its start", {"beat": beat})

def soft():
    L = Live("soft", False, TAPE); L.start("D", "E", at=[6.4]); L.taken(); L.send("E"); time.sleep(1.6); rec, st = L.end()
    a = int(np.argmax(np.abs(rec).max(1) > 1e-9)); d = np.abs(np.diff(rec[a + 100:a + int(2 * SR)], axis=0)).max(); check(0 < d < 0.02, "a recording cut in the middle leaves no step", {"biggestStep": round(float(d), 4)})

jobs = [(f, (two,)) for f in (order, held, bars, edit, many) for two in (False, True)] + [(soft, ())]
only = os.environ.get("ONLY")
for i in range(0, len(jobs), 3):   # three engines at a time
    T = [threading.Thread(target=f, args=a) for f, a in jobs[i:i + 3] if not only or f.__name__ in only.split(",")]
    for x in T: x.start()
    for x in T: x.join()
bad = [w for ok, w in results if not ok]; print("nb_parts_check: %d checks, %d failed" % (len(results), len(bad))); sys.exit(1 if bad or not results else 0)
