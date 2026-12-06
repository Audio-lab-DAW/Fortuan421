# task AS1 run 4: the eight sound examples and the listening page, played from the 20 presets (make_presets.py, preset.py).
#   python3 tools/as-lab/make_examples.py [copy-for-publishing.html]
#   -> tools/as-lab/out/*.wav (16 bit, 44.1 kHz; replaced every run), docs/alpha-centauri-listen.html
import os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import reactor as R, preset as PR, make_presets as MP, examples_run3 as E
from examples_run3 import kick, put2, space, drums174

SR = R.SR
RUN = 'Run 4: everything together, the 20 presets, four proposals'
INTRO = ('Eight short phrases played from the 20 presets (docs/alpha-centauri-presets.json), each preset set to the same peak level. '
         'Tuned in this run by measurement: the Field no longer gets louder as it gets longer, the hisses and bursts of the talking came down, '
         'and four additions are proposed and built: Pitch snap, Accent, a loop length for the invented syllables, and Waves that start again '
         'with each note. Only the kick, the snare and the plain hat are lab drums. Nobody has listened yet: the ear check is yours.')
BY = {p['name']: p for p in MP.PRESETS}
_memo = {}


def hit(name, key, vel=1.0, bpm=145.0, t_song=0.0, nsyl=0, **over):
    """One note of a preset with its own Field (memoised when nothing moves with the song)."""
    d = dict(PR.full(BY[name]), **over); free = any(d['w%dto' % w] and not d['w%dretrig' % w] for w in (1, 2))
    k = (name, key, vel, bpm, nsyl, tuple(sorted(over.items())), t_song if free else 0)
    if k not in _memo:
        y, s = PR.note(d, key, vel, bpm, t_song, nsyl); _memo[k] = PR.wet(d, y, s, bpm)
    return _memo[k]


def played(name, notes, total, bpm, abd=None, **over):
    d = dict(PR.full(BY[name]), **over); y, s = PR.line(d, notes, total, bpm, abd=abd); return PR.wet(d, y, s, bpm)


def psy_bar(mix, t0, name, s16, keys=(31,) * 16, vels=(1.0,) * 16, nsyl0=0, **over):
    k = kick(); n = nsyl0
    for i in range(16):
        if i % 4 == 0:
            put2(mix, k, t0 + i * s16, 0.9)
        else:
            put2(mix, hit(name, keys[i], vels[i], 60.0 / s16 / 4, t_song=t0 + i * s16, nsyl=n, **over), t0 + i * s16, 1.25); n += 1
    return n


def ex1():
    """The four psy basses, one bar each, 145 bpm."""
    s16 = 60.0 / 145 / 4; mix = space(64 * s16 + 0.3); bar = 16 * s16
    psy_bar(mix, 0, 'Tight Orbit', s16); psy_bar(mix, bar, 'Rubber Hull', s16, keys=(30,) * 16)
    psy_bar(mix, 2 * bar, 'Ghost Octave', s16, keys=(31,) * 12 + (34, 34, 36, 36))
    psy_bar(mix, 3 * bar, 'Critical Line', s16, vels=(0.5, 0.5, 0.5, 1.0, 0.5, 0.5, 0.8, 0.5, 0.5, 0.5, 0.5, 1.0, 0.5, 0.8, 0.5, 1.0))
    return mix


def ex2():
    """A psy groove: Tight Orbit with the four tick and metal presets, 145 bpm."""
    s16 = 60.0 / 145 / 4; mix = space(64 * s16 + 0.8)
    for b in range(4):
        t0 = b * 16 * s16; psy_bar(mix, t0, 'Tight Orbit', s16, keys=(31,) * 16 if b < 3 else (31,) * 8 + (34,) * 4 + (36,) * 4)
        for st in range(16):
            t = t0 + st * s16
            if st % 4 == 2:
                put2(mix, hit('Hex Hat', 96, e1x=20, e2x=20, belly=0), t, 0.5)
            if st in (3, 6, 9, 11, 14) and b >= 1:
                put2(mix, hit('Needle', 91 if st % 2 else 96, e1x=-60 if st % 2 else 60, belly=0), t, 0.32)
            if st in (4, 12) and b >= 1:
                put2(mix, hit('Cubic Strike', 86), t, 0.5)
            if b >= 2 and st in (0, 7, 10, 15):
                put2(mix, hit('Quasi Glass', (79, 84, 82, 87)[(st + b) % 4], 0.8), t, 0.45)
    return mix


