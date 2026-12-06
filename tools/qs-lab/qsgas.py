# Quasar sound lab (task QS1), run 2: reference code for the two gas generators, Drone (the Perseus pressure waves) and
# Disk (the accretion disk). Written per sample with an 8-frame grid, in the order of native/instruments/quasar.cpp
# (drone(), disk()), so the engine lane (QS2) can compare line by line. Formulas in words: docs/quasar-dsp.md 5 and 6.
import numpy as np
from numba import njit

SR = 44100
TAU = 2 * np.pi

# ---- real numbers (sources in docs/quasar-dsp.md section 5.0)
YEAR = 3.15576e7
PERSEUS_PERIOD_S = 9.6e6 * YEAR            # Fabian et al. 2003: ripples 11 kpc apart, sound speed 1170 km/s, period 9.6 million years
PERSEUS_HZ = 1.0 / PERSEUS_PERIOD_S        # 3.30e-15 Hz
F_ISCO_SUN = 2198.6                        # Hz for one Sun, no spin: c^3 / (2 pi 6^1.5 G M)  (Remillard and McClintock: 220 Hz at 10 Suns)
QPO_NU0_SUN = 931.0                        # Remillard and McClintock 2006, fig. 12: the pair sits at 2 and 3 times 931 Hz / M

# ---- the fixed shapes [tuned]
DR_W = (0.6, 0.3, 1.3, 0.2, 2.1)           # the wavelength's change with direction: 0.6 sin(th) + 0.3 sin(2 th + 1.3) + 0.2 sin(3 th + 2.1)
CAV = ((0.20, 0.10, 1.0), (0.72, 0.10, 1.0), (0.40, 0.05, 0.6), (0.57, 0.05, 0.6))   # bubbles: centre (turns), half width (turns), depth
K_DR, K_DK, K_SP = 12, 8, 6


def db(x):
    return 0.0 if x <= -90 else 10.0 ** (x / 20.0)


def isco_radius(a):                         # in G M / c^2, prograde (Bardeen 1972)
    z1 = 1 + (1 - a * a) ** (1 / 3) * ((1 + a) ** (1 / 3) + (1 - a) ** (1 / 3)); z2 = np.sqrt(3 * a * a + z1 * z1)
    return 3 + z2 - np.sqrt((3 - z1) * (3 + z1 + 2 * z2))


def isco_hz(m_sun, a=0.0):                  # orbital frequency at the innermost stable orbit
    r = isco_radius(a)
    return 32310.0 / (r ** 1.5 + a) / m_sun * 1.0   # c^3 / (2 pi G M_sun) = 32310 Hz


def ring_x(rin, rout, K=K_DK):
    rout = max(rin * 1.2, rout)
    return (rout / rin) ** (np.arange(K) / (K - 1.0))


def heat_levels(x, heat):                   # amplitude per ring; Heat 0.6 = the real thin disk (luminosity per ring ~ (1 - sqrt(1/x)) / x)
    p = heat * (0.5 / 0.6)
    a = x ** (-p) * np.sqrt(1 - 0.88 * x ** -0.5)
    return a / a.max()


def spot_beta(k, tilt_deg):                 # speed of hot spot k (0 = at the inner edge) along the line of sight, in units of c
    s = min(1.0, np.sqrt(np.sin(np.radians(tilt_deg)) ** 2 + 0.09))
    return 0.408248 * (k + 1.0) ** (-1.0 / 3.0) * s


@njit(cache=True)
def _bp_set(fc, Q, sr):
    fc = min(max(fc, 5.0), 0.49 * sr); g = np.tan(np.pi * fc / sr); k = 1.0 / min(max(Q, 0.025), 100.0)
    a1 = 1.0 / (1.0 + g * (g + k))
    return a1, g * a1, g * g * a1, k


@njit(cache=True)
def _norm(f, Q, sr):                        # QS2's bandNorm times fadeTop: a band of white noise comes out near 0.25 rms
    top = min(1.0, max(0.0, (0.45 * sr - f) / (0.08 * sr))) * min(1.0, max(0.0, (f - 16.0) / 16.0))   # and silent below 16 Hz (new)
    return 0.25 / (0.577 * np.sqrt(max(1e-9, 2 * f / Q / sr))) * top


