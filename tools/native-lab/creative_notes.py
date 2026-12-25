#!/usr/bin/env python3
"""Puts the note devices that play by themselves (25 Dec 2026, native/engine/core/dev_canon.h and dev_notefx5.h) into
native/app/devices/catalog.json: their dials, choices and presets. Running it again replaces its own entries only.
   python3 tools/native-lab/creative_notes.py"""
import copy
import json
import pathlib

path = pathlib.Path(__file__).resolve().parents[2] / 'native/app/devices/catalog.json'
COL = '#b583ff'


def dial(k, l, lo, hi, d, unit, log=0): return {'dial': True, 'k': k, 'l': l, 's': [lo, hi, d, unit, log]}
def pick(k, l, opts, d=None): return {'chk': False, 'k': k, 'l': l, 'o': [[a, b] for a, b in opts], **({'def': d} if d is not None else {})}
def check(k, l, on=False): return {'chk': True, 'k': k, 'l': l, 'o': [], **({'def': '1'} if on else {})}


ROOTS = [(str(i), n) for i, n in enumerate(['C', 'C\u266f', 'D', 'D\u266f', 'E', 'F', 'F\u266f', 'G', 'G\u266f', 'A', 'A\u266f', 'B'])]
SCALES = [(s, s[0].upper() + s[1:]) for s in ('major', 'minor', 'dorian', 'phrygian', 'lydian', 'mixolydian', 'harmonic minor', 'melodic minor', 'major pentatonic', 'minor pentatonic', 'blues', 'whole tone')]
# which notes a device may use: core/song_notes.h, model/scene.h songNotesFx
KEY = [pick('src', 'Notes from', [('song', 'Song key'), ('fit', 'Key and chords'), ('bass', 'Key and chords, for a bass'), ('scale', 'Own scale'), ('chords', 'Chord lane'), ('track', 'MIDI track'), ('off', 'Any note')]),
       pick('root', 'Root', ROOTS), pick('scale', 'Scale', SCALES), pick('srcT', 'Track', [('', 'Pick a track')])]


LED = [pick('src', KEY[0]['l'], KEY[0]['o'], 'fit')] + KEY[1:]   # for a device whose first sound follows the chords


def device(type, name, desc, p, sel, presets, lists=None):
    """lists: the drawn parts (cells, a map) a preset has when it does not bring its own"""
    base = {**{x['k']: x['s'][2] for x in p}, **(lists or {})}
    for c in sel: base[c['k']] = (c.get('def') == '1') if c['chk'] else c.get('def', c['o'][0][0])
    out = []
    for pid, pname, v in presets:
        bad = set(v) - set(base)
        assert not bad, (type, pid, bad)
        for c in sel:
            assert c['chk'] or c['k'] not in v or v[c['k']] in [o[0] for o in c['o']], (type, pid, c['k'])
        out.append({'id': pid, 'name': pname, 'v': {**base, **v}})
    assert len({x['id'] for x in out}) == len(out) and len({json.dumps(x['v'], sort_keys=True) for x in out}) == len(out), type
    # a new one starts with the settings of the first preset. Not "acc": a song from before it existed has none, and the dial must say so
    p, sel, first = copy.deepcopy(p), copy.deepcopy(sel), out[0]['v']
    for x in p:
        if x['k'] != 'acc': x['s'][2] = first[x['k']]
    for c in sel:
        if c['chk']: c.pop('def', None); c.update({'def': '1'} if first[c['k']] else {})
        elif first[c['k']] != c['o'][0][0] or 'def' in c: c['def'] = first[c['k']]
    return {'color': COL, 'desc': desc, 'group': 'MIDI', 'kind': 'fx', 'midi': True, 'name': name, 'p': p, 'presets': out, 'start': out[0]['id'], 'sec': None, 'sel': sel, 'tabs': None, 'type': type, 'viz': True}


# ---------------------------------------------------------------------------------------------- Canon
SPEEDS = [('1/4', '1/4 x'), ('1/3', '1/3 x'), ('1/2', '1/2 x'), ('2/3', '2/3 x'), ('3/4', '3/4 x'), ('1', 'As written'), ('5/4', '5/4 x'), ('4/3', '4/3 x'), ('3/2', '3/2 x'), ('2', '2 x'), ('3', '3 x'), ('4', '4 x')]
DIRS = [('fwd', 'Forward'), ('back', 'Backward'), ('pend', 'To and fro')]
WAITS = [('off', 'At once')] + [(x, 'After ' + x) for x in ('1/16', '1/8', '1/8 dotted', '1/4', '1/4 dotted', '1/2', '1 bar', '2 bars', '4 bars')]


