#!/usr/bin/env python3
"""The group Time of the creative devices (25 Dec 2026): their entries in native/app/devices/catalog.json.

  python3 tools/native-lab/creative_time.py            puts them in, or brings them up to what stands here
  python3 tools/native-lab/creative_time.py --check    says what it would change, writes nothing

catalog.json is one line, so two branches that change it always conflict: take the other side's file and run this again
(before fx_preset_loudness.py). It touches only the devices named here. Each preset names every setting: what it leaves
out below comes from the device's own start values."""
import json, os, sys

PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'native', 'app', 'devices', 'catalog.json')


def choice(k, label, opts, default=None):
    c = {'chk': False, 'k': k, 'l': label, 'o': [[a, b] for a, b in opts]}
    if default is not None:
        c['def'] = default
    return c


def dial(k, label, lo, hi, default, unit, log=0):
    return {'dial': True, 'k': k, 'l': label, 's': [lo, hi, default, unit, log]}


def device(type, name, color, group, desc, p, sel, presets, start, more=None):
    base = {**(more or {}), **{q['k']: q['s'][2] for q in p}}   # more: what no dial shows (Punch Card's holes)
    base.update({c['k']: c.get('def', c['o'][0][0] if c['o'] else False) for c in sel})
    out = []
    for pid, title, diff in presets:
        odd = set(diff) - set(base)
        assert not odd, (type, pid, odd)
        out.append({'id': pid, 'name': title, 'v': {**base, **diff}})
    assert start in [q['id'] for q in out] and len({q['id'] for q in out}) == len(out)
    return {'color': color, 'desc': desc, 'group': group, 'kind': 'fx', 'midi': False, 'name': name, 'p': p, 'presets': out,
            'sec': None, 'sel': sel, 'tabs': None, 'type': type, 'viz': True, 'start': start}


# ------------------------------------------------------------------------------------------------ Abacus (dev_abac.h)
RODS = ['60 Hz', '130 Hz', '270 Hz', '550 Hz', '1.1 kHz', '2.2 kHz', '4.5 kHz', '9 kHz']


def beads(*b, **more):
    return {**{'b%d' % i: x for i, x in enumerate(b)}, **more}


ABACUS = device(
    'abac', 'Abacus', '#e8a04c', 'Delay & space',
    'Eight rods from bass to air: slide a bead up and only that part of the sound comes later, by exactly that many steps',
    [dial('b%d' % i, 'Bead ' + hz, 0, 7, 0, 'n') for i, hz in enumerate(RODS)]
    + [dial('slide', 'Lift', 0, 100, 100, '%'), dial('rep', 'Repeats', 0, 100, 0, '%'), dial('width', 'Width', 0, 100, 50, '%'), dial('mix', 'Mix', 0, 100, 100, '%')],
    [choice('step', 'One step', [('1/32', '1/32'), ('1/16', '1/16'), ('1/8', '1/8'), ('1/16T', '1/16 triplet'), ('1/8T', '1/8 triplet')], '1/16'),
     choice('split', 'Bands', [('even', 'Clean, 23 ms late'), ('quick', 'Live, no delay')], 'even')],
    [('shuffle', 'Grooves|Shuffled kit', beads(0, 0, 1, 2, 0, 3, 1, 2, rep=15)),
     ('hatslate', 'Grooves|Hats come late', beads(0, 0, 0, 0, 0, 1, 2, 3, step='1/32', rep=50, width=60)),
     ('offhats', 'Grooves|Hats on the other foot', beads(0, 0, 0, 0, 1, 1, 3, 3, step='1/8', rep=20, width=20)),
     ('stumble', 'Grooves|Stumbling machine', beads(0, 2, 5, 1, 3, 7, 6, 2, step='1/32', width=35)),
     ('snareback', 'Grooves|Snare steps back', beads(0, 0, 0, 1, 1, 2, 2, 2, rep=20, width=30)),
     ('trihats', 'Grooves|Hats in triplets', beads(0, 0, 0, 0, 1, 1, 2, 2, step='1/8T', rep=60, width=70)),
     ('waterfall', 'Waves|Waterfall', beads(0, 1, 2, 3, 4, 5, 6, 7, rep=30, width=80)),
     ('toprings', 'Echoes|Only the top repeats', beads(0, 0, 0, 0, 0, 3, 3, 3, rep=70, width=70)),
     ('bodyback', 'Echoes|The body answers soon', beads(0, 0, 2, 2, 1, 0, 0, 0, rep=45, width=40)),
     ('bloom', 'Voices and chords|Slow bloom', beads(0, 1, 1, 2, 3, 4, 5, 6, step='1/8', rep=45, width=90)),
     ('strum', 'Voices and chords|Strummed by the spectrum', beads(0, 1, 1, 2, 2, 3, 3, 4, step='1/16T', rep=0, width=70))],
    'shuffle')

