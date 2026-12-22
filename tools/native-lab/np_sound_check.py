"""Settings > Audio in 421Thalamus (np_sound.h): the test tone, the output's level, the pair of outputs and the measured delay.
Any machine; the engine on its null device, whose input is a cable from its output.

    python3 tools/native-lab/np_sound_check.py build/alengine build/albus [outdir]
"""
import json, math, os, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
base = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
SR, results = 48000, []

def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:300]), flush=True)

def engine(name, **env):
    out = os.path.join(base, name); os.makedirs(out, exist_ok=True)
    for f in os.listdir(out):
        if f.startswith("rec.wav"): os.remove(os.path.join(out, f))
    for k in ("AL_NULL_EXTRA_DELAY", "AL_NULL_OUT_CH"): os.environ.pop(k, None)
    os.environ.update(env); sys.argv = [sys.argv[0], exe, albus, out]
    src = open(os.path.join(HERE, "engine_project_test.py")).read().replace('if "ev" in m: continue', 'if "ev" in m: self.events = getattr(self, "events", []) + [m]; continue')
    g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
    E = g["Engine"](); time.sleep(.2)
    check(E.cmd(cmd="open", rate=SR, buffer=256).get("ok"), name + ": the device opens")
    return E, lambda: g["wav_floats"](os.path.join(out, "rec.wav"))

def bye(E):
    E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(5)

rms = lambda v: math.sqrt(sum(x * x for x in v) / max(1, len(v)))
def power(v, hz):   # Goertzel: the level of one frequency
    a = sum(x * math.cos(2 * math.pi * hz * i / SR) for i, x in enumerate(v)); b = sum(x * math.sin(2 * math.pi * hz * i / SR) for i, x in enumerate(v))
    return 2 * math.hypot(a, b) / len(v)

# ---- the test tone and the output's level
E, rec = engine("tone")
bad = [E.cmd(cmd="tone", on=True, type="square"), E.cmd(cmd="tone", on=True, hz=5), E.cmd(cmd="tone", on=True, db=6), E.cmd(cmd="outlevel", level=2), E.cmd(cmd="outpair", pair=-1)]
check(all(b.get("ok") is False for b in bad), "settings out of range are refused")
marks = {}
def step(name, wait, **m):
    marks[name] = time.time(); E.cmd(**m); time.sleep(wait)
T0 = time.time(); time.sleep(.4)
step("sine", .7, cmd="tone", on=True, type="sine", hz=1000, db=-20)
step("hz", .7, cmd="tone", on=True, type="sine", hz=2000, db=-20)
step("pink", .7, cmd="tone", on=True, type="pink", db=-20)
step("white", .7, cmd="tone", on=True, type="white", db=-20)
step("lr", 1.6, cmd="tone", on=True, type="lr", hz=440, db=-20)
step("off", .5, cmd="tone", on=False)
step("again", .4, cmd="tone", on=True, type="sine", hz=1000, db=-20)
step("quiet", .4, cmd="outlevel", level=.2, sec=0)
step("rise", 1.4, cmd="outlevel", level=1, sec=1)
end = time.time(); bye(E); r = rec(); L, R = r[0::2], r[1::2]
start = len(L) / SR - (end - T0)   # the recording's time of T0, to a few ms
def part(name, a, b, ch=L):
    i = int((marks[name] - T0 + start + a) * SR); return ch[i:i + int((b - a) * SR)]
check(all(math.isfinite(v) for v in r) and max(map(abs, r)) < .5, "no NaN, sane level")
check(rms(L[:int(.2 * SR)]) == 0, "silent before the tone")
check(abs(power(part("sine", .3, .5), 1000) - .1) < .003, "sine 1 kHz at -20 dB")
check(power(part("hz", .4, .6), 2000) > .095, "it moves to 2 kHz")
check(abs(max(abs(b - a) for a, b in zip(part("sine", 0, 1.3), part("sine", 0, 1.3)[1:]))) < .035, "no click at the start or the move")
check(.005 < rms(part("pink", .3, .6)) < .05 and .02 < rms(part("white", .3, .6)) < .04, "pink and white noise", [rms(part("pink", .3, .6)), rms(part("white", .3, .6))])
lr = [rms(part("lr", t, t + .1, L)) > 5 * rms(part("lr", t, t + .1, R)) for t in (.25, .95, 1.4)]
check(len(set(lr)) == 2, "left and right take turns", lr)
check(rms(part("off", .4, .48)) < 1e-6, "off is silent")
check(abs(rms(part("quiet", .2, .35)) - .2 * rms(part("again", .2, .35))) < .002, "the output at 20 %")
check(rms(part("quiet", .2, .35)) < rms(part("rise", .4, .5)) < rms(part("rise", 1.15, 1.3)), "it rises to full")

# ---- the delay, with a part the devices do not report
for extra in (0, 480):
    E, rec = engine("trip%d" % extra, AL_NULL_EXTRA_DELAY=str(extra))
    a = E.cmd(cmd="roundtrip"); b = E.cmd(cmd="roundtrip"); ev, t = {}, time.time()
    while not ev and time.time() - t < 8:
        time.sleep(.05); ev = next((x for x in getattr(E, "events", []) if x.get("ev") == "roundtrip"), {})
    check(a.get("ok") and b.get("ok") is False, "it measures, once at a time", [a, b])
    check(ev.get("ok") and abs(ev["extraMs"] - extra / 48.0) < 1.0, "extra delay of %d ms found" % (extra / 48), ev)
    time.sleep(.2); check(E.cmd(cmd="roundtrip").get("ok"), "it can measure again"); bye(E)   # and quit while it measures
    check(E.p.returncode == 0, "quits while measuring")

# ---- outputs 3 and 4
E, rec = engine("pair", AL_NULL_OUT_CH="4")
E.cmd(cmd="tone", on=True, hz=1000, db=-20); time.sleep(.5); a = E.cmd(cmd="outpair", pair=1); time.sleep(.5); b = E.cmd(cmd="outpair", pair=2); time.sleep(.4)
bye(E); r = rec()[0::2]
check(a.get("there") and a.get("channels") == 4 and b.get("there") is False, "outputs 3 and 4 are there, 5 and 6 are not", [a, b])
q = [rms(r[int(len(r) - t * SR):int(len(r) - (t - .1) * SR)]) for t in (1.2, .7, .25)]
check(q[0] > .05 and q[1] < 1e-6 and q[2] > .05, "1 and 2 are silent while 3 and 4 play; a missing pair plays on 1 and 2", q)

print("%d of %d checks passed" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
