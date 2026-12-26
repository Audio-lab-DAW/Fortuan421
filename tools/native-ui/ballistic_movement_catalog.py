#!/usr/bin/env python3
"""Puts what Ballistic and Wavetable got on 25 Dec 2026 (docs/native-ui/devices.md, "Movement in Ballistic and Wavetable") into
native/app/devices/catalog.json: the LFOs' new shapes, tools and Tone, looping envelopes, the filter's Phaser, Crusher and Colour,
unison in steps of the key, Wavetable's Spread. The ranges and starting values are those of native/instruments/venom.cpp and
wtab.cpp; the names of shapes and tools those of native/engine/core/lfo_shop.h. Run from the repo root; running it again replaces
its own only.
   python3 tools/native-ui/ballistic_movement_catalog.py"""
import copy, json, pathlib, re

root = pathlib.Path(__file__).resolve().parents[2]
path = root / 'native/app/devices/catalog.json'
text = path.read_text(encoding='utf-8')
cat = json.loads(text)
inst = {d['type']: d for d in cat['inst']}
venom, wtab, starl = inst['venom'], inst['wtab'], inst['starl']

shop = (root / 'native/engine/core/lfo_shop.h').read_text(encoding='utf-8')
def names(what):
    part = shop.split('inline const Item* %s() {' % what)[1].split('return ')[0]
    return re.findall(r'\{"\w+", "([^"]+)", "', part)
shapes, tools = names('shapes'), names('tools')
assert len(shapes) == 5 and len(tools) == 11, (shapes, tools)

def dial(k, l, lo, hi, d, unit, t, log=0): return {'dial': True, 'k': k, 'l': l, 's': [lo, hi, d, unit, log], 't': t}
def pick(k, l, t, *opts): return {'chk': False, 'k': k, 'l': l, 'o': [[str(a), b] for a, b in opts], 'def': str(opts[0][0]), 't': t}
def check(k, l, t): return {'chk': True, 'k': k, 'l': l, 'o': [], 'def': '0', 't': t}

STEPS = 'How many notes of the song\'s key lie between two unison voices. 0: they play the same note, slightly off, as always. 2: every second note, so a chord'
WAY = 'Where the other voices go: around the note you play, above it or below it'
ways = [(0, 'Around'), (1, 'Up'), (2, 'Down')]
def notes(more):
    """where the notes come from, as the other devices that follow the song's key have it"""
    out = [copy.deepcopy(x) for x in starl['sel'] if x['k'] in ('src', 'root', 'scale', 'srcT')]
    for x in out:
        if x['k'] == 'src':
            x.update(l='Notes from', o=[['song', 'Song key'], ['chords', 'Chord lane'], ['scale', 'Own scale'], ['track', 'MIDI track']], t='Which notes the unison steps on. Only with %s above 0' % more)
            x['def'] = 'song'
    return out

p, sel = [], []
for n in '12':
    p += [dial('l%sta' % n, 'Amount %sa' % n, 0, 1, .5, 'x%', 'How much the first tool of LFO %s does' % n), dial('l%sua' % n, 'Amount %sb' % n, 0, 1, .5, 'x%', 'How much the second tool of LFO %s does' % n),
          dial('l%sd' % n, 'Form %s' % n, 0, 1, .5, 'x%', 'Ramp: slow or fast at first. Wander: how long it rests. Alternate: how big the small swing is. Euclid and Pulses: how many hits. The other shapes have no form'),
          dial('l%sq' % n, 'Tone rate %s' % n, 20, 200, 60 if n == '1' else 90, 'Hz', 'How fast the LFO runs as a tone', 1)]
    sel += [pick('l%st' % n, 'Tool %sa' % n, 'Changes the wave of LFO %s before it moves anything' % n, *enumerate(tools)), pick('l%su' % n, 'Tool %sb' % n, 'A second tool, after the first one', *enumerate(tools)),
            check('l%sh' % n, 'Tone %s' % n, 'LFO %s runs as fast as a tone, 20 to 200 times a second: it is no longer heard as a movement but as a colour of the sound' % n)]
