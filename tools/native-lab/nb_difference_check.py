"""Hear only what an effect changes (alengine 1.77, thalamus/parts/difference.inc). Any machine; null device, about 40 s.

    python3 tools/native-lab/nb_difference_check.py build/alengine build/albus [outdir]

{"cmd":"difference"} plays an effect's sound minus what went into it, in place of the song: what a turned-down gain takes away, what
a reverb adds; the sound that went in waits for a device that looks ahead. It works on a track that is rendered ahead, on one that is
played live and on the Master, one at a time, goes on after an edit of the song while it plays, and an export never has it.
"""
import json, math, os, random, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, "nb_played_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_played_check.py"), "__name__": "x"}
exec(compile(src[:src.index("\ndef off(")], "helpers", "exec"), g)
engine, load, wav, check, results, wav_floats, SR, out = (g[k] for k in ("engine", "load", "wav", "check", "results", "wav_floats", "SR", "out"))
from concurrent.futures import ThreadPoolExecutor

random.seed(4); SECS = 12
tone = os.path.join(out, "tone.wav"); wav(tone, [0.2 * math.sin(2 * math.pi * 440 * i / SR) for i in range(SECS * SR)])
low = os.path.join(out, "low.wav"); wav(low, [0.2 * math.sin(2 * math.pi * 110 * i / SR) for i in range(SECS * SR)])
noise = os.path.join(out, "noise.wav"); wav(noise, [random.uniform(-0.2, 0.2) for i in range(SECS * SR)])

def fx(i, t, on=True, **p): return {"id": i, "type": t, "on": on, "p": p}
def song(a=(), b=(), m=(), file=tone, vol=1):
    clip = lambda f: [{"file": f, "at": 0, "off": 0, "dur": SECS, "gain": 1}]
    return {"sr": SR, "quantum": 128, "bpm": 120, "frames": SECS * SR, "master": 1, "masterFx": list(m),
            "nodes": [{"id": "a", "kind": "audio", "vol": vol, "pan": 0, "fx": list(a), "aclips": clip(file)}, {"id": "b", "kind": "audio", "vol": 1, "pan": 0, "fx": list(b), "aclips": clip(low)}],
            "inputs": {"@master": [{"from": "a"}, {"from": "b"}]}}
def part(x, hz):   # how loud a tone is in x (its amplitude)
    s = sum(v * math.sin(2 * math.pi * hz * i / SR) for i, v in enumerate(x)); c = sum(v * math.cos(2 * math.pi * hz * i / SR) for i, v in enumerate(x))
    return 2 * math.hypot(s, c) / max(1, len(x))
def rms(x): return math.sqrt(sum(v * v for v in x) / max(1, len(x)))

def run(name, s, steps, live=False):
    """plays s; steps: (seconds before, command or None); gives the left channel of the half second before each step's end"""
    E = engine(name); load(E, name, s); E.cmd(cmd="source", source="project")
    if live: E.cmd(cmd="played", ids='["a"]', now='["a"]', on=True); E.cmd(cmd="monitor", tracks='[{"id":"a","ch":[0,1],"mode":"auto","armed":true}]')
    ans = []; marks = []; E.cmd(cmd="play", beat=0); time.sleep(0.6)
    for c in steps:
        if c: ans.append(load(E, name + "2", c["scene"]) if "scene" in c else E.cmd(**c))
        time.sleep(0.9); marks.append(E.cmd(cmd="status"))
    E.cmd(cmd="stop"); time.sleep(0.1); E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(10)
    x = wav_floats(E.rec)[::2]
    return x, ans, marks
def starts(x):   # the frame the song begins at in the record
    return next((i for i, v in enumerate(x) if abs(v) > 1e-3), 0)
def at(x, k):    # the last half second of step k (0 = before any): each step takes about 0.9 s and the commands' own time
    a = starts(x) + int((0.6 + 0.9 * k - 0.45) * SR); return x[a:a + int(0.4 * SR)]
D = lambda n, i, f, on=True: dict(cmd="difference", n=n, i=i, fx=f, on=on)

