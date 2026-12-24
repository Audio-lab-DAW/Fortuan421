"""The small buffer that comes by itself (alengine 1.76, thalamus/parts/low_buffer.inc). Any machine; null device, about 40 s.

    python3 tools/native-lab/nb_lowbuffer_check.py build/alengine build/albus [outdir]

With the buffer on Automatic the card runs with 128 frames while a track is armed, listens to the input or is played from keys, and
gets its usual size back afterwards. Never while the song plays, never on Bluetooth, never when a size was chosen, never with
reduced latency off; a card that drops out gets the next larger size.
"""
import json, os, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, "nb_played_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_played_check.py"), "__name__": "x"}
exec(compile(src[:src.index("\ndef off(")], "helpers", "exec"), g)
engine, load, scene, check, results, wav_floats, SR = (g[k] for k in ("engine", "load", "scene", "check", "results", "wav_floats", "SR"))
from concurrent.futures import ThreadPoolExecutor

def buf(E): r = E.cmd(cmd="running"); return r["buffer"], r["lowBuffer"]
def until(E, want, sec=4):
    t = time.time()
    while time.time() - t < sec:
        if buf(E)[0] == want: return True
        time.sleep(0.05)
    return False
def start(name, chosen=0, on=True, kind="inst", **env):
    E = engine(name, **env)
    E.cmd(cmd="open", rate=SR, buffer=chosen or 512)
    if not chosen: E.cmd(cmd="open", rate=SR)   # Automatic: the card's own size, here 512
    load(E, name, scene(kind=kind)); E.cmd(cmd="source", source="project")
    E.cmd(cmd="played", ids="[]", now="[]", on=on)
    return E
def arm(E, on): return E.cmd(cmd="played", ids="[]", now='["a"]' if on else "[]")
def quit_(E): E.cmd(cmd="quit"); E.p.wait(10)

def usual():
    E = start("usual"); o = []
    n = buf(E)[0]; arm(E, True); o.append((buf(E) == (128, 128), "a track is armed: 128 frames at once", [n, *buf(E)]))
    arm(E, False); o.append((until(E, n), "no longer armed: the usual size again", buf(E)))
    E.cmd(cmd="played", ids="[]", now="[]", on=False)
    q = E.cmd(cmd="monitor", tracks='[{"id":"a","ch":[0,1],"mode":"in","armed":false}]'); E.cmd(cmd="monitor", tracks="[]")
    o.append((buf(E)[0] == n, "switched off: the usual size while a track listens", buf(E)))
    E.cmd(cmd="played", ids="[]", now="[]", on=True)
    r = E.cmd(cmd="monitor", tracks='[{"id":"a","ch":[0,1],"mode":"in","armed":false}]')
    o.append((buf(E)[0] == 128 and r["latencyMs"] < q["latencyMs"], "a track listens: small, and the delay it says is shorter", [q["latencyMs"], r["latencyMs"]]))
    time.sleep(2.5)
    E.cmd(cmd="monitor", tracks="[]"); o.append((until(E, n), "it stops listening: the usual size again", buf(E)))
    E.cmd(cmd="live", req=1, n="a", t="on", p=60, v=.01); E.cmd(cmd="live", req=1, n="a", t="off", p=60)
    o.append((until(E, 128), "a key is played while the song stands: small", buf(E)))
    quit_(E); return o
def says():
    """what 'lat' says: the delay of every device, with a Compressor (none), one that looks ahead, and a Limiter that is off"""
    E = engine("says"); s = scene(kind="in"); f = lambda i, t, on=True, **p: {"id": i, "type": t, "on": on, "p": p}
    s["nodes"][0]["fx"] = [f("x", "comp", look=0), f("y", "comp", look=6), f("z", "limit", False, look=3)]; s["masterFx"] = [f("m", "limit", look=3)]
    load(E, "says", s); r = E.cmd(cmd="lat"); t = {x["id"]: x for x in r["tracks"]}; quit_(E)
    return [(r["rate"] == SR and t["a"]["fx"] == [0, 288, -1] and t["a"]["all"] == 288 and t["b"]["all"] == 0 and t["@master"]["fx"] == [144], "each device's delay, each track's and the Master's", r)]
def song():
    E = start("song"); o = []; n = buf(E)[0]
    E.cmd(cmd="play", beat=0); time.sleep(0.5); arm(E, True); time.sleep(1.2)
    o.append((buf(E)[0] == n, "armed while the song plays: nothing changes under it", buf(E)))
    E.cmd(cmd="stop"); o.append((until(E, 128), "small once it stands", buf(E)))
    E.cmd(cmd="play", beat=0); time.sleep(0.3); arm(E, False); time.sleep(1.0)
    o.append((buf(E)[0] == 128, "still small while it plays on", buf(E)))
    E.cmd(cmd="stop"); o.append((until(E, n), "and back once it stands", buf(E)))
    quit_(E); return o
def drops():
    E = start("drops"); o = []; n = buf(E)[0]
    arm(E, True); time.sleep(1.6); E.cmd(cmd="null", change="overload", value=5)
    o.append((until(E, 256), "the card drops out with 128: the next larger size", buf(E)))
    arm(E, False); time.sleep(.8); arm(E, True); time.sleep(.6)
    o.append((buf(E)[0] == 256, "and it is remembered", buf(E)))
    time.sleep(1); E.cmd(cmd="null", change="overload", value=5); o.append((until(E, n), "and again: the usual size stays", buf(E)))
    quit_(E); return o
def never():
    o = []
    E = start("chosen", chosen=512); arm(E, True); time.sleep(.6); o.append((buf(E) == (512, 0), "a chosen size stays", buf(E)))
    E.cmd(cmd="open", rate=SR); arm(E, True); o.append((until(E, 128), "Automatic again: small", buf(E)))
    E.cmd(cmd="open", rate=SR, buffer=1024); time.sleep(.8); o.append((buf(E) == (1024, 0), "a size chosen while it is small stays", buf(E)))
    quit_(E)
    E = start("bt", AL_NULL_BLUETOOTH="1"); arm(E, True); time.sleep(.6); o.append((buf(E) == (1024, 0), "Bluetooth keeps its big buffer", buf(E)))
    quit_(E); return o

with ThreadPoolExecutor(4) as ex:
    for f in [ex.submit(x) for x in (usual, song, drops, never, says)]:
        for a in f.result(): check(*a)
print("%d/%d" % (sum(results), len(results))); sys.exit(0 if all(results) else 1)
