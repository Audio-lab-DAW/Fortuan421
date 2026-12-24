#!/usr/bin/env python3
"""Puts Ballistic's cast settings (docs/native-ui/devices.md, "Casts") into native/app/devices/catalog.json: for both
oscillators which cast plays, how it travels, its attack, its loop and how much of its two curves. The ranges and the
starting values are those of native/instruments/venom.cpp. Run from the repo root; running it again replaces its own only.
   python3 tools/native-ui/ballistic_cast_catalog.py"""
import json, pathlib

path = pathlib.Path(__file__).resolve().parents[2] / 'native/app/devices/catalog.json'
text = path.read_text(encoding='utf-8')
cat = json.loads(text)
venom = next(d for d in cat['inst'] if d['type'] == 'venom')

def dial(k, l, lo, hi, d, unit, log=0): return {'dial': True, 'k': k, 'l': l, 's': [lo, hi, d, unit, log]}
def pick(k, l, *opts): return {'chk': False, 'k': k, 'l': l, 'o': [[a, b] for a, b in opts], 'def': opts[0][0]}
def check(k, l, on): return {'chk': True, 'k': k, 'l': l, 'o': [], 'def': '1' if on else '0'}

own_p, own_sel, by_osc = [], [], {}
for o, O in (('a', 'A'), ('b', 'B')):
    c = o + 'c'
    p = [dial(c + 's', O + ' speed', .1, 4, 1, 'x', 1), dial(c + 'p', O + ' pitch curve', -1, 2, 1, 'x%'), dial(c + 'l', O + ' level curve', 0, 1, 1, 'x%'),
         dial(c + 'b', O + ' start', 0, 1, 0, 'x%'), dial(c + 'e', O + ' end', 0, 1, 1, 'x%'),
         dial(c + 'j', O + ' loop start', 0, 1, .45, 'x%'), dial(c + 'z', O + ' loop size', 0, 1, .3, 'x%'), dial(c + 'v', O + ' attack level', 0, 2, 1, 'x%')]
    sel = [pick(c + 'n', O + ' source', ('0', 'Table')), pick(c + 'm', O + ' body', ('0', 'Through'), ('1', 'Hold')), pick(c + 'i', O + ' cycles', ('0', 'Smooth'), ('1', 'Steps')),
           pick(c + 'o', O + ' loop', ('0', 'Off'), ('1', 'Forward'), ('2', 'Both ways')), check(c + 'a', O + ' attack', True),
           pick(c + 'k', O + ' attack pitch', ('1', 'Keys'), ('0', 'Fixed')), pick(c + 'r', O + ' attack order', ('0', 'First'), ('1', 'Together'))]
    own_p += p
    own_sel += sel
    by_osc[O] = ([x['k'] for x in p], [x['k'] for x in sel])

mine_p, mine_sel = {x['k'] for x in own_p}, {x['k'] for x in own_sel}
venom['p'] = [x for x in venom['p'] if x['k'] not in mine_p] + own_p
venom['sel'] = [x for x in venom['sel'] if x['k'] not in mine_sel] + own_sel
for s in venom['sec']:
    for O, (p, sel) in by_osc.items():
        if s['name'] == 'Oscillator ' + O:
            s['p'] = [k for k in s['p'] if k not in mine_p] + p
            s['sel'] = [k for k in s['sel'] if k not in mine_sel] + sel
for t, O in ((venom['tabs'][0], 'A'), (venom['tabs'][1], 'B')):
    t['tip'] = {'A': 'Oscillator A: a wavetable or a recorded sound, where it is read, how it is bent and stacked',
                'B': 'Oscillator B: a second wavetable or recorded sound, also the one that pushes A\'s FM'}[O]

path.write_text(json.dumps(cat, separators=(',', ':'), ensure_ascii=False) + ('\n' if text.endswith('\n') else ''), encoding='utf-8')
print('Ballistic: %d dials, %d choices' % (len(venom['p']), len(venom['sel'])))
