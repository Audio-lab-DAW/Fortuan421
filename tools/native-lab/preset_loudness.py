#!/usr/bin/env python3
"""Makes the instruments' presets about equally loud (24 Dec 2026): before, a held chord of one instrument's presets was
12 dB louder than another's, and the louder sound always seems the better one.
A preset's level is changed only through the instrument's own level control (Gain, Level or Volume); nothing else of it
moves. Songs keep their own numbers, so a saved song sounds as it did.

  preset_loudness.py --apply                 sets the levels of preset_levels.json in native/app/devices/inst_presets.json.
                                             A preset whose level is not the old one of the table any more is left alone.
                                             inst_presets.json conflicts between branches: take the other side's file, run this.
  preset_loudness.py --work-out PROGRAM      measures every preset with preset_loudness.cpp's program, works the levels out
                                             in a few passes and writes preset_levels.json (about 3 minutes on 4 cores)
  preset_loudness.py --measure PROGRAM       says how loud the presets are now, per instrument

The aim is TARGET (LUFS, BS.1770) on a phrase that fits the sound: a bass line, held chords for pads, one long note for
effects, and a line of sixteenths with a chord for the rest. No preset's phrase or full chord may pass its peak limit, so
sounds that are all attack stay a little quieter. Drums, the piano (Ilja chose its sound) and instruments whose presets
carry no level of their own (Grid, Small-speaker bass, Drum kit) are left alone, and so are Quasar's kicks."""
import collections
import json
import math
import os
import re
import statistics
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

from preset_casts import filled

HERE = os.path.dirname(os.path.abspath(__file__))
PRESETS = os.path.join(HERE, '..', '..', 'native', 'app', 'devices', 'inst_presets.json')
CATALOG = os.path.join(HERE, '..', '..', 'native', 'app', 'devices', 'catalog.json')
TABLE = os.path.join(HERE, 'preset_levels.json')
TARGET, PEAK, LEAST = -18.0, -0.5, 1.0     # LUFS, dB, dB: a change under LEAST is not made
CHORD, PEAK_ROOM = 7.0, 1.0                # a full chord is this much louder than a line; a phrase's peak stays this much lower
LINEAR = {t: 'gain' for t in 'saw square sub bass reese pad strings pluck keys acid plant perc sampler wtab growl emit vgrain vfm fm6 orb'.split()}
LINEAR['venom'] = 'vol'
IN_DB = {'psyb': 'lv', 'acen': 'level', 'quasar': 'level', 'rmat': 'lv', 'fila': 'lv', 'mlth': 'gain', 'latt': 'gain', 'topo': 'gain'}
KEY = {**LINEAR, **IN_DB}
STEP = 60 / 145 / 4


def kind(t, group):
    if group in ('Pad', 'Strings', 'Texture', 'Organ', 'Brass'):
        return 'pad'
    if group in ('FX', 'Risers', 'Impacts', 'Strange effects', 'Risers and drops', 'Zaps and lasers'):
        return 'fx'
    if t in ('sub', 'bass', 'reese', 'psyb', 'acid', 'growl') or 'bass' in group.lower():
        return 'bass'
    return 'play'


def phrase(k):
    if k == 'bass':
        return 4.4, [(b * 2 * STEP, 1.4 * STEP, 36 if b % 8 < 6 else 39, .85) for b in range(20)]
    if k == 'pad':
        return 4.6, [(0, 2.6, n, .8) for n in (48, 60, 64, 67)] + [(2.8, 1.4, n, .8) for n in (45, 57, 60, 64)]
    if k == 'fx':
        return 4.4, [(0, 2.5, 60, .9)]
    line = [0, 7, 12, 16, 12, 7, 4, 7]
    return 4.6, [(i * STEP, .8 * STEP, 60 + line[i % 8] - (0 if i < 16 else 3), (.95, .7, .8, .7)[i % 4]) for i in range(24)] + [(2.7, .8, n, .85) for n in (48, 60, 64, 67)]


def measure(program, lists):
    """{(type, id): (LUFS, highest peak)}; lists: {type: [preset, ...]}. Beside its phrase each sound plays held notes, one for a
    bass and a chord at full velocity for the rest: a slow sound isn't called quiet for having no time in a fast line."""
    def run(job):
        t, part = job
        path = os.path.join('/tmp', 'preset_loudness_%d_%s_%d.json' % (os.getpid(), t, id(part)))
        with open(path, 'w') as f:
            json.dump({t: {'list': [{'id': p['id'], 'p': filled(t, p['p'])} for p in part]}}, f)
        lines = []
        for p in part:
            secs, notes = phrase(kind(t, p.get('g') or ''))
            held = (2.6, [(0, 2.4, 36, .85)]) if kind(t, p.get('g') or '') == 'bass' else (1.6, [(0, 1.4, n, 1) for n in (48, 55, 60, 64)])
            for s, ns in ((secs, notes), held):
                lines.append('%s %s %.2f %d ' % (t, p['id'], s, len(ns)) + ' '.join('%.5f %.5f %d %.2f' % n for n in ns))
        out = subprocess.run([program, path], input='\n'.join(lines) + '\n', capture_output=True, text=True, check=True).stdout.split('\n')
        os.remove(path)
        rows = [r.split('\t') for r in out if r]
        less = {p['id']: 0 if kind(t, p.get('g') or '') == 'bass' else CHORD for p in part}
        return {(t, a[1]): (max(float(a[2]), float(b[2]) - less[a[1]]), max(float(a[4]) + PEAK_ROOM, float(b[4]))) for a, b in zip(rows[::2], rows[1::2])}
    jobs = [(t, l[i:i + 24]) for t, l in lists.items() for i in range(0, len(l), 24)]
    result = {}
    with ThreadPoolExecutor(os.cpu_count() or 2) as ex:
        for r in ex.map(run, jobs):
            result.update(r)
    return result


