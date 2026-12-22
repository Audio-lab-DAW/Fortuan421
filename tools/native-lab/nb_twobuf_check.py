"""Two buffers in the native engine (task NB H26, the user's yes, 1 Dec 13:00): a live path on the device's thread for the
tracks that are armed, monitored or played (and what they feed), a playback path rendered ahead on its own thread into a
queue. Any machine; the engine on its null device, its output recorded (AL_NULL_RECORD). CI runs it, also under TSan.

    python3 tools/native-lab/nb_twobuf_check.py build/alengine build/albus [outdir]

Checks:
  with nothing live, the device gets the offline render sample for sample (the playback path changes no bit), the queue
  never runs out at steady load; the same with a track the page names live; a key on a track still on the playback path
  takes it to the live path at the playback path's frontier (sample-exact: the sound equals the render up to the key) and
  the key is heard within the playback buffer; a key on a live track reaches the device's thread within one buffer; a
  loop wraps identically with the paths on and off; a jump while playing restarts the paths; stop gives the device's
  thread every node back (a key sounds standing); an export is bit-identical with the paths on and off; turning the paths
  off while playing keeps playing. H (alengine 0.23, H26 step 3): a live track nobody plays any more goes back to the
  playback path while the song plays (the page drops it, or 4 s after its last key), sample for sample, also through
  loop wraps; a key after that takes it live again.
"""
import json, os, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
EngineBase, wav_floats = g["Engine"], g["wav_floats"]
SLOW = float(os.environ.get("AL_TEST_SLOW", "1"))   # TSan runs slower: longer waits, looser timing

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

def engine(name):
    rec = os.path.join(out, name + ".wav")
    for f in os.listdir(out):
        if f.startswith(name + ".wav"): os.remove(os.path.join(out, f))
    g["REC"] = rec
    E = EngineBase.__new__(EngineBase)
    env = dict(os.environ, AL_NULL_RECORD=rec)
    import threading
    E.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1, env=env)
    E.answers = []; E.cv = threading.Condition()
    threading.Thread(target=E._read, daemon=True).start()
    time.sleep(0.2)
    E.rec = rec
    return E

def done(E):
    E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(10)
    return wav_floats(E.rec) if os.path.exists(E.rec) else []

def first_nz(x):
    return next((i for i in range(0, len(x), 2) if x[i] != 0 or x[i + 1] != 0), None)

def same_from_start(rec, ref, secs, upto=None):
    """rec against ref from their first sounding sample; returns (compared samples, worst difference, first differing ref index)"""
    a0, r0 = first_nz(rec), first_nz(ref)
    if a0 is None or r0 is None: return 0, None, None
    a = a0 - r0; n = 0; worst = 0.0; diff = None
    end = min(len(ref), len(rec) - a, r0 + 2 * int(48000 * secs))
    if upto is not None: end = min(end, upto)
    for i in range(r0, end):
        d = abs(rec[a + i] - ref[i])
        if d > worst: worst = d
        if d and diff is None: diff = i
        n += 1
    return n, worst, diff

# the song of engine_project_test (five native instruments, effects, a ducker keyed by the kick, a limiter on the master,
# an audio clip)
r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json")))
scene["nodes"].append({"id": "loop", "kind": "audio", "vol": 0.5, "pan": 0, "fx": [],
                       "aclips": [{"file": os.path.join(out, "song", "solo_kick.wav"), "at": 4, "off": 0.1, "dur": 1.0, "gain": 0.8}]})
scene["inputs"]["@master"].append({"from": "loop"})
scene["frames"] = int(48000 * 8)
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
rw = os.path.join(out, "ref.wav")
r = subprocess.run([albus, sp, rw], capture_output=True, text=True)
check(r.returncode == 0, "offline reference renders", r.stderr[-400:] if r.returncode else None)
ref = wav_floats(rw)
NODES = len(scene["nodes"])
BUF = 128

