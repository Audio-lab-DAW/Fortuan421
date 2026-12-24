"""Delay compensation for look-ahead devices (22 Dec 2026): a track, group, return, send, sidechain key or rack with a device
that hands its sound on late (Compressor, Limiter, linear-phase EQ, the spectral devices ...) stays in time with the rest of the
song, as in the old app (its fxLat and mxSolve; the numbers below are the old app's own, measured at commit 8264f85b).

    python3 tools/native-lab/nb_pdc_check.py build/alengine build/albus [outdir]

Any machine; the engine on its null device, its output recorded.
"""
import json, os, subprocess, sys, tempfile, time
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

def wav_write(path, x, sr):
    d = np.stack([x, x], 1).astype("<f4").tobytes()
    import struct
    open(path, "wb").write(b"RIFF" + struct.pack("<I", 36 + len(d)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 3, 2, sr, sr * 8, 8, 32) + b"data" + struct.pack("<I", len(d)) + d)
def wav_read(path):
    d = open(path, "rb").read(); k = d.index(b"data"); return np.frombuffer(d[k + 8:k + 8 + int.from_bytes(d[k + 4:k + 8], "little") // 8 * 8], "<f4").reshape(-1, 2).T.astype(float)

T0 = 12000
def noise(sr):   # one quiet burst of noise, under every threshold
    x = np.zeros(sr * 2); x[T0:T0 + 6000] = np.random.default_rng(3).standard_normal(6000) * 0.004 * np.hanning(6000); return x
for sr in (48000, 44100): wav_write(os.path.join(out, "n%d.wav" % sr), noise(sr), sr)
def track(i, pan, *fx, **k): return dict({"id": i, "kind": "audio", "in": "n48000.wav", "vol": 1, "pan": pan, "fx": list(fx)}, **k)
def bus(i, kind, *fx, **k): return dict({"id": i, "kind": kind, "vol": 1, "pan": 0, "fx": list(fx)}, **k)
def dev(t, **p): return {"type": t, "id": t, "p": p}
def scene(nodes, inputs, sr=48000, name="s"):
    for n in nodes:
        if "in" in n: n["in"] = "n%d.wav" % sr
    p = os.path.join(out, name + ".json")
    json.dump({"sr": sr, "frames": sr * 2, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "nodes": nodes, "inputs": inputs}, open(p, "w")); return p
def render(p):
    r = subprocess.run([albus, p, p + ".wav"], capture_output=True, text=True)
    if r.returncode: raise SystemExit(r.stderr)
    return wav_read(p + ".wav")
def plan(p): return json.loads(subprocess.run([albus, p, "--plan"], capture_output=True, text=True, check=True).stdout)
def late(x, sr=48000):
    n = 1 << 18; c = np.abs(np.fft.irfft(np.fft.rfft(x, n) * np.conj(np.fft.rfft(noise(sr), n)), n)); return int(np.argmax(c[:20000]))
def frm(*ids): return [{"from": i} for i in ids]

# one device on the left track, the right one bare: the old app's latency for it at 48 and 44.1 kHz
BELL = [{"t": "peaking", "f": 1500, "g": 3, "q": 1, "on": True, "sl": 12, "pl": "st"}]
# 24 Dec 2026: a new comp, ott, mband or trans answers at once ("look": 0); one from an older song has no "look" and waits as it always did
DEV = [("comp", {"look": 0}, 0, 0), ("ott", {"look": 0}, 0, 0), ("mband", {"look": 0}, 0, 0), ("trans", {"look": 0}, 0, 0),
       ("comp", {}, 288, 264), ("ott", {}, 288, 264), ("mband", {}, 298, 273), ("trans", {}, 96, 88), ("comp", {"look": 6}, 288, 264), ("mband", {"look": 6.2}, 298, 273), ("limit", {"look": 3}, 144, 132), ("limit", {"look": 3, "style": "aggressive"}, 36, 33), ("limit", {"look": 3, "style": "tp4"}, 162, 150),
       ("limit", {"look": 5}, 240, 221), ("gate", {"look": 3, "thr": -90}, 144, 132), ("vocoder", {}, 214, 196), ("pshift", {}, 2048, 2048), ("pcorr", {}, 2048, 2048), ("reson", {}, 2048, 2048),
       ("crk", {}, 45, 45), ("voice", {}, 1129, 1038), ("duck", {"la": 5}, 240, 221), ("clip", {"ph": "lin", "os": "8x"}, 85, 83), ("clip", {"ph": "lin", "os": "2x", "tp": False}, 35, 35),
       ("trans", {"look": 2}, 96, 88), ("trans", {"look": 5}, 240, 221), ("snps", {}, 367, 340), ("eq", {"lin": True, "bands": BELL}, 2048, 2048), ("eq", {"bands": BELL}, 0, 0), ("drive", {}, 0, 0)]
CLEAN = {"comp", "limit", "gate", "duck", "eq", "clip"}   # these leave the quiet noise as it is: its arrival can be measured exactly
bad = []; heard = []
for t, p, a, b in DEV:
    for sr, want in ((48000, a), (44100, b)):
        s = scene([track("a", -1, dev(t, **p)), track("b", 1)], {"@master": frm("a", "b")}, sr); P = plan(s); A, B = P["nodes"]
        if (A["latency"], A["delay"], B["delay"], P["lead"]) != (want, 0, want, want): bad.append([t, p if t != "eq" else "", sr, A["latency"], B["delay"], want])
        x = render(s); l, r = late(x[0], sr) if t in CLEAN else want, late(x[1], sr)
        if r != want or abs(l - r) > 1: heard.append([t, sr, l, r, want])
check(not bad, "%d devices at two rates: each counts what the old app counted" % len(DEV), bad)
check(not heard, "the track with the device and the bare one arrive on the same frame (rendered sound)", heard)

L = dev("limit"); C = dev("comp", look=6); E = dev("eq", lin=True, bands=BELL)
x = render(scene([track("a", -1), track("b", 1), bus("g", "group", E, C)], {"@master": frm("g", "b"), "g": frm("a")}))
check((late(x[0]), late(x[1])) == (2336, 2336), "devices on a group: the tracks outside it wait", [late(x[0]), late(x[1])])
def ret(vol): return [track("a", -1, E), track("b", 1), bus("r", "return", C, vol=vol)], {"@master": frm("a", "b", "r"), "r": [{"from": "b", "send": 1}]}
p = scene(*ret(1)); x1 = render(p); x0 = render(scene(*ret(0))); P = plan(p)
check([late(x0[0]), late(x0[1]), late((x1 - x0)[1])] == [2048 + 0] * 3, "a linear-phase track, a dry track and its return with a compressor all arrive together", [late(x0[0]), late(x0[1]), late((x1 - x0)[1])])
x = render(scene([track("a", -1), track("b", 1), bus("r", "return", C, vol=0)], {"@master": frm("a", "b", "r"), "r": [{"from": "b", "send": 1}]}))
check([late(x[0]), late(x[1])] == [288, 288], "a compressor on a return: the dry tracks wait for it", [late(x[0]), late(x[1])])
R = dev("ftrack", ch=[{"id": "c1", "g": 0, "pan": -1, "fx": [{"id": "l", "type": "limit", "on": True, "p": {}}]}, {"id": "c2", "g": 0, "pan": 1, "fx": []}], out=0)
x = render(scene([track("a", 0, R)], {"@master": frm("a")}))
check(late(x[0]) == late(x[1]) == 96, "a rack: its dry chain waits for the chain with the limiter (default look-ahead 2 ms)", [late(x[0]), late(x[1])])

# sidechains
duck = {"type": "duck", "id": "d", "p": {"src": "k", "la": 0}}
P = plan(scene([track("k", -1, E), track("b", 1, duck)], {"@master": frm("k", "b")})); N = {n["id"]: n for n in P["nodes"]}
check((N["b"]["head"], N["b"]["delay"], N["k"]["delay"]) == (2048, 0, 0), "a key that arrives late: the ducked track waits before its devices", N["b"])
P = plan(scene([track("k", -1), track("b", 1, C, duck)], {"@master": frm("k", "b")})); N = {n["id"]: n for n in P["nodes"]}
check(N["k"]["delay"] == 288 and N["b"]["head"] == 0, "a compressor before the Ducker: the key waits as long", N)
P = plan(scene([track("a", -1, dev("eq", bands=BELL)), track("b", 1), bus("r", "return")], {"@master": frm("a", "b", "r"), "r": [{"from": "b", "send": 1}]}))
check(not P["planned"] and P["lead"] == 0, "no look-ahead device: nothing waits")

# ---- playing: a knob that changes the look-ahead, a device added, and an export ----
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "nb_twobuf_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_twobuf_check.py")}
exec(compile(src[:src.index("# A: nothing live")], "helpers", "exec"), g)
engine, done = g["engine"], g["done"]
t = np.arange(48000 * 8) / 48000; wav_write(os.path.join(out, "sine.wav"), 0.25 * np.sin(2 * np.pi * 110 * t) * np.minimum(1, t * 20), 48000)
def live(name, *fx): return scene([track("a", -1, *fx, vol=0), dict(track("b", 0), kind="audio"), bus("g", "group")], {"@master": frm("g"), "g": frm("a", "b")}, name=name)
def tone(p):
    s = json.load(open(p)); s["frames"] = 48000 * 8
    for n in s["nodes"]:
        if "in" in n: n["in"] = "sine.wav"
    json.dump(s, open(p, "w")); return p
