#!/usr/bin/env python3
"""Electrum (type etrum, Ilja's pick O2 "Melt any two instruments", 25 Dec 2026): its entry in native/app/devices/catalog.json, its presets
in native/app/devices/inst_presets.json and its page of the manual, from the words the app shows. It uses creative_g5.py's helpers:

  python3 tools/native-lab/creative_etrum.py                     writes all three (run it as often as you like)
  python3 tools/native-lab/creative_etrum.py --check             says whether the files hold what stands here
  python3 tools/native-lab/creative_etrum.py --levels PROGRAM    works out every preset's Volume into creative_etrum_levels.json

A preset names two presets of other instruments and holds a copy of their settings, so it stays as it is when they change. Run this
again after creative_meldo.py or another script that writes the sounds it borrows."""
import json, math, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import creative_g5 as g5
from creative_g5 import dial, choice

NAME = 'Electrum'        # the metal of the first coins: gold and silver melted together
MAIN = os.path.join(HERE, '..', '..', 'native', 'app', 'devices', 'main_dials.inc')


def half(h):
    n = h.upper() + ' '
    return [dial(h + '1', n + 'first', 0, 100, 50, '%'), dial(h + '2', n + 'second', 0, 100, 50, '%'), dial(h + 'lev', n + 'level', -36, 12, 0, 'dB'),
            dial(h + 'pan', n + 'pan', -100, 100, 0, '%'), dial(h + 'oct', n + 'octave', -3, 3, 0, 'n')]


def half_choices(h):
    n = h.upper()
    return [choice(h + 'pin', n + ' instrument', [('@pin', 'Resonant Matter')]), choice(h + 'pre', n + ' preset', [('@ppre', 'Hammered Dulcimer')]), choice(h + 'open', 'Open ' + n, [('@popen', '')])]


# id, name, group, A (instrument, preset), B, settings
P = [
    ('init', 'Default', 'Init', ('vfm', 'ep'), ('starl', 'warmroost'), dict(long=60, after=1.2, melt=35)),
    ('stringtobreath', 'String Turns to Breath', 'Pad', ('fila', 'bowedcello'), ('thrt', 'choirah'), dict(melt=15, long=70, after=2.5)),
    ('coldsun', 'Cold Sun', 'Pad', ('canvs', 'longwater'), ('plant', 'glasspad'), dict(melt=50, way='split')),
    ('birdsinglass', 'Birds in a Glass Hall', 'Pad', ('starl', 'murmuration'), ('orb', 'glasspad'), dict(melt=45, apan=-25, bpan=25)),
    ('tideandstone', 'Tide and Stone', 'Pad', ('topo', 'tidepad'), ('meldo', 'twowaters'), dict(melt=40, way='split', bpan=15)),
    ('pianocello', 'Piano Becomes Cello', 'Strings', ('pno', 'feltpiano'), ('fila', 'bowedcello'), dict(melt=62, way='start')),
    ('harpintostrings', 'Harp into Strings', 'Strings', ('pluck', 'harp'), ('starl', 'section'), dict(melt=70, way='start', blev=-2)),
    ('brassbehind', 'Brass Behind the Reeds', 'Brass', ('bfly', 'stormbrass'), ('thrt', 'brassmouth'), dict(melt=40, hard=70)),
    ('shoutwhenhit', 'Shouts When Hit', 'Lead', ('plant', 'softsine'), ('thrt', 'diva'), dict(melt=30, hard=100, long=20, after=.6)),
    ('wireandfire', 'Wire and Fire', 'Lead', ('bfly', 'silverwire'), ('plant', 'hoover'), dict(melt=45, way='split')),
    ('robotdiva', 'Robot and Singer', 'Lead', ('wtab', 'sync'), ('thrt', 'tenor'), dict(melt=50, way='open')),
    ('neonflute', 'Neon Flute', 'Lead', ('square', 'flute'), ('canvs', 'neonline'), dict(melt=40, long=60, after=.5)),
    ('jawandsub', 'Jaw over Sub', 'Bass', ('sbass', 'pure'), ('growl', 'yoi'), dict(melt=42, way='split')),
    ('twofloors', 'Two Floors', 'Bass', ('sbass', 'warm'), ('meldo', 'jawbass'), dict(melt=38, way='split')),
    ('acidstring', 'Acid on a String', 'Bass', ('mlth', 'm_strbass'), ('acid', 'squelch'), dict(melt=50, hard=80)),
    ('donkgrowl', 'Donk Then Growl', 'Bass', ('fm6', 'm_donk'), ('topo', 'rosslergrowl'), dict(melt=80, way='start')),
    ('undertow', 'Undertow', 'Sub bass', ('sbass', 'pure'), ('starl', 'underflock'), dict(melt=35, way='split')),
    ('woodandglass', 'Wood and Glass', 'Pluck', ('perc', 'kalimba'), ('rmat', 'crystalpluck'), dict(melt=50, hard=60)),
    ('kotoecho', 'Koto with a Shadow', 'Pluck', ('pluck', 'koto'), ('bfly', 'glasswing'), dict(melt=45, way='split', aoct=0, boct=1, blev=-3)),
    ('tapedrawer', 'Two Drawers', 'Keys', ('keys', 'vibes'), ('orb', 'ep'), dict(melt=50, apan=-30, bpan=30)),
    ('pianoghost', 'Piano and Its Ghost', 'Keys', ('pno', 'studiogrand'), ('canvs', 'ghostvowels'), dict(melt=45, way='open')),
    ('handsofbronze', 'Hands of Bronze', 'Bell', ('rmat', 'churchbell'), ('thrt', 'bellmouth'), dict(melt=45, long=40, after=2)),
    ('icebell', 'Bell That Freezes', 'Bell', ('vfm', 'glass'), ('mlth', 'frozenpad'), dict(melt=55, way='start', boct=0)),
    ('organmonks', 'Organ of Monks', 'Organ', ('keys', 'church'), ('thrt', 'monks'), dict(melt=50, way='split')),
    ('ravecuts', 'Rave Cuts a Choir', 'Stab', ('saw', 'rave'), ('plant', 'choirpad'), dict(melt=72, way='open')),
    ('gatedsky', 'Gate Opens the Sky', 'Arp', ('grid', 'pluck'), ('starl', 'dusk'), dict(melt=68, way='open')),
    ('clockwork', 'Clockwork Rain', 'Arp', ('carou', 'toyshop'), ('canvs', 'inkrain'), dict(melt=50, way='split')),
    ('campfirechoir', 'Choir at the Campfire', 'Texture', ('orb', 'campfire'), ('thrt', 'choiroo'), dict(melt=55, long=30, after=5)),
    ('rustweather', 'Rust and Weather', 'Texture', ('bfly', 'rust'), ('topo', 'raingarden'), dict(melt=45, way='split')),
    ('fallup', 'Falls Upwards', 'FX', ('starl', 'risechord'), ('canvs', 'whirl'), dict(melt=20, long=80, after=4)),
]

