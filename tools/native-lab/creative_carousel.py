#!/usr/bin/env python3
"""Group G4's instrument Carousel (carou; Ilja's pick I1, 25 Dec 2026): its entry in native/app/devices/catalog.json and its presets in
native/app/devices/inst_presets.json. The way of tools/native-lab/creative_g5.py, whose functions it uses.

  python3 tools/native-lab/creative_carousel.py            writes both (as often as you like)
  python3 tools/native-lab/creative_carousel.py --check    says whether the files hold what stands here, writes nothing
  python3 tools/native-lab/creative_carousel.py --levels PROGRAM   works out every preset's Volume (creative_g5.py says how) into creative_carousel_levels.json

Both files conflict between branches: take the other side's file, then run creative_g5.py and this again."""
import json, os, re, sys
import creative_g5 as g5
from creative_g5 import dial, choice, song_notes

g5.LEVELS = os.path.join(g5.HERE, 'creative_carousel_levels.json')
STUFF = [('string', 'Strings'), ('comb', 'Steel comb'), ('bell', 'Bells'), ('wood', 'Wood'), ('skin', 'Skins'), ('glass', 'Glass')]
DEVICES = {'carou': dict(
    name='Carousel', group='Physical', color='#e39a5b',
    desc='A turning drum that plays a ring of strings, bells, wood, skins or glass. Every pin turns at its own speed and skips its own places, so a few pins play for minutes without repeating. Turned fast, the plucks melt into a bow.',
    p=[dial('turn', 'Turn', .05, 64, .5, 'rounds', 1), dial('pins', 'Pins', 1, 5, 2, 'n'), dial('gap', 'Pins apart', 0, 11, 3, 'n'), dial('acc', 'Accent', 0, 100, 40, '%'),
       dial('loose', 'Loose', 0, 100, 10, '%'), dial('miss', 'Gaps', 0, 100, 0, '%')]
      + [dial('r%d' % (i + 1), 'Speed %d' % (i + 1), .1, 4, v, 'x', 1) for i, v in enumerate((1, .5, .75, 1.25, .25))]
      + [dial('k%d' % (i + 1), 'Skip %d' % (i + 1), 0, 7, v, 'n') for i, v in enumerate((0, 1, 0, 2, 0))]
      + [dial('rub', 'Rosin', 0, 100, 0, '%'), dial('press', 'Pressure', 0, 100, 40, '%'), dial('strs', 'Places', 3, 12, 8, 'n'), dial('reach', 'Reach', 1, 4, 2, 'oct')]
      + [dial('s%d' % (i + 1), 'Place %d' % (i + 1), -13, 12, 0, 'st') for i in range(12)]
      + [dial('ring', 'Ring', .05, 20, 2.2, 's', 1), dial('bright', 'Bright', 0, 100, 60, '%'), dial('hard', 'Hardness', 0, 100, 65, '%'), dial('place', 'Where', 3, 50, 16, '%'), dial('stiff', 'Stiffness', 0, 100, 5, '%'),
         dial('damp', 'Brush', 0, 100, 0, '%'), dial('bend', 'Pitch fall', 0, 100, 0, '%'), dial('wear', 'Out of tune', 0, 50, 3, 'ct'),
         dial('tick', 'Works', 0, 100, 10, '%'), dial('case', 'Case', 0, 100, 30, '%'), dial('size', 'Case size', 0, 100, 45, '%'), dial('drone', 'Drone', 0, 100, 0, '%'),
         dial('width', 'Width', 0, 100, 85, '%'), dial('whirl', 'Round you', -100, 100, 0, '%'), dial('space', 'Space', 0, 100, 20, '%'), dial('rel', 'Let go', .02, 15, .6, 's', 1),
         dial('vsens', 'Velocity', 0, 100, 60, '%'), dial('tune', 'Tune', -24, 24, 0, 'st'), dial('fine', 'Fine', -100, 100, 0, 'ct'), dial('gain', 'Volume', -24, 12, 0, 'dB')],
    sel=[choice('mat', 'Made of', STUFF, 'string'), choice('mat2', 'Every other', [('same', 'The same')] + STUFF, 'same'), choice('pin', 'The pins', [('pluck', 'Pluck'), ('hit', 'Hit')], 'pluck'),
         choice('tun', 'One key plays', [('oct', 'Octaves'), ('fifth', 'Fifths'), ('pentmin', 'Minor, five notes'), ('pentmaj', 'Major, five notes'), ('maj', 'Major chord'), ('min', 'Minor chord'), ('sus', 'Suspended'), ('maj7', 'Major seventh'), ('min7', 'Minor seventh')], 'pentmin'),
         choice('ord', 'Round the ring', [('up', 'Rising'), ('wave', 'Up and down'), ('zig', 'Low and high'), ('star', 'In leaps'), ('mixed', 'Mixed up')], 'up'),
         choice('fill', 'Fill the ring', [('all', 'All are filled'), ('keys', 'One for each key')], 'all'),
         choice('step', 'One step', [('off', 'As Turn says')] + [(q, q) for q in ('1/2', '1/4', '1/8 dotted', '1/8', '1/8 triplet', '1/16', '1/16 triplet', '1/32')], 'off'),
         choice('dir', 'Way round', [('fwd', 'Forwards'), ('back', 'Backwards'), ('both', 'Against each other')], 'fwd'),
         choice('start', 'Turns with', [('song', 'The song'), ('key', 'The first key')], 'song')] + song_notes('Tuned to', 'Held keys'),
    presets=[
        ('init', 'Default', 'Init', dict(step='1/16', strs=8, pins=2, gap=3, k1=0, r2=.5, k2=1, tun='pentmin', ord='zig', ring=1.5, hard=72, place=12, bright=66, case=60, size=50, space=22, acc=50, loose=0, tick=10)),
        # combs
        ('musicbox', 'Music Box', 'Music boxes', dict(mat='comb', turn=1, pins=2, gap=3, r2=.5, k2=1, tun='pentmaj', ord='star', tune=12, ring=2.4, hard=80, place=12, tick=22, case=55, size=20, space=28, acc=35, wear=4)),
        ('toyshop', 'Toy Shop', 'Music boxes', dict(mat='comb', mat2='bell', step='1/8 triplet', strs=6, pins=2, gap=3, r2=.5, k2=1, tun='maj', ord='zig', tune=12, ring=1.2, hard=84, place=10, wear=2, loose=0, tick=26, case=62, size=22, space=24, acc=60)),
        ('frozenbox', 'Frozen Music Box', 'Music boxes', dict(mat='glass', mat2='comb', step='1/8', strs=8, pins=2, gap=5, r2=.5, k2=0, tun='pentmin', ord='star', tune=12, ring=2, hard=78, place=9, bright=72, wear=3, loose=0, tick=18, case=48, size=25, space=36, acc=40, width=100)),
        ('kalimba', 'Thumb Wheel', 'Music boxes', dict(mat='comb', turn=2, pins=2, gap=5, k1=1, r2=.75, k2=2, tun='pentmin', ord='zig', ring=1.1, hard=42, bright=45, place=30, tick=30, case=80, size=60, space=18, acc=50)),
        # strings
        ('harpb', 'Harp Wheel', 'Strings', dict(step='1/16', strs=12, reach=3, pins=2, gap=6, r2=.5, k2=1, tun='pentmaj', ord='wave', ring=1.4, hard=78, place=14, bright=70, case=55, size=62, width=100, space=28, acc=50, loose=0, tick=6)),
        ('kotob', 'Rain on the Koto', 'Strings', dict(step='1/16', strs=8, reach=2, pins=2, gap=5, dir='both', k1=0, r2=1.5, k2=2, tun='pentmin', ord='star', tune=12, ring=1, hard=90, place=7, bright=74, bend=34, damp=25, case=52, size=32, width=100, space=24, acc=50, loose=0, tick=10)),
        ('guitarclock', 'Clockwork Guitar', 'Strings', dict(turn=2, strs=8, pins=2, gap=5, r2=.5, k2=0, tun='min7', ord='star', ring=1, hard=78, place=9, bright=74, damp=35, case=70, size=62, acc=45, space=14, tick=12)),
        ('hammerb', 'Hammered Storm', 'Strings', dict(pin='hit', step='1/32', strs=8, pins=2, gap=3, k1=1, r2=.5, k2=2, tun='min', ord='zig', reach=3, ring=.8, hard=84, place=20, bright=74, stiff=16, case=60, size=55, width=100, space=22, acc=60, damp=30, loose=0, tick=16)),
        ('spinetb', 'Spider Spinet', 'Strings', dict(mat='string', mat2='comb', step='1/16', strs=7, pins=2, gap=4, dir='both', k1=0, r2=1, k2=2, tun='min', ord='star', tune=12, ring=.7, hard=94, place=6, bright=82, damp=35, case=42, size=28, width=100, space=18, tick=18, acc=55, loose=0)),
        # low
        ('basswheel', 'Bass Wheel', 'Bass', dict(turn=2, strs=8, reach=1, pins=2, gap=2, k1=1, r2=1, k2=2, tun='oct', ord='zig', tune=-12, ring=.45, hard=70, place=9, bright=52, damp=75, case=45, size=85, width=20, space=0, acc=35, loose=0, rel=.08, wear=0, tick=8)),
        ('ironb', 'Iron Bass', 'Bass', dict(pin='hit', step='1/16', strs=8, reach=1, pins=2, gap=1, k1=0, r2=1, k2=3, tun='oct', ord='star', tune=-12, ring=.38, hard=84, place=18, bright=66, stiff=20, damp=75, case=55, size=80, width=22, space=0, loose=0, rel=.07, wear=0, bend=16, tick=10, acc=30)),
        # bells and glass
        ('towerbells', 'Bell Ringers', 'Bells and glass', dict(mat='bell', pin='hit', turn=1, strs=8, pins=2, gap=4, r2=.5, k2=1, tun='pentmaj', ord='wave', ring=1.8, hard=62, bright=55, place=24, tick=12, case=25, size=80, width=100, space=42)),
        ('gardenb', 'Glass Garden', 'Bells and glass', dict(mat='glass', pin='hit', step='1/16', strs=8, pins=2, gap=4, dir='both', k1=0, r2=.5, k2=1, tun='pentmaj', ord='wave', tune=12, reach=3, ring=1.2, hard=86, bright=78, place=8, loose=0, tick=8, case=35, size=25, width=100, space=32, whirl=20, acc=50)),
        ('sparks', 'Sparks off the Rim', 'Bells and glass', dict(mat='bell', mat2='glass', pin='hit', turn=4, strs=12, pins=2, gap=5, k1=2, r2=1.25, k2=4, tun='pentmin', ord='star', tune=12, reach=3, ring=.8, hard=96, bright=85, place=5, tick=0, case=10, width=100, space=36, acc=60, whirl=50)),
        ('pagodab', 'Under the Pagoda', 'Bells and glass', dict(mat='wood', mat2='bell', pin='hit', step='1/8 triplet', strs=8, pins=2, gap=4, k1=0, r2=.5, k2=0, tun='pentmin', ord='star', tune=12, reach=3, ring=1.3, hard=74, bright=70, place=22, bend=8, tick=12, case=48, size=62, width=100, space=34, loose=0, acc=45)),
        # wood
        ('woodwheel', 'Wooden Wheel', 'Wood and skins', dict(mat='wood', pin='hit', turn=2, strs=8, pins=3, gap=3, k1=0, r2=.75, k2=1, r3=.5, k3=2, tun='pentmin', ord='zig', ring=1.6, hard=62, bright=60, place=22, tick=14, case=60, size=45, width=95, space=20, acc=55)),
        ('marimba', 'Two Marimbas', 'Wood and skins', dict(mat='wood', pin='hit', turn=2, strs=12, pins=2, gap=6, dir='both', k1=1, r2=1.5, k2=2, tun='min7', ord='wave', reach=3, ring=2.6, hard=44, bright=48, place=34, tick=5, case=75, size=60, width=100, space=26, acc=30)),
        ('drumring', 'Ring of Drums', 'Wood and skins', dict(mat='skin', pin='hit', turn=2, strs=8, pins=3, gap=3, k1=1, r2=1, k2=2, r3=.5, k3=0, tun='pentmin', ord='zig', tune=-12, ring=1.6, hard=66, bright=55, place=20, bend=55, tick=6, case=35, size=80, width=90, space=18, acc=60, loose=15)),
        ('bonesb', 'Skins and Bones', 'Wood and skins', dict(mat='skin', mat2='wood', pin='hit', step='1/16', strs=8, pins=2, gap=3, k1=0, r2=1.5, k2=2, tun='pentmin', ord='zig', ring=1.1, hard=80, bright=62, place=16, bend=45, tick=22, case=56, size=58, width=100, space=18, acc=60, loose=0)),
        # bowed
        ('fiddles', 'Fiddles in Time', 'Bowed', dict(mat='string', mat2='glass', step='1/8', strs=8, pins=2, gap=4, k1=1, r2=1, k2=1, rub=85, press=26, tun='pentmin', ord='zig', ring=1.1, bright=52, place=18, hard=75, case=62, size=52, width=100, space=30, rel=.35, wear=3, tick=0, acc=30, loose=0)),
        ('bellbows', 'Bowed Bells', 'Bowed', dict(mat='bell', mat2='string', step='1/8', strs=8, pins=3, gap=3, k1=1, r2=.5, k2=0, r3=1, k3=3, rub=70, press=45, tun='pentmaj', ord='zig', tune=12, reach=2, ring=1.8, bright=80, place=14, case=30, size=55, width=100, space=46, rel=.9, wear=3, tick=0, whirl=18, loose=0)),
        ('wetglass', 'Wet Fingers on Glass', 'Bowed', dict(mat='glass', turn=.5, strs=8, pins=4, gap=2, r2=.75, k2=0, r3=.5, k3=0, r4=1.25, k4=1, rub=100, press=55, tun='maj7', ord='mixed', tune=12, ring=2, bright=60, case=20, width=100, space=52, rel=.9, tick=0, whirl=20)),
        ('spintopb', 'Spinning Top', 'Rhythm from your chord', dict(mat='comb', mat2='glass', step='1/32', strs=8, pins=2, gap=4, dir='both', k1=0, r2=.5, k2=0, fill='all', ord='star', tune=12, reach=2, ring=.7, hard=92, place=6, bright=80, case=42, size=24, width=100, space=26, whirl=30, acc=45, loose=0, tick=8, tun='pentmaj')),
        # played by the keys
        ('keywheel', 'Keys on a Wheel', 'Rhythm from your chord', dict(fill='keys', start='key', turn=2, strs=8, pins=2, gap=3, r2=1.5, k2=0, mat='comb', mat2='glass', ring=1.4, hard=82, place=9, bright=70, damp=0, case=50, size=45, width=90, space=20, acc=45, tune=12, tick=14)),
        ('fivepinsb', 'Five Pins, No Repeat', 'Rhythm from your chord', dict(mat='comb', mat2='wood', step='1/16', strs=7, pins=5, gap=3, k1=0, r2=.5, k2=1, r3=1, k3=4, r4=.25, k4=0, r5=2, k5=5, tun='pentmin', ord='star', tune=12, reach=2, ring=1.7, hard=74, bright=72, place=15, bend=30, tick=16, case=55, width=100, space=24, acc=65, loose=0)),
    ])}


