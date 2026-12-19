# for: task RV-L1 (19 Dec 2026)
# Training audio for Synapse's starter models, rendered by 421Thalamus's own instruments (tools/cortex-lab/render_dev.cpp,
# the app's C++), so no third-party sound and no third-party weights are involved (docs/cortex-plan.md section 4).
#   python3 make_data.py PRESETS.json RENDER_BIN [minutes_per_domain]
# PRESETS.json: tools/native-lab/api_inst_presets_dump.js output. Writes $SN_WORK/data/<domain>.f32 (48 kHz mono float32).
# Unlike Cortex, Synapse has no pitch tracker: phrases are polyphonic (chords + lines) and the drum domain plays patterns.
import json, os, subprocess, sys
import numpy as np

WORK = os.environ.get('SN_WORK', '/tmp/synapse-work')
SR = 48000
# domain -> list of (device key, presets, MIDI range, style)
DOMAINS = {
    'proxima': [('acen', ['cleanzap', 'hollowlaser', 'vowelzap', 'firstcontact', 'pulsetalker', 'quasiglass', 'hangarhum', 'needle'], (40, 84), 'mix')],
    'quasar':  [('quasar', ['clustermoan', 'accretionpad', 'perseusbflat', 'extremalbell', 'kerrpluck', 'ovalorbitpluck', 'jetstab', 'threetotwo'], (36, 79), 'mix')],
    'drums':   [('drums', ['def', 'techno', 'hardtechno', 'trance', 'psyfo', 'dnb', 'lofi', 'trap', 'deephouse', 'goa'], (36, 51), 'beat')],
}
SCALE = [0, 2, 3, 5, 7, 8, 10]


