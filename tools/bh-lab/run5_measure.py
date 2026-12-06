# task BH1 run 5: the tuned defaults against the first ones, and every preset rendered and measured.
#   python3 tools/bh-lab/run5_measure.py   -> tools/bh-lab/run5_numbers.json   (about 3 minutes)
import json, os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import sounds as S, bhall as A, measure as M, presets as PR

SR = 44100; R = {}
r2 = lambda v: round(float(v), 2)
SND = dict(pad=(S.pad, 140, 0.0), snare=(S.snare_hall, 140, 0.10), bass=(lambda: S.psy_bass()[0], 140, None), vocal=(S.vocal, 140, None),
           drums=(lambda: S.drum_loop()[0], 120, 0.0), pluck=(S.pluck, 140, None))
src = {k: f() for k, (f, _, _) in SND.items()}
mono = lambda y: np.sqrt(0.5 * (y[0] ** 2 + y[1] ** 2)) * np.sign(y[0] + y[1] + 1e-30)


def track(y):
    a = signal.hilbert(y); f = np.gradient(np.unwrap(np.angle(a))) * SR / (2 * np.pi)
    k = int(0.004 * SR); return np.convolve(f, np.ones(k) / k, 'same'), np.abs(a)


def sink(P):
    """Semitones the pitch has sunk when a 1 kHz burst's tail is 6, 12, 20 and 30 dB down, and when that is (ms)."""
    x = S.sine_burst(1000.0, 2.0); y = A.device(x, P)[0]; f, e = track(y); i0 = int(0.1 * SR); a = i0 + int(0.02 * SR)
    pk = e[i0 + int(0.01 * SR):i0 + int(0.03 * SR)].max(); out = {}
    for d in (6, 12, 20, 30):
        j = a + int(np.argmax(e[a:] < pk * 10 ** (-d / 20)))
        out['%d_db' % d] = dict(ms=r2((j - i0) / SR * 1000), semitones=r2(12 * np.log2(max(f[j], 1) / 1000)))
    return out


def centroid(y, t0, n=2048):
    s = np.abs(np.fft.rfft(y[int(t0 * SR):int(t0 * SR) + n] * np.hanning(n))); f = np.fft.rfftfreq(n, 1 / SR)
    return float(np.sum(f * s) / (np.sum(s) + 1e-12))


# ---- 1. the defaults: first values (Redshift 7, Bend 1.5) against the tuned ones (12, 1.0) ------------------------
OLD = dict(shift=7, bend=1.5)
R['pitch_sink_first_defaults'] = sink(OLD); R['pitch_sink_tuned_defaults'] = sink({})
for k in ('snare', 'pluck', 'vocal', 'drums', 'bass', 'pad'):
    x = src[k]; row = {}
    t_on = 0.10 if k == 'snare' else 0.5 if k == 'drums' else float(np.argmax(np.abs(x) > 0.05 * np.max(np.abs(x)))) / SR
    for name, P in (('first', OLD), ('tuned', {})):
        y = A.device(x, {**P, 'turb': 0})
        ym = 0.5 * (y[0] + y[1])
        row[name] = dict(tail_s=r2(M.tail_len(ym, t_on, t_on + 2.0)), attack_db=r2(M.attack_db(ym, x, t_on)),
                         rms_db=r2(M.db(np.sqrt(np.mean(ym ** 2)))), centroid_60ms_hz=round(centroid(ym, t_on + 0.06)),
                         flat_kept_db=r2(M.flatness_db(ym, t_on, t_on + 0.08)))
    row['source'] = dict(tail_s=r2(M.tail_len(x, t_on, t_on + 2.0)), rms_db=r2(M.db(np.sqrt(np.mean(x ** 2)))),
                         centroid_60ms_hz=round(centroid(x, t_on + 0.06)), flat_kept_db=r2(M.flatness_db(x, t_on, t_on + 0.08)))
    R['defaults_' + k] = row; print(k, row, flush=True)

# ---- 2. every preset on its sound, at Morph 0 and (where State B is set) at Morph 100 ---------------------------
for pr in PR.PRESETS:
    P = PR.full(pr); x = src[pr['on']]; bpm = SND[pr['on']][1]
    key = np.arange(0, 5.0, 60.0 / bpm) if P['trig'] == 'Sidechain' else None
    row = {}
    for m in ([0, 100] if P['b'] else [0]):
        y = A.device(x, {**P, 'morph': m}, bpm=bpm, key_times=key)
        ym = 0.5 * (y[0] + y[1]); e = M.rms_env(ym, 50.0)
        row['morph_%d' % m] = dict(ok=bool(np.all(np.isfinite(y))), peak_db=r2(M.db(np.max(np.abs(y)))), rms_db=r2(M.db(np.sqrt(np.mean(y ** 2)))),
                                  source_rms_db=r2(M.db(np.sqrt(np.mean(x ** 2)))),
                                  quiet_part=r2(np.mean(e < 0.1 * e.max())),      # share of the time more than 20 dB under the loudest 50 ms
                                  side_db=r2(M.db(np.sqrt(np.mean((y[0] - y[1]) ** 2)) / (np.sqrt(np.mean((y[0] + y[1]) ** 2)) + 1e-12))),
                                  end_db=r2(M.db(np.sqrt(np.mean(y[:, -int(0.3 * SR):] ** 2)))))
    R['preset_' + pr['name']] = row; print(pr['name'], row, flush=True)

json.dump(R, open(os.path.join(HERE, 'run5_numbers.json'), 'w'), indent=1)