LOOP = 'Once: as always. Loop: attack and decay again and again while the key is down. Loop to nothing: the same, and the decay always falls to silence'
sel += [pick('e%dm' % i, 'Env %d' % i, LOOP, (0, 'Once'), (1, 'Loop'), (2, 'Loop to nothing')) for i in (1, 2, 3, 4)]
divs = next(x for x in venom['sel'] if x['k'] == 'l1i')['o']
sel += [pick('elp', 'Every', 'When a looping envelope starts again: right after its attack and decay, or in the song\'s time', (0, 'Attack + decay'), *[(int(a) + 1, b) for a, b in divs])]
p += [dial('fcl', 'Colour', 0, 1, 0, 'x%', 'Comb: darker at every round. Formant: a smaller throat. Phaser: the notches move apart. Crusher: rounded off. The other filters have no colour')]
p += [dial('aks', 'A steps', 0, 7, 0, 'n', STEPS), dial('bks', 'B steps', 0, 7, 0, 'n', STEPS)]
sel += [pick('akd', 'A way', WAY, *ways), pick('bkd', 'B way', WAY, *ways)] + notes('A steps or B steps')

def put(d, ps, ss):
    a, b = {x['k'] for x in ps}, {x['k'] for x in ss}
    d['p'] = [x for x in d['p'] if x['k'] not in a] + ps
    d['sel'] = [x for x in d['sel'] if x['k'] not in b] + ss
def section(d, name, ps, ss):
    s = next(s for s in d['sec'] if s['name'] == name)
    s['p'] = [k for k in s['p'] if k not in ps] + ps
    s['sel'] = [k for k in s['sel'] if k not in ss] + ss

put(venom, p, sel)
section(venom, 'Oscillator A', ['aks'], ['akd']); section(venom, 'Oscillator B', ['bks'], ['bkd'])
section(venom, 'Voice', [], ['src', 'root', 'scale', 'srcT']); section(venom, 'Filter', ['fcl'], [])
section(venom, 'Env 1 (level) over Env 2 (filter)', [], ['e1m', 'e2m', 'elp']); section(venom, 'Env 3 over Env 4', [], ['e3m', 'e4m'])
for n in '12': section(venom, 'LFO ' + n, ['l%sta' % n, 'l%sua' % n, 'l%sd' % n, 'l%sq' % n], ['l%st' % n, 'l%su' % n, 'l%sh' % n])
for x in venom['sel']:
    if x['k'] in ('l1s', 'l2s'): x['o'] = x['o'][:8] + [[str(8 + i), s] for i, s in enumerate(shapes)]
    if x['k'] == 'ft': x['o'] = x['o'][:9] + [['9', 'Phaser'], ['10', 'Crusher']]
venom['desc'] = venom['desc'].replace('nine filters', 'eleven filters')

w = [dial('spos', 'Spread position', -100, 100, 0, '%', 'Each unison voice reads the table at its own place, spread round Position. With Voices above 1'),
     dial('scut', 'Spread cutoff', -100, 100, 0, '%', 'Each unison voice has its own filter, spread round Cutoff: at 100 % three octaves down and up. With Voices above 1'),
     dial('ust', 'Steps in key', 0, 7, 0, 'n', STEPS)]
ws = [pick('usd', 'Way', WAY, *ways)] + notes('Steps in key')
put(wtab, w, ws)
section(wtab, 'Main', [x['k'] for x in w], [x['k'] for x in ws])

path.write_text(json.dumps(cat, separators=(',', ':'), ensure_ascii=False) + ('\n' if text.endswith('\n') else ''), encoding='utf-8')
print('Ballistic: %d dials, %d choices; Wavetable: %d and %d' % (len(venom['p']), len(venom['sel']), len(wtab['p']), len(wtab['sel'])))
