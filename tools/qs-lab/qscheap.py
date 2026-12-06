# Task QS1 run 4: the CPU-cheap forms of docs/quasar-dsp.md section 14, each checked against the exact form.
# measure() returns the largest error of each; run4_measure.py puts them into reference.json.
import numpy as np
import qscore as Q, qsevents as E

SR = 44100
SINE_N = 2048
SINE = np.sin(2 * np.pi * np.arange(SINE_N + 1) / SINE_N)


def sine_turns(ph):                 # a sine from a phase in turns: 2048-point table, linear interpolation
    x = (ph - np.floor(ph)) * SINE_N; i = x.astype(int); fr = x - i
    return SINE[i] + (SINE[i + 1] - SINE[i]) * fr


def tanh_climb(f_note, kap, tau_g, n_ticks, grid=32, sr=SR):
    """The merge's last climb (dsp 3) with no tanh: E = exp(2 x) grows by a fixed factor each grid tick."""
    k4 = kap ** 4; c = np.exp(2.0 * grid / (tau_g * sr)); Ev = 1.0; out = np.zeros(n_ticks)
    for i in range(n_ticks):
        th = (Ev - 1.0) / (Ev + 1.0)                       # = tanh(x)
        out[i] = f_note * np.sqrt(np.sqrt(k4 + (1.0 - k4) * th))
        Ev = min(Ev * c, 1e12)
    return out


def flyby_newton(Tf, bend=1.5, grid=8, sr=SR):
    """Barker's equation D + D^3 / 3 = W by two Newton steps per grid tick from the last value (no cube root)."""
    We = 12.0 / np.sqrt(bend / 1.5); n = int(Tf * sr / grid); D = np.zeros(n)
    y = np.cbrt(1.5 * -We + np.sqrt(2.25 * We * We + 1.0)); d = y - 1.0 / y     # the exact start, once per note
    for i in range(n):
        W = We * (2.0 * i * grid / (Tf * sr) - 1.0)
        for _ in range(2):                                 # two steps: exact to a hundredth of a cent even for a 50 ms pass
            d -= (d + d * d * d / 3.0 - W) / (1.0 + d * d)
        D[i] = d
    return D


def peters_steps(e0, span, T, tau_e, grid=32, sr=SR):
    """Eccentricity along the real spiral without logarithms: de = d(ln pitch) / L'(e), midpoint rule, once per grid tick."""
    def dL(e):
        k = 121.0 / 304.0
        return -1.5 * (12.0 / 19.0 / e + 870.0 / 2299.0 * 2.0 * k * e / (1.0 + k * e * e) + 2.0 * e / (1.0 - e * e))
    n = int(T * sr / grid); e = e0; out = np.zeros(n); ln2 = np.log(2.0)
    o_prev = 0.375 * np.log2(1.0 + T / tau_e)
    for i in range(n):
        t = (i + 1) * grid / sr; o = 0.375 * np.log2(1.0 + max(0.0, T - t) / tau_e); dl = (o_prev - o) * ln2; o_prev = o
        em = min(0.9, max(1e-4, e + 0.5 * dl / dL(e))); e = min(0.9, max(1e-4, e + dl / dL(em))); out[i] = e
    return out


