# task BH1 run 1: the collapse core of the Black Hole device (docs/black-hole-device.md 2.1), as a prototype.
# Two engines: 'Live' (the two-pass exact bank, no latency) and 'Deep' (STFT 1024 / 256). The control law (detector,
# fall, gain) is ONE function, collapse_ctl, run at the sample rate for Live and at the hop rate for Deep; the onsets
# always come from the time-domain detector (a Linkwitz-Riley ladder that is only measured, never heard).
# docs/black-hole-dsp.md section 1 is the written form of this file; the constants C below are the decided ones.
import numpy as np
from numba import njit
from scipy import signal

SR = 44100

# ---- decided constants (run 1) ----------------------------------------------------------------------------------
C = dict(
    f_lo=70.0, f_hi=14000.0,      # the first and last crossover of the Live bank (Hz)
    ref_hold=0.0,                 # a wait before the follower falls: tested (20 to 50 ms), no gain, so 0 = not used
    span_ext=0.125,               # the span reaches K/8 bands further on each side
    span_s=0.020,                 # inside the span of the bands that fired in the last 20 ms a broad hit takes every band
    live_max=24,                  # Live uses min(Grain, 24) bands
    env_att=(0.35, 0.0002, 0.004),  # envelope attack time = clamp(0.35 / fc, 0.2 ms, 4 ms)
    env_rel=(3.0, 0.003, 0.040),    # envelope release time = clamp(3 / fc, 3 ms, 40 ms)
    ref_up=0.015, ref_dn=0.100,   # the slow follower: 15 ms up, 100 ms down
    thr_abs_db=-66.0,             # a band below this never triggers
    lock_s=0.040,                 # no second onset inside 40 ms
    pk_s=0.005,                   # the peak is tracked through Hold and at least 5 ms
    open_s=0.0005,                # gain opens with a 0.5 ms one-pole (after a grid or sidechain trigger: the close time)
    close=(0.5, 0.004, 0.008),    # gain closes with clamp(0.5 / fc, 4 ms, 8 ms)
    link_s=0.008, link_frac=0.125, link_sense=0.25,   # a broad hit (1/8 of the bands inside 8 ms) pulls in bands rising Sense/4
    exp_lambda=5.0,               # the exponential shape's rate
    p_mid=1.5, p_span=3.0,        # gain = r ^ p, p = p_mid * p_span ^ ((50 - Edge) / 50)
)

DEFAULTS = dict(mass=60, depth=-90, sense=6, hold=20, tex=80, hor=180, plunge=70, edge=50, trig='Onsets',
                grid_s=0.25, tilt=0, tstr=1, grain=32, q='Live')


def clamp3(k, lo, hi, fc):
    return np.clip(k / fc, lo, hi)


# ---- band layout: equal steps on the ERB-rate scale ------------------------------------------------------------
def erb_rate(f):
    return 21.4 * np.log10(1 + 0.00437 * np.asarray(f, float))


def erb_inv(e):
    return (10 ** (np.asarray(e, float) / 21.4) - 1) / 0.00437


def live_edges(K, c=C):
    """K bands -> K-1 crossovers, equal ERB steps from f_lo to f_hi."""
    return erb_inv(np.linspace(erb_rate(c['f_lo']), erb_rate(c['f_hi']), K - 1))


def band_centres(edges, sr=SR):
    lo = np.concatenate([[edges[0] * 0.6], edges])
    hi = np.concatenate([edges, [min(edges[-1] * 1.3, sr * 0.45)]])
    return np.sqrt(lo * hi)


def log_edges(K, c=C):
    return np.geomspace(c['f_lo'], c['f_hi'], K - 1)


# ---- Live bank A (decided): Linkwitz-Riley 4 ladder, all-pass compensated sum ----------------------------------
def _bw2(fc, kind, sr):
    return signal.butter(2, fc, kind, fs=sr, output='sos')


def _ap2(fc, sr):
    """Second-order all-pass with the Butterworth poles (Q = 0.7071): the phase of LP4 + HP4 of one LR4 crossover."""
    w = 2 * np.pi * fc / sr; al = np.sin(w) / (2 * np.sqrt(0.5)); cw = np.cos(w)
    b = np.array([1 - al, -2 * cw, 1 + al]); a = np.array([1 + al, -2 * cw, 1 - al])
    return np.concatenate([b / a[0], a / a[0]])[None, :]


def lr4_split(x, edges, sr=SR):
    K = len(edges) + 1; B = np.empty((K, len(x))); rest = x
    for k, fc in enumerate(edges):
        lp = _bw2(fc, 'low', sr); hp = _bw2(fc, 'high', sr)
        B[k] = signal.sosfilt(lp, signal.sosfilt(lp, rest))
        rest = signal.sosfilt(hp, signal.sosfilt(hp, rest))
    B[K - 1] = rest
    return B


