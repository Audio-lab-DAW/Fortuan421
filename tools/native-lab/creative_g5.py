#!/usr/bin/env python3
"""Group G5 of the creative devices (Ilja's picks, 25 Dec 2026): the instruments Starlings (starl), Butterfly (bfly), Throat (thrt)
and Canvas (canvs). Their entries in native/app/devices/catalog.json and their presets in native/app/devices/inst_presets.json.

  python3 tools/native-lab/creative_g5.py            writes both (takes its own old entries out first, so run it as often as you like)
  python3 tools/native-lab/creative_g5.py --check    says whether the files hold what stands here, writes nothing
  python3 tools/native-lab/creative_g5.py --levels PROGRAM [TYPE]   works out every preset's Volume (-18 LUFS, peak under -0.5 dB, as
                                                     preset_loudness.py does; PROGRAM: preset_loudness.cpp built) into creative_g5_levels.json

Both files conflict between branches: take the other side's file, then run this again. Nothing of this group is in preset_levels.json.
A preset names only what differs from the start values; every key is written out, because loading a preset sets only the keys it
names."""
import json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEV = os.path.join(HERE, '..', '..', 'native', 'app', 'devices')
LEVELS = os.path.join(HERE, 'creative_g5_levels.json')
CATALOG, PRESETS = os.path.join(DEV, 'catalog.json'), os.path.join(DEV, 'inst_presets.json')


def dial(k, label, lo, hi, default, unit, log=0):
    return {'dial': True, 'k': k, 'l': label, 's': [lo, hi, default, unit, log]}


def choice(k, label, opts, default=None):
    c = {'chk': False, 'k': k, 'l': label, 'o': [[a, b] for a, b in opts]}
    if default is not None:
        c['def'] = default
    return c


ROOTS = [(str(i), n) for i, n in enumerate(['C', 'C\u266f', 'D', 'D\u266f', 'E', 'F', 'F\u266f', 'G', 'G\u266f', 'A', 'A\u266f', 'B'])]
SCALES = [(s, s[0].upper() + s[1:]) for s in ['major', 'minor', 'dorian', 'phrygian', 'lydian', 'mixolydian', 'harmonic minor', 'melodic minor',
          'major pentatonic', 'minor pentatonic', 'blues', 'whole tone', 'root and fifth', 'major chord', 'minor chord']]
# the song's notes (native/engine/core/song_notes.h); `own` is the instrument's word for "no song notes"
def song_notes(label, own):
    return [choice('src', label, [('off', own), ('chords', 'Chord lane'), ('song', 'Song key'), ('scale', 'Own scale'), ('track', 'MIDI track')], 'off'),
            choice('root', 'Root', ROOTS, '0'), choice('scale', 'Scale', SCALES, 'minor'), choice('srcT', 'Track', [('', 'Pick a track')])]


DEVICES = {}