def head(i, up=0, lv=80):
    return [dial(f'up{i}', 'Height', -36, 36, up, 'st'), dial(f'lv{i}', 'Level', 0, 100, lv, '%')], [
        check(f'on{i}', f'Head {i}', i == 2), pick(f'sp{i}', 'Speed', SPEEDS, '1/2' if i == 2 else '1'), pick(f'dir{i}', 'Direction', DIRS), pick(f'wait{i}', 'Starts', WAITS), check(f'mir{i}', 'Upside down')]


def heads(*hs, **kw):
    """a preset: each head is (speed, height, level, direction, start, upside down); what it leaves out is off"""
    v = {}
    for i, h in enumerate(hs, 2):
        sp, up, lv, d, w, m = (list(h) + [80, 'fwd', 'off', False][len(h) - 2:])
        v.update({f'on{i}': True, f'sp{i}': sp, f'up{i}': up, f'lv{i}': lv, f'dir{i}': d, f'wait{i}': w, f'mir{i}': m})
    for i in range(len(hs) + 2, 5): v[f'on{i}'] = False
    v.update(kw)
    return v


H = [head(2, -12), head(3, 7), head(4, 12, 60)]
CANON = device(
    'ncan', 'Canon', 'Up to four heads read one melody at once, each at its own speed, direction and height. Two bars become a piece with several voices',
    [dial('gate', 'Note length', 10, 200, 100, '%'), dial('drift', 'Drift', 0, 4, 0, '%'), dial('keep', 'Repeats', 1, 16, 2, 'n')] + [x for h in H for x in h[0]],
    [check('thru', 'Play the melody', True), pick('from', 'Melody from', [('own', 'This track'), ('track', 'Another track')]), pick('srcM', 'Melody track', [('', 'Pick a track')]),
     pick('phrase', 'Phrase', [('clip', 'Whole clip'), ('1 bar', 'First bar'), ('2 bars', 'First 2 bars'), ('4 bars', 'First 4 bars')])] + KEY + [x for h in H for x in h[1]],
    [('bass', 'Voices|Slow bass under it', heads(('1/2', -12))),
     ('bach', 'Voices|Small Bach', heads(('1/2', -12, 85), ('1', 7, 60, 'fwd', '1 bar'), ('2', 12, 45, 'back'))),
     ('round2', 'Rounds|Round, a bar later', heads(('1', 0, 80, 'fwd', '1 bar'))),
     ('round4', 'Rounds|Round for four', heads(('1', 12, 75, 'fwd', '1 bar'), ('1', 0, 70, 'fwd', '2 bars'), ('1', -12, 80, 'fwd', '4 bars'))),
     ('close', 'Rounds|Close behind, 1/8', heads(('1', 12, 55, 'fwd', '1/8'))),
     ('dot', 'Rounds|Dotted chase', heads(('1', 7, 60, 'fwd', '1/8 dotted'), ('1', 12, 45, 'fwd', '1/4 dotted'))),
     ('sing', 'Voices|Sings along in thirds', heads(('1', 4, 65), src='fit')),
     ('low', 'Voices|Half a bar later, an octave down', heads(('1', -12, 80, 'fwd', '1/2'), src='fit', gate=80)),
     ('choir', 'Voices|Three voices, one hand', heads(('1', -5, 65), ('1', -12, 80), src='fit', gate=85)),
     ('phase', 'Drift|Two pianos drifting', heads(('1', 0, 95), drift=1)),
     ('phase3', 'Drift|Slow drift of three', heads(('1', 0, 80), ('1', 12, 60), drift=0.4, gate=70)),
     ('sparkle', 'Rhythm|Twice as fast, up high', heads(('2', 12, 45), ('1/2', -12, 80), src='fit', gate=55)),
     ('clock', 'Rhythm|Clockwork', heads(('2', 12, 55), ('3', 19, 40), ('1/2', -12, 85), gate=45)),
     ('arp', 'Rhythm|Four times as fast', heads(('4', 12, 50), gate=60)),
     ('third', 'Voices|A third, and an octave close behind', heads(('1', 4, 60), ('1', 12, 45, 'fwd', '1/8'), src='fit', gate=70)),
     ('swing', 'Space|To and fro over the bass', heads(('1/2', 12, 55, 'pend'), ('1/4', -12, 85)))])


