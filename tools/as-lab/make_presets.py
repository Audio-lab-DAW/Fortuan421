# task AS1 run 4: the 20 presets of Proxima Centauri and the reference numbers for the engine's checks.
#   python3 tools/as-lab/make_presets.py   -> docs/alpha-centauri-presets.json, tools/as-lab/reference.json
# Each preset is given in the contract's ids and units (only what differs from the defaults). Its Level is set here so the
# test note peaks at -6 dB; the test note and what was measured on it go to reference.json.
import json, os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import reactor as R, preset as PR

SR = R.SR
HELD = {'aa': 0.004, 'as': 100, 'ar': 0.06}          # a held sound: the amp envelope stays open while the key is down
PRESETS = [
 # ---- 4 psy basses (mode Pulse; play 1/16 notes between the kicks, E1 to A1) ----
 dict(name='Tight Orbit', group='Psy bass', about='The plain, tight psy bass: the same on every hit. More Charge sweep = more click.', test=dict(key=31, bpm=145),
      set=dict(mode='Pulse', len=85, ipos=35, e115=60)),
 dict(name='Rubber Hull', group='Psy bass', about='Rounder and longer, with a Pitch snap for punch and a little Bend.', test=dict(key=30, bpm=145),
      set=dict(mode='Pulse', len=110, ipos=15, cenv=2, ctime=70, a1amt=25, lens=20, sub=-10, suboct=0, penv=1, ptime=14)),
 dict(name='Ghost Octave', group='Psy bass', about='Fission 2 puts a ghost one octave up; the Sub on the note carries the weight.', test=dict(key=31, bpm=145),
      set=dict(mode='Pulse', len=75, ipos=30, fiss=2, cenv=3.5, ctime=40, e115=70, sub=-4, suboct=0)),
 dict(name='Critical Line', group='Psy bass', about='Element 115 just past 100 % with Accent 40 %: soft hits are a clean bass, hard hits open up and growl. Play accents.', test=dict(key=31, bpm=145),
      set=dict(mode='Pulse', len=95, ipos=50, cenv=2.5, e115=105, sub=-5, suboct=0, accent=40)),
 # ---- 3 deep basses (mode Hover; drum and bass, F1 to C2 with the Sub one octave down or F2 with it at 44 Hz) ----
 dict(name='Hangar Hum', group='Deep bass', about='The humming bass: Fusion gives a locked octave-down growl, Drift keeps it moving.', test=dict(key=41, bpm=174, hold=1.2),
      set=dict(mode='Hover', ipos=20, charge=3, cenv=0, half=90, fus=42, e115=45, drift=80, glide=70, sub=-3, suboct=-1, **HELD)),
 dict(name='Twin Engines', group='Deep bass', about='Reese-like: Bend and Beam as two detuned voices (Focus 40 %), mono under 150 Hz.', test=dict(key=41, bpm=174, hold=1.2),
      set=dict(mode='Hover', ipos=55, charge=2, cenv=0, e115=45, drift=30, glide=60, a1=-3, a3=-6, a3amt=0, bsweep=0, focus=40, fshape='Detune',
               belly=0, e1x=-35, sub=-4, suboct=-1, **HELD)),
 dict(name='Deep Current', group='Deep bass', about='Wave 1 (Flight) walks the Charge, Wave 2 pumps the Mass once a beat.', test=dict(key=41, bpm=174, hold=1.38),
      set=dict(mode='Hover', ipos=50, charge=2, cenv=0, e115=50, drift=0, glide=50, a1=-2, a1amt=35, lens=35, a3=-7, a3amt=0, bsweep=0, focus=50,
               belly=0, e1x=-25, e3x=10, sub=-3, suboct=-1, w1shape='Flight', w1rate=1.1, w1to='charge', w1amt=40,
               w2shape='Triangle', w2sync='Note', w2note='1/4', w2to='a1amt', w2amt=70, **HELD)),
 # ---- 4 ticks and metal (mode Tick; play C5 to C7) ----
 dict(name='Needle', group='Ticks and metal', about='One emission: a tick of half a millisecond. The key sets its length.', test=dict(key=96, bpm=145),
      set=dict(mode='Tick', voices=8, mono=0, ipos=60, charge=4, cenv=0, half=50, e115=40, ticks=1)),
 dict(name='Hex Hat', group='Ticks and metal', about='Two emissions and a tiny hexagonal crystal fixed at 5 kHz: a closed hat.', test=dict(key=96, bpm=145),
      set=dict(mode='Tick', voices=8, mono=0, ipos=60, charge=4, cenv=0, half=50, e115=40, ticks=2, a2=-4, a2amt=0, lfix=1, lsize=20, lshape=33.3, lring=22)),
 dict(name='Cubic Strike', group='Ticks and metal', about='A struck cubic crystal: dry metal. Play around D6; Ring makes it longer.', test=dict(key=86, bpm=145),
      set=dict(mode='Tick', voices=8, mono=0, ipos=60, charge=4, cenv=0, half=50, e115=40, a1=-90, a2=0, a2amt=0, lshape=0, lring=70)),
 dict(name='Quasi Glass', group='Ticks and metal', about='A quasicrystal that rings like glass, out in the Field. Play melodies, C5 to G6.', test=dict(key=79, bpm=145),
      set=dict(mode='Tick', voices=8, mono=0, iso='Prime', ipos=40, charge=3, cenv=0, half=50, e115=40, a1=-14, a2=0, a2amt=0, lshape=66.7, lring=900,
               belly=0, e2x=30, e2y=60, space=35, shim=30)),
 # ---- 3 zaps and lasers (mode Beam, one-shot) ----
 dict(name='Clean Zap', group='Zaps and lasers', about='Four octaves down in 150 ms, clean. Play C3; higher keys = shorter looking zaps.', test=dict(key=48, bpm=145),
      set=dict(mode='Beam', shot=1, ipos=40, cenv=0, bsweep=4, btime=150)),
 dict(name='Hollow Laser', group='Zaps and lasers', about='Odd harmonics into an odd comb at 90 %: a hollow, hard laser. Play C4.', test=dict(key=60, bpm=145),
      set=dict(mode='Beam', shot=1, iso='Hollow', ipos=100, cenv=0, bsweep=3, btime=80, a3=-6, a3amt=90, bpol='Odd')),
 dict(name='Vowel Zap', group='Zaps and lasers', about='Bend at Mass 75 % makes the zap speak a vowel on the way down. Play G2.', test=dict(key=43, bpm=145),
      set=dict(mode='Beam', shot=1, ipos=40, cenv=0, a1amt=75, lens=20, bsweep=3, btime=220)),
 # ---- 2 risers and drops (mode Warp, one-shot) ----
 dict(name='Lift Off', group='Risers and drops', about='Two bars up 2.5 octaves, from a clean tone into crackle and folds; cut on the bar.', test=dict(key=43, bpm=145),
      set=dict(mode='Warp', shot=1, lsync='Note', lnote='2/1', len=3310, ipos=50, charge=2, cenv=0, lens=30, a3=-8, a3amt=80, bsweep=0, belly=0, e1x=-20, e3x=40,
               abdir='Up', abdep=2.5, abwob=50, abrate=6, space=40, shim=50, aa=10, b=dict(stab=82, fus=50, a1amt=70, folds=2.5, charge=6))),
 dict(name='Gravity Well', group='Risers and drops', about='One bar down three octaves with a growing wobble and an echo. Play F4 on the drop.', test=dict(key=65, bpm=145),
      set=dict(mode='Warp', shot=1, lsync='Note', lnote='1/1', len=1655, ipos=50, charge=4, cenv=0, lens=30, a3=-8, a3amt=80, bsweep=0, belly=0, e1x=-20, e3x=40,
               abdir='Down', abdep=3, abwob=70, abrate=5, space=50, echo=30, efb=40, aa=0.005, b=dict(fus=60, a1amt=50, charge=1))),
 # ---- 2 talking ----
 dict(name='Pulse Talker', group='Talking', about='The psy bass says one invented syllable per note (a loop of six). Still 85 ms, still identical.', test=dict(key=31, bpm=145),
      set=dict(mode='Pulse', len=85, ipos=35, e115=60, sub=-8, suboct=0, talk=55, rand=1, tseed=51, tloop=6, lang=70, tongue=40)),
 dict(name='First Contact', group='Talking', about='Mode Talk: type words, one syllable per note. Language 35 %: still readable, not human.', test=dict(key=43, bpm=174, hold=0.6),
      set=dict(mode='Talk', ipos=45, cenv=0, e115=45, drift=0, glide=25, text='proxima centauri calling', rand=0, lang=35, tongue=50, space=20,
               aa=0.003, ar=0.02, **{'as': 100})),
 # ---- 2 strange textures (mode Hover; hold a key) ----
 dict(name='Geiger Field', group='Textures', about='Stability 30 %: single seeded ticks fall on a long quasicrystal in a big Field. The same pattern on every key press.', test=dict(key=48, bpm=145, hold=2.5),
      set=dict(mode='Hover', iso='Shard', ipos=50, charge=6, cenv=0, half=40, stab=30, e115=50, drift=40, a1=-6, a2=0, a2amt=98, lshape=66.7, lsize=2, lring=1500,
               belly=0, e1x=30, e2x=-40, e2y=50, space=60, shim=40, aa=0.3, ar=1.5, **{'as': 100})),
 dict(name='Fusion Storm', group='Textures', about='Fusion 72 %: never settled. A hollow comb a fifth up, the crystal an octave up, two slow Waves.', test=dict(key=36, bpm=145, hold=2.5),
      set=dict(mode='Hover', iso='Hollow', ipos=60, charge=4, cenv=0, half=60, fus=72, e115=70, drift=30, a1amt=40, lens=30, a2=-12, a2amt=98, lshape=33.3, lring=600,
               a3=-10, a3amt=80, bpol='Odd', bsweep=0, focus=55, fshape='Interval', belly=0, e1x=-30, e3x=50, e2y=40,
               w1shape='Flight', w1rate=0.3, w1to='charge', w1amt=50, w2shape='Sine', w2rate=0.13, w2to='half', w2amt=40, space=50, echo=20,
               aa=0.5, ar=1.0, **{'as': 100})),
]


