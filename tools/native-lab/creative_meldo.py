#!/usr/bin/env python3
"""The two-part synth (type meldo, Ilja's picks on the page "Two sounds in one", 25 Dec 2026): its entry in native/app/devices/catalog.json
and its presets in native/app/devices/inst_presets.json. Works like creative_g5.py, whose helpers it uses:

  python3 tools/native-lab/creative_meldo.py                     writes both (run it as often as you like)
  python3 tools/native-lab/creative_meldo.py --check             says whether the files hold what stands here
  python3 tools/native-lab/creative_meldo.py --levels PROGRAM    works out every preset's Volume into creative_meldo_levels.json

It also writes the page of the manual, from the words the app shows. NAME is the shown name; the type stays meldo whatever it is called."""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import creative_g5 as g5
from creative_g5 import dial, choice, song_notes

NAME = 'Khartoum'          # where the Blue and the White Nile become one river; Ilja has not decided yet
ENGINES = [('shape', 'Shape'), ('swarm', 'Swarm'), ('sync', 'Twin sync'), ('bend', 'Bend'), ('rubber', 'Rubber'), ('arcade', 'Arcade'), ('endless', 'Endless'), ('skin', 'Skin'),
           ('kick', 'Kick storm'), ('dust', 'Dust loop'), ('modem', 'Modem'), ('rain', 'Rain'), ('breath', 'Breath'), ('chord', 'Chord key'), ('reed', 'Reed'), ('papel', 'Papel picado')]
FILTERS = [('none', 'Off'), ('clean', 'Clean'), ('soft', 'Soft'), ('crunch', 'Crunch'), ('switched', 'Switched'), ('inkey', 'In key'), ('phaser', 'Phaser'), ('comb', 'Comb'), ('vowel', 'Vowel'), ('crush', 'Crush')]
LOOPS = [('once', 'Once'), ('loop', 'Round and round'), ('pulse', 'Again from nothing')]
WAVES = [('sine', 'Sine'), ('tri', 'Triangle'), ('saw', 'Saw'), ('square', 'Square'), ('ramp', 'Ramp'), ('wander', 'Wander'), ('alternate', 'Alternate'), ('euclid', 'Euclid'), ('pulses', 'Pulses')]
TOOLS = [('none', 'None'), ('fold', 'Fold'), ('steps', 'Steps'), ('smooth', 'Smooth'), ('push', 'Push'), ('gate', 'On or off'), ('hold', 'Hold'), ('ripple', 'Ripple'), ('spring', 'Spring'), ('dice', 'Dice'), ('mirror', 'Mirror')]
SYNC = [('off', 'Free'), ('8', '8 bars'), ('4', '4 bars'), ('2', '2 bars'), ('1', '1 bar'), ('1/2', '1/2'), ('1/4d', '1/4 dotted'), ('1/4', '1/4'), ('1/8d', '1/8 dotted'), ('1/8', '1/8'), ('1/8t', '1/8 triplet'), ('1/16', '1/16'), ('1/32', '1/32')]
FROM = [('none', 'None'), ('lfo1', 'LFO 1'), ('lfo2', 'LFO 2'), ('env', 'Envelope'), ('vel', 'Velocity'), ('key', 'Key'), ('time', 'Time'), ('spread', 'Spread'), ('random', 'Random'), ('wheel', 'Mod wheel'), ('press', 'Pressure'), ('slide', 'Slide'), ('enva', 'A envelope'), ('envb', 'B envelope')]
TO = [('none', 'None'), ('pitch', 'Pitch'), ('pitcha', 'A pitch'), ('pitchb', 'B pitch'), ('ax', 'A first dial'), ('ay', 'A second dial'), ('bx', 'B first dial'), ('by', 'B second dial'), ('melt', 'Melt'), ('into', 'A into B'), ('cuta', 'A cutoff'), ('cutb', 'B cutoff'),
      ('resa', 'A resonance'), ('resb', 'B resonance'), ('ma', 'A filter dial'), ('mb', 'B filter dial'), ('leva', 'A level'), ('levb', 'B level'), ('pan', 'Pan'), ('rate1', 'LFO 1 speed'), ('rate2', 'LFO 2 speed'), ('drive', 'Drive')]


