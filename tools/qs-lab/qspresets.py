# Task QS1 run 4: the 16 preset recipes of Quasar. Each is a set of changes against the contract's defaults
# (docs/quasar-instrument.md section 4 and, for the hole, the defaults the engine uses: native/instruments/quasar.cpp params()).
# python3 qspresets.py          plays every preset through the real engine (qsengine.py), measures it and writes docs/quasar-presets.json
# python3 qspresets.py --check  the same without writing; --alt adds the levels with the changes of docs/quasar-dsp.md 15
import json, os, sys
import numpy as np
import qsengine as En

HERE = os.path.dirname(os.path.abspath(__file__)); DOC = os.path.join(HERE, '..', '..', 'docs', 'quasar-presets.json')

# Quasar's own ids (the contract's table) and the hole's ids with the instrument's defaults
DEFAULTS = dict(
    fate='Merge', event='Merge', shot=1, voices=4, glide=0, tune=0, fine=0,
    bin=-6, btime=0.8, bsync='Free', bnote='1/1', bratio=0.8, bstart=3, becc=0, btilt=30, bharm=20, bwave=0, bcurve=0,
    rng=-6, rspin=0.7, rmodes=2, rover=30, rstrike=60, rlen=100,
    drn=-90, dripple=4, dscan=30, dmoan=40, dcav=20, doct=0,
    dsk=-90, din=1, dout=12, dheat=60, dflick=20, dfrate=6, dfifth=0, dspots=0, dvisc=50,
    mat=-90, mtab='basic', mpos=0, mwarp=0, msub=-90, mnoise=-90, mcut=20000, mres=0,
    real=0, msun=65,
    mass=60, depth=-90, sense=6, hold=20, tex=80, hor=180, hsync='Free', hnote='1/8', plunge=70, edge=50, pol='Black',
    hang=-90, linger=2, shift=7, bend=1.5, dim=50, dilate=30, blue=0, tilt=0, tstr=1, smear=20, tear=0,
    spin=0, srate=0.5, ssync='Free', snote='1/4', kepler=50, dopp=30, swid=100, sdir='Right',
    grain=32, heat=0, turb=10, q='Live', ring=0, orbits=0, pgap=40, pfade=12, glow=0,
    hawk=-90, htemp=50, hdel=0, hdsync='Free', hdnote='1/4', hout=0,
    cap=0, oper=250, osync='Free', onote='1/8', odec=6, insp=0,
    sp=0, place='After', curve=50, exp=60, pdel=0, pdsync='Free', pdnote='1/8', lo=0, hi=0, res=0, drift=20, drate=0.5, loop=0, shold=0, smute=0,
    mix=100, level=0, morph=0, b={})

OFF = dict(bin=-90, rng=-90)

