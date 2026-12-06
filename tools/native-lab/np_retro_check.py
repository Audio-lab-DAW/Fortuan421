"""task NP 26 (lane V, alengine 0.98): Capture's sound buffer in 421Thalamus. 'retro' keeps the last sec seconds of what the
project plays at the meters' point (after the master chain, before the listening stage and the click), answers the panel's
peaks and writes the last n frames as a WAV.

    python3 tools/native-lab/np_retro_check.py build/alengine build/albus [outdir]

The null device's input is a 220 Hz sine (AL_NULL_INPUT_TONE, -12 dBFS), monitored on an audio track (mode "in"); the output
is recorded (REC). Checks: 'caps' says retro; off by default (nothing kept); sec 10 keeps a ring; the peaks are 0 where nothing
was played yet and the sine's level where it was (oldest to newest, fill); the kept second is not silent, no NaN, at a sane
level, the 220 Hz sine (the feature keeps the sound); it is EXACTLY the samples the device played (found in the recording);
with Dim on (the listening stage) the output drops but the buffer keeps the undimmed mix; no click inside it; a new sec starts
again; sec 0 ends it; refusals.
"""
import json, math, os, struct, sys, tempfile, time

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

SR = 48000
def goertzel(v, hz):
    if len(v) < 4800: return -1
    c = 2 * math.cos(2 * math.pi * hz / SR); s0 = s1 = 0.0
    for s in v: s0, s1 = s + c * s0 - s1, s0
    return math.sqrt(max(0.0, s0 * s0 + s1 * s1 - c * s0 * s1)) * 2 / len(v)
def peak(v): return max((abs(s) for s in v), default=-1)
def jump(v): return max((abs(v[i] - v[i - 1]) for i in range(1, len(v))), default=-1)
def read_wav(p):
    b = open(p, "rb").read()
    if len(b) < 44 or b[:4] != b"RIFF" or b[36:40] != b"data": return None, 0
    rate = struct.unpack("<I", b[24:28])[0]; n = struct.unpack("<I", b[40:44])[0] // 4
    return list(struct.unpack("<%df" % n, b[44:44 + 4 * n])), rate

sp = os.path.join(out, "retro.json")
json.dump({"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": SR * 120,
           "nodes": [{"id": "mic", "kind": "audio", "vol": 1, "pan": 0, "fx": []}], "inputs": {"@master": [{"from": "mic"}]}}, open(sp, "w"))
os.environ["AL_NULL_INPUT_TONE"] = "220"
g["REC"] = os.path.join(out, "retro_out.wav")
E = Engine(); time.sleep(0.2)
E.cmd(cmd="open", rate=SR, buffer=128); T0 = time.time(); E.cmd(cmd="project", path=sp)
caps = E.cmd(cmd="caps")
check(caps.get("ok") and caps.get("retro") is True, "'caps' answers retro (alengine 0.98)", caps)
r0 = E.cmd(cmd="retro"); f0 = os.path.join(out, "k0.wav"); w0 = E.cmd(cmd="retro", out=f0, n=SR)
check(r0.get("ok") and r0.get("sec") == 0 and w0.get("ok") and w0.get("frames") == 0, "off by default: nothing kept (the playing project untouched)", [r0, w0])
on = E.cmd(cmd="retro", sec=10, peaks=50)
check(on.get("ok") and on.get("sec") == 10 and on.get("rate") == SR and len(on.get("p", [])) == 50 and on.get("fill", 1) < 0.05, "sec 10 keeps a ring; the peaks start empty", {k: on.get(k) for k in ("sec", "rate", "fill")})
E.cmd(cmd="monitor", tracks=json.dumps([{"id": "mic", "ch": [0], "mode": "in"}]))
time.sleep(2.2)
pk = E.cmd(cmd="retro", peaks=100); P = pk.get("p", [])
filled = [x for x in P if x > 0.2]
check(pk.get("ok") and len(P) == 100 and P[0] == 0 and 0.22 < max(P) < 0.28 and 15 <= len(filled) <= 25 and all(x > 0.2 for x in P[-12:]) and 0.18 < pk.get("fill", 0) < 0.3,
      "the peaks: 0 where nothing was played yet, the sine's level (0.25) for the last ~2 s, newest last; fill ~0.22", {"filled": len(filled), "fill": pk.get("fill"), "max": max(P or [0])})