def test_render(p, vel=1.0):
    """The preset's test note through everything, with the Field: what the engine's check plays."""
    d = PR.full(p); t = p['test']; bpm = t['bpm']
    if d['mode'] in ('Hover', 'Talk'):
        h = t['hold']; y, s = PR.line(d, [(0.0, h, t['key'], vel)], h + min(4.0 * d['ar'], 2.0) + 0.05, bpm)
    else:
        y, s = PR.note(d, t['key'], vel, bpm)
    return PR.wet(d, y, s, bpm)


def numbers(L, Rr, f0):
    y = 0.5 * (L + Rr); pk = max(np.abs(L).max(), np.abs(Rr).max()); e = np.maximum(np.abs(L), np.abs(Rr))
    last = np.nonzero(e > pk * 1e-3)[0][-1]; n = 1 << int(np.ceil(np.log2(len(y)))); X = np.abs(np.fft.rfft(y, n)) ** 2; f = np.fft.rfftfreq(n, 1 / SR)
    lo = np.abs(np.fft.rfft(L, n)); ro = np.abs(np.fft.rfft(Rr, n)); m = f < 150
    out = dict(peak_db=round(float(20 * np.log10(pk)), 1), rms_db=round(float(10 * np.log10(np.mean(y[:last + 1] ** 2))), 1),
               length_ms=round(float((last + 1) / SR * 1000), 1), centroid_hz=round(float((f * X).sum() / X.sum())),
               below_150_hz=round(float(X[m].sum() / X.sum()), 3), on_the_note=round(float(X[(f > f0 * 0.8) & (f < f0 * 1.25)].sum() / X.sum()), 3),
               left_right_match=round(float(np.corrcoef(L, Rr)[0, 1]), 3) if np.abs(L - Rr).max() > 1e-9 else 1.0)
    if out['left_right_match'] < 1.0:                              # mono safety: what the low band loses when left and right are added
        from scipy import signal
        sos = signal.butter(4, 150, 'low', fs=SR, output='sos'); a, b, c = (signal.sosfilt(sos, v) for v in (y, L, Rr))
        out['mono_loss_below_150_hz_db'] = round(float(10 * np.log10(np.mean(a ** 2) / (0.5 * (np.mean(b ** 2) + np.mean(c ** 2)) + 1e-30))), 2)
    return out