# name, kind, words (shown), play (how to play it), p (changes), b (State B, the ids that differ), test = (notes, seconds)
PRESETS = [
 dict(name='The First Chirp', kind='real numbers', real_event='the 2015 merger',
      words='The first black hole merger ever measured, at its real pitch and its real speed: a low whoop of a sixth of a second that ends near 250 Hz. Nothing is moved; middle C plays it as it arrived.',
      play='Middle C is the real pitch. Other keys transpose it.',
      p=dict(fate='Merge', real=1, msun=68, bratio=0.81, rspin=0.67, bstart=2.84, bin=-2, rng=-2, btilt=30, bharm=20, rmodes=2, rover=30, rstrike=60, mass=0, hor=400),
      test=([(0.05, 0, 60)], 1.2)),
 dict(name='Perseus B Flat', kind='real numbers', real_event='the Perseus B flat',
      words='The pressure wave in the Perseus cluster, one wave every 9.6 million years, raised 57 octaves as NASA did: two layers an octave apart, turning slowly like a radar scan. A deep, eerie moan.',
      play='Hold the B flat above middle C: that key is the real wave raised 57 octaves. Lower B flats are 58, 59 ... octaves below.',
      p=dict(OFF, fate='Drone', shot=0, real=1, drn=-3, dripple=2, dscan=30, dmoan=40, dcav=20, doct=0, mass=30, hor=1500, linger=5, sp=18, exp=70),
      test=([(0.05, 4.0, 70)], 9.0)),
 dict(name='Three to Two', kind='real numbers', real_event='a 3:2 flickering disk',
      words='The gas disk of a real black hole of 6.3 Suns, at its real pitches: the two tones that such disks are seen to flicker in stand a pure fifth apart, near 300 and 450 Hz. The rest is the hiss of the orbiting gas, pulsing six times a second.',
      play='Hold middle C for the real pitches. Flicker and Fifth are the two knobs to play with.',
      p=dict(OFF, fate='Drone', shot=0, real=1, msun=6.3, rspin=0.7, dsk=-5, dfifth=100, dflick=30, dfrate=6, dheat=60, dvisc=35, dspots=0, dout=12, mass=30, hor=900, linger=2.5),
      test=([(0.05, 3.5, 60)], 7.0)),
 dict(name='Torn Star Kick', kind='kick',
      words='A star is torn apart: the glow jumps up and fades by the real power law, and the pitch sinks with it. On a low key that is a kick with a long, bending tail.',
      play='Low keys, A0 to A1. Spiral time is the length; Ring adds the knock.',
      p=dict(fate='Event', event='Tidal disruption', btime=0.45, bin=-90, rng=-5, rspin=0.5, rmodes=1, rover=60, rstrike=90, rlen=300, mass=20, hor=250, level=-2),
      test=([(0.05, 0, 33), (0.75, 0, 33)], 1.6)),
 dict(name='Infall Kick', kind='kick',
      words='A whole merger in about a tenth of a second: the two holes rush up four octaves into the beat and the new hole knocks once. A kick that pulls in before it hits.',
      play='Low keys, E1 to E2. The hit lands exactly at the end of Spiral time, so set it to a note length to place the hit on the beat.',
      p=dict(fate='Merge', btime=0.11, bstart=4, bcurve=35, bratio=1, bin=-3, bwave=10, bharm=20, rng=-1, rspin=0.2, rmodes=1, rover=100, rstrike=100, rlen=160, mass=20, hor=300, level=-2),
      test=([(0.05, 0, 31), (0.75, 0, 31)], 1.6)),
 dict(name='Jet Stab', kind='stab',
      words='A beam shot out of the hole, seen at an angle: a bright saw that jumps up an octave and falls back as the beam outruns its own light, with its twin sinking underneath. Short and hard: a stab for chords.',
      play='Chords around middle C. Tilt changes the gesture: 0 shoots straight up, 90 lets both beams sink.',
      p=dict(fate='Event', event='Jet', btime=0.28, bstart=2, btilt=35, bin=-90, rng=-90, voices=6, mass=25, hor=220, sp=12, level=4),
      test=([(0.05, 0, 57), (0.05, 0, 60), (0.05, 0, 64), (0.8, 0, 55), (0.8, 0, 59), (0.8, 0, 62)], 1.8)),
 dict(name='Kerr Pluck', kind='pluck',
      words='The ring of a fast-spinning hole, struck by the key: a short, woody pluck with a fifth and an octave inside it that are not quite in tune, because they are the real mode ratios.',
      play='Everywhere; lower keys ring longer (the real ring lasts a fixed number of swings). Hole spin is the sustain.',
      p=dict(fate='Drone', shot=1, btime=0.05, bin=-90, rng=-2, rspin=0.93, rmodes=3, rover=45, rstrike=85, rlen=500, voices=8, mass=20, hor=600, linger=0.6, level=-4),
      test=([(0.05, 0, 57), (0.35, 0, 64), (0.65, 0, 69), (0.95, 0, 76)], 2.2)),
 dict(name='Oval Orbit Pluck', kind='pluck',
      words='Two holes on an oval orbit: each close pass is a bright burst, the bursts come faster and faster, and after a fifth of a second they merge into one short ring. A pluck with a stutter in front.',
      play='Mid keys. Eccentric is the stutter, Spiral time its length.',
      p=dict(fate='Merge', btime=0.22, bstart=2, becc=75, bcurve=50, bratio=0.5, btilt=60, bharm=40, bin=-4, rng=-2, rspin=0.9, rmodes=2, rover=30, rstrike=70, rlen=400, voices=6, mass=20, hor=500, level=2),
      test=([(0.05, 0, 57), (0.6, 0, 64), (1.15, 0, 52)], 2.4)),
 dict(name='Extremal Bell', kind='bell',
      words='A hole spinning as fast as a hole can: its four modes move toward an octave below, the note, a fifth and an octave above without quite reaching them, and it sings for seconds. A soft, deep bell made only of the real ring.',
      play='Mid and high keys, chords welcome. Length is the sustain; Modes thins it out.',
      p=dict(fate='Drone', shot=1, btime=0.05, bin=-90, rng=-6, rspin=0.998, rmodes=4, rover=15, rstrike=45, rlen=900, btilt=45, voices=8, mass=15, hor=2500, linger=8, sp=22, exp=70, level=3),
      test=([(0.05, 0, 69), (0.9, 0, 76), (1.8, 0, 64)], 6.5)),
 dict(name='Cluster Moan', kind='drone',
      words='The Perseus wave with all its overtones, an octave down: seven layers swelling in turn, a slow scan that moves the sound around and lets it go hollow each time it crosses one of the four bubbles, and a wandering vowel on top.',
      play='Hold low keys for a long time. Scan is the speed of everything; Cavities the hollow drops.',
      p=dict(OFF, fate='Drone', shot=0, drn=-3, dripple=7, dscan=45, dmoan=70, dcav=45, doct=-1, dsk=-20, dheat=80, dvisc=70, dflick=10, mass=40, hor=2500, linger=6, sp=35, exp=75, level=2),
      b=dict(dscan=85, dmoan=100, dcav=80, dripple=12),
      test=([(0.05, 5.0, 46)], 9.0)),
 dict(name='Accretion Pad', kind='pad',
      words='The gas disk as a pad: eight rings of hiss stacked in fifths under the note, two bright knots circling with their Doppler sweep, a string table underneath, and the whole note circling the hole slowly.',
      play='Hold chords in the middle. On release each note spirals in. Morph goes hotter and rougher.',
      p=dict(OFF, fate='Orbit', shot=0, dsk=-8, dout=6.63, dheat=60, dvisc=30, dflick=15, dfrate=3, dfifth=35, dspots=2, btilt=40, mat=-12, mtab='strings', mpos=30, mcut=3500, mres=10,
             voices=6, mass=50, hor=1400, oper=1200, dopp=40, insp=60, kepler=50, spin=25, srate=0.3, sp=30, exp=70, level=0),
      b=dict(dheat=95, dvisc=80, dflick=45, dspots=4, mcut=9000),
      test=([(0.05, 3.0, 57), (0.05, 3.0, 64), (0.05, 3.0, 67)], 7.0)),
 dict(name='Inspiral Riser', kind='riser',
      words='Four seconds of two holes spiralling in, bent so that the climb is heard all the way (Curve), brighter and wider as they close in, ending in the merge and a long ring. The hit lands exactly at the end.',
      play='One key, where the final ring should sit. Sync Spiral time to two bars to land on the one. Curve 0 is the real law: nothing for a long time, then everything.',
      p=dict(fate='Merge', btime=4.0, bstart=3.5, bcurve=80, bratio=0.35, btilt=70, bharm=70, bwave=25, becc=20, bin=-3, rng=-4, rspin=0.96, rmodes=4, rover=40, rstrike=80, rlen=1000, mass=30, hor=3000, sp=25, exp=80, level=0),
      b=dict(becc=70, bwave=60),
      test=([(0.05, 0, 57)], 8.0)),
 dict(name='Merger Impact', kind='impact',
      words='The last tenth of a second of a merger on a low key, with every mode and overtone of the new hole struck as hard as it goes, three echoes from the light ring and a dark space after it.',
      play='Low keys, C1 to C2, one at a time.',
      p=dict(fate='Merge', btime=0.1, bstart=4, bcurve=20, bratio=0.25, btilt=60, bharm=100, bwave=35, bin=-5, rng=-4, rspin=0.6, rmodes=4, rover=100, rstrike=100, rlen=700, mnoise=-90, voices=2,
             mass=70, hor=1800, shift=12, dim=60, smear=40, orbits=3, pgap=55, pfade=8, ring=0, sp=40, exp=85, curve=70, level=-3),
      test=([(0.05, 0, 36)], 5.0)),
 dict(name='Spaghetti', kind='strange effect',
      words='A bright tone falls in feet first: the hole stretches it (lows fall later than highs), tears it, slows it and drags it down two octaves while it whirls around faster and faster.',
      play='Any key, short or long; each note takes about a second and a half to be eaten.',
      p=dict(OFF, fate='Collapse', mat=-4, mtab='vowel', mpos=45, mwarp=30, msub=-14, mcut=9000, mres=20, voices=4,
             mass=110, hor=1500, hold=80, plunge=60, shift=24, bend=1.2, dim=40, dilate=70, tilt=100, tstr=3, smear=60, tear=65, spin=85, srate=2.5, kepler=90, dopp=70, level=3),
      test=([(0.05, 0, 57), (2.2, 0, 64)], 4.5)),
 dict(name='Last Second', kind='strange effect',
      words='A tiny hole in its last two seconds: it glows hotter the smaller it gets, so pitch and level run away upward together and end in a flash. After the flash nothing is left, and nothing rings. The faint hiss is the glow itself.',
      play='High keys: the key is where it ends. Curve toward 0 holds it back longer; Start is how far it climbs.',
      p=dict(fate='Event', event='Evaporation', btime=2.2, bstart=5, bcurve=70, bin=-90, rng=-90, mass=30, hor=300, hawk=-14, htemp=85, sp=20, exp=60, level=5),
      test=([(0.05, 0, 84)], 3.5)),
 dict(name='Slingshot', kind='strange effect',
      words='A note that swings past the hole and gets away: it dips a full octave at the closest point, the deepest a real flyby can come back from, sharp on the way in and flat on the way out, crossing from one side to the other with hot knots of gas ringing along.',
      play='Mid keys; Spiral time is how long the pass takes. Redshift is the depth of the dip.',
      p=dict(OFF, fate='Flyby', shot=1, btime=2.4, mat=-6, mtab='glass', mpos=20, mcut=7000, dsk=-14, dspots=3, dvisc=20, dfifth=30, btilt=75, shift=12, bend=1.5, dopp=100, dim=60, swid=100, mass=40, hor=600, level=5),
      test=([(0.05, 0, 64)], 3.5)),
]