def phrase(rng, lo, hi, seconds, tempo):
    """polyphonic: chords held under a line, sometimes single notes, sometimes stabs"""
    notes, t = [], 0.2
    root = int(rng.integers(lo + 5, max(lo + 6, hi - 12)))
    while t < seconds - 0.8:
        r = rng.random()
        if r < 0.35:     # chord
            deg = int(rng.integers(0, 7)); ln = float(rng.uniform(0.4, 2.5))
            for k in (0, 2, 4) + ((6,) if rng.random() < 0.4 else ()):
                d = deg + k; p = int(np.clip(root + 12 * (d // 7) + SCALE[d % 7], lo, hi))
                notes.append([t + rng.uniform(0, 0.015), ln, p, float(rng.uniform(0.4, 1.0))])
            t += ln * rng.uniform(0.6, 1.1)
        elif r < 0.75:   # line over a held note
            ln = float(rng.uniform(1.0, 3.0))
            notes.append([t, ln, int(np.clip(root - 12, lo, hi)), float(rng.uniform(0.3, 0.8))])
            tt, deg = t, 0
            while tt < t + ln:
                deg = int(np.clip(deg + rng.choice([-2, -1, 1, 2, 3]), -5, 12))
                p = int(np.clip(root + 12 * (deg // 7) + SCALE[deg % 7], lo, hi)); d = float(rng.uniform(0.07, 0.5))
                notes.append([tt, d, p, float(rng.uniform(0.3, 1.0))]); tt += d + rng.uniform(0, 0.12)
            t = tt
        else:            # stabs and zaps
            step = 60.0 / tempo / 2
            for i in range(int(rng.integers(2, 8))):
                p = int(np.clip(root + int(rng.choice([0, 3, 7, 12, -12])), lo, hi))
                notes.append([t, float(step * rng.uniform(0.2, 0.9)), p, float(rng.uniform(0.5, 1.0))]); t += step
        t += float(rng.uniform(0.0, 0.4))
        if rng.random() < 0.3: root = int(np.clip(root + rng.choice([-5, -2, 2, 3, 5]), lo + 5, max(lo + 6, hi - 12)))
    return notes


def beat(rng, seconds, tempo):
    """16-step patterns on the kit's 16 pads (36 kick, 38 snare, 39 clap, 42 closed hat, 46 open hat, the rest percussion)"""
    notes, step, t = [], 60.0 / tempo / 4, 0.1
    while t < seconds - 0.5:
        bars = int(rng.integers(1, 4))
        kick = [1 if i % 4 == 0 else (1 if rng.random() < 0.12 else 0) for i in range(16)]
        snare = [1 if i in (4, 12) else (1 if rng.random() < 0.06 else 0) for i in range(16)]
        hat = [1 if (i % 2 == 1 or rng.random() < 0.4) else 0 for i in range(16)]
        ohat = [1 if (i % 4 == 2 and rng.random() < 0.6) else 0 for i in range(16)]
        perc = [int(rng.integers(40, 52)) if rng.random() < 0.15 else 0 for i in range(16)]
        if rng.random() < 0.2: kick = [1 if rng.random() < 0.3 else 0 for _ in range(16)]   # broken beats
        for _ in range(bars):
            for i in range(16):
                at = t + i * step + rng.uniform(-0.004, 0.004)
                v = float(rng.uniform(0.5, 1.0))
                if kick[i]: notes.append([at, step * 0.9, 36, v])
                if snare[i]: notes.append([at, step * 0.9, int(rng.choice([38, 39])), v])
                if hat[i]: notes.append([at, step * 0.5, 42, float(rng.uniform(0.3, 0.9))])
                if ohat[i]: notes.append([at, step * 1.5, 46, float(rng.uniform(0.3, 0.8))])
                if perc[i]: notes.append([at, step, perc[i], float(rng.uniform(0.3, 0.9))])
            t += 16 * step
        if rng.random() < 0.25: t += step * int(rng.integers(1, 8))   # gaps: silence is part of what it must rebuild
    return [n for n in notes if n[0] >= 0]


def main():
    presets = json.load(open(sys.argv[1])); binp = sys.argv[2]
    minutes = float(sys.argv[3]) if len(sys.argv) > 3 else 6.0
    os.makedirs(os.path.join(WORK, 'data'), exist_ok=True); os.makedirs(os.path.join(WORK, 'render'), exist_ok=True)
    used = {}
    for di, (dom, parts) in enumerate(DOMAINS.items()):
        rng = np.random.default_rng(4210 + di); out = []
        for key, pks, (lo, hi), style in parts:
            per = minutes * 60.0 / len(pks)
            for pk in pks:
                inst = presets[key][pk][1]; used.setdefault(key, {})[pk] = presets[key][pk]
                tempo = float(rng.uniform(110, 175)) if style == 'beat' else float(rng.uniform(90, 140))
                notes = beat(rng, per, tempo) if style == 'beat' else phrase(rng, lo, hi, per, tempo)
                job = dict(key=key, inst=inst, sr=SR, seconds=per, tempo=tempo, notes=notes)
                jp = os.path.join(WORK, 'render', '%s_%s.json' % (dom, pk)); rp = jp[:-5] + '.f32'
                json.dump(job, open(jp, 'w'))
                subprocess.run([binp, jp, rp], check=True, stdout=subprocess.DEVNULL)
                x = np.fromfile(rp, '<f4').astype(np.float64)
                pk_ = np.abs(x).max() + 1e-12
                x *= min(1.0, 0.7 / pk_) if pk_ > 0.7 else 1.0     # level as played, only peaks above -3 dB tamed
                print('%s %s: %.1f s, peak %.1f dBFS, rms %.1f dBFS' % (dom, pk, len(x) / SR, 20 * np.log10(np.abs(x).max() + 1e-12),
                      10 * np.log10(np.mean(x ** 2) + 1e-20)), flush=True)
                out.append(x.astype(np.float32))
        np.concatenate(out).astype('<f4').tofile(os.path.join(WORK, 'data', dom + '.f32'))
    json.dump(used, open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data_presets_used.json'), 'w'), indent=0)


if __name__ == '__main__':
    main()