# ------------------------------------------------------------------------------------------------- Starlings
DEVICES['starl'] = dict(
    name='Starlings', group='Synths', color='#4c8dff',
    desc='A flock of up to 64 tones that flies as real starlings do: a moving cloud that lands on your chord and settles like a string section. The mouse is the hawk.',
    p=[dial('tog', 'Together', 0, 100, 100, '%'), dial('rest', 'Restless', 0, 100, 30, '%'), dial('birds', 'Birds', 4, 64, 40, 'n'),
       dial('land', 'Landing', .004, 20, 1.6, 's', 1), dial('glide', 'Glide', .004, 8, .5, 's', 1), dial('rng', 'Sky', 1, 48, 22, 'st'),
       dial('oct', 'Octaves', 0, 4, 1, 'n'), dial('det', 'Detune', 0, 80, 10, 'ct'), dial('vib', 'Vibrato', 0, 100, 15, '%'),
       dial('tone', 'Colour', 0, 100, 45, '%'), dial('vary', 'Variety', 0, 100, 40, '%'), dial('cut', 'Bright', 60, 18000, 3200, 'Hz', 1),
       dial('res', 'Resonance', 0, 100, 8, '%'), dial('fenv', 'Sweep', -100, 100, 0, '%'), dial('fdec', 'Sweep time', .01, 10, .6, 's', 1),
       dial('att', 'Attack', .001, 10, .25, 's', 1), dial('dec', 'Decay', .01, 10, 1, 's', 1), dial('sus', 'Sustain', 0, 100, 100, '%'),
       dial('rel', 'Release', .01, 15, 1.8, 's', 1), dial('leave', 'Fly off', 0, 100, 0, '%'), dial('air', 'Air', 0, 100, 10, '%'),
       dial('sub', 'Ground', 0, 100, 20, '%'), dial('vox', 'Voice', 0, 100, 0, '%'), dial('vow', 'Vowel', 0, 100, 50, '%'),
       dial('width', 'Width', 0, 100, 85, '%'), dial('depth', 'Distance', 0, 100, 50, '%'), dial('space', 'Space', 0, 100, 35, '%'),
       dial('hk', 'Hawk', 0, 100, 0, '%'), dial('hx', 'Hawk across', -100, 100, 0, '%'), dial('hy', 'Hawk height', -36, 36, 0, 'st'),
       dial('seed', 'Flock', 1, 99, 1, 'n'), dial('tune', 'Tune', -24, 24, 0, 'st'), dial('fine', 'Fine', -100, 100, 0, 'ct'),
       dial('vsens', 'Velocity', 0, 100, 60, '%'), dial('gain', 'Volume', -24, 12, 0, 'dB')],
    sel=[choice('lsync', 'Lands after', [('off', 'Free'), ('1/8', '1/8'), ('1/4', '1/4'), ('1/2', '1/2'), ('1', '1 bar'), ('2', '2 bars'), ('4', '4 bars'), ('8', '8 bars')], 'off'),
         choice('sky', 'Comes from', [('cloud', 'All around'), ('one', 'One tone'), ('below', 'Below'), ('above', 'Above')], 'cloud'),
         choice('start', 'Begins', [('sky', 'In the sky'), ('notes', 'On the notes')], 'sky'),
         choice('play', 'Next chord', [('turn', 'The flock turns'), ('anew', 'Starts anew')], 'turn')] + song_notes('Lands on', 'Held keys'),
    presets=[
        ('init', 'Default', 'Init', dict(land=0.9, birds=48, vox=40, vow=55, tone=50, cut=4600, det=15, vib=30, vary=20, att=0.12, rel=1.6, sub=18, width=100, space=48)),
        ('wingchoir', 'Choir of Wings', 'Pad', dict(land=1.2, birds=48, tone=52, vary=20, cut=5200, vox=85, vow=48, att=.5, rel=2.2, det=16, vib=45, oct=1, sub=12, space=50)),
        ('chapel', 'Chapel of Wings', 'Pad', dict(land=2.2, rng=14, birds=64, oct=2, vox=75, vow=12, tone=50, vary=25, cut=2600, att=0.45, rel=2.6, det=14, vib=38, sub=24, width=100, space=60)),
        ('eveninggold', 'Evening Gold', 'Pad', dict(land=1.4, rng=9, birds=64, oct=2, tone=54, vary=18, cut=1300, res=12, fenv=48, fdec=2.6, att=0.12, rel=2.2, det=18, vib=22, sub=26, width=100, space=56, air=4)),
        ('stringswell', 'Bowed Horizon', 'Strings', dict(land=3, sky='one', rng=3, birds=64, oct=3, tone=48, cut=6500, att=2.4, rel=3, det=14, vib=28, sub=14, space=60, fenv=-35, fdec=4)),
        ('landingstr', 'Landing Strings', 'Strings', dict(land=0.5, sky='one', rng=7, birds=64, oct=2, tone=50, vary=12, cut=7200, fenv=-22, fdec=1.2, att=0.07, rel=1.3, det=16, vib=34, sub=16, width=100, space=56)),
        ('flocklead', 'Wings of Saws', 'Lead', dict(start='notes', birds=48, oct=2, tone=54, vary=6, cut=2200, res=14, fenv=42, fdec=0.35, att=0.004, dec=0.6, sus=74, rel=0.35, det=26, vib=12, glide=0.05, sub=30, air=0, space=44, width=100)),
        ('singingflock', 'Singing Flock', 'Lead', dict(land=0.07, sky='below', rng=3, birds=32, oct=1, vox=85, vow=72, tone=54, vary=12, cut=6000, fenv=20, fdec=0.4, att=0.015, dec=0.8, sus=80, rel=0.5, det=14, vib=48, glide=0.08, sub=20, air=4, space=50, width=95)),
        ('beakbass', 'Beak Bass', 'Bass', dict(land=0.02, rng=7, rest=10, birds=12, oct=0, tone=92, vary=8, cut=240, res=36, fenv=70, fdec=0.06, att=0.001, dec=0.13, sus=0, rel=0.05, det=10, vib=0, sub=88, air=0, space=8, width=55, depth=20, vsens=35)),
        ('peck', 'Peck', 'Pluck', dict(land=.03, rng=9, rest=10, birds=10, oct=1, tone=88, vary=10, cut=2300, res=52, fenv=35, fdec=.06, att=.001, dec=.12, sus=0, rel=.06, det=9, vib=0, sub=6, air=0, space=38, width=70, tune=12)),
        ('wingpluck', 'Wing Pluck', 'Pluck', dict(land=0.05, rng=12, rest=20, birds=32, oct=1, tone=48, vary=12, cut=1900, res=12, fenv=62, fdec=0.35, att=0.001, dec=0.8, sus=0, rel=0.6, det=15, vib=0, sub=22, air=2, space=50, width=100, tune=0, vox=70, vow=80)),
        ('choirkeys', 'Choir on Keys', 'Keys', dict(land=0.05, rng=4, birds=40, oct=1, vox=82, vow=85, tone=52, vary=16, cut=1800, res=6, fenv=45, fdec=0.4, att=0.003, dec=1.1, sus=12, rel=0.4, det=14, vib=20, sub=20, air=2, space=46, width=95)),
        ('pecking', 'Pecking Order', 'Arp', dict(land=0.045, sky='above', rng=16, rest=10, birds=20, oct=0, tone=30, vary=10, cut=1500, res=20, fenv=48, fdec=0.12, att=0.001, dec=0.32, sus=0, rel=0.3, det=11, vib=0, sub=20, air=0, space=42, width=90, vox=80, vow=20)),
        ('flockstab', 'All at Once', 'Stab', dict(land=0.06, sky='below', rng=5, birds=64, oct=2, tone=44, vary=10, cut=1300, res=14, fenv=50, fdec=0.5, att=0.001, dec=1.1, sus=0, rel=0.45, det=20, vib=0, sub=34, air=0, space=60, width=100)),
        ('fanfare', 'Flock Fanfare', 'Brass', dict(land=0.1, sky='one', rng=3, birds=56, oct=2, tone=52, vary=8, cut=1100, res=8, fenv=66, fdec=0.7, att=0.02, dec=0.8, sus=60, rel=0.35, det=16, vib=18, glide=0.05, sub=24, air=0, space=48, width=95)),
        ('fallchord', 'Sky Falls', 'FX', dict(sky='above', lsync='1', land=2, birds=64, rng=44, oct=3, tone=70, cut=9000, fenv=-60, fdec=2.5, att=.05, rel=1.2, sub=60, space=40, rest=55, leave=70)),
        ('skyclimbs', 'Sky Climbs', 'FX', dict(sky='below', lsync='1', land=2, birds=64, rng=44, oct=3, tone=66, cut=1100, res=14, fenv=62, fdec=5, att=0.05, rel=1.4, sub=50, space=46, rest=55, leave=70, width=100)),
    ])


