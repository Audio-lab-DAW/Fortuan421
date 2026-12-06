# task BH1 run 2: the measures behind docs/black-hole-dsp.md section 2.  python3 tools/bh-lab/run2_measure.py
# -> tools/bh-lab/run2_numbers.json
import json, os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sounds as S, bhcore as B, bhfall as F, measure as M

SR = 44100
R = {}


def r2(v):
    return float(np.round(v, 2))


def inst(y):
    a = signal.hilbert(y); ph = np.unwrap(np.angle(a))
    f = np.gradient(ph) * SR / (2 * np.pi)
    return np.abs(a), signal.sosfiltfilt(signal.butter(2, 60, fs=SR, output='sos'), f)


# ---- 1. neutral: Redshift 0, Smear 0, Tear 0, Dim 0, Hang off = the core of run 1 --------------------------------
sn = S.snare_hall(); neu = dict(mass=100, shift=0, smear=0, tear=0, dim=0)
yd0 = B.process(sn, dict(mass=100, q='Deep'))
_P = {**B.DEFAULTS, 'mass': 100}; _e = B.live_edges(24); _fc = B.band_centres(_e)
_G, _, _ = B.run_ctl(np.abs(B.lr4_split(sn, _e)), float(SR), _fc, _P, pw=0.5)
y0 = B.exact_two_pass(sn, _G, _e)                       # the core of section 1 with the smoother on q
R['neutral_err_db'] = dict(live=r2(M.db(np.max(np.abs(F.live2(sn, neu) - y0)))))
R['live_core_smoother_on_q'] = dict(
    clicks_80hz_db=r2(M.splatter_db(F.live2(0.5 * np.sin(2 * np.pi * 80 * np.arange(int(1.2 * SR)) / SR), dict(trig='Grid', grid_s=0.15, hor=30, mass=100, shift=0, smear=0, dim=0)))),
    clicks_80hz_db_run1=r2(M.splatter_db(B.process(0.5 * np.sin(2 * np.pi * 80 * np.arange(int(1.2 * SR)) / SR), dict(trig='Grid', grid_s=0.15, hor=30, mass=100)))),
    snare_attack_db=[r2(M.attack_db(y0, sn, q)) for q in S.SNARE_ONSETS], snare_tail_s=r2(M.tail_len(y0, 0.1, 2.6)))

# ---- 2. pitch track and purity on a 1 kHz sine: way B (Live, Deep) against way A ---------------------------------
t = np.arange(int(3.0 * SR)) / SR; sine = 0.5 * np.sin(2 * np.pi * 1000 * t)
Pp = dict(trig='Grid', grid_s=1.0, hor=400, hold=50, plunge=50, mass=100, depth=-6, shift=12, bend=1.5, dim=0, smear=0,
          dilate=100, tex=100)
tab = B.shape_table(50)
u = np.clip((t[SR:2 * SR] - 1.0 - 0.05) / 0.4, 0, 1)
rr = np.interp(u, np.linspace(0, 1, 257), tab)
target = 1000 * 2.0 ** (-12 * (1 - rr) ** 1.5 / 12)
sel = (u > 0.05) & (u < 0.95)
for name, fn, lat in (('B_live', lambda x, P: F.live2(x, P), 0), ('B_deep', lambda x, P: F.deep2(x, {**P, 'q': 'Deep', 'grain': 64}), 0),
                      ('A_deep', lambda x, P: F.deepA(x, {**P, 'q': 'Deep', 'grain': 64}), 0)):
    y = fn(sine, Pp); env, f = inst(y)
    cents = 1200 * np.log2(np.maximum(f[SR:2 * SR], 1) / target)
    e = M.db(env[SR:2 * SR]); es = signal.sosfiltfilt(signal.butter(2, 15, fs=SR, output='sos'), e)
    R['sine_' + name] = dict(pitch_err_cents_median=r2(np.median(np.abs(cents[sel]))), pitch_err_cents_max=r2(np.max(np.abs(cents[sel]))),
                             level_ripple_db_rms=r2(np.sqrt(np.mean((e - es)[sel] ** 2))))

