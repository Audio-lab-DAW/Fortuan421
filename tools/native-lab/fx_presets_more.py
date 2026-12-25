#!/usr/bin/env python3
"""More effect presets (Ilja, 23 Dec 2026: more presets with more variation, in tidy groups).
Each one moves controls that the effect's older presets all left alone (found with fx_preset_alike.cpp and a count of
the values every control takes over an effect's presets). A preset here names only what differs from the effect's first
preset (in an effect without any: from its dials' own start); the script writes the full set of values, so a preset always
sets every control.

  python3 tools/native-lab/fx_presets_more.py            adds the presets that native/app/devices/catalog.json lacks
  python3 tools/native-lab/fx_presets_more.py --check    says what it would add, writes nothing

catalog.json is one line, so two branches that change it always conflict: take the other side's file, then run this
again. It never changes or removes a preset that is there, and it keeps every other byte of the file."""
import json, os, sys

PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'native', 'app', 'devices', 'catalog.json')

# type: [(id, 'Group|Name', {what differs from the first preset})]
MORE = {
 'drive': [
  ('m-dark-tube', 'Colour|Dark tube, lopsided', dict(drive=45, tone=3500, bias=35)),
  ('m-telephone', 'Colour|Telephone', dict(drive=70, tone=2200)),
  ('m-asym-bite', 'Colour|Lopsided bite, bright', dict(drive=55, bias=70, tone=12000)),
  ('m-even-soft', 'Colour|Even overtones, soft', dict(drive=20, bias=50)),
  ('m-neg-crunch', 'Colour|Crunch, pushed down', dict(drive=60, bias=-60, tone=9000)),
  ('m-muffled-fuzz', 'Colour|Muffled fuzz', dict(drive=90, tone=1500, mix=80)),
  ('m-bass-dark', 'Colour|Dark bass layer, mixed under', dict(drive=65, tone=1200, mix=40)),
  ('m-smooth-top', 'Colour|Smooth top', dict(drive=35, tone=6000)),
  ('m-starved', 'Colour|Starved fuzz, sputtering', dict(drive=100, bias=100, tone=5000)),
  ('m-radio', 'Colour|Radio voice', dict(drive=50, tone=4000, bias=-30, mix=70)),
 ],
 'comp': [
  ('m-ny-drums', 'Parallel|New York drums', dict(threshold=-30, ratio=10, attack=5, release=100, makeup=8, mix=40)),
  ('m-par-vocal', 'Parallel|Vocal thickener', dict(threshold=-28, ratio=6, attack=8, release=150, makeup=6, mix=35, rms=50)),
  ('m-par-bass', 'Parallel|Bass density', dict(threshold=-26, ratio=8, attack=20, release=120, makeup=5, mix=50, hpf=40)),
  ('m-par-mix', 'Parallel|Mix lift, soft knee', dict(threshold=-24, ratio=3, attack=30, release=200, makeup=4, mix=30, knee=12, hpf=80)),
  ('m-soft-level', 'Smooth|Soft knee leveller', dict(threshold=-24, ratio=3, attack=15, release=250, knee=24, rms=80, makeup=4)),
  ('m-rms-glue', 'Smooth|Slow glue by loudness', dict(threshold=-20, ratio=2, attack=40, release=400, knee=12, rms=100, makeup=2)),
  ('m-hard-knee', 'Smooth|Hard knee, grabs at once', dict(threshold=-14, ratio=20, attack=1, release=60, knee=0, makeup=2)),
  ('m-kick-pass', 'Low end left alone|Bus, the kick passes', dict(threshold=-20, ratio=4, attack=10, release=150, hpf=120, makeup=3)),
  ('m-master-sub', 'Low end left alone|Master, sub untouched', dict(threshold=-18, ratio=1.5, attack=30, release=300, hpf=80, knee=18, rms=60, makeup=1)),
  ('m-drums-punch', 'Low end left alone|Drum bus, kick keeps its punch', dict(threshold=-24, ratio=6, attack=5, release=100, hpf=200, knee=6, makeup=4, mix=80)),
 ],
 'delay': [
  ('m-smear-quarter', 'Diffused|Smeared 1/4', dict(sync='1/4', time=.5, feedback=45, diff=70, mix=28)),
  ('m-cloud', 'Diffused|Echo cloud, nearly a reverb', dict(sync='free', time=.32, feedback=60, diff=100, mix=30, highcut=6000)),
  ('m-soft-slap', 'Diffused|Soft slap', dict(sync='free', time=.11, feedback=10, diff=50, mix=25)),
  ('m-dark-wash', 'Diffused|Dark wash, long', dict(sync='free', time=.55, feedback=70, diff=85, highcut=2500, lowcut=300, mix=32)),
  ('m-duck-vocal', 'Ducked|Vocal echo, clears while singing', dict(sync='1/4 dotted', time=.375, feedback=45, duck=70, mix=30)),
  ('m-duck-lead', 'Ducked|Lead throw, loud in the gaps', dict(sync='1/4', time=.5, feedback=60, duck=90, mix=35, ping=True)),
  ('m-duck-amb', 'Ducked|Diffused room behind the sound', dict(sync='1/8', time=.25, feedback=50, duck=60, diff=80, mix=35)),
  ('m-duck-snare', 'Ducked|Snare echo between the hits', dict(sync='1/8 dotted', time=.1875, feedback=35, duck=80, lowcut=400, mix=28)),
 ],
 'tdelay': [
  ('m-tape-worn', 'Worn tape|Old tape, soft and unsteady', dict(tape=70, wow=45, drive=40, highcut=3200)),
  ('m-tape-hot', 'Worn tape|Hot tape, saturated repeats', dict(tape=100, drive=70, feedback=40, highcut=4000)),
  ('m-tape-clean', 'Worn tape|Light tape colour', dict(tape=35, wow=10, drive=15, highcut=9000)),
  ('m-diff-pad', 'Diffused|Repeats melt into a pad', dict(diff=90, feedback=55, mix=35, width=100)),
  ('m-diff-slap', 'Diffused|Blurred slap', dict(sync='free', time=.09, diff=60, feedback=14, mix=26)),
  ('m-duck-throw', 'Ducked|Throw that waits for the gaps', dict(duck=85, feedback=50, mix=35)),
  ('m-duck-tape', 'Ducked|Ducked tape echo', dict(duck=60, tape=60, wow=35, feedback=40)),
  ('m-all-three', 'Diffused|Tape cloud, ducked', dict(duck=50, tape=50, diff=75, feedback=50, mix=34, width=100)),
 ],
 'reverb': [
  ('m-duck-vocal', 'Ducked|Vocal hall, clears while singing', dict(decay=2.6, predelay=30, damp=7000, duck=65, mix=28)),
  ('m-duck-snare', 'Ducked|Snare bloom after the hit', dict(decay=1.6, predelay=10, damp=9000, duck=80, mix=30, lowcut=200)),
  ('m-duck-pad', 'Ducked|Long tail that breathes', dict(decay=6, predelay=20, damp=5000, duck=50, mix=35)),
  ('m-duck-lead', 'Ducked|Lead space, loud in the gaps', dict(decay=3.2, predelay=40, damp=8000, duck=90, mix=32)),
  ('m-duck-room', 'Ducked|Drum room, tucked under', dict(decay=.8, predelay=5, damp=10000, duck=40, mix=24, lowcut=150)),
 ],
 'sat': [
  ('m-sub-only', 'By band|Sub warmth only', dict(x1=90, x2=2500, d1=55, d2=0, d3=0, m1='tube', l1=1)),
  ('m-top-air', 'By band|Air exciter', dict(x1=150, x2=6000, d1=0, d2=0, d3=65, m3='sine', l3=-3)),
  ('m-mid-push', 'By band|Mid forward', dict(x1=300, x2=3500, d1=5, d2=55, d3=5, m2='tape', l2=2)),
  ('m-smile', 'By band|Lows and highs driven, mid clean', dict(x1=200, x2=4000, d1=45, d2=0, d3=45, m1='tape', m3='tube', l2=-1, out=-9)),  # out: 12 dB hotter than its input on a bass without it
  ('m-wide-low', 'By band|Bass body up to 600 Hz', dict(x1=600, x2=5000, d1=50, d2=15, d3=0, m1='rational', l1=-1)),
  ('m-clip-low', 'Aggressive|Clipped lows, folded top', dict(d1=60, d2=30, d3=50, m1='clip', m2='diode', m3='fold', l3=-6, mix=90)),
  ('m-rect-all', 'Creative|Octave up, all bands', dict(d1=40, d2=50, d3=40, m1='rectify', m2='rectify', m3='rectify', mix=60, tone=8000)),
  ('m-lofi-box', 'Creative|Small box', dict(x1=400, x2=2000, d1=10, d2=70, d3=20, m2='fuzz', l1=-12, l3=-12, tone=4500)),
  ('m-neg-bias', 'Aggressive|Lopsided fuzz, dark', dict(d1=45, d2=65, d3=30, m1='fuzz', m2='fuzz', m3='diode', bias=-60, tone=6000, out=-3)),
 ],
 'hall': [
  ('m-chorus-hall', 'Halls|Swirling hall, fast movement', dict(decay=3.5, mod=70, rate=2.2, size=1.2)),
  ('m-still-hall', 'Halls|Still hall, slow drift', dict(decay=4, mod=45, rate=.08, size=1.4, damp=6000)),
  ('m-huge', 'Halls|Huge and far away', dict(size=2, decay=9, pdl=80, damp=4500, diff=85, mix=38, lowcut=150)),
  ('m-tiny-box', 'Halls|Tiny box', dict(size=.5, decay=.35, pdl=0, damp=9000, diff=55, mix=30)),
  ('m-slap-plate', 'Plates|Plate with a slap before it', dict(mode='plate', decay=1.8, pdl=110, damp=10000, mix=28)),
  ('m-dark-plate', 'Plates|Dark plate, long', dict(mode='plate', decay=5, pdl=20, damp=2600, mod=20, mix=30)),
  ('m-narrow', 'Creative|Mono room behind a wide mix', dict(width=0, decay=1.2, size=.8, mix=26)),
  ('m-shim-plate', 'Creative|Shimmer plate, wide', dict(mode='plate', shim=75, decay=7, width=200, damp=12000, mod=50, rate=.3, mix=36)),
  ('m-duck-huge', 'Creative|Huge tail that waits for the gaps', dict(size=1.8, decay=12, duck=90, pdl=30, damp=6000, mix=40)),
  ('m-wobble', 'Creative|Seasick tail', dict(decay=4.5, mod=100, rate=3, damp=5000, mix=32)),
 ],
 'etape': [
  ('m-clean-dotted', 'Machines|Clean dotted eighth', dict(mach='Clean', sync='dotted', note='1/8', rep=40, warm=0, drag=0, highc=12000, fade=10, blend=26)),
  ('m-clean-ping', 'Machines|Clean bounce, quarter and eighth', dict(mach='Clean', mode='Bounce', note='1/4', noteR='1/8', rep=45, warm=0, drag=0, highc=10000, spread=120, blend=28)),
  ('m-grit-radio', 'Machines|Radio grit, hissing', dict(mach='Grit', note='1/8', rep=45, warm=70, age=45, drag=35, blend=28)),
  ('m-grit-slap', 'Machines|Gritty slap', dict(mach='Grit', sync='free', time=140, timeR=140, rep=28, warm=90, wtype='Clip', drive=12, level=-4, blend=36)),
  ('m-worn-old', 'Machines|Old cassette, tired and noisy', dict(mach='Worn', note='1/4', rep=45, age=70, drag=60, dshape='Walk', fade=70, tone=-4, warm=55, blend=30)),
  ('m-bucket-chorus', 'Machines|Bucket chorus, very short', dict(mach='Bucket', sync='free', time=18, timeR=22, rep=20, drag=70, drate=1.2, dlink=60, spread=150, blend=45, lowc=200, level=-2)),
  ('m-reel-tube', 'Machines|Studio reel through a tube', dict(mach='Reel', note='1/4', rep=38, wtype='Tube', warm=60, lheat=80, oheat=40, drag=12, blend=26)),
  ('m-swing-8', 'Rhythm|Hard swung eighths', dict(note='1/8', rep=58, swing=100, pulse=80, fade=20, blend=30)),
  ('m-shuffle-8', 'Rhythm|Shuffled eighths, even repeats loud', dict(note='1/8', rep=50, swing=-45, pulse=-70, blend=28)),
  ('m-rush', 'Rhythm|Rushing triplets', dict(sync='triplet', note='1/4', rep=48, lean=-60, pulse=50, mach='Reel', highc=9000, blend=28)),
  ('m-laid-back', 'Rhythm|Far behind the beat', dict(note='1/4', rep=35, lean=60, warm=55, tone=-3, duck=30, blend=28)),
  ('m-pattern-rise', 'Rhythm|Pattern that builds', dict(mode='Pattern', patlen=4, patshape='Rise', patpan='Sweep right', rep=20, blend=32)),
  ('m-pattern-cluster', 'Rhythm|Pattern bunched at the start', dict(mode='Pattern', patlen=2, patshape='Cluster', patpan='Scatter', rep=30, smear=25, blend=32)),
  ('m-cross', 'Stereo|Two echoes that feed each other', dict(mode='Two', note='1/4', noteR='1/8', sync='dotted', xfeed=70, xbias=-30, rep=40, spread=150, unlock=True, blend=28)),
  ('m-wide-offset', 'Stereo|One echo, pulled wide', dict(note='1/4', rep=30, offset=25, spread=200, dlink=100, drag=40, blend=26)),
  ('m-mono-dub', 'Stereo|Mono dub echo, howling', dict(note='1/4', sync='dotted', rep=95, spread=0, warm=65, wtype='Tape', lheat=90, fade=55, lowc=250, highc=3500, duck=50, duckr=600, blend=30)),
  ('m-vibrato', 'Movement|Square vibrato repeats', dict(note='1/4', rep=58, drag=100, dshape='Square', drate=7, tone=3, highc=9000, blend=34)),
  ('m-seasick', 'Movement|Slow seasick drift', dict(mach='Worn', note='1/2', rep=45, drag=100, dshape='Sine', drate=.2, dlink=-60, smear=30, ssize=80, blend=30)),
  ('m-big-smear', 'Movement|Echo into a big room', dict(mach='Haze', note='1/4', rep=50, smear=90, ssize=100, splace='Loop', fade=40, duck=40, spread=140, blend=34)),
  ('m-dark-smear', 'Movement|Dark blurred repeats', dict(sync='dotted', note='1/8', rep=55, smear=85, ssize=0, splace='After', highc=4000, blend=32)),
 ],
 'bhole': [
  ('m-triplet-gate', 'Rhythm|Triplet gate', dict(trig='Grid', gsync='Triplet', gnote='1/8', hsync='Note', hnote='1/16', mass=100, shift=0, dilate=0, dim=0, smear=0, edge=80)),
  ('m-dotted-chop', 'Rhythm|Dotted chop with ringing attacks', dict(trig='Grid', gsync='Dotted', gnote='1/8', mass=100, hor=120, orbits=4, pgap=60, pfade=6, glow=60, level=-5)),
  ('m-white-grid', 'Rhythm|Swells into every eighth', dict(pol='White', trig='Grid', gnote='1/8', hsync='Note', hnote='1/8', mass=100, shift=0, dim=20)),
  ('m-loud-only', 'Dynamics|Only the loud hits fall', dict(sense=18, mass=100, hor=120, depth=-30)),
  ('m-shallow', 'Dynamics|Shallow dip, the tail stays', dict(depth=-12, mass=80, hor=300, shift=0, dim=0, dilate=0, smear=0)),
  ('m-parallel', 'Dynamics|Half dry, half swallowed', dict(mix=50, mass=100, hor=150, shift=12)),
  ('m-rough', 'Texture|Eight rough bands, hot', dict(grain=8, mass=90, hor=250, heat=70, turb=60, tear=40)),
  ('m-fine', 'Texture|Fine and deep, barely bent', dict(grain=256, q='Deep', mass=70, hor=500, plunge=30, tex=100, shift=3, smear=10)),
  ('m-blue', 'Pitch|Blueshift, tails rise', dict(blue=True, shift=12, hor=400, mass=100, dilate=20, dim=10, hi=3)),
  ('m-blue-space', 'Pitch|Octave up into a big space', dict(blue=True, shift=12, hor=900, mass=80, sp=60, exp=80, curve=70, glow=40, orbits=2)),
  ('m-three-oct', 'Pitch|Three octave drop', dict(shift=36, bend=0.5, hor=900, hold=0, dilate=100, dim=80, mass=130)),
  ('m-ghost-quarter', 'Ghost|Ghost returns a quarter later', dict(hawk=-6, hdsync='Note', hdnote='1/4', htemp=70, mass=100, hor=120)),
  ('m-ghost-hot', 'Ghost|Thin hot ghost in its own room', dict(hawk=-3, htemp=100, hdel=380, sp=40, place='Hawking', exp=70, mass=100, hor=160)),
  ('m-loop-8', 'Orbit|Caught in an eighth note loop', dict(cap=80, odec=12, mass=100, hor=200)),
  ('m-loop-chirp', 'Orbit|Fast loop that shrinks and chirps', dict(cap=100, osync='Free', oper=90, odec=4, insp=100, mass=100, hor=150)),
  ('m-gated-room', 'Space|Huge room, cut short', dict(sp=80, place='Before', exp=100, curve=60, mass=110, hor=180, hold=80, shift=0, dim=20)),
  ('m-reverse-room', 'Space|Reverse room that stops dead', dict(sp=70, curve=-80, exp=60, mass=90, hor=200)),
  ('m-late-room', 'Space|Room that answers an eighth later', dict(sp=55, pdsync='Note', curve=40, exp=50, res=40, mass=90, hor=140)),
  ('m-bar-circle', 'Stereo|Circles left once a bar', dict(spin=100, ssync='Note', snote='1/1', sdir='Left', swid=200, dopp=60, kepler=0, hor=1200, mass=80)),
  ('m-flutter-spin', 'Stereo|Fast flutter spin', dict(spin=80, srate=9, kepler=100, hor=500, mass=90, swid=140)),
  ('m-hang', 'Freeze|A grain hangs for twenty seconds', dict(hang=-12, linger=20, mass=100, hor=300)),
 ],
 'vdelay': [
  ('m-single', 'Simple|One clean echo', dict(num=1, ad=0, ay=0, spd=0, sync='1/4', fb=40, damp=False, ft='off')),
  ('m-sixteen', 'Simple|Sixteen thin voices, dotted eighth', dict(num=16, ad=8, sync='1/8 dotted', fb=40)),
  ('m-bp-taps', 'Filtered|Band-pass taps, each its own colour', dict(ft='bp', q=6, ay=100, cut=1500, num=8, sync='1/8')),
  ('m-hp-air', 'Filtered|Thin air repeats', dict(ft='hp', cut=2500, q=1.5, fb=55, sync='1/8 dotted')),
  ('m-notches', 'Filtered|Moving notches, very short', dict(ft='no', q=8, ay=100, spd=200, sync='free', time=12, fb=40, mix=50)),
  ('m-ring-filters', 'Filtered|Ringing filters', dict(ft='lp', q=6, ay=80, cut=2000, fb=30, gain=35, sync='1/8')),
  ('m-oct-down', 'Pitch|Octave below, heavy', dict(pitch=-12, fb=45, cut=2500, sync='1/4', num=3)),
  ('m-pent-height', 'Pitch|Minor pentatonic by height', dict(ty='pitch', ay=100, sc=150, psc='minor pentatonic', num=8, sync='1/8', cut=10000)),
  ('m-detune', 'Pitch|Detuned doubles', dict(fine=22, sync='free', time=38, fb=0, num=6, mix=50, ty='off', ad=15)),
  ('m-whole-tone', 'Pitch|Whole tone dream, climbing', dict(psc='whole tone', ty='pitch', ay=70, rec=True, pitch=2, fb=55, sync='1/4 triplet')),
  ('m-blues-speed', 'Pitch|Fast ones play higher, blues', dict(ts='pitch', **{'as': 100}, psc='blues', spd=250, sync='1/8')),
  ('m-magnet', 'Motion|Magnet storm', dict(mag=100, grav=0, spd=300, kick=100, ad=60, sync='1/16')),
  ('m-planets', 'Motion|Three heavy slow planets', dict(mass=5, rm=0, grav=100, spd=40, cen=80, num=3, sync='1/2', fb=60)),
  ('m-outward', 'Motion|Pushed outward, long times', dict(grav=-100, cen=0, drag=30, ad=100, sync='1/4')),
  ('m-turbulence', 'Motion|Fine turbulence with tape glide', dict(mot='w', flow=100, det=100, dri=80, glide=200, sync='1/8')),
  ('m-mass-gain', 'Motion|Heavy ones loud, light ones quiet', dict(tm='gain', am=100, rm=100, gain=55, num=10, sync='1/8 triplet')),
  ('m-skip-bursts', 'Bursts|Random skipped bursts, downward', dict(em=True, skip=55, erate='1/16', burst=3, life=0.5, ea=-90, ew=40, fade=40, num=12, sync='1/16')),
  ('m-slow-swells', 'Bursts|Backwards swells every two bars', dict(em=True, erate='2 bars', burst=8, life=8, fsh=100, fade=100, ew=360, num=8, rev=True, sync='1/2', mix=45)),
  ('m-shot-right', 'Bursts|Shot to the right', dict(em=True, ea=0, ew=10, kick=100, erate='1/4', burst=4, life=1, grav=0, cen=0, num=8, sync='1/16')),
  ('m-early-late', 'Stereo|Height pans, left to right sets the time', dict(tx='time', ty='pan', ay=100, td='off', num=8, sync='1/4')),
  ('m-lean-left', 'Stereo|Narrow, leaning left', dict(ax=20, pan=-0.5, sync='1/8', num=4)),
 ],
 'voice': [
  ('m-fifth-up', 'Pitch|Fifth higher, natural throat', dict(pitch=7)),
  ('m-fourth-down', 'Pitch|Fourth lower, natural throat', dict(pitch=-5)),
  ('m-oct-down-throat', 'Pitch|Octave down, throat follows', dict(pitch=-12, keep=False)),
  ('m-chip', 'Pitch|Chipmunk, throat follows', dict(pitch=9, keep=False)),
  ('m-throat-big', 'Character|Same notes, bigger throat', dict(fm=-5)),
  ('m-throat-small', 'Character|Same notes, smaller throat', dict(fm=5)),
  ('m-robot-choir', 'Character|Robot choir in fifths', dict(ch='robot', corr=100, spd=0, harm='fifth', nv=4, det=4, spr=10, wd=100)),
  ('m-giant-crowd', 'Character|Crowd of giants', dict(ch='giant', nv=8, det=30, fsp=2.5, spr=70, wd=100)),
  ('m-minor-tune', 'Natural|Tuned to a minor scale', dict(corr=100, spd=30, scaleN='minor')),
  ('m-blues-tune', 'Natural|Slow pull to the blues scale', dict(corr=70, spd=200, scaleN='blues')),
  ('m-pent-hard', 'Natural|Hard tune, minor pentatonic', dict(corr=100, spd=0, scaleN='pentmin')),
  ('m-sixths', 'Group|Harmony in sixths', dict(corr=100, spd=20, harm='six', nv=2, det=6, spr=14, wd=70, scaleN='major')),
  ('m-low-oct', 'Group|Low octave under you', dict(corr=60, harm='low', nv=2, det=5, spr=8, wd=30)),
  ('m-loose-crowd', 'Group|Loose crowd, late and out of tune', dict(nv=8, det=50, fsp=4, spr=80, wd=100)),
  ('m-mono-stack', 'Group|Tight stack in the middle', dict(nv=4, det=8, fsp=0.3, spr=6, wd=0, dbl=20)),
  ('m-half-wet', 'Group|Minor chord stack under the dry voice', dict(mix=50, corr=100, spd=15, harm='triad', nv=6, det=10, fsp=0.5, spr=20, wd=100, scaleN='minor')),
  ('m-432', 'Natural|Tuned 32 cents low', dict(corr=100, spd=40, tune=-32)),
 ],
 'comb': [
  ('m-notes', 'Played|Rings at the notes you play', dict(psrc='notes', fb=94, damp=6000, mix=50)),
  ('m-notes-chord', 'Played|Minor chord follows your notes', dict(psrc='notes', chord='min', fb=92, damp=5000, spread=40, mix=45)),
  ('m-low-drone', 'Pitched|Sub drone at low A', dict(freq=55, fb=97, damp=1200, mix=30, out=-4)),
  ('m-glass', 'Pitched|High glass ring', dict(freq=1760, fb=96, damp=16000, mix=35, spread=30)),
  ('m-dark-neg', 'Pitched|Dark clarinet tube', dict(freq=147, fb=-95, damp=1800, mix=55)),
  ('m-fuzz-string', 'Pitched|Driven string, loud', dict(freq=98, fb=95, damp=3500, drive=80, mix=60, out=5)),
  ('m-maj-wide', 'Chords|Wide major chord', dict(chord='maj', fb=93, damp=7000, spread=100, mix=40)),
  ('m-stack', 'Chords|Stacked fifths, slowly moving', dict(chord='stack', fb=94, damp=6000, mod=25, rate=0.08, spread=60, mix=40)),
  ('m-oct-drive', 'Chords|Octaves through drive', dict(chord='oct', fb=90, freq=73.4, drive=55, damp=5000, mix=50, out=3)),
  ('m-fifth-neg', 'Chords|Hollow fifth', dict(chord='fifth', fb=-90, freq=130.8, damp=4000, mix=50)),
  ('m-vibrato', 'Creative|Fast vibrato ring', dict(fb=92, freq=440, mod=35, rate=6, mix=45)),
  ('m-chord-flange', 'Creative|Chord flanger', dict(mode='notch', chord='min7', fb=85, freq=300, mod=80, rate=0.4, spread=70, mix=50, out=-2)),
  ('m-jet', 'Creative|Jet sweep, high', dict(mode='notch', fb=95, freq=900, mod=100, rate=0.07, damp=18000, mix=50)),
  ('m-phone', 'Creative|Thin metal box, all wet', dict(freq=620, fb=80, damp=2500, mix=100, drive=30, out=-3)),
 ],
 'clouds': [
  ('m-oct-both', 'Pitch|Octave up, falling back down', dict(pitch=12, rev=50, fb=60, size=300, dens=20, scat=40, smooth=100, mix=50)),
  ('m-fourth-down', 'Pitch|Dark fourth below', dict(pitch=-5, size=260, dens=18, fb=45, scat=20, smooth=100, mix=55)),
  ('m-two-oct', 'Pitch|Two octaves up, sparkle', dict(pitch=24, size=40, dens=45, scat=80, chaos=100, pj=10, spread=100, mix=35)),
  ('m-detune', 'Pitch|Detuned crowd', dict(pj=8, size=180, dens=40, scat=10, pos=30, chaos=30, mix=60)),
  ('m-wild-pitch', 'Pitch|Every grain another note', dict(pj=100, size=90, dens=14, scat=50, mix=50)),
  ('m-half-rev', 'Textures|Half forwards, half backwards', dict(rev=50, size=200, dens=22, scat=40, mix=55)),
  ('m-far-back', 'Textures|From two seconds ago', dict(pos=2000, scat=5, size=250, dens=12, fb=0, mix=50, chaos=10)),
  ('m-thick', 'Textures|Thick wall of grains', dict(dens=100, size=500, scat=100, smooth=100, fb=60, spread=100, mix=75)),
  ('m-sparse', 'Textures|Single drops', dict(dens=2, size=140, scat=100, chaos=100, spread=100, fb=40, mix=50)),
  ('m-hard-grains', 'Textures|Hard edged grains', dict(smooth=0, size=45, dens=25, scat=30, chaos=60, mix=50)),
  ('m-mono-echo', 'Creative|Granular echo, centre', dict(chaos=0, dens=4, size=250, scat=0, pos=250, fb=70, spread=0, mix=45)),
  ('m-buzz', 'Creative|Buzzing tone from any sound', dict(chaos=0, dens=100, size=10, scat=0, pos=20, smooth=20, spread=0, fb=0, mix=70)),
  ('m-freeze-high', 'Creative|Frozen, an octave up', dict(freeze=1, pitch=12, dens=40, size=300, scat=100, smooth=100, mix=100, fb=0)),
  ('m-freeze-low', 'Creative|Frozen, an octave down, rough', dict(freeze=1, pitch=-12, dens=12, size=120, scat=100, smooth=30, pj=6, mix=100, fb=0)),
  ('m-feedback', 'Creative|Climbing feedback, fifth by fifth', dict(pitch=7, fb=90, size=200, dens=16, scat=30, mix=45, out=-6)),
 ],
 'glue': [
  ('m-kiss', 'Master|Fast kiss, 2 to 1, auto', dict(att='1', rel='auto', thr=-6, range=3, hpf=40)),
  ('m-open-master', 'Master|Slowest attack, bass left alone', dict(att='30', rel='auto', hpf=150, thr=-12, makeup=1.5, range=4)),
  ('m-parallel-master', 'Master|Parallel thickness', dict(ratio='4', att='10', rel='0.3', thr=-24, makeup=6, mix=30, hpf=80)),
  ('m-clip-only', 'Master|Soft clip only', dict(thr=0, clip=True, makeup=3)),
  ('m-snap', 'Bus|Fastest attack, catches every peak', dict(ratio='10', att='0.1', rel='0.1', thr=-14, makeup=4)),
  ('m-pump', 'Bus|Pumping, slow release', dict(ratio='10', att='0.3', rel='1.2', thr=-26, makeup=13, hpf=20)),
  ('m-kick-through', 'Bus|Kick punches through', dict(ratio='4', att='30', rel='0.1', thr=-20, makeup=3, hpf=200)),
  ('m-bass-hold', 'Bus|Bass held in place', dict(ratio='4', att='3', rel='0.6', thr=-18, makeup=4, hpf=20, range=10)),
  ('m-guitars', 'Bus|Guitars, slow and gentle', dict(att='30', rel='1.2', thr=-16, makeup=2.5, hpf=100)),
  ('m-synths', 'Bus|Synth bus, tight', dict(ratio='4', att='1', rel='0.3', thr=-14, makeup=3, hpf=120, range=6)),
  ('m-room-crush', 'Bus|Room microphones, crushed', dict(ratio='10', att='0.1', rel='0.3', thr=-36, makeup=21, clip=True, mix=100)),
  ('m-new-york', 'Bus|Drums, half crushed under the dry', dict(ratio='10', att='1', rel='0.1', thr=-32, makeup=12, mix=50, hpf=60)),
 ],
 'dbus': [
  ('m-boom-long', 'Drums|Long sub boom, 40 Hz', dict(boom=70, freq=40, decay=90, drive=10)),
  ('m-boom-knock', 'Drums|Short knock, 110 Hz', dict(boom=55, freq=110, decay=10, trans=30)),
  ('m-snap-all', 'Drums|All attack, no room', dict(trans=100, drive=10, comp=True, out=-7)),
  ('m-all-room', 'Drums|All room, no attack', dict(trans=-100, drive=40, comp=True, shape='medium')),
  ('m-parallel-smash', 'Drums|Smashed underneath', dict(drive=100, crunch=40, shape='hard', comp=True, mix=35, out=-3)),
  ('m-dark-tape', 'Drums|Dark and soft, like tape', dict(drive=45, damp=3500, shape='soft', trans=-20)),
  ('m-bright-crunch', 'Drums|Bright crunch on top', dict(crunch=100, drive=10, mix=40, trans=20)),
  ('m-break', 'Drums|Breakbeat, hard and pumping', dict(drive=75, shape='hard', comp=True, crunch=25, damp=11000, trans=60, out=-4)),
  ('m-trap', 'Drums|Trap kit, clean with deep boom', dict(drive=5, boom=60, freq=45, decay=75, trans=35, comp=False)),
  ('m-techno', 'Drums|Techno rumble', dict(drive=60, shape='medium', boom=50, freq=50, decay=100, damp=5000, trans=-50)),
  ('m-tom-body', 'Single drums|Tom body, 90 Hz', dict(boom=45, freq=90, decay=50, drive=30, trans=25)),
  ('m-clap-smear', 'Single drums|Clap, longer and dirtier', dict(trans=-70, crunch=45, drive=50, shape='medium', damp=12000)),
  ('m-kick-click', 'Single drums|Kick click, no extra low', dict(trans=80, crunch=30, drive=20, out=-4)),
  ('m-loud', 'Drums|Just louder, soft drive', dict(drive=35, shape='soft', out=4, comp=True)),
 ],
 'filter2': [
  ('m-ladder-hp', 'Other shapes|Ladder high-pass, resonant', dict(mode='hp', freq=300, res=60)),
  ('m-ladder-bp', 'Other shapes|Ladder band-pass, driven', dict(mode='bp', freq=1400, res=50, drive=45)),
  ('m-diode-hp', 'Other shapes|Diode high-pass, thin and biting', dict(model='diode', mode='hp', freq=900, res=70, drive=25)),
  ('m-ms20-hp', 'Other shapes|MS-20 high-pass, screaming', dict(model='ms20', mode='hp', freq=500, res=85, drive=40, out=-4)),
  ('m-peak-air', 'Other shapes|Peak, air at 10 kHz', dict(model='svf12', mode='peak', freq=10000, res=30)),
  ('m-peak-body', 'Other shapes|Peak, body at 200 Hz', dict(model='svf12', mode='peak', freq=200, res=40)),
  ('m-peak-nose', 'Other shapes|Peak, nasal at 1 kHz', dict(model='svf24', mode='peak', freq=1000, res=75, out=-3)),
  ('m-notch24', 'Other shapes|Deep narrow notch', dict(model='svf24', mode='notch', freq=3000, res=80)),
  ('m-sub-growl', 'Low-pass|Ladder on the edge, low', dict(freq=180, res=92, drive=60, out=-3)),
  ('m-diode-dark', 'Low-pass|Diode, dark and rubbery', dict(model='diode', freq=350, res=55, drive=60)),
  ('m-ms20-dirt', 'Low-pass|MS-20, full drive', dict(model='ms20', freq=2500, res=40, drive=100, out=-6)),
  ('m-parallel-lp', 'Low-pass|Half filtered, half dry', dict(model='svf24', freq=500, res=30, mix=50)),
  ('m-1x-crunch', 'Low-pass|Driven without oversampling', dict(model='ladder', freq=4000, res=20, drive=85, os='1x', out=-5)),
  ('m-comb-high', 'Comb and vowels|Comb, high and ringing', dict(model='comb', freq=1200, res=92, mix=60)),
  ('m-comb-low', 'Comb and vowels|Comb, low and driven', dict(model='comb', freq=80, res=80, drive=50, out=-3)),
  ('m-comb-bp', 'Comb and vowels|Comb, band shape', dict(model='comb', mode='bp', freq=300, res=75)),
  ('m-vow-e', 'Comb and vowels|Vowel e', dict(model='formant', freq=1000, res=0, vowel=1)),
  ('m-vow-i', 'Comb and vowels|Vowel i, bright', dict(model='formant', freq=1400, res=20, vowel=2)),
  ('m-vow-u', 'Comb and vowels|Vowel u, dark and driven', dict(model='formant', freq=700, res=0, vowel=4, drive=50)),
  ('m-vow-between', 'Comb and vowels|Between a and e', dict(model='formant', freq=1000, res=30, vowel=0.5)),
 ],
 'kstone': [
  ('m-pent-wash', 'Pads & ambient|Minor pentatonic wash', dict(src='scale', scale='minor pentatonic', size=100, decay=20, strength=100, width=15, mix=45, early=5)),
  ('m-whole-tone', 'Pads & ambient|Whole tone dream', dict(src='scale', scale='whole tone', size=90, decay=14, strength=100, shimmer=30, mix=45)),
  ('m-shimmer-full', 'Pads & ambient|Full shimmer, endless', dict(shimmer=100, decay=40, size=100, damp=16000, lo=400, strength=95, mix=40)),
  ('m-sixty', 'Pads & ambient|Sixty second tail', dict(decay=60, size=100, damp=4000, strength=90, duck=40, mix=35)),
  ('m-loose', 'Pads & ambient|Loose, lets neighbours through', dict(strength=40, width=100, decay=8, size=80, mix=35)),
  ('m-narrow', 'Pads & ambient|Only the exact notes, glassy', dict(strength=100, width=5, decay=10, size=85, damp=14000, mix=40)),
  ('m-phrygian', 'Vocals & leads|Phrygian lead tail', dict(src='scale', scale='phrygian', decay=6, size=75, duck=60, pdly=90, strength=95, mix=38)),
  ('m-slap-tail', 'Vocals & leads|Long pre-delay, then the hall', dict(pdly=250, decay=5, size=70, early=0, duck=30, mix=32)),
  ('m-bright-plate', 'Vocals & leads|Bright in-key plate', dict(size=35, decay=2.2, damp=18000, lo=300, early=40, pdly=10, mix=28)),
  ('m-duck-hard', 'Vocals & leads|Fully ducked, blooms in the gaps', dict(duck=100, decay=9, size=90, mix=50, strength=90)),
  ('m-early-only', 'Rooms & mixes|Mostly early sound', dict(early=100, decay=0.5, size=15, pdly=0, mix=30, strength=50)),
  ('m-dark-room', 'Rooms & mixes|Dark small room', dict(size=25, decay=1.2, damp=1800, early=60, lo=80, mix=25, strength=70)),
  ('m-drum-key', 'Rooms & mixes|Drum room that rings in key', dict(size=40, decay=1.8, strength=100, width=20, lo=200, early=30, mix=22)),
  ('m-all-wet', 'Rooms & mixes|All wet, for a return track', dict(mix=100, decay=5, size=70)),
 ],
 'chorus': [
  ('m-tri-chorus', 'Chorus|Triangle chorus, even sweep', dict(shape='triangle', rate=0.5, depth=60, delay=10)),
  ('m-bar-chorus', 'Chorus|One sweep a bar', dict(sync='1 bar', depth=70, delay=12, width=100)),
  ('m-fast-shallow', 'Chorus|Fast and shallow shimmer', dict(rate=6, depth=8, delay=6, mix=45, width=100)),
  ('m-mono-chorus', 'Chorus|Mono chorus, centre only', dict(width=0, rate=0.7, depth=50, delay=9)),
  ('m-detune', 'Chorus|Wet only pitch drift', dict(mix=100, rate=0.1, depth=100, delay=25, width=100)),
  ('m-air-only', 'Chorus|Only the highs widened', dict(lowcut=1000, rate=0.5, depth=45, delay=7, mix=60, width=100)),
  ('m-low-only', 'Chorus|Only the lows thickened', dict(highcut=1000, lowcut=20, rate=0.3, depth=40, delay=20, mix=50, width=40)),
  ('m-ens-slow', 'Ensemble|Slow wide ensemble', dict(mode='ensemble', rate=0.08, depth=90, delay=20, mix=60, width=100)),
  ('m-ens-fb', 'Ensemble|Ensemble with a ring', dict(mode='ensemble', fb=45, rate=0.4, depth=50, delay=6, mix=55)),
  ('m-ens-neg', 'Ensemble|Hollow ensemble', dict(mode='ensemble', fb=-50, rate=0.3, depth=60, delay=10, mix=55, width=100)),
  ('m-flange-up', 'Flanger|Triangle flange, 2 bars', dict(mode='flanger', shape='triangle', sync='2 bars', delay=3, depth=90, fb=75, width=100)),
  ('m-flange-16', 'Flanger|Sixteenth note flutter', dict(mode='flanger', sync='1/16', delay=2, depth=50, fb=50, mix=45)),
  ('m-flange-trip', 'Flanger|Triplet flange', dict(mode='flanger', sync='1/4 triplet', delay=3.5, depth=75, fb=65, width=100)),
  ('m-flange-long', 'Flanger|Long delay flange, pitchy', dict(mode='flanger', delay=22, depth=100, fb=80, rate=0.05, mix=50)),
  ('m-flange-neg-max', 'Flanger|Negative, as hollow as it goes', dict(mode='flanger', delay=1.2, depth=70, fb=-88, rate=0.1, mix=38, width=100)),
  ('m-flange-dark', 'Flanger|Dark flange under the sound', dict(mode='flanger', highcut=2500, delay=5, depth=85, fb=70, rate=0.15, mix=55)),
  ('m-dim-fast', 'Dimension|Dimension, faster', dict(mode='dimension', rate=1.5, depth=35, delay=7, mix=45, width=100)),
  ('m-dim-deep', 'Dimension|Dimension, all the way', dict(mode='dimension', rate=0.4, depth=100, delay=12, mix=60, width=100)),
 ],
 'trans': [
  ('m-loud-only', 'Drums|Only the loud hits', dict(sens=10, attack=60, sustain=-20)),
  ('m-every-hit', 'Drums|Every small hit too', dict(sens=100, attack=45, sustain=-10)),
  ('m-no-look', 'Drums|No look-ahead, latest punch', dict(look=0, attack=70, atime=4, sustain=0)),
  ('m-full-look', 'Drums|Full look-ahead, catches the click', dict(look=5, attack=80, atime=2, sustain=-10, out=-2)),
  ('m-long-attack', 'Drums|Long attack, body of the hit', dict(atime=60, attack=60, sustain=0, speed=0.6, out=-7)),
  ('m-short-rel', 'Drums|Gated room, fast', dict(sustain=-90, rtime=20, attack=20, speed=2)),
  ('m-long-rel', 'Drums|Tail up, slowly', dict(sustain=90, rtime=1000, attack=-10, speed=0.5, out=-3)),
  ('m-parallel', 'Drums|Punch under the dry sound', dict(attack=100, sustain=-50, mix=40)),
  ('m-clip-loud', 'Drums|Hard attack into the soft clip', dict(attack=90, sustain=20, clip=True, out=-0.5)),
  ('m-high-snap', 'Instruments|Snap from the highs only', dict(bands=True, focus='high', bl=False, bm=False, attack=70, sustain=0, x2=5000, atime=3)),
  ('m-mid-soften', 'Instruments|Mids softened, rest untouched', dict(bands=True, focus='mid', bl=False, bh=False, attack=-60, sustain=10, x1=300, x2=3500)),
  ('m-low-tail', 'Instruments|Longer low end', dict(bands=True, focus='low', bm=False, bh=False, attack=0, sustain=70, x1=200, rtime=400)),
  ('m-vocal', 'Instruments|Consonants forward', dict(focus='high', attack=45, sustain=-5, atime=6, sens=70)),
  ('m-swell-all', 'Creative|Everything swells in', dict(attack=-100, atime=60, sustain=60, rtime=600, speed=0.5)),
  ('m-ticks', 'Creative|Ticks only', dict(attack=100, sustain=-100, atime=1, rtime=20, speed=2, look=5, out=-4)),
 ],
 'afilt': [
  ('m-ladder-sweep', 'Sweeps|Ladder sweep, 2 bars', dict(type='ladder', freq=600, res=6, drive=30, lamt=70, lrate=0.25, lshape='triangle', lsync='2 bars')),
  ('m-diode-env', 'Wah and envelope|Diode, opens with the playing', dict(type='diode', freq=300, res=10, drive=35, env=90, erel=60, lamt=0)),
  ('m-ms20-env', 'Wah and envelope|MS-20 bark', dict(type='ms20', freq=500, res=8, drive=12, env=70, erel=40, lamt=0)),
  ('m-slow-env', 'Wah and envelope|Slow swell, a second long', dict(type='lp24', freq=250, res=2, env=100, erel=1000, lamt=0)),
  ('m-hp-env', 'Wah and envelope|High-pass that thins loud notes', dict(type='hp12', freq=150, res=2, env=80, erel=150, lamt=0)),
  ('m-peak-env', 'Wah and envelope|Peak that follows the playing', dict(type='peak', freq=500, res=8, env=90, erel=80, lamt=0)),
  ('m-trip-wob', 'Rhythmic|Triplet wobble', dict(type='lp24', freq=450, res=6, drive=20, lamt=75, lsync='1/8 triplet', lshape='sine')),
  ('m-32-buzz', 'Rhythmic|Thirty-second buzz', dict(type='bp', freq=1500, res=5, lamt=60, lsync='1/32', lshape='square')),
  ('m-dotted-saw', 'Rhythmic|Dotted quarter ramp', dict(type='lp24', freq=500, res=4, lamt=80, lsync='1/4 dotted', lshape='sawtooth')),
  ('m-bar-hp', 'Rhythmic|High-pass pump, every beat', dict(type='hp24', freq=120, res=1.5, lamt=85, lsync='1/4', lshape='sawtooth')),
  ('m-audio-rate', 'Comb and metal|LFO at 20 Hz, growling', dict(type='lp24', freq=900, res=8, lamt=60, lrate=20, lsync='free', lshape='sine', drive=20)),
  ('m-notch-fast', 'Utility|Twin notch vibrato', dict(type='notch', freq=1200, res=6, lamt=40, lrate=6, lsync='free')),
  ('m-vowel-env', 'Formant|Vowel that speaks with the playing', dict(type='formant', vowel=0, res=6, env=100, erel=120, lamt=0, freq=900)),
  ('m-vowel-16', 'Formant|Vowel chatter, sixteenths', dict(type='formant', vowel=3, res=7, lamt=90, lsync='1/16', lshape='triangle', freq=800, drive=15)),
  ('m-parallel-bp', 'Sweeps|Band-pass under the dry sound', dict(type='bp', freq=2200, res=12, lamt=70, lrate=0.12, lsync='free', mix=70, drive=20)),
 ],
 'fila': [
  ('m-short-string', 'Strings|Short dry string', dict(loss=0.5, bright=70, mix=50, knote='C3')),
  ('m-long-string', 'Strings|Endless string', dict(loss=40, bright=50, mix=35, knote='C2')),
  ('m-dark-string', 'Strings|Dark low string', dict(loss=6, bright=15, mix=50, knote='C1')),
  ('m-stiff', 'Strings|Stiff string, piano like', dict(body='Stiff string', stiff=60, loss=5, bright=65, mix=45, knote='C2')),
  ('m-stiff-bell', 'Strings|Very stiff, bell like', dict(body='Stiff string', stiff=100, loss=8, bright=80, mix=40, knote='C4')),
  ('m-tension', 'Strings|Tension bends on loud hits', dict(nonlin=80, loss=3, bright=60, mix=50, knote='E2')),
  ('m-guitar', 'Bodies|Through a guitar body', dict(bodyr='Guitar', loss=3, bright=55, mix=35, knote='E2')),
  ('m-violin', 'Bodies|Through a violin body', dict(bodyr='Violin', loss=4, bright=70, mix=45, knote='G3')),
  ('m-sitar', 'Bodies|Sitar bridge buzz', dict(bodyr='Sitar bridge', loss=6, bright=75, mix=35, knote='D2')),
  ('m-box', 'Bodies|In a wooden box', dict(bodyr='Box', loss=1.2, bright=40, mix=38, knote='A1')),
  ('m-symp-fifths', 'Sympathetic|Strings ringing along in fifths', dict(symp=-8, syset='Fifths', loss=5, bright=60, mix=30, knote='C3')),
  ('m-symp-octaves', 'Sympathetic|Octave strings ringing along', dict(symp=-6, syset='Octaves', loss=8, bright=55, mix=28, knote='A2')),
  ('m-symp-key', 'Sympathetic|Harp in the song key', dict(symp=-4, syset='Song key', loss=6, bright=70, bodyr='Guitar', mix=25, knote='C3')),
  ('m-reed', 'Tubes|Reed tube', dict(body='Tube (reed)', loss=2, bright=50, mix=45, knote='C3')),
  ('m-jet', 'Tubes|Flute tube', dict(body='Tube (jet)', loss=3, bright=65, mix=45, knote='C4')),
  ('m-len-2', 'Impossible lengths|Twice the length', dict(len='2', loss=6, bright=55, mix=45, knote='C3')),
  ('m-len-quarter', 'Impossible lengths|A quarter of the length', dict(len='0.25', loss=2, bright=75, mix=45, knote='C2')),
 ],
 'latt': [
  ('m-string-1d', 'Strings|One string, plucked by the sound', dict(gshape='String (1D)', stiff=5, loss=2, hiloss=30, mix=45, knote='E2')),
  ('m-sitar-buzz', 'Strings|Sitar buzz string', dict(gshape='String (1D)', rattle=70, rtype='Sitar buzz', gap=15, stiff=5, loss=3, hiloss=20, mix=45, knote='D2')),
  ('m-chain', 'Rattles|Chain on a plate', dict(gshape='Rectangle 2:1', rattle=80, rtype='Chain', gap=25, stiff=60, loss=1.5, hiloss=35, mix=40, knote='A1')),
  ('m-loose-plate', 'Rattles|Loose plate rattle', dict(rattle=65, rtype='Loose plate', gap=40, stiff=40, loss=1, mix=40, knote='C2')),
  ('m-tight-snare', 'Rattles|Tight snare wires', dict(gshape='Circle', rattle=90, rtype='Snare wires', gap=5, stiff=10, loss=0.25, hiloss=30, mix=50, knote='E2')),
  ('m-big-gong', 'Plates|Big gong, free edge', dict(grid='24x24', gshape='Circle', edge='Free', stiff=85, loss=8, hiloss=20, mix=30, gain=-3, knote='C1', hifi='On')),
  ('m-small-plate', 'Plates|Small bright plate', dict(grid='8x8', stiff=90, loss=1.2, hiloss=10, mix=40, knote='C4')),
  ('m-clamped', 'Plates|Clamped on one side, diving board', dict(gshape='Rectangle 2:1', edge='Clamped one side', stiff=70, loss=2, hiloss=40, mix=40, knote='G1')),
  ('m-slack-skin', 'Skins|Slack skin, low', dict(gshape='Circle', tens=10, stiff=0, loss=0.6, hiloss=60, mix=50, knote='C1')),
  ('m-tight-skin', 'Skins|Tight skin, high', dict(gshape='Circle', tens=95, stiff=5, loss=0.5, hiloss=35, mix=50, knote='C3')),
  ('m-edge-pickup', 'Skins|Heard at the edge, thin', dict(gshape='Circle', px=5, py=5, stiff=10, loss=1, mix=50, knote='G2')),
  ('m-wide', 'Plates|Wide plate, two far pick-ups', dict(grid='16x16', gshape='Rectangle 2:1', pwid=100, stiff=65, loss=3, hiloss=25, mix=35, gain=-3, knote='D2')),
 ],
 'rmat': [   # Resonant Matter as an effect: what the sound that goes in rings
  ('m-key-tube', 'In the song key|Drums ring in the key', dict(shape='Tube', modes=24, mat=25, damp=1.6, bright=62, strike=8, knote='C3', ksrc='Song key', mix=65, lv=-3.5)),
  ('m-key-chord-min', 'In the song key|A minor chord in the metal', dict(shape='Free', modes=16, mat=60, damp=3, bright=45, free1=1, free2=1.2, free3=1.5, free4=1.8, free5=2, free6=2.4, free7=3, free8=3.6, knote='C3', ksrc='Song key', mix=60, lv=-18.5)),
  ('m-key-chord-maj', 'In the song key|A major chord in glass', dict(shape='Free', modes=16, mat=95, damp=4.5, bright=60, free1=1, free2=1.25, free3=1.5, free4=2, free5=2.5, free6=3, free7=4, free8=5, knote='C4', ksrc='Song key', mix=50, lv=-11.5)),
  ('m-key-halo', 'In the song key|Glass halo', dict(shape='Glass bowl', modes=16, mat=100, damp=7, bright=45, knote='C4', ksrc='Song key', pwid=90, mix=50, lv=-8)),
  ('m-key-fifth', 'In the song key|Low drone, root and fifth', dict(shape='Free', modes=8, mat=70, damp=12, bright=25, free1=1, free2=1.5, free3=2, free4=3, free5=4, free6=6, free7=8, free8=12, knote='C2', ksrc='Song key', mix=50, lv=-17)),
  ('m-snare-pipe', 'Drums|Snare through a pipe', dict(shape='Tube', modes=40, mat=45, damp=0.16, bright=88, strike=14, knote='D3', mix=75, lv=2.5)),
  ('m-kick-skin', 'Drums|A skin under the kick', dict(shape='Membrane', modes=4, mat=5, damp=0.9, bright=5, strike=12, knote='F1', mix=65, lv=-7)),
  ('m-hat-sheet', 'Drums|Hats on a metal sheet', dict(shape='Plate', modes=64, mat=95, damp=1.6, inh=20, bright=100, knote='C5', pwid=100, mix=60, lv=-2.5)),
  ('m-loop-wood', 'Drums|A loop played on wood', dict(shape='Free', modes=4, mat=8, damp=0.09, bright=80, free1=1, free2=4, free3=10, free4=16, strike=20, knote='G3', mix=90, lv=-3.5)),
  ('m-lid', 'Metal|Trash can lid', dict(shape='Plate', modes=24, size=0.6, mat=45, damp=0.35, inh=90, bloom=40, bright=62, strike=70, knote='A2', mix=75, lv=-10.5)),
  ('m-gong', 'Metal|Gong that blooms on loud hits', dict(shape='Plate', modes=48, mat=75, damp=9, inh=25, bloom=90, bright=50, knote='C2', pwid=80, mix=55, lv=-13.5)),
  ('m-anvil', 'Metal|Anvil', dict(shape='Bar', modes=24, mat=85, damp=1.3, inh=60, bright=70, knote='A3', mix=60, lv=-5)),
  ('m-spring', 'Metal|Loose spring', dict(shape='Bar', modes=40, size=0.5, mat=70, damp=2.4, inh=85, bloom=25, bright=65, strike=8, pick=92, knote='C2', pwid=100, mix=70, lv=0.5)),
  ('m-bowl', 'Bells and glass|Singing bowl under a pad', dict(shape='Glass bowl', modes=12, mat=96, damp=15, bright=35, knote='G3', pwid=80, mix=50, lv=-12.5)),
  ('m-voice-glass', 'Bells and glass|Voice inside a glass', dict(shape='Glass bowl', modes=8, mat=100, damp=1.8, bright=55, knote='G4', mix=60, lv=-8)),
  ('m-tiny-bells', 'Bells and glass|Tiny bells above the hats', dict(shape='Bell', modes=32, mat=95, damp=2.5, inh=12, bright=88, knote='C6', pwid=90, mix=50, lv=0.5)),
  ('m-pipe', 'Tubes and skins|Organ pipe behind a voice', dict(shape='Tube', modes=5, mat=40, damp=6, bright=20, knote='G4', mix=50, lv=-12.5)),
  ('m-robot', 'Tubes and skins|Short tube, robot voice', dict(shape='Tube', modes=48, mat=35, damp=0.09, bright=85, strike=12, knote='A2', mix=100, lv=7)),
  ('m-conga', 'Tubes and skins|Conga skin', dict(shape='Membrane', modes=12, mat=15, damp=0.4, bright=30, strike=62, knote='A2', mix=70, lv=-18)),
  ('m-timpani', 'Tubes and skins|Timpani behind the beat', dict(shape='Membrane', modes=16, mat=30, damp=4.5, bright=25, strike=25, knote='D2', pwid=100, mix=60, lv=-16)),
  ('m-alien', 'Strange|Alien metal', dict(shape='Free', modes=32, mat=88, damp=6, inh=80, bloom=50, bright=55, knote='C3', pwid=100, mix=60, lv=-5)),
  ('m-ghost', 'Strange|Only the ghost of the sound', dict(shape='Plate', modes=48, size=0.4, mat=90, damp=11, inh=40, bloom=30, bright=40, knote='C3', pwid=100, mix=100, lv=-15.5)),
 ],
 'bdelay': [
  ('m-two-bars', 'Bounce|Long fall over two bars', dict(sync='2 bars', fit='round', taps=24, bounce=88, decay=10, pan=80)),
  ('m-half-slow', 'Bounce|Slowing down over half a bar', dict(sync='1/2', fit='round', shape='slower', taps=8, bounce=70, decay=20, pan=-60)),
  ('m-right-left', 'Bounce|From right to left', dict(pan=-100, sync='1/4 dotted', taps=9, bounce=76)),
  ('m-mono', 'Bounce|Mono bounce, centre', dict(pan=0, sync='1/4', taps=8, bounce=72, tone=5000)),
  ('m-two-taps', 'More shapes|Just two bounces', dict(taps=2, bounce=60, decay=10, sync='1/8')),
  ('m-fb-cloud', 'More shapes|Bounces that feed back into a cloud', dict(fb=75, taps=6, bounce=65, decay=30, tone=3500, sync='1/4 triplet', mix=30)),
  ('m-fb-ratchet', 'More shapes|Ratchet with feedback', dict(fb=55, taps=5, bounce=45, decay=25, sync='1/16', shape='faster', tone=7000, mix=28)),
  ('m-dull', 'More shapes|Dull thuds, far away', dict(tone=600, taps=10, bounce=74, decay=18, mix=45)),
  ('m-no-fade', 'More shapes|No fade, hard stop', dict(decay=0, taps=7, bounce=68, sync='1/8 dotted', mix=25)),
  ('m-steady-16', 'Psytrance|Steady sixteenths, sweeping', dict(shape='steady', sync='1/16', taps=12, decay=15, pan=100, tone=8000, mix=25)),
  ('m-free-slap', 'More shapes|Free slap, 60 ms', dict(sync='free', time=60, taps=4, bounce=50, decay=25, pan=30, mix=30)),
  ('m-free-long', 'More shapes|Free and slow, two seconds', dict(sync='free', time=2000, taps=14, bounce=80, decay=14, pan=70)),
 ],
 'crush': [
  ('m-1bit', 'Destruction|One bit', dict(bits=1, post=8000, out=-8, mix=60)),
  ('m-2bit-fold', 'Destruction|Two bits, folded', dict(bits=2, shape='fold', drive=6, post=10000, out=-6)),
  ('m-floor', 'Destruction|Floor quantiser, lopsided', dict(bits=5, shape='floor', post=12000, out=-2)),
  ('m-trunc', 'Lo-fi|Truncated 6-bit', dict(bits=6, shape='trunc', rate=4, post=9000, out=-1)),
  ('m-64x', 'Destruction|Downsampled 64 times', dict(bits=16, rate=64, post=6000, mix=70)),
  ('m-jitter', 'Destruction|Full jitter, broken clock', dict(bits=10, rate=9, jit=100, post=11000, mix=80)),
  ('m-dither', 'Subtle|Heavy dither hiss', dict(bits=7, dith=100, post=15000)),
  ('m-drive-full', 'Destruction|Driven all the way in', dict(bits=8, drive=24, rate=3, post=7000, out=-10)),
  ('m-dark-crush', 'Lo-fi|Under a blanket', dict(bits=6, rate=8, aa=1500, post=1800, drive=4, out=0)),
  ('m-parallel-fold', 'Psytrance|Folded grit under the sound', dict(bits=3, shape='fold', rate=3, drive=10, mix=25, post=13000, out=-2)),
 ],
 'fshift': [
  ('m-down-spec', 'Shift|Shift down, mirrored spectrum', dict(dir='down', shift=300, fb=0, mix=100, out=2)),
  ('m-up-1k', 'Shift|Shift up 1 kHz, glassy', dict(shift=1000, fb=0, mix=60, out=3)),
  ('m-down-400', 'Shift|Shift down 400 Hz, growling', dict(shift=-400, fb=0, mix=100, out=3)),
  ('m-fast-lfo', 'Shift|Fast warble', dict(shift=0, fb=0, lfoRate=9, lfoDepth=25, mix=100, out=3)),
  ('m-siren', 'Creative|Siren sweep', dict(shift=400, fb=20, lfoRate=0.3, lfoDepth=400, mix=80, out=2)),
  ('m-wide-lfo', 'Creative|Whole spectrum swinging', dict(shift=0, fb=0, lfoRate=0.1, lfoDepth=1000, mix=70, out=3)),
  ('m-neg-spiral', 'Creative|Spiral down', dict(shift=-25, fb=80, mix=65, out=2)),
  ('m-max-fb', 'Creative|Feedback at the edge', dict(shift=90, fb=90, mix=45, out=-2)),
  ('m-ring-2k', 'Ring mod|Glass ring 2 kHz', dict(mode='ring', shift=2000, fb=0, mix=50, out=4)),
  ('m-ring-lfo', 'Ring mod|Ring tremolo that speeds up and down', dict(mode='ring', shift=10, fb=0, lfoRate=0.25, lfoDepth=8, mix=100, out=3)),
  ('m-ring-fb', 'Ring mod|Ring with feedback', dict(mode='ring', shift=60, fb=60, mix=70, out=1)),
  ('m-both-low', 'Creative|Shift and ring, low and thick', dict(mode='both', shift=-45, fb=40, mix=70, out=2)),
 ],
 'prism': [
  ('m-sub-drop', 'Drums|Kick, sub drop tail', dict(amt=40, pitch=60, spread=30, trans=100, mix=80, band='Lo', xlo=200)),
  ('m-kick-click', 'Drums|Kick, click pulled forward', dict(amt=12, pitch=3000, spread=20, dir='Up', trans=100, mix=60)),
  ('m-hat-zing', 'Drums|Hats, zing', dict(band='Hi', xhi=5000, amt=80, pitch=9000, spread=30, tone=16000, mix=70)),
  ('m-snare-pew', 'Drums|Snare, pew tail', dict(amt=140, pitch=1800, spread=80, trans=100, mix=55, tone=9000)),
  ('m-tom-boing', 'Drums|Tom boing', dict(amt=110, pitch=300, spread=60, fb=30, mix=65)),
  ('m-laser-long', 'Lasers|Long laser, all stages', dict(amt=256, pitch=1200, spread=90, tone=14000)),
  ('m-chirp-up', 'Lasers|Short chirp up', dict(amt=96, dir='Up', pitch=4000, spread=35, tone=15000)),
  ('m-laser-ring', 'Lasers|Ringing laser', dict(amt=128, pitch=3000, spread=50, fb=80, tone=10000, mix=70)),
  ('m-low-zap', 'Lasers|Low zap', dict(amt=180, pitch=250, spread=75, tone=6000)),
  ('m-sweep-16', 'Movement|Sweep 1/16, shallow', dict(sync='1/16', sdepth=1, amt=64, pitch=2000, fb=30, mix=60)),
  ('m-sweep-half-up', 'Movement|Half-note sweep, upward', dict(sync='1/2', sdepth=4, dir='Up', amt=80, pitch=1500, fb=25)),
  ('m-sweep-2bar', 'Movement|Two bars, deep', dict(sync='2', sdepth=6, amt=96, pitch=900, fb=45, mix=70)),
  ('m-sweep-4bar', 'Movement|Four bars, like a phaser', dict(sync='4', sdepth=3, amt=16, pitch=1000, spread=100, fb=70, mix=50)),
  ('m-lo-only', 'Bands|Lows only, the rest stays clean', dict(band='Lo', xlo=300, amt=90, pitch=100, spread=50)),
  ('m-mid-narrow', 'Bands|Narrow mids, 800 Hz to 2 kHz', dict(band='Mid', xlo=800, xhi=2000, amt=120, pitch=1200, spread=40, fb=30)),
  ('m-metal-ring', 'Texture|Metal ring', dict(amt=30, pitch=2500, spread=5, fb=90, tone=12000, mix=50)),
  ('m-dark-smear', 'Texture|Dark smear', dict(amt=256, pitch=400, spread=100, tone=1200, mix=60)),
  ('m-ghost', 'Texture|Ghost of the hits', dict(amt=200, pitch=2000, spread=70, trans=100, fb=50, mix=40)),
 ],
 'vocoder': [
  ('m-oct-low', 'Classic|Octave stack, low', dict(oct=-1, chord=[12], chordName='oct', pitch=48, detune=12)),
  ('m-power', 'Classic|Power chord', dict(chord=[7, 12], chordName='power', pitch=43, detune=14)),
  ('m-sus', 'Chords|Suspended, open', dict(chord=[5, 7], chordName='sus', pitch=50, detune=18, att=5, rel=80)),
  ('m-maj7', 'Chords|Major seventh, soft', dict(chord=[4, 7, 11], chordName='maj7', pitch=53, detune=12, noise=8, att=8, rel=100, bands=22)),
  ('m-min9', 'Chords|Minor ninth pad', dict(chord=[3, 7, 14], chordName='min9', pitch=45, detune=22, att=12, rel=200, bands=20)),
  ('m-min-dark', 'Chords|Minor, dark', dict(chord=[3, 7], chordName='min', pitch=38, formant=-3, carrier='square')),
  ('m-thin-up', 'Character|Thin, two octaves up', dict(oct=2, bands=28, bw=.6, pitch=48, carrier='pulse', noise=5)),
  ('m-giant', 'Character|Giant, two octaves down', dict(oct=-2, pitch=55, formant=-8, bands=14, bw=1.8, out=8)),
  ('m-4band', 'Character|Four bands, blocky', dict(bands=4, bw=3, pitch=45, out=3)),
  ('m-slow', 'Character|Slow, smeared words', dict(att=30, rel=300, detune=30, chord=[4, 7], chordName='maj')),
  ('m-snappy', 'Character|Snappy, chopped', dict(att=.5, rel=5, bands=20, carrier='square')),
  ('m-glass', 'Character|Sine carrier, glassy', dict(carrier='sine', chord=[4, 7, 14], chordName='maj9', pitch=60, bands=24, bw=.7, noise=0, formant=5)),
  ('m-creature', 'Character|Small creature', dict(formant=12, pitch=64, bands=20, noise=10)),
  ('m-slow-giant', 'Character|Deep throat', dict(formant=-12, pitch=36, bands=12, bw=2, out=8)),
  ('m-32band', 'Mix|32 bands, every word clear', dict(bands=32, bw=.5, sib=80, att=1, rel=20, noise=15, out=8)),
  ('m-breathy', 'Mix|Breathy, half noise', dict(noise=50, sib=70, chord=[7], chordName='fifth', pitch=50, mix=70)),
  ('m-under', 'Mix|Under the voice, 30 %', dict(mix=30, chord=[4, 7], chordName='maj', pitch=48, detune=20)),
 ],
 # Phase Rotate had none (24 Dec 2026): the usual kick notes and the usual turns, to start from and pull by ear
 'ftrot': [
  ('m-straight', 'Kick and bass|Straight', dict(deg=0, hz=50)),
  ('m-half-f', 'Kick and bass|Turned over at F (44 Hz)', dict(deg=180, hz=44)),
  ('m-half-g', 'Kick and bass|Turned over at G (49 Hz)', dict(deg=180, hz=49)),
  ('m-half-a', 'Kick and bass|Turned over at A (55 Hz)', dict(deg=180, hz=55)),
  ('m-quarter-f', 'Kick and bass|A quarter later at F (44 Hz)', dict(deg=90, hz=44)),
  ('m-quarter-g', 'Kick and bass|A quarter later at G (49 Hz)', dict(deg=90, hz=49)),
  ('m-quarter-a', 'Kick and bass|A quarter later at A (55 Hz)', dict(deg=90, hz=55)),
  ('m-three-g', 'Kick and bass|Three quarters later at G (49 Hz)', dict(deg=270, hz=49)),
  ('m-layer', 'Layers|Mid bass over a sub, turned over (100 Hz)', dict(deg=180, hz=100)),
  ('m-layer-q', 'Layers|Mid bass over a sub, a quarter (120 Hz)', dict(deg=90, hz=120)),
  ('m-voice', 'Lopsided waves|Voice, a quarter (180 Hz)', dict(deg=90, hz=180)),
  ('m-brass', 'Lopsided waves|Brass and leads, a third (250 Hz)', dict(deg=120, hz=250)),
 ],
}

