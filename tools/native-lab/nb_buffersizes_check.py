"""Every buffer size that Settings > Audio offers (Ilja, 25 Dec 2026: from 32 up to 8192). Any machine; null device, about 30 s.

    python3 tools/native-lab/nb_buffersizes_check.py build/alengine build/albus [outdir]

With each size the card runs with it, nothing is late, and the output is the same as with 128, sample for sample, also through an edit
of the song while it plays (the sound goes on without a gap). With a big one the master's meter goes on moving between two buffers.
A card that takes less gets the most it takes, and the answer says so.
"""
import json, os, subprocess, sys, threading, time
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, "nb_played_check.py")).read()
g = {"__file__": os.path.join(HERE, "nb_played_check.py"), "__name__": "x"}
exec(compile(src[:src.index("\ndef off(")], "helpers", "exec"), g)
engine, scene, check, results, wav_floats, SR, out = (g[k] for k in ("engine", "scene", "check", "results", "wav_floats", "SR", "out"))

s = scene(bars=2)
s["nodes"][0]["delay"] = 0
s["nodes"] += [{"id": "p%d" % i, "kind": "midi", "vol": 0.3, "pan": 0, "fx": [], "inst": {"preset": "acid"},
                "clips": [{"s": 0, "l": 8, "off": 0, "notes": [{"s": b / 2, "l": 0.4, "p": 48 + i, "v": 0.8} for b in range(16)]}]} for i in range(3)]
s["inputs"]["@master"] += [{"from": "p%d" % i} for i in range(3)]
path = os.path.join(out, "sizes.json"); json.dump(s, open(path, "w"))
first = lambda x: next((i for i in range(0, len(x), 2) if x[i] or x[i + 1]), None)

def sound(E):
    n = os.path.basename(E.rec); f = max((f for f in os.listdir(out) if f.startswith(n)), key=lambda f: os.path.getsize(os.path.join(out, f)))   # the helper opened the card once before
    x = wav_floats(os.path.join(out, f)); return x[first(x):]

def size(n, sr=SR, ref=None):
    E = engine("size%d-%d" % (n, sr)); o = []
    a = E.cmd(cmd="open", rate=sr, buffer=n)
    E.cmd(cmd="project", path=path); E.cmd(cmd="twobuf", on=True, aheadMs=40); E.cmd(cmd="source", source="project")
    E.cmd(cmd="play", beat=0, inMs=100); time.sleep(1.5)
    st = E.cmd(cmd="status"); tb = st["twoBuf"]
    o.append((a["ok"] and E.cmd(cmd="running")["buffer"] == n and "buffer not set" not in a["notes"] and tb["state"] == "run" and tb["late"] == 0,
              "%d samples at %d Hz: the card runs with them, nothing is late" % (n, sr), [tb["late"], tb["queueQuanta"]]))
    E.cmd(cmd="project", path=path); time.sleep(1.2)
    st = E.cmd(cmd="status"); tb = st["twoBuf"]; E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(10)
    if sr != SR: o.append((tb["late"] == 0, "%d at %d Hz: nor after an edit" % (n, sr), tb["late"])); return o
    x = sound(E)
    if ref is None: return x
    m = min(len(x), len(ref), 2 * int(2.2 * SR)); bad = next((i for i in range(m) if x[i] != ref[i]), None)
    o.append((tb["late"] == 0 and m >= 2 * 2 * SR and bad is None, "%d: the same sound as with 128, sample for sample, through an edit while it plays" % n, [m // 2, None if bad is None else bad // 2, tb["late"]]))
    return o

def meters():
    p = subprocess.Popen([g["exe"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1); lines = []
    def read():   # the helper's engine leaves these lines out
        for l in p.stdout:
            if l.startswith('{"ev":"meters"'): lines.append((time.time(), json.loads(l)["n"]))
    threading.Thread(target=read, daemon=True).start()
    def say(**o): p.stdin.write(json.dumps(o) + "\n"); p.stdin.flush()
    say(cmd="open", rate=SR, buffer=8192); say(cmd="project", path=path); say(cmd="source", source="project"); say(cmd="meters", on=True)
    say(cmd="play", beat=0, inMs=100); time.sleep(3); say(cmd="quit"); p.wait(10)
    t1 = lines[-1][0] if lines else 0; n = [k for t, k in lines if t1 - 2 < t < t1 - 0.2]
    most = max(n, default=0)
    return [(len(n) > 60 and sum(1 for k in n if k == 0) * 10 < len(n) and most < 4096, "8192 samples: the master's meter gets new sound at nearly every tick, not once in 170 ms", [len(n), n.count(0), most])]

def most():
    E = engine("most", AL_NULL_BLUETOOTH="1"); o = []
    a = E.cmd(cmd="open", rate=SR, buffer=8192); b = E.cmd(cmd="running")["buffer"]
    o.append((a["ok"] and b == 1024 and "takes 15 to 1024" in a["notes"], "a card that takes at most 1024 gets 1024, and it is said", [b, a["notes"]]))
    E.cmd(cmd="quit"); E.p.wait(10); return o

ref = size(128)
jobs = [lambda n=n: size(n, ref=ref) for n in (32, 64, 1024, 2048, 4096, 8192)] + [lambda: size(8192, 44100), lambda: size(32, 96000), meters, most]
with ThreadPoolExecutor(2) as ex:   # real time: few at once
    for f in [ex.submit(j) for j in jobs]:
        for a in f.result(): check(*a)
print("%d/%d" % (sum(results), len(results))); sys.exit(0 if all(results) else 1)
