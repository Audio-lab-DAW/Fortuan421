# task AS1 run 3: Transmission, the talking of Proxima Centauri. docs/alpha-centauri-dsp.md section 3.1 to 3.4 describes
# exactly what this file does. The reactor itself speaks: in every cycle it fires three emissions on top of each other,
# one per formant (Charge = formant / pitch, Half-life from the formant's width), so the voice stays phase-locked and
# runs through Element 115 and the three amplifiers like any other sound. Consonants are 'sparks' added to the reactor.
#   phonemes(text)  letters -> phonemes        syllables(text)  -> a list of syllables (onset, vowels, coda) or None (a rest)
#   random_syllable(tseed, n)                  curves(...)      the formant, level and spark curves for a line of notes
#   speak(...)                                 the speaking reactor (called from amps.render when P['_talk'] is set)
import numpy as np
from scipy import signal
import reactor as R

PHI = 1.6180339887
# ---------- the phoneme set (formants in Hz: averages of adult voices, rounded; public textbook values) ----------
VOW = {'a': (730, 1090, 2440), 'e': (530, 1840, 2480), 'i': (270, 2290, 3010), 'o': (570, 840, 2410), 'u': (300, 870, 2240),
       '@': (500, 1500, 2500)}
VGAIN = (1.0, 0.5, 0.3)             # levels of the three formant emissions in a vowel
BW = (80.0, 100.0, 140.0)           # their widths in Hz (they set each emission's Half-life)
# sonorant consonants: formants, levels, length in ms
SON = {'m': ((250, 1000, 2200), (0.6, 0.10, 0.03), 55), 'n': ((250, 1500, 2600), (0.6, 0.10, 0.03), 55),
       'l': ((350, 1100, 2700), (0.7, 0.35, 0.2), 45), 'r': ((350, 1250, 1600), (0.7, 0.35, 0.2), 45),
       'w': ((300, 650, 2300), (0.7, 0.35, 0.2), 45), 'y': ((270, 2250, 3000), (0.7, 0.35, 0.2), 45)}
# plosives: the place the formants start from (F1, F2, F3), burst band in Hz, closure ms, voiced
PLO = {'p': ((250, 900, 2200), 1000, 28, 0), 'b': ((250, 900, 2200), 1000, 14, 1), 't': ((250, 1800, 2700), 4500, 28, 0),
       'd': ((250, 1800, 2700), 4500, 14, 1), 'k': ((250, 2400, 2600), 2200, 28, 0), 'g': ((250, 2400, 2600), 2200, 14, 1)}
# fricatives: noise band Hz, Q, length ms, level, voiced, and the alien chirp (from Hz, to Hz, ms)
# run 4: the hiss levels came down by 5 dB (a hiss now sits about 8 dB under its vowel, was 3), the chirps kept their level
FRI = {'s': (6500, 3.0, 70, 0.11, 0, (9000, 3000, 45)), 'z': (6500, 3.0, 60, 0.08, 1, (2000, 7000, 45)),
       'S': (3200, 2.5, 70, 0.11, 0, (5000, 1500, 45)), 'Z': (3200, 2.5, 60, 0.08, 1, (1500, 5000, 45)),
       'f': (5000, 0.7, 55, 0.056, 0, (7000, 5000, 25)), 'v': (5000, 0.7, 50, 0.045, 1, (5000, 7000, 25)),
       'h': (1500, 1.0, 50, 0.068, 0, (1200, 2400, 40))}
BURST_MS = 10.0                     # a plosive's burst: band-passed noise dying in 10 ms
BURST_LEVEL = 0.4                   # run 4: was 0.7 (the burst of 'ta' peaked 2 dB over its vowel; now 2 to 5 dB under)
BURST_GAIN = {'p': 1.25, 'b': 1.25, 't': 0.5, 'd': 0.5, 'k': 1.0, 'g': 1.0}   # run 4: per place, so p, t and k land at the same level after Element 115
TICK_LEVEL = 0.7                    # the alien tick keeps its level
CHIRP_GAIN = 6.2                    # an alien chirp is 6.2 x the fricative's level (the same loudness as before run 4: a clear little zap)
TICK_HZ = {'p': 2000.0, 'b': 2000.0, 't': 6000.0, 'd': 6000.0, 'k': 3500.0, 'g': 3500.0}   # alien: the burst is one tick (one sine cycle)
ONSET_MAX, CODA_MAX = 0.40, 0.35    # consonants take at most this part of a syllable (they are shortened to fit)
GLIDE_PARTS = 3.0                   # formants move with time constant Tongue / 3 (there in 'Tongue' ms)
GAIN_MS = 4.0                       # level changes are smoothed over 4 ms
ALIEN_BW = 0.5                      # Language 100 %: the formants are half as wide (they ring)
SUM_GAIN = 0.6                      # the three emissions together stay near one emission's peak
F_LO, F_HI = 150.0, 7000.0