# a click train inside the fall: does the falling part keep its transients? (90 % energy width of a click at mid fall)
ck = np.zeros(int(2.0 * SR)); ck[int(0.1 * SR)::int(0.05 * SR)] = 0.5
ck = signal.sosfilt(signal.butter(2, [300, 6000], 'band', fs=SR, output='sos'), ck) + 1e-4 * np.sin(2 * np.pi * 440 * np.arange(len(ck)) / SR)
Pc = dict(trig='Grid', grid_s=1.0, hor=600, hold=20, plunge=50, mass=100, depth=-6, shift=12, dim=0, smear=0, dilate=100, tex=100)


def click_w(y, c0):
    seg = y[c0 - int(0.02 * SR):c0 + int(0.045 * SR)]
    return M.spread_ms(seg, 0.9)


c0 = int((1.0 + 0.3) * SR)                      # the click 300 ms after the trigger at 1.0 s
R['click_width_ms_mid_fall'] = dict(
    source=r2(click_w(ck, c0)), B_live=r2(click_w(F.live2(ck, Pc), c0 + int(0.03 * SR))),
    B_deep=r2(click_w(F.deep2(ck, {**Pc, 'q': 'Deep', 'grain': 64}), c0 + int(0.03 * SR))),
    A_deep=r2(click_w(F.deepA(ck, {**Pc, 'q': 'Deep', 'grain': 64}), c0)))

# ---- 3. attacks with the defaults of section 2 (Redshift 7, Dim 50, Smear 20) against the same without ------------
dr, dons = S.drum_loop(); bs, bons = S.psy_bass()
for name, x, P, tt in (('snare', sn, dict(mass=100), S.SNARE_ONSETS), ('drums', dr, dict(hor=90), dons), ('bass', bs, dict(hor=60, mass=100), bons)):
    off = dict(shift=0, smear=0, dim=0); ya = F.live2(x, {**P, **off}); yb = F.live2(x, P)
    a = [M.attack_db(yb, ya, q) for q in tt]
    yda = F.deep2(x, {**P, **off, 'q': 'Deep'}); ydb = F.deep2(x, {**P, 'q': 'Deep'}); yA = F.deepA(x, {**P, 'q': 'Deep'}); yA0 = B.process(x, {**P, 'q': 'Deep'})
    b = [M.attack_db(ydb, yda, q) for q in tt]; cA = [M.attack_db(yA, yA0, q) for q in tt]
    R['attack_' + name] = dict(B_live_mean=r2(np.mean(a)), B_live_worst=r2(np.min(a)), B_deep_mean=r2(np.mean(b)), B_deep_worst=r2(np.min(b)),
                               A_deep_mean=r2(np.mean(cA)), A_deep_worst=r2(np.min(cA)))

# ---- 4. the sinking: spectral centroid through one fall (46 ms windows that stay inside the fall) ------------------
pad = S.pad()


def centroid(y, t0, n=2048):
    seg = y[int(t0 * SR):int(t0 * SR) + n] * np.hanning(n); p = np.abs(np.fft.rfft(seg)) ** 2
    f = np.fft.rfftfreq(n, 1 / SR); return float(np.sum(f * p) / (np.sum(p) + 1e-30))


R['centroid_hz_through_fall'] = {}
for sname, x, P, t0 in (('pad', pad, dict(trig='Grid', grid_s=1.0, hor=600, mass=100), 2.0), ('snare', sn, dict(hor=600, mass=100), 0.10)):
    for label, kw in (('no redshift', dict(shift=0, dim=0, smear=0)), ('redshift 7, dim 0', dict(dim=0)), ('redshift 7, dim 50 (default)', dict()),
                      ('redshift 7, dim 100', dict(dim=100)), ('redshift 24, dim 50', dict(shift=24)), ('blueshift 7, dim 50', dict(blue=1))):
        y = F.live2(x, {**P, **kw})
        R['centroid_hz_through_fall'][sname + ': ' + label] = [round(centroid(y, t0 + dt)) for dt in (0.0, 0.2, 0.4, 0.5, 0.56)]

