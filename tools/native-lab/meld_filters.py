#!/usr/bin/env python3
"""The filters of group P4 (Ilja's picks of 25 Dec 2026: F1, F2, F4, K3): One dial, Crunch, Switched and Ring in key in the Filter,
One dial in the Auto Filter, Tone in the Utility: their controls and presets.

  python3 tools/native-lab/meld_filters.py            writes them into native/app/devices/catalog.json and their dials' defaults
                                                      into native/engine/core/fx_defaults.h (the block "P4")
  python3 tools/native-lab/meld_filters.py --check    says what would change, writes nothing

catalog.json is one line, so two branches that change it always conflict: take the other side's file and run this again. The
presets from before get the new controls at the values that leave them as they sound (FILL)."""
import json, os, re, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
CATALOG = os.path.join(ROOT, 'native', 'app', 'devices', 'catalog.json')
DEFAULTS = os.path.join(ROOT, 'native', 'engine', 'core', 'fx_defaults.h')

ROOTS = [[str(i), n] for i, n in enumerate('C C♯ D D♯ E F F♯ G G♯ A A♯ B'.split())]
SCALES = [[s, s.capitalize()] for s in ('major', 'minor', 'dorian', 'phrygian', 'lydian', 'mixolydian', 'harmonic minor', 'melodic minor',
                                        'major pentatonic', 'minor pentatonic', 'blues', 'whole tone', 'root and fifth', 'major chord', 'minor chord')]
TYPE = ('ty', 'Type', 0, 100, 0, 'type', 0, 'One dial through every filter: low-pass, band-pass, high-pass, notch and every place between, as loud all the way')

# device: words added to a choice {choice: [[word, name]]}, dials (key, label, from, to, start, unit, log, tip), choices (key, label, words, start, tip)
MORE = {
    'filter2': dict(
        desc='Filters of every kind: ladder, diode, MS-20, comb and vowels, one dial from low to notch, two broken ones, and a plate that rings in the key of the song',
        words={'model': [['dial', 'One dial, low to notch'], ['crunch', 'Crunch (eats its own dirt)'], ['switched', 'Switched (samples badly)'], ['ring', 'Ring in key (plate or skin)']]},
        p=[TYPE, ('dirt', 'Dirt', 0, 100, 50, '%', 0, 'Crunch: how much of its own dirt goes round again. Switched: how slowly its clock ticks, down to three times the cutoff'),
           ('mat', 'Material', 0, 100, 0, 'plate', 0, 'What rings: a metal plate, a drum skin, or something between. Cutoff is its lowest tone, Resonance how long it rings')],
        sel=[('src', 'Key from', [['song', 'Song key'], ['chords', 'Chord lane'], ['scale', 'Own scale'], ['track', 'MIDI track'], ['off', 'Any pitch']], 'song',
              'Where the plate gets its notes: the key of the song, the chord lane, a scale of its own, the notes of another track, or none: the pitches a real plate has'),
             ('root', 'Root', ROOTS, '0', 'The root of its own scale'), ('scale', 'Scale', SCALES, 'minor', 'Its own scale'),
             ('srcT', 'Track', [['', 'Pick a track']], '', 'The track whose notes it follows')]),
    'afilt': dict(words={'type': [['dial', 'One dial, low to notch']]}, p=[TYPE], sel=[]),
    'util': dict(words={}, p=[('tone', 'Tone', -100, 100, 0, 'tone', 0, 'Left takes the highs away, right the lows. In the middle it is not there: the sound stays exactly as it is')], sel=[]),
}
# id, name, what differs from the device's own start
F, A, U = dict(model='dial', res=35), dict(type='dial', drive=0, lamt=0, res=2), {}
PRESETS = {
    'filter2': [
        ('p4-half', 'One dial|Halfway to the band', dict(F, ty=17, freq=900, res=45)),
        ('p4-vowelish', 'One dial|Narrow band, driven', dict(F, ty=33.3, freq=1100, res=62, drive=35)),
        ('p4-thin', 'One dial|Between band and high', dict(F, ty=50, freq=700, res=30)),
        ('p4-hole', 'One dial|High-pass with a floor', dict(F, ty=82, freq=500, res=40)),
        ('p4-notch', 'One dial|A notch to sweep', dict(F, ty=100, freq=1600, res=20)),
        ('p4-chew', 'Crunch|Chews on it', dict(model='crunch', freq=1400, res=35, dirt=55)),
        ('p4-gravel', 'Crunch|Gravel bass', dict(model='crunch', freq=420, res=20, dirt=100)),
        ('p4-bite', 'Crunch|Bites back', dict(model='crunch', freq=2600, res=72, dirt=80)),
        ('p4-dust', 'Crunch|A little dust', dict(model='crunch', freq=5200, res=10, dirt=22)),
        ('p4-half-crunch', 'Crunch|Under the clean sound', dict(model='crunch', freq=900, res=60, dirt=90, mix=45)),
        ('p4-spark', 'Switched|Sparkles', dict(model='switched', freq=3200, res=30, dirt=75)),
        ('p4-spit', 'Switched|Spits', dict(model='switched', freq=900, res=68, dirt=92)),
        ('p4-chip', 'Switched|Old chip, dull and rough', dict(model='switched', freq=1500, res=12, dirt=100, drive=20)),
        ('p4-robot', 'Switched|Whistling robot', dict(model='switched', freq=520, res=85, dirt=100)),
        ('p4-plate', 'Ring in key|Plate in the key', dict(model='ring', freq=220, res=55, mat=0, mix=55)),
        ('p4-skin', 'Ring in key|Tuned drum skin', dict(model='ring', freq=110, res=30, mat=100, mix=70)),
        ('p4-gong', 'Ring in key|Long low sheet', dict(model='ring', freq=65, res=88, mat=25, mix=50)),
        ('p4-tin', 'Ring in key|Short tin, high up', dict(model='ring', freq=880, res=18, mat=10, mix=65)),
        ('p4-chords', 'Ring in key|Hums the chord lane', dict(model='ring', freq=146, res=72, mat=45, src='chords', mix=60)),
        ('p4-real', 'Ring in key|A real plate, out of key', dict(model='ring', freq=180, res=60, mat=0, src='off', mix=55)),
        ('p4-only', 'Ring in key|Only the plate', dict(model='ring', freq=130, res=66, mat=15, mix=100)),
    ],
    'afilt': [
        ('p4-dialwah', 'One dial|Wah from low to band', dict(A, ty=20, freq=500, res=5, env=70, erel=140)),
        ('p4-dialwave', 'One dial|Slow wave, high and thin', dict(A, ty=58, freq=1200, res=3, lamt=45, lrate=.11)),
        ('p4-dialnotch', 'One dial|A notch that wanders', dict(A, ty=100, freq=1100, res=1.6, lamt=55, lrate=.16, lshape='triangle')),
        ('p4-dialeighth', 'One dial|Band in eighths', dict(A, ty=33.3, freq=900, res=6, lamt=50, lsync='1/8', drive=20)),
    ],
    'util': [
        ('p4-dark', 'Tone|Behind the wall', dict(U, tone=-55)),
        ('p4-soft', 'Tone|A little softer', dict(U, tone=-22)),
        ('p4-thin', 'Tone|Room for the bass', dict(U, tone=48)),
        ('p4-phone', 'Tone|Small speaker', dict(U, tone=82, mono=True)),
    ],
}
LEVELS = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'meld_filters_levels.json')   # preset: dB on "out" / "gain", so that it is as loud as what went in


