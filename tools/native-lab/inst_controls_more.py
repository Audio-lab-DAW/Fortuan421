#!/usr/bin/env python3
"""Settings that an instrument's engine always played but the native app never offered (24 Dec 2026).
Found by comparing, for every instrument, the settings its engine lists (Instrument::params, setText) with what
catalog.json lets the panel set. The presets carried them all, so a preset sounded right and could not be changed:

  fm6       Algorithm, the six ratios and fine tunings, Feedback, Env > Mod, Vel > Mod, the envelope, Pitch, Fine, Width, Gain
  plant     Tone, the envelope, the LFO's rate and Motion (a finger on the picture could move them, a dial could not)
  crk       the Fractal instrument: steps D to H, Kind, the sound it chops, Restart, Octave, Feel, Phaser, 3D, Tone, envelope
  sbass     Shape goes to, Glide, Same start, Octave, Pitch drop, Drop time, Start phase, Velocity, Key level
  sampler   the envelope
  growl     the movement's Shape and Speed
  acid      Waveform
  perc      Hit point
  kick      Key track

Two choices were there under a name that no engine reads, so they changed nothing: the Kick designer's Click type
(`kclk`, the engine reads `ctype`) and the Fractal's Pulse tuning (its whole tip was the name, the engine reads `kf`).
RENAME gives them the name that is read.

  python3 tools/native-lab/inst_controls_more.py            adds what native/app/devices/catalog.json lacks
  python3 tools/native-lab/inst_controls_more.py --check    says what it would add, writes nothing

catalog.json is one line, so two branches that change it always conflict: take the other side's file, then run this,
fx_controls_more.py and fx_presets_more.py again. It never removes a control and keeps every other byte of the file.
The defaults are the engines' own, so a song without a setting plays as it did."""
import json, os, sys

PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'native', 'app', 'devices', 'catalog.json')


def dial(k, label, lo, hi, default, unit, log=0):
    return {'dial': True, 'k': k, 'l': label, 's': [lo, hi, default, unit, log]}


def choice(k, label, opts, default):
    return {'chk': False, 'k': k, 'l': label, 'o': [[a, b] for a, b in opts], 'def': default}


def box(k, label, on=False):
    return {'chk': True, 'k': k, 'l': label, 'o': [], 'def': '1' if on else '0'}


OCTAVES = [('2', '+2 octaves'), ('1', '+1 octave'), ('0', 'Octave 0'), ('-1', '-1 octave'), ('-2', '-2 octaves')]

DIALS = {
    'fm6': [dial('r%d' % n, 'Ratio %d' % n, .25, 16, 1, 'x', 1) for n in range(1, 7)]
    + [dial('t%d' % n, 'Fine %d' % n, -50, 50, 0, 'ct') for n in range(1, 7)]
    + [dial('fb', 'Feedback', 0, 100, 0, '%'), dial('ei', 'Env > Mod', 0, 100, 60, '%'), dial('vi', 'Vel > Mod', 0, 100, 40, '%'),
       dial('mf', 'Mod fall', 0, 100, 0, '%'), dial('hf', 'High fall', 0, 100, 0, '%'), dial('ks', 'Key > Mod', 0, 100, 0, '%'), dial('cv', 'Curve', 0, 100, 0, '%'),   # new in the engine, 25 Dec 2026
       dial('att', 'Attack', .001, 5, .005, 's', 1), dial('dec', 'Decay', .005, 8, .8, 's', 1), dial('sus', 'Sustain', 0, 1, .6, 'x%'),
       dial('rel', 'Release', .01, 8, .3, 's', 1), dial('cpit', 'Pitch', -24, 24, 0, 'st'), dial('cfin', 'Fine', -50, 50, 0, 'ct'),
       dial('wd', 'Width', 0, 100, 40, '%'), dial('gain', 'Gain', 0, 1, .6, 'x%')],
    'plant': [dial('cut', 'Tone', 60, 18000, 2400, 'Hz', 1), dial('lfo', 'LFO rate', .05, 12, .3, 'Hz', 1), dial('lamt', 'Motion', 0, 100, 15, '%'),
              dial('a', 'Attack', .001, 4, .02, 's', 1), dial('d', 'Decay', .01, 4, .4, 's', 1), dial('s', 'Sustain', 0, 1, .7, 'x%'),
              dial('r', 'Release', .01, 6, .5, 's', 1)],
    'crk': [dial('l4', 'D', 0, 100, 100, '%'), dial('l5', 'E', 0, 100, 50, '%'), dial('l6', 'F', 0, 100, 100, '%'), dial('l7', 'G', 0, 100, 75, '%'),
            dial('l8', 'H', 0, 100, 100, '%'), dial('sm', 'Smooth', 0, 10, .6, 'ms1'), dial('sw', 'Swing', 0, 100, 0, '%'),
            dial('rl', 'Rnd level', 0, 100, 0, '%'), dial('rt', 'Rnd time', 0, 100, 0, '%'), dial('seed', 'Seed', 1, 99, 1, 'n'),
            dial('tone', 'Tone', 60, 20000, 20000, 'Hz', 1), dial('det', 'Detune', 0, 50, 14, 'ct'), dial('sub', 'Sub', 0, 100, 60, '%'),
            dial('att', 'Attack', .001, 2, .004, 's', 1), dial('rel', 'Release', .005, 4, .08, 's', 1), dial('vs', 'Velocity', 0, 100, 30, '%'),
            dial('spr', '3D spread', 0, 100, 0, '%'), dial('dep', '3D depth', 0, 10, 0, 'ms1'), dial('pha', 'Phaser', 0, 100, 0, '%'),
            dial('phr', 'Phaser rate', .05, 8, .3, 'hz2', 1), dial('phf', 'Phaser fb', 0, 90, 40, '%')],
    'sbass': [dial('pa', 'Pitch drop', -24, 48, 0, 'st'), dial('pt', 'Drop time', .005, .5, .04, 's', 1), dial('gl', 'Glide time', 0, 1, .06, 's'),
              dial('ph', 'Start phase', 0, 360, 0, 'deg'), dial('vs', 'Velocity', 0, 100, 30, '%'), dial('kt', 'Key level', 0, 100, 0, '%'), dial('oc', 'Octave', -2, 2, 0, '')],
    'sampler': [dial('a', 'Attack', .001, 4, .01, 's', 1), dial('d', 'Decay', .01, 4, .3, 's', 1), dial('s', 'Sustain', 0, 1, 1, 'x%'),
                dial('r', 'Release', .01, 6, .4, 's', 1)],
    'perc': [dial('pos', 'Hit point', .03, .97, .3, 'x%')],
}