# ------------------------------------------------------------------------------------------------ Colibri (dev_colib.h)
NOTES = [('1/32', '1/32'), ('1/16T', '1/16 triplet'), ('1/16', '1/16'), ('1/8T', '1/8 triplet'), ('1/8', '1/8'), ('1/4', '1/4')]

COLIBRI = device(
    'colib', 'Colibri', '#3ecf8e', 'Delay & space',
    'Hummingbirds hover over what you just played: each picks a tiny moment of the last two bars, repeats it in time, slower, as it is or an octave up, and flies on',
    [dial('birds', 'Birds', 1, 4, 2, 'n'), dial('oct', 'Octaves', 0, 100, 50, '%'), dial('rev', 'Backwards', 0, 100, 0, '%'),
     dial('seed', 'Flight', 1, 99, 1, 'n'), dial('lo', 'Low cut', 40, 1500, 90, 'Hz', log=1), dial('width', 'Width', 0, 100, 70, '%'), dial('mix', 'Mix', 0, 100, 45, '%')]
    + [dial('p%d' % i, 'Bird %d stays on' % i, 0, 32, 0, 'n') for i in (1, 2, 3, 4)],
    [choice('sip', 'Sip', NOTES, '1/16'),
     choice('stay', 'Stay', [('0.5', '1/2 beat'), ('1', '1 beat'), ('2', '2 beats'), ('4', '4 beats')], '2'),
     choice('how', 'Fly', [('all', 'Up and down'), ('up', 'Only up'), ('down', 'Only down')], 'all'),
     choice('when', 'Come', [('always', 'Always'), ('between', 'Between the notes'), ('gaps', 'When I stop')], 'always')],
    [('hover', 'Gardens|Hovering octaves', dict(birds=4, sip='1/4', stay='2', oct=100, width=100, seed=12, mix=65)),
     ('glitter', 'Gardens|Glitter above', dict(birds=3, sip='1/16', stay='2', oct=100, width=100, seed=7, mix=35)),
     ('one', 'One bird|Straight sixteenths', dict(birds=1, sip='1/16', stay='2', oct=0, width=0, mix=50)),
     ('hocket', 'Rhythms|Between the hits', dict(birds=2, sip='1/16', stay='1', oct=60, how='up', when='between', lo=200, seed=10, width=80, mix=50)),
     ('hocket2', 'Rhythms|High birds between the hits', dict(birds=4, sip='1/16', stay='0.5', oct=100, how='up', when='between', lo=350, seed=4, width=100, mix=55)),
     ('hover2', 'Rhythms|Hovering between the notes', dict(birds=4, sip='1/8', stay='2', oct=100, when='between', lo=220, seed=12, width=100, mix=52)),
     ('flock', 'Answers|A flock after the phrase', dict(birds=4, sip='1/16T', stay='0.5', oct=80, rev=30, width=100, when='gaps', seed=9, mix=50))],
    'hover')

