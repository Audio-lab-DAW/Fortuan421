# Quasar sound lab (task QS1): reference code for the generators, from the real formulas.
# Run 1: Binary (the inspiral chirp) and Ring (quasinormal modes), and the Fate Merge. docs/quasar-dsp.md has the same
# formulas in words. Everything here is plain per-sample code so the engine lane (QS2) can copy the order of operations.
import numpy as np
from numba import njit

SR = 44100
TSUN = 4.925490947e-6          # G M_sun / c^3 in seconds

# ---- Ring: Berti, Cardoso and Will 2006 (arXiv gr-qc/0512160), tables VIII to X: F = f1 + f2 (1-a)^f3 = 2 pi f M,
#      Q = q1 + q2 (1-a)^q3 = pi f tau. Rows checked against the paper on 6 Dec 2026.
QNM = {
    '220': (1.5251, -1.1568, 0.1292, 0.7000, 1.4187, -0.4990),
    '330': (1.8956, -1.3043, 0.1818, 0.9000, 2.3430, -0.4810),
    '440': (2.3000, -1.5056, 0.2244, 1.1929, 3.1191, -0.4825),
    '210': (0.6000, -0.2339, 0.4175, -0.3000, 2.3561, -0.2277),
    '221': (1.3673, -1.0260, 0.1628, 0.1000, 0.5436, -0.4731),
    '222': (1.3223, -1.0257, 0.1860, -0.1000, 0.4206, -0.4256),
}
MODE_ORDER = ('220', '330', '440', '210', '221', '222')   # Modes 1..4 = the first four; Overtones = the last two


def qnm_F(mode, a):
    f1, f2, f3 = QNM[mode][:3]
    return f1 + f2 * (1.0 - a) ** f3


def qnm_Q(mode, a):
    q1, q2, q3 = QNM[mode][3:]
    return max(0.3, q1 + q2 * (1.0 - a) ** q3)


def echeverria_F(a):            # Echeverria 1989: the older, simpler fit of the 2,2,0 mode
    return 1.0 - 0.63 * (1.0 - a) ** 0.3


def echeverria_Q(a):
    return 2.0 * (1.0 - a) ** -0.45


# ---- What the mass ratio does to the merger (two holes without spin of their own)
def sym_ratio(q):               # q = m2/m1 <= 1; nu = 1/4 for equal masses
    return q / (1.0 + q) ** 2


def final_spin(nu):             # Barausse and Rezzolla 2009, no initial spins: 0.686 for equal masses
    return nu * (2.0 * np.sqrt(3.0) - 3.871 * nu + 4.028 * nu * nu)


def final_mass(nu):             # Barausse, Morozova, Rezzolla 2012, no spins: 0.9516 for equal masses
    return 1.0 - (1.0 - np.sqrt(8.0 / 9.0)) * nu - 0.5436 * nu * nu


def peak_omega(nu):             # the wave's angular frequency (times the total mass) when it is loudest (Pan et al. 2011)
    return 0.2733 + 0.2316 * nu + 0.4463 * nu * nu


def kappa(q):                   # pitch at the loudest moment / pitch of the ring that follows (same real hole)
    nu = sym_ratio(q)
    return peak_omega(nu) * final_mass(nu) / qnm_F('220', final_spin(nu))


def kappa_fit(q):               # the cheap form for the engine: a line in nu (run1_measure.py prints the error)
    return KAP0 + KAP1 * sym_ratio(q)


KAP0, KAP1 = 0.7433, -0.3843

# ---- The inspiral law, real units
def tau_to_merge(f_gw, mchirp_sun):          # seconds left when the wave is at f_gw (Peters 1964, circular orbit)
    return 5.0 / 256.0 * (np.pi * f_gw) ** (-8.0 / 3.0) * (mchirp_sun * TSUN) ** (-5.0 / 3.0)


def cycles_between(f1, f2, mchirp_sun):      # wave cycles while the pitch climbs from f1 to f2
    k = (mchirp_sun * TSUN) ** (-5.0 / 3.0) / (32.0 * np.pi ** (8.0 / 3.0))
    return k * (f1 ** (-5.0 / 3.0) - f2 ** (-5.0 / 3.0))


def chirp_mass(m1, m2):
    return (m1 * m2) ** 0.6 / (m1 + m2) ** 0.2


# ---- Eccentric orbits (Peters 1964): the exact link between the orbit's size and its eccentricity
def peters_forb(e):             # orbital frequency, up to a constant, as a function of e while the orbit decays
    a = e ** (12.0 / 19.0) / (1.0 - e * e) * (1.0 + 121.0 / 304.0 * e * e) ** (870.0 / 2299.0)
    return a ** -1.5


