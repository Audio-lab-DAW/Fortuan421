"""Task PW 3 (alengine 0.70): the displays of Compressor, Limiter, Gate, OTT and Multiband read 421Brain/421Thalamus: the meter
line carries "dr":{"<fx id>":[n, v...]} (what each device's web worklet posts for its display). Any machine.

    python3 tools/native-lab/pw_devgr_check.py build/alengine build/albus [outdir]

A loud tone through comp, limit, gate, ott and mband (one track each) and a quiet one through a gate (closed), played live on the
null device. Checks: 'caps' answers devGr; every device with an id reports, one without an id does not; the values are what the
displays expect (the compressor reduces, its input peak is the tone's; the limiter's gain drops below 1; the open gate says open,
the closed one not; OTT and Multiband give 3 mean gains in dB and 3 band peaks; a delay and a reverb what they add and what goes in); the window counts add up to the web worklets'
rates (limit 1024, gate 512, ott/mband 2048 frames); no line after stop says more than 16 windows; an export says nothing.
"""
import json, math, os, struct, subprocess, sys, tempfile, threading, time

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
LOUD = os.path.join(out, "loud.wav"); write_wav(LOUD, [.7 * math.sin(2 * math.pi * 220 * i / SR) + .2 * math.sin(2 * math.pi * 3100 * i / SR) for i in range(int(T * SR))])
QUIET = os.path.join(out, "quiet.wav"); write_wav(QUIET, [.001 * math.sin(2 * math.pi * 220 * i / SR) for i in range(int(T * SR))])

def scene(path):
    def au(nid, f, fx): return {"id": nid, "kind": "audio", "vol": .3, "pan": 0, "fx": fx, "aclips": [{"file": f, "at": 0, "off": 0, "dur": T, "gain": 1}]}
    nodes = [au("c", LOUD, [{"type": "comp", "id": "fx_c", "p": {"threshold": -30, "ratio": 8}}]),
             au("l", LOUD, [{"type": "limit", "id": "fx_l", "p": {"gain": 12, "ceil": -1}}]),
             au("g", LOUD, [{"type": "gate", "id": "fx_g", "p": {"thr": -40}}]),
             au("q", QUIET, [{"type": "gate", "id": "fx_q", "p": {"thr": -40}}]),
             au("o", LOUD, [{"type": "ott", "id": "fx_o", "p": {}}]),
             au("m", LOUD, [{"type": "mband", "id": "fx_m", "p": {"t1": -40, "t2": -40, "t3": -40, "r1": 6, "r2": 6, "r3": 6}}]),
             au("n", LOUD, [{"type": "limit", "p": {}}]),
             au("d", LOUD, [{"type": "duck", "id": "fx_d", "p": {"src": "l", "amt": 100, "th": -30, "at": 1, "hd": 30, "rl": 150, "fo": "all"}}]),   # task PW 3b
             au("e", LOUD, [{"type": "delay", "id": "fx_e", "p": {"time": .25, "feedback": 40, "mix": 50}}]),   # what a delay or reverb adds (ChainSlot::wetTap)
             au("r", LOUD, [{"type": "reverb", "id": "fx_r", "p": {"mix": 30}}])]
    sc = {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": int(T * SR), "nodes": nodes,
          "inputs": {"@master": [{"from": n["id"]} for n in nodes]}}
    json.dump(sc, open(path, "w"))

E = Engine(); time.sleep(.2)
caps = E.cmd(cmd="caps")
check(caps.get("ok") and caps.get("devGr") is True, "'caps' answers devGr (alengine 0.70)", caps)
check(caps.get("devDuck") is True, "'caps' answers devDuck (alengine 0.71, task PW 3b)", caps)
sp = os.path.join(out, "live.json"); scene(sp)
E.cmd(cmd="open", rate=SR, buffer=128); r = E.cmd(cmd="project", path=sp)
check(r.get("ok"), "the project loads", r)
t0 = time.time(); E.cmd(cmd="play", beat=0); time.sleep(4.2); t1 = time.time(); E.cmd(cmd="stop"); time.sleep(.6)
lines = [(t - t0, m) for t, m in E.ev if t >= t0]
D = {}; frames = 0
for t, m in lines:
    if 1.0 <= t <= 4.0:
        frames += m.get("n", 0)
        for k, v in (m.get("dr") or {}).items(): D.setdefault(k, []).append(v)
print("ids", sorted(D), "frames", frames)
check(set(D) == {"fx_c", "fx_l", "fx_g", "fx_q", "fx_o", "fx_m", "fx_d", "fx_e", "fx_r"}, "every device with an id reports, the one without an id does not", sorted(D))
def cnt(k): return sum(v[0] for v in D.get(k, []))
def last(k): return D[k][-1][1:] if D.get(k) else []
for k, w in (("fx_l", 1024), ("fx_g", 512), ("fx_q", 512), ("fx_o", 2048), ("fx_m", 2048), ("fx_c", 1024), ("fx_d", 512), ("fx_e", 512), ("fx_r", 512)):
    want = frames / w; got = cnt(k)
    check(want > 0 and abs(got - want) <= .12 * want + 2, "%s: %d windows in %.0f frames (the worklet's %d-frame reports: %.1f)" % (k, got, frames, w, want), {"got": got, "want": want})
c = last("fx_c"); check(len(c) == 2 and c[0] < -3 and .5 < c[1] < 1.0, "comp: reduction dB below -3, input peak the tone's (~0.9)", c)
l = last("fx_l"); check(len(l) == 3 and l[2] < .6 and l[0] > 1 and l[1] < 1, "limit: i above 1 (+12 dB), o below 1, g below 0.6", l)
gg = last("fx_g"); check(len(gg) == 3 and gg[2] == 1 and gg[1] > .99 and gg[0] > -20, "gate on the loud tone: open, gain 1, level above -20 dB", gg)
q = last("fx_q"); check(len(q) == 3 and q[2] == 0 and q[1] < .1, "gate on the quiet tone: closed, gain low", q)
o = last("fx_o"); check(len(o) == 6 and all(math.isfinite(x) for x in o) and min(o[:3]) < -1 and max(o[3:]) > .05, "ott: 3 mean gains in dB (some reduce) and 3 band peaks", o)
mb = last("fx_m"); check(len(mb) == 6 and min(mb[:3]) < -3 and max(mb[3:]) > .05, "mband: 3 mean gains in dB (threshold -40: reduces), band peaks", mb)
dk = last("fx_d"); check(len(dk) == 2 and dk[0] > .1 and dk[1] < .05, "duck (task PW 3b): the trigger's peak (linear) and the lowest gain (amt 100 %: near 0)", dk)
for k in ("fx_e", "fx_r"):
    w = last(k); check(len(w) == 2 and w[0] > .02 and abs(w[1] - .9) < .06, k + ": the peak of what it adds, and of what goes in (the tone's, ~0.9)", w)
check(max([v[0] for vs in D.values() for v in vs] or [0]) <= 16, "no entry says more than 16 windows")
after = [m for t, m in E.ev if t > t1 + .3 and m.get("dr")]
check(len(after) <= 2, "after stop the reports stop (windows no longer finish)", len(after))
n0 = len(E.ev); bo = os.path.join(out, "b.wav")
r = E.cmd(timeout=120, cmd="bounce", scene=sp, out=bo, **{"from": 0}, to=4, tail=0, rate=SR, auto="[]")
time.sleep(.4)
check(r.get("ok") and not any(m.get("dr") for t, m in E.ev[n0:]), "an export reports nothing", r)
E.cmd(cmd="quit")
print("pw_devgr_check: %d/%d" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