def alien(F):
    """Language 100 %: a mouth no human has: three resonances in equal steps. F1 stays (open and closed still read); the
    step is a golden ratio to the power 0.5 (a dark vowel) to 2 (a bright one). Human mouths never space them equally."""
    v = float(np.clip(np.log(F[1] / 600.0) / np.log(2500.0 / 600.0), 0, 1)); st = PHI ** (0.5 + 1.5 * v)
    return (F[0], F[0] * st, F[0] * st * st)


def formants(F, lang, throat):
    A = alien(F); k = 2.0 ** (throat / 12.0)
    return tuple(float(np.clip(F[i] ** (1 - lang) * A[i] ** lang * k, F_LO, F_HI)) for i in range(3))


# ---------- letters -> phonemes -> syllables ----------
_DI = [('tch', 'tS'), ('sch', 'S'), ('sh', 'S'), ('ch', 'tS'), ('th', 'f'), ('ph', 'f'), ('ng', 'n'), ('qu', 'kw'), ('ck', 'k'), ('wh', 'w'), ('rh', 'r'),
       ('oo', 'u'), ('ee', 'i'), ('ea', 'i'), ('ou', 'au'), ('ow', 'au'), ('ai', 'ei'), ('ay', 'ei'), ('oy', 'oi'), ('aa', 'a'), ('uu', 'u'), ('ii', 'i')]
_ONE = {'c': 'k', 'q': 'k', 'x': 'ks', 'j': 'dZ'}
VOWELS = 'aeiou@'


def word_phonemes(w):
    w = ''.join(ch for ch in w.lower() if ch.isalpha()); out = ''; i = 0
    if len(w) > 2 and w[-1] == 'e' and w[-2] not in 'aeiouy' and any(ch in 'aiouy' for ch in w[:-2]):
        w = w[:-1]                                              # a silent e at the end of a word
    while i < len(w):
        for a, b in _DI:
            if w.startswith(a, i):
                out += b; i += len(a); break
        else:
            ch = w[i]; nxt = w[i + 1] if i + 1 < len(w) else ''; prv = w[i - 1] if i else ''
            if ch == 'c' and nxt in ('e', 'i', 'y'):
                out += 's'
            elif ch == 'y':                                     # a vowel unless a vowel follows
                out += 'y' if nxt and nxt in 'aeiou' else 'i'
            elif ch in _ONE:
                out += _ONE[ch]
            elif ch in 'aeiou' or ch in SON or ch in PLO or ch in FRI:
                out += ch
            i += 1
    return out


def split_syllables(ph):
    """Onset, one or two vowels, coda. Between two vowels one consonant starts the next syllable; of more, the first closes this one."""
    idx = [i for i, ch in enumerate(ph) if ch in VOWELS]; groups = []; i = 0
    while i < len(idx):                                         # vowel groups: at most two vowels side by side
        j = i + 1 if i + 1 < len(idx) and idx[i + 1] == idx[i] + 1 else i
        groups.append((idx[i], idx[j])); i = j + 1
    if not groups:
        return [(ph, '@', '')] if ph else []
    out = []; start = 0
    for g, (a, b) in enumerate(groups):
        if g + 1 < len(groups):
            between = ph[b + 1:groups[g + 1][0]]; ncoda = 0 if len(between) <= 1 else 1
        else:
            between = ph[b + 1:]; ncoda = len(between)
        out.append((ph[start:a], ph[a:b + 1], between[:ncoda])); start = b + 1 + ncoda
    return out


def syllables(text):
    """The typed text as a list of syllables; '.', ',' and '-' between words give None: one silent step."""
    out = []
    for tok in text.replace(',', ' , ').replace('.', ' . ').replace('-', ' - ').split():
        if tok in ',.-':
            out.append(None)
        else:
            out.extend(split_syllables(word_phonemes(tok)))
    return out


_R_ON = ['', '', 'k', 'k', 't', 'z', 'z', 'r', 'n', 'v', 'S', 'g', 'm', 'l', 'ks', 'kr', 'zr', 'f', 'd', 'h']
_R_VO = ['a', 'a', 'e', 'i', 'i', 'o', 'u', 'u']
_R_CO = ['', '', '', '', '', '', 'n', 'k', 'S', 'r', 'ks', 'm']


