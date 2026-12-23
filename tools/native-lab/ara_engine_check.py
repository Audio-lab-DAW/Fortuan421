"""ARA in the engine (task ARA, docs/ara-plan.md): alengine built with the VST 3 SDK binds an ARA plug-in on an audio
track to the plug-in's ARA document (one per plug-in for the whole song) and the plug-in plays the track's clips itself.

    python3 tools/native-lab/ara_engine_check.py build/alengine <folder with ARATestPlugIn.vst3> [outdir]

The ARA SDK's test plug-in (ARA_SDK/ARA_Examples, target ARATestPlugInVST3; category OnlyARA) plays its playback
regions back unchanged from the host's audio reader, so a song with it as the track's ARA renderer must export exactly
like the same song without it. It also checks every call the host makes against ARA's rules and stops the engine on a
broken one, so an engine that answers to the end kept the rules. Checks: the scan marks it ARA; with "ara":true it
binds and the export equals the plain one sample for sample (positions, offsets, lengths, clip gain and fades all
through ARA); a moved clip follows without the audio being held; two tracks share one document; the song's tempo map
and bar signature reach the plug-in; the notes it finds in a clip are read back; a clip selection is shown; the edits
are saved and read back in a new engine; with "ara":false the plug-in is a plain effect; no NaN.
"""
import json, math, os, struct, subprocess, sys, tempfile, threading, time

exe, folder = sys.argv[1], os.path.abspath(sys.argv[2])
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)


class Engine:
    n = 0
    def __init__(self):
        self.log = open(os.path.join(out, "engine-%d.log" % Engine.n), "w+"); Engine.n += 1   # the test plug-in's own log (stderr)
        self.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.log, text=True, bufsize=1)
        self.answers = []; self.events = []; self.cv = threading.Condition()
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            if "ev" in m:
                if m["ev"] == "ara": self.events.append(m)
                continue
            with self.cv: self.answers.append(m); self.cv.notify_all()

    def logged(self): self.log.flush(); return open(self.log.name).read()

    def cmd(self, timeout=60, **o):
        with self.cv: n = len(self.answers)
        try: self.p.stdin.write(json.dumps(o) + "\n"); self.p.stdin.flush()
        except Exception: return {"ok": False, "error": "the engine is gone (the test plug-in stops it on a broken ARA rule): " + self.logged()[-400:]}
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
clipsA = [{"id": "c1", "file": snd, "at": 1, "off": 0, "dur": 1.5}, {"id": "c2", "file": snd, "at": 6, "off": 0.25, "dur": 1.0}]
clipsB = [{"id": "c1", "file": snd, "at": 2, "off": 0.5, "dur": 1.2}, {"id": "c2", "file": snd, "at": 6, "off": 0.25, "dur": 1.0}]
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
# clip gain and fades are the clip's own: laid over what the plug-in plays, exactly as the plain path does it
shaped = [dict(clipsA[0], gain=0.5, fi=0.2, fo=0.3, ki=2, so=1), dict(clipsA[1], gain=1.5, fo=0.5)]
_, _, plainH = render(scene([], shaped), "plainH")
_, _, araH = render(scene(araFx(True), shaped), "araH")
check(diff(araH, plainH) == 0.0 and diff(plainH, plainA) > 0.05, "clip gain and fades sound the same through ARA (max diff %g)" % diff(araH, plainH))
def araOf(key="aud:ara"):
    lst = E.cmd(cmd="pluglist"); ent = [x for x in lst.get("loaded", []) if isinstance(x, dict) and x.get("key") == key]
    return ent[0].get("ara", {}) if ent else {}
render(scene(araFx(True), clipsA), "araA2"); holds = araOf().get("holds")
_, _, plainB = render(scene([], clipsB), "plainB")
p2, _, araB = render(scene(araFx(True), clipsB), "araB")
d2 = diff(plainB, araB)
check(d2 == 0.0 and diff(araA, araB) > 0.01, "a moved clip moves the ARA regions too (max diff %g)" % d2)
check(araOf().get("holds") == holds, "a moved or trimmed clip does not hold the audio (the region is moved, not made again)", {"before": holds, "after": araOf()})
c = E.cmd(cmd="clips", n="aud", node=json.dumps({"aclips": clipsA}))
check(not c.get("ok") and "ARA" in (c.get("error") or ""), "the clips command is refused on the ARA track", c)
_, _, offA = render(scene(araFx(False), clipsA), "offA")
d3 = diff(plainA, offA)
check(d3 == 0.0, "with ara false the plug-in is a plain effect that passes its input (max diff %g)" % d3)
_, _, againA = render(scene(araFx(True), clipsA), "againA")
check(diff(plainA, againA) == 0.0, "switched back to ARA it binds again and plays the same")
# ---- one document for the whole song: two tracks with the plug-in, the song's tempo map, notes, selection, saving ----
def scene2(tmap=None, sig=None):
    sc_ = {"sr": SR, "quantum": 128, "bpm": 120, "master": 1, "frames": int(BEATS * SR / 2) + SR, "masterFx": [],
           "nodes": [{"id": "aud", "kind": "audio", "vol": 1, "pan": 0, "aclips": clipsA, "fx": araFx(True)},
                     {"id": "aud2", "kind": "audio", "vol": 1, "pan": 0, "aclips": [{"id": "d1", "file": snd2, "at": 3, "off": 0, "dur": 1.0}, {"id": "d2", "file": snd, "at": 8, "off": 0.1, "dur": 0.8}],
                      "fx": [{"type": "vst3", "p": {"path": tp["path"], "uid": tp["uid"], "name": tp["name"], "key": "aud2:ara", "ara": True}}]}],
           "inputs": {"@master": [{"from": "aud"}, {"from": "aud2"}]}}
    if tmap: sc_["tmap"] = tmap
    if sig: sc_["sig"] = sig
    return sc_
