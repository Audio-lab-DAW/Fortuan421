#!/usr/bin/env python3
"""Task CPR (Ilja, 11 Dec 2026): the ratchet for docs/perf/cpu-rules.md.
Counts the costly building blocks in index.html and fails (exit 1) when one grew past tools/perf/cpu_rules_baseline.json.

  python3 tools/perf/cpu_rules_check.py                      check (before every push)
  python3 tools/perf/cpu_rules_check.py --accept "PR 290: why"   move the baseline to today's counts and log the reason

A growth means: a feature brought its own loop, timer, canvas, light, read or layer. Join the shared engine instead
(docs/perf/cpu-rules.md, table 1); accept only when it is truly needed, with the reason. Plain text counts, no browser."""
import sys, os, json, argparse, datetime
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
BASE = os.path.join(HERE, 'cpu_rules_baseline.json')
PATTERNS = {
    'setInterval': ['setInterval('],
    'requestAnimationFrame': ['requestAnimationFrame('],
    'new canvas': ["createElement('canvas')", 'createElement("canvas")', 'new OffscreenCanvas('],
    'MutationObserver': ['new MutationObserver'],
    'ResizeObserver': ['new ResizeObserver'],
    'getComputedStyle': ['getComputedStyle('],
    'getBoundingClientRect': ['getBoundingClientRect('],
    'box-shadow': ['box-shadow', 'boxShadow'],
    'blur filter': ['filter:blur', 'filter: blur'],
    'backdrop-filter': ['backdrop-filter', 'backdropFilter'],
    'mask-image': ['mask-image', 'maskImage'],
    'will-change': ['will-change', 'willChange'],
    'canvas shadowBlur': ['shadowBlur'],
    'OfflineAudioContext': ['new OfflineAudioContext'],
    'pixel read-back': ['getImageData('],
    'pixel upload': ['putImageData('],
}

def counts(path):
    src = open(path, encoding='utf-8').read()
    return {k: sum(src.count(p) for p in v) for k, v in PATTERNS.items()}

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--index', default=os.path.join(ROOT, 'index.html'))
    ap.add_argument('--accept', metavar='REASON', help='write today\'s counts as the new baseline, with the reason')
    a = ap.parse_args()
    now = counts(a.index)
    base = json.load(open(BASE)) if os.path.exists(BASE) else {'counts': {}, 'log': []}
    old = base.get('counts', {})
    if a.accept:
        diff = {k: now[k] - old.get(k, 0) for k in now if now[k] != old.get(k, 0)}
        base['counts'] = now
        base.setdefault('log', []).append({'when': datetime.date.today().isoformat(), 'why': a.accept, 'diff': diff})
        base['log'] = base['log'][-40:]
        json.dump(base, open(BASE, 'w'), indent=1); open(BASE, 'a').write('\n')
        print('CPU rules: baseline moved', diff or '(no change)'); return 0
    grew = [(k, old.get(k, 0), now[k]) for k in now if now[k] > old.get(k, 0)]
    for k, o, n in grew:
        print(f'CPU RULES FAIL {k}: {o} -> {n} (+{n - o}). Join the shared engine (docs/perf/cpu-rules.md) or --accept "why".')
    dropped = [k for k in now if now[k] < old.get(k, 0)]
    if dropped: print('CPU rules: fewer', ', '.join(f'{k} {old[k]}->{now[k]}' for k in dropped), '(good; --accept to lock it in)')
    if not grew: print('CPU rules: ok')
    return 1 if grew else 0

if __name__ == '__main__': sys.exit(main())
