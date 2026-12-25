"""Recordings start before you pressed Record (alengine 1.77, thalamus/parts/early.inc). Any machine; null device, about 40 s.

    python3 tools/native-lab/nb_early_check.py build/alengine build/albus [outdir]

While a track is armed the last seconds of its input are kept: the first take of a recording has them in front of its beat ("pre"),
without a seam, and later takes do not; a track that did not ask gets a plain take; off or no track = nothing kept and the input
closed; what was just played can be kept as a file without the silence around it, placed where it was heard when the song played.
"""
import json, math, os, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, "nb_played_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_played_check.py"), "__name__": "x"}
exec(compile(src[:src.index("\ndef off(")], "helpers", "exec"), g)
engine, load, wav, check, results, wav_floats, SR, out = (g[k] for k in ("engine", "load", "wav", "check", "results", "wav_floats", "SR", "out"))
from concurrent.futures import ThreadPoolExecutor
TONE = {"AL_NULL_INPUT_TONE": "440"}
T = lambda *t: json.dumps([dict(id=i, ch=[0, 1], **k) for i, k in t])

def start(name, clips=(), **env):
    E = engine(name, **env); d = os.path.join(out, name + "-takes"); os.makedirs(d, exist_ok=True)
    s = {"sr": SR, "quantum": 128, "bpm": 120, "frames": 60 * SR, "master": 1, "masterFx": [], "nodes": [{"id": "a", "kind": "audio", "vol": 1, "pan": 0, "fx": [], "aclips": list(clips)}], "inputs": {"@master": [{"from": "a"}]}}
    load(E, name, s); E.cmd(cmd="source", source="project"); return E, d
def quit_(E): E.cmd(cmd="quit"); E.p.wait(10)
def jump(x): return max(abs(x[i + 1] - x[i]) for i in range(len(x) - 1))

def take():
    E, d = start("take", **TONE); o = []
    r = E.cmd(cmd="early", sec=10, tracks=T(("a", {}))); time.sleep(2.0)
    a = E.cmd(cmd="record", dir=d, tracks=T(("a", {"early": True}), ("b", {}))); E.cmd(cmd="play", beat=8); time.sleep(1.0); E.cmd(cmd="stop"); time.sleep(0.3)
    E.cmd(cmd="play", beat=16); time.sleep(0.6); E.cmd(cmd="stop"); time.sleep(0.15)
    k = E.cmd(cmd="record", off=True)["takes"]; f = {(t["id"], round(t["beat"] / 8)): t for t in k}
    t, p = f[("a", 1)], f[("b", 1)]; x = wav_floats(t["path"])[::2]; q = wav_floats(p["path"])[::2]
    o.append((r["ok"] and r["sec"] == 10 and r["channels"] == 2 and a["ok"], "an armed track's input is kept", r))
    o.append((1.8 * SR < t["pre"] < 3 * SR and len(x) == t["frames"] == t["pre"] + p["frames"], "the take has the two seconds from before Record", [t["pre"], t["frames"], p["frames"]]))
    o.append((t["beat"] == p["beat"] and abs(t["beat"] - 8) < 0.2 and x[t["pre"]:] == q, "from its beat on it is the same as a take without them", [t["beat"], p["beat"]]))
    o.append((jump(x) < 0.02, "no seam between the two", jump(x)))
    o.append((p["pre"] == 0 and f[("a", 2)]["pre"] == 0 and f[("a", 2)]["frames"] < SR, "not in a track that did not ask, nor in the second take", [p["pre"], f[("a", 2)]["pre"]]))
    s = E.cmd(cmd="status"); o.append((s["inputOn"], "the input stays open for the next time", s["inputOn"]))
    r = E.cmd(cmd="early", sec=0); s = E.cmd(cmd="status"); o.append((r["ok"] and not s["inputOn"], "off: the input closes", s["inputOn"]))
    E.cmd(cmd="record", dir=d, tracks=T(("a", {"early": True}))); E.cmd(cmd="play", beat=0); time.sleep(0.5); E.cmd(cmd="stop"); time.sleep(0.1)
    t = E.cmd(cmd="record", off=True)["takes"][0]; o.append((t["pre"] == 0 and t["frames"] > 0, "and a take is a plain one", t["pre"])); quit_(E); return o
def limits():
    E, d = start("limits", **TONE); o = []
    E.cmd(cmd="early", sec=2, tracks=T(("a", {}))); time.sleep(5.5)   # round the ring's end
    r = E.cmd(cmd="early", sec=2, tracks=T(("a", {}), ("b", {}))); E.cmd(cmd="record", dir=d, tracks=T(("a", {"early": True}))); E.cmd(cmd="play", beat=0); time.sleep(0.5); E.cmd(cmd="stop"); time.sleep(0.1)
    t = E.cmd(cmd="record", off=True)["takes"][0]; x = wav_floats(t["path"])[::2]
    o.append((r["kept"] == 2 and abs(t["pre"] - 2 * SR) < 64 and jump(x) < 0.02, "never more than asked for, whole after the ring went round", [r["kept"], t["pre"], jump(x)]))
    E.cmd(cmd="monitor", tracks='[{"id":"a","ch":[0,1],"mode":"in","armed":true}]'); time.sleep(0.5); E.cmd(cmd="monitor", tracks="[]")
    s = E.cmd(cmd="status"); o.append((s["inputOn"], "the end of monitoring does not close it", s["inputOn"]))
    E.cmd(cmd="early", sec=2, tracks="[]"); s = E.cmd(cmd="status"); o.append((not s["inputOn"], "no armed track: closed", s["inputOn"])); quit_(E); return o
def bluetooth():
    E, d = start("bt", AL_NULL_BLUETOOTH="1"); r = E.cmd(cmd="early", sec=10, tracks=T(("a", {}))); s = E.cmd(cmd="status"); quit_(E)
    return [(r.get("ok") and (r.get("why") == "bluetooth" and not s["inputOn"] or r["sec"] == 10), "a Bluetooth microphone is not opened for it", r)]
def keep():
    # the input hears the output: a tone from beat 4 to 6 (at 120: seconds 2 to 3)
    f = os.path.join(out, "one.wav"); wav(f, [0.3 * math.sin(2 * math.pi * 300 * i / SR) for i in range(SR)])
    E, d = start("keep", clips=[{"file": f, "at": 4, "off": 0, "dur": 1, "gain": 1}]); o = []
    E.cmd(cmd="early", sec=20, tracks=T(("a", {}))); n = E.cmd(cmd="early", keep=T(("a", {})), dir=d)
    o.append((n["ok"] and n["takes"] == [], "nothing was played: nothing to keep", n))
    E.cmd(cmd="play", beat=2); time.sleep(3.0); E.cmd(cmd="stop"); time.sleep(1.0)
    k = E.cmd(cmd="early", keep=T(("a", {})), dir=d)["takes"]; t = k[0] if k else {}; x = wav_floats(t["path"])[::2] if k else [0]
    first = next((i for i, v in enumerate(x) if abs(v) > 0.01), 0); heard = t.get("beat", -9) + first / SR * 2
    o.append((len(k) == 1 and 1.2 * SR < t["frames"] < 1.8 * SR, "what was heard, without the silence around it", t))
    o.append((abs(heard - 4) < 0.02, "placed where it was heard, though the song stands by now", heard)); quit_(E); return o

with ThreadPoolExecutor(2) as ex:
    for r in ex.map(lambda f: f(), [take, limits, keep, bluetooth]):
        for ok, what, extra in r: check(ok, what, extra)
print("%d of %d checks passed" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
