"""Fractals drop (bars 145-192, 3:58-5:18) remade from its song map, rendered and scored in 421Thalamus (task RMK, 19 Dec 2026).

    python3 songmap.py "<Fractals.flac>" /tmp/fx --from-bar 145 --bars 48
    xvfb-run -a python3 examples/fractals_drop/remake.py /tmp/fx /tmp/fx/out

Steps: build tracks from the map (drum hits per 16th, bass notes, melodic stems' notes), pick each part's pitch octave
and level by native renders against its stem, mix by band energy (automix) against the original, score the native mix
render, then save the .421, the remake WAV and an A/B file (original drop, then the remake).
"""
import json, os, sys
import numpy as np, soundfile as sf
from scipy.signal import resample_poly

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../.."))
from native import NativeLab
from measure import compare, fmt, lufs
from fit import automix, mel_loss

REPO = os.path.abspath(os.path.join(HERE, "../../../.."))
ENG = os.environ.get("AL_ENGINE", "/tmp/nb/alengine")
ELEC = os.environ.get("AL_ELECTRON", "/tmp/el/node_modules/electron/dist/electron")
SR = 48000

mapdir, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
M = json.load(open(os.path.join(mapdir, "songmap.json")))
NB = M["bars"]; L = NB * 4
FB = M["from_bar"]


def load(p):
    x, sr = sf.read(p, always_2d=True); x = x.T.astype(np.float32)
    return resample_poly(x, SR, sr, axis=1).astype(np.float32) if sr != SR else x


ref = load(M["cut"])
stem = {k: load(os.path.join(M["stems_dir"], k + ".wav")) for k in ("drums", "bass", "vocals", "other", "guitar")}

# ---------- parts from the map
D = M["drums_db"]
def hits(name, thr, steps=range(16), need_peak=True):
    o = []
    for b in range(NB):
        r = D[name][b]
        for s in steps:
            v = r[s]; prev = r[s - 1] if s else -99
            if v > thr and (not need_peak or v > prev + 3):
                o.append({"p": 36 if name == "kick" else 60, "s": b * 4 + s * .25, "l": .25, "v": round(float(np.clip((v - thr) / 12 + .6, .5, 1)), 2)})
    return o

kick = hits("kick", -16, need_peak=True)
clap = hits("clap", -34, steps=(4, 12), need_peak=False)
hat = []
for b in range(NB):
    r = D["hat"][b]; med = np.median(r)
    for s in range(16):
        if r[s] > -45 and r[s] > med - 2 and s % 4 != 0:
            hat.append({"p": 60, "s": b * 4 + s * .25, "l": .1, "v": .9 if s % 4 == 2 else .55})


def notes(lst, shift=0, minv=0.2):
    return [{"p": int(p) + shift, "s": s, "l": l, "v": v} for s, l, p, v in lst if v >= minv]


def clip(nm, ns):
    return [{"start": 0, "len": L, "name": nm, "notes": ns}]


def plant(**k):
    b = dict(w1="sawtooth", w2="sawtooth", morph=0, uni=1, det=0, width=0, cut=4000, res=.5, fenv=0, a=.003, d=.2, s=.5, r=.1,
             lfo=.3, lamt=0, space=0, sub=0, noise=0, fm=0, ratio=2, gain=.5)
    b.update(k); return b

HP = lambda f, lp=None: {"type": "eq", "p": {"an": "off", "bands": [{"t": "highpass", "f": f, "q": .7, "on": True, "sl": 24}] + ([{"t": "lowpass", "f": lp, "q": .7, "on": True, "sl": 12}] if lp else [])}}
PUMP = lambda d, sh=45: {"type": "side", "p": {"depth": d, "shape": sh, "punch": 0, "sustain": 0, "sync": "1/4"}}
DLY = lambda mix, fb=33: {"type": "tdelay", "p": {"sync": "1/8 dotted", "feedback": fb, "mix": mix, "lowcut": 400, "highcut": 4000, "drive": 0, "wow": 0, "rate": .6, "width": 100, "ping": True}}
LEADP = plant(uni=3, det=5, width=35, cut=600, res=4, fenv=62, a=.001, d=.5, s=.75, r=.07, gain=.5)

BASS_SHIFT = int(os.environ.get("BASS_SHIFT", "0"))


