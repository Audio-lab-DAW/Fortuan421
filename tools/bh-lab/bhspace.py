# task BH1 run 4: Space, the reverb of Black Hole (contract section 3). docs/black-hole-dsp.md section 4 is the written
# form of this file; the constants C4 are the decided ones. Stereo in, stereo out (the wet signal only; `live4` puts it
# in its place around the engine of bhorbit.py and mixes).
#
#   in -> Mute gate -> (+ Loop return) -> Light delay -> [Curve < 0: 48 rising taps] -> 4 diffusers a channel
#      -> Hold gate -> 16-line network -> two output sums -> colour shelves -> wet
#   each line: delay (drifting, all-pass read) -> one all-pass -> [output sums read here] -> low shelf, high shelf, two resonance bells -> gain
#   the 16 results are mixed by a Hadamard matrix (x 1/4) and written back with the input.
#   Loop return = wet (before the colour shelves) x norm -> limiter -> x Loop; a 20 Hz high pass sits on the input sum;
#   a safety limiter at 0 dB sits on the wet output.
import numpy as np
from numba import njit

SR = 44100

C4 = dict(
    exp_lo=0.05, exp_ratio=160.0,          # Expanse 0..100 % -> size 0.05 x 160^(Expanse / 100): 0.05x .. 8x (60 % = 1.05x)
    lines_ms=(20.3, 22.9, 25.1, 28.3, 31.9, 35.3, 39.7, 43.1, 48.7, 53.9, 59.3, 66.1, 72.7, 80.9, 89.3, 98.9),  # at size 1
    ap_frac=0.31, ap_g=0.5,                # the all-pass inside each line: 0.31 x the line's length, coefficient 0.5
    dif_ms=((3.1, 5.3, 8.9, 13.7), (3.7, 5.9, 9.7, 12.1)),  # input diffusers, left and right, at size 1
    dif_size=(0.5, 2.0),                   # diffuser lengths x clamp(sqrt(size), 0.5, 2)
    dif_g=(0.45, 0.70),                    # diffuser coefficient at Curve 0 and at Curve 100 (and in the inverse half)
    t_base=0.5, t_ratio=120.0, t_size_pow=0.5,   # decay time = 0.5 s x 120^(Curve / 100) x sqrt(size)
    lo_f=350.0, hi_f=2000.0,               # the shelves' corners
    cut_db=6.0, boost=0.5 / 12.0,          # Low / High below 0: decay time x 2^(dB / 6); above: x (1 + 0.5 x dB / 12)
    air=10.0,                              # above 2 kHz the decay rate always has 1 / 10 s added (air)
    colour=0.5,                            # the wet output also gets Low and High as plain shelves at half their dB
    res_q=3.0, res_rate=0.5,               # Resonance 100 %: at 350 Hz and 2 kHz the decay rate drops by 0.5 / T (Q 3 bells)
    drift_ratio=0.007, drift_max=0.004, drift_frac=0.25,  # Drift 100 %: +-12 cents peak; depth <= 4 ms and <= a quarter of the line
    lfo_spread=(0.7, 1.3),                 # line i's rate = Drift rate x (0.7 + 0.6 x frac(i x 0.618))
    inv_taps=48, inv_len=2.0, inv_pow=2.0, inv_t60_frac=0.2, inv_t60=(0.25, 0.6), inv_size=(0.5, 1.5),  # the inverse half
    loop_ceil=0.5, loop_rel=0.2,           # the limiter in the Loop path: ceiling 0.5 (-6 dB), release 200 ms
    hold_ramp=0.050, mute_ramp=0.010,
    out=0.5, comp_pow=0.25, t_ref=2.0,     # output gain = 0.5 x (size x 2 s / (0.5 s x 120^(Curve / 100)))^0.25: half the level change
    out_inv=0.7,                           # the output gain of the inverse half
    wet_ceil=1.0,                          # the safety limiter on the wet output (same follower as the Loop's)
    in_hp=20.0,                            # a first-order high pass on the reverb's input (after the Loop return is added)
    inv_size_max=1.0,                      # the inverse half never uses lines longer than size 1
    in_rows=(5, 10), out_rows=(3, 12),     # the Hadamard rows used as input and output sign patterns (left, right)
)

