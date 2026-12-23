#!/usr/bin/env python3
"""Puts the note effects of 23 Dec 2026 (native/engine/core/dev_notefx2.h and dev_notefx3.h) into native/app/devices/catalog.json:
their dials, choices and presets. Run from the repo root; running it again replaces its own entries only.
   python3 tools/native-ui/note_fx_catalog.py"""
import json, pathlib

path = pathlib.Path(__file__).resolve().parents[2] / 'native/app/devices/catalog.json'
cat = json.loads(path.read_text(encoding='utf-8'))
COL = '#b583ff'

def dial(k, l, lo, hi, d, unit, log=0): return {'dial': True, 'k': k, 'l': l, 's': [lo, hi, d, unit, log]}
def pick(k, l, opts, d=None):
    c = {'chk': False, 'k': k, 'l': l, 'o': [[a, b] for a, b in opts]}
    if d is not None: c['def'] = d
    return c
def check(k, l, on=False):
    c = {'chk': True, 'k': k, 'l': l, 'o': []}
    if on: c['def'] = '1'
    return c
def names(*v): return [(x, x) for x in v]

TIMES = [('off', 'Off (ms)')] + names('1/32', '1/16', '1/8 triplet', '1/8', '1/8 dotted', '1/4 triplet', '1/4', '1/4 dotted', '1/2', '1 bar')
STEPS = [('off', 'Off (ms)')] + names('1/32', '1/16', '1/8 triplet', '1/8')
GRID = names('1/32', '1/16', '1/8 triplet', '1/8', '1/4 triplet', '1/4', '1/2', '1 bar')
RATES = names('1/32', '1/16', '1/16 dotted', '1/8 triplet', '1/8', '1/8 dotted', '1/4 triplet', '1/4', '1/2')
SCALES = [('off', 'No scale (off)'), ('project', 'Project key (follows the song)'), ('major', 'Major'), ('minor', 'Minor'), ('dorian', 'Dorian'), ('phrygian', 'Phrygian'),
          ('lydian', 'Lydian'), ('mixolydian', 'Mixolydian'), ('harmonic', 'Harmonic minor'), ('melodic', 'Melodic minor'), ('pentmaj', 'Pentatonic major'),
          ('pentmin', 'Pentatonic minor'), ('blues', 'Blues'), ('whole', 'Whole tone'), ('dim', 'Diminished'), ('phrygdom', 'Phrygian dominant'), ('hungarian', 'Hungarian minor')]
ROOTS = [(str(i), n) for i, n in enumerate(['C', 'C\u266f', 'D', 'D\u266f', 'E', 'F', 'F\u266f', 'G', 'G\u266f', 'A', 'A\u266f', 'B'])]

def device(type, name, desc, p, sel, presets, sec=None, tabs=None):
    base = {x['k']: x['s'][2] for x in p}
    for c in sel: base[c['k']] = (c.get('def') == '1') if c['chk'] else c.get('def', c['o'][0][0])
    out = []
    for pid, pname, v in presets:
        bad = set(v) - set(base)
        assert not bad, (type, pid, bad)
        out.append({'id': pid, 'name': pname, 'v': {**base, **v}})
    return {'color': COL, 'desc': desc, 'group': 'MIDI', 'kind': 'fx', 'midi': True, 'name': name, 'p': p, 'presets': out, 'sec': sec, 'sel': sel, 'tabs': tabs, 'type': type, 'viz': True}

SEQ0 = [0, 3, 7, 12, 15, 12, 7, 3]   # the Step Sequencer's first row: a minor chord up and down
def seq(**kw):   # a Step Sequencer preset: every step it does not name is the key itself at full level
    v = {'n%d' % i: 0 for i in range(1, 17)}; v.update({'v%d' % i: 100 for i in range(1, 17)}); v.update(kw); return v

