#!/usr/bin/env python3
"""Puts Tide and Tide Notes (native/engine/core/dev_tide.h and dev_notefx4.h, 25 Dec 2026) into native/app/devices/catalog.json: its dials, choices and presets.
Run from anywhere; running it again replaces its own entries only (after a conflict in catalog.json: take the other side's file,
run this, then fx_preset_loudness.py --apply).

  python3 tools/native-lab/water_devices.py"""
import json, os

PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'native', 'app', 'devices', 'catalog.json')
COL = '#5fd0e6'

def dial(k, l, lo, hi, d, unit, log=0): return {'dial': True, 'k': k, 'l': l, 's': [lo, hi, d, unit, log]}
def pick(k, l, *opts): return {'chk': False, 'k': k, 'l': l, 'o': [list(o) for o in opts]}
def check(k, l): return {'chk': True, 'k': k, 'l': l, 'o': []}

SYNC = [('free', 'Free (Hz)')] + [(x, x) for x in ('1/16', '1/8 triplet', '1/8', '1/8 dotted', '1/4 triplet', '1/4', '1/4 dotted', '1/2', '1 bar', '2 bars', '4 bars', '8 bars', '16 bars')]

TIDE = dict(
    type='tide', name='Tide', group='EQ & filter',
    desc='The sound lies under moving water: 8 to 32 bands open and close with the waves, lean left and right with them, or the whole sound floats on them like a boat. Hits throw stones in, and the bands can sit on the notes of the song',
    p=[dial('amt', 'Depth', 0, 72, 30, 'dB'), dial('level', 'Water level', -100, 100, 0, '%'), dial('edge', 'Edge', 0, 100, 30, '%'),
       dial('rate', 'Speed', .01, 8, .25, 'Hz', 1), dial('waves', 'Waves', .25, 8, 1.5, 'x', 1), dial('ripple', 'Ripples', 0, 100, 30, '%'),
       dial('deep', 'Deep water', 0, 100, 50, '%'), dial('refl', 'Bounce back', 0, 100, 0, '%'), dial('start', 'Start', 0, 360, 0, '\u00b0'),
       dial('stones', 'Stones', 0, 100, 0, '%'), dial('speed', 'Ring speed', .05, 4, .8, '/s', 1), dial('calm', 'Calm after', .1, 10, 1.2, 's', 1),
       dial('ring', 'Ring', 0, 100, 0, '%'), dial('lo', 'Low bank', 20, 1000, 120, 'Hz', 1), dial('hi', 'High bank', 1500, 20000, 12000, 'Hz', 1), dial('land', 'Land', -48, 6, 0, 'dB'),
       dial('width', 'Width', 0, 100, 40, '%'), dial('boat', 'Boat', 0, 100, 50, '%'), dial('drift', 'Drift', 0, 2, 0, '/s'),
       dial('mix', 'Mix', 0, 100, 100, '%'), dial('out', 'Output', -24, 24, 0, 'dB')],
    sel=[pick('mode', 'Moves', ('filter', 'Filter'), ('pan', 'Pan, band by band'), ('boat', 'Pan, the whole sound')),
         pick('sync', 'One wave', *SYNC), pick('dir', 'Flow', ('right', 'Up, to the highs'), ('left', 'Down, to the lows')), check('hold', 'Hold still'),
         pick('bands', 'Bands', ('8', '8'), ('16', '16'), ('24', '24'), ('32', '32')),
         pick('src', 'Bands on', ('even', 'Even steps'), ('key', 'Song key'), ('chords', 'Chord lane'), ('track', 'MIDI track')), pick('srcT', 'Notes from', ('', 'Pick a track')),
         pick('st', 'Left and right', ('shift', 'Shifted in time'), ('mirror', 'Mirrored'), ('weave', 'Woven, band by band'))])
BASE = dict(mode='filter', sync='1 bar', dir='right', hold=False, bands='24', src='even', srcT='', st='shift')

