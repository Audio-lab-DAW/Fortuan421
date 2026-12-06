# task AS1 run 3: the numbers behind docs/alpha-centauri-dsp.md section 3.   python3 tools/as-lab/run3_measure.py -> run3_numbers.json
import json, os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import reactor as R, amps as A, talk as T, space as S, examples_run3 as M
SR = R.SR; out = {}
db = lambda v: float(20 * np.log10(max(abs(v), 1e-12))); r1 = lambda v: round(float(v), 1); r2 = lambda v: round(float(v), 2)


def spec(y, n=1 << 16):
    y = y[:n]; return np.abs(np.fft.rfft(y * np.hanning(len(y)), n)) ** 2, np.fft.rfftfreq(n, 1 / SR)


def vowel(v, f0, lang, os_=R.OS, sec=0.5):
    fs = SR * os_; N = int(sec * fs); tk = T.curves([('', v, '')], [0.0], [sec], N, fs, lang=lang); tk['amt'] = 1.0
    P = A.P_(iso='Core', ipos=0.0, cenv=0.0, e115=0.0); P['_talk'] = tk
    return A.render(P, np.full(N, f0), np.ones(N), np.arange(N) / fs, 36, f0, SR, os_)[0]


# 1. the spoken vowels: where the three peaks of the spectrum's envelope sit against the targets
errs = []
for f0 in (55.0, 82.4, 110.0):
    for lang in (0.0, 1.0):
        for v in 'aeiou':
            X, f = spec(vowel(v, f0, lang)[4000:], 16384); w = max(3, int(1.5 * f0 / (SR / 16384))); E = np.convolve(X, np.hanning(w), mode='same')
            for k, tg in enumerate(T.formants(T.VOW[v], lang, 0)):
                m = (f > tg * 0.8) & (f < tg * 1.25); errs.append(abs(1200 * np.log2(f[m][np.argmax(E[m])] / tg)))
out['vowel_peak_error_cents'] = dict(median=r1(np.median(errs)), worst=r1(np.max(errs)), note='the peaks can only sit on harmonics of the note')
out['vowel_targets_hz'] = {v: dict(human=[round(x) for x in T.formants(T.VOW[v], 0, 0)], alien=[round(x) for x in T.formants(T.VOW[v], 1, 0)]) for v in 'aeiou'}
# 2. aliasing of the speaking reactor: 2 x against 16 x
al = []
for v, f0 in (('i', 55.0), ('a', 110.0), ('e', 220.0)):
    y, ref = vowel(v, f0, 0.0), vowel(v, f0, 0.0, 16); n = min(len(y), len(ref)) - 2000; e = y[1000:n] - ref[1000:n]
    al.append(r1(10 * np.log10((e ** 2).sum() / (ref[1000:n] ** 2).sum())))
out['speaking_reactor_error_2x_vs_16x_db'] = al
# 3. the talking psy bass: fundamental, length, repeatability
P = dict(M.PSY, sub=-8.0, suboct=0); f0 = R.key_hz(31); syl = ('z', 'u', ''); rows = {}
for amt in (0.0, 0.35, 0.6, 1.0):
    y = M.talk_pulse(P, 31, syl, amt)[0]; X, f = spec(np.concatenate([y, np.zeros(SR)]), 1 << 16)
    rows[str(amt)] = dict(fundamental_share=r2(X[(f > f0 * 0.7) & (f < f0 * 1.4)].sum() / X.sum()), length_ms=r1(1000 * (np.nonzero(np.abs(y) > 1e-4 * np.abs(y).max())[0][-1] + 1) / SR), peak_db=r1(db(np.abs(y).max())))
y2 = M.talk_pulse(P, 31, syl, 0.6)[0]; y3 = M.talk_pulse(P, 31, syl, 0.6)[0]
rows['two_hits_differ_by'] = float(np.abs(y2 - y3).max()); out['talking_psy_bass'] = rows
ns = dict(M.PSY); rows2 = {}
for amt in (0.6, 1.0):
    y = M.talk_pulse(ns, 31, syl, amt)[0]; X, f = spec(np.concatenate([y, np.zeros(SR)]), 1 << 16); rows2[str(amt)] = r2(X[(f > f0 * 0.7) & (f < f0 * 1.4)].sum() / X.sum())
out['talking_psy_bass_without_sub_fundamental_share'] = rows2
# 4. consonant against vowel (level of the s in 'sa', of the burst in 'ta'), human and alien
for name, syl in (('s', ('s', 'a', '')), ('t', ('t', 'a', ''))):
    for lang in (0.0, 1.0):
        fs = SR * 2; N = int(0.3 * fs); tk = T.curves([syl], [0.0], [0.3], N, fs, lang=lang); tk['amt'] = 1.0
        y = A.render(dict(M.SPEAK, _talk=tk), np.full(N, 110.0), np.ones(N), np.arange(N) / fs, 45, 110.0)[0]
        c = y[:int(0.04 * SR)]; vv = y[int(0.15 * SR):int(0.25 * SR)]
        out['consonant_%s_lang%d' % (name, int(lang))] = dict(consonant_peak_db=r1(db(np.abs(c).max())), vowel_peak_db=r1(db(np.abs(vv).max())), consonant_rms_db=r1(db(np.sqrt(np.mean(c ** 2)))), vowel_rms_db=r1(db(np.sqrt(np.mean(vv ** 2)))))
