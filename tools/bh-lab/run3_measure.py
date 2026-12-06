# task BH1 run 3: the measures behind docs/black-hole-dsp.md section 3.  python3 tools/bh-lab/run3_measure.py
# -> tools/bh-lab/run3_numbers.json
import json, os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sounds as S, bhcore as B, bhfall as F, bhorbit as O, measure as M

SR = 44100
R = {}


def r2(v):
    return float(np.round(v, 2))


def rms(v):
    return float(np.sqrt(np.mean(np.square(v))))


def inst(y, lp=30):
    a = signal.hilbert(y); f = np.gradient(np.unwrap(np.angle(a))) * SR / (2 * np.pi)
    return np.abs(a), signal.sosfiltfilt(signal.butter(2, lp, fs=SR, output='sos'), f)


sn = S.snare_hall(); dr, dons = S.drum_loop(); bs, bons = S.psy_bass()
t3 = np.arange(int(4.0 * SR)) / SR; sine = 0.5 * np.sin(2 * np.pi * 1000 * t3)
s80 = 0.5 * np.sin(2 * np.pi * 80 * np.arange(int(1.2 * SR)) / SR)
# a steady state at the horizon: one grid trigger, a shallow floor, so the fallen sound stays audible at r = 0
HOR = dict(trig='Grid', grid_s=10.0, hor=300, hold=20, plunge=50, mass=100, depth=-6, tex=100, shift=0, dim=0, smear=0, turb=0)

# ---- 1. neutral, attacks, clicks ---------------------------------------------------------------------------------
y0 = F.live2(sn, dict(mass=100)); y = O.live3(sn, dict(mass=100, turb=0))
R['neutral_err_db'] = r2(M.db(np.max(np.abs(y - y0))))
yd = O.live3(sn, dict(mass=100))
R['default_turb10_level_change_db'] = r2(M.db(rms(yd)) - M.db(rms(y)))
full = dict(spin=100, srate=3, dopp=100, heat=100, turb=100)
att = {}
for name, x, P, tt in (('snare', sn, dict(mass=100), S.SNARE_ONSETS), ('drums', dr, dict(hor=90), dons), ('bass', bs, dict(hor=60, mass=100), bons)):
    ya = O.live3(x, {**P, 'turb': 0}); yb = O.live3(x, {**P, **full})
    d = [M.attack_db(yb[c], ya[c], q) for q in tt for c in (0, 1)]
    att[name] = dict(worst_low=r2(min(d)), worst_high=r2(max(d)))
R['attacks_spin_heat_turb_full_vs_off_db'] = att
Pg = dict(trig='Grid', grid_s=0.15, hor=30, mass=100, shift=0, smear=0, dim=0)
R['clicks_80hz_grid_db'] = {k: r2(max(M.splatter_db(O.live3(s80, {**Pg, **p})[c]) for c in (0, 1))) for k, p in (
    ('off', dict(turb=0)), ('spin100_12hz_doppler100', dict(spin=100, srate=12, dopp=100, turb=0)), ('turb100', dict(turb=100)),
    ('smear100_run2', dict(smear=100, turb=0)))}

# ---- 2. Spin: rates (Kepler), swing, Doppler ---------------------------------------------------------------------
c = O.C3
R['kepler_rate_factor'] = {('r=%.2f' % r): r2(((r + c['kep_in']) / (1 + c['kep_in'])) ** -1.5) for r in (1.0, 0.75, 0.5, 0.25, 0.0)}
y, ex = O.live3(sine, {**HOR, 'spin': 100, 'srate': 2.0, 'kepler': 0, 'dopp': 0}, want=True)
seg = slice(int(1.5 * SR), int(3.5 * SR))
eL, fL = inst(y[0]); eR, fR = inst(y[1])
bal = M.db(eR[seg]) - M.db(eL[seg])
z = np.nonzero(np.diff(np.sign(bal)) != 0)[0]
R['spin_2hz_at_horizon'] = dict(measured_hz=r2(SR / (2 * np.mean(np.diff(z)))), balance_swing_db=r2(np.percentile(np.abs(bal), 99)),
                               mono_sum_dip_db=r2(M.db(np.min(np.abs(signal.hilbert(y[0] + y[1]))[seg])) - M.db(np.max(np.abs(signal.hilbert(y[0] + y[1]))[seg]))),
                               power_ripple_db=r2(np.ptp(10 * np.log10(eL[seg] ** 2 + eR[seg] ** 2))))