@njit(cache=True)
def _drone(n, sr, fN, g, N, scanA, moanA, cavA, octv, seed, W, CAVT, theta0):
    M = np.zeros(n); S = np.zeros(n); TH = np.zeros(n)
    a1 = np.zeros(K_DR); a2 = np.zeros(K_DR); a3 = np.zeros(K_DR); kk = np.ones(K_DR); i1 = np.zeros(K_DR); i2 = np.zeros(K_DR)
    A = np.zeros(K_DR); nrm = np.zeros(K_DR); ph = np.zeros(K_DR)
    for k in range(K_DR):
        ph[k] = TAU * ((0.25 + 0.618034 * k) % 1.0)      # the first band starts at its top
    rs = seed; th = TAU * theta0; tk = 0
    ma1 = 0.0; ma2 = 0.0; ma3 = 0.0; mk = 1.0; m1 = 0.0; m2 = 0.0; moanW = 0.0; moanT = 0.0; cav = 0.0
    sRate = 0.02 + 0.45 * scanA * scanA
    dtg = 8.0 / sr
    uhi = min(2.6, np.log2(max(1.0, float(N))) + 0.2); ulo = 0.0
    gN = 0.0                                 # the stack's level: the bands add as powers of their own levels
    for k in range(N):
        gN += (1.0 + k) ** -2.0
    gN = 0.8 / np.sqrt(gN)
    for i in range(n):
        if i % 8 == 0:
            th += TAU * sRate * dtg
            if th > TAU:
                th -= TAU
            tk += 1
            # the direction: the ripples are not evenly spaced all round, so the pitch bends as the scan turns (the moan)
            w = W[0] * np.sin(th) + W[1] * np.sin(2 * th + W[2]) + W[3] * np.sin(3 * th + W[4])
            fd = fN * 2.0 ** octv * 2.0 ** (moanA * w / 12.0)
            # the bubbles: the level of the low bands drops while the scan crosses one
            dip = 0.0; tu = th / TAU
            for b in range(CAVT.shape[0]):
                d = abs(tu - CAVT[b, 0]); d = min(d, 1.0 - d)
                if d < CAVT[b, 1]:
                    dip = max(dip, CAVT[b, 2] * (0.5 + 0.5 * np.cos(np.pi * d / CAVT[b, 1])))
            cav += (dip - cav) * (8.0 / (0.08 * sr))
            reset = (tk & 7) == 1
            for k in range(N):
                f = fd * (k + 1.0) * (1 + 0.003 * np.sin(1.7 * k)); Q = min(100.0, 60.0 + 8.0 * k)
                if reset:
                    a1[k], a2[k], a3[k], kk[k] = _bp_set(min(f, 0.45 * sr), Q, sr)
                    nrm[k] = _norm(f, Q, sr) / (1.0 + k)
                ph[k] += TAU * 0.07 * (1 + 0.37 * k) * dtg
                rip = 0.55 + 0.45 * np.sin(ph[k])
                sw = 1 - scanA * 0.75 * (0.5 - 0.5 * np.cos(th - TAU * k / max(1, N)))
                hollow = 1 - cavA * cav * (0.95 if k < 2 else 0.5)
                A[k] = rip * sw * hollow * nrm[k]
            if tk % 2400 == 1:
                rs = (rs * 1664525 + 1013904223) & 0xFFFFFFFF; moanT = rs / 2147483648.0 - 1.0
            moanW += (moanT - moanW) * (8.0 / (0.6 * sr))
            if reset:
                pos = min(1.0, max(0.0, 0.5 + 0.35 * np.sin(2 * th + 0.7) + 0.15 * moanW))
                fm = min(0.4 * sr, fd * 2.0 ** (ulo + (uhi - ulo) * pos))
                ma1, ma2, ma3, mk = _bp_set(fm, 7.0, sr)
        rs = (rs * 1664525 + 1013904223) & 0xFFFFFFFF; x = rs / 2147483648.0 - 1.0
        s = 0.0
        for k in range(N):
            v3 = x - i2[k]; v1 = a1[k] * i1[k] + a2[k] * v3; v2 = i2[k] + a2[k] * i1[k] + a3[k] * v3
            i1[k] = 2 * v1 - i1[k]; i2[k] = 2 * v2 - i2[k]
            s += v1 * kk[k] * A[k]
        v3 = s - m2; v1 = ma1 * m1 + ma2 * v3; v2 = m2 + ma2 * m1 + ma3 * v3
        m1 = 2 * v1 - m1; m2 = 2 * v2 - m2
        d = (s * (1 - 0.3 * moanA) + 1.5 * moanA * v1 * mk) * g * gN
        M[i] = d; S[i] = d * 0.7 * scanA * np.sin(th); TH[i] = th
    return M, S, TH


