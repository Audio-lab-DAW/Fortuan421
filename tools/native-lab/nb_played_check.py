"""Reduced latency for the track that is played or sung on (alengine 1.76; before, 0.25's played-track rule). Any machine;
the engine on its null device, its output recorded (AL_NULL_RECORD).

    python3 tools/native-lab/nb_played_check.py build/alengine build/albus [outdir]

A song in which a track waits HOLD frames (as it does for a slower one). When the app names that track ({"cmd":"played"}), a key or the
input is heard HOLD frames sooner and the track's own clips still play in time with the others: from Play, in every pass of a
loop, after an edit while it plays, and when it is switched in mid-song by its first key or by arming it. Switched off
({"on":false}), stopped or exported, nothing changes.
"""
import json, os, struct, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
EngineBase, wav_floats = g["Engine"], g["wav_floats"]
SR = 48000
results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:300]), flush=True)

def wav(path, xs):
    d = struct.pack("<%df" % len(xs), *xs)
    open(path, "wb").write(b"RIFF" + struct.pack("<I", 36 + len(d)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 3, 1, SR, SR * 4, 4, 32) + b"data" + struct.pack("<I", len(d)) + d)
click = os.path.join(out, "click.wav"); wav(click, [1.0] + [0.0] * 4799)

HOLD = 9600   # 200 ms: far more than what the commands' own timing scatters

def scene(bars=4, extra=False, kind="inst"):
    notes = [{"s": b, "l": 0.2, "p": 60, "v": 1} for b in range(1, 4 * bars)]
    clicks = [{"file": click, "at": b, "off": 0, "dur": 0.1, "gain": 1} for b in range(1, 4 * bars)]
    a = {"id": "a", "kind": "midi", "vol": 1, "pan": -1, "fx": [], "delay": HOLD, "inst": {"preset": "acid"}, "clips": [{"s": 0, "l": 4 * bars, "off": 0, "notes": notes}]}
    if kind == "in": a = {"id": "a", "kind": "audio", "vol": 1, "pan": -1, "fx": [], "delay": HOLD, "aclips": [{"file": click, "at": 4 * bars - 1, "off": 0, "dur": 0.1, "gain": 1}]}
    s = {"sr": SR, "quantum": 128, "bpm": 120, "frames": 2 * bars * SR, "master": 1, "masterFx": [],
         "nodes": [a, {"id": "b", "kind": "audio", "vol": 1, "pan": 1, "fx": [], "delay": 0, "aclips": clicks}],
         "inputs": {"@master": [{"from": "a"}, {"from": "b"}]}}
    if extra:
        s["nodes"].append({"id": "c", "kind": "audio", "vol": 1, "pan": 1, "fx": [], "aclips": []}); s["inputs"]["@master"].append({"from": "c"})
    return s

def engine(name, **env):
    rec = os.path.join(out, name + ".wav")
    for f in os.listdir(out):
        if f.startswith(name + ".wav"): os.remove(os.path.join(out, f))
    E = EngineBase.__new__(EngineBase)
    E.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1, env=dict(os.environ, AL_NULL_RECORD=rec, **env))
    E.answers = []; E.cv = threading.Condition()
    threading.Thread(target=E._read, daemon=True).start()
    time.sleep(0.2); E.rec = rec
    E.cmd(cmd="open", rate=SR, buffer=128)
    return E
def done(E):
    E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(10)
    return wav_floats(E.rec) if os.path.exists(E.rec) else []
def onsets(x, ch, thr=0.02, quiet=0.03):
    """the frames at which channel ch begins to sound after `quiet` seconds under the threshold"""
    v, out_, last = x[ch::2], [], -10**9
    for i, a in enumerate(v):
        if abs(a) > thr:
            if i - last > quiet * SR: out_.append(i)
            last = i
    return out_
def load(E, name, sc):
    sp = os.path.join(out, name + ".json"); json.dump(sc, open(sp, "w"))
    return E.cmd(cmd="project", path=sp)

def off(x, skip=0):
    """a's own notes against where they belong, HOLD after b's clicks (frames): each click against the note nearest to it"""
    a, b = onsets(x, 0), onsets(x, 1, 0.3)
    return [min((n - c - HOLD for n in a), key=abs) for c in b[skip:-1]] if a else []
