"""Task PW 5 (alengine 0.76): the metronome's click played by 421Thalamus ({"cmd":"click"}, engine/mix/pw_click.h). Any machine.

    python3 tools/native-lab/pw_click_check.py build/alengine build/albus [outdir]

A song of one tone (120 bpm, loop beats 0 to 4) plays on the null device with clicks on beats 1, 2 and 3 (an accent on 1), then
again with the click off. The recording minus the song must be: the click's samples x gain, starting exactly on each beat's frame,
in every pass of the loop, accent, normal and level 3 as sent, a level without a sound silent; nothing anywhere else (bit for bit); nothing at all with the click off.
Also: 'caps' answers click; bad sets are refused; a level-only change; the master's meter never sees the click.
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
Base, wav_floats = g["Engine"], g["wav_floats"]

class Engine(Base):
    def __init__(self):
        self.ev = []; super().__init__()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if m.get("ev") == "meters": self.ev.append(m); continue
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()

results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:300]), flush=True)

SR = 48000; FPB = SR // 2; LOOP = 4 * FPB
f32 = lambda v: struct.unpack("<f", struct.pack("<f", v))[0]
n = 6 * SR
TONE = [f32(.3 * math.sin(2 * math.pi * 220 * i / SR)) for i in range(n)]
data = struct.pack("<%df" % (2 * n), *[v for x in TONE for v in (x, x)]); fmt = struct.pack("<HHIIHH", 3, 2, SR, SR * 8, 8, 32)
tone = os.path.join(out, "tone.wav")
open(tone, "wb").write(b"RIFF" + struct.pack("<I", 4 + 8 + len(fmt) + 8 + len(data)) + b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data)
scene = {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": n,
         "nodes": [{"id": "t", "kind": "audio", "vol": 1, "pan": 0, "fx": [], "aclips": [{"file": tone, "at": 0, "off": 0, "dur": 6, "gain": 1}]}],
         "inputs": {"@master": [{"from": "t"}]}}
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
HI = [0.5] * 200 + [0.25] * 100; LO = [-0.25] * 150; S3 = [0.125] * 80   # level 3 (alengine 1.78): a soft beat with a sound of its own
b64 = lambda a: __import__("base64").b64encode(struct.pack("<%df" % len(a), *a)).decode()
GAIN = 0.5

def run(click_on):
    for f in os.listdir(out):
        if f.startswith("rec.wav"): os.remove(os.path.join(out, f))
    E = Engine(); time.sleep(0.2)
    E.cmd(cmd="open", rate=SR, buffer=128)
    if click_on:
        caps = E.cmd(cmd="caps")
        check(caps.get("ok") and caps.get("click") is True, "'caps' answers click (alengine 0.76)")
        bad = [E.cmd(cmd="click", on=True, hi=b64(HI), lo=b64(LO), at="3:1,1:1"), E.cmd(cmd="click", gain=9),
               E.cmd(cmd="click", on=True, hi="@@", lo=b64(LO), at="1:2"), E.cmd(cmd="click", on=True, hi=b64(HI), lo=b64(LO), at="1:5")]
        check(all(b.get("ok") is False for b in bad), "falling beats, a gain of 9, bad base64 and level 5 are refused", [b.get("error") for b in bad])
    E.cmd(cmd="project", path=sp)
    E.cmd(cmd="loop", on=True, a=0, b=4)
    a = E.cmd(cmd="click", on=True, hi=b64(HI), lo=b64(LO), s3=b64(S3), at="1:2,2:1,2.5:4,3:3", gain=0.2) if click_on else E.cmd(cmd="click", on=False)
    if click_on:
        check(a.get("ok") and a.get("clicks") == 4, "the set is taken (4 clicks; the one of level 4 has no sound and stays silent)", a)
        check(E.cmd(cmd="click", gain=GAIN).get("gain") == GAIN, "a level-only change")
    E.ev.clear()
    E.cmd(cmd="play", beat=0); time.sleep(4.6)
    E.cmd(cmd="stop"); time.sleep(0.3)
    st = E.cmd(cmd="click")
    E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    mp = max((m["m"][0] for m in E.ev if isinstance(m.get("m"), list) and m["m"]), default=None)
    return (wav_floats(REC) if os.path.exists(REC) else []), st, mp

def residual(rec):
    L, R = rec[0::2], rec[1::2]
    f0 = next(i for i, v in enumerate(L) if abs(v) > 1e-6)   # the tone's second sample (sin(0) = 0 is the one before)
    off = min(range(f0 - 3, f0 + 3), key=lambda o: sum(abs(L[o + i] - TONE[i]) for i in range(1, 2000)))
    m = min(len(L) - off, int(4.3 * SR))
    return [L[off + j] - TONE[j % LOOP] for j in range(m)], [R[off + j] - TONE[j % LOOP] for j in range(m)], m

rec, st, mp = run(True)
check(len(rec) > 8 * SR, "the play is recorded", len(rec) // 2)
if len(rec) > 8 * SR:
    dL, dR, m = residual(rec)
    want = [0.0] * m
    for p in range(3):
        for b, s in ((1, HI), (2, LO), (3, S3)):
            at = p * LOOP + b * FPB
            for k, x in enumerate(s):
                if at + k < m: want[at + k] = x * GAIN
    errL = max(abs(a - w) for a, w in zip(dL, want)); errR = max(abs(a - w) for a, w in zip(dR, want))
    check(errL < 1e-6 and errR < 1e-6, "song + click x gain, each click on its beat's frame, in every loop pass (left, right)", [errL, errR])
    quiet = [j for j in range(m) if want[j] == 0 and dL[j] != 0]
    check(not quiet, "outside the clicks the output is the song bit for bit", quiet[:5])
    on = [j for j in range(1, m) if want[j] != 0 and want[j - 1] == 0]
    check(on[:6] == [FPB, 2 * FPB, 3 * FPB, LOOP + FPB, LOOP + 2 * FPB, LOOP + 3 * FPB], "onsets at frames 24000, 48000, 72000 and again after the wrap", on[:6])
check(st.get("fired", 0) >= 6 and st.get("taken", 0) >= 1, "the engine counts the clicks it played", st)
check(mp is not None and mp < 0.3 + 1e-4, "the master's meter never sees the click (peak = the tone's)", mp)

rec, st, mp = run(False)
if len(rec) > 8 * SR:
    dL, dR, m = residual(rec)
    check(max(map(abs, dL)) == 0 and max(map(abs, dR)) == 0, "click off: the song bit for bit", [max(map(abs, dL)), max(map(abs, dR))])
check(st.get("fired") == 0, "click off: nothing played", st)

print("pw_click_check: %d/%d" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