snd2 = os.path.join(out, "ara_src2.wav"); wav_write(snd2, R, L)
def plain2():
    sc_ = scene2(); [n.update(fx=[]) for n in sc_["nodes"]]; return sc_
_, _, plain2w = render(plain2(), "plain2")
_, _, ara2w = render(scene2(), "ara2")
st = E.cmd(cmd="ara", action="status"); docs = st.get("docs", [])
check(len(docs) == 1 and docs[0].get("tracks") == 2 and docs[0].get("sources") == 2 and docs[0].get("regions") == 4,
      "two tracks with the plug-in share ONE ARA document (2 tracks, 2 sound files, 4 regions)", st)
check(diff(plain2w, ara2w) == 0.0, "and both tracks play the same as without ARA (max diff %g)" % diff(plain2w, ara2w))
render(scene2(tmap=[[0, 0, 120], [4, 4, 120], [8, 10, 180]], sig=[3, 4]), "ara2t")
st = E.cmd(cmd="ara", action="status"); docs = st.get("docs", [])
check(docs and docs[0].get("tempo") == 4 and docs[0].get("sig") == [3, 4], "the song's tempo map (3 rows and the tail) and its 3/4 bars reach the document", st)
check("ARAContentBarSignature[0] 3/4" in E.logged() and "ARAContentTempoEntry[3]" in E.logged(), "and the plug-in read them")
notes = {}
for _ in range(100):
    notes = E.cmd(cmd="ara", action="notes", key="aud:ara", clip="c1")
    if not notes.get("pending"): break
    time.sleep(0.1)
check(notes.get("ok") and not notes.get("pending") and len(notes.get("notes", [])) > 0 and len(notes["notes"][0]) == 5, "the notes the plug-in finds in a clip are read back", notes)
check(any(e.get("k") in ("progress", "changed") for e in E.events), "the plug-in's reports (analysis, changed edits) arrive as events", E.events[:5])
check(E.cmd(cmd="ara", action="select", key="aud2:ara", clips=json.dumps(["d2"])).get("ok"), "a clip selection is handed to the plug-in's editor view")
sv = E.cmd(cmd="ara", action="save"); saved = sv.get("docs", [])
check(len(saved) == 1 and saved[0].get("factory") and saved[0].get("id") and len(saved[0].get("data", "")) > 16, "the document's edits are saved as bytes for the song file", {k: (v if k != "docs" else len(v)) for k, v in sv.items()})
# the plug-in leaves the song (as after Delete): the document closes, its edits are kept for an undo
render(plain2(), "gone"); time.sleep(0.4); E.cmd(cmd="ara", action="pump")
st = E.cmd(cmd="ara", action="status")
sv2 = E.cmd(cmd="ara", action="save")
check(st.get("docs") == [] and len(sv2.get("docs", [])) == 1, "with the plug-in removed the document closes and its edits are kept for an undo", {"status": st})
p3, _, back = render(scene2(), "back")
check(diff(plain2w, back) == 0.0 and any("saved edits read" in l for l in p3.get("plugins", []) if isinstance(l, str)), "put back, the plug-in reads the kept edits and plays the same", p3.get("plugins"))
check(E.cmd(cmd="quit").get("ok", True) and "ARA_ASSERT" not in E.logged(), "the plug-in found no broken ARA rule in the whole run", E.logged()[-300:])
# a new engine (the song opened again): the saved edits go in before the song, the notes are there without a new analysis
E = Engine(); time.sleep(0.2)
E.cmd(cmd="plugins", folders=folder, timeout=120); E.cmd(cmd="open", rate=48000, buffer=128)
ld = E.cmd(cmd="ara", action="load", docs=json.dumps(saved))
p4, _, again = render(scene2(), "reopened")
check(ld.get("docs") == 1 and any("saved edits read" in l for l in p4.get("plugins", []) if isinstance(l, str)), "a new engine reads the saved edits when the song loads", {"load": ld, "log": p4.get("plugins")})
n2 = E.cmd(cmd="ara", action="notes", key="aud:ara", clip="c1")
check(n2.get("ok") and not n2.get("pending") and n2.get("notes") == notes.get("notes"), "and the notes are back at once, the same as before", n2)
check(diff(plain2w, again) == 0.0, "and the song plays the same (max diff %g)" % diff(plain2w, again))
E.cmd(cmd="ara", action="load", docs="[]")
E.cmd(cmd="quit"); time.sleep(0.2)
check("ARA_ASSERT" not in E.logged(), "no broken ARA rule in the second engine either", E.logged()[-300:])
bad = [w for ok, w in results if not ok]
print("\n%d checks, %d failed" % (len(results), len(bad)))
sys.exit(1 if bad else 0)
