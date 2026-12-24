"""The Stage's test sound in 421Thalamus (mix/sp_test.h; docs/stage-space.md, "Test sounds"): the command "roomtest",
what the device then plays (near, far, going round, off), and the engine quitting while it sounds.
Any machine; the engine on its null device, which records what it plays.

    python3 tools/native-lab/stage_test_sound_check.py build/alengine build/albus [outdir]

AL_TEST_SLOW above 1 (builds with sanitizers, which do not keep time): the checks that measure a moment in the recording
are left out; the answers, a clean recording and a clean end stay.
"""
import json, math, os, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
base = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
SR, results = 48000, []
SLOW = float(os.environ.get("AL_TEST_SLOW", "1")) > 1

def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:300]), flush=True)

def engine(name):
    out = os.path.join(base, name); os.makedirs(out, exist_ok=True)
    for f in os.listdir(out):
        if f.startswith("rec.wav"): os.remove(os.path.join(out, f))
    sys.argv = [sys.argv[0], exe, albus, out]
    src = open(os.path.join(HERE, "engine_project_test.py")).read()
    g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
    E = g["Engine"](); time.sleep(.2)
    return E, lambda: g["wav_floats"](os.path.join(out, "rec.wav"))

rms = lambda v: math.sqrt(sum(x * x for x in v) / max(1, len(v)))
power = lambda v: sum(x * x for x in v)

E, rec = engine("roomtest")
none = E.cmd(cmd="roomtest", on=True, sound="clap")
check(none.get("ok") is False and "output" in none.get("error", ""), "before an output is open it says so", none)
check(E.cmd(cmd="open", rate=SR, buffer=256).get("ok"), "the device opens")
bad = [E.cmd(cmd="roomtest", on=True, sound="song"), E.cmd(cmd="roomtest", on=True, room="cave"), E.cmd(cmd="roomtest", on=True, wall="paper"),
       E.cmd(cmd="roomtest", on=True, x=100), E.cmd(cmd="roomtest", on=True, y="far"), E.cmd(cmd="roomtest", on=True, db=20),
       E.cmd(cmd="roomtest", on=True, out="ears"), E.cmd(cmd="roomtest", on=True, tail=10), E.cmd(cmd="roomtest", on=True, sound=6)]
check(all(b.get("ok") is False and b.get("error") for b in bad), "sounds, rooms, walls and numbers it does not know are refused", [b.get("error") for b in bad])
p0 = E.cmd(cmd="roomtest", peek=True)
check(p0.get("ok") and p0.get("live") is False and p0.get("starts") == 0, "nothing sounds after a refused line", p0)

marks, T0 = {}, time.time(); time.sleep(.4)
def step(name, wait, **m):
    marks[name] = time.time(); a = E.cmd(cmd="roomtest", **m); time.sleep(wait); return a
# the burst of noise (0.4 s of it every 2 s): one burst from 1 m, the next from 11 m
a1 = step("near", 2.0, on=True, sound="noise", room="hall", wall="wood", x=0, y=1, z=0, db=-6)
a2 = step("far", 2.0, on=True, sound="noise", room="hall", wall="wood", x=0, y=11, z=0, db=-6)
check(a1.get("ok") and a1.get("starts") == 1 and a1.get("sound") == "noise" and a2.get("ok") and a2.get("starts") == 1, "it starts, and a move does not start it again", [a1, a2])
# the keys go round the listener, one turn in 2 s, beginning at the right
a3 = step("round", 0, on=True, sound=3, room="studio", wall="curtains", x=3, y=0, z=0, round=True, turn=2, db=-6)
where = []
for i in range(8):
    time.sleep(.25); where.append(E.cmd(cmd="roomtest", peek=True))
