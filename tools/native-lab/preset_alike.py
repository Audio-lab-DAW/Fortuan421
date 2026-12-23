#!/usr/bin/env python3
"""Which presets of an instrument are near copies of each other? Reads the rows of tools/native-lab/preset_alike.cpp.
  python3 tools/native-lab/preset_alike.py /tmp/alike.tsv [--near 3.0] [--json out.json]
Distance between two presets = the mean difference in dB over 24 bands x 16 pieces of time (0 = the same sound, a
louder copy included). Under `near` (3 dB) two presets are hard to tell apart in a mix. Per instrument it prints how many
presets have such a twin, the middle distance between all its presets, and the closest pairs."""
import json
import sys

import numpy as np


def main():
    path = sys.argv[1]
    near = float(sys.argv[sys.argv.index('--near') + 1]) if '--near' in sys.argv else 3.0
    out = sys.argv[sys.argv.index('--json') + 1] if '--json' in sys.argv else None
    by = {}
    for line in open(path, encoding='utf-8'):
        c = line.rstrip('\n').split('\t')
        key, pid, group, name, peak, ok = c[0], c[1], c[2], c[3], float(c[4]), c[5] == '1'
        by.setdefault(key, []).append((pid, group, name, peak, np.array(c[6:], dtype=np.float32) if ok else None))
    report = {}
    total = twins = 0
    print(f'{"instrument":10} {"presets":>7} {"silent":>6} {"with a twin":>11} {"middle dist":>11}   closest pairs')
    for key, rows in by.items():
        live = [r for r in rows if r[4] is not None]
        silent = [r[2] for r in rows if r[4] is None]
        n = len(live)
        if n < 2:
            print(f'{key:10} {len(rows):7d} {len(silent):6d}')
            report[key] = {'presets': len(rows), 'silent': silent}
            continue
        m = np.stack([r[4] for r in live])
        d = np.abs(m[:, None, :] - m[None, :, :]).mean(axis=2)
        np.fill_diagonal(d, np.inf)
        nearest = d.min(axis=1)
        has = int((nearest < near).sum())
        iu = np.triu_indices(n, 1)
        mid = float(np.median(d[iu]))
        order = np.argsort(d[iu])[:8]
        pairs = [(float(d[iu][o]), live[iu[0][o]][2], live[iu[1][o]][2]) for o in order]
        total += n
        twins += has
        print(f'{key:10} {len(rows):7d} {len(silent):6d} {has:11d} {mid:11.1f}   ' +
              '; '.join(f'{a} = {b} ({v:.1f})' for v, a, b in pairs[:3] if v < near))
        report[key] = {'presets': len(rows), 'silent': silent, 'twins': has, 'middle': round(mid, 2),
                       'pairs': [[round(v, 2), a, b] for v, a, b in pairs],
                       'nearest': {live[i][2]: round(float(nearest[i]), 2) for i in range(n)}}
    print(f'\n{twins} of {total} presets have a twin closer than {near} dB')
    if out:
        json.dump(report, open(out, 'w'), indent=1)


if __name__ == '__main__':
    main()
