"""task NB RL1: a VST3 plug-in added into an open song is switched on and called by the engine at once.

    python3 tools/native-lab/nb_vst3_late_add_check.py build/alengine <folder with mda-vst3.vst3, adelay.vst3, al-strict-synth.vst3> [outdir]

The user (1 Dec 13:09): Serum 2 added on a new instrument track while a song was open and stopped said 'Audio processing
disabled' and gave no sound. Cause: with the transport standing and no key played the engine rendered nothing, so a
plug-in added then was never called (Serum 2 shows that warning when the host does not call it, as with FL Studio's
'smart disable'). Since alengine 0.21 the graph keeps rendering (muted) while the project holds a plug-in, and status
reports per plug-in its instance number, active, processing, blocks and idleMs. Cases: added while stopped (to an empty
track), added while playing, the song saved and reopened (a fresh engine with the state it gave), two added in a row,
'Try again' (plugrenew), silent while idle, an export while stopped (the plug-ins are shared: never called twice at once).
"""
import json, os, sys, tempfile, time

exe, folder = sys.argv[1], os.path.abspath(sys.argv[2])
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)

import subprocess, threading
class Engine:
    def __init__(self):
        self.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
        self.answers = []; self.events = []; self.cv = threading.Condition()
        threading.Thread(target=self._read, daemon=True).start()
    def _read(self):
        for line in self.p.stdout:
            try: m = json.loads(line)
            except Exception: continue
            with self.cv: (self.events if "ev" in m else self.answers).append(m); self.cv.notify_all()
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

results = []
def check(ok, what, extra=None):
    results.append(bool(ok))
    print(("ok   " if ok else "FAIL ") + what + ("" if ok or extra is None else "  (" + json.dumps(extra)[:600] + ")"), flush=True)

E = Engine(); time.sleep(0.2)
sc = E.cmd(cmd="plugins", folders=folder, timeout=120)
plugs = {p["name"]: dict(p, path=b["path"]) for b in sc.get("bundles", []) if b.get("ok") for p in b["plugins"]}
if not all(n in plugs for n in ("mda JX10", "ADelay", "AL Strict Synth")):
    check(False, "the test plug-ins are found", sorted(plugs)); sys.exit(1)

def spec(name, key, state=None):
    p = plugs[name]; s = {"path": p["path"], "uid": p["uid"], "name": name, "key": key}
    if state: s["state"] = state
    return s
notes = [{"s": b * 0.5, "l": 0.4, "p": 48 + (b * 7) % 24, "v": 0.9} for b in range(32)]
kick = {"id": "kick", "kind": "inst", "vol": 0.3, "pan": 0, "inst": {"preset": "kick"}, "clips": [{"s": 0, "l": 16, "off": 0, "notes": [{"s": b, "l": 0.25, "p": 36, "v": 1} for b in range(16)]}]}
def song(extra):
    nodes = [dict(kick)] + extra
    return {"sr": 48000, "quantum": 128, "bpm": 120, "master": 1, "masterFx": [], "nodes": nodes, "inputs": {"@master": [{"from": n["id"]} for n in nodes]}}
def vtrack(id, name, key, clips=False, state=None, fx=None):
    return {"id": id, "kind": "midi", "vol": 0.8, "pan": 0, "inst": {"preset": "vst3", "vst3": spec(name, key, state)},
            "clips": [{"s": 0, "l": 16, "off": 0, "notes": notes}] if clips else [], "fx": fx or []}
n_load = [0]
def load(eng, s):
    n_load[0] += 1; p = os.path.join(out, "late%d.json" % n_load[0]); json.dump(s, open(p, "w")); return eng.cmd(cmd="project", path=p)
def plug(st, key): return next((x for x in st.get("plugins", []) if x.get("key") == key), None)
def running(eng, key, wait=0.6):
    a = plug(eng.cmd(cmd="status"), key); time.sleep(wait); b = plug(eng.cmd(cmd="status"), key)
    ok = bool(a and b and b["active"] and b["processing"] and b["blocks"] > a["blocks"] + 50 and 0 <= b["idleMs"] < 200)
    return ok, {"before": a, "after": b}