def half(h, x, y, cut):
    n = h.upper() + ' '
    return [dial(h + 'x', n + 'first', 0, 100, x, '%'), dial(h + 'y', n + 'second', 0, 100, y, '%'), dial(h + 'oct', n + 'octave', -3, 3, 0, 'n'), dial(h + 'semi', n + 'semitones', -12, 12, 0, 'st'),
            dial(h + 'fin', n + 'fine', -100, 100, 0, 'ct'), dial(h + 'cut', n + 'cutoff', 20, 20000, cut, 'Hz', 1), dial(h + 'res', n + 'resonance', 0, 100, 10, '%'), dial(h + 'm', n + 'filter dial', 0, 100, 0, '%'),
            dial(h + 'lev', n + 'level', 0, 100, 80, '%'), dial(h + 'pan', n + 'pan', -100, 100, 0, '%'), dial(h + 'att', n + 'attack', .001, 10, .004, 's', 1), dial(h + 'dec', n + 'decay', .003, 10, .8, 's', 1),
            dial(h + 'sus', n + 'sustain', 0, 100, 70, '%'), dial(h + 'rel', n + 'release', .003, 15, .3, 's', 1)]


def half_choices(h, eng):
    n = h.upper() + ' '
    return [choice(h + 'eng', n + 'sound', ENGINES, eng), choice(h + 'ft', n + 'filter', FILTERS, 'clean'), choice(h + 'lp', n + 'envelope', LOOPS, 'once')]


def lfo(i, rate, wave):
    k, n = 'l%d' % i, 'LFO %d ' % i
    return ([dial(k + 'r', n + 'speed', .02, 200, rate, 'Hz', 1), dial(k + 'a', n + 'shape', 0, 100, 50, '%'), dial(k + 'p', n + 'tool 1', 0, 100, 50, '%'), dial(k + 'q', n + 'tool 2', 0, 100, 50, '%')],
            [choice(k + 'w', n + 'wave', WAVES, wave), choice(k + 's', n + 'in time', SYNC, 'off'), choice(k + 'f', n + 'first tool', TOOLS, 'none'), choice(k + 'g', n + 'second tool', TOOLS, 'none'),
             choice(k + 'k', n + 'starts', [('note', 'On every note'), ('song', 'Runs with the song')], 'note')])


L1, L2 = lfo(1, 1, 'sine'), lfo(2, .3, 'tri')


def table(*rows):
    """the table's rows of a preset: (from, to, amount)"""
    o = {}
    for i, (a, b, m) in enumerate(rows):
        o['ms%d' % i], o['mt%d' % i], o['ma%d' % i] = a, b, m
    return o


# short names for what presets say often
def a(**k): return {'a' + q: v for q, v in k.items()}
def b(**k): return {'b' + q: v for q, v in k.items()}
def env(att, dec, sus, rel): return dict(att=att, dec=dec, sus=sus, rel=rel)
def p(*parts, **k):
    o = {}
    for q in parts:
        o.update(q)
    o.update(k)
    return o