def ex3():
    """The three deep basses, 174 bpm: Hangar Hum, Twin Engines, then two bars of Deep Current."""
    b = 60.0 / 174; bar = 4 * b; total = 4 * bar + 0.4; mix = space(total); drums174(mix, 4, np.random.default_rng(2))
    put2(mix, played('Hangar Hum', [(0, 1.4 * b, 41, 1), (1.5 * b, 2.4 * b, 41, 1), (2.5 * b, 3.9 * b, 44, 1)], bar + 0.1, 174), 0, 1.5)
    put2(mix, played('Twin Engines', [(0, 1.9 * b, 41, 1), (2 * b, 2.9 * b, 39, 1), (3 * b, 3.9 * b, 36, 1)], bar + 0.1, 174), bar, 1.6)
    put2(mix, played('Deep Current', [(0, 3 * b, 41, 1), (3 * b, 3.9 * b, 43, 1), (4 * b, 6 * b, 44, 1), (6 * b, 7.8 * b, 41, 1)], 2 * bar + 0.2, 174), 2 * bar, 1.6)
    return mix


def ex4():
    """Zaps and lasers over drum and bass drums, 174 bpm."""
    b = 60.0 / 174; bar = 4 * b; total = 4 * bar + 0.4; mix = space(total); drums174(mix, 4, np.random.default_rng(4), 0.08)
    for br in range(4):
        t0 = br * bar
        put2(mix, hit('Clean Zap', 48 if br % 2 == 0 else 55), t0 + 0.5 * b, 0.7)
        put2(mix, hit('Hollow Laser', 60), t0 + 1.5 * b, 0.55); put2(mix, hit('Hollow Laser', 67, 0.8), t0 + 1.75 * b, 0.45)
        put2(mix, hit('Vowel Zap', 43 if br < 2 else 46), t0 + 2.25 * b, 0.8)
        if br == 3:
            for i in range(6):
                put2(mix, hit('Clean Zap', 60 + 2 * i, btime=60), t0 + 3 * b + i * b / 6, 0.5)
    return mix


def ex5():
    """Lift Off (two bars) into a bar of Tight Orbit, then Gravity Well, 145 bpm."""
    s16 = 60.0 / 145 / 4; bar = 16 * s16; mix = space(8.0)
    put2(mix, hit('Lift Off', 43), 0, 1.0); psy_bar(mix, 2 * bar, 'Tight Orbit', s16)
    put2(mix, hit('Gravity Well', 65), 3 * bar, 0.9); put2(mix, kick(), 3 * bar, 0.9)
    return mix


def ex6():
    """Talking, 174 bpm: First Contact says the typed words, then with Throat down; Pulse Talker under the last two bars."""
    b = 60.0 / 174; bar = 4 * b; total = 4 * bar + 0.5; mix = space(total); drums174(mix, 4, np.random.default_rng(3), 0.08); keys = [43, 43, 46, 43, 41, 43, 48, 46]
    notes = [(i * b / 2, (i + 0.92) * b / 2, keys[i], 1.0) for i in range(8)]
    put2(mix, played('First Contact', notes, bar + 0.1, 174), 0, 1.4); put2(mix, played('First Contact', notes, bar + 0.1, 174, throat=-7, lang=60), bar, 1.4)
    n = 0
    for i in range(32):
        if i % 4:
            put2(mix, hit('Pulse Talker', 29, 1.0, 174, nsyl=n, len=70), 2 * bar + i * b / 4, 1.2); n += 1
    put2(mix, played('First Contact', notes, bar + 0.1, 174, lang=100), 3 * bar, 0.9)
    return mix