y, ex = O.live3(sine, {**HOR, 'spin': 100, 'srate': 2.0, 'kepler': 100, 'dopp': 0}, want=True)
eL, fL = inst(y[0]); eR, fR = inst(y[1]); bal = M.db(eR[seg]) - M.db(eL[seg]); z = np.nonzero(np.diff(np.sign(bal)) != 0)[0]
R['spin_2hz_kepler100_at_horizon_hz'] = r2(SR / (2 * np.mean(np.diff(z))))
for rate in (0.5, 2.0, 8.0):
    y, ex = O.live3(sine, {**HOR, 'spin': 100, 'srate': rate, 'kepler': 0, 'dopp': 100}, want=True)
    eL, fL = inst(y[0], 60); eR, fR = inst(y[1], 60)
    m = 0.5 * (y[0] + y[1]); em, fm = inst(m, 60)
    cents = 1200 * np.log2(fm[seg] / 1000.0)
    lv = 10 * np.log10(eL[seg] ** 2 + eR[seg] ** 2); pos = ex['xpos'][int(np.argmin(np.abs(ex['fc'] - 1000)))][seg]
    R['doppler100_rate_%g' % rate] = dict(pitch_swing_cents=r2(np.percentile(np.abs(cents), 99)),
                                         approaching_side_louder_db=r2(np.mean(lv[pos < -0.9]) - np.mean(lv[pos > 0.9])))
# the fall of a snare tail: how wide it gets
for nm, pp in (('spin0', dict()), ('spin100', dict(spin=100, srate=2)), ('spin100_width200', dict(spin=100, srate=2, swid=200)), ('spin100_both', dict(spin=100, srate=2, sdir='Both'))):
    y = O.live3(sn, dict(mass=100, hor=600, turb=0, **pp))
    a, b = int(0.25 * SR), int(0.7 * SR)
    R.setdefault('snare_fall_side_to_mid_db', {})[nm] = r2(M.db(rms(y[0, a:b] - y[1, a:b]) + 1e-12) - M.db(rms(y[0, a:b] + y[1, a:b])))
yl = O.live3(sn, dict(mass=100, hor=600, turb=0, spin=100, srate=2, sdir='Left')); yr = O.live3(sn, dict(mass=100, hor=600, turb=0, spin=100, srate=2))
R['left_mirrors_right_err_db'] = r2(M.db(np.max(np.abs(yl[0] - yr[1])) + 1e-12))

# ---- 3. Heat and Turbulence at the horizon ------------------------------------------------------------------------
def harm(y, f0=1000.0):
    w = np.hanning(len(y)); sp = np.abs(np.fft.rfft(y * w)); fr = np.fft.rfftfreq(len(y), 1 / SR)
    pk = lambda f: np.max(sp[(fr > f * 0.97) & (fr < f * 1.03)])
    return M.db(pk(3 * f0) / pk(f0)), M.db(pk(5 * f0) / pk(f0)), M.db(pk(2 * f0) / pk(f0))


ref = O.live3(sine, HOR)[0][seg]
for lvl, nm in ((1.0, ''), (0.1, '_input_20db_lower')):
    refl = O.live3(sine * lvl, HOR)[0][seg]
    for h in (25, 50, 100):
        y = O.live3(sine * lvl, {**HOR, 'heat': h})[0][seg]
        h3, h5, h2 = harm(y)
        R['heat%d%s' % (h, nm)] = dict(third_db=r2(h3), fifth_db=r2(h5), second_db=r2(h2), level_change_db=r2(M.db(rms(y)) - M.db(rms(refl))))
for nm, x in (('noise_tail', S.noise_tail()), ('pad', S.pad())):
    P = dict(HOR, grid_s=10.0, hor=300)
    a = O.live3(x, P)[0][seg]; b = O.live3(x, {**P, 'heat': 100})[0][seg]
    R['heat100_level_change_db_' + nm] = r2(M.db(rms(b)) - M.db(rms(a)))
