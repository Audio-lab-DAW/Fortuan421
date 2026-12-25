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


PUNCHCARD = device(
    'pcard', 'Punch Card', '#ecd9ae', 'Delay & space',
    'An old computer card tells the tape head what to do: punch a hole for back, reverse, half speed, octave up, roll or silence; holes under each other add up',
    [dial('tears', 'Tears', 0, 100, 0, '%'), dial('slack', 'Slack', 1, 30, 5, 'ms'), dial('skip', 'Skipped', 0, 100, 0, '%'), dial('seed', 'Luck', 1, 99, 1, 'n'),
     dial('hit', 'Reverse from', -60, 0, -60, 'dB'), dial('mix', 'Mix', 0, 100, 100, '%')],
    [choice('step', 'One column', [('1/16', '1/16'), ('1/8', '1/8'), ('1/8T', '1/8 triplet'), ('1/4', '1/4')], '1/8'),
     choice('roll', 'Roll', [('2', '2 times'), ('3', '3 times'), ('4', '4 times'), ('6', '6 times'), ('8', '8 times')], '4'),
     choice('row', 'Holes in a row', [('long', 'One long hole'), ('each', 'Each by itself')], 'long'),
     choice('curve', 'Reverse', [('even', 'Even'), ('up', 'Gets faster'), ('down', 'Gets slower'), ('pull', 'Slow, fast, slow')], 'even'),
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
    print(('would change: ' if check else 'changed: ') + (', '.join(changed) or 'nothing'))
    if changed and not check:
        open(PATH, 'w', encoding='utf-8').write(json.dumps(cat, separators=(',', ':'), ensure_ascii=False))


if __name__ == '__main__':
    main()