def random_syllable(tseed, n):
    """Syllable n of the invented language of this Seed (the same hash as Stability's pattern, key 7)."""
    u = R.pattern(tseed, 7, n)
    vo = _R_VO[int(u[1] * len(_R_VO))]
    if u[3] < 0.2:
        vo += _R_VO[int(u[3] * 5 * len(_R_VO))]
        if vo[0] == vo[1]:
            vo = vo[0]
    return (_R_ON[int(u[0] * len(_R_ON))], vo, _R_CO[int(u[2] * len(_R_CO))])


def spell(syl):
    return '-' if syl is None else (syl[0] + syl[1] + syl[2]).replace('S', 'sh').replace('Z', 'zh').replace('@', 'e')


# ---------- the curves of one line of syllables ----------
def _bp(x, f, q, fs):
    b, a = signal.iirpeak(min(f, 0.45 * fs), q, fs=fs); return signal.lfilter(b, a, x)


def curves(sylls, starts, lens, N, fs, lang=0.7, tongue=60.0, throat=0.0, tseed=51, legato_s=0.03):
    """sylls[i] sounds from starts[i] for lens[i] seconds. Returns F (3 curves, Hz), G (3 level curves), W (width factor),
    spark (the consonants' signal), all N long at rate fs."""
    tau = tongue / 1000.0 / GLIDE_PARTS; ka = 2.0 ** (throat / 12.0)
    F = [np.full(N, 500.0), np.full(N, 1500.0), np.full(N, 2500.0)]; Gt = [np.zeros(N), np.zeros(N), np.zeros(N)]; spark = np.zeros(N)
    state = None; prev_end = -1.0
    al, hu = np.sin(0.5 * np.pi * lang), np.cos(0.5 * np.pi * lang)       # sparks: noise fades into ticks and chirps with equal power

    def seg(a, b, tgt, gains, jump=None):
        nonlocal state
        ia, ib = max(0, int(a * fs)), min(N, int(b * fs))
        if jump is not None or state is None:
            state = list(jump if jump is not None else tgt)
        if ib <= ia:
            return
        t = np.arange(ib - ia) / fs; e = np.exp(-t / tau)
        for k in range(3):
            lt = np.log(tgt[k]); F[k][ia:ib] = np.exp(lt + (np.log(state[k]) - lt) * e); Gt[k][ia:ib] = gains[k]
            state[k] = float(np.exp(lt + (np.log(state[k]) - lt) * np.exp(-(b - a) / tau)))

    def add(x, at):
        i = int(at * fs); n = min(len(x), N - i)
        if i >= 0 and n > 0:
            spark[i:i + n] += x[:n]

    def noise(n, i, j):
        return np.random.default_rng([tseed, i, j]).standard_normal(n)

    def burst(c, at, i, j):
        n = int(0.004 * fs + BURST_MS / 1000.0 * fs); t = np.arange(n) / fs
        x = _bp(noise(n, i, j), PLO[c][1] * ka, 1.5, fs) * np.exp(-3.0 * t / (BURST_MS / 1000.0)) * 2.5
        add(hu * BURST_LEVEL * BURST_GAIN[c] * x, at)
        f = min(TICK_HZ[c] * ka, 0.2 * fs); m = int(fs / f) + 1; ph = np.arange(m) * f / fs                # one cycle, faded like an emission
        add(al * TICK_LEVEL * np.sin(2 * np.pi * ph) * np.sin(np.pi * np.minimum(ph, 1.0)) ** 2, at)

    def fric(c, at, dur, i, j):
        f0, q, _, lv, _, (ca, cb, cms) = FRI[c]; n = max(8, int(dur * fs)); t = np.arange(n) / fs
        w = np.minimum(1, t / 0.005) * np.minimum(1, (dur - t) / 0.005)
        g = 2.5 if q > 2 else 1.6 if q > 0.9 else 1.0                                                        # the band-pass keeps less of narrow noise
        add(hu * lv * g * _bp(noise(n, i, j), f0 * ka, q, fs) * w, at)
        cd = min(dur, cms / 1000.0); m = max(8, int(cd * fs)); tc = np.arange(m) / fs                      # alien: a small beam chirp
        fr = np.minimum(ca * ka * (cb / ca) ** (tc / cd), 0.2 * fs)
        add(al * lv * CHIRP_GAIN * np.sin(2 * np.pi * np.cumsum(fr) / fs) * np.exp(-3.0 * tc / cd) * np.minimum(1, tc / 0.0005), at)

    for i, (syl, t0, Ls) in enumerate(zip(sylls, starts, lens)):
        if syl is None:
            continue
        on, vo, co = syl
        if t0 - prev_end > legato_s:
            state = None                                        # after a silence the mouth starts where the syllable starts
        dur = lambda c: (PLO[c][2] + BURST_MS if c in PLO else FRI[c][2] if c in FRI else SON[c][2]) / 1000.0
        d_on = [dur(c) for c in on]; d_co = [dur(c) for c in co]
        s_on = min(1.0, ONSET_MAX * Ls / max(sum(d_on), 1e-9)); s_co = min(1.0, CODA_MAX * Ls / max(sum(d_co), 1e-9))
        d_on = [d * s_on for d in d_on]; d_co = [d * s_co for d in d_co]
        v1 = formants(VOW[vo[0]], lang, throat); t = t0; zero = (0.0, 0.0, 0.0)
        for j, c in enumerate(on + co):
            coda = j >= len(on)
            if j == len(on):                                    # the vowel (or two) sits between onset and coda
                tv_end = t0 + Ls - sum(d_co)
                if len(vo) > 1:
                    mid = t + 0.5 * (tv_end - t); seg(t, mid, v1, VGAIN); seg(mid, tv_end, formants(VOW[vo[1]], lang, throat), VGAIN)
                else:
                    seg(t, tv_end, v1, VGAIN)
                t = tv_end
            d = (d_co[j - len(on)] if coda else d_on[j])
            if c in PLO:
                loc = formants(PLO[c][0], lang, throat); voiced = PLO[c][3]; bm = BURST_MS / 1000.0 * (s_co if coda else s_on)
                seg(t, t + d - bm, loc, (0.25, 0.0, 0.0) if voiced else zero, jump=loc)
                burst(c, t + d - bm, i, j); seg(t + d - bm, t + d, loc, (0.3, 0.15, 0.1) if voiced else zero)
            elif c in FRI:
                voiced = FRI[c][4]; tgt = state if state is not None else v1
                seg(t, t + d, tuple(tgt), (0.35, 0.12, 0.05) if voiced else zero); fric(c, t, d, i, j)
            else:
                seg(t, t + d, formants(SON[c][0], lang, throat), SON[c][1], jump=None if state is not None else formants(SON[c][0], lang, throat))
            t += d
        if not co:
            tv_end = t0 + Ls
            if len(vo) > 1:
                mid = t + 0.5 * (tv_end - t); seg(t, mid, v1, VGAIN); seg(mid, tv_end, formants(VOW[vo[1]], lang, throat), VGAIN)
            else:
                seg(t, tv_end, v1, VGAIN)
        prev_end = t0 + Ls
    q = np.exp(-1.0 / (GAIN_MS / 1000.0 / 3.0 * fs))
    G = [signal.lfilter([1 - q], [1, -q], g) for g in Gt]
    return dict(F=F, G=G, W=1.0 - (1.0 - ALIEN_BW) * lang, spark=spark)


def speak(P, x_patch, f, lvl, key, tn, tk, sr, os_, warp, folds, sample=None):
    """The speaking reactor. x_patch: the patch's own emission train (oversampled). Three more trains on the same cycle
    clock, Charge_k = F_k / pitch, Half-life_k = 0.2206 pitch / width_k; the Charge sweep and Key follow do not act on
    them. Then the mix by Talk amount, plus the sparks."""
    amt = tk.get('amt', 1.0); n = len(f); y = np.zeros(n)
    pad = lambda v: v if len(v) >= n else np.concatenate([v, np.full(n - len(v), v[-1])])
    for k in range(3):
        Fk = pad(tk['F'][k])[:n]
        half = np.clip(0.2206 * f / (BW[k] * tk['W']), 0.02, 1.0)
        Pk = dict(P, charge=Fk / f, ctrack=1.0, cenv=0.0, half=half, drift=0.0)
        y += pad(tk['G'][k])[:n] * R.reactor(Pk, f, lvl, key, sr, os_, 0.0, tn, sample, None, warp, folds)
    sp = tk['spark']; sp = np.concatenate([sp, np.zeros(max(0, n - len(sp)))])[:n]
    return (1.0 - amt) * x_patch + amt * (SUM_GAIN * y + sp)