# ---- 4b. Deep as changed in run 2 (pass 1 with root gains in front, root gains in the STFT): the core's measures ----
core = dict(mass=100, shift=0, smear=0, tear=0, dim=0, q='Deep')
yd = F.deep2(sn, core); t2 = S.SNARE_ONSETS[1]
lo_ = 0.5 * np.sin(2 * np.pi * 80 * np.arange(int(1.2 * SR)) / SR)
R['deep_core_run2'] = dict(
    snare_tail_s=r2(M.tail_len(yd, S.SNARE_ONSETS[0], 2.6)), snare_attack_db=[r2(M.attack_db(yd, sn, q)) for q in S.SNARE_ONSETS],
    pre_echo_db=r2(M.pre_echo_db(yd, sn, t2)), pre_echo_db_run1=r2(M.pre_echo_db(yd0, sn, t2)),
    clicks_80hz_db=r2(M.splatter_db(F.deep2(lo_, dict(trig='Grid', grid_s=0.15, hor=30, mass=100, shift=0, smear=0, dim=0, q='Deep')))),
    mass0_err_db=r2(M.db(np.max(np.abs(F.deep2(sn, {**core, 'mass': 0}) - sn)))),
    flatness_voice_db=r2(M.flatness_db(F.deep2(S.vocal(), {**core, 'mass': 60}), 0.3, 4.5) - M.flatness_db(S.vocal(), 0.3, 4.5)))

# ---- 5. how far the head falls behind at the horizon ------------------------------------------------------------
R['lag_ms_at_horizon'] = {}
for hor, sh in ((180, 7), (180, 24), (1000, 7), (1000, 24), (4000, 36)):
    _, ex = F.live2(0.5 * np.sin(2 * np.pi * 1000 * np.arange(int((hor / 1000 + 0.3) * SR)) / SR), dict(trig='Grid', grid_s=10.0, hor=hor, hold=20, mass=100, shift=sh, smear=0, dilate=100, tex=100), want=True)
    R['lag_ms_at_horizon']['hor %d shift %d' % (hor, sh)] = r2(ex['D'][10, int((0.02 + hor / 1000) * SR) - 2] / SR * 1000)

# ---- 6. splices (Dilate 0 = the head may lag 10 ms only; Blueshift always splices) ------------------------------
lo = 0.5 * np.sin(2 * np.pi * 80 * t); nz = np.random.default_rng(3).standard_normal(len(t)) * 0.1
Ps = dict(trig='Grid', grid_s=1.5, hor=1000, hold=20, plunge=50, mass=100, depth=-6, shift=12, dim=0, smear=0, tex=100)
R['splice'] = {}
for label, kw in (('red, dilate 0', dict(dilate=0)), ('red, dilate 30', dict(dilate=30)), ('red, dilate 100', dict(dilate=100)), ('blue', dict(blue=1))):
    y = F.live2(lo, {**Ps, **kw}); y1k = F.live2(sine, {**Ps, **kw}); yn = F.live2(nz, {**Ps, **kw})
    env, _ = inst(y1k); e = M.db(env[int(1.6 * SR):int(2.9 * SR)]); es = signal.sosfiltfilt(signal.butter(2, 8, fs=SR, output='sos'), e)
    en = M.db(M.rms_env(yn, 20.0)[int(1.6 * SR):int(2.9 * SR)]); ens = signal.sosfiltfilt(signal.butter(2, 4, fs=SR, output='sos'), en)
    R['splice'][label] = dict(clicks_80hz_db=r2(M.splatter_db(y)), sine_1k_ripple_db_rms=r2(np.sqrt(np.mean((e - es) ** 2))),
                              noise_ripple_db_rms=r2(np.sqrt(np.mean((en - ens) ** 2))))

# ---- 7. Smear and Tear -------------------------------------------------------------------------------------------
R['smear_click_width_ms'] = {}
for sm in (0, 20, 50, 100):
    y = F.live2(ck, {**Pc, 'shift': 0, 'smear': sm, 'hor': 400})
    R['smear_click_width_ms']['smear %d' % sm] = [r2(M.spread_ms(y[int((1.0 + dt - 0.004) * SR):int((1.0 + dt + 0.045) * SR)], 0.9)) for dt in (0.1, 0.3)]
R['tear_1k_beat_db'] = {}
for te in (0, 20, 50, 100):
    y = F.live2(sine, {**Pp, 'shift': 0, 'tear': te}); env, _ = inst(y)
    e = M.db(env[int(1.5 * SR):int(1.95 * SR)]); R['tear_1k_beat_db']['tear %d' % te] = r2(e.max() - e.min())