bare, lim, big = tone(live("bare")), tone(live("lim", dev("limit", look=2))), tone(live("big", dev("eq", lin=True, bands=BELL)))
step = 0.25 * 2 * np.pi * 110 / 48000   # the sine's own largest step from one frame to the next
def heard_steps(rec):   # the largest step, the longest gap and the level of the steady part
    x = np.asarray(rec, dtype=float).reshape(-1, 2)[:, 0]; nz = np.nonzero(np.abs(x) > 1e-4)[0]; x = x[nz[0] + 9600:nz[-1] - 4800]
    e = np.sqrt(np.convolve(x * x, np.ones(960) / 960, "valid")); return float(np.abs(np.diff(x)).max() / step), float(e.min() / (0.25 / 2 ** .5))
for two in (False, True):
    tag = "Dual buffer " + ("on" if two else "off") + ": "
    En = engine("pdc%d" % two); En.cmd(cmd="open", rate=48000, buffer=128); a0 = En.cmd(cmd="project", path=bare)
    if two: En.cmd(cmd="twobuf", on=True, aheadMs=40)
    En.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.9)
    a1 = En.cmd(cmd="project", path=lim); time.sleep(0.6)
    En.cmd(cmd="params", seq=1, list=json.dumps([{"n": "a", "k": "fx", "i": 0, "p": {"look": 8}}])); time.sleep(1.0)
    st = En.cmd(cmd="status"); a2 = En.cmd(cmd="project", path=big); time.sleep(0.6); a3 = En.cmd(cmd="project", path=bare); time.sleep(0.6)
    En.cmd(cmd="stop"); time.sleep(0.2); rec = done(En)
    check([a.get("latencyFrames") for a in (a0, a1, a2, a3)] == [0, 96, 2048, 0], tag + "the engine's lead follows the devices", [a.get("latencyFrames") for a in (a0, a1, a2, a3)])
    s, e = heard_steps(rec)
    check(s < 2.0 and e > 0.0, tag + "a limiter added, its look-ahead turned, a linear-phase EQ in its place, then removed, while the song plays: no click on the other track", {"largestStep": round(s, 2), "quietest": round(e, 2)})
En = engine("exp"); En.cmd(cmd="open", rate=48000, buffer=128)
p = scene([track("a", -1, E), track("b", 1), bus("g", "group", C)], {"@master": frm("g", "b"), "g": frm("a")}, name="exp"); w = os.path.join(out, "exp.wav")
r = En.cmd(cmd="bounce", id=1, scene=p, out=w, **{"from": 0, "to": 3, "tail": 0}); time.sleep(1.5); done(En)
ok = os.path.exists(w); x = wav_read(w) if ok else None
check(ok and [late(x[0]), late(x[1])] == [0, 0], "an export: both tracks start on their own frame, the wait is not in the file", [late(x[0]), late(x[1])] if ok else r)
print("%d checks, %d failed" % (len(results), results.count(False)))
sys.exit(1 if False in results else 0)
