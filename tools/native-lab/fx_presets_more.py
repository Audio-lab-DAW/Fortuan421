#!/usr/bin/env python3
"""More effect presets (Ilja, 23 Dec 2026: more presets with more variation, in tidy groups).
Each one moves controls that the effect's older presets all left alone (found with fx_preset_alike.cpp and a count of
the values every control takes over an effect's presets). A preset here names only what differs from the effect's first
preset; the script writes the full set of values, so a preset always sets every control.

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
  ('m-smile', 'By band|Lows and highs driven, mid clean', dict(x1=200, x2=4000, d1=45, d2=0, d3=45, m1='tape', m3='tube', l2=-1)),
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
}


def main():
    check = '--check' in sys.argv
    text = open(PATH, encoding='utf-8').read()
    cat = json.loads(text)
    assert json.dumps(cat, separators=(',', ':'), ensure_ascii=False) == text, 'catalog.json is not in its plain one-line form'
    added = 0
    for d in cat['fx']:
        more = MORE.get(d['type'])
        if not more:
            continue
        have = {p['id'] for p in d['presets']}
        base = d['presets'][0]['v']
        for pid, name, diff in more:
            if pid in have:
                continue
            for k in diff:
                assert k in base, (d['type'], pid, k)
            v = dict(base)
            v.update(diff)
            d['presets'].append({'id': pid, 'name': name, 'v': v})
            added += 1
    print(('would add' if check else 'added'), added, 'presets')
    if added and not check:
        open(PATH, 'w', encoding='utf-8').write(json.dumps(cat, separators=(',', ':'), ensure_ascii=False))


if __name__ == '__main__':
    main()
