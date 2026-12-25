#!/usr/bin/env python3
"""The devices of group G4, ringing and feedback (Ilja, 25 Dec 2026: "let's build all of them"): their controls and presets.

  python3 tools/native-lab/creative_ringing.py            writes them into native/app/devices/catalog.json and their dials'
                                                          defaults into native/engine/core/fx_defaults.h (the block "G4")
  python3 tools/native-lab/creative_ringing.py --check    says what would change, writes nothing

catalog.json is one line, so two branches that change it always conflict: take the other side's file and run this again. It
replaces its own devices and leaves every other byte of both files as it is. A preset here names only what differs from the
dials' own start; the file gets the full set, so a preset always sets every control."""
import json, os, re, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
CATALOG = os.path.join(ROOT, 'native', 'app', 'devices', 'catalog.json')
DEFAULTS = os.path.join(ROOT, 'native', 'engine', 'core', 'fx_defaults.h')

ROOTS = [[str(i), n] for i, n in enumerate('C C♯ D D♯ E F F♯ G G♯ A A♯ B'.split())]
SCALES = [[s, s.capitalize()] for s in ('major', 'minor', 'dorian', 'phrygian', 'lydian', 'mixolydian', 'harmonic minor', 'melodic minor',
                                        'major pentatonic', 'minor pentatonic', 'blues', 'whole tone', 'root and fifth', 'major chord', 'minor chord')]


def key(first='song'):   # the choices of a device that follows the song's notes (engine/core/song_notes.h)
    return [('src', 'Key from', [['song', 'Song key'], ['chords', 'Chord lane'], ['scale', 'Own scale'], ['track', 'MIDI track'], ['off', 'Any note']], first),
            ('root', 'Root', ROOTS, '0'), ('scale', 'Scale', SCALES, 'minor'), ('srcT', 'Track', [['', 'Pick a track']], '')]


KEYTIPS = dict(src='Where the notes come from: the key of the song, the chord lane, a scale of its own, the notes of another track, or every note', root='The root of its own scale',
               scale='Its own scale', srcT='The track whose notes it follows')

