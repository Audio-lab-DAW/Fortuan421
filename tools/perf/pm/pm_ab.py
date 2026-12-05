#!/usr/bin/env python3
"""Task PM: before/after of named per-frame functions, in ms a SECOND (does not depend on the fps the cloud reaches).
Interleaves OLD and NEW, rounds x sizes, through tools/perf/frame_budget.measure(); prints per name the mean ms/s
playing and idle, plus style/paint and scripts ms/s. python3 tools/perf/pm/pm_ab.py OLD.html NEW.html --names lfMvTick
[--sizes 4k,gate] [--rounds 3] [--secs 6]"""
import sys, os, argparse, json, statistics as stt
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright
ap = argparse.ArgumentParser(); ap.add_argument('old'); ap.add_argument('new'); ap.add_argument('--names', default='lfMvTick')
ap.add_argument('--sizes', default='4k,gate'); ap.add_argument('--rounds', type=int, default=3); ap.add_argument('--secs', type=float, default=6)
ap.add_argument('--idle-wait', type=float, default=4.5, help='seconds between stop and the idle measurement (the harness: 4.5)')
ap.add_argument('--areas', default='meters and scopes,devices panel,mixer,glass,other')
a = ap.parse_args(); names = a.names.split(','); areas = a.areas.split(',')
ns = argparse.Namespace(gpu=False, headed=False, uncapped=False, auto_mode=False, no_mixer=False, no_devices=False, bars=16, beat=16, glass=None, secs=a.secs, report=False)
if a.idle_wait != 4.5:   # the harness's measure() with a longer wait before the idle phase (things that settle after some seconds)
    import inspect
    src = inspect.getsource(fb.measure).replace('pg.wait_for_timeout(4500)', 'pg.wait_for_timeout(%d)' % int(a.idle_wait * 1000))
    exec(compile(src, 'measure', 'exec'), fb.__dict__)
R = {}
def add(k, v): R.setdefault(k, []).append(v)
with sync_playwright() as pw:
    for r in range(a.rounds):
        for size in a.sizes.split(','):
            for tag, f in (('old', a.old), ('new', a.new)) if r % 2 == 0 else (('new', a.new), ('old', a.old)):
                o = fb.measure(pw, f, size, ns)
                for ph in ('playing', 'idle'):
                    p = o[ph]; fps = p.get('fps', 0)
                    for nm in names: add((size, ph, nm, tag), p.get('other', {}).get(nm, 0) * fps)
                    for ar in areas: add((size, ph, 'area:' + ar, tag), p.get('areasPerSec', {}).get(ar, 0))
                    add((size, ph, 'stylePaint', tag), p['stylePaint']['avg'] * fps); add((size, ph, 'scripts', tag), p['scripts']['avg'] * fps)
                    add((size, ph, 'fps', tag), fps)
                if o.get('errors'): print('page errors', tag, o['errors'][:3])
                print('round', r, size, tag, 'done', flush=True)
keys = sorted({k[:3] for k in R})
print('%-6s %-8s %-26s %10s %10s %7s' % ('size', 'phase', 'ms a second', 'old', 'new', 'change'))
for k in keys:
    o = stt.mean(R.get(k + ('old',), [0])); n = stt.mean(R.get(k + ('new',), [0]))
    print('%-6s %-8s %-26s %10.2f %10.2f %6.0f%%' % (k[0], k[1], k[2], o, n, (n - o) / o * 100 if o else 0))
json.dump({'|'.join(k): v for k, v in R.items()}, open(os.path.join(HERE, 'last_ab.json'), 'w'))
