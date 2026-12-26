#!/usr/bin/env python3
"""The Grid's presets with Rosetta's sound engines (26 Dec 2026), one for each of the eleven modules, in native/app/devices/inst_presets.json.

  python3 tools/native-lab/grid_sounds.py            writes them (as often as you like: also after a merge)
  python3 tools/native-lab/grid_sounds.py --check    says whether the file holds them

The Output's levels are set by ear of the meter: tools/native-lab/meldo_render.cpp with the type grid, against the median of the group."""
import json, os, sys

FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'native', 'app', 'devices', 'inst_presets.json')
WIDE = {'adsr': 6, 'vca': 2, 'mix': 2, 'out': 3, 'atten': 3, 'slew': 3, 'verb': 4, 'delay': 4, 'chorus': 4, 'ad': 4, 'pan': 3, 'comb': 4, 'drive': 4}


def patch(pid, chain, moves):
    """chain: the way of the sound, left to right [(type, dials)]; moves: under it [(type, dials, target in the chain, its socket, how much or None)]"""
    mods, cables, x = [], [], 0
    def add(t, p, at, y):
        i = '%s%02d' % (pid[:4], len(mods)); mods.append({'id': i, 'type': t, 'x': at, 'y': y, 'p': p}); return i
    def plug(a, b, bi): cables.append({'a': a, 'ao': 0, 'b': b, 'bi': bi})
    way = []
    for t, p in chain:
        way.append(add(t, p, x, 0)); x += WIDE.get(t, 5) + 1
    for a, b in zip(way, way[1:]): plug(a, b, 0)
    x, made = 0, {}
    for t, p, to, bi, much in moves:
        key = json.dumps([t, p], sort_keys=True)
        if key not in made: made[key] = add(t, p, x, 4); x += WIDE.get(t, 5) + 1
        src = made[key]
        if much is not None: a = add('atten', {'amt': much}, x, 4); x += 4; plug(src, a, 0); src = a
        plug(src, way[to], bi)
    return {'g': {'mods': mods, 'cables': cables, 'v': 3}, 'gain': .6}


def s(x, y, semi=0): return {'x': x, 'y': y, 'semi': semi}
def adsr(a, d, sus, r): return {'a': a, 'd': d, 's': sus, 'r': r}
def lad(cut, res, mod): return {'cut': cut, 'res': res, 'mod': mod}
def verb(size, mix): return {'size': size, 'mix': mix}
def lfo(rate, wave='sine'): return {'rate': rate, 'wave': wave}
def out(lvl): return ('out', {'lvl': lvl})