# ---------------------------------------------------------------------------------------------- what the makers of notes share
PLAY = pick('play', 'Plays', [('song', 'With the song'), ('keys', 'While a key is held')])
RATE = pick('rate', 'Rate', [(x, x) for x in ('1/32', '1/16', '1/16 dotted', '1/8 triplet', '1/8', '1/8 dotted', '1/4', '1/2')], '1/16')
def common(gate=80, hi=400): return [dial('gate', 'Note length', 5, hi, gate, '%'), dial('vel', 'Level', 1, 100, 80, '%'), dial('oct', 'Octave', -3, 3, 0, 'n')]
ACC = dial('acc', 'Accents', 0, 100, 0, '%')
SWING = dial('swing', 'Swing', 0, 75, 0, '%')
def seed(d=1): return dial('seed', 'Other dice', 1, 999, d, 'n')


# ---------------------------------------------------------------------------------------------- Colony
def cells(text):
    """a drawing: rows from the highest to the lowest that is named, the last one is row 0; # = a cell"""
    rows = text.strip('\n').split('\n')[::-1]
    return [sum(1 << y for y, r in enumerate(rows) if x < len(r) and r[x] == '#') for x in range(16)]


GLIDER = cells("""
.#..............
..#.........##..
###.........##..
................
.........#......
........##......
.........##.....""")
STAR = cells("""
.......#........
.......#........
.......#........
................
...###...###....
................
.......#........
.......#........
.......#........""")
BELLS = cells("""
............##..
............#...
......#.........
.......#........
.......#........
......#.........
..##............
..##............""")
GROUND = cells("""
................
###.....###.....
................
................
....##......##..
....##......##..""")
WALK = cells("""
#...#...#...#...
#...#...#...#...
#...#...#...#...
................
..#.....#.......""")
RPENT = cells("""
................
.......##.......
......##........
.......#........
................
................""")
LADDER = cells("""
............###.
.........###....
......###.......
...###..........
###.............""")
CLOCK = cells("""
..#.............
#.#.....##......
.#.#.....##.....
.#......#.......
................""")
SHIP = cells("""
.#..#...........
#...............
#...#.......##..
####........##..
................
................""")
# small shapes that keep their form or swing between two: what they play comes back as a loop
TWO = cells("""
................
..........#.....
..#.......#.....
..#.......#.....
..#.............
................
......###.......
................
................""")
FAR = cells("""
................
.........##.....
.........##.....
................
..##............
..##.........#..
.............#..
.............#..""")
HOUSE = cells("""
................
...#......#.....
................
#..#..#...#.....
................
#..#..#...#.....
#.....#.........""")
FLOOR = cells("""
......#...#...#.
................
..#...........#.
#.....#...#.....
................
................
................""")
RIPPLE = cells("""
................
......##........
......##........
............##..
............##..
...##...........
...##...........
................
##.......##.....
##.......##.....""")
KNOCK = cells("""
................
..............##
..............##
................
...##...........
...##...##......
........##......
................""")
CLIMB = cells("""
................
................
................
................
................
................
###.............
..#.............
.#..............""")
SKANK = cells("""
................
..........#...#.
..#...#.........
..........#...#.
..#...#.........
..........#...#.
..#...#.........
................
................""")
BOUNCE = cells("""
................
..#.......#.....
................
................
.............#..
......##........
#.......#.......
................
................""")
SPARKS = cells("""
..........#.....
..........#.....
..#.......#.....
..#...........#.
..#...........#.
..............#.
.....###........
................""")
OLD = {'src': 'song', 'by': '2'}   # the presets Ilja kept on 25 Dec 2026 play the notes they were kept for
COLONY = device(
    'colny', 'Colony', 'You draw a few cells on a grid of notes. They live, multiply and die by the Game of Life, and the living ones play',
    [dial('voices', 'Notes at once', 1, 6, 2, 'n'), dial('fade', 'Old cells', 0, 100, 50, '%'), dial('len', 'Steps', 1, 16, 16, 'n')] + common(50) + [SWING, ACC],
    [pick('life', 'Life', [('off', 'Asleep'), ('slow', 'Slow'), ('norm', 'Normal'), ('fast', 'Fast')], 'slow'),
     pick('ret', 'Back to the drawing', [('1', 'Every round'), ('2', 'After 2 rounds'), ('4', 'After 4 rounds'), ('8', 'After 8 rounds'), ('16', 'After 16 rounds'), ('never', 'Never')], '4'),
     RATE, pick('dir', 'Direction', [('fwd', 'Forward'), ('back', 'Backward'), ('pend', 'To and fro'), ('rand', 'By chance')]),
     pick('by', 'Rows are', [('0', 'Five notes that fit'), ('1', 'Steps of the scale'), ('2', 'Thirds'), ('3', 'Fourths')], '0'), check('tie', 'Join neighbours'), PLAY] + LED,
    [('ripple', 'Start|Ripples, always the same way', {'voices': 1, 'gate': 40, 'fade': 0, 'acc': 60}),
     ('far', 'Calm|Bells, far apart', {'cells': FAR, 'rate': '1/8', 'oct': 1, 'gate': 120, 'voices': 1, 'ret': '4', 'vel': 60}),
     ('high', 'Calm|Knocking, high up', {'cells': KNOCK, 'oct': 1, 'voices': 1, 'gate': 35, 'fade': 30, 'acc': 50, 'vel': 65}),
     ('climb', 'Calm|A lone glider', {'cells': CLIMB, 'rate': '1/8', 'oct': 1, 'len': 8, 'life': 'norm', 'gate': 70, 'voices': 1, 'ret': '8', 'vel': 70}),
     ('bass', 'Rhythm|Bass colony', {'cells': GROUND, 'oct': -2, 'voices': 1, 'by': '1', 'ret': '2', 'gate': 60, 'src': 'song'}),
     ('house', 'Rhythm|House chords', {'cells': HOUSE, 'life': 'off', 'voices': 3, 'gate': 55, 'acc': 30}),
     ('skank', 'Rhythm|Chords between the beats', {'cells': SKANK, 'life': 'off', 'voices': 3, 'gate': 40, 'acc': 20}),
     ('bounce', 'Rhythm|Bass that bounces', {'cells': BOUNCE, 'life': 'off', 'oct': -2, 'voices': 1, 'gate': 55, 'acc': 40, 'src': 'bass'}),
     ('seven', 'Rhythm|Seven steps against four', {'cells': GLIDER, 'len': 7, 'voices': 2, 'ret': '8', 'gate': 50, **OLD, 'by': '1'}),
     ('riot', 'Wild|Five cells, a whole city', {'cells': RPENT, 'life': 'norm', 'ret': 'never', 'voices': 3, 'gate': 60, **OLD}),
     ('sparks', 'Wild|Sparks', {'cells': SPARKS, 'oct': 1, 'voices': 1, 'gate': 35, 'vel': 55, 'ret': '4'}),
     ('floor', 'Rhythm|Bass that sits still', {'cells': FLOOR, 'life': 'off', 'oct': -2, 'voices': 1, 'gate': 70, 'acc': 40, 'src': 'bass'}),
     ('trip', 'Wild|Round trip', {'cells': TWO, 'dir': 'pend', 'len': 12, 'voices': 1, 'gate': 45, 'ret': '4'})],
    {'cells': RIPPLE})

