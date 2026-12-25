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

def bounces(name, jobs, both=False):
    """jobs: (scene, automation or None); the left channel of each export's 4 s (both: left and right)"""
    E = engine(name); r = []
    for k, (s, auto) in enumerate(jobs):
        load(E, name, s); p = os.path.join(out, "%s%d.wav" % (name, k))
        a = E.cmd(timeout=60, cmd="bounce", out=p, **{"from": 0}, to=8, tail=0, **({"auto": json.dumps(auto)} if auto else {}))
        x = wav_floats(p) if a.get("ok") else []; r.append((x[::2], x[1::2]) if both else x[::2])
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
# 440 Hz on the left, 1 kHz on the right, 60 Hz on both: a sound with a middle, sides and a bass
wide = os.path.join(out, "wide.wav")
def wide_wav():
    import struct
    S = lambda hz, a, i: a * math.sin(2 * math.pi * hz * i / SR); n = 5 * SR
    d = b"".join(struct.pack("<ff", S(60, .2, i) + S(440, .2, i), S(60, .2, i) + S(1000, .1, i)) for i in range(n))
    open(wide, "wb").write(b"RIFF" + struct.pack("<I", 36 + len(d)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 3, 2, SR, SR * 8, 8, 32) + b"data" + struct.pack("<I", len(d)) + d)
wide_wav()
def cuts():
    J = [None, fx("g", "drive", drive=60), fx("g", "drive", drive=60, olc=600), fx("g", "util", gain=-24, olc=300), fx("g", "util", gain=-24, ohc=200), fx("g", "util", olc=300, ohc=3000), fx("g", "limit", olc=300, look=5), fx("g", "limit", olc=300, look=5, omx=50),
         fx("g", "reverb", mix=100), fx("g", "reverb", mix=100, olc=600), fx("g", "reverb", mix=30, olc=600)]
    dry, dirt, clean, low_, high, idle, lim, halfway, wet, wetcut, some = [mid(x) for x in bounces("cuts", [(alone(f, wide), None) for f in J])]
    p = lambda x, hz: part(x, hz)
    return [(p(dirt, 60) > 0.24 and abs(p(clean, 60) - 0.2) < 0.03, "Low cut on a distortion: the bass stays as it was", [p(dirt, 60), p(clean, 60)]),
            (abs(p(low_, 60) - .2) < 0.005 and p(low_, 440) < 0.08, "Low cut: below it the untouched sound, above it the device's", [p(low_, 60), p(low_, 440)]),
            (p(high, 60) < 0.02 and abs(p(high, 440) - .2) < 0.02, "High cut: the other way round", [p(high, 60), p(high, 440)]),
            (max(abs(p(idle, h) - .2) for h in (60, 440)) < 1e-3, "a device that changes nothing: every tone as loud as it was", [p(idle, 60), p(idle, 440)]),
            (max(abs(p(lim, h) - .2) for h in (60, 440)) < 1e-3 and max(abs(p(halfway, h) - .2) for h in (60, 440)) < 1e-3, "the same with a limiter that waits 5 ms, also at a Mix of 50 %", [p(lim, 440), p(halfway, 440)]),
            (p(wetcut, 60) < 0.1 * p(wet, 60), "a reverb that is all wet: its bass is cut and the untouched one does not come back", [p(wet, 60), p(wetcut, 60)]),
            (p(some, 60) > 0.17, "a reverb at 30 %: the bass of the untouched sound stays", p(some, 60))]
