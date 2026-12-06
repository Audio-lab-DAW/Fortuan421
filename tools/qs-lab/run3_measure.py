# Task QS1 run 3: the numbers behind docs/quasar-dsp.md sections 8 to 12 -> run3_numbers.json
import json, os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import qscore as Q, qsgas as G, qsevents as E
SR = E.SR
R = lambda v, n=4: float(np.round(v, n))
db = lambda v: R(20 * np.log10(max(1e-12, v)), 2)
out = {}

# ---- Tidal disruption
T = 0.8; t = np.linspace(0.0005, T, 4000); a = E.tidal_level(t, T)
late = t > 0.1 * T
slope = np.polyfit(np.log(t[late]), np.log(a[late]), 1)[0]
def t_at(dbv):
    i = np.argmax(a); j = i + np.argmax(a[i:] < 10 ** (dbv / 20)); return R(t[j] * 1000, 2)
y, w = E.event('Tidal', 1760.0, dict(btime=T, rng=-90), want=True)
env = np.abs(signal.hilbert(y.mean(axis=1)))
def rms_at(c, wd=0.02):
    i0, i1 = int((c - wd) * SR), int((c + wd) * SR); return np.sqrt(np.mean(y[i0:i1] ** 2))
out['tidal'] = dict(
    law='a = tau^(-5/3) exp((5/3)(1 - 1/tau)), tau = 171 t / T; pitch = note * max(a, 0.001)^(1/4)',
    peak_ms=R(T / E.K_TIDAL * 1000, 2), level_at_end_db=db(E.tidal_level(T, T)), late_slope=R(slope, 3),
    ms_to_minus_6_20_40_db=[t_at(-6), t_at(-20), t_at(-40)],
    semitones_down_at_minus_12_24_48_60_db=[R(12 * np.log2(E.tidal_pitch(10 ** (-d / 20))), 2) for d in (12, 24, 48, 60)],
    rendered_rms_ratio_0p2_to_0p4_T_db=db(rms_at(0.4 * T) / rms_at(0.2 * T)), law_says_db=db(E.tidal_level(0.4 * T, T) / E.tidal_level(0.2 * T, T)),
    real=dict(fallback_days_1e6_suns=40, hills_mass_suns=4e7, note='Rees 1988 printed t^-5/2; Phinney 1989 corrected it to t^-5/3'))

# ---- Flare
fl = {}
for tilt in (0, 30, 90):
    y, w = E.event('Flare', 220.0, dict(btime=2.0, btilt=tilt, rng=-90), want=True)
    orb = w['aux']; d = np.diff(orb[:int(2.0 * SR)]); turns = np.sum(d[d > 0]) / E.TAU + orb[0] / E.TAU
    b_end = min(0.6, 0.408248 * E.s_tilt(tilt)); b0 = min(0.6, 0.408248 * 2 ** (-1.0) * E.s_tilt(tilt)); tune = lambda b: 0.5 * (1 + np.sqrt(1 - b * b))
    fl['tilt_%d' % tilt] = dict(turns=R(turns, 2), swing_start_st=[R(12 * np.log2(tune(b0) / (1 - b0)), 2), R(12 * np.log2(tune(b0) / (1 + b0)), 2)],
                                swing_end_st=[R(12 * np.log2(tune(b_end) / (1 - b_end)), 2), R(12 * np.log2(tune(b_end) / (1 + b_end)), 2)],
                                beaming_end_db=db(((1 + b_end) / (1 - b_end)) ** 2))
S = 3.0; cturn = E.FLARE_TURNS * S * np.log(2) / (1 - 2 ** -S)
out['flare'] = dict(law='o = Start (1 - t/T); f = note 2^-o; speed b = 0.408 2^(-o/3) s(Tilt); turn rate = cturn / T * 2^-o', cturn_at_start_3=R(cturn, 3),
                    turn_rate_hz_T1_start_end=[R(cturn / 8, 3), R(cturn, 3)], by_tilt=fl,
                    real=dict(sgr_a_period_min=45, radius_rg='6 to 10', speed_c=0.3, mass_suns=4e6, isco_period_min_4p3e6_suns_no_spin=R(1 / G.isco_hz(4.3e6, 0.0) / 60, 1)))