DEVICES = {'meldo': dict(
    name=NAME, group='Synths', color='#e0703a',
    desc='Two whole sounds in one note, A and B, and one dial that melts one into the other. Sixteen sounds for each half, nine filters, and A can bend, ring or break B.',
    p=half('a', 60, 30, 4000) + half('b', 25, 12, 9000)
      + [dial('melt', 'Melt', 0, 100, 50, '%'), dial('hard', 'Harder', -100, 100, 0, '%'), dial('long', 'Longer', -100, 100, 0, '%'), dial('after', 'Takes', .01, 20, 1, 's', 1), dial('into', 'A into B', 0, 100, 0, '%'),
         dial('zkey', 'Border', 24, 96, 60, 'st'), dial('zsoft', 'Soft border', 0, 24, 5, 'st'), dial('uni', 'Copies', 1, 4, 1, 'n'), dial('det', 'Detune', 0, 100, 14, 'ct'), dial('width', 'Width', 0, 100, 60, '%'), dial('glide', 'Glide', 0, 4, 0, 's')]
      + L1[0] + L2[0]
      + [dial('matt', 'Env attack', .001, 10, .001, 's', 1), dial('mdec', 'Env decay', .003, 10, .4, 's', 1), dial('msus', 'Env sustain', 0, 100, 0, '%'), dial('mrel', 'Env release', .003, 15, .3, 's', 1),
         dial('drive', 'Drive', 0, 100, 0, '%'), dial('tone', 'Tone', -100, 100, 0, '%'), dial('space', 'Space', 0, 100, 15, '%'), dial('vsens', 'Velocity', 0, 100, 50, '%'), dial('tune', 'Tune', -24, 24, 0, 'st'), dial('gain', 'Volume', -24, 12, 0, 'dB')]
      + [dial('ma%d' % i, 'Amount %d' % (i + 1), -100, 100, 50, '%') for i in range(16)],
    sel=half_choices('a', 'shape') + half_choices('b', 'bend')
        + [choice('way', 'Melt is', [('fade', 'A fade'), ('split', 'Low tones A, high tones B'), ('start', 'A begins, B goes on'), ('open', 'A opens B')], 'fade'),
           choice('how', 'A into B', [('bend', 'Bends its pitch'), ('ring', 'Rings with it'), ('sync', 'Starts it anew'), ('break', 'Breaks it')], 'bend'),
           choice('zone', 'Keys', [('off', 'Both everywhere'), ('on', 'Low keys A, high keys B')], 'off'), choice('stk', 'Copies stand', [('near', 'Beside the note'), ('key', 'On notes of the key')], 'near'),
           choice('gst', 'Glide goes', [('free', 'Smoothly'), ('key', 'In steps of the key')], 'free'), choice('pst', 'Pitch moves', [('free', 'Smoothly'), ('key', 'In steps of the key')], 'free'), choice('play', 'Play', [('poly', 'Chords'), ('mono', 'One note, legato')], 'poly')]
        + L1[1] + L2[1] + [choice('copy', 'LFO 2 is', [('off', 'Its own'), ('later', 'LFO 1, a quarter later'), ('flip', 'LFO 1 upside down'), ('twice', 'LFO 1 twice as fast')], 'off'), choice('mlp', 'Envelope', LOOPS, 'once')]
        + [choice('m%s%d' % (q, i), '%s %d' % (n, i + 1), o, 'none') for i in range(16) for q, n, o in (('s', 'From', FROM), ('t', 'To', TO))]
        + [dict(c, **({'def': 'song'} if c['k'] == 'src' else {})) for c in song_notes('Notes of', 'Off')],
    presets=[
        ('init', 'Default', 'Init', {}),
        ('twowaters', 'Two Waters', 'Pad', p(a(eng='swarm', x=35, y=22, cut=1500, **env(1.1, 3, 90, 2.6)), b(eng='endless', x=57, y=45, oct=0, cut=7000, **env(1.8, 3, 90, 3.2)), table(('lfo1', 'melt', 45), ('lfo2', 'cuta', 12), ('time', 'melt', 20)), l1s='4', l2r=.11, uni=2, det=9, width=95, space=55, melt=45)),
        ('slowglass', 'Slow Glass', 'Pad', p(a(eng='chord', x=8, y=30, cut=2600, **env(.9, 3, 85, 2.8)), b(eng='bend', x=22, y=36, cut=9000, ft='phaser', res=45, m=35, **env(1.6, 3, 80, 3)), table(('lfo1', 'cutb', 22), ('lfo2', 'ay', 0), ('spread', 'bx', 14)), l1r=.09, uni=2, det=7, width=90, space=60, melt=48)),
        ('choirmask', 'Choir Behind a Mask', 'Pad', p(a(eng='reed', x=32, y=70, ft='vowel', cut=1000, res=45, m=10, **env(.6, 3, 90, 1.8)), b(eng='swarm', x=50, y=18, ft='vowel', cut=1300, res=30, m=55, **env(1, 3, 90, 2.2)), table(('lfo1', 'ma', 22), ('lfo2', 'mb', 25), ('random', 'pitch', 1)), l1r=.17, l2r=.12, uni=3, det=11, width=100, space=58, melt=50)),
        ('bowedline', 'Bowed Line', 'Strings', p(a(eng='swarm', x=18, y=12, cut=3600, **env(.16, 2, 90, .7)), b(eng='reed', x=55, y=35, cut=5200, lev=60, **env(.05, 1.2, 60, .6)), table(('lfo1', 'pitch', 1.2), ('time', 'melt', -18), ('vel', 'cuta', 16)), l1r=5.3, uni=2, det=12, width=90, space=44, melt=42)),
        ('harvester', 'Harvester', 'Lead', p(a(eng='sync', x=28, y=22, cut=5200, res=22, **env(.003, .5, 85, .18)), b(eng='shape', x=72, y=70, cut=2400, res=25, **env(.003, .6, 80, .2)), table(('env', 'ax', 45), ('lfo1', 'pitch', 1), ('env', 'cutb', 25)), l1r=5.6, mdec=.7, drive=38, glide=.05, play='mono', space=26, melt=46)),
        ('harder', 'Play It Harder', 'Lead', p(a(eng='rubber', x=30, y=25, cut=3800, **env(.004, .7, 75, .22)), b(eng='sync', x=60, y=42, cut=8000, res=18, **env(.002, .5, 80, .2)), hard=100, melt=48, drive=30, vsens=35, glide=.04, space=28, uni=2, det=9, width=70)),
        ('stairlead', 'Stairs in Key', 'Lead', p(a(eng='shape', x=66, y=10, cut=4600, res=25, **env(.003, .5, 80, .2)), b(eng='arcade', x=30, y=60, cut=6500, **env(.003, .5, 70, .2)), gst='key', glide=.45, play='mono', melt=30, drive=20, space=30)),
        ('wetknife', 'Wet Knife', 'Lead', p(a(eng='bend', x=48, y=22, ft='comb', cut=440, res=50, m=70, **env(.002, .8, 70, .25)), b(eng='bend', x=60, y=48, cut=5200, res=20, **env(.002, .4, 65, .2)), into=22, how='bend', melt=58, space=28, play='mono', glide=.03)),
        ('rubberbass', 'Rubber Floor', 'Bass', p(a(eng='rubber', x=55, y=60, oct=-1, lev=100, cut=900, res=25, **env(.001, .16, 0, .04)), b(eng='shape', x=5, y=0, oct=-1, lev=100, cut=600, **env(.001, .2, 0, .05)), table(('env', 'cuta', 45), ('env', 'ax', 20)), mdec=.09, drive=35, melt=38, space=0, vsens=30, play='mono')),
        ('jawbass', 'Loose Jaw', 'Bass', p(a(eng='shape', x=70, y=0, oct=-1, lev=100, ft='vowel', cut=700, res=65, m=0, **env(.001, .19, 0, .04)), b(eng='bend', x=35, y=12, oct=-1, lev=100, cut=1600, res=20, **env(.001, .15, 0, .04)), table(('env', 'ma', 70), ('env', 'cutb', 30)), mdec=.16, drive=55, melt=45, space=0, vsens=30, play='mono')),
        ('brokenbass', 'Breaks When Pushed', 'Bass', p(a(eng='sync', x=20, y=35, oct=-1, lev=100, cut=2000, **env(.001, .15, 0, .04)), b(eng='shape', x=30, y=0, oct=-1, lev=100, cut=1300, res=30, **env(.001, .17, 0, .04)), table(('vel', 'into', 45), ('env', 'cutb', 35)), how='break', into=20, mdec=.08, melt=70, drive=40, space=0, play='mono')),
        ('ironbass', 'Iron Tide', 'Bass', p(a(eng='modem', x=30, y=0, oct=-1, lev=100, ft='switched', cut=700, res=45, m=30, **env(.001, .18, 0, .04)), b(eng='shape', x=0, y=0, oct=-1, lev=100, cut=400, **env(.001, .2, 0, .05)), table(('env', 'cuta', 40),), mdec=.12, drive=45, melt=52, space=0, vsens=25, play='mono')),
        ('groundwater', 'Groundwater', 'Sub bass', p(a(eng='shape', x=0, y=0, oct=-1, lev=100, ft='soft', cut=300, **env(.002, .22, 20, .05)), b(eng='rubber', x=20, y=20, oct=-1, cut=260, lev=60, **env(.001, .09, 0, .04)), melt=30, space=0, drive=12, vsens=20, play='mono')),
        ('thumb', 'Thumb Piano Twice', 'Pluck', p(a(eng='skin', x=42, y=75, cut=7000, **env(.001, .9, 0, .3)), b(eng='rubber', x=18, y=10, oct=1, cut=5000, **env(.001, .35, 0, .2)), table(('random', 'ay', 10), ('vel', 'cuta', 15)), melt=34, space=32)),
        ('tinrain', 'Tin Rain', 'Pluck', p(a(eng='arcade', x=5, y=0, cut=3000, res=30, **env(.001, .16, 0, .1)), b(eng='breath', x=62, y=78, cut=12000, **env(.001, .12, 0, .12)), table(('env', 'cuta', 40), ('random', 'pan', 60)), mdec=.07, melt=42, space=40, way='start')),
        ('twokeys', 'Two Keyboards', 'Keys', p(a(eng='bend', x=24, y=12, cut=4200, **env(.002, 1.8, 20, .3)), b(eng='bend', x=18, y=72, oct=1, cut=8000, **env(.001, 1.1, 0, .4)), table(('vel', 'ax', 22), ('lfo1', 'pan', 14)), hard=35, melt=32, l1r=3.6, space=24, vsens=75)),
        ('lowhigh', 'Left Hand, Right Hand', 'Keys', p(a(eng='rubber', x=35, y=25, oct=0, cut=1400, res=15, **env(.002, .5, 30, .12)), b(eng='chord', x=12, y=20, oct=0, cut=3600, **env(.004, 1.5, 40, .5)), zone='on', zkey=55, zsoft=3, melt=50, space=26)),
        ('coldbell', 'Cold Bell', 'Bell', p(a(eng='bend', x=38, y=95, cut=9000, **env(.001, 2.6, 0, 1.8)), b(eng='skin', x=80, y=95, oct=1, cut=14000, lev=60, **env(.001, 3, 0, 2)), table(('env', 'ax', 25),), mdec=1.2, melt=40, space=50)),
        ('strungkey', 'Strung in Key', 'Bell', p(a(eng='breath', x=45, y=0, ft='inkey', cut=700, res=88, m=15, **env(.001, .05, 0, 3)), b(eng='rain', x=25, y=55, ft='inkey', cut=1100, res=75, m=10, lev=70, **env(.02, 1.5, 30, 2.5)), asus=60, adec=4, melt=35, space=48)),
        ('goldhorns', 'Two Horns', 'Brass', p(a(eng='shape', x=60, y=26, cut=700, res=8, **env(.05, .9, 82, .22)), b(eng='reed', x=30, y=50, cut=3000, **env(.03, .8, 75, .2)), table(('env', 'cuta', 42), ('vel', 'cuta', 14), ('lfo1', 'pitch', .8)), matt=.06, mdec=.9, msus=45, l1r=5, uni=2, det=8, width=60, drive=22, melt=38, space=28)),
        ('chordstab', 'Chord in a Key', 'Stab', p(a(eng='chord', x=66, y=40, cut=900, res=25, **env(.001, .3, 0, .16)), b(eng='chord', x=95, y=75, ft='phaser', cut=1200, res=50, m=30, **env(.001, .2, 0, .16)), table(('env', 'cuta', 48),), mdec=.16, drive=25, melt=36, space=46)),
        ('papelarp', 'Paper Flags', 'Arp', p(a(eng='papel', x=40, y=20, cut=4200, res=20, **env(.001, .16, 0, .08)), b(eng='papel', x=80, y=45, oct=1, cut=7000, **env(.001, .1, 0, .08)), table(('lfo1', 'ax', 55), ('lfo2', 'melt', 40)), l1w='euclid', l1s='1', l1k='song', l2s='2', l2k='song', melt=42, space=34)),
        ('pulsegate', 'Runs by Itself', 'Arp', p(a(eng='arcade', x=78, y=8, cut=2400, res=30, lp='pulse', **env(.001, .22, 0, .1)), b(eng='swarm', x=30, y=15, cut=1800, lp='pulse', **env(.03, .41, 0, .2)), table(('lfo1', 'cuta', 28), ('lfo1', 'melt', 35)), l1s='1', l1w='alternate', melt=40, space=38)),
        ('dustroad', 'Dust Road', 'Texture', p(a(eng='dust', x=30, y=55, cut=2600, **env(.9, 3, 90, 2.5)), b(eng='rain', x=45, y=35, cut=12000, lev=90, **env(1.4, 3, 90, 3)), table(('lfo1', 'ax', 18), ('lfo2', 'by', 30)), l1w='wander', l1r=.3, l2r=.07, uni=2, det=16, width=100, melt=48, space=62)),
        ('waterroom', 'Wet Cave', 'Texture', p(a(eng='rain', x=20, y=70, ft='comb', cut=180, res=60, m=30, **env(.3, 3, 90, 3)), b(eng='breath', x=30, y=60, ft='inkey', cut=500, res=80, m=20, **env(1.5, 3, 90, 3)), table(('lfo1', 'bx', 25),), l1w='wander', l1r=.2, melt=52, space=75, width=100)),
        ('dialin', 'Dial In', 'FX', p(a(eng='modem', x=60, y=60, cut=6000, **env(.01, 1, 90, .5)), b(eng='kick', x=30, y=80, cut=5000, **env(.01, 1, 90, .5)), table(('lfo1', 'ay', 60), ('lfo1', 'pitchb', 60), ('lfo2', 'melt', 90)), pst='key', l1w='wander', l1r=7, l1f='hold', l1p=30, l2w='square', l2r=2.3, l2f='dice', melt=50, space=36)),
        ('neverlands', 'Never Lands', 'FX', p(a(eng='endless', x=8, y=60, cut=16000, **env(.6, 3, 100, 2)), b(eng='endless', x=92, y=45, oct=1, cut=16000, **env(.6, 3, 100, 2)), table(('lfo1', 'melt', 60), ('lfo2', 'cuta', 20)), l1s='4', melt=30, space=60, width=100, uni=2, det=12)),
        ('stormkick', 'Storm Coming', 'FX', p(a(eng='kick', x=45, y=70, oct=-2, cut=3000, res=20, **env(.02, 3, 90, .8)), b(eng='swarm', x=90, y=90, cut=400, res=40, **env(2, 3, 100, 1.5)), table(('time', 'cutb', 55), ('time', 'ax', 40), ('lfo1', 'levb', 40)), long=70, after=5, l1s='1/16', l1w='square', l1f='smooth', l1p=10, melt=12, drive=40, space=50)),
    ])}