def lr4_sum(B, edges, sr=SR):
    """y1 = b1; yk = AP_k(y(k-1)) + bk for k = 2..K-1; y = y(K-1) + bK. With all gains 1 the result is an all-pass of x."""
    y = B[0].copy()
    for k in range(1, len(edges)):
        y = signal.sosfilt(_ap2(edges[k], sr), y) + B[k]
    return y + B[-1]


# ---- Live audio path (decided): the two-pass exact bank ---------------------------------------------------------
# Pass 1: bands from differences of 2nd-order Butterworth low passes, each times sqrt(G). Pass 2: bands from
# differences of 2nd-order Butterworth high passes on pass 1's output, each times sqrt(G). Each pass sums to exactly
# its input when the gains are equal, so equal gains g give g * x: no phase change, no smear, nothing to compensate.
def exact_two_pass(x, G, edges, sr=SR):
    rg = np.sqrt(G); K = len(edges) + 1
    y = np.zeros(len(x)); prev = np.zeros(len(x))
    for k in range(K - 1):
        lp = signal.sosfilt(_bw2(edges[k], 'low', sr), x); y += rg[k] * (lp - prev); prev = lp
    y += rg[K - 1] * (x - prev)
    z = np.zeros(len(x)); prev = np.zeros(len(x))
    for k in range(K - 2, -1, -1):
        hp = signal.sosfilt(_bw2(edges[k], 'high', sr), y); z += rg[k + 1] * (hp - prev); prev = hp
    return z + rg[0] * (y - prev)


# ---- Live bank B (compared, not chosen): subtractive, exact sum ------------------------------------------------
def sub_split(x, edges, sr=SR):
    K = len(edges) + 1; B = np.empty((K, len(x))); prev = np.zeros(len(x))
    for k, fc in enumerate(edges):
        lp = signal.sosfilt(signal.butter(4, fc, 'low', fs=sr, output='sos'), x)
        B[k] = lp - prev; prev = lp
    B[K - 1] = x - prev
    return B


# ---- the fall shape --------------------------------------------------------------------------------------------
def shape_table(plunge, n=257, c=C):
    """r(u), u = 0..1. Plunge 0 = exponential, 50 = straight line, 100 = free fall from rest."""
    u = np.linspace(0, 1, n); lam = c['exp_lambda']
    r_exp = (np.exp(-lam * u) - np.exp(-lam)) / (1 - np.exp(-lam))
    r_lin = 1 - u
    rr = np.linspace(0, 1, 4097)
    uu = (2 / np.pi) * (np.arccos(np.sqrt(rr)) + np.sqrt(rr * (1 - rr)))       # falls from 1 (r=0) to 0 (r=1)
    r_ff = np.interp(u, uu[::-1], rr[::-1])
    a = plunge / 50.0
    return ((1 - a) * r_exp + a * r_lin) if a <= 1 else ((2 - a) * r_lin + (a - 1) * r_ff)


def edge_power(edge, c=C):
    return c['p_mid'] * c['p_span'] ** ((50 - edge) / 50.0)


def mass_terms(P):
    """Mass -> (floor as a gain, Hold in s, time factor)."""
    m = P['mass'] / 100.0
    d = 10 ** (P['depth'] * min(m, 1.0) / 20)
    over = max(0.0, m - 1.0) / 0.5
    return d, P['hold'] / 1000.0 * (1 - over), 1 - 0.6 * over


def tidal(P, pos):
    return 2.0 ** (-(P['tilt'] / 100.0) * (2 * pos - 1) * P['tstr'] / 2)


