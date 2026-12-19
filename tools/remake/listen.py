"""The listener score (task RMK2, 19 Dec 2026): does a remake sound like the song?

`measure.compare` adds up long-term averages (band balance, average chroma, loudness, a mel distance). Those cannot
tell the song from noise with the song's spectrum: on the Fractals drop it gave shaped noise 52/100, the original
without its bass 86/100 and the original three semitones up 66/100 (docs/remake/method.md, "The old score").
`listen()` asks the questions a listener asks, each one in time, on the beat grid:

  bass_note    is the bass on the right note?          pitch inside each 16th (autocorrelation under 300 Hz), in semitones
  low_groove   does kick and bass move the same way?   the 35-150 Hz and 150-300 Hz envelopes, 32 points per beat
  pattern      is every bar's pattern right?           log-mel per bar (48 bands x 64 steps), each band against its own
  pitch_time   are the right notes on at the right time?  chroma per 16th (bass included), compared step by step
  texture      tone against noise in each range        harmonic / percussive energy per band (catches added notes
                                                       where the song has drums and effects, and the other way round)
  sections     do breaks and entries come when they do? band level per bar, over the bars
  tone         long-term tonal balance
  dynamics     crest factor (catches a clipped, squashed master)

Each answer is 0..1. The total is their weighted geometric mean times 100, so one answer near 0 pulls the total down
however good the rest is. `fails` names, in words, every answer under 0.5. Use the controls of `selftest` on a new
song before trusting a number:  python3 listen.py ref.wav --bpm 145   (the song against damaged copies of itself).

    from listen import listen, fmt
    L = listen(ref, mix, sr, bpm)          # both (2, n), cut to the same bars, bar 1 starts at sample 0
    print(fmt(L))
"""
import numpy as np, librosa
from scipy.signal import butter, sosfiltfilt, resample_poly, welch

W = {"bass_note": .20, "low_groove": .15, "pattern": .20, "pitch_time": .15, "texture": .10, "sections": .08, "tone": .07, "dynamics": .05}
TX_BANDS = [(150, 400), (400, 1200), (1200, 4000), (4000, 12000)]
SEC_BANDS = [(35, 120), (120, 400), (400, 1500), (1500, 5000), (5000, 14000)]
TONE_BANDS = [(20, 60), (60, 120), (120, 250), (250, 500), (500, 1000), (1000, 2000), (2000, 4000), (4000, 8000), (8000, 16000)]


def _mono(x):
    return x.mean(0) if x.ndim == 2 else x


def _bp(x, sr, lo, hi):
    return sosfiltfilt(butter(4, [lo, min(hi, sr * .49)], "band", fs=sr, output="sos"), x)


def _corr(a, b):
    a, b = a - a.mean(), b - b.mean()
    d = np.linalg.norm(a) * np.linalg.norm(b)
    return float(np.dot(a, b) / d) if d > 0 else 0.0


