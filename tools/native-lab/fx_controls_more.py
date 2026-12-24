#!/usr/bin/env python3
"""Controls and presets that an effect's engine always read but the native app never offered (24 Dec 2026).
Found by comparing, for every effect, the settings its engine reads with what catalog.json lets the panel set:

  delay, tdelay   Sync (the note value of the time; the presets carry it, a new one had no way to choose it) and Ping-pong
  side            Rate (the length of one pump; 1/4 when the song says nothing)
  tstop           Trigger: the effect is on until it is switched off again, whatever the steps say (to play it live)
  etape           Mode (one echo, two sides, bounce, pattern), which only a preset could set; a button that empties the loop;
                  six presets with echo patterns of their own (the list `pat`: [1/64 notes from the start, level in %])
  trans           Low, Mid, High: the three bands that Split into bands works on
  pshift          Mix (the engine's own default is 100 %)
  ftvs            Volume Shaper: what starts its curve (Start, Note, Level), how many bands it splits the sound into, which of
                  them follow the curve and where they meet; fourteen presets that use the bands. A preset sets the bands
                  and leaves the start alone, so the older ones get Bands = Whole
  chord           its presets: the chord itself is the list `notes` (semitones from the played note, in strum order)
  util            Bass mono: below which note of the bass the sides are taken out (the engine's `bmf`)
  reverb          Pre-delay as a note value (`psync`)
  drive, afilt    Output (`out`), as Saturate and Filter v2 have it: a driven sound is louder than what goes in
  drive           Model: which of Saturate's ten curves bends the sound (`mode`; without it the engine takes Rational, so
                  the older presets get that), and twelve presets that use the other nine
  pcorr           Own notes: the twelve notes picked by hand (`cus`, `mask`), which the guide told of and nothing set; Mix
  reson           Mix (both have the engine's own 100 %)
  duck            Band Q: how narrow the band is that goes down with Only this band (`bq`)
  start           the preset a new effect starts with. The app gave it the dials' middle values and every choice's first
                  entry, so about 40 of 66 started otherwise than designed (a new Transient Shaper or Pitch & Formant did
                  nothing). MIDI Toolkit keeps its neutral start: C minor would be wrong in most songs
  (descriptions)  without what they said about the old web engine and the desktop app: there is one app now
  clip            fifteen presets whose settings were lost when the old app's Clipper was rebuilt (2 Dec 2026): all of
                  them stood at Drive 1 dB, Ceiling -0.3 dB, Shape 40 %, so nine of them sounded the same

  comp, ott, mband  Look-ahead, 0 to 10 ms. They always waited 6 ms; since 24 Dec 2026 nothing unless it is turned up, so a new
                  one adds no latency. A preset leaves the dial as it is
  trans, clip     no latency either: Look-ahead starts at 0 and the presets leave it alone (but the two that are about it);
                  the Clipper starts with a preset of its own, with the filters and the peak stage that need no time. Only its
                  mastering presets keep Linear phase and True peak safe

  python3 tools/native-lab/fx_controls_more.py            adds what native/app/devices/catalog.json lacks
  python3 tools/native-lab/fx_controls_more.py --check    says what it would add, writes nothing

catalog.json is one line, so two branches that change it always conflict: take the other side's file, then run this
again (and fx_presets_more.py). It never changes or removes a control or a preset that is there (but for the lost
Clipper values, only while they are the lost ones, and what live() says), and it keeps every other byte of the file."""
import json, os, re, sys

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


def dial(k, label, lo, hi, default, unit, log=0):
    return {'dial': True, 'k': k, 'l': label, 's': [lo, hi, default, unit, log]}


SYNC = choice('sync', 'Time in', [('free', 'Milliseconds')] + [(n, n) for n in NOTES])

