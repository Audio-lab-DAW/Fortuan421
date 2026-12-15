# for: task CX-L1 (15 Dec 2026)
# The Cortex feature extractor, reference implementation (docs/cortex-dsp.md section 2 is the same thing in words).
# Everything runs on the input resampled to 16 kHz, one control frame every 4 ms (64 samples).
#
#   Live:   a causal MPM/YIN-family tracker. For every candidate period tau it compares the newest tau samples with the tau
#           samples before them (normalised square difference, NSDF), so a candidate costs exactly two of its periods of
#           history and the window shrinks as the pitch rises. First key maximum >= K * best, parabolic refinement,
#           octave-jump guard, hold through short unvoiced gaps.
#   Studio: the same candidates, decoded by a fixed-lag Viterbi path (10 frames = 40 ms look-ahead), so no octave flips.
#   Loudness: A-weighted power of a 10 ms Hann window (FFT 256), dB; brightness: spectral centroid 0..8 kHz.
#
# Frame k describes the input up to sample k*64 (16 kHz), i.e. time k*4 ms. Inputs to the model (section 3 of the doc):
#   x0 = midi(f0)/127, x1 = clip((loud_db + 100)/100, 0, 1), x2 = breath = 1 - periodicity, x3 = clip(log2(centroid/100)/7, 0, 1),
#   x4 = has_timbre (1 when x2, x3 come from audio; 0 for MIDI, which then sends x2 = 0.0 and x3 = 0.0).
import numpy as np
from common import FEAT_SR, FEAT_HOP, F0_MIN, F0_MAX, FRAME_RATE, hz_to_midi, midi_to_hz, resample

TAU_MIN = int(np.floor(FEAT_SR / F0_MAX))      # 10
TAU_MAX = int(np.ceil(FEAT_SR / F0_MIN))       # 320
K_PICK = 0.90         # first key maximum >= K_PICK * the best one
VOICED = 0.60         # periodicity (NSDF peak) needed to call a frame voiced
GATE_DB = -60.0       # quieter than this: unvoiced, whatever the NSDF says
HOLD_FRAMES = 8       # Live: keep the last pitch through unvoiced gaps up to 32 ms
GUARD_FRAMES = 3      # Live: an octave jump is believed after 3 frames in a row (12 ms)
LAG = 10              # Studio: look-ahead frames (40 ms)
HP_HZ = 40.0          # one-pole high-pass before everything (DC and rumble)
WMIN = 48             # shortest NSDF window (3 ms): a candidate tau compares max(tau, WMIN) samples
LWIN = 160            # loudness window, 10 ms
LFFT = 256


def highpass(x, sr=FEAT_SR, hz=HP_HZ):
    """one-pole DC blocker style high-pass: y[n] = a*(y[n-1] + x[n] - x[n-1]), a = exp(-2 pi hz / sr)"""
    from scipy.signal import lfilter
    a = np.exp(-2 * np.pi * hz / sr)
    return lfilter([a, -a], [1, -a], np.asarray(x, np.float64))


def nsdf_frames(x, n_ends, tau_max=None):
    """NSDF n(tau) = 2 r / m for tau = TAU_MIN..TAU_MAX at each window end n (exclusive), W = max(tau, WMIN):
    r = sum_{j=1..W} x[n-j] x[n-j-tau], m = sum_{j=1..W} x[n-j]^2 + x[n-j-tau]^2. Not enough history (n < W + tau) or m tiny: 0.
    Returns (frames, taus)."""
    x = np.asarray(x, np.float64)
    n_ends = np.asarray(n_ends, np.int64)
    ce = np.concatenate([[0.0], np.cumsum(x * x)])
    taus = np.arange(TAU_MIN, (tau_max or TAU_MAX) + 1)
    out = np.zeros((len(n_ends), len(taus)))
    N = len(x)
    ne = np.minimum(n_ends, N)
    for j, tau in enumerate(taus):
        p = x[tau:] * x[:-tau]                       # p[i] = x[i+tau] x[i]
        cp = np.concatenate([[0.0], np.cumsum(p)])
        W = max(tau, WMIN)
        a = ne - W - tau                             # i from n-W-tau to n-tau-1
        ok = a >= 0
        aa = np.where(ok, a, 0); bb = np.where(ok, ne - tau, 0)
        r = cp[bb] - cp[aa]
        m = (ce[np.where(ok, ne, 0)] - ce[np.where(ok, ne - W, 0)]) + (ce[bb] - ce[aa])
        v = np.where(ok & (m > 1e-12), 2 * r / np.maximum(m, 1e-12), 0.0)
        out[:, j] = v
    return out, taus