# ---- Jet
jt = {}
for tilt in (0, 15, 30, 60, 90):
    x = np.linspace(0, 1.5, 3001); d1, d2 = E.jet_doppler(x, 3.0, tilt)
    jt['tilt_%d' % tilt] = dict(beam_peak_st=R(12 * np.log2(d1.max()), 2), beam_peak_at_x=R(x[np.argmax(d1)], 3), beam_end_st=R(12 * np.log2(d1[-1]), 2),
                                counter_end_st=R(12 * np.log2(d2[-1]), 2), counter_level_end_db=db(d2[-1] / E.jet_dmax(3.0, tilt)), dmax=R(E.jet_dmax(3.0, tilt), 4))
y, w = E.event('Jet', 220.0, dict(btime=1.0, btilt=0, bstart=3), want=True)
seg = y[int(0.95 * SR):int(1.05 * SR)].mean(axis=1) * np.hanning(int(1.05 * SR) - int(0.95 * SR)); sp = np.abs(np.fft.rfft(seg, 1 << 16)); fr = np.fft.rfftfreq(1 << 16, 1 / SR)
out['jet'] = dict(law='w = Start ln2 (1 - exp(-x / 0.3)); beam = 1 / (cosh w - sinh w cos Tilt); counter = 1 / (cosh w + sinh w cos Tilt)',
                  gamma_at_start_3=R(np.cosh(3 * np.log(2)), 3), speed_c_at_start_3=R(np.tanh(3 * np.log(2)), 4), by_tilt=jt,
                  rendered_peak_hz_tilt0_at_T=R(fr[np.argmax(sp)], 1), law_says_hz=R(220 * E.jet_doppler(1.0, 3.0, 0)[0], 1))

# ---- Evaporation
ev = {}
for S in (2.0, 3.0, 4.0):
    fr_t = [R(1 - (2 ** (3 * k) - 1) / (2 ** (3 * S) - 1), 5) for k in range(int(S), 0, -1)]      # time (of T) at which k octaves are left
    ev['start_%d' % S] = dict(time_when_k_octaves_left=fr_t, level_at_start_db=R(-12.04 * S, 1))
y, w = E.event('Evaporation', 440.0, dict(btime=2.0, bstart=3, bcurve=0), want=True)
out['evaporation'] = dict(law='u = 1 + (T - t)(2^(3 Start) - 1)/T; o = log2(u)/3 (+ Curve); f = note 2^-o; level = 2^(-2 o) (12 dB an octave)', by_start=ev,
                          rendered_f_at_half_T=R(w['f'][int(1.0 * SR)], 2), law_says=R(440 * 2 ** -float(E.evap_octaves(1.0, 2.0, 3.0)), 2),
                          real=dict(kelvin_one_sun=float('%.4g' % E.HAWKING_K), glow_peak_hz_one_sun=R(E.HAWKING_HZ, 1), years_one_sun=float('%.3g' % E.EVAP_YEARS),
                                    kg_with_one_second_left=1.36e6, ring_over_glow_octaves_spin0=R(np.log2(E.F_UNIT * Q.qnm_F('220', 0.0) / E.HAWKING_HZ), 3)))

# ---- Fate Flyby
fb = {}
tt = np.linspace(0, 1, 20001)
for sh in (3, 7, 12, 24):
    p, lv, pan, D = E.flyby_laws(tt, 1.0, shift=sh, dopp=30)
    p0, _, _, _ = E.flyby_laws(tt, 1.0, shift=sh, dopp=0)
    k = 1 - 2 ** (-min(sh, 12) / 12)
    fb['redshift_%d' % sh] = dict(closest_in_rs=R(1 / k, 3), dip_st=R(12 * np.log2(p0.min()), 3), with_doppler_30_max_st=R(12 * np.log2(p.max()), 3), min_st=R(12 * np.log2(p.min()), 3),
                                  left_at_ends_st=R(12 * np.log2(p0[0]), 3), speed_los_c=R(0.3 * 0.5 * np.sqrt(k), 4),
                                  dip_half_width_of_T=R(np.sum(p0 < 1 - 0.5 * (1 - p0.min())) / len(tt), 4))