# ---- the control law -------------------------------------------------------------------------------------------
@njit(cache=True)
def collapse_ctl(E, ca, cr, c_up, c_dn, thr_abs, lock_n, pk_n, span_n, hold_n, Tn, tab, p, d, tex, sense, use_on,
                 ticks, c_open, c_close, link_n, link_min, sense_link, refh_n, ext, pw):
    """E [K, n] band levels. ticks [K, n]: outside triggers (grid, sidechain, or the Live detector's onsets in Deep).
    Returns the smoothed gains G, the radii R and the onset flags ON (1 own, 2 linked, 3 outside)."""
    K, n = E.shape
    G = np.empty((K, n)); R = np.empty((K, n)); ON = np.zeros((K, n), np.uint8)
    nt = len(tab) - 1
    e = np.zeros(K); s = np.zeros(K); pk = np.zeros(K); gs = np.full(K, d ** pw)   # pw (run 2): the smoother runs on gain ^ pw
    since = np.full(K, 1 << 40)      # steps since the last trigger: the fall clock
    age = np.full(K, 1 << 40)        # steps since the last onset
    own = np.full(K, 1 << 40)        # steps since the band's own onset
    grid = np.zeros(K, np.uint8)     # the last onset came from outside: the clock is not moved by peaks
    hc = np.zeros(K, np.int64)       # steps the envelope has been under the slow follower
    for i in range(n):
        nown = 0
        for k in range(K):                                        # 1: envelope, slow follower, onsets
            a = E[k, i]
            e[k] += (a - e[k]) * (ca[k] if a > e[k] else cr[k])
            if e[k] > s[k]:
                s[k] += (e[k] - s[k]) * c_up; hc[k] = 0
            else:
                hc[k] += 1
                if hc[k] > refh_n:
                    s[k] += (e[k] - s[k]) * c_dn
            own[k] += 1; age[k] += 1; since[k] += 1
            if ticks[k, i] != 0:
                since[k] = 0; age[k] = 0; s[k] = e[k]; pk[k] = e[k]; ON[k, i] = 3; grid[k] = 1
            elif use_on and age[k] >= lock_n and e[k] > thr_abs and e[k] > s[k] * sense:
                since[k] = 0; age[k] = 0; own[k] = 0; s[k] = e[k]; pk[k] = e[k]; ON[k, i] = 1; grid[k] = 0
            if own[k] < link_n:
                nown += 1
        if use_on and nown >= link_min:                           # 2: a broad hit pulls bands in
            kmin = K; kmax = -1                                   # the span of the bands that fired in the last 20 ms
            for k in range(K):
                if age[k] < span_n and grid[k] == 0:
                    if k < kmin:
                        kmin = k
                    kmax = k
            for k in range(K):
                if age[k] >= lock_n and e[k] > thr_abs and ((k >= kmin - ext and k <= kmax + ext) or e[k] > s[k] * sense_link):
                    since[k] = 0; age[k] = 0; s[k] = e[k]; pk[k] = e[k]; ON[k, i] = 2; grid[k] = 0
        for k in range(K):                                        # 3: the peak, the fall and the gain
            if age[k] < lock_n and e[k] > s[k]:
                s[k] = e[k]
            if e[k] > pk[k] and since[k] < hold_n[k] + pk_n:
                pk[k] = e[k]
            u = (since[k] - hold_n[k]) / Tn[k]
            if u <= 0.0:
                r = 1.0
            elif u >= 1.0:
                r = 0.0
            else:
                x = u * nt; j = int(x); r = tab[j] + (tab[j + 1] - tab[j]) * (x - j)
            g = d + (1.0 - d) * r ** p
            gp = 1.0
            if pk[k] <= 0.0:
                gp = g                                            # never triggered: no peak to press to
            elif e[k] > pk[k] * g:
                gp = pk[k] * g / e[k]
            gt = (g ** tex * gp ** (1.0 - tex)) ** pw
            gs[k] += (gt - gs[k]) * ((c_close[k] if grid[k] == 1 else c_open) if gt > gs[k] else c_close[k])
            G[k, i] = gs[k] ** (1.0 / pw); R[k, i] = r
    return G, R, ON


def _coef(tau, fs):
    return 1.0 - np.exp(-1.0 / (np.maximum(tau, 1e-6) * fs))


def grid_ticks(P, K, n, fs):
    t = np.zeros((K, n), np.uint8)
    if P['trig'] in ('Grid', 'Both'):
        t[:, np.unique(np.round(np.arange(0, n / fs, P['grid_s']) * fs).astype(np.int64).clip(0, n - 1))] = 1
    return t


def run_ctl(E, fs, fc, P, c=C, ticks=None, use_on=None, pw=1.0):
    K, n = E.shape
    d, hold_s, tf = mass_terms(P)
    pos = np.arange(K) / max(1, K - 1)
    T = np.maximum(P['hor'] / 1000.0 * tidal(P, pos) * tf, 1.0 / fs)
    if P['mass'] <= 0:
        T = np.full(K, 1e9)
    if ticks is None:
        ticks = grid_ticks(P, K, n, fs)
    if use_on is None:
        use_on = P['trig'] in ('Onsets', 'Both')
    return collapse_ctl(
        np.ascontiguousarray(E), _coef(clamp3(*c['env_att'], fc), fs), _coef(clamp3(*c['env_rel'], fc), fs),
        _coef(c['ref_up'], fs), _coef(c['ref_dn'], fs), 10 ** (c['thr_abs_db'] / 20),
        int(round(c['lock_s'] * fs)), int(round(c['pk_s'] * fs)), int(round(c['span_s'] * fs)),
        np.full(K, hold_s * fs), T * fs, shape_table(P['plunge']), edge_power(P['edge']), d,
        1 - (1 - P['tex'] / 100.0) * min(1.0, P['mass'] / 100.0), 10 ** (P['sense'] / 20), use_on, ticks,
        _coef(c['open_s'], fs), _coef(clamp3(*c['close'], fc), fs),
        max(1, int(round(c['link_s'] * fs))), max(3, int(np.ceil(K * c['link_frac']))),
        10 ** (P['sense'] * c['link_sense'] / 20), int(round(c['ref_hold'] * fs)), int(round(K * c['span_ext'])), float(pw))