# type: name, colour, group, line, dials (key, label, from, to, start, unit, log), choices (key, label, words, start), presets
DEVICES = {
 'ceiba': dict(
  name='Ceiba', color='#7ccf6a', group='Physical', start='old',
  desc='A tree that rings when sound runs through it: up to 63 branches in the key of the song, long and low at the trunk, short and high in the crown',
  p=[('count', 'Branches', 3, 63, 31, '', 0), ('trunk', 'Trunk', 24, 72, 33, 'note', 0), ('ring', 'Ring', .1, 20, 3.5, 's', 1), ('wood', 'Material', 0, 100, 35, 'wood', 0),
     ('season', 'Season', 0, 3, 1, 'season', 0), ('reach', 'Reach', 1, 6, 4.5, 'oct', 0), ('spread', 'Spread', 0, 100, 70, '%', 0), ('sway', 'Sway', 0, 100, 35, '%', 0),
     ('rise', 'Rise', 0, 250, 0, 'ms', 0), ('crown', 'Crown', -100, 100, 0, '%', 0), ('leaves', 'Leaves', 0, 100, 0, '%', 0), ('letgo', 'Let go', .05, 10, 1.2, 's', 1),
     ('mix', 'Mix', 0, 100, 45, '%', 0), ('out', 'Tree level', -24, 24, 0, 'dB', 0)],
  sel=key(), lists={'cut': []},
  tips=dict(KEYTIPS, count='How many branches the tree has. Click a branch in the picture to cut it off or let it grow again', trunk='The note of the trunk, the lowest one', ring='How long the trunk rings; twigs ring shorter',
            wood='What it is made of, from soft wood to glass: how long the highs ring and how hard they sound', season='Spring: it grows while sound comes in. Autumn: leaves and branches fall, tones get short. Winter: short and hard',
            reach='How many octaves the twigs stand above the trunk', spread='How wide the crown stands between left and right', sway='Every branch swings in two directions a little apart in pitch',
            rise='How long the sound takes from one level of branches to the next', crown='More of the twigs or more of the trunk', leaves='Twigs knock on each other while the crown swings',
            letgo='How long the old notes ring on when the chord changes', mix='The dry sound against the tree', out='How loud the tree is; the dry sound stays as it is'),
  presets=[
   ('old', 'Trees|Old ceiba', dict(ring=6, rise=8, mix=55, out=-1)),
   ('sapling', 'Trees|Sapling', dict(count=7, trunk=57, ring=0.9, wood=20, reach=3, mix=65, out=-1)),
   ('forest', 'Trees|Whole forest', dict(count=63, ring=9, spread=100, sway=65, rise=40, mix=60, out=-3)),
   ('hollow', 'Trees|Hollow trunk', dict(count=9, trunk=28, reach=2.5, ring=0.6, wood=0, crown=-50, mix=70, out=3.5)),
   ('bamboo', 'Trees|Bamboo in the wind', dict(count=27, trunk=52, reach=2.5, ring=0.45, wood=0, leaves=75, rise=25, spread=100, crown=25, mix=70, out=-0.5)),
   ('chimes', 'Chimes and glass|Wind chimes', dict(count=31, trunk=57, reach=3, ring=8, wood=100, leaves=60, spread=90, mix=55, out=-1.5)),
   ('orchard', 'Chimes and glass|Glass orchard', dict(count=47, trunk=60, reach=2.5, ring=14, wood=85, sway=80, mix=55, out=-0.5)),
   ('frostbells', 'Chimes and glass|Frost bells', dict(count=23, trunk=52, reach=3.5, ring=9, wood=100, season=3, crown=40, mix=60, out=-2)),
   ('bowl', 'Chimes and glass|One bowl', dict(count=3, trunk=45, reach=1, ring=18, wood=90, sway=100, mix=65, out=1)),
   ('drywood', 'Drums in key|Dry wood', dict(ring=0.35, wood=0, mix=85, out=-1)),
   ('kicknote', 'Drums in key|The kick finds its note', dict(count=3, trunk=40, reach=1, ring=1.8, wood=40, crown=-30, spread=20, mix=65, out=2.5)),
   ('marimba', 'Drums in key|Marimba from a loop', dict(count=23, trunk=52, reach=3.5, ring=0.8, wood=0, crown=30, mix=88, out=-0.5)),
   ('climb', 'Drums in key|Hits that climb the tree', dict(count=63, ring=0.6, rise=110, wood=15, spread=100, crown=20, mix=80, out=-3.5)),
   ('voice', 'Voices and pads|A voice in the crown', dict(count=63, trunk=45, reach=4, ring=6, rise=15, sway=60, mix=45, out=-1)),
   ('roots', 'Voices and pads|Roots under a pad', dict(count=15, trunk=24, reach=2.5, ring=15, crown=-70, letgo=4, mix=60, out=3)),
   ('halo', 'Voices and pads|Halo of the chord lane', dict(count=47, trunk=48, reach=3, ring=7, src='chords', letgo=3.5, sway=70, spread=100, mix=55, out=-1.5)),
   ('only', 'Voices and pads|Only the tree', dict(count=63, ring=12, wood=55, sway=60, letgo=3, rise=20, mix=100, out=-2.5)),
   ('spring', 'Seasons|Spring, it grows while you play', dict(count=63, season=0, trunk=40, reach=4, ring=2, spread=90, mix=65, wood=60, out=-2.5)),
   ('summer', 'Seasons|High summer', dict(count=47, season=1, ring=6, trunk=40, wood=30, sway=50, mix=60, out=-1)),
   ('autumn', 'Seasons|Falling leaves', dict(count=63, season=2, ring=5, leaves=55, spread=100, crown=30, mix=65, out=-1.5)),
   ('winter', 'Seasons|Bare in winter', dict(count=31, season=3, ring=1.6, wood=25, mix=78, trunk=38, reach=5, crown=-20, out=-1)),
   ('rustle', 'Seasons|Only the leaves move', dict(count=63, trunk=57, reach=3.5, ring=0.5, wood=20, leaves=100, season=1.6, spread=100, crown=45, mix=70, out=-3.5)),
  ]),
 'obsid': dict(
  name='Obsidian', color='#b9a4ff', group='Drive', start='splinter',
  desc='Volcanic glass: quiet sound passes clean, a hard hit breaks it, and for a moment the sound splinters, rattles and rings in key. Then the glass heals',
  p=[('force', 'Force', 0, 100, 60, '%', 0), ('brittle', 'Brittle', 0, 100, 60, '%', 0), ('shards', 'Shards', 20, 240, 90, 'ms', 1), ('pieces', 'Pieces', 1, 8, 5, '', 0),
     ('freeze', 'Freeze', 0, 100, 40, '%', 0), ('turn', 'Turn', 4, 80, 10, 'ms', 1), ('steps', 'Steps', 0, 100, 30, '%', 0), ('ring', 'Ring', 0, 100, 35, '%', 0), ('ringt', 'Ring time', .05, 6, .6, 's', 1),
     ('glass', 'Glass note', 60, 108, 90, 'note', 0), ('spread', 'Spread', 0, 100, 70, '%', 0), ('fly', 'Fly', 0, 100, 0, '%', 0), ('flyt', 'Room', .3, 10, 2, 's', 1),
     ('whole', 'Whole below', 20, 1000, 110, 'Hz', 1), ('mix', 'Mix', 0, 100, 100, '%', 0), ('out', 'Crack level', -24, 24, 0, 'dB', 0)],
  sel=key() + [('brk', 'Break', [], False)],
  tips=dict(KEYTIPS, force='How far the wave is folded over in a crack', brittle='How easily it breaks: low, only by the hardest hits; high, by almost every one', shards='How long a piece of the crack is',
            pieces='How many pieces a hard hit breaks off. A softer one breaks off fewer', freeze='How many of the pieces freeze: they go round in one short stretch', turn='How long that stretch is, fitted to the notes of the chord: short ones hum, long ones rattle',
            steps='How many of the pieces stand still in steps, and how coarse the steps are', ring='The splinters ring: how loud', ringt='How long the splinters ring',
            glass='About how high the splinters ring; they take the notes of the chord there', spread='How wide the pieces fly between left and right',
            fly='One piece of every hard hit flies off into a room', flyt='How long that room rings', whole='The bass below this stays whole', brk='Breaks the glass by hand: a key, a pad or a click on the picture',
            mix='How much of the sound under a crack is replaced by it', out='How loud the cracks are. The sound between them stays as it is'),
  presets=[
   ('splinter', 'Glass|Splinter', dict(out=1)),
   ('hairline', 'Glass|Hairline', dict(force=25, brittle=30, shards=45, pieces=2, freeze=0, steps=0, ring=85, ringt=2, glass=102, mix=70, out=-1.5)),
   ('smashed', 'Glass|Smashed', dict(force=100, brittle=100, shards=215, pieces=8, freeze=55, turn=7, steps=75, ring=50, spread=100, out=4.5)),
   ('chandelier', 'Glass|Chandelier falls', dict(force=10, brittle=90, shards=160, pieces=8, freeze=0, steps=0, ring=90, ringt=2.6, glass=84, spread=100, fly=35, mix=60, out=-4)),
   ('hotglass', 'Glass|Hot glass', dict(force=100, brittle=100, shards=240, pieces=3, freeze=0, steps=0, ring=0, spread=0, whole=30, out=3.5)),
   ('snare', 'Drums|The snare shatters', dict(force=100, brittle=20, shards=230, pieces=8, freeze=0, steps=90, ring=60, ringt=0.25, glass=80, whole=200, out=2.5)),
   ('ratchet', 'Drums|Ratchet', dict(force=45, brittle=100, shards=240, pieces=1, freeze=100, turn=31, steps=0, ring=0, spread=0, whole=60, out=1.5)),
   ('oldchip', 'Drums|Cracked chip', dict(force=35, brittle=100, shards=170, pieces=3, freeze=0, steps=100, ring=0, whole=70, spread=20, out=4)),
   ('oneroom', 'Drums|One splinter in the hall', dict(force=55, brittle=40, shards=90, pieces=4, ring=40, ringt=1, fly=100, flyt=4.5, out=-2)),
   ('growl', 'Bass|Bass with an edge', dict(force=90, brittle=90, shards=210, pieces=2, freeze=100, turn=9, steps=0, ring=0, spread=15, whole=70, out=2)),
   ('icebass', 'Bass|Ice on the bass', dict(force=0, brittle=90, shards=60, pieces=6, freeze=0, steps=0, ring=85, ringt=0.35, glass=76, whole=400, out=-9.5)),
   ('window', 'Voices and chords|A voice through a broken window', dict(force=20, brittle=70, shards=240, pieces=4, freeze=100, turn=80, steps=0, ring=70, ringt=1.8, glass=82, spread=100, whole=120, out=-3)),
   ('chords', 'Voices and chords|Chords that chip', dict(force=30, brittle=85, shards=120, pieces=7, freeze=100, turn=16, steps=0, ring=60, ringt=1.6, src='chords', glass=88, spread=100, out=-1)),
   ('stutter', 'Voices and chords|Frozen in key', dict(force=0, brittle=100, shards=240, pieces=3, freeze=100, turn=6, steps=0, ring=0, spread=80, src='chords', whole=40, out=2.5)),
   ('ruin', 'Voices and chords|A ruin of glass', dict(force=75, brittle=100, shards=240, pieces=8, freeze=80, steps=40, ring=80, ringt=4, glass=78, fly=80, flyt=7, spread=100, out=-9.5)),
  ]),
}
INSTRUMENTS = {}


