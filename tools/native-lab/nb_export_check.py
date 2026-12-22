"""Export in the native engine (task NB, alengine 0.11: the 'bounce' command). Any machine; the engine on its null device.
Measured in the cloud, not on the Mac.

    python3 tools/native-lab/nb_export_check.py build/alengine build/albus [outdir]

Checks ('does it work', streamline N5, and the deterministic-render rule): the test song of song_check.py (five native
instruments, the new effects, a limiter on the master, an audio clip, a device the engine does not have) exported to a
32-bit float WAV; it is the offline reference renderer's output (albus, the same scene) with the delay compensation's
lead cut off, so the file starts on the beat; two exports are byte for byte the same; another rate (44.1 kHz) gives the
right length; automation lanes reach the export (given with the command, or the ones the engine already has); an export
while the song plays stops it, 'play' and 'project' are refused while it runs, status still answers quickly (the shell's
watchdog), progress events come, a cancel removes the file; no NaN.
"""
import json, os, struct, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())   # task NB: absolute, songs name their clips by full path
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]   # engine_project_test's helpers read argv when imported: only the helpers
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats = g["Engine"], g["wav_floats"]

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json")))
clipwav = os.path.join(out, "song", "solo_kick.wav")
scene["nodes"].append({"id": "loop", "kind": "audio", "vol": 0.5, "pan": 0, "fx": [{"type": "nosuchdevice", "p": {}}],
                       "aclips": [{"file": clipwav, "at": 4, "off": 0.1, "dur": 1.0, "gain": 0.8}]})
scene["inputs"]["@master"].append({"from": "loop"})
FPB = 48000 * 60 / scene["bpm"]
BEATS = 8; TAIL = 0.5
N = round(BEATS * FPB) + round(TAIL * 48000)
scene["frames"] = N + 48000
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
ref_scene = json.loads(json.dumps(scene)); ref_scene["nodes"][-1]["fx"] = []
rp = os.path.join(out, "scene_ref.json"); json.dump(ref_scene, open(rp, "w"))
rw = os.path.join(out, "ref.wav")
r = subprocess.run([albus, rp, rw], capture_output=True, text=True)
check(r.returncode == 0, "the offline reference renders", r.stderr[-300:] if r.returncode else None)
ref = wav_floats(rw) if r.returncode == 0 else []

class Eng2(Engine):   # also keeps the 'bounce' progress events
    def _read(self):
        self.events = []
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if m.get("ev") == "bounce": self.events.append(m); continue
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()

E = Eng2(); time.sleep(0.2)
check(E.cmd(cmd="open", rate=48000, buffer=128).get("ok"), "device opens")
p = E.cmd(cmd="project", path=sp)
check(p.get("ok"), "the song loads", p)
lat = p.get("latencyFrames", 0)

o1 = os.path.join(out, "x1.wav"); o2 = os.path.join(out, "x2.wav")
a = E.cmd(timeout=120, cmd="bounce", out=o1, to=BEATS, tail=TAIL)
check(a.get("ok") and a.get("frames") == N and a.get("rate") == 48000, "an export of 8 beats and half a second of tail", {k: a.get(k) for k in ("ok", "error", "frames", "rate", "latencyFrames", "renderMs", "realtime", "skipped")})
check(any("nosuchdevice" in s for s in a.get("skipped", [])), "what the engine does not have is named", a.get("skipped"))
x = wav_floats(o1) if a.get("ok") else []
check(len(x) == 2 * N, "the file holds every frame", len(x))
lat = a.get("latencyFrames", lat)
worst = max((abs(x[i] - ref[i + 2 * lat]) for i in range(min(len(x), len(ref) - 2 * lat))), default=1)
check(lat > 0 and worst <= 1e-6, "it is the offline reference sample for sample, the delay compensation's lead cut off (starts on the beat)", {"latencyFrames": lat, "worst": worst})
check(all(v == v and abs(v) < 4 for v in x[::7]), "no NaN, no runaway level", {"peak": a.get("peak")})
b = E.cmd(timeout=120, cmd="bounce", out=o2, to=BEATS, tail=TAIL)
check(b.get("ok") and open(o1, "rb").read() == open(o2, "rb").read(), "two exports are byte for byte the same")

