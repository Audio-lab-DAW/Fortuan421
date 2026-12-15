# for: task CX-L1 (15 Dec 2026), CX-L2 (48 kHz audio, sweep labels)
# Training audio for the starter set v1, rendered by 421Thalamus's own instruments (render_dev.cpp), then labelled.
#   python3 make_data.py PRESETS.json RENDER_BIN [minutes_per_instrument]
# PRESETS.json: tools/native-lab/api_inst_presets_dump.js output (the page's presets, applied as instApply does).
# Writes $CX_WORK/data/<inst>.npz: audio (24 kHz float32), inputs (frames x 5), f0 (Hz), loud (dB), and the wav renders.
import json, os, subprocess, sys
import numpy as np
from common import WORK, TRAIN_SR, FEAT_SR, resample, write_wav
from features import train_features

# the starter set v1 (docs/cortex-plan.md section 3): instrument id -> (device key, presets, MIDI range, phrase style)
STARTER = [
    ('beam',   'acen',   ['cleanzap', 'hollowlaser', 'vowelzap'], (48, 84), 'zap'),
    ('talk',   'acen',   ['firstcontact', 'pulsetalker'],        (45, 72), 'lead'),
    ('drone',  'quasar', ['clustermoan', 'perseusbflat'],         (36, 67), 'long'),
    ('swell',  'quasar', ['accretionpad', 'extremalbell'],        (40, 72), 'long'),
    ('saw',    'venom',  ['l_super', 'l_reese', 'l_scream', 'l_pwm'], (48, 84), 'lead'),
    ('psyb',   'psyb',   ['fo145', 'fract', 'goa', 'dark', 'prog', 'fosub'], (28, 52), 'roll'),
]
SCALE = [0, 2, 3, 5, 7, 8, 10]   # natural minor: phrases move in a scale like a player would
SWEEPS = os.environ.get('CX_LABELS', 'v2') == 'v2'   # CX-L2 labels (Studio tracker where SwiftF0 is unsure)


def phrase(rng, lo, hi, style, seconds, tempo):
    """monophonic notes [start, len, midi, velocity], never overlapping"""
    notes, t = [], 0.25
    root = int(rng.integers(lo, hi - 7))
    deg = 0
    while t < seconds - 1.0:
        if style == 'roll':     # 16th rolls with the kick gap (K-B-B-B), sometimes long notes
            step = 60.0 / tempo / 4
            if rng.random() < 0.8:
                for i in range(16):
                    if i % 4:
                        notes.append([t + i * step, step * rng.uniform(0.5, 0.95), root + (12 if rng.random() < 0.1 else 0), float(rng.uniform(0.6, 1.0))])
                t += 16 * step
            else:
                ln = rng.uniform(0.4, 1.6)
                notes.append([t, ln, root + int(rng.choice([0, 5, 7, 12])), float(rng.uniform(0.4, 1.0))]); t += ln + rng.uniform(0.02, 0.3)
            if rng.random() < 0.3:
                root = int(np.clip(root + rng.choice([-5, -2, 2, 3, 5]), lo, hi - 12))
            continue
        deg = int(np.clip(deg + rng.choice([-2, -1, -1, 0, 1, 1, 2, 3, -3]), -7, 14))
        p = root + 12 * (deg // 7) + SCALE[deg % 7]
        p = int(np.clip(p, lo, hi))
        if style == 'zap':
            ln = rng.uniform(0.08, 0.5); gap = rng.uniform(0.02, 0.35)
        elif style == 'long':
            ln = rng.uniform(0.8, 3.0); gap = rng.uniform(0.05, 0.6)
        else:
            ln = rng.choice([rng.uniform(0.1, 0.3), rng.uniform(0.3, 0.8), rng.uniform(0.8, 2.0)]); gap = rng.uniform(0.005, 0.25)
        notes.append([t, float(ln), p, float(rng.uniform(0.25, 1.0))])
        t += ln + gap
    return notes


def main():
    presets = json.load(open(sys.argv[1]))
    binp = sys.argv[2]
    minutes = float(sys.argv[3]) if len(sys.argv) > 3 else 4.0
    from swift_f0 import SwiftF0
    sw = SwiftF0(threads=2)
    os.makedirs(os.path.join(WORK, 'data'), exist_ok=True)
    os.makedirs(os.path.join(WORK, 'render'), exist_ok=True)
    used = {}
    for iid, (name, key, pks, (lo, hi), style) in enumerate(STARTER):
        rng = np.random.default_rng(1000 + iid)
        per = minutes * 60.0 / len(pks)
        A, A48, X, F0, LD = [], [], [], [], []
        for pk in pks:
            inst = presets[key][pk][1]
            used.setdefault(key, {})[pk] = presets[key][pk]
            tempo = 145.0 if style == 'roll' else 120.0
            notes = phrase(rng, lo, hi, style, per, tempo)
            job = dict(key=key, inst=inst, sr=48000, seconds=per, tempo=tempo, notes=notes)
            jp = os.path.join(WORK, 'render', '%s_%s.json' % (name, pk)); rp = jp[:-5] + '.f32'
            json.dump(job, open(jp, 'w'))
            subprocess.run([binp, jp, rp], check=True, stdout=subprocess.DEVNULL)
            x = np.fromfile(rp, '<f4').astype(np.float64)
            pk_db = 20 * np.log10(np.abs(x).max() + 1e-12)
            if np.abs(x).max() > 0.99:   # keep training audio under full scale; the model learns the shape, the Level knob the rest
                x *= 0.9 / np.abs(x).max()
            write_wav(rp[:-4] + '.wav', x, 48000)
            inp, f0, loud = train_features(x, 48000, sw, notes, sweeps=SWEEPS)
            a24 = resample(x, 48000, TRAIN_SR).astype(np.float32)
            A.append(a24); A48.append(x.astype(np.float32)); X.append(inp); F0.append(f0); LD.append(loud)
            print('%-6s %-14s %5.1f s  peak %+5.1f dBFS  frames %d  voiced %.0f %%' % (name, pk, len(x) / 48000, pk_db, len(inp), 100 * (inp[:, 2] < 0.5).mean()))
        np.savez(os.path.join(WORK, 'data', name + '.npz'), parts=np.array(len(A)),
                 **{'audio%d' % i: a for i, a in enumerate(A)}, **{'audio48_%d' % i: a for i, a in enumerate(A48)}, **{'inputs%d' % i: a for i, a in enumerate(X)},
                 **{'f0%d' % i: a for i, a in enumerate(F0)}, **{'loud%d' % i: a for i, a in enumerate(LD)})
    json.dump(used, open(os.path.join(WORK, 'data', 'presets_used.json'), 'w'))


if __name__ == '__main__':
    main()