def entry(t, d, inst=False):
    full = {k: v for k, _, _, _, v, _, _ in d['p']}
    full.update({k: v for k, _, _, v in d['sel']})
    full.update(d.get('lists', {}))
    pre = []
    for i, n, v in d['presets']:
        for k in v: assert k in full, (t, i, k)
        for k, _, lo, hi, _, _, _ in d['p']: assert lo <= v.get(k, lo) <= hi, (t, i, k)
        pre.append({'id': i, 'name': n, 'v': {**full, **v}})
    assert d['start'] in [p['id'] for p in pre] and len({p['id'] for p in pre}) == len(pre)
    says = lambda k: {'t': d['tips'][k]}
    assert set(d['tips']) == {k for k, *_ in d['p'] + d['sel']}, set(d['tips']) ^ {k for k, *_ in d['p'] + d['sel']}
    return {'color': d['color'], 'desc': d['desc'], 'group': d['group'], 'kind': 'fx', 'midi': False, 'name': d['name'],
            'p': [{'dial': True, 'k': k, 'l': l, 's': [lo, hi, v, u, g], **says(k)} for k, l, lo, hi, v, u, g in d['p']], 'presets': pre, 'sec': None,
            'sel': [{'chk': isinstance(v, bool), 'def': v, 'k': k, 'l': l, 'o': o, **says(k)} for k, l, o, v in d['sel']], 'tabs': None, 'type': t, 'viz': True, 'start': d['start']}


