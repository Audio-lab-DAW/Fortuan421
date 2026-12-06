# task AS1 run 4: the numbers behind docs/alpha-centauri-dsp.md section 4 (final tuning, cheap forms, proposals) and the
# reference numbers for the engine.   python3 tools/as-lab/run4_measure.py -> run4_numbers.json, reference.json
import json, os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import reactor as R, amps as A, talk as T, space as S, preset as PR, make_presets as MP
SR = R.SR; out = {}
db = lambda v: float(20 * np.log10(max(abs(v), 1e-12))); r1 = lambda v: round(float(v), 1); r2 = lambda v: round(float(v), 2)
err = lambda y, ref: r1(10 * np.log10(((y - ref) ** 2).sum() / (ref ** 2).sum() + 1e-30))
BY = {p['name']: p for p in MP.PRESETS}
SPEAK = A.P_(iso='Core', ipos=0.45, charge=1.0, cenv=0.0, half=1.0, e115=0.45, drift=0.0, glide=25)

# 1. the Field's level: wet against dry for a steady band of noise sent in full, old law (0.5 x Space) and the tuned one
rng = np.random.default_rng(1); x = signal.sosfilt(signal.butter(2, [300, 6000], 'band', fs=SR, output='sos'), rng.standard_normal(2 * SR)) * 0.1; rows = {}
for sp in (0.1, 0.25, 0.5, 0.75, 1.0):
    l, r = S.field(x, x, sp); new = 10 * np.log10(np.mean(l[SR:2 * SR] ** 2 + r[SR:2 * SR] ** 2) / np.mean(2 * x[SR:] ** 2))
    rows['space %d' % (sp * 100)] = dict(wet_against_dry_db=r1(new), before_run4_db=r1(new - db(S.FIELD_GAIN * 8 ** (-0.5 * sp)) + db(0.5)), t60_s=r2(0.3 * 8 ** sp))
out['field_wet_level'] = rows
# 2. consonants against the vowel that follows, after the tuning (the same test as run 3)
for name, syl in (('s', ('s', 'a', '')), ('t', ('t', 'a', '')), ('k', ('k', 'a', '')), ('p', ('p', 'a', '')), ('z', ('z', 'a', '')), ('sh', ('S', 'a', ''))):
    for lang in (0.0, 1.0):
        fs = SR * 2; N = int(0.3 * fs); tk = T.curves([syl], [0.0], [0.3], N, fs, lang=lang); tk['amt'] = 1.0
        y = A.render(dict(SPEAK, _talk=tk), np.full(N, 110.0), np.ones(N), np.arange(N) / fs, 45, 110.0)[0]
        c = y[:int(0.0375 * SR)]; vv = y[int(0.15 * SR):int(0.25 * SR)]
        out['consonant_%s_lang%d' % (name, int(lang))] = dict(peak_against_vowel_db=r1(db(np.abs(c).max()) - db(np.abs(vv).max())), rms_against_vowel_db=r1(db(np.sqrt(np.mean(c ** 2))) - db(np.sqrt(np.mean(vv ** 2)))))
# 3. the cheap forms for the engine against the exact ones
v = np.linspace(-6, 6, 24001); out['tanh_cheap_worst_error'] = float(np.abs(R.tanh_cheap(v) - np.tanh(v)).max())
rows = {}
for nm in ('Tight Orbit', 'Critical Line', 'Vowel Zap', 'Hangar Hum'):
    ref = MP.test_render(BY[nm])[0]; R.CHEAP_TANH = True; y = MP.test_render(BY[nm])[0]; R.CHEAP_TANH = False; rows[nm] = dict(error_db=err(y, ref), level_change_db=r2(db(np.abs(y).max()) - db(np.abs(ref).max())))
out['tanh_cheap'] = rows
rows = {}
for nm in ('Tight Orbit', 'Ghost Octave', 'Rubber Hull'):
    d = PR.full(BY[nm]); ref = PR.note(d, 31)[0][0]; rows[nm] = {}
    for step in (16, 32, 64):          # in output samples
        lab0 = PR.lab; PR.lab = lambda dd, st=step: dict(lab0(dd), _cstep=st * R.OS); y = PR.note(d, 31)[0][0]; PR.lab = lab0; rows[nm]['every %d samples' % step] = err(y, ref)
