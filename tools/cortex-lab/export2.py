# for: task CX-L2 (15 Dec 2026)
# Writes the v2 models (tools/cortex-lab/models/v2/*.cortex), the performers (*.perf.cortex) and the v2 reference bundles
# (tools/cortex-lab/refs/v2/*.cxref) for CX-E3/CX-E4; checks numpy (the engine's form) against PyTorch.
#   python3 export2.py
import datetime, json, os
import numpy as np
import torch
from common import (LAB, WORK, N_IN, N_HARM, N_NOISE, FRAME_RATE, FEAT_SR, F0_MIN, F0_MAX, V2_SR, V2_BAND_HZ, N_WT, WT_HARM,
                    WT_LEN, N_SHAPE, SHAPE_ORDER, DC_POINTS, ROOM_LEN, midi_to_hz)
import cortexfile, refsynth
from ddsp2 import Decoder2, synth2, controls2, N_OUT2, LAYERS
from export import INPUTS, test_inputs, SHOWN as SHOWN1
from performer import Performer, note_inputs, P_IN, CENTS_SCALE
from make_data import STARTER
import sets

MODELS = os.environ.get("CX_OUT_MODELS", os.path.join(LAB, "models", "v2"))
REFS = os.environ.get("CX_OUT_REFS", os.path.join(LAB, "refs", "v2"))
NAMES = [s[0] for s in STARTER]
OWN_LICENCE = 'Part of Fortuan (open source, same licence as the app). Trained only on audio rendered by our own devices.'
SOURCE = {'beam': "421Thalamus renders of Proxima Centauri (acen) presets Clean Zap, Hollow Laser, Vowel Zap",
          'psyb': "421Thalamus renders of Psy Bass (psyb) presets fo145, fract, goa, dark, prog, fosub"}
# what ships (file name, checkpoint key, shown name); the set models come from sets.py
OWN = [('proxima-beam', 'beam'), ('psy-bass', 'psyb')]
REAL = ['strings', 'brass', 'flute', 'reed', 'voice']

OUTPUTS2 = dict(layout='0 amp | 1..64 harmonic distribution | 65..128 noise bands | 129 wavetable amp | 130..145 wavetable '
                       'weights | 146..147 shaper drive | 148..149 shaper gain',
                scale='S(v) = 2 sigmoid(v)^ln(10) + 1e-7. amp S(o0); dist S(o1..64); noise S(o - 5); wavetable amp S(o129 - 2); '
                      'wavetable weights softmax(o130..145); drive sigmoid(o146..147); shaper gain S(o148..149 - 3)')


def ck_load(name):
    return torch.load(os.path.join(WORK, 'ckpt', name))


def model_from(ck):
    m = Decoder2(ck['hidden'], ck['n_inst']); m.load_any(ck['state']); m.eval()
    return m


def weights2(model, inst_id=None):
    sd = {k: v.detach().double().numpy() for k, v in model.state_dict().items()}
    w_ih = sd['gru.weight_ih_l0']; b_ih = sd['gru.bias_ih_l0'].copy()
    T = {}
    if inst_id is not None and model.emb is not None:
        b_ih = b_ih + w_ih[:, N_IN:] @ sd['emb.weight'][inst_id]
        w_ih = w_ih[:, :N_IN]
    elif model.emb is not None:
        T['embed'] = sd['emb.weight']
    T.update({'gru.w_ih': w_ih, 'gru.w_hh': sd['gru.weight_hh_l0'], 'gru.b_ih': b_ih, 'gru.b_hh': sd['gru.bias_hh_l0'],
              'd1.w': sd['d1.weight'], 'd1.b': sd['d1.bias'], 'd2.w': sd['d2.weight'], 'd2.b': sd['d2.bias'],
              'waves': sd['waves'], 'shape': sd['shape']})
    room = model.room.detach().double().numpy()
    T['room'] = room if room.shape[0] > 1 else room[0]
    return {k: v.astype(np.float32) for k, v in T.items()}


