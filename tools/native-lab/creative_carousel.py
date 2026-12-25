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
         choice('dir', 'Way round', [('fwd', 'Forwards'), ('back', 'Backwards'), ('both', 'Against each other')], 'fwd'),
         choice('start', 'Turns with', [('song', 'The song'), ('key', 'The first key')], 'song')] + song_notes('Tuned to', 'Held keys'),
    presets=[
        ('init', 'Default', 'Init', {}),
        # combs
        ('musicbox', 'Music Box', 'Music boxes', dict(mat='comb', turn=1, pins=2, gap=3, r2=.5, k2=1, tun='pentmaj', ord='star', tune=12, ring=2.4, hard=80, place=12, tick=22, case=55, size=20, space=28, acc=35, wear=4)),
        ('waltz', 'Attic Waltz', 'Music boxes', dict(mat='comb', turn=1.5, strs=6, pins=3, gap=2, k1=2, r2=1, k2=1, r3=.5, k3=0, tun='min', ord='zig', tune=12, ring=1.8, hard=72, wear=16, loose=25, tick=35, case=65, size=30, space=30)),
        ('winddown', 'Winding Down', 'Music boxes', dict(mat='comb', mat2='glass', turn=.75, strs=10, pins=2, gap=7, r2=.33, k2=0, tun='maj7', ord='mixed', tune=12, ring=2.8, hard=60, wear=20, loose=60, miss=25, tick=30, case=50, size=35, space=45)),
        ('kalimba', 'Thumb Wheel', 'Music boxes', dict(mat='comb', turn=2, pins=2, gap=5, k1=1, r2=.75, k2=2, tun='pentmin', ord='zig', ring=1.1, hard=42, bright=45, place=30, tick=30, case=80, size=60, space=18, acc=50)),
        # strings
        ('harpwheel', 'Harp Wheel', 'Strings', dict(turn=1.3334, strs=12, reach=3, pins=2, gap=6, r2=.5, k2=2, tun='maj7', ord='wave', ring=2.2, hard=55, place=26, bright=62, case=35, size=70, width=100, space=38, tick=4)),
        ('koto', 'Rain on the Koto', 'Strings', dict(turn=2, strs=10, reach=3, pins=3, gap=4, r2=.75, k2=2, r3=.5, k3=1, tun='pentmin', ord='mixed', ring=1.5, hard=88, place=8, bright=72, bend=22, miss=35, loose=45, case=45, size=40, width=100, space=35)),
        ('guitarclock', 'Clockwork Guitar', 'Strings', dict(turn=2, strs=8, pins=2, gap=5, r2=.5, k2=0, tun='min7', ord='star', ring=1, hard=78, place=9, bright=74, damp=35, case=70, size=62, acc=45, space=14, tick=12)),
        ('dulcimer', 'Hammered Storm', 'Strings', dict(mat='string', mat2='wood', pin='hit', turn=4, strs=8, pins=3, gap=3, k1=1, r2=.75, k2=2, r3=.5, k3=2, tun='sus', ord='zig', reach=3, ring=1, hard=74, place=22, bright=70, stiff=14, case=50, size=50, width=100, space=30, acc=60, damp=20)),
        ('spinet', 'Spider Spinet', 'Strings', dict(mat='string', mat2='comb', turn=2, strs=7, pins=3, gap=2, dir='both', k1=0, r2=1, k2=2, r3=.5, k3=1, tun='min', ord='up', tune=12, ring=.9, hard=95, place=6, bright=80, damp=45, case=35, size=25, width=100, space=26, tick=16)),
        # low
        ('basswheel', 'Bass Wheel', 'Bass', dict(turn=2, strs=8, reach=1, pins=2, gap=2, k1=1, r2=1, k2=2, tun='oct', ord='zig', tune=-12, ring=.45, hard=70, place=9, bright=52, damp=75, case=45, size=85, width=20, space=0, acc=35, loose=0, rel=.08, wear=0, tick=8)),
        ('basshammer', 'Iron Bass', 'Bass', dict(pin='hit', turn=4, strs=6, reach=1, pins=1, k1=1, tun='fifth', ord='mixed', tune=-12, ring=.32, hard=82, place=7, bright=60, stiff=22, damp=90, case=30, size=90, width=25, space=0, loose=0, rel=.06, wear=0, bend=18, tick=0)),
        # bells and glass
        ('towerbells', 'Bell Ringers', 'Bells and glass', dict(mat='bell', pin='hit', turn=1, strs=8, pins=2, gap=4, r2=.5, k2=1, tun='pentmaj', ord='wave', ring=1.8, hard=62, bright=55, place=24, tick=12, case=25, size=80, width=100, space=42)),
        ('glassgarden', 'Glass Garden', 'Bells and glass', dict(mat='glass', pin='hit', turn=1.5, strs=9, pins=3, gap=4, dir='both', r2=.75, k2=1, r3=.5, k3=0, tun='pentmaj', ord='mixed', tune=12, reach=3, ring=1.6, hard=78, bright=75, place=10, miss=20, loose=30, tick=4, case=15, width=100, space=45, whirl=25)),
        ('sparks', 'Sparks off the Rim', 'Bells and glass', dict(mat='bell', mat2='glass', pin='hit', turn=4, strs=12, pins=2, gap=5, k1=2, r2=1.25, k2=4, tun='pentmin', ord='star', tune=12, reach=3, ring=.8, hard=96, bright=85, place=5, tick=0, case=10, width=100, space=36, acc=60, whirl=50)),
        ('gong', 'Under the Pagoda', 'Bells and glass', dict(mat='bell', mat2='wood', pin='hit', turn=.75, strs=6, pins=3, gap=2, r2=2, k2=1, r3=.5, k3=0, tun='sus', ord='zig', ring=2, hard=48, bright=48, place=30, bend=12, tick=8, case=30, size=75, width=100, space=48, loose=25)),
        # wood
        ('woodwheel', 'Wooden Wheel', 'Wood and skins', dict(mat='wood', pin='hit', turn=2, strs=8, pins=3, gap=3, k1=0, r2=.75, k2=1, r3=.5, k3=2, tun='pentmin', ord='zig', ring=1.6, hard=62, bright=60, place=22, tick=14, case=60, size=45, width=95, space=20, acc=55)),
        ('marimba', 'Two Marimbas', 'Wood and skins', dict(mat='wood', pin='hit', turn=2, strs=12, pins=2, gap=6, dir='both', k1=1, r2=1.5, k2=2, tun='min7', ord='wave', reach=3, ring=2.6, hard=44, bright=48, place=34, tick=5, case=75, size=60, width=100, space=26, acc=30)),
        ('drumring', 'Ring of Drums', 'Wood and skins', dict(mat='skin', pin='hit', turn=2, strs=8, pins=3, gap=3, k1=1, r2=1, k2=2, r3=.5, k3=0, tun='pentmin', ord='zig', tune=-12, ring=1.6, hard=66, bright=55, place=20, bend=55, tick=6, case=35, size=80, width=90, space=18, acc=60, loose=15)),
        ('bonesskins', 'Skins and Bones', 'Wood and skins', dict(mat='skin', mat2='wood', pin='hit', turn=4, strs=7, pins=3, gap=2, k1=1, r2=.75, k2=1, r3=.5, k3=2, tun='pentmin', ord='mixed', ring=0.8, hard=84, bright=66, place=12, bend=50, tick=30, case=40, size=50, width=100, space=16, acc=70, damp=30, tune=-12)),
        # bowed
        ('hurdy', 'Hurdy-Gurdy', 'Bowed', dict(turn=40, strs=6, pins=3, gap=2, r2=1, k2=0, r3=1, tun='fifth', ord='up', reach=2, press=46, ring=1.6, bright=64, place=11, drone=62, case=65, size=48, width=70, space=22, rel=.18, wear=6, tick=0)),
        ('slowbows', 'Slow Bows', 'Bowed', dict(turn=.5, strs=9, pins=3, gap=3, r2=.75, k2=0, r3=.5, k3=0, rub=100, press=38, tun='min7', ord='mixed', reach=2, ring=2.4, bright=58, place=13, case=40, size=70, width=100, space=48, rel=1.1, wear=7, tick=0, whirl=12)),
        ('wetglass', 'Wet Fingers on Glass', 'Bowed', dict(mat='glass', turn=.5, strs=8, pins=4, gap=2, r2=.75, k2=0, r3=.5, k3=0, r4=1.25, k4=1, rub=100, press=55, tun='maj7', ord='mixed', tune=12, ring=2, bright=60, case=20, width=100, space=52, rel=.9, tick=0, whirl=20)),
        ('spintop', 'Spinning Top', 'Bowed', dict(turn=14, strs=8, pins=4, gap=2, r2=1, k2=1, r3=.75, k3=0, r4=1.25, k4=1, tun='pentmin', ord='star', reach=2, ring=1.4, hard=70, place=10, bright=66, press=50, case=45, size=50, width=100, space=32, rel=.25, tick=6, whirl=8, mat='glass', mat2='string', tune=12)),
        # played by the keys
        ('keywheel', 'Keys on a Wheel', 'Rhythm from your chord', dict(fill='keys', start='key', turn=2, strs=8, pins=2, gap=3, r2=1.5, k2=0, mat='comb', mat2='glass', ring=1.4, hard=82, place=9, bright=70, damp=0, case=50, size=45, width=90, space=20, acc=45, tune=12, tick=14)),
        ('fivepins', 'Five Pins, No Repeat', 'Rhythm from your chord', dict(mat='wood', mat2='comb', turn=2, strs=7, pins=5, gap=3, r2=.75, k2=1, r3=.5, k3=1, r4=1.25, k4=3, r5=.25, k5=0, tun='pentmin', ord='mixed', reach=3, ring=1.7, hard=72, bright=64, place=15, tick=10, case=45, width=100, space=28, acc=65)),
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