def key_maxima(n):
    """MPM key maxima: the largest value of each positive region (between a rising and the next falling zero crossing).
    Returns list of (index, value)."""
    out = []
    i, L = 0, len(n)
    while i < L and n[i] > 0:   # skip the region that starts at tau_min (the zero-lag lobe)
        i += 1
    while i < L:
        while i < L and n[i] <= 0:
            i += 1
        if i >= L:
            break
        best = i
        while i < L and n[i] > 0:
            if n[i] > n[best]:
                best = i
            i += 1
        if i < L or best < L - 1:   # a region cut by tau_max only counts if its peak is inside
            out.append((best, n[best]))
    return out


def parabolic(n, i):
    if i <= 0 or i >= len(n) - 1:
        return float(i), float(n[i])
    a, b, c = n[i - 1], n[i], n[i + 1]
    d = a - 2 * b + c
    if abs(d) < 1e-12:
        return float(i), float(b)
    s = 0.5 * (a - c) / d
    return i + s, b - 0.25 * (a - c) * s


def loudness_centroid(x, n_ends):
    """A-weighted dB (sine of amplitude 1 at 1 kHz = -3.01 dB) and spectral centroid (Hz, 0..8 kHz, magnitude weighted)
    of the 10 ms Hann window ending at each n (exclusive)."""
    x = np.asarray(x, np.float64)
    w = np.hanning(LWIN + 2)[1:-1]       # symmetric Hann without the zero ends: w[i] = sin^2(pi (i+1) / (LWIN+1))
    pad = np.concatenate([np.zeros(LWIN), x])
    idx = np.asarray(n_ends)[:, None] + np.arange(-LWIN, 0)[None, :] + LWIN
    idx = np.clip(idx, 0, len(pad) - 1)
    seg = pad[idx] * w[None, :]
    X = np.fft.rfft(seg, LFFT, axis=1)
    P = np.abs(X) ** 2
    f = np.fft.rfftfreq(LFFT, 1 / FEAT_SR)
    A2 = a_weight(f) ** 2
    # Parseval over the full spectrum: sum_k |X_k|^2 / N = sum_n (w x)^2. One-sided: double the bins strictly inside.
    dbl = np.ones_like(f); dbl[1:-1] = 2.0
    ms = (P * A2 * dbl).sum(1) / LFFT / (w * w).sum()
    loud = 10 * np.log10(ms + 1e-10)
    mag = np.abs(X)
    cen = (mag * f).sum(1) / np.maximum(mag.sum(1), 1e-9)
    return loud, cen


def a_weight(f):
    """IEC 61672 A-weighting magnitude, normalised to 1 at 1 kHz"""
    f = np.asarray(f, np.float64)
    f2 = f * f
    ra = (12194.0 ** 2 * f2 * f2) / ((f2 + 20.6 ** 2) * np.sqrt((f2 + 107.7 ** 2) * (f2 + 737.9 ** 2)) * (f2 + 12194.0 ** 2))
    return ra / 0.7943282347242815   # = 10^(-2.0/20): A(1 kHz) before the +2.0 dB offset


def frame_ends(n_samples):
    n_frames = n_samples // FEAT_HOP + 1
    return np.arange(n_frames) * FEAT_HOP


def candidates(nrow, taus):
    """(tau, value) of every key maximum, refined, shortest period first"""
    out = []
    for i, v in key_maxima(nrow):
        ti, vi = parabolic(nrow, i)
        out.append((taus[0] + ti, min(vi, 1.0)))
    return out


LOW_OFF_HZ = 150.0    # CX-L2: Live with "Low notes" off (the default, Ilja 15 Dec) only looks for periods of 150 Hz and up