DEVICES = {'etrum': dict(
    name=NAME, group='Synths', color='#e6b94f',
    desc='Melts any two of your instruments into one. Put one in A and one in B, each with all its settings, and turn the first into the second with one dial, with your hand or while the note lasts.',
    p=[dial('melt', 'Melt', 0, 100, 50, '%'), dial('hard', 'Harder', -100, 100, 0, '%'), dial('long', 'Longer', -100, 100, 0, '%'), dial('after', 'Takes', .02, 20, 1, 's', 1)]
      + half('a') + half('b') + [dial('gain', 'Volume', -24, 12, 0, 'dB')],
    sel=[choice('way', 'Melt is', [('fade', 'A fade'), ('split', 'Low tones A, high tones B'), ('start', 'A begins, B goes on'), ('open', 'A opens B')], 'fade')]
        + half_choices('a') + half_choices('b') + [choice('swap', 'Swap A and B', [('@pswap', '')])],
    presets=P)}


def half_tips(h, o):
    n = h.upper()
    return {'1': "The dial that changes the instrument in %s the most. It bears that dial's name, and it can have a lane and modulators" % n,
            '2': 'The second main dial of the instrument in %s' % n, 'lev': 'How loud %s is before the two melt' % n, 'pan': 'Where %s stands between left and right' % n,
            'oct': 'Moves %s by whole octaves, so the two leave each other room' % n,
            'pin': "Which instrument stands in %s: any of the app's own, except plug-ins and Sing Synth" % n, 'pre': 'The presets of the instrument in %s' % n,
            'open': 'Opens the instrument in %s in a window, with all its dials and its picture' % n}


TIPS = {h + k: v for h, o in (('a', 'b'), ('b', 'a')) for k, v in half_tips(h, o).items()}
TIPS.update(
    melt='From A to B. Left you hear only A, right only B, and between them the two become one',
    way='What Melt does. A fade; or A keeps the low tones and B the high ones; or A plays the beginning of the note and B goes on; or B sounds only while A is loud',
    hard='How hard you play moves Melt: to the right, hard notes lean to B and soft ones to A. To the left, the other way round',
    long='How long you hold a note moves Melt: the note turns into the other instrument while it lasts', after='How long Longer takes to arrive',
    gain='How loud the whole instrument is', swap='The two instruments change places, with their level, pan and octave')


def mains():
    """{type: (first, second)}, as native/app/devices/main_dials.inc says"""
    return {a: (b, c) for a, b, c in re.findall(r'inst\("(\w+)", "(\w*)", "(\w*)"', open(MAIN, encoding='utf-8').read())}


def norm(q, v):
    lo, hi, _, unit, log = (list(q['s']) + [0] * 5)[:5]
    v = min(max(v, min(lo, hi)), max(lo, hi))
    return (math.log(v / lo) / math.log(hi / lo) if log and lo > 0 and hi > 0 else (v - lo) / (hi - lo)) * 100


