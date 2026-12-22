"""Silent instruments and devices are not rendered until the next note (Instrument::restsExact, Processor::tailSleepSec).

    python3 tools/native-lab/nb_sleep_check.py build/albus [outdir]

A song of 40 tracks plays for 4 beats, is silent for a long time and plays again. Exported with and without sleep
(AL_REST_OFF=1): the sound is the same to under -120 dB, also right where the tracks wake; the one with sleep is quicker.
"""
import copy, json, os, struct, subprocess, sys, tempfile, resource

HERE = os.path.dirname(os.path.abspath(__file__))
albus = os.path.abspath(sys.argv[1]); out = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else tempfile.mkdtemp()); os.makedirs(out, exist_ok=True)
r = subprocess.run([sys.executable, os.path.join(HERE, "song_check.py"), albus, os.path.join(out, "song")], capture_output=True, text=True)
if r.returncode: raise SystemExit("song_check failed: " + r.stderr[-2000:])
base = json.load(open(os.path.join(out, "song", "song.json")))
ids = {n["id"] for n in base["nodes"]}
def ren(v, k):
    if isinstance(v, dict): return {(a + "_" + str(k) if a in ids else a): (ren(b, k) if a not in ("kind", "type", "inst") else b) for a, b in v.items()}
    if isinstance(v, list): return [ren(x, k) for x in v]
    return v + "_" + str(k) if isinstance(v, str) and v in ids else v
s = copy.deepcopy(base); s["nodes"] = []; s["inputs"] = {"@master": []}; N = 8
for k in range(N):
    for n in base["nodes"]:
        m = ren(n, k); c = m["clips"][0]
        m["clips"] = [dict(c, s=0, l=4), dict(copy.deepcopy(c), s=80, l=4)]; s["nodes"].append(m)
    for to, fr in base["inputs"].items():
        fr = ren(fr, k)
        if to == "@master":
            for f in fr: f["gain"] = f.get("gain", 1) / N
            s["inputs"]["@master"] += fr
        else: s["inputs"][to + "_" + str(k)] = fr
bpm = s.get("bpm", 120); s["frames"] = int(48000 * 60 / bpm * 88)
p = os.path.join(out, "gap.json"); json.dump(s, open(p, "w"))
def render(name, env):
    w = os.path.join(out, name + ".wav"); a = resource.getrusage(resource.RUSAGE_CHILDREN).ru_utime
    subprocess.run([albus, p, w], check=True, capture_output=True, env=dict(os.environ, **env)); t = resource.getrusage(resource.RUSAGE_CHILDREN).ru_utime - a
    b = open(w, "rb").read(); i = b.index(b"data"); n = int.from_bytes(b[i + 4:i + 8], "little"); return struct.unpack("<%df" % (n // 4), b[i + 8:i + 8 + n]), t
(a, ta), (b, tb) = render("sleep", {}), render("awake", {"AL_REST_OFF": "1"})
worst = max(abs(x - y) for x, y in zip(a, b)); back = int(48000 * 60 / bpm * 80) * 2
peak = max(abs(x) for x in a[back:])
res = [(len(a) == len(b) and worst < 1e-6, "the sound is the same with and without sleep", {"largest difference": worst}),
       (peak > 0.05, "the tracks play again after the silence", {"peak": round(peak, 3)}),
       (ta < 0.7 * tb, "sleep saves work", {"seconds with": round(ta, 2), "without": round(tb, 2)})]
for ok, what, extra in res: print(("ok   " if ok else "FAIL ") + what + "  " + json.dumps(extra))
sys.exit(0 if all(x[0] for x in res) else 1)