for tb in (10, 50, 100):
    y = O.live3(sine, {**HOR, 'turb': tb})[0][seg]; e, f = inst(y, 40)
    R['turb%d' % tb] = dict(level_swing_db=r2(np.ptp(M.db(e)) / 2), pitch_wobble_cents=r2(np.percentile(np.abs(1200 * np.log2(f / 1000.0)), 99)))

# ---- 4. Photon ring ----------------------------------------------------------------------------------------------
base = O.live3(sn, dict(mass=100, turb=0))
for rg in (-12, -6, 6, 12):
    y = O.live3(sn, dict(mass=100, turb=0, ring=rg))
    R['ring_%+d_attack_db' % rg] = [r2(M.attack_db(y[0], base[0], q, win_ms=5.0)) for q in S.SNARE_ONSETS]
    R['ring_%+d_tail_s' % rg] = r2(M.tail_len(y[0], 0.1, 2.6))
hit = np.zeros(int(1.0 * SR)); hh = S.snare_hit(); hit[int(0.1 * SR):int(0.1 * SR) + min(len(hh), int(0.02 * SR))] = hh[:int(0.02 * SR)] * np.hanning(2 * int(0.02 * SR))[int(0.02 * SR):][:min(len(hh), int(0.02 * SR))]
y, ex = O.live3(hit, dict(mass=100, turb=0, orbits=6, pgap=40, pfade=12), want=True)
e = M.rms_env(ex['ring'][0], 2.0); p0 = M.rms_env(ex['A'][0], 2.0).max()
tn = O.ring_times(dict(pgap=40))
R['copies_gap40_fade12'] = dict(times_ms=[r2(v / SR * 1000) for v in tn],
                                levels_db=[r2(M.db(e[int(0.1 * SR) + v - 40:int(0.1 * SR) + v + int(0.004 * SR)].max() / p0)) for v in tn[:3]] + ['later copies overlap'])
for gl in (50, 100):
    yg, exg = O.live3(sn, dict(mass=100, turb=0, orbits=3, glow=gl), want=True)
    y3, ex3 = O.live3(sn, dict(mass=100, turb=0, orbits=3), want=True)
    R['glow%d_adds_db_over_ring' % gl] = r2(M.db(rms(exg['ring'] - ex3['ring'])) - M.db(rms(ex3['ring'] + ex3['A'])))
R['glow_centre_hz'] = {('mass%d' % m): r2(c['glow_f'] * 2.0 ** (-m / c['glow_mass'])) for m in (0, 60, 100, 150)}

# ---- 5. Hawking ---------------------------------------------------------------------------------------------------
for nm, x in (('snare', sn), ('drums', dr), ('pad', S.pad())):
    y, ex = O.live3(x, dict(mass=100, turb=0, shift=0, smear=0), want=True)
    R.setdefault('swallowed_plus_kept_vs_input_db', {})[nm] = r2(M.db(rms(ex['sw'][0] + ex['core'][0] - x)) - M.db(rms(x)))
y, ex = O.live3(sn, dict(mass=0, turb=0), want=True)
R['swallowed_at_mass0_db'] = r2(M.db(np.max(np.abs(ex['sw'])) + 1e-12))
R['mass0_all_defaults_err_db'] = r2(M.db(np.max(np.abs(O.live3(sn, dict(mass=0))[0] - sn)) + 1e-12))


def centroid(v):
    sp = np.abs(np.fft.rfft(v * np.hanning(len(v)))) ** 2; fr = np.fft.rfftfreq(len(v), 1 / SR)
    return float(np.sum(sp * fr) / np.sum(sp))


for tp, ms in ((0, 60), (50, 60), (100, 60), (50, 20), (50, 150)):
    y, ex = O.live3(sn, dict(mass=ms, turb=0, hawk=0, htemp=tp), want=True)
    R['hawking_temp%d_mass%d' % (tp, ms)] = dict(centroid_hz=r2(centroid(ex['hawk'][0, int(0.3 * SR):int(2.0 * SR)])),
                                                level_vs_swallowed_db=r2(M.db(rms(ex['hawk'])) - M.db(rms(ex['sw']))))
y, ex = O.live3(sn, dict(mass=100, turb=0, hawk=-6, hdel=500), want=True)
R['hawking_delay500_first_sound_ms'] = r2(np.argmax(np.abs(ex['hawk'][0]) > 1e-4) / SR * 1000 - np.argmax(np.abs(ex['sw'][0]) > 1e-4 / 0.5) / SR * 1000)