# (id, 'Group|Name', what differs from the dials' own start)
PRESETS = [
    ('swell', 'Water|Slow swell', dict(sync='2 bars')),
    ('shallow', 'Water|Shallow water, one shape', dict(sync='1 bar', deep=0, ripple=60, amt=36, waves=2)),
    ('open', 'Water|Open sea, never quite the same', dict(sync='8 bars', deep=100, ripple=100, waves=1.2, amt=34, width=60)),
    ('harbour', 'Water|Harbour, waves come back', dict(sync='2 bars', refl=70, ripple=50, waves=2.5, amt=36)),
    ('standing', 'Water|Standing wave', dict(sync='1/2', refl=100, waves=3, ripple=0, amt=40, width=50)),
    ('islands', 'Water|Islands', dict(sync='4 bars', edge=95, level=-20, waves=3, amt=60, bands='32')),
    ('still', 'Water|Frozen, move it with Start', dict(hold=True, waves=2.5, amt=40, edge=50)),
    ('down', 'In time|Down every beat', dict(sync='1/4', dir='left', waves=.6, ripple=0, amt=48, edge=45, width=0)),
    ('up8', 'In time|Rising eighths', dict(sync='1/8', waves=.8, ripple=20, amt=42, edge=40, width=20)),
    ('trip', 'In time|Triplet rapids', dict(sync='1/8 triplet', waves=2, ripple=60, amt=36, width=60)),
    ('dotted', 'In time|Dotted current', dict(sync='1/4 dotted', waves=1.5, ripple=40, amt=42, edge=55, st='mirror', width=100)),
    ('gate16', 'In time|Sixteenth chop', dict(sync='1/16', waves=.25, ripple=0, amt=48, edge=70, width=0, lo=60)),
    ('build', 'In time|Eight bars up', dict(sync='8 bars', waves=.4, ripple=0, amt=60, edge=60, width=0, start=180)),
    ('pond', 'Stones|Drums in a pond', dict(sync='4 bars', stones=70, level=-35, amt=42, ripple=20, speed=1, calm=1)),
    ('splash', 'Stones|Only where it hits', dict(hold=True, waves=.25, ripple=0, start=180, level=-40, stones=100, amt=54, edge=60, speed=1.6, calm=.5, width=0)),
    ('echo', 'Stones|Rings from bank to bank', dict(sync='8 bars', stones=100, level=-45, amt=48, refl=90, speed=.6, calm=5, edge=50, ripple=0, width=30)),
    ('rain', 'Stones|Rain on the hats', dict(sync='2 bars', stones=60, level=-25, amt=36, lo=1000, speed=2.4, calm=.4, bands='32')),
    ('keyring', 'In key|Song key rings', dict(src='key', ring=75, bands='32', sync='2 bars', amt=40, lo=150, hi=6000, waves=2, width=70)),
    ('chordsea', 'In key|Chord lane, slow sea', dict(src='chords', ring=85, bands='32', sync='4 bars', amt=36, ripple=60, lo=120, hi=5000, width=80, land=-12)),
    ('harp', 'In key|Drums play a harp', dict(src='key', ring=90, bands='32', stones=100, level=-60, amt=60, edge=50, speed=.9, calm=1.6, sync='4 bars', ripple=0, lo=200, hi=5000, width=60, mix=70)),
    ('drone', 'In key|Noise to choir', dict(src='chords', ring=100, bands='24', sync='8 bars', amt=30, lo=200, hi=3000, land=-48, width=100, refl=40)),
    ('panslow', 'Pan|Every band drifts by itself', dict(mode='pan', sync='4 bars', waves=3, ripple=60, width=100, amt=30)),
    ('panweave', 'Pan|Wide and still, bass in the middle', dict(mode='pan', hold=True, waves=6, ripple=0, width=70, lo=200, bands='32')),
    ('pankey', 'Pan|Notes of the key around you', dict(mode='pan', src='key', ring=40, bands='32', sync='2 bars', waves=4, width=100, lo=200, hi=8000)),
    ('boat', 'Pan|A boat on the waves', dict(mode='boat', sync='1 bar', waves=1, ripple=40, amt=18, edge=20, width=100)),
    ('ferry', 'Pan|Ferry, drifting across', dict(mode='boat', sync='1/2', waves=3, ripple=60, amt=24, width=100, drift=.12, boat=0)),
    ('tremolo', 'Pan|Tremolo on ripples', dict(mode='boat', sync='1/8', waves=1, ripple=70, amt=15, edge=20, width=0)),
    ('vowel', 'Colour|Talking comb', dict(sync='1/2', ring=55, bands='16', waves=4, refl=60, amt=40, edge=55, lo=250, hi=5000)),
    ('phase', 'Colour|Soft phaser', dict(sync='2 bars', waves=6, ripple=0, amt=15, edge=10, bands='32', mix=60)),
    ('under', 'Colour|Under the surface', dict(sync='4 bars', level=-30, amt=30, waves=.5, ripple=30, edge=10, hi=2500, land=-6)),
    ('weave', 'Colour|Woven stereo', dict(st='weave', width=80, hold=True, level=60, amt=20, waves=1, bands='32')),
]

