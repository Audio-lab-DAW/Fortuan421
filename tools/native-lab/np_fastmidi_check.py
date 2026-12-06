"""Task NP 28 (lane V): a MIDI keyboard's notes go from the shell's listening window straight to 421Thalamus ('al:native-live'),
never through the app page. Any machine: desktop/lt-midi.js runs in node with a stand-in electron and Web MIDI
(np_fastmidi_harness.js), then the messages it sent are played on the engine (null device, output recorded) at the keyboard's timing.

    python3 tools/native-lab/np_fastmidi_check.py build/alengine build/albus [outdir]

Checks: a key and its key-up are sent as the page sends them (pitch - 24, velocity / 127), the sustain pedal holds the key-up until
it is lifted, learned notes, other ports, controllers, MIDI learn and an empty track list send nothing, two armed tracks both get the
key, a key held when the tracks change still ends, lane J's page port is unchanged; on the engine: the key sounds, at a sane level,
no NaN, no click at the onset, the pedal keeps it sounding past the key-up, silent after the pedal is lifted.
"""
import json, os, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
exe, albus = sys.argv[1], sys.argv[2]
out = os.path.abspath(sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp())
os.makedirs(out, exist_ok=True)
results = []
def check(ok, what, extra=None):
    results.append((bool(ok), what))
    print(("ok   " if ok else "FAIL ") + what + ("" if extra is None else "  " + json.dumps(extra)[:400]), flush=True)

h = subprocess.run(["node", os.path.join(HERE, "np_fastmidi_harness.js"), os.path.join(HERE, "..", "..", "desktop")], capture_output=True, text=True, timeout=60)
check(h.returncode == 0, "the listening window runs (stand-in electron)", h.stderr[-400:])
D = json.loads(h.stdout.strip().splitlines()[-1]) if h.returncode == 0 else {"steps": [{}] * 17, "acks": [], "ins": []}
S = [s.get("live", []) for s in D["steps"]]
check(S[0] == [{"n": "pad", "t": "on", "p": 48, "v": 100 / 127}] and S[1] == [{"n": "pad", "t": "off", "p": 48}], "a key and its key-up go to the engine as the page sends them", S[:2])
check(all(c == ["al:native-live"] for c in [D["steps"][0].get("ch"), D["steps"][1].get("ch")]), "on the existing message 'al:native-live' (no new bridge message)")
check(S[2] == [] and len(S[3]) == 1 and S[4] == [] and S[5] == [{"n": "pad", "t": "off", "p": 43}], "the sustain pedal holds the key-up until it is lifted", S[2:6])
check(S[6] == [] and S[7] == [], "a note learned to a control is not sent")
check(S[8] == [], "a port the page does not name is not sent")
check(S[9] == [], "a controller is left to the page")
check(S[10] == [{"n": "pad", "t": "on", "p": 0, "v": 0.01}] and S[11] == [{"n": "pad", "t": "off", "p": 0}], "low notes clamp like the page's, note-on velocity 0 is a key-up", S[10:12])
check([x["n"] for x in S[12]] == ["pad", "acid"], "two armed tracks both get the key", S[12])
check(sorted(x["n"] for x in S[13]) == ["acid", "pad"] and all(x["t"] == "off" for x in S[13]), "a key held when the tracks change still ends on the tracks that got it", S[13])
check(S[14] == [] and S[15] == [], "nothing armed or MIDI learn: nothing is sent")
check(0 < D["steps"][16].get("flood", 0) <= 600, "a flood (a loop) is cut by lane J's guard for the engine too", D["steps"][16])
check(D["acks"][:5] == [1, 2, 3, 4, 5] and "NP Keys" in (D["ins"] or []), "every setting is acknowledged with the inputs read", {"acks": D["acks"], "ins": D["ins"]})
check(D.get("ltNotes", 0) > 0, "lane J's page port still gets its notes", D.get("ltNotes"))

# the engine: play steps 2 to 5 (pedal, key, key-up, pedal up) on the song's pad track at a keyboard's timing
sys.argv = [sys.argv[0], exe, albus, out]
src = open(os.path.join(HERE, "engine_project_test.py")).read()
g = {"__file__": os.path.join(HERE, "engine_project_test.py")}; exec(compile(src[:src.index("results = []")], "helpers", "exec"), g)
Engine, wav_floats, REC = g["Engine"], g["wav_floats"], g["REC"]
r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
scene = json.load(open(os.path.join(out, "song", "song.json"))); scene["frames"] = 48000 * 30
sp = os.path.join(out, "scene.json"); json.dump(scene, open(sp, "w"))
for f in os.listdir(out):
    if f.startswith("rec.wav"): os.remove(os.path.join(out, f))
SR = 48000
E = Engine(); time.sleep(0.2)
E.cmd(cmd="open", rate=SR, buffer=128); E.cmd(cmd="project", path=sp)
E.cmd(cmd="play", beat=0); time.sleep(0.05); E.cmd(cmd="stop"); time.sleep(0.8)
def live(o):
    E.p.stdin.write(json.dumps(dict(cmd="live", **o)) + "\n"); E.p.stdin.flush()
live({"n": "pad", "t": "cc", "p": 64, "v": 1})          # the page's ccLive sends the pedal itself
for o in S[3]: live(o)
time.sleep(0.5)                                          # the key held 0.5 s, the key-up (step 4) sent nothing: the pedal holds
time.sleep(0.6)
for o in S[5]: live(o)                                   # pedal up: the held key-up now
live({"n": "pad", "t": "cc", "p": 64, "v": 0})
time.sleep(2.5)
st = E.cmd(cmd="status"); E.cmd(cmd="quit"); time.sleep(0.5)
check(st.get("live", {}).get("applied", 0) >= 4, "the engine applied the sent key and key-up", st.get("live"))
rec = wav_floats(REC) if os.path.exists(REC) else []
L = rec[0::2]
W = SR // 50
lev = [max(abs(x) for x in L[i:i + W]) if L[i:i + W] else 0 for i in range(0, len(L), W)]
q = next((i for i, v in enumerate(lev) if i > 10 and v == 0), None)
k = next((i for i in range(q or 0, len(lev)) if lev[i] > 0.001), None) if q is not None else None
check(k is not None, "the key sounds", {"window": k})
if k is not None:
    peak = max(lev[k:k + 50])
    check(0.01 < peak < 1.0, "at a sane level", {"peak": round(peak, 4)})
    held = lev[k + 30:k + 52]                            # 0.6 to 1.04 s after the key: past its key-up, the pedal still down
    check(held and min(held) > 0.001, "the pedal keeps it sounding past the key-up", {"min": min(held) if held else None})
    later = lev[k + 55 + 60:k + 55 + 90]                 # well after the pedal was lifted (about 1.1 s after the key)
    check(later and max(later) < 0.0005, "silent after the pedal is lifted", {"max": max(later) if later else None})
    s0 = k * W; seg = L[max(0, s0 - W):s0 + W]
    jump = max(abs(seg[i + 1] - seg[i]) for i in range(len(seg) - 1)) if len(seg) > 1 else 1
    check(jump < 0.25, "no click at the onset", {"maxStep": round(jump, 4)})
check(len(rec) > 0 and all(x == x and abs(x) <= 1 for x in rec), "no NaN or overload")
bad = [w for ok, w in results if not ok]
print("\n%d/%d checks passed" % (len(results) - len(bad), len(results)))
sys.exit(1 if bad else 0)
