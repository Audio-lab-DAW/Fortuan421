#!/usr/bin/env python3
"""New presets that sound unlike the ones an instrument already has (Ilja, 22 Dec 2026: "a lot of the presets sound alike").
For a simple synth (its sound = a few dials) this tries many random settings, plays each with tools/native-lab/preset_alike
(the same listening as the likeness check), and keeps the ones farthest from every existing preset and from each other.
No existing preset is touched: the new ones are appended in their own group.
  python3 tools/native-lab/preset_spread.py /tmp/preset_alike native/app/devices/catalog.json native/app/devices/inst_presets.json \
      --add 8 --tries 400 --far 5.0 saw square sub ...
A new preset's level dial is set so its peak is the middle peak of the instrument's existing presets."""
import json
import math
import random
import subprocess
import sys
import tempfile

import numpy as np

WAVE = {'sine': 'Sine', 'triangle': 'Triangle', 'sawtooth': 'Saw', 'square': 'Square'}


def name_of(p):
    tone = 'Whistling' if p['res'] > 8 else 'Deep' if p['cutoff'] < 400 else 'Muffled' if p['cutoff'] < 1200 else \
        'Warm' if p['cutoff'] < 4000 else 'Bright'
    if p['a'] > 0.25:
        env = 'swell'
    elif p['s'] < 0.15:
        env = 'blip' if p['d'] < 0.12 else 'pluck' if p['d'] < 0.5 else 'fall'
    else:
        env = 'drift' if p['r'] > 1.2 else 'hold'
    wide = 'wide ' if p['det'] > 20 else ''
    return f"{tone} {wide}{WAVE[p['wave']].lower()} {env}"


def rows(tool, presets, key):
    with tempfile.NamedTemporaryFile('w', suffix='.json', delete=False) as f:
        json.dump({key: presets}, f)
    out = subprocess.run([tool, f.name, key], capture_output=True, text=True, check=True).stdout
    got = {}
    for line in out.splitlines():
        c = line.split('\t')
        if c[5] == '1':
            got[c[1]] = (float(c[4]), np.array(c[6:], dtype=np.float32))
    return got


def main():
    a = sys.argv[1:]
    def opt(n, d):
        if n in a:
            i = a.index(n); v = a[i + 1]; del a[i:i + 2]; return type(d)(v)
        return d
    add, tries, far = opt('--add', 8), opt('--tries', 400), opt('--far', 5.0)
    tool, cat_path, pre_path, keys = a[0], a[1], a[2], a[3:]
    cat = {d['type']: d for d in json.load(open(cat_path))['inst']}
    allp = json.load(open(pre_path))
    rnd = random.Random(421)
    lines = open(pre_path, encoding='utf-8').read().rstrip('\n').split('\n')
    for key in keys:
        d, have = cat[key], allp[key]
        rng = {q['k']: q['s'] for q in d['p']}
        old = rows(tool, have, key)
        peak = float(np.median([v[0] for v in old.values()]))
        cands = []
        for i in range(tries):
            p = {'wave': rnd.choice(list(WAVE))}
            for k, (lo, hi, _, _, log) in rng.items():
                if k == 'gain':
                    continue
                lo2, hi2 = lo, hi
                if k == 'a': hi2 = 1.2
                if k == 'cutoff': lo2 = 120
                if k == 'res': hi2 = 14
                if k == 'd': lo2 = 0.03
                v = math.exp(rnd.uniform(math.log(lo2), math.log(hi2))) if log else rnd.uniform(lo2, hi2)
                v = float(f'{v:.3g}')
                p[k] = int(v) if v == int(v) else v
            p['gain'] = 0.3
            cands.append({'id': f't{i}', 'name': f't{i}', 'g': 'x', 'p': p})
        got = rows(tool, {'def': '', 'new': have['new'], 'list': cands}, key)
        pool = [(c, *got[c['id']]) for c in cands if c['id'] in got and got[c['id']][0] > -40]
        base = [v[1] for v in old.values()]
        names = {x['name'] for x in have['list']}
        picked, fresh, kinds = [], [], {}
        while len(picked) < add and pool:
            ref = np.stack(base)
            dist = [float(np.abs(ref - r[2]).mean(axis=1).min()) for r in pool]
            j = int(np.argmax(dist))
            c, pk, row = pool.pop(j)
            if dist[j] < far:
                break
            nm = name_of(c['p'])
            if nm in names:
                continue
            names.add(nm)
            g = min(1.0, 0.3 * 10 ** ((peak - pk) / 20))
            c['p']['gain'] = float(f'{g:.3g}')
            env, wave = nm.split()[-1], c['p']['wave']
            if kinds.get(env, 0) >= 2 or kinds.get(wave, 0) >= 3:  # not eight slow swells: at most two of a kind
                continue
            kinds[env] = kinds.get(env, 0) + 1
            kinds[wave] = kinds.get(wave, 0) + 1
            n = len([x for x in have['list'] if x['id'].startswith('far')]) + 1
            group = {'swell': 'Pad', 'drift': 'Pad', 'pluck': 'Pluck', 'blip': 'Pluck', 'fall': 'Stab'}.get(env, 'Bass' if c['p']['cutoff'] < 400 else 'Lead')
            new = {'id': f'far{n}', 'name': nm[0] + nm[1:], 'g': group, 'p': c['p']}
            have['list'].append(new)
            fresh.append(new)
            base.append(row)
            picked.append((nm, dist[j]))
        print(key, len(old), 'presets, added', len(picked), ':', '; '.join(f'{n} ({v:.1f} dB away)' for n, v in picked))
        if fresh:  # the file keeps its form: one preset per line, the new ones after the instrument's last
            at = next(i for i, l in enumerate(lines) if l.startswith(f'"{key}":{{'))
            end = next(i for i in range(at, len(lines)) if lines[i].endswith(']},') or lines[i].endswith(']}'))
            tail = ']},' if lines[end].endswith(']},') else ']}'
            lines[end] = lines[end][:-len(tail)] + ','
            new_lines = [json.dumps(x, ensure_ascii=False, separators=(',', ':')) + ',' for x in fresh]
            new_lines[-1] = new_lines[-1][:-1] + tail
            lines[end + 1:end + 1] = new_lines
    open(pre_path, 'w', encoding='utf-8').write('\n'.join(lines) + '\n')


if __name__ == '__main__':
    main()