def ranges():
    cat = {d['type']: {q['k']: q['s'] for q in d['p'] if isinstance(q.get('s'), list)} for d in json.load(open(CATALOG, encoding='utf-8'))['inst']}
    return {t: (cat.get(t, {}).get(k) or [0, 1])[:2] for t, k in KEY.items()}


def levels(text):
    return {t: [p for p in v['list'] if isinstance(p['p'].get(KEY[t]), (int, float)) and p.get('g') != 'Kicks'] for t, v in json.loads(text).items() if t in KEY}


def work_out(program):
    text = open(PRESETS, encoding='utf-8').read()
    lists, rng = levels(text), ranges()
    old = {(t, p['id']): p['p'][KEY[t]] for t, l in lists.items() for p in l}
    todo = lists
    for _ in range(4):     # an instrument with a limiter or drive behind its level doesn't follow at once
        m, again = measure(program, todo), collections.defaultdict(list)
        for t, l in todo.items():
            lo, hi = rng[t]
            for p in l:
                loud, peak = m[(t, p['id'])]
                if loud < -65:
                    continue
                move = min(TARGET - loud, PEAK - peak)
                was = p['p'][KEY[t]]
                v = was + move if t in IN_DB else was * 10 ** (move / 20)
                p['p'][KEY[t]] = v = min(hi, max(lo if t in IN_DB else .01, v))
                if abs(move) > .3 and v != was:
                    again[t].append(p)
        todo = again
    table = collections.OrderedDict()
    for t, l in lists.items():
        for p in l:
            a, b = old[(t, p['id'])], p['p'][KEY[t]]
            b = round(b, 1) if t in IN_DB else float('%.3g' % b)
            change = b - a if t in IN_DB else 99 if a <= 0 else 20 * math.log10(b / a)
            if abs(change) >= LEAST:
                table.setdefault(t, {})[p['id']] = [a, b]
    with open(TABLE, 'w', encoding='utf-8') as f:
        f.write('{\n' + ',\n'.join('"%s": %s' % (t, json.dumps(r, separators=(',', ':'))) for t, r in table.items()) + '\n}\n')
    print('levels for', sum(map(len, table.values())), 'of', len(old), 'presets written to', os.path.normpath(TABLE))


def apply():
    table = json.load(open(TABLE, encoding='utf-8'))
    text = open(PRESETS, encoding='utf-8').read()
    start = {t: v.get('def') or 'def' for t, v in json.loads(text).items()}      # a new instrument starts as this preset ("new")
    lines, t, done, other = text.split('\n'), None, 0, []
    num = lambda v: str(int(v)) if v == int(v) else repr(v)
    for i, l in enumerate(lines):
        m = re.match(r'"(\w+)":\{', l)
        t = m.group(1) if m else t
        m = re.match(r'\{"id":"([^"]+)"', l)
        name = m.group(1) if m else start.get(t) if '"new":{' in l else None
        row = table.get(t, {}).get(name)
        if not row:
            continue
        part = re.compile(r'("%s":)(-?[0-9.eE+-]+)(?=[,}])' % KEY[t])
        found = part.findall(l)
        values = {float(v) for _, v in found}      # Quasar's presets with a second state to morph to carry the level twice
        if values != {float(row[0])}:
            if values != {float(row[1])}:
                other.append(t + '.' + name + ('' if m else ' (new)'))
            continue
        lines[i] = part.sub(lambda q: q.group(1) + num(row[1]), l)
        done += bool(m)
    text = '\n'.join(lines)
    json.loads(text)
    with open(PRESETS, 'w', encoding='utf-8') as f:
        f.write(text)
    print('set the level of', done, 'presets;', len(other), 'have another level than the table knows and stay as they are', ' '.join(other[:12]))


def report(program):
    lists = levels(open(PRESETS, encoding='utf-8').read())
    m = measure(program, lists)
    for t, l in lists.items():
        v = sorted(m[(t, p['id'])][0] for p in l)
        print('%-8s %3d presets  LUFS: quietest tenth %6.1f  middle %6.1f  loudest tenth %6.1f   highest peak %5.1f dB' % (
            t, len(v), v[len(v) // 10], statistics.median(v), v[-1 - len(v) // 10], max(m[(t, p['id'])][1] for p in l)))
    every = sorted(x[0] for x in m.values())
    print('all %d presets: middle %.1f, four fifths of them between %.1f and %.1f' % (len(every), statistics.median(every), every[len(every) // 10], every[-1 - len(every) // 10]))


if __name__ == '__main__':
    if sys.argv[1:2] == ['--apply']:
        apply()
    elif sys.argv[1:2] == ['--work-out'] and len(sys.argv) == 3:
        work_out(sys.argv[2])
    elif sys.argv[1:2] == ['--measure'] and len(sys.argv) == 3:
        report(sys.argv[2])
    else:
        sys.exit(__doc__)