def half_tips(n, o):
    return dict(
        eng='Which of the sixteen sounds %s makes. Each one uses the first and the second dial in its own way: the picture says how' % n,
        x='The main dial of the sound that %s makes: from round to hard, from dull to bright, from short to long. The picture says what it does right now' % n,
        y='The other dial of the sound that %s makes. The picture says what it does right now' % n,
        oct='Moves %s up or down in whole octaves' % n, semi='Moves %s up or down in half steps, for a chord of two notes from one key' % n, fin='Moves %s a little beside %s, so they float against each other' % (n, o),
        ft="The filter of %s: Clean and Soft, two that break the sound on purpose, one whose strings ring in the song's key, and four effects that live inside each note" % n,
        cut="Where the filter works. In key: the middle of its strings. Comb: the pitch it sings", res='How strongly it rings there. In key and Comb: how long it goes on',
        m='What the filter has besides: Clean and Soft go from low over band to high, Crunch bends, Switched and Crush get rougher, Phaser spreads, Comb gets brighter, Vowel goes from A to U',
        lev='How loud %s is' % n, pan='Where %s stands, left or right' % n, lp='Once: up, down, stay, let go. Round and round: up and down again and again while the key is down. Again from nothing: the same, silent each time',
        att='How long %s takes to come in' % n, dec='How long it takes to fall to Sustain. In a loop: how long each round takes', sus='How loud %s stays while the key is held' % n, rel='How long %s goes on after the key' % n)


