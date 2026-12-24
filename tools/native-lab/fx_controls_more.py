#!/usr/bin/env python3
"""Controls and presets that an effect's engine always read but the native app never offered (24 Dec 2026).
Found by comparing, for every effect, the settings its engine reads with what catalog.json lets the panel set:

  delay, tdelay   Sync (the note value of the time; the presets carry it, a new one had no way to choose it) and Ping-pong
  side            Rate (the length of one pump; 1/4 when the song says nothing)
  trans           Low, Mid, High: the three bands that Split into bands works on
  pshift          Mix (the engine's own default is 100 %)
  chord           its presets: the chord itself is the list `notes` (semitones from the played note, in strum order)
  start           the preset a new effect starts with. The app gave it the dials' middle values and every choice's first
                  entry, so about 40 of 66 started otherwise than designed (a new Transient Shaper or Pitch & Formant did
                  nothing). MIDI Toolkit keeps its neutral start: C minor would be wrong in most songs
  clip            fifteen presets whose settings were lost when the old app's Clipper was rebuilt (2 Dec 2026): all of
                  them stood at Drive 1 dB, Ceiling -0.3 dB, Shape 40 %, so nine of them sounded the same

  python3 tools/native-lab/fx_controls_more.py            adds what native/app/devices/catalog.json lacks
  python3 tools/native-lab/fx_controls_more.py --check    says what it would add, writes nothing

catalog.json is one line, so two branches that change it always conflict: take the other side's file, then run this
again (and fx_presets_more.py). It never changes or removes a control or a preset that is there (but for the lost
Clipper values, and only while they are the lost ones), and it keeps every other byte of the file."""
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

# type: (the values the lost presets stand at, {id: the values they had}). From the old page of 26 Nov 2026 (v0.217), its
# threshold, curve and ceiling turned into the Shape the way the old app itself did: Shape = (ceiling - threshold) / 0.12 dB,
# a hard curve = 0. Output: the mastering ones as they were (they are meant to be louder), the others as loud as the sound
# that comes in (K-weighted, on a kick, a bass, a snare and a loop that peak at -3 to -6 dB).
LOST = {
    'clip': (dict(gain=1, ceil=-.3, knee=40), {
        'gentle': dict(gain=1, ceil=-.3, knee=23), 'safe': dict(gain=0, ceil=-.2, knee=15),
        'master3': dict(gain=3, ceil=-.3, knee=31), 'sine': dict(gain=4, ceil=-.5, knee=62),
        'edm': dict(gain=6, ceil=-.3, knee=48),
        'kick': dict(gain=5, ceil=-1, knee=0, out=-4.5), 'snare': dict(gain=6, ceil=-1.5, knee=54, out=-5.5),
        'drumbus': dict(gain=4, ceil=-1, knee=42, mix=80, out=-4), 'sub': dict(gain=8, ceil=-2, knee=100, mix=60, out=-6.5),
        'bass': dict(gain=9, ceil=-2, knee=83, mix=55, out=-8), 'warm': dict(gain=6, ceil=-3, knee=92, mix=60, out=-5.5),
        'tube': dict(gain=8, ceil=-3, knee=100, mix=50, out=-7), 'fold': dict(gain=12, ceil=-3, knee=100, mix=45, out=-10.5),
        'fuzz': dict(gain=18, ceil=-4, knee=0, os='2x', out=-10), 'lofi': dict(gain=10, ceil=-4, knee=100, os='1x', out=-7),
    }),
}

# the preset a newly added effect starts with, as mkFx() of the web app gave it (read from the page itself)
START = dict(q.split('=') for q in '''
    comp=init delay=init reverb=init drive=init filter=init chord=major side=pump ott=classic
    tdelay=tape2 blur=smear phaser=init bnotes=one spec=full loud=spot limit=trans clip=gentle
    afilt=lpslow filter2=init hall=init sat=init comb=init clouds=init chorus=classic crush=8bit
    gate=kick shaper=g4 arp=up16 ftvs=k4 ftms=fup ftsf=st1 tuner=a440 imager=nat mband=glue
    trans=punch deess=voc vocoder=robot fshift=barber pshift=up12 pcorr=subtle conv=small reson=voc
    tstop=end vdelay=cloud bdelay=ball measure=club crk=draw voice=natural duck=kick etape=plain
    bhole=default prism=default rmat=default fila=default latt=default sdly=zero glue=gentle dbus=warm
    kstone=vocal cortex=default snps=default sing=default'''.split())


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
        if t in START and START[t] in have and d.get('start') != START[t]:
            d['start'] = START[t]
            added += 1
        for pid, name, diff in PRESETS.get(t, []):
            if pid in have:
                continue
            v = {q['k']: q['s'][2] for q in d['p']}
            v.update(diff)
            d['presets'].append({'id': pid, 'name': name, 'v': v})
            added += 1
        lost, had = LOST.get(t, ({}, {}))
        for q in d['presets']:
            if q['id'] in had and all(q['v'].get(k) == x for k, x in lost.items()):
                q['v'].update(had[q['id']])
                added += 1
    print(('would add or repair' if check else 'added or repaired'), added, 'controls, presets and starts')
    if added and not check:
        open(PATH, 'w', encoding='utf-8').write(json.dumps(cat, separators=(',', ':'), ensure_ascii=False))


if __name__ == '__main__':
    main()
