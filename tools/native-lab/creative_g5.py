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
        ('init', 'Default', 'Init', {}),
        ('murmuration', 'Murmuration', 'Pad', dict(land=4.5, rest=45, birds=64, rng=26, oct=2, cut=2600, att=.8, rel=3.5, space=55, depth=70, det=12)),
        ('warmroost', 'Warm Roost', 'Pad', dict(start='notes', birds=32, oct=2, tone=12, vary=25, cut=900, res=4, att=.6, rel=2.5, det=9, vib=8, sub=35, air=6, space=40)),
        ('wingchoir', 'Choir of Wings', 'Pad', dict(land=1.2, birds=48, tone=52, vary=20, cut=5200, vox=85, vow=48, att=.5, rel=2.2, det=16, vib=45, oct=1, sub=12, space=50)),
        ('restlessdusk', 'Restless Dusk', 'Pad', dict(tog=62, rest=70, land=2.5, birds=56, rng=16, oct=2, tone=30, cut=1500, att=1.2, rel=4, space=60, depth=80, air=25, vib=30)),
        ('section', 'Section Settles', 'Strings', dict(land=.35, rng=5, birds=44, oct=1, tone=50, vary=18, cut=4200, res=3, att=.18, rel=.9, det=11, vib=42, glide=.18, sub=10, air=9, space=45, width=95)),
        ('lowstrings', 'Dark Cellos', 'Strings', dict(land=.25, rng=4, birds=36, oct=2, tone=54, vary=25, cut=1600, res=6, att=.35, rel=1.4, det=13, vib=35, glide=.35, sub=30, air=14, space=38, tune=-12)),
        ('stringswell', 'Bowed Horizon', 'Strings', dict(land=3, sky='one', rng=3, birds=64, oct=3, tone=48, cut=6500, att=2.4, rel=3, det=14, vib=28, sub=14, space=60, fenv=-35, fdec=4)),
        ('dusk', 'Endless Murmur', 'Texture', dict(tog=30, rest=60, birds=64, rng=30, tone=8, vary=60, cut=2100, att=2, rel=5, space=75, depth=100, air=30, sub=0, det=20)),
        ('hundredwings', 'Hundred Wings', 'Texture', dict(tog=0, rest=100, birds=64, rng=40, tone=95, vary=70, cut=700, res=45, att=.6, rel=2.5, space=50, depth=90, air=75, sub=0)),
        ('risechord', 'Rise to the Chord', 'FX', dict(sky='below', lsync='2', land=4, birds=64, rng=40, oct=3, tone=55, cut=7000, att=.6, rel=2, det=10, sub=45, space=45, rest=35)),
        ('fallchord', 'Sky Falls', 'FX', dict(sky='above', lsync='1', land=2, birds=64, rng=44, oct=3, tone=70, cut=9000, fenv=-60, fdec=2.5, att=.05, rel=1.2, sub=60, space=40, rest=55, leave=70)),
        ('scatter', 'Scatter', 'FX', dict(start='notes', leave=100, rest=90, rng=34, birds=56, tone=35, cut=5000, att=.004, dec=.3, sus=70, rel=5, space=65, depth=80, air=40, sub=0)),
        ('onebird', 'One Bird Leads', 'Lead', dict(start='notes', birds=6, oct=0, tone=46, vary=10, cut=2600, res=22, fenv=28, fdec=.35, att=.006, dec=.4, sus=75, rel=.22, det=8, vib=35, glide=.07, sub=22, air=0, space=22, width=45)),
        ('squadron', 'Squadron', 'Lead', dict(start='notes', birds=16, oct=1, tone=50, vary=0, cut=6800, res=10, fenv=15, fdec=.25, att=.004, dec=.5, sus=80, rel=.3, det=24, vib=8, glide=.05, sub=25, air=4, space=30, width=100)),
        ('reedlead', 'Reed Call', 'Lead', dict(start='notes', birds=4, oct=0, tone=100, vary=5, cut=2900, res=36, fenv=12, fdec=.5, att=.02, dec=.3, sus=85, rel=.18, det=5, vib=55, glide=.11, sub=10, air=30, space=26, width=30, vox=62, vow=62)),
        ('peck', 'Peck', 'Pluck', dict(land=.03, rng=9, rest=10, birds=10, oct=1, tone=88, vary=10, cut=2300, res=52, fenv=35, fdec=.06, att=.001, dec=.12, sus=0, rel=.06, det=9, vib=0, sub=6, air=0, space=38, width=70, tune=12)),
        ('glassbeak', 'Glass Beak', 'Pluck', dict(start='notes', birds=12, oct=3, tone=0, vary=10, cut=7000, res=10, fenv=20, fdec=.3, att=.001, dec=1.5, sus=0, rel=1.1, det=6, vib=0, sub=8, air=12, space=42, width=90)),
        ('feather', 'Feather Keys', 'Keys', dict(start='notes', birds=14, oct=1, tone=14, vary=15, cut=1300, res=6, fenv=30, fdec=.4, att=.003, dec=1.6, sus=18, rel=.35, det=7, vib=12, sub=24, air=5, space=28)),
        ('organflock', 'Flock Organ', 'Organ', dict(start='notes', birds=30, oct=4, tone=0, vary=0, cut=6000, res=0, att=.008, dec=.1, sus=100, rel=.09, det=3, vib=22, sub=30, air=8, space=35, width=60)),
        ('swanbrass', 'Swan Brass', 'Brass', dict(land=.09, sky='one', rng=2, birds=18, oct=1, tone=50, vary=10, cut=620, res=5, fenv=52, fdec=1.6, att=.07, dec=.8, sus=78, rel=.25, det=9, vib=20, glide=.09, sub=16, air=3, space=30)),
        ('skystab', 'Startled', 'Stab', dict(land=.06, rng=12, birds=40, oct=2, tone=54, vary=15, cut=2100, res=12, fenv=48, fdec=.35, att=.001, dec=.75, sus=0, rel=.5, det=22, vib=0, sub=45, air=10, space=68, width=100)),
        ('ravenbass', 'Raven Bass', 'Bass', dict(start='notes', birds=6, oct=0, tone=82, vary=10, cut=300, res=30, fenv=68, fdec=.05, att=.001, dec=.1, sus=0, rel=.03, det=5, vib=0, glide=.03, sub=75, air=0, space=0, width=20, depth=0, vsens=30)),
        ('underflock', 'Under the Flock', 'Sub bass', dict(start='notes', birds=4, oct=0, tone=0, vary=0, cut=120, res=0, fenv=18, fdec=.03, att=.002, dec=.14, sus=25, rel=.05, det=0, vib=0, glide=.05, sub=100, air=0, space=0, width=0, depth=0, vsens=20)),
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
        ('init', 'Default', 'Init', {}),
        ('shortleash', 'Short Leash', 'Bass', dict(turns='2', place=12, chaos=8, drive=25, cut=260, res=18, fenv=42, fdec=.12, att=.001, dec=.09, sus=0, rel=.05, sub=60, space=0, width=10, seam=10, play='mono')),
        ('tornbass', 'Torn Bass', 'Bass', dict(turns='4', place=46, chaos=38, heat=60, drive=92, cut=1900, res=12, fenv=15, fdec=.18, att=.001, dec=.13, sus=0, rel=.06, sub=70, space=4, width=35, seam=6)),
        ('snarl', 'Snarl', 'Bass', dict(path='pend', turns='4', place=30, chaos=14, heat=75, drive=55, cut=620, res=70, ft='bp', fenv=62, fdec=.09, att=.001, dec=.13, sus=0, rel=.05, sub=18, space=0, width=20, seam=8, penv=35)),
        ('stillair', 'Still Air', 'Sub bass', dict(path='spiral', place=8, heat=0, seam=60, cut=140, res=0, ktrk=60, att=.002, dec=.14, sus=20, rel=.06, sub=100, subo='0', space=0, width=0, fenv=15, fdec=.04)),
        ('spirallead', 'Spiral Lead', 'Lead', dict(path='spiral', turns='3', place=34, chaos=10, heat=55, uni=3, det=11, spread=16, drive=20, cut=2400, res=20, fenv=22, fdec=.3, dec=.5, sus=80, rel=.22, sub=28, glide=.05, space=24, width=55, play='mono')),
        ('stormlead', 'Eye of the Storm', 'Lead', dict(turns='2', place=62, chaos=26, heat=68, drive=48, cut=3800, res=12, dec=.6, sus=85, rel=.25, sub=30, glide=.08, space=28, width=70, flya=14, flyr=4.6, play='mono')),
        ('silverwire', 'Silver Wire', 'Lead', dict(path='pend', turns='3', place=18, heat=35, uni=4, det=17, spread=22, cut=9000, res=16, fenv=10, fdec=.4, att=.012, dec=.6, sus=78, rel=.3, sub=16, space=32, width=90)),
        ('weather', 'Slow Weather', 'Pad', dict(turns='2', place=40, uni=5, det=14, spread=35, flya=30, flyr=.07, seam=40, cut=1300, res=6, att=.9, dec=2, sus=90, rel=2.8, sub=22, space=55, width=90, chaos=6)),
        ('foldedsky', 'Folded Sky', 'Pad', dict(path='spiral', turns='4', place=55, heat=30, uni=4, det=10, spread=28, flya=22, flyr=.11, seam=55, cut=2000, res=12, fenv=-20, fdec=3, att=1.4, dec=2, sus=92, rel=3.4, sub=18, space=60, width=100)),
        ('twomoons', 'Two Moons', 'Pad', dict(path='pend', turns='2', place=70, heat=20, uni=4, det=20, spread=45, flya=26, flyr=.05, seam=70, cut=800, res=10, att=.6, dec=2, sus=88, rel=2.4, sub=30, space=48, width=80, view=35)),
        ('pinned', 'Pinned', 'Pluck', dict(turns='2', place=25, cut=900, res=46, fenv=52, fdec=.07, tune=12, att=.001, dec=.26, sus=0, rel=.09, sub=18, space=14, width=60, penv=30, uni=2, det=7, spread=12)),
        ('glasswing', 'Glasswing', 'Pluck', dict(path='spiral', turns='1', place=74, heat=10, seam=35, cut=4200, res=6, fenv=35, fdec=.2, att=.001, dec=.42, sus=0, rel=.25, sub=12, space=34, width=90, uni=3, det=6, spread=8, tune=12)),
        ('mothkeys', 'Moth Keys', 'Keys', dict(path='pend', turns='1', place=8, heat=12, seam=45, cut=1500, res=4, fenv=30, fdec=.5, att=.002, dec=1.8, sus=14, rel=.35, sub=22, space=24, width=50, uni=2, det=5, spread=6, vsens=75)),
        ('strangebell', 'Strange Bell', 'Bell', dict(turns='6', place=83, heat=70, view=48, seam=24, cut=7000, res=0, fenv=20, fdec=.8, att=.001, dec=2.6, sus=0, rel=1.6, sub=0, space=48, width=85, penv=-25, drive=0)),
        ('silkthread', 'Silk Thread', 'Strings', dict(turns='1', place=52, uni=7, det=16, spread=24, seam=18, cut=2700, res=4, att=.22, dec=1, sus=92, rel=.8, sub=10, space=44, width=95, flya=8, flyr=5.2)),
        ('chrysalis', 'Chrysalis Organ', 'Organ', dict(path='spiral', turns='2', place=5, heat=0, seam=80, cut=5200, res=0, att=.006, dec=.1, sus=100, rel=.08, sub=45, space=30, width=60, uni=2, det=4, spread=4, flya=6, flyr=6.4)),
        ('stormbrass', 'Storm Brass', 'Brass', dict(turns='2', place=30, chaos=7, heat=58, uni=3, det=9, spread=10, drive=48, cut=1000, res=10, fenv=48, fdec=1.2, att=.07, dec=.9, sus=80, rel=.2, sub=20, space=26, width=60)),
        ('stung', 'Stung', 'Stab', dict(path='pend', turns='3', place=60, chaos=12, heat=55, uni=4, det=18, spread=30, drive=35, cut=1100, res=26, fenv=50, fdec=.22, att=.001, dec=.38, sus=0, rel=.18, sub=24, space=52, width=100)),
        ('flutter', 'Flutter', 'Arp', dict(path='spiral', turns='4', place=15, cut=2600, res=30, ft='bp', fenv=20, fdec=.08, att=.001, dec=.2, sus=0, rel=.12, sub=0, space=46, width=80, flya=70, flys='1', seam=20, uni=2, det=8, spread=40)),
        ('offleash', 'Off the Leash', 'Texture', dict(chaos=100, heat=45, uni=5, det=30, spread=100, cut=1800, res=15, att=.8, dec=2, sus=90, rel=3, space=65, width=100, tune=-12)),
        ('rust', 'Swinging Rust', 'Texture', dict(path='pend', turns='6', chaos=62, heat=90, uni=3, det=40, spread=80, drive=40, cut=1200, res=38, ft='bp', att=.5, dec=2, sus=95, rel=2.5, space=50, width=100, flya=60, flyr=.09)),
        ('letgo', 'Let Go', 'FX', dict(path='spiral', turns='6', chaos=45, heat=85, place=0, penv=100, fdec=4, drive=60, cut=400, fenv=80, res=35, uni=5, det=24, spread=60, att=.02, dec=3, sus=70, rel=1.5, sub=30, space=55, width=100)),
        ('hurricane', 'Hurricane', 'FX', dict(turns='6', chaos=80, heat=100, ft='hp', cut=300, res=30, fenv=45, fdec=6, uni=7, det=60, spread=100, drive=30, att=1.5, dec=3, sus=90, rel=2, space=60, width=100, flya=100, flyr=.3)),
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
        ('init', 'Default', 'Init', {}),
        ('tenor', 'First Light', 'Lead', dict(front=62, open=62, lips=48, size=14.5, press=72, vib=40, vdel=.4, breath=14, human=45, glide=.07, scoop=-1, space=34, att=.04, rel=.3, play='mono')),
        ('diva', 'Glass Balcony', 'Lead', dict(front=30, open=70, size=13.5, press=70, vib=55, vrate=5.8, vdel=.25, breath=8, human=30, glide=.09, space=46, rel=.45, walls=30, play='mono')),
        ('growler', 'Gravel Prophet', 'Lead', dict(front=25, open=80, size=21, press=92, rasp=70, vib=12, breath=30, human=70, sqz=30, glide=.03, scoop=-2, space=18, att=.01, play='mono')),
        ('choirah', 'Choir at Noon', 'Pad', dict(front=10, open=90, sing=4, spread=60, size=16.5, press=48, breath=24, vib=30, human=60, att=.5, rel=1.4, space=62, width=95)),
        ('choiroo', 'Moon Choir', 'Pad', dict(front=5, open=12, sing=4, spread=50, size=17.5, press=38, breath=30, vib=22, human=55, att=.9, rel=2.2, space=70, width=95, sub=12)),
        ('morph', 'Slow Vowels', 'Pad', dict(talk=90, word='ayee', tsync='2', slide=95, sing=3, spread=55, size=12.5, walls=35, press=52, breath=16, human=40, vib=16, att=.7, rel=1.8, space=52, width=90)),
        ('monks', 'Nine Monks', 'Pad', dict(talk=100, word='om', trate=6, slide=80, once='once', sing=3, spread=70, size=22, press=74, rasp=16, tune=-12, breath=12, vib=6, human=50, att=.35, rel=1.6, space=66, walls=35)),
        ('oohstring', 'Humming Strings', 'Strings', dict(front=35, open=30, lips=30, nose=45, sing=5, spread=80, size=15, press=60, vib=42, breath=12, human=50, att=.28, rel=.9, space=48, width=100)),
        ('reedpipe', 'Nose Organ', 'Organ', dict(front=60, open=50, nose=80, size=19, walls=70, press=76, breath=5, human=6, vib=12, vdel=0, att=.012, dec=.1, sus=100, rel=.09, space=38, sing=2, spread=30, sub=22)),
        ('brassmouth', 'Mouth Brass', 'Brass', dict(front=20, open=75, talk=70, word='wah', trate=.5, once='once', sing=3, spread=30, size=20, walls=55, press=88, breath=6, human=22, vib=14, att=.025, dec=.6, sus=82, rel=.16, space=28, slide=30)),
        ('talkbass', 'Talking Bass', 'Bass', dict(talk=100, word='yeah', trate=.17, once='once', slide=14, size=13, walls=60, press=97, breath=0, human=8, vib=0, att=.001, dec=.13, sus=0, rel=.05, sub=22, space=0, tune=0, keyf=0, play='mono', glide=.03)),
        ('ogrebass', 'Ogre', 'Bass', dict(front=8, open=80, size=38, sqz=35, press=96, rasp=55, breath=12, human=25, vib=0, att=.001, dec=.12, sus=0, rel=.05, sub=60, space=4, keyf=0, walls=30, talk=60, word='wah', trate=.3, once='once', slide=20)),
        ('undersub', 'Chest Tone', 'Sub bass', dict(front=0, open=5, size=30, press=20, breath=0, human=0, vib=0, att=.002, dec=.14, sus=15, rel=.06, sub=100, space=0, keyf=0, cut=700)),
        ('popvow', 'Pop Talk', 'Pluck', dict(talk=100, word='baba', trate=.42, once='once', slide=12, size=15, press=72, breath=8, human=15, vib=0, att=.001, dec=.3, sus=0, rel=.1, space=22, walls=45, sub=14)),
        ('drops', 'Tongue Drops', 'Pluck', dict(front=90, open=30, tip=0, size=9, walls=85, press=45, breath=10, human=10, vib=0, att=.001, dec=.16, sus=0, rel=.12, space=34, talk=80, word='yoyo', trate=.3, once='once', slide=10)),
        ('lalakeys', 'La La Keys', 'Keys', dict(talk=100, word='lala', trate=.9, once='once', slide=20, size=14.5, press=50, breath=15, human=25, vib=12, vdel=.4, att=.004, dec=1.4, sus=25, rel=.3, space=26, walls=25, vsens=75)),
        ('bellmouth', 'Bronze Mouth', 'Bell', dict(front=80, open=15, size=12, walls=100, press=30, breath=22, human=5, vib=0, att=.001, dec=.5, sus=0, rel=1.2, space=55, nose=30, sing=2, spread=100, width=100)),
        ('heyey', 'Hey You', 'Stab', dict(talk=100, word='ayee', trate=.34, once='once', sing=4, spread=70, slide=25, size=17, press=85, breath=20, rasp=12, human=60, vib=0, att=.004, dec=.42, sus=0, rel=.18, space=58, width=100)),
        ('chatter', 'Small Talk', 'Arp', dict(talk=100, word='chat', tsync='1', slide=18, size=10.5, press=66, breath=12, human=25, vib=0, att=.002, dec=.18, sus=0, rel=.08, space=24, walls=30)),
        ('whisper', 'Whisper Wall', 'Texture', dict(voice=0, breath=100, talk=100, word='chat', trate=2.4, slide=30, sing=5, spread=100, size=15, att=.5, rel=1.8, space=60, width=100, human=60)),
        ('crowd', 'Market Square', 'Texture', dict(voice=70, breath=45, talk=100, word='chat', trate=1.7, slide=26, sing=5, spread=100, size=16, press=60, human=100, vib=0, att=.7, rel=2, space=50, width=100, keyf=60, rasp=10)),
        ('swallow', 'Swallowed', 'FX', dict(talk=100, word='wow', trate=3, slide=60, size=42, walls=60, press=94, rasp=45, sqz=50, breath=30, scoop=-12, sing=3, spread=90, att=.05, rel=1.5, space=55, width=100)),
        ('hush', 'Wind in the Teeth', 'FX', dict(voice=25, breath=90, talk=100, word='hush', trate=2, slide=55, size=12, press=30, sing=3, spread=80, att=.2, rel=1.5, space=65, width=100, walls=50)),
    ])


