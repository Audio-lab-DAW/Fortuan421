"""Gain, Mix and level of every device (thalamus core/graph.h, parts/levels.inc). Any machine; null device, about 20 s.

    python3 tools/native-lab/nb_device_gain_check.py build/alengine build/albus [outdir]

Every effect has a Gain (og, dB); one without a dry and wet balance of its own has a Mix as well (omx, %): the untouched sound comes in
as late as the device is, before the Gain. Both are numbers like any other, so a lane moves them in a device that never had them.
{"cmd":"levels"} names the track whose devices show their level: peak, energy in and energy out of each, nothing of the other tracks.
"""
import json, math, os, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, "nb_difference_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_difference_check.py"), "__name__": "x"}
exec(compile(src[:src.index("\ndef takes_away(")], "helpers", "exec"), g)
engine, load, check, results, wav_floats, SR, out, fx, song, part, rms, noise, tone = (g[k] for k in ("engine", "load", "check", "results", "wav_floats", "SR", "out", "fx", "song", "part", "rms", "noise", "tone"))
from concurrent.futures import ThreadPoolExecutor

def _read(self):   # the helpers' reader, which keeps the meter lines as well
    self.lines = []
    for line in self.p.stdout:
        try: m = json.loads(line)
        except Exception: continue
        if m.get("ev") == "meters": self.lines.append(m)
        if "ev" in m: continue
        with self.cv: self.answers.append(m); self.cv.notify_all()
g["g"]["EngineBase"]._read = _read

def bounces(name, jobs):
    """jobs: (scene, automation or None); the left channel of each export's 4 s"""
    E = engine(name); r = []
    for k, (s, auto) in enumerate(jobs):
        load(E, name, s); p = os.path.join(out, "%s%d.wav" % (name, k))
        a = E.cmd(timeout=60, cmd="bounce", out=p, **{"from": 0}, to=8, tail=0, **({"auto": json.dumps(auto)} if auto else {}))
        r.append(wav_floats(p)[::2] if a.get("ok") else [])
    E.cmd(cmd="quit"); E.p.wait(10); return r
def alone(f, file=tone): s = song([f] if f else [], file=file); s["nodes"][1]["vol"] = 0; return s
def off(a, b): return max((abs(x - y) for x, y in zip(a, b)), default=9) if len(a) == len(b) and a else 9
mid = lambda x, sec=2.0: x[int((sec - 0.2) * SR):int((sec + 0.2) * SR)]

def mixes():
    half = dict(gain=-6.0206)
    a, b, c, d, e, f = bounces("mixes", [(alone(fx("g", "util", **half)), None), (alone(fx("g", "util", omx=100, **half)), None), (alone(fx("g", "util", omx=50, **half)), None),
        (alone(fx("g", "util", omx=0, **half)), None), (alone(None), None), (alone(fx("g", "util", omx=0, og=6.0206, **half)), None)])
    return [(a and a == b, "a Mix of 100 % is the sound without one, bit for bit", len(a)),
            (abs(part(mid(c), 440) - 0.15) < 1e-3, "50 %: half of what comes out, half of what went in", part(mid(c), 440)),
            (off(d, e) < 1e-6, "0 %: what went in", off(d, e)), (abs(part(mid(f), 440) - 0.4) < 2e-3, "the Gain comes after the Mix", part(mid(f), 440))]
def late():
    r = []
    for name, f in {"limiter": dict(t="limit", look=5), "Pro EQ, linear phase": dict(t="eq", lin=True), "de-esser": dict(t="deess", thr=0)}.items():
        f = dict(f); t = f.pop("t")
        a, b, c = bounces("late_" + t, [(alone(fx("x", t, omx=v, **f), noise), None) for v in (0, 50, 100)])
        want = [(x + y) / 2 for x, y in zip(a, c)]
        r.append((a and rms(mid(a)) > 0.05 and off(b, want) < 1e-5 and rms([x - y for x, y in zip(mid(a), mid(c))]) < 0.02 * rms(mid(a)), name + ": the untouched sound is as late as the device, no echo and no comb", [rms(mid(a)), off(b, want), rms([x - y for x, y in zip(mid(a), mid(c))])]))
    return r