out['text_examples'] = {s: ' '.join(T.spell(x) for x in T.syllables(s)) for s in ('proxima centauri calling', 'we are not alone', 'ka zu mi no ra', 'shut it down. now')}
out['random_seed_51'] = ' '.join(T.spell(T.random_syllable(51, n)) for n in range(12)); out['random_seed_115'] = ' '.join(T.spell(T.random_syllable(115, n)) for n in range(12))
# 5. Abduction and Warp
fs = SR * 2; ab = S.abduct(int(3 * fs), fs, 0.5, 2.0, 'Up', 2.0, 1000.0, 0.4, 8.0, 30.0)
out['abduction'] = dict(pull_at_quarter_half_three_quarters=[r2(ab['c'][int((0.5 + q) * fs)]) for q in (0.25, 0.5, 0.75)], pitch_octaves_at_time_no_wobble=r2(S.abduct(int(3 * fs), fs, 0.5, None, 'Up', 2.0, 1000.0, 0.0)['pitch'][int(1.5 * fs)]),
                        wobble_swing_octaves_at_arrival=r2(np.ptp(ab['pitch'][int(1.5 * fs):int(1.9 * fs)]) / 2), back_at_zero_after_ms=r1(1000 * (np.nonzero(np.abs(ab['pitch']) > 1e-6)[0][-1] / fs - 2.0)))
L = 0.6; pull = S.abduct(int(L * fs), fs, 0.0, None, 'Up', 2.0, L * 1000.0, 0.4, 8.0)
PA = A.P_(iso='Core', ipos=0.5, charge=2.0, cenv=0.0, a2=-6.0, lring=2000.0, a3=-6.0, a3amt=0.9); y = A.warp_note(PA, dict(fus=0.5, a1amt=0.6), 43, L, pull, tail_s=0.3)[0]
out['warp_one_shot'] = dict(length_asked_ms=600, silent_from_ms=r1(1000 * (np.nonzero(np.abs(y) > 1e-5 * np.abs(y).max())[0][-1] + 1) / SR))
# 6. the Field and the Echo
x = np.zeros(SR // 10); x[0] = 1; rows = {}
for sp, sh in ((0.1, 0), (0.5, 0), (1.0, 0), (0.5, 1.0), (1.0, 1.0)):
    l, r = S.field(x, x, sp, sh, tail_s=8.0); e = l * l + r * r; edc = np.cumsum(e[::-1])[::-1]; edc = 10 * np.log10(edc / edc[0] + 1e-30)
    X, f = spec(l[2000:]); rows['space %d shimmer %d' % (sp * 100, sh * 100)] = dict(t60_s=r2(2 * (np.argmax(edc < -35) - np.argmax(edc < -5)) / SR), centroid_hz=round((X * f).sum() / X.sum()), wet_energy_db=r1(10 * np.log10(e.sum() / 2)), left_right_correlation=r2(np.corrcoef(l[2000:60000], r[2000:60000])[0, 1]), below_150_hz_share=r2(X[f < 150].sum() / X.sum()))
out['field_impulse'] = rows; out['field_line_lengths_samples_44100'] = S.field_lengths()
el, er = S.echo(x, x, 1.0, 0.25, 0.5); pk = lambda v: [r1(1000 * i / SR) for i in signal.find_peaks(np.abs(v), height=0.01, distance=2000)[0][:3]]
out['echo_250ms_fb50'] = dict(left_ms=pk(el), right_ms=pk(er), second_repeat_db=r1(db(np.abs(er).max()) - db(np.abs(el).max())))
# the default psy bass with Space 10 % (the old default) against Space 0: what is left after the note
s = []; d = A.pulse_note(M.PSY, 31, sends=s); n85 = int(0.086 * SR)
for sp in (0.0, 0.1):
    yl, yr = S.space_out(d, s[0], dict(space=sp), 145); t = np.concatenate([yl, np.zeros(SR)])[n85:n85 + int(0.2 * SR)]
    out['psy_bass_tail_after_length_space_%d_db' % (sp * 100)] = r1(db(np.abs(t).max()) - db(np.abs(yl).max()))
# 7. the moving bass of example 7: mono safety
L_, R_ = M.ex7(); sos = signal.butter(4, 150, 'low', fs=SR, output='sos'); lo = lambda v: signal.sosfilt(sos, v)
out['moving_bass_under_150hz'] = dict(mono_sum_change_db=r2(db(np.sqrt(np.mean(lo(0.5 * (L_ + R_)) ** 2))) - db(np.sqrt(np.mean(0.5 * (lo(L_) ** 2 + lo(R_) ** 2))))), left_right_correlation=r2(np.corrcoef(lo(L_), lo(R_))[0, 1]))
# 8. the Waves
w = S.wave(SR * 4, SR, 1.0, 'Flight', 115, 1); out['flight_1hz'] = dict(min=r2(w.min()), max=r2(w.max()), first_points=[r2(v) for v in w[::SR][:4]], repeats=bool(np.all(w == S.wave(SR * 4, SR, 1.0, 'Flight', 115, 1))))
json.dump(out, open(os.path.join(HERE, 'run3_numbers.json'), 'w'), indent=1); print(json.dumps(out, indent=1))