# ------------------------------------------------------------------------------------------------ Bad Signal (dev_bsig.h)
def signal(squeeze=0, lost=0, jump=0, recep=100, **more):
    return dict(squeeze=squeeze, lost=lost, jump=jump, recep=recep, **more)


def crush(amount, clock, kind='stairs', **more):
    return signal(crush=amount, clock=clock, kind=kind, **more)


BADSIGNAL = device(
    'bsig', 'Bad Signal', '#f25fa2', 'Colour & distortion',
    'Every bad connection in one box: five sorts of bit crusher with dithering, a file squeezed too far, lost packets, a disc that jumps, a station that fades',
    [dial('crush', 'Crush', 0, 100, 0, '%'), dial('clock', 'Clock', 500, 24000, 8000, 'Hz', 1), dial('ride', 'Follow level', 0, 100, 50, '%'),
     dial('low', 'Clean below', 20, 1000, 150, 'Hz', 1), dial('hop', 'Clock jumps', 0, 100, 0, '%'), dial('flips', 'Wrong bits', 0, 100, 0, '%'),
     dial('squeeze', 'Squeeze', 0, 100, 60, '%'), dial('lost', 'Lost', 0, 100, 25, '%'), dial('jump', 'Jump', 0, 100, 20, '%'),
     dial('recep', 'Reception', 0, 100, 85, '%'), dial('seed', 'Luck', 1, 99, 1, 'n'), dial('hold', 'Hold still', 0, 64, 0, 'n'), dial('mix', 'Mix', 0, 100, 100, '%')],
    [choice('kind', 'Crusher', [('stairs', 'Few bits'), ('phone', 'Phone line'), ('cart', 'Game cartridge'), ('onebit', 'One bit'), ('wrong', 'Wrong code')], 'stairs'),
     choice('dith', 'Dither', [('plain', 'None'), ('noise', 'Noise'), ('up', 'Noise, pushed up'), ('pattern', 'Pattern')], 'plain'),
     choice('edge', 'Clock sound', [('soft', 'Soft'), ('steps', 'Bright steps'), ('fold', 'Folded')], 'steps'),
     choice('comes', 'Comes', [('always', 'Always'), ('hits', 'On hits'), ('after', 'After hits'), ('off', 'On off-beats'), ('luck', 'By luck, on 1/16')], 'always'),
     choice('when', 'Faults', [('free', 'Any time'), ('1/16', 'On 1/16'), ('1/8', 'On 1/8'), ('1/4', 'On the beat')], 'free'),
     choice('turn', 'Turn', [('disc', 'One turn of the disc'), ('1/8', '1/8'), ('1/16', '1/16'), ('1/32', '1/32')], 'disc')],
    # Marked good by Ilja and never to change: call. Not good: jumps, radio, holes in time, everything at once (25 Dec 2026).
    [('call', 'Calls|Video call', signal(58, 45)),
     ('pixels', 'Dither|Pixel dither', crush(81, 9000, dith='pattern', ride=75)),
     ('grain', 'Dither|Grain behind every hit', crush(82, 12000, dith='noise', ride=85, comes='after')),
     ('airgrain', 'Dither|Hiss pushed into the air', crush(62, 16000, dith='up', ride=80, edge='soft')),
     ('line', 'Machines|Long distance call', crush(100, 4200, 'phone', ride=70, low=350, edge='soft')),
     ('cart', 'Machines|Game cartridge', crush(92, 8000, 'cart', ride=35, low=120, edge='soft')),
     ('toy', 'Machines|Toy from a flea market', crush(100, 4500, 'phone', ride=95, low=180, edge='fold', dith='plain')),
     ('updown', 'One bit|Only up or down', crush(92, 2800, 'onebit', ride=95, low=140, comes='after')),
     ('velvet', 'One bit|Velvet fuzz', crush(100, 2500, 'onebit', ride=100, low=220)),
     ('code', 'Wrong code|Read in the wrong code', crush(82, 22000, 'wrong', ride=100, low=160, edge='soft')),
     ('bells', 'Wrong code|Folded into bells', crush(15, 1900, 'wrong', ride=70, low=350, edge='fold')),
     ('hops', 'In time|The clock jumps on sixteenths', crush(74, 3400, hop=100, ride=85, low=250)),
     ('snap', 'In time|Only the hits are crushed', crush(96, 7000, ride=60, comes='hits', low=120)),
     ('offs', 'In time|Crushed off-beats', crush(100, 2600, 'cart', ride=85, comes='off', low=180)),
     ('lucky', 'In time|A few sixteenths break', crush(86, 2700, ride=90, comes='luck', hop=60, low=180)),
     ('flips', 'In time|Bits that fall over', crush(12, 22000, flips=60, ride=100, low=200, edge='soft'))],
    'call')