def track_live(x16, return_debug=False, low_notes=True):
    """Live tracker on 16 kHz audio. Returns dict of per-frame arrays: f0 (Hz, held through short gaps, 0 before the first
    note), voiced (0/1), periodicity, loud_db, centroid, delay_hint (2 periods + 4 ms, ms)."""
    x = highpass(x16)
    ends = frame_ends(len(x))
    N, taus = nsdf_frames(x, ends, None if low_notes else int(np.ceil(FEAT_SR / LOW_OFF_HZ)))
    loud, cen = loudness_centroid(x, ends)
    F = len(ends)
    f0 = np.zeros(F); vo = np.zeros(F); per = np.zeros(F); guard = 0
    last_f, last_tau, gap, pend = 0.0, 0.0, 10 ** 9, 0
    for k in range(F):
        c = candidates(N[k], taus)
        best = max((v for _, v in c), default=0.0)
        pick = None
        if c and best >= VOICED and loud[k] > GATE_DB:
            for t, v in c:   # shortest period first
                if v >= K_PICK * best:
                    pick = (t, v); break
        if pick is not None:
            t, v = pick
            # octave-jump guard: a jump of one octave (+-60 cents) from the pitch of the last frame keeps the old octave while
            # the old period is nearly as good (within 0.10), but only for GUARD_FRAMES frames in a row: a real leap wins after 12 ms
            if last_f > 0 and gap == 0:
                cents = 1200 * np.log2((FEAT_SR / t) / last_f)
                if abs(abs(cents) - 1200) < 60 and pend < GUARD_FRAMES:
                    j = int(round(last_tau - taus[0]))
                    if 0 <= j < len(taus) and N[k, j] >= v - 0.10:
                        t2, v2 = parabolic(N[k], j)
                        t, v = t2 + taus[0], min(v2, 1.0); guard += 1; pend += 1
                else:
                    pend = 0
            f0[k] = FEAT_SR / t; vo[k] = 1; per[k] = v
            last_f, last_tau, gap = f0[k], t, 0
        else:
            per[k] = max(0.0, best)
            gap += 1
            if last_f > 0 and gap <= HOLD_FRAMES:
                f0[k] = last_f
            else:
                f0[k] = last_f   # the synth keeps the last pitch (silent through the loudness); voiced says the truth
    out = dict(f0=f0, voiced=vo, periodicity=per, loud_db=loud, centroid=cen, octave_guards=guard)
    if return_debug:
        out['nsdf'] = N; out['taus'] = taus
    return out


def track_studio(x16, lag=LAG, w_jump=4.0):
    """Studio tracker: the Live candidates plus an 'unvoiced' state, decoded by Viterbi with a fixed lag. Cost of a voiced state
    = 1 - value; unvoiced = value of the best candidate (or 0.4 when gated); a jump of c cents costs w_jump * c / 1200; voicing
    changes cost 0.3. Frame k is decided when frame k+lag has arrived."""
    x = highpass(x16)
    ends = frame_ends(len(x))
    N, taus = nsdf_frames(x, ends)
    loud, cen = loudness_centroid(x, ends)
    F = len(ends)
    S = []      # per frame: list of (f0 or 0, cost)
    for k in range(F):
        c = candidates(N[k], taus)
        best = max((v for _, v in c), default=0.0)
        st = [(0.0, (best if loud[k] > GATE_DB else 0.0) + 0.05)]
        if loud[k] > GATE_DB:
            # the five shortest periods that reach half the best (the true period and its multiples); the one Live's rule
            # would pick (first key maximum >= K_PICK * best) costs 1 - value, every other one 0.25 more
            pick = next((q for q in c if q[1] >= K_PICK * best), None)
            for t, v in [q for q in c if q[1] >= 0.5 * best][:5]:
                st.append((FEAT_SR / t, 1.0 - v + (0.0 if pick is not None and t == pick[0] else 0.25)))
        S.append(st)
    D = [np.array([s[1] for s in S[0]])]
    BP = [None]
    for k in range(1, F):
        prev, cur = S[k - 1], S[k]
        pc = D[-1]
        dk = np.zeros(len(cur)); bk = np.zeros(len(cur), np.int64)
        for i, (fi, ci) in enumerate(cur):
            tr = np.zeros(len(prev))
            for j, (fj, _) in enumerate(prev):
                if fi > 0 and fj > 0:
                    tr[j] = w_jump * abs(1200 * np.log2(fi / fj)) / 1200
                elif (fi > 0) != (fj > 0):
                    tr[j] = 0.3
            tot = pc + tr
            bk[i] = int(np.argmin(tot)); dk[i] = tot[bk[i]] + ci
        D.append(dk - dk.min()); BP.append(bk)
    f0 = np.zeros(F); vo = np.zeros(F); per = np.zeros(F)
    for k in range(F):
        e = min(F - 1, k + lag)      # backtrack from the best state of frame k+lag
        s = int(np.argmin(D[e]))
        for q in range(e, k, -1):
            s = int(BP[q][s])
        fk = S[k][s][0]
        f0[k] = fk; vo[k] = 1.0 if fk > 0 else 0.0
        per[k] = float(np.clip(1.0 - S[k][s][1], 0, 1)) if fk > 0 else 0.0
    last = 0.0
    for k in range(F):
        if f0[k] > 0:
            last = f0[k]
        else:
            f0[k] = last
    return dict(f0=f0, voiced=vo, periodicity=per, loud_db=loud, centroid=cen)


