"""Fractals drop (bars 145-192), remake 5 (task RMK5, 20 Dec 2026): remake 4 with a more acid main synth.

    xvfb-run -a python3 examples/fractals_drop/rebuild5.py "<0002 - Electric Universe - Fractals.flac>" OUT

Ilja on remake 4: "very good, 8 out of 10", "the main acid synth should sound a little bit more acid". Kick, bass, hats,
clap and the way levels are set stay as in rebuild4.py (read its header and docs/remake/fractals-drop-list.md first).
What changed:
  - The riff (bars 149-192) is played by the Acid instrument (the 303-style line: diode ladder, accent, slide) in place
    of three Psy Bass voices: an accent on the "and" of beats 1 and 3 (the filter sweep the song has there), the G3
    note tied into the next A1 so the pitch slides down (the song's partials glide there), more resonance and drive.
  - The stab of bars 145-148 and of the second riff keeps its Psy Bass voice, with more resonance.
  - Echo and room are wetter and the hats sit left and right with a little room, for the haze between the notes and the
    width the song has.
  - Break fill: the long low note in bar 168. (Tom hits for bar 160 were tried with ztom and left out: too long and low.)
"""
import json, os, sys
import numpy as np, soundfile as sf
from scipy.signal import resample_poly, butter, sosfiltfilt, hilbert

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../.."))
from native import NativeLab
from measure import lufs

REPO = os.path.abspath(os.path.join(HERE, "../../../.."))
ENG = os.environ.get("AL_ENGINE", "/tmp/nb/alengine")
ELEC = os.environ.get("AL_ELECTRON", "/tmp/el/node_modules/electron/dist/electron")
SR, BPM, NB, FIRST = 48000, 145, 48, 145
SPB = 60 / BPM * SR
T0 = -0.0004 * SR                      # the song's first downbeat (docs/remake/method.md)
L = NB * 4
src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)


# ---------- the song, cut on its grid
def load(p):
    x, sr = sf.read(p, always_2d=True); x = x.T.astype(np.float32)
    return resample_poly(x, SR, sr, axis=1).astype(np.float32) if sr != SR else x


def sos(lo, hi, o=4):
    if lo <= 0: return butter(o, hi, "low", fs=SR, output="sos")
    if hi >= SR / 2: return butter(o, lo, "high", fs=SR, output="sos")
    return butter(o, [lo, hi], "band", fs=SR, output="sos")


def cut(x, bar, beats=4.0, sh=0.0):
    """`beats` beats from the start of song bar `bar` (1-based), read between samples."""
    s = T0 + (bar - 1) * 4 * SPB + sh; i = int(np.floor(s)); f = s - i; n = int(round(beats * SPB))
    seg = x[..., i:i + n + 1]
    return seg[..., :-1] * (1 - f) + seg[..., 1:] * f


song = load(src)
drop = np.concatenate([cut(song, FIRST + b) for b in range(NB)], 1)
BARN = drop.shape[1] // NB
bare = np.mean([cut(song, b) for b in range(33, 39)], 0)          # kick and bass alone
beat = np.mean([bare.mean(0)[int(k * SPB):int(k * SPB) + int(SPB)] for k in range(4)], 0)


def residual():
    """Each drop bar minus the bare loop, at the shift (within 3 samples) where the low end cancels best."""
    lo = sos(30, 120); res = []
    for b in range(NB):
        best = (1e9, 0)
        for sh in np.arange(-3, 3.01, .5):
            e = float((sosfiltfilt(lo, cut(song, FIRST + b, sh=sh).mean(0) - bare.mean(0)) ** 2).mean())
            if e < best[0]: best = (e, sh)
        res.append(cut(song, FIRST + b, sh=best[1]) - bare)
    return np.concatenate(res, 1)


rest = residual()


def energy(x, bars, slots, lo, hi):
    """Mean band energy of x (bars laid end to end from bar 0) in the given beat slots of the given bars."""
    m = x.mean(0) if x.ndim == 2 else x
    e = sosfiltfilt(sos(lo, hi), m) ** 2
    v = [e[int(b * 4 * SPB + a * SPB):int(b * 4 * SPB + z * SPB)].mean() for b in bars for a, z in slots]
    return float(np.mean(v))


# ---------- the kick: pitch and level curves of the loop's averaged beat, straight into the Kick designer
def hz2m(f): return 69 + 12 * np.log2(f / 440)


