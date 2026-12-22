"""The automatic background freeze (22 Dec 2026, thalamus/parts/freeze.inc): a costly track nobody edits plays from a recording made
while the song stands. Any machine; the engine on its null device. CI runs it, also under TSan.

    python3 tools/native-lab/nb_autofreeze_check.py build/alengine build/albus [outdir]

Checks: nothing is frozen before a track's cost is known; the tracks that listen to another one are left alone; a frozen song is the
offline render (the difference is under -60 dB) from the start, from the middle, and round a loop; the frozen tracks cost next to
nothing; a knob, a key, a clip edit and new automation bring their track back at once and only that one, without a click; a selected
track comes back unheard; a fader does not; undo takes the old recording again; Play during a recording starts at once and
the recording gives up; off gives every track back and empties the folder; the scene the engine was given is never written.
"""
import copy, hashlib, json, os, subprocess, sys, tempfile, time
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "nb_twobuf_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_twobuf_check.py")}
exec(compile(src[:src.index("# A: nothing live")], "helpers", "exec"), g)
engine, scene, SLOW = g["engine"], g["scene"], g["SLOW"]
SAN = os.environ.get("AL_EDIT_ASAN") == "1"   # a sanitizer build is too slow to be in time: what needs that is not judged
SR, BPM = 48000, scene["bpm"]
FPB = SR * 60.0 / BPM
results, count = [], [0]
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:700]), flush=True)
def put(s):
    count[0] += 1; p = os.path.join(out, "frz%d.json" % count[0]); json.dump(s, open(p, "w")); return p