KICK = dict(tune=33, start=2400, sweep=.045, bend=82, len=.17, tail=34, click=55, drive=12, ctype="snap", kt=False, gain=.9)
BASS = plant(cut=500, res=1.5, fenv=20, a=.001, d=.07, s=0, r=.03, gain=.6)


def recipe(shift=None):
    shift = shift or {}
    T = lambda name, preset, inst, ns, fx=None, pan=0, vol=.8, color="#4cc9f0": {"name": name, "preset": preset, "inst": inst, "vol": vol, "pan": pan, "color": color, "fx": fx or [], "clips": clip(name, ns)}
    return {"bpm": M["bpm"], "name": "Fractals drop remake", "sections": [{"name": "Drop", "start": 0, "len": L, "color": "#ff6b6b"}],
            "tracks": [
                T("Kick", "kick", KICK, kick, color="#ff6b6b"),
                T("Bass", "plant", BASS, notes(M["bass"], shift.get("Bass", BASS_SHIFT)), fx=[HP(30), PUMP(100, 24)], color="#4c8dff"),
                T("Clap", "zclap", dict(bursts=5, spread=12, bd=6, tail=.2, freq=1500, q=1.6, room=35, drive=18, gain=.8), clap, color="#f5c84c"),
                T("Hat", "zhat", dict(pitch=9, tone=9500, hp=7800, noise=22, dec=.04, drive=12, gain=.7), hat, pan=-.1, color="#3ecf8e"),
                T("Lead", "plant", dict(LEADP, width=100), notes(M["notes"].get("vocals", []), shift.get("Lead", 0)), fx=[HP(250), DLY(30), PUMP(35, 40)], color="#4cc9f0"),
                T("Synth", "plant", plant(w1="square", w2="sawtooth", morph=.4, cut=1800, res=3, fenv=50, a=.001, d=.09, s=.1, r=.05, uni=2, det=8, width=90, gain=.5),
                  notes(M["notes"].get("other", []), shift.get("Synth", 0)), fx=[HP(300), DLY(20), PUMP(35, 40)], pan=.2, color="#9be564"),
                T("Stab", "plant", dict(LEADP, w2="square", morph=.35), notes(M["notes"].get("guitar", []), shift.get("Stab", 0)), fx=[HP(250), DLY(18)], pan=-.2, color="#ffd166"),
            ],
            "mfx": [{"type": "comp", "p": {"threshold": -12, "ratio": 1.5, "attack": 30, "release": 120, "makeup": 0}},
                    {"type": "clip", "p": {"gain": 6.0, "thr": -4, "ceil": -1.0, "shape": "tanh", "os": "4x", "bias": 0, "mix": 100, "out": 0}}]}


