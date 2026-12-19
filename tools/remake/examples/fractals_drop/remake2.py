"""Fractals drop (bars 145-192), remake 2: built by docs/remake/method.md, rendered and scored in 421Thalamus (task RMK3).

    xvfb-run -a python3 examples/fractals_drop/remake2.py "<drop on corrected grid (bars 145-192).flac>" OUT [--refit]

The drop is a one-bar loop (kick, two bass notes, hats, clap) that carries 95 % of the energy. So the loop is built
first, each sound from numbers measured on the song's own averaged beat, and checked by native renders:
  1 kick     the pitch curve (zero crossings) and level curve of the averaged beat go straight into the Kick designer's
             drawn curves (pc, ac); a few knobs (drive, click) are then fitted by native renders.
  2 bass     Psy Bass on A1, two notes per beat on the 3rd and 4th 16th, its tone fitted (cutoff, opening, blip, drive)
             against the averaged beat's 200-414 ms window by native renders.
  3 hats, clap: open hat on the offbeats, closed hats on the other 16ths, clap on 2 and 4 with its second hit;
             levels fitted per window and band.
  4 breaks   bars 160, 168, 176, 191-192 and the crashes after them, from the measured low-band levels per 16th.
  4b followers: what does not repeat (effects, the layer that grows) is not transcribed: a held chord on A in 300-1500 Hz
             at the measured level, and noise hits in 1500-14000 Hz whose velocity follows the loop split's rest per 16th.
  4c sections: the hats' level per bar follows the song's 5-14 kHz band (they come in at bar 149, louder after 160).
  5 master   an EQ to the song's long-term balance (at most 6 dB a band), a limiter of at most 3 dB, then the faders.
Result (19 Dec 2026, app 1.758): listen.py 66.7 (remake 1: 4; the song's own drum and bass stems: 80); Ilja heard 1-2/10, the bass
not psytrance. Remake 3: the bass starts from the Psy Bass preset and is fitted on the note's band levels in 5 ms slices
(level-free, pitch fixed), listen.py 63.8. Still failing:
the pattern inside the bars in 300-2000 Hz (the song's rolling mid layer is followed by level, not transcribed).
Engine note: a clip volume envelope (clip env "vol") on an instrument clip did not change the 421Thalamus render in
these headless renders, so every level that moves here moves by note velocity.
Fitted values are kept in OUT/fit.json, so a rerun only renders; --refit fits again.
"""
import json, os, sys
import numpy as np, soundfile as sf
from scipy.signal import resample_poly, butter, sosfiltfilt, hilbert

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../.."))
from native import NativeLab
from listen import listen, fmt
from measure import lufs

REPO = os.path.abspath(os.path.join(HERE, "../../../.."))
ENG = os.environ.get("AL_ENGINE", "/tmp/nb/alengine")
ELEC = os.environ.get("AL_ELECTRON", "/tmp/el/node_modules/electron/dist/electron")
SR, BPM, NB, FB = 48000, 145, 48, 145
SPB = 60 / BPM * SR
src, out = sys.argv[1], sys.argv[2]
REFIT = "--refit" in sys.argv
os.makedirs(out, exist_ok=True)
FIT = os.path.join(out, "fit.json")
fit = {} if REFIT or not os.path.exists(FIT) else json.load(open(FIT))


def load(p):
    x, sr = sf.read(p, always_2d=True); x = x.T.astype(np.float32)
    return resample_poly(x, SR, sr, axis=1).astype(np.float32) if sr != SR else x


ref = load(src)
L = NB * 4


# ---------- measuring a beat
def sos(lo, hi):
    if lo <= 0: return butter(4, hi, "low", fs=SR, output="sos")
    if hi >= SR / 2: return butter(4, lo, "high", fs=SR, output="sos")
    return butter(4, [lo, hi], "band", fs=SR, output="sos")


def beat_avg(x, beats=(0, 2), bars=None):
    """The average of the given beats of every bar (sample-exact on the 145 BPM grid), mono."""
    m = x.mean(0) if x.ndim == 2 else x
    bars = range(int(len(m) / (4 * SPB))) if bars is None else bars
    acc = []
    for b in bars:
        for k in beats:
            s = (b * 4 + k) * SPB; i = int(s); f = s - i
            seg = m[i:i + int(SPB) + 2]
            if len(seg) < int(SPB) + 2: continue
            acc.append((seg[:-1] * (1 - f) + seg[1:] * f)[:int(SPB)])
    return np.mean(acc, 0)


def zc_pitch(seg, t0=0, t1=.2, lp=900):
    y = sosfiltfilt(sos(0, lp), seg)
    z = np.where(np.diff(np.signbit(y)))[0]
    z = z[(z >= t0 * SR) & (z <= t1 * SR)]
    t = (z[1:] + z[:-1]) / 2 / SR
    f = SR / (2 * np.diff(z))
    return t, f


