# for: task CX-L2 (15 Dec 2026)
# Trains the v2 models (arch ddsp-gru128-v2 / -gru64-v2: harmonic, noise, wavetable, shaper, room; 48 kHz).
#   python3 train2.py base --hidden 128 --init-v1 models/base.cortex --steps 3000 --out base128v2.pt
#   python3 train2.py tune --init base128v2.pt --inst beam --steps 1500 --out beam128v2.pt
#   python3 train2.py tune --init base128v2.pt --set flute --band 8000 --steps 1500 --out flute128v2.pt   (a data set from
#                                                     sets.py: real instruments, Ilja's own recordings)
# The base starts from the v1 base model's decoder (same GRU and dense layers; the 21 new outputs start at zero), so v2 needs
# half the steps. Checkpoints in $CX_WORK/ckpt. Never runs in the app (the app's helper is CX-L3, cortex_train.py).
import argparse, os, time
import numpy as np
import torch
from common import WORK, V2_HOP, V2_SR, V2_BAND_HZ, PRE_FRAMES, N_IN
from ddsp2 import Decoder2, synth2, spectral_loss2, N_OUT2
from make_data import STARTER
import cortexfile

NAMES = [s[0] for s in STARTER]


def load(names):
    D = []
    for nm in names:
        z = np.load(os.path.join(WORK, 'data', nm + '.npz'))
        for i in range(int(z['parts'])):
            D.append((NAMES.index(nm) if nm in NAMES else 0, z['audio48_%d' % i], z['inputs%d' % i], z['f0%d' % i], z['loud%d' % i]))
    return D


