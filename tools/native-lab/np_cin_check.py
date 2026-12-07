"""Task NP 29 (alengine 1.14): the count-in's clicks played by 421Thalamus in a Play's head start ({"cmd":"cin"}, engine/mix/np_cin.h).

    python3 tools/native-lab/np_cin_check.py build/alengine build/albus [outdir]

A song of one tone starts at beat 0 with a 2 s head start ('play' inMs 2000). Before it, 'cin' asks for clicks 1.5, 1.0 and 0.5 s
before the first sound (an accent first). The recording minus the song must be exactly the click sounds x gain, each starting
on its frame (head start - sec x rate), nothing anywhere else, the song itself bit for bit and on time. Also: 'caps' answers cin;
bad sets are refused; a click earlier than the head start is missed (counted) and the others still play; a 'play' without a
'cin' has no clicks (the set is used once); "on":false drops a set; no NaN, sane level, the master's meter never sees them.
"""
import base64, json, math, os, struct, sys, tempfile, time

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

SR = 48000
f32 = lambda v: struct.unpack("<f", struct.pack("<f", v))[0]
n = 3 * SR
TONE = [f32(.3 * math.sin(2 * math.pi * 220 * i / SR)) for i in range(n)]
data = struct.pack("<%df" % (2 * n), *[v for x in TONE for v in (x, x)]); fmt = struct.pack("<HHIIHH", 3, 2, SR, SR * 8, 8, 32)
tone = os.path.join(out, "tone.wav")
open(tone, "wb").write(b"RIFF" + struct.pack("<I", 4 + 8 + len(fmt) + 8 + len(data)) + b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data)
scene = {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": n,
         "nodes": [{"id": "t", "kind": "audio", "vol": 1, "pan": 0, "fx": [], "aclips": [{"file": tone, "at": 0, "off": 0, "dur": 3, "gain": 1}]}],
         "inputs": {"@master": [{"from": "t"}]}}
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
# the click sounds: a short decaying tone burst (an accent and a normal one), as the page renders them
HI = [f32(.8 * math.sin(2 * math.pi * 1500 * i / SR) * math.exp(-i / 600)) for i in range(2400)]
LO = [f32(.6 * math.sin(2 * math.pi * 1000 * i / SR) * math.exp(-i / 600)) for i in range(2400)]
b64 = lambda a: base64.b64encode(struct.pack("<%df" % len(a), *a)).decode()
GAIN = 0.5; W = 2 * SR

def run(steps, inMs=2000):
    for f in os.listdir(out):
        if f.startswith("rec.wav"): os.remove(os.path.join(out, f))
    E = Engine(); time.sleep(0.2)
    E.cmd(cmd="open", rate=SR, buffer=128)
    E.cmd(cmd="project", path=sp)
    ans = [E.cmd(**s) for s in steps]
    E.ev.clear()
    E.cmd(cmd="play", beat=0, inMs=inMs); time.sleep(inMs / 1000 + 1.6)
    E.cmd(cmd="stop"); time.sleep(0.3)
    st = E.cmd(cmd="cin")
    E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    mp = max((m["m"][0] for m in E.ev if isinstance(m.get("m"), list) and m["m"]), default=None)
    return (wav_floats(REC) if os.path.exists(REC) else []), ans, st, mp

def split(rec):
    """the song's first frame in the recording (matched against the tone) and the residual from 1.8 s before it to 1.2 s after"""
    L, R = rec[0::2], rec[1::2]
    cand = [i for i in range(1, len(L) - 2000) if abs(L[i] - TONE[1]) < 1e-7 and abs(L[i + 1] - TONE[2]) < 1e-7 and abs(L[i + 50] - TONE[51]) < 1e-7]
    if not cand: return None
    off = cand[0] - 1
    a, m = off - int(1.8 * SR), int(3.0 * SR)
    if a < 0 or a + m > len(L): return None
    tone_at = lambda j: TONE[j - off] if 0 <= j - off < n else 0.0
    return off, a, [L[a + j] - tone_at(a + j) for j in range(m)], [R[a + j] - tone_at(a + j) for j in range(m)], L, R

