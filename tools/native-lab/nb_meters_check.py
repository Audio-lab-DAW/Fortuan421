"""Meters from the native engine (task NB, alengine 0.14; the user, 30 Nov 17:51: with the native engine on, every meter
and analysis view was empty). Any machine; the engine on its null device, its output recorded (AL_NULL_RECORD).

    python3 tools/native-lab/nb_meters_check.py build/alengine build/albus [outdir]

Checks: about 60 {"ev":"meters"} lines a second while the song plays, ids in the scene's order, per track peak >= RMS and
a correlation in -1..1, the track meters sit after the fader (volume 0 -> silent within a line or two) and the pan (hard
left -> right side silent), the master's samples in the lines are exactly what the device played (16-bit), with no gap
between lines, the master's true peak >= its sample peak, momentary and short-term LUFS in range, few lines while silent,
'meters off' stops them, the tracks' scope snapshots (alengine 0.63: 256 frames each, about 20 a second, after
the fader and pan, none while silent, 'scopes' false leaves them out), and the cost (meter thread per line, the device thread's hand-over, render time on/off).
"""
import base64, json, os, struct, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Base, wav_floats, REC = g["Engine"], g["wav_floats"], g["REC"]

class Engine(Base):   # keeps the meter lines
    def __init__(self):
        self.ev = []; self.evLock = threading.Lock(); super().__init__()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if m.get("ev") == "meters":
                m["_t"] = time.time()
                with self.evLock: self.ev.append(m)
                continue
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()
    def take(self):
        with self.evLock: e, self.ev = self.ev, []
        return e

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json")))
scene["frames"] = 48000 * 30
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
ids = [n["id"] for n in scene["nodes"]]
for f in os.listdir(out):
    if f.startswith("rec.wav"): os.remove(os.path.join(out, f))

