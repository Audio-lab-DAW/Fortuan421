# for: task CX-L1 (15 Dec 2026)
# Trains the base model on the whole starter set (one instrument embedding each), or fine-tunes the base on one instrument.
#   python3 train.py base  --hidden 128 --steps 4000 --out base128.pt
#   python3 train.py tune  --init base128.pt --inst beam --steps 1500 --out beam128.pt
# Never runs inside the app (plan section 3: the app's own helper is CX-L3). Checkpoints live in $CX_WORK/ckpt.
import argparse, json, os, time
import numpy as np
import torch
from common import WORK, TRAIN_HOP, N_IN
from ddsp import Decoder, synth, spectral_loss
from make_data import STARTER

NAMES = [s[0] for s in STARTER]


def load(names):
    D = []
    for nm in names:
        z = np.load(os.path.join(WORK, 'data', nm + '.npz'))
        for i in range(int(z['parts'])):
            D.append((NAMES.index(nm), z['audio%d' % i], z['inputs%d' % i], z['f0%d' % i], z['loud%d' % i]))
    return D


def chunks(D, T, step=50, quiet_db=-80.0):
    idx = []
    for di, (_, a, x, f0, ld) in enumerate(D):
        F = min(len(x), len(a) // TRAIN_HOP + 1)
        for k in range(0, F - T - 1, step):
            if ld[k:k + T].max() > quiet_db:
                idx.append((di, k))
    return idx


def batch(D, idx, rng, B, T, timbre_drop=0.3):
    X, F0, A, I = [], [], [], []
    for j in rng.integers(0, len(idx), B):
        di, k = idx[j]
        iid, a, x, f0, _ = D[di]
        xx = x[k:k + T + 1].copy()
        if rng.random() < timbre_drop:   # MIDI play has no breath / brightness: teach the "has_timbre = 0" case
            xx[:, 2] = 0; xx[:, 3] = 0; xx[:, 4] = 0
        X.append(xx); F0.append(f0[k:k + T + 1]); A.append(a[k * TRAIN_HOP:(k + T) * TRAIN_HOP]); I.append(iid)
    return (torch.tensor(np.stack(X)), torch.tensor(np.stack(F0), dtype=torch.float32),
            torch.tensor(np.stack(A)), torch.tensor(I))


def run(a):
    torch.manual_seed(a.seed); rng = np.random.default_rng(a.seed)
    torch.set_num_threads(a.threads)
    os.makedirs(os.path.join(WORK, 'ckpt'), exist_ok=True)
    if a.mode == 'base':
        model = Decoder(a.hidden, len(NAMES)); D = load(NAMES); lr = a.lr or 1e-3
    else:
        ck = torch.load(os.path.join(WORK, 'ckpt', a.init))
        model = Decoder(ck['hidden'], ck['n_inst']); model.load_state_dict(ck['state'])
        D = load([a.inst]); lr = a.lr or 3e-4
    T = a.frames
    idx = chunks(D, T)
    opt = torch.optim.Adam(model.parameters(), lr=lr)
    sched = torch.optim.lr_scheduler.CosineAnnealingLR(opt, a.steps, eta_min=lr * 0.05)
    log = []
    t0 = time.time()
    for s in range(1, a.steps + 1):
        x, f0, y, inst = batch(D, idx, rng, a.batch, T)
        raw, _, _ = model(x, inst)
        u = torch.rand(a.batch, T + 1, 2 * TRAIN_HOP) * 2 - 1
        ph = torch.rand(a.batch, dtype=torch.float64) * 2 * np.pi
        yh, _, _ = synth(raw, f0, u, ph)
        loss = spectral_loss(yh, y)
        opt.zero_grad(); loss.backward()
        torch.nn.utils.clip_grad_norm_(model.parameters(), 2.0)
        opt.step(); sched.step()
        if s % 50 == 0 or s == 1:
            el = time.time() - t0
            log.append([s, loss.item(), el])
            print('step %5d  loss %.4f  %.2f s/step  %.1f min' % (s, loss.item(), el / s, el / 60), flush=True)
    torch.save(dict(state=model.state_dict(), hidden=model.hidden, n_inst=model.n_inst, names=NAMES,
                    inst=a.inst, steps=a.steps, log=log, seconds=time.time() - t0, frames=T, batch=a.batch,
                    data_minutes=sum(len(d[1]) for d in D) / 24000 / 60),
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
    p.add_argument('--inst', default='')
    p.add_argument('--out', required=True)
    p.add_argument('--seed', type=int, default=1)
    p.add_argument('--threads', type=int, default=4)
    run(p.parse_args())