o3 = os.path.join(out, "x44.wav")
c = E.cmd(timeout=120, cmd="bounce", out=o3, to=BEATS, tail=TAIL, rate=44100)
n44 = round(BEATS * 44100 * 60 / scene["bpm"]) + round(TAIL * 44100)
check(c.get("ok") and c.get("rate") == 44100 and c.get("frames") == n44 and len(wav_floats(o3)) == 2 * n44, "an export at 44.1 kHz (the device runs 48 kHz)", {k: c.get(k) for k in ("ok", "error", "frames", "rate")})

# automation: the master's gain lane at 0 everywhere makes the export silent; given with the command
silent = json.dumps([{"n": "@master", "k": "gain", "pts": [0, 0, 0], "map": [0, 1]}])
d = E.cmd(timeout=120, cmd="bounce", out=os.path.join(out, "xa.wav"), to=BEATS, auto=silent)
xa = wav_floats(os.path.join(out, "xa.wav")) if d.get("ok") else [1]
check(d.get("ok") and max(abs(v) for v in xa[2 * 256:]) < 1e-6, "an automation lane given with the export reaches it (the master at 0: silence)", {"peak": d.get("peak")})
# the lanes the engine already has (the 'auto' command), when the export names none: the pad's volume 1 -> 0 at beat 4
half = json.dumps([{"n": "@master", "k": "gain", "pts": [0, 1, 0, 4, 1, 0, 4, 0, 0], "map": [0, 1]}])
E.cmd(cmd="auto", list=half)
e = E.cmd(timeout=120, cmd="bounce", out=os.path.join(out, "xb.wav"), to=BEATS)
xb = wav_floats(os.path.join(out, "xb.wav")) if e.get("ok") else []
f4 = int(4 * FPB)
lo = max((abs(v) for v in xb[2 * (f4 + 256):]), default=1); hi = max((abs(v) for v in xb[:2 * f4]), default=0)
check(e.get("ok") and hi > 0.05 and lo < 1e-6, "the engine's own lanes reach an export that names none (sound until beat 4, then silence)", {"before": hi, "after": lo})
E.cmd(cmd="auto", list="[]")

# a long export while the song plays: playback stops, play and project are refused, status answers quickly, progress, cancel
long_scene = json.loads(json.dumps(scene)); long_scene["frames"] = int(FPB * 4)
E.cmd(cmd="play", beat=0); time.sleep(0.3)
ol = os.path.join(out, "xl.wav")
E.p.stdin.write(json.dumps({"cmd": "bounce", "out": ol, "to": 20000}) + "\n"); E.p.stdin.flush()
time.sleep(0.6)
st = E.cmd(cmd="status"); t0 = time.time(); st2 = E.cmd(cmd="status"); ms = (time.time() - t0) * 1000
check(st.get("exporting") and not st.get("playing"), "an export stops playback", {k: st.get(k) for k in ("exporting", "playing")})
check(ms < 100, "status still answers during the export (the watchdog)", {"ms": round(ms, 2)})
pl = E.cmd(cmd="play", beat=0); pj = E.cmd(cmd="project", path=sp)
check(not pl.get("ok") and pl.get("exporting") and not pj.get("ok") and pj.get("exporting"), "play and project are refused while it exports", [pl, pj])
time.sleep(0.5)
check(len(E.events) >= 2 and 0 <= E.events[-1].get("done", -1) < 1, "progress events come", E.events[-2:])
cc = E.cmd(cmd="bouncecancel")
deadline = time.time() + 5; ans = None
while time.time() < deadline and ans is None:
    with E.cv:
        for q in E.answers:
            if q.get("re") == "bounce": ans = q; E.answers.remove(q); break
    time.sleep(0.02)
