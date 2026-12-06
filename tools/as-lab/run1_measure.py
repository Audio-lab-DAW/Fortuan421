# task AS1 run 1: the numbers behind docs/alpha-centauri-dsp.md section 1.   python3 tools/as-lab/run1_measure.py -> run1_numbers.json
# Written against run 1's make_examples.py (commit 156b639); run 2 replaced the examples, the numbers of run 1 stay in run1_numbers.json.
import json, os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import reactor as R, make_examples as E
SR = R.SR; out = {}
db = lambda v: float(20 * np.log10(max(abs(v), 1e-12)))
r1 = lambda v: round(float(v), 1)


def steady(P, f0, sec, os_=R.OS, vel=1.0, key=36):
    N = int(sec * SR) * os_
    return R.voice(P, np.full(N, f0), np.full(N, vel), key, SR, os_)


def err_db(y, ref):
    n = min(len(y), len(ref)); e = y[1000:n - 1000] - ref[1000:n - 1000]
    return r1(10 * np.log10((e ** 2).sum() / (ref[1000:n - 1000] ** 2).sum()))

# 1 band-limiting: the error against a 16 times oversampled render, four ways
rows = []
for iso, pos in (('Core', 1.0), ('Core', 0.0), ('Shard', 0.8)):
    for f0 in (49, 196, 784, 3136):
        for c in (2, 7.3, 24):
            P = R.P_(iso=iso, ipos=pos, charge=c, cenv=0, half=0.6, e115=0.5); ref = steady(P, f0, 0.5, 16)
            rows.append(dict(iso=iso, pos=pos, hz=f0, charge=c, plain=err_db(steady(dict(P, _nomip=1), f0, 0.5, 1), ref),
                             mip=err_db(steady(P, f0, 0.5, 1), ref), mip_x2=err_db(steady(P, f0, 0.5, 2), ref), mip_x4=err_db(steady(P, f0, 0.5, 4), ref)))
out['alias_db'] = rows
for k in ('plain', 'mip', 'mip_x2', 'mip_x4'):
    v = [r[k] for r in rows]; out['alias_' + k] = dict(worst=max(v), median=r1(np.median(v)))

# 2 the psy bass (example 1's preset) on E1 to A1
hp = signal.butter(4, 3000, 'high', fs=SR, output='sos'); rows = []
for key in (28, 29, 31, 33):
    y = R.pulse_note(E.PSY, key, pad_ms=40); f0 = R.key_hz(key); n = 1 << 17
    X = np.abs(np.fft.rfft(y, n)) ** 2; f = np.fft.rfftfreq(n, 1 / SR)
    e = np.abs(y); last = np.nonzero(e > e.max() * 1e-3)[0][-1] / SR * 1000
    rows.append(dict(key=key, hz=r1(f0), fundamental_share_pct=r1(100 * X[(f > f0 * 0.7) & (f < f0 * 1.4)].sum() / X.sum()),
                     below_150_pct=r1(100 * X[f < 150].sum() / X.sum()), length_ms=r1(last),
                     click_db=r1(db(np.max(np.abs(signal.sosfilt(hp, y)[:int(0.004 * SR)]))) - db(e.max())),
                     hit_to_hit_diff=float(np.max(np.abs(y - R.pulse_note(E.PSY, key, pad_ms=40))))))
out['psy'] = rows
out['psy_click_vs_attack_db'] = {str(a): r1(db(np.max(np.abs(signal.sosfilt(hp, R.pulse_note(dict(E.PSY, aa=a), 31))[:int(0.004 * SR)]))) - db(np.max(np.abs(R.pulse_note(dict(E.PSY, aa=a), 31))))) for a in (0.2, 0.5, 1, 2, 4)}
out['psy_click_vs_sweep_db'] = {str(c): r1(db(np.max(np.abs(signal.sosfilt(hp, R.pulse_note(dict(E.PSY, cenv=c), 31))[:int(0.004 * SR)]))) - db(np.max(np.abs(R.pulse_note(dict(E.PSY, cenv=c), 31))))) for c in (0, 1, 2, 3, 4)}
out['psy_fundamental_vs_charge_pct'] = {}
for c in (0.5, 1, 1.5, 2, 3):
    y = R.pulse_note(dict(E.PSY, charge=c, cenv=0), 31, pad_ms=40); X = np.abs(np.fft.rfft(y, 1 << 17)) ** 2; f = np.fft.rfftfreq(1 << 17, 1 / SR)
    out['psy_fundamental_vs_charge_pct'][str(c)] = r1(100 * X[(f > 49 * 0.7) & (f < 49 * 1.4)].sum() / X.sum())
# phase lock off: 16 hits with a free phase against the locked hit
ref = R.pulse_note(E.PSY, 31); d = []; pk = []
for i in range(16):
    y = R.pulse_note(dict(E.PSY, plock=0), 31, phase0=(i + 0.5) / 16); d.append(db(np.sqrt(np.mean((y - ref) ** 2))) - db(np.sqrt(np.mean(ref ** 2))))
    pk.append(db(np.max(np.abs(y[:int(0.01 * SR)]))))
out['phase_lock_off'] = dict(diff_to_locked_db_worst=r1(max(d)), first_10ms_peak_spread_db=r1(max(pk) - min(pk)))