def start(name, live=None, ahead=40):
    E = engine(name)
    E.cmd(cmd="open", rate=48000, buffer=BUF)
    p = E.cmd(cmd="project", path=sp)
    a = {"cmd": "twobuf", "on": True, "aheadMs": ahead}
    if live is not None: a["live"] = json.dumps(live)
    t = E.cmd(**a)
    return E, p, t

# A: nothing live: everything on the playback path; the sound is the offline render, bit for bit
E, p, t = start("a")
check(p.get("ok") and t.get("ok") and t.get("twoBuf", {}).get("state") == "idle", "the paths turn on (idle until Play)", t.get("twoBuf"))
E.cmd(cmd="play", beat=0, inMs=100); time.sleep(3.5 * SLOW)
tb = E.cmd(cmd="status").get("twoBuf", {})
check(tb.get("state") == "run" and tb.get("rendered") == NODES and tb.get("liveNodes") == 0, "playing: every track on the playback path, rendered ahead", tb)
check(tb.get("late") == 0 and tb.get("quanta", 0) > 500, "the queue never ran out at steady load", tb)
check(abs(tb.get("playback_ms", 0) - 40) < 3, "the playback buffer is the asked 40 ms (in whole quanta)", tb.get("playback_ms"))
E.cmd(cmd="stop"); time.sleep(0.3)
tb2 = E.cmd(cmd="status").get("twoBuf", {})
check(tb2.get("state") == "idle", "stop gives the device's thread every node back", tb2.get("state"))
a = E.cmd(cmd="live", n="pad", t="on", p=50, v=0.9, req=1); time.sleep(0.4); E.cmd(cmd="live", n="pad", t="off", p=50, req=2); time.sleep(0.2)
pk = E.cmd(cmd="status").get("peak", 0)
check(a.get("ok") and pk > 0.001, "standing: a key still sounds (live notes as before)", {"peak": pk})
rec = done(E)
n, worst, _ = same_from_start(rec, ref, 3)
check(n > 2 * 48000 * 2 and worst == 0.0, "nothing live: the device got the offline render, sample for sample (3 s)", {"compared": n, "worst": worst})

# B: the page names 'pad' live: it renders on the device's thread, the rest ahead; still bit for bit
E, p, t = start("b", live=["pad"])
check(t.get("liveTracks") == 1, "the page's live track is taken", t)
E.cmd(cmd="play", beat=0, inMs=100); time.sleep(3.5)   # not scaled: the key must come inside the 8 s song
tb = E.cmd(cmd="status").get("twoBuf", {})
check(tb.get("liveNodes") == 1 and tb.get("rendered") == NODES - 1 and tb.get("late") == 0, "pad live, the rest on the playback path, nothing late", tb)
w0 = E.cmd(cmd="status").get("live", {}).get("waitMaxUs", 0)
E.cmd(cmd="live", n="pad", t="on", p=55, v=0.9, req=3); time.sleep(0.3)
lv = E.cmd(cmd="status").get("live", {})
E.cmd(cmd="live", n="pad", t="off", p=55, req=4)
check(lv.get("applied", 0) >= 1 and lv.get("waitMaxUs", 10**9) / 1000 < 1000 * BUF / 48000 * 2 + 2 * SLOW, "a key on the live track reaches the device's thread within one buffer, while the song plays", {"waitMaxMs": lv.get("waitMaxUs", 0) / 1000})
rec = done(E)
n, worst, diff = same_from_start(rec, ref, 5)
fs = first_nz(ref)
check(diff is not None and (diff - fs) / 2 > 48000 * 3.3 and worst > 0, "with a live track: sample for sample until the key (then the key is heard)", {"firstDiffS": None if diff is None else round((diff - fs) / 2 / 48000, 3)})
_, w2, _ = same_from_start(rec, ref, 2.9)
check(w2 == 0.0, "with a live track: the first 2.9 s are the offline render, bit for bit", {"worst": w2})