NEW = [
    device('nrep', 'Note Repeats', 'A held note is played again and again: a roll, a burst that fades, or a Euclid rhythm',
           [dial('gate', 'Gate', 5, 100, 50, '%'), dial('decay', 'Vel decay', 0, 90, 0, '%'), dial('chance', 'Probability', 0, 100, 100, '%'), dial('count', 'Count', 0, 32, 0, 'n'),
            dial('steps', 'Steps', 1, 16, 8, 'n'), dial('fills', 'Hits', 0, 16, 5, 'n'), dial('rot', 'Rotate', 0, 15, 0, 'n')],
           [pick('rate', 'Rate', RATES, '1/16'), pick('pat', 'Pattern', [('all', 'Every step'), ('euclid', 'Euclid rhythm')])],
           [('roll16', 'Rolls|Roll 1/16', {}), ('roll32', 'Rolls|Roll 1/32', {'rate': '1/32', 'gate': 60}), ('trip', 'Rolls|Triplet roll', {'rate': '1/8 triplet', 'gate': 70}),
            ('flam', 'Bursts|Flam', {'rate': '1/32', 'count': 2, 'decay': 35}), ('burst3', 'Bursts|Burst of three', {'count': 3, 'decay': 30}),
            ('fade', 'Bursts|Fading echo', {'rate': '1/8', 'decay': 28, 'gate': 80}), ('ratchet', 'Bursts|Ratchet 4', {'rate': '1/32', 'count': 4, 'gate': 40}),
            ('e38', 'Euclid|3 of 8 (tresillo)', {'pat': 'euclid', 'steps': 8, 'fills': 3}), ('e58', 'Euclid|5 of 8 (cinquillo)', {'pat': 'euclid', 'steps': 8, 'fills': 5}),
            ('e716', 'Euclid|7 of 16', {'pat': 'euclid', 'steps': 16, 'fills': 7}), ('e516', 'Euclid|5 of 16, turned', {'pat': 'euclid', 'steps': 16, 'fills': 5, 'rot': 2}),
            ('loose', 'Chance|Loose hats', {'chance': 65, 'gate': 35})]),
    device('nstrum', 'Strum', 'Plays the notes of a chord one after the other, like fingers over strings',
           [dial('ms', 'Time', 0, 300, 30, 'ms'), dial('tilt', 'Tilt', -100, 100, 0, '%'), dial('grace', 'Catch', 0, 80, 0, 'ms')],
           [pick('dir', 'Direction', [('up', 'Up'), ('down', 'Down'), ('alt', 'Up, then down'), ('rand', 'By chance')]), pick('sync', 'Step', STEPS)],
           [('guitar', 'Strings|Guitar down-up', {'dir': 'alt', 'ms': 22, 'tilt': -20}), ('harp', 'Strings|Harp', {'ms': 70, 'tilt': 25}), ('slow', 'Strings|Slow rake', {'ms': 140}),
            ('fall', 'Strings|Falling', {'dir': 'down', 'ms': 45, 'tilt': -30}), ('s32', 'In time|1/32 up', {'sync': '1/32'}), ('s16', 'In time|1/16 to and fro', {'sync': '1/16', 'dir': 'alt'}),
            ('hands', 'Live|For played chords', {'grace': 25, 'ms': 35})]),
    device('nlatch', 'Latch', 'Notes go on sounding after the key: until the next ones come, or until the same key is pressed again',
           [], [pick('mode', 'Mode', [('hold', 'Hold until the next notes'), ('toggle', 'Each key on, then off')])],
           [('hold', 'Latch|Hold the chord', {}), ('toggle', 'Latch|Keys as switches', {'mode': 'toggle'})]),
    device('nlen', 'Note Length', 'Every note gets the same length, started by the press or by the release of the key',
           [dial('ms', 'Length', 5, 5000, 200, 'ms', 1), dial('vel', 'Fixed vel', 0, 127, 0, 'n')],
           [pick('sync', 'Note value', TIMES), pick('trig', 'Starts', [('press', 'At the press'), ('release', 'At the release')])],
           [('stab', 'Short|Stabs', {'ms': 90}), ('s16', 'Short|1/16 notes', {'sync': '1/16'}), ('pluck', 'Short|Plucked', {'ms': 40}), ('long', 'Long|Two-second pads', {'ms': 2000}),
            ('bar', 'Long|One bar', {'sync': '1 bar'}), ('rel', 'Release|Note at the release', {'trig': 'release', 'ms': 150}), ('even', 'Release|Even hits', {'ms': 120, 'vel': 100})]),
    device('nquant', 'Quantize', 'Notes played by hand wait for the next line of the grid, with swing. It never plays a note early',
           [dial('amt', 'Amount', 0, 100, 100, '%'), dial('swing', 'Swing', 0, 75, 0, '%'), dial('forg', 'Forgive', 0, 50, 10, '%')],
           [pick('grid', 'Grid', GRID, '1/16')],
           [('q16', 'Grid|Tight 1/16', {}), ('q8', 'Grid|Tight 1/8', {'grid': '1/8'}), ('half', 'Grid|Half way 1/16', {'amt': 50}), ('trip', 'Grid|Triplets', {'grid': '1/8 triplet'}),
            ('sw8', 'Swing|Swung 1/8', {'grid': '1/8', 'swing': 45}), ('sw16', 'Swing|Swung 1/16', {'swing': 35}), ('shuffle', 'Swing|Hard shuffle', {'swing': 66})]),
    device('nvel', 'Velocity', 'A curve for how hard the notes are played: louder, softer, in a range, only the hard ones',
           [dial('drive', 'Curve', -100, 100, 0, '%'), dial('lo', 'In low', 1, 127, 1, 'n'), dial('hi', 'In high', 1, 127, 127, 'n'), dial('olo', 'Out low', 1, 127, 1, 'n'),
            dial('ohi', 'Out high', 1, 127, 127, 'n'), dial('rnd', 'Random', 0, 64, 0, 'n')],
           [pick('mode', 'Outside', [('clip', 'Kept at the edge'), ('gate', 'Dropped')])],
           [('louder', 'Curve|Louder', {'drive': 45}), ('softer', 'Curve|Softer', {'drive': -45}), ('even', 'Range|Even playing', {'olo': 84, 'ohi': 112}), ('fixed', 'Range|All at 100', {'olo': 100, 'ohi': 100}),
            ('quiet', 'Range|Quiet half', {'ohi': 70}), ('hard', 'Gate|Only hard hits', {'lo': 96, 'mode': 'gate'}), ('soft', 'Gate|Only soft hits', {'hi': 70, 'mode': 'gate', 'ohi': 127, 'olo': 60}),
            ('alive', 'Random|A little alive', {'rnd': 12})]),
    device('nfilt', 'Note Filter', 'Only the notes of a key range and a velocity range pass, or only the others',
           [dial('lo', 'Low key', 0, 127, 0, 'n'), dial('hi', 'High key', 0, 127, 127, 'n'), dial('vlo', 'Low vel', 1, 127, 1, 'n'), dial('vhi', 'High vel', 1, 127, 127, 'n')],
           [pick('mode', 'Notes inside', [('keep', 'Pass'), ('remove', 'Are removed')])],
           [('bass', 'Keys|Left hand (below C3)', {'hi': 59}), ('treble', 'Keys|Right hand (from C3)', {'lo': 60}), ('mid', 'Keys|Middle two octaves', {'lo': 48, 'hi': 71}),
            ('nobass', 'Keys|No low notes', {'hi': 35, 'mode': 'remove'}), ('ghost', 'Velocity|Without ghost notes', {'vhi': 30, 'mode': 'remove'}), ('accents', 'Velocity|Accents only', {'vlo': 105})]),
    device('nmono', 'Mono', 'One note at a time: the last key, the lowest or the highest. Makes a bass line or a top line out of chords',
           [], [pick('prio', 'Plays', [('last', 'The last key'), ('low', 'The lowest key'), ('high', 'The highest key')]), check('back', 'Return', True)],
           [('lead', 'Mono|Lead (last key)', {}), ('bass', 'Mono|Bass line of the chords', {'prio': 'low'}), ('top', 'Mono|Top line of the chords', {'prio': 'high'}), ('noret', 'Mono|Last key, no return', {'back': False})]),
    device('nrand', 'Randomize', 'By chance a note moves a few steps up or down, kept in a scale or in the song\'s key',
           [dial('chance', 'Probability', 0, 100, 50, '%'), dial('range', 'Range', 1, 36, 12, 'n'), dial('seed', 'Seed', 1, 99, 1, 'n')],
           [pick('dir', 'Direction', [('both', 'Up and down'), ('up', 'Up'), ('down', 'Down')]), pick('scale', 'Scale', SCALES, 'project'), pick('root', 'Root', ROOTS)],
           [('wander', 'Melody|Wander in the key', {'chance': 40, 'range': 5}), ('oct', 'Melody|Octave jumps', {'chance': 35, 'range': 12, 'scale': 'off', 'dir': 'up'}),
            ('wide', 'Melody|Wide in the key', {'chance': 70, 'range': 14}), ('penta', 'Scale|Minor pentatonic', {'chance': 100, 'range': 9, 'scale': 'pentmin'}),
            ('blues', 'Scale|Blues', {'chance': 60, 'range': 7, 'scale': 'blues'}), ('free', 'Scale|No scale', {'chance': 50, 'range': 12, 'scale': 'off'}),
            ('down', 'Melody|Sometimes lower', {'chance': 30, 'range': 7, 'dir': 'down'})]),
    device('nacc', 'Accent', 'Makes notes softer or harder by where they stand in the beat or the bar, so a line gets a pulse',
           [dial('depth', 'Depth', 0, 100, 50, '%'), dial('width', 'Width', 5, 100, 25, '%'), dial('boost', 'Lift', 0, 100, 0, '%')],
           [pick('shape', 'Shape', [('down', 'On the beat'), ('off', 'Off the beat'), ('up', 'Rising'), ('fall', 'Falling'), ('wave', 'Wave')]), pick('cycle', 'Every', names('1/8', '1/4', '1/2', '1 bar', '2 bars'), '1/4')],
           [('beat', 'Pulse|On the beat', {}), ('off', 'Pulse|Off-beat', {'shape': 'off', 'depth': 60}), ('bar', 'Pulse|First of the bar', {'cycle': '1 bar', 'width': 10, 'depth': 40, 'boost': 40}),
            ('swell', 'Moving|Swell over a bar', {'shape': 'up', 'cycle': '1 bar', 'depth': 70}), ('fade', 'Moving|Fall over a bar', {'shape': 'fall', 'cycle': '1 bar', 'depth': 70}),
            ('wave2', 'Moving|Wave over two bars', {'shape': 'wave', 'cycle': '2 bars', 'depth': 60}), ('hats', 'Pulse|Hi-hat groove', {'cycle': '1/8', 'depth': 55, 'width': 40})]),
    device('ndelay', 'Note Delay', 'Every note comes later, by a time in ms or a note value',
           [dial('ms', 'Time', 0, 2000, 120, 'ms')], [pick('sync', 'Note value', TIMES)],
           [('late', 'Feel|Laid back', {'ms': 18}), ('push8', 'In time|An 1/8 later', {'sync': '1/8'}), ('push16', 'In time|A 1/16 later', {'sync': '1/16'}), ('dot', 'In time|Dotted 1/8 later', {'sync': '1/8 dotted'}),
            ('bar', 'In time|One bar later', {'sync': '1 bar'})]),
    # ---- part 2 (dev_notefx3.h)
    device('nharm', 'Harmonize', 'Every note moves to the nearest note of the chord in the chord lane, and can bring more chord notes along. Held notes follow the chords',
           [dial('vel', 'Added level', 0, 100, 80, '%')],
           [pick('snap', 'Moves to', [('near', 'The nearest chord note'), ('up', 'The next one up'), ('down', 'The next one down')]),
            pick('add', 'Adds', [('0', 'Nothing'), ('1', 'One chord note above'), ('2', 'Two chord notes above'), ('3', 'Three chord notes above')]), check('follow', 'Follow', True)],
           [('fit', 'Fit|Always in the chord', {}), ('pads', 'Chords|One key, whole chord', {'add': '2', 'vel': 85}), ('duo', 'Chords|Second voice above', {'add': '1', 'vel': 70}),
            ('wide', 'Chords|Four-note chord', {'add': '3', 'vel': 75}), ('upward', 'Fit|Always upward', {'snap': 'up'}), ('stay', 'Fit|Fit, but held notes stay', {'follow': False})]),
    device('nseq', 'Step Sequencer', 'A held key plays a row of up to 16 steps in time. Every step has a pitch, counted from the key, and a level. Level 0 is a rest',
           [dial('steps', 'Steps', 1, 16, 8, 'n'), dial('gate', 'Gate', 5, 200, 60, '%'), dial('swing', 'Swing', 0, 75, 0, '%')]
           + [dial('n%d' % i, 'Pitch %d' % i, -24, 24, SEQ0[i - 1] if i <= 8 else 0, 'st') for i in range(1, 17)] + [dial('v%d' % i, 'Level %d' % i, 0, 100, 100, '%') for i in range(1, 17)],
           [pick('rate', 'Rate', RATES, '1/16'), pick('dir', 'Order', [('fwd', 'Forward'), ('back', 'Backward'), ('pend', 'To and fro'), ('rand', 'By chance')]),
            pick('scale', 'Scale', SCALES, 'off'), pick('root', 'Root', ROOTS)],
           [('oct', 'Bass|Octave bass', seq(steps=8, n1=0, n2=0, n3=12, n4=0, n5=0, n6=12, n7=0, n8=12, v2=60, v5=70, v7=60)),
            ('roll', 'Bass|Rolling bass', seq(steps=4, v1=0, n2=0, n3=0, n4=0, gate=45)),
            ('acid', 'Bass|Acid line', seq(steps=16, n1=0, n2=0, n3=12, n4=0, n5=3, n6=0, n7=0, n8=10, n9=0, n10=12, n11=0, n12=0, n13=7, n14=0, n15=3, n16=12, v2=55, v4=0, v7=60, v11=0, v14=55, gate=50)),
            ('off', 'Bass|Off-beat bass', seq(steps=4, rate='1/8', v1=0, v3=0, n2=0, n4=0, gate=70)),
            ('minor', 'Melody|Minor chord up and down', {}),
            ('major', 'Melody|Major arp up', seq(steps=6, n1=0, n2=4, n3=7, n4=12, n5=7, n6=4, rate='1/8 triplet')),
            ('key', 'Melody|Steps in the song key', seq(steps=8, n1=0, n2=2, n3=4, n4=7, n5=5, n6=4, n7=2, n8=-1, scale='project')),
            ('trance', 'Melody|Trance gate', seq(steps=16, v3=0, v6=0, v8=0, v11=0, v14=0, gate=45)),
            ('fifth', 'Melody|Fifths, to and fro', seq(steps=5, n1=0, n2=7, n3=12, n4=19, n5=24, dir='pend', rate='1/8')),
            ('dice', 'Chance|Five notes by chance', seq(steps=5, n1=0, n2=3, n3=7, n4=10, n5=12, dir='rand', scale='pentmin')),
            ('swing', 'Chance|Swung octaves', seq(steps=4, n1=0, n2=12, n3=0, n4=12, v2=65, v4=65, swing=45, rate='1/8'))],
           sec=[{'name': 'Play', 'p': ['steps', 'gate', 'swing'], 'sel': ['rate', 'dir', 'scale', 'root']},
                {'name': 'Pitch 1 to 8', 'p': ['n%d' % i for i in range(1, 9)], 'sel': []}, {'name': 'Pitch 9 to 16', 'p': ['n%d' % i for i in range(9, 17)], 'sel': []},
                {'name': 'Level 1 to 8', 'p': ['v%d' % i for i in range(1, 9)], 'sel': []}, {'name': 'Level 9 to 16', 'p': ['v%d' % i for i in range(9, 17)], 'sel': []}],
           tabs=[{'name': 'Play', 'groups': [['Play']], 'tip': 'How fast, how many steps and in which order'},
                 {'name': 'Pitch', 'groups': [['Pitch 1 to 8']], 'tip': 'The pitch of steps 1 to 8, in semitones from the key'},
                 {'name': 'Pitch 9+', 'groups': [['Pitch 9 to 16']], 'tip': 'The pitch of steps 9 to 16'},
                 {'name': 'Level', 'groups': [['Level 1 to 8']], 'tip': 'How hard steps 1 to 8 play. 0 is a rest'},
                 {'name': 'Level 9+', 'groups': [['Level 9 to 16']], 'tip': 'How hard steps 9 to 16 play'}]),
    device('nbend', 'Bend', 'Every note starts bent and slides to its pitch, or glides in from the note before it. One bend for the whole instrument, so best on a single line',
           [dial('from', 'From', -24, 24, -2, 'st'), dial('ms', 'Time', 1, 4000, 80, 'ms', 1)],
           [pick('mode', 'Starts', [('fixed', 'From the set distance'), ('glide', 'From the note before')]), pick('when', 'On', [('all', 'Every note'), ('legato', 'Tied notes only')]),
            pick('curve', 'Curve', [('ease', 'Fast, then slow'), ('line', 'Straight')]), pick('sync', 'Note value', TIMES)],
           [('scoop', 'Bend|Scoop up', {}), ('fall', 'Bend|Fall into the note', {'from': 2, 'ms': 60}), ('dive', 'Bend|Octave rise', {'from': -12, 'ms': 220}), ('laser', 'Bend|Laser drop', {'from': 24, 'ms': 140}),
            ('kick', 'Bend|Kick thump', {'from': 12, 'ms': 35}), ('glide', 'Glide|Glide between notes', {'mode': 'glide', 'ms': 90}),
            ('leg', 'Glide|Glide on tied notes', {'mode': 'glide', 'when': 'legato', 'ms': 120}), ('slow', 'Glide|Slow slide, 1/8', {'mode': 'glide', 'sync': '1/8', 'curve': 'line'})]),
    device('nlfo', 'Note LFO', 'A wave that starts with the note and moves the pitch, the mod wheel or the pressure: a vibrato that comes in late, a wobble in time',
           [dial('depth', 'Depth', 0, 100, 50, '%'), dial('hz', 'Rate', 0.05, 30, 5.5, 'Hz', 1), dial('delay', 'Delay', 0, 3000, 0, 'ms'), dial('fade', 'Fade in', 0, 5000, 0, 'ms')],
           [pick('to', 'Moves', [('pitch', 'Pitch'), ('wheel', 'Mod wheel'), ('press', 'Pressure')]),
            pick('shape', 'Shape', [('sine', 'Sine'), ('tri', 'Triangle'), ('up', 'Ramp up'), ('down', 'Ramp down'), ('square', 'Square'), ('rand', 'Steps by chance')]),
            pick('sync', 'Note value', TIMES), pick('start', 'Starts', [('note', 'With the note'), ('free', 'With the song')])],
           [('late', 'Vibrato|Late vibrato', {'depth': 18, 'delay': 350, 'fade': 600}), ('soft', 'Vibrato|Soft vibrato', {'depth': 10, 'hz': 5}), ('wide', 'Vibrato|Wide and slow', {'depth': 45, 'hz': 3.2, 'fade': 300}),
            ('trill', 'Pitch|Trill', {'shape': 'square', 'depth': 50, 'hz': 9}), ('siren', 'Pitch|Siren', {'shape': 'tri', 'depth': 100, 'sync': '1/2'}),
            ('wob', 'Wheel|Wobble 1/8', {'to': 'wheel', 'sync': '1/8', 'depth': 100, 'start': 'free'}), ('swell', 'Wheel|Swell over a bar', {'to': 'wheel', 'shape': 'up', 'sync': '1 bar', 'depth': 100}),
            ('press', 'Pressure|Growing pressure', {'to': 'press', 'shape': 'up', 'sync': '1/2', 'depth': 80}), ('sh', 'Pressure|Steps by chance, 1/16', {'to': 'press', 'shape': 'rand', 'sync': '1/16', 'depth': 70, 'start': 'free'})]),
]

mine = {d['type'] for d in NEW}
fx = [d for d in cat['fx'] if d['type'] not in mine]
at = next(i for i, d in enumerate(fx) if d['type'] == 'mutil') + 1
cat['fx'] = fx[:at] + NEW + fx[at:]
path.write_text(json.dumps(cat, separators=(',', ':'), ensure_ascii=False), encoding='utf-8')
print(len(NEW), 'note effects,', sum(len(d['presets']) for d in NEW), 'presets')