def ex7():
    """The two textures: Geiger Field, then Fusion Storm."""
    mix = space(8.0)
    put2(mix, played('Geiger Field', [(0, 2.6, 48, 1)], 3.6, 145), 0, 1.6)
    put2(mix, played('Fusion Storm', [(0, 3.0, 36, 1)], 4.0, 145), 3.4, 1.0)
    return mix


def ex8():
    """The proposals on the psy bass, one bar each: plain, Pitch snap, Accent, a Wave that starts again with each note."""
    s16 = 60.0 / 145 / 4; mix = space(64 * s16 + 0.3); bar = 16 * s16
    psy_bar(mix, 0, 'Tight Orbit', s16); psy_bar(mix, bar, 'Tight Orbit', s16, penv=1, ptime=14)
    psy_bar(mix, 2 * bar, 'Tight Orbit', s16, accent=100, vels=(0.5, 0.35, 0.5, 1.0, 0.5, 0.35, 0.8, 0.5, 0.5, 0.35, 0.5, 1.0, 0.5, 0.8, 0.35, 1.0))
    psy_bar(mix, 3 * bar, 'Tight Orbit', s16, w1shape='Saw', w1sync='Note', w1note='1/16', w1to='half,fus', w1amt=45, w1retrig=1, fus=20)
    return mix


EX = [
    ('1-four-psy-basses-145', 'The four psy basses, 145 bpm', ex1,
     'One bar each. Tight Orbit (85 ms, G1): the plain one. Rubber Hull (110 ms, F sharp 1): rounder, with a Pitch snap of one octave in 14 ms. Ghost Octave (75 ms): Fission 2 with the Sub on the note. Critical Line: Element 115 at 105 % with Accent 40 %, played with soft and hard hits: soft ones are clean, hard ones open up. Every hit of the same key and velocity is the same sound, sample for sample.'),
    ('2-psy-groove-with-ticks-145', 'A psy groove with the tick and metal presets, 145 bpm (stereo)', ex2,
     'Tight Orbit all the way. Bar 1: with Hex Hat. From bar 2: Needle (a tick of half a millisecond, left and right) and Cubic Strike. From bar 3: Quasi Glass, the only one with the Field on (Space 35 %, Shimmer 30 %).'),
    ('3-three-deep-basses-174', 'The three deep basses, 174 bpm (stereo)', ex3,
     'Bar 1: Hangar Hum (Fusion 42 %, the Sub at 44 Hz). Bar 2: Twin Engines (two detuned voices, Focus 40 %). Bars 3 and 4: Deep Current (Wave 1 on a random Flight path moves the Charge, Wave 2 pumps the Mass once a beat). Under 150 Hz all three are mono.'),
    ('4-zaps-and-lasers-174', 'Zaps and lasers, 174 bpm', ex4,
     'Clean Zap (four octaves down in 150 ms), Hollow Laser twice (odd harmonics through an odd comb at 90 %), Vowel Zap (Bend at Mass 75 %). In the last bar six short Clean Zaps climb (Time 60 ms).'),
    ('5-lift-off-and-gravity-well-145', 'Lift Off and Gravity Well, 145 bpm (stereo)', ex5,
     'Two bars of Lift Off: one note, up 2.5 octaves, from a clean tone into crackle and folds, cut exactly on the bar. One bar of Tight Orbit. Then Gravity Well: one note, down three octaves with a growing wobble and an echo.'),
    ('6-talking-174', 'Talking, 174 bpm (stereo)', ex6,
     'Bar 1: First Contact says "proxima centauri calling", one syllable per 1/8 note, Language 35 %. Bar 2: the same with Throat -7 and Language 60 %. Bars 3 and 4: Pulse Talker, the psy bass that says one invented syllable per hit (a loop of six: kra di muim foin shum zruks). Bar 4 adds First Contact at Language 100 %.'),
    ('7-two-textures', 'The two textures: Geiger Field, then Fusion Storm (stereo)', ex7,
     'Geiger Field: one held key, Stability 30 %: seeded single ticks fall on a long quasicrystal in a big Field with Shimmer. The same key gives the same pattern every time. Fusion Storm: one held key, Fusion 72 %, a hollow comb a fifth up, two slow Waves.'),
    ('8-proposals-145', 'The proposals on Tight Orbit, 145 bpm', ex8,
     'Bar 1: plain. Bar 2: Pitch snap, one octave in 14 ms: more punch at the start of each hit. Bar 3: Accent 100 %, played with soft, medium and hard hits: the harder the hit, the more the Charge sweep opens. Bar 4: Wave 1 (Saw, one per 1/16) on Half-life and Fusion with Restart on: each hit thins out and growls the same way, wherever it falls in the bar.'),
]