# type: the choices and boxes to add to `sel`
SEL = {
    'delay': [SYNC, box('ping', 'Ping-pong')],
    'tdelay': [SYNC, box('ping', 'Ping-pong')],
    'side': [choice('sync', 'Rate', [(n, n) for n in NOTES], '1/4')],
    'tstop': [box('hold', 'Trigger')],
    'etape': [choice('mode', 'Mode', [('One', 'One echo'), ('Two', 'Two sides'), ('Bounce', 'Bounce'), ('Pattern', 'Pattern')], 'One'),
              choice('empty', 'Empty the loop', [('@kill', 'Empty the loop')])],
    'bnotes': [choice('pg%d' % i, 'Step %d' % (i + 1), [('', 'None')] + [(str(n + 1), r) for n, r in enumerate(['I', 'II', 'III', 'IV', 'V', 'VI', 'VII'])]) for i in range(8)]
              + [choice('prate', 'Each step', [(n, n) for n in ['1/4', '1/2', '1 bar', '2 bars', '4 bars']], '1 bar')]
              + [choice('r%d' % i, 'Ball %d' % i, [('', 'Same')] + [(n, n) for n in ['1/16', '1/8 triplet', '1/8', '1/8 dotted', '1/4 triplet', '1/4', '1/4 dotted', '1/2', '1 bar', '2 bars']]) for i in (2, 3, 4)],
    'util': [choice('bmf', 'Bass mono', [('0', 'Off')] + [(n, n + ' Hz') for n in ['60', '80', '100', '120', '150', '200', '300']], '0')],
    'drive': [choice('mode', 'Model', [(n.lower(), n) for n in ['Tube', 'Tape', 'Soft', 'Rational', 'Fuzz', 'Diode', 'Sine', 'Clip', 'Fold', 'Rectify']], 'rational')],
    'reverb': [choice('psync', 'Pre-delay in', [('free', 'Milliseconds')] + [(n, n) for n in NOTES], 'free')],
    'pcorr': [box('cus', 'Own notes')],
    'trans': [box('bl', 'Low', True), box('bm', 'Mid', True), box('bh', 'High', True)],
    'ftvs': [choice('trig', 'Start', [('song', 'Bar lines'), ('note', 'Notes'), ('audio', 'Hits')]),
             choice('nf', 'Note', [('', 'Every note')]),  # the rest of its list: the notes of the track it starts from
             choice('bnd', 'Bands', [('1', 'Whole'), ('2', '2'), ('3', '3')]),
             choice('bs', 'Follow', [('100', 'Low'), ('010', 'Mid'), ('001', 'High'), ('110', 'Low + Mid'), ('011', 'Mid + High'),
                                     ('101', 'Low + High'), ('111', 'All')])],
}

# type: the dials to add to `p`
LOOK = dial('look', 'Look-ahead', 0, 10, 0, 'ms')
DIALS = {
    'comp': [LOOK],
    'ott': [LOOK],
    'mband': [LOOK],
    'pshift': [dial('mix', 'Mix', 0, 100, 100, '%')],
    'pcorr': [dial('mix', 'Mix', 0, 100, 100, '%')],
    'reson': [dial('mix', 'Mix', 0, 100, 100, '%')],
    'drive': [dial('out', 'Output', -24, 24, 0, 'dB')],
    'afilt': [dial('out', 'Output', -24, 24, 0, 'dB')],
    'duck': [dial('bq', 'Band Q', .5, 12, 4.3, 'f1', 1)],
    'ftvs': [dial('thr', 'Level', -60, 0, -24, 'dB'), dial('x1', 'Low split', 40, 1000, 150, 'Hz', 1),
             dial('x2', 'High split', 800, 12000, 2500, 'Hz', 1)],
}

# type: what a preset of this effect does not set (it stays as the user has it)
KEEPS = {'ftvs': ['thr'], 'comp': ['look'], 'ott': ['look'], 'mband': ['look'], 'trans': ['look']}

# type: what every preset without it gets, so that a preset sounds the same whatever was loaded before it
FILL = {'ftvs': dict(bnd='1'), 'util': dict(bmf='0'), 'reverb': dict(psync='free'), 'duck': dict(bq=4.3), 'drive': dict(mode='rational', out=0), 'afilt': dict(out=0),
        'pcorr': dict(mix=100), 'reson': dict(mix=100)}


def curve(*pts):
    return [dict(x=q[0], y=q[1], c=q[2] if len(q) > 2 else 0) for q in pts]


def gate(steps, wide=.5):
    """a pattern of x and . as a curve: open for `wide` of each x"""
    n, out = len(steps), []
    for i, s in enumerate(steps):
        a, b, m = i / n, (i + 1) / n, (i + wide) / n
        if s == 'x':
            out += [(a, 1), (m - .0001, 1), (m, 0), (b - .0001, 0)] if wide < 1 else [(a, 1), (b - .0001, 1)]
        else:
            out += [(a, 0), (b - .0001, 0)]
    q = [p for i, p in enumerate(out) if i in (0, len(out) - 1) or not out[i - 1][1] == p[1] == out[i + 1][1]]
    return curve(*q[:-1], (1, q[-1][1]))


def vs(cyc, pts, bnd, bs, **more):
    return dict(dict(cyc=cyc, pts=pts, bnd=bnd, bs=bs, depth=100, phase=0, soft=1, smooth=False, snap='16'), **more)


DUCK = curve((0, 0, -.35), (.5, 1), (1, 1))