# Around the presets that Ilja rated great on 24 Dec 2026 (rounds 22 to 25), a few of each. Every one names its Output, because the
# first preset's own is set by fx_preset_loudness.py.
WINNERS = {
 'sat': [
  ('m-blown', 'Creative|Blown speaker', dict(m1='clip', m2='fold', m3='tube', d1=85, d2=35, d3=0, l1=0, l2=-3, l3=-24, x1=220, x2=2200, bias=20, tone=2800, mix=100, out=-8)),
 ],
 'dbus': [
  ('m-break-tight', 'Drums|Breakbeat, crushed and short', dict(drive=90, crunch=45, damp=9000, trans=45, boom=0, comp=True, shape='hard', mix=100, out=-1)),
  ('m-rumble-long', 'Drums|Techno rumble, longer and darker', dict(drive=75, crunch=0, damp=3000, trans=-80, boom=65, freq=45, decay=100, comp=False, shape='medium', mix=100, out=-2)),
  ('m-smash-boom', 'Drums|Smashed underneath, with a boom', dict(drive=100, crunch=60, damp=16000, trans=50, boom=55, freq=52, decay=35, comp=True, shape='hard', mix=50, out=-2.5)),
 ],
 'crush': [
  ('m-1bit-hot', 'Destruction|One bit, driven hot', dict(bits=1, rate=3, jit=0, dith=0, aa=20000, post=3500, drive=18, mix=55, shape='round', out=-11)),
  ('m-jitter-slow', 'Destruction|Broken clock, slower', dict(bits=8, rate=24, jit=100, dith=0, aa=20000, post=6000, drive=0, mix=70, shape='round', out=0)),
 ],
 'prism': [
  ('m-snare-spring', 'Drums|Snare, spring drop', dict(amt=150, band='Mid', dir='Down', fb=60, mix=60, pitch=700, sdepth=2, spread=50, sync='Off', tone=9000, trans=30, xhi=5000, xlo=250)),
  ('m-kick-rise', 'Drums|Kick, rising tail', dict(amt=120, band='Lo', dir='Up', fb=20, mix=80, pitch=80, sdepth=2, spread=30, sync='Off', tone=8000, trans=100, xhi=3000, xlo=300)),
 ],
 'comb': [
  ('m-notes-major', 'Played|Major chord follows your notes', dict(psrc='notes', chord='maj', mode='res', fb=92, damp=5000, spread=40, mod=0, drive=0, mix=45, out=0)),
  ('m-notes-min7', 'Played|Minor seventh follows your notes', dict(psrc='notes', chord='min7', mode='res', fb=94, damp=2800, spread=70, mod=8, rate=.3, drive=0, mix=50, out=0)),
  ('m-notes-power', 'Played|Driven fifth follows your notes', dict(psrc='notes', chord='power', mode='res', fb=88, damp=7000, spread=30, mod=0, drive=45, mix=40, out=-2)),
 ],
 'filter2': [
  ('m-comb-deep', 'Comb and vowels|Comb, very low and hard', dict(model='comb', mode='lp', freq=48, res=70, drive=75, vowel=0, mix=100, out=1)),
 ],
}

