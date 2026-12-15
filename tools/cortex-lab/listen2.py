# for: task CX-L2 (15 Dec 2026)
# Held-out check v1 against v2 and the listening page docs/cortex-listen.html (v2; replaces the CX-L1 page).
#   python3 listen2.py PRESETS.json RENDER_BIN
# Proxima Centauri beam and Psy bass on phrases never used in training: the device, v1, v2, v2 Light, v2 played from MIDI by
# its performer (no audio in), and a Venom saw melody sung into it (Live tracker). The five real instruments: the same melody
# sung into each, and a MIDI phrase played by each one's performer. Distances: the training loss at 24 kHz (v1's) and at
# 48 kHz (v2's); lower is closer. Audio: mono MP3 96 kbit/s at 48 kHz (so the new top end is audible).
import base64, json, os, subprocess, sys, tempfile
import numpy as np
import torch
from common import LAB, ROOT, WORK, TRAIN_SR, FEAT_SR, FRAME_RATE, V2_SR, resample, write_wav, midi_to_hz
import cortexfile, refsynth
from features import train_features, track_live, model_inputs
from make_data import STARTER, phrase
from ddsp import spectral_loss
from ddsp2 import spectral_loss2
from listen import render, play as play1, model as model1
from performer import note_inputs, CENTS_SCALE
import sets

SR = 48000
V2 = os.path.join(LAB, 'models', 'v2')
V2_OLD = os.environ.get('CX_V2_OLD', '')   # CX-L2b: a copy of the CX-L2 models (before the long run), scored as 'v2_cxl2'


def load2(name):
    return cortexfile.read(os.path.join(V2, name))


def level(a, b):
    """model level against the device in dB (rms over the phrase)"""
    n = min(len(a), len(b))
    return round(10 * np.log10((np.mean(b[:n] ** 2) + 1e-12) / (np.mean(a[:n] ** 2) + 1e-12)), 1)


def play2(h, T, X, f0):
    y, _, _, _, _ = refsynth.play2(h, T, X, f0, SR, refsynth.XorShift32())
    return y


def perform(name, notes, frames):
    """MIDI notes -> the performer's f0 and x1 -> decoder inputs (has_timbre 0)"""
    h, T = load2(name + '.perf.cortex')
    X, pitch = note_inputs(notes, frames)
    o, _ = refsynth.Model(dict(hidden=64), T).run(X.astype(np.float64))
    cents = np.tanh(o[:, 0]) * 2 * CENTS_SCALE; x1 = 1 / (1 + np.exp(-o[:, 1]))
    p = pitch.copy()
    if (p > 0).any():
        first = np.argmax(p > 0); p[:first] = p[first]
    f0 = midi_to_hz(p) * 2 ** (cents / 1200)
    ld = x1 * 100 - 100
    return model_inputs(f0, ld, np.zeros(frames), np.zeros(frames), 0.0).astype(np.float64), f0


_fl = np.random.default_rng(5)


def dist(a, b, floor=1e-5):
    """the training loss at 24 kHz (v1) and 48 kHz (v2) with a -100 dBFS noise floor added to both signals, so the digital
    silence between notes (log of nothing) does not decide the number"""
    n = min(len(a), len(b))
    a = a[:n] + floor * _fl.standard_normal(n); b = b[:n] + floor * _fl.standard_normal(n)
    a24 = torch.tensor(resample(a[:n], SR, TRAIN_SR), dtype=torch.float32)[None]
    b24 = torch.tensor(resample(b[:n], SR, TRAIN_SR), dtype=torch.float32)[None]
    m = min(a24.shape[1], b24.shape[1])
    d24 = float(spectral_loss(a24[:, :m], b24[:, :m]))
    d48 = float(spectral_loss2(torch.tensor(a[None, :n], dtype=torch.float32), torch.tensor(b[None, :n], dtype=torch.float32)))
    return round(d24, 2), round(d48, 2)