def lfo_tips(n, other):
    return dict(w='The shape of the movement. The last five do more than go up and down: they rise once, wander, take turns, play a rhythm or come in bursts', s='Holds the movement to the song: one round lasts this long',
                k='Whether each note starts the movement anew, or it runs on with the song', r='How fast it goes round. Past about 20 a second you no longer hear it move, you hear a tone',
                a='What the five special shapes have to turn: how bent, how much rest, how many hits', f='The first tool in the workshop: it changes the movement before it moves anything', g='The second tool, after the first one',
                p='How much the first tool does', q='How much the second tool does')


TIPS = {h + k: v for h, n, o in (('a', 'A', 'B'), ('b', 'B', 'A')) for k, v in half_tips(n, o).items()}
TIPS.update({'l%d%s' % (i, k): v for i in (1, 2) for k, v in lfo_tips(i, 3 - i).items()})
TIPS.update(
    melt='From A to B. Left you hear only A, right only B, and between them the two become one',
    way='What Melt does. A fade; or A keeps the low tones and B the high ones; or A plays the beginning of the note and B goes on; or B sounds only while A is loud',
    hard='How hard you play moves Melt: to the right, hard notes lean to B and soft ones to A. To the left, the other way round',
    long='How long you hold a note moves Melt: the note turns into the other sound while it lasts', after='How long Longer takes to arrive',
    into='A works on B before you hear it. A little gives B life, a lot turns it into something new', how='What A does to B: it bends its pitch, rings with it, starts its wave anew, or breaks both together',
    zone='Low keys play A and high keys play B, so one track is two instruments', zkey='The key where A ends and B begins. 60 is the C in the middle', zsoft='How many keys both share round the border. At 0 it is a hard line',
    uni='How many copies of the whole sound a note has', stk="Where the copies stand: right beside the note, or on other notes of the song's key, so one key plays a chord that always fits", det="How far apart they are. On notes of the key: how many steps lie between them",
    width='How far the copies spread to the left and right', play='Chords, or one note at a time that glides on without starting anew', glide='How long the way from one note to the next takes', gst="Glide slides, or it walks over the notes of the song's key",
    pst="When something in the table moves the pitch: it slides, or it jumps from note to note in the song's key", copy='LFO 2 can do what LFO 1 does with one thing changed: a quarter later, upside down, or twice as fast',
    mlp='The extra envelope that moves things in the table: once, or round and round', matt='How long the extra envelope takes to rise', mdec='How long it takes to fall. In a loop: how long each round takes', msus='Where it stays while the key is held', mrel='How long it takes to fall after the key',
    drive='Pushes each note on its own into a soft limit: thicker and louder, and chords stay clear', tone='One dial for the whole note: to the left darker, to the right thinner', space='A soft room round the sound', vsens='How much softer a soft key is',
    tune='Moves the whole instrument in half steps', gain='How loud the whole instrument is',
    src="Whose notes everything that says 'key' uses: the song's key, its chords, a scale of its own or another track", root='The first note of the scale', scale='Which scale', srcT='The track whose notes are used')