# ---- 8. Freeze ---------------------------------------------------------------------------------------------------
pl = S.pluck(); Pf = dict(hor=200, mass=100, hang=-24, linger=2.0)
y, ex = F.live2(pl, Pf, want=True); ynf = F.live2(pl, {**Pf, 'hang': -90})
on = np.nonzero(ex['ON'].any(axis=0))[0][0] / SR
gh = ex['ghost']; pk = M.rms_env(pl, 20.0)[int(on * SR):int((on + 0.1) * SR)].max()
lv = lambda q: M.db(np.sqrt(np.mean(gh[int(q * SR):int(q * SR) + 2205] ** 2)))
R['freeze_pluck'] = dict(ghost_level_db_under_peak=r2(M.db(np.abs(gh[int(on * SR):int((on + 0.5) * SR)]).max()) - M.db(np.abs(pl[int(on * SR):int((on + 0.1) * SR)]).max())), decay_db_per_s=r2((lv(on + 1.45) - lv(on + 0.45))),
                         tail_s_hang_off=r2(M.tail_len(ynf, on, on + 2.4)), tail_s_hang_on_minus60=r2(M.tail_len(y, on, on + 2.4, 60.0)))
ys = F.live2(lo, dict(trig='Grid', grid_s=0.25, hor=60, mass=100, hang=-24, linger=1.0, shift=0, dim=0, smear=0))
R['freeze_clicks_80hz_db'] = r2(M.splatter_db(ys))
yg, exg = F.live2(sine, dict(trig='Grid', grid_s=2.5, hor=150, mass=100, hang=-20, linger=4.0, shift=0, dim=0, smear=0), want=True)
env, f = inst(exg['ghost']); e = M.db(env[int(0.6 * SR):int(1.6 * SR)]); es = signal.sosfiltfilt(signal.butter(2, 3, fs=SR, output='sos'), e)
R['freeze_sine_ghost'] = dict(ripple_db_rms=r2(np.sqrt(np.mean((e - es) ** 2))), pitch_hz=r2(np.median(f[int(0.6 * SR):int(1.6 * SR)])))
yg, exg = F.live2(sine, dict(trig='Grid', grid_s=2.5, hor=150, mass=100, hang=-20, linger=2.0, shift=12, dim=0, smear=0, hold=20), want=True)
_, f = inst(exg['ghost'])
R['freeze_sink_semitones'] = dict(at_start=r2(12 * np.log2(f[int(0.3 * SR)] / 1000)), after_linger=r2(12 * np.log2(f[int(2.15 * SR)] / 1000)))

# ---- 9. White hole -------------------------------------------------------------------------------------------------
Pw = dict(mass=100, hor=300, pol='White', hold=40)
y, ex = F.live2(sn, Pw, want=True); t2 = S.SNARE_ONSETS[1]
e = M.rms_env(y, 10.0)
R['white_snare'] = dict(latency_ms=r2(ex['lat'] / SR * 1000), attack_db=r2(M.attack_db(y, sn, t2)),
                        swell_db_at_minus=[r2(M.db(e[int((t2 - d) * SR)]) - M.db(np.abs(sn[int(t2 * SR):int((t2 + 0.015) * SR)]).max())) for d in (0.3, 0.2, 0.1, 0.03)],
                        tail_s_after_hit=r2(M.tail_len(y, t2, t2 + 2.0)), source_tail_s=r2(M.tail_len(sn, t2, t2 + 2.2)))
_, f = inst(F.live2(sine, dict(trig='Grid', grid_s=1.0, hor=400, hold=20, plunge=50, mass=100, depth=-6, shift=12, dim=0, smear=0, tex=100, pol='White')))
R['white_pitch_semitones_before_hit'] = [r2(12 * np.log2(f[int((2.0 - d) * SR)] / 1000)) for d in (0.35, 0.2, 0.1, 0.02)]
yw = F.live2(dr, dict(hor=120, pol='White'))
R['white_drums_attack_db'] = dict(mean=r2(np.mean([M.attack_db(yw, dr, q) for q in dons[1:]])), worst=r2(np.min([M.attack_db(yw, dr, q) for q in dons[1:]])))
R['white_clicks_80hz_db'] = r2(M.splatter_db(F.live2(lo, dict(trig='Grid', grid_s=0.25, hor=200, mass=100, pol='White'))))

json.dump(R, open(os.path.join(HERE, 'run2_numbers.json'), 'w'), indent=1)
print(json.dumps(R, indent=1))