# ------------------------------------------------------------------------------------------------- Butterfly
SYNC = [('off', 'Free'), ('8', '8 bars'), ('4', '4 bars'), ('2', '2 bars'), ('1', '1 bar'), ('1/2', '1/2'), ('1/4', '1/4'), ('1/8', '1/8'), ('1/16', '1/16')]
DEVICES['bfly'] = dict(
    name='Butterfly', group='Synths', color='#ff6fb5',
    desc='A synth that runs on chaos, on a leash. A point flies along the famous butterfly, a folded spiral or a double pendulum, and every cycle of the note pulls it back: short, a clean tone in tune; longer, it growls, tears and flies free.',
    p=[dial('chaos', 'Chaos', 0, 100, 0, '%'), dial('place', 'Place', 0, 100, 20, '%'), dial('heat', 'Heat', 0, 100, 40, '%'), dial('seam', 'Seam', 0, 100, 15, '%'),
       dial('view', 'View', 0, 100, 0, '%'), dial('penv', 'Place sweep', -100, 100, 0, '%'), dial('flyr', 'Fly rate', .02, 12, .2, 'Hz', 1), dial('flya', 'Fly', 0, 100, 0, '%'),
       dial('uni', 'Unison', 1, 7, 1, 'n'), dial('det', 'Detune', 0, 60, 12, 'ct'), dial('spread', 'Spread', 0, 100, 10, '%'), dial('width', 'Width', 0, 100, 40, '%'),
       dial('drive', 'Drive', 0, 100, 0, '%'), dial('cut', 'Bright', 30, 20000, 6000, 'Hz', 1), dial('res', 'Resonance', 0, 100, 10, '%'), dial('ktrk', 'Key track', 0, 100, 40, '%'),
       dial('fenv', 'Sweep', -100, 100, 0, '%'), dial('fdec', 'Sweep time', .01, 10, .5, 's', 1), dial('att', 'Attack', .001, 10, .005, 's', 1), dial('dec', 'Decay', .01, 10, .6, 's', 1),
       dial('sus', 'Sustain', 0, 100, 80, '%'), dial('rel', 'Release', .01, 15, .3, 's', 1), dial('sub', 'Ground', 0, 100, 0, '%'), dial('glide', 'Glide', 0, 4, 0, 's'),
       dial('space', 'Space', 0, 100, 15, '%'), dial('vsens', 'Velocity', 0, 100, 50, '%'), dial('tune', 'Tune', -24, 24, 0, 'st'), dial('fine', 'Fine', -100, 100, 0, 'ct'),
       dial('gain', 'Volume', -24, 12, 0, 'dB')],
    sel=[choice('path', 'Path', [('fly', 'Butterfly'), ('spiral', 'Spiral'), ('pend', 'Pendulum')], 'fly'),
         choice('turns', 'Turns', [(n, n) for n in ('1', '2', '3', '4', '6')], '1'),
         choice('ft', 'Filter', [('lp24', 'Low-pass 24'), ('lp12', 'Low-pass 12'), ('bp', 'Band-pass'), ('hp', 'High-pass')], 'lp24'),
         choice('flys', 'Fly in time', SYNC, 'off'), choice('subo', 'Ground at', [('0', 'The note'), ('1', '1 octave down'), ('2', '2 octaves down')], '1'),
         choice('play', 'Play', [('poly', 'Chords'), ('mono', 'One note, legato')], 'poly')],
    presets=[
        ('init', 'Default', 'Init', dict(path='pend', turns='2', place=42, chaos=5, heat=45, uni=4, det=14, spread=22, drive=15, cut=1300, res=16, fenv=44, fdec=0.5, dec=0.8, sus=48, rel=0.35, sub=24, space=44, width=95)),
        ('monarch', 'Monarch', 'Pad', dict(path='pend', turns='2', place=46, chaos=4, heat=42, uni=7, det=18, spread=32, cut=1500, res=12, fenv=50, fdec=2.4, att=0.1, dec=2.4, sus=72, rel=2.2, sub=26, space=60, width=100, flya=14, flyr=0.12)),
        ('paintedlady', 'Painted Lady', 'Pad', dict(path='spiral', turns='3', place=36, heat=36, seam=34, uni=6, det=16, spread=40, cut=3600, res=10, fenv=-26, fdec=1.8, att=0.3, dec=2, sus=84, rel=2.6, sub=20, space=62, width=100, flya=34, flys='2')),
        ('swarmlead', 'Swarm Lead', 'Lead', dict(path='pend', turns='3', place=44, chaos=8, heat=52, uni=5, det=21, spread=28, drive=32, cut=1700, res=20, fenv=46, fdec=0.38, att=0.003, dec=0.7, sus=62, rel=0.35, sub=28, space=48, width=100)),
        ('hotwings', 'Hot Wings', 'Lead', dict(turns='2', place=52, chaos=10, heat=70, uni=4, det=15, spread=24, drive=48, cut=1300, res=30, fenv=54, fdec=0.26, att=0.002, dec=0.5, sus=50, rel=0.25, sub=34, glide=0.05, space=42, width=85, play='mono')),
        ('stingbass', 'Stinger Bass', 'Bass', dict(path='pend', turns='3', place=58, chaos=10, heat=55, uni=2, det=9, spread=14, drive=55, cut=420, res=30, fenv=64, fdec=0.085, att=0.001, dec=0.14, sus=0, rel=0.05, sub=62, space=7, width=45)),
        ('waspbass', 'Wasp', 'Bass', dict(path='spiral', turns='4', place=62, chaos=16, heat=78, uni=3, det=12, spread=20, drive=78, cut=900, res=40, ft='bp', fenv=44, fdec=0.11, att=0.001, dec=0.15, sus=0, rel=0.05, sub=80, subo='0', space=10, width=60, penv=22)),
        ('wingdust', 'Wing Dust', 'Pluck', dict(path='spiral', turns='2', place=70, heat=18, uni=5, det=16, spread=30, cut=2800, res=8, fenv=40, fdec=0.2, att=0.001, dec=0.3, sus=0, rel=0.2, sub=10, space=52, width=78, drive=0, tune=12, seam=45)),
        ('nectar', 'Nectar Keys', 'Keys', dict(path='spiral', turns='1', place=74, heat=12, uni=3, det=12, spread=18, cut=700, res=14, fenv=54, fdec=0.25, att=0.001, dec=1.6, sus=0, rel=0.35, sub=42, space=44, width=60, drive=0, vsens=70, view=30, tune=0)),
        ('beewaltz', 'Hive Clock', 'Arp', dict(path='spiral', turns='6', place=52, chaos=8, heat=50, uni=4, det=15, spread=26, drive=30, cut=1500, res=50, fenv=48, fdec=0.075, att=0.001, dec=0.15, sus=0, rel=0.08, sub=35, space=46, width=100, flya=40, flys='2', ft='bp')),
        ('stung', 'Stung', 'Stab', dict(path='pend', turns='3', place=60, chaos=12, heat=55, uni=4, det=18, spread=30, drive=35, cut=1100, res=26, fenv=50, fdec=.22, att=.001, dec=.38, sus=0, rel=.18, sub=24, space=52, width=100)),
        ('stungtwice', 'Stung Twice', 'Stab', dict(path='spiral', turns='4', place=50, chaos=14, heat=60, uni=5, det=22, spread=36, drive=40, cut=620, res=42, fenv=66, fdec=0.3, att=0.001, dec=0.44, sus=0, rel=0.2, sub=26, space=54, width=80, penv=-24)),
        ('wingfanfare', 'Royal Wings', 'Brass', dict(path='pend', turns='4', place=30, chaos=4, heat=56, uni=4, det=13, spread=18, drive=58, cut=700, res=10, fenv=60, fdec=1.3, att=0.05, dec=0.9, sus=58, rel=0.3, sub=40, space=46, width=68)),
        ('leashsnaps', 'The Leash Snaps', 'FX', dict(path='pend', turns='4', chaos=20, heat=72, place=10, penv=80, fdec=2.4, drive=45, cut=900, fenv=88, res=34, uni=4, det=24, spread=50, att=0.004, dec=3, sus=60, rel=1.6, sub=34, space=56, width=100)),
    ])