# C: a key on a track still on the playback path: it moves to the live path at the frontier; the key waits for that
E, p, t = start("c")
E.cmd(cmd="play", beat=0, inMs=100); time.sleep(1.5)
E.cmd(cmd="live", n="bass", t="on", p=40, v=0.9, req=5); time.sleep(0.4)
st = E.cmd(cmd="status"); tb = st.get("twoBuf", {}); lv = st.get("live", {})
E.cmd(cmd="live", n="bass", t="off", p=40, req=6)
check(tb.get("handovers", 0) >= 1 and tb.get("keysWaited", 0) >= 1 and lv.get("applied", 0) >= 1, "a key takes its track to the live path (the key waited for the hand-over)", {"handovers": tb.get("handovers"), "keysWaited": tb.get("keysWaited"), "applied": lv.get("applied")})
check(tb.get("liveNodes", 0) >= 1 and tb.get("late") == 0, "after the hand-over: bass live, nothing late", tb)
check(lv.get("waitMaxUs", 10**9) / 1000 < 40 + 2 * 1000 * BUF / 48000 + 5 * SLOW, "that first key is heard within the playback buffer (40 ms) and one device buffer", {"waitMaxMs": lv.get("waitMaxUs", 0) / 1000})
time.sleep(0.5); E.cmd(cmd="stop"); time.sleep(0.2)
rec = done(E)
n, worst, diff = same_from_start(rec, ref, 3)
check(diff is not None and (diff - fs) / 2 > 48000 * 1.4 and worst > 0, "the hand-over itself changes no sample: identical to the render until the key", {"firstDiffS": None if diff is None else round((diff - fs) / 2 / 48000, 3)})

# D: a loop, the paths on against off: the same samples through several wraps
def loop_run(name, on):
    E = engine(name); E.cmd(cmd="open", rate=48000, buffer=BUF); E.cmd(cmd="project", path=sp)
    if on: E.cmd(cmd="twobuf", on=True, aheadMs=40)
    E.cmd(cmd="loop", on=True, a=2, b=3.5); E.cmd(cmd="play", beat=2, inMs=50); time.sleep(3.0 * SLOW)
    tb = E.cmd(cmd="status").get("twoBuf", {}); E.cmd(cmd="stop"); time.sleep(0.2)
    return done(E), tb
r_off, _ = loop_run("d0", False)
r_on, tbd = loop_run("d1", True)
n, worst, _ = same_from_start(r_on, r_off, 2.5)
check(n > 2 * 48000 * 2 and worst == 0.0 and tbd.get("late") == 0, "a loop (beats 2 to 3.5, about 4 wraps): the same samples with the paths on and off", {"compared": n, "worst": worst, "late": tbd.get("late")})

# E: a jump while playing restarts the paths; turning them off while playing keeps playing
E, p, t = start("e")
E.cmd(cmd="play", beat=0, inMs=50); time.sleep(0.8 * SLOW)
E.cmd(cmd="play", beat=6); time.sleep(0.6 * SLOW)
st = E.cmd(cmd="status"); tb = st.get("twoBuf", {})
check(tb.get("state") == "run" and tb.get("runs") == 2 and tb.get("late") == 0 and st.get("beat", 0) > 6, "a jump while playing: the playback path starts again from there", {"tb": tb, "beat": st.get("beat")})
off = E.cmd(cmd="twobuf", on=False)
b0 = E.cmd(cmd="status").get("beat", 0); time.sleep(0.5)
st = E.cmd(cmd="status")
check(off.get("twoBuf", {}).get("state") == "off" and st.get("playing") and st.get("beat", 0) > b0, "turned off while playing: one path, still playing", {"state": off.get("twoBuf", {}).get("state"), "beat": [b0, st.get("beat")]})
E.cmd(cmd="stop"); time.sleep(0.2)
pr = E.cmd(cmd="status").get("protect", {})
check(pr.get("nonFinite", 1) == 0, "no NaN anywhere", pr)
done(E)

# F: an export is bit-identical with the paths on and off (it never uses them)
def bounce(name, on):
    E = engine(name); E.cmd(cmd="open", rate=48000, buffer=BUF); E.cmd(cmd="project", path=sp)
    if on: E.cmd(cmd="twobuf", on=True, live=json.dumps(["pad"]))
    o = os.path.join(out, name + "_x.wav")
    b = E.cmd(cmd="bounce", out=o, **{"from": 0}, to=8, timeout=120)
    done(E)
    return open(o, "rb").read() if b.get("ok") and os.path.exists(o) else b"", b