# ---- Higher wave modes: leading post-Newtonian terms (Blanchet 2014, Living Reviews, the plus and cross polarisations
#      to first order), relative to the main tone at twice the orbit. v = orbital speed / c, s = sin(Tilt), c = cos(Tilt).
def harmonic_weights(q, tilt_deg, harm, v):
    nu = sym_ratio(q); delta = (1.0 - q) / (1.0 + q)
    c = np.cos(np.radians(tilt_deg)); s0 = np.sin(np.radians(tilt_deg))
    s = np.sqrt(s0 * s0 + 0.09)             # floor [tuned]: seen from above the real modes vanish; keep a little
    K = 5.0 * harm                          # Harmonics 20 % = the real strength, 100 % = five times
    a1p = K * delta * v * s * (5.0 + c * c) / 8.0      # at the orbit's own pitch (an octave below), in plus
    a1x = K * delta * v * s * 0.75 * c                 # the same in cross
    a3 = K * 1.125 * delta * v * s                     # a fifth above (3 x the orbit); times the main tone's angle factor
    a4 = K * (4.0 / 3.0) * (1.0 - 3.0 * nu) * v * v * s * s   # an octave above (4 x the orbit)
    return a1p, a1x, a3, a4


RING_BASE = np.array([1.0, 0.35, 0.20, 0.25, 1.2, 0.8])     # mode levels at Ratio 1 [tuned]; 221 and 222 scale with Overtones
RING_DELTA = np.array([0.0, 0.44, 0.0, 0.43, 0.0, 0.0])     # the real extra for unequal masses (times delta)


def ring_modes(f_note, P, sr=SR):
    """frequency, decay time, amplitude of the six modes. The note is always the 2,2,0 tone."""
    a = min(0.998, max(0.0, P['rspin'])); nm = int(round(P['rmodes'])); ov = P['rover'] / 100.0
    st = P['rstrike'] / 100.0; ln = P['rlen'] / 100.0
    delta = (1.0 - P['bratio']) / (1.0 + P['bratio'])
    F0 = qnm_F('220', a)
    f = np.zeros(6); tau = np.zeros(6); A = np.zeros(6)
    for i, m in enumerate(MODE_ORDER):
        f[i] = f_note * qnm_F(m, a) / F0
        tau[i] = qnm_Q(m, a) / (np.pi * f[i]) * ln
        on = (i == 0) or (i < 4 and i < nm) or (i >= 4)
        lev = RING_BASE[i] + RING_DELTA[i] * delta
        if i >= 4:
            lev *= ov * (0.5 + 0.5 * st)
        top = min(1.0, max(0.0, (0.45 * sr - f[i]) / (0.08 * sr)))
        A[i] = lev * top if on else 0.0
    return f, tau, A


DEFAULTS = dict(bin=-6.0, btime=0.8, bratio=0.8, bstart=3.0, becc=0.0, btilt=30.0, bharm=20.0, bwave=0.0, bcurve=0.0,
                rng=-6.0, rspin=0.7, rmodes=2, rover=30.0, rstrike=60.0, rlen=100.0)


def db(x):
    return 10.0 ** (x / 20.0) if x > -89.9 else 0.0


@njit(cache=True)
def _ln_peters(e):              # ln of the orbital pitch as a function of e (Peters 1964, eq. 5.11), and its slope
    k = 121.0 / 304.0
    v = -1.5 * (12.0 / 19.0 * np.log(e) + 870.0 / 2299.0 * np.log(1.0 + k * e * e) - np.log(1.0 - e * e))
    d = -1.5 * (12.0 / 19.0 / e + 870.0 / 2299.0 * 2.0 * k * e / (1.0 + k * e * e) + 2.0 * e / (1.0 - e * e))
    return v, d


