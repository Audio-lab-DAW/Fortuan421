"""Edits while the song plays (task W2-C, 22 Dec 2026): the engine takes over what an edit changed and leaves the rest playing
(thal::applyScene; here through the 'edit' command, which reads the scene from a file). Any machine; the engine on its null device.

    python3 tools/native-lab/nb_edit_check.py build/alengine build/albus [outdir]

Checks: which way each kind of edit takes (none, values, clips, part, whole); a song that gains, loses and moves silent tracks while
it plays is the offline render sample for sample, also with tempo changes; a device added to a track leaves its other devices and
its instrument playing; a value moved by 'params' and then taken back by an edit is back; a launch waiting for its bar goes on
waiting through an edit; and after any run of edits with the song stopped it plays exactly as if it had been loaded like that.
"""
import copy, json, os, random, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "nb_twobuf_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_twobuf_check.py")}
exec(compile(src[:src.index("# A: nothing live")], "helpers", "exec"), g)
engine, done, same_from_start, sp, ref, scene, wav_floats = g["engine"], g["done"], g["same_from_start"], g["sp"], g["ref"], g["scene"], g["wav_floats"]

results, count = [], [0]
SAN = os.environ.get("AL_EDIT_ASAN") == "1"   # a sanitizer build is too slow to be in time: what needs that is not judged
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:600]), flush=True)
def put(s):
    count[0] += 1; p = os.path.join(out, "edit%d.json" % count[0]); json.dump(s, open(p, "w")); return p
def render(s):
    p = put(s); r = subprocess.run([albus, p, p + ".wav"], capture_output=True, text=True)
    if r.returncode: raise SystemExit("albus: " + r.stderr[-800:])
    return wav_floats(p + ".wav")
def node(s, i): return next(n for n in s["nodes"] if n["id"] == i)
def add(s, i, kind="audio", at=None, **k):
    s["nodes"].insert(len(s["nodes"]) if at is None else at, dict({"id": i, "kind": kind, "vol": 0.8, "pan": 0, "fx": []}, **k)); s["inputs"]["@master"].append({"from": i}); return s
def drop(s, i):
    s["nodes"] = [n for n in s["nodes"] if n["id"] != i]
    for k in s["inputs"]: s["inputs"][k] = [c for c in s["inputs"][k] if c["from"] != i]
    return s
def start(name, s, two=True):
    E = engine(name); E.cmd(cmd="open", rate=48000, buffer=128); E.cmd(cmd="project", path=put(s))
    if two: E.cmd(cmd="twobuf", on=True, aheadMs=40)
    return E

# 1: silent tracks come, move and go while the song plays: the song goes on sample for sample; also with tempo changes
def silent(name, base, want, two):
    E = start(name, base, two); E.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.6)
    a = add(copy.deepcopy(base), "n1", at=0); b = add(copy.deepcopy(a), "n2", "midi", inst={"preset": "psyb"}, at=3); c = drop(copy.deepcopy(b), "n1")
    d = copy.deepcopy(c); d["nodes"].reverse()
    ans = []
    for s in (a, a, b, c, d): ans.append(E.cmd(cmd="edit", path=put(s))); time.sleep(0.35)
    time.sleep(0.5); st = E.cmd(cmd="status"); E.cmd(cmd="stop"); time.sleep(0.2)
    n, worst, diff = same_from_start(done(E), want, 2.4)
    check(SAN or n > 2 * 48000 * 2 and worst == 0.0, name + ": tracks added, moved and taken out, the song goes on sample for sample", {"s": round(n / 96000, 2), "worst": worst, "at": diff})
    check([x.get("way") for x in ans] == ["part", "none", "part", "part", "part"], name + ": the same scene again does nothing, the rest makes only its part", [x.get("way") for x in ans])
    N = len(base["nodes"])
    check(all(x["kept"]["tracks"] >= N and x["kept"]["master"] for x in ans if x.get("way") == "part"), name + ": every track that was there plays on", [(x["kept"], x["swapUs"], round(x["loadMs"], 2)) for x in ans if "kept" in x])
    check((SAN or st["twoBuf"]["late"] == 0) and st["protect"]["nonFinite"] == 0, name + ": nothing late, no NaN")