def chunks(D, T, P, step=50, quiet_db=-80.0):
    idx = []
    for di, (_, a, x, f0, ld) in enumerate(D):
        F = min(len(x), len(a) // V2_HOP + 1)
        for k in range(P, F - T - 1, step):
            if ld[k:k + T].max() > quiet_db:
                idx.append((di, k))
    return idx


def batch(D, idx, rng, B, T, P, timbre_drop=0.3):
    X, F0, A, I = [], [], [], []
    for j in rng.integers(0, len(idx), B):
        di, k = idx[j]
        iid, a, x, f0, _ = D[di]
        s = k - P
        xx = x[s:k + T + 1].copy()
        if rng.random() < timbre_drop:   # MIDI play has no breath / brightness: teach the "has_timbre = 0" case
            xx[:, 2] = 0; xx[:, 3] = 0; xx[:, 4] = 0
        X.append(xx); F0.append(f0[s:k + T + 1]); A.append(a[s * V2_HOP:(k + T) * V2_HOP]); I.append(iid)
    return (torch.tensor(np.stack(X)), torch.tensor(np.stack(F0), dtype=torch.float32),
            torch.tensor(np.stack(A)), torch.tensor(I))


def from_v1(model, path):
    """copy a v1 .cortex base (GRU, dense layers, embedding) into a v2 decoder; the new outputs start at zero weight"""
    h, T = cortexfile.read(path)
    sd = model.state_dict()
    sd['gru.weight_ih_l0'] = torch.tensor(T['gru.w_ih']); sd['gru.weight_hh_l0'] = torch.tensor(T['gru.w_hh'])
    sd['gru.bias_ih_l0'] = torch.tensor(T['gru.b_ih']); sd['gru.bias_hh_l0'] = torch.tensor(T['gru.b_hh'])
    sd['d1.weight'] = torch.tensor(T['d1.w']); sd['d1.bias'] = torch.tensor(T['d1.b'])
    w = torch.zeros(N_OUT2, model.hidden); b = torch.zeros(N_OUT2)
    w[:129] = torch.tensor(T['d2.w']); b[:129] = torch.tensor(T['d2.b'])
    sd['d2.weight'] = w; sd['d2.bias'] = b
    if 'embed' in T:
        sd['emb.weight'] = torch.tensor(T['embed'])
    model.load_state_dict(sd)


def run(a):
    torch.manual_seed(a.seed); rng = np.random.default_rng(a.seed)
    torch.set_num_threads(a.threads)
    os.makedirs(os.path.join(WORK, 'ckpt'), exist_ok=True)
    if a.mode == 'base':
        model = Decoder2(a.hidden, len(NAMES), seed=a.seed); D = load(NAMES); lr = a.lr or 6e-4
        if a.init_v1:
            from_v1(model, a.init_v1)
    else:
        ck = torch.load(os.path.join(WORK, 'ckpt', a.init))
        model = Decoder2(ck['hidden'], ck['n_inst']); model.load_any(ck['state'])
        if a.set:
            import sets
            D = sets.load(a.set)
            iid = NAMES.index(a.like) if a.like else 0
            D = [(iid,) + d[1:] for d in D]
        else:
            D = load([a.inst]); iid = NAMES.index(a.inst)
        model.keep_room(iid if model.room_raw.shape[0] > 1 else 0)   # a fine-tuned model has one room: this instrument's
        lr = a.lr or 3e-4
    T, P = a.frames, PRE_FRAMES
    idx = chunks(D, T, P)
    opt = torch.optim.Adam(model.parameters(), lr=lr)
    sched = torch.optim.lr_scheduler.CosineAnnealingLR(opt, a.steps, eta_min=lr * 0.05)
    log = []
    t0 = time.time()
    for s in range(1, a.steps + 1):
        x, f0, y, inst = batch(D, idx, rng, a.batch, T, P)
        if a.floor > 0:   # a -100 dBFS floor on the target: digital silence between notes must not dominate the log loss
            y = y + a.floor * torch.randn_like(y)
        raw, _, _ = model(x, inst)
        u = torch.rand(a.batch, T + P + 1, 2 * V2_HOP) * 2 - 1
        ph = torch.rand(a.batch, dtype=torch.float64) * 2 * np.pi
        yh, _, _ = synth2(model, raw, f0, u, inst if a.mode == 'base' else None, ph, band_hz=a.band)
        loss = spectral_loss2(yh[:, P * V2_HOP:], y[:, P * V2_HOP:])
        opt.zero_grad(); loss.backward()
        torch.nn.utils.clip_grad_norm_(model.parameters(), 2.0)
        opt.step(); sched.step()
        if s % 50 == 0 or s == 1:
            el = time.time() - t0
            log.append([s, loss.item(), el])
            print('step %5d  loss %.4f  %.2f s/step  %.1f min' % (s, loss.item(), el / s, el / 60), flush=True)
    torch.save(dict(state=model.state_dict(), hidden=model.hidden, n_inst=model.n_inst, names=NAMES,
                    inst=a.inst or a.set, like=a.like, band_hz=a.band, steps=a.steps, log=log, seconds=time.time() - t0,
                    frames=T, batch=a.batch, data_minutes=sum(len(d[1]) for d in D) / V2_SR / 60, arch_v=2),
               os.path.join(WORK, 'ckpt', a.out))


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('mode', choices=['base', 'tune'])
    p.add_argument('--hidden', type=int, default=128)
    p.add_argument('--steps', type=int, default=3000)
    p.add_argument('--batch', type=int, default=12)
    p.add_argument('--frames', type=int, default=250)
    p.add_argument('--lr', type=float, default=0)
    p.add_argument('--init', default='')
    p.add_argument('--init-v1', default='')
    p.add_argument('--inst', default='')
    p.add_argument('--set', default='', help='a data set from sets.py (real instruments, own recordings)')
    p.add_argument('--like', default='', help='with --set: start from this starter instrument\'s embedding and room')
    p.add_argument('--band', type=float, default=V2_BAND_HZ)
    p.add_argument('--floor', type=float, default=1e-5, help='noise floor added to the target (1e-5 = -100 dBFS); 0 = off (the base runs)')
    p.add_argument('--out', required=True)
    p.add_argument('--seed', type=int, default=1)
    p.add_argument('--threads', type=int, default=2)
    run(p.parse_args())