# ---------------------------------------------------------------------------------------------- Habit
NO_PINS = [0] * 16
HABIT = device(
    'nhab', 'Habit', 'A ring of notes made by chance. One dial says how much it holds on to them, from always new to locked for good',
    [dial('habit', 'Habit', 0, 100, 80, '%'), dial('steps', 'Steps', 2, 16, 8, 'n'), dial('range', 'Range', 1, 14, 5, 'n'), dial('rests', 'Rests', 0, 100, 20, '%'), dial('long', 'Long notes', 0, 100, 0, '%')] + common(70) + [SWING, seed()],
    [RATE, PLAY] + KEY,
    [('learn', 'Learning|Nearly learned', {}),
     ('sixteen', 'Learning|Sixteen steps, slowly', {'steps': 16, 'habit': 90, 'rests': 30, 'seed': 21}),
     ('house', 'Bass|Bass in the pocket', {'habit': 100, 'steps': 16, 'range': 3, 'rests': 50, 'oct': -2, 'gate': 60, 'seed': 136, 'src': 'bass'}),
     ('fives', 'Learning|Five steps, and it breathes', {'steps': 5, 'habit': 90, 'range': 3, 'rests': 25, 'gate': 50, 'seed': 8, 'src': 'fit'}),
     ('acid', 'Bass|Acid that forgets', {'steps': 16, 'habit': 85, 'range': 5, 'rests': 25, 'long': 35, 'oct': -2, 'gate': 75, 'seed': 33}),
     ('sub', 'Bass|Few low notes', {'rate': '1/8', 'habit': 92, 'range': 3, 'rests': 40, 'oct': -2, 'gate': 90, 'seed': 5}),
     ('root', 'Bass|The first one never changes', {'steps': 16, 'habit': 60, 'range': 5, 'rests': 35, 'oct': -2, 'gate': 60, 'seed': 14, 'pins': [200] + [0] * 7 + [200] + [0] * 7}),
     ('loop', 'Locked|One loop, led by the chords', {'habit': 100, 'steps': 16, 'range': 4, 'rests': 40, 'gate': 55, 'seed': 42, 'src': 'fit'}),
     ('left', 'Bass|For the left hand', {'habit': 100, 'steps': 16, 'range': 5, 'rests': 45, 'oct': -1, 'gate': 45, 'seed': 71, 'src': 'bass'}),
     ('new', 'Always new|Never the same', {'habit': 0, 'steps': 16, 'range': 10, 'rests': 40}),
     ('bells', 'Locked|Small bells', {'habit': 100, 'steps': 8, 'rate': '1/8', 'range': 4, 'rests': 30, 'oct': 1, 'gate': 90, 'vel': 60, 'seed': 11, 'src': 'fit'}),
     ('pad', 'Calm|Slow melody', {'rate': '1/4', 'habit': 70, 'range': 6, 'rests': 15, 'gate': 180, 'long': 40, 'seed': 9}),
     ('hook', 'Locked|A hook in sixteenths', {'habit': 100, 'steps': 16, 'range': 5, 'rests': 45, 'gate': 45, 'seed': 153, 'src': 'fit'})],
    {'pins': NO_PINS})