def works_on():
    G = dict(gain=-24)
    J = [(alone(None, wide), None)] + [(alone(fx("g", "util", oms=k, **G), wide), None) for k in range(5)] + [(alone(fx("g", "limit", oms=2, look=5), wide), None), (alone(fx("g", "util", oms=2, olc=300, **G), wide), None),
         (alone(fx("g", "util", **G), wide), [{"n": "a", "k": "fx", "i": 0, "key": "oms", "pts": [0, 0, 0, 3.9, 0, 0, 3.9, 1, 0, 8, 1, 0], "map": [0, 3]}])]
    R = bounces("workson", J, both=True); q = 10 ** (-24 / 20)
    M = lambda r: [(x + y) / 2 for x, y in zip(mid(r[0]), mid(r[1]))]
    S = lambda r: [(x - y) / 2 for x, y in zip(mid(r[0]), mid(r[1]))]
    dry = R[0]; far = lambda a, b, k=1: max((abs(x - k * y) for x, y in zip(a, b)), default=9)
    big = lambda x, a, b: max((abs(x[i + 1] - x[i]) for i in range(int(a * SR), int(b * SR))), default=9)
    e = [[far(M(R[2]), M(dry), q), far(S(R[2]), S(dry))], [far(M(R[3]), M(dry)), far(S(R[3]), S(dry), q)], [far(mid(R[4][0]), mid(dry[0]), q), far(mid(R[4][1]), mid(dry[1]))], [far(mid(R[5][0]), mid(dry[0])), far(mid(R[5][1]), mid(dry[1]), q)]]
    r = [(max(e[k]) < 2e-4, "Works on: " + w, e[k]) for k, w in enumerate(("the middle alone", "the sides alone", "the left alone", "the right alone"))]
    r.append((far(mid(R[1][0]), mid(dry[0]), q) < 2e-4, "all of it, as without", far(mid(R[1][0]), mid(dry[0]), q)))
    r.append((max(far(mid(R[6][0]), mid(dry[0])), far(mid(R[6][1]), mid(dry[1]))) < 2e-3, "a limiter on the sides: the middle waits for it, nothing smears", far(mid(R[6][0]), mid(dry[0]))))
    c = R[7]; r.append((abs(part(M(c), 60) - .2) < 1e-3 and abs(part(S(c), 440) - .1) > .06 and abs(part(M(c), 440) - .1) < 1e-3, "with a Low cut as well: the middle keeps its sound", [part(M(c), 60), part(S(c), 440), part(M(c), 440)]))
    x = R[8][1]; r.append((x and rms(x[int(3 * SR):int(3.5 * SR)]) > 5 * rms(x[int(1 * SR):int(1.5 * SR)]) and big(x, 1.8, 2.2) < 2 * big(dry[1], 1.8, 2.2), "changed while it plays, without a click", [big(x, 1.8, 2.2), big(dry[1], 1.8, 2.2)]))
    return r
def levels():
    E = engine("levels")
    s = song([fx("g", "util", gain=-6.0206), fx("h", "util", gain=6.0206, og=6.0206)], [fx("other", "util")], [fx("m", "util", gain=-6.0206)])
    s["nodes"].append(dict(s["nodes"][0], id="c", fx=[])); s["inputs"]["@master"].append({"from": "c"})
    load(E, "levels", s); E.cmd(cmd="source", source="project"); E.cmd(cmd="meters", on=True)
    def take(sec):
        E.lines.clear(); time.sleep(sec); d = {}
        for m in list(E.lines):
            for k, v in m.get("dl", {}).items(): d.setdefault(k, []).append(v)
        return d
    r = []; E.cmd(cmd="play", beat=0); a = E.cmd(cmd="levels", n="a"); time.sleep(1); d = take(1.0); db = lambda v: 10 * math.log10(max(v[-1], 1e-12) / max(v[-2], 1e-12))
    g_, h = d.get("g", [[0] * 4])[-1], d.get("h", [[0] * 4])[-1]
    r.append((a.get("ok") and set(d) == {"inst", "g", "h"} and abs(d["inst"][-1][-3] - 0.2) < 0.01 and len(d["g"]) > 20, "only the devices of the track in sight, many times a second", {k: len(v) for k, v in d.items()}))
    r.append((abs(db(g_) + 6.02) < 0.1 and abs(db(h) - 12.04) < 0.1, "how much louder each one makes the sound", [db(g_), db(h)]))
    r.append((abs(g_[-3] - 0.1) < 0.005 and abs(h[-3] - 0.4) < 0.02, "the peak of what comes out, its Gain included", [g_[-3], h[-3]]))
    s["nodes"][0]["fx"].insert(0, fx("n", "util", gain=0)); load(E, "levels", s); time.sleep(0.3); d = take(0.5); r.append((set(d) == {"inst", "n", "g", "h"}, "after an edit while it plays it goes on, with the new device", sorted(d)))
    E.cmd(cmd="levels", n="@master"); time.sleep(0.2); d = take(0.4); r.append((set(d) == {"m"}, "the Master's devices", sorted(d)))
    E.cmd(cmd="levels", n="c"); time.sleep(0.2); d = take(0.4); r.append((set(d) == {"inst"} and d["inst"][-1][-3] > 0.1, "a track without effects: what plays on it", sorted(d)))
    E.cmd(cmd="levels", n=""); time.sleep(0.2); d = take(0.4); r.append((not d, "none in sight: nothing is measured", sorted(d)))
    E.cmd(cmd="stop"); E.cmd(cmd="quit"); E.p.wait(10); return r

jobs = [mixes, late, lanes, cuts, works_on, levels]
with ThreadPoolExecutor(3) as ex:
    for r in ex.map(lambda f: f(), jobs):
        for ok, what, extra in r: check(ok, what, extra)
print("%d of %d checks passed" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