def place(cat, lists, dials, t, pid):
    """the settings of preset `pid` of instrument `t`, which dials the two main ones turn, and where those stand"""
    d = next(d for d in cat['inst'] if d['type'] == t)
    body = next(p['p'] for p in lists[t]['list'] if p['id'] == pid)
    known, m, at = {q['k']: q for q in d['p']}, [], []
    for k in dials[t]:
        q = known.get(k)
        lo, hi, start, _, log = (list(q['s']) + [0] * 5)[:5] if q else (0, 1, 0, '', 0)
        m.append({'k': k, 'lo': lo, 'hi': hi, 'log': 1 if log and lo > 0 and hi > 0 else 0})
        at.append(norm(q, body.get(k, start)) if q else 50)
    return {'preset': t, **body, 'kp' if t == 'kick' else 'ipk': pid}, m, at


def block(t, d, levels):
    cat, lists, dials = json.load(open(g5.CATALOG, encoding='utf-8')), json.load(open(g5.PRESETS, encoding='utf-8')), mains()
    start = {q['k']: q['s'][2] for q in d['p']}
    known, out = {q['k']: q for q in d['p']}, []
    for pid, name, group, a, b, v in d['presets']:
        p = {**start, 'way': 'fade', **v, 'gain': levels.get(t, {}).get(pid, 0) or 0}
        for k, x in p.items():
            assert k == 'way' and x in ('fade', 'split', 'start', 'open') or known[k]['s'][0] <= x <= known[k]['s'][1], (pid, k, x)
        for h, (ty, q) in (('a', a), ('b', b)):
            p[h], p[h + 'm'], at = place(cat, lists, dials, ty, q)
            p[h + '1'], p[h + '2'] = at
        out.append({'id': pid, 'name': name, 'g': group, 'p': p})
    assert len({p['id'] for p in out}) == len(out)
    j = lambda o: json.dumps(o, separators=(',', ':'), ensure_ascii=False)
    return '"%s":{"def":"%s","new":%s,"list":[\n%s\n]}' % (t, out[0]['id'], j(out[0]['p']), ',\n'.join(j(p) for p in out))


def manual():
    d = DEVICES['etrum']; order = {q['k']: q for q in d['p'] + d['sel']}
    names = {q['type']: q['name'] for q in json.load(open(g5.CATALOG, encoding='utf-8'))['inst']}
    def lines(keys):
        o = []
        for k in keys:
            q = order[k]
            if 's' in q:
                lo, hi, at, u = q['s'][:4]
                o.append('- **%s** (`%g to %g%s`, starts at `%g`): %s.' % (q['l'], lo, hi, '' if u == 'n' else ' ' + u, at, TIPS[k]))
            else:
                o.append('- **%s**%s: %s.' % (q['l'], ' (%s)' % ', '.join(b for _, b in q['o']) if len(q['o']) > 1 else '', TIPS[k]))
        return '\n'.join(o)
    return """# %s: a plain-language guide

%s holds **two whole instruments** and melts them into each other. Any of the app's own instruments can stand in A and in B, with all its dials. It is named after the metal of the first coins, gold and silver melted together.

## In a minute
1. **Click the name of A or B** in the picture and pick an instrument. The small line under the name is its preset: click it for another one.
2. **Hold a note and pull the point on the line at the bottom** from A to B. That is Melt.
3. **Open A** or **Open B** shows that instrument in a window, with its own picture and all its dials. What you change there is heard at once.
4. **Turn up Longer** and hold a note: it begins as one instrument and ends as the other.
5. **Turn up Harder** and play soft and hard: the instrument follows your hand.

## Melt
%s

## The two places
%s

B has the same dials. The two main dials of each instrument also stand on %s itself, under their own names, so that they can have automation lanes, modulators and a place on your controller. For any other dial, open the instrument.

%s

## Good to know
- Two instruments cost as much of the computer's power as two tracks. In the way **A begins, B goes on**, short notes use only A.
- Plug-ins, Sing Synth and %s itself cannot stand in a place.
- Slide on the pads and the modulators of a track reach the dials of %s, not the ones inside the places.

## Presets
%s.
""" % (NAME, NAME, lines(['melt', 'way', 'hard', 'long', 'after']), lines(['apin', 'apre', 'aopen', 'a1', 'a2', 'alev', 'apan', 'aoct']), NAME, lines(['swap', 'gain']), NAME, NAME,
        ', '.join('**%s** (%s: %s and %s)' % (n, g, names[a[0]], names[b[0]]) for _, n, g, a, b, _ in P))


def setup():
    g5.DEVICES, g5.FX, g5.LEVELS, g5.block = DEVICES, {}, os.path.join(HERE, 'creative_etrum_levels.json'), block
    g5.add_flock = lambda cat, text: text
    plain = g5.entry
    def entry(t, d):
        e = plain(t, d); keys = {q['k'] for q in e['p'] + e['sel']}; assert keys == set(TIPS), keys ^ set(TIPS)
        e['p'], e['sel'] = [dict(q, t=TIPS[q['k']]) for q in e['p']], [dict(q, t=TIPS[q['k']]) for q in e['sel']]
        return e
    g5.entry = entry


if __name__ == '__main__':
    setup()
    if '--check' not in sys.argv:
        open(os.path.join(HERE, '..', '..', 'docs', 'manual', NAME.lower() + '.md'), 'w', encoding='utf-8').write(manual())
    g5.main()