def header2(ck, name, arch, source, licence, band_hz, base=False, units=None, extra=None):
    log = ck['log']
    h = dict(format='cortex', container=1, arch=arch, name=name, author='Fortuan, Cortex lab (tasks CX-L2, CX-L2b)', version='2.1',
             created=datetime.date.today().isoformat(), licence=licence, source=source, layers=list(LAYERS),
             sample_rate=V2_SR, frame_rate=FRAME_RATE, band_hz=band_hz, noise_ref_sr=V2_SR, n_harm=N_HARM, n_noise=N_NOISE,
             noise_bias=-5.0, hidden=ck['hidden'], n_out=N_OUT2,
             wavetable=dict(waves=N_WT, harmonics=WT_HARM, table=WT_LEN, amp_bias=-2.0,
                            tensor='waves (16, 128, 2): [k-1][0] sin, [k-1][1] cos coefficient of harmonic k'),
             shaper=dict(curves=N_SHAPE, order=SHAPE_ORDER, dc_points=DC_POINTS, gain_bias=-3.0,
                         tensor='shape (2, 12): Chebyshev coefficient of T_j, j = 1..12, per curve'),
             room=dict(length=ROOM_LEN, sr=V2_SR, tensor='room (%s): impulse at 48 kHz, y = dry + dry * room' % ('instruments, 16800' if base else '16800')),
             inputs=INPUTS if not base else INPUTS + [dict(name='embed', formula='8 values: row i of tensor "embed" (instrument i)')],
             outputs=OUTPUTS2,
             gru=dict(gates='r,z,n', update="h' = (1 - z) * n + z * h", reset_on='note start from silence (MIDI) or after 1 s of gate-closed input'),
             report_units=units or [], feature=dict(sr=FEAT_SR, f0_min=F0_MIN, f0_max=F0_MAX),
             training=dict(steps=ck['steps'], seconds=round(ck['seconds']), final_loss=round(float(np.mean([l[1] for l in log[-5:]])), 4),
                           data_minutes=round(ck['data_minutes'], 1), frames_per_chunk=ck['frames'], batch=ck['batch'],
                           device='cloud CPU, 2 threads (Xeon)', loss='multi-resolution spectral at 48 kHz (4096..128), lin + log magnitude, '
                                'bins under 12 kHz counted twice, band level term (16 bands, ln energy) (CX-L2b, train2.train_loss)'))
    if base:
        h['instruments'] = [dict(id=i, key=k, name=SHOWN1[k]) for i, k in enumerate(ck['names'])]
    if extra:
        h.update(extra)
    return h


def report_units(model, X, inst_id):
    with torch.no_grad():
        _, a, _ = model(torch.tensor(X[None, :2500], dtype=torch.float32), torch.tensor([inst_id]) if model.emb is not None else None)
    return [int(i) for i in np.argsort(-a[0].numpy().std(0))[:24]]


def check_same(model, h, T, X, f0):
    """numpy (engine form) against PyTorch: raw outputs and the wavetable and shaper layers (deterministic) at 48 kHz"""
    with torch.no_grad():
        raw_t, _, _ = model(torch.tensor(X[None], dtype=torch.float32), None)
        u = torch.zeros(1, len(X), 2 * 192)
        _, parts_t, _ = synth2(model, raw_t, torch.tensor(f0[None], dtype=torch.float32), u, None, None, band_hz=h['band_hz'])
    y, parts_n, raw_n, _, _ = refsynth.play2(h, T, X, f0, 48000, refsynth.XorShift32())
    return dict(raw=float(np.abs(raw_t[0].numpy() - raw_n).max()),
                wavetable=float(np.abs(parts_t['wavetable'][0].numpy() - parts_n['wavetable']).max()),
                shaper=float(np.abs(parts_t['shaper'][0].numpy() - parts_n['shaper']).max()),
                harmonic=float(np.abs(parts_t['harmonic'][0].numpy() - parts_n['harmonic']).max()))