@njit(cache=True)
def _disk(n, sr, fN, g, rin, rout, heat, flick, frate, fifthA, spots, visc, sinfloor, seed, wander, real_pair_lo, real_pair_hi):
    M = np.zeros(n); S = np.zeros(n); FL = np.zeros(n)
    K = K_DK
    a1 = np.zeros(K); a2 = np.zeros(K); a3 = np.zeros(K); kk = np.ones(K); i1 = np.zeros(K); i2 = np.zeros(K)
    A = np.zeros(K); tb = np.zeros(K); tbT = np.zeros(K); tbC = np.zeros(K); xr = np.zeros(K); lev = np.zeros(K); nrm = np.zeros(K)
    rout = max(rin * 1.2, rout); Q = 3 + 40 * (1 - visc); p = heat * (0.5 / 0.6); mx = 0.0
    for j in range(K):
        xr[j] = (rout / rin) ** (j / (K - 1.0)); lev[j] = xr[j] ** (-p) * np.sqrt(1 - 0.88 * xr[j] ** -0.5); mx = max(mx, lev[j])
        f = fN * xr[j] ** -1.5
        a1[j], a2[j], a3[j], kk[j] = _bp_set(max(20.0, min(f, 0.45 * sr)), Q, sr); nrm[j] = _norm(f, Q, sr)
    # the 3:2 pair: an octave and a twelfth below the note (1/2 and 1/3: the real resonance radius gives 0.414 and 0.276)
    fa = np.zeros(2); f1a = np.zeros(2); f2a = np.zeros(2); f3a = np.zeros(2); fk = np.ones(2); fi1 = np.zeros(2); fi2 = np.zeros(2); fn = np.zeros(2)
    fa[0] = real_pair_lo if real_pair_lo > 0 else fN / 3.0; fa[1] = real_pair_hi if real_pair_hi > 0 else fN / 2.0
    for q in range(2):
        f1a[q], f2a[q], f3a[q], fk[q] = _bp_set(min(fa[q], 0.45 * sr), 60.0, sr); fn[q] = _norm(fa[q], 60.0, sr) * (1.0 if q == 0 else 0.7)
    # hot spots: spot k sits where the orbit takes k + 1 times the inner edge's period: pitch = the note / (k + 1)
    zr = np.ones(K_SP); zi = np.zeros(K_SP); cr = np.ones(K_SP); ci = np.zeros(K_SP); orb = np.zeros(K_SP)
    b = np.zeros(K_SP); mean = np.zeros(K_SP); sc = np.zeros(K_SP); spA = np.zeros(K_SP); pan = np.zeros(K_SP); tune = np.zeros(K_SP)
    for k in range(K_SP):
        orb[k] = TAU * k / K_SP
        b[k] = 0.408248 * (k + 1.0) ** (-1.0 / 3.0) * sinfloor
        mean[k] = (1 - b[k]) ** 4 * (1 + 1.5 * b[k] * b[k]) / (1 - b[k] * b[k]) ** 3.5
        sc[k] = 2.0 / (1 - ((1 - b[k]) / (1 + b[k])) ** 4)
        tune[k] = 0.5 * (1 + np.sqrt(1 - b[k] * b[k]))
    rs = seed; tk = 0; flk = 0.0; flkR = 1.0; flkT = 1.0; dtg = 8.0 / sr; F = 1.0; nextw = 0.0; tsec = 0.0
    for i in range(n):
        if i % 8 == 0:
            tk += 1; tsec += dtg
            # turbulence carried inward: each ring's slow random swell also multiplies every ring inside it
            m = 1.0
            for jj in range(K):
                j = K - 1 - jj
                tbC[j] += dtg * max(0.5, 60.0 * xr[j] ** -1.5)
                if tbC[j] >= 1.0:
                    tbC[j] -= 1.0; rs = (rs * 1664525 + 1013904223) & 0xFFFFFFFF; tbT[j] = rs / 2147483648.0 - 1.0
                tb[j] += (tbT[j] - tb[j]) * min(1.0, 4.0 * dtg * max(0.5, 60.0 * xr[j] ** -1.5))
                m = min(2.0, max(0.2, m * (1 + 0.35 * visc * tb[j])))
                A[j] = nrm[j] * lev[j] / mx * m / 3.2
            # flicker: a quasi-periodic pulse: the rate takes a new random value every two cycles and glides there
            if tsec >= nextw:
                rs = (rs * 1664525 + 1013904223) & 0xFFFFFFFF; flkT = 1 + wander * (rs / 2147483648.0 - 1.0); nextw = tsec + 2.0 / frate
            flkR += (flkT - flkR) * min(1.0, dtg * frate)
            flk += TAU * frate * flkR * dtg
            if flk > TAU:
                flk -= TAU
            qv = 0.5 + 0.5 * (0.85 * np.sin(flk) + 0.25 * np.sin(2 * flk + 1.0))
            F = 1 - flick * min(1.0, max(0.0, qv))
            for k in range(spots):
                fo = fN / (k + 1.0)
                orb[k] += TAU * frate / (8.0 * (k + 1.0)) * dtg
                if orb[k] > TAU:
                    orb[k] -= TAU
                c = np.cos(orb[k]); dop = tune[k] / (1 - b[k] * c)             # the slow circle: pitch by the Doppler factor
                f = min(0.45 * sr, fo * dop)
                beam = (1 - b[k]) / (1 - b[k] * c)                                # louder while it comes toward you
                top = min(1.0, max(0.0, (0.45 * sr - f) / (0.08 * sr)))
                spA[k] = 0.22 * beam * beam * top; pan[k] = np.sin(orb[k])
                mm = 1.0 / max(1e-9, np.sqrt(zr[k] * zr[k] + zi[k] * zi[k])); zr[k] *= mm; zi[k] *= mm
                cr[k] = np.cos(TAU * f / sr); ci[k] = np.sin(TAU * f / sr)
        rs = (rs * 1664525 + 1013904223) & 0xFFFFFFFF; x = rs / 2147483648.0 - 1.0
        s = 0.0; sd = 0.0
        for j in range(K):
            v3 = x - i2[j]; v1 = a1[j] * i1[j] + a2[j] * v3; v2 = i2[j] + a2[j] * i1[j] + a3[j] * v3
            i1[j] = 2 * v1 - i1[j]; i2[j] = 2 * v2 - i2[j]
            s += v1 * kk[j] * A[j]; sd += v1 * kk[j] * A[j] * (0.35 if j % 2 == 0 else -0.35)   # the rings lean left and right in turn
        mid = s * F; side = sd * F
        if fifthA > 0:
            fi = 0.0
            for q in range(2):
                v3 = x - fi2[q]; v1 = f1a[q] * fi1[q] + f2a[q] * v3; v2 = fi2[q] + f2a[q] * fi1[q] + f3a[q] * v3
                fi1[q] = 2 * v1 - fi1[q]; fi2[q] = 2 * v2 - fi2[q]
                fi += v1 * fk[q] * fn[q] * 0.5
            mid += fifthA * fi * (0.6 + 0.4 * F)
        for k in range(spots):
            r = zr[k] * cr[k] - zi[k] * ci[k]; im = zr[k] * ci[k] + zi[k] * cr[k]; zr[k] = r; zi[k] = im
            u = (1 - b[k]) / (1 - b[k] * r); u = u * u; u = u * u                # the spot's light curve over one orbit: (Doppler factor)^4
            wv = (u - mean[k]) * sc[k]
            mid += spA[k] * wv; side += spA[k] * wv * pan[k]
        M[i] = mid * g; S[i] = side * g; FL[i] = F
    return M, S, FL