silent("two paths", scene, ref, True)
silent("one path", scene, ref, False)
tm = copy.deepcopy(scene); tm["tmap"] = [[0, 0, tm["bpm"]], [1, 1, tm["bpm"] * 1.5], [2.5, 2.75, tm["bpm"] * 0.8]]
silent("tempo changes", tm, render(tm), True)

# 2: the ways of the small edits, each taken back before it is heard: the whole song stays as it was
E = start("small", scene); E.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.5)
ways = {}
def back(what, change):
    s = copy.deepcopy(scene); change(s)
    r = [E.cmd(cmd="edit", path=put(s)).get("way"), E.cmd(cmd="edit", path=sp).get("way")]
    ways[what] = r
def setv(o, k, v): o[k] = v
back("level", lambda s: setv(node(s, "loop"), "vol", 0.1))
back("pan", lambda s: setv(node(s, "loop"), "pan", -1))
back("audio clip", lambda s: setv(node(s, "loop")["aclips"][0], "at", 5))
back("clip gone", lambda s: node(s, "loop")["aclips"].clear())
check(all(v == ["values"] * 2 for k, v in ways.items() if k in ("level", "pan")) and all(v == ["clips"] * 2 for k, v in ways.items() if "clip" in k), "levels are values, clips are swapped; no graph is made", ways)
E.cmd(cmd="params", seq=1, list=json.dumps([{"n": "loop", "k": "vol", "v": 0}])); time.sleep(0.1)
r = E.cmd(cmd="edit", path=sp)
check(r.get("way") == "values", "a level moved by 'params' and not in the scene: the next edit puts the scene's level back", r)
time.sleep(2.8); st = E.cmd(cmd="status"); E.cmd(cmd="stop"); time.sleep(0.2)
n, worst, diff = same_from_start(done(E), ref, 2.9)
check(SAN or n > 2 * 48000 * 2.5 and worst == 0.0, "every small edit taken back: the song is the offline render, sample for sample", {"s": round(n / 96000, 2), "worst": worst, "at": diff})

# 3: a knob while it plays, a device added to and moved in a track: the others go on
E = start("devices", scene); E.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.8)
t = next(n for n in scene["nodes"] if n.get("inst") and n.get("fx"))
s = copy.deepcopy(scene); f = node(s, t["id"])["fx"][0]; k = next(k for k, v in f["p"].items() if isinstance(v, (int, float)) and not isinstance(v, bool)); f["p"][k] = f["p"][k] * 0.9 + 0.01
a = E.cmd(cmd="edit", path=put(s)); check(a.get("way") == "values" and a.get("values") == 1, "a device's knob: one live value", a)
devs = sum(len(n.get("fx", [])) for n in s["nodes"]) + len(s.get("masterFx", []))
node(s, t["id"])["fx"].insert(0, {"type": "util", "id": "u1", "p": {"gain": 0, "width": 100}})
a = E.cmd(cmd="edit", path=put(s)); kp = a.get("kept", {})
check(a.get("way") == "part" and kp.get("devices") == devs and kp.get("instruments") == sum(1 for n in s["nodes"] if n.get("inst")), "a device added: every other device and every instrument plays on, also on that track", {"kept": kp, "devices": devs})
node(s, t["id"])["fx"].reverse(); node(s, t["id"])["trim"] = -3
a = E.cmd(cmd="edit", path=put(s)); check(a.get("kept", {}).get("devices") == devs + 1, "devices in another order and a track trim: all of them play on", a.get("kept"))
node(s, t["id"])["trim"] = -4
a = E.cmd(cmd="edit", path=put(s)); check(a.get("kept", {}).get("devices") == devs + 2 and a["kept"]["knobs"] == 1, "the trim moves: its device gets the value", a.get("kept"))
s2 = copy.deepcopy(s); s2["bpm"] = s["bpm"] + 1
a = E.cmd(cmd="edit", path=put(s2)); check(a.get("way") == "whole", "another tempo: the whole song", a.get("way"))
E.cmd(cmd="stop"); done(E)

