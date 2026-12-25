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

def inside(*fx):   # effects that stand inside a loop, as a Rack holds its chain (engine/core/dev_rack.h): type, preset, what differs from it
    cat = {f['type']: f for f in json.load(open(CATALOG, encoding='utf-8'))['fx']}
    one = lambda t, p: next(q['v'] for q in cat[t]['presets'] if q['id'] == p)
    return [{'id': 'in', 'n': 'Inside', 'g': 0, 'pan': 0, 'm': False, 's': False, 'fx': [{'id': 'in%d' % (i + 1), 'type': t, 'on': True, 'p': {**one(t, p), **v}} for i, (t, p, v) in enumerate(fx)]}]


# type: name, colour, group, line, dials (key, label, from, to, start, unit, log), choices (key, label, words, start), presets
DEVICES = {
 'ceiba': dict(
  name='Ceiba', color='#7ccf6a', group='Physical', start='forest',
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
   ('oldb', 'Trees|Old ceiba', dict(count=63, trunk=40, ring=3.5, wood=35, rise=30, sway=50, spread=100, crown=15, leaves=20, mix=60, out=-3)),
   ('sapling', 'Trees|Sapling', dict(count=7, trunk=57, ring=0.9, wood=20, reach=3, mix=65, out=-1)),
   ('forest', 'Trees|Whole forest', dict(count=63, ring=9, spread=100, sway=65, rise=40, mix=60, out=-3)),
   ('hollowb', 'Trees|Hollow trunk', dict(count=23, trunk=40, reach=3, ring=0.5, wood=0, rise=45, spread=100, crown=10, mix=80)),
   ('bamboob', 'Trees|Bamboo in the wind', dict(count=63, trunk=50, reach=3, ring=0.35, wood=5, leaves=100, rise=75, spread=100, crown=20, mix=75, out=-3.5)),
   ('chimesb', 'Chimes and glass|Wind chimes', dict(count=47, trunk=64, reach=3, ring=2.5, wood=100, leaves=85, rise=50, spread=100, crown=35, mix=60, out=-4)),
   ('frostbells', 'Chimes and glass|Frost bells', dict(count=23, trunk=52, reach=3.5, ring=9, wood=100, season=3, crown=40, mix=60, out=-2)),
   ('bowlsb', 'Chimes and glass|Bowls in a circle', dict(count=15, trunk=52, reach=2, ring=4, wood=90, rise=130, sway=80, spread=100, crown=10, mix=65, out=-2)),
   ('drywoodb', 'Drums in key|Dry wood', dict(count=47, trunk=47, ring=0.25, wood=0, season=3, rise=12, spread=100, crown=35, mix=88, out=-2)),
   ('marimba', 'Drums in key|Marimba from a loop', dict(count=23, trunk=52, reach=3.5, ring=0.8, wood=0, crown=30, mix=88, out=-0.5)),
   ('climb', 'Drums in key|Hits that climb the tree', dict(count=63, ring=0.6, rise=110, wood=15, spread=100, crown=20, mix=80, out=-3.5)),
   ('crownb', 'Voices and pads|A voice in the crown', dict(count=63, trunk=52, reach=4, ring=2.2, rise=60, sway=70, spread=100, crown=35, leaves=25, mix=50, out=-3.5)),
   ('halob', 'Voices and pads|Halo of the chord lane', dict(count=63, trunk=55, reach=3.5, ring=2.5, src='chords', letgo=1.2, rise=100, sway=70, spread=100, crown=30, leaves=30, mix=60, out=-3.5)),
   ('onlyb', 'Voices and pads|Only the tree', dict(count=63, trunk=38, ring=3, wood=45, season=0, rise=75, sway=60, spread=100, crown=25, mix=100, out=-4)),
   ('spring', 'Seasons|Spring, it grows while you play', dict(count=63, season=0, trunk=40, reach=4, ring=2, spread=90, mix=65, wood=60, out=-2.5)),
   ('summerb', 'Seasons|High summer', dict(count=63, season=1, ring=4.5, trunk=45, reach=4, wood=15, leaves=40, rise=60, sway=90, spread=100, crown=25, mix=65, out=-4)),
   ('autumn', 'Seasons|Falling leaves', dict(count=63, season=2, ring=5, leaves=55, spread=100, crown=30, mix=65, out=-1.5)),
   ('winterb', 'Seasons|Bare in winter', dict(count=31, season=3, ring=3, wood=65, trunk=45, reach=4.5, rise=25, spread=100, crown=30, mix=75, out=-2)),
   ('rustle', 'Seasons|Only the leaves move', dict(count=63, trunk=57, reach=3.5, ring=0.5, wood=20, leaves=100, season=1.6, spread=100, crown=45, mix=70, out=-3.5)),
  ]),
 'obsid': dict(
  name='Crystal Forest', color='#b9a4ff', group='Drive', start='splinter',
  desc='A plate of crystal: quiet sound passes clean, a hard hit breaks it, and for a moment the sound splinters, rattles and rings in key. Then it heals',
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
   ('splinter', 'Glass|Splinter', dict(out=1.5)),
   ('hairb', 'Glass|Hairline', dict(force=30, brittle=55, shards=45, pieces=6, freeze=0, steps=20, ring=75, ringt=0.9, glass=101, spread=100, out=-2)),
   ('smashed', 'Glass|Smashed', dict(force=100, brittle=100, shards=215, pieces=8, freeze=55, turn=7, steps=75, ring=50, spread=100, out=4.5)),
   ('chandelier', 'Glass|Chandelier falls', dict(force=10, brittle=90, shards=160, pieces=8, freeze=0, steps=0, ring=90, ringt=2.6, glass=84, spread=100, fly=35, mix=60, out=-4)),
   ('hotb', 'Glass|Hot glass', dict(force=100, brittle=90, shards=240, pieces=6, freeze=0, steps=0, ring=50, ringt=0.8, glass=70, spread=80, whole=80)),
   ('snare', 'Drums|The snare shatters', dict(force=100, brittle=20, shards=230, pieces=8, freeze=0, steps=90, ring=60, ringt=0.25, glass=80, whole=200, out=2.5)),
   ('ratchet', 'Drums|Ratchet', dict(force=45, brittle=100, shards=240, pieces=1, freeze=100, turn=31, steps=0, ring=0, spread=0, whole=60, out=1.5)),
   ('chipb', 'Drums|Cracked chip', dict(force=70, brittle=90, shards=65, pieces=8, freeze=0, steps=100, ring=35, ringt=0.15, glass=92, spread=90, whole=120, out=5)),
   ('roomb', 'Drums|One splinter in the hall', dict(force=85, brittle=25, shards=160, pieces=7, freeze=20, steps=25, ring=60, ringt=0.5, glass=86, fly=65, flyt=2.2, spread=100, whole=150, out=-1.5)),
   ('growlb', 'Bass|Bass with an edge', dict(force=100, brittle=60, shards=110, pieces=5, freeze=0, steps=45, ring=45, ringt=0.12, glass=60, spread=30, whole=55)),
   ('icebass', 'Bass|Ice on the bass', dict(force=0, brittle=90, shards=60, pieces=6, freeze=0, steps=0, ring=85, ringt=0.35, glass=76, whole=400, out=-9.5)),
   ('windowb', 'Voices and chords|A voice through a broken window', dict(force=12, brittle=100, shards=200, pieces=8, freeze=25, turn=60, steps=0, ring=85, ringt=1.3, glass=89, spread=100, whole=300, mix=80, out=-4)),
   ('chipsb', 'Voices and chords|Chords that chip', dict(force=15, brittle=70, shards=110, pieces=8, freeze=0, steps=85, ring=85, ringt=1.1, src='chords', glass=91, spread=100, whole=250, out=-5)),
   ('frozenb', 'Voices and chords|Frozen in key', dict(force=20, brittle=80, shards=240, pieces=3, freeze=100, turn=26, steps=0, ring=90, ringt=2, src='chords', glass=80, spread=100, whole=60, out=-6.5)),
   ('ruinb', 'Voices and chords|A ruin of glass', dict(force=100, brittle=100, shards=240, pieces=8, freeze=35, turn=20, steps=60, ring=85, ringt=2.4, glass=74, fly=25, flyt=2, spread=100, whole=150, out=-5)),
  ]),
 'serp': dict(
  name='Serpent', color='#5fd38a', group='Delay & space', start='climbecho',
  desc='A loop that eats its own tail: on every lap the sound gets a little warmer, darker, higher or dirtier. Any effect can stand inside it. From a living echo to a drone that never dies and never screams',
  p=[('len', 'Length', 1, 2000, 180, 'ms', 1), ('note', 'Note', 28, 96, 45, 'note', 0), ('glide', 'Glide', 0, 4000, 80, 'ms', 0), ('bite', 'Bite', 0, 110, 70, '%', 0),
     ('climb', 'Climb', -200, 200, 0, 'Hz', 0), ('step', 'Step', -12, 12, 0, 'st', 0), ('venom', 'Venom', 0, 100, 30, '%', 0), ('shade', 'Shade', 0, 100, 40, '%', 0), ('thin', 'Low cut', 10, 3000, 30, 'Hz', 1),
     ('wide', 'Width', 0, 100, 20, '%', 0), ('duck', 'Duck', 0, 100, 0, '%', 0), ('mix', 'Mix', 0, 100, 40, '%', 0), ('out', 'Loop level', -24, 24, 0, 'dB', 0)],
  sel=[('lap', 'Lap', [['free', 'Milliseconds'], ['note', 'A note'], ['1/32', '1/32'], ['1/16', '1/16'], ['1/8 triplet', '1/8 triplet'], ['1/8', '1/8'], ['1/8 dotted', '1/8 dotted'], ['1/4 triplet', '1/4 triplet'], ['1/4', '1/4'],
                       ['1/4 dotted', '1/4 dotted'], ['1/2', '1/2'], ['1/1', '1 bar']], 'free')] + key('chords') + [('gate', 'Only while played', [], False), ('hold', 'Hold', [], False)],
  lists=dict(ch=[]),
  tips=dict(KEYTIPS, len='How long one lap round the loop takes', note='The loop is as long as one swing of this note, so it rings on it. It goes to the closest note of the chord or key', glide='How long the loop takes to a new length. At 0 it jumps there without a click',
            bite='How much is left after every lap. At 100 % it goes round for ever, over that it grows until it is as loud as what you fed it', climb='Every lap moves all tones by so many Hz: the sound gets stranger as it climbs or falls',
            step='Every lap moves all tones by so many semitones: the sound stays in tune with itself', venom='Every lap bites into the wave: from warm to dirty', shade='Every lap gets darker', thin='Takes the lows out on every lap',
            wide='The right side runs a little later than the left', duck='The loop steps back while you play', mix='Dry or loop', out='How loud the loop is; the dry sound stays as it is',
            lap='What sets the length of a lap: milliseconds, a note length of the song, or a note it rings on', gate='The loop goes round only while the chord lane or the track plays a note', hold='Closes the mouth: nothing new goes in, and what is inside goes round for ever'),
  presets=[
   ('climbecho', 'Echoes|Climbing echo', dict(lap='1/8 dotted', bite=72, climb=14, venom=20, shade=28, thin=120, mix=45, out=-5.5)),
   ('falling', 'Echoes|Falling', dict(lap='1/4', bite=82, climb=-11, venom=30, shade=20, thin=60, mix=45, wide=50, out=-6.5)),
   ('worn', 'Echoes|A tape that wears out', dict(lap='1/4 dotted', bite=78, venom=45, shade=52, thin=160, mix=45, wide=30, ch=inside(('chorus', 'tape', {})), out=-3.5)),
   ('stairs', 'Echoes|Stairs in fifths', dict(lap='1/8', bite=66, step=7, venom=0, shade=30, thin=100, mix=45, wide=60, out=-5.5)),
   ('cellar', 'Echoes|Down to the cellar', dict(lap='1/4', bite=84, step=-5, venom=25, shade=0, thin=40, mix=50, wide=40, out=-6.5)),
   ('rooms', 'Echoes|Every lap a bigger room', dict(lap='1/2', bite=80, venom=0, shade=25, thin=150, mix=45, wide=40, ch=inside(('hall', 'concert', dict(mix=45))), out=-7)),
   ('crumbs', 'Echoes|Crumbs', dict(lap='1/8', bite=80, venom=10, shade=10, thin=200, mix=45, ch=inside(('crush', '8bit', dict(bits=5, post=9000))), out=-5.5)),
   ('drone', 'Drones|Drone', dict(len=64, bite=107, venom=50, shade=48, climb=0, thin=45, mix=70, wide=70, out=-6.5)),
   ('choir', 'Drones|Choir from one voice', dict(len=520, bite=101, venom=0, shade=16, thin=140, mix=65, wide=100, ch=inside(('chorus', 'choir', {}), ('hall', 'wide', dict(mix=40))), out=-7.5)),
   ('barber', 'Drones|It climbs and never arrives', dict(len=90, bite=99, climb=4, venom=15, shade=18, thin=80, mix=65, wide=80, ch=inside(('phaser', 'classic-slow-sweep', {})), out=-9)),
   ('frozen', 'Drones|One frozen lap', dict(lap='1/2', bite=106, venom=4, shade=6, thin=30, mix=60, wide=30, out=-9.5)),
   ('skin', 'Short loops|Metal skin', dict(len=7, bite=90, climb=5, venom=40, shade=14, mix=70, wide=60, out=-4)),
   ('tunnel', 'Short loops|Tunnel', dict(len=48, bite=90, step=-3, venom=10, shade=12, thin=220, mix=55, wide=100, out=-4.5)),
   ('spiral', 'Short loops|Hats in a spiral', dict(lap='1/32', bite=86, climb=95, venom=0, shade=0, thin=900, mix=55, wide=70, out=-0.5)),
   ('strings', 'In key|A string under everything', dict(lap='note', note=52, bite=98, venom=8, shade=24, mix=55, wide=40, glide=20, out=-7)),
   ('bassbite', 'In key|Bass that bites', dict(lap='note', note=36, bite=94, venom=75, shade=36, mix=55, glide=60, wide=10, out=-5.5)),
   ('singer', 'In key|The loop sings along', dict(lap='note', note=64, bite=100, venom=30, shade=30, climb=0, mix=60, glide=160, wide=80, ch=inside(('chorus', 'subtle', {})), out=-8.5)),
   ('siren', 'In key|Siren between the chords', dict(lap='note', note=57, bite=108, venom=60, shade=40, mix=60, glide=900, duck=60, wide=50, out=-3.5)),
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