DEFAULTS = dict(drn=0.0, dripple=4, dscan=30.0, dmoan=40.0, dcav=20.0, doct=0, dsk=0.0, din=1.0, dout=12.0, dheat=60.0,
                dflick=20.0, dfrate=6.0, dfifth=0.0, dspots=0, dvisc=50.0, btilt=30.0)


def drone(f_note, dur, P=None, sr=SR, seed=1234, theta0=0.0, want=False):
    Q = dict(DEFAULTS); Q.update(P or {})
    M, S, TH = _drone(int(dur * sr), float(sr), float(f_note), db(Q['drn']), int(round(Q['dripple'])), Q['dscan'] / 100.0, Q['dmoan'] / 100.0,
                      Q['dcav'] / 100.0, float(int(round(Q['doct']))), seed, np.array(DR_W), np.array(CAV), float(theta0))
    out = np.stack([M + S, M - S], axis=1)
    return (out, TH) if want else out


def disk(f_note, dur, P=None, sr=SR, seed=4321, wander=0.18, real_pair=None, want=False):
    Q = dict(DEFAULTS); Q.update(P or {})
    s = min(1.0, np.sqrt(np.sin(np.radians(Q['btilt'])) ** 2 + 0.09))
    lo, hi = real_pair if real_pair else (0.0, 0.0)
    M, S, FL = _disk(int(dur * sr), float(sr), float(f_note), db(Q['dsk']), float(Q['din']), float(Q['dout']), Q['dheat'] / 100.0, Q['dflick'] / 100.0,
                     float(Q['dfrate']), Q['dfifth'] / 100.0, int(round(Q['dspots'])), Q['dvisc'] / 100.0, float(s), seed, float(wander), float(lo), float(hi))
    out = np.stack([M + S, M - S], axis=1)
    return (out, FL) if want else out


def gate(x, attack=0.03, release=0.4, sr=SR):       # the key's envelope for the examples (the Fate does this in the engine)
    n = len(x); e = np.ones(n); a = int(attack * sr); r = int(release * sr)
    e[:a] = 0.5 - 0.5 * np.cos(np.pi * np.arange(a) / a); e[n - r:] = 0.5 + 0.5 * np.cos(np.pi * np.arange(r) / r)
    return x * e[:, None]