# ---------------------------------------------------------------------------------------------- Metro
def net(st, *lines):
    """stations (x, y, height), then each line as the stations it passes"""
    return {'stations': [v for s in st for v in s], 'lines': [v for i, l in enumerate(lines) for a, b in zip(l, l[1:]) for v in (a, b, i)]}


CITY = net([(.08, .25, 4), (.33, .14, 5), (.62, .16, 7), (.9, .34, 9), (.82, .82, 6), (.5, .54, 2), (.22, .84, 0), (.55, .9, 1)], (0, 1, 2, 3, 4), (0, 6, 5, 2), (6, 7, 4, 5, 1))
CIRCLE = net([(.5, .08, 0), (.84, .22, 2), (.95, .55, 4), (.72, .9, 7), (.28, .9, 9), (.05, .55, 7), (.16, .22, 4)], (0, 1, 2, 3, 4, 5, 6, 0))
CROSS = net([(.05, .5, 0), (.28, .5, 4), (.5, .5, 7), (.72, .5, 4), (.95, .5, 2), (.5, .05, 11), (.5, .95, -3)], (0, 1, 2, 3, 4), (5, 2, 6))
SMALL = net([(.3, .3, 0), (.64, .3, 4), (.47, .8, 7)], (0, 1, 2, 0))
LOW = net([(.1, .3, 0), (.36, .3, 0), (.62, .3, 3), (.88, .3, 4), (.36, .82, -3), (.62, .82, 7)], (0, 1, 2, 3), (1, 4, 5, 2))
EIGHT = net([(.06, .5, 0), (.27, .1, 4), (.5, .5, 7), (.27, .9, 2), (.73, .1, 9), (.94, .5, 11), (.73, .9, 6)], (0, 1, 2, 3, 0), (2, 4, 5, 6, 2))
METRO = device(
    'nmet', 'Metro', 'You draw a map instead of a pattern. Every station is a note, the way between two is the time, and trains ride it for you',
    [dial('trains', 'Trains', 1, 4, 2, 'n'), dial('chg', 'Changes', 0, 100, 40, '%')] + common(80) + [SWING, ACC, seed()],
    [RATE, pick('again', 'All back to the start', [('1', 'Every bar'), ('2', 'Every 2 bars'), ('4', 'Every 4 bars'), ('8', 'Every 8 bars'), ('16', 'Every 16 bars'), ('never', 'Never')], '4'),
     pick('spread', 'Trains play', [('0', 'The same height'), ('1', 'Every other an octave up'), ('2', 'An octave apart')]),
     check('l1', 'Red line', True), check('l2', 'Blue line', True), check('l3', 'Yellow line', True), check('l4', 'Green line', True), PLAY] + KEY,
    [('one', 'City|One train, one tune', {'trains': 1, 'chg': 0, 'again': '1', 'gate': 50, 'acc': 40, 'src': 'fit'}),
     ('two', 'City|Two trains, one tune', {'trains': 2, 'chg': 0, 'spread': '1', 'gate': 45, 'again': '1', 'src': 'fit'}),
     ('last', 'City|Last train', {'trains': 1, 'rate': '1/8', 'chg': 50, 'gate': 150, 'again': '8', 'vel': 65}),
     ('under', 'Low|Under the city', {'trains': 1, 'oct': -2, 'chg': 0, 'again': '1', 'gate': 45, 'acc': 40, 'seed': 2, 'l1': False, 'src': 'bass'}),
     ('ring', 'Circle|Circle line', {**CIRCLE, 'trains': 1, 'chg': 0, 'gate': 90}),
     ('ring3', 'Circle|Three on the circle', {**CIRCLE, 'trains': 3, 'chg': 0, 'spread': '1', 'again': '8', 'gate': 60}),
     ('three', 'Circle|Three stations', {**SMALL, 'trains': 2, 'chg': 0, 'again': '2', 'gate': 60}),
     ('loops', 'Circle|Round the eight', {**EIGHT, 'trains': 1, 'chg': 0, 'again': '2', 'gate': 50, 'acc': 40, 'src': 'fit'}),
     ('cross', 'Crossing|Crossroads', {**CROSS, 'trains': 2, 'chg': 50, 'gate': 60}),
     ('cross4', 'Crossing|Four at one crossing', {**CROSS, 'trains': 4, 'chg': 70, 'spread': '1', 'gate': 40, 'swing': 35}),
     ('bass', 'Low|Bass line, two ways', {**LOW, 'trains': 1, 'oct': -2, 'chg': 55, 'again': '2', 'gate': 65}),
     ('steady', 'Low|Steady bass, led by the chords', {**LOW, 'trains': 1, 'oct': -2, 'chg': 0, 'again': '1', 'gate': 50, 'src': 'fit'}),
     ('night', 'Low|Night bus, never the same', {**EIGHT, 'trains': 3, 'spread': '2', 'chg': 65, 'again': 'never', 'gate': 180, 'rate': '1/8', 'vel': 55})],
    CITY)