def write_ref(name, h, T, X, f0, sr=48000, audio_frames=125):
    a = audio_frames + 1
    y, parts, raw, act, c = refsynth.play2(h, T, X[:a], f0[:a], sr, refsynth.XorShift32(0x9E3779B9))
    m = refsynth.Model(h, T); raw_all, act_all = m.run(X)
    call = refsynth.controls2(raw_all, f0, h['band_hz'], sr / 2, T['waves'], T['shape'])
    hdr = dict(format='cxref', model=name + '.cortex', arch=h['arch'], sr=sr, frames=len(X), audio_frames=audio_frames,
               noise_seed='0x9E3779B9', what=dict(
                   inputs='frames x 5', f0='frames, Hz', raw='frames x 150', act='frames x H',
                   harm='frames x 64', noise='frames x 64', wt='frames x 128 x 2 (mixed, band-limited, times wavetable amp)',
                   drive='frames x 2', sgain='frames x 2', sdc='frames x 2 (shaper DC per frame and curve)',
                   audio_harm='harmonic layer 48 kHz', audio_noise='noise layer 48 kHz', audio_wt='wavetable layer',
                   audio_shaper='shaper layer', audio_out='sum of the four through the room (dry + dry * room)'),
               tolerance=dict(raw=2e-3, harm_rel=2e-3, audio_harm=1e-3, audio_noise=1e-3, audio_wt=1e-3, audio_shaper=1e-3,
                              audio_out=2e-3, note='float32 engine against this float64 reference; room by partitioned FFT'))
    cortexfile.write(os.path.join(REFS, name + '.cxref'), hdr, dict(
        inputs=X, f0=f0, raw=raw_all, act=act_all, harm=call['harm'], noise=call['noise'], wt=call['wt'], drive=call['drive'],
        sgain=call['sgain'], sdc=call['sdc'], audio_harm=parts['harmonic'], audio_noise=parts['noise'],
        audio_wt=parts['wavetable'], audio_shaper=parts['shaper'], audio_out=y))


def perf_weights(model, inst_id):
    sd = {k: v.detach().double().numpy() for k, v in model.state_dict().items()}
    w_ih = sd['gru.weight_ih_l0']; b_ih = sd['gru.bias_ih_l0'].copy()
    if model.emb is not None:
        b_ih = b_ih + w_ih[:, P_IN:] @ sd['emb.weight'][inst_id]; w_ih = w_ih[:, :P_IN]
    return {k: v.astype(np.float32) for k, v in {'gru.w_ih': w_ih, 'gru.w_hh': sd['gru.weight_hh_l0'], 'gru.b_ih': b_ih,
            'gru.b_hh': sd['gru.bias_hh_l0'], 'd1.w': sd['d1.weight'], 'd1.b': sd['d1.bias'], 'd2.w': sd['d2.weight'],
            'd2.b': sd['d2.bias']}.items()}


PERF_INPUTS = [
    'x0 pitch / 127 of the current (or last) note', 'x1 gate: 1 while the key is held', 'x2 velocity 0..1',
    'x3 exp(-t_on / 0.05 s)', 'x4 exp(-t_on / 0.5 s)', 'x5 exp(-t_off / 0.05 s), 0 while held',
    'x6 exp(-t_off / 0.5 s), 0 while held', 'x7 legato: the note began within 30 ms of the previous note\'s end',
    'x8 clip((pitch - previous pitch) / 24, -1, 1), 0 for the first note']


def perf_test_notes():
    return [[0.05, 0.3, 57, 0.9], [0.36, 0.2, 60, 0.5], [0.56, 0.6, 64, 1.0], [1.4, 0.4, 52, 0.3]]