def live_peak(eng, n, p=60):
    eng.cmd(cmd="reset"); eng.cmd(cmd="live", n=n, t="on", p=p, v=0.9, req=1); time.sleep(0.4)
    st = eng.cmd(cmd="status"); eng.cmd(cmd="live", n=n, t="off", p=p, req=2); time.sleep(0.15)
    return st.get("peak", 0), st

o = E.cmd(cmd="open", rate=48000, buffer=256)
check(o.get("ok"), "device opens (null device)", o)
p0 = load(E, song([]))
st0 = E.cmd(cmd="status")
check(p0.get("ok") and st0.get("plugins") == [] and st0.get("pluginsKept") is False, "a song without plug-ins: nothing kept running (as before)", {"plugins": st0.get("plugins"), "kept": st0.get("pluginsKept")})

# 1 added while stopped, to an empty track (no clip): switched on and called at once, a key sounds with the song stopped
p1 = load(E, song([vtrack("s2", "mda JX10", "v-serum")]))
ok, x = running(E, "v-serum")
check(p1.get("ok") and ok, "added while stopped to an empty track: active, processing and called while the song stands", x)
E.cmd(cmd="reset"); time.sleep(0.5); q = E.cmd(cmd="status")
check(q.get("peak", 1) < 1e-6 and not q.get("playing"), "kept running muted: nothing heard while idle", {"peak": q.get("peak")})
pk, st = live_peak(E, "s2")
check(pk > 0.01 and st.get("protect", {}).get("nonFinite", 1) == 0, "a key on the new track sounds with the song stopped", {"peak": pk})
inst1 = plug(st, "v-serum")["instance"]
ed = E.cmd(cmd="editor", key="v-serum", action="open")
check(("Mac" in ed.get("error", "")) or ed.get("ok"), "the window asks for the same key (the same instance the engine plays)", ed)

# 2 a MIDI clip added, Play: sound from the plug-in (the kick muted)
s = song([vtrack("s2", "mda JX10", "v-serum", clips=True)]); s["nodes"][0]["vol"] = 0
p2 = load(E, s); E.cmd(cmd="reset"); E.cmd(cmd="play", beat=0); time.sleep(1.0); st2 = E.cmd(cmd="status")
check(p2.get("ok") and p2.get("plugins") == [] and st2.get("peak", 0) > 0.01 and plug(st2, "v-serum")["instance"] == inst1,
      "a clip added and Play: it sounds, the same instance (nothing reloaded)", {"peak": st2.get("peak"), "plugins": p2.get("plugins")})

# 3 added while playing (strict synth, which sounds only when set up as Phase Plant needs), others muted
s3 = song([vtrack("s2", "mda JX10", "v-serum", clips=True), vtrack("s3", "AL Strict Synth", "v-phase", clips=True)])
for n in s3["nodes"]:
    if n["id"] != "s3": n["vol"] = 0
p3 = load(E, s3); E.cmd(cmd="reset"); time.sleep(0.8); st3 = E.cmd(cmd="status")
ok3, x3 = running(E, "v-phase", 0.3)
check(p3.get("ok") and st3.get("playing") and st3.get("peak", 0) > 0.005 and ok3, "added while playing: switched on, called and heard at once", {"peak": st3.get("peak"), "run": x3})
E.cmd(cmd="stop"); time.sleep(0.3)
okS, xS = running(E, "v-phase")
check(okS, "after Stop it stays switched on and called", xS)

# 4 two added in a row (no wait between the loads), then one with an effect
s4 = song([vtrack("s2", "mda JX10", "v-serum"), vtrack("s3", "AL Strict Synth", "v-phase"), vtrack("s4", "mda JX10", "v-two")])
s5 = song([vtrack("s2", "mda JX10", "v-serum"), vtrack("s3", "AL Strict Synth", "v-phase"), vtrack("s4", "mda JX10", "v-two"),
           vtrack("s5", "AL Strict Synth", "v-three", fx=[{"type": "vst3", "p": spec("ADelay", "v-dly")}])])
a4 = load(E, s4); a5 = load(E, s5)
oks = [running(E, k, 0.4) for k in ("v-two", "v-three", "v-dly", "v-serum")]
check(a4.get("ok") and a5.get("ok") and all(o_[0] for o_ in oks), "two plug-ins (and an effect) added in a row: every one switched on and called", [o_[1] for o_ in oks if not o_[0]])
pk5, _ = live_peak(E, "s4", 64)
check(pk5 > 0.01, "the second new one sounds from a key", {"peak": pk5})

