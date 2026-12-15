# for: task CX-L1 (15 Dec 2026)
# Held-out check and the listening page docs/cortex-listen.html.
#   python3 listen.py PRESETS.json RENDER_BIN
# For Proxima Centauri beam and Psy bass: a phrase never used in training, rendered by the device, then
#   (1) resynthesised by the fine-tuned model from its own features (what the model learned),
#   (2) the same by the base model with that instrument's embedding (what fine-tuning adds),
#   (3) played from plain MIDI curves (has_timbre = 0, no audio: how CX-E1's first MIDI stage will sound),
#   (4) a Venom saw lead melody through the Live tracker into the model (the audio-in path, timbre transfer).
# Measures the multi-resolution spectral distance (the training loss) for (1) and (2). Audio in the page: mono MP3, 64 kbit/s.
import base64, json, os, subprocess, sys, tempfile
import numpy as np
import torch
from common import LAB, ROOT, WORK, TRAIN_SR, FEAT_SR, FRAME_RATE, resample, write_wav, midi_to_hz
import cortexfile, refsynth
from features import train_features, track_live, model_inputs
from make_data import STARTER, phrase
from ddsp import spectral_loss

SR = 48000


def model(path):
    h, T = cortexfile.read(os.path.join(LAB, 'models', path))
    return refsynth.Model(h, T), h, T


def play(m, h, X, f0, emb=None):
    raw, _ = m.run(X, emb)
    harm, noi = refsynth.controls(raw, f0, h['band_hz'], SR / 2)
    y = refsynth.harmonic(harm, f0, SR) + refsynth.noise(noi, SR, h['band_hz'], h['noise_ref_sr'])
    return y


def render(binp, key, inst, notes, secs, tempo):
    d = tempfile.mkdtemp()
    jp = os.path.join(d, 'j.json'); rp = os.path.join(d, 'r.f32')
    json.dump(dict(key=key, inst=inst, sr=SR, seconds=secs, tempo=tempo, notes=notes), open(jp, 'w'))
    subprocess.run([binp, jp, rp], check=True, stdout=subprocess.DEVNULL)
    x = np.fromfile(rp, '<f4').astype(np.float64)
    if np.abs(x).max() > 0.99:
        x *= 0.9 / np.abs(x).max()
    return x


def dist(a, b):
    a24 = torch.tensor(resample(a, SR, TRAIN_SR), dtype=torch.float32)[None]
    b24 = torch.tensor(resample(b, SR, TRAIN_SR), dtype=torch.float32)[None]
    n = min(a24.shape[1], b24.shape[1])
    return float(spectral_loss(a24[:, :n], b24[:, :n]))


def midi_curves(notes, frames, oct_shift=0):
    """plain curves (listening only; CX-E1 owns the real ones): f0 = the note, loudness = -60 + 50 * velocity dB with 10 ms attack,
    6 dB fall over 0.3 s, 150 ms release; has_timbre = 0"""
    t = np.arange(frames) / FRAME_RATE
    f0 = np.full(frames, float(midi_to_hz(notes[0][2] + 12 * oct_shift)))
    ld = np.full(frames, -100.0)
    for st, ln, p, v in notes:
        pk = -60 + 50 * v
        on = (t >= st) & (t < st + ln)
        a = np.clip((t - st) / 0.01, 0, 1)
        dec = pk - 6 * np.clip((t - st) / 0.3, 0, 1)
        ld = np.where(on, np.maximum(ld, -100 + (dec + 100) * a), ld)
        rel = (t >= st + ln) & (t < st + ln + 0.15)
        ld = np.where(rel, np.maximum(ld, dec - 40 * (t - st - ln) / 0.15), ld)
        f0 = np.where(t >= st, float(midi_to_hz(p + 12 * oct_shift)), f0)
    return model_inputs(f0, ld, np.zeros(frames), np.zeros(frames), 0.0).astype(np.float64), f0


def mp3(x):
    d = tempfile.mkdtemp(); w = os.path.join(d, 'a.wav'); o = os.path.join(d, 'a.mp3')
    pk = np.abs(x).max()
    write_wav(w, x * (0.89 / pk if pk > 0.89 else 1.0), SR)
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', w, '-ac', '1', '-ar', '44100', '-b:a', '64k', o], check=True)
    return base64.b64encode(open(o, 'rb').read()).decode()


