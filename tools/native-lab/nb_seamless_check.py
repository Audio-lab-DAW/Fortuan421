"""Seamless reload (task SM, the user 8 Dec 2026: "the audio skips when you add a return track or an instrument track or an
audio track ... all of this needs to be seamless"). A changed structure loads the whole project again in the engine; the
playing tracks must go on as if nothing happened. Any machine; the engine on its null device, its output recorded.

    python3 tools/native-lab/nb_seamless_check.py build/alengine build/albus [outdir]

Task HVO (14 Dec 2026): with Dual buffer on, the playback path must run ahead again after each reload.

Checks: while the song of engine_project_test plays, the project is sent again with an empty audio track, a return (fed
by a send of 0) and an instrument track without clips added (three reloads, as the page sends them): what the device
played is the offline render of the song sample for sample (nothing cut, no gap, no skip), with the paths off and on
(Dual buffer); the answer says every old track was handed over. A knob changed in the same reload still reaches its device.
"""
import json, os, subprocess, sys, tempfile, time, copy

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "nb_twobuf_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_twobuf_check.py")}
exec(compile(src[:src.index("# A: nothing live")], "helpers", "exec"), g)
engine, done, same_from_start, first_nz, sp, ref, scene = g["engine"], g["done"], g["same_from_start"], g["first_nz"], g["sp"], g["ref"], g["scene"]

results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:500]), flush=True)

def variant(k):
    s = copy.deepcopy(scene)
    if k >= 1:
        s["nodes"].append({"id": "newaudio", "kind": "audio", "vol": 0.8, "pan": 0, "fx": []}); s["inputs"]["@master"].append({"from": "newaudio"})
    if k >= 2:
        s["nodes"].append({"id": "newret", "kind": "return", "vol": 0.8, "pan": 0, "fx": [{"type": "delay", "id": "rd", "p": {}}]})
        s["inputs"]["@master"].append({"from": "newret"}); s["inputs"]["newret"] = [{"from": s["nodes"][0]["id"], "send": 0}]
    if k >= 3:
        s["nodes"].append({"id": "newinst", "kind": "midi", "vol": 0.8, "pan": 0, "fx": [], "inst": {"preset": "psyb"}}); s["inputs"]["@master"].append({"from": "newinst"})
    p = os.path.join(out, "scene%d.json" % k); json.dump(s, open(p, "w")); return p

paths = [sp] + [variant(k) for k in (1, 2, 3)]

def run(name, two):
    E = engine(name); E.cmd(cmd="open", rate=48000, buffer=128); E.cmd(cmd="project", path=sp)
    if two: E.cmd(cmd="twobuf", on=True, aheadMs=40)
    E.cmd(cmd="play", beat=0, inMs=100); time.sleep(1.0)
    ans = []
    for p in paths[1:]:
        ans.append(E.cmd(cmd="project", path=p)); time.sleep(0.7)
    time.sleep(1.5); st = E.cmd(cmd="status"); E.cmd(cmd="stop"); time.sleep(0.2)
    return done(E), ans, st

for two in (False, True):
    rec, ans, st = run("st%d" % two, two)
    tag = "Dual buffer " + ("on" if two else "off")
    n, worst, diff = same_from_start(rec, ref, 3.9)   # the reloads at about 0.9, 1.6 and 2.3 s; the stop after 4.4 s
    fs = first_nz(ref)
    check(n > 2 * 48000 * 3.8 and worst == 0.0, tag + ": three tracks added while playing, the device played the untouched song sample for sample",
          {"compared_s": round(n / 96000, 2), "worst": worst, "firstDiffS": None if diff is None else round((diff - fs) / 2 / 48000, 4)})
    kept = [a.get("kept", {}) for a in ans]
    check(all(a.get("ok") for a in ans) and all(k.get("tracks", 0) >= len(scene["nodes"]) - 1 for k in kept),
          tag + ": every playing track was handed over at each reload", {"kept": kept, "swapUs": [a.get("swapUs") for a in ans], "drains": [a.get("drains") for a in ans]})
    check(st.get("protect", {}).get("nonFinite", 1) == 0 and (not two or st.get("twoBuf", {}).get("late", 1) == 0), tag + ": no NaN, nothing late", {"tb": st.get("twoBuf", {}).get("late")})
    if two:   # task HVO (14 Dec 2026): after each reload the playback path renders ahead again (before, the device's thread rendered every track alone until the next Play: overloads on big songs)
        tb = st.get("twoBuf", {})
        check(tb.get("state") == "run" and tb.get("rearms", 0) >= 3 and tb.get("rearmGaps", 1) == 0, tag + ": the playback path runs ahead again after every reload, no gap",
              {"state": tb.get("state"), "rearms": tb.get("rearms"), "rearmGaps": tb.get("rearmGaps"), "primeMs": tb.get("primeMs")})

# a knob changed together with the structure still reaches the kept device (the master volume of a track's device: the
# first track's first device, its first number knob, moved)
s = json.load(open(paths[1]))
moved = None
for nd in s["nodes"]:
    for f in nd.get("fx", []):
        for k, v in (f.get("p") or {}).items():
            if isinstance(v, (int, float)) and not isinstance(v, bool) and moved is None: f["p"][k] = v * 0.5 + 0.01; moved = (nd["id"], f["type"], k)
pk = os.path.join(out, "knob.json"); json.dump(s, open(pk, "w"))
E = engine("knob"); E.cmd(cmd="open", rate=48000, buffer=128); E.cmd(cmd="project", path=sp)
E.cmd(cmd="play", beat=0, inMs=100); time.sleep(0.8)
a = E.cmd(cmd="project", path=pk); time.sleep(0.3); E.cmd(cmd="stop"); time.sleep(0.2); done(E)
check(moved is None or a.get("kept", {}).get("knobs", 0) >= 1, "a knob moved in the same reload goes to the kept device as a live value", {"moved": moved, "kept": a.get("kept")})

bad = sum(1 for ok, _ in results if not ok)
print("%d checks, %d failed" % (len(results), bad))
sys.exit(1 if bad else 0)
