#!/usr/bin/env python3
"""task VRC (alengine 1.55): the device panel's VST3 parameters and presets.
    python3 tools/native-lab/vrc_params_check.py <alengine> <folder with al-strict-synth.vst3 (or any VST3 with programs)>
Build: cmake -S native -B /tmp/nb -G Ninja -DVST3_SDK_ROOT=<vst3sdk> -DAL_SDK_EXAMPLES=ON; ninja -C /tmp/nb alengine al-strict-synth"""
import json, subprocess, sys, threading, time

exe, folder = sys.argv[1], sys.argv[2]
P = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
ans, evs, cv = [], [], threading.Condition()
def rd():
    for line in P.stdout:
        try: m = json.loads(line)
        except Exception: continue
        with cv: (evs if "ev" in m else ans).append(m); cv.notify_all()
threading.Thread(target=rd, daemon=True).start()
def cmd(timeout=60, **o):
    with cv: n = len(ans)
    P.stdin.write(json.dumps(o) + "\n"); P.stdin.flush(); t = time.time() + timeout
    with cv:
        while True:
            for a in ans[n:]:
                if a.get("re") == o["cmd"]: ans.remove(a); return a
            if time.time() > t: return {"ok": False, "error": "no answer"}
            cv.wait(0.2)
res = []
def check(ok, what, extra=None):
    res.append(bool(ok)); print(("ok   " if ok else "FAIL ") + what + ("" if ok or extra is None else "  " + json.dumps(extra)[:500]), flush=True)

time.sleep(0.2)
sc = cmd(cmd="plugins", folders=folder, timeout=120)
plugs = [dict(p, path=b["path"]) for b in sc.get("bundles", []) if b.get("ok") for p in b["plugins"]]
tp = next((p for p in plugs if "Strict" in p["name"] or "strict" in p["name"].lower()), plugs[0] if plugs else None)
check(tp, "scan finds a plug-in", sc)
if not tp: sys.exit(1)
check(cmd(cmd="open", rate=48000, buffer=128).get("ok"), "device opens")
sp = "/tmp/vrc_scene.json"
json.dump({"sr": 48000, "quantum": 128, "bpm": 120, "master": 1, "frames": 48000, "masterFx": [],
           "nodes": [{"id": "t1", "kind": "midi", "vol": 1, "pan": 0, "clips": [], "fx": [],
                      "inst": {"preset": "vst3", "vst3": {"path": tp["path"], "uid": tp["uid"], "name": tp["name"], "key": "t1:vrc"}}}],
           "inputs": {"@master": [{"from": "t1"}]}}, open(sp, "w"))
pr = cmd(cmd="project", path=sp); check(pr.get("ok"), "project with the plug-in loads", pr)
a = cmd(cmd="plugparams", key="t1:vrc")
ps = a.get("params") or []
check(a.get("ok") and len(ps) > 0 and all("id" in p and "n" in p and "v" in p and "t" in p for p in ps), "plugparams lists parameters with name, value and text", a)
print("   ", len(ps), "params;", len(a.get("presets") or []), "presets:", [p["n"] for p in (a.get("presets") or [])][:6])
check(cmd(cmd="plugparams", key="nope").get("ok") is False, "unknown key answers ok:false")
p0 = next((p for p in ps if not p.get("ro") and not p.get("byp")), None)
if p0:
    s = cmd(cmd="plugset", key="t1:vrc", id=p0["id"], v=0.73)
    check(s.get("ok") and abs(s["vals"][0][1] - (0.73 if not p0["s"] else round(0.73 * p0["s"]) / p0["s"])) < 0.02, "plugset sets a value and answers its text", s)
    s2 = cmd(cmd="plugset", key="t1:vrc", list=json.dumps([[p0["id"], 0.2]]))
    check(s2.get("ok") and len(s2["vals"]) == 1, "plugset with a list", s2)
    v = cmd(cmd="plugvals", key="t1:vrc")
    check(v.get("ok") and (v.get("same") or any(x[0] == p0["id"] for x in v.get("vals", []))), "plugvals answers touched values", v)
    v2 = cmd(cmd="plugvals", key="t1:vrc")
    check(v2.get("ok") and v2.get("same"), "plugvals again: nothing changed", v2)
if a.get("presets"):
    i = len(a["presets"]) - 1
    q = cmd(cmd="plugpreset", key="t1:vrc", i=i)
    check(q.get("ok") and len(q.get("vals") or []) > 0, "plugpreset loads the last preset and answers every value", q)
    check(cmd(cmd="plugpreset", key="t1:vrc", i=9999).get("ok") is False, "a preset out of range is refused")
time.sleep(0.3)
with cv: pe = [e for e in evs if e.get("ev") == "plug"]
print("    plug events:", pe[:4])
cmd(cmd="quit", timeout=5)
print("%d of %d passed" % (sum(res), len(res))); sys.exit(0 if all(res) else 1)
