#!/usr/bin/env python3
"""Controls and presets that an effect's engine always read but the native app never offered (24 Dec 2026).
Found by comparing, for every effect, the settings its engine reads with what catalog.json lets the panel set:

  delay, tdelay   Sync (the note value of the time; the presets carry it, a new one had no way to choose it) and Ping-pong
  side            Rate (the length of one pump; 1/4 when the song says nothing)
  trans           Low, Mid, High: the three bands that Split into bands works on
  pshift          Mix (the engine's own default is 100 %)
  chord           its presets: the chord itself is the list `notes` (semitones from the played note, in strum order)

  python3 tools/native-lab/fx_controls_more.py            adds what native/app/devices/catalog.json lacks
  python3 tools/native-lab/fx_controls_more.py --check    says what it would add, writes nothing

catalog.json is one line, so two branches that change it always conflict: take the other side's file, then run this
again (and fx_presets_more.py). It never changes or removes a control or a preset that is there, and it keeps every
other byte of the file."""
import json, os, sys

PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'native', 'app', 'devices', 'catalog.json')

NOTES = ['1/16', '1/8 triplet', '1/8', '1/8 dotted', '1/4 triplet', '1/4', '1/4 dotted', '1/2']  # what the engines know


def choice(k, label, opts, default=None):
    c = {'chk': False, 'k': k, 'l': label, 'o': [[a, b] for a, b in opts]}
    if default is not None:
        c['def'] = default
    return c


def box(k, label, on=False):
    c = {'chk': True, 'k': k, 'l': label, 'o': []}
    if on:
        c['def'] = '1'
    return c


def dial(k, label, lo, hi, default, unit):
    return {'dial': True, 'k': k, 'l': label, 's': [lo, hi, default, unit, 0]}


SYNC = choice('sync', 'Time in', [('free', 'Milliseconds')] + [(n, n) for n in NOTES])

# type: the choices and boxes to add to `sel`
SEL = {
    'delay': [SYNC, box('ping', 'Ping-pong')],
    'tdelay': [SYNC, box('ping', 'Ping-pong')],
    'side': [choice('sync', 'Rate', [(n, n) for n in NOTES], '1/4')],
    'trans': [box('bl', 'Low', True), box('bm', 'Mid', True), box('bh', 'High', True)],
}

# type: the dials to add to `p`
DIALS = {
    'pshift': [dial('mix', 'Mix', 0, 100, 100, '%')],
}

# type: [(id, 'Group|Name', {values})]; a preset sets every control of its effect
PRESETS = {
    'chord': [  # the 28 shapes of the Chord device as it was (docs/manual/chord.md), then a few more
        ('major', 'Triads|Major', dict(notes=[0, 4, 7])),
        ('minor', 'Triads|Minor', dict(notes=[0, 3, 7])),
        ('sus2', 'Triads|Sus2', dict(notes=[0, 2, 7])),
        ('sus4', 'Triads|Sus4', dict(notes=[0, 5, 7])),
        ('power', 'Triads|Power', dict(notes=[0, 7, 12])),
        ('dim', 'Triads|Diminished', dict(notes=[0, 3, 6])),
        ('aug', 'Triads|Augmented', dict(notes=[0, 4, 8])),
        ('sixth', 'Triads|Sixth', dict(notes=[0, 4, 7, 9])),
        ('min6', 'Triads|Minor 6', dict(notes=[0, 3, 7, 9])),
        ('maj7', 'Sevenths and more|Major 7', dict(notes=[0, 4, 7, 11])),
        ('min7', 'Sevenths and more|Minor 7', dict(notes=[0, 3, 7, 10])),
        ('add9', 'Sevenths and more|Add 9', dict(notes=[0, 4, 7, 14])),
        ('min9', 'Sevenths and more|Minor 9', dict(notes=[0, 3, 7, 10, 14])),
        ('add11', 'Sevenths and more|Add 11', dict(notes=[0, 4, 7, 17])),
        ('min11', 'Sevenths and more|Minor 11', dict(notes=[0, 3, 7, 10, 17])),
        ('maj9', 'Sevenths and more|Major 9', dict(notes=[0, 4, 7, 11, 14])),
        ('dom7', 'Sevenths and more|Dominant 7', dict(notes=[0, 4, 7, 10])),
        ('sus7', 'Sevenths and more|7 sus4', dict(notes=[0, 5, 7, 10])),
        ('halfdim', 'Sevenths and more|Half-diminished', dict(notes=[0, 3, 6, 10])),
        ('min-add9', 'Sevenths and more|Minor add 9', dict(notes=[0, 3, 7, 14])),
        ('octaves', 'Stacks|Octaves', dict(notes=[-12, 0, 12])),
        ('fifths', 'Stacks|Stacked 5ths', dict(notes=[0, 7, 14, 21])),
        ('house-stab', 'Stacks|House stab', dict(notes=[0, 3, 7, 10, 15])),
        ('trance-stack', 'Stacks|Trance stack', dict(notes=[0, 7, 12, 16, 19])),
        ('open-spread', 'Stacks|Open spread', dict(notes=[0, 7, 16, 19])),
        ('octave-up', 'Stacks|Octave above', dict(notes=[0, 12])),
        ('octave-down', 'Stacks|Octave below', dict(notes=[-12, 0])),
        ('fifth', 'Stacks|Fifth', dict(notes=[0, 7])),
        ('fourths', 'Stacks|Stacked 4ths', dict(notes=[0, 5, 10])),
        ('psy-flat2', 'Psytrance|Minor with flat 2nd', dict(notes=[0, 1, 7, 12])),
        ('psy-sub-fifth', 'Psytrance|Octave down and fifth', dict(notes=[-12, 0, 7])),
        ('psy-minor-octave', 'Psytrance|Minor and octave', dict(notes=[0, 3, 7, 12])),
        ('strum-major', 'Strummed|Major, strummed', dict(notes=[0, 4, 7, 12], strum=35)),
        ('strum-minor', 'Strummed|Minor, strummed', dict(notes=[0, 3, 7, 12], strum=35)),
        ('strum-min9', 'Strummed|Minor 9, slow strum and soft', dict(notes=[0, 3, 7, 10, 14], strum=80, vel=75)),
        ('strum-fall', 'Strummed|Major 7, from the top down', dict(notes=[11, 7, 4, 0], strum=45)),
    ],
}


def main():
    check = '--check' in sys.argv
    text = open(PATH, encoding='utf-8').read()
    cat = json.loads(text)
    assert json.dumps(cat, separators=(',', ':'), ensure_ascii=False) == text, 'catalog.json is not in its plain one-line form'
    added = 0
    for d in cat['fx']:
        t = d['type']
        for c in SEL.get(t, []):
            if not any(q['k'] == c['k'] for q in d['sel']) and not any(q['k'] == c['k'] for q in d['p']):
                d['sel'].append(c)
                added += 1
        for q in DIALS.get(t, []):
            if not any(x['k'] == q['k'] for x in d['p']):
                d['p'].append(q)
                added += 1
        have = {p['id'] for p in d['presets']}
        for pid, name, diff in PRESETS.get(t, []):
            if pid in have:
                continue
            v = {q['k']: q['s'][2] for q in d['p']}
            v.update(diff)
            d['presets'].append({'id': pid, 'name': name, 'v': v})
            added += 1
    print(('would add' if check else 'added'), added, 'controls and presets')
    if added and not check:
        open(PATH, 'w', encoding='utf-8').write(json.dumps(cat, separators=(',', ':'), ensure_ascii=False))


if __name__ == '__main__':
    main()
