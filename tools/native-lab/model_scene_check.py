"""The song model's scene plays (task NUI stage 2, T6): almodel builds the engine scene from a song, albus renders it
offline (sound, nothing broken) and alengine on the null device loads it with "project" and plays it.
Ilja (21 Dec 2026): the native app has to play, not be bit-for-bit with the web app, so there is no sample compare.
    python3 tools/native-lab/model_scene_check.py build/almodel build/albus build/alengine OUTDIR SONG...
"""
import array, json, math, os, subprocess, sys, threading, time

almodel, albus, alengine, out = sys.argv[1:5]
songs = sys.argv[5:]
out = os.path.abspath(out); os.makedirs(out, exist_ok=True)
bad = 0

def check(ok, what, extra=None):
    global bad
    if not ok: bad += 1
    print(("ok   " if ok else "FAIL ") + what + ("" if ok or extra is None else "  (" + json.dumps(extra)[:400] + ")"), flush=True)

def wav(path):
    b = open(path, "rb").read(); i = b.index(b"data"); n = int.from_bytes(b[i + 4:i + 8], "little")
    a = array.array("f"); a.frombytes(b[i + 8:i + 8 + n]); return a

class Engine:
    def __init__(self):
        self.p = subprocess.Popen([alengine], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
        self.answers = []; self.cv = threading.Condition()
        threading.Thread(target=self._read, daemon=True).start()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()
    def cmd(self, timeout=30, **o):
        with self.cv: n = len(self.answers)
        self.p.stdin.write(json.dumps(o) + "\n"); self.p.stdin.flush()
        t = time.time() + timeout
        with self.cv:
            while True:
                for a in self.answers[n:]:
                    if a.get("re") == o["cmd"]: self.answers.remove(a); return a
                left = t - time.time()
                if left <= 0: return {"ok": False, "error": "no answer to " + o["cmd"]}
                self.cv.wait(left)

scenes = []
for s in songs:
    name = os.path.splitext(os.path.basename(s))[0]
    sp = os.path.join(out, name + ".scene.json")
    r = subprocess.run([almodel, "scene", s, sp, "--frames", str(48000 * 8)], capture_output=True, text=True)
    check(r.returncode == 0, name + ": scene built  " + r.stdout.strip(), r.stderr)
    if r.returncode: continue
    sc = json.load(open(sp)); scenes.append((name, sp, sc))
    wp = os.path.join(out, name + ".wav")
    r = subprocess.run([albus, sp, wp], capture_output=True, text=True)
    check(r.returncode == 0, name + ": albus renders it", r.stderr[-400:])
    if r.returncode: continue
    a = wav(wp)
    peak = max((abs(x) for x in a), default=0)
    check(all(math.isfinite(x) for x in a), name + ": no NaN or infinity")
    check(0.01 < peak < 8, name + ": it makes sound, peak %.3f" % peak, peak)

# the Quality switch reaches the engine (task SE1, 23 Dec 2026): "High quality everywhere" writes "q" on every effect, and
# the scene hands it to the devices as p._sq ('clean': Drive and Saturate at 4x, the Hi-Fi paths of the others)
def scene_fx(sc):
    return [f for n in sc["nodes"] for f in (n.get("fx") or [])]
def load_song(path):
    b = open(path, "rb").read()
    if b[:2] == b"\x1f\x8b":
        import gzip
        b = gzip.decompress(b)
    return json.loads(b.decode("utf-8"))
for name, sp0, sc0 in scenes[:1]:
    src = [x for x in songs if os.path.splitext(os.path.basename(x))[0] == name][0]
    try: song = load_song(src)
    except Exception: print("     (the Quality check needs a song in JSON first in the list; skipped for " + name + ")"); continue
    S = song["S"] if isinstance(song.get("S"), dict) else song
    for t in S.get("tracks", []):
        for f in t.get("fx") or []:
            if isinstance(f, dict): f["q"] = "clean"
    qp = os.path.join(out, name + ".quality.json"); json.dump(song, open(qp, "w"))
    sp = os.path.join(out, name + ".quality.scene.json")
    r = subprocess.run([almodel, "scene", qp, sp, "--frames", str(48000 * 8)], capture_output=True, text=True)
    got = scene_fx(json.load(open(sp))) if r.returncode == 0 else []
    hq = sum(1 for f in got if (f.get("p") or {}).get("_sq") == "clean")
    was = sum(1 for f in scene_fx(sc0) if "_sq" in (f.get("p") or {}))
    check(r.returncode == 0 and len(got) == len(scene_fx(sc0)) and len(got) > 0 and hq == len(got),
          "%s: High quality everywhere reaches the scene (%d of %d track effects carry it; %d before the switch)" % (name, hq, len(got), was), r.stderr[-300:])

E = Engine(); time.sleep(0.2)
o = E.cmd(cmd="open", rate=48000, buffer=256)
check(o.get("ok"), "alengine opens the null device", o)
for name, sp, sc in scenes:
    inst = sum(1 for n in sc["nodes"] if n["kind"] == "midi")
    p = E.cmd(cmd="project", path=sp)
    check(p.get("ok") and p.get("instruments") == inst, "%s: alengine loads it (%s instruments, skipped %s)" % (name, p.get("instruments"), p.get("skipped", [])), p)
    E.cmd(cmd="play", beat=0, inMs=50); time.sleep(2.5)
    st = E.cmd(cmd="status")
    check(st.get("playing") and st.get("beat", 0) > 1, "%s: it plays (beat %.2f, peak %.3f)" % (name, st.get("beat", 0), st.get("peak", 0)), st)
    E.cmd(cmd="stop"); time.sleep(0.2)
    pr = st.get("protect", {})
    check(pr.get("nonFinite", 1) == 0, name + ": nothing non-finite reached the device", pr)
E.cmd(cmd="close"); E.cmd(cmd="quit")
try: E.p.wait(5)
except Exception: E.p.kill()
print(("PASS" if not bad else "FAIL") + " model scene: %d songs" % len(scenes))
sys.exit(1 if bad else 0)
