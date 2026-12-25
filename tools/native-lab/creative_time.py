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
     ('lilt2', 'Grooves|Triplet stairs', beads(0, 0, 1, 1, 2, 2, 3, 3, step='1/8T', rep=15, width=60)),
     ('waterfall', 'Waves|Waterfall', beads(0, 1, 2, 3, 4, 5, 6, 7, rep=30, width=80)),
     ('quickfall', 'Waves|Quick waterfall', beads(0, 0, 1, 2, 3, 4, 5, 6, step='1/32', rep=35, width=100)),
     ('airfirst', 'Waves|The air goes first', beads(0, 0, 5, 4, 3, 2, 1, 0, step='1/32', rep=10, width=60)),
     ('toprings', 'Echoes|Only the top repeats', beads(0, 0, 0, 0, 0, 3, 3, 3, rep=70, width=70)),
     ('bodyback', 'Echoes|The body answers soon', beads(0, 0, 2, 2, 1, 0, 0, 0, rep=45, width=40)),
     ('esses', 'Voices and chords|Consonants fly up', beads(0, 0, 0, 0, 2, 3, 4, 5, step='1/16T', rep=60, width=100)),
     ('bloom', 'Voices and chords|Slow bloom', beads(0, 1, 1, 2, 3, 4, 5, 6, step='1/8', rep=45, width=90)),
     ('strum', 'Voices and chords|Strummed by the spectrum', beads(0, 1, 1, 2, 2, 3, 3, 4, step='1/16T', rep=0, width=70)),
     ('strumecho', 'Voices and chords|Strummed, with an echo', beads(0, 0, 1, 1, 2, 2, 3, 3, rep=40, width=90)),
     ('livehats', 'For playing live|Hats come late, no delay', beads(0, 0, 0, 0, 0, 1, 2, 3, step='1/32', rep=50, width=60, split='quick'))],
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
    [('meadow', 'Gardens|Garden', dict(birds=3, sip='1/8', stay='2', oct=100, seed=2, lo=250, width=100, mix=50)),
     ('hover', 'Gardens|Hovering octaves', dict(birds=4, sip='1/4', stay='2', oct=100, width=100, seed=12, mix=65)),
     ('glitter', 'Gardens|Glitter above', dict(birds=3, sip='1/16', stay='2', oct=100, width=100, seed=7, mix=35)),
     ('glitter3', 'Gardens|Glitter in triplets', dict(birds=3, sip='1/16T', stay='1', oct=100, how='up', lo=400, width=100, seed=14, mix=45)),
     ('light', 'Gardens|Slow light', dict(birds=4, sip='1/4', stay='4', oct=100, how='up', lo=350, width=100, seed=21, mix=60)),
     ('one', 'One bird|Straight sixteenths', dict(birds=1, sip='1/16', stay='2', oct=0, width=0, mix=50)),
     ('one3', 'One bird|Straight triplets', dict(birds=1, sip='1/8T', stay='2', oct=0, width=0, seed=5, mix=50)),
     ('oneup', 'One bird|An octave up', dict(birds=1, sip='1/16', stay='1', oct=100, how='up', lo=200, width=0, seed=8, mix=50)),
     ('busy', 'Rhythms|Nervous', dict(birds=2, sip='1/32', stay='0.5', oct=70, how='up', lo=300, seed=3, width=100, mix=40)),
     ('alone', 'Rhythms|Mostly birds', dict(birds=4, sip='1/16', stay='2', oct=100, seed=2, width=100, mix=70)),
     ('hocket', 'Rhythms|Between the hits', dict(birds=2, sip='1/16', stay='1', oct=60, how='up', when='between', lo=200, seed=10, width=80, mix=50)),
     ('flock', 'Answers|A flock after the phrase', dict(birds=4, sip='1/16T', stay='0.5', oct=80, rev=30, width=100, when='gaps', seed=9, mix=50)),
     ('answer', 'Answers|The last note goes on', dict(birds=1, sip='1/16', stay='2', oct=0, width=0, when='between', seed=6, mix=50)),
     ('snares', 'Held flowers|Two and four, held', dict(birds=4, sip='1/16', stay='1', oct=60, how='up', p1=5, p2=13, p3=21, p4=29, lo=250, width=90, seed=2, mix=45))],
    'meadow')

# ------------------------------------------------------------------------------------------------ Bad Signal (dev_bsig.h)
def signal(squeeze=0, lost=0, jump=0, recep=100, **more):
    return dict(squeeze=squeeze, lost=lost, jump=jump, recep=recep, **more)