out['flyby'] = dict(law='W = We (2t/T - 1), We = 12 / sqrt(Bend / 1.5); y = cbrt(1.5 W + sqrt(2.25 W^2 + 1)); D = y - 1/y; L = 1/(1 + D^2); '
                        'k = 1 - 2^(-min(Redshift, 12)/12); b = Doppler/100 * 0.5 sqrt(k); pitch = (1 - k L) / (1 + 2 b D L); level = 1 - 0.8 Dim L; L = (1/(1 + D^2) - Le)/(1 - Le) with Le its value at the ends; pan = D / sqrt(1 + D^2)',
                    by_redshift=fb, barker_check=R(float(np.max(np.abs(D + D ** 3 / 3 - 12 * (2 * tt - 1)))), 9))

# ---- Fate Orbit
ob = {}
for dp, tilt in ((30, 30), (100, 30), (100, 90)):
    pf, lv, pan, th = E.orbit_laws(SR, SR, 0.25, dopp=dp, tilt=tilt)
    ob['doppler_%d_tilt_%d' % (dp, tilt)] = dict(up_st=R(12 * np.log2(pf.max()), 2), down_st=R(12 * np.log2(pf.min()), 2), level_swing_db=db(lv.max() / lv.min()), mean_pitch_cents=R(1200 * np.mean(np.log2(pf)), 2))
pf, lv, pan, th = E.orbit_laws(int(1.5 * SR), SR, 0.25, dopp=30, tilt=30, insp=100, t_fall=1.0, fall_s=0.225)
out['orbit'] = dict(law='b = min(0.6, 0.5 Doppler/100 s(Tilt) (Period/P)^(1/3)); pitch = tune / (1 - b cos th); level = ((1 - b)/(1 - b cos th))^2; '
                        'falling: P = max(25 ms, Period (1 - Inspiral y)^(3/8))', held=ob, turns_during_fall_inspiral_100=R((th[-1] - th[int(1.0 * SR)]) / E.TAU, 2), turns_during_fall_inspiral_0=R(0.225 / 0.25, 2))

# ---- Real scale
rs = {}
for name, M, q, a, st in (('the_2015_merger_at_the_source', 62.0, 0.806, 0.67, 2.84), ('the_2015_merger_as_heard_on_earth', 67.6, 0.806, 0.67, 2.84), ('gro_j1655_40', 6.3, 1.0, 0.7, 3.0),
                          ('default_65', 65.0, 0.8, 0.7, 3.0), ('one_sun', 1.0, 0.8, 0.7, 3.0), ('milky_way_centre', 4.3e6, 0.8, 0.7, 3.0), ('largest', 1e8, 0.8, 0.7, 3.0)):
    r = E.real_scale(M, q, a, st)
    rs[name] = {k: ([float('%.5g' % x) for x in v] if isinstance(v, tuple) else (v if isinstance(v, int) else float('%.5g' % v))) for k, v in r.items()}
out['real_scale'] = dict(rule='octaves = 0 when 30 <= ring(spin 0.7) <= 4000 Hz, else ceil(log2(220 / ring)): into 220 to 440 Hz; one fold for Binary, Ring, Disk and the Events; '
                              'the Drone keeps B flat = 475.7 Hz (57 octaves): its keys are 35.1 cents sharp', hz_times_suns=dict(ring_spin0=R(E.F_UNIT * Q.qnm_F('220', 0.0), 1),
                         ring_spin07=R(E.F_UNIT * Q.qnm_F('220', 0.7), 1), disk_inner_spin0=R(G.isco_hz(1.0, 0.0), 1), disk_inner_spin07=R(G.isco_hz(1.0, 0.7), 1), pair=[1862, 2793], hawking_glow=R(E.HAWKING_HZ, 1)),
                         drone_cents=R(1200 * np.log2(G.PERSEUS_HZ * 2 ** 57 / (440 * 2 ** (1 / 12))), 2), cases=rs)
# falling tone ladder (for the Collapse tooltip): a source falling from far away is heard at 1 - sqrt(r_s / r)
out['collapse'] = dict(law='heard pitch / own pitch = 1 - sqrt(r_s / r) for a fall from rest far away', radius_in_rs_for_fifth_fourth_octave=[9, 16, 4])
json.dump(out, open(os.path.join(HERE, 'run3_numbers.json'), 'w'), indent=1)
print(json.dumps(out, indent=1))