D4 = dict(sp=0, place='After', curve=50, exp=60, pdel=0, lo=0, hi=0, res=0, drift=20, drate=0.5, loop=0, shold=0, smute=0)


def hadamard(n=16):
    H = np.array([[1.0]])
    while H.shape[0] < n:
        H = np.block([[H, H], [H, -H]])
    return H


def size_of(P, c=C4):
    return c['exp_lo'] * c['exp_ratio'] ** (np.clip(P['exp'], 0, 100) / 100.0)


def decay_time(P, c=C4):
    """Mid decay time in seconds (forward: by Curve and size; inverse: short and fixed)."""
    if P['curve'] < 0:
        return float(np.clip(c['inv_t60_frac'] * swell_len(P, c), *c['inv_t60']))
    return c['t_base'] * c['t_ratio'] ** (P['curve'] / 100.0) * size_of(P, c) ** c['t_size_pow']


def swell_len(P, c=C4):
    """The inverse half: the length of the swell in seconds."""
    return -P['curve'] / 100.0 * c['inv_len'] * float(np.clip(np.sqrt(size_of(P, c)), *c['inv_size']))


def band_time(T, db, c=C4):
    return T * 2.0 ** (db / c['cut_db']) if db <= 0 else T * (1.0 + c['boost'] * db)


def shelf_lo(V, fc, sr):
    """First order, gain V at 0 Hz, 1 at the top, half way (in dB) at fc. Returns b0, b1, a1 (a0 = 1)."""
    K = np.tan(np.pi * fc / sr); s = np.sqrt(V); a0 = 1 + K / s
    return (1 + K * s) / a0, (K * s - 1) / a0, (K / s - 1) / a0


def shelf_hi(V, fc, sr):
    K = np.tan(np.pi * fc / sr); s = np.sqrt(V); a0 = 1 / s + K
    return (s + K) / a0, (K - s) / a0, (K - 1 / s) / a0


def bell(V, f0, Q, sr):
    """RBJ peaking filter, gain V (linear) at f0. Returns b0, b1, b2, a1, a2."""
    A = np.sqrt(V); w = 2 * np.pi * f0 / sr; al = np.sin(w) / (2 * Q); a0 = 1 + al / A
    return (1 + al * A) / a0, -2 * np.cos(w) / a0, (1 - al * A) / a0, -2 * np.cos(w) / a0, (1 - al / A) / a0