# After round 30: effects that move a drum loop in time. A step is (kind, amount): 1 stutter, 2 reverse, 3 gate, 4 crush; a dot does nothing
def steps(**at):
    """steps(s2=(1, .5)) sets step 2 (from 0) and leaves the others alone"""
    return [{'a': at['s%d' % i][1], 't': at['s%d' % i][0]} if 's%d' % i in at else {'a': .6, 't': 0} for i in range(16)]


def stairs(*ys):
    """a curve of even steps, held and then jumping"""
    n, out = len(ys), []
    for i, y in enumerate(ys):
        out += [{'c': 0, 'x': round(i / n, 4), 'y': y}, {'c': 0, 'x': round((i + 1) / n, 4), 'y': y}]
    return out


def line(*xy):
    return [{'c': c, 'x': x, 'y': y} for x, y, c in xy]


MOVERS = {
 'ftms': [
  ('m-crush-stairs', 'Crush|Crush climbs in steps, 1/2', dict(cyc='1/2', tg='crs', on_flt=False, on_pan=False, on_wid=False, on_crs=True, pts_crs=stairs(0, .35, .55, .75), smooth=False, soft=2, depth=100)),
  ('m-crush-332', 'Crush|Crush on a 3-3-2 rhythm', dict(cyc='1/2', tg='crs', on_flt=False, on_pan=False, on_wid=False, on_crs=True, pts_crs=stairs(0, .6, .6, 0, .6, .6, 0, .6), smooth=False, soft=2, depth=100)),
  ('m-dip-crush', 'Combined|Filter dips on the beat, crush off it', dict(cyc='1/4', tg='flt', on_flt=True, on_pan=False, on_wid=False, on_crs=True, pts_flt=line((0, .35, .4), (.5, 1, 0), (1, 1, 0)), pts_crs=stairs(0, .5), smooth=False, soft=3, res=3, depth=100)),
  ('m-steps-filter', 'Filter|Filter jumps in eight steps, 1 bar', dict(cyc='1', tg='flt', on_flt=True, on_pan=False, on_wid=False, on_crs=False, pts_flt=stairs(1, .55, .8, .4, 1, .65, .45, .75), smooth=False, soft=4, res=4, depth=100)),
  ('m-crush-five', 'Crush|Crush on five of sixteen, 1 bar', dict(cyc='1', tg='crs', on_flt=False, on_pan=False, on_wid=False, on_crs=True, pts_crs=stairs(0, 0, 0, .65, 0, 0, .65, 0, 0, .65, 0, 0, .65, 0, 0, .8), smooth=False, soft=2, depth=100)),
  ('m-filter-shuffle', 'Filter|Filter jumps on sixteenths, 1 bar', dict(cyc='1', tg='flt', on_flt=True, on_pan=False, on_wid=False, on_crs=False, pts_flt=stairs(1, .5, .7, .35, 1, .45, .3, .75, 1, .6, .35, .8, .5, 1, .4, .6), smooth=False, soft=3, res=3, depth=100)),
  ('m-crush-pan', 'Combined|Crushed answers from left and right', dict(cyc='1/2', tg='crs', on_flt=False, on_pan=True, on_wid=False, on_crs=True, pts_crs=stairs(0, .6, 0, .6), pts_pan=stairs(.5, .12, .5, .88), smooth=False, soft=3, depth=100)),
  ('m-shut-332', 'Combined|Filter shuts on a 3-3-2, crushed while shut', dict(cyc='1/2', tg='flt', on_flt=True, on_pan=False, on_wid=False, on_crs=True, pts_flt=stairs(1, 1, .4, 1, 1, .4, 1, .4), pts_crs=stairs(0, 0, .5, 0, 0, .5, 0, .5), smooth=False, soft=3, res=3, depth=100)),
 ],
 'ftsf': [
  ('m-shuffle-back', 'Reverse and gate|Reverse and stutter in turns', dict(div='16', mix=100, steps=steps(s3=(2, 1), s6=(1, .5), s7=(1, .5), s11=(2, 1), s13=(1, .7), s14=(1, .7), s15=(2, 1)))),
  ('m-triplet-fill', 'Stutters|Stutters that speed up, last half', dict(div='16', mix=100, steps=steps(s8=(1, .2), s9=(1, .2), s10=(1, .4), s11=(1, .4), s12=(1, .7), s13=(1, .7), s14=(1, 1), s15=(1, 1)))),
  ('m-crush-rev', 'Crush and mix|Crushed answers, reversed ends', dict(div='16', mix=100, steps=steps(s2=(4, .5), s3=(4, .7), s6=(4, .5), s7=(2, 1), s10=(4, .5), s11=(4, .7), s14=(4, .8), s15=(2, 1)))),
  ('m-back-long', 'Reverse and gate|Reverse answers over two bars', dict(div='8', mix=100, steps=steps(s3=(2, 1), s6=(1, .6), s7=(2, 1), s11=(2, 1), s13=(4, .6), s14=(1, .8), s15=(2, 1)))),
  ('m-crush-gate', 'Crush and mix|Crushed and cut in turns', dict(div='16', mix=100, steps=steps(s1=(3, 1), s3=(4, .6), s5=(3, 1), s6=(4, .6), s9=(3, 1), s11=(4, .8), s13=(3, 1), s14=(4, .6), s15=(2, 1)))),
  ('m-rev-pairs', 'Reverse and gate|Reversed pairs before every beat', dict(div='16', mix=100, steps=steps(s2=(4, .5), s3=(2, 1), s6=(2, 1), s7=(2, 1), s10=(4, .5), s11=(2, 1), s14=(2, 1), s15=(1, .9)))),
 ],
 'etape': [
  ('m-ghost-hats', 'Patterns|Ghost notes between the hits', dict(mode='Pattern', sync='note', note='1/8', patlen=1, pat=[[2, 45], [6, 70], [10, 55]], patpan='Alternate', mach='Clean', blend=36, lowc=900, highc=12000, rep=10)),
 ],
 'tstop': [
  ('m-half-answer', 'Half and double|Half speed answers every beat', dict(fx='half', rate='1/8', steps=[0, 1] * 8)),
  ('m-stut-pairs', 'Reverse and stutter|Stutter pairs, 1/32', dict(fx='stutter', rate='1/8', slen='1/32', steps=[0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1, 1])),
 ],
 'shaper': [
  ('m-filter-332', 'Filter|Filter opens on a 3-3-2 rhythm', dict(tgt='filter', rsync='1/2', depth=75, fbase=16000, smooth=True, pts=line((0, 1, .5), (.374, .1, 0), (.375, 1, .5), (.749, .1, 0), (.75, 1, .5), (.999, .1, 0), (1, 1, 0)))),
  ('m-filter-five', 'Filter|Filter opens on five of sixteen', dict(tgt='filter', rsync='1 bar', depth=80, fbase=16000, smooth=True, pts=line((0, 1, .5), (.187, .1, 0), (.1875, 1, .5), (.374, .1, 0), (.375, 1, .5), (.624, .05, 0), (.625, 1, .5), (.812, .1, 0), (.8125, 1, .5), (.999, .1, 0), (1, 1, 0)))),
 ],
 'bhole': [
  ('m-oct-eighth', 'Pitch|Octave drop on every hit', dict(level=2, bend=0.5, dilate=60, dim=80, hold=0, hor=350, linger=1, mass=130, tex=60)),
  ('m-room-fall', 'Space|Tight drum room that falls a fifth', dict(dilate=30, dim=35, edge=60, hold=25, hor=170, mass=100, plunge=60, shift=7, smear=0, tex=55, turb=0)),
  ('m-flutter-drop', 'Stereo|Fluttering two octave drop', dict(bend=.5, dim=70, hor=600, hold=0, kepler=100, mass=115, shift=24, spin=75, srate=9, swid=140)),
  ('m-ghost-eighth', 'Ghost|Hot ghost an eighth later', dict(hawk=-4, hdnote='1/8', hdsync='Note', hor=90, htemp=90, mass=110, plunge=80)),
 ],
 'afilt': [   # both MS-20 filters were rated great on drums; here the filter moves with the song
  ('m-ms20-eighths', 'Rhythm|MS-20 chop, eighths', dict(type='ms20', freq=650, res=11, drive=30, lamt=65, lsync='1/8', lshape='sawtooth', env=0, mix=100, out=-7.5)),
  ('m-ms20-dotted', 'Rhythm|MS-20 scream, dotted eighths', dict(type='ms20', freq=800, res=14, drive=35, lamt=55, lsync='1/8 dotted', lshape='triangle', env=0, mix=100, out=-8.5)),
  ('m-ms20-bark-beat', 'Rhythm|MS-20 bark that opens over a bar', dict(type='ms20', freq=420, res=10, drive=25, lamt=45, lsync='1 bar', lshape='sawtooth', env=55, erel=45, mix=100, out=-7.5)),
  ('m-diode-steps', 'Rhythm|Diode filter, two steps a beat', dict(type='diode', freq=700, res=10, drive=30, lamt=60, lsync='1/4', lshape='square', env=25, erel=60, mix=100, out=0)),
 ],
 'prism': [
  ('m-laser-low', 'Lasers|Long laser, low with an echo', dict(amt=256, band='All', dir='Down', fb=45, mix=100, pitch=420, sdepth=2, spread=70, sync='Off', tone=9000, trans=0, xhi=3000, xlo=150)),
 ],
 'fila': [   # seven of eight older ones were rated weak on drums: they ring for seconds on one note. These ring for a fraction of one
  ('m-tight-wire', 'Tight, for drums|Tight wire', dict(loss=.18, bright=85, knote='E2', mix=60, lv=-2)),
  ('m-tight-thud', 'Tight, for drums|Low string, stopped by hand', dict(loss=.3, bright=35, knote='G1', mix=60, lv=-6)),
  ('m-tight-box', 'Tight, for drums|Knock on a wooden box', dict(bodyr='Box', loss=.2, bright=60, knote='A2', mix=60, lv=-6)),
  ('m-tight-sitar', 'Tight, for drums|Short buzz', dict(bodyr='Sitar bridge', loss=.4, bright=90, knote='D2', mix=50, lv=-3)),
  ('m-tight-bent', 'Tight, for drums|Short string that bends on hits', dict(loss=.35, bright=60, knote='C2', nonlin=100, mix=55, lv=-5)),
 ],
}