# ------------------------------------------------------------------------------------------------- Throat
WORDS = [('wow', 'Wow'), ('yeah', 'Yeah'), ('ohah', 'Oh ah'), ('ayee', 'Ay ee'), ('aeiou', 'A e i o u'), ('wah', 'Wah wah'), ('lala', 'La la'), ('mama', 'Ma ma'), ('nana', 'Na na'),
         ('baba', 'Ba ba'), ('yoyo', 'Yo yo'), ('om', 'Om'), ('hush', 'Hush'), ('chat', 'Chatter')]       # engine/core/mouth_words.h
WORD_TIME = [('off', 'Free'), ('4', '4 bars'), ('2', '2 bars'), ('1', '1 bar'), ('1/2', '1/2'), ('1/4', '1/4'), ('1/8', '1/8'), ('1/16', '1/16')]
DEVICES['thrt'] = dict(
    name='Throat', group='Synths', color='#f08a7a',
    desc='A voice that is built, not recorded: vocal folds, a throat, a tongue, lips and a nose, worked out as the wave in the tube itself. Drag the tongue and it sings ah, ee and oo, at any size from a mouse to a giant.',
    p=[dial('front', 'Tongue front', 0, 100, 20, '%'), dial('open', 'Tongue low', 0, 100, 85, '%'), dial('lips', 'Lips', 0, 100, 55, '%'), dial('tip', 'Tongue tip', 0, 100, 0, '%'),
       dial('nose', 'Nose', 0, 100, 0, '%'), dial('sqz', 'Squeeze', 0, 100, 0, '%'), dial('size', 'Size', 5, 50, 16, 'cm', 1), dial('walls', 'Walls', 0, 100, 15, '%'),
       dial('slide', 'Slide', 0, 100, 50, '%'), dial('keyf', 'Size by key', 0, 100, 15, '%'), dial('press', 'Press', 0, 100, 55, '%'), dial('voice', 'Voice', 0, 100, 100, '%'),
       dial('breath', 'Breath', 0, 100, 18, '%'), dial('rasp', 'Rasp', 0, 100, 0, '%'), dial('human', 'Human', 0, 100, 35, '%'), dial('vib', 'Vibrato', 0, 100, 20, '%'),
       dial('vrate', 'Vibrato rate', .1, 10, 5.4, 'Hz', 1), dial('vdel', 'Vibrato after', 0, 4, .35, 's'), dial('sing', 'Singers', 1, 5, 1, 'n'), dial('spread', 'Spread', 0, 100, 45, '%'),
       dial('width', 'Width', 0, 100, 70, '%'), dial('talk', 'Talk', 0, 100, 0, '%'), dial('trate', 'Word time', .05, 16, 1, 's', 1), dial('cut', 'Bright', 100, 20000, 20000, 'Hz', 1),
       dial('sub', 'Ground', 0, 100, 0, '%'), dial('att', 'Attack', .001, 10, .03, 's', 1), dial('dec', 'Decay', .01, 10, .8, 's', 1), dial('sus', 'Sustain', 0, 100, 90, '%'),
       dial('rel', 'Release', .01, 15, .25, 's', 1), dial('glide', 'Glide', 0, 4, .04, 's'), dial('scoop', 'Scoop', -12, 12, 0, 'st'), dial('space', 'Space', 0, 100, 20, '%'),
       dial('vsens', 'Velocity', 0, 100, 50, '%'), dial('seed', 'Singer', 1, 99, 1, 'n'), dial('tune', 'Tune', -24, 24, 0, 'st'), dial('fine', 'Fine', -100, 100, 0, 'ct'), dial('gain', 'Volume', -24, 12, 0, 'dB')],
    sel=[choice('word', 'Says', WORDS, 'wow'), choice('tsync', 'Word lasts', WORD_TIME, 'off'), choice('once', 'Then', [('loop', 'Again and again'), ('once', 'Holds the last')], 'loop'),
         choice('play', 'Play', [('poly', 'Chords'), ('mono', 'One note, legato')], 'poly')],
    presets=[
        ('init', 'Default', 'Init', dict(talk=100, word='ohah', trate=0.7, once='once', slide=55, sing=3, spread=58, size=16, press=62, breath=12, vib=24, human=45, att=0.03, rel=0.5, space=46, width=95)),
        ('choirah', 'Choir at Noon', 'Pad', dict(front=10, open=90, sing=4, spread=60, size=16.5, press=48, breath=24, vib=30, human=60, att=.5, rel=1.4, space=62, width=95)),
        ('monks', 'Nine Monks', 'Pad', dict(talk=100, word='om', trate=6, slide=80, once='once', sing=3, spread=70, size=22, press=74, rasp=16, tune=-12, breath=12, vib=6, human=50, att=.35, rel=1.6, space=66, walls=35)),
        ('rosewindow', 'Rose Window', 'Pad', dict(talk=100, word='wow', tsync='2', slide=95, sing=4, spread=62, size=16.5, press=56, breath=16, vib=28, human=55, att=0.3, rel=1.6, space=62, width=100, sub=10)),
        ('abbey', 'Abbey Gate', 'Pad', dict(talk=100, word='mama', trate=3, once='once', slide=75, sing=4, spread=66, size=20, press=70, rasp=8, breath=12, vib=14, human=55, att=0.06, rel=1.6, space=64, width=100, sub=18)),
        ('soloists', 'Three Soloists', 'Lead', dict(talk=100, word='yeah', trate=0.4, once='once', slide=40, sing=3, spread=42, size=14.5, press=76, vib=38, vdel=0.3, breath=8, human=40, glide=0.06, scoop=-1, space=46, att=0.01, rel=0.35, width=95, play='mono')),
        ('nanana', 'Na Na Na', 'Lead', dict(talk=100, word='nana', trate=0.5, once='once', slide=22, sing=4, spread=55, size=15.5, press=82, vib=22, vdel=0.3, breath=8, human=45, glide=0.04, space=50, att=0.004, rel=0.3, width=100, rasp=6)),
        ('talkbass', 'Talking Bass', 'Bass', dict(talk=100, word='yeah', trate=.17, once='once', slide=14, size=13, walls=60, press=97, breath=0, human=8, vib=0, att=.001, dec=.13, sus=0, rel=.05, sub=22, space=0, tune=0, keyf=0, play='mono', glide=.03)),
        ('yobass', 'Yo Bass', 'Bass', dict(talk=100, word='yoyo', trate=0.3, once='once', slide=14, size=30, walls=60, press=97, breath=0, human=6, vib=0, att=0.001, dec=0.3, sus=0, rel=0.08, sub=45, space=0, keyf=0, play='mono', glide=0.03, sqz=45, rasp=25, cut=2600)),
        ('wowbass', 'Wow Bass', 'Bass', dict(talk=100, word='wow', trate=0.21, once='once', slide=11, size=36, walls=66, press=90, rasp=0, sqz=0, breath=0, human=6, vib=0, att=0.001, dec=0.16, sus=0, rel=0.05, sub=60, space=5, keyf=0, play='mono')),
        ('badabap', 'Ba Da Bap', 'Pluck', dict(talk=100, word='baba', trate=0.3, once='once', slide=10, sing=3, spread=55, size=14.5, press=80, breath=6, human=22, vib=0, att=0.001, dec=0.3, sus=0, rel=0.14, space=48, width=95, walls=30, sub=16)),
        ('lalakeys', 'La La Keys', 'Keys', dict(talk=100, word='lala', trate=.9, once='once', slide=20, size=14.5, press=50, breath=15, human=25, vib=12, vdel=.4, att=.004, dec=1.4, sus=25, rel=.3, space=26, walls=25, vsens=75)),
        ('mamakeys', 'Ma Ma Keys', 'Keys', dict(talk=100, word='mama', trate=1, once='once', slide=20, sing=3, spread=40, size=17, press=62, breath=8, human=25, vib=12, vdel=0.4, att=0.003, dec=1.2, sus=18, rel=0.35, space=42, width=95, walls=30, sub=14, vsens=70)),
        ('chatter', 'Small Talk', 'Arp', dict(talk=100, word='chat', tsync='1', slide=18, size=10.5, press=66, breath=12, human=25, vib=0, att=.002, dec=.18, sus=0, rel=.08, space=24, walls=30)),
        ('gossip', 'Gossip', 'Arp', dict(talk=100, word='chat', tsync='1/2', slide=15, sing=4, spread=70, size=19, press=80, breath=18, human=25, vib=0, att=0.001, dec=0.34, sus=0, rel=0.2, space=42, width=100, walls=25, sub=20, rasp=6)),
        ('choirhit', 'Choir Hit', 'Stab', dict(talk=100, word='wah', trate=0.5, once='once', slide=16, sing=5, spread=66, size=20, press=94, breath=10, human=45, vib=0, att=0.001, dec=0.65, sus=0, rel=0.2, space=62, width=100, sub=32, rasp=8)),
        ('crowdwow', 'The Whole Hall Says Wow', 'FX', dict(talk=100, word='wow', trate=2.4, once='once', slide=70, sing=5, spread=85, size=17, press=80, breath=12, human=65, scoop=-7, att=0.02, rel=1.6, space=66, width=100, sub=20)),
    ])