# ---------------------------------------------------------------------------------------------- Fireflies
FLIES = device(
    'nffl', 'Fireflies', 'A loose crowd that finds one rhythm. Every firefly blinks at its own speed and every blink is a hit, until they hear each other',
    [dial('tog', 'Together', 0, 100, 85, '%'), dial('diff', 'Difference', 0, 100, 40, '%'), dial('num', 'Fireflies', 2, 16, 8, 'n')] + common(80) + [seed()],
    [pick('rate', 'Speed', [(x, 'Once a ' + n) for x, n in (('1 bar', 'bar'), ('1/2', 'half note'), ('1/4', 'beat'), ('1/4 triplet', 'quarter triplet'), ('1/8', 'eighth'), ('1/8 triplet', 'eighth triplet'), ('1/16', 'sixteenth'))], '1/4'),
     pick('kit', 'Sound', [('drums', 'A drum kit'), ('notes', 'Notes of the key')]), pick('place', 'Their rhythm', [('beat', 'Each its own place in the beat'), ('back', 'A beat: kick, then snare'), ('one', 'All at once')]), PLAY] + KEY,
    [('band', 'Together|A small band', {}),
     ('beat', 'A beat|Kick, snare, hats', {'tog': 100, 'num': 7, 'place': 'back', 'rate': '1/2'}),
     ('simple', 'A beat|Only three of them', {'tog': 100, 'num': 4, 'place': 'back', 'rate': '1/2'}),
     ('busy', 'A beat|A busy drummer', {'tog': 100, 'num': 13, 'place': 'back', 'rate': '1/2'}),
     ('live', 'A beat|The same, played by hand', {'tog': 90, 'num': 10, 'diff': 35, 'place': 'back', 'rate': '1/2'}),
     ('heavy', 'A beat|Slow and heavy', {'tog': 100, 'num': 7, 'place': 'back', 'rate': '1 bar'}),
     ('heavy2', 'A beat|Slow, with more hats', {'tog': 100, 'num': 13, 'place': 'back', 'rate': '1 bar'}),
     ('bass', 'Notes|A bass from four of them', {'kit': 'notes', 'tog': 100, 'num': 4, 'rate': '1/2', 'place': 'back', 'oct': -1, 'gate': 30, 'src': 'bass'}),
     ('claps', 'Together|One big hit', {'tog': 88, 'num': 16, 'diff': 50, 'place': 'one', 'rate': '1/2'}),
     ('chimes', 'Notes|Wind chimes', {'kit': 'notes', 'tog': 5, 'diff': 100, 'num': 9, 'oct': 1, 'rate': '1/2', 'gate': 200, 'vel': 60}),
     ('chord', 'Notes|A rolling chord', {'kit': 'notes', 'tog': 100, 'num': 8, 'rate': '1/2', 'place': 'back', 'gate': 30, 'src': 'fit'}),
     ('arp', 'Notes|Loose arpeggio', {'kit': 'notes', 'tog': 72, 'num': 8, 'rate': '1/4', 'diff': 70, 'gate': 50})])