check(cc.get("ok") and ans and ans.get("cancelled") and not os.path.exists(ol), "a cancel stops it and removes the file", ans)
check(E.cmd(cmd="play", beat=0).get("ok"), "play works again after the export")
E.cmd(cmd="stop")
# task NB, item 5: a bypassed instrument ("byp" in its inst) stays loaded and plays nothing; the others play on
bs = json.loads(json.dumps(scene)); bs["nodes"] = [n for n in bs["nodes"] if n.get("inst")]
for n in bs["nodes"]: n["inst"]["byp"] = True
bp = os.path.join(out, "scene_byp.json"); json.dump(bs, open(bp, "w")); E.cmd(cmd="project", path=bp)
ob = os.path.join(out, "byp.wav"); f1 = E.cmd(timeout=120, cmd="bounce", out=ob, **{"from": 0}, to=4, tail=0)
pk_all = max(abs(v) for v in wav_floats(ob)) if f1.get("ok") else -1
bs["nodes"][0]["inst"]["byp"] = False; json.dump(bs, open(bp, "w")); E.cmd(cmd="project", path=bp)
f2 = E.cmd(timeout=120, cmd="bounce", out=ob, **{"from": 0}, to=4, tail=0)
pk_one = max(abs(v) for v in wav_floats(ob)) if f2.get("ok") else -1
check(f1.get("ok") and f2.get("ok") and pk_all == 0 and pk_one > 0.01, "a bypassed instrument plays nothing, the one switched back on plays", {"allBypassed": pk_all, "oneOn": pk_one})
E.cmd(cmd="project", path=sp)
# task W1-E: the measuring export ("measure": every track's level, loudness and spectrum from one pass, dsp/al_mixmeasure.h),
# and the background mode ("bg") that steps aside for Play, a key and a project load
def read_measure(path):
    d = open(path, "rb").read(); at = [8]
    assert d[:8] == b"FNMIXM02"
    def take(fmt):
        v = struct.unpack_from("<" + fmt, d, at[0]); at[0] += struct.calcsize("<" + fmt); return v
    def text(): n = take("Q")[0]; at[0] += n; return d[at[0] - n:at[0]].decode()
    def vec(c): n = take("Q")[0]; return take("%d%s" % (n, c))
    r = {"seconds": take("d")[0], "rate": take("d")[0], "tracks": {}}
    for _ in range(take("Q")[0]):
        t = {"id": text(), "slots": []}
        for _ in range(take("Q")[0]): t["slots"].append((text(), text(), take("f")[0], take("d")[0]))
        for k, c in (("peak", "f"), ("out", "f"), ("pow", "f"), ("powOut", "f"), ("mid", "f"), ("side", "f"), ("low", "h")): t[k] = vec(c)
        t["lowRate"] = take("d")[0]; t["wave"] = vec("h"); t["waveRate"] = take("d")[0]; r["tracks"][t["id"]] = t
    assert at[0] == len(d)
    return r
def answer_of(cmd, secs):
    deadline = time.time() + secs
    while time.time() < deadline:
        with E.cv:
            for q in E.answers:
                if q.get("re") == cmd: E.answers.remove(q); return q
        time.sleep(0.01)
    return None