# ------------------------------------------------------------------------------------------------- upgrade U2: the motion Flock of the Vector devices
# (native/engine/core/flock.h): the third choice of Motion, and presets that show it. Each starts from one that was there.
FLOCK_CHOICE = ['k', 'Flock']
FLOCK_INST = {
    'vgrain': [('g5_murmur', 'Murmuration', 'Texture', 'swarm', dict(mot='k', num=14, tx='pan', ty='start', ts='pitch', **{'as': 7}, grav=55, mag=35, det=80, dri=35, flow=45, cen=45, spd=90, gsz=180, gain=.211)),
               ('g5_glassflock', 'Glass Flock', 'Pad', 'magnet', dict(mot='k', num=10, tx='pan', ty='start', tm='size', grav=30, mag=60, det=55, dri=20, flow=22, cen=55, spd=70, att=.4, rel=1.6, gain=.262))],
    'vfm': [('g5_flyingsaws', 'Flying Saws', 'Pad', 'm_sawpad', dict(mot='k', num=12, grav=40, mag=45, det=75, dri=30, flow=35, cen=50, spd=70)),
            ('g5_startled', 'Startled Bells', 'Bell', 'glass', dict(mot='k', num=8, tx='pan', ty='index', ts='detune', **{'as': 25}, ay=45, grav=35, mag=55, det=60, dri=60, flow=70, cen=40, spd=120))],
}
FLOCK_FX = {
    'vdelay': [('g5-flock', 'Motion|A flock of echoes', 'wide', dict(mot='k', num=12, sync='1/8', fb=35, mix=35, ty='cut', ay=60, tx='pan', ax=100, td='off', ad=0, cut=3500, grav=45, mag=40, det=80, dri=30, flow=40, cen=45, spd=80, gain=70)),
               ('g5-flock-pitch', 'Motion|Birds singing a pentatonic', 'wide', dict(mot='k', num=9, sync='1/4', fb=40, mix=32, tx='pan', ax=100, ty='pitch', ay=12, psc='minor pentatonic', td='off', ad=0, cut=5000, grav=30, mag=55, det=60, dri=45, flow=30, cen=45, spd=60, gain=65))],
}