def export_performer(ckname, inst_id, fname, shown, licence, source):
    ck = ck_load(ckname)
    p = Performer(64, ck['n_inst']); p.load_state_dict(ck['state']); p.eval()
    T = perf_weights(p, inst_id)
    log = ck['log']
    h = dict(format='cortex', container=1, arch='performer-gru64-v1', name=shown + ' performer', for_model=fname + '.cortex',
             author='Fortuan, Cortex lab (tasks CX-L2, CX-L2b)', version='1.1', created=datetime.date.today().isoformat(),
             licence=licence, source=source, frame_rate=FRAME_RATE, hidden=64, inputs=PERF_INPUTS,
             cents_v=2,   # CX-L2b: trained in real cents (100 x semitones); files without this key need the engine's 100/12
             outputs=dict(cents='tanh(o0) * 2 * %d: cents from the note (f0 = note_hz * 2^(cents / 1200))' % int(CENTS_SCALE),
                          loudness='sigmoid(o1): the decoder input x1 = (dB + 100) / 100'),
             gru=dict(gates='r,z,n', update="h' = (1 - z) * n + z * h", reset_on='note start from silence'),
             use='MIDI play: performer -> f0, x1; x2 = x3 = x4 = 0 (has_timbre 0) -> decoder. Vibrato knob scales cents.',
             training=dict(steps=ck['steps'], seconds=round(ck['seconds']), final_loss=round(float(np.mean([l[1] for l in log[-5:]])), 4)))
    path = os.path.join(MODELS, fname + '.perf.cortex')
    n = cortexfile.write(path, h, T)
    # reference: the test notes through the numpy form
    hh, TT = cortexfile.read(path)
    X, pitch = note_inputs(perf_test_notes(), 500)
    m = refsynth.Model(dict(hidden=64), TT)
    o, _ = m.run(X.astype(np.float64))
    cents = np.tanh(o[:, 0]) * 2 * CENTS_SCALE; loud = 1 / (1 + np.exp(-o[:, 1]))
    with torch.no_grad():
        pc, pl = p(torch.tensor(X[None]), torch.tensor([inst_id]) if p.emb is not None else None)
    diff = float(max(np.abs(pc[0].numpy() * CENTS_SCALE - cents).max() / CENTS_SCALE, np.abs(pl[0].numpy() - loud).max()))
    cortexfile.write(os.path.join(REFS, fname + '.perf.cxref'), dict(format='cxref', model=fname + '.perf.cortex',
                     notes=perf_test_notes(), what=dict(inputs='500 frames x 9', pitch='note per frame (MIDI)',
                     cents='output cents', loud='output x1'), tolerance=dict(cents=1.0, loud=1e-3)),
                     dict(inputs=X, pitch=pitch, cents=cents, loud=loud))
    return dict(bytes=n, torch_vs_numpy=diff, loss=h['training']['final_loss'])