@njit(cache=True)
def _merge_loop(n_tot, sr, f_note, T, tau_e, kap, e0, u0, c, w, g_bin, g_rng, tau_g, tau_r, s0, tau_x, v_pk,
                mf, mtau, mA, ring_only, theta, bright, curve, span):
    M = np.zeros(n_tot); S = np.zeros(n_tot); F = np.zeros(n_tot); SEP = np.zeros(n_tot)
    phi = 0.0
    f_pk = kap * f_note
    aP = 0.5 * (1.0 + c * c); aX = c
    a1p, a1x, a3, a4 = w
    k4 = kap ** 4
    nm = len(mf)
    zr = np.zeros(nm); zi = np.zeros(nm); cr = np.zeros(nm); ci = np.zeros(nm)
    struck = False; nS = 0
    e = min(0.9, e0); lp0 = _ln_peters(e)[0] if e0 > 0 else 0.0; dec_e = np.exp(-1.0 / (tau_x * sr))
    nT = int(round(T * sr))
    t_in = min(0.030, max(0.005, 1.0 / (f_pk * u0 ** -0.375)))
    ramp = max(8, int(0.00036 * sr))        # the strike's own fade-in, 0.36 ms: band-limits a hard start
    for n in range(n_tot):
        t = n / sr
        if (not ring_only) and n < nT:
            u = 1.0 + (T - t) / tau_e
            o = 0.375 * np.log2(u)          # octaves below the loudest moment: the real law ...
            if curve > 0:                   # ... or bent toward an even climb (Curve; not physics, for risers)
                o += curve * (span * (1.0 - t / T) - o)
            s8 = 2.0 ** (-o / 3.0)          # everything follows from this one number (= u^(-1/8) on the real law)
            f = f_pk * s8 * s8 * s8         # pitch ~ u^(-3/8)
            A = s8 * s8                     # loudness ~ pitch^(2/3) = u^(-1/4)
            v = v_pk * s8                   # orbital speed ~ pitch^(1/3)
            if e0 > 0 and n % 32 == 0:      # the orbit rounds off as it shrinks: Peters' exact relation, two Newton
                target = lp0 + 0.6931471805599453 * (span - o)      # steps from the last value (for small e: e ~ pitch^(-19/18))
                for it in range(2):
                    lv, ld = _ln_peters(e)
                    e = min(0.9, max(1e-4, e - (lv - target) / ld))
            g = g_bin
            if t < t_in:                    # the note-on: a raised-cosine fade-in, one starting period (5 to 30 ms)
                g *= 0.5 - 0.5 * np.cos(np.pi * t / t_in)
            SEP[n] = 1.0 / (s8 * s8)        # the two holes' distance ~ pitch^(-2/3), 1 at the merge (for the display)
        else:
            x = (t - T) / tau_g if not ring_only else 1e9
            th = np.tanh(x) if x < 20 else 1.0
            f = f_note * (k4 + (1.0 - k4) * th) ** 0.25 if not ring_only else f_note
            xr = (t - T) / tau_r if not ring_only else t / tau_r
            A = (1.0 + s0 * xr) * np.exp(-xr)
            v = v_pk; e *= dec_e                # what is left of the oval fades with the hand-over
            mix = 1.0 - np.exp(-(t - T) / tau_x) if not ring_only else 1.0
            g = g_bin + (g_rng - g_bin) * mix
            if not struck:                  # the other modes start here, on the carrier's own phase
                struck = True
                for m in range(1, nm):
                    dec = np.exp(-1.0 / (mtau[m] * sr)); om = 2.0 * np.pi * mf[m] / sr
                    cr[m] = dec * np.cos(om); ci[m] = dec * np.sin(om)
                    zr[m] = 0.0; zi[m] = -mA[m]       # starts through zero: no step
                    if ring_only:
                        zr[m] = mA[m] * np.sin(theta); zi[m] = -mA[m] * np.cos(theta)
                nS = n
        c1 = np.cos(phi); s1 = np.sin(phi)
        kf = (1.0 + e * c1) ** 2 / (1.0 - e * e) ** 1.5 if e > 0 else 1.0
        phi += np.pi * f * kf / sr          # the orbit turns at half the wave's pitch
        if phi > 2.0 * np.pi:
            phi -= 2.0 * np.pi
        c2 = c1 * c1 - s1 * s1; s2 = 2.0 * s1 * c1
        c3 = c2 * c1 - s2 * s1; s3 = s2 * c1 + c2 * s1
        c4 = c2 * c2 - s2 * s2; s4 = 2.0 * s2 * c2
        ge = (1.0 - e * e) / (1.0 + 1.5 * e) if e > 0 else 1.0     # closest approach peaks at the circular level
        pl = c2 + e * (1.25 * c1 + 0.25 * c3)
        cx = s2 + e * (1.25 * s1 + 0.25 * s3)
        if bright > 0:                      # Wave: more partials on the same phase (lab stand-in for the engine's saw)
            pl += bright * (0.5 * c4 + 0.33 * (c4 * c2 - s4 * s2)); cx += bright * (0.5 * s4 + 0.33 * (s4 * c2 + c4 * s2))
        vv = v / v_pk
        top3 = min(1.0, max(0.0, (0.45 * sr - 1.5 * f * kf) / (0.08 * sr)))
        top4 = min(1.0, max(0.0, (0.45 * sr - 2.0 * f * kf) / (0.08 * sr)))
        hp = (aP * pl + 0.25 * (1.0 - c * c) * e * c1) * ge + a1p * vv * c1 - a3 * vv * aP * c3 * top3 - a4 * vv * vv * aP * c4 * top4
        hx = aX * cx * ge + a1x * vv * s1 - a3 * vv * aX * s3 * top3 - a4 * vv * vv * aX * s4 * top4
        m_out = g * A * hp; s_out = g * A * hx
        if ring_only:                       # struck: Strike turns the start from a sine (soft) to a cosine (hard)
            k = n - nS
            r0 = 0.5 - 0.5 * np.cos(np.pi * k / ramp) if k < ramp else 1.0
            m_out = g_rng * r0 * A * aP * np.sin(2.0 * phi + theta); s_out = -g_rng * r0 * A * aX * np.cos(2.0 * phi + theta)
        if struck:
            k = n - nS
            for m in range(1, nm):
                if mA[m] > 0:
                    a_ = zr[m] * cr[m] - zi[m] * ci[m]; b_ = zr[m] * ci[m] + zi[m] * cr[m]
                    zr[m] = a_; zi[m] = b_
                    rN = ramp if ring_only else max(8, int(0.5 * sr / mf[m]))     # in a merge each mode swells in over half its period
                    rg = 0.5 - 0.5 * np.cos(np.pi * k / rN) if k < rN else 1.0
                    m_out += g_rng * rg * aP * zr[m]; s_out += g_rng * rg * aX * zi[m]
        M[n] = m_out; S[n] = s_out; F[n] = f * kf
    return M, S, F, SEP