def model_inputs(f0, loud_db, periodicity, centroid, has_timbre=1.0):
    """the 5 decoder inputs per frame (docs/cortex-dsp.md 3.1)"""
    f0 = np.asarray(f0, np.float64)
    x0 = np.where(f0 > 0, hz_to_midi(np.maximum(f0, 1.0)), 0.0) / 127.0
    x1 = np.clip((np.asarray(loud_db) + 100.0) / 100.0, 0, 1)
    ht = np.broadcast_to(np.asarray(has_timbre, np.float64), f0.shape)
    x2 = np.clip(1.0 - np.asarray(periodicity), 0, 1) * ht
    x3 = np.clip(np.log2(np.maximum(np.asarray(centroid), 1.0) / 100.0) / 7.0, 0, 1) * ht
    return np.stack([x0, x1, x2, x3, ht], -1).astype(np.float32)


def train_features(x_any, sr, swift, notes=None, sweeps=False):
    """Training labels for one recording: f0 from SwiftF0 (centred, MIT, 16 kHz), loudness and centroid from a window centred on
    the frame, periodicity = our NSDF at SwiftF0's period, centred. notes ([start s, len s, midi, vel], our own renders only):
    where SwiftF0 is not sure (confidence < 0.5: short bass notes, below its 47 Hz floor) the played note's pitch is used
    from its start to 0.3 s after its end. Returns (inputs (F,5), f0 Hz, loud dB)."""
    x16 = highpass(resample(x_any, sr, FEAT_SR))
    ends = frame_ends(len(x16))
    F = len(ends)
    r = swift.detect(x16.astype(np.float32), FEAT_SR)
    t = np.asarray(r.timestamps); p = np.asarray(r.pitch_hz); conf = np.asarray(r.confidence)
    ft = ends / FEAT_SR
    good = conf > 0.5
    if good.sum() >= 2:
        lp = np.interp(ft, t[good], np.log2(p[good]))
        f0 = 2 ** lp
    else:
        f0 = np.full(F, 220.0)
    vconf = np.interp(ft, t, conf)
    if sweeps:
        # CX-L2: SwiftF0's 64 ms window cannot follow fast sweeps (Proxima's beam falls 3 to 4 octaves in 80 to 220 ms; SwiftF0
        # is sure on only 43 to 62 % of its loud frames, our Studio tracker calls 83 to 92 % voiced). Where SwiftF0 is unsure
        # and the Studio tracker is voiced, its f0 is the label; the played note is only the last fallback.
        st = track_studio(x16)
        use_st = (vconf < 0.5) & (np.asarray(st['voiced'][:F]) > 0)
        f0 = np.where(use_st, np.asarray(st['f0'][:F]), f0)
        vconf = np.where(use_st, 1.0, vconf)
    if notes:
        nf = np.zeros(F)
        for st, ln, p, _ in sorted(notes):
            a = int(np.floor(st * FRAME_RATE)); b = min(F, int(np.ceil((st + ln + 0.3) * FRAME_RATE)))
            nf[max(a, 0):b] = midi_to_hz(p)
        use = (vconf < 0.5) & (nf > 0)
        f0 = np.where(use, nf, f0)
    loud, cen = loudness_centroid(x16, ends + LWIN // 2)
    # periodicity at SwiftF0's period, window centred on the frame (ends at n + tau)
    per = np.zeros(F)
    tau = np.clip(FEAT_SR / f0, TAU_MIN, TAU_MAX)
    ce = np.concatenate([[0.0], np.cumsum(x16 * x16)])
    for k in range(F):
        T = int(round(tau[k])); n = ends[k] + T
        if n - 2 * T < 0 or n > len(x16):
            continue
        a = x16[n - T:n]; b = x16[n - 2 * T:n - T]
        m = (a * a).sum() + (b * b).sum()
        if m > 1e-12:
            per[k] = max(0.0, 2 * (a * b).sum() / m)
    per = np.where(vconf > 0.5, per, np.minimum(per, 0.3))
    return model_inputs(f0, loud, per, cen, 1.0), f0, loud