for _i in range(16):
    TIPS['ms%d' % _i], TIPS['mt%d' % _i], TIPS['ma%d' % _i] = 'What moves it. Spread gives each copy of a note another amount, Random gives each note another', 'What is moved', 'How far, and which way: to the left it goes the other way'


def manual():
    """docs/manual/khartoum.md, from the same words the app shows"""
    d = DEVICES['meldo']; unit = lambda s: '%g to %g%s' % (s[0], s[1], '' if s[3] == 'n' else ' ' + s[3])
    order = {q['k']: q for q in d['p'] + d['sel']}
    def lines(keys):
        o = []
        for k in keys:
            q = order[k]
            o.append('- **%s** (`%s`, starts at `%g`): %s.' % (q['l'], unit(q['s']), q['s'][2], TIPS[k]) if 's' in q else '- **%s** (%s): %s.' % (q['l'], ', '.join(b for _, b in q['o']) if len(q['o']) < 12 else '%d to pick from' % len(q['o']), TIPS[k]))
        return '\n'.join(o)
    H = ['eng', 'x', 'y', 'oct', 'semi', 'fin', 'ft', 'cut', 'res', 'm', 'lp', 'att', 'dec', 'sus', 'rel', 'lev', 'pan']
    L = ['w', 's', 'k', 'r', 'a', 'f', 'g', 'p', 'q']
    import re
    eng = re.findall(r'\{"([^"]+)", "([^"]+)", "([^"]+)", "([^"]+)"\}', open(os.path.join(HERE, '..', '..', 'native', 'engine', 'core', 'macro_osc.h'), encoding='utf-8').read())
    assert len(eng) == 16
    return """# %s: a plain-language guide

%s holds **two whole sounds in one note**. They are called A and B. One dial, **Melt**, turns one into the other, and on the way they can do things to each other.

## In a minute
1. **Hold a note and pull the point on the line at the bottom of the picture** from A to B. That is Melt.
2. **Drag inside a half of the picture.** Left and right is the main dial of that sound, up and down the second. The wave you see is the wave it makes.
3. **Click the name of a half** to pick another of the sixteen sounds. **Click the die** to roll that half: the other one stays as it is.
4. **Turn up A into B.** Now A bends, rings, restarts or breaks B, and you get sounds that neither has alone.
5. **Set Harder to 100 %%** and play soft and hard: the sound changes its nature with your hand.

## The sixteen sounds
%s

## Melt
%s

## Each half (A and B have the same)
%s

## Movement
%s

LFO 2 has the same dials. The **Table** connects sixteen times something that moves with something that is moved: pick From and To, then the amount.

%s

## The whole note
%s

## Presets
%s.
""" % (NAME, NAME, '\n'.join('- **%s**: %s. First dial: %s. Second dial: %s.' % (a, t, x[0].lower() + x[1:], y[0].lower() + y[1:]) for a, x, y, t in eng),
        lines(['melt', 'way', 'hard', 'long', 'after', 'into', 'how', 'zone', 'zkey', 'zsoft']), lines(['a' + k for k in H]),
        lines(['l1' + k for k in L]), lines(['copy', 'mlp', 'matt', 'mdec', 'msus', 'mrel']),
        lines(['uni', 'stk', 'det', 'width', 'play', 'glide', 'gst', 'pst', 'src', 'root', 'scale', 'srcT', 'drive', 'tone', 'space', 'vsens', 'tune', 'gain']), ', '.join('**%s** (%s)' % (q[1], q[2]) for q in d['presets']))


def setup():
    g5.DEVICES, g5.FX, g5.LEVELS = DEVICES, {}, os.path.join(HERE, 'creative_meldo_levels.json')
    g5.add_flock = lambda cat, text: text
    plain = g5.entry
    def entry(t, d):
        e = plain(t, d); keys = {q['k'] for q in e['p'] + e['sel']}; assert keys == set(TIPS), keys ^ set(TIPS)
        e['p'], e['sel'] = [dict(q, t=TIPS[q['k']]) for q in e['p']], [dict(q, t=TIPS[q['k']]) for q in e['sel']]
        return e
    g5.entry = entry


if __name__ == '__main__':
    setup()
    if '--check' not in sys.argv:
        open(os.path.join(HERE, '..', '..', 'docs', 'manual', NAME.lower() + '.md'), 'w', encoding='utf-8').write(manual())
    g5.main()
