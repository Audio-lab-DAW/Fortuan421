"""Live's set list in 421Thalamus (native/engine/thalamus/parts/setlist.inc, bridge.inc). Any machine; null device, about 40 s.

    python3 tools/native-lab/nb_setlist_check.py build/alengine build/albus [outdir]

One song goes over into the next, of another tempo, while everything plays. What the device played is compared sample for sample with
the two songs rendered apart and laid over each other at the seam, with one path and with two buffers:
  - on a named bar in the middle of a part, and at a part's end; the old song rings out over the new one
  - the next song's graph put in late (0.7 s after the seam), with devices that look ahead (delay compensation) in both songs
  - a second change while the song before still rings; a knob and a new track right after the change
  - Stop right after the seam: silence, and the new song is the one that plays next
  - a song that is dropped again, or prepared twice, changes nothing
"""
import json, os, sys, tempfile, threading, time
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, "nb_parts_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_parts_check.py")}; exec(compile(src[:src.index("def order(two)")], "parts helpers", "exec"), g)
SR, note, Live, check, results, out, albus, wav = (g[k] for k in ("SR", "note", "Live", "check", "results", "out", "albus", "wav"))
import subprocess

FPB = {"one": 24000, "two": 30000}   # 120 and 96 beats a minute
NOTES = {"one": {"keys": [note(60 + i % 7, i * 0.5, 0.75) for i in range(16)], "bass": [note(36, 0, 3.9), note(38, 4, 2), note(43, 6, 1.5)]},
         "two": {"keys": [note(67 - i % 5, i * 0.5, 0.4) for i in range(24)], "bass": [note(41, 0, 1.9), note(45, 2, 2), note(33, 4, 3), note(48, 8, 3.5)]}}
FX = {"keys": [{"type": "delay", "id": "d", "p": {}}], "bass": []}

def scene(name, song, notes, look=False, extra=0, beats=60, vol=0.5):
    fx = {k: v + ([{"type": "limit", "id": "l" + k, "p": {"look": 5}}] if look and k == "bass" else []) for k, v in FX.items()}
    N = [{"id": song + k, "kind": "midi", "inst": {"preset": p}, "vol": vol if k == "keys" else 0.5, "pan": 0, "fx": fx[k], "clips": [{"s": 0, "l": 400, "off": 0, "notes": notes[k]}]} for k, p in (("keys", "pad"), ("bass", "psyb"))]
    N += [{"id": "new%d" % i, "kind": "audio", "vol": 0.5, "pan": 0, "fx": []} for i in range(extra)]
    s = {"sr": SR, "quantum": 128, "bpm": SR * 60 / FPB[song], "frames": int(beats * FPB[song]), "master": 0.7, "masterFx": [], "nodes": N, "inputs": {"@master": [{"from": n["id"]} for n in N]}}
    p = os.path.join(out, name + ".json"); json.dump(s, open(p, "w")); return p

def written(name, song, rounds, look=False, beats=60):   # the song's stretches one after the other, rendered offline
    lay, at = {k: [] for k in FX}, 0.0
    for a, b in rounds:
        for k in FX: lay[k] += [note(x["p"], x["s"] - a + at, min(x["l"], b - x["s"]), x["v"]) for x in NOTES[song][k] if a <= x["s"] < b]
        at += b - a
    w = os.path.join(out, name + ".wav"); r = subprocess.run([albus, scene(name, song, lay, look, 0, beats), w], capture_output=True, text=True)
    if r.returncode: raise SystemExit("albus: " + r.stderr[-1000:])
    return wav(w)

def nxt(L, song, id, a, b, look=False, vol=0.5):   # prepare the next song, which starts with the part a..b
    r = L.E.cmd(cmd="setnext", scene=scene("%s-%s%d" % (os.path.basename(L.rec), song, id), song, NOTES[song], look, 0, 60, vol), parts=json.dumps({"on": 1, "id": id, "a": a, "b": b, "hold": []}), auto="[]", id=id)
    return r
def state(L): return L.E.cmd(cmd="setnext")
def until(L, st, secs=15):
    t0 = time.time()
    while time.time() - t0 < secs:
        if state(L).get("state") == st: return True
        time.sleep(0.004)
    return False
def parts(L, part, a, b, **n):
    r = L.E.cmd(cmd="parts", list=json.dumps({"on": 1, "id": part, "a": a, "b": b, "hold": [], **({"next": n} if n else {})}))
    if not r.get("ok"): raise SystemExit("parts: %s" % r)

def over(layers, n):   # [(frame, sound)] laid over each other
    x = np.zeros((n, 2))
    for at, w in layers: k = min(n - at, len(w)); x[at:at + k] += w[:k]
    return x
def same(rec, ref, secs, tol=1.2e-5):   # tol: a tail is let go when it has been below 1e-5 for 2 s
    f = lambda x: int(np.argmax(np.abs(x).max(1) > 1e-6)); a, b = f(rec), f(ref); n = min(len(rec) - a, len(ref) - b, int(secs * SR))
    d = np.abs(rec[a:a + n] - ref[b:b + n]).max(1); bad = np.nonzero(d > tol)[0]
    return n >= int(secs * SR) and not len(bad), {"compared_s": round(n / SR, 2), "worst": float(d.max()) if n else 9, "first_at_s": round(float(bad[0]) / SR, 4) if len(bad) else None}