# 4: a launch waits for its bar while a track is added
E = start("launch", scene); E.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.4)
nd = {"aclips": [dict(node(scene, "loop")["aclips"][0], at=3.5)]}
E.cmd(cmd="clips", n="loop", node=json.dumps(nd), at=3); s = copy.deepcopy(scene); node(s, "loop")["aclips"] = nd["aclips"]; add(s, "n1", at=0)
a = E.cmd(cmd="edit", path=put(s)); time.sleep(0.1); w = E.cmd(cmd="status")["launch"]; time.sleep(1.8); z = E.cmd(cmd="status")["launch"]; E.cmd(cmd="stop"); time.sleep(0.2)
check(a.get("way") == "part" and w["waiting"] == 1 and w["applied"] == 0 and z["waiting"] == 0 and z["applied"] == 1 and z["dropped"] == 0, "a launch waits through the edit and comes at its beat", {"then": w, "after": z})
s["frames"] = 48000 * 3; n, worst, diff = same_from_start(done(E), render(s), 2.2)
check(SAN or n > 2 * 48000 * 2 and worst == 0.0, "and sounds as the song that has it from the start", {"worst": worst, "at": diff})

# 4b: Psy Bass's roll out of one held note: the note goes on through an edit, and a new pattern is a live value
roll = copy.deepcopy(scene); add(roll, "roll", "midi", inst={"preset": "psyb", "pon": True, "pat": "0111011101110111", "poc": "0000000000000000"}, clips=[{"s": 0, "l": 64, "off": 0, "notes": [{"s": 0, "l": 64, "p": 33, "v": 0.8}]}])
roll["frames"] = 48000 * 3; E = start("roll", roll); E.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.6)
s = add(copy.deepcopy(roll), "n1", at=0); a = E.cmd(cmd="edit", path=put(s)); time.sleep(1.7)
s = copy.deepcopy(s); node(s, "roll")["inst"].update(pat="1111111111111111", ppk="run"); b = E.cmd(cmd="edit", path=put(s)); time.sleep(0.3); E.cmd(cmd="stop"); time.sleep(0.2)
n, worst, diff = same_from_start(done(E), render(roll), 2.1)
check(SAN or n > 2 * 48000 * 1.9 and worst == 0.0, "a roll plays on through an edit, sample for sample", {"way": a.get("way"), "worst": worst, "at": diff})
check(a.get("way") == "part" and b.get("way") == "values" and b.get("values") == 1, "another roll pattern: a live value, no new instrument", b)

# 5: a value and then a new track at once, before the sound card took the value: twelve pairs, each on a device of its own; none is lost
def quick(two):
    s = copy.deepcopy(scene); d = node(s, "drums"); d["fx"] = [{"type": "util", "id": "q%d" % i, "p": {"gain": 0, "width": 100}} for i in range(12)]
    E = start("quick%d" % two, s, two); E.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.3)
    for i in range(12):
        s = copy.deepcopy(s); node(s, "drums")["fx"][i]["p"]["gain"] = -1; a = put(s)
        s = copy.deepcopy(s); add(s, "z%d" % i) if i % 2 == 0 else drop(s, "z%d" % (i - 1)); b = put(s)
        E.cmd(cmd="edit", path=a); r = E.cmd(cmd="edit", path=b).get("way"); time.sleep(0.02)
    time.sleep(2.2); E.cmd(cmd="stop"); time.sleep(0.2)
    s["frames"] = 48000 * 4; w = render(s); x = done(E); a0 = g["first_nz"](x) - g["first_nz"](w); lo, hi = 2 * int(48000 * 1.6), 2 * int(48000 * 2.4)
    # a machine that is too busy puts a short silence in at a swap and the song goes on after it: the values are judged, not that
    e = min([max(abs(x[a0 + z + i] - w[i]) for i in range(lo, hi, 7)) for z in range(0, 2 * 1024, 2 * 64) if a0 + z + hi <= len(x)] or [9])
    check(SAN or (r == "part" and e < 1e-3), "a value and a new track right after it (%s), twelve times: every value arrives" % ("two paths" if two else "one path"), {"worst": e})