# 3 Fusion: where the sound goes from clean to an octave-down growl to noise (55 Hz, Charge 2)
n = SR * 2; f = np.fft.rfftfreq(n, 1 / SR); rows = []
for fus in np.arange(0, 1.01, 0.1):
    y = steady(R.P_(charge=2, cenv=0, half=0.8, fus=float(fus), e115=0.3), 55.0, 2.5)[SR // 4:SR // 4 + n]
    X = np.abs(np.fft.rfft(y * np.hanning(n))) ** 2; k = f / 55.0; dh = np.abs(k - np.round(k)); d2 = np.abs(2 * k - np.round(2 * k))
    H = X[dh < 0.04].sum(); S = X[(d2 < 0.08) & (dh >= 0.04)].sum(); T = X.sum()
    rows.append(dict(fusion_pct=int(round(fus * 100)), harmonic_pct=r1(100 * H / T), octave_down_pct=r1(100 * S / T), noise_pct=r1(100 * (T - H - S) / T),
                     centroid_hz=int((f * X).sum() / T), rms_db=r1(db(np.sqrt(np.mean(y ** 2))))))
out['fusion'] = rows

# 4 Stability: how many cycles fire; the same Seed repeats, another Seed differs
rows = []
for s in (1, 0.95, 0.9, 0.8, 0.7, 0.5, 0.3, 0.1, 0):
    fl = []; R.reactor(R.P_(stab=s, cenv=0), np.full(SR * 2 * 10, 110.0), np.ones(SR * 2 * 10), 45, flags=fl)
    rows.append(dict(stability_pct=int(s * 100), fired_pct=r1(100 * np.mean(fl)), ticks_per_s_at_110hz=r1(110 * np.mean(fl))))
out['stability'] = rows
a = steady(R.P_(stab=0.4, cenv=0), 110, 0.5); b = steady(R.P_(stab=0.4, cenv=0), 110, 0.5); c = steady(R.P_(stab=0.4, cenv=0, seed=116), 110, 0.5)
out['stability_same_seed_diff'] = float(np.max(np.abs(a - b))); out['stability_other_seed_diff_db'] = r1(db(np.sqrt(np.mean((a - c) ** 2))) - db(np.sqrt(np.mean(a ** 2))))
out['pattern_check'] = [[round(v, 6) for v in R.pattern(115, 36, n_)] for n_ in (0, 1, 2)]      # for the engine's test

# 5 Fission: the strongest harmonic, and the fundamental's level under it
rows = []
for k in range(1, 9):
    for half in (1.0, 0.25):
        y = steady(R.P_(charge=3, cenv=0, half=half, fiss=k, e115=0.3), 98.0, 1.5)[SR // 4:SR // 4 + SR]
        X = np.abs(np.fft.rfft(y * np.hanning(SR))); h = [X[98 * j] for j in range(1, 40)]
        rows.append(dict(fission=k, half_life_pct=int(half * 100), strongest_harmonic=int(np.argmax(h) + 1), fundamental_db=r1(db(h[0]) - db(max(h)))))
out['fission'] = rows

# 6 Element 115: level, brightness and the critical zone (49 Hz, the psy preset held), loud and soft
rows = []
for e in (0, 0.25, 0.5, 0.75, 1.0, 1.25, 1.5):
    for vel in (1.0, 0.4):
        y = steady(dict(E.PSY, e115=e, cenv=0), 49.0, 1.5, vel=vel)[SR // 4:SR // 4 + SR]; X = np.abs(np.fft.rfft(y * np.hanning(SR))) ** 2; f1 = np.fft.rfftfreq(SR, 1 / SR)
        rows.append(dict(e115_pct=int(e * 100), level=vel, rms_db=r1(db(np.sqrt(np.mean(y ** 2)))), centroid_hz=int((f1 * X).sum() / X.sum())))
out['element115'] = rows

# 7 the Hover bass of example 4 alone: weight, movement, DC
b = 60.0 / 174
y = R.hover_line(E.HUM, [(0, 6.0, 41, 1)], 6.2); X = np.abs(np.fft.rfft(y)) ** 2; f2 = np.fft.rfftfreq(len(y), 1 / SR)
fr, tt, S = signal.stft(y, SR, nperseg=4096, noverlap=3072); Pw = np.abs(S) ** 2; cen = (fr[:, None] * Pw).sum(0) / (Pw.sum(0) + 1e-12)
out['hover'] = dict(below_150_pct=r1(100 * X[f2 < 150].sum() / X.sum()), sub_44hz_share_pct=r1(100 * X[(f2 > 38) & (f2 < 50)].sum() / X.sum()),
                    centroid_hz_min=int(cen[3:-3].min()), centroid_hz_max=int(cen[3:-3].max()), dc_db=r1(db(np.mean(y)) - db(np.sqrt(np.mean(y ** 2)))),
                    channels=1)
# 8 DC: before and after the blocker (a held psy note)
x = R.down(R.saturate(R.reactor(dict(E.PSY, cenv=0), np.full(SR * 2, 49.0), np.ones(SR * 2)), 0.6), 2)
out['dc_db'] = dict(before=r1(db(np.mean(x[SR // 4:])) - db(np.sqrt(np.mean(x ** 2)))), after=r1(db(np.mean(R.dc_block(x)[SR // 4:])) - db(np.sqrt(np.mean(x ** 2)))))
# 9 what the examples are made of
out['examples'] = [e[0] for e in E.EX]
json.dump(out, open(os.path.join(HERE, 'run1_numbers.json'), 'w'), indent=1)
for k, v in out.items():
    if k != 'alias_db':
        print(k, json.dumps(v))