def taps(patlen, *pat, **more):
    """Echo Tape as a pattern: (1/64 notes from the start, level in %) of each echo, the loop's length in beats"""
    return dict(dict(mode='Pattern', mach='Reel', sync='note', note='1/8', noteR='1/8', time=350, timeR=350, wtype='', warm=25, lheat=50, oheat=0,
                     dshape='', drag=15, drate=.7, dlink=0, glide=0, drive=0, tone=0, fade=30, age=0, duck=0, duckr=300, lowc=140, highc=7500, rep=30, blend=30,
                     level=0, offset=8, spread=110, lean=0, xfeed=0, xbias=0, patshape='Flat', patpan='Alternate', patlen=patlen, swing=0, pulse=0,
                     splace='After', smear=0, ssize=50, unlock=False, pat=[list(q) for q in pat]), **more)

# type: [(id, 'Group|Name', {values})]; a preset sets every control of its effect
PRESETS = {
    'clip': [('live', 'Live|No delay', dict(ceil=-.3, knee=25, os='4x', ph='min', tp=False, match=False, delta=False))],
    # the settings that lie farthest from every older preset and from each other, at their loudness (fx_preset_alike.cpp)
    'drive': [
        ('c-warm-tube', 'Curves|Warm tube', dict(mode='tube', drive=2, tone=4000)),
        ('c-open-tape', 'Curves|Tape, open top', dict(mode='tape', drive=2, bias=-60, mix=60)),
        ('c-soft-lean', 'Curves|Soft and lopsided', dict(mode='soft', drive=5, bias=90, tone=9000, mix=60)),
        ('c-sine-bloom', 'Curves|Sine bloom, dark', dict(mode='sine', drive=2, bias=35, tone=4000)),
        ('c-diode-edge', 'Curves|Diode edge, mixed in', dict(mode='diode', drive=5, bias=35, tone=4000, mix=60)),
        ('c-clip-peaks', 'Curves|Clipped peaks, mixed in', dict(mode='clip', drive=2, tone=9000, mix=60)),
        ('c-bright-fuzz', 'Curves|Bright fuzz, mixed in', dict(mode='fuzz', drive=10, bias=90, mix=60)),
        ('c-metal-folds', 'Curves|Metal folds', dict(mode='fold', drive=35)),
        ('c-fold-bass', 'Curves|Folded bass, dark', dict(mode='fold', drive=12, tone=4000)),
        ('c-octave-up', 'Curves|Octave up', dict(mode='rectify', drive=2)),
        ('c-octave-torn', 'Curves|Octave up, torn', dict(mode='rectify', drive=12, bias=40, tone=9000)),
        ('c-octave-growl', 'Curves|Octave growl', dict(mode='rectify', drive=8, bias=-60, tone=9000)),
    ],
    'etape': [
        ('p-332', 'Patterns|Three three two', taps(2, (12, 100), (24, 80), rep=45)),
        ('p-gallop', 'Patterns|Galloping sixteenths', taps(2, (8, 65), (12, 100), (24, 50), (28, 75), rep=25, patpan='Pairs')),
        ('p-triplet', 'Patterns|Triplets under a straight beat', taps(1, (5.333, 90), (10.667, 60), rep=50, patpan='Wide')),
        ('p-offbeat', 'Patterns|Off-beats only', taps(4, (8, 100), (24, 75), (40, 55), (56, 40), rep=20)),
        ('p-stutter', 'Patterns|Stutter, then space', taps(4, (2, 100), (4, 85), (6, 72), (8, 60), (10, 50), (12, 42), rep=25, patpan='Wide', mach='Clean')),
        ('p-closer', 'Patterns|Closer and closer', taps(4, (16, 100), (28, 90), (37, 80), (44, 72), (49, 64), (53, 56), (56, 50), (58, 45), rep=0, patpan='Sweep right')),
    ],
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
    'ftvs': [
        ('bdlow', 'Single bands|Duck only the lows', vs('1/4', DUCK, '2', '100', x1=150)),
        ('bdsub', 'Single bands|Duck only the sub, short', vs('1/4', curve((0, 0, -.5), (.28, 1), (1, 1)), '2', '100', x1=90)),
        ('bdhole', 'Single bands|Duck the lows, dip the mids', vs('1/4', DUCK, '3', '110', x1=150, x2=2500, depth=70)),
        ('bdmid', 'Single bands|Duck only the mids', vs('1/4', DUCK, '3', '010', x1=200, x2=4000, depth=80)),
        ('bdtop', 'Single bands|Duck only the highs', vs('1/4', DUCK, '2', '001', x1=1000, depth=80)),
        ('bdroll', 'Single bands|Psy roll gap, only the lows', vs('1/4', curve((0, 0), (.25, 0), (.25, 1), (1, 1)), '2', '100', x1=200, soft=.5)),
        ('bg16', 'Single bands|Highs gated in sixteenths', vs('1/4', gate('xxxx', .5), '2', '001', x1=1000)),
        ('bg332', 'Single bands|Highs gated 3 3 2', vs('1/2', gate('x..x..x.', 1), '2', '001', x1=800, snap='16')),
        ('bgmid', 'Single bands|Mids chopped, lows and highs stay', vs('1/2', gate('x.xx.x.x', .9), '3', '010', x1=250, x2=5000)),
        ('btick', 'Single bands|Highs only on the off-beat', vs('1/4', curve((0, 0), (.4999, 0), (.5, 1), (1, .3, .2)), '2', '001', x1=1000)),
        ('btrem', 'Single bands|Shimmer: the highs breathe in eighths', vs('1/8', curve((0, 1), (.5, .2), (1, 1)), '2', '001', x1=1000, smooth=True)),
        ('bswell', 'Single bands|Highs rise over a bar', vs('1', curve((0, 0, .3), (1, 1)), '2', '001', x1=1000)),
        ('bsubout', 'Single bands|Lows out in the last beat of the bar', vs('1', curve((0, 1), (.7499, 1), (.75, 0), (1, 0)), '2', '100', x1=200)),
        ('bopen', 'Single bands|Lows on the beat, highs stay', vs('1/4', curve((0, 1), (.35, 1, .2), (.6, 0), (.97, 0), (1, 1)), '2', '100', x1=200)),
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
    tdelay=tape2 blur=smear phaser=init bnotes=one spec=full loud=spot limit=trans clip=live
    afilt=lpslow filter2=init hall=init sat=init comb=init clouds=init chorus=classic crush=8bit
    gate=kick shaper=g4 arp=up16 ftvs=k4 ftms=fup ftsf=st1 tuner=a440 imager=nat mband=glue
    trans=punch deess=voc vocoder=robot fshift=barber pshift=up12 pcorr=subtle conv=small reson=voc
    tstop=end vdelay=cloud bdelay=ball measure=club crk=draw voice=natural duck=kick etape=plain
    bhole=default prism=default rmat=default fila=default latt=default sdly=zero glue=gentle dbus=warm
    kstone=vocal cortex=default snps=default sing=default'''.split())


def live(cat):
    """what would make a new device late (see the top): returns how many values it put right"""
    done = 0
    for d in cat['fx']:
        if d['type'] == 'trans':
            for q in d['p']:
                if q['k'] == 'look' and q['s'][2] != 0:
                    q['s'][2] = 0
                    done += 1
            for q in d['presets']:
                if 'look' in q['v'] and q['id'] not in ('m-no-look', 'm-full-look'):
                    del q['v']['look']
                    done += 1
        if d['type'] == 'clip':
            for q in d['presets']:
                if 'Master' not in q['name'] and (q['v'].get('ph') != 'min' or q['v'].get('tp') is not False):
                    q['v'].update(ph='min', tp=False)
                    done += 1
    return done


def plain(text):
    """a device's description without where it plays"""
    text = re.sub(r' Plays in (the web engine and in )?421Thalamus\b[^.;]*(; the web engine lets the sound through)?\.', '', text)
    text = re.sub(r', played by 421Thalamus, the native engine( \(silent in the web engine\))?$', '', text)
    return text.replace('AI voice (desktop app): ', 'AI voice: ')


def main():
    check = '--check' in sys.argv
    text = open(PATH, encoding='utf-8').read()
    cat = json.loads(text)
    assert json.dumps(cat, separators=(',', ':'), ensure_ascii=False) == text, 'catalog.json is not in its plain one-line form'
    added = 0
    for d in cat['inst'] + cat['fx']:
        if 'desc' in d and plain(d['desc']) != d['desc']:
            d['desc'] = plain(d['desc'])
            added += 1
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
            v = {q['k']: q['s'][2] for q in d['p'] if q['k'] not in KEEPS.get(t, [])}
            v.update(diff)
            d['presets'].append({'id': pid, 'name': name, 'v': v})
            have.add(pid)
            added += 1
        if t in START and START[t] in have and d.get('start') != START[t]:
            d['start'] = START[t]
            added += 1
        for q in d['presets']:
            for k, x in FILL.get(t, {}).items():
                if k not in q['v']:
                    q['v'][k] = x
                    added += 1
        lost, had = LOST.get(t, ({}, {}))
        for q in d['presets']:
            if q['id'] in had and all(q['v'].get(k) == x for k, x in lost.items()):
                q['v'].update(had[q['id']])
                added += 1
    added += live(cat)
    print(('would add or repair' if check else 'added or repaired'), added, 'controls, presets and starts')
    if added and not check:
        open(PATH, 'w', encoding='utf-8').write(json.dumps(cat, separators=(',', ':'), ensure_ascii=False))


if __name__ == '__main__':
    main()
