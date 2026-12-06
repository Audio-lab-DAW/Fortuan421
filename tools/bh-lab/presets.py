# task BH1 run 5: the twelve preset recipes. Each is the contract's defaults (bhall.DEFAULTS) with the changes below.
#   python3 tools/bh-lab/presets.py   -> docs/black-hole-presets.json (full parameter sets)
# 'try' names the lab sound and tempo the recipe was checked on (run5_measure.py); 'words' is the plain description.
import json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import bhall as A

PRESETS = [
    dict(name='Pad to Stabs', use='pads, long chords, drones', on='pad',
         words='Cuts a held sound into short stabs on the 1/8 grid. Each stab sinks in pitch as it goes, with two fast echoes of its attack and a small room behind. Morph goes to 1/16 stabs.',
         p=dict(trig='Grid', gnote='1/8', gsync='Note', mass=100, hor=140, hold=30, plunge=70, shift=12, dim=55, smear=25,
                ring=3, orbits=2, pgap=45, sp=20, place='After', curve=18, exp=40,
                b=dict(gnote='1/16', hor=70, hold=10, pgap=20))),
    dict(name='Tight Room Drums', use='drum loops and live drums with too much room', on='drums',
         words='Takes the room off every hit and leaves the hits alone. Almost no pitch fall: this is the clean one.',
         p=dict(mass=85, hor=110, hold=30, plunge=45, edge=60, tex=55, sense=6, shift=2, dim=25, dilate=10, smear=0, turb=0)),
    dict(name='Swallowed Snare', use='snares, claps, single hits with a long tail', on='snare',
         words='The tail falls in: it sinks an octave and a half, darkens, and circles faster and faster on its way down. Highs go first.',
         p=dict(mass=100, hor=280, hold=25, plunge=85, shift=18, bend=1.0, dim=75, dilate=50, tilt=40, tstr=2, smear=40,
                spin=55, srate=1.5, kepler=100, dopp=50, swid=120, ring=2)),
    dict(name='Horizon Gate 1/16', use='pads, basses and noise that need a hard rhythm', on='pad',
         words='A clean gate on the 1/16 grid: each step is open for a moment and closes within a 1/32 note. No pitch fall, no smear. Morph opens the steps and lets them sink.',
         p=dict(trig='Grid', gnote='1/16', gsync='Note', hsync='Note', hnote='1/32', mass=100, hold=10, plunge=20, edge=80,
                tex=100, shift=0, dim=0, dilate=0, smear=0, turb=0,
                b=dict(hold=40, plunge=70, shift=12, dim=50, smear=20))),
    dict(name='Kick Is the Black Hole', use='basses and pads next to a kick; set the kick as the key', on='bass',
         words='Every kick on the key input restarts the fall: the sound hits with the kick and is pulled in after it. What was swallowed comes back quietly a 1/8 note later.',
         p=dict(trig='Sidechain', mass=100, hor=230, hold=50, plunge=80, shift=12, dim=60, spin=30, srate=1.0, kepler=80,
                hawk=-12, htemp=40, hdsync='Note', hdnote='1/8', level=3)),
    dict(name='Inspiral Riser', use='single hits and chords before a drop', on='pluck',
         words='The tail is caught in an orbit that shrinks: the echoes come faster, higher and louder until they merge and stop. Morph makes the spiral twice as fast.',
         p=dict(mass=100, hor=320, hold=20, shift=7, cap=100, osync='Note', onote='1/8', odec=1.5, insp=45, sp=22, place='After',
                curve=40, exp=55, level=3, b=dict(insp=90))),
    dict(name='White Hole Swell', use='drums, plucks, vocals: a reverse lead-in to each hit', on='drums',
         words='Time reversed: each hit swells out of nothing with its pitch rising into it, and stops dead. The track runs late by the look-ahead, which the app makes up for.',
         p=dict(pol='White', mass=100, hor=320, hold=15, plunge=70, shift=12, dim=50, sp=22, place='After', curve=30, exp=50)),
    dict(name='Ghost Tail', use='snares, vocals, leads', on='snare',
         words='The hit stays short and dry. What the hole swallowed returns late and far away as a soft cloud in a large space.',
         p=dict(mass=70, hor=150, hold=20, hawk=-3, htemp=45, hdsync='Dotted', hdnote='1/8', sp=85, place='Hawking', curve=58,
                exp=75, hi=-6, drift=30)),
    dict(name='Frozen at the Horizon', use='vocals, pads, plucks', on='vocal',
         words='The sound falls and never quite arrives: its last grain hangs at the edge, dim and low, sinking for eight seconds.',
         p=dict(mass=100, hor=360, hold=30, plunge=90, shift=12, dim=65, dilate=45, hang=-16, linger=8, sp=28, place='After',
                curve=55, exp=65, level=3)),
    dict(name='Spaghettified', use='pads, vocals, anything with a wide spectrum', on='vocal',
         words='Tidal force at full: the highs fall long before the lows, the tail is pulled out into a long thread and torn apart in pitch.',
         p=dict(mass=100, hor=700, hold=20, plunge=80, shift=24, bend=1.5, dim=60, dilate=85, tilt=100, tstr=4, smear=100,
                tear=65, turb=25, level=3)),
    dict(name='Accretion Swirl', use='pads, drones, long basses', on='pad',
         words='A slow, hot disk: the falling sound circles the head, faster as it sinks, brighter on the side that comes toward you, with grit and flicker from the heat.',
         p=dict(trig='Grid', gnote='1/2', gsync='Note', mass=80, hor=1400, hold=60, plunge=60, shift=9, dim=40, dilate=60,
                spin=100, srate=0.8, kepler=100, dopp=85, swid=160, sdir='Both', heat=55, turb=50, smear=35)),
    dict(name='Endless Void', use='anything: this is the reverb on its own', on='pluck',
         words='Almost no pull, only the space around the hole: enormous, dark and slow, fed back into itself. Morph turns the tail round so it swells and stops.',
         p=dict(mass=25, hor=600, shift=5, sp=55, place='After', curve=82, exp=88, lo=-4, hi=-5, res=20, drift=35, drate=0.3,
                loop=35, level=4, b=dict(curve=-65, loop=0))),
]


def full(pr):
    P = {**A.DEFAULTS, **pr['p']}
    bad = A.check(P)
    assert not bad, (pr['name'], bad)
    return P


def main():
    out = dict(device='bhole', version=1, made_by='task BH1 run 5 (tools/bh-lab/presets.py)',
               note='Full parameter sets with the ids of docs/black-hole-device.md section 4. b is State B (only the ids that differ). Synced values follow the song tempo.',
               defaults={k: v for k, v in A.DEFAULTS.items()},
               presets=[dict(name=pr['name'], use=pr['use'], words=pr['words'], p=full(pr)) for pr in PRESETS])
    path = os.path.join(HERE, '..', '..', 'docs', 'black-hole-presets.json')
    json.dump(out, open(path, 'w'), indent=1); open(path, 'a').write('\n')
    print(len(out['presets']), 'presets ->', os.path.normpath(path))


if __name__ == '__main__':
    main()