# ------------------------------------------------------------------------------------------- effects of the group (engine/core/dev_*.h)
FX = {}
FX['thrt'] = dict(
    name='Throat', group='Pitch & voice', color='#f08a7a',
    desc='Your sound goes through a real throat and comes out at the lips: a chord says yeah, a drum loop chats. The mouth follows the dials, a word, the loudness, or a singer on another track.',
    p=[dial('front', 'Tongue front', 0, 100, 15, '%'), dial('open', 'Tongue low', 0, 100, 90, '%'), dial('lips', 'Lips', 0, 100, 60, '%'), dial('tip', 'Tongue tip', 0, 100, 0, '%'),
       dial('nose', 'Nose', 0, 100, 0, '%'), dial('sqz', 'Squeeze', 0, 100, 0, '%'), dial('size', 'Size', 5, 50, 16.9, 'cm', 1), dial('walls', 'Walls', 0, 100, 15, '%'), dial('slide', 'Slide', 0, 100, 40, '%'),
       dial('talk', 'Talk', 0, 100, 0, '%'), dial('trate', 'Word time', .05, 16, 1, 's', 1), dial('loud', 'Loud opens', -100, 100, 0, '%'), dial('copy', 'Copy the singer', 0, 100, 0, '%'),
       dial('dyn', 'And how loud', 0, 100, 0, '%'), dial('drive', 'Drive', 0, 100, 20, '%'), dial('breath', 'Breath', 0, 100, 10, '%'), dial('lows', 'Keep the lows', 0, 100, 60, '%'),
       dial('wide', 'Width', 0, 100, 20, '%'), dial('mix', 'Mix', 0, 100, 100, '%'), dial('gain', 'Volume', -24, 12, 0, 'dB')],
    sel=[choice('word', 'Says', WORDS, 'yeah'), choice('tsync', 'Word lasts', WORD_TIME, '1'), choice('start', 'Starts', [('song', 'With the song'), ('hits', 'On every hit')], 'song'),
         choice('once', 'Then', [('loop', 'Again and again'), ('once', 'Holds the last')], 'loop')],
    start='growl',
    presets=[
        ('growl', 'Loudness|Growling bass', dict(loud=70, front=5, open=20, sqz=55, size=24, slide=14, drive=75, lows=90, walls=40, breath=8, wide=10)),
        ('snarldog', 'Loudness|Small dog', dict(loud=80, front=62, open=18, sqz=50, size=13, slide=10, drive=78, lows=90, walls=40, breath=6, wide=15)),
        ('drumthroat', 'Loudness|Drums with a throat', dict(loud=95, front=45, open=45, lips=80, sqz=22, size=10, slide=8, drive=84, lows=45, walls=55, breath=4, wide=30)),
        ('ogreloop', 'Loudness|An ogre in the loop', dict(loud=60, front=4, open=45, sqz=70, size=46, slide=16, drive=90, lows=72, walls=45, breath=10, wide=25)),
        ('bassyeah', 'On every hit|The bass says yeah', dict(talk=100, word='yeah', start='hits', once='once', tsync='1/8', sqz=40, slide=12, size=20, drive=76, lows=90, walls=45, breath=4, wide=10)),
        ('basswow', 'On every hit|The bass says wow', dict(talk=100, word='wow', start='hits', once='once', tsync='1/4', sqz=48, slide=14, size=26, drive=82, lows=90, walls=45, breath=4, wide=10)),
        ('kitwah', 'On every hit|Every drum says wah', dict(talk=100, word='wah', start='hits', once='once', tsync='1/8', sqz=45, slide=10, size=16, drive=82, lows=45, walls=35, breath=8, wide=20)),
        ('radio', 'Old speakers|Old man on the phone', dict(front=35, open=60, sqz=100, nose=20, size=17, drive=92, breath=28, lows=0, wide=0)),
        ('megaphone', 'Old speakers|Through a megaphone', dict(front=15, open=85, lips=100, sqz=78, size=11, drive=92, breath=12, lows=0, wide=0, walls=30)),
        ('tinradio', 'Old speakers|A tin on a string', dict(front=88, open=22, lips=30, sqz=80, size=6.5, drive=80, breath=6, lows=0, wide=10, nose=45, walls=70)),
    ])