SEL = {
    'fm6': [choice('alg', 'Algorithm', [('0', '1 Stack'), ('1', '2 Pairs'), ('2', '3 Two towers'), ('3', '4 Fan out'), ('4', '5 Fan in'),
                                        ('5', '6 Organ'), ('6', '7 Bell'), ('7', '8 Twin fans')], '0')],
    'crk': [choice('md', 'Kind', [('p', 'Pulse'), ('s', 'Pump')], 'p'),
            choice('wv', 'Sound', [('saw', 'Saw'), ('sq', 'Square'), ('sin', 'Sine'), ('noi', 'Noise'), ('2saw', 'Two saws'), ('sub', 'Saw and sub')], 'saw'),
            choice('oc', 'Octave', OCTAVES, '0'), box('rtg', 'Restart')],
    'sbass': [choice('wv', 'Shape goes to', [('t', 'Triangle'), ('q', 'Square'), ('s', 'Saw')], 't'),
              choice('gm', 'Glide', [('o', 'Off'), ('l', 'Legato'), ('a', 'Always')], 'l'), box('rt', 'Same start', True)],
    'growl': [choice('lsh', 'Movement', [('sine', 'Sine'), ('tri', 'Triangle'), ('down', 'Ramp down'), ('up', 'Ramp up'), ('sq', 'Square'), ('yoi', 'Yoi'),
                                         ('rise', 'Once over the note'), ('rnd', 'Random steps')], 'sine'),
              choice('rate', 'Speed', [(r, r) for r in ('1/1', '1/2', '1/4', '1/4T', '1/8', '1/8T', '1/16', '1/16T', '1/32')], '1/8')],
    'acid': [choice('wave', 'Waveform', [('sawtooth', 'Saw'), ('square', 'Square'), ('triangle', 'Triangle')], 'sawtooth')],
    'kick': [box('kt', 'Key track')],
}

# type: (how the old name begins, the name the engine reads, its label, its default)
RENAME = {'kick': ('kclk', 'ctype', 'Click type', 'tick'), 'crk': ('Off: Speed sets', 'kf', 'Pulse tuning', 'off')}


def main():
    check = '--check' in sys.argv
    text = open(PATH, encoding='utf-8').read()
    cat = json.loads(text)
    assert json.dumps(cat, separators=(',', ':'), ensure_ascii=False) == text, 'catalog.json is not in its plain one-line form'
    done = 0
    for d in cat['fx'] + cat['inst']:   # the engines start at C3; without a default the panel showed the first of the list, C-1
        for c in d['sel']:
            if c['k'] == 'knote' and 'def' not in c:
                c['def'] = 'C3'
                done += 1
    for d in cat['inst']:
        t = d['type']
        if t in RENAME:
            old, k, label, default = RENAME[t]
            for c in d['sel']:
                if c['k'].startswith(old):
                    c.update(k=k, l=label)
                    c['def'] = default
                    done += 1
        have = {q['k'] for q in d['p']} | {q['k'] for q in d['sel']}
        for q in SEL.get(t, []):
            if q['k'] not in have:
                d['sel'].append(q)
                done += 1
        for q in DIALS.get(t, []):
            if q['k'] not in have:
                d['p'].append(q)
                done += 1
    print(('would add or repair' if check else 'added or repaired'), done, 'controls')
    if done and not check:
        open(PATH, 'w', encoding='utf-8').write(json.dumps(cat, separators=(',', ':'), ensure_ascii=False))


if __name__ == '__main__':
    main()
