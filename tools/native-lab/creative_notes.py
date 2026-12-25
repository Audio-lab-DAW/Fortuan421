#!/usr/bin/env python3
"""Puts the note devices that play by themselves (25 Dec 2026, native/engine/core/dev_notefx4.h) into
native/app/devices/catalog.json: their dials, choices and presets. Running it again replaces its own entries only.
   python3 tools/native-lab/creative_notes.py"""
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
KEY = [pick('src', 'Notes from', [('song', 'Song key'), ('scale', 'Own scale'), ('chords', 'Chord lane'), ('track', 'MIDI track'), ('off', 'Any note')]),
       pick('root', 'Root', ROOTS), pick('scale', 'Scale', SCALES), pick('srcT', 'Track', [('', 'Pick a track')])]


def device(type, name, desc, p, sel, presets):
    base = {x['k']: x['s'][2] for x in p}
    for c in sel: base[c['k']] = (c.get('def') == '1') if c['chk'] else c.get('def', c['o'][0][0])
    out = []
    for pid, pname, v in presets:
        bad = set(v) - set(base)
        assert not bad, (type, pid, bad)
        for c in sel:
            assert c['chk'] or c['k'] not in v or v[c['k']] in [o[0] for o in c['o']], (type, pid, c['k'])
        out.append({'id': pid, 'name': pname, 'v': {**base, **v}})
    assert len({x['id'] for x in out}) == len(out) and len({json.dumps(x['v'], sort_keys=True) for x in out}) == len(out), type
    return {'color': COL, 'desc': desc, 'group': 'MIDI', 'kind': 'fx', 'midi': True, 'name': name, 'p': p, 'presets': out, 'sec': None, 'sel': sel, 'tabs': None, 'type': type, 'viz': True}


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
     ('crab', 'Mirror|Crab: there and back', heads(('1', 12, 65, 'back'))),
     ('mirror', 'Mirror|Upside down', heads(('1', 0, 70, 'fwd', 'off', True))),
     ('table', 'Mirror|Backward and upside down', heads(('1', 0, 65, 'back', 'off', True), ('1/2', -12, 80))),
     ('phase', 'Drift|Two pianos drifting', heads(('1', 0, 95), drift=1)),
     ('phase3', 'Drift|Slow drift of three', heads(('1', 0, 80), ('1', 12, 60), drift=0.4, gate=70)),
     ('three4', 'Rhythm|Three against four', heads(('3/4', -12, 80), ('3/2', 12, 50), gate=70)),
     ('clock', 'Rhythm|Clockwork', heads(('2', 12, 55), ('3', 19, 40), ('1/2', -12, 85), gate=45)),
     ('arp', 'Rhythm|Four times as fast', heads(('4', 12, 50), gate=60)),
     ('cloud', 'Space|Long shadows', heads(('1/4', 0, 60), ('1/3', 7, 50), ('1/2', 12, 45), gate=200)),
     ('swing', 'Space|To and fro over the bass', heads(('1/2', 12, 55, 'pend'), ('1/4', -12, 85)))])

NEW = [CANON]

if __name__ == '__main__':
    cat = json.loads(path.read_text(encoding='utf-8'))
    mine = {d['type'] for d in NEW}
    fx = [d for d in cat['fx'] if d['type'] not in mine]
    at = next(i for i, d in enumerate(fx) if d['type'] == 'nlfo') + 1
    cat['fx'] = fx[:at] + NEW + fx[at:]
    path.write_text(json.dumps(cat, separators=(',', ':'), ensure_ascii=False), encoding='utf-8')
    print(len(NEW), 'note devices,', sum(len(d['presets']) for d in NEW), 'presets')