STEM_OF = {"Kick": "drums", "Clap": "drums", "Hat": "drums", "Bass": "bass", "Lead": "vocals", "Synth": "other", "Stab": "guitar"}
al = NativeLab(REPO, ENG, ELEC).start()
print("app", al.version, flush=True)
log = []
try:
    # 0. kick and bass sound: small grids through native renders, against the drum stem's low end / the bass stem
    import itertools
    from measure import band_env
    from fit import mel_loss as ML
    def beat_avg(x, lo, hi):
        e = band_env(x, SR, lo, hi); P = 60 / M["bpm"] * SR / 128
        return np.mean([e[int(k * P):int(k * P) + int(P)] for k in range(15)], 0)
    def kloss():
        al.build(recipe()); x, _ = al.render_native(0, 16, sr=SR, only="Kick")
        a, b = beat_avg(stem["drums"][:, :x.shape[1]], 35, 160), beat_avg(x, 35, 160)
        return float(np.mean(np.abs(a / a.max() - b / b.max()))) + .02 * ML(x, stem["drums"][:, :x.shape[1]], SR, level_free=True)
    best = None
    for sw, st, tu, ln in itertools.product((.012, .02, .03, .045), (900, 1600, 2400), (30, 33, 36), (.14, .2, .26)):
        KICK.update(sweep=sw, start=st, tune=tu, len=ln); l = kloss()
        if best is None or l < best[0]: best = (l, dict(KICK))
    KICK.update(best[1]); print("kick", {k: KICK[k] for k in ("sweep", "start", "tune", "len")}, round(best[0], 3), flush=True)
    def bloss(sh):
        al.build(recipe({"Bass": sh})); x, _ = al.render_native(0, 16, sr=SR, only="Bass")
        t = stem["bass"][:, :x.shape[1]]
        return ML(x, t, SR, level_free=True) + 4 * (1 - np.corrcoef(beat_avg(x, 35, 250), beat_avg(t, 35, 250))[0, 1])
    best = None
    for cut, fe, dd, sh in itertools.product((250, 500, 900), (10, 25, 45), (.05, .08, .12), (0, 12, -1, 11)):
        BASS.update(cut=cut, fenv=fe, d=dd); l = bloss(sh)
        if best is None or l < best[0]: best = (l, dict(BASS), sh)
    BASS.update(best[1]); BSH = best[2]; print("bass", {k: BASS[k] for k in ("cut", "fenv", "d")}, "shift", BSH, round(best[0], 3), flush=True)
    # 1. octave of each pitched part: render natively, keep the shift whose spectrum is closest to its stem
    shift = {"Bass": BSH}
    for part, cands in (("Lead", (0, -12, 12)), ("Synth", (0, -12, 12)), ("Stab", (0, -12, 12))):
        best = None
        for c in cands:
            al.build(recipe(dict(shift, **{part: c})))
            x, _ = al.render_native(0, 32, sr=SR, only=part)
            tgt = stem[STEM_OF[part]][:, :x.shape[1]]
            loss = mel_loss(x[:, :tgt.shape[1]], tgt, SR, level_free=True)
            print(f"  {part} shift {c:+d}: {loss:.2f}", flush=True)
            if best is None or loss < best[0]: best = (loss, c)
        shift[part] = best[1]
    print("shifts", shift, flush=True)
    R = recipe(shift); al.build(R)
    # 2. every track alone, natively, then band-energy mix against the original
    rend = {}
    for t in R["tracks"]:
        x, _ = al.render_native(0, L, sr=SR, only=t["name"])
        rend[t["name"]] = x
    n = min(ref.shape[1], *(v.shape[1] for v in rend.values()))
    bands = [(30, 60), (60, 120), (120, 250), (250, 500), (500, 1000), (1000, 2000), (2000, 4000), (4000, 8000), (8000, 16000)]
    g = automix({k: v[:, :n] for k, v in rend.items()}, ref[:, :n], SR, bands, frame_s=60 / M["bpm"])
    print("gains", {k: round(v, 2) for k, v in g.items()}, flush=True)
    for t in R["tracks"]:
        t["vol"] = round(float(np.clip(t["vol"] * g[t["name"]], 0, 2)), 3)
    al.build(R)
    # 3. the native mix; master level matched to the original's loudness by the master clipper's input gain
    mix, _ = al.render_native(0, L, sr=SR)
    n = min(ref.shape[1], mix.shape[1])
    for _ in range(4):
        d = lufs(ref[:, :n], SR) - lufs(mix[:, :n], SR)
        if abs(d) < .3: break
        R["mfx"][1]["p"]["gain"] = round(float(np.clip(R["mfx"][1]["p"]["gain"] + d, -12, 24)), 1)
        al.build(R)
        mix, _ = al.render_native(0, L, sr=SR); n = min(ref.shape[1], mix.shape[1])
    c = compare(ref[:, :n], mix[:, :n], SR)
    print(fmt(c, "drop (native)"), flush=True)
    per = []
    for b in range(0, NB, 8):
        a, e = int(b * 4 * 60 / M["bpm"] * SR), int((b + 8) * 4 * 60 / M["bpm"] * SR)
        cc = compare(ref[:, a:e], mix[:, a:e], SR); per.append({"bars": f"{FB + b}-{FB + b + 7}", "score": cc["score"]})
        print(fmt(cc, f"bars {FB + b}-{FB + b + 7}"), flush=True)
    sf.write(os.path.join(out, "remake.wav"), mix.T, SR, subtype="FLOAT")
    gap = np.zeros((2, SR), np.float32)
    sf.write(os.path.join(out, "ab.wav"), np.concatenate([ref[:, :n], gap, mix[:, :n]], 1).T, SR, subtype="PCM_24")
    al.save(os.path.join(out, "Fractals drop remake.421"))
    json.dump({"score": c["score"], "compare": c, "per8": per, "shift": shift, "gains": g, "skipped": al.skipped,
               "recipe": R}, open(os.path.join(out, "report.json"), "w"), indent=1)
    print("skipped by the engine:", al.skipped)
finally:
    al.stop()
