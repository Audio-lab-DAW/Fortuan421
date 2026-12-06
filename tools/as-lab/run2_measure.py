# task AS1 run 2: the numbers behind docs/alpha-centauri-dsp.md section 2.   python3 tools/as-lab/run2_measure.py -> run2_numbers.json
import json, os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import reactor as R, amps as A
SR = R.SR; out = {}
db = lambda v: float(20 * np.log10(max(abs(v), 1e-12)))
r1 = lambda v: round(float(v), 1); r2 = lambda v: round(float(v), 2)


def steady(P, f0, sec, os_=R.OS, key=36):
    N = int(sec * SR) * os_
    return A.render(P, np.full(N, float(f0)), np.ones(N), np.arange(N) / (SR * os_), key, f0, SR, os_)[0]


def err_db(y, ref):
    n = min(len(y), len(ref)); e = y[1000:n - 1000] - ref[1000:n - 1000]
    return r1(10 * np.log10((e ** 2).sum() / (ref[1000:n - 1000] ** 2).sum()))


def spec(y, n=1 << 17):
    return np.abs(np.fft.rfft(y * np.hanning(len(y)), n)) ** 2, np.fft.rfftfreq(n, 1 / SR)


def centroid(y):
    X, f = spec(y); return r1((X * f).sum() / X.sum())


def length_ms(y, floor_db=-40.0):
    e = np.abs(y); i = np.nonzero(e > e.max() * 10 ** (floor_db / 20))[0]; return r2((i[-1] - i[0]) / SR * 1000)

# 1 Bend: brightness against Mass, Lens and Folds; aliasing against a 16 x render
B = A.P_(iso='Core', ipos=0.35, charge=1.0, cenv=0.0, e115=0.3)
out['bend_centroid_hz_vs_mass_55hz'] = {str(m): centroid(steady(dict(B, a1amt=m / 100), 55.0, 1.0)) for m in (0, 25, 50, 75, 100)}
out['bend_centroid_hz_vs_lens_mass70'] = {str(l): centroid(steady(dict(B, a1amt=0.7, lens=l / 100), 55.0, 1.0)) for l in (0, 25, 50, 75, 100)}
out['bend_centroid_hz_vs_folds_55hz'] = {str(k): centroid(steady(dict(B, folds=float(k)), 55.0, 1.0)) for k in (0, 1, 2, 4, 8)}
out['bend_peak_speed_vs_mass'] = {str(m): r1(sum(R.bend_consts(m / 100, 0.5)[:2])) for m in (25, 50, 75, 100)}
rows = []
for pos in (0.35, 1.0):
    for f0 in (49, 196, 784, 3136):
        for m, k in ((0.5, 0), (1.0, 0), (0.0, 2), (0.0, 8), (0.7, 4)):
            P = dict(B, ipos=pos, a1amt=m, folds=float(k)); ref = steady(P, f0, 0.4, 16)
            rows.append(dict(pos=pos, hz=f0, mass=m, folds=k, x2=err_db(steady(P, f0, 0.4, 2), ref), x4=err_db(steady(P, f0, 0.4, 4), ref)))
out['bend_alias_db'] = rows
for sel, name in ((lambda r: r['folds'] == 0, 'mass_only'), (lambda r: r['folds'] > 0, 'with_folds')):
    for k in ('x2', 'x4'):
        v = [r[k] for r in rows if sel(r)]; out['bend_alias_%s_%s' % (name, k)] = dict(worst=max(v), median=r1(np.median(v)))
PSY = A.P_(iso='Core', ipos=0.35, charge=1.0, cenv=3.0, ctime=50, half=1.0, e115=0.6, len=85, aa=0.5, ar=4)
d = {}
for m in (0, 30, 60):
    y = np.concatenate([A.pulse_note(dict(PSY, a1amt=m / 100), 31)[0], np.zeros(2000)]); X = np.abs(np.fft.rfft(y, 1 << 17)) ** 2; f = np.fft.rfftfreq(1 << 17, 1 / SR)
    d[str(m)] = r1(100 * X[(f > 49 * 0.7) & (f < 49 * 1.4)].sum() / X.sum())
out['psy_fundamental_share_pct_vs_mass'] = d
out['psy_through_amps_equals_run1'] = float(np.max(np.abs(A.pulse_note(PSY, 31)[0] - R.pulse_note(PSY, 31))))