def change(two, name, at, look=False, late=0.0, again=False, more=False):
    tag = "two buffers: " if two else "one path: "; L = Live("set-%s%d" % (name, two), two, scene("%s%d-one" % (name, two), "one", NOTES["one"], look))
    parts(L, 1, 0, 8); L.E.cmd(cmd="play", beat=0, inMs=100)
    nxt(L, "two", 9, 0, 4, look); ready = until(L, 2)
    parts(L, 1, 0, 8, id=9, stop=1, at=at); ok = until(L, 4); time.sleep(late); r = L.E.cmd(cmd="setnext", take=9)
    seam = (at[0] if at else 8) * FPB["one"]; layers = [(0, written("%s%d-a" % (name, two), "one", [(0, seam / FPB["one"])], look)), (seam, written("%s%d-b" % (name, two), "two", [(0, 4)] * (3 if again else 6), look))]
    info = {"ready": ready, "take": {k: r.get(k) for k in ("ok", "aheadMs", "leftMs", "swapUs", "swapGaps", "loadMs", "error")}}; length = seam / SR + (7.5 if again else 6.5)
    if again:   # and back to the first song after one round, while it still rings
        nxt(L, "one", 20, 4, 8, look); ok &= until(L, 2); parts(L, 9, 0, 4, id=20, stop=1); ok &= until(L, 4); r2 = L.E.cmd(cmd="setnext", take=20); ok &= bool(r2.get("ok")); info["take2"] = r2.get("leftMs")
    if more:
        q = L.E.cmd(cmd="project", path=scene("%s%d-more" % (name, two), "two", NOTES["two"], look, 1)); info["edit"] = q.get("way"); ok &= bool(q.get("ok"))
    time.sleep(6.7 if not again else 5.0); now = L.now(); st = state(L); rec, s = L.end()
    calm = s.get("twoBuf", {}).get("late", 0) == 0 and s.get("protect", {}).get("nonFinite", 1) == 0 and st.get("tailLate", 9) == 0
    return tag, L, ok and bool(r.get("ok")), layers, rec, info, length, calm, now, s

def simple(two, name, what, at, **k):
    tag, L, ok, layers, rec, info, length, calm, now, s = change(two, name, at, **k)
    good, how = same(rec, over(layers, int((length + 1) * SR)), length); how.update(info)
    check(ok and good, tag + what, how); check(calm, tag + name + ": nothing late", {"late": s.get("twoBuf", {}).get("late")})
    check(now.get("on") and now.get("id") == 9 and not now.get("rest") and 0 <= now.get("beat", -1) < 4, tag + name + ": the clock is the new song's", now)

def twice(two):
    tag, L, ok, layers, rec, info, length, calm, now, s = change(two, "twice", [4], again=True)
    good = False; how = {}
    for n in (1, 2):   # the way back was ready in the first or the second round
        ls = [layers[0], (layers[1][0], written("twice%d-c%d" % (two, n), "two", [(0, 4)] * n)), (layers[1][0] + n * 4 * FPB["two"], written("twice%d-d" % two, "one", [(4, 8)] * 5))]
        good, how = same(rec, over(ls, int(9 * SR)), 6.0)
        if good: break
    how.update(info); check(ok and good, tag + "on to the second song and back again while the first still rings", how); check(calm, tag + "twice: nothing late")

def stopped(two):
    tag = "two buffers: " if two else "one path: "; L = Live("set-stop%d" % two, two, scene("stop%d-one" % two, "one", NOTES["one"]))
    parts(L, 1, 0, 8); L.E.cmd(cmd="play", beat=0, inMs=100); nxt(L, "two", 9, 0, 4); ok = until(L, 2); L.E.cmd(cmd="setnext", drop=True); ok &= state(L).get("state") == 0
    nxt(L, "two", 8, 0, 4); nxt(L, "two", 9, 0, 4); ok &= until(L, 2) and state(L).get("id") == 9; parts(L, 1, 0, 8, id=9, stop=1, at=[2]); ok &= until(L, 4); L.E.cmd(cmd="stop"); time.sleep(0.05); r = L.E.cmd(cmd="setnext", take=9)
    time.sleep(0.6); L.E.cmd(cmd="play", beat=0); time.sleep(1.5); now = L.now(); rec, st = L.end()
    loud = np.nonzero(np.abs(rec).max(1) > 1e-4)[0]; gap = int(np.max(np.diff(loud))) if len(loud) > 1 else 0
    check(ok and r.get("ok") and gap > 0.4 * SR and now.get("id") == 9, tag + "a dropped song is gone; Stop right after the seam is silence, Play starts the new song", {"gap_s": round(gap / SR, 2), "now": now, "take": r.get("error")})

jobs = [lambda: simple(0, "bar", "on bar 2 of the part: the new song starts there, the old one rings out", [4]), lambda: simple(1, "bar", "on bar 2 of the part: the new song starts there, the old one rings out", [4]),
        lambda: simple(1, "end", "at the part's end, devices that look ahead, the graph 0.7 s late", [], look=True, late=0.7), lambda: simple(0, "end", "at the part's end, devices that look ahead, the graph 0.7 s late", [], look=True, late=0.7),
        lambda: simple(1, "more", "an edit right after the change", [4], more=True), lambda: twice(1), lambda: twice(0), lambda: stopped(1), lambda: stopped(0)]
only = os.environ.get("ONLY"); jobs = [jobs[int(k)] for k in only.split(",")] if only else jobs
def run(j):
    try: j()
    except BaseException as e: check(False, "stopped: %r" % e)
for i in range(0, len(jobs), 3):
    ts = [threading.Thread(target=run, args=(j,)) for j in jobs[i:i + 3]]; [t.start() for t in ts]; [t.join() for t in ts]
bad = [w for ok, w in results if not ok]; print("nb_setlist_check: %d checks, %d failed" % (len(results), len(bad))); sys.exit(1 if bad or not results else 0)
