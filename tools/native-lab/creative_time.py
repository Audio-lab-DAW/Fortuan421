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


def device(type, name, color, group, desc, p, sel, presets, start):
    base = {q['k']: q['s'][2] for q in p}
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
     ('halfclap', 'Grooves|Snare waits a beat', beads(0, 0, 4, 4, 4, 4, 0, 0, width=0)),
     ('lilt', 'Grooves|Triplet lilt', beads(0, 0, 1, 0, 2, 1, 2, 1, step='1/8T', rep=20, width=60)),
     ('stumble', 'Grooves|Stumbling machine', beads(0, 2, 5, 1, 3, 7, 6, 2, step='1/32', width=35)),
     ('waterfall', 'Waves|Waterfall', beads(0, 1, 2, 3, 4, 5, 6, 7, rep=30, width=80)),
     ('spray', 'Waves|Quick spray', beads(0, 0, 3, 6, 2, 5, 7, 4, step='1/32', rep=45, width=100)),
     ('lastbass', 'Waves|Air first, bass last', beads(7, 6, 5, 4, 3, 2, 1, 0, width=60)),
     ('twohands', 'Waves|Two hands', beads(0, 0, 4, 0, 4, 0, 4, 0, step='1/8', rep=35, width=100)),
     ('toprings', 'Echoes|Only the top repeats', beads(0, 0, 0, 0, 0, 3, 3, 3, rep=70, width=70)),
     ('bodyecho', 'Echoes|The body answers', beads(0, 0, 3, 3, 3, 0, 0, 0, step='1/8', rep=55, width=40)),
     ('ownpulse', 'Echoes|Every rod its own pulse', beads(0, 0, 3, 5, 2, 7, 4, 6, rep=65, width=100)),
     ('voicetail', 'Voices and chords|Consonants fly off', beads(0, 0, 0, 0, 0, 0, 2, 3, step='1/8', rep=60, width=90)),
     ('bloom', 'Voices and chords|Slow bloom', beads(0, 1, 1, 2, 3, 4, 5, 6, step='1/8', rep=45, width=90)),
     ('strum', 'Voices and chords|Strummed by the spectrum', beads(0, 1, 1, 2, 2, 3, 3, 4, step='1/16T', rep=0, width=70)),
     ('clean', 'Basics|All beads down', beads(0, 0, 0, 0, 0, 0, 0, 0)),
     ('live', 'Basics|Shuffled kit for playing live', beads(0, 0, 1, 2, 0, 3, 1, 2, rep=0, split='quick'))],
    'shuffle')

# ------------------------------------------------------------------------------------------------ Colibri (dev_colib.h)
NOTES = [('1/32', '1/32'), ('1/16T', '1/16 triplet'), ('1/16', '1/16'), ('1/8T', '1/8 triplet'), ('1/8', '1/8'), ('1/4', '1/4')]

COLIBRI = device(
    'colib', 'Colibri', '#3ecf8e', 'Delay & space',
    'Hummingbirds hover over what you just played: each picks a tiny moment of the last two bars, repeats it in time, slower, as it is or an octave up, and flies on',
    [dial('birds', 'Birds', 1, 4, 2, 'n'), dial('oct', 'Octaves', 0, 100, 50, '%'), dial('rev', 'Backwards', 0, 100, 0, '%'),
     dial('seed', 'Flight', 1, 99, 1, 'n'), dial('width', 'Width', 0, 100, 70, '%'), dial('mix', 'Mix', 0, 100, 45, '%')]
    + [dial('p%d' % i, 'Bird %d stays on' % i, 0, 32, 0, 'n') for i in (1, 2, 3, 4)],
    [choice('sip', 'Sip', NOTES, '1/16'),
     choice('stay', 'Stay', [('0.5', '1/2 beat'), ('1', '1 beat'), ('2', '2 beats'), ('4', '4 beats')], '2'),
     choice('when', 'Come', [('always', 'Always'), ('gaps', 'When I stop')], 'always')],
    [('garden', 'Gardens|Garden', dict(birds=3, stay='1', mix=50)),
     ('slow', 'Gardens|Slow drink', dict(birds=2, sip='1/4', stay='4', oct=100, width=90, mix=50)),
     ('moths', 'Gardens|Night moths', dict(birds=3, sip='1/8', stay='4', oct=60, rev=100, seed=4, mix=50)),
     ('nervous', 'Rhythms|Nervous', dict(birds=4, sip='1/32', stay='0.5', oct=40, seed=3, width=90, mix=50)),
     ('one', 'Rhythms|One bird, straight sixteenths', dict(birds=1, sip='1/16', stay='2', oct=0, width=0, mix=50)),
     ('wings', 'Rhythms|Triplet wings', dict(birds=2, sip='1/8T', stay='1', oct=30, seed=5, mix=50)),
     ('roll', 'Rhythms|Roll into the next beat', dict(birds=1, sip='1/32', stay='1', oct=0, seed=8, width=20, mix=60)),
     ('only', 'Rhythms|Only the birds', dict(birds=4, sip='1/16', stay='0.5', oct=30, seed=2, width=80, mix=100)),
     ('stop', 'Answers|They come when you stop', dict(birds=3, stay='1', when='gaps', mix=50)),
     ('last', 'Answers|The last note goes on', dict(birds=1, sip='1/8', stay='2', oct=0, width=30, when='gaps', seed=6, mix=50)),
     ('flock', 'Answers|A flock after the phrase', dict(birds=4, sip='1/16T', stay='0.5', oct=80, rev=30, width=100, when='gaps', seed=9, mix=50)),
     ('hover', 'Voices and pads|Hovering octaves', dict(birds=4, sip='1/4', stay='2', oct=100, width=100, seed=12, mix=65)),
     ('glitter', 'Voices and pads|Glitter above', dict(birds=3, sip='1/16', stay='2', oct=100, width=100, seed=7, mix=35)),
     ('back', 'Voices and pads|Backwards garden', dict(birds=3, sip='1/8', stay='1', oct=20, rev=100, seed=11, mix=55)),
     ('firstbeat', 'Held flowers|One stays on the first beat', dict(birds=2, sip='1/8', stay='1', oct=0, p1=1, mix=50)),
     ('corners', 'Held flowers|Four corners of two bars', dict(birds=4, sip='1/16', stay='1', oct=50, p1=1, p2=9, p3=17, p4=25, width=100, seed=2, mix=60))],
    'garden')

DEVICES = [ABACUS, COLIBRI]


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
