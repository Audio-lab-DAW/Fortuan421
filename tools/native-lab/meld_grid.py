#!/usr/bin/env python3
"""Three Grid presets that show its Type filter (task P4, 25 Dec 2026), written into native/app/devices/inst_presets.json: each after
the last one of its group. Run again, it replaces its own and leaves every other byte as it is."""
import json, os, re

PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'native', 'app', 'devices', 'inst_presets.json')


def patch(mods, cables):   # mods: id, type, x, y, settings; cables: from, to, to which input
    return {'g': {'mods': [dict(id='ty' + i, type=t, x=x, y=y, p=p) for i, t, x, y, p in mods], 'cables': [dict(a='ty' + a, ao=0, b='ty' + b, bi=i) for a, b, i in cables]}}


OSC = lambda **p: ('o', 'super', 0, 0, dict(det=16, semi=0) | p)
END = [('a', 'vca', 2, 0, {}), ('z', 'out', 4, 0, None)]
WIRES = [('o', 'f', 0), ('f', 'a', 0), ('e', 'a', 1)]
PRESETS = [
    ('typeturn', 'It turns inside out', 'Pad', .42, [OSC(), ('l', 'lfo', 0, 1, dict(rate=.13, wave='triangle')), ('f', 'morph', 1, 0, dict(ty=50, cut=900, res=38, tmod=48, mod=0)), ('e', 'adsr', 2, 1, dict(a=.5, d=1, s=.85, r=1.4)),
                                                 ('c', 'chorus', 3, 0, dict(rate=.4, depth=45, mix=45))], WIRES + [('l', 'f', 1), ('a', 'c', 0), ('c', 'z', 0)]),
    ('typefall', 'From thin to full', 'Pluck', .95, [OSC(det=9), ('f', 'morph', 1, 0, dict(ty=0, cut=1300, res=42, tmod=66, mod=8)), ('e', 'ad', 1, 1, dict(a=.002, d=.42)), ('d', 'delay', 3, 0, dict(time=.28, fb=32))],
     WIRES + [('e', 'f', 1), ('a', 'd', 0), ('d', 'z', 0)]),
    ('typebark', 'Bark through the band', 'Lead', .33, [('o', 'osc', 0, 0, dict(wave='sawtooth', semi=0, fm=0)), ('f', 'morph', 1, 0, dict(ty=8, cut=520, res=68, tmod=30, mod=42)), ('e', 'adsr', 1, 1, dict(a=.004, d=.3, s=.45, r=.2)), ('d', 'drive', 3, 0, dict(drive=30))],
     WIRES + [('e', 'f', 1), ('a', 'd', 0), ('d', 'z', 0)]),
]

lines = open(PATH, encoding='utf-8').read().split('\n')
start = next(i for i, l in enumerate(lines) if l.startswith('"grid":'))
end = next(i for i in range(start + 1, len(lines)) if not lines[i].startswith('{'))
own = [l[:-1] if l.endswith(',') else l for l in lines[start + 1:end]]
assert own[-1].endswith('}]}'); own[-1] = own[-1][:-2]
own = [l for l in own if json.loads(l)['id'] not in {p[0] for p in PRESETS}]
for i, name, group, level, mods, cables in PRESETS:
    mods = mods + [(a, t, x, y, dict(lvl=level) if p is None else p) for a, t, x, y, p in END]
    at = max(k for k, l in enumerate(own) if json.loads(l)['g'] == group)
    own.insert(at + 1, json.dumps({'id': i, 'name': name, 'g': group, 'p': patch(mods, cables)}, ensure_ascii=False, separators=(',', ':')))
lines[start + 1:end] = [l + ',' for l in own[:-1]] + [own[-1] + ']},']
open(PATH, 'w', encoding='utf-8').write('\n'.join(lines))
print('Grid: %d presets' % len(own))
