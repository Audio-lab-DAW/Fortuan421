# for: task CX-L1 (15 Dec 2026)
# Writes the .cortex models and the reference bundles (.cxref) that CX-E1/CX-E2 check the engine against.
#   python3 export.py            (reads $CX_WORK/ckpt/*.pt, writes tools/cortex-lab/models/ and tools/cortex-lab/refs/)
import datetime, json, os
import numpy as np
import torch
from common import (LAB, WORK, N_IN, N_HARM, N_NOISE, BAND_HZ, TRAIN_SR, FRAME_RATE, FEAT_SR, F0_MIN, F0_MAX,
                    midi_to_hz, hz_to_midi)
import cortexfile, refsynth
from ddsp import Decoder, controls as t_controls

MODELS = os.path.join(LAB, 'models')
REFS = os.path.join(LAB, 'refs')

SHOWN = {'beam': 'Proxima Centauri beam', 'talk': 'Proxima talk voice', 'drone': 'Quasar drone', 'swell': 'Black Hole swell',
         'saw': 'Venom saw lead', 'psyb': 'Psy bass'}
SOURCE = {'beam': "421Thalamus renders of Proxima Centauri (acen) presets Clean Zap, Hollow Laser, Vowel Zap",
          'psyb': "421Thalamus renders of Psy Bass (psyb) presets fo145, fract, goa, dark, prog, fosub"}

INPUTS = [
    dict(name='f0', formula='midi(f0) / 127, midi(f) = 69 + 12 log2(f / 440); 0 when there was never a pitch'),
    dict(name='loudness', formula='clip((dB + 100) / 100, 0, 1), A-weighted dB of a 10 ms window (docs/cortex-dsp.md 2.3)'),
    dict(name='breath', formula='clip(1 - periodicity, 0, 1) * has_timbre'),
    dict(name='bright', formula='clip(log2(centroid_hz / 100) / 7, 0, 1) * has_timbre'),
    dict(name='has_timbre', formula='1 for audio in (breath and bright measured), 0 for MIDI (both then 0)'),
]


def weights(model, inst_id=None):
    """tensors of a decoder; inst_id folds that instrument's embedding into the GRU input bias (a 5-input model)"""
    sd = {k: v.detach().double().numpy() for k, v in model.state_dict().items()}
    w_ih = sd['gru.weight_ih_l0']; b_ih = sd['gru.bias_ih_l0'].copy()
    T = {}
    if inst_id is not None and model.emb is not None:
        e = sd['emb.weight'][inst_id]
        b_ih = b_ih + w_ih[:, N_IN:] @ e
        w_ih = w_ih[:, :N_IN]
    elif model.emb is not None:
        T['embed'] = sd['emb.weight']
    T.update({'gru.w_ih': w_ih, 'gru.w_hh': sd['gru.weight_hh_l0'], 'gru.b_ih': b_ih, 'gru.b_hh': sd['gru.bias_hh_l0'],
              'd1.w': sd['d1.weight'], 'd1.b': sd['d1.bias'], 'd2.w': sd['d2.weight'], 'd2.b': sd['d2.bias']})
    return {k: v.astype(np.float32) for k, v in T.items()}


def test_inputs(n=250, has_timbre=True):
    """1 s of frames that touch everything: a glide 110 -> 440 Hz with growing vibrato, a loudness swell -70 -> -8 -> -50 dB,
    breath and brightness moving; the last fifth with has_timbre = 0 (MIDI)"""
    t = np.arange(n) / FRAME_RATE
    f0 = 110 * 2 ** (2 * t / t[-1]) * 2 ** (0.4 * t * np.sin(2 * np.pi * 5.5 * t) / 12)
    ld = -70 + 62 * np.sin(np.pi * np.clip(t / 0.7, 0, 1)) ** 0.7
    ld[t > 0.7] = -8 - 60 * (t[t > 0.7] - 0.7)
    per = 0.55 + 0.4 * np.cos(2 * np.pi * 1.3 * t)
    cen = 400 * 2 ** (3 * np.sin(np.pi * t))
    ht = np.where(t < 0.8, 1.0, 0.0) if has_timbre else np.zeros(n)
    from features import model_inputs
    return model_inputs(f0, ld, per, cen, ht).astype(np.float64), f0