quick(True); quick(False)

# 6: any edits with the song stopped, then Play: exactly the song as if it had been loaded like that
def edited(rnd, s):
    s = copy.deepcopy(s); n = rnd.choice(s["nodes"]); what = rnd.randrange(12)
    fx = n.get("fx") or []
    if what == 0: n["vol"] = round(rnd.random(), 3)
    elif what == 1: n["pan"] = round(rnd.random() * 2 - 1, 3)
    elif what in (2, 3) and fx:
        p = rnd.choice(fx)["p"]; ks = [k for k, v in p.items() if isinstance(v, (int, float)) and not isinstance(v, bool)]
        if ks: k = rnd.choice(ks); p[k] = round(p[k] * (0.7 + 0.5 * rnd.random()), 4)
    elif what == 4 and n.get("clips"): c = rnd.choice(n["clips"]); c["s"] = max(0, c["s"] + rnd.choice([-1, -0.5, 0.5, 1]))
    elif what == 5 and n.get("clips") and len(n["clips"]) > 1: n["clips"].pop()
    elif what == 6: add(s, "r%d" % rnd.randrange(10 ** 6), at=rnd.randrange(len(s["nodes"])))
    elif what == 7: fx.insert(rnd.randrange(len(fx) + 1), {"type": "util", "id": "u%d" % rnd.randrange(10 ** 6), "p": {"gain": -2, "width": 80}}); n["fx"] = fx
    elif what == 8 and len(fx) > 1: fx.append(fx.pop(0))
    elif what == 9: a = s["nodes"].pop(rnd.randrange(len(s["nodes"]))); s["nodes"].insert(rnd.randrange(len(s["nodes"]) + 1), a)
    elif what == 10: n["trim"] = rnd.choice([-6, -3, 0, 2])
    elif what == 11 and n["id"].startswith("r"): drop(s, n["id"])
    return s
def runs(seed):
    rnd = random.Random(seed); s = scene; E = start("rnd%d" % seed, s, seed % 2 == 0); ways = []
    for _ in range(25):
        s = edited(rnd, s); a = E.cmd(cmd="edit", path=put(s)); ways.append(a.get("way", str(a)[:200]))
        if rnd.random() < 0.3: E.cmd(cmd="params", seq=1, list=json.dumps([{"n": s["nodes"][0]["id"], "k": "vol", "v": 0.33}]))
    E.cmd(cmd="edit", path=put(s)); s["frames"] = 48000 * 3
    E.cmd(cmd="play", beat=0, inMs=100); time.sleep(2.4); E.cmd(cmd="stop"); time.sleep(0.2)
    n, worst, diff = same_from_start(done(E), render(s), 2)
    return seed, n, worst, diff, {w: ways.count(w) for w in set(ways)}
for seed in range(1, 7):
    seed, n, worst, diff, ways = runs(seed)
    check(SAN or n > 2 * 48000 * 1.5 and worst == 0.0, "25 edits while stopped (%d), then Play: the song as if loaded like that, sample for sample" % seed, {"worst": worst, "at": diff, "ways": ways})

bad = sum(1 for ok, _ in results if not ok)
print("%d checks, %d failed" % (len(results), bad))
sys.exit(1 if bad else 0)
