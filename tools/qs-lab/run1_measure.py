# Task QS1 run 1: the numbers behind docs/quasar-dsp.md sections 1 and 2. Writes run1_numbers.json.
import json, os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import qscore as Q
SR = Q.SR
N = {}

# ---- 1. The first detection (GW150914), from the paper's numbers (arXiv 1602.03837): 36 and 29 Suns at redshift 0.09,
#         final hole 62 Suns with spin 0.67. The detector hears everything slowed by (1 + z).
z = 0.09; m1, m2, mf, af = 36.0, 29.0, 62.0, 0.67
mc = Q.chirp_mass(m1, m2) * (1 + z)
f_ring = Q.qnm_F('220', af) / (2 * np.pi * mf * (1 + z) * Q.TSUN)
tau_ring = Q.qnm_Q('220', af) / (np.pi * f_ring)
f_pk = Q.peak_omega(Q.sym_ratio(m2 / m1)) / (2 * np.pi * (m1 + m2) * (1 + z) * Q.TSUN)
N['gw150914'] = dict(chirp_mass_detector=round(mc, 2), chirp_mass_source=round(Q.chirp_mass(m1, m2), 2),
    seconds_from_35hz_to_merge=round(float(Q.tau_to_merge(35, mc)), 4),
    seconds_from_35_to_150hz=round(float(Q.tau_to_merge(35, mc) - Q.tau_to_merge(150, mc)), 4),
    cycles_35_to_150hz=round(float(Q.cycles_between(35, 150, mc)), 2),
    loudest_at_hz=round(f_pk, 1), ring_hz=round(f_ring, 1), ring_hz_echeverria=round(Q.echeverria_F(af) / (2 * np.pi * mf * (1 + z) * Q.TSUN), 1),
    ring_decay_ms=round(tau_ring * 1e3, 2), ring_Q=round(Q.qnm_Q('220', af), 2),
    octaves_35_to_ring=round(float(np.log2(f_ring / 35)), 2),
    paper='35 to 250 Hz, about 8 cycles from 35 to 150 Hz over 0.2 s, loudest near 150 Hz, chirp mass about 30')
# the instrument set to the same numbers: note = the ring, Start = octaves from 35 Hz, Spiral time = the real time
P = dict(btime=float(Q.tau_to_merge(35, mc)), bstart=float(np.log2(f_ring / 35)), bratio=m2 / m1, rspin=af, bharm=0, btilt=0, rover=0, rmodes=1)
y, d = Q.voice(f_ring, P, want=True)
F = d['F']; nT = int(round(d['T'] * SR))
i150 = int(np.argmax(F >= 150)); cyc = float(np.sum(F[:i150]) / SR)
N['gw150914_instrument'] = dict(start_hz=round(float(F[0]), 1), hz_at_merge=round(float(F[nT - 1]), 1), end_hz=round(float(F[-1]), 1),
    seconds_35_to_150hz=round(i150 / SR, 4), cycles_35_to_150hz=round(cyc, 2), cycles_to_merge=round(float(np.sum(F[:nT]) / SR), 2),
    level_rise_db=round(float(20 * np.log10((F[nT - 1] / F[0]) ** (2 / 3))), 1))

# ---- 2. Ring: the fits against the exact values for a hole without spin (Leaver 1985; Berti's tables), in units of 1/M
exact = {'220': (0.37367, 0.08896), '330': (0.59944, 0.09270), '440': (0.80918, 0.09416), '210': (0.37367, 0.08896),
         '221': (0.34671, 0.27391), '222': (0.30105, 0.47828)}
N['qnm_spin0'] = {m: dict(F_fit=round(Q.qnm_F(m, 0), 4), F_exact=w, F_err_pct=round(100 * (Q.qnm_F(m, 0) / w - 1), 2),
                          Q_fit=round(Q.QNM[m][3] + Q.QNM[m][4], 3), Q_exact=round(w / (2 * g), 3))
                  for m, (w, g) in exact.items()}
N['ring_hz_one_sun_no_spin'] = round(0.37367 / (2 * np.pi * Q.TSUN), 0)
spins = [0, 0.3, 0.5, 0.7, 0.9, 0.98, 0.998]
N['ring_vs_spin'] = [dict(spin=a, F220=round(Q.qnm_F('220', a), 4), pitch_vs_spin0_semitones=round(12 * np.log2(Q.qnm_F('220', a) / Q.qnm_F('220', 0)), 2),
    Q220=round(Q.qnm_Q('220', a), 2), echeverria_F=round(Q.echeverria_F(a), 4), echeverria_Q=round(Q.echeverria_Q(a), 2),
    semitones_from_the_note={m: round(12 * np.log2(Q.qnm_F(m, a) / Q.qnm_F('220', a)), 2) for m in ('330', '440', '210', '221', '222')},
    Q={m: round(Q.qnm_Q(m, a), 2) for m in ('330', '440', '210', '221', '222')}) for a in spins]
aa = np.linspace(0, 0.99, 100)
N['echeverria_vs_berti_max_pct'] = dict(F=round(float(np.max(np.abs([Q.echeverria_F(a) / Q.qnm_F('220', a) - 1 for a in aa])) * 100), 2),
                                        Q=round(float(np.max(np.abs([Q.echeverria_Q(a) / Q.qnm_Q('220', a) - 1 for a in aa])) * 100), 2))
N['ring_t60_seconds'] = {('note %g Hz spin %g length %d' % (f, a, L)): round(float(6.908 * Q.qnm_Q('220', a) / (np.pi * f) * L / 100), 3)
                         for f in (55, 110, 440) for a in (0.7, 0.998) for L in (100, 400, 1600)}