# 2 Lattice: the ratio sets, the morph, the levels, the ticks
out['lattice_ratios'] = {n: [round(float(v), 4) for v in A.lattice_ratios(s)] for n, s in (('cubic', 0), ('hex', 1 / 3), ('quasi', 2 / 3), ('harmonic', 1), ('half_cubic_hex', 1 / 6))}
imp = np.zeros(SR); imp[0] = 1; y = A.lattice(imp, 500.0, 0.0, 2000, 1); X, f = spec(y, 1 << 18); pk = []
for rk in A.lattice_ratios(0.0)[:6]:
    m = (f > 500 * rk * 0.97) & (f < 500 * rk * 1.03); pk.append(r1(1200 * np.log2(f[m][np.argmax(X[m])] / (500 * rk))))
out['lattice_mode_error_cents_first6'] = pk
TICK = A.P_(iso='Core', ipos=0.6, charge=4.0, cenv=0.0, half=0.5, e115=0.4, a1=0.0, a2=-90.0, ticks=1)
rows = []
for name, P, key in (('bare tick C6', TICK, 84), ('bare tick C7', TICK, 96), ('bare tick C7, Half-life 20 %', dict(TICK, half=0.2), 96), ('three emissions C7', dict(TICK, ticks=3), 96),
                     ('crystal tick C6, Ring 30 ms', dict(TICK, a1=-90.0, a2=0.0, a2amt=0.0, lring=30.0), 84),
                     ('crystal tick C6, Ring 400 ms', dict(TICK, a1=-90.0, a2=0.0, a2amt=0.0, lring=400.0), 84)):
    y = A.tick_note(P, key)[0]; y2 = A.tick_note(P, key)[0]
    rows.append(dict(name=name, length_ms_to_minus_40=length_ms(y), peak_at_ms=r2(np.argmax(np.abs(y)) / SR * 1000), centroid_hz=centroid(np.concatenate([y, np.zeros(4096)])),
                     peak_db=r1(db(np.abs(y).max())), hit_to_hit_diff=float(np.max(np.abs(y - y2)))))
out['ticks'] = rows
lv = []
for key in (48, 60, 84, 96):
    raw = db(np.abs(A.tick_note(TICK, key)[0]).max())
    for ring in (20, 400, 2000):
        for st in (0.0, 0.5):
            for sh in (0.0, 0.67, 1.0):
                lv.append(db(np.abs(A.tick_note(dict(TICK, a1=-90.0, a2=0.0, a2amt=st, lring=ring, lshape=sh), key)[0]).max()) - raw)
out['lattice_tick_level_re_reactor_db'] = dict(lowest=r1(min(lv)), highest=r1(max(lv)), median=r1(np.median(lv)))

# 3 Beam: the comb's tuning, its ring, and the zap's aliasing
rows = []
for hz in (55.0, 440.0, 1760.0, 5000.0):
    for pol in ('All', 'Odd'):
        imp = np.zeros(SR * 3); imp[0] = 1; y = A.beam(imp, np.full(SR * 3, hz), 0.95, pol); X = np.abs(np.fft.rfft(y, 1 << 20)) ** 2; f = np.fft.rfftfreq(1 << 20, 1 / SR); m = (f > hz * 0.94) & (f < hz * 1.06)
        e = np.abs(y); i = np.nonzero(e > e.max() * 1e-3)[0]
        rows.append(dict(hz=hz, pol=pol, tuning_error_cents=r1(1200 * np.log2(f[m][np.argmax(X[m])] / hz)), ring_ms_to_minus_60=r1(i[-1] / SR * 1000),
                         ideal_ring_ms=r1(3.0 / -np.log10(0.95) / hz / (2.0 if pol == 'Odd' else 1.0) * 1000)))