def pcm(m):
    b = base64.b64decode(m["s"]); v = struct.unpack("<%dh" % (len(b) // 2), b); return v
def node(m, i): return m["t"][5 * i:5 * i + 5]

SR, BUF = 48000, 256
E = Engine(); time.sleep(0.2)
check(E.cmd(cmd="open", rate=SR, buffer=BUF).get("ok"), "device opens")
check(E.cmd(cmd="project", path=sp).get("ok"), "the song loads")
E.take()
E.cmd(cmd="play", beat=0); time.sleep(3.0)
L = E.take()
rate = len(L) / 3.0
check(45 <= rate <= 75, "about 60 meter lines a second while playing", {"perSecond": round(rate, 1)})
withIds = [m for m in L if "ids" in m]
check(withIds and withIds[0]["ids"] == ids, "the lines name the tracks in the scene's order", withIds[0]["ids"] if withIds else None)
good = [m for m in L if len(m["t"]) == 5 * len(ids)]
check(len(good) >= len(L) - 2, "every line has 5 numbers per track", {"lines": len(L), "full": len(good)})
pk = {i: max(max(node(m, k)[0], node(m, k)[1]) for m in good) for k, i in enumerate(ids)}
check(pk["kick"] > 0.05 and pk["bass"] > 0.01, "the tracks' meters move", {k: round(v, 3) for k, v in pk.items()})
okr = all(node(m, k)[2] <= node(m, k)[0] + 1e-4 and node(m, k)[3] <= node(m, k)[1] + 1e-4 and -1.001 <= node(m, k)[4] <= 1.001 for m in good for k in range(len(ids)))
check(okr, "per track: RMS never above peak, correlation within -1..1")
mm = [m["m"] for m in good]
check(all(x[5] >= x[0] - 1e-4 and x[6] >= x[1] - 1e-4 for x in mm), "master: true peak >= sample peak")
lm = [x[7] for x in mm[-30:]]; ls = [x[8] for x in mm[-30:]]
check(all(-60 < v < 3 for v in lm) and all(-60 < v < 3 for v in ls), "master: momentary and short-term LUFS in range", {"M": lm[-1], "S": ls[-1]})
check(max(x[4] for x in mm) > 0.5, "master: the correlation reads a mostly mono mix as positive", {"corrMax": max(x[4] for x in mm)})
# continuity: the frames counted in the lines add up to the time played
fr = sum(m["n"] for m in L[1:])
span = L[-1]["_t"] - L[0]["_t"]
check(abs(fr / SR - span) < 0.15, "no gap between lines: the frames in the lines add up to the time", {"framesSec": round(fr / SR, 3), "wallSec": round(span, 3)})

# task NB scopes (alengine 0.63, task UF3's 'NB needs'): each sounding track's last 256 frames, about 20 times a second
def scopes(m):
    out = {}
    for i, sc, b in m.get("ts", []):
        raw = base64.b64decode(b); v = struct.unpack("<%db" % len(raw), raw)
        out[ids[i]] = (sc, [x * sc / 127 for x in v[0::2]], [x * sc / 127 for x in v[1::2]])
    return out
withTs = [m for m in L if m.get("ts")]
check(10 <= len(withTs) / 3.0 <= 30, "scopes: about 20 lines a second carry the tracks' samples", {"perSecond": round(len(withTs) / 3.0, 1)})
allTs = [scopes(m) for m in withTs]
okLen = all(len(x[1]) == 256 and len(x[2]) == 256 for d in allTs for x in d.values())
check(allTs and okLen, "scopes: 256 frames per sounding track", {"tracks": sorted({k for d in allTs for k in d})})
okPk = all(max(max(abs(v) for v in x[1]), max(abs(v) for v in x[2])) <= x[0] * 1.001 + 1e-6 and x[0] <= 1.5 for d in allTs for x in d.values())
check(okPk, "scopes: the samples stay within the scale sent")
kd = [d["kick"] for d in allTs if "kick" in d]
check(len(kd) > 5 and any(max(abs(v) for v in x[1]) > 0.02 for x in kd), "scopes: the kick's snapshot carries its sound", {"lines": len(kd)})
# post-fader and post-pan
P = lambda lst: E.cmd(cmd="params", seq=int(time.time() * 1000) % 100000000, list=json.dumps(lst))
k = ids.index("kick"); b = ids.index("bass")
P([{"n": "kick", "k": "vol", "v": 0}, {"n": "bass", "k": "pan", "v": -1}]); time.sleep(0.15); E.take(); time.sleep(0.6)
L2 = [m for m in E.take() if len(m["t"]) == 5 * len(ids)]
kmax = max(max(node(m, k)[:2]) for m in L2); bl = max(node(m, b)[2] for m in L2); br = max(node(m, b)[3] for m in L2)
check(kmax < 1e-4, "after the fader: the kick at volume 0 reads silence", {"kickPeak": kmax})
check(bl > 0.005 and br < bl * 0.02, "after the pan: the bass hard left reads on the left only", {"rmsL": bl, "rmsR": br})
bs = [scopes(m).get("bass") for m in L2 if m.get("ts")]; bs = [x for x in bs if x]
check(bs and all(max(abs(v) for v in x[2]) <= max(1e-3, 0.02 * max(abs(v) for v in x[1])) for x in bs[2:]), "scopes: after the pan, the bass hard left has no right side", {"lines": len(bs)})
ks = [scopes(m).get("kick") for m in L2[3:] if m.get("ts")]
check(not any(ks), "scopes: a silent track (kick at volume 0) sends no snapshot")
E.cmd(cmd="meters", scopes=False); time.sleep(0.1); E.take(); time.sleep(0.4)
check(not any(m.get("ts") for m in E.take()), "'meters' scopes false: no snapshots")
E.cmd(cmd="meters", scopes=True)
P([{"n": "kick", "k": "vol", "v": 0.9}, {"n": "bass", "k": "pan", "v": 0}]); time.sleep(0.3)

# cost: render time with the meter lines on and off, alternating (the song's sections differ); the sums are always
# kept, the hand-over and the meter thread are what 'off' saves
on_us, off_us, offLines = [], [], 0
for rnd in range(3):
    for want in (True, False):
        E.cmd(cmd="meters", on=want); time.sleep(0.1); E.take(); E.cmd(cmd="play", beat=0); time.sleep(0.1); E.cmd(cmd="reset"); time.sleep(1.5)
        st = E.cmd(cmd="status"); (on_us if want else off_us).append(st.get("renderAvgMicroseconds", 0))
        if not want: offLines += len(E.take())
        else: mt = st.get("meters", {})
E.cmd(cmd="meters", on=True); time.sleep(0.2)
check(offLines == 0, "'meters' off: no lines")
check(mt.get("lines", 0) > 100 and mt.get("usAvg", 1e9) < 2000, "the meter thread's work per line", mt)
# the median of the three rounds (task NB run 38): one round on a busy machine (401 us against 210 and 232) failed the mean
a_on, a_off = sorted(on_us)[1], sorted(off_us)[1]
check(a_on < a_off * 1.15 + 5, "render time per callback with lines on is close to off",
      {"onUs": round(a_on, 1), "offUs": round(a_off, 1), "each": [on_us, off_us], "handOverNs": mt.get("handOverNsAvg")})

# the master's samples equal what the device played: stop, quit, compare with the recorded output
E.take(); time.sleep(1.0); L3 = E.take()
E.cmd(cmd="stop"); time.sleep(0.4); E.take(); time.sleep(1.0); La = E.take()
check(len(La) >= 45, "the first two seconds after Stop: as many lines as while playing", {"linesIn1.0s": len(La)})
time.sleep(2.2); E.take(); time.sleep(1.2); Lq = E.take()
check(len(Lq) <= 8, "silence: a line every 250 ms or so", {"linesIn1.2s": len(Lq)})
check(all(max(m["m"][:2]) == 0 for m in Lq), "silence reads as silence")
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(10)
rec = wav_floats(REC)
seq = []
for m in L3: seq.extend(pcm(m))
if len(seq) > 4000:
    # task NB RL2 (2 Dec): quantize exactly as the engine does (engine_main.cpp: lrint(clamp(x) * 32767.f), float32
    # product, ties to even). Rounding in double put ties such as 17524.5 one step off; since Acid v2 (run 27) changed the
    # test song, the loud probe window held such a tie and the exact probe search found nothing (foundAt -1, run #42).
    f32 = struct.Struct("<f")
    q = [int(round(f32.unpack(f32.pack(max(-1.0, min(1.0, x)) * 32767.0))[0])) for x in rec]
    j = max(range(0, len(seq) - 64, 2), key=lambda i: sum(abs(x) for x in seq[i:i + 64:8]))   # a loud spot, never silence
    probe = seq[j:j + 64]; at = -1
    for i in range(0, len(q) - 64, 2):   # the probe matches within the same 1 step the verdict below allows
        if abs(q[i] - probe[0]) <= 1 and all(abs(a - b) <= 1 for a, b in zip(q[i:i + 64], probe)): at = i; break
    ref = q[at - j:at - j + len(seq)] if at >= j else []
    diff = [abs(x - y) for x, y in zip(ref, seq)] if len(ref) == len(seq) else [99999]
    check(max(diff) <= 1, "the master samples in the lines are what the device played (16-bit, within 1 step of rounding), in order, no gap",
          {"frames": len(seq) // 2, "foundAt": at // 2, "maxStep": max(diff), "off": sum(1 for d in diff if d)})
else:
    check(False, "the master samples in the lines are exactly what the device played", {"samples": len(seq)})

print(json.dumps({"passed": sum(1 for x in results if x[0]), "of": len(results)}))
sys.exit(0 if all(x[0] for x in results) else 1)