P = [
    ('beeskey', 'Bees over the key', 'Pad', patch('beeskey', [('swarm', s(45, 62)), ('ladder', lad(1900, 1.2, 30)), ('vca', {}), ('chorus', {'rate': .35, 'depth': 45, 'mix': 35}), ('verb', verb(3.4, 34)), out(.2)],
        [('adsr', adsr(.7, 1.2, .8, 1.4), 2, 1, None), ('lfo', lfo(.11), 0, 0, .3), ('lfo', lfo(.17, 'triangle'), 1, 1, .4)])),
    ('dustfilm', 'Old film dust', 'Pad', patch('dustfilm', [('dust', s(52, 46)), ('ladder', lad(1500, 1.5, 35)), ('vca', {}), ('verb', verb(4.2, 45)), out(.2)],
        [('adsr', adsr(.5, .9, .85, 1.8), 2, 1, None), ('lfo', lfo(.09), 0, 0, .25)])),
    ('stormlow', 'Storm in the cellar', 'Bass', patch('stormlow', [('kick', s(9, 42, -12)), ('ladder', lad(700, 2, 55)), ('drive', {'drive': 22}), ('vca', {}), out(.72)],
        [('adsr', adsr(.003, .28, .35, .12), 3, 1, None), ('ad', {'a': .002, 'd': .22}, 1, 1, None), ('ad', {'a': .002, 'd': .22}, 0, 1, .3)])),
    ('coinrun', 'Coin run', 'Lead', patch('coinrun', [('arcade', s(66, 52)), ('filt', {'type': 'lowpass', 'cut': 5200, 'res': .7, 'mod': 0}), ('vca', {}), ('delay', {'time': .25, 'fb': 34}), out(.3)],
        [('adsr', adsr(.003, .3, .7, .12), 2, 1, None)])),
    ('tinyreed', 'Tiny reed', 'Lead', patch('tinyreed', [('reed', s(46, 34)), ('vca', {}), ('delay', {'time': .19, 'fb': 28}), ('verb', verb(1.6, 22)), out(.36)],
        [('adsr', adsr(.03, .3, .75, .18), 1, 1, None), ('lfo', lfo(4.6), 0, 0, .06), ('ad', {'a': .002, 'd': .18}, 0, 0, .22)])),
    ('dialtone', 'Dial-up pluck', 'Pluck', patch('dialtone', [('modem', s(30, 34)), ('ladder', lad(900, 3, 70)), ('vca', {}), ('delay', {'time': .375, 'fb': 36}), out(.36)],
        [('ad', {'a': .002, 'd': .3}, 2, 1, None), ('ad', {'a': .002, 'd': .16}, 1, 1, None), ('vel', {}, 0, 0, .2)])),
    ('paperpl', 'Paper flags', 'Pluck', patch('paperpl', [('papel', s(35, 38)), ('ladder', lad(1300, 1.8, 60)), ('vca', {}), ('verb', verb(2, 26)), out(.42)],
        [('ad', {'a': .002, 'd': .42}, 2, 1, None), ('ad', {'a': .002, 'd': .2}, 1, 1, None), ('ad', {'a': .002, 'd': .2}, 0, 0, .35)])),
    ('glassbend', 'Bent glass keys', 'Keys', patch('glassbend', [('bend', s(16, 50)), ('vca', {}), ('chorus', {'rate': .5, 'depth': 30, 'mix': 30}), ('verb', verb(1.8, 20)), out(.5)],
        [('ad', {'a': .002, 'd': 1.1}, 1, 1, None), ('ad', {'a': .002, 'd': .35}, 0, 0, .24), ('vel', {}, 0, 0, None)])),
    ('onefinger', 'One finger chords', 'Keys', patch('onefinger', [('chord', s(38, 30)), ('ladder', lad(1400, 1.2, 45)), ('vca', {}), ('chorus', {'rate': .6, 'depth': 40, 'mix': 40}), ('verb', verb(1.8, 22)), out(.4)],
        [('adsr', adsr(.004, .7, .35, .35), 2, 1, None), ('ad', {'a': .002, 'd': .4}, 1, 1, None)])),
    ('stairs', 'Stairs without a top', 'FX', patch('stairs', [('endless', s(74, 55)), ('vca', {}), ('chorus', {'rate': .2, 'depth': 50, 'mix': 30}), ('verb', verb(4.5, 45)), out(.25)],
        [('adsr', adsr(.4, .5, .9, 1.6), 1, 1, None), ('lfo', lfo(.07, 'triangle'), 0, 0, .2)])),
    ('tinroof', 'Rain on a tin roof', 'FX', patch('tinroof', [('rain', s(46, 62)), ('comb', {'ratio': 1, 'fb': 62, 'damp': 7000}), ('vca', {}), ('verb', verb(3.2, 40)), out(.24)],
        [('adsr', adsr(.3, .5, .9, 1.5), 2, 1, None), ('lfo', lfo(.08), 0, 1, .35)])),
]


def main():
    text = open(FILE, encoding='utf-8').read(); j = lambda o: json.dumps(o, separators=(',', ':'), ensure_ascii=False)
    a = text.index('\n"grid":') + len('\n"grid":'); block, size = json.JSONDecoder().raw_decode(text[a:])
    mine = {p[0] for p in P}; rows = [q for q in block['list'] if q['id'] not in mine]
    for pid, name, group, p in P:
        at = max(i for i, q in enumerate(rows) if q['g'] == group) + 1; rows.insert(at, {'id': pid, 'name': name, 'g': group, 'p': p})
    same = json.loads(j(rows)) == block['list']
    if '--check' in sys.argv: print('inst_presets.json', 'holds the Grid\'s sounds' if same else 'lacks something: run this without --check'); return 0 if same else 1
    if not same: now = j({**block, 'list': []})[:-2] + '\n' + ',\n'.join(j(q) for q in rows) + '\n]}'; open(FILE, 'w', encoding='utf-8').write(text[:a] + now + text[a + size:])
    print(len(P), 'presets'); return 0


if __name__ == '__main__':
    sys.exit(main())