check(a3.get("ok") and a3.get("starts") == 2 and a3.get("sound") == "keys", "another sound, by its number, starts at its beginning", a3)
xs = [w.get("x", 0) for w in where]; rs = [math.hypot(w.get("x", 0), w.get("y", 0)) for w in where]
check(all(w.get("live") for w in where) and min(xs) < -1 and max(xs) > 1 and all(abs(r - 3) < .2 for r in rs), "going round: it says where it is, on its circle, at both sides", xs)
a4 = step("phones", .6, on=True, sound=3, room="booth", wall="wood", x=1, y=1, z=0, out="headphones")
check(a4.get("ok") and a4.get("starts") == 2, "another room and headphones while it plays: it plays on", a4)
a5 = step("off", 2.5, on=False)
p1 = E.cmd(cmd="roomtest", peek=True)
check(a5.get("ok") and a5.get("on") is False and (SLOW or p1.get("live") is False), "off: once the room has rung out nothing is live", p1)
end = time.time(); E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(10)
check(E.p.returncode == 0, "the engine ends cleanly", E.p.returncode)
r = rec(); L, R = r[0::2], r[1::2]
check(all(math.isfinite(v) for v in r) and .02 < max(map(abs, r)) < .9, "what it played: no NaN, heard, under full scale", max(map(abs, r)))
if not SLOW:
    start = len(L) / SR - (end - T0)   # the recording's time of T0, to a few ms
    def part(name, a, b, ch=L):
        i = int((marks[name] - T0 + start + a) * SR); return ch[i:i + int((b - a) * SR)]
    check(rms(L[:int(.2 * SR)]) == 0, "silent before it is asked")
    burst, ring = (.1, .44), (.8, 1.8)   # the burst is 0.05 to 0.45 s of each loop; from 0.8 s on only the room is left
    near = 10 * math.log10(power(part("near", *ring)) / power(part("near", *burst)))
    far = 10 * math.log10(power(part("near", 2 + ring[0], 2 + ring[1])) / power(part("near", 2 + burst[0], 2 + burst[1])))
    check(rms(part("near", *burst)) > .02, "the burst is heard at once", rms(part("near", *burst)))
    check(far > near + 6, "from 11 m the room's ring is a larger share than from 1 m (6 dB or more)", [near, far])
    side = [10 * math.log10((power(part("round", t, t + .2, L)) + 1e-12) / (power(part("round", t, t + .2, R)) + 1e-12)) for t in (.15, .4, .65, .9, 1.15, 1.4, 1.65)]
    check(min(side) < -4 and max(side) > 4, "going round: now the left speaker is louder, now the right", side)
    check(rms(part("off", .3, .5)) < .002 and max(map(abs, part("off", 2.0, 2.4))) == 0, "off: the sound fades, the room rings out, then exact silence", rms(part("off", .3, .5)))

# the output is closed and opened again at another sample rate; the engine ends while the test sound plays
E, rec = engine("rates")
E.cmd(cmd="open", rate=44100, buffer=128)
a = E.cmd(cmd="roomtest", on=True, sound="beat", room="church", wall="concrete", x=-4, y=6, z=1, round=True, turn=-3); time.sleep(.6)
pa = E.cmd(cmd="roomtest", peek=True)
E.cmd(cmd="close")
b = E.cmd(cmd="roomtest", on=True, sound="beat")
check(a.get("ok") and pa.get("live") and b.get("ok") is False, "it plays at 44.1 kHz; with the output closed it is refused", [a, pa, b])
E.cmd(cmd="open", rate=96000, buffer=512); time.sleep(.4)
pb = E.cmd(cmd="roomtest", peek=True)
c = E.cmd(cmd="roomtest", on=True, sound="click", room="hall", x=2, y=5); time.sleep(.6)
pc = E.cmd(cmd="roomtest", peek=True)
check(pb.get("on") is False and c.get("ok") and pc.get("live") and abs(pc.get("x", 0) - 2) < .1, "the output opened again at 96 kHz: it has stopped, and plays when asked again", [pb, c, pc])
E.cmd(cmd="quit"); E.p.wait(10)
check(E.p.returncode == 0, "the engine ends cleanly while the test sound plays", E.p.returncode)

print("%d of %d checks passed" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