def design(P, sr=SR, c=C4, inline=True):
    """Everything the kernel needs, from the knobs."""
    P = {**D4, **P}
    size = size_of(P, c); T = decay_time(P, c)
    lsize = min(size, c['inv_size_max']) if P['curve'] < 0 else size
    lines = np.array(c['lines_ms']) * 1e-3 * lsize * sr                    # samples, fractional
    apl = np.maximum(1, np.round(lines * c['ap_frac'])).astype(np.int64) if inline else np.zeros(16, np.int64)
    tau = (lines + apl) / sr                                              # one turn of line i, seconds
    Tlo, Thi = band_time(T, P['lo'], c), band_time(T, P['hi'], c)
    Thi = 1.0 / (1.0 / Thi + 1.0 / c['air'])
    g = 10 ** (-3 * tau / T)
    Vlo = 10 ** (-3 * tau * (1 / Tlo - 1 / T)); Vhi = 10 ** (-3 * tau * (1 / Thi - 1 / T))
    Vpk = 10 ** (3 * tau * c['res_rate'] * (P['res'] / 100.0) / T)
    FL = np.array([shelf_lo(v, c['lo_f'], sr) for v in Vlo]); FH = np.array([shelf_hi(v, c['hi_f'], sr) for v in Vhi])
    B1 = np.array([bell(v, c['lo_f'], c['res_q'], sr) for v in Vpk]); B2 = np.array([bell(v, c['hi_f'], c['res_q'], sr) for v in Vpk])
    i = np.arange(16); h = (i * 0.6180339887) % 1.0
    rate = P['drate'] * (c['lfo_spread'][0] + (c['lfo_spread'][1] - c['lfo_spread'][0]) * h)
    depth = (P['drift'] / 100.0) * np.minimum(c['drift_ratio'] / (2 * np.pi * rate), c['drift_max']) * sr
    depth = np.minimum(depth, c['drift_frac'] * lines)
    ph0 = 2 * np.pi * ((i * 0.7548776662) % 1.0)
    ds = float(np.clip(np.sqrt(size), *c['dif_size']))
    dif = np.maximum(1, np.round(np.array(c['dif_ms']) * 1e-3 * ds * sr)).astype(np.int64)
    cv = P['curve'] / 100.0
    dg = c['dif_g'][1] if cv < 0 else c['dif_g'][0] + (c['dif_g'][1] - c['dif_g'][0]) * cv
    if cv < 0:                                                            # the inverse half: 48 taps with rising gains
        W = swell_len(P, c) * sr
        j = np.arange(1, c['inv_taps'] + 1)
        tt = np.round(W * (j - 0.5 + 0.35 * (((j * 0.6180339887) % 1.0) - 0.5) * 2) / c['inv_taps']).astype(np.int64)
        tg = (tt / W) ** c['inv_pow']; tg = tg / np.sqrt(np.sum(tg ** 2))
        tg = tg * np.where(j % 2 == 0, 1.0, -1.0)
    else:
        tt = np.zeros(1, np.int64); tg = np.ones(1)
    q = 1 - 10 ** (-6 * np.mean(tau) / T)                                 # the energy one turn loses
    if cv < 0:
        kout = c['out_inv']
    else:
        kout = c['out'] * (size * c['t_ref'] / (c['t_base'] * c['t_ratio'] ** cv)) ** c['comp_pow']
    lnorm = np.sqrt(q / 2.0) / kout                                       # wet x lnorm carries one turn's energy
    H = hadamard(16)
    return dict(lines=lines, apl=apl, g=g, FL=FL, FH=FH, B1=B1, B2=B2, rate=rate, depth=depth, ph0=ph0, dif=dif, dg=dg,
                tt=tt, tg=tg, kout=kout, lnorm=lnorm, T=T, Tlo=Tlo, Thi=Thi, size=size, tau=tau,
                bin=np.stack([H[c['in_rows'][0]], H[c['in_rows'][1]]]) / 4.0,
                cout=np.stack([H[c['out_rows'][0]], H[c['out_rows'][1]]]),
                pre=int(round(P['pdel'] * 1e-3 * sr)), loop=P['loop'] / 100.0,
                csh=[(shelf_lo(10 ** (c['colour'] * P['lo'] / 20), c['lo_f'], sr), shelf_hi(10 ** (c['colour'] * P['hi'] / 20), c['hi_f'], sr))][0])


@njit(cache=True)
def _fwht16(v):
    h = 1
    while h < 16:
        for i in range(0, 16, 2 * h):
            for j in range(i, i + h):
                a = v[j]; b = v[j + h]; v[j] = a + b; v[j + h] = a - b
        h *= 2
    for i in range(16):
        v[i] *= 0.25