def main():
    os.makedirs(E.OUT, exist_ok=True)
    for f in os.listdir(E.OUT):
        os.remove(os.path.join(E.OUT, f))
    rows = []
    for stem, title, fn, words in EX:
        L, Rr = fn(); L, Rr = L[:8 * SR], Rr[:8 * SR]
        last = min(len(L), np.nonzero(np.abs(L) + np.abs(Rr) > 3e-4 * np.abs(L).max())[0][-1] + int(0.25 * SR)); L, Rr = L[:last].copy(), Rr[:last].copy(); assert np.isfinite(L).all() and np.isfinite(Rr).all()
        nf = int(0.03 * SR); L[-nf:] *= np.linspace(1, 0, nf); Rr[-nf:] *= np.linspace(1, 0, nf)
        g = 0.89 / (max(np.abs(L).max(), np.abs(Rr).max()) + 1e-9); L, Rr = L * g, Rr * g; stereo = np.max(np.abs(L - Rr)) > 1e-6
        p = os.path.join(E.OUT, stem + '.wav'); E.write_wav(p, L, Rr if stereo else None); y = 0.5 * (L + Rr)
        X = np.abs(np.fft.rfft(y)) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR)
        num = '%.1f s, %s, average level %.1f dB, %.0f %% of the energy below 150 Hz' % (len(y) / SR, 'stereo' if stereo else 'mono', 10 * np.log10(np.mean(y ** 2)), 100 * X[f < 150].sum() / X.sum())
        rows.append('''<section class="row"><h2>%s</h2>
<svg viewBox="0 0 560 64" preserveAspectRatio="none" role="img" aria-label="Level over time"><path d="%s" fill="none" stroke="var(--res)" stroke-width="1.3"/></svg>
<audio controls preload="none" aria-label="%s" src="data:audio/mpeg;base64,%s"></audio>
<p>%s</p><div class="num">%s</div></section>''' % (title, E.env_path(y), title, E.mp3_b64(p), words, num))
        print(stem, num)
    body = '''<main><div class="run">%s</div><h1>Proxima Centauri: listening page</h1>
<p>%s</p>
%s
<p>The players use MP3 at 160 kbit/s to keep this page small. The exact renders are the WAV files in tools/as-lab/out/.</p></main>''' % (RUN, INTRO, '\n'.join(rows))
    head = '<meta name="claude:viewport-fit-sides" content="cover">\n<title>Alpha Centauri: listening page</title>\n<style>%s</style>\n' % E.CSS
    open(E.DOC, 'w').write('<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">\n%s</head><body>\n%s\n</body></html>\n' % (head, body))
    if len(sys.argv) > 1:                       # a copy without the document wrapper, for publishing as an artifact
        open(sys.argv[1], 'w').write(head + body + '\n')
    print('out/ %.2f MB, page %.2f MB' % (sum(os.path.getsize(os.path.join(E.OUT, f)) for f in os.listdir(E.OUT)) / 1e6, os.path.getsize(E.DOC) / 1e6))


if __name__ == '__main__':
    main()