def main():
    text = open(CATALOG, encoding='utf-8').read(); cat = json.loads(text)
    assert text == json.dumps(cat, ensure_ascii=False, separators=(',', ':')), 'catalog.json is written another way than this script writes it'
    for t, d in DEVICES.items():
        e = entry(t, d); at = [i for i, f in enumerate(cat['fx']) if f['type'] == t]
        if at: cat['fx'][at[0]] = e
        else: cat['fx'].append(e)
    new = json.dumps(cat, ensure_ascii=False, separators=(',', ':'))
    head = open(DEFAULTS, encoding='utf-8').read()
    lines = ['    // G4 ringing and feedback (tools/native-lab/creative_ringing.py)'] + ['    ' + ' '.join('{"%s", "%s", %g},' % (t, k, v) for k, _, _, _, v, _, _ in d['p']) for t, d in DEVICES.items()] + ['    // end G4']
    block = '\n'.join(lines) + '\n'
    headNew = re.sub(r'    // G4 ringing.*?// end G4\n', lambda _: block, head, flags=re.S) if '// G4 ringing' in head else head.replace('    {nullptr, nullptr, 0}', block + '    {nullptr, nullptr, 0}')
    if '--check' in sys.argv:
        print('catalog.json', 'would change' if new != text else 'is up to date', '; fx_defaults.h', 'would change' if headNew != head else 'is up to date'); return
    if new != text: open(CATALOG, 'w', encoding='utf-8').write(new)
    if headNew != head: open(DEFAULTS, 'w', encoding='utf-8').write(headNew)
    print(', '.join('%s: %d controls, %d presets' % (t, len(d['p']) + len(d['sel']), len(d['presets'])) for t, d in DEVICES.items()))


main()