# what a preset takes away it gets back, up to 6 dB (more, and an open wave would jump out): measured with fx_preset_loudness.cpp, about 2.5 dB under the dry sound
LEVELS = dict(swell=2.5, shallow=4, open=2.5, harbour=5.5, standing=5, islands=2, still=2.5, down=4, up8=2, trip=3, dotted=2.5, gate16=1, build=6, pond=6, splash=6, echo=6, keyring=1.5, chordsea=6, harp=2.5, drone=6, boat=1.5, ferry=3, tremolo=2, vowel=1, phase=2.5, under=6)

NOTES = dict(
    type='ntide', name='Tide Notes', group='MIDI',
    desc='Two waters play the instrument: floats on the first one play a note whenever a wave lifts them, the second one says how high. Always on the notes of the song, and every key you play throws a stone in',
    p=[dial('floats', 'Floats', 1, 16, 8, 'n'), dial('level', 'Water level', -100, 100, 0, '%'), dial('waves', 'Waves', .25, 8, 1.5, 'x', 1), dial('ripple', 'Ripples', 0, 100, 30, '%'),
       dial('deep', 'Deep water', 0, 100, 50, '%'), dial('refl', 'Bounce back', 0, 100, 0, '%'), dial('start', 'Start', 0, 360, 0, '\u00b0'),
       dial('stones', 'Stones', 0, 100, 0, '%'), dial('speed', 'Ring speed', .05, 4, .8, '/s', 1), dial('calm', 'Calm after', .1, 10, 1.2, 's', 1),
       dial('range', 'Range', 0, 36, 12, 'st'), dial('pwaves', 'Pitch waves', .25, 8, .7, 'x', 1), dial('fan', 'Fan', -100, 100, 40, '%'), dial('mid', 'Middle', 24, 96, 60, 'n'),
       dial('v1', 'Softest', 1, 100, 40, '%'), dial('v2', 'Loudest', 1, 100, 100, '%'), dial('l1', 'Shortest', 5, 800, 50, '%', 1), dial('l2', 'Longest', 5, 800, 150, '%', 1),
       dial('swing', 'Swing', 0, 75, 0, '%'), dial('most', 'At once', 1, 8, 3, 'n')],
    sel=[pick('rate', 'Steps', *[(x, x) for x in ('1/32', '1/16', '1/8 triplet', '1/8', '1/4 triplet', '1/4', '1/2', '1 bar')]),
         pick('when', 'A float plays', ('rise', 'When a wave lifts it'), ('up', 'On every step it is up')),
         pick('sync', 'One wave', *SYNC[1:]), pick('dir', 'Flow', ('right', 'Up, to the right'), ('left', 'Down, to the left')),
         pick('psync', 'Pitch wave', *SYNC[1:]), pick('src', 'Lands on', ('key', 'Song key'), ('chords', 'Chord lane'), ('track', 'MIDI track'), ('held', 'Held notes'), ('off', 'Every note')),
         pick('srcT', 'Notes from', ('', 'Pick a track')), check('alone', 'Plays by itself')])