def env_db(seg, lo=20, hi=1000, step_ms=2.5):
    e = np.abs(hilbert(sosfiltfilt(sos(lo, hi), seg)))
    k = int(step_ms * SR / 1000)
    e = np.sqrt(np.convolve(e ** 2, np.ones(k) / k, "same"))[::k]
    return 20 * np.log10(e + 1e-9)


def logmel(seg, lo, hi, n=40, hop_ms=2.5):
    import librosa
    S = librosa.feature.melspectrogram(y=seg.astype(np.float32), sr=SR, n_fft=2048, hop_length=int(hop_ms * SR / 1000),
                                       n_mels=n, fmin=lo, fmax=hi, power=2)
    S = 10 * np.log10(S / (S.sum() + 1e-12) + 1e-12)
    return np.maximum(S, S.max() - 45)          # 45 dB under the loudest cell counts as silence for both


# the song's loop: bars whose low band is the plain loop (no breaks, no fades)
PLAIN = [b for b in range(NB) if b not in (15, 23, 31, 46, 47)]
TB13 = beat_avg(ref, (0, 2), PLAIN)          # beats 1 and 3: kick and bass, no clap
TB = beat_avg(ref, (0, 1, 2, 3), PLAIN)
W_K = (0, int(.2 * SR)); W_B = (int(.2 * SR), int(SPB))


def kick_target():
    t, f = zc_pitch(TB13, .006, .185)
    return t, f


# ---------- the recipe
FSTEP = .25                                              # a held follower's level points, in beats (32nds)
EQF = [40, 85, 175, 350, 700, 1400, 2800, 5600, 11300]   # the centres of listen.py's tone bands


def notes_every(fn):
    o = []
    for b in range(NB):
        for k in range(4):
            r = fn(b, k)
            if r: o += r
    return o


def lowv(b, k, step):
    """Velocity of kick and bass at bar b (0-based), 16th step: the breaks and fades, measured on the low band."""
    s = k * 4 + step
    if b == 15: return 0                       # bar 160: out
    if b == 22 + 1 and False: return 1
    if b == 23: return 10 ** (-(s / 15) * 20 / 20)   # bar 168: fades out by about 20 dB
    if b == 31:                                # bar 176: out for the first half, back in the second
        return 0 if s < 8 else 10 ** (-max(0, 14 - (s - 8) * 1.6) / 20)
    if b == 46: return 10 ** (-(s / 15) * 30 / 20)   # bar 191: fades out by about 30 dB
    if b == 47: return 0                       # bar 192: out
    return 1


def hat_open_on(b, k):
    return not ((b in (15, 23)) or (b == 31 and k < 2))


def bg(P, name, b):
    """A track's level in bar b (0-based) from the per-bar section fit, as a factor."""
    g = P.get("bar_gain", {}).get(name)
    return 10 ** (g[min(b, len(g) - 1)] / 20) if g else 1.0