def measure():
    r = {}
    ph = np.random.default_rng(1).random(200000)
    r['sine_table_2048_error_db'] = round(float(20 * np.log10(np.max(np.abs(sine_turns(ph) - np.sin(2 * np.pi * ph))))), 1)
    # the merge's climb: recurrence against tanh, in cents (worst of three notes)
    worst = 0.0
    for fN in (55.0, 220.0, 1760.0):
        kap = Q.kappa_fit(0.8); tau_g = min(max(Q.qnm_Q('220', 0.7) / (np.pi * fN), 1.0 / fN), 0.060); n = int(6 * tau_g * SR / 32) + 1
        x = np.arange(n) * 32 / (tau_g * SR); ex = fN * (kap ** 4 + (1 - kap ** 4) * np.tanh(x)) ** 0.25
        worst = max(worst, float(np.max(np.abs(1200 * np.log2(tanh_climb(fN, kap, tau_g, n) / ex)))))
    r['tanh_recurrence_error_cents'] = round(worst, 6)
    # Flyby: two Newton steps per tick against the closed form, as pitch in cents at Redshift 12, Doppler 100
    worst = 0.0
    for Tf in (0.05, 0.3, 2.0):
        D = flyby_newton(Tf); t = np.arange(len(D)) * 8 / SR; pe = E.flyby_laws(t, Tf, shift=12, dopp=100)
        We = 12.0; ye = np.cbrt(1.5 * We + np.sqrt(2.25 * We * We + 1.0)); Le = 1.0 / (1.0 + (ye - 1.0 / ye) ** 2)
        L = (1.0 / (1.0 + D * D) - Le) / (1.0 - Le); k = 0.5; b = 0.5 * np.sqrt(k); pn = (1.0 - k * L) / (1.0 + 2.0 * b * D * L)
        worst = max(worst, float(np.max(np.abs(1200 * np.log2(pn / pe[0])))))
    r['flyby_newton_error_cents'] = round(worst, 4)
    # Peters without logarithms against the exact relation (the lab's Newton solve), Eccentric 30, 70, 90 %, Start 3, 0.05 s and 0.8 s
    worst = 0.0
    for T in (0.05, 0.8):
        for e0 in (0.3, 0.7, 0.9):
            kap = Q.kappa_fit(0.8); span = 3 + np.log2(kap); tau_e = T / (2.0 ** (8.0 * span / 3.0) - 1.0)
            es = peters_steps(e0, span, T, tau_e); lp0 = Q._ln_peters(e0)[0]; e = e0; ex = np.zeros(len(es))
            for i in range(len(es)):
                t = (i + 1) * 32 / SR; o = 0.375 * np.log2(1.0 + max(0.0, T - t) / tau_e); target = lp0 + np.log(2.0) * (span - o)
                for _ in range(6):
                    lv, ld = Q._ln_peters(e); e = min(0.9, max(1e-4, e - (lv - target) / ld))
                ex[i] = e
            worst = max(worst, float(np.max(np.abs(es - ex))))
    r['peters_steps_error_in_e'] = round(worst, 5)
    # the fall's level curve r^pe on the 8-frame grid with a straight line between, against every sample (dB, while above -40 dB)
    worst = 0.0
    for pe in (0.5, 1.5, 4.5):
        for fall in (0.02, 0.225, 5.0):
            n = int(fall * SR); u = np.arange(n) / n; ex = (1 - u) ** pe; g = np.append(ex[::8], 0.0); ap = np.interp(np.arange(n), np.arange(len(g)) * 8, g)
            m = ex > 1e-2; worst = max(worst, float(np.max(np.abs(20 * np.log10(ap[m] / ex[m])))))
    r['fall_curve_on_grid_error_db'] = round(worst, 3)
    # identities (no error beyond rounding): the Jet's two factors from one exp; x^(3/8) and x^(-1/8) from three square roots
    w = np.linspace(0, 8 * np.log(2), 1000); ct = np.cos(np.radians(30)); ew = np.exp(w)
    d1 = 2 * ew / ((1 - ct) * ew * ew + (1 + ct)); d2 = 2 * ew / ((1 + ct) * ew * ew + (1 - ct))
    r['jet_one_exp_error'] = float(max(np.max(np.abs(d1 * (np.cosh(w) - np.sinh(w) * ct) - 1)), np.max(np.abs(d2 * (np.cosh(w) + np.sinh(w) * ct) - 1))))
    x = np.linspace(1e-6, 1, 1000); r8 = np.sqrt(np.sqrt(np.sqrt(x)))
    r['eighth_root_error'] = float(np.max(np.abs(r8 ** 3 - x ** 0.375)))
    # what one call costs on the cloud machine (g++ -O2, x86-64, ns): for the proportions only
    r['ns_per_call_cloud'] = dict(pow=11.1, exp=4.0, exp2=3.3, log2=4.1, cbrt=9.9, tanh=10.0, sin_and_cos=11.3, sqrt=1.6, table_sine=3.5)
    return r


if __name__ == '__main__':
    import json; print(json.dumps(measure(), indent=1))