def kick_curve(seg):
    """Pitch (Hz) at fixed times: zero crossings to 60 ms, then the phase of the 30-95 Hz band."""
    y = sosfiltfilt(sos(0, 900), seg); z = np.where(np.diff(np.signbit(y)))[0]
    tz, fz = (z[1:] + z[:-1]) / 2 / SR, SR / (2 * np.diff(z))
    h = sosfiltfilt(sos(30, 95, 6), np.tile(seg, 3)); ph = np.unwrap(np.angle(hilbert(h)))[len(seg):2 * len(seg)]
    fh = np.diff(ph) / 2 / np.pi * SR
    ts = np.concatenate([np.arange(.004, .06, .004), np.arange(.06, .171, .01)]); o = []
    for a in ts:
        if a < .06:
            s = (tz >= a - .003) & (tz <= a + .003); o.append(np.median(fz[s]) if s.any() else np.nan)
        else: o.append(np.median(fh[int((a - .004) * SR):int((a + .004) * SR)]))
    return ts, np.array(o)


def env_db(seg, lo=20, hi=1000, ms=2.5):
    e = np.abs(hilbert(sosfiltfilt(sos(lo, hi), seg))); k = int(ms * SR / 1000)
    return 20 * np.log10(np.sqrt(np.convolve(e ** 2, np.ones(k) / k, "same"))[::k] + 1e-9)


def kick_inst():
    ts, f = kick_curve(beat); fend = float(np.median(f[(ts >= .12) & (ts <= .16)]))
    pc = [[0.0, round(float(12 * np.log2(1500 / fend)), 2)]]
    for a, v in zip(ts, f):
        if np.isnan(v) or a > .125: continue
        pc.append([round(float(a), 4), round(float(min(pc[-1][1], max(0, 12 * np.log2(v / fend)))), 2)])
    pc += [[.13, 0.0], [.3, 0.0]]
    e = env_db(beat); ln = .19; e = e - np.max(e[int(.03 / .0025):int(.16 / .0025)]); ac = []
    for q in np.linspace(0, 1, 25):
        ac.append([round(float(q), 3), round(float(np.clip(10 ** (e[int(q * ln / .0025)] / 20), 0, 1.0)), 3)])
    ac[0][1] = 1.0; ac[-1][1] = 0.0
    return dict(tune=round(float(hz2m(fend)), 2), start=1500, sweep=.06, bend=60, len=ln, tail=40, click=20, drive=10,
                ctype="tick", kt=False, gain=.9, pc=pc, ac=ac)


# ---------- the bass: Psy Bass as a plain saw, the filter fitted to the song's second note of the beat
# (CMA-ES, 360 native renders, loss = harmonics 1..40 in five slices of the note, level-free; 2.6 dB mean error)
BASS = dict(ft="24", rt=True, so=0, oc=0, cut=362, res=6.4, fe=4.25, fd=.09, fc=30.5, fs=.127, ad=1.05, ar=.008, tk=0, gt=95,
            mix=0, sub=0, drv=1, sat=1.8, kt=0, lc=25, ph=0, fa=.0001, aa=.0005, ac=60, vc=0, vl=100, acc=0, ld=7.7, bl=0,
            bt=.02, lv=0, go=0, **{"as": .01})
BASS_SHELF = (4.3, 225)                # a low shelf after it (dB, Hz)
BLEN = .234                            # note length in beats; the first note of the beat is quieter (P['v1'], fitted)


# ---------- the acid line: four resonant saw voices on A1, each with its own filter place
def acid(cut_hz, res, fe=0.0, fd=.2, fs=0.0):
    return dict(ft="24", rt=False, so=0, oc=0, cut=cut_hz, res=res, fe=fe, fd=fd, fc=35, fs=fs, ad=2, ar=.03, tk=0, gt=95, mix=0,
                sub=0, drv=0, sat=15, kt=0, lc=60, ph=0, fa=.001, aa=.003, ac=60, vc=0, vl=100, acc=0, ld=20, bl=0, bt=.02,
                lv=0, go=0, **{"as": 1})