def recipe(P):
    K, B, H, O, C, X = P["kick"], P["bass"], P["hat"], P["ohat"], P["clap"], P["crash"]
    kick = notes_every(lambda b, k: [{"p": 36, "s": max(0, b * 4 + k - P["low_early"]), "l": .25, "v": round(lowv(b, k, 0), 3)}] if lowv(b, k, 0) > .01 else [])
    bass = notes_every(lambda b, k: [{"p": 33, "s": b * 4 + k + st * .25 - P["low_early"], "l": B.get("_len", P["blen"]), "v": round(lowv(b, k, st), 3)}
                                     for st in (2, 3) if lowv(b, k, st) > .01])
    ohat = notes_every(lambda b, k: [{"p": 60, "s": b * 4 + k + .5 + P["hat_late"], "l": .2, "v": round(bg(P, "Open hat", b), 3)}] if hat_open_on(b, k) and bg(P, "Open hat", b) > .02 else [])
    chat = notes_every(lambda b, k: [{"p": 60, "s": b * 4 + k + st * .25 + P["hat_late"], "l": .1, "v": round(P["chat_v"][st] * bg(P, "Closed hat", b), 3)} for st in (0, 1, 3) if bg(P, "Closed hat", b) > .02])
    clap = notes_every(lambda b, k: [{"p": 60, "s": b * 4 + k, "l": .25, "v": 1}, {"p": 60, "s": b * 4 + k + P["clap2_at"], "l": .25, "v": P["clap2_v"]}] if k in (1, 3) else [])
    crash = [{"p": 60, "s": b * 4, "l": 2, "v": 1} for b in P.get("crash_at", (16, 24, 32))]
    T = lambda name, preset, inst, ns, vol, fx=None, pan=0, color="#4cc9f0": {
        "name": name, "preset": preset, "inst": inst, "vol": round(vol * P.get("mk", 1.0), 4), "pan": pan, "color": color, "fx": fx or [],
        "clips": [{"start": 0, "len": L, "name": name, "notes": ns}]}
    PK = lambda f, g, q=.9: {"type": "eq", "p": {"an": "off", "bands": [{"t": "peaking", "f": f, "g": g, "q": q, "on": True}]}}
    tr = [T("Kick", "kick", K, kick, P["vol"]["Kick"], fx=[PK(220, P["kick_eq"])] if P.get("kick_eq") else [], color="#ff6b6b"),
          T("Bass", "psyb", B, bass, P["vol"]["Bass"], fx=[PK(210, P["bass_eq"])] if P.get("bass_eq") else [], color="#4c8dff"),
          T("Clap", "zclap", C, clap, P["vol"]["Clap"], color="#f5c84c"),
          T("Open hat", "zhat", O, ohat, P["vol"]["Open hat"], color="#3ecf8e"),
          T("Closed hat", "zhat", H, chat, P["vol"]["Closed hat"], color="#9be564"),
          T("Crash", "zhat", X, crash, P["vol"]["Crash"], color="#ffd166")]
    for f in P.get("fol", []):                 # followers: a sound in one band, its level per 16th from the song
        sg = P.get("step_gain", {}).get(f["name"], [0.0] * 16)
        base = f.get("env") if f["kind"] == "steps" and f.get("env") else [1.0] * (L * 4)
        base = list(base[:L * 4]) + [base[-1]] * (L * 4 - len(base))
        env = [min(1.0, base[i] * bg(P, f["name"], i // 16) * 10 ** (sg[i % 16] / 20)) for i in range(L * 4)]
        if f["kind"] == "held": ns = [{"p": p, "s": 0, "l": L, "v": .9} for p in f["notes"]]
        elif f["kind"] == "bars": ns = [{"p": p, "s": b * 4, "l": 4, "v": round(min(1.0, bg(P, f["name"], b)), 3)} for b in range(NB) if bg(P, f["name"], b) > .02 for p in f["notes"]]
        else: ns = [{"p": p, "s": i * .25, "l": .25, "v": round(v, 3)} for i, v in enumerate(env or [1.0] * (L * 4)) if v > .02 for p in f["notes"]]
        t = T(f["name"], f["preset"], f["inst"], ns, f["vol"],
              fx=[{"type": "eq", "p": {"an": "off", "bands": [{"t": "highpass", "f": f["band"][0], "q": .7, "on": True, "sl": 24},
                                                              {"t": "lowpass", "f": f["band"][1], "q": .7, "on": True, "sl": 24}]}}],
              color="#b48cff")
        if f.get("env") and f["kind"] == "held": t["clips"][0]["env"] = {"vol": [{"b": i * FSTEP, "v": round(v, 3)} for i, v in enumerate(env)]}
        tr.append(t)
    return {"bpm": BPM, "name": "Fractals drop remake 2", "sections": [{"name": "Drop", "start": 0, "len": L, "color": "#ff6b6b"}],
            "tracks": tr, "mfx": ([{"type": "eq", "p": {"an": "off", "bands": [{"t": "peaking", "f": f, "g": g, "q": 1.0, "on": True}
                                                                   for f, g in zip(EQF, P["eq"])]}}] if any(P.get("eq", [])) else []) + [{"type": "limit", "p": {"gain": P["lim_gain"], "ceil": -0.3, "rel": 60, "look": 2, "out": 0}}]}


def plant_like(**k):
    b = dict(w1="sawtooth", w2="sawtooth", morph=0, uni=1, det=0, width=0, cut=4000, res=.5, fenv=0, a=.003, d=.2, s=.5, r=.1,
             lfo=.3, lamt=0, space=0, sub=0, noise=0, fm=0, ratio=2, gain=.5)
    b.update(k); return b


# ---------- starting values (the measured numbers; the fits below move them)
def hz2m(f): return 69 + 12 * np.log2(f / 440)


def kick_from_numbers():
    t, f = kick_target()
    fend = float(np.median(f[(t > .11) & (t < .175)]))
    pts = [(0.0, round(float(12 * np.log2(1500 / fend)), 2))]
    for a in np.arange(.004, .115, .004):
        sel = (t >= a - .003) & (t <= a + .003)
        if sel.any(): pts.append((round(float(a), 4), round(float(12 * np.log2(np.median(f[sel]) / fend)), 2)))
    pts.append((.12, 0.0)); pts.append((.3, 0.0))
    pc, last = [], -1
    for a, v in pts:                            # x must rise, and the pitch only falls
        if a > last: pc.append([a, v if not pc else min(v, pc[-1][1])]); last = a
    e = env_db(TB13, 20, 1000); e -= e[int(.03 * SR / (SR * .0025))]
    ln = .195
    ac = []
    for q in np.linspace(0, 1, 21):
        i = int(q * ln / .0025)
        ac.append([round(float(q), 3), round(float(np.clip(10 ** (e[i] / 20), 0, 1.2)), 3)])
    ac[0][1] = 1.0; ac[-1][1] = 0.0
    return dict(tune=round(float(hz2m(fend)), 2), start=1500, sweep=.06, bend=60, len=ln, tail=40, click=20, drive=10,
                ctype="tick", kt=False, gain=.9, pc=pc, ac=ac)


DEF = {"bass": dict(ft="24", rt=True, so=0, oc=0, cut=420, res=10, fe=2, fd=.045, ad=.075, ar=.02, tk=25, gt=95, mix=0, sub=0,
                    drv=0, sat=20, kt=30, lc=30, ph=0, fa=.0001, fs=0, fc=60, aa=.0005, **{"as": 0}, ac=60, vc=0, vl=100, acc=0,
                    ld=25, bl=0, bt=.02, r=.04, lv=0, go=0, _len=.234),   # the Psy Bass preset, gated by note length
       "hat": dict(gain=.7, kt=0, pitch=9, tone=10000, hp=8000, noise=20, dec=.03, drive=10, vt=0, rr=0),
       "ohat": dict(gain=.7, kt=0, pitch=10, tone=9000, hp=6500, noise=24, dec=.16, drive=15, vt=0, rr=0),
       "clap": dict(gain=.8, kt=0, bursts=4, spread=11, bd=6, tail=.18, freq=1500, q=1.6, room=25, drive=12, vt=0, rr=0),
       "crash": dict(gain=.7, kt=0, pitch=6, tone=7000, hp=4500, noise=30, dec=1.2, drive=10, vt=0, rr=0),
       "blen": .234, "low_early": 0, "kick_eq": 0, "bass_eq": 0, "hat_late": float(os.environ.get("RMK_HAT_LATE", ".009")), "chat_v": [.8, .6, 0, .7], "clap2_at": .164, "clap2_v": .5, "lim_gain": 0,
       "vol": {"Kick": .8, "Bass": .6, "Clap": .5, "Open hat": .4, "Closed hat": .3, "Crash": .3}}
P = json.loads(json.dumps(DEF))
P["kick"] = kick_from_numbers()
for k, v in fit.items():
    if isinstance(v, dict) and isinstance(P.get(k), dict): P[k].update(v)
    else: P[k] = v
print("kick tune", P["kick"]["tune"], "pc", P["kick"]["pc"][:6], flush=True)


# ---------- native renders
al = NativeLab(REPO, ENG, ELEC).start()
print("app", al.version, flush=True)


def solo(name, P, nbars=2):
    R = recipe(P)
    R["tracks"] = [t for t in R["tracks"] if t["name"] == name]
    for t in R["tracks"]:
        for c in t["clips"]:
            c["notes"] = [n for n in c["notes"] if n["s"] < nbars * 4]
            c["len"] = nbars * 4
    R["mfx"] = []
    al.build(R)
    x, _ = al.render_native(0, nbars * 4, sr=SR)
    return x


def save_fit(key, val):
    fit[key] = val; json.dump(fit, open(FIT, "w"), indent=1)


def search(key, space, loss, rounds=2):
    """Coordinate search: each knob over its candidates, keeping the best, twice round."""
    best = loss(P); print(f"  {key} start {best:.3f}", flush=True)
    for _ in range(rounds):
        for k, cands in space.items():
            keep = P[key][k]
            for c in cands:
                if c == keep: continue
                P[key][k] = c; l = loss(P)
                if l < best - 1e-4: best, keep = l, c
            P[key][k] = keep
        print(f"  {key} {best:.3f}", {k: P[key][k] for k in space}, flush=True)
    return best


try:
    # 1 kick: the pitch curve and the length/level within 1 semitone, 10 ms and 2 dB (method, step 2)
    kt_t, kt_f = kick_target()
    tk_mel = logmel(TB13[W_K[0]:W_K[1]], 30, 4000)
    tk_env = env_db(TB13[:W_K[1]], 20, 1000)

    def kick_report(x):
        b = beat_avg(x, (0, 2))
        t, f = zc_pitch(b, .004, .185)
        st = np.interp(kt_t, t, 12 * np.log2(f)) - 12 * np.log2(kt_f) if len(t) > 3 else np.full(len(kt_t), 12.)
        st = st[kt_t < .12]                     # past 120 ms the held tail: its zero crossings wobble with the bass
        e = env_db(b[:W_K[1]], 20, 1000); e = e - e.max(); r = tk_env - tk_env.max()
        m = logmel(b[W_K[0]:W_K[1]], 30, 4000)
        return {"pitch_st": float(np.mean(np.abs(st))), "env_db": float(np.mean(np.abs((e - r)[8:76]))), "mel_db": float(np.mean(np.abs(m - tk_mel)))}

    def kloss(P):
        r = kick_report(solo("Kick", P))
        return r["pitch_st"] + r["env_db"] / 2 + r["mel_db"] / 4

    if "kick" not in fit:
        search("kick", {"drive": [0, 5, 10, 20, 35, 50], "click": [0, 10, 20, 35, 50, 70], "ctype": ["tick", "snap", "knock", "off"],
                        "tail": [20, 40, 60, 80], "len": [.18, .195, .21]}, kloss)
        save_fit("kick", P["kick"])
    print("kick", kick_report(solo("Kick", P)), flush=True)

    # 2 bass: A1, notes on the 3rd and 4th 16th; the tone against the 200-414 ms window of beats 1 and 3
    def harmonics(seg, n=40):
        """Fundamental (Hz) and harmonics 1..n (to about 2.2 kHz) in dB under the fundamental, first bass note's body (225-300 ms)."""
        y = seg[int(.225 * SR):int(.300 * SR)] * np.hanning(int(.075 * SR))
        F = np.abs(np.fft.rfft(y, 1 << 18)); fr = np.fft.rfftfreq(1 << 18, 1 / SR)
        sel = (fr > 45) & (fr < 65); f0 = fr[sel][np.argmax(F[sel])]
        h = np.array([F[(fr > k * f0 * .97) & (fr < k * f0 * 1.03)].max() for k in range(1, n + 1)])
        return f0, 20 * np.log10(h / h[0] + 1e-9)

    TBL = sosfiltfilt(sos(0, 6000), TB13)
    tb_f0, tb_h = harmonics(TBL)
    tb_env = env_db(TB13[W_B[0]:W_B[1]], 30, 300)
    print("song bass", round(tb_f0, 2), "Hz, harmonics dB", np.round(tb_h, 1).tolist(), flush=True)
    HW = 1 / np.arange(1, 41) ** .5

    def bass_report(x):
        b = sosfiltfilt(sos(0, 6000), beat_avg(x, (0, 2)))
        f0, h = harmonics(b)
        e = env_db(b[W_B[0]:W_B[1]], 30, 300)
        return {"f0": round(float(f0), 2), "harm_db": float(np.sum(np.abs(np.maximum(h, -50) - np.maximum(tb_h, -50))[1:] * HW[1:]) / HW[1:].sum()),
                "env_db": float(np.mean(np.abs((e - e.max()) - (tb_env - tb_env.max()))))}

    BBANDS = [(40, 120), (120, 250), (250, 500), (500, 1000), (1000, 2000)]

    def bass_frames(b):
        """The first bass note, band by band in 5 ms slices: how bright it is and how that moves inside every cycle."""
        o = []
        for lo, hi in BBANDS:
            e = sosfiltfilt(sos(lo, hi), b) ** 2
            o.append([10 * np.log10(e[int((.207 + t / 1000) * SR):int((.212 + t / 1000) * SR)].mean() + 1e-14) for t in range(0, 100, 5)])
        o = np.array(o)
        return np.maximum(o - o.max(), -40)
    TBF = bass_frames(TB13)
    from listen import bass_f0
    tb_f0b = bass_f0(ref[:, :int(16 * SPB)], SR, 60 / BPM)[0]

    def bloss(P):                                # level-free: the note's shape in time and band, against the song's
        x = solo("Bass", P); F = bass_frames(beat_avg(x, (0, 2)))
        f0 = bass_f0(x, SR, 60 / BPM)[0]            # the pitch is measured, never searched: a sound that moves it is out
        return float(np.mean(np.abs(F - TBF))) + 20 * max(0.0, abs(12 * np.log2(max(f0, 1) / tb_f0b)) - .3)

    if "bass" not in fit:
        search("bass", {"cut": [150, 250, 420, 700, 1000, 1500], "res": [0, 10, 25, 40], "fe": [0, 1, 2, 3, 4],
                        "fd": [.02, .045, .08, .15, .3], "as": [0, .3, .6, 1], "ad": [.075, .15, .3], "fs": [0, .3, .6],
                        "mix": [0, 30, 60], "sat": [0, 20, 50, 80], "drv": [0, 25, 50], "ld": [0, 25, 50], "tk": [0, 25, 60],
                        "_len": [.2, .234]}, bloss, rounds=2)
        save_fit("bass", P["bass"])
    print("bass", bass_report(solo("Bass", P)), flush=True)
    print("  remake harmonics", np.round(harmonics(sosfiltfilt(sos(0, 6000), beat_avg(solo("Bass", P), (0, 2))))[1], 1).tolist(), flush=True)
    xb = solo("Bass", P, 4)
    from listen import bass_f0
    print("bass f0 (Hz, share on note): remake", bass_f0(xb, SR, 60 / BPM), "song", bass_f0(ref[:, :xb.shape[1]], SR, 60 / BPM), flush=True)
except BaseException:
    al.stop(); raise
if os.environ.get("RMK_STOP_AFTER") == "never":
    al.stop(); sys.exit(0)


try:
    # 3 hats, clap, crash: each sound against its own window of the averaged beat
    TB24 = beat_avg(ref, (1, 3), PLAIN)
    CLAPT = TB24 - TB13                          # beats 2 and 4 minus beats 1 and 3: the clap alone
    W_C, W_O, W_H = (0, int(.2 * SR)), (int(.19 * SR), int(.3 * SR)), (0, int(.19 * SR))
    tgt = {"clap": logmel(CLAPT[W_C[0]:W_C[1]], 200, 12000), "ohat": logmel(TB[W_O[0]:W_O[1]], 3000, 16000),
           "hat": logmel(TB[W_H[0]:W_H[1]], 6000, 16000)}

    def part_loss(key, name, beats, w, lo, hi):
        def f(P):
            b = beat_avg(solo(name, P), beats)
            return float(np.mean(np.abs(logmel(b[w[0]:w[1]], lo, hi) - tgt[key])))
        return f

    for key, name, beats, w, lo, hi, space in (
            ("clap", "Clap", (1, 3), W_C, 200, 12000, {"bursts": [2, 3, 4, 5, 6], "spread": [6, 11, 16, 22], "bd": [3, 6, 10],
                                                        "tail": [.08, .12, .18, .25], "freq": [900, 1200, 1500, 2000, 2800],
                                                        "q": [.8, 1.6, 3], "room": [0, 15, 30, 50], "drive": [0, 12, 30]}),
            ("ohat", "Open hat", (0, 1, 2, 3), W_O, 3000, 16000, {"pitch": [6, 8, 10, 12], "tone": [6000, 8000, 10000, 12000],
                                                                  "hp": [3500, 5000, 6500, 8000], "noise": [10, 20, 30, 45],
                                                                  "dec": [.06, .1, .16, .25, .35], "drive": [0, 15, 30]}),
            ("hat", "Closed hat", (0, 1, 2, 3), W_H, 6000, 16000, {"pitch": [6, 9, 12], "tone": [7000, 9000, 11000, 13000],
                                                                   "hp": [5000, 6500, 8000, 9500], "noise": [10, 20, 35],
                                                                   "dec": [.015, .025, .04, .06], "drive": [0, 10, 25]})):
        if key not in fit:
            search(key, space, part_loss(key, name, beats, w, lo, hi), rounds=2)
            save_fit(key, P[key])

    # 4 levels: one bar of every track alone, its power per mel band and 5 ms; the gains that add up to the song's
    #   averaged bar (relative error, so quiet cells count as much as loud ones)
    import librosa
    from scipy.optimize import nnls

    def bar_avg(x, bars):
        m = x.mean(0); acc = []
        for b in bars:
            s = b * 4 * SPB; i = int(s); f = s - i; n = int(4 * SPB)
            seg = m[i:i + n + 1]
            if len(seg) == n + 1: acc.append(seg[:-1] * (1 - f) + seg[1:] * f)
        return np.mean(acc, 0)

    def melpow(y):
        return librosa.feature.melspectrogram(y=y.astype(np.float32), sr=SR, n_fft=2048, hop_length=240, n_mels=64, fmin=30, fmax=16000)

    if "vol" not in fit or REFIT:
        names = ["Kick", "Bass", "Clap", "Open hat", "Closed hat"]
        T0 = melpow(bar_avg(ref, PLAIN))
        Ps = [melpow(bar_avg(solo(n, P, 2), [0, 1])) for n in names]
        k = min(T0.shape[1], *(p.shape[1] for p in Ps)); T0 = T0[:, :k]; Ps = [p[:, :k] for p in Ps]
        sel = T0 > T0.max() * 1e-5
        w = 1 / np.sqrt(T0[sel])                   # error relative to the cell (in sqrt-power, the error in dB-ish)
        A = np.stack([p[sel] * w for p in Ps], 1); bvec = T0[sel] * w
        g, _ = nnls(A, bvec)
        for n, gi in zip(names, g):
            P["vol"][n] = round(float(P["vol"][n] * np.sqrt(max(gi, 1e-6))), 4)
        save_fit("vol", P["vol"])
    print("vol", P["vol"], flush=True)

    # the crash after each break: its highs on the first two 16ths above the bar's usual highs
    hb = lambda y: sosfiltfilt(sos(6000, 16000), y.mean(0) if y.ndim == 2 else y) ** 2
    st16 = lambda e, b, a, z: e[int((b * 16 + a) * SPB / 4):int((b * 16 + z) * SPB / 4)].mean()
    eh = hb(ref)
    add = np.mean([st16(eh, b, 0, 2) - np.median([st16(eh, c, 0, 2) for c in PLAIN]) for b in (16, 24, 32)])
    Q = json.loads(json.dumps(P)); Q["crash_at"] = [0]
    xc = solo("Crash", Q, 1)
    have = st16(hb(xc), 0, 0, 2)
    P["vol"]["Crash"] = round(float(P["vol"]["Crash"] * np.sqrt(max(add, 1e-12) / max(have, 1e-12))), 4)
    print("crash vol", P["vol"]["Crash"], flush=True)

    # 4b followers (method, step 6): what does not repeat (effects, the layer that grows, sweeps) is not transcribed;
    #    a held sound per band follows its level per beat, measured on the loop split's rest
    from loopsplit import loop_split
    REST = loop_split(ref, SR, BPM)["rest"]
    def band_steps(x, lo, hi, step=.25):
        e = sosfiltfilt(sos(lo, hi), x.mean(0)) ** 2; q = SPB * step
        return np.array([e[int(k * q):int((k + 1) * q)].mean() for k in range(int(e.shape[0] / q))])
    if "fol" not in fit:
        pad = lambda cut: plant_like(w1="sawtooth", w2="sawtooth", uni=5, det=14, width=80, cut=cut, res=1, a=.005, d=.5, s=1, r=.05, gain=.5)
        P["fol"] = [dict(name="Atmos", kind="held", preset="plant", band=(300, 1500), notes=[45, 52, 57, 64], vol=.5, inst=pad(1600)),
                    dict(name="Air", kind="steps", preset="zhat", band=(1500, 14000), notes=[60], vol=.5,
                         inst=dict(gain=.7, kt=0, pitch=5, tone=6000, hp=1500, noise=90, dec=.12, drive=0, vt=0, rr=0))]
        if os.environ.get("RMK_FOL") == "air": P["fol"] = P["fol"][1:]
        for f in P["fol"]:                       # the level: the song's non-repeating part in the band; a stepped one
            x = solo(f["name"], P, 4)            # follows it on every 16th
            have = band_steps(x, *f["band"])[8:56].mean()
            want = band_steps(REST, *f["band"])[:L * 4]
            if f["kind"] == "steps":
                g = np.sqrt(np.maximum(want, 1e-12) / have); top = float(np.percentile(g, 98))
                f["vol"] = round(f["vol"] * top, 4); f["env"] = [round(float(min(1, v / top)), 3) for v in g]
                f["env"] += [f["env"][-1]] * (L * 4 - len(f["env"]))
            else:
                f["vol"] = round(f["vol"] * float(np.sqrt(want.mean() / have)), 4)
        save_fit("fol", P["fol"])

    # 5 the whole drop, natively; the limiter at most 3 dB, then the song's loudness
    R = recipe(P); al.build(R)
    mix, _ = al.render_native(0, L, sr=SR)
    n = min(ref.shape[1], mix.shape[1]); mix = mix[:, :n]
    crest = lambda x: 20 * np.log10(np.abs(x).max() / np.sqrt(np.mean(x ** 2)))
    print("before the master: LUFS", round(lufs(mix, SR), 2), "crest", round(crest(mix), 2), "| song LUFS", round(lufs(ref[:, :n], SR), 2),
          "crest", round(crest(ref[:, :n]), 2), flush=True)
    # sections (method, step 5): each band's level per bar against the song's, moved by the tracks that carry the band
    #   (hats come in at bar 149 and grow after the first break; the effect layers grow over the drop)
    from listen import _bandbars, SEC_BANDS
    CARRY = {k: v for k, v in {4: ["Open hat", "Closed hat"]}.items() if os.environ.get("RMK_SECTIONS", "1") == "1"}
    STEPB = {}
    def lift(nm, top):                           # a gain curve's top goes into the track's level, so the level holds
        for f in P.get("fol", []):
            if f["name"] == nm: f["vol"] = round(f["vol"] * 10 ** (top / 20), 4); return
        P["vol"][nm] = round(P["vol"][nm] * 10 ** (top / 20), 4)
    def step_db(x, lo, hi):                      # the band's level on each 16th of the bar, averaged over the plain bars
        e = band_steps(x, lo, hi); e = e[:len(e) // 16 * 16].reshape(-1, 16)
        e = e[[b for b in PLAIN if b < len(e)]]
        return 10 * np.log10(e.mean(0) + 1e-12)
    if "bar_gain" not in fit and CARRY:
        P["bar_gain"] = {}; P["step_gain"] = {}
        for it in range(4):
            for nm, (lo, hi) in STEPB.items():   # the rhythm inside the bar
                d = step_db(ref[:, :n], lo, hi) - step_db(mix, lo, hi); d -= d.mean()
                g = np.array(P["step_gain"].get(nm, [0.0] * 16)) + .8 * d
                lift(nm, g.max()); P["step_gain"][nm] = [round(float(v), 2) for v in np.clip(g - g.max(), -30, 0)]
                print(f"    {nm} steps off (dB)", np.round(d, 1).tolist(), flush=True)
            A, B = _bandbars(ref[:, :n], SR, 60 / BPM), _bandbars(mix, SR, 60 / BPM)
            nb = min(A.shape[1], B.shape[1], NB)
            for i, names in CARRY.items():
                d = (A[i, :nb] - A[i, :nb].mean()) - (B[i, :nb] - B[i, :nb].mean())
                for nm in names:
                    g = np.array(P["bar_gain"].get(nm, [0.0] * NB))
                    g[:nb] += .9 * d
                    lift(nm, g.max()); g = np.clip(g - g.max(), -40, 0)     # the loudest bar at the fader's level
                    P["bar_gain"][nm] = [round(float(v), 2) for v in g]
            print(f"  sections pass {it}: band corr", [round(float(np.corrcoef(A[i, :nb], B[i, :nb])[0, 1]), 2) for i in range(5)], flush=True)
            R = recipe(P); al.build(R)
            mix, _ = al.render_native(0, L, sr=SR); mix = mix[:, :n]
        save_fit("bar_gain", P["bar_gain"]); save_fit("step_gain", P["step_gain"])

    # the master: an EQ that takes the long-term balance to the song's (at most 6 dB a band), the limiter at most
    # 3 dB, the rest of the loudness by every fader together
    P.setdefault("eq", [0.0] * 9)
    for it in range(3):
        d = lufs(ref[:, :n], SR) - lufs(mix, SR)
        P["lim_gain"] = round(float(np.clip(P.get("lim_gain", 0) + d, 0, 3)), 2) if it else round(float(np.clip(d, 0, 3)), 2)
        rest = d - (P["lim_gain"] if not it else 0)
        if it and abs(d) > .2 and P["lim_gain"] >= 3: rest = d
        if not it or P["lim_gain"] >= 3:
            k = 10 ** (rest / 20) if (not it and (d - P["lim_gain"] > .2 or d < 0)) or (it and abs(rest) > .2) else 1
            P["mk"] = round(P.get("mk", 1.0) * k, 4)
        e = np.array(listen(ref[:, :n], mix, SR, BPM)["detail"]["balance_db"])
        P["eq"] = [round(float(np.clip(g - .8 * x, -6, 6)), 1) for g, x in zip(P["eq"], e)]
        print(f"  master pass {it}: LUFS off {d:+.2f}, limiter {P['lim_gain']} dB, balance {e.round(1).tolist()} -> EQ {P['eq']}", flush=True)
        R = recipe(P); al.build(R)
        mix, _ = al.render_native(0, L, sr=SR); mix = mix[:, :n]
    Lr = listen(ref[:, :n], mix, SR, BPM)
    print(fmt(Lr, "drop (421Thalamus)"), flush=True)
    print("LUFS", round(lufs(mix, SR), 2), "crest", round(crest(mix), 2), "late_ms", Lr["detail"]["late_ms"], flush=True)
    for f in Lr["fails"]: print("  fail:", f)
    per = []
    for b in range(0, NB, 8):
        a, e = int(b * 4 * SPB), int((b + 8) * 4 * SPB)
        c = listen(ref[:, a:e], mix[:, a:e], SR, BPM); per.append({"bars": f"{FB + b}-{FB + b + 7}", "score": c["score"], "parts": c["parts"]})
        print(fmt(c, f"bars {FB + b}-{FB + b + 7}"), flush=True)
    save_fit("mk", P["mk"]); save_fit("lim_gain", P["lim_gain"]); save_fit("eq", P["eq"])
    sf.write(os.path.join(out, "remake.wav"), mix.T, SR, subtype="FLOAT")
    gap = np.zeros((2, SR), np.float32)
    g = 10 ** ((lufs(mix, SR) - lufs(ref[:, :n], SR)) / 20)           # the A/B level-matched
    sf.write(os.path.join(out, "ab.wav"), np.concatenate([ref[:, :n] * g, gap, mix], 1).T, SR, subtype="PCM_24")
    al.save(os.path.join(out, "Fractals drop remake 2.421"))
    json.dump({"score": Lr, "per8": per, "skipped": al.skipped, "params": P, "recipe": R}, open(os.path.join(out, "report.json"), "w"), indent=1)
finally:
    al.stop()