def report_units(model, D_inputs, inst_id):
    """the 24 dense-layer units the display lights (CX-U2): the most active ones on the model's own training inputs"""
    with torch.no_grad():
        x = torch.tensor(D_inputs[None, :2500], dtype=torch.float32)
        _, a, _ = model(x, torch.tensor([inst_id]) if model.emb is not None else None)
    v = a[0].numpy().std(0)
    return [int(i) for i in np.argsort(-v)[:24]]


def header(ck, name, arch, inst=None, units=None, base=False):
    H = ck['hidden']
    log = ck['log']
    h = dict(format='cortex', container=1, arch=arch, name=name, author='Fortuan, Cortex lab (task CX-L1)',
             version='1.0', created=datetime.date.today().isoformat(),
             licence='Part of Fortuan (open source, same licence as the app). Trained only on audio rendered by our own devices.',
             source=SOURCE.get(inst, 'all six starter devices (tools/cortex-lab/make_data.py STARTER)'),
             layers=['harmonic', 'noise'], sample_rate=TRAIN_SR, frame_rate=FRAME_RATE, band_hz=BAND_HZ,
             noise_ref_sr=TRAIN_SR, n_harm=N_HARM, n_noise=N_NOISE, noise_bias=-5.0, hidden=H,
             inputs=INPUTS if not base else INPUTS + [dict(name='embed', formula='8 values: row i of tensor "embed" (instrument i)')],
             outputs=dict(layout='0: amplitude, 1..64: harmonic distribution, 65..128: noise bands', scale='exp_sigmoid(x) = 2 sigmoid(x)^ln(10) + 1e-7; noise: exp_sigmoid(x - 5)'),
             gru=dict(gates='r,z,n', update="h' = (1 - z) * n + z * h", reset_on='note start from silence (MIDI) or after 1 s of gate-closed input'),
             report_units=units or [],
             feature=dict(sr=FEAT_SR, f0_min=F0_MIN, f0_max=F0_MAX),
             training=dict(steps=ck['steps'], seconds=round(ck['seconds']), final_loss=round(float(np.mean([l[1] for l in log[-5:]])), 4),
                           data_minutes=round(ck['data_minutes'], 1), frames_per_chunk=ck['frames'], batch=ck['batch'],
                           device='cloud CPU, 2 threads (Xeon)', loss='multi-resolution spectral (2048..64), lin + log magnitude'))
    if base:
        h['instruments'] = [dict(id=i, key=k, name=SHOWN[k]) for i, k in enumerate(ck['names'])]
    return h


def check_same(model, T, hdr, inst_id, X, f0):
    """numpy (the engine's form) against PyTorch: raw outputs"""
    with torch.no_grad():
        raw_t, a_t, _ = model(torch.tensor(X[None], dtype=torch.float32), torch.tensor([inst_id]) if model.emb is not None else None)
    m = refsynth.Model(hdr, T)
    raw_n, a_n = m.run(X, None)
    return float(np.abs(raw_t[0].numpy() - raw_n).max())


def main():
    os.makedirs(MODELS, exist_ok=True); os.makedirs(REFS, exist_ok=True)
    out = {}
    from train import NAMES, load
    for size, tag in ((128, ''), (64, '-light')):
        bp = os.path.join(WORK, 'ckpt', 'base%d.pt' % size)
        if not os.path.exists(bp):
            continue
        ck = torch.load(bp); model = Decoder(ck['hidden'], ck['n_inst']); model.load_state_dict(ck['state']); model.eval()
        arch = 'ddsp-gru%d-v1' % size
        T = weights(model)
        h = header(ck, 'Cortex base' + (' (Light)' if tag else ''), arch, base=True)
        n = cortexfile.write(os.path.join(MODELS, 'base%s.cortex' % tag), h, T)
        out['base' + tag] = dict(bytes=n, loss=h['training']['final_loss'], minutes=round(ck['seconds'] / 60, 1))
        for inst, fname in (('beam', 'proxima-beam'), ('psyb', 'psy-bass')):
            tp = os.path.join(WORK, 'ckpt', '%s%d.pt' % (inst, size))
            if not os.path.exists(tp):
                continue
            ck2 = torch.load(tp); m2 = Decoder(ck2['hidden'], ck2['n_inst']); m2.load_state_dict(ck2['state']); m2.eval()
            iid = NAMES.index(inst)
            D = load([inst])
            units = report_units(m2, D[0][2], iid)
            T2 = weights(m2, iid)
            h2 = header(ck2, SHOWN[inst] + (' (Light)' if tag else ''), arch, inst=inst, units=units)
            h2['training']['fine_tuned_from'] = 'base%s.cortex' % tag
            h2['training']['base_seconds'] = round(ck['seconds'])
            path = os.path.join(MODELS, '%s%s.cortex' % (fname, tag))
            n2 = cortexfile.write(path, h2, T2)
            hh, TT = cortexfile.read(path)
            X, f0 = test_inputs()
            diff = check_same(m2, TT, hh, iid, X, f0)
            out[fname + tag] = dict(bytes=n2, loss=h2['training']['final_loss'], tune_minutes=round(ck2['seconds'] / 60, 1),
                                    torch_vs_numpy_raw=diff)
            write_ref(fname + tag, hh, TT, X, f0)
    write_tracker_ref()
    json.dump(out, open(os.path.join(REFS, 'export_report.json'), 'w'), indent=1)
    print(json.dumps(out, indent=1))