# ---- 3. Eccentric orbit: the wave formula against the quadrupole formula done by brute force (Kepler orbit, G M = 1, p = 1)
def ecc_check(e, inc):
    n = 400000; dt = 2e-5; phi = np.zeros(n)
    for i in range(1, n):       # d phi / dt = (1 + e cos phi)^2 for p = 1
        k1 = (1 + e * np.cos(phi[i - 1])) ** 2; k2 = (1 + e * np.cos(phi[i - 1] + 0.5 * dt * k1)) ** 2
        phi[i] = phi[i - 1] + dt * k2
    r = 1 / (1 + e * np.cos(phi)); x = r * np.cos(phi); yy = r * np.sin(phi)
    d2 = lambda a: np.gradient(np.gradient(a, dt), dt)
    c = np.cos(inc); s = np.sin(inc)
    # observer in the x-z plane, tilted by inc from the orbit's axis: plus = (I_xx cos^2 - I_yy) / 2, cross = I_xy cos
    hp = 0.5 * (d2(x * x) * c * c - d2(yy * yy)); hx = d2(x * yy) * c
    fp = -((1 + c * c) * (np.cos(2 * phi) + e * (1.25 * np.cos(phi) + 0.25 * np.cos(3 * phi)) + 0.5 * e * e) + s * s * (0.5 * e * np.cos(phi) + 0.5 * e * e))
    fx = -2 * c * (np.sin(2 * phi) + e * (1.25 * np.sin(phi) + 0.25 * np.sin(3 * phi)))
    sl = slice(100, -100)
    return float(np.max(np.abs(hp[sl] - fp[sl])) / np.max(np.abs(fp[sl]))), float(np.max(np.abs(hx[sl] - fx[sl])) / max(1e-9, np.max(np.abs(fx[sl]))))
N['eccentric_formula_error'] = {('e %.1f tilt %d' % (e, inc)): [round(v, 5) for v in ecc_check(e, np.radians(inc))] for e in (0.3, 0.7) for inc in (0, 60, 90)}
# the simple law e ~ pitch^(-19/18) against Peters' exact relation
out = {}
for e0 in (0.3, 0.6, 0.9):
    ee = np.linspace(e0, 1e-3, 20000); fr = Q.peters_forb(ee) / Q.peters_forb(e0)
    for octv in (1, 3):
        ex = float(np.interp(2.0 ** octv, fr, ee)); ap = e0 * 2.0 ** (-19 / 18 * octv)
        out['start %.1f after %d octaves' % (e0, octv)] = dict(exact=round(ex, 4), simple=round(ap, 4))
N['eccentricity_decay'] = out
ed = {}
for e0 in (30, 70, 90):         # the reference code's own value at the merge (Start 3, Peters exact, two Newton steps per 32 frames)
    y, d = Q.voice(110.0, dict(becc=e0), want=True)
    ee = np.linspace(e0 / 100, 1e-4, 200000); fr = Q.peters_forb(ee) / Q.peters_forb(e0 / 100)
    ed['start %d %%' % e0] = dict(exact_at_merge=round(float(np.interp(2.0 ** d['span'], fr, ee)), 4), peak_pitch_over_mean_at_start=round((1 + e0 / 100) ** 2 / (1 - (e0 / 100) ** 2) ** 1.5, 2))
N['eccentricity_at_merge'] = ed

# ---- 4. The hand-over: how much splatter above 8 kHz at the merge, against a deliberately hard switch
from scipy import signal
def splatter(yy, nT, f_note):
    b, a = signal.butter(6, max(8000.0, 12 * f_note) / (SR / 2), 'high')
    h = signal.lfilter(b, a, yy[:, 0] + yy[:, 1])
    w = h[max(0, nT - 600):nT + 1500]
    return round(float(20 * np.log10(np.max(np.abs(w)) / np.max(np.abs(yy)) + 1e-12)), 1)
ho = {}
for f in (55.0, 220.0, 880.0):
    for name, P in (('defaults', {}), ('overtones 100 modes 4', dict(rover=100, rmodes=4)), ('ring off', dict(rng=-90)), ('eccentric 70 harmonics 100 tilt 90', dict(becc=70, bharm=100, btilt=90))):
        y, d = Q.voice(f, P, want=True); nT = int(round(d['T'] * SR))
        ho['%g Hz %s' % (f, name)] = splatter(y, nT, f)
    y, d = Q.voice(f, {}, want=True); nT = int(round(d['T'] * SR)); yh = y.copy(); yh[nT:] = 0
    ho['%g Hz hard stop (for scale)' % f] = splatter(yh, nT, f)
N['merge_splatter_db'] = ho
N['kappa'] = {('ratio %g' % q): dict(real=round(float(Q.kappa(q)), 4), line=round(float(Q.kappa_fit(q)), 4), final_spin=round(float(Q.final_spin(Q.sym_ratio(q))), 3)) for q in (1, 0.8, 0.5, 0.25, 0.1, 0.05)}
N['harmonic_levels_db_at_merge'] = {('ratio %g tilt %d harmonics %d' % (q, t, h)): [round(float(20 * np.log10(max(1e-9, x))), 1) for x in
    (lambda w, c: (w[0] / (0.5 * (1 + c * c)), w[2], w[3]))(Q.harmonic_weights(q, t, h / 100, 0.56), np.cos(np.radians(t)))]
    for q in (1, 0.8, 0.25) for t in (30, 90) for h in (20, 100)}
json.dump(N, open(os.path.join(HERE, 'run1_numbers.json'), 'w'), indent=1)
print(json.dumps(N, indent=1))
