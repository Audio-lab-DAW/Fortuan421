"""Fractals, bars 145-256, remake 8 (task RMK8, 20 Dec 2026): remake 7's music laid out like a project a person would make.
Ilja: "it's a wall of clips ... that's not how people make songs" and "the whole song is in the red".

    xvfb-run -a python3 examples/fractals_drop/rebuild8.py "<0002 - Electric Universe - Fractals.flac>" OUT

What changed against rebuild7.py (the notes, sounds and levels are the same):
  - Tracks: 13 instead of 27. The eight filtered copies of kick and bass (one pair per cutoff) are now ONE pair,
    "Kick filter" and "Bass filter", each with a Filter device in high-pass and one in low-pass whose cutoffs are
    automated (lanes on the track): bar 192, the bridge, bar 256.
  - Clips: every track is cut into 8-bar clips on the song's phrases, only where it plays, instead of one 112-bar clip.
  - Master: the clipper's output is 6 dB down, so the master meter has headroom. The tone is the same (the clipper is
    driven as before); the piece is 6 dB quieter than the original master.
Everything of remakes 6 and 7 below is kept; calibration and master gain are still taken on the drop's 48 bars.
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
NT = 112                               # bars written: 145-256
L = NT * 4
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


ACID = {"Acid stab": acid(730, 70), "Acid low": acid(430, 62, .3, .2), "Acid sweep": acid(300, 70, 1.5, .25, .25),
        "Acid G": acid(580, 65)}                       # starting values; the filter of each is fitted below
HAT = dict(gain=.7, kt=0, pitch=12, tone=9000, hp=5000, noise=35, dec=.06, drive=25, vt=0, rr=0)
OHAT = dict(gain=.7, kt=0, pitch=10, tone=10000, hp=3500, noise=30, dec=.1, drive=15, vt=0, rr=0)
CLAP = dict(gain=.8, kt=0, bursts=2, spread=6, bd=3, tail=.25, freq=1500, q=.8, room=0, drive=30, vt=0, rr=0)
CRASH = dict(gain=.7, kt=0, pitch=6, tone=7000, hp=4500, noise=30, dec=1.2, drive=10, vt=0, rr=0)


FV = .8                                # bars 192 and 256 and the thin kicks of 207-208 play 2 dB under the loop (the old "filtered" tracks' fader)
# the two filter lanes of "Kick filter" and "Bass filter": (beat, Hz) points; a pair of points 0.01 beat apart is a step
B4 = lambda bar: (bar - FIRST) * 4     # the beat where a song bar starts


def lane(points):
    out = []
    for b, hz, *ramp in points:
        if out and not ramp and out[-1][0] < b - .011: out.append([round(b - .01, 3), out[-1][1]])
        out.append([round(b, 3), hz])
    return out


CUT_HP = lane([(0, 230), (B4(193), 20), (B4(200), 48), (B4(205) - .01, 111, "ramp"), (B4(205), 54), (B4(207), 105), (B4(207) + 2, 230)])
CUT_LP = lane([(0, 20000), (B4(193), 90), (B4(194), 180), (B4(195), 20000)])
ROLL_TOP, ROLL_OCT = 1300, 2.5         # the bridge's acid line: filter at velocity 1 (Hz), octaves the velocity moves it
ACID_ROLL = dict(acid(ROLL_TOP, 65), vc=ROLL_OCT, vl=0)
TRACKS = (["Kick", "Bass", "Kick filter", "Bass filter"]
          + ["Acid stab", "Acid low", "Acid sweep", "Acid G", "Acid roll", "Closed hat", "Open hat", "Clap", "Crash"])


# ---------- the notes, bar by bar (b = 0 is song bar 145)
def notes(P):
    V1 = P["v1"]
    N = {k: [] for k in TRACKS}
    add = lambda nm, p, s, l, v: v > .02 and N[nm].append({"p": p, "s": round(s, 4), "l": l, "v": round(min(v, 1.0), 3)})
    def bar(b, o, ab=None, crash=None):
        """Drop bar b (0 = song bar 145) written at beat o; ab = the bar whose acid line plays (default b)."""
        ab = b if ab is None else ab
        # kick and bass
        if b == 15:                                   # bar 160: one soft kick, then no low end
            add("Kick", 36, o, .25, .35)
        elif b == 23:                                 # bar 168: a kick on every 16th that fades, a short roll at the end
            for k in range(9): add("Kick", 36, o + k * .25, .25, 10 ** (-(1 + 1.25 * k) / 20))
            for k, v in enumerate((.15, .25, .5, .6)): add("Kick", 36, o + 3.5 + k * .125, .125, v)
            add("Bass", 33, o + 2.25, 1.2, .3)        # remake 6: the long low note under the fill (the one change from remake 4)
        elif b == 31:                                 # bar 176: nothing, then a kick roll that rises from beat 3
            for k in range(8): add("Kick", 36, o + 2 + k * .25, .25, 10 ** ((-13 + 10 * k / 7) / 20))
        elif b == 47:                                 # bar 192: the loop through a high-pass
            for k in range(4):
                add("Kick filter", 36, o + k, .25, FV)
                for st in (1, 2, 3): add("Bass filter", 33, o + k + st * .25, BLEN, (V1 if st == 1 else 1) * FV)
        else:
            kv = (1, .9, .63, .28) if b == 46 else (1, 1, 1, 1)        # bar 191: the low end thins out
            bv = (1, .6, .35, .15) if b == 46 else (1, 1, 1, 1)
            for k in range(4):
                add("Kick", 36, o + k, .25, kv[k])
                for st in (1, 2, 3):
                    add("Bass", 33, o + k + st * .25, BLEN, (V1 if st == 1 else 1) * bv[k])
        # the acid line
        if ab < 4:                                     # bars 145-148: the stab on the "and" of beats 1 and 3
            for h in (0, 2): add("Acid stab", 33, o + h + .5, .55, 1)
            if ab == 3:
                for h in (0, 2): add("Acid low", 33, o + h, .45, .35)
        elif ab < 32:                                  # bars 149-176: the two-beat riff
            for h in (0, 2):
                add("Acid low", 33, o + h, .45, .63 if ab < 16 else 1)
                add("Acid sweep", 33, o + h + .5, .6, 1)
                add("Acid G", 55, o + h + 1.25, .22, 1)
                add("Acid sweep", 33, o + h + 1.5, .48, .8)
        else:                                         # bars 177-192: the second riff
            add("Acid low", 33, o, .45, .6); add("Acid stab", 33, o + .5, .55, 1); add("Acid low", 33, o + 1.75, .45, .6)
            add("Acid stab", 33, o + 2.5, .5, 1); add("Acid low", 33, o + 3, .3, .6)
            if ab >= 40:
                add("Acid sweep", 33, o + 1, .45, .8); add("Acid sweep", 33, o + 2.25, .22, .8)
        # hats and clap come in at bar 149; the open hat is 6 dB louder from bar 161
        if b >= 4:
            for k in range(4):
                add("Open hat", 60, o + k + .5, .2, 1 if b >= 16 else .53)
                for st, v in ((0, .85), (1, .7), (3, 1)): add("Closed hat", 60, o + k + st * .25, .1, v * (1 if b >= 16 else .6))
                if k in (1, 3): add("Clap", 60, o + k, .25, 1)
        if (b in (4, 16, 24, 32, 40)) if crash is None else crash: add("Crash", 60, o, 2, 1)

    for b in range(NB): bar(b, b * 4)                 # the drop, bars 145-192, as in remake 6
    # ---------- the bridge, bars 193-208
    G = 10 ** (-3 / 20)                               # the loop is 3 dB down
    LOW = (48, 49, 55, 56, 57, 58, 59, 60, 61)        # bars that play through the automated filters (CUT_HP, CUT_LP below)
    for b in range(48, 64):
        o = b * 4; k16 = (b - 48) * 16
        if b <= 61:
            kt, bt = ("Kick filter", "Bass filter") if b in LOW else ("Kick", "Bass")
            for k in range(4):
                add(kt, 36, o + k, .25, G)
                for st in (1, 2, 3): add(bt, 33, o + k + st * .25, BLEN, (V1 if st == 1 else 1) * G)
        elif b == 62:                                 # bar 207: the bass stops after beat 2, then thin kicks
            for k in range(2):
                add("Kick filter", 36, o + k, .25, G)
                for st in (1, 2, 3): add("Bass filter", 33, o + k + st * .25, BLEN, (V1 if st == 1 else 1) * G * (1, .5)[k])
            for k in (2, 3): add("Kick filter", 36, o + k, .25, .9 * FV)
        else:                                         # bar 208: three thin kicks, the last beat is empty
            for k in range(3): add("Kick filter", 36, o + k, .25, .6 * FV)
        # the acid line in 16ths: the note's velocity sets its filter (Psy Bass "Vel bright"), 420 Hz at bar 193 to 1200 Hz at 207
        for i in range(16 if b < 63 else 12):
            hz = 420 * (1200 / 420) ** min(1, (k16 + i) / (14.5 * 16))
            add("Acid roll", 33, o + i * .25, .2, 1 + np.log2(hz / ROLL_TOP) / ROLL_OCT + (.03 if i % 4 in (0, 2) else 0))
        if b in (48, 56): add("Crash", 60, o, 2, 1)
        if b == 52: add("Crash", 60, o, 2, .35)
        if b >= 56:                                   # hats come back from bar 201 and grow
            for i in range(16 if b < 63 else 12): add("Closed hat", 60, o + i * .25, .1, .9)
            ov = {58: .3, 59: .3, 60: .45, 61: .45, 62: .5, 63: .5}.get(b, 0)
            for k in range(4 if b < 63 else 3): add("Open hat", 60, o + k + .5, .2, ov)
    # ---------- the next drop, bars 209-256: (drop bar for kick, bass and hats; drop bar for the acid line; crash)
    SEQ = ([(16, 40, True)] + [(17, 40, False)] * 6 + [(23, 40, False)] + [(16, 40, True)] + [(17, 40, False)] * 6 + [(31, 40, False)]
           + [(16, 16, True)] + [(17, 16, False)] * 6 + [(23, 16, False)] + [(16, 16, True)] + [(17, 16, False)] * 5 + [(46, 16, False), (31, 16, False)]
           + [(16, 16, True)] + [(17, 16, False)] * 7 + [(16, 16, True)] + [(17, 16, False)] * 5 + [(46, 16, False), (47, 16, False)])
    assert len(SEQ) == 48
    for i, (b, ab, cr) in enumerate(SEQ): bar(b, (64 + i) * 4, ab, cr)
    return N


COL = {"Kick": "#ff6b6b", "Bass": "#4c8dff", "Acid": "#b48cff", "hat": "#3ecf8e", "Clap": "#f5c84c", "Crash": "#ffd166"}
HP = lambda f, sl=24: {"type": "eq", "p": {"an": "off", "bands": [{"t": "highpass", "f": f, "q": .7, "on": True, "sl": sl}]}}
SHELF = {"type": "eq", "p": {"an": "off", "bands": [{"t": "lowshelf", "f": BASS_SHELF[1], "g": BASS_SHELF[0], "q": .7, "on": True}]}}


AHP = {"Acid stab": (220, 24), "Acid low": (330, 24), "Acid sweep": (220, 24), "Acid G": (300, 24)}   # the song's partials under each voice's peak are 5 to 10 dB down
ECHO = {"type": "delay", "p": {"time": round(.75 * 60 / BPM, 4), "feedback": 40, "mix": 26, "lowcut": 300, "highcut": 5000}}   # dotted 8th
ROOM = {"type": "reverb", "p": {"decay": 2.0, "predelay": 10, "damp": 7000, "lowcut": 250, "mix": 30}}


def clips(nm, notes, bars=8):
    """8-bar clips on the song's phrases, only where the track plays; note starts are counted from the clip's start."""
    out = []
    for c in range(0, NT, bars):
        ns = [dict(n, s=round(n["s"] - c * 4, 4)) for n in notes if c * 4 <= n["s"] < (c + bars) * 4]
        if ns: out.append({"start": c * 4, "len": bars * 4, "name": nm, "notes": ns})
    return out


F2 = lambda mode, hz: {"type": "filter2", "p": {"model": "svf24", "mode": mode, "os": "2x", "freq": hz, "res": F2RES, "drive": 0, "mix": 100, "vowel": 0, "out": 0}}
F2RES = 0                              # SVF 24 at resonance 0 is a 4th-order Butterworth, as the EQ band of remake 7


def automate(al):
    """Writes the cutoff lanes of the two filter tracks into the project (after every build)."""
    code = """(()=>{const L=%s;if(!FXDEF.filter2)sndDefFilter2();const sp=specD(FXDEF.filter2.p.freq);S.pauto={};let n=0;
      for(const nm of ['Kick filter','Bass filter']){const t=S.tracks.find(x=>x.name===nm);
        for(const md of ['hp','lp']){const f=t.fx.find(x=>x.type==='filter2'&&x.p.mode===md);
          S.pauto['f:'+t.id+':'+f.id+':freq']=L[md].map(q=>({b:q[0],v:sp.n(q[1])}));n++}}
      changed(true);return n})()""" % json.dumps({"hp": CUT_HP, "lp": CUT_LP})
    n = al.run(code)
    assert n == 4, n


def recipe(P):
    N = notes(P); K = P["kick"]
    T = lambda nm, preset, inst, fx=None, pan=0, col="#4cc9f0": {
        "name": nm, "preset": preset, "inst": inst, "vol": round(P["vol"][nm], 4), "pan": pan, "color": col, "fx": fx or [],
        "clips": clips(nm, N[nm])}
    tr = [T("Kick", "kick", K, col=COL["Kick"]), T("Bass", "psyb", BASS, [SHELF], col=COL["Bass"]),
          T("Kick filter", "kick", K, [F2("hp", 230), F2("lp", 20000)], col=COL["Kick"]),
          T("Bass filter", "psyb", BASS, [SHELF, F2("hp", 230), F2("lp", 20000)], col=COL["Bass"])]
    tr.append(T("Acid roll", "psyb", ACID_ROLL, [HP(300), ECHO, ROOM], 0, COL["Acid"]))
    for nm, pan in (("Acid stab", -.15), ("Acid low", .2), ("Acid sweep", -.25), ("Acid G", .3)):
        tr.append(T(nm, "psyb", P["acid"][nm], [HP(*AHP[nm]), ECHO, ROOM], pan, COL["Acid"]))
    tr += [T("Closed hat", "zhat", HAT, pan=.1, col=COL["hat"]), T("Open hat", "zhat", OHAT, pan=-.1, col=COL["hat"]),
           T("Clap", "zclap", CLAP, [ROOM], col=COL["Clap"]), T("Crash", "zhat", CRASH, col=COL["Crash"])]
    return {"bpm": BPM, "name": "Fractals remake 8 (bars 145-256)",
            "sections": [{"name": "Drop", "start": 0, "len": 192, "color": "#ff6b6b"}, {"name": "Bridge", "start": 192, "len": 64, "color": "#4c8dff"},
                         {"name": "Drop 2", "start": 256, "len": 192, "color": "#ff6b6b"}],
            "tracks": tr, "mfx": [{"type": "clip", "p": {"gain": P["drive"], "thr": -6, "ceil": -0.3, "shape": "tanh", "out": P.get("out", 0)}}]}


# ---------- levels from the song: (track, bars to render, source, bars of the source, slots in beats, band)
BEATS = lambda a, z: [(k + a, k + z) for k in range(4)]
HALF = lambda a, z: [(a, z), (2 + a, 2 + z)]
MID = list(range(16, 22))                                 # bars 161-166: the riff, the hats at full level
CAL = [("Kick", [16, 17], "bare", [0], BEATS(.05, .2), (30, 150)),
       ("Bass", [16, 17], "bare", [0], BEATS(.52, .98), (30, 300)),
       ("Acid stab", [0, 1], "rest", [0, 1], HALF(.55, 1.0), (180, 2500)),
       ("Acid low", [16, 17], "rest", MID, HALF(.05, .42), (180, 2500)),
       ("Acid sweep", [16, 17], "rest", MID, HALF(.55, 1.0), (180, 2500)),
       ("Acid G", [16, 17], "rest", MID, HALF(1.27, 1.47), (300, 2500)),
       ("Open hat", [17, 18], "rest", MID, BEATS(.5, .75), (7000, 16000)),
       ("Closed hat", [17, 18], "rest", MID, BEATS(.25, .5), (7000, 16000))]

TRIM = {"Acid low": 10 ** (-3 / 10)}                      # the held note 3 dB under its slot: the slot also holds the echo of the note before
OUT_DB = -6.0                                             # the clipper's output: the master meter out of the red
HEAD = 10 ** (-12 / 10)                                   # every level is set 12 dB under the song's; the master brings it back
P = {"kick": kick_inst(), "drive": 0, "v1": .25, "pc0": 1500, "acid": json.loads(json.dumps(ACID)),
     "vol": {k: .5 for k in TRACKS}}
al = NativeLab(REPO, ENG, ELEC).start()
print("app", al.version, flush=True)
report = {"app": al.version, "levels": {}}
try:
    def solo(name, bars):
        x, _ = al.render_native(bars[0] * 4, (bars[-1] + 1) * 4, sr=SR, only=name)
        return x

    def build():
        al.build(recipe(P)); automate(al)

    SRC = {"bare": bare, "rest": rest}
    cells = lambda x, bars, C: np.array([10 * np.log10(energy(x, bars, sl, lo, hi) + 1e-9) for sl, (lo, hi) in C])

    def levels(tag):
        build()
        for name, bars, s, sbars, slots, band in CAL:
            have = energy(solo(name, bars), range(len(bars)), slots, *band)
            want = energy(SRC[s], sbars, slots, *band) * HEAD * TRIM.get(name, 1)
            d = 10 * np.log10(want / max(have, 1e-14))
            P["vol"][name] = float(np.clip(P["vol"][name] * 10 ** (d / 20), .005, 1.5))
            report["levels"][name] = {"vol": round(P["vol"][name], 4)}
            print(f"  level {tag} {name}: {d:+.1f} dB -> fader {P['vol'][name]:.3f}", flush=True)
        build()      # the clap and the crash are what their slot has above the slot without them
        for name, bars, slot, base, band, sb in (("Clap", [17], (1.0, 1.2), (0.0, .2), (3000, 7000), MID),
                                                 ("Crash", [16], (0.0, .5), None, (7000, 16000), [16, 24, 32])):
            want = (energy(rest, sb, [slot], *band) - energy(rest, MID if base is None else sb, [base or slot], *band)) * HEAD
            have = energy(solo(name, bars), [0], [slot], *band)
            d = 10 * np.log10(max(want, 1e-9) / max(have, 1e-14))
            P["vol"][name] = float(np.clip(P["vol"][name] * 10 ** (d / 20), .005, 1.5))
            print(f"  level {tag} {name}: {d:+.1f} dB -> fader {P['vol'][name]:.3f}", flush=True)
        P["vol"]["Kick filter"], P["vol"]["Bass filter"] = P["vol"]["Kick"], P["vol"]["Bass"]
        # the bridge's acid line: bars 195-198 of the song without the (3 dB lower) loop, 250-1500 Hz, the whole bar
        want = np.mean([energy(cut(song, 195 + i) - 10 ** (-3 / 20) * bare, [0], [(0, 4)], 250, 1500) for i in range(4)]) * HEAD
        have = energy(solo("Acid roll", [50, 51, 52, 53]), range(4), [(0, 4)], 250, 1500)
        d = 10 * np.log10(want / max(have, 1e-14))
        P["vol"]["Acid roll"] = float(np.clip(P["vol"]["Acid roll"] * 10 ** (d / 20), .005, 1.5))
        print(f"  level {tag} Acid roll: {d:+.1f} dB -> fader {P['vol']['Acid roll']:.3f}", flush=True)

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
        build(); x, _ = al.render_native(64, 72, sr=SR, tracks=["Kick", "Bass"])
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
    # The acid voices keep the filter places read off the spectrogram of the song without the loop (stab about 730 Hz,
    # the held note about 430 Hz, the sweep from about 850 down to 300 Hz, the G note about 580 Hz). A level-free band
    # fit was tried here and dropped: it drove all four voices to the same bright, static setting, which is the
    # "follower" mistake of the earlier remakes again.
    levels("pass 2")

    # the master: a soft clipper brings the mix up to the song's loudness (the song itself is clipped hard: crest 6.8 dB)
    ref_l = lufs(drop, SR); P["drive"] = 12.0
    for it in range(4):
        build(); mix, _ = al.render_native(0, NB * 4, sr=SR)      # the master gain is set on the drop, as in remake 6
        n = min(mix.shape[1], drop.shape[1]); mix = mix[:, :n]
        d = ref_l - lufs(mix, SR)
        print(f"  master pass {it}: LUFS {lufs(mix, SR):.2f} (song {ref_l:.2f}), clipper gain {P['drive']}", flush=True)
        if abs(d) < .3: break
        P["drive"] = round(float(np.clip(P["drive"] + 1.5 * d, 0, 24)), 2)
    print("skipped by the engine:", al.skipped, flush=True)

    # ---------- checks against the song, in numbers
    crest = lambda x: 20 * np.log10(np.abs(x).max() / np.sqrt(np.mean(x ** 2)))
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

    # ---------- the whole piece, bars 145-256, and its new bars against the song (level per bar and band, dB)
    whole = np.concatenate([cut(song, FIRST + b) for b in range(NT)], 1)
    P["out"] = OUT_DB; build()                    # the master 6 dB down: headroom on the meter, the same tone
    mix, _ = al.render_native(0, L, sr=SR); n = min(mix.shape[1], whole.shape[1]); mix = mix[:, :n]
    whole = whole * 10 ** (OUT_DB / 20)           # the song at the same level, for the comparison below
    print("level per bar (dB), song / remake, bars 193-256:")
    report["bars"] = {}
    for bn, (lo, hi) in BANDS.items():
        rows = [[round(float(10 * np.log10(energy(x, [b], [(0, 4)], lo, hi) + 1e-12)), 1) for b in range(48, NT)] for x in (whole, mix)]
        report["bars"][bn] = rows; d = np.array(rows[1]) - np.array(rows[0])
        print(f"  {bn:>10} Hz: mean abs difference {np.abs(d).mean():.1f} dB; bars over 3 dB: "
              + ", ".join(f"{FIRST + 48 + i} ({v:+.0f})" for i, v in enumerate(d) if abs(v) > 3), flush=True)
    report["lufs_whole"] = [round(float(lufs(mix, SR)), 2), round(float(lufs(whole[:, :n], SR)), 2)]
    print("LUFS of bars 145-256, remake / song:", report["lufs_whole"], "peak", round(float(np.abs(mix).max()), 3), flush=True)
    sf.write(os.path.join(out, "Fractals remake 8, bars 145-256 (421Thalamus render).flac"), mix.T, SR, subtype="PCM_24")
    al.save(os.path.join(out, "Fractals remake 8 (bars 145-256).421"))
    json.dump(report, open(os.path.join(out, "report.json"), "w"), indent=1, default=float)
    json.dump(recipe(P), open(os.path.join(out, "recipe.json"), "w"))
    np.save(os.path.join(out, "mix.npy"), mix)
finally:
    al.stop()
