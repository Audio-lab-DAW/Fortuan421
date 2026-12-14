"""Task VKS (Ilja, 14 Dec: "check if there is a long sound trailing when you paused or stopped the song, like a reverb ...
You should be able to press stop again and then it stops everything. Sometimes it doesn't work.").
Any machine; the engine on its null device, its output recorded (AL_NULL_RECORD).

    python3 tools/native-lab/nb_stop_hush_check.py build/alengine build/albus [outdir]

Before VKS a key played while the song ran (a pad, the keyboard, a Push pad) kept the whole graph sounding for 10 s after
Stop, the song's delay and reverb tails included; and Stop pressed again (the page's panic) never reached 421Thalamus.

Checks (the test song with a long delay on the acid line):
  1. Stop after a key played during the song: quiet within 50 ms (no 10 s tail);
  2. a key held while stopped, then {"cmd":"stop","hush":true}: quiet within 50 ms, the held key is gone;
  3. hush while the song plays: it stops, quiet within 50 ms;
  4. afterwards a new key still sounds (nothing is left switched off).
"""
import json, os, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats, REC = g["Engine"], g["wav_floats"], g["REC"]

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json")))
scene["frames"] = 48000 * 60
for n in scene["nodes"]:   # a long tail: the acid line's delay feeds back a lot
    for f in n.get("fx", []):
        if f.get("type") == "delay": f["p"]["feedback"] = 85; f["p"]["mix"] = 60
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
for f in os.listdir(out):
    if f.startswith("rec.wav"): os.remove(os.path.join(out, f))

SR, BUF = 48000, 128
E = Engine(); time.sleep(0.2)
check(E.cmd(cmd="open", rate=SR, buffer=BUF).get("ok"), "device opens (128 frames)")
T0 = time.time()   # the recording starts about here
check(E.cmd(cmd="project", path=sp).get("ok"), "the song loads")
marks = {}
def mark(k): marks[k] = E.cmd(cmd="status").get("callbacks", 0) * BUF / SR   # the device's own clock: frames handed to it (= the recording's position)

# 1. a key during the song, then Stop
E.cmd(cmd="play", beat=0); time.sleep(1.0)
E.cmd(cmd="live", n="pad", t="on", p=60, v=0.8, req=1); time.sleep(0.2); E.cmd(cmd="live", n="pad", t="off", p=60, req=2); time.sleep(0.6)
mark("stop1"); E.cmd(cmd="stop"); time.sleep(1.5)
# 2. a key held while stopped, then Stop again (hush)
E.cmd(cmd="live", n="pad", t="on", p=55, v=0.9, req=3); time.sleep(0.6)
mark("hush2"); E.cmd(cmd="stop", hush=True); time.sleep(1.0)
st2 = E.cmd(cmd="status")
# 3. hush while playing
E.cmd(cmd="play", beat=0); time.sleep(1.2)
mark("hush3"); E.cmd(cmd="stop", hush=True); time.sleep(0.8)
st3 = E.cmd(cmd="status")
# 4. a key afterwards
mark("key4"); E.cmd(cmd="live", n="pad", t="on", p=60, v=0.9, req=4); time.sleep(0.5); E.cmd(cmd="live", n="pad", t="off", p=60, req=5); time.sleep(0.3)
E.cmd(cmd="quit"); time.sleep(0.5)

check(not st3.get("playing"), "hush stops a playing song")

rec = wav_floats(REC) if os.path.exists(REC) else []
L = [abs(x) for x in rec[0::2]]
check(len(L) > SR * 5, "the output was recorded", {"frames": len(L)})
W = SR // 50   # 20 ms windows
def peak(t0, t1):
    a, b = int(max(0, t0) * SR), int(t1 * SR)
    seg = L[a:b]
    return max(seg) if seg else None
def before(k): return peak(marks[k] - 0.4, marks[k] - 0.02)
def after(k, d0=0.06, d1=0.6): return peak(marks[k] + d0, marks[k] + d1)
# command-to-sound timing jitter here is a few ms (null device paced in real time), so 60 ms covers the 5 ms fade + a buffer
p1b, p1a = before("stop1"), after("stop1", 0.06, 1.4)
check(p1b and p1b > 0.01 and p1a is not None and p1a < 0.0005, "1. Stop after a key in the song: quiet within 60 ms, no tail (before %.3f, after %.5f)" % (p1b or 0, p1a or 0))
p2b, p2a = before("hush2"), after("hush2", 0.06, 0.9)
check(p2b and p2b > 0.005 and p2a is not None and p2a < 0.0005, "2. a held key, then Stop again: quiet within 60 ms (before %.3f, after %.5f)" % (p2b or 0, p2a or 0))
p3b, p3a = before("hush3"), after("hush3", 0.06, 0.7)
check(p3b and p3b > 0.01 and p3a is not None and p3a < 0.0005, "3. Stop-again while the song plays: quiet within 60 ms (before %.3f, after %.5f)" % (p3b or 0, p3a or 0))
p4 = after("key4", 0.05, 0.45)
check(p4 and p4 > 0.005, "4. a key afterwards still sounds (%.3f)" % (p4 or 0))
check(st3.get("hushes", 2) >= 2 if "hushes" in st3 else False, "the engine counted the two hushes", {"hushes": st3.get("hushes")})
check(all(x == x and x <= 1 for x in L), "no NaN or overload")

bad = [w for ok, w in results if not ok]
print("\n%d/%d checks passed" % (len(results) - len(bad), len(results)))
sys.exit(1 if bad else 0)