# -------------------------------------------------------------------------------------------- Punch Card (dev_pcard.h)
B1, B2, B4, REV, HALF, UP, ROLL, MUTE = (1 << i for i in range(8))


def punch(at, **more):
    """at: {column 1 to 16, or several: its holes}"""
    card = [0] * 16
    for cols, holes in at.items():
        for q in cols if isinstance(cols, tuple) else (cols,):
            card[q - 1] |= holes
    return {'card': card, **more}


# Reverse that listens (upgrade U1): in Punch Card, Step FX and Tape Stop
HIT = dial('hit', 'Reverse from', -60, 0, -60, 'dB')
CURVE = choice('curve', 'Reverse', [('even', 'Even'), ('up', 'Gets faster'), ('down', 'Gets slower'), ('pull', 'Slow, fast, slow')], 'even')
PUNCHCARD = device(
    'pcard', 'Punch Card', '#ecd9ae', 'Delay & space',
    'An old computer card tells the tape head what to do: punch a hole for back, reverse, half speed, octave up, roll or silence; holes under each other add up',
    [dial('tears', 'Tears', 0, 100, 0, '%'), dial('slack', 'Slack', 1, 30, 5, 'ms'), dial('skip', 'Skipped', 0, 100, 0, '%'), dial('seed', 'Luck', 1, 99, 1, 'n'),
     HIT, dial('mix', 'Mix', 0, 100, 100, '%')],
    [choice('step', 'One column', [('1/16', '1/16'), ('1/8', '1/8'), ('1/8T', '1/8 triplet'), ('1/4', '1/4')], '1/8'),
     choice('roll', 'Roll', [('2', '2 times'), ('3', '3 times'), ('4', '4 times'), ('6', '6 times'), ('8', '8 times')], '4'),
     choice('row', 'Holes in a row', [('long', 'One long hole'), ('each', 'Each by itself')], 'long'),
     CURVE,
     choice('mode', 'Octave up', [('exact', 'In time, 65 ms late'), ('live', 'Live, never late')], 'exact')],
    # Marked good by Ilja and never to change: catch, skyroll, sparks, dice2. What they have in common: five or more places
    # spread unevenly over the bar, each a single sixteenth or a short roll, most of them an octave up; the groove and the bass
    # stay where they are. Not good: pairs of columns that repeat an eighth, and Reverse (25 Dec 2026).
    [('catch', 'Loops|The needle catches', punch({(4, 8, 12): B1, 15: B1, 16: B2}, step='1/16')),
     ('skyroll', 'Rolls|Roll up an octave', punch({7: ROLL, 8: ROLL | UP | B1, 15: ROLL, 16: ROLL | UP | B1}, roll='4', row='each')),
     ('sparks', 'Octaves|Sparks', punch({(3, 7, 10, 15): B1 | UP, 12: B2 | UP}, step='1/16')),
     ('pairs', 'Octaves|A spark, then a catch', punch({(3, 7, 11, 15): B1 | UP, (4, 8, 12): B1, 16: B2}, step='1/16')),
     ('pairs2', 'Octaves|A spark, a catch, a gap', punch({(3, 7, 11, 15): B1 | UP, (4, 12): B1, (8, 14): MUTE, 16: B2 | UP}, step='1/16')),
     ('rollair', 'Rolls|Rolls out of silence', punch({(6, 14): MUTE, (7, 15): ROLL, 8: ROLL | UP | B1, 16: ROLL | UP | B2}, roll='4', row='each')),
     ('dice6', 'By chance|Sparks and gaps by chance', punch({(2, 6, 9, 14): MUTE, (3, 7, 10, 15): B1 | UP, (4, 12): B1, 16: ROLL | UP | B1}, step='1/16', skip=40, roll='3', seed=5)),
     ('air', 'Silence|Sparks with air around them', punch({(2, 6, 9, 14): MUTE, (3, 7, 10, 15): B1 | UP, 12: B2 | UP}, step='1/16')),
     ('dice2', 'By chance|Never the same bar', punch({(3, 7, 10): B1 | UP, (4, 12, 16): B1, 8: ROLL, 14: B2 | UP, 15: ROLL | UP | B1}, step='1/16', skip=50, roll='3'))],
    'catch', more={'card': [0] * 16})