out['beam_comb'] = rows
ZAP = A.P_(iso='Core', ipos=0.4, charge=1.0, cenv=0.0, e115=0.5, bsweep=4.0, btime=150.0)
rows = []
for name, P, key in (('zap 4 octaves down, 150 ms, C3', ZAP, 48), ('zap 5 octaves, 40 ms, C4', dict(ZAP, bsweep=5.0, btime=40.0), 60), ('bright zap (Core 100 %), 3 octaves, 80 ms, C4', dict(ZAP, ipos=1.0, bsweep=3.0, btime=80.0), 60),
                     ('rise 3 octaves up, 400 ms, C5', dict(ZAP, bsweep=-3.0, btime=400.0), 72), ('zap with Mass 60 %', dict(ZAP, a1amt=0.6), 48)):
    y = A.beam_note(P, key)[0]; ref = A.beam_note(P, key, os_=16)[0]; n = min(len(y), len(ref)); e = y[:n] - ref[:n]
    rows.append(dict(name=name, x2=r1(10 * np.log10((e ** 2).sum() / (ref[:n] ** 2).sum())), length_ms=length_ms(y, -60.0), peak_db=r1(db(np.abs(y).max()))))
    y4 = A.beam_note(P, key, os_=4)[0]; e = y4[:n] - ref[:n]; rows[-1]['x4'] = r1(10 * np.log10((e ** 2).sum() / (ref[:n] ** 2).sum()))
out['zap_alias_db'] = rows

# 4 Focus and Belly first: a wide bass must stay mono under 150 Hz
REESE = A.P_(iso='Core', ipos=0.55, charge=2.0, cenv=0.0, half=1.0, e115=0.45, drift=0.0, a1=-3.0, a2=-90.0, a3=-6.0, a3amt=0.0, bsweep=0.0,
             focus=0.4, fshape='Detune', belly=0, sub=-4.0, suboct=-1, e1x=-35, e3x=0)
lo = signal.butter(4, 150, 'low', fs=SR, output='sos'); hi = signal.butter(4, 300, 'high', fs=SR, output='sos'); rows = []
for name, P in (('Belly off, Focus 40 %', REESE), ('Belly on, Focus 40 %', dict(REESE, belly=1)), ('Belly off, Focus 100 %', dict(REESE, focus=1.0))):
    L, Rr = A.hover_line(P, [(0.0, 2.8, 41, 1.0)], 3.0); L, Rr = L[SR // 4:int(2.7 * SR)], Rr[SR // 4:int(2.7 * SR)]
    Ll, Rl = signal.sosfilt(lo, L), signal.sosfilt(lo, Rr); Lh, Rh = signal.sosfilt(hi, L), signal.sosfilt(hi, Rr)
    cor = lambda a, b: r2(np.sum(a * b) / np.sqrt(np.sum(a * a) * np.sum(b * b) + 1e-30))
    env = np.sqrt(signal.sosfilt(signal.butter(2, 8, 'low', fs=SR, output='sos'), (0.5 * (Ll + Rl)) ** 2).clip(1e-12))[SR // 2:]
    rows.append(dict(name=name, correlation_under_150=cor(Ll, Rl), correlation_above_300=cor(Lh, Rh),
                     mono_sum_change_under_150_db=r2(10 * np.log10(np.mean((0.5 * (Ll + Rl)) ** 2) / (0.5 * np.mean(Ll ** 2) + 0.5 * np.mean(Rl ** 2)))),
                     low_band_ripple_db=r1(db(env.max()) - db(env.min())), under_150_pct=r1(100 * (np.mean(Ll ** 2) + np.mean(Rl ** 2)) / (np.mean(L ** 2) + np.mean(Rr ** 2)))))
out['belly'] = rows
out['focus_detune_cents'] = {str(F): r1(1200 * np.log2(A.focus_plan(dict(REESE, focus=F / 100))[0][2])) for F in (100, 75, 50, 25, 0)}
out['focus_time_ms'] = {str(F): r1(1000 * A.focus_plan(dict(REESE, focus=F / 100, fshape='Time'))[1][1]) for F in (100, 75, 50, 25, 0)}
out['tilt_db'] = {}
for hz in (100, 1000, 10000):
    t = np.arange(SR) / SR; s = np.sin(2 * np.pi * hz * t); out['tilt_db'][str(hz)] = [r1(db(np.std(A.tilt(s, ty)[SR // 2:]) / np.std(s))) for ty in (-1.0, -0.5, 0.5, 1.0)]
json.dump(out, open(os.path.join(HERE, 'run2_numbers.json'), 'w'), indent=1)
for k, v in out.items():
    print(k, json.dumps(v) if not isinstance(v, list) else '\n  ' + '\n  '.join(json.dumps(x) for x in v))