# ---- 6. Orbit and Inspiral ----------------------------------------------------------------------------------------
one = np.zeros(int(4.0 * SR)); one[:int(1.3 * SR)] = sn[:int(1.3 * SR)]; one[int(1.2 * SR):int(1.3 * SR)] *= np.linspace(1, 0, int(0.1 * SR))
Po = dict(mass=100, hor=200, turb=0, shift=0, dim=0, smear=0, cap=100, oper=250, odec=6)
y, ex = O.live3(one, Po, want=True)
ob = ex['orbit'][0]; pk = [M.rms_env(ob, 20.0)[int((0.1 + 0.15 + 0.25 * m) * SR):int((0.1 + 0.15 + 0.25 * (m + 1)) * SR)].max() for m in range(1, 9)]
R['orbit_decay6_per_turn_db'] = [r2(M.db(pk[i + 1] / pk[i])) for i in range(6)]
R['orbit_first_turn_under_hit_db'] = r2(M.db(pk[0]) - M.db(np.max(np.abs(one))))
for ins in (25, 50, 100):
    y, ex = O.live3(one, {**Po, 'insp': ins}, want=True)
    DD = ex['DD']; i0 = int(0.1 * SR); end = np.nonzero(DD[i0 + 100:] == 0)[0]
    tm = (end[0] + 100) / SR if len(end) else float('nan')
    turns = float(np.sum(1.0 / DD[i0:i0 + int(tm * SR) - 1])) if len(end) else float('nan')
    R['inspiral%d' % ins] = dict(merge_after_s=r2(tm), predicted_s=r2(c['orb_k'] * 0.25 / (ins / 100)), turns=r2(turns),
                                 loop_ms_at_half_time=r2(DD[i0 + int(tm * SR / 2)] / SR * 1000), last_loop_ms=r2(DD[i0 + int(tm * SR) - 2] / SR * 1000),
                                 level_at_merger_under_hit_db=r2(M.db(M.rms_env(ex['orbit'][0], 10.0)[i0 + int(tm * SR) - 300]) - M.db(np.max(np.abs(one)))),
                                 peak_orbit_under_hit_db=r2(M.db(np.max(np.abs(ex['orbit']))) - M.db(np.max(np.abs(one)))))
# the chirp on a tone: a 400 Hz burst caught in the loop
tb_ = np.arange(int(4.0 * SR)) / SR; burst = 0.5 * np.sin(2 * np.pi * 400 * tb_) * (tb_ > 0.1) * (tb_ < 0.5)
y, ex = O.live3(burst, {**Po, 'hor': 250, 'insp': 100, 'odec': 3}, want=True)
e, f = inst(ex['orbit'][0], 80); i0 = int(0.1 * SR)
R['chirp_400hz_inspiral100'] = {('%.2f_of_merge_time' % q): r2(f[i0 + int(q * 0.9375 * SR)]) for q in (0.5, 0.7, 0.85, 0.95, 0.99)}
R['chirp_formula_one_pass_ratio'] = {('%.2f' % q): r2(1 + 0.375 / 3.75 * (1 - q) ** -0.625) for q in (0.0, 0.5, 0.7, 0.85, 0.95, 0.99)}
hp = signal.sosfilt(signal.butter(4, 3000, 'high', fs=SR, output='sos'), ex['orbit'][0])
R['chirp_merger_click_db_under_burst'] = r2(M.db(np.max(np.abs(hp[i0 + int(0.93 * SR):i0 + int(0.96 * SR)]))) - M.db(0.5))
# stability: Capture 100, Decay 1 dB, a dense bass line for 5 s
y, ex = O.live3(bs, dict(hor=60, mass=100, turb=0, cap=100, oper=107, odec=1, insp=0), want=True)
R['orbit_decay1_bass_peak_db'] = dict(orbit=r2(M.db(np.max(np.abs(ex['orbit'])))), input=r2(M.db(np.max(np.abs(bs)))))

json.dump(R, open(os.path.join(HERE, 'run3_numbers.json'), 'w'), indent=1)
print(json.dumps(R, indent=1))