ACID = {"Acid stab": acid(730, 80)}
# the riff: the Acid instrument. A note opens the filter by Env mod and lets it fall; an accent (velocity over .88)
# opens it further, rings more and falls slower; a note that starts while the one before still sounds slides to it.
ACID303 = dict(wave="saw", cut=300, res=20, env=17, dec=.2, acc=85, slide=.12, dist=50, gain=.35, ad=62, trk=0, sa=0, sub=0)
HAT = dict(gain=.7, kt=0, pitch=12, tone=9000, hp=5000, noise=35, dec=.06, drive=25, vt=0, rr=0)
OHAT = dict(gain=.7, kt=0, pitch=10, tone=10000, hp=3500, noise=30, dec=.1, drive=15, vt=0, rr=0)
CLAP = dict(gain=.8, kt=0, bursts=2, spread=6, bd=3, tail=.25, freq=1500, q=.8, room=0, drive=30, vt=0, rr=0)
CRASH = dict(gain=.7, kt=0, pitch=6, tone=7000, hp=4500, noise=30, dec=1.2, drive=10, vt=0, rr=0)


# ---------- the notes, bar by bar (b = 0 is song bar 145)
def notes(P):
    V1 = P["v1"]
    N = {k: [] for k in ("Kick", "Bass", "Kick filtered", "Bass filtered", "Acid stab", "Acid",
                         "Closed hat", "Open hat", "Clap", "Crash")}
    add = lambda nm, p, s, l, v: v > .02 and N[nm].append({"p": p, "s": round(s, 4), "l": l, "v": round(min(v, 1.0), 3)})
    for b in range(NB):
        o = b * 4
        # kick and bass
        if b == 15:                                   # bar 160: one soft kick, then no low end
            add("Kick", 36, o, .25, .35)
        elif b == 23:                                 # bar 168: a kick on every 16th that fades, a short roll at the end
            for k in range(9): add("Kick", 36, o + k * .25, .25, 10 ** (-(1 + 1.25 * k) / 20))
            for k, v in enumerate((.15, .25, .5, .6)): add("Kick", 36, o + 3.5 + k * .125, .125, v)
            add("Bass", 33, o + 2.25, 1.2, .45)       # the long low note under the fill
        elif b == 31:                                 # bar 176: nothing, then a kick roll that rises from beat 3
            for k in range(8): add("Kick", 36, o + 2 + k * .25, .25, 10 ** ((-13 + 10 * k / 7) / 20))
        elif b == 47:                                 # bar 192: the loop through a high-pass
            for k in range(4):
                add("Kick filtered", 36, o + k, .25, 1)
                for st in (1, 2, 3): add("Bass filtered", 33, o + k + st * .25, BLEN, V1 if st == 1 else 1)
        else:
            kv = (1, .9, .63, .28) if b == 46 else (1, 1, 1, 1)        # bar 191: the low end thins out
            bv = (1, .6, .35, .15) if b == 46 else (1, 1, 1, 1)
            for k in range(4):
                add("Kick", 36, o + k, .25, kv[k])
                for st in (1, 2, 3):
                    add("Bass", 33, o + k + st * .25, BLEN, (V1 if st == 1 else 1) * bv[k])
        # the acid line (velocity 1 = accent; the G3 at 1.25 is tied into the A1 at 1.5, so the pitch slides down)
        if b < 4:                                     # bars 145-148: the stab on the "and" of beats 1 and 3
            for h in (0, 2): add("Acid stab", 33, o + h + .5, .55, 1)
            if b == 3:
                for h in (0, 2): add("Acid", 33, o + h, .45, .45)
        elif b < 32:                                  # bars 149-176: the two-beat riff
            for h in (0, 2):
                add("Acid", 33, o + h, .45, .6 if b < 16 else .87)
                add("Acid", 33, o + h + .5, .62, 1)
                add("Acid", 55, o + h + 1.25, .3, .87)
                add("Acid", 33, o + h + 1.5, .45, .87)
        else:                                         # bars 177-192: the second riff
            add("Acid", 33, o, .45, .87); add("Acid stab", 33, o + .5, .55, 1); add("Acid", 33, o + 1.75, .45, .87)
            add("Acid stab", 33, o + 2.5, .5, 1); add("Acid", 33, o + 3, .3, 1)
            if b >= 40:
                add("Acid", 33, o + 1, .45, 1); add("Acid", 33, o + 2.25, .22, .8)
        # hats and clap come in at bar 149; the open hat is 6 dB louder from bar 161
        if b >= 4:
            for k in range(4):
                add("Open hat", 60, o + k + .5, .2, 1 if b >= 16 else .53)
                for st, v in ((0, .85), (1, .7), (3, 1)): add("Closed hat", 60, o + k + st * .25, .1, v * (1 if b >= 16 else .6))
                if k in (1, 3): add("Clap", 60, o + k, .25, 1)
        if b in (4, 16, 24, 32, 40): add("Crash", 60, o, 2, 1)
    return N