# After round 35: variations of the effects rated great on drums, in Black Hole, Filter, Fractal and Lattice
DRUMS = {
 'filter2': [
  ('m-growl-mid', 'Low-pass|Ladder on the edge, middle', dict(model='ladder', mode='lp', freq=420, res=92, drive=60, mix=100, out=-3)),
  ('m-ladder-hp-edge', 'Other shapes|Ladder high-pass on the edge', dict(model='ladder', mode='hp', freq=300, res=92, drive=55, mix=100, out=-4)),
 ],
 'crk': [
  ('m-gate-332', 'Trance gate|Gate on a 3-3-2 rhythm', dict(ns=8, l1=100, l2=70, l3=0, l4=100, l5=70, l6=0, l7=100, l8=45, len=60, shp=25, sm=1, rl=0, rt=0)),
  ('m-gate-push', 'Trance gate|Gate that skips and pushes', dict(ns=8, l1=100, l2=0, l3=65, l4=100, l5=0, l6=80, l7=100, l8=100, len=48, shp=20, sm=1, sw=0, rl=0, rt=0)),
  ('m-gate-tight', 'Trance gate|Swung gate, very short', dict(ns=4, l1=100, l2=55, l3=85, l4=65, len=26, shp=35, sm=2.5, sw=62, rl=0, rt=0)),
 ],
 'latt': [
  ('m-loose-low', 'Rattles|Loose floor plate', dict(gshape='Rectangle 2:1', knote='F1', loss=.7, hiloss=45, rtype='Loose plate', rattle=75, gap=30, stiff=45, mix=45, gain=-2)),
  ('m-chain-tight', 'Rattles|Short chain on a skin', dict(gshape='Circle', knote='G2', loss=.35, hiloss=30, rtype='Chain', rattle=85, gap=15, stiff=15, mix=50, gain=-1)),
  ('m-metal-short', 'Plates|Metal room, short', dict(edge='Free', grid='16x16', gshape='Rectangle 2:1', knote='D2', loss=.6, hiloss=25, stiff=80, mix=40, gain=-4)),
 ],
 'bhole': [
  ('m-chop-triplet', 'Rhythm|Triplet chop with ringing attacks', dict(trig='Grid', gsync='Triplet', gnote='1/8', glow=65, hor=90, mass=110, orbits=3, pfade=5, pgap=35, level=-1)),
  ('m-chop-drop', 'Rhythm|Dotted chop that drops an octave', dict(trig='Grid', gsync='Dotted', gnote='1/8', hor=170, mass=115, shift=12, dim=60, dilate=40, plunge=85, smear=0, turb=0)),
  ('m-ghost-dotted', 'Ghost|Dark ghost, dotted, wide', dict(place='Hawking', hawk=-2, hdnote='1/8', hdsync='Dotted', hor=110, mass=95, htemp=25, sp=70, exp=70, hi=-9, swid=160, level=-2.5)),
 ],
}

