"""ARA in the engine (task ARA stage 2, docs/ara-plan.md): alengine built with the VST 3 SDK binds an ARA plug-in on an
audio track to an ARA document and the plug-in plays the track's clips itself.

    python3 tools/native-lab/ara_engine_check.py build/alengine <folder with ARATestPlugIn.vst3> [outdir]

The ARA SDK's test plug-in (ARA_SDK/ARA_Examples, target ARATestPlugInVST3; category OnlyARA) plays its playback
regions back unchanged from the host's audio reader, so a song with it as the track's ARA renderer must export exactly
like the same song without it. Checks: the scan marks it ARA; with "ara":true it binds (pluglist says on, 2 regions,
1 source) and the export equals the plain one sample for sample (clip positions, offsets, lengths all through ARA);
moving a clip changes the regions (reload) and the export follows; clip gain is not applied through ARA (shows the sound is
the plug-in's, not the track's input); with "ara":false the OnlyARA plug-in is a plain effect
(it passes its input through); the 'clips' command is refused on the ARA track; no NaN.
"""
import json, math, os, struct, subprocess, sys, tempfile, threading, time

exe, folder = sys.argv[1], os.path.abspath(sys.argv[2])
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)


class Engine:
    def __init__(self):
        self.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
        self.answers = []; self.cv = threading.Condition()
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if "ev" in m: continue
            with self.cv: self.answers.append(m); self.cv.notify_all()

    def cmd(self, timeout=60, **o):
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


def wav_write(path, L, R):   # 32-bit float stereo
    n = len(L); data = b"".join(struct.pack("<ff", L[i], R[i]) for i in range(n))
    hdr = b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 3, 2, 48000, 48000 * 8, 8, 32) + b"data" + struct.pack("<I", len(data))
    open(path, "wb").write(hdr + data)


def wav_floats(path):
    b = open(path, "rb").read(); i = 12
    while i < len(b):
        cid, sz = b[i:i + 4], struct.unpack("<I", b[i + 4:i + 8])[0]
        if cid == b"data": return struct.unpack("<%df" % (sz // 4), b[i + 8:i + 8 + sz])
        i += 8 + sz + (sz & 1)
    return ()


results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if ok or extra is None else "  (" + json.dumps(extra)[:600] + ")"), flush=True)


# a 2 s stereo sound: different tones left and right, a little noise, so a wrong offset or channel shows
SR = 48000; n = 2 * SR
L = [0.4 * math.sin(2 * math.pi * 220 * i / SR) + 0.05 * math.sin(i * 0.37) for i in range(n)]
R = [0.3 * math.sin(2 * math.pi * 330 * i / SR) * (1 - i / n) for i in range(n)]
snd = os.path.join(out, "ara_src.wav"); wav_write(snd, L, R)

E = Engine(); time.sleep(0.2)
sc = E.cmd(cmd="plugins", folders=folder, timeout=120)
plugs = {p["name"]: dict(p, path=b["path"]) for b in sc.get("bundles", []) if b.get("ok") for p in b["plugins"]}
tp = plugs.get("ARATestPlugIn")
check(tp and tp.get("ara", {}).get("gen"), "the scan finds ARATestPlugIn and marks it ARA", {"found": sorted(plugs), "error": sc.get("error")})
if not tp: E.cmd(cmd="quit"); sys.exit(1)
check(E.cmd(cmd="open", rate=48000, buffer=128).get("ok"), "device opens")

BEATS = 12
def scene(fx, clips):
    return {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "frames": int(BEATS * SR / 2) + SR, "masterFx": [],
            "nodes": [{"id": "aud", "kind": "audio", "vol": 1, "pan": 0, "aclips": clips, "fx": fx}],
            "inputs": {"@master": [{"from": "aud"}]}}
clipsA = [{"file": snd, "at": 1, "off": 0, "dur": 1.5}, {"file": snd, "at": 6, "off": 0.25, "dur": 1.0}]
clipsB = [{"file": snd, "at": 2, "off": 0.5, "dur": 1.2}, {"file": snd, "at": 6, "off": 0.25, "dur": 1.0}]
def araFx(on): return [{"type": "vst3", "p": {"path": tp["path"], "uid": tp["uid"], "name": tp["name"], "key": "aud:ara", "ara": on}}]

def render(sc_, name):
    sp = os.path.join(out, name + ".json"); json.dump(sc_, open(sp, "w"))
    p = E.cmd(cmd="project", path=sp)
    o = os.path.join(out, name + ".wav")
    b = E.cmd(timeout=120, cmd="bounce", out=o, to=BEATS, tail=0)
    return p, b, (wav_floats(o) if b.get("ok") else ())

def diff(a, b): return max((abs(x - y) for x, y in zip(a, b)), default=1.0) if len(a) == len(b) and a else 1.0

_, _, plainA = render(scene([], clipsA), "plainA")
check(len(plainA) > 0 and max(abs(v) for v in plainA) > 0.1, "the plain song exports with sound")
p, b, araA = render(scene(araFx(True), clipsA), "araA")
lst = E.cmd(cmd="pluglist"); ent = [x for x in lst.get("loaded", []) if isinstance(x, dict) and x.get("key") == "aud:ara"] if isinstance(lst, dict) else []
ara = ent[0].get("ara", {}) if ent else {}
check(ara.get("on") and ara.get("regions") == 2 and ara.get("sources") == 1, "the plug-in is bound to ARA with 2 regions from 1 source", {"pluglist": lst, "project": p.get("plugins")})
check(not any(math.isnan(v) for v in araA), "no NaN")
d = diff(plainA, araA)
check(d == 0.0, "with ARA the export equals the plain export sample for sample (max diff %g)" % d, {"bounce": b})
# proof that the sound comes through ARA and not the track's input: the plain path applies clip gain, the ARA regions do
# not (stage 2 leaves clip gain and fades out; docs/ara-plan.md)
half = [dict(c, gain=0.5) for c in clipsA]
_, _, plainH = render(scene([], half), "plainH")
_, _, araH = render(scene(araFx(True), half), "araH")
check(diff(araH, plainA) == 0.0 and diff(plainH, plainA) > 0.05, "the sound comes from the ARA regions, not the track's input (clip gain 0.5 is not applied through ARA)")
_, _, plainB = render(scene([], clipsB), "plainB")
p2, _, araB = render(scene(araFx(True), clipsB), "araB")
d2 = diff(plainB, araB)
check(d2 == 0.0 and diff(araA, araB) > 0.01, "a moved clip moves the ARA regions too (max diff %g)" % d2)
c = E.cmd(cmd="clips", n="aud", node=json.dumps({"aclips": clipsA}))
check(not c.get("ok") and "ARA" in (c.get("error") or ""), "the clips command is refused on the ARA track", c)
_, _, offA = render(scene(araFx(False), clipsA), "offA")
d3 = diff(plainA, offA)
check(d3 == 0.0, "with ara false the plug-in is a plain effect that passes its input (max diff %g)" % d3)
_, _, againA = render(scene(araFx(True), clipsA), "againA")
check(diff(plainA, againA) == 0.0, "switched back to ARA it binds again and plays the same")
E.cmd(cmd="quit")
bad = [w for ok, w in results if not ok]
print("\n%d checks, %d failed" % (len(results), len(bad)))
sys.exit(1 if bad else 0)
