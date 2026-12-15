# for: task CX-L2b (15 Dec 2026)
# A wider held-out check than listen2.py's single phrase: several phrases never trained on, on every training preset of the
# beam and Psy bass, scored for v1 (CX-L1), the CX-L2 models (a copy, CX_V2_OLD) and the current models/v2. Prints and writes
# refs/v2/heldout_report.json: mean distance at 24 kHz / 48 kHz (listen2.dist, -100 dBFS floor), and the level against the
# device (rms dB, model minus device).
#   CX_V2_OLD=/path/to/cxl2-models python3 heldout2.py PRESETS.json RENDER_BIN [phrases per preset]
import json, os, sys
import numpy as np
from common import LAB
import cortexfile
from features import train_features
from make_data import STARTER, phrase
from listen import render, play as play1, model as model1
from listen2 import dist, level, play2, perform, V2, V2_OLD


def main():
    presets = json.load(open(sys.argv[1])); binp = sys.argv[2]
    per = int(sys.argv[3]) if len(sys.argv) > 3 else 3
    from swift_f0 import SwiftF0
    sw = SwiftF0(threads=2)
    names = [s[0] for s in STARTER]
    secs = 5.0
    out = {}
    for inst, key, fname in (('beam', 'acen', 'proxima-beam'), ('psyb', 'psyb', 'psy-bass')):
        s = STARTER[names.index(inst)]; lo, hi = s[3]
        tempo = 145.0 if s[4] == 'roll' else 120.0
        models = {'v2': cortexfile.read(os.path.join(V2, fname + '.cortex')),
                  'v2_light': cortexfile.read(os.path.join(V2, fname + '-light.cortex'))}
        if V2_OLD:
            models['v2_cxl2'] = cortexfile.read(os.path.join(V2_OLD, fname + '.cortex'))
            models['v2_cxl2_light'] = cortexfile.read(os.path.join(V2_OLD, fname + '-light.cortex'))
        m1, h1, _ = model1(fname + '.cortex')
        rows = {k: [] for k in ['v1', 'v2_from_midi_performer'] + list(models)}
        lv = {k: [] for k in rows}
        for pk in s[2]:
            for j in range(per):
                notes = phrase(np.random.default_rng(5000 + 17 * j + len(pk)), lo, hi, s[4], secs, tempo)
                x = render(binp, key, presets[key][pk][1], notes, secs, tempo)
                X1, f01, _ = train_features(x, 48000, sw, notes)
                X2, f02, _ = train_features(x, 48000, sw, notes, sweeps=True)
                ys = {'v1': play1(m1, h1, X1.astype(np.float64), f01)}
                for k, (h, T) in models.items():
                    ys[k] = play2(h, T, X2.astype(np.float64), f02)
                Xm, f0m = perform(fname, notes, len(X2))
                ys['v2_from_midi_performer'] = play2(*models['v2'], Xm, f0m)
                for k, y in ys.items():
                    n = min(len(x), len(y))
                    rows[k].append(dist(x[:n], y[:n])); lv[k].append(level(x[:n], y[:n]))
                print(fname, pk, j, {k: rows[k][-1] for k in rows}, flush=True)
        out[fname] = {k: dict(dist=[round(float(np.mean([r[0] for r in v])), 2), round(float(np.mean([r[1] for r in v])), 2)],
                              level_db=round(float(np.mean(lv[k])), 1)) for k, v in rows.items()}
        out[fname]['phrases'] = len(s[2]) * per
    out['units'] = 'dist = [24 kHz, 48 kHz] mean held-out distance (lower is closer); level_db = model minus device (rms)'
    json.dump(out, open(os.path.join(LAB, 'refs', 'v2', 'heldout_report.json'), 'w'), indent=1)
    print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()