DEVICES = [ABACUS, COLIBRI, BADSIGNAL, PUNCHCARD]


def fxsteps(holes):
    """The 16 steps of Step FX from {step: (kind, amount)}: 1 Stutter, 2 Reverse, 3 Gate, 4 Crush."""
    return [{'a': holes[i][1], 't': holes[i][0]} if i in holes else {'a': .6, 't': 0} for i in range(1, 17)]


def stopsteps(on, **more):
    return {'an': 'post', 'auto': False, 'fx': 'rev', 'gs': 100, 'hold': False, 'lin': False, 'rate': '1/8', 'slen': '1/16', 'stop': 400, **more,
            'steps': [1 if i in on else 0 for i in range(1, 17)]}




# Echo Tape's eight heads (upgrade U3): place in % of the loop, level, tone, side
def heads(**h):
    """h1=(place, level, tone, side) ... : the heads on the tape; the others are lifted."""
    o = {}
    for i in range(1, 9):
        for k, x in zip(('hp', 'hl', 'ht', 'hs'), h.get('h%d' % i, (12.5 * i, 0, 0, 0))):
            o[k + str(i)] = x
    return o


TAPE = {'age': 0, 'blend': 40, 'dlink': 0, 'drag': 20, 'drate': 0.7, 'drive': 0, 'dshape': '', 'duck': 0, 'duckr': 300, 'fade': 30, 'glide': 0,
        'hfb': 'loop', 'highc': 9000, 'lean': 0, 'level': 0, 'lheat': 50, 'lowc': 150, 'mach': 'Reel', 'mode': 'Heads', 'note': '1/8', 'noteR': '1/8',
        'offset': 8, 'oheat': 0, 'patlen': 2, 'patpan': 'Alternate', 'patshape': 'Flat', 'pulse': 0, 'rep': 25, 'smear': 0, 'splace': 'After',
        'spread': 100, 'ssize': 50, 'swing': 0, 'sync': 'note', 'time': 350, 'timeR': 350, 'tone': 0, 'unlock': False, 'warm': 30, 'wtype': '',
        'xbias': 0, 'xfeed': 0}
ECHO = {'an': 'post', 'auto': False, 'diff': 0, 'duck': 0, 'feedback': 45, 'gs': 100, 'highcut': 20000, 'lin': False, 'lowcut': 20, 'mix': 45, 'part': 'band',
        'ping': False, 'sync': '1/8 dotted', 'time': .25}