def main():
    presets = json.load(open(sys.argv[1])); binp = sys.argv[2]
    from swift_f0 import SwiftF0
    sw = SwiftF0(threads=2)
    base, bh, bT = model('base.cortex')
    names = [s[0] for s in STARTER]
    clips, report = [], {}
    # the saw lead melody for the audio-in demo (held out: seed 99)
    sl = STARTER[names.index('saw')]
    sn = phrase(np.random.default_rng(99), 55, 76, 'lead', 6.0, 120.0)
    saw = render(binp, 'venom', presets['venom']['l_super'][1], sn, 6.0, 120.0)
    xs16 = resample(saw, SR, FEAT_SR)
    lv = track_live(xs16)
    clips.append(('Venom saw lead (the input, rendered by the app)', mp3(saw), ''))
    for inst, key, pk, fname, oct_shift in (('beam', 'acen', 'cleanzap', 'proxima-beam', 0), ('psyb', 'psyb', 'fo145', 'psy-bass', -2)):
        s = STARTER[names.index(inst)]
        lo, hi = s[3]
        notes = phrase(np.random.default_rng(4242), lo, hi, s[4], 6.0, 145.0 if s[4] == 'roll' else 120.0)
        x = render(binp, key, presets[key][pk][1], notes, 6.0, 145.0 if s[4] == 'roll' else 120.0)
        X, f0, _ = train_features(x, SR, sw, notes)
        X = X.astype(np.float64)
        m, h, T = model(fname + '.cortex')
        y1 = play(m, h, X, f0)
        e = bT['embed'][names.index(inst)].astype(np.float64)
        y2 = play(base, bh, np.concatenate([X], 1), f0, e)
        ml, mh, mT = model(fname + '-light.cortex')
        y1l = play(ml, mh, X, f0)
        Xm, f0m = midi_curves(notes, len(X))
        y3 = play(m, h, Xm, f0m)
        f0s = lv['f0'] * 2.0 ** oct_shift
        Xs = model_inputs(f0s, lv['loud_db'], lv['periodicity'], lv['centroid'], 1.0).astype(np.float64)
        y4 = play(m, h, Xs, f0s)
        n = len(y1)
        report[fname] = dict(fine_tuned=round(dist(x[:n], y1), 3), light=round(dist(x[:n], y1l), 3),
                             base_with_embedding=round(dist(x[:n], y2[:n]), 3), silence_reference=round(dist(x[:n], np.zeros(n) + 1e-9), 3))
        nm = h['name']
        clips += [('%s: the device itself (phrase not in the training set)' % nm, mp3(x), ''),
                  ('%s: Cortex model from the device\'s own pitch and loudness' % nm, mp3(y1), 'distance %.2f' % report[fname]['fine_tuned']),
                  ('%s (Light, GRU 64): the same' % nm, mp3(y1l), 'distance %.2f' % report[fname]['light']),
                  ('%s: base model only (before fine-tuning)' % nm, mp3(y2), 'distance %.2f' % report[fname]['base_with_embedding']),
                  ('%s: played from plain MIDI curves (no audio in)' % nm, mp3(y3), ''),
                  ('%s: the Venom melody above, sung into it (Live tracker)%s' % (nm, ', two octaves down' if oct_shift else ''), mp3(y4), '')]
    json.dump(report, open(os.path.join(LAB, 'refs', 'listen_report.json'), 'w'), indent=1)
    print(json.dumps(report, indent=1))
    rows = '\n'.join('<div class="c"><div class="t">%s <span>%s</span></div><audio controls preload="none" src="data:audio/mpeg;base64,%s"></audio></div>'
                     % (t, d, a) for t, a, d in clips)
    sil = ' and '.join('%.1f (%s)' % (v['silence_reference'], k) for k, v in report.items())
    html = PAGE.replace('%ROWS%', rows).replace('%SIL%', sil)
    open(os.path.join(ROOT, 'docs', 'cortex-listen.html'), 'w').write(html)
    print('page', os.path.getsize(os.path.join(ROOT, 'docs', 'cortex-listen.html')) // 1024, 'KB')


PAGE = '''<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>Cortex lab: listen (CX-L1)</title>
<style>body{font:14px/1.45 -apple-system,system-ui,sans-serif;max-width:760px;margin:32px auto;padding:0 16px;color:#1d1d1f;background:#fafaf7}
h1{font-size:20px;margin:0 0 4px}p{color:#555}.c{margin:10px 0;padding:10px 12px;background:#fff;border:1px solid #e3e3dc;border-radius:8px}
.t{margin-bottom:6px}.t span{color:#888;font-size:12px;margin-left:6px}audio{width:100%;height:32px}</style></head><body>
<h1>Cortex lab, stage CX-L1</h1>
<p>Short renders from the first two Cortex models. Everything was trained only on audio our own devices made in 421Thalamus.
These are the lab's renders (Python, harmonic and noise layers only, no room yet); the app plays the same models from stage CX-E1.
Distance = the training loss (multi-resolution spectral), lower is closer; silence instead of the model scores %SIL%.</p>
%ROWS%
</body></html>
'''

if __name__ == '__main__':
    main()