def fx_entry(t, d, levels):
    start = {q['k']: q['s'][2] for q in d['p']}
    start.update({c['k']: c.get('def', c['o'][0][0]) for c in d['sel']})
    known, words, out = {q['k']: q['s'] for q in d['p']}, {c['k']: [o[0] for o in c['o']] for c in d['sel']}, []
    for pid, name, v in d['presets']:
        for k, x in v.items():
            assert (known[k][0] <= x <= known[k][1]) if k in known else x in words[k], (t, pid, k, x)
        out.append({'id': pid, 'name': name, 'v': {**start, **v, 'gain': levels.get('fx.' + t, {}).get(pid, start['gain'])}})
    assert len({p['id'] for p in out}) == len(out) and d['start'] in [p['id'] for p in out]
    return {'color': d['color'], 'desc': d['desc'], 'group': d['group'], 'kind': 'fx', 'midi': False, 'name': d['name'], 'p': d['p'], 'presets': out,
            'sec': None, 'sel': d['sel'], 'tabs': None, 'type': t, 'viz': True, 'start': d['start']}


def work_out_fx(program, only):
    """every preset of the group's effects as loud as the sound that goes in (the middle of drums, chords and a lead), as far as Volume reaches"""
    sys.path.insert(0, HERE)
    import fx_preset_loudness as pl
    table = json.load(open(LEVELS, encoding='utf-8')) if os.path.exists(LEVELS) else {}
    for t, d in FX.items():
        if only and t not in only:
            continue
        level = table.setdefault('fx.' + t, {})
        for _ in range(4):
            found, moved = pl.measure(program, {t: [(p['id'], p['v']) for p in fx_entry(t, d, table)['presets']]}), 0
            for (_, pid), (change, peak) in found.items():
                now = round(min(9, max(-24, level.get(pid, 0) - change)), 1)
                moved = max(moved, abs(now - level.get(pid, 0)))
                level[pid] = now
            if moved < .3:
                break
        print(t, ' '.join('%s %g' % q for q in level.items()))
    write_levels(table)


def write_levels(table):
    with open(LEVELS, 'w', encoding='utf-8') as f:
        f.write('{\n' + ',\n'.join('"%s": %s' % (t, json.dumps(r, separators=(',', ':'))) for t, r in table.items()) + '\n}\n')


def add_flock(cat, presets):
    """cat: catalog.json; presets: {type: its line-by-line text block}. Takes the group's own out and puts them in again, at the end."""
    for part in ('fx', 'inst'):
        for d in cat[part]:
            if d['type'] not in FLOCK_INST and d['type'] not in FLOCK_FX:
                continue
            for c in d['sel']:
                if c['k'] == 'mot':
                    c['o'] = [o for o in c['o'] if o[0] != 'k'] + [FLOCK_CHOICE]
            if part == 'fx':
                d['presets'] = [p for p in d['presets'] if not p['id'].startswith('g5-')]
                by = {p['id']: p for p in d['presets']}
                for pid, name, base, v in FLOCK_FX[d['type']]:
                    words = {c['k']: [o[0] for o in c['o']] for c in d['sel'] if c['o']}
                    for k, x in v.items():
                        assert k in by[base]['v'] and (k not in words or x in words[k]), (d['type'], pid, k, x, words.get(k))
                    d['presets'].append({'id': pid, 'name': name, 'v': {**by[base]['v'], **v}})
    for t, more in FLOCK_INST.items():
        a = presets.index('"%s":{' % t)
        end = re.compile(r'\]\}(?=,\n"\w+":\{|\n\})').search(presets, presets.index('"list":[', a)).start()
        lines = [l.rstrip(',') for l in presets[a:end].split('\n')]
        head, rows = lines[0], [l for l in lines[1:] if l and '"id":"g5_' not in l]
        by = {json.loads(l)['id']: json.loads(l) for l in rows}
        for pid, name, group, base, v in more:
            assert all(k in by[base]['p'] for k in v), (t, pid, [k for k in v if k not in by[base]['p']])
            rows.append(json.dumps({'id': pid, 'name': name, 'g': group, 'p': {**by[base]['p'], **v}}, separators=(',', ':'), ensure_ascii=False))
        presets = presets[:a] + head + '\n' + ',\n'.join(rows) + presets[end:]
    return presets