def mp3(x):
    d = tempfile.mkdtemp(); w = os.path.join(d, 'a.wav'); o = os.path.join(d, 'a.mp3')
    pk = np.abs(x).max()
    write_wav(w, x * (0.89 / pk if pk > 0.89 else 1.0), SR)
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', w, '-ac', '1', '-ar', '48000', '-b:a', '96k', o], check=True)
    return base64.b64encode(open(o, 'rb').read()).decode()


def main():
    presets = json.load(open(sys.argv[1])); binp = sys.argv[2]
    from swift_f0 import SwiftF0
    sw = SwiftF0(threads=2)
    names = [s[0] for s in STARTER]
    secs = 5.0
    sn = phrase(np.random.default_rng(99), 55, 76, 'lead', secs, 120.0)
    saw = render(binp, 'venom', presets['venom']['l_super'][1], sn, secs, 120.0)
    lv = track_live(resample(saw, SR, FEAT_SR))
    clips, report = [('Input for the "sung into it" rows: Venom saw lead (rendered by the app)', mp3(saw), '')], {}
    for inst, key, pk, fname, oct_shift in (('beam', 'acen', 'cleanzap', 'proxima-beam', 0), ('psyb', 'psyb', 'fo145', 'psy-bass', -2)):
        s = STARTER[names.index(inst)]; lo, hi = s[3]
        tempo = 145.0 if s[4] == 'roll' else 120.0
        notes = phrase(np.random.default_rng(4242), lo, hi, s[4], secs, tempo)
        x = render(binp, key, presets[key][pk][1], notes, secs, tempo)
        X1, f01, _ = train_features(x, SR, sw, notes)                  # v1 labels for v1 (what it was trained with)
        X2, f02, _ = train_features(x, SR, sw, notes, sweeps=True)
        m1, h1, _ = model1(fname + '.cortex')
        y1 = play1(m1, h1, X1.astype(np.float64), f01)
        h2, T2 = load2(fname + '.cortex'); y2 = play2(h2, T2, X2.astype(np.float64), f02)
        hl, Tl = load2(fname + '-light.cortex'); yl = play2(hl, Tl, X2.astype(np.float64), f02)
        Xm, f0m = perform(fname, notes, len(X2)); ym = play2(h2, T2, Xm, f0m)
        f0s = lv['f0'] * 2.0 ** oct_shift
        Xs = model_inputs(f0s, lv['loud_db'], lv['periodicity'], lv['centroid'], 1.0).astype(np.float64)
        ys = play2(h2, T2, Xs, f0s)
        n = min(len(x), len(y1), len(y2))
        report[fname] = dict(v1=dist(x[:n], y1[:n]), v2=dist(x[:n], y2[:n]), v2_light=dist(x[:n], yl[:n]),
                             v2_from_midi_performer=dist(x[:n], ym[:n]), silence=dist(x[:n], np.full(n, 1e-9)),
                             level_db=dict(v1=level(x, y1), v2=level(x, y2), v2_light=level(x, yl), v2_from_midi_performer=level(x, ym)),
                             units='[24 kHz distance (v1 training loss), 48 kHz distance (v2 training loss)]; level_db = model minus device')
        if V2_OLD:
            ho, To = cortexfile.read(os.path.join(V2_OLD, fname + '.cortex')); yo = play2(ho, To, X2.astype(np.float64), f02)
            hol, Tol = cortexfile.read(os.path.join(V2_OLD, fname + '-light.cortex')); yol = play2(hol, Tol, X2.astype(np.float64), f02)
            report[fname]['v2_cxl2'] = dist(x[:n], yo[:n]); report[fname]['v2_cxl2_light'] = dist(x[:n], yol[:n])
            report[fname]['level_db']['v2_cxl2'] = level(x, yo); report[fname]['level_db']['v2_cxl2_light'] = level(x, yol)
        r = report[fname]; nm = h2['name']
        clips += [('%s: the device itself (phrase not in the training set)' % nm, mp3(x), ''),
                  ('%s: v1 (CX-L1, harmonic + noise, top 12 kHz)' % nm, mp3(y1), 'distance %.1f / %.1f' % tuple(r['v1'])),
                  ('%s: v2 (wavetable, shaper, room, top 20 kHz, sweep labels)' % nm, mp3(y2), 'distance %.1f / %.1f' % tuple(r['v2'])),
                  ('%s: v2 Light (GRU 64)' % nm, mp3(yl), 'distance %.1f / %.1f' % tuple(r['v2_light'])),
                  ('%s: v2 played from the same MIDI notes by its performer (no audio in)' % nm, mp3(ym), 'distance %.1f / %.1f' % tuple(r['v2_from_midi_performer'])),
                  ('%s: the Venom melody sung into it (Live tracker)%s' % (nm, ', two octaves down' if oct_shift else ''), mp3(ys), '')]
    mel = [[0.1, 0.45, 62, 0.8], [0.6, 0.25, 64, 0.6], [0.9, 0.9, 67, 1.0], [1.9, 0.4, 69, 0.7], [2.35, 0.35, 67, 0.6],
           [2.75, 1.3, 64, 0.9], [4.2, 0.5, 62, 0.5]]
    for r in ('strings', 'brass', 'flute', 'reed', 'voice'):
        if not os.path.exists(os.path.join(V2, r + '.cortex')):
            continue
        h, T = load2(r + '.cortex')
        sh = -12 if r in ('strings', 'brass') else 0
        f0s = lv['f0'] * 2.0 ** (sh / 12)
        Xs = model_inputs(f0s, lv['loud_db'], lv['periodicity'], lv['centroid'], 1.0).astype(np.float64)
        Xm, f0m = perform(r, [[a, b, p + sh, v] for a, b, p, v in mel], int(secs * FRAME_RATE) + 1)
        clips += [('%s: the Venom melody sung into it%s' % (h['name'], ', an octave down' if sh else ''), mp3(play2(h, T, Xs, f0s)), ''),
                  ('%s: a MIDI phrase played by its performer' % h['name'], mp3(play2(h, T, Xm, f0m)), '')]
    json.dump(report, open(os.path.join(LAB, 'refs', 'v2', 'listen_report.json'), 'w'), indent=1)
    print(json.dumps(report, indent=1))
    rows = '\n'.join('<div class="c"><div class="t">%s <span>%s</span></div><audio controls preload="none" src="data:audio/mpeg;base64,%s"></audio></div>'
                     % (t, d, a) for t, a, d in clips)
    open(os.path.join(ROOT, 'docs', 'cortex-listen.html'), 'w').write(PAGE.replace('%ROWS%', rows))
    print('page', os.path.getsize(os.path.join(ROOT, 'docs', 'cortex-listen.html')) // 1024, 'KB')


PAGE = '''<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>Cortex lab: listen (CX-L2)</title>
<style>body{font:14px/1.45 -apple-system,system-ui,sans-serif;max-width:760px;margin:32px auto;padding:0 16px;color:#1d1d1f;background:#fafaf7}
h1{font-size:20px;margin:0 0 4px}p{color:#555}.c{margin:10px 0;padding:10px 12px;background:#fff;border:1px solid #e3e3dc;border-radius:8px}
.t{margin-bottom:6px}.t span{color:#888;font-size:12px;margin-left:6px}audio{width:100%;height:32px}</style></head><body>
<h1>Cortex lab, stage CX-L2</h1>
<p>The second lab stage: every model now has four sound layers (harmonics, noise, 16 learned waves, a learned waveshaper) and
its own short learned room, and is trained at 48 kHz so it reaches up to 20 kHz instead of 12. The beam is trained with better
pitch labels (its fast sweeps are now followed). Each model also has a small performer that plays it from MIDI notes.
The real instruments are trained on openly licensed notes (NSynth, CC BY 4.0, 16 kHz source, so their top is 8 kHz) until
your own recordings come in. These are the lab's renders (Python); the app plays the same models from stage CX-E3.
Distance = the training loss on a phrase the models never saw, at 24 kHz / at 48 kHz, with a -100 dBFS floor added to both (so silence between notes does not decide it), lower is closer.</p>
%ROWS%
</body></html>
'''

if __name__ == '__main__':
    main()