def takes_away(live):
    n = "live" if live else "ahead"
    x, ans, st = run("gain_" + n, song([fx("g", "util", gain=-6.0206)], vol=0.5), [D("a", 0, "g"), D("a", 0, "g", False)], live)
    o, d, z = at(x, 0), at(x, 1), at(x, 2)
    return [(ans[0]["ok"] and st[0].get("difference") == {"n": "a", "fx": "g"} and st[1].get("difference") is None, n + ": the status names the effect, and nothing afterwards", [st[0].get("difference"), st[1].get("difference")]),
            (abs(part(d, 440) - 0.05) < 0.003 and part(d, 110) < 1e-3, n + ": half taken away is heard, through the track's fader, and nothing of the other track", [part(d, 440), part(d, 110)]),
            (abs(part(z, 440) - part(o, 440)) < 0.003 and part(z, 110) > 0.15, n + ": off: the song again", [part(o, 440), part(z, 440), part(z, 110)])]
def nothing():
    o = []
    for name, f in {"rev": fx("r", "reverb", mix=0), "look": fx("c", "comp", look=6, threshold=0, ratio=1, makeup=0), "limit": fx("l", "limit", look=5)}.items():
        x, ans, st = run("none_" + name, song([f], file=noise), [D("a", 0, f["id"])])
        d = at(x, 1); o.append((ans[0]["ok"] and rms(d) < 2e-3, name + ": a device that changes nothing (and may be late) gives silence", [rms(at(x, 0)), rms(d)]))
    return o
def adds():
    x, ans, st = run("adds", song([fx("r", "reverb", mix=40)]), [D("a", 0, "r")]); d = at(x, 1)
    return [(ans[0]["ok"] and part(d, 440) + rms(d) > 0.01 and part(d, 110) < 2e-3, "a reverb: what it adds", [rms(d), part(d, 110)])]
def master_and_one():
    x, ans, st = run("master", song([fx("g", "util", gain=-6.0206)], [], [fx("m", "util", gain=6.0206)]), [D("@master", 0, "m"), D("a", 0, "g"), D("a", 0, "zz")])
    m, a = at(x, 1), at(x, 2)
    return [(abs(part(m, 110) - 0.2) < 0.01 and abs(part(m, 440) - 0.1) < 0.01, "the Master's effect: what it adds to the whole song", [part(m, 110), part(m, 440)]),
            (abs(part(a, 440) - 0.1) < 0.01 and part(a, 110) < 1e-3, "another effect takes its place", [part(a, 440), part(a, 110)]),
            (not ans[2]["ok"] and abs(part(at(x, 3), 440) - 0.1) < 0.01, "one that is not there is refused, the one before goes on", ans[2])]
def edits():
    g1 = fx("g", "util", gain=-6.0206)
    x, ans, st = run("edits", song([g1]), [D("a", 0, "g"), {"scene": song([fx("n", "util", gain=0), g1])}, {"scene": song([fx("n", "util", gain=0), dict(g1, on=False)])}, D("a", 0, "g", False)])
    return [(abs(part(at(x, 2), 440) - 0.1) < 0.005 and part(at(x, 2), 110) < 1e-3, "an effect is put in front of it while it plays: it goes on", [part(at(x, 1), 440), part(at(x, 2), 440)]),
            (rms(at(x, 3)) < 1e-3, "it is switched off: silence, not the song", rms(at(x, 3))), (part(at(x, 4), 110) > 0.15, "then off: the song", part(at(x, 4), 110)),
            (max(abs(x[i + 1] - x[i]) for i in range(starts(x) + 10, len(x) - SR // 8)) < 0.05, "no click anywhere", max(abs(x[i + 1] - x[i]) for i in range(starts(x) + 10, len(x) - SR // 8)))]
def export():
    E = engine("export"); load(E, "export", song([fx("g", "util", gain=-6.0206)])); E.cmd(cmd="source", source="project"); w = []
    for k in range(2):
        p = os.path.join(out, "ex%d.wav" % k); r = E.cmd(timeout=60, cmd="bounce", out=p, **{"from": 0}, to=4, tail=0); w.append(wav_floats(p)); E.cmd(**D("a", 0, "g"))
    E.cmd(cmd="quit"); E.p.wait(10)
    return [(len(w[0]) > SR and w[0] == w[1], "an export is the same bit for bit while it is heard", len(w[0]))]

jobs = [lambda: takes_away(False), lambda: takes_away(True), nothing, adds, master_and_one, edits, export]
with ThreadPoolExecutor(2) as ex:
    for r in ex.map(lambda f: f(), jobs):
        for ok, what, extra in r: check(ok, what, extra)
print("%d of %d checks passed" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