def entry(t, d):
    return {'color': d['color'], 'desc': d['desc'], 'engine': '', 'group': d['group'], 'kind': 'inst', 'midi': False, 'name': d['name'], 'p': d['p'],
            'presets': [], 'sec': None, 'sel': d['sel'], 'tabs': None, 'type': t, 'viz': False}


def block(t, d, levels):
    start = {q['k']: q['s'][2] for q in d['p']}
    start.update({c['k']: c.get('def', c['o'][0][0]) for c in d['sel'] if c['k'] not in ('root', 'scale', 'srcT')})   # whose notes: the song's, a preset leaves them
    start.pop('src', None)
    known = {q['k']: q for q in d['p']}
    out = []
    for pid, name, group, v in d['presets']:
        for k, x in v.items():
            assert k in start, (t, pid, k)
            if k in known:
                assert known[k]['s'][0] <= x <= known[k]['s'][1], (t, pid, k, x)
            else:
                assert any(x == a for c in d['sel'] if c['k'] == k for a, _ in c['o']), (t, pid, k, x)
        out.append({'id': pid, 'name': name, 'g': group, 'p': {**start, **v, 'gain': levels.get(t, {}).get(pid, start['gain'])}})
    assert len({p['id'] for p in out}) == len(out)
    j = lambda o: json.dumps(o, separators=(',', ':'), ensure_ascii=False)
    return '"%s":{"def":"%s","new":%s,"list":[\n%s\n]}' % (t, out[0]['id'], j(out[0]['p']), ',\n'.join(j(p) for p in out))


def work_out(program, only):
    sys.path.insert(0, HERE)
    import preset_loudness as pl
    table = json.load(open(LEVELS, encoding='utf-8')) if os.path.exists(LEVELS) else {}
    for t, d in DEVICES.items():
        if only and t not in only:
            continue
        pl.KEY[t] = pl.IN_DB[t] = 'gain'
        todo = {t: json.loads('{' + block(t, d, table) + '}')[t]['list']}
        for _ in range(4):
            m, again = pl.measure(program, todo), []
            for p in todo[t]:
                loud, peak = m[(t, p['id'])]
                move = min(pl.TARGET - loud, pl.PEAK - peak)
                p['p']['gain'] = round(min(12, max(-24, p['p']['gain'] + move)), 1)
                table.setdefault(t, {})[p['id']] = p['p']['gain']
                if abs(move) > .2:
                    again.append(p)
            if not again:
                break
            todo = {t: again}
        print(t, ' '.join('%s %g' % q for q in table[t].items()))
    write_levels(table)


def main():
    if '--fx-levels' in sys.argv:
        at = sys.argv.index('--fx-levels')
        work_out_fx(sys.argv[at + 1], sys.argv[at + 2:])
    if '--levels' in sys.argv:
        at = sys.argv.index('--levels')
        work_out(sys.argv[at + 1], sys.argv[at + 2:])
    levels = json.load(open(LEVELS, encoding='utf-8')) if os.path.exists(LEVELS) else {}
    check = '--check' in sys.argv
    cat = json.load(open(CATALOG, encoding='utf-8'))
    was = json.dumps(cat, separators=(',', ':'), ensure_ascii=False)
    cat['inst'] = [d for d in cat['inst'] if d['type'] not in DEVICES] + [entry(t, d) for t, d in DEVICES.items()]
    cat['fx'] = [d for d in cat['fx'] if d['type'] not in FX] + [fx_entry(t, d, levels) for t, d in FX.items()]
    text = open(PRESETS, encoding='utf-8').read()
    new = add_flock(cat, text)
    now = json.dumps(cat, separators=(',', ':'), ensure_ascii=False)
    for t in DEVICES:
        new = re.sub(r',\n"%s":\{"def".*?\n\]\}' % t, '', new, flags=re.S)
    end = new.rstrip()
    assert end.endswith('}')
    new = end[:-1].rstrip() + ''.join(',\n' + block(t, d, levels) for t, d in DEVICES.items()) + '\n}' + new[len(end):]
    json.loads(new)
    if check:
        ok = was == now and text == new
        print('catalog.json and inst_presets.json', 'hold group G5' if ok else 'lack something of group G5: run this without --check')
        sys.exit(0 if ok else 1)
    open(CATALOG, 'w', encoding='utf-8').write(now)
    open(PRESETS, 'w', encoding='utf-8').write(new)
    print('written:', ', '.join('%s (%d dials, %d choices, %d presets)' % (d['name'], len(d['p']), len(d['sel']), len(d['presets'])) for d in DEVICES.values()))


if __name__ == '__main__':
    main()