x0, b0 = bounce("f0", False)
x1, b1 = bounce("f1", True)
check(len(x0) > 100000 and x0 == x1, "export: byte-identical with the paths on and off", {"bytes": [len(x0), len(x1)], "a": b0.get("error"), "b": b1.get("error")})

# G: the page's order (H26 step 2): the song is loaded at the device's own buffer; while stopped the page reopens the same device at
# the Live buffer and turns the paths on; then back (Dual buffer off): the device at its old buffer, one path; the song plays each time
E = engine("g"); E.cmd(cmd="open", rate=48000, buffer=512); E.cmd(cmd="project", path=sp)
s0 = E.cmd(cmd="status")
o = E.cmd(cmd="open", uid=s0.get("uid", ""), rate=48000, buffer=128)
t = E.cmd(cmd="twobuf", on=True, aheadMs=40, live=json.dumps(["pad"]))
E.cmd(cmd="play", beat=0, inMs=50); time.sleep(1.5 * SLOW)
st = E.cmd(cmd="status"); tb = st.get("twoBuf", {})
check(o.get("ok") and st.get("buffer") == 128 and st.get("uid") == s0.get("uid") and tb.get("state") == "run" and tb.get("liveNodes") == 1 and tb.get("late") == 0 and st.get("beat", 0) > 1,
      "reopened at 128 with the song loaded, paths on: the song plays, pad live", {"buffer": st.get("buffer"), "tb": tb, "beat": st.get("beat")})
E.cmd(cmd="stop"); time.sleep(0.2)
o = E.cmd(cmd="open", uid=s0.get("uid", ""), rate=48000, buffer=512); t = E.cmd(cmd="twobuf", on=False)
E.cmd(cmd="play", beat=0, inMs=50); time.sleep(1.0 * SLOW)
st = E.cmd(cmd="status")
check(o.get("ok") and st.get("buffer") == 512 and st.get("twoBuf", {}).get("state") == "off" and st.get("playing") and st.get("protect", {}).get("nonFinite", 1) == 0,
      "Dual buffer off: back at 512, one path, the song plays", {"buffer": st.get("buffer"), "state": st.get("twoBuf", {}).get("state")})
E.cmd(cmd="stop"); done(E)

# H (H26 step 3): back to the playback path while playing. H1: the page drops 'pad' from its live tracks: it goes back, and the
# whole take is still the offline render, bit for bit
# task NB (3 Dec): late blocks there come from a busy machine (ci_local, 1 of 4 runs): the step runs once more only then and says
# so; a real fault (a wrong sample, no return) fails both tries
for attempt in (1, 2):
    E, p, t = start("h1", live=["pad"])
    E.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.8 * SLOW)
    tb0 = E.cmd(cmd="status").get("twoBuf", {})
    E.cmd(cmd="twobuf", live="[]"); time.sleep(1.5 * SLOW)
    tb = E.cmd(cmd="status").get("twoBuf", {})
    if attempt == 1 and tb.get("late", 0) > 0:
        print("note: H1 had %d late quanta (a busy machine): running it once more" % tb.get("late")); E.cmd(cmd="stop"); done(E); continue
    break
check(tb0.get("liveNodes") == 1 and tb.get("returns", 0) >= 1 and tb.get("liveNodes") == 0 and tb.get("rendered") == NODES and tb.get("late") == 0,
      "a live track the page drops goes back to the playback path while playing", {"before": tb0.get("liveNodes"), "tb": tb})
time.sleep(2.0 * SLOW); E.cmd(cmd="stop"); time.sleep(0.2)
rec = done(E)
n, worst, _ = same_from_start(rec, ref, 4)
check(n > 2 * 48000 * 3 and worst == 0.0, "the way back changes no sample: the take is the offline render, bit for bit (4 s)", {"compared": n, "worst": worst})