# ---------------------------------------------------------------------------------------------- Answer
ANSWER = device(
    'nans', 'Answer', 'A partner to jam with: you play a bar, it answers the next one, close to your phrase or freer. It can answer another track too',
    [dial('free', 'Freedom', 0, 100, 40, '%'), dial('more', 'Fewer / more notes', -100, 100, 0, '%'), dial('up', 'Height', -36, 36, 0, 'st'), dial('gate', 'Note length', 5, 200, 80, '%'), dial('vel', 'Level', 1, 100, 80, '%'), seed()],
    [pick('turn', 'A turn is', [('1/2', 'Half a bar'), ('1 bar', '1 bar'), ('2 bars', '2 bars'), ('4 bars', '4 bars')], '1 bar'), pick('when', 'It answers', [('turns', 'In turns'), ('pause', 'When I pause')]),
     pick('from', 'Listens to', [('own', 'This track'), ('track', 'Another track')]), pick('srcM', 'Melody track', [('', 'Pick a track')]), check('thru', 'Play what I play', True)] + KEY,
    [('chime', 'Close|Echo that knows the chord', {'free': 0, 'up': 12, 'vel': 60, 'turn': '1/2', 'gate': 60, 'src': 'fit'}),
     ('low', 'Close|Deep voice', {'free': 20, 'up': -12, 'more': -30, 'gate': 100}),
     ('bass', 'Close|The bass answers', {'free': 25, 'up': -24, 'more': -60, 'turn': '1/2', 'gate': 100, 'src': 'fit'}),
     ('nod', 'Free|A short nod', {'free': 40, 'more': -70, 'gate': 45, 'up': 12, 'vel': 65, 'src': 'fit'}),
     ('steps', 'Free|Little steps between', {'free': 0, 'up': 12, 'more': 75, 'vel': 60, 'turn': '1/2', 'gate': 45, 'src': 'fit'}),
     ('bass1', 'Close|The bass takes a bar', {'free': 20, 'up': -24, 'more': -45, 'gate': 90, 'src': 'bass'}),
     ('chatter', 'Quick|Chatterbox', {'free': 60, 'turn': '1/2', 'more': 100, 'gate': 50, 'seed': 5}),
     ('twohigh', 'Live|Two bars each, up high', {'free': 25, 'up': 12, 'vel': 60, 'turn': '2 bars', 'more': -45, 'gate': 60, 'seed': 5, 'src': 'fit'}),
     ('two', 'Live|Two bars each', {'free': 35, 'turn': '2 bars', 'more': -35, 'seed': 3, 'src': 'fit'})])

NEW = [CANON, COLONY, HABIT, METRO, FLIES, ANSWER]

if __name__ == '__main__':
    cat = json.loads(path.read_text(encoding='utf-8'))
    mine = {d['type'] for d in NEW}
    fx = [d for d in cat['fx'] if d['type'] not in mine]
    at = next(i for i, d in enumerate(fx) if d['type'] == 'nlfo') + 1
    cat['fx'] = fx[:at] + NEW + fx[at:]
    path.write_text(json.dumps(cat, separators=(',', ':'), ensure_ascii=False), encoding='utf-8')
    print(len(NEW), 'note devices,', sum(len(d['presets']) for d in NEW), 'presets')