def main():
    text = open(CATALOG, encoding='utf-8').read(); cat = json.loads(text)
    assert text == json.dumps(cat, ensure_ascii=False, separators=(',', ':')), 'catalog.json is written another way than this script writes it'
    level = json.load(open(LEVELS)) if os.path.exists(LEVELS) else {}
    for f in cat['fx']:
        m = MORE.get(f['type'])
        if not m: continue
        if 'desc' in m: f['desc'] = m['desc']
        mine = {k for k, *_ in m['p']} | {k for k, *_ in m['sel']}
        f['p'] = [p for p in f['p'] if p['k'] not in mine] + [{'dial': True, 'k': k, 'l': l, 's': [lo, hi, v, u, g], 't': t} for k, l, lo, hi, v, u, g, t in m['p']]
        for s in f['sel']:
            if s['k'] in m['words']: s['o'] = [o for o in s['o'] if o[0] not in {w for w, _ in m['words'][s['k']]}] + m['words'][s['k']]
        f['sel'] = [s for s in f['sel'] if s['k'] not in mine] + [{'chk': False, 'def': v, 'k': k, 'l': l, 'o': o, 't': t} for k, l, o, v, t in m['sel']]
        fill = {**{k: v for k, _, _, _, v, *_ in m['p']}, **{k: v for k, _, _, v, _ in m['sel']}}
        old = [p for p in f['presets'] if not p['id'].startswith('p4-')]
        for p in old: p['v'] = {**p['v'], **{k: p['v'].get(k, v) for k, v in fill.items()}}
        start = dict(old[0]['v']); start.update({p['k']: p['s'][2] for p in f['p'] if p['k'] in start}); new = []
        for i, n, v in PRESETS[f['type']]:
            for k in v: assert k in start, (i, k)
            for p in f['p']: assert p['s'][0] <= v.get(p['k'], p['s'][0]) <= p['s'][1], (i, p['k'])
            full = {**start, **v}; full['gain' if f['type'] == 'util' else 'out'] = level.get(f['type'] + '/' + i, 0); new.append({'id': i, 'name': n, 'v': full})
        f['presets'] = old + new; assert len({p['id'] for p in f['presets']}) == len(f['presets'])
    now = json.dumps(cat, ensure_ascii=False, separators=(',', ':'))
    head = open(DEFAULTS, encoding='utf-8').read()
    block = '\n'.join(['    // P4 filters (tools/native-lab/meld_filters.py)'] + ['    ' + ' '.join('{"%s", "%s", %g},' % (t, k, v) for k, _, _, _, v, *_ in m['p']) for t, m in MORE.items()] + ['    // end P4']) + '\n'
    headNow = re.sub(r'    // P4 filters.*?// end P4\n', lambda _: block, head, flags=re.S) if '// P4 filters' in head else head.replace('    {nullptr, nullptr, 0}', block + '    {nullptr, nullptr, 0}')
    assert '// P4 filters' in headNow
    if '--check' in sys.argv:
        print('catalog.json', 'would change' if now != text else 'is up to date', '; fx_defaults.h', 'would change' if headNow != head else 'is up to date'); return
    if now != text: open(CATALOG, 'w', encoding='utf-8').write(now)
    if headNow != head: open(DEFAULTS, 'w', encoding='utf-8').write(headNow)
    print(', '.join('%s: %d new controls, %d new presets' % (t, len(m['p']) + len(m['sel']), len(PRESETS[t])) for t, m in MORE.items()))


main()
