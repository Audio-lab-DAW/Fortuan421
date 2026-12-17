"""task CXR (alengine 1.57): Cortex plays from a monitored microphone whose rate differs from the output's.
Ilja's Mac mini: USB microphone at 48 kHz, Bluetooth speaker at 44.1 kHz; 'monitor' used to refuse ("the input runs at 48000 Hz and
the output at 44100 Hz") and Cortex stayed silent.

    python3 tools/native-lab/cxr_mic_rate_check.py build/alengine build/albus [outdir]

The null device's input is a 220 Hz sine at AL_NULL_INPUT_RATE (48000) while the output runs at 44100. Checks: 'monitor' takes the
track and says resampled; a plain audio track hears the tone at 220 Hz (the right pitch, so the rate is converted, not just copied)
without gaps; a Cortex track with Input Audio makes sound around 220 Hz; status counts converted frames; same rate still works
(not resampled).
"""
import json, math, os, sys, tempfile, time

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

def scene(path, sr, node):
    ms = {"sr": sr, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "frames": sr * 120,
          "nodes": [node], "inputs": {"@master": [{"from": node["id"]}]}}
    json.dump(ms, open(path, "w"))

def run(name, sr, node, inrate):
    rec = os.path.join(out, name + ".wav"); g["REC"] = rec
    sp = os.path.join(out, name + ".json"); scene(sp, sr, node)
    if inrate: os.environ["AL_NULL_INPUT_RATE"] = str(inrate)
    else: os.environ.pop("AL_NULL_INPUT_RATE", None)
    E = Engine(); time.sleep(0.2)
    E.cmd(cmd="open", rate=sr, buffer=256); t0 = time.time(); E.cmd(cmd="project", path=sp)
    time.sleep(1.0)
    r_in = E.cmd(cmd="monitor", tracks=json.dumps([{"id": node["id"], "ch": [0], "mode": "in"}]))
    a = time.time() - t0; time.sleep(2.5); b = time.time() - t0 - 0.1
    st = E.cmd(cmd="status")
    E.cmd(cmd="monitor", tracks="[]"); time.sleep(0.3)
    E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)
    x = wav_floats(rec) if os.path.exists(rec) else []
    L = list(x[0::2])
    return r_in, st, L[int((a + 0.8) * sr):int(b * sr)]

def peak(v): return max((abs(s) for s in v), default=-1)
def goertzel(v, hz, sr):
    if len(v) < 4800: return -1
    c = 2 * math.cos(2 * math.pi * hz / sr); s0 = s1 = 0.0
    for s in v: s0, s1 = s + c * s0 - s1, s0
    return math.sqrt(max(0.0, s0 * s0 + s1 * s1 - c * s0 * s1)) * 2 / len(v)
def longest_quiet(v, thr=0.02):
    best = cur = 0
    for s in v:
        cur = cur + 1 if abs(s) < thr else 0; best = max(best, cur)
    return best

os.environ["AL_NULL_INPUT_TONE"] = "220"
aud = {"id": "a", "kind": "audio", "clips": [], "vol": 1, "pan": 0, "fx": []}
r1, st1, x1 = run("audio_rs", 44100, aud, 48000)
check(r1.get("ok") and r1.get("resampled") is True and abs(r1.get("inRate", 0) - 48000) < 1, "'monitor' takes a 48 kHz input with a 44.1 kHz output and says resampled", r1)
m = st1.get("monitor", {})
check(m.get("rs", 0) > 44100 and m.get("live") is True, "status counts converted frames", m)
f220, f202, f240 = goertzel(x1, 220, 44100), goertzel(x1, 220 * 44100 / 48000, 44100), goertzel(x1, 220 * 48000 / 44100, 44100)
check(f220 > 0.05 and f220 > 10 * max(f202, f240), "the audio track hears the tone at its real pitch (220 Hz, not 202 or 239)", {"220": round(f220, 4), "202": round(f202, 4), "239": round(f240, 4)})
check(len(x1) > 44100 and longest_quiet(x1) < 300, "no gaps in the converted input", {"secs": round(len(x1) / 44100, 2), "quietRun": longest_quiet(x1)})

cx = {"id": "c", "kind": "midi", "inst": {"preset": "cortex", "ma": "proxima-beam", "src": "Audio", "lat": "Live", "mix": 100}, "clips": [], "vol": 1, "pan": 0, "fx": []}
r2, st2, x2 = run("cortex_rs", 44100, cx, 48000)
check(r2.get("ok") and r2.get("resampled") is True, "'monitor' takes the Cortex track at another rate", r2)
pk = peak(x2)
check(0.003 < pk < 2, "Cortex makes sound from the converted microphone", {"peak": round(pk, 4)})
check(all(s == s for s in x2), "no NaN")

r3, st3, x3 = run("audio_same", 48000, aud, 0)
check(r3.get("ok") and r3.get("resampled") is False and goertzel(x3, 220, 48000) > 0.05, "same rate: not resampled, still heard", {"r": r3, "220": round(goertzel(x3, 220, 48000), 4)})
os.environ.pop("AL_NULL_INPUT_TONE", None); os.environ.pop("AL_NULL_INPUT_RATE", None)
bad = [w for ok, w in results if not ok]
print(json.dumps({"checks": len(results), "failed": bad}))
sys.exit(1 if bad else 0)