BADSIGNAL = device(
    'bsig', 'Bad Signal', '#f25fa2', 'Colour & distortion',
    'Every broken connection in one box: a file squeezed too far, lost packets on a call, a disc that jumps, a station that fades',
    [dial('squeeze', 'Squeeze', 0, 100, 60, '%'), dial('lost', 'Lost', 0, 100, 25, '%'), dial('jump', 'Jump', 0, 100, 20, '%'),
     dial('recep', 'Reception', 0, 100, 85, '%'), dial('seed', 'Luck', 1, 99, 1, 'n'), dial('hold', 'Hold still', 0, 64, 0, 'n'), dial('mix', 'Mix', 0, 100, 100, '%')],
    [choice('when', 'Faults', [('free', 'Any time'), ('1/16', 'On 1/16'), ('1/8', 'On 1/8'), ('1/4', 'On the beat')], 'free'),
     choice('turn', 'Turn', [('disc', 'One turn of the disc'), ('1/8', '1/8'), ('1/16', '1/16'), ('1/32', '1/32')], 'disc')],
    [('call', 'Calls|Video call', signal(58, 45)),
     ('badline', 'Calls|A worse line', signal(62, 58, seed=4)),
     ('room', 'Calls|Conference room', signal(52, 40, 0, 86, seed=7)),
     ('freeze', 'Calls|The picture freezes', signal(56, 30, 40, when='1/16', turn='1/16', seed=6)),
     ('copied', 'Files|Copied too often', signal(52, 18, seed=3)),
     ('skip16', 'Discs|Skips on the beat', signal(0, 0, 55, when='1/16', turn='1/16', seed=2)),
     ('skip32', 'Discs|Fast skip', signal(0, 0, 45, when='1/16', turn='1/32', seed=5)),
     ('groove', 'Discs|One groove back', signal(30, 0, 45, when='1/8', turn='1/8', seed=8)),
     ('kitchen2', 'Radio|Kitchen radio', signal(35, 0, 0, 62, seed=9)),
     ('drive', 'Radio|Night drive', signal(0, 0, 0, 38, seed=2)),
     ('packets', 'In the groove|Packets on sixteenths', signal(50, 55, when='1/16', hold=3)),
     ('stutter', 'In the groove|Stuttering call', signal(55, 25, 65, when='1/16', turn='1/32', hold=8)),
     ('all2', 'Everything|All at once', signal(58, 40, 35, 70, when='1/16', turn='1/16', seed=5)),
     ('worn2', 'Everything|A little worn', signal(45, 15, 0, 88, seed=2))],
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
     ('catchup', 'Loops|Catches, every other one higher', punch({(4, 12, 15): B1, (8, 14): B1 | UP, 16: B2 | UP}, step='1/16')),
     ('skyroll', 'Rolls|Roll up an octave', punch({7: ROLL, 8: ROLL | UP | B1, 15: ROLL, 16: ROLL | UP | B1}, roll='4', row='each')),
     ('skyroll2', 'Rolls|Rolls that answer higher', punch({4: ROLL | UP | B1, 7: ROLL, 8: ROLL | UP | B1, 11: B1 | UP, 12: ROLL | UP | B1, 15: ROLL, 16: ROLL | UP | B1}, roll='3', row='each')),
     ('speedup', 'Rolls|Faster and higher at the end', punch({(4, 8): B1 | UP, 12: B1, 13: ROLL, 14: ROLL | B1, 15: ROLL | UP | B2, 16: ROLL | UP | B1}, step='1/16', roll='2', row='each')),
     ('sparks', 'Octaves|Sparks', punch({(3, 7, 10, 15): B1 | UP, 12: B2 | UP}, step='1/16')),
     ('threes', 'Octaves|Sparks in threes', punch({(3, 6, 9, 12, 15): B1 | UP}, step='1/16')),
     ('pairs', 'Octaves|A spark, then a catch', punch({(3, 7, 11, 15): B1 | UP, (4, 8, 12): B1, 16: B2}, step='1/16')),
     ('stumble', 'Half speed|A short stumble', punch({(15, 16): HALF | UP | B2}, step='1/16')),
     ('air', 'Silence|Sparks with air around them', punch({(2, 6, 9, 14): MUTE, (3, 7, 10, 15): B1 | UP, 12: B2 | UP}, step='1/16')),
     ('dice2', 'By chance|Never the same bar', punch({(3, 7, 10): B1 | UP, (4, 12, 16): B1, 8: ROLL, 14: B2 | UP, 15: ROLL | UP | B1}, step='1/16', skip=50, roll='3')),
     ('dice3', 'By chance|Sparks by chance', punch({(3, 6, 7, 10, 11, 14): B1 | UP, (8, 16): ROLL | UP | B1}, step='1/16', skip=45, roll='2', seed=4)),
     ('dice4', 'By chance|Catches by chance', punch({(3, 6, 8, 11, 12, 15): B1, (4, 14): B2, 16: ROLL}, step='1/16', skip=40, roll='3', seed=7)),
     ('dice5', 'By chance|Rolls that come and go', punch({(4, 8, 12, 16): ROLL | B1, (3, 7, 10, 15): ROLL | UP | B1}, step='1/16', skip=55, roll='3', seed=2))],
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
        ('w-spray', 'Only a band|The hats spray left and right', {**ECHO, 'blo': 6000, 'bhi': 19000, 'sync': '1/16', 'feedback': 62, 'ping': True, 'mix': 70, 'blv': 20}),
        ('w-knock', 'Only a band|Knocking on wood', {**ECHO, 'blo': 480, 'bhi': 1100, 'sync': '1/8 triplet', 'feedback': 68, 'ping': True, 'mix': 65, 'blv': 9}),
        ('w-hall', 'Only a band|The snare flies into a hall', {**ECHO, 'blo': 1500, 'bhi': 5200, 'sync': '1/16', 'feedback': 78, 'diff': 100, 'ping': True, 'mix': 60, 'blv': 11}),
        ('w-wire', 'Only a band|Struck wires', {**ECHO, 'blo': 700, 'bhi': 9000, 'sync': 'free', 'time': .02, 'feedback': 90, 'mix': 50, 'blv': 4}),
        ('w-star', 'Only a band|One high note hangs in the air', {**ECHO, 'blo': 2350, 'bhi': 2800, 'sync': '1/16', 'feedback': 88, 'diff': 100, 'ping': True, 'mix': 60, 'blv': 16}),
        ('w-phone', 'Only a band|A telephone half a bar away', {**ECHO, 'blo': 700, 'bhi': 2300, 'sync': '1/2', 'feedback': 45, 'diff': 0, 'ping': True, 'mix': 80, 'blv': 11})]),
    ('ftsf', [HIT], [CURVE], [
        ('u1-pull', 'Reverse and gate|Catches, and a pull into the bar', {'div': '16', 'mix': 100, 'steps': fxsteps({4: (1, .1), 8: (2, 1), 12: (1, .1), 15: (1, .5), 16: (2, 1)}), 'hit': -60, 'curve': 'up'}),
        ('u1-echo', 'Reverse and gate|Loud hits turn, the rest catches', {'div': '16', 'mix': 100, 'steps': fxsteps({3: (2, 1), 4: (1, .1), 7: (2, 1), 10: (2, 1), 12: (1, .3), 15: (2, 1), 16: (1, .5)}), 'hit': -14, 'curve': 'down'})]),
    ('tstop', [HIT], [CURVE], [
        ('u1-loud', 'Reverse and stutter|Loud hits bounce off', stopsteps(range(2, 17, 2), rate='1/16', hit=-12, curve='down')),
        ('u1-suck', 'Reverse and stutter|Pulled into the beat', stopsteps((4, 8, 12, 16), rate='1/16', hit=-60, curve='up'))]),
    ('etape', HEADS, [choice('mode', 'Mode', [('One', 'One echo'), ('Two', 'Two sides'), ('Bounce', 'Bounce'), ('Pattern', 'Pattern'), ('Heads', 'Eight heads')], 'One'),
                      choice('hfb', 'Comes round', [('loop', 'The whole loop'), ('heads', 'What the heads play')], 'loop')], [
        ('h-332', 'Eight heads|Three, three, two', {**TAPE, **heads(h3=(37.5, 100, 0, -45), h6=(75, 80, 15, 45), h8=(100, 55, 30, 0))}),
        ('h-stair', 'Eight heads|From bass to air', {**TAPE, 'lowc': 60, 'highc': 16000, 'rep': 0, 'blend': 45, **heads(
            h1=(12.5, 80, -62, 0), h2=(25, 75, -45, -20), h3=(37.5, 70, -28, 25), h4=(50, 65, -10, -35), h5=(62.5, 60, 15, 45), h6=(75, 55, 35, -55), h7=(87.5, 50, 52, 65), h8=(100, 45, 68, -80))}),
        ('h-thin', 'Eight heads|Thin sparks, left and right', {**TAPE, 'highc': 18000, 'mach': 'Clean', 'rep': 30, 'patlen': 2, **heads(
            h2=(18.75, 70, 60, -90), h4=(43.75, 85, 70, 90), h5=(56.25, 60, 60, -70), h7=(81.25, 80, 75, 70), h8=(93.75, 45, 65, 0))}),
        ('h-gallop', 'Eight heads|Galloping behind the beat', {**TAPE, 'mach': 'Loop', 'patlen': 1, 'rep': 35, 'lowc': 220, **heads(
            h4=(50, 55, 25, -35), h6=(75, 100, 10, 35), h8=(100, 65, 0, 0))}),
        ('h-slaps', 'Eight heads|A small room of tape', {**TAPE, 'patlen': 1, 'rep': 0, 'drag': 30, 'blend': 35, 'lowc': 250, **heads(
            h1=(3.5, 90, 0, -80), h2=(6.2, 85, 5, 80), h3=(9.8, 75, 10, -55), h4=(14.6, 65, 10, 60), h5=(19.1, 55, 0, -90), h6=(26.3, 45, -10, 90), h7=(33.7, 35, -20, -40), h8=(43.1, 28, -30, 45))}),
        ('h-weave', 'Eight heads|The heads weave a carpet', {**TAPE, 'mach': 'Haze', 'hfb': 'heads', 'patlen': 4, 'rep': 80, 'smear': 30, 'splace': 'Loop', 'lowc': 300, 'highc': 7000, 'blend': 38, **heads(
            h1=(9.375, 60, 0, -60), h3=(28.125, 80, 20, 60), h5=(46.875, 70, 0, -85), h7=(71.875, 90, 30, 85), h8=(100, 60, 0, 0))})]),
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