# ---- Live ------------------------------------------------------------------------------------------------------
def live(x, P, sr=SR, bank='exact', layout='erb', c=C, want=False):
    """bank: 'exact' = LR4 ladder for the detector only + the two-pass exact bank for the sound (decided);
    'lr4' = the ladder for both (all-pass smear); 'sub' = a 4th-order subtractive bank for both."""
    K = int(np.clip(P['grain'], 8, c['live_max']))
    edges = live_edges(K, c) if layout == 'erb' else log_edges(K, c)
    fc = band_centres(edges, sr)
    B = sub_split(x, edges, sr) if bank == 'sub' else lr4_split(x, edges, sr)
    G, R, ON = run_ctl(np.abs(B), float(sr), fc, P, c=c)
    y = exact_two_pass(x, G, edges, sr) if bank == 'exact' else lr4_sum(B * G, edges, sr) if bank == 'lr4' else np.sum(B * G, axis=0)
    return (y, dict(G=G, R=R, ON=ON, B=B, fc=fc, edges=edges)) if want else y


# ---- Deep ------------------------------------------------------------------------------------------------------
def deep_bands(K, N, sr=SR):
    """Bin groups: ERB steps from 0 to sr/2, each group at least one bin wide. Returns the first bin of each group."""
    NH = N // 2 + 1
    e = erb_inv(np.linspace(0, erb_rate(sr / 2), K + 1))[:-1]
    start = []; last = -1
    for f in e:
        b = max(int(round(f / (sr / N))), last + 1)
        if b >= NH:
            break
        start.append(b); last = b
    return np.array(start)


def deep(x, P, sr=SR, N=1024, OS=4, c=C, want=False, look=0.25):  # decided: N 1024, hop 256, look 1/4
    """STFT engine. The onsets come from the Live detector (time domain, min(Grain, 24) bands, exact to the sample);
    the fall, the press and the gains run per bin group at the hop rate. A frame takes the onsets up to
    look * N samples after its centre (the engine has them: its latency is N)."""
    H = N // OS; NH = N // 2 + 1
    win = signal.get_window('hann', N, fftbins=True)
    pad = np.concatenate([np.zeros(N), x, np.zeros(2 * N)])
    nf = (len(pad) - N) // H + 1
    idx = np.arange(N)[None, :] + H * np.arange(nf)[:, None]
    X = np.fft.rfft(pad[idx] * win, axis=1)                                   # [nf, NH]
    start = deep_bands(int(P['grain']), N, sr); K = len(start)
    stop = np.concatenate([start[1:], [NH]])
    cs = np.concatenate([np.zeros((nf, 1)), np.cumsum(np.abs(X) ** 2, axis=1)], axis=1)
    E = np.sqrt(4 * (cs[:, stop] - cs[:, start]).T / (N * np.sum(win ** 2)))  # [K, nf], a sine reads its amplitude
    fc = np.maximum((start + stop) / 2 * sr / N, 20.0)
    # the Live detector, on the time signal
    KL = int(np.clip(P['grain'], 8, c['live_max'])); edges = live_edges(KL, c)
    _, _, ONL = run_ctl(np.abs(lr4_split(x, edges, sr)), float(sr), band_centres(edges, sr), P, c=c)
    centre = (np.arange(nf) * H - N + N // 2)                                  # frame centres, in samples of x
    last = np.clip(centre + int(look * N), -1, len(x) - 1)                     # onsets up to here belong to the frame
    cum = np.concatenate([np.zeros((KL, 1), np.int64), np.cumsum(ONL != 0, axis=1)], axis=1)
    tl = (np.diff(cum[:, last + 1], axis=1, prepend=0) > 0)                   # [KL, nf]
    ticks = tl[np.searchsorted(edges, fc)].astype(np.uint8)                    # each bin group follows its Live band
    G, R, ON = run_ctl(E, sr / H, fc, P, c=c, ticks=ticks, use_on=False)
    gb = np.repeat(G, stop - start, axis=0).T                                  # [nf, NH]
    yf = np.fft.irfft(X * gb, n=N, axis=1) * win
    y = np.zeros(len(pad))
    np.add.at(y, idx, yf)
    y = y[N:N + len(x)] / (np.sum(win ** 2) / H)
    return (y, dict(G=G, R=R, ON=ON, fc=fc, H=H, E=E)) if want else y


def process(x, P, **kw):
    P = {**DEFAULTS, **P}
    return deep(x, P, **kw) if P['q'] == 'Deep' else live(x, P, **kw)
