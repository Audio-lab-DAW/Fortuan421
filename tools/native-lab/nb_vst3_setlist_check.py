"""Live's set list with VST3 plug-ins (native/engine/thalamus/parts/setlist.inc): two songs with plug-ins stand beside each other.

    python3 tools/native-lab/nb_vst3_setlist_check.py build/alengine <folder with mda-vst3.vst3, adelay.vst3, al-strict-synth.vst3> [outdir]

About 15 s, null device. The next song's plug-ins are switched on while the first song plays, and its instances stay the ones that play
after the change; the first song's go when it has rung out; a next song that is dropped leaves nothing behind; a next song with the
same plug-in instances (a copy of the one that plays) is refused and says why, and the usual load plays it.
"""
import json, os, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, "nb_vst3_late_add_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_vst3_late_add_check.py")}; exec(compile(src[:src.index("# 1 added while stopped")], "late add helpers", "exec"), g)
E, check, results, song, vtrack, plug, running, load, spec, out = (g[k] for k in ("E", "check", "results", "song", "vtrack", "plug", "running", "load", "spec", "out"))

def one(): return song([vtrack("a", "mda JX10", "one-synth", clips=True)])
def two(bpm=96):
    s = song([vtrack("b", "mda JX10", "two-synth", clips=True, fx=[{"type": "vst3", "id": "d", "p": spec("ADelay", "two-delay")}]), vtrack("c", "AL Strict Synth", "two-strict", clips=True)])
    s["bpm"] = bpm; s["nodes"] = [dict(n, id="t2" + n["id"]) for n in s["nodes"]]; s["inputs"] = {"@master": [{"from": n["id"]} for n in s["nodes"]]}; return s
def keys(): return sorted(p["key"] for p in E.cmd(cmd="status").get("plugins", []))
def inst(key): return (plug(E.cmd(cmd="status"), key) or {}).get("instance")
def state(): return E.cmd(cmd="setnext")
def until(f, secs=15):
    t0 = time.time()
    while time.time() - t0 < secs:
        if f(): return True
        time.sleep(0.01)
    return False
def parts(part, a, b, **n):
    r = E.cmd(cmd="parts", list=json.dumps({"on": 1, "id": part, "a": a, "b": b, "hold": [], **({"next": n} if n else {})}))
    if not r.get("ok"): raise SystemExit("parts: %s" % r)
def nxt(s, id):
    p = os.path.join(out, "next%d.json" % id); json.dump(s, open(p, "w"))
    return E.cmd(cmd="setnext", scene=p, parts=json.dumps({"on": 1, "id": id, "a": 0, "b": 4, "hold": []}), auto="[]", id=id)

r = load(E, one()); check(r.get("ok"), "the first song is loaded", r)
parts(1, 0, 8); E.cmd(cmd="play", beat=0); time.sleep(0.4); first = inst("one-synth")

nxt(two(), 5); ok = until(lambda: state().get("state") == 2); time.sleep(0.2)
E.cmd(cmd="setnext", drop=True); gone = until(lambda: keys() == ["one-synth"], 5)
check(ok and gone and inst("one-synth") == first and running(E, "one-synth", 0.3)[0], "made ready and dropped: its plug-ins are gone, the first song's plays on", {"ok": ok, "keys": keys()})

nxt(one(), 6); until(lambda: state().get("state") in (2, 3)); q = state()
check(q.get("state") == 3 and q.get("clash") and inst("one-synth") == first and running(E, "one-synth", 0.3)[0], "a copy with the same plug-in: refused, and the first song's plug-in plays on", q)

nxt(two(), 9); ok = until(lambda: state().get("state") == 2); made = {k: inst(k) for k in ("two-synth", "two-delay", "two-strict")}
E.cmd(cmd="reset"); parts(1, 0, 8, id=9, stop=1, at=[2, 4, 6]); ok &= until(lambda: state().get("state") == 4, 6); r = E.cmd(cmd="setnext", take=9)
check(ok and r.get("ok"), "on the bar the second song takes over", {"state": state(), "take": r})
# the first second is the head, rendered ahead: the plug-ins are called again after it
E.cmd(cmd="reset"); time.sleep(1.3); st = E.cmd(cmd="status"); run = [running(E, k, 0.25)[0] for k in made]
check(st.get("playing") and st.get("peak", 0) > 0.01 and all(run) and st.get("protect", {}).get("nonFinite", 1) == 0, "it is heard, its three plug-ins are called", {"peak": st.get("peak"), "run": run})
now = {k: inst(k) for k in made}
check(None not in now.values() and all(made[k] in (None, now[k]) for k in made), "they are the instances that were made ready, nothing is loaded again", {"made": made, "now": now})
check(until(lambda: "one-synth" not in keys(), 20), "the first song's plug-in goes when it has rung out", keys())

r = load(E, one()); E.cmd(cmd="reset"); parts(20, 0, 8); E.cmd(cmd="play", beat=0); time.sleep(0.6); st = E.cmd(cmd="status")
check(r.get("ok") and st.get("peak", 0) > 0.01 and running(E, "one-synth", 0.3)[0], "the first song again, loaded the usual way", {"peak": st.get("peak"), "r": r})
E.cmd(cmd="stop"); E.p.stdin.close()
try: code = E.p.wait(20)
except Exception: E.p.kill(); code = "did not end"
check(code == 0, "the engine ends cleanly", code)
bad = [r for r in results if not r]; print("nb_vst3_setlist_check: %d checks, %d failed" % (len(results), len(bad))); sys.exit(1 if bad else 0)
