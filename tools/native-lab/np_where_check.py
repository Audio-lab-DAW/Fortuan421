"""Task NP 22 (lane V, alengine 0.73): MIDI clock and time code in step with 421Brain's sound. The page sends the clock and time
code ahead with Web MIDI time stamps; 421Brain tells it which second of the song comes out now ({"cmd":"where"}). Any machine;
the engine on its null device.

    python3 tools/native-lab/np_where_check.py build/alengine build/albus [outdir]

A song (120 bpm) plays a short 1 kHz burst on every beat. Checks: 'caps' answers where; stopped: heard is null; played from beat 4
with a 100 ms head start, 'where' asked every 40 ms: heard grows at the clock's rate (slope 1 within 3 %), starts at 2.0 s when the
head start is over (within 40 ms of the time the answer came back), its jitter around the straight line is small (under 4 ms);
a loop over beats 4 to 6 keeps heard inside 2.0 to 3.0 s and it wraps; stop makes it null again. The sound: renders, no NaN, not
silent, sane level, the bursts come every 24000 frames (asking 'where' changes nothing), no click (no step larger than the
burst's own).
"""
import json, math, os, struct, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else sys.argv[1]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
REC = os.path.join(out, "rec.wav")
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats = g["Engine"], g["wav_floats"]
SR = 48000

results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:300]), flush=True)

T = 20
n = T * SR
f32 = lambda v: struct.unpack("<f", struct.pack("<f", v))[0]
B = int(.02 * SR)
Lin = [0.0] * n
for k in range(0, n, SR // 2):
    for i in range(B):
        if k + i < n: Lin[k + i] = f32(.5 * math.sin(2 * math.pi * 1000 * i / SR) * math.sin(math.pi * i / B))
data = struct.pack("<%df" % (2 * n), *[v for v in Lin for _ in (0, 1)]); fmt = struct.pack("<HHIIHH", 3, 2, SR, SR * 8, 8, 32)
tone = os.path.join(out, "beats.wav")
open(tone, "wb").write(b"RIFF" + struct.pack("<I", 4 + 8 + len(fmt) + 8 + len(data)) + b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data)
scene = {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": n,
         "nodes": [{"id": "mix", "kind": "audio", "vol": 1, "pan": 0, "fx": [], "aclips": [{"file": tone, "at": 0, "off": 0, "dur": T, "gain": 1}]}],
         "inputs": {"@master": [{"from": "mix"}]}}
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
for f in os.listdir(out):
    if f.startswith("rec.wav"): os.remove(os.path.join(out, f))

def ask(E):
    t0 = time.perf_counter(); a = E.cmd(cmd="where"); t1 = time.perf_counter()
    return (t0 + t1) / 2, t1 - t0, a

E = Engine(); time.sleep(0.2)
check(E.cmd(cmd="open", rate=SR, buffer=128).get("ok"), "device opens (128 frames)")
caps = E.cmd(cmd="caps")
check(caps.get("ok") and caps.get("where") is True, "'caps' answers where (alengine 0.73)", caps)
check(E.cmd(cmd="project", path=sp).get("ok"), "the song loads")
_, _, w0 = ask(E)
check(w0.get("ok") and w0.get("heard", 0) is None and w0.get("playing") is False, "stopped: heard is null", w0)
pa = E.cmd(cmd="play", beat=4, inMs=100); tp = time.perf_counter()
check(pa.get("ok"), "plays from beat 4 with a 100 ms head start", pa)
S = []
end = time.perf_counter() + 3.0
while time.perf_counter() < end:
    S.append(ask(E)); time.sleep(0.04)
lat = next((a.get("latencyFrames") for _, _, a in S if a.get("latencyFrames") is not None), None)
P = [(t, a["heard"]) for t, rt, a in S if a.get("heard") is not None and rt < .01 and t > tp + .2]
check(len(P) > 40, "heard answered while playing (round trip under 10 ms)", [len(P), len(S), lat])
if len(P) > 40:
    mt = sum(t for t, _ in P) / len(P); mh = sum(h for _, h in P) / len(P)
    sl = sum((t - mt) * (h - mh) for t, h in P) / sum((t - mt) ** 2 for t, _ in P)
    check(abs(sl - 1) < .03, "heard grows at the clock's rate", round(sl, 4))
    res = [h - (mh + (t - mt)) for t, h in P]; sd = math.sqrt(sum(r * r for r in res) / len(res))
    check(sd < .004, "jitter around the straight line under 4 ms", round(sd * 1000, 2))
    # where the line says the song was at 2.0 s (beat 4), against the head start's end
    t2 = mt + (2.0 - mh)
    check(abs(t2 - (tp + .1)) < .04 + (lat or 0) / SR, "beat 4 is heard when the head start is over", round((t2 - tp - .1) * 1000, 1))
    check(all(math.isfinite(h) for _, h in P), "heard is a number")
E.cmd(cmd="loop", on=True, a=4, b=6)
L = []
end = time.perf_counter() + 2.5
while time.perf_counter() < end:
    L.append(ask(E)); time.sleep(0.04)
H = [a["heard"] for _, _, a in L if a.get("heard") is not None]
H2 = H[len(H) // 3:]
wr = sum(1 for x, y in zip(H2, H2[1:]) if y < x - .5)
check(H2 and min(H2) >= 2.0 - .01 - (lat or 0) / SR and max(H2) <= 3.0 + .01, "a loop over beats 4 to 6 keeps heard inside 2.0 to 3.0 s", [round(min(H2), 3), round(max(H2), 3)] if H2 else None)
check(wr >= 1, "heard wraps with the loop", wr)
E.cmd(cmd="loop", on=False)
E.cmd(cmd="stop"); time.sleep(0.3)
_, _, w1 = ask(E)
check(w1.get("ok") and w1.get("heard", 0) is None, "stopped again: heard is null", w1)
st = E.cmd(cmd="status")
check(st.get("protect", {}).get("nonFinite", 1) == 0, "no NaN in the engine", st.get("protect"))
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
rec = wav_floats(REC) if os.path.exists(REC) else []
R = rec[0::2]
check(len(R) > 3 * SR, "the play is recorded", len(R))
if len(R) > 3 * SR:
    check(all(math.isfinite(v) for v in rec), "no NaN")
    pk = max(abs(v) for v in rec)
    check(.3 < pk <= .51, "not silent, sane level", round(pk, 4))
    # burst onsets in the first 2.5 s of sound (before the loop): every 24000 frames
    on = []; i = 0
    while i < len(R):
        if abs(R[i]) > 1e-4: on.append(i); i += B + 100
        else: i += 1
    on = on[:5]
    d = [b - a for a, b in zip(on, on[1:])]
    check(len(d) >= 4 and all(abs(x - SR // 2) <= 1 for x in d), "the bursts come every 24000 frames", d)
    if on:
        seg = R[on[0]:on[0] + n]
        bs = max(abs(Lin[k + 1] - Lin[k]) for k in range(B))
        st2 = max(abs(seg[k + 1] - seg[k]) for k in range(min(len(seg), int(2.4 * SR)) - 1))
        check(st2 <= bs * 1.05 + 1e-6, "no click (no step larger than the burst's own)", [round(st2, 5), round(bs, 5)])
print("np_where_check: %d/%d" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