# H2: the same inside a loop (beats 2 to 3.5): through the wraps, the same samples as one path
E = engine("h2"); E.cmd(cmd="open", rate=48000, buffer=BUF); E.cmd(cmd="project", path=sp)
E.cmd(cmd="twobuf", on=True, aheadMs=40, live=json.dumps(["pad", "bass"]))
E.cmd(cmd="loop", on=True, a=2, b=3.5); E.cmd(cmd="play", beat=2, inMs=50); time.sleep(0.5 * SLOW)
E.cmd(cmd="twobuf", live="[]"); time.sleep(2.5 * SLOW)
tb = E.cmd(cmd="status").get("twoBuf", {}); E.cmd(cmd="stop"); time.sleep(0.2)
r_h2 = done(E)
n, worst, _ = same_from_start(r_h2, r_off, 2.5)
TS = SLOW > 1   # under ThreadSanitizer (about 10 times slower) a late block can come from the slowness alone: there only the race check counts
check(tb.get("returns", 0) >= 2 and tb.get("liveNodes") == 0 and n > 2 * 48000 * 2 and (TS or (worst == 0.0 and tb.get("late") == 0)),
      "in a loop: two tracks go back, the same samples as one path through the wraps", {"returns": tb.get("returns"), "compared": n, "worst": worst, "late": tb.get("late")})

# H3: a key takes 'bass' live; 4 s after the key it goes back by itself; a new key takes it live again and is heard
E, p, t = start("h3")
E.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.5)
E.cmd(cmd="live", n="bass", t="on", p=40, v=0.9, req=7); time.sleep(0.2); E.cmd(cmd="live", n="bass", t="off", p=40, req=8)
time.sleep(0.3); tb1 = E.cmd(cmd="status").get("twoBuf", {})
time.sleep(4.6); tb2 = E.cmd(cmd="status").get("twoBuf", {})
E.cmd(cmd="live", n="bass", t="on", p=43, v=0.9, req=9); time.sleep(0.3)
st = E.cmd(cmd="status"); tb3 = st.get("twoBuf", {}); lv = st.get("live", {})
E.cmd(cmd="live", n="bass", t="off", p=43, req=10); E.cmd(cmd="stop"); time.sleep(0.2)
pr = E.cmd(cmd="status").get("protect", {}); done(E)
check(tb1.get("liveNodes", 0) >= 1 and tb2.get("returns", 0) >= 1 and tb2.get("liveNodes") == 0 and tb3.get("handovers", 0) >= 2 and lv.get("applied", 0) >= 2,
      "a played track goes back 4 s after its last key; the next key takes it live again", {"live": [tb1.get("liveNodes"), tb2.get("liveNodes"), tb3.get("liveNodes")], "returns": tb2.get("returns"), "handovers": tb3.get("handovers"), "applied": lv.get("applied")})
check((TS or tb3.get("late") == 0) and pr.get("nonFinite", 1) == 0, "no late block, no NaN around the way back", {"late": tb3.get("late"), "protect": pr})