# what the help says about every control; the manual page is written from the same words
TIPS = dict(
    turn='How many rounds the drum makes in a bar. Slow is a melody, fast is a roll, and once every place is touched more than about twelve times a second, the plucks melt into a bow',
    pins='How many pins turn inside the ring. Each has its own speed and its own skip list, on the Pins tab',
    gap='How many places lie between one pin and the next when the drum starts',
    acc='The first pin plays loud, the others up to this much softer',
    loose='Worn works: the touches come a little late and not all equally strong',
    miss='How many touches are left out by chance. The song plays the same ones every time',
    **{'r%d' % i: 'How fast pin %d turns, against the drum: 1 is with it, 0.5 half as fast' % i for i in range(1, 6)},
    **{'k%d' % i: 'How many places pin %d passes before it touches one again. 0 touches every one' % i for i in range(1, 6)},
    rub='Rosin on the pins: they hold on to what they touch and bow it. 0 plucks, 100 only bows',
    press='How hard the pins press while they bow: soft and airy, or dense and rough',
    strs='How many things stand round the ring. An odd number and a skip make a pattern that takes long to come back',
    reach='How many octaves the ring climbs before it begins again at the lowest note',
    **{'s%d' % i: 'Tunes place %d up or down in semitones. All the way down the place stands empty and the pins pass it in silence. In the picture: drag it' % i for i in range(1, 13)},
    ring='How long a touched thing rings on. Wood and skins ring shorter than strings, bells longer',
    bright='How long the high tones live beside the low ones',
    hard='What the pins are made of: felt at 0, steel at 100',
    place='Where along its length a thing is touched: at the very end thin and bright, in the middle round and hollow',
    stiff='A stiff string: its overtones stand higher than they should, up to the clang of a bar',
    damp='A brush in front of every pin quiets the thing just before it is touched again. Tight lines, no blur',
    bend='A hard touch starts a little too high and falls into tune, as slack strings and drums do',
    wear='How far each place stands from its note, like an old instrument',
    tick='The knock of the works themselves, heard through the case',
    case='How much of the wooden case is heard',
    size='How large the case is: a cigar box or a wardrobe',
    drone='One low string that is bowed all the while a key is held, on the lowest note',
    width='How far the ring stands around you, left to right',
    whirl='The whole ring turns around you, by this share of the drum\'s own turning. Below 0 it goes the other way',
    space='The room the instrument stands in',
    rel='How long everything takes to fall silent once you let go',
    vsens='How much your touch on the keys makes it louder and brighter',
    tune='Tunes the whole ring, in semitones', fine='Tunes the whole ring, in cents', gain='How loud the instrument is',
    mat='What stands round the ring', mat2='Every other place can be made of something else',
    pin='Pluck pulls a thing aside and lets it go. Hit strikes it like a mallet',
    tun='What one held key puts round the ring. With several keys held, or tuned to the chords, those notes stand there instead',
    ord='In which order the notes stand round the ring: that is the melody the pins play',
    fill='Fill every place, going on in higher octaves, or give each held key one place and leave the rest empty',
    step='How long the drum takes from one place to the next, in time with the song whatever the number of places. Turn then has nothing to say',
    dir='Which way the pins go round. Against each other: every second one goes back',
    start='Turns with the song: the same bar always sounds the same. With the first key: every phrase begins at the first place',
    src='Where the ring takes its notes from: the held keys, the chord lane, the song\'s key, a scale of your own or another track',
    root='The first note of your own scale', scale='Your own scale', srcT='The track whose notes the ring follows')