E.cmd(cmd="stop"); time.sleep(0.2)
om = os.path.join(out, "m.mixm")
m = E.cmd(timeout=120, cmd="bounce", measure=om, to=BEATS, tail=TAIL)
M = read_measure(om) if m.get("ok") else {"tracks": {}}
ids = [n["id"] for n in scene["nodes"]]
check(m.get("ok") and sorted(M["tracks"]) == sorted(ids + ["@master"]) and abs(M["seconds"] - N / 48000) < 1e-3, "a measuring pass notes every track and the master", {k: m.get(k) for k in ("ok", "error", "realtime")})
mt = M["tracks"].get("@master", {"out": [0], "mid": []})
check(abs(max(mt["out"]) - max(abs(v) for v in x)) < 1e-6, "the measured mix peaks where the exported file peaks", {"measured": max(mt["out"]), "file": max(abs(v) for v in x)})
okS = all([s[1] for s in M["tracks"][n["id"]]["slots"]][1:len(n.get("fx", [])) + 1] == [f["type"] for f in n.get("fx", []) if f["type"] != "nosuchdevice"] for n in scene["nodes"]) if m.get("ok") else False
check(okS and all(abs(max(t["peak"], default=0) - t["slots"][-1][2]) < 1e-5 for i, t in M["tracks"].items() if i != "@master"), "the level after every device; the last one is the track's level before its fader")
bands = len(mt["mid"]) // 40
pw = sum(10 ** (v / 10) for v in list(mt["mid"]) + list(mt.get("side", []))) / max(1, bands); fl = x[:2 * 48000 * bands // 4]
rms = sum(v * v for v in fl) / max(1, len(fl))
check(bands >= 4 and 0.5 < pw / max(1e-12, rms) < 1.6, "the bands add up to the mix's power", {"bands": pw, "file": rms})
E.cmd(cmd="play", beat=0); time.sleep(0.2)
bz = E.cmd(cmd="bounce", measure=om, bg=True, to=BEATS)
check(not bz.get("ok") and bz.get("busy") and E.cmd(cmd="status").get("playing"), "a background measurement is refused while the song plays, which plays on", bz)
# fair compare: one device of the playing song is listened to
wn = next(n for n in scene["nodes"] if any(f["type"] != "nosuchdevice" for f in n.get("fx", [])) and any(s[3] > 1e-6 for s in M["tracks"][n["id"]]["slots"]))
wi = next(i for i, f in enumerate(wn["fx"]) if f["type"] != "nosuchdevice")
E.cmd(cmd="play", beat=0); w0 = E.cmd(cmd="devwatch", n=wn["id"], i=wi, on=True); time.sleep(1); w1 = E.cmd(cmd="devwatch", n=wn["id"], i=wi, on=False); w2 = E.cmd(cmd="devwatch", n=wn["id"], i=wi, on=False)
check(w0.get("ok") and w1.get("ok") and w1["in"] > 0 and w1["out"] > 0 and not w2.get("ok") and E.cmd(cmd="status").get("playing"), "one device of the playing song is heard, going in and coming out", [w1, w2])
check(not E.cmd(cmd="devwatch", n=wn["id"], i=99, on=True).get("ok") and not E.cmd(cmd="devwatch", n="nobody", i=0, on=True).get("ok"), "a device that is not there is refused")
E.cmd(cmd="stop"); time.sleep(0.3)
def background(what, act):
    ol = os.path.join(out, "bg.mixm")
    E.p.stdin.write(json.dumps({"cmd": "bounce", "measure": ol, "bg": True, "to": 20000}) + "\n"); E.p.stdin.flush(); time.sleep(0.5)
    on = E.cmd(cmd="status").get("exporting"); t0 = time.time(); r = act(); ms = (time.time() - t0) * 1000; q = answer_of("bounce", 5)
    check(on and r.get("ok") and q and q.get("cancelled") and not os.path.exists(ol) and ms < 1500, "a background measurement gives way to " + what, {"ms": round(ms, 1), "answer": q, "got": r.get("error")})
background("Play", lambda: E.cmd(cmd="play", beat=0)); E.cmd(cmd="stop"); time.sleep(0.3)
background("a project load", lambda: E.cmd(cmd="project", path=sp))
background("a key", lambda: E.cmd(cmd="live", n=scene["nodes"][0]["id"], t="on", p=60, v=0.8, req=901))
E.cmd(cmd="project", path=sp); time.sleep(3.1)
E.p.stdin.write(json.dumps({"cmd": "bounce", "measure": om, "bg": True, "to": 20000}) + "\n"); E.p.stdin.flush(); time.sleep(0.5)
q1 = E.cmd(timeout=60, cmd="bounce", out=o2, to=BEATS, tail=TAIL); q2 = q1 if q1.get("ok") else answer_of("bounce", 60)
check((q1.get("cancelled") or q1.get("ok")) and q2 and q2.get("ok") and open(o1, "rb").read() == open(o2, "rb").read(), "an export takes over from a background measurement, and is the same file", [q1.get("cancelled"), q2 and q2.get("ok")])
# the speed (the cloud's machine, not the Mac)
check(a.get("realtime", 0) > 1, "faster than real time", {"realtime": a.get("realtime"), "renderMs": a.get("renderMs")})
E.cmd(cmd="quit")

bad = [w for ok, w in results if not ok]
print("\n%d/%d checks passed" % (len(results) - len(bad), len(results)))
sys.exit(1 if bad else 0)