def full(pre, morph=False):
    P = dict(DEFAULTS); P.update(pre['p']); P['b'] = dict(pre.get('b', {}))
    if morph:
        P['morph'] = 100
    return P


def measure(build_dir=None):
    jobs = [(full(p), p['test'][0], p['test'][1]) for p in PRESETS]
    return [(y, En.stats(y)) for y, _ in En.render_many(jobs, build_dir=build_dir)]


def main():
    res = measure(); alt = None
    mor = [(i, En.stats(En.render(full(p, True), p['test'][0], p['test'][1]))) for i, p in enumerate(PRESETS) if p.get('b')]
    for i, st in mor:
        print('  Morph 100 %%: %-18s peak %.1f rms %.1f' % (PRESETS[i]['name'], st['peak_db'], st['rms_db']))
    if '--alt' in sys.argv:                    # also with the two changes of docs/quasar-dsp.md 15 (qsengine.build_alt)
        alt = measure(En.build_alt())
    out = []
    for i, (p, (y, s)) in enumerate(zip(PRESETS, res)):
        print('%-18s %-14s peak %6.1f  rms %6.1f  ends %5.2f s  centroid %5d Hz  width %.2f%s' % (p['name'], p['kind'], s['peak_db'], s['rms_db'], s['ends_s'], s['centroid_hz'], s['width'],
              '   | after the fix: peak %.1f rms %.1f' % (alt[i][1]['peak_db'], alt[i][1]['rms_db']) if alt else ''))
        d = dict(name=p['name'], kind=p['kind'], words=p['words'], play=p['play'], p=p['p'])
        if p.get('b'):
            d['b'] = p['b']
        if p.get('real_event'):
            d['real'] = p['real_event']
        d['test'] = dict(notes=[list(n) for n in p['test'][0]], seconds=p['test'][1])
        d['measured'] = {k: float(v) for k, v in s.items()}
        if alt:
            d['measured']['peak_db_with_dsp_15'] = float(alt[i][1]['peak_db'])
        out.append(d)
    if '--check' in sys.argv:
        return
    doc = dict(device='quasar', version=1, made_by='task QS1 run 4 (tools/qs-lab/qspresets.py)',
               note='Each preset is p: the ids that differ from defaults (the contract, docs/quasar-instrument.md section 4, and the hole\'s ids as the engine starts them). '
                    'b is State B (only the ids that differ from p; Morph goes there). kind is the browser group. words and play are for the preset\'s tooltip. '
                    'test is how it was played for measured (notes as [start s, length s (0 = one-shot or never released), MIDI key, ...]); measured is the real engine '
                    '(quasar.cpp, alengine 0.94) at 44.1 kHz: peak dB, RMS dB of the loudest 0.4 s, seconds until 60 dB under the peak, spectral centre, side over middle.',
               defaults=DEFAULTS, presets=out)
    with open(DOC, 'w') as f:
        json.dump(doc, f, indent=1); f.write('\n')
    print('wrote', DOC)


if __name__ == '__main__':
    main()