def main():
    if '--levels' in sys.argv:
        g5.DEVICES.clear(); g5.DEVICES.update(DEVICES)
        g5.work_out(sys.argv[sys.argv.index('--levels') + 1], [])
    levels = json.load(open(g5.LEVELS, encoding='utf-8')) if os.path.exists(g5.LEVELS) else {}
    cat = json.load(open(g5.CATALOG, encoding='utf-8')); was = json.dumps(cat, separators=(',', ':'), ensure_ascii=False)
    text = new = open(g5.PRESETS, encoding='utf-8').read()
    for t, d in DEVICES.items():
        e = g5.entry(t, d); assert {q['k'] for q in e['p'] + e['sel']} == set(TIPS), {q['k'] for q in e['p'] + e['sel']} ^ set(TIPS)
        for q in e['p'] + e['sel']: q['t'] = TIPS[q['k']]
        at = [i for i, q in enumerate(cat['inst']) if q['type'] == t]
        if at: cat['inst'][at[0]] = e
        else: cat['inst'].append(e)
        new = re.sub(r',\n"%s":\{"def".*?\n\]\}' % t, '', new, flags=re.S)
    end = new.rstrip(); assert end.endswith('}')
    new = end[:-1].rstrip() + ''.join(',\n' + g5.block(t, d, levels) for t, d in DEVICES.items()) + '\n}' + new[len(end):]
    json.loads(new); now = json.dumps(cat, separators=(',', ':'), ensure_ascii=False)
    if '--check' in sys.argv:
        ok = was == now and text == new
        print('catalog.json and inst_presets.json', 'hold Carousel' if ok else 'lack something of Carousel: run this without --check'); sys.exit(0 if ok else 1)
    open(g5.CATALOG, 'w', encoding='utf-8').write(now); open(g5.PRESETS, 'w', encoding='utf-8').write(new)
    print('written:', ', '.join('%s (%d dials, %d choices, %d presets)' % (d['name'], len(d['p']), len(d['sel']), len(d['presets'])) for d in DEVICES.values()))


if __name__ == '__main__':
    main()