HEADLEV = {3: 100, 6: 80, 8: 60}   # a new device and every old song: three heads down, on 3, 6 and 8
HEADS = ([dial('hp%d' % i, 'Head %d place' % i, 1, 100, 12.5 * i, '%') for i in range(1, 9)] + [dial('hl%d' % i, 'Head %d level' % i, 0, 100, HEADLEV.get(i, 0), '%') for i in range(1, 9)]
         + [dial('ht%d' % i, 'Head %d tone' % i, -100, 100, 0, '%') for i in range(1, 9)] + [dial('hs%d' % i, 'Head %d side' % i, -100, 100, 0, '%') for i in range(1, 9)])
# What this group adds to devices that were there before: (type, dials, choices, presets). The older presets get the new
# settings at rest, so they sound as before.
UPGRADES = [
    ('delay', [dial('blo', 'Band from', 20, 16000, 300, 'Hz', 1), dial('bhi', 'Band to', 40, 20000, 3400, 'Hz', 1), dial('blv', 'Band level', 0, 30, 12, 'dB')],
     [choice('part', 'Comes back', [('all', 'All of the sound'), ('band', 'Only a band of it')], 'all')], [
        ('w-words', 'Only a band|Only the words come back', {**ECHO, 'blo': 420, 'bhi': 3400, 'sync': '1/4', 'feedback': 36, 'mix': 32, 'duck': 35, 'blv': 0}),
        ('w-knock', 'Only a band|Knocking on wood', {**ECHO, 'blo': 480, 'bhi': 1100, 'sync': '1/8 triplet', 'feedback': 68, 'ping': True, 'mix': 65, 'blv': 9}),
        ('w-marimba', 'Only a band|A marimba answers', {**ECHO, 'blo': 620, 'bhi': 1600, 'sync': '1/8 dotted', 'feedback': 62, 'ping': True, 'mix': 65, 'blv': 10}),
        ('w-log', 'Only a band|Hollow log in triplets', {**ECHO, 'blo': 240, 'bhi': 620, 'sync': '1/4 triplet', 'feedback': 58, 'ping': True, 'mix': 65, 'blv': 6}),
        ('w-sticks', 'Only a band|Sticks roll away', {**ECHO, 'blo': 750, 'bhi': 2200, 'sync': '1/16', 'feedback': 76, 'ping': True, 'mix': 60, 'blv': 9}),
        ('w-dub', 'Only a band|Dub from the next room', {**ECHO, 'blo': 320, 'bhi': 1300, 'sync': '1/4 dotted', 'feedback': 64, 'mix': 55, 'duck': 25, 'blv': 4})]),
    ('ftsf', [HIT], [CURVE], []),
    ('tstop', [HIT], [CURVE], []),
    ('etape', HEADS, [choice('mode', 'Mode', [('One', 'One echo'), ('Two', 'Two sides'), ('Bounce', 'Bounce'), ('Pattern', 'Pattern'), ('Heads', 'Eight heads')], 'One'),
                      choice('hfb', 'Comes round', [('loop', 'The whole loop'), ('heads', 'What the heads play')], 'loop')], [
        ('h-gallop', 'Eight heads|Galloping behind the beat', {**TAPE, 'mach': 'Loop', 'patlen': 1, 'rep': 35, 'lowc': 220, **heads(
            h4=(50, 55, 25, -35), h6=(75, 100, 10, 35), h8=(100, 65, 0, 0))}),
        ('h-canter', 'Eight heads|Rolling triplets behind the beat', {**TAPE, 'mach': 'Loop', 'patlen': 1, 'rep': 35, 'lowc': 220, **heads(
            h3=(33.333, 55, 25, 40), h6=(66.667, 100, 10, -35), h8=(100, 60, 0, 0))}),
        ('h-skip', 'Eight heads|Skipping along', {**TAPE, 'mach': 'Loop', 'patlen': 2, 'rep': 30, 'lowc': 220, **heads(
            h2=(12.5, 60, 20, -45), h3=(37.5, 100, 10, 40), h5=(50, 55, 25, -30), h7=(87.5, 70, 0, 45))}),
        ('h-corridor', 'Eight heads|A corridor of tape', {**TAPE, 'patlen': 2, 'rep': 0, 'drag': 30, 'blend': 38, 'lowc': 250, **heads(
            h1=(3, 85, 5, -85), h2=(6.4, 85, 5, 85), h3=(10.3, 78, 5, -60), h4=(15.1, 70, 0, 65), h5=(20.8, 60, -5, -90), h6=(28, 50, -10, 90), h7=(36.6, 40, -20, -50), h8=(47, 32, -30, 50))}),
        ('h-tiles', 'Eight heads|A small room with tiles', {**TAPE, 'mach': 'Clean', 'patlen': 1, 'rep': 12, 'blend': 32, 'lowc': 320, 'highc': 16000, **heads(
            h1=(2.7, 90, 20, 80), h2=(5.1, 88, 20, -80), h3=(8.3, 78, 15, 55), h4=(12.9, 70, 15, -60), h5=(17.2, 60, 10, 90), h6=(23.9, 48, 5, -90), h7=(30.7, 38, 0, 40), h8=(39.4, 30, -10, -45))}),
        ('h-slaps', 'Eight heads|A small room of tape', {**TAPE, 'patlen': 1, 'rep': 0, 'drag': 30, 'blend': 35, 'lowc': 250, **heads(
            h1=(3.5, 90, 0, -80), h2=(6.2, 85, 5, 80), h3=(9.8, 75, 10, -55), h4=(14.6, 65, 10, 60), h5=(19.1, 55, 0, -90), h6=(26.3, 45, -10, 90), h7=(33.7, 35, -20, -40), h8=(43.1, 28, -30, 45))})]),
]