def wav(p):
    b = open(p, "rb").read(); i = b.index(b"data"); n = min(int.from_bytes(b[i + 4:i + 8], "little"), len(b) - i - 8)
    return np.frombuffer(b[i + 8:i + 8 + n // 8 * 8], dtype="<f4").reshape(-1, 2).astype(np.float64)
def offline(s):
    p = put(s); r = subprocess.run([albus, p, p + ".wav"], capture_output=True, text=True)
    if r.returncode: raise SystemExit("albus: " + r.stderr[-800:])
    return wav(p + ".wav")
def node(s, i): return next(n for n in s["nodes"] if n["id"] == i)
db = lambda x: round(20 * float(np.log10(max(x, 1e-9))), 1)
rms = lambda x: float(np.sqrt(np.mean(x * x))) if len(x) else 0.0

class Song:
    """an engine with the song, its recordings in a folder of their own"""
    def __init__(self, name, s, least=0.00002):   # so low that every track counts as heavy, on a fast machine too
        self.dir = os.path.join(out, name + "-frz"); self.least = least; self.scene = s
        for f in os.listdir(self.dir) if os.path.isdir(self.dir) else []: os.remove(os.path.join(self.dir, f))
        self.E = engine(name); self.E.cmd(cmd="open", rate=SR, buffer=128); self.E.cmd(cmd="project", path=put(s)); self.E.cmd(cmd="twobuf", on=True, aheadMs=40)
    def step(self): return self.E.cmd(cmd="freeze", dir=self.dir, min=self.least, timeout=60)
    def freeze(self):   # until there is nothing left to do; the answers
        a = []
        for _ in range(60):
            r = self.step(); a.append(r)
            if r.get("idle") or r.get("dirty") or not r.get("ok"): break
            if r.get("busy"): time.sleep(0.1)
        time.sleep(0.15); return a
    def state(self): return {t["id"]: t for t in self.E.cmd(cmd="freeze", state=True)["tracks"]}
    def on(self): return sorted(k for k, t in self.state().items() if t["state"] == 1)
    def play(self, beat, secs): self.E.cmd(cmd="play", beat=beat, inMs=60); time.sleep(secs * SLOW)
    def stop(self): self.E.cmd(cmd="stop"); time.sleep(0.25)
    def files(self): return sorted(os.listdir(self.dir)) if os.path.isdir(self.dir) else []
    def end(self):
        self.E.cmd(cmd="close"); self.E.cmd(cmd="quit"); self.E.p.wait(20); return wav(self.E.rec)

def passes(rec):   # the stretches that sound, one per Play (0.2 s of silence between two)
    loud = np.flatnonzero(np.abs(rec).max(axis=1) > 0)
    if not len(loud): return []
    cut = np.flatnonzero(np.diff(loud) > SR // 5); a = np.r_[loud[0], loud[cut + 1]]; b = np.r_[loud[cut], loud[-1]]
    return [rec[i:j + 1] for i, j in zip(a, b)]
def against(x, ref, at=0, secs=None):
    """x (one Play) against the offline render from frame `at`: lined up by the first loud part; the difference under the sound, dB"""
    n = min(len(x), len(ref) - at, int((secs or 99) * SR)) - 6000; r = ref[at:at + n + 4096]; best = (1e9, 0)
    probe = slice(9000, min(n, 33000))
    for lag in range(-3000, 3001):
        a = probe.start + lag
        if a < 0 or probe.stop + lag > len(x): continue
        d = np.abs(x[a:probe.stop + lag:97, 0] - r[probe.start:probe.stop:97, 0]).max()
        if d < best[0]: best = (d, lag)
    lag = best[1]; s = max(1200, 1200 - lag); y = x[s + lag:n + lag]; z = r[s:s + len(y)]; y = y[:len(z)]
    return db(rms(y - z) / max(rms(z), 1e-9)), len(z) / SR

# the song without devices that make random numbers; the ducker's track listens to the kick
ref = offline(scene); quiet = put(scene); sha = hashlib.sha256(open(quiet, "rb").read()).hexdigest()

# 1: which tracks, and the same sound
S = Song("a", scene)
r = S.step(); check(r.get("idle") and not S.on(), "nothing is frozen before a track's cost is known", r)
S.play(0, 3.0); S.stop(); before = S.state()
steps = S.freeze(); on = S.on(); st = S.state()
check(on == ["acid", "drums", "kick", "loop", "pad"], "the tracks play from recordings", on)
check(st["bass"]["state"] == 0 and "another track" in st["bass"]["why"], "a track that listens to another one is left alone", st["bass"])
check(sum(1 for x in steps if x.get("made")) == 5 and len(S.files()) == 5, "one recording at a time, each kept in the folder", [x.get("made") for x in steps])
c0 = S.E.cmd(cmd="status").get("costs"); S.play(0, 3.2); s1 = S.E.cmd(cmd="status"); S.stop()
cost = lambda c, i: sum(x["us"] for x in c or [] if x["track"] == i)
was = {k: v["share"] for k, v in before.items()}; now = {k: cost(s1["costs"], k) * 1e-6 / (128 / SR) for k in on}
check(SAN or sum(now.values()) < 0.35 * sum(was[k] for k in on), "a frozen track costs next to nothing", {"before": {k: round(was[k], 4) for k in on}, "frozen": {k: round(v, 4) for k, v in now.items()}})
check(SAN or s1["twoBuf"]["late"] == 0 and s1["protect"]["nonFinite"] == 0, "nothing late, no NaN", s1["twoBuf"]["late"])
S.play(6, 2.0); S.stop()
rec = passes(S.end())
if not SAN:
    d = against(rec[1], ref); check(d[0] < -60 and d[1] > 2.4, "frozen, the song is the offline render", {"dB": d[0], "s": round(d[1], 2)})
    d = against(rec[2], ref, int(6 * FPB)); check(d[1] > 1.4 and d[0] < -20, "from the middle (the ducked bass is still live and starts afresh)", {"dB": d[0], "s": round(d[1], 2)})

# 2: a loop, frozen against live
def loop(name, frozen, song):
    S = Song(name, song); S.E.cmd(cmd="loop", on=True, a=2, b=5)
    if frozen: S.play(0, 1.5); S.stop(); S.freeze(); fr = S.on()
    else: fr = []
    S.play(0, 5.0); S.stop(); st = S.on(); return passes(S.end())[-1], fr, st
solo = copy.deepcopy(scene); solo["nodes"] = [n for n in solo["nodes"] if n["id"] in ("kick", "acid", "loop")]; solo["inputs"]["@master"] = [{"from": n["id"]} for n in solo["nodes"]]; solo["masterFx"] = []
a, fr, still = loop("loopf", True, solo); b, _, _ = loop("loopl", False, solo)
check(fr == ["acid", "kick", "loop"] and still == fr, "round a loop the tracks stay frozen", [fr, still])
if not SAN:
    # The first time round, the engine has already rendered up to 127 frames past the loop's end when it jumps (how many depends on where
    # Play began), so an echo there lies up to 2.7 ms off, live too. Every later pass is the same again, so the match is asked from the
    # second jump on. The acid's oscillator runs on where it was, so its waves lie elsewhere in every pass, live too: the exact match is asked of the
    # clip track, with an echo that rings from the loop's end into its start
    # one whole pass: the Stop after it falls a few ms earlier or later in every run
    tail = copy.deepcopy(solo); tail["nodes"] = [node(tail, "loop")]; tail["inputs"]["@master"] = [{"from": "loop"}]; tail["nodes"][0]["aclips"][0].update(at=2, dur=1.2)
    tail["nodes"][0]["fx"] = [{"type": "delay", "p": {"sync": "1/8", "feedback": 60, "mix": 40, "lowcut": 200, "highcut": 6000}}]
    x, f2, _ = loop("tailf", True, tail); y, _, _ = loop("taill", False, tail)
    one = int(3 * FPB); k = 2 * one; n = min(len(x), len(y), k + one); d = db(rms(x[k:n] - y[k:n]) / rms(y[k:n]))
    check(f2 == ["loop"] and d < -40 and n - k > SR, "a loop from recordings is the loop played live, echoes over the wrap too", {"dB": d, "s": round((n - k) / SR, 2)})
    big = lambda x: float(np.abs(np.diff(x[int(5.1 * FPB):], axis=0)).max()); check(big(a) < 1.15 * big(b) + 0.01, "no click where it wraps", [round(big(a), 3), round(big(b), 3)])

# 3: what brings a track back, and what does not
S = Song("b", scene); S.play(0, 2.0); S.stop(); S.freeze(); all5 = S.on()
def during(what, fn, gone, wait=0.35):
    S.play(0, 0.5); fn(); time.sleep(wait * SLOW); left = S.on(); S.stop()
    check(left == sorted(set(all5) - set(gone)), what, left); return left
E = S.E
during("a fader and a pan leave the recording", lambda: E.cmd(cmd="params", seq=1, list=json.dumps([{"n": "acid", "k": "vol", "v": 0.3}, {"n": "pad", "k": "pan", "v": 0.4}])), [])
during("a knob brings its track back at once", lambda: E.cmd(cmd="params", seq=2, list=json.dumps([{"n": "acid", "k": "fx", "i": 0, "p": {"mix": 45}}])), ["acid"])
r = S.freeze()[-1]; check(r.get("dirty") and "acid" not in S.on(), "a knob the scene does not know yet: the scene is asked for first", r)
knob = copy.deepcopy(scene); node(knob, "acid")["fx"][0]["p"]["mix"] = 45; w = E.cmd(cmd="edit", path=put(knob)); r = S.freeze()
check(any(x.get("made") == "acid" for x in r) and S.on() == all5, "with the scene the track is recorded again, the others are not", [w.get("way"), [x.get("made") for x in r if x.get("made")]])
E.cmd(cmd="edit", path=put(scene)); r = S.freeze(); check(not any(x.get("made") for x in r) and S.on() == all5, "undo: the recording from before is taken again", [x.get("made") for x in r])
during("a key brings its track back", lambda: E.cmd(cmd="live", n="pad", t="on", p=60, v=0.8, req=1), ["pad"]); E.cmd(cmd="live", n="pad", t="off", p=60, req=2)
time.sleep(3.2); S.freeze(); check(S.on() == all5, "and it is frozen again later, without another recording", S.on())
moved = copy.deepcopy(scene); node(moved, "drums")["clips"][0]["notes"][3]["p"] = 40
during("an edited clip brings its track back", lambda: E.cmd(cmd="edit", path=put(moved)), ["drums"]); E.cmd(cmd="edit", path=put(scene)); S.freeze()
lane = [{"n": "pad", "k": "fx", "i": 0, "key": "freq", "map": [200, 8000], "pts": [0, 0.2, 0, 8, 0.9, 0]}]
during("new automation on a device brings its track back", lambda: E.cmd(cmd="auto", list=json.dumps(lane)), ["pad"]); E.cmd(cmd="auto", list="[]"); S.freeze()
during("an edit of another track leaves the rest frozen", lambda: E.cmd(cmd="edit", path=put(dict(copy.deepcopy(scene), nodes=copy.deepcopy(scene["nodes"]) + [{"id": "new", "kind": "audio", "vol": 1, "pan": 0, "fx": []}],
       inputs={"@master": scene["inputs"]["@master"] + [{"from": "new"}]}))), []); E.cmd(cmd="edit", path=put(scene)); S.freeze()
during("a selected track runs under its recording first", lambda: E.cmd(cmd="twobuf", live=json.dumps(["kick"])), ["kick"]); S.freeze()
check("kick" not in S.on(), "while it is selected it is not frozen", S.on()); E.cmd(cmd="twobuf", live="[]"); S.freeze(); check(S.on() == all5, "afterwards it is", S.on())
r = E.cmd(cmd="freeze", off=True, dir=S.dir); time.sleep(0.2); check(r.get("ok") and not S.on() and not S.files(), "off: every track plays itself, the folder is empty", [S.on(), S.files()])
S.end()

# 4: the way back is heard as nothing at all: a track selected in the middle of its notes, against the render
if not SAN:
    one = copy.deepcopy(solo); one["nodes"] = [n for n in one["nodes"] if n["id"] == "loop"]; node(one, "loop")["aclips"][0].update(at=0, off=0, dur=6.0); one["inputs"]["@master"] = [{"from": "loop"}]; r1 = offline(one)
    S = Song("c", one); S.play(0, 1.6); S.stop(); S.freeze(); fr = S.on()
    S.play(0, 0.7); S.E.cmd(cmd="twobuf", live=json.dumps(["loop"])); time.sleep(4.2); back = S.state()["loop"]["state"]; S.stop(); x = passes(S.end())[-1]
    d = against(x, r1); check(fr == ["loop"] and back == 0 and d[0] < -60, "selected while it plays: back on the track itself after 3 s, no difference in the sound", {"dB": d[0], "s": round(d[1], 2), "state": back})

# 5: Play during a recording
long = copy.deepcopy(solo)
for n in long["nodes"]:
    if n["id"] == "acid": n["clips"][0]["l"] = 2000; n["clips"][0]["notes"] = [dict(x, s=x["s"] + 16 * k) for k in range(125) for x in n["clips"][0]["notes"]]
S = Song("d", long); S.play(0, 1.6); S.stop(); E = S.E
import threading
got = []; t = threading.Thread(target=lambda: got.append([S.step() for _ in range(1)])); first = None
for _ in range(6):
    t = threading.Thread(target=lambda: got.append(S.step())); t.start(); time.sleep(0.12)
    if E.cmd(cmd="status").get("exporting", True) and t.is_alive(): first = time.time(); r = E.cmd(cmd="play", beat=0, inMs=0); ms = (time.time() - first) * 1000; t.join(); break
    t.join()
check(first is not None and r.get("ok") and got[-1].get("cancelled") and (SAN or ms < 60), "Play while a recording is made: it starts at once, the recording gives up", {"ms": round(ms, 1) if first else None, "answer": got[-1]})
b = S.step(); check(b.get("busy"), "nothing is recorded while the song plays", b); time.sleep(0.5); st = E.cmd(cmd="status"); check(SAN or st["twoBuf"]["late"] == 0, "nothing late", st["twoBuf"]["late"]); S.stop(); S.end()
check(hashlib.sha256(open(quiet, "rb").read()).hexdigest() == sha, "the scene file is as it was")

bad = [w for ok, w in results if not ok]
print("%d checks, %d failed" % (len(results), len(bad)), flush=True)
sys.exit(1 if bad else 0)