def voice(f_note, P=None, fate='Merge', sr=SR, tail=None, want=False):
    """One note. fate 'Merge': Binary then Ring. fate 'Ring': the ring alone, struck at the note-on.
    Returns stereo (n, 2); mid = plus, side = cross (Tilt is the width)."""
    Q = dict(DEFAULTS); Q.update(P or {})
    q = min(1.0, max(0.05, Q['bratio']))
    kap = kappa_fit(q)
    a = min(0.998, max(0.0, Q['rspin']))
    mf, mtau, mA = ring_modes(f_note, Q, sr)
    tau_r = mtau[0]
    tau_real = qnm_Q('220', a) / (np.pi * f_note)
    tau_g = min(max(tau_real, 1.0 / f_note), 0.060)            # the last climb to the note takes the real ring time
    tau_x = min(max(1.5 / f_note, 0.002), 0.015)
    ring_only = fate == 'Ring' or db(Q['bin']) == 0.0
    T = 0.0 if ring_only else Q['btime']
    span = max(0.25, Q['bstart'] + np.log2(kap))               # octaves the inspiral climbs: Start is below the NOTE
    tau_e = (T / (2.0 ** (8.0 * span / 3.0) - 1.0)) if T > 0 else 1.0
    u0 = 1.0 + T / tau_e
    s0 = 0.0 if ring_only else min(2.0, 1.0 + 0.25 * tau_r / tau_e)
    st = Q['rstrike'] / 100.0
    g_rng = db(Q['rng']) * (0.3 + 0.7 * st)
    g_bin = db(Q['bin'])
    v_pk = (0.5 * peak_omega(sym_ratio(q))) ** (1.0 / 3.0)
    w = harmonic_weights(q, Q['btilt'], Q['bharm'] / 100.0, v_pk)
    if tail is None:
        tail = 7.0 * max(mtau.max() if mA[1:].sum() > 0 else tau_r, tau_r) + 0.02
    n_tot = int((T + tail) * sr)
    c = np.cos(np.radians(Q['btilt']))
    M, S, F, SEP = _merge_loop(n_tot, float(sr), float(f_note), float(T), float(tau_e), float(kap), Q['becc'] / 100.0, float(u0),
                               float(c), np.array(w), g_bin, g_rng, float(tau_g), float(tau_r), float(s0), float(tau_x),
                               float(v_pk), mf, mtau, mA, ring_only, st * np.pi / 2, Q['bwave'] / 100.0, Q['bcurve'] / 100.0, float(span))
    out = np.stack([M + S, M - S], axis=1)
    if want:
        return out, dict(F=F, sep=SEP, T=T, tau_e=tau_e, kap=kap, span=span, tau_r=tau_r, tau_g=tau_g, mf=mf, mtau=mtau, mA=mA, s0=s0)
    return out