@njit(cache=True)
def kernel(x, hold, mute, lines, apl, g, FL, FH, B1, B2, rate, depth, ph0, dif, dg, tt, tg, inverse, kout, lnorm, bin_, cout,
           pre, loop, sr, ceil, c_rel, c_dc, n_hold, n_mute, do_drift_stop):
    n = x.shape[1]
    y = np.zeros((2, n)); red = np.zeros(n)
    NB = 1
    while NB < int(lines.max() + depth.max() + 8):
        NB *= 2
    buf = np.zeros((16, NB)); wp = 0
    apb = np.zeros((16, max(1, int(apl.max())) + 1)); api = np.zeros(16, np.int64)
    apz = np.zeros(16)                                   # the all-pass read's last output
    zl = np.zeros((16, 2)); zh = np.zeros((16, 2)); z1 = np.zeros((16, 4)); z2 = np.zeros((16, 4))
    ph = ph0.copy()
    NP = 1
    while NP < pre + 2:
        NP *= 2
    pbuf = np.zeros((2, NP)); pw = 0
    NT = 1
    while NT < int(tt.max()) + 2:
        NT *= 2
    tbuf = np.zeros((2, NT)); tw = 0
    dbuf = np.zeros((2, 4, int(dif.max()) + 1)); di = np.zeros((2, 4), np.int64)
    fb = np.zeros(2); dcx = np.zeros(2); dcy = np.zeros(2); env = 0.0; rr = np.zeros(16)
    hg = 0.0; mg = 1.0
    f = np.zeros(16); s = np.zeros(16)
    two_pi = 2 * np.pi
    for i in range(n):
        # the gates (linear ramps)
        if hold[i] != 0:
            hg = min(1.0, hg + 1.0 / n_hold)
        else:
            hg = max(0.0, hg - 1.0 / n_hold)
        if mute[i] != 0:
            mg = max(0.0, mg - 1.0 / n_mute)
        else:
            mg = min(1.0, mg + 1.0 / n_mute)
        d = np.zeros(2)
        for ch in range(2):
            u = x[ch, i] * mg + loop * fb[ch]
            hp = u - dcx[ch] + c_dc * dcy[ch]; dcx[ch] = u; dcy[ch] = hp; u = hp     # 20 Hz high pass
            pbuf[ch, pw] = u
            v = pbuf[ch, (pw - pre) & (NP - 1)]
            if inverse:
                tbuf[ch, tw] = v
                a = 0.0
                for j in range(tt.shape[0]):
                    a += tg[j] * tbuf[ch, (tw - tt[j]) & (NT - 1)]
                v = a
            for k in range(4):                                   # the diffusers (lattice all-pass)
                m = dif[ch, k]; idx = di[ch, k]
                dl = dbuf[ch, k, idx]
                w = v - dg * dl
                v = dg * w + dl
                dbuf[ch, k, idx] = w
                di[ch, k] = idx + 1 if idx + 1 < m else 0
            d[ch] = v * (1.0 - hg)
        pw = (pw + 1) & (NP - 1); tw = (tw + 1) & (NT - 1)
        # the 16 lines
        for k in range(16):
            if not (do_drift_stop and hg >= 1.0):
                ph[k] += two_pi * rate[k] / sr * (1.0 - hg if do_drift_stop else 1.0)
                if ph[k] > two_pi:
                    ph[k] -= two_pi
            dd = lines[k] + depth[k] * np.sin(ph[k]) - 0.1
            m = int(np.floor(dd)); fr = dd - m + 0.1               # 0.1 <= fr < 1.1
            a = (1.0 - fr) / (1.0 + fr)
            r = a * (buf[k, (wp - m) & (NB - 1)] - apz[k]) + buf[k, (wp - m - 1) & (NB - 1)]
            apz[k] = r
            if apl[k] > 0:                                         # the all-pass inside the line
                idx = api[k]; dl = apb[k, idx]
                w = r - 0.5 * dl
                r = 0.5 * w + dl
                apb[k, idx] = w
                api[k] = idx + 1 if idx + 1 < apl[k] else 0
            rr[k] = r
            # low shelf, high shelf, two bells, gain
            t = FL[k, 0] * r + zl[k, 0]; zl[k, 0] = FL[k, 1] * r - FL[k, 2] * t
            u = FH[k, 0] * t + zh[k, 0]; zh[k, 0] = FH[k, 1] * t - FH[k, 2] * u
            t = B1[k, 0] * u + z1[k, 0]; z1[k, 0] = B1[k, 1] * u - B1[k, 3] * t + z1[k, 1]; z1[k, 1] = B1[k, 2] * u - B1[k, 4] * t
            u = B2[k, 0] * t + z2[k, 0]; z2[k, 0] = B2[k, 1] * t - B2[k, 3] * u + z2[k, 1]; z2[k, 1] = B2[k, 2] * t - B2[k, 4] * u
            f[k] = (1.0 - hg) * g[k] * u + hg * r                  # Hold: the raw read, gain 1
        o0 = 0.0; o1 = 0.0
        for k in range(16):
            o0 += cout[0, k] * rr[k]; o1 += cout[1, k] * rr[k]; s[k] = f[k]
        _fwht16(s)
        for k in range(16):
            buf[k, wp] = s[k] + bin_[0, k] * d[0] + bin_[1, k] * d[1]
        wp = (wp + 1) & (NB - 1)
        y[0, i] = kout * o0; y[1, i] = kout * o1
        # the Loop return: norm and limiter (both channels share the gain; the wet itself is held under the ceiling too)
        e = max(abs(y[0, i]), abs(y[1, i])) * max(1.0, lnorm)
        env = max(e, env * c_rel)
        gr = min(1.0, ceil / (env + 1e-30))
        fb[0] = y[0, i] * lnorm * gr; fb[1] = y[1, i] * lnorm * gr
        red[i] = gr
    return y, red