def write_ref(name, h, T, X, f0, sr=48000, audio_frames=125):
    """the reference bundle for one model: inputs, raw outputs, activations, controls, and 0.5 s of audio at 48 kHz"""
    m = refsynth.Model(h, T)
    raw, act = m.run(X)
    harm, noi = refsynth.controls(raw, f0, h['band_hz'], sr / 2)
    a = audio_frames + 1
    ah = refsynth.harmonic(harm[:a], f0[:a], sr)
    an = refsynth.noise(noi[:a], sr, h['band_hz'], h['noise_ref_sr'], refsynth.XorShift32(0x9E3779B9))
    hdr = dict(format='cxref', model=name + '.cortex', arch=h['arch'], sr=sr, frames=len(X), audio_frames=audio_frames,
               noise_seed='0x9E3779B9', what=dict(
                   inputs='frames x 5, the decoder inputs (common: docs/cortex-dsp.md 3.1)', f0='frames, Hz',
                   raw='frames x 129, decoder outputs before scaling', act='frames x H, dense layer 1 after ReLU',
                   harm='frames x 64, harmonic amplitudes (band-limited, normalised, times amplitude)',
                   noise='frames x 64, noise band gains', audio_harm='harmonic layer, 48 kHz, frames 0..audio_frames',
                   audio_noise='noise layer, 48 kHz, xorshift32 seeded as noise_seed, one generator for the whole run'),
               tolerance=dict(raw=2e-3, harm_rel=2e-3, audio_harm=1e-3, audio_noise=1e-3,
                              note='float32 engine with its own summation order against this float64 reference'))
    cortexfile.write(os.path.join(REFS, name + '.cxref'), hdr,
                     dict(inputs=X, f0=f0, raw=raw, act=act, harm=harm, noise=noi, audio_harm=ah, audio_noise=an))


def write_tracker_ref():
    """input audio at 16 kHz and what Live and Studio say about it, frame by frame"""
    from features import track_live, track_studio
    sr = FEAT_SR; t = np.arange(int(2.0 * sr)) / sr
    # a sung-like test: 0.3 s silence, 196 Hz with vibrato, a leap to 392 Hz (octave), 110 Hz, a breathy end
    f = np.where(t < 0.8, 196.0, np.where(t < 1.3, 392.0, 110.0)) * 2 ** (0.3 * np.sin(2 * np.pi * 5.5 * t) / 12)
    ph = np.cumsum(2 * np.pi * f / sr)
    x = sum((0.4 / k ** 1.2) * np.sin(k * ph) for k in range(1, 16))
    env = np.clip((t - 0.3) / 0.02, 0, 1) * np.clip((1.9 - t) / 0.1, 0, 1)
    x = x * env + 0.003 * refsynth.XorShift32(7).block(len(t)) * (t > 1.7)
    live = track_live(x); st = track_studio(x)
    hdr = dict(format='cxref', what='tracker', sr=sr, hop=64, note='frame k = input up to sample k*64; see docs/cortex-dsp.md 2',
               tolerance=dict(f0_cents=1.0, loud_db=0.05, periodicity=0.01, voiced='exact except within 1 frame of a change'))
    cortexfile.write(os.path.join(REFS, 'tracker.cxref'), hdr, dict(
        input=x, live_f0=live['f0'], live_voiced=live['voiced'], live_periodicity=live['periodicity'],
        live_loud_db=live['loud_db'], live_centroid=live['centroid'], studio_f0=st['f0'], studio_voiced=st['voiced']))


if __name__ == '__main__':
    main()