# ------------------------------------------------------------------------------------------------- Canvas
# the pictures it is made with stand in native/engine/core/canvas_pic.h (names); one that was painted is a text that begins with C1
PICTURES = [('@' + a, b) for a, b in re.findall(r'\{"(\w+)", "([^"]+)"\}', open(os.path.join(HERE, '..', '..', 'native', 'engine', 'core', 'canvas_pic.h'), encoding='utf-8').read().split('static const Named N[]')[1].split('n = (int)')[0])]
DEVICES['canvs'] = dict(
    name='Canvas', group='Synths', color='#ffb454',
    desc='Paint the sound: left to right is time, up and down is pitch, bright is loud. Nearly two hundred pure tones follow your brush, free or on the song\'s notes, and a photo or a sound can be dropped in and painted over.',
    p=[dial('pace', 'Speed', .125, 8, 1, 'x', 1), dial('secs', 'Length', .05, 60, 4, 's', 1), dial('pos', 'Position', 0, 100, 0, '%'), dial('soft', 'Soft edges', 0, 100, 25, '%'),
       dial('line', 'Joined lines', 0, 100, 100, '%'), dial('ring', 'Ring', 0, 10, 0, 's'), dial('pluck', 'Pluck', 0, 100, 0, '%'), dial('att', 'Attack', .001, 10, .004, 's', 1),
       dial('rel', 'Release', .004, 15, .4, 's', 1), dial('low', 'Lowest note', 12, 84, 24, 'st'), dial('range', 'Range', 12, 120, 96, 'st'), dial('col', 'Colour', 0, 100, 0, '%'),
       dial('tilt', 'Tilt', -12, 6, -3, 'dB'), dial('cut', 'Bright', 60, 20000, 20000, 'Hz', 1), dial('rough', 'Breath', 0, 100, 0, '%'), dial('drift', 'Drift', 0, 100, 25, '%'),
       dial('vib', 'Vibrato', 0, 100, 0, '%'), dial('focus', 'Focus', 0, 100, 0, '%'), dial('contr', 'Contrast', 0, 100, 0, '%'), dial('even', 'Even', 0, 100, 70, '%'),
       dial('width', 'Width', 0, 100, 60, '%'), dial('space', 'Space', 0, 100, 25, '%'), dial('snd', 'Sound', 0, 200, 100, '%'), dial('seed', 'Seed', 1, 99, 1, 'n'),
       dial('tune', 'Tune', -24, 24, 0, 'st'), dial('fine', 'Fine', -100, 100, 0, 'ct'), dial('vsens', 'Velocity', 0, 100, 50, '%'), dial('gain', 'Volume', -24, 12, 0, 'dB')],
    sel=[choice('pic', 'Picture', PICTURES, '@421'), choice('len', 'Lasts', [('off', 'Free'), ('1/4', '1/4'), ('1/2', '1/2'), ('1', '1 bar'), ('2', '2 bars'), ('4', '4 bars'), ('8', '8 bars'), ('16', '16 bars')], '4'),
         choice('way', 'Line goes', [('on', 'Left to right'), ('back', 'Right to left'), ('both', 'There and back'), ('still', 'Stands still')], 'on'),
         choice('rep', 'Then', [('loop', 'Again and again'), ('once', 'Ends')], 'loop'), choice('play', 'Begins', [('note', 'With the note'), ('song', 'With the song')], 'note'),
         choice('keys', 'Keys', [('move', 'Move the picture'), ('held', 'Rows land on them'), ('fixed', 'Only play it')], 'move'), choice('buf', 'Sound in it', [('', 'None'), ('@load', 'Load a file\u2026')], '')]
        + [dict(c, o=[['off', 'Free'], ['semi', 'Every semitone']] + c['o'][1:]) if c['k'] == 'src' else c for c in song_notes('Rows on', 'Free')],
    presets=[
        ('init', 'Default', 'Init', {}),
        ('highplains', 'High Plains', 'Pad', dict(keys='held', pic='@mountains', len='8', soft=45, att=.8, rel=2.5, space=55, drift=40, col=22, cut=3500, width=85)),
        ('loom', 'Loom', 'Pad', dict(keys='held', pic='@weave', len='4', col=48, cut=2200, soft=40, att=.5, rel=2, space=50, width=95, tilt=-2)),
        ('longwater', 'Long Water', 'Pad', dict(keys='held', pic='@waves', len='4', way='both', soft=55, col=8, vib=20, att=1.1, rel=3, space=62, tilt=-5, width=80)),
        ('basementhum', 'Basement Hum', 'Pad', dict(pic='@low', len='8', soft=70, col=0, att=1.4, rel=2.2, space=35, tilt=-1, rough=22, drift=45, width=70, tune=12)),
        ('bowedlight', 'Bowed Light', 'Strings', dict(pic='@string', len='off', secs=3, way='both', att=.24, rel=.8, vib=48, drift=55, rough=14, cut=4500, space=46, tilt=-2, width=90)),
        ('ghostvowels', 'Ghost Vowels', 'Lead', dict(pic='@mouth', len='1', att=.03, rel=.22, vib=42, tune=12, drift=20, rough=8, space=34, tilt=-1.5, cut=4200, width=40, soft=35)),
        ('neonline', 'Neon Line', 'Lead', dict(pic='@string', way='still', pos=10, att=.004, rel=.14, vib=30, tilt=3.5, cut=13000, drift=12, width=28, space=22, even=40)),
        ('tinhorns', 'Tin Horns', 'Brass', dict(pic='@brass', len='off', secs=3.6, att=.02, rel=.16, tilt=-.5, cut=3400, vib=14, drift=30, space=30, width=55, col=20)),
        ('paperorgan', 'Paper Organ', 'Organ', dict(pic='@organ', way='still', att=.006, rel=.08, tilt=0, drift=6, space=38, col=12, width=70)),
        ('fourchords', 'Four Postcards', 'Keys', dict(keys='held', pic='@bars', len='4', att=.004, rel=.5, ring=.9, pluck=45, col=30, cut=2600, space=36, tilt=-4)),
        ('struckbronze', 'Struck Bronze', 'Bell', dict(pic='@bell', len='off', secs=4.5, rep='once', rel=2, ring=.6, space=48, tilt=-1, drift=30, width=85)),
        ('glassrain', 'Glass Drops', 'Bell', dict(keys='held', pic='@glass', len='2', ring=2.6, pluck=85, rel=2.4, space=58, tilt=-1.5, width=100, drift=10)),
        ('inkdrop', 'Ink Drop', 'Pluck', dict(pic='@pluck', len='off', secs=.55, rep='once', rel=.1, tilt=-1, space=18, drift=10, width=55, even=30)),
        ('stairwell', 'Stairwell', 'Arp', dict(keys='held', pic='@stairs', len='1', col=42, cut=3800, rel=.12, ring=.12, space=30, tilt=-2, width=70)),
        ('inkrain', 'Ink Rain', 'Arp', dict(keys='held', pic='@rain', len='1', ring=.35, pluck=70, rel=.3, space=40, width=100, tilt=-2.5)),
        ('pulsegrid', 'Pulse Grid', 'Stab', dict(keys='held', pic='@pulse', len='1', col=62, cut=5200, rel=.08, space=16, tilt=-1, width=80, soft=8)),
        ('blackink', 'Black Ink', 'Bass', dict(pic='@pluck', len='off', secs=.34, rep='once', rel=.03, tune=-24, tilt=1.5, cut=1700, space=0, drift=0, width=0, even=20, soft=0, col=70)),
        ('graphite', 'Graphite', 'Sub bass', dict(pic='@pluck', len='off', secs=.42, rep='once', rel=.05, tune=-24, tilt=-10, cut=130, space=0, drift=0, width=0, even=20, soft=0)),
        ('riverstones', 'River Stones', 'Texture', dict(keys='held', pic='@river', len='4', soft=10, ring=.5, rel=1.6, space=52, width=100, rough=30, tilt=-3.5)),
        ('starmap', 'Star Map', 'Texture', dict(keys='held', pic='@stars', len='4', ring=3.4, pluck=90, rel=3, space=72, width=100, tilt=-2, tune=-12)),
        ('dawnbirds', 'Dawn Birds', 'FX', dict(keys='fixed', pic='@birds', len='2', rel=.6, space=60, width=100, tilt=0, soft=5, tune=-12)),
        ('firstsun', 'First Sun', 'FX', dict(keys='held', pic='@sunrise', len='2', rep='once', col=55, cut=8500, rel=1.4, space=44, tilt=-1.5, width=100)),
        ('whirl', 'Whirlpool', 'FX', dict(keys='held', pic='@spiral', len='2', col=75, cut=3000, rel=.8, space=50, width=90, rough=35, tilt=-3)),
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
    start='yeah',
    presets=[
        ('yeah', 'Words|Yeah, on the bar', dict(talk=100, word='yeah', tsync='1/2', slide=45, breath=14)),
        ('chat', 'Words|Small talk', dict(talk=100, word='chat', tsync='1', slide=25, breath=30, size=15)),
        ('aeiou', 'Words|Vowel school', dict(talk=100, word='aeiou', tsync='2', slide=65, breath=6, wide=35, size=13)),
        ('lala', 'Words|La la chords', dict(talk=100, word='lala', tsync='1/4', slide=22, size=11, breath=16, lows=25, walls=35)),
        ('hush', 'Words|Oh, hush', dict(talk=100, word='hush', tsync='1', slide=30, breath=55, drive=30)),
        ('mantra', 'Words|Mantra', dict(talk=100, word='om', tsync='4', slide=90, size=24, walls=60, wide=60, lows=30, drive=10)),
        ('hitwow', 'On every hit|Drums say wow', dict(talk=100, word='wow', start='hits', once='once', tsync='1/4', slide=15, drive=35, lows=90, breath=25)),
        ('hitbaba', 'On every hit|Baba beat', dict(talk=100, word='baba', start='hits', once='once', tsync='1/4', slide=8, size=13, lows=85, breath=20, drive=30)),
        ('hitchat', 'On every hit|Every hit a syllable', dict(talk=100, word='chat', start='hits', once='once', tsync='1', slide=10, size=18.5, breath=40, drive=40, lows=80)),
        ('wahloud', 'Loudness|Mouth wah', dict(loud=100, front=0, open=0, lips=10, size=20, slide=12, drive=62, lows=50, breath=0)),
        ('backwah', 'Loudness|Shuts when loud', dict(loud=-100, front=80, open=50, slide=18, drive=25, wide=40)),
        ('growl', 'Loudness|Growling bass', dict(loud=70, front=5, open=20, sqz=55, size=24, slide=14, drive=75, lows=90, walls=40, breath=8, wide=10)),
        ('mimic', 'Copy|Copies the singer', dict(copy=100, dyn=70, breath=40, drive=50, slide=16, lows=12)),
        ('ghostmimic', 'Copy|Half a copy, twice as big', dict(copy=75, dyn=30, size=28, walls=45, breath=25, wide=60, drive=30)),
        ('selfie', 'Copy|Listens to itself', dict(copy=100, dyn=0, size=7.5, walls=50, drive=35, breath=5, lows=25, wide=50)),
        ('mouse', 'Rooms of flesh|Inside a mouse', dict(front=70, open=35, size=6, walls=55, wide=30, lows=75, mix=80)),
        ('giant', 'Rooms of flesh|Inside a giant', dict(front=20, open=60, size=46, walls=75, wide=70, lows=60, mix=85)),
        ('glass', 'Rooms of flesh|Glass throat', dict(front=95, open=10, size=19, walls=100, wide=60, drive=5, breath=0, mix=65)),
        ('nasal', 'Rooms of flesh|Down the nose', dict(front=80, open=30, lips=8, nose=100, size=12, sqz=45, drive=40, lows=0, wide=45)),
        ('radio', 'Rooms of flesh|Old man on the phone', dict(front=35, open=60, sqz=100, nose=20, size=17, drive=92, breath=28, lows=0, wide=0)),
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
    start.update({c['k']: c.get('def', c['o'][0][0]) for c in d['sel'] if c['k'] not in ('root', 'scale', 'srcT', 'buf')})   # a sound that was dropped in and whose notes: the song's, a preset leaves them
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