def space(x, P, sr=SR, c=C4, hold=None, mute=None, inline=True, want=False):
    """The wet signal. x: [2, n]. hold, mute: None (the knob's value all along) or arrays of 0 / 1 per sample."""
    from scipy import signal
    P = {**D4, **P}
    n = x.shape[1]
    hold = np.full(n, int(P['shold']), np.uint8) if hold is None else hold.astype(np.uint8)
    mute = np.full(n, int(P['smute']), np.uint8) if mute is None else mute.astype(np.uint8)
    d = design(P, sr, c, inline)
    y, red = kernel(np.ascontiguousarray(x, dtype=np.float64), hold, mute, d['lines'], d['apl'], d['g'], d['FL'], d['FH'], d['B1'],
                    d['B2'], d['rate'], d['depth'], d['ph0'], d['dif'], d['dg'], d['tt'], d['tg'], P['curve'] < 0, d['kout'], d['lnorm'],
                    d['bin'], d['cout'], d['pre'], d['loop'], float(sr), c['loop_ceil'], np.exp(-1.0 / (c['loop_rel'] * sr)),
                    1.0 - 2 * np.pi * c['in_hp'] / sr, max(1, int(c['hold_ramp'] * sr)), max(1, int(c['mute_ramp'] * sr)), True)
    (l0, l1, la), (h0, h1, ha) = d['csh']
    y = signal.lfilter([h0, h1], [1, ha], signal.lfilter([l0, l1], [1, la], y, axis=1), axis=1)
    y = limit(y, c['wet_ceil'], np.exp(-1.0 / (c['loop_rel'] * sr)))
    return (y, d, red) if want else y


@njit(cache=True)
def limit(y, ceil, c_rel):
    """The safety limiter: a peak follower (instant up, 200 ms down) over both channels, gain = min(1, ceiling / follower)."""
    env = 0.0; z = np.empty_like(y)
    for i in range(y.shape[1]):
        env = max(max(abs(y[0, i]), abs(y[1, i])), env * c_rel)
        gr = min(1.0, ceil / (env + 1e-30))
        z[0, i] = y[0, i] * gr; z[1, i] = y[1, i] * gr
    return z


def mix(dry, wet, sp):
    """Space 0..100 %: equal power between dry and wet."""
    a = np.clip(sp, 0, 100) / 100.0 * np.pi / 2
    return np.cos(a) * dry + np.sin(a) * wet


def live4(x, P, sr=SR, **kw):
    """The whole device in Live with Space in its place. x: [n] or [2, n]; returns [2, n]."""
    import bhorbit as O
    P4 = {**D4, **P}
    xs = np.vstack([x, x]) if x.ndim == 1 else x
    if P4['sp'] <= 0:
        return O.live3(xs, P, sr)
    if P4['place'] == 'Before':
        return O.live3(mix(xs, space(xs, P4, sr, **kw), P4['sp']), P, sr)
    y, w = O.live3(xs, {**P, 'listen': 'All', 'hout': 0}, sr, want=True)
    if P4['place'] == 'Hawking':
        return w['core'] + w['ring'] + w['ghost'] + w['orbit'] + mix(w['hawk'], space(w['hawk'], P4, sr, **kw), P4['sp'])
    main = w['core'] + w['ring'] + w['ghost'] + w['orbit']
    return mix(main, space(main, P4, sr, **kw), P4['sp']) + w['hawk']