def lanes():
    lane = lambda key, m, a, b: [{"n": "a", "k": "fx", "i": 0, "key": key, "pts": [0, a, 0, 8, b, 0], "map": m}]
    x, y, z = bounces("lanes", [(alone(fx("g", "util")), lane("og", [-24, 24], .5, 1)), (alone(fx("g", "util", gain=-24)), lane("omx", [0, 100], 1, 0)), (alone(fx("g", "drive")), lane("og", [-24, 24], .5, .5))])
    step = max((abs(x[i + 1] - x[i]) for i in range(100, len(x) - 100)), default=9)
    return [(x and abs(20 * math.log10(part(mid(x), 440) / 0.2) - 12) < 0.3, "a lane moves the Gain of a device that never had one", part(mid(x), 440)),
            (y and abs(part(mid(y), 440) - 0.2 * (0.5 + 0.5 * 10 ** (-24 / 20))) < 3e-3, "and its Mix", part(mid(y), 440)),
            (step < 0.2 * 16 * 2 * math.pi * 440 / SR * 1.3, "without steps", step), (len(z) > SR, "a device with a Mix of its own takes the Gain too", len(z))]
def levels():
    E = engine("levels")
    s = song([fx("g", "util", gain=-6.0206), fx("h", "util", gain=6.0206, og=6.0206)], [fx("other", "util")], [fx("m", "util", gain=-6.0206)])
    load(E, "levels", s); E.cmd(cmd="source", source="project"); E.cmd(cmd="meters", on=True)
    def take(sec):
        E.lines.clear(); time.sleep(sec); d = {}
        for m in list(E.lines):
            for k, v in m.get("dl", {}).items(): d.setdefault(k, []).append(v)
        return d
    r = []; E.cmd(cmd="play", beat=0); a = E.cmd(cmd="levels", n="a"); time.sleep(1); d = take(1.0); db = lambda v: 10 * math.log10(max(v[-1], 1e-12) / max(v[-2], 1e-12))
    g_, h = d.get("g", [[0] * 4])[-1], d.get("h", [[0] * 4])[-1]
    r.append((a.get("ok") and set(d) == {"g", "h"} and len(d["g"]) > 20, "only the devices of the track in sight, many times a second", {k: len(v) for k, v in d.items()}))
    r.append((abs(db(g_) + 6.02) < 0.1 and abs(db(h) - 12.04) < 0.1, "how much louder each one makes the sound", [db(g_), db(h)]))
    r.append((abs(g_[-3] - 0.1) < 0.005 and abs(h[-3] - 0.4) < 0.02, "the peak of what comes out, its Gain included", [g_[-3], h[-3]]))
    s["nodes"][0]["fx"].insert(0, fx("n", "util", gain=0)); load(E, "levels", s); time.sleep(0.3); d = take(0.5); r.append((set(d) == {"n", "g", "h"}, "after an edit while it plays it goes on, with the new device", sorted(d)))
    E.cmd(cmd="levels", n="@master"); time.sleep(0.2); d = take(0.4); r.append((set(d) == {"m"}, "the Master's devices", sorted(d)))
    E.cmd(cmd="levels", n=""); time.sleep(0.2); d = take(0.4); r.append((not d, "none in sight: nothing is measured", sorted(d)))
    E.cmd(cmd="stop"); E.cmd(cmd="quit"); E.p.wait(10); return r

jobs = [mixes, late, lanes, levels]
with ThreadPoolExecutor(3) as ex:
    for r in ex.map(lambda f: f(), jobs):
        for ok, what, extra in r: check(ok, what, extra)
print("%d of %d checks passed" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