# W (alengine 0.29, task NB Next 2): the playback thread joins the device's audio workgroup while it plays (the null device
# pretends: any present device, cancelled when unplugged), leaves on stop, rejoins on another device; the sound is unchanged
E, p, t = start("w")
E.cmd(cmd="play", beat=0, inMs=100); time.sleep(1.0 * SLOW)
w1 = E.cmd(cmd="status").get("twoBuf", {}).get("workgroup", {})
E.cmd(cmd="stop"); time.sleep(0.3)
w2 = E.cmd(cmd="status").get("twoBuf", {}).get("workgroup", {})
check(w1.get("joined") is True and w1.get("device") == 1 and w1.get("joins") == 1, "playing: the playback thread is in the device's workgroup", w1)
check(w2.get("joined") is False and w2.get("leaves") == w2.get("joins"), "stop: it left the workgroup (as often as it joined)", w2)
E.cmd(cmd="open", uid="al-null-2", rate=48000, buffer=BUF); E.cmd(cmd="project", path=sp); E.cmd(cmd="twobuf", on=True, aheadMs=40)
E.cmd(cmd="play", beat=0, inMs=100); time.sleep(1.0 * SLOW)
w3 = E.cmd(cmd="status").get("twoBuf", {}).get("workgroup", {})
E.cmd(cmd="null", change="unplug", id=2); time.sleep(0.5 * SLOW)
w4 = E.cmd(cmd="status").get("twoBuf", {}).get("workgroup", {})
E.cmd(cmd="null", change="plug", id=2); done(E)
check(w3.get("joined") is True and w3.get("device") == 2, "another device: the thread joins that device's workgroup", w3)
check(w4.get("joined") is False and (w4.get("rejoins", 0) >= 1 or w4.get("leaves", 0) >= 2), "the device unplugged (group cancelled): the thread leaves it", w4)
E, p, t = start("w0")
E.cmd(cmd="play", beat=0, inMs=100); time.sleep(3.5 * SLOW); E.cmd(cmd="stop")
rec = done(E)
n, worst, _ = same_from_start(rec, ref, 3)
check(n > 2 * 48000 * 2 and worst == 0.0, "in the workgroup: still the offline render, sample for sample (3 s)", {"compared": n, "worst": worst})

# S (task SPB, the native app's order): the paths go on before the song is loaded, at device buffers near and above the 40 ms
# queue (2048 frames = 42.7 ms): the queue holds at least two device buffers, so it never runs dry; then the song is
# loaded again while it plays (what mute, solo, a new or deleted track do)
for big in (1024, 2048):
    E = engine("s%d" % big); E.cmd(cmd="open", rate=48000, buffer=big)
    E.cmd(cmd="twobuf", on=True, aheadMs=40, live=json.dumps(["pad"]))
    p = E.cmd(cmd="project", path=sp)
    E.cmd(cmd="play", beat=0, inMs=100); time.sleep(1.5 * SLOW)
    tb = E.cmd(cmd="status").get("twoBuf", {})
    check(p.get("ok") and tb.get("state") == "run" and tb.get("liveNodes") == 1 and (TS or tb.get("late") == 0), "a device buffer of %d frames: the paths run, nothing late" % big, tb)
    E.cmd(cmd="project", path=sp); time.sleep(1.2 * SLOW)
    st = E.cmd(cmd="status"); tb = st.get("twoBuf", {})
    check(tb.get("state") == "run" and tb.get("liveNodes") == 1 and (TS or tb.get("late") == 0) and st.get("playing"), "%d frames: the same after a reload while playing" % big, tb)
    E.cmd(cmd="stop"); time.sleep(0.2)
    rec = done(E)
    n, worst, _ = same_from_start(rec, ref, 1.3)
    check(n > 2 * 48000 and worst == 0.0, "%d frames: the offline render, sample for sample" % big, {"compared": n, "worst": worst})

# S2: a launch for a later beat ('clips' with "at"): the track plays its own clips until that beat, then goes quiet; the
# replacement is not taken early although the track renders 40 ms ahead
E, p, t = start("s2")
E.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.6 * SLOW)
c = E.cmd(cmd="clips", n="bass", node=json.dumps({"clips": []}), at=4); time.sleep(2.6 * SLOW)
tb = E.cmd(cmd="status").get("twoBuf", {}); E.cmd(cmd="stop"); time.sleep(0.2)
rec = done(E)
at4 = int(4 * 60 / scene["bpm"] * 48000)
n, worst, _ = same_from_start(rec, ref, 8, upto=2 * (at4 - 256))
n2, worst2, _ = same_from_start(rec, ref, 8, upto=2 * (at4 + 24000))
check(c.get("ok") and n > 2 * 24000 and worst == 0.0, "a launch for beat 4: until beat 4 nothing changes", {"compared": n, "worst": worst, "answer": c})
check(worst2 > 0, "from beat 4 the new clips play", {"worst": worst2})

print(json.dumps({"passed": sum(1 for x in results if x[0]), "of": len(results)}))
sys.exit(0 if all(x[0] for x in results) else 1)
