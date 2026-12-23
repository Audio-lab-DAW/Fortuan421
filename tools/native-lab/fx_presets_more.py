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