# Resonant Matter made no sound as an effect before 1.853, so its older presets had no Level yet: at 0 dB a chord drives the body far
# into its limiter. {type: {preset: {what it lacks}}}, only added where the preset has no such setting
LACKS = {'rmat': {'default': dict(lv=-13.5), 'drumlooptobell': dict(lv=-11.5), 'Drum Loop to Bell': dict(lv=-11.5)}}


def main():
    check = '--check' in sys.argv
    text = open(PATH, encoding='utf-8').read()
    cat = json.loads(text)
    assert json.dumps(cat, separators=(',', ':'), ensure_ascii=False) == text, 'catalog.json is not in its plain one-line form'
    added = filled = 0
    for d in cat['fx']:
        more = MORE.get(d['type'], []) + WINNERS.get(d['type'], []) + MOVERS.get(d['type'], []) + DRUMS.get(d['type'], [])
        if not more:
            continue
        have = {p['id'] for p in d['presets']}
        for p in d['presets']:
            for k, x in LACKS.get(d['type'], {}).get(p['id'], {}).items():
                if k not in p['v']:
                    p['v'][k] = x
                    filled += 1
        base = d['presets'][0]['v'] if d['presets'] else {q['k']: q['s'][2] for q in d['p']}
        known = set(base).union(*(p['v'] for p in d['presets']))   # an echo pattern's own hits stand only in the presets that have some
        for pid, name, diff in more:
            if pid in have:
                continue
            for k in diff:
                assert k in known, (d['type'], pid, k)
            v = dict(base)
            v.update(diff)
            d['presets'].append({'id': pid, 'name': name, 'v': v})
            added += 1
    print(('would add' if check else 'added'), added, 'presets', 'and %d settings' % filled if filled else '')
    if (added or filled) and not check:
        open(PATH, 'w', encoding='utf-8').write(json.dumps(cat, separators=(',', ':'), ensure_ascii=False))


if __name__ == '__main__':
    main()