def upgrade(d, dials, choices, presets):
    """The device with the additions, each put where it was or at the end; run twice it changes nothing."""
    d = json.loads(json.dumps(d))
    for key, more in (('p', dials), ('sel', choices)):
        for q in more:
            i = next((i for i, o in enumerate(d[key]) if o['k'] == q['k']), None)
            d[key][i if i is not None else len(d[key]):(i + 1) if i is not None else len(d[key])] = [json.loads(json.dumps(q))]
    if d['type'] == 'etape':
        d['desc'] = 'Tape and analogue echo: seven machines, five ways of working, one of them with eight heads on one loop.'
        next(q for q in d['p'] if q['k'] == 'patlen')['l'] = 'Loop length'
    rest = {**{q['k']: q['s'][2] for q in dials}, **{q['k']: q['def'] for q in choices}}
    new = {i: {'id': i, 'name': n, 'v': dict(sorted(v.items()))} for i, n, v in presets}
    for i, p in enumerate(d['presets']):
        d['presets'][i] = new.pop(p['id']) if p['id'] in new else {**p, 'v': dict(sorted({**rest, **p['v']}.items()))}
    d['presets'] += new.values()
    return d


def main():
    check = '--check' in sys.argv
    text = open(PATH, encoding='utf-8').read()
    cat = json.loads(text)
    assert json.dumps(cat, separators=(',', ':'), ensure_ascii=False) == text, 'catalog.json is not in its plain one-line form'
    changed = []
    for d in DEVICES:
        i = next((i for i, q in enumerate(cat['fx']) if q['type'] == d['type']), None)
        if i is None:
            cat['fx'].append(d)
        elif cat['fx'][i] != d:
            cat['fx'][i] = d
        else:
            continue
        changed.append(d['name'])
    for type_, *more in UPGRADES:
        i = next(i for i, q in enumerate(cat['fx']) if q['type'] == type_)
        d = upgrade(cat['fx'][i], *more)
        if d != cat['fx'][i]:
            cat['fx'][i] = d
            changed.append(d['name'])
    print(('would change: ' if check else 'changed: ') + (', '.join(changed) or 'nothing'))
    if changed and not check:
        open(PATH, 'w', encoding='utf-8').write(json.dumps(cat, separators=(',', ':'), ensure_ascii=False))


if __name__ == '__main__':
    main()