# 5 'Try again' (plugrenew): switched off and on, same instance, still called; unknown key refused
r = E.cmd(cmd="plugrenew", key="v-serum"); ok6, x6 = running(E, "v-serum", 0.4)
check(r.get("ok") and r.get("processing") and ok6 and x6["after"]["instance"] == inst1, "Try again: set up again, same instance, called again", [r, x6])
rn = E.cmd(cmd="plugrenew", key="nobody")
check(rn.get("ok") is False and "not in the engine" in rn.get("error", ""), "Try again on a plug-in the engine does not have: refused with the reason", rn)
pk6, _ = live_peak(E, "s2")
check(pk6 > 0.01, "after Try again a key still sounds", {"peak": pk6})

# 6 an export while stopped: the kept-running graph pauses (the export shares the plug-ins), then goes on
b = E.cmd(timeout=120, cmd="bounce", out=os.path.join(out, "late.wav"), to=4, tail=0)
ok7, x7 = running(E, "v-serum")
check(b.get("ok") and os.path.getsize(os.path.join(out, "late.wav")) > 4 * 24000 * 8 and ok7, "an export while stopped works, and the plug-ins are called again after it", [b.get("ok"), b.get("error"), x7])

# 6b the Mix and the Gain the app gives a plug-in effect (25 Dec 2026): 0 % is what went in, however long the plug-in takes
import struct
def heard(name, p):
    sg = song([]); sg["nodes"][0]["fx"] = [] if p is None else [{"type": "vst3", "id": "d", "p": dict(spec("ADelay", "v-dly"), **p)}]
    load(E, sg); f = os.path.join(out, name + ".wav"); r = E.cmd(timeout=120, cmd="bounce", out=f, to=4, tail=0); d = open(f, "rb").read(); i = d.index(b"data")
    if not r.get("ok") or struct.unpack_from("<H", d, d.index(b"fmt ") + 22)[0] != 32: return []
    n = struct.unpack_from("<I", d, i + 4)[0] // 4; return struct.unpack_from("<%df" % n, d, i + 8)
dry, wet, none, half = heard("dry", None), heard("wet", {}), heard("none", {"omx": 0}), heard("half", {"omx": 0, "og": -6})
off = lambda a, b, g=1: max((abs(x * g - y) for x, y in zip(a, b)), default=9)
check(off(dry, [0] * len(dry)) > 0.005 and off(dry, wet) > 0.005 and off(dry, none) < 1e-6, "a plug-in effect's Mix at 0 %: what went into it", [off(dry, wet), off(dry, none)])
check(off(dry, half, 10 ** (-6 / 20)) < 1e-6, "and its Gain after that", off(dry, half, 10 ** (-6 / 20)))
load(E, s5)

# 7 saved and reopened: the state it gave, a fresh engine (a new app start), the song loaded stopped: called, a key sounds
sj = E.cmd(cmd="plugstate", all=True)
states = {k: v.get("state") for k, v in sj.get("states", {}).items()}
E.cmd(cmd="close"); E.cmd(cmd="quit"); E.p.wait(10)
F = Engine(); time.sleep(0.2); F.cmd(cmd="open", rate=48000, buffer=256)
s7 = song([vtrack("s2", "mda JX10", "v-serum", state=states.get("v-serum")), vtrack("s3", "AL Strict Synth", "v-phase", state=states.get("v-phase"))])
p7 = load(F, s7); time.sleep(0.2)
ok8, x8 = running(F, "v-serum"); ok9, x9 = running(F, "v-phase")
pk7, _ = live_peak(F, "s2")
check(p7.get("ok") and len(states) >= 4 and ok8 and ok9 and pk7 > 0.01, "saved and reopened: both switched on and called with the song stopped, a key sounds", {"states": len(states), "a": x8, "b": x9, "peak": pk7})
F.cmd(cmd="close"); t0 = time.time(); F.cmd(cmd="quit"); F.p.wait(10)
check(F.p.returncode == 0 and time.time() - t0 < 3, "the engine quits cleanly", F.p.returncode)
print(json.dumps({"passed": sum(results), "of": len(results)}))
sys.exit(0 if all(results) else 1)