def main():
    os.makedirs(MODELS, exist_ok=True); os.makedirs(REFS, exist_ok=True)
    out = {}
    X, f0 = test_inputs()
    for size, tag in ((128, ''), (64, '-light')):
        bn = 'base%dv2.pt' % size
        if not os.path.exists(os.path.join(WORK, 'ckpt', bn)):
            continue
        ck = ck_load(bn); base = model_from(ck)
        arch = 'ddsp-gru%d-v2' % size
        h = header2(ck, 'Cortex base' + (' (Light)' if tag else ''), arch,
                    'all six starter devices (tools/cortex-lab/make_data.py STARTER)', OWN_LICENCE, V2_BAND_HZ, base=True)
        h['training']['started_from'] = 'base%s.cortex (v2, CX-L2), which started from the v1 base' % tag
        out['base' + tag] = dict(bytes=cortexfile.write(os.path.join(MODELS, 'base%s.cortex' % tag), h, weights2(base)),
                                 loss=h['training']['final_loss'], minutes=round(ck['seconds'] / 60, 1))
        jobs = [(f, k, SHOWN1[k], SOURCE[k], OWN_LICENCE, V2_BAND_HZ, k) for f, k in OWN]
        jobs += [(r, r, sets.SHOWN[r], 'NSynth acoustic %s notes (%s)' % (sets.NSYNTH[r][0], r), sets.NSYNTH_LICENCE,
                  sets.BAND[r], sets.LIKE[r]) for r in REAL]
        for fname, key, shown, source, lic, band, like in jobs:
            tp = '%s%dv2.pt' % (key, size)
            if not os.path.exists(os.path.join(WORK, 'ckpt', tp)):
                continue
            ck2 = ck_load(tp); m2 = model_from(ck2)
            iid = NAMES.index(like)
            Xtr = (sets.load(key)[0][2] if key in REAL else np.load(os.path.join(WORK, 'data', key + '.npz'))['inputs0'])
            T2 = weights2(m2, iid)
            h2 = header2(ck2, shown + (' (Light)' if tag else ''), arch, source, lic, band, units=report_units(m2, Xtr, iid))
            h2['training']['fine_tuned_from'] = 'base%s.cortex (v2)' % tag
            path = os.path.join(MODELS, fname + tag + '.cortex')
            n2 = cortexfile.write(path, h2, T2)
            hh, TT = cortexfile.read(path)
            mm = Decoder2(ck2['hidden'], 0); sd = {k: torch.tensor(np.asarray(v)) for k, v in TT.items()}
            mm.load_any({'gru.weight_ih_l0': sd['gru.w_ih'], 'gru.weight_hh_l0': sd['gru.w_hh'], 'gru.bias_ih_l0': sd['gru.b_ih'],
                         'gru.bias_hh_l0': sd['gru.b_hh'], 'd1.weight': sd['d1.w'], 'd1.bias': sd['d1.b'],
                         'd2.weight': sd['d2.w'], 'd2.bias': sd['d2.b'], 'waves': sd['waves'], 'shape': sd['shape'],
                         'room_raw': sd['room'][None], 'room_wet': torch.zeros(1), 'room_tau': torch.zeros(1)})
            mm.eval()
            out[fname + tag] = dict(bytes=n2, loss=h2['training']['final_loss'], tune_minutes=round(ck2['seconds'] / 60, 1),
                                    torch_vs_numpy=check_same(mm, hh, TT, X, f0))
            if fname in ('proxima-beam', 'psy-bass', 'strings') and (tag == '' or fname == 'proxima-beam'):
                write_ref(fname + tag, hh, TT, X, f0)
    for fname, key, like, lic, src in [(f, k, k, OWN_LICENCE, SOURCE[k]) for f, k in OWN] + \
            [(r, r, sets.LIKE[r], sets.NSYNTH_LICENCE, 'NSynth acoustic notes') for r in REAL]:
        pn = 'perf_%s.pt' % key
        if os.path.exists(os.path.join(WORK, 'ckpt', pn)):
            shown = SHOWN1.get(key) or sets.SHOWN[key]
            out[fname + '.perf'] = export_performer(pn, NAMES.index(like), fname, shown, lic, src)
    if os.path.exists(os.path.join(WORK, 'ckpt', 'perf_base.pt')):   # the Train helper's start point (keeps the embedding)
        ck = ck_load('perf_base.pt'); p = Performer(64, ck['n_inst']); p.load_state_dict(ck['state'])
        sd = {k: v.detach().numpy().astype(np.float32) for k, v in p.state_dict().items()}
        T = {'gru.w_ih': sd['gru.weight_ih_l0'], 'gru.w_hh': sd['gru.weight_hh_l0'], 'gru.b_ih': sd['gru.bias_ih_l0'],
             'gru.b_hh': sd['gru.bias_hh_l0'], 'd1.w': sd['d1.weight'], 'd1.b': sd['d1.bias'], 'd2.w': sd['d2.weight'],
             'd2.b': sd['d2.bias'], 'embed': sd['emb.weight']}
        h = dict(format='cortex', container=1, arch='performer-gru64-v1', name='Cortex base performer', hidden=64, cents_v=2,
                 author='Fortuan, Cortex lab (tasks CX-L2, CX-L2b)', licence=OWN_LICENCE, created=datetime.date.today().isoformat(),
                 inputs=PERF_INPUTS + ['embed: 4 values, row i of tensor "embed" (instrument i)'],
                 instruments=[dict(id=i, key=k) for i, k in enumerate(NAMES)], frame_rate=FRAME_RATE,
                 training=dict(steps=ck['steps'], seconds=round(ck['seconds'])))
        out['base.perf'] = dict(bytes=cortexfile.write(os.path.join(MODELS, 'base.perf.cortex'), h, T))
    json.dump(out, open(os.path.join(REFS, 'export_report.json'), 'w'), indent=1)
    print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()