out['charge_worked_out_every_n_samples_error_db'] = rows
rows = {}
for nm in ('Rubber Hull', 'Vowel Zap', 'Deep Current'):
    ref = MP.test_render(BY[nm])[0]; rows[nm] = {}
    for n in (64, 256, 1024):
        R.WARP_TABLE = n; rows[nm]['%d points' % n] = err(MP.test_render(BY[nm])[0], ref)
    R.WARP_TABLE = 0
out['bend_pull_from_a_table_error_db'] = rows
# 4. Element 115 and level (why the engine does not compensate and the presets trim Level)
d = PR.full(BY['Tight Orbit']); rows = {}
for e in (0, 25, 50, 75, 100, 125, 150):
    y = PR.note(dict(d, e115=e, level=-6), 31)[0][0]; rows[str(e)] = dict(peak_db=r1(db(np.abs(y).max())), rms_db=r1(db(np.sqrt(np.mean(y ** 2)))))
out['element_115_level'] = rows
# 5. the proposals
d = PR.full(BY['Tight Orbit']); rows = {}
for pe, pt in ((0, 30), (0.5, 14), (1, 14), (2, 14), (1, 30)):
    q = dict(d, penv=pe, ptime=pt); a = PR.note(q, 31)[0][0]; b = PR.note(q, 31)[0][0]; n = MP.numbers(a, a, R.key_hz(31))
    X = np.abs(np.fft.rfft(a[:int(0.02 * SR)] * np.hanning(int(0.02 * SR)), 8192)) ** 2; f = np.fft.rfftfreq(8192, 1 / SR)
    rows['snap %s oct in %d ms' % (pe, pt)] = dict(click_db=MP.click_db(a), first_20_ms_share_150_to_500_hz=r2(X[(f > 150) & (f < 500)].sum() / X.sum()), on_the_note=n['on_the_note'], below_150_hz=n['below_150_hz'], length_ms=n['length_ms'], two_hits_differ=float(np.abs(a - b).max()))
out['pitch_snap_on_tight_orbit'] = rows
d = PR.full(BY['Critical Line']); rows = {}
for vel in (0.25, 0.5, 0.75, 1.0):
    for acc in (0, 40, 100):
        y = PR.note(dict(d, accent=acc), 31, vel)[0][0]; n = MP.numbers(y, y, R.key_hz(31)); rows['velocity %d accent %d' % (round(vel * 127), acc)] = dict(peak_db=n['peak_db'], centroid_hz=n['centroid_hz'], below_150_hz=n['below_150_hz'])
out['accent_on_critical_line'] = rows
d = dict(PR.full(BY['Tight Orbit']), w1shape='Saw', w1sync='Note', w1note='1/8', w1to='half', w1amt=60)
rows = {}
for rt in (0, 1):
    q = dict(d, w1retrig=rt); a = PR.note(q, 31, t_song=0.0)[0][0]; b = PR.note(q, 31, t_song=3 * 60.0 / 145 / 4)[0][0]; rows['restart %d' % rt] = dict(two_hits_differ_db=r1(db(np.abs(a - b).max()) - db(np.abs(a).max())) if np.abs(a - b).max() > 0 else 'exactly 0')