def click_db(L):
    """The click of a bass hit: the level above 3 kHz in the first 4 ms against the hit's peak."""
    from scipy import signal
    h = signal.sosfilt(signal.butter(4, 3000, 'high', fs=SR, output='sos'), L)[:int(0.004 * SR)]
    return round(float(20 * np.log10(np.abs(h).max() / np.abs(L).max() + 1e-12)), 1)


def main():
    ref = {}; outp = []
    for p in PRESETS:
        L, Rr = test_render(p); pk = max(np.abs(L).max(), np.abs(Rr).max())
        lev = float(np.clip(round((-6.0 + (-6.0 - 20 * np.log10(pk))) * 2) / 2, -24, 12)); p['set']['level'] = lev   # Level so the test note peaks at -6 dB
        g = 10 ** ((lev + 6.0) / 20.0); t = p['test']; d = PR.full(p)
        num = numbers(L * g, Rr * g, R.key_hz(t['key']) * (2.0 ** d['suboct'] if d['sub'] > -20 and d['mode'] == 'Hover' else 1.0))
        if d['mode'] == 'Pulse':                                   # the two things a psy bass must do
            a, b = test_render(p)[0], test_render(p)[0]; num['two_hits_differ'] = float(np.abs(a - b).max()); num['click_db'] = click_db(a)
            if PR.full(p)['accent']:
                sl, sr_ = test_render(p, 0.5); num['soft_hit_velocity_64'] = {k: v for k, v in numbers(sl * g, sr_ * g, R.key_hz(t['key'])).items() if k in ('peak_db', 'centroid_hz', 'below_150_hz', 'on_the_note')}
        ref[p['name']] = dict(test=dict(t, velocity=127, note='hold the key for "hold" seconds' if 'hold' in t else 'one note'), numbers=num)
        outp.append(dict(name=p['name'], group=p['group'], about=p['about'], play='key %d, %d bpm' % (t['key'], t['bpm']), set=p['set']))
        print('%-14s %s' % (p['name'], json.dumps(num)), 'level', lev)
    doc = os.path.join(HERE, '..', '..', 'docs', 'alpha-centauri-presets.json')
    head = dict(format=1, instrument='acen', shown='Proxima Centauri', by='task AS1 run 4',
                how='Each preset = the contract defaults (docs/alpha-centauri-instrument.md section 2) with "set" on top; "b" inside "set" is State B. Units are the contract\'s (percent as 0..100, dB, ms, envelope times in seconds). Isotopes Core, Hollow, Prime, Shard: docs/alpha-centauri-dsp.md 4.4. The ids penv, ptime, accent, tloop, w1note, w2note, w1retrig, w2retrig are proposals of AS1 (contract section 5): an engine without them ignores them.',
                defaults={k: v for k, v in PR.DEF.items()}, presets=outp)
    json.dump(head, open(doc, 'w'), indent=1); open(doc, 'a').write('\n')
    return ref


if __name__ == '__main__':
    ref = main()
    json.dump(ref, open(os.path.join(HERE, 'presets_numbers.json'), 'w'), indent=1)