NBASE = dict(rate='1/16', when='rise', sync='1 bar', dir='right', psync='4 bars', src='key', srcT='', alone=False)
NPRESETS = [
    ('wander', 'Melodies|Wandering line', dict(most=1)),
    ('harp', 'Melodies|Harp on the waves', dict(floats=12, waves=2, range=7, fan=100, most=2, l1=100, l2=400)),
    ('fall', 'Melodies|Falling water', dict(floats=8, dir='left', sync='1/2', waves=1, ripple=0, range=5, fan=90, most=1, psync='8 bars')),
    ('climb', 'Melodies|Climbing runs', dict(floats=8, sync='1/2', waves=1, ripple=0, range=5, fan=90, most=1, psync='8 bars')),
    ('long', 'Melodies|A tune that takes sixteen bars', dict(floats=7, sync='2 bars', psync='16 bars', deep=100, ripple=80, range=14, most=1, rate='1/8', l1=80, l2=300)),
    ('dots', 'Rhythms|One note, dotted current', dict(floats=5, sync='1/4 dotted', waves=1, range=0, fan=0, most=1, l1=30, l2=80)),
    ('bass', 'Rhythms|Bass under water', dict(floats=5, sync='1/2', waves=1.5, ripple=60, range=5, fan=0, most=1, mid=36, l1=40, l2=100, v1=55)),
    ('euclid', 'Rhythms|Tides against each other', dict(floats=3, sync='1/4 dotted', waves=2, ripple=0, refl=50, range=4, fan=100, most=1, psync='2 bars')),
    ('hats', 'Rhythms|Hats like rain', dict(floats=6, when='up', sync='1/2', waves=.5, ripple=100, range=0, fan=0, most=1, l1=20, l2=40, v1=15, src='off')),
    ('chop', 'Rhythms|Chord chops', dict(floats=6, when='up', sync='1/2', waves=.25, ripple=0, range=0, fan=100, most=4, src='held', l1=40, l2=70, rate='1/8', level=-20)),
    ('broken', 'Chords|Broken chord over two octaves', dict(src='held', floats=8, sync='1/2', range=6, fan=100, most=1, l1=60, l2=200)),
    ('lane', 'Chords|Chord lane, played by the sea', dict(src='chords', floats=10, sync='1 bar', waves=2, ripple=50, range=9, fan=80, most=2, l1=100, l2=300)),
    ('cloud', 'Chords|Slow cloud of notes', dict(src='chords', floats=12, sync='4 bars', waves=1.5, ripple=60, deep=100, range=12, fan=100, most=3, rate='1/8', l1=300, l2=800, v1=25, v2=70)),
    ('pond', 'Stones|Your keys wake it', dict(level=-90, stones=90, floats=12, ripple=10, range=10, fan=100, most=2, speed=.5, calm=4, l1=60, l2=200)),
    ('answer', 'Stones|It answers what you play', dict(level=-55, stones=70, floats=9, sync='2 bars', range=12, fan=60, most=1, speed=1, calm=2.5, rate='1/8')),
    ('alone', 'By itself|A sea in the key of the song', dict(alone=True, floats=9, sync='2 bars', waves=2, ripple=70, deep=100, range=14, fan=50, most=2, rate='1/8', l1=80, l2=300)),
    ('bells', 'By itself|Bells, far apart', dict(alone=True, floats=5, sync='4 bars', waves=1, ripple=40, range=10, fan=100, most=1, rate='1/4', mid=72, l1=200, l2=500, v1=25, v2=75)),
    ('drums', 'By itself|A drum kit in the surf', dict(alone=True, src='off', floats=6, sync='1/2', waves=1.5, ripple=60, range=3, fan=100, mid=41, most=2, psync='2 bars', l1=30, l2=60)),
]

def entry(d, base, presets):
    std = {**{x['k']: x['s'][2] for x in d['p']}, **base}
    keys = {x['k']: x for x in d['p']}
    out = []
    for pid, name, v in presets:
        for k, x in v.items():
            assert k in std, (pid, k)
            assert k not in keys or keys[k]['s'][0] <= x <= keys[k]['s'][1], (pid, k, x)
        out.append({'id': pid, 'name': name, 'v': {**std, **v}})
    assert len({p['id'] for p in out}) == len(out)
    return {'color': COL, 'desc': d['desc'], 'group': d['group'], 'kind': 'fx', 'midi': d['group'] == 'MIDI', 'name': d['name'], 'p': d['p'], 'presets': out,
            'sec': None, 'sel': d['sel'], 'tabs': None, 'type': d['type'], 'viz': True, 'start': out[0]['id']}

def main():
    cat = json.load(open(PATH, encoding='utf-8'))
    new = [entry(TIDE, BASE, PRESETS), entry(NOTES, NBASE, NPRESETS)]
    for q in new[0]['presets']: q['v']['out'] = LEVELS.get(q['id'], 0)
    kinds = {e['type'] for e in new}
    at = next((i for i, f in enumerate(cat['fx']) if f['type'] in kinds), None)
    if at is None: at = 1 + next(i for i, f in enumerate(cat['fx']) if f['type'] == 'comb')
    rest = [f for f in cat['fx'] if f['type'] not in kinds]
    cat['fx'] = rest[:at] + new + rest[at:]
    open(PATH, 'w', encoding='utf-8').write(json.dumps(cat, separators=(',', ':'), ensure_ascii=False))
    print(len(new), 'devices,', sum(len(e['presets']) for e in new), 'presets')

if __name__ == '__main__': main()
