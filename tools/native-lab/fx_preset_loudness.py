#!/usr/bin/env python3
"""Sets right the effect presets that load far too loud or nearly silent (24 Dec 2026). A new Saturator was 16 dB louder than
the sound that went in: a track jumped when it was added, and the louder preset always seems the better one.
A preset's level is changed only through the effect's own output control; nothing else of it moves. Songs keep their own
numbers, so a saved song sounds as it did.

  fx_preset_loudness.py --apply               sets the levels of fx_preset_levels.json in native/app/devices/catalog.json. A
                                              preset whose level is not the old one of the table any more is left alone.
                                              catalog.json conflicts between branches: take the other side's file, run
                                              fx_controls_more.py, fx_presets_more.py, inst_controls_more.py, then this.
  fx_preset_loudness.py --work-out PROGRAM    measures the presets with fx_preset_loudness.cpp's program, works the levels
                                              out and writes fx_preset_levels.json
  fx_preset_loudness.py --measure PROGRAM     says how loud every effect's presets are now, against the sound that goes in

Loud: the middle one of three sounds (drums, chords, a lead) comes out more than MOST dB louder; it comes down to AIM. Quiet:
only the presets named in QUIET, because a narrow filter, a gate or a chop is meant to take most of the sound away. The Limiter,
the Clipper, the Compressors and Utility are left alone: to be louder is what they are for."""
import json
import os
import statistics
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
CATALOG = os.path.join(HERE, '..', '..', 'native', 'app', 'devices', 'catalog.json')
TABLE = os.path.join(HERE, 'fx_preset_levels.json')
MOST, AIM = 2.5, 1.5
KEY = {**{t: 'out' for t in 'sat drive afilt filter2 ott hall clouds vocoder crush'.split()}, 'snps': 'level', 'rmat': 'lv', 'fila': 'lv', 'latt': 'gain'}
QUIET = {'clouds': {'m-freeze-low': -3.5, 'm-freeze-high': -3.5}, 'filter2': {'msbp': -3.5}, 'snps': {'Calm drums': -4, 'calmdrums': -4}}


def effects():
    text = open(CATALOG, encoding='utf-8').read()
    return json.loads(text)


def rows(cat, types):
    return {d['type']: d for d in cat['fx'] if d['type'] in types}


def measure(program, lists):
    """{(type, id): (the change in dB: the middle of the three sounds, the highest peak)}"""
    def run(job):
        t, part = job
        path = '/tmp/fx_preset_loudness_%d_%s_%d.json' % (os.getpid(), t, id(part))
        with open(path, 'w') as f:
            json.dump([{'id': i, 'p': {**v, 'kv': 1, 'sd': 1}} for i, v in part], f)      # kv, sd: a new device, as the app marks it
        out = subprocess.run([program, t, path], capture_output=True, text=True, check=True).stdout
        os.remove(path)
        got = [r.split('\t') for r in out.split('\n') if r]
        return {(t, r[0]): (statistics.median(float(x) for x in r[1::2]), max(float(x) for x in r[2::2])) for r in got}
    jobs = [(t, l[i:i + 6]) for t, l in lists.items() for i in range(0, len(l), 6)]
    result = {}
    with ThreadPoolExecutor(os.cpu_count() or 2) as ex:
        for r in ex.map(run, jobs):
            result.update(r)
    return result


def work_out(program):
    defs = rows(effects(), KEY)
    level = {(t, p['id']): (p['v'].get(KEY[t], 0), p['v']) for t, d in defs.items() for p in d['presets']}
    span = {t: next(q['s'][:2] for q in d['p'] if q['k'] == KEY[t]) for t, d in defs.items()}
    old = {k: v[0] for k, v in level.items()}
    todo, goal = list(level), {}
    for turn in range(7):       # a level in front of a limiter doesn't follow at once
        lists = {}
        for t, i in todo:
            lists.setdefault(t, []).append((i, level[(t, i)][1]))
        found, todo = measure(program, lists), []
        for (t, i), (change, _) in found.items():
            if turn == 0:
                want = QUIET.get(t, {}).get(i)
                if change > MOST:
                    goal[(t, i)] = AIM
                elif want is not None and change < want - 1:
                    goal[(t, i)] = want
            if (t, i) not in goal or abs(goal[(t, i)] - change) < .3:
                continue
            v = level[(t, i)][1]
            now = min(span[t][1], max(span[t][0], v.get(KEY[t], 0) + goal[(t, i)] - change))
            if now != v.get(KEY[t], 0):
                v[KEY[t]] = now
                todo.append((t, i))
    table = {}
    for (t, i) in goal:
        a, b = old[(t, i)], round(level[(t, i)][1][KEY[t]], 1)
        if abs(b - a) >= 1:
            table.setdefault(t, {})[i] = [a, b]
    with open(TABLE, 'w', encoding='utf-8') as f:
        f.write('{\n' + ',\n'.join('"%s": %s' % (t, json.dumps(r, separators=(',', ':'), ensure_ascii=False)) for t, r in table.items()) + '\n}\n')
    print('levels for', sum(map(len, table.values())), 'of', len(old), 'presets written to', os.path.normpath(TABLE))


def apply():
    text = open(CATALOG, encoding='utf-8').read()
    cat, table, done, other = json.loads(text), json.load(open(TABLE, encoding='utf-8')), 0, []
    filled = 0
    assert json.dumps(cat, separators=(',', ':'), ensure_ascii=False) == text, 'catalog.json is not in its plain one-line form'
    for t, d in rows(cat, table).items():
        for p in d['presets']:
            if KEY[t] not in p['v']:
                p['v'][KEY[t]] = 0        # or it would keep the level of the preset that was loaded before it
                filled += 1
            if p['id'] not in table[t]:
                continue
            was, now = table[t][p['id']]
            if p['v'][KEY[t]] == was:
                p['v'][KEY[t]] = now
                done += 1
            elif p['v'][KEY[t]] != now:
                other.append(t + '.' + p['id'])
    if done or filled:
        open(CATALOG, 'w', encoding='utf-8').write(json.dumps(cat, separators=(',', ':'), ensure_ascii=False))
    print('set the level of', done, 'presets;', len(other), 'have another level than the table knows and stay as they are', ' '.join(other[:12]))


def report(program):
    cat = effects()
    skip = {'eq', 'cortex', 'sdly', 'vst3'}      # their presets are lists the program doesn't know, or files
    lists = {d['type']: [(p['id'], p['v']) for p in d['presets']] for d in cat['fx'] if not d.get('midi') and d['presets'] and d['type'] not in skip}
    found = measure(program, lists)
    for t, l in sorted(lists.items(), key=lambda x: -statistics.median(found[(x[0], i)][0] for i, _ in x[1])):
        v = sorted((found[(t, i)][0], i) for i, _ in l)
        print('%-8s %3d presets  quietest %6.1f %-24s middle %5.1f  loudest %5.1f %s' % (t, len(v), v[0][0], v[0][1][:24], statistics.median(x for x, _ in v), *v[-1]))


if __name__ == '__main__':
    if sys.argv[1:2] == ['--apply']:
        apply()
    elif sys.argv[1:2] == ['--work-out'] and len(sys.argv) == 3:
        work_out(sys.argv[2])
    elif sys.argv[1:2] == ['--measure'] and len(sys.argv) == 3:
        report(sys.argv[2])
    else:
        sys.exit(__doc__)