def together(d, most=SR // 200): return len(d) > 2 and max(map(abs, d)) <= most
PLAYED = dict(cmd="played", ids='["a"]')

# 1. the clips stay in time from Play on, and a key comes HOLD frames sooner
def keyed(name, **played):
    """a key on a at beat 3.5 (its clips rest there); how long after b's third click it is heard"""
    E = engine(name); s = scene(); s["nodes"][0]["clips"][0]["notes"] = [n for n in s["nodes"][0]["clips"][0]["notes"] if n["s"] != 4]
    load(E, name, s)
    if played: E.cmd(**played)
    E.cmd(cmd="play", beat=0, inMs=50); time.sleep(2.15)
    E.cmd(cmd="live", req=1, n="a", t="on", p=72, v=1); time.sleep(0.05); st = E.cmd(cmd="status"); E.cmd(cmd="live", req=1, n="a", t="off", p=72); time.sleep(1.1)
    E.cmd(cmd="stop"); time.sleep(0.1); x = done(E); b = onsets(x, 1, 0.3); a = onsets(x, 0)
    late = [n - b[2] for n in a if b[2] + SR // 10 < n < b[4] - SR // 100]
    return st, late, [min((n - c - HOLD for n in a), key=abs) for k, c in enumerate(b[:-1]) if k != 3]
s0, k0, d0 = keyed("plain")
s1, k1, d1 = keyed("low", **PLAYED)
s2, k2, d2 = keyed("off", **dict(PLAYED, on=False))
check(s0.get("low") == 0 and together(d0), "nobody named: the track's notes play with the others", d0)
check(s1.get("low") == 1 and together(d1), "named: its own notes still play with the others", d1)
check(k0 and k1 and abs(k0[-1] - k1[-1] - HOLD) < SR // 40, "a key is heard sooner by all the track waited (%d frames, within 25 ms of the commands' own timing)" % HOLD, [k0, k1])
check(s2.get("low") == 0 and together(d2) and k2 and abs(k2[-1] - k0[-1]) < SR // 40, "switched off: as without it", [k2, d2])

# 2. a loop: in every pass
E = engine("loop"); load(E, "loop", scene()); E.cmd(**PLAYED); E.cmd(cmd="loop", on=True, a=1, b=3.3)
E.cmd(cmd="play", beat=1, inMs=50); time.sleep(5.2); E.cmd(cmd="stop"); time.sleep(0.1); x = done(E); d = off(x)
check(len(d) >= 9 and together(d), "in a loop whose end lies between two quanta: together in every pass", d)
E = engine("tiny"); load(E, "tiny", scene()); E.cmd(**PLAYED); E.cmd(cmd="loop", on=True, a=1, b=1.3)   # 150 ms, shorter than HOLD
E.cmd(cmd="play", beat=1, inMs=50); time.sleep(2); E.cmd(cmd="stop"); time.sleep(0.1); x = done(E); n = [len(onsets(x, 1, 0.3)), len(onsets(x, 0, 0.1, 0.01))]
check(n[0] >= 9 and abs(n[0] - n[1]) <= 3, "a loop shorter than the wait goes on repeating its note", n)

# 3. an edit while it plays (the song is made again) and a jump
E = engine("edit"); load(E, "edit", scene(6)); E.cmd(**PLAYED); E.cmd(cmd="play", beat=0, inMs=50); time.sleep(1.7)
r = load(E, "edit", scene(6, extra=True)); st = E.cmd(cmd="status"); time.sleep(1.4)
E.cmd(cmd="play", beat=8); time.sleep(1.8); E.cmd(cmd="stop"); time.sleep(0.1); x = done(E); d = off(x)
if d: d.remove(max(d, key=abs))   # the click just before the jump: its note never comes
check(r.get("ok") and st.get("low") == 1 and together(d), "an edit and a jump while it plays: still on, still together", d)

# 4. switched in while the song plays: by its first key, and by arming it
for name, how in (("firstkey", None), ("armed", dict(cmd="played", ids='["a"]', now='["a"]'))):
    E = engine(name); load(E, name, scene(6)); E.cmd(cmd="play", beat=0, inMs=50); time.sleep(1.2)
    E.cmd(**(how or PLAYED)); time.sleep(0.1); was = E.cmd(cmd="status").get("low")
    if not how: E.cmd(cmd="live", req=1, n="a", t="on", p=72, v=0.01); time.sleep(0.03); E.cmd(cmd="live", req=1, n="a", t="off", p=72)
    time.sleep(0.4); st = E.cmd(cmd="status"); time.sleep(3); E.cmd(cmd="stop"); time.sleep(0.1); x = done(E); d = off(x, 4)
    check(st.get("low") == 1 and was == (1 if how else 0) and together(d), "switched in mid-song by %s: on, and together after it" % ("arming it" if how else "its first key"), [was, st.get("low"), d])

# 5. the input: a track that is listened to needs no naming
def heard(name, on):
    E = engine(name, AL_NULL_INPUT_TONE="440"); load(E, name, scene(kind="in")); E.cmd(cmd="played", on=on)
    E.cmd(cmd="play", beat=0, inMs=50); time.sleep(0.7); t = E.cmd(cmd="monitor", tracks=json.dumps([{"id": "a", "ch": [0], "mode": "in"}])); time.sleep(0.8)
    st = E.cmd(cmd="status"); E.cmd(cmd="stop"); time.sleep(0.1); x = done(E); b = onsets(x, 1, 0.3); a = onsets(x, 0, 0.005)
    return st.get("low"), a[0] - b[0] if a and b else None
(l0, t0), (l1, t1) = heard("in_off", False), heard("in_on", True)
check(l0 == 0 and l1 == 1 and t0 and t1 and abs(t0 - t1 - HOLD) < SR // 20, "the input is heard sooner by all the track waited", [t0, t1])

# 6. an export with a named track is the export without (renders never see it)
E = EngineBase(); time.sleep(0.2); E.cmd(cmd="open", rate=SR, buffer=128)
def bounce(name):
    o = os.path.join(out, name + ".out.wav"); a = E.cmd(timeout=60, cmd="bounce", out=o, to=6)
    return open(o, "rb").read() if a.get("ok") else b""
load(E, "exp", scene()); b1 = bounce("exp1"); E.cmd(**dict(PLAYED, now='["a"]')); b2 = bounce("exp2")
check(b1 and b1 == b2, "an export with a named track: byte for byte the same")
E.p.kill()
print("%d/%d" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