COL = {"Kick": "#ff6b6b", "Bass": "#4c8dff", "Acid": "#b48cff", "hat": "#3ecf8e", "Clap": "#f5c84c", "Crash": "#ffd166"}
HP = lambda f, sl=24: {"type": "eq", "p": {"an": "off", "bands": [{"t": "highpass", "f": f, "q": .7, "on": True, "sl": sl}]}}
SHELF = {"type": "eq", "p": {"an": "off", "bands": [{"t": "lowshelf", "f": BASS_SHELF[1], "g": BASS_SHELF[0], "q": .7, "on": True}]}}


ECHO = {"type": "delay", "p": {"time": round(.75 * 60 / BPM, 4), "feedback": 45, "mix": 30, "width": 90, "lowcut": 300, "highcut": 5000}}   # dotted 8th
ROOM = {"type": "reverb", "p": {"decay": 2.2, "predelay": 10, "damp": 7000, "lowcut": 250, "mix": 34}}
AIR = {"type": "reverb", "p": {"decay": 1.2, "predelay": 5, "damp": 9000, "lowcut": 800, "mix": 20}}


def recipe(P):
    N = notes(P); K = P["kick"]
    T = lambda nm, preset, inst, fx=None, pan=0, col="#4cc9f0": {
        "name": nm, "preset": preset, "inst": inst, "vol": round(P["vol"][nm], 4), "pan": pan, "color": col, "fx": fx or [],
        "clips": [{"start": 0, "len": L, "name": nm, "notes": N[nm]}]}
    tr = [T("Kick", "kick", K, col=COL["Kick"]), T("Bass", "psyb", BASS, [SHELF], col=COL["Bass"]),
          T("Kick filtered", "kick", K, [HP(230)], col=COL["Kick"]), T("Bass filtered", "psyb", BASS, [HP(230)], col=COL["Bass"])]
    tr.append(T("Acid stab", "psyb", ACID["Acid stab"], [HP(220), ECHO, ROOM], -.4, COL["Acid"]))
    tr.append(T("Acid", "acid", ACID303, [HP(200), ECHO, ROOM], .4, COL["Acid"]))
    tr += [T("Closed hat", "zhat", HAT, [AIR], .5, COL["hat"]), T("Open hat", "zhat", OHAT, [AIR], -.5, COL["hat"]),
           T("Clap", "zclap", CLAP, [ROOM], col=COL["Clap"]), T("Crash", "zhat", CRASH, [AIR], col=COL["Crash"])]
    return {"bpm": BPM, "name": "Fractals drop remake 5", "sections": [{"name": "Drop", "start": 0, "len": L, "color": "#ff6b6b"}],
            "tracks": tr, "mfx": [{"type": "clip", "p": {"gain": P["drive"], "thr": -6, "ceil": -0.3, "shape": "tanh"}}]}


# ---------- levels from the song: (track, bars to render, source, bars of the source, slots in beats, band)
BEATS = lambda a, z: [(k + a, k + z) for k in range(4)]
HALF = lambda a, z: [(a, z), (2 + a, 2 + z)]
MID = list(range(16, 22))                                 # bars 161-166: the riff, the hats at full level
CAL = [("Kick", [16, 17], "bare", [0], BEATS(.05, .2), (30, 150)),
       ("Bass", [16, 17], "bare", [0], BEATS(.52, .98), (30, 300)),
       ("Acid stab", [0, 1], "rest", [0, 1], HALF(.55, 1.0), (180, 2500)),
       ("Acid", [16, 17], "rest", MID, HALF(.55, 1.0), (180, 2500)),
       ("Open hat", [17, 18], "rest", MID, BEATS(.5, .75), (7000, 16000)),
       ("Closed hat", [17, 18], "rest", MID, BEATS(.25, .5), (7000, 16000))]

TRIM = {"Acid": 10 ** (2 / 10)}                           # the accent 2 dB over its slot, so the plain notes (4 dB under an accent in the instrument) sit 2 dB under theirs
HEAD = 10 ** (-12 / 10)                                   # every level is set 12 dB under the song's; the master brings it back
P = {"kick": kick_inst(), "drive": 0, "v1": .25, "pc0": 1500,
     "vol": {k: .5 for k in ("Kick", "Bass", "Kick filtered", "Bass filtered", "Acid stab", "Acid",
                             "Closed hat", "Open hat", "Clap", "Crash")}}