f1 = os.path.join(out, "k1.wav"); w1 = E.cmd(cmd="retro", out=f1, n=SR)
k1, kr = read_wav(f1) if os.path.exists(f1) else (None, 0)
L1 = k1[0::2] if k1 else []; R1 = k1[1::2] if k1 else []
check(w1.get("ok") and w1.get("frames") == SR and kr == SR and len(L1) == SR, "the last second as a 32-bit float stereo WAV, 48000 frames", w1)
check(L1 and all(s == s and abs(s) <= 1 for s in L1 + R1), "no NaN, nothing past full scale", None)
a = goertzel(L1, 220)
check(0.2 < peak(L1) < 0.3 and abs(a - 0.25) < 0.02 and goertzel(L1, 440) < 0.003, "not silent, a sane level: the kept second is the -12 dBFS 220 Hz sine (the feature keeps the sound)", {"peak": round(peak(L1), 4), "220": round(a, 4)})
held = 2 * math.sin(math.pi * 220 / SR) * 0.25
check(L1 and jump(L1) <= held * 1.02, "no click inside the kept second (no step bigger than the sine's own)", {"step": round(jump(L1), 5), "sine": round(held, 5)})
# the listening stage: Dim lowers what the device plays, the buffer keeps the mix before it
E.cmd(cmd="listen", mode="stereo", dim=True); tD = time.time() - T0; time.sleep(1.2)
f2 = os.path.join(out, "k2.wav"); w2 = E.cmd(cmd="retro", out=f2, n=SR // 2)
k2, _ = read_wav(f2) if os.path.exists(f2) else (None, 0); L2 = k2[0::2] if k2 else []
E.cmd(cmd="listen", mode="stereo", dim=False)
re1 = E.cmd(cmd="retro", sec=5); time.sleep(0.3); re2 = E.cmd(cmd="retro")
same = E.cmd(cmd="retro", sec=5)
bad = [E.cmd(cmd="retro", sec=-1), E.cmd(cmd="retro", sec=601), E.cmd(cmd="retro", out="", n=10)]
offr = E.cmd(cmd="retro", sec=0); f3 = os.path.join(out, "k3.wav"); w3 = E.cmd(cmd="retro", out=f3, n=SR)
E.cmd(cmd="monitor", tracks="[]"); time.sleep(0.2)
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
os.environ.pop("AL_NULL_INPUT_TONE", None)
x = wav_floats(g["REC"]) if os.path.exists(g["REC"]) else []
XL = list(x[0::2])
# the kept second is exactly what the device played (no Dim then): find its first 64 samples in the recording
pos = -1; head = L1[:64]   # a sine repeats: every place its head matches is tried
if head:
    for i in range(len(XL) - len(L1) + 1):
        if XL[i] == head[0] and XL[i:i + 64] == head and XL[i:i + len(L1)] == L1: pos = i; break
check(pos >= 0, "the kept second is bit for bit what the device played", {"at": pos / SR if pos >= 0 else None})
dimmed = XL[int((tD + 0.3) * SR):int((tD + 1.0) * SR)]
check(L2 and 0.2 < peak(L2) < 0.3 and dimmed and peak(dimmed) < 0.2, "with Dim on the device plays lower, the buffer keeps the mix before the listening stage", {"kept": round(peak(L2), 4) if L2 else None})
check(re1.get("ok") and re1.get("sec") == 5 and re2.get("fill", 1) < 0.1 and same.get("fill", 0) > 0, "a new sec starts again; the same sec keeps what is there", [re1.get("fill"), re2.get("fill"), same.get("fill")])
check(all(not b.get("ok") for b in bad), "refusals: sec below 0 or above 600, an empty file", [b.get("error") for b in bad])
check(offr.get("ok") and offr.get("sec") == 0 and w3.get("frames") == 0, "sec 0 ends it: nothing kept", [offr, w3])
bad = [w for ok, w in results if not ok]
print(json.dumps({"checks": len(results), "failed": bad}))
sys.exit(1 if bad else 0)