out['wave_restart_two_hits_at_different_song_places'] = rows
out['syllable_loop_seed_51'] = {str(n): ' '.join(T.spell(PR.syllable(dict(PR.DEF, tloop=n), i)) for i in range(10)) for n in (1, 3, 6, 8)}
out['beam_decay_rule'] = {('decay %.2f s' % ad): r2(float(np.clip(PR.BEAM_DECAY_REF / ad, 0.05, 4.0))) for ad in (0.1, 0.4, 1.0, 2.0, 8.0)}
# 6. the genre needs, on the presets as they are
ref = json.load(open(os.path.join(HERE, 'presets_numbers.json')))
psy = {k: v['numbers'] for k, v in ref.items() if 'two_hits_differ' in v['numbers']}
out['psy_basses'] = {k: dict(length_ms=v['length_ms'], below_150_hz=v['below_150_hz'], on_the_note=v['on_the_note'], click_db=v['click_db'], two_hits_differ=v['two_hits_differ']) for k, v in psy.items()}
out['deep_basses'] = {k: {q: ref[k]['numbers'].get(q) for q in ('below_150_hz', 'on_the_note', 'left_right_match', 'mono_loss_below_150_hz_db')} for k in ('Hangar Hum', 'Twin Engines', 'Deep Current')}
# the same psy bass on every key of its range
d = PR.full(BY['Tight Orbit']); out['tight_orbit_by_key'] = {}
for key in (28, 29, 31, 33):
    y = PR.note(d, key)[0][0]; n = MP.numbers(y, y, R.key_hz(key)); out['tight_orbit_by_key'][str(key)] = dict(hz=r1(R.key_hz(key)), on_the_note=n['on_the_note'], below_150_hz=n['below_150_hz'], peak_db=n['peak_db'])
json.dump(out, open(os.path.join(HERE, 'run4_numbers.json'), 'w'), indent=1); print(json.dumps(out, indent=1))

# ---------- reference.json: what the engine's checks can compare against ----------
n1, n2, n3 = (json.load(open(os.path.join(HERE, 'run%d_numbers.json' % i))) for i in (1, 2, 3))
reference = dict(
    about='Proxima Centauri (acen): reference numbers from the Python lab, task AS1 run 4. Lab renders: 44.1 kHz, reactor at 2 x, isotopes of dsp doc 4.4, velocity 127, the preset as in docs/alpha-centauri-presets.json.',
    how_to_compare=dict(peak_db='within 1.5 dB', rms_db='within 2 dB', length_ms='Pulse, Tick without a crystal, Beam and one-shot Warp before the Field: within 0.5 ms; with a ring or the Field: within 15 %', centroid_hz='within 20 % (35 % for Stability under 100 or Fusion over 50)',
                        below_150_hz='within 0.08', on_the_note='within 0.10 (the share of the energy between 0.8 and 1.25 x the note; Hover basses: x the Sub\'s pitch)', left_right_match='within 0.1; exactly 1 where it says 1.0',
                        two_hits_differ='exactly 0', click_db='within 4 dB (above 3 kHz in the first 4 ms against the peak)', mono_loss_below_150_hz_db='not under -0.5 dB'),
    exact=dict(pattern_seed115_key36_n0=R.pattern(115, 36, 0), pattern_seed115_key36_n1=R.pattern(115, 36, 1), random_syllables_seed51=out['syllable_loop_seed_51']['8'],
               text_proxima_centauri_calling=' '.join(T.spell(s) for s in T.syllables('proxima centauri calling')), field_line_lengths_44100=S.field_lengths(),
               lattice_ratios={nm: [round(float(v), 4) for v in A.lattice_ratios(sh)] for nm, sh in (('cubic', 0.0), ('hex', 1 / 3), ('quasi', 2 / 3), ('harmonic', 1.0))}),
    tuned_in_run_4=dict(field_wet_against_dry_db={k: v['wet_against_dry_db'] for k, v in out['field_wet_level'].items()}, consonants={k: v for k, v in out.items() if k.startswith('consonant_')},
                        beam_decay_rule=out['beam_decay_rule']),
    proposals=dict(pitch_snap=out['pitch_snap_on_tight_orbit'], accent=out['accent_on_critical_line'], wave_restart=out['wave_restart_two_hits_at_different_song_places'], syllable_loop=out['syllable_loop_seed_51']),
    cheap_forms=dict(tanh=out['tanh_cheap'], charge_step=out['charge_worked_out_every_n_samples_error_db'], bend_table=out['bend_pull_from_a_table_error_db']),
    presets=ref, earlier_runs='run1_numbers.json, run2_numbers.json, run3_numbers.json hold the checks of dsp doc 1.11, 2.11 and 3.10')
json.dump(reference, open(os.path.join(HERE, 'reference.json'), 'w'), indent=1)