al = NativeLab(REPO, ENG, ELEC).start()
print("app", al.version, flush=True)
report = {"app": al.version, "levels": {}}
try:
    def solo(name, bars):
        x, _ = al.render_native(bars[0] * 4, (bars[-1] + 1) * 4, sr=SR, only=name)
        return x

    SRC = {"bare": bare, "rest": rest}
    cells = lambda x, bars, C: np.array([10 * np.log10(energy(x, bars, sl, lo, hi) + 1e-9) for sl, (lo, hi) in C])

    def levels(tag):
        al.build(recipe(P))
        for name, bars, s, sbars, slots, band in CAL:
            have = energy(solo(name, bars), range(len(bars)), slots, *band)
            want = energy(SRC[s], sbars, slots, *band) * HEAD * TRIM.get(name, 1)
            d = 10 * np.log10(want / max(have, 1e-14))
            P["vol"][name] = float(np.clip(P["vol"][name] * 10 ** (d / 20), .005, 1.5))
            report["levels"][name] = {"vol": round(P["vol"][name], 4)}
            print(f"  level {tag} {name}: {d:+.1f} dB -> fader {P['vol'][name]:.3f}", flush=True)
        al.build(recipe(P))      # the clap and the crash are what their slot has above the slot without them
        for name, bars, slot, base, band, sb in (("Clap", [17], (1.0, 1.2), (0.0, .2), (3000, 7000), MID),
                                                 ("Crash", [16], (0.0, .5), None, (7000, 16000), [16, 24, 32])):
            want = (energy(rest, sb, [slot], *band) - energy(rest, MID if base is None else sb, [base or slot], *band)) * HEAD
            have = energy(solo(name, bars), [0], [slot], *band)
            d = 10 * np.log10(max(want, 1e-9) / max(have, 1e-14))
            P["vol"][name] = float(np.clip(P["vol"][name] * 10 ** (d / 20), .005, 1.5))
            print(f"  level {tag} {name}: {d:+.1f} dB -> fader {P['vol'][name]:.3f}", flush=True)
        P["vol"]["Kick filtered"], P["vol"]["Bass filtered"] = P["vol"]["Kick"] * .8, P["vol"]["Bass"] * .8
        # the riff's other notes against their own slots (the accent slot sets the fader)
        x = solo("Acid", [16, 17])
        for nm, sl in (("held .0", HALF(.05, .42)), ("G3 1.25", HALF(1.27, 1.47)), ("slide 1.5", HALF(1.55, 1.95))):
            d = 10 * np.log10(energy(x, [0, 1], sl, 180, 2500) / (energy(rest, MID, sl, 180, 2500) * HEAD))
            print(f"    riff note {nm}: remake {d:+.1f} dB against the song", flush=True)

    def search(tag, get, put, space, loss, rounds=2):
        best = loss(); print(f"  {tag} start {best:.2f}", flush=True)
        for _ in range(rounds):
            for k, cands in space.items():
                keep = get(k)
                for c in cands:
                    if c == keep: continue
                    put(k, c); l = loss()
                    if l < best - 1e-3: best, keep = l, c
                put(k, keep)
        print(f"  {tag} {best:.2f}", {k: get(k) for k in space}, flush=True)
        return best

    levels("pass 1")
    # the kick's click and where its sweep starts: kick + bass together against the bare loop, the first 50 ms of the
    # beat in three bands and the gap after it
    KB = [(BEATS(0, .12), bd) for bd in ((120, 400), (400, 3000), (3000, 12000))] + [(BEATS(.12, .25), (400, 3000))]
    kb_t = np.maximum(cells(bare, [0], KB) + 10 * np.log10(HEAD), -75)

    def kb_loss():
        al.build(recipe(P)); x, _ = al.render_native(64, 72, sr=SR, tracks=["Kick", "Bass"])
        return float(np.mean(np.abs(np.maximum(cells(x, [0, 1], KB), -75) - kb_t)))

    def kb_put(k, v):
        if k == "pc0": P["pc0"] = v; P["kick"]["pc"][0][1] = round(float(12 * np.log2(v / 440 * 2 ** ((69 - P["kick"]["tune"]) / 12))), 2)
        else: P["kick"][k] = v
    kb_get = lambda k: P["pc0"] if k == "pc0" else P["kick"][k]
    P["kick"].update(drive=0, ctype="tick"); kb_put("pc0", 1500)
    report["kick_onset_db"] = search("kick onset", kb_get, kb_put, {"ctype": ["tick", "snap", "knock", "zap", "off"],
                                                                    "click": [0, 5, 10, 20, 35], "pc0": [700, 1000, 1500, 2500]}, kb_loss)
    x, _ = al.render_native(64, 72, sr=SR, tracks=["Kick", "Bass"])
    print("  kick onset cells, song / remake:", np.round(kb_t, 1).tolist(), np.round(cells(x, [0, 1], KB), 1).tolist(), flush=True)
    levels("pass 2")

    # the master: a soft clipper brings the mix up to the song's loudness (the song itself is clipped hard: crest 6.8 dB)
    ref_l = lufs(drop, SR); P["drive"] = 12.0
    for it in range(4):
        al.build(recipe(P)); mix, _ = al.render_native(0, L, sr=SR)
        n = min(mix.shape[1], drop.shape[1]); mix = mix[:, :n]
        d = ref_l - lufs(mix, SR)
        print(f"  master pass {it}: LUFS {lufs(mix, SR):.2f} (song {ref_l:.2f}), clipper gain {P['drive']}", flush=True)
        if abs(d) < .3: break
        P["drive"] = round(float(np.clip(P["drive"] + 1.5 * d, 0, 24)), 2)
    print("skipped by the engine:", al.skipped, flush=True)

    # ---------- checks against the song, in numbers
    crest = lambda x: 20 * np.log10(np.abs(x).max() / np.sqrt(np.mean(x ** 2)))
    side = lambda x: round(float(10 * np.log10(((x[0] - x[1]) ** 2).mean() / ((x[0] + x[1]) ** 2).mean())), 1)
    report["side_under_mid_db"] = [side(mix), side(drop[:, :n])]; print("side under mid (dB), remake / song:", report["side_under_mid_db"], flush=True)
    report.update(lufs=[round(float(lufs(mix, SR)), 2), round(float(ref_l), 2)], crest=[round(float(crest(mix)), 2), round(float(crest(drop[:, :n])), 2)],
                  clipper_gain=P["drive"], v1=P["v1"], kick=P["kick"], skipped=al.skipped)
    BANDS = {"30-120": (30, 120), "120-400": (120, 400), "400-3000": (400, 3000), "6000-16000": (6000, 16000)}
    print("level per 16th of the beat (dB), song / remake:")
    report["steps"] = {}
    for sec, bars in (("145-146", [0, 1]), ("149-158", range(4, 14)), ("161-166", range(16, 22)), ("177-188", range(32, 44))):
        for bn, (lo, hi) in BANDS.items():
            row = [[round(float(10 * np.log10(energy(x, bars, [(k + st / 4, k + st / 4 + .25) for k in range(4)], lo, hi) + 1e-12)), 1)
                    for st in range(4)] for x in (drop, mix)]
            report["steps"][f"{sec} {bn}"] = row
            print(f"  bars {sec} {bn:>10} Hz: {row[0]} / {row[1]}", flush=True)
    kb = np.mean([mix.mean(0)[int((16 * 4 + k) * SPB):int((16 * 4 + k) * SPB) + int(SPB)] for k in range(4)], 0)
    ts, fs_ = kick_curve(beat); _, fr = kick_curve(kb)
    report["kick_pitch_hz"] = {"t_ms": (ts * 1000).round().tolist(), "song": np.round(fs_, 1).tolist(), "remake": np.round(fr, 1).tolist()}
    try:
        from listen import listen
        Ls = listen(drop[:, :n], mix, SR, BPM)
        report["listen"] = {"score": round(float(Ls["score"]), 1), "fails": Ls.get("fails", [])}
        print("listen.py (not trusted on its own):", report["listen"], flush=True)
    except Exception as e:
        print("listen.py did not run:", e)

    sf.write(os.path.join(out, "Fractals drop remake 5 (421Thalamus render).flac"), mix.T, SR, subtype="PCM_24")
    al.save(os.path.join(out, "Fractals drop remake 5.421"))
    json.dump(report, open(os.path.join(out, "report.json"), "w"), indent=1, default=float)
    json.dump(recipe(P), open(os.path.join(out, "recipe.json"), "w"))
    np.save(os.path.join(out, "mix.npy"), mix)
finally:
    al.stop()
