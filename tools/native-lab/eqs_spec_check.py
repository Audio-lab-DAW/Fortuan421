"""Task EQS S1 (alengine 0.80): the Pro EQ's live spectrum from 421Thalamus, through the engine. Any machine.
# for: task EQS S1

    python3 tools/native-lab/eqs_spec_check.py build/alengine build/albus [outdir]

Two tracks with a Pro EQ each (a +6 dB bell at 1 kHz), playing a 1 kHz sine, live on the null device. Checks: 'caps' answers
eqSpec; nothing in the meter lines until the page names a shown EQ; then about 30 reports a second for that EQ only (post only,
then post and pre when asked); the 1 kHz peak at the 1 kHz point, pre lower than post by the bell; after stop the reports stop;
hidden again: none; an export reports nothing and renders bit for bit what it rendered before the spectrum was shown.
"""
import base64, json, math, os, struct, subprocess, sys, tempfile, threading, time, hashlib

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else sys.argv[1]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Base = g["Engine"]

class Engine(Base):
    def __init__(self):
        self.ev = []; super().__init__()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if m.get("ev") == "meters": self.ev.append((time.time(), m)); continue
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()

results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

SR = 48000; T = 8.0
def write_wav(path, L):
    n = len(L); data = struct.pack("<%df" % (2 * n), *[v for v in L for _ in (0, 1)])
    fmt = struct.pack("<HHIIHH", 3, 2, SR, SR * 8, 8, 32)
    open(path, "wb").write(b"RIFF" + struct.pack("<I", 4 + 8 + len(fmt) + 8 + len(data)) + b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data)
TONE = os.path.join(out, "tone.wav"); write_wav(TONE, [.5 * math.sin(2 * math.pi * 1000 * i / SR) for i in range(int(T * SR))])
BELL = {"bands": [{"on": True, "t": "peaking", "f": 1000, "q": 1, "g": 6}], "gs": 100, "out": 0}
def scene(path):
    def au(nid, fx): return {"id": nid, "kind": "audio", "vol": .3, "pan": 0, "fx": fx, "aclips": [{"file": TONE, "at": 0, "off": 0, "dur": T, "gain": 1}]}
    nodes = [au("a", [{"type": "eq", "id": "eqA", "p": dict(BELL, _nbid="eqA")}]), au("b", [{"type": "eq", "id": "eqB", "p": dict(BELL, _nbid="eqB")}]),
             au("c", [{"type": "eq", "id": "eqC", "p": dict(BELL)}])]
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": int(T * SR), "nodes": nodes, "inputs": {"@master": [{"from": n["id"]} for n in nodes]}}
    json.dump(sc, open(path, "w"))
P, F0, F1 = 200, 10.0, 22000.0
def point(hz): return round(math.log(hz / F0) / (math.log(F1 / F0) / (P - 1)))
def dec(b): return [12 - x / 2 for x in base64.b64decode(b)]

E = Engine(); time.sleep(.2)
caps = E.cmd(cmd="caps")
check(caps.get("ok") and caps.get("eqSpec") is True, "'caps' answers eqSpec (alengine 0.80)", caps)
sp = os.path.join(out, "live.json"); scene(sp)
def bounce(name):
    bo = os.path.join(out, name); n0 = len(E.ev)
    r = E.cmd(timeout=120, cmd="bounce", scene=sp, out=bo, **{"from": 0}, to=2, tail=0, rate=SR, auto="[]"); time.sleep(.3)
    return r, hashlib.sha1(open(bo, "rb").read()).hexdigest() if r.get("ok") else None, any(m.get("eqs") for t, m in E.ev[n0:])
r0, h0, _ = bounce("before.wav")
E.cmd(cmd="open", rate=SR, buffer=128); r = E.cmd(cmd="project", path=sp)
check(r.get("ok"), "the project loads", r)
def window(secs):
    t0 = time.time(); time.sleep(secs); return [m for t, m in E.ev if t >= t0]
E.cmd(cmd="play", beat=0); time.sleep(.5)
L = window(1.0)
check(L and not any(m.get("eqs") for m in L), "playing, nothing shown: no spectrum in the meter lines", len(L))
a = E.cmd(cmd="eqspec", ids="eqA", pre=""); time.sleep(.3)
L = window(2.0); R = [m["eqs"] for m in L if m.get("eqs")]
check(a.get("ok") and a.get("shown") == 1, "'eqspec' answers", a)
check(45 <= len(R) <= 75, "about 30 reports a second for the shown EQ (%d in 2 s)" % len(R), len(R))
check(all(set(x) == {"eqA"} and len(x["eqA"]) == 1 for x in R), "the shown EQ only, post only", R[:1])
c = dec(R[-1]["eqA"][0]); pk = max(range(P), key=lambda i: c[i])
check(len(c) == P and abs(pk - point(1000)) <= 1, "200 points, the peak at the 1 kHz point (%d, want %d)" % (pk, point(1000)), c[pk])
want = 20 * math.log10(.5 * .42 / 2) + 6
check(abs(c[pk] - want) < 1.5, "its level: the web analyser's for a 0.5 sine after +6 dB (%.1f, want %.1f)" % (c[pk], want))
E.cmd(cmd="eqspec", ids="eqA,eqB,eqC", pre="eqB"); time.sleep(.3)
R = [m["eqs"] for m in window(1.0) if m.get("eqs")]
check(R and all(set(x) == {"eqA", "eqB"} for x in R) and all(len(x["eqB"]) == 2 and len(x["eqA"]) == 1 for x in R), "two shown EQs, pre where asked; an EQ without an id never", R[-1] if R else None)
po, pr = dec(R[-1]["eqB"][0]), dec(R[-1]["eqB"][1]); k = point(1000)
check(abs((po[k] - pr[k]) - 6) < 1.0, "pre differs from post by the bell (+6 dB at 1 kHz: %.1f)" % (po[k] - pr[k]))
st = E.cmd(cmd="eqspec", ids="eqA,eqB", pre="eqB")
print("cost:", st)
E.cmd(cmd="stop"); time.sleep(.4)
R = [m for m in window(1.0) if m.get("eqs")]
check(not R, "stopped: the reports stop", len(R))
E.cmd(cmd="play", beat=0); E.cmd(cmd="eqspec", ids="", pre=""); time.sleep(.3)
R = [m for m in window(1.0) if m.get("eqs")]
check(not R, "hidden again (an empty list): none while playing", len(R))
E.cmd(cmd="stop"); E.cmd(cmd="eqspec", ids="eqA", pre="eqA"); time.sleep(.8)   # the stop's fade has passed
r1, h1, said = bounce("after.wav")
check(r0.get("ok") and r1.get("ok") and h0 == h1 and not said, "an export reports nothing and renders bit for bit as before", [h0, h1, said])
E.cmd(cmd="quit")
print("eqs_spec_check: %d/%d" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