def bass_f0(x, sr, spb, fmin=32, fmax=230):
    """The bass note's pitch (Hz), measured inside the notes: for every 16th of the grid, the autocorrelation of the
    signal under 300 Hz, the shortest period whose peak is within 10 % of the best one (so a note is not read an
    octave low); the answer is the most common pitch over the loud 16ths. A long FFT is wrong here: a bass that
    restarts its phase on every 16th has spectral lines at multiples of the 16th rate, not at its pitch (Fractals:
    lines at 48.3 and 58.0 Hz, pitch 54.3 Hz). Returns (Hz, share of the 16ths within half a semitone of it)."""
    R = 8000
    y = resample_poly(sosfiltfilt(butter(6, 300, fs=sr, output="sos"), _mono(x)), R, sr)
    c = spb / 4 * R
    n = int(len(y) / c)
    seg = [y[int((i + .12) * c):int((i + .95) * c)] for i in range(n)]
    lv = np.array([np.sqrt(np.mean(s * s)) for s in seg])
    out = []
    for s, l in zip(seg, lv):
        if l < lv.max() * .25: continue
        s = s - s.mean()
        ac = np.correlate(s, s, "full")[len(s) - 1:]
        ac = ac / (ac[0] + 1e-12) * len(s) / (len(s) - np.arange(len(s)))      # unbiased
        a, e = int(R / fmax), min(int(R / fmin), len(s) // 2)
        pk = [k for k in range(a + 1, e - 1) if ac[k] > ac[k - 1] and ac[k] >= ac[k + 1]]
        if not pk: continue
        best = max(ac[k] for k in pk)
        k = next(k for k in pk if ac[k] >= .9 * best)
        dl = .5 * (ac[k - 1] - ac[k + 1]) / (ac[k - 1] - 2 * ac[k] + ac[k + 1] + 1e-12)
        out.append(R / (k + dl))
    if len(out) < 8: return 0.0, 0.0
    m = 12 * np.log2(np.array(out) / 55.0)
    h, ed = np.histogram(m, bins=np.arange(-12, 30.01, .25))
    j = int(np.argmax(np.convolve(h, np.ones(3), "same")))
    near = np.abs(m - (ed[j] + .125)) < .5
    return float(55.0 * 2 ** (np.median(m[near]) / 12)), float(near.mean())


def _env(x, sr, lo, hi, spb, per_beat=32):
    y = np.abs(_bp(_mono(x), sr, lo, hi))
    h = spb * sr / per_beat
    n = int(len(y) / h)
    return np.array([y[int(i * h):int((i + 1) * h)].mean() for i in range(n)])


def _barmel(x, sr, spb, n_mels=48, per_bar=64):
    hop = int(round(spb * 4 * sr / per_bar))
    m = librosa.feature.melspectrogram(y=_mono(x), sr=sr, n_fft=2048, hop_length=hop, n_mels=n_mels, fmin=30, fmax=15000)
    return np.maximum(10 * np.log10(m + 1e-10), 10 * np.log10(m.max() + 1e-10) - 70), per_bar


def _chroma16(x, sr, spb):
    hop = 512
    c = librosa.feature.chroma_cqt(y=_mono(x), sr=sr, hop_length=hop, fmin=librosa.note_to_hz("C1"), n_octaves=7, norm=None)
    s = spb / 4 * sr / hop
    n = int(c.shape[1] / s)
    return np.array([c[:, int(i * s):max(int(i * s) + 1, int((i + 1) * s))].mean(1) for i in range(n)])   # (steps, 12)


def _hp_db(x, sr):
    S = np.abs(librosa.stft(_mono(x), n_fft=2048, hop_length=512))
    H, Pc = librosa.decompose.hpss(S, margin=2.0)
    f = librosa.fft_frequencies(sr=sr, n_fft=2048)
    return np.array([10 * np.log10(((H[(f >= a) & (f < b)] ** 2).sum() + 1e-9) / ((Pc[(f >= a) & (f < b)] ** 2).sum() + 1e-9)) for a, b in TX_BANDS])


def _bandbars(x, sr, spb):
    bar = spb * 4 * sr
    nb = int(x.shape[-1] / bar)
    ys = [_bp(_mono(x), sr, a, b) for a, b in SEC_BANDS]
    return np.array([[10 * np.log10(np.mean(y[int(i * bar):int((i + 1) * bar)] ** 2) + 1e-10) for i in range(nb)] for y in ys])


def _tone(x, sr):
    f, p = welch(_mono(x), sr, nperseg=8192)
    return np.array([10 * np.log10(p[(f >= a) & (f < b)].sum() + 1e-14) for a, b in TONE_BANDS])


def _crest(x):
    return float(20 * np.log10(np.abs(x).max() / (np.sqrt(np.mean(np.square(x))) + 1e-12) + 1e-12))


def listen(ref, mix, sr, bpm):
    n = min(ref.shape[-1], mix.shape[-1])
    ref, mix = ref[..., :n], mix[..., :n]
    spb = 60 / bpm
    o, d = {}, {}
    # bass note
    (fr, sr_), (fm, sm_) = bass_f0(ref, sr, spb), bass_f0(mix, sr, spb)
    st = 12 * np.log2(fm / fr) if fr > 0 and fm > 0 else 12.0
    d["bass_hz"] = [round(fr, 2), round(fm, 2)]; d["bass_semitones_off"] = round(float(st), 2); d["bass_share_on_note"] = [round(sr_, 2), round(sm_, 2)]
    o["bass_note"] = float(np.exp(-(max(0, abs(st) - .3) / .5) ** 2)) * min(1.0, (sm_ + .1) / (sr_ + 1e-9)) if fr > 0 else 1.0
    # kick and bass movement
    c1 = _corr(_env(ref, sr, 35, 150, spb), _env(mix, sr, 35, 150, spb))
    c2 = _corr(_env(ref, sr, 150, 300, spb), _env(mix, sr, 150, 300, spb))
    d["low_env_corr"] = [round(c1, 2), round(c2, 2)]
    o["low_groove"] = max(0.0, .6 * c1 + .4 * c2) ** 2
    # every bar's pattern, each band against itself (the band's own mean over the bar removed, so tone is not counted here)
    A, pb = _barmel(ref, sr, spb); B, _ = _barmel(mix, sr, spb)
    nb = min(A.shape[1], B.shape[1]) // pb
    cs = []
    for i in range(nb):
        a, b = A[:, i * pb:(i + 1) * pb], B[:, i * pb:(i + 1) * pb]
        a, b = a - a.mean(1, keepdims=True), b - b.mean(1, keepdims=True)
        cs.append(_corr(a.ravel(), b.ravel()))
    d["pattern_per_bar"] = [round(c, 2) for c in cs]
    o["pattern"] = max(0.0, float(np.mean(cs))) ** 1.5
    # the right notes at the right time
    Ca, Cb = _chroma16(ref, sr, spb), _chroma16(mix, sr, spb)
    k = min(len(Ca), len(Cb)); Ca, Cb = Ca[:k], Cb[:k]
    w = Ca.sum(1); w = w / (w.sum() + 1e-12)
    pc = np.array([_corr(Ca[i], Cb[i]) for i in range(k)])
    d["pitch_time_corr"] = round(float(np.sum(pc * w)), 2)
    o["pitch_time"] = max(0.0, float(np.sum(pc * w))) ** 1.5
    # tone against noise per range
    ha, hb = _hp_db(ref, sr), _hp_db(mix, sr)
    d["tonal_minus_noise_db"] = [ha.round(1).tolist(), hb.round(1).tolist()]
    o["texture"] = float(np.exp(-np.mean(np.abs(ha - hb)) / 5))
    # sections
    Sa, Sb = _bandbars(ref, sr, spb), _bandbars(mix, sr, spb)
    sc = [_corr(Sa[i], Sb[i]) for i in range(len(SEC_BANDS)) if Sa[i].std() > .5]
    d["section_corr"] = [round(c, 2) for c in sc]
    o["sections"] = max(0.0, float(np.mean(sc))) if sc else 1.0
    # tone and dynamics
    ta, tb = _tone(ref, sr), _tone(mix, sr)
    e = (tb - ta) - np.mean(tb - ta)
    d["balance_db"] = e.round(1).tolist()
    o["tone"] = float(np.exp(-np.mean(np.abs(e)) / 3))
    ca, cb = _crest(ref), _crest(mix)
    d["crest_db"] = [round(ca, 1), round(cb, 1)]
    o["dynamics"] = float(np.exp(-abs(ca - cb) / 3))
    # timing per range: how many ms the remake is late (+) or early (-); not in the total, the pattern answer already pays for it
    lag = {}
    for nm, (lo, hi) in (("low", (35, 150)), ("mid", (1000, 4000)), ("high", (6000, 14000))):
        a, b = (np.abs(_bp(_mono(z)[:int(sr * 24)], sr, lo, hi))[::8] for z in (ref, mix))
        a, b = a - a.mean(), b - b.mean(); m = int(.07 * sr / 8)
        lag[nm] = round(max(range(-m, m + 1, 2), key=lambda L: float(np.dot(a[m:-m], b[m + L:len(b) - m + L]))) * 8 / sr * 1000, 1)
    d["late_ms"] = lag
    total = 100 * float(np.exp(sum(W[k] * np.log(max(o[k], 1e-3)) for k in W)))
    words = {"bass_note": f"the bass is {d['bass_semitones_off']:+.1f} semitones off ({d['bass_hz'][1]} Hz, the song {d['bass_hz'][0]} Hz)",
             "low_groove": "kick and bass do not move like the song's", "pattern": "the pattern inside the bars is different",
             "pitch_time": "other notes than the song's are sounding", "texture": "tone against noise is off: notes where the song has drums or effects, or the reverse",
             "sections": "breaks and entries come at other bars", "tone": "the tonal balance is off", "dynamics": f"crest factor {d['crest_db'][1]} dB, the song {d['crest_db'][0]} dB"}
    fails = [words[k] for k in W if o[k] < .5] + [f"the {k} range is {v:+.0f} ms off the grid of the song" for k, v in lag.items() if abs(v) > 12]
    return {"score": round(total, 1), "parts": {k: round(v, 2) for k, v in o.items()}, "detail": d, "fails": fails}


def fmt(L, name=""):
    return f"{name:<34} {L['score']:5.1f} | " + " ".join(f"{k} {v:.2f}" for k, v in L["parts"].items())


def controls(ref, sr, bpm, seed=1):
    """Damaged copies of the song. A score worth trusting puts all of them far below the song itself."""
    rng = np.random.default_rng(seed)
    n = ref.shape[1]; spb = 60 / bpm; bar = int(round(4 * spb * sr)); nb = n // bar
    C = {"the song itself": ref}
    for st in (1, 3):
        C[f"song {st} semitone(s) up"] = np.stack([librosa.effects.pitch_shift(c, sr=sr, n_steps=st) for c in ref])
    C["song an 8th late"] = np.roll(ref, int(spb / 2 * sr), 1)
    S = np.abs(librosa.stft(_mono(ref), n_fft=4096)).mean(1)
    N = rng.standard_normal(ref.shape).astype(np.float32)
    def shape(x):
        Z = librosa.stft(x, n_fft=4096); return librosa.istft(Z / (np.abs(Z).mean(1, keepdims=True) + 1e-9) * S[:, None], length=n)
    N = np.stack([shape(c) for c in N]); h = int(spb / 8 * sr)
    en = lambda x: np.sqrt(np.convolve(_mono(x) ** 2, np.ones(h) / h, "same"))
    C["noise with the song's spectrum and envelope"] = N * (en(ref) / (en(N) + 1e-9))
    lo = sosfiltfilt(butter(6, 180, fs=sr, output="sos"), ref)
    C["song without its low end (under 180 Hz)"] = ref - lo
    C["only the low end (under 180 Hz)"] = lo
    C["song clipped hard (+9 dB into a clipper)"] = np.tanh(ref * 2.8) / np.tanh(2.8)
    return C


if __name__ == "__main__":
    import argparse, soundfile as sf
    ap = argparse.ArgumentParser(); ap.add_argument("ref"); ap.add_argument("mix", nargs="?"); ap.add_argument("--bpm", type=float, required=True)
    a = ap.parse_args()
    ld = lambda p: sf.read(p, always_2d=True, dtype="float32")
    x, sr = ld(a.ref); x = x.T
    if a.mix:
        y, sr2 = ld(a.mix); y = y.T
        if sr2 != sr: y = resample_poly(y, sr, sr2, axis=1).astype(np.float32)
        L = listen(x, y, sr, a.bpm); print(fmt(L, "remake")); [print("  -", f) for f in L["fails"]]
    else:
        for k, v in controls(x, sr, a.bpm).items():
            print(fmt(listen(x, v, sr, a.bpm), k), flush=True)