# 1. refusals and caps (no play)
E = Engine(); time.sleep(0.2); E.cmd(cmd="open", rate=SR, buffer=128)
caps = E.cmd(cmd="caps")
check(caps.get("ok") and caps.get("cin") is True, "'caps' answers cin (alengine 1.14)")
bad = [E.cmd(cmd="cin", hi=b64(HI), lo=b64(LO), before="0:1"), E.cmd(cmd="cin", hi=b64(HI), lo=b64(LO), before="1:3"),
       E.cmd(cmd="cin", hi="@@", lo=b64(LO), before="1:2"), E.cmd(cmd="cin", hi=b64(HI), lo=b64(LO), before="1:2", gain=9),
       E.cmd(cmd="cin", hi=b64(HI), lo=b64(LO), before="61:1"), E.cmd(cmd="cin", hi=b64(HI), lo=b64(LO), before="")]
check(all(b.get("ok") is False for b in bad), "a click at 0 s, level 3, bad base64, a gain of 9, 61 s and no click are refused", [b.get("error") for b in bad])
st0 = E.cmd(cmd="cin")
check(st0.get("ok") and st0.get("armed") == 0 and st0.get("sets") == 0, "nothing armed after refusals", st0)
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)

# 2. three clicks in the head start
SET = dict(cmd="cin", hi=b64(HI), lo=b64(LO), before="0.5:1,1.5:2,1:1", gain=GAIN)
rec, ans, st, mp = run([SET])
check(ans[0].get("ok") and ans[0].get("armed") == 3, "the set is armed (3 clicks, any order)", ans[0])
sp_ = split(rec) if rec else None
check(sp_ is not None, "the song is found in the recording, whole", len(rec) // 2)
if sp_:
    off, a, dL, dR, L, R = sp_
    m = len(dL); want = [0.0] * m
    for sec, s in ((1.5, HI), (1.0, LO), (0.5, LO)):
        at = (off - int(round(sec * SR))) - a
        for k, x in enumerate(s): want[at + k] += x * GAIN
    errL = max(abs(x - w) for x, w in zip(dL, want)); errR = max(abs(x - w) for x, w in zip(dR, want))
    check(errL < 1e-6 and errR < 1e-6, "song + clicks x gain, each click on its frame before the first sound (left, right)", [errL, errR])
    on = [j + a - off for j in range(1, m) if want[j] != 0 and want[j - 1] == 0]
    check(on == [-71999, -47999, -23999], "onsets 1.5, 1.0 and 0.5 s before the song's first frame (+1: a sound's sample 0 is sin(0))", on)
    check(all(abs(dL[j]) == 0 for j in range(m) if j + a >= off), "from the song's first frame on, the song bit for bit (no click left over)")
    pre = [L[j] for j in range(max(0, off - W + 1), off)]
    check(all(math.isfinite(x) for x in L) and 0.1 < max(map(abs, pre)) <= 0.5, "no NaN; the count-in is heard at a sane level (peak of the head start)", max(map(abs, pre)))
    jumps = max(abs(L[j] - L[j - 1]) for j in range(1, len(L)))
    check(jumps < 0.2, "no clicks beyond the sounds' own shape (largest step)", jumps)
check(st.get("fired") == 3 and st.get("missed") == 0 and st.get("taken") == 1 and st.get("armed") == 0, "the engine counts 3 played, none missed, the set used up", st)
check(mp is not None and mp < 0.3 + 1e-4, "the master's meter never sees the count-in (peak = the tone's)", mp)

# 3. a click earlier than the head start is missed; the rest plays
rec, ans, st, mp = run([dict(SET, before="3:2,1:1")])
check(st.get("fired") == 1 and st.get("missed") == 1, "3 s before a 2 s head start: missed and counted; the 1 s click plays", st)

# 4. a play without a cin: no clicks; a set dropped with on:false: no clicks
for steps, what in (([], "a 'play' with no 'cin'"), ([SET, dict(cmd="cin", on=False)], "a set dropped with \"on\":false")):
    rec, ans, st, mp = run(steps)
    sp_ = split(rec) if rec else None
    if sp_:
        off, a, dL, dR, L, R = sp_
        check(max(map(abs, dL)) == 0 and max(map(abs, dR)) == 0 and st.get("fired") == 0, what + ": the song bit for bit, nothing played", [max(map(abs, dL)), st])
    else: check(False, what + ": the song is found in the recording")

print("np_cin_check: %d/%d" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
