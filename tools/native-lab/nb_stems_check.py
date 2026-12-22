"""Stems: several files of one export rendered side by side ("bounce" with "more"), and tracks nobody hears left out.

    python3 tools/native-lab/nb_stems_check.py build/alengine build/albus [outdir]

A song of 20 tracks (sidechains, a return). For 8 of its tracks a stem: the scene with every other track at volume 0. The files
made together equal the offline render of each scene, sample for sample, and take less time than one after the other; a
cancelled export leaves no file; a file that cannot be written says which one.
"""
import copy, json, os, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
SLOW = float(os.environ.get("AL_TEST_SLOW", "1"))
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
wav_floats = g["wav_floats"]; g["REC"] = os.path.join(out, "device.wav")
results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what)); print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
base = json.load(open(os.path.join(out, "song", "song.json"))); ids = {n["id"] for n in base["nodes"]}
def ren(v, k):
    if isinstance(v, dict): return {(a + "_" + str(k) if a in ids else a): (ren(b, k) if a not in ("kind", "type", "inst") else b) for a, b in v.items()}
    if isinstance(v, list): return [ren(x, k) for x in v]
    return v + "_" + str(k) if isinstance(v, str) and v in ids else v
song = copy.deepcopy(base); song["nodes"] = []; song["inputs"] = {"@master": []}
for k in range(4):
    song["nodes"] += [ren(n, k) for n in base["nodes"]]
    for to, fr in base["inputs"].items(): song["inputs"].setdefault(to if to == "@master" else to + "_" + str(k), []).extend(ren(fr, k))
bpm = song.get("bpm", 120); BEATS = 16; song["frames"] = int(48000 * 60 / bpm * BEATS)
def stem(keep):
    s = copy.deepcopy(song)
    for n in s["nodes"]:
        if n["id"] != keep: n["vol"] = 0
    p = os.path.join(out, "stem-%s.json" % keep); json.dump(s, open(p, "w")); return p
names = [n["id"] for n in song["nodes"]][:8]
scenes = {n: stem(n) for n in names}; ref = {}
for n in names:
    subprocess.run([albus, scenes[n], os.path.join(out, "ref-%s.wav" % n)], check=True, capture_output=True); ref[n] = wav_floats(os.path.join(out, "ref-%s.wav" % n))
wav = lambda n: os.path.join(out, "stem-%s.wav" % n)
E = g["Engine"](); E.cmd(cmd="open", rate=48000, buffer=128)
def bounce(list_, **o):
    more = [{"scene": scenes[n], "out": wav(n), "auto": "[]"} for n in list_[1:]]
    return E.cmd(timeout=120 * SLOW, cmd="bounce", scene=scenes[list_[0]], out=wav(list_[0]), auto="[]", rate=48000, **dict({"to": BEATS, "from": 0}, **o), **({"more": json.dumps(more)} if more else {}))
def same(late):   # the export leaves out the frames the delay compensation adds in front
    bad = []
    for n in names:
        a = wav_floats(wav(n)); b = ref[n][2 * late:]; m = min(len(a), len(b)); w = max(abs(x - y) for x, y in zip(a[:m], b[:m]))
        if m < 48000 or w != 0: bad.append((n, m, w))
    return bad
t = time.time(); ans = [bounce([n]) for n in names]; ok = all(a.get("ok") for a in ans); one = time.time() - t
bad = same(ans[0].get("latencyFrames", 0)); check(ok and not bad, "8 stems one after the other: the offline render of each", bad)
for n in names: os.remove(wav(n))
t = time.time(); a = bounce(names); side = time.time() - t
bad = same(a["latencyFrames"]) if a.get("ok") else [a]; check(a.get("ok") and len(a.get("files", [])) == 8 and not bad, "8 stems side by side: the same files", bad)
print("note 8 stems of %d tracks: %.2f s one after the other, %.2f s side by side" % (len(song["nodes"]), one, side))
if (os.cpu_count() or 1) >= 4 and SLOW == 1: check(side < one * 0.9, "side by side is quicker", {"one after the other": round(one, 2), "side by side": round(side, 2)})
got = {}
th = threading.Thread(target=lambda: got.update(bounce(names, tail=60))); th.start(); time.sleep(0.4); E.cmd(cmd="bouncecancel"); th.join()
check(got.get("cancelled") and not any(os.path.exists(wav(n)) for n in names), "cancelled: no file is left", got)
more = [{"scene": scenes[names[1]], "out": os.path.join(out, "no", "such", "x.wav"), "auto": "[]"}]
a = E.cmd(cmd="bounce", scene=scenes[names[0]], out=wav(names[0]), auto="[]", rate=48000, to=4, more=json.dumps(more))
check(not a.get("ok") and "x.wav" in a.get("error", "") and not os.path.exists(wav(names[0])), "a file that cannot be written: said, and no other file is left", a)
E.cmd(cmd="close"); E.cmd(cmd="quit")
bad = [w for ok, w in results if not ok]; print("PASS" if not bad else "FAIL: " + "; ".join(bad)); sys.exit(1 if bad else 0)
