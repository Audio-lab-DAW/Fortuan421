# for: task RV-L1 (19 Dec 2026)
# Trains Synapse models on the rendered domains (make_data.py). Spectral loss only (no adversarial stage: CPU training).
#   python3 train.py base  --size std --steps 8000 --out base-std.pt                 (all domains)
#   python3 train.py tune  --size std --init base-std.pt --dom drums --steps 4000 --out drums-std.pt
import argparse, os, time
import numpy as np
import torch
from snps_model import Synapse, mss_loss, R

WORK = os.environ.get('SN_WORK', '/tmp/synapse-work')
DOMS = ('proxima', 'quasar', 'drums')


def load(doms):
    xs = [np.fromfile(os.path.join(WORK, 'data', d + '.f32'), '<f4') for d in doms]
    return xs


def batch(rng, xs, bs, n):
    out = np.zeros((bs, 1, n), np.float32)
    for i in range(bs):
        x = xs[int(rng.integers(len(xs)))]
        for _ in range(8):   # skip near-silent crops most of the time (silence still appears: 1 in 8 is kept as is)
            a = int(rng.integers(0, len(x) - n)); c = x[a:a + n]
            if np.mean(c ** 2) > 1e-5 or rng.random() < 0.12: break
        g = 10 ** (rng.uniform(-12, 3) / 20)    # level spread: the input of a real track is louder or quieter
        out[i, 0] = np.clip(c * g, -1, 1)
    return torch.from_numpy(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('mode'); ap.add_argument('--size', default='std'); ap.add_argument('--steps', type=int, default=8000)
    ap.add_argument('--init'); ap.add_argument('--dom'); ap.add_argument('--out', required=True)
    ap.add_argument('--threads', type=int, default=4); ap.add_argument('--bs', type=int, default=8)
    ap.add_argument('--len', type=int, default=64 * R); ap.add_argument('--lr', type=float, default=1e-3)
    ap.add_argument('--beta', type=float, default=0.01); ap.add_argument('--seed', type=int, default=1)
    a = ap.parse_args()
    torch.set_num_threads(a.threads); torch.manual_seed(a.seed); rng = np.random.default_rng(a.seed)
    xs = load(DOMS if a.mode == 'base' else [a.dom])
    m = Synapse(a.size)
    if a.init:
        m.load_state_dict(torch.load(a.init)['model'])
    opt = torch.optim.Adam(m.parameters(), a.lr, betas=(0.5, 0.9))
    sched = torch.optim.lr_scheduler.CosineAnnealingLR(opt, a.steps, eta_min=a.lr * 0.05)
    t0 = time.time(); avg = None
    warm = 0 if a.init else min(1500, a.steps // 4)
    for step in range(1, a.steps + 1):
        x = batch(rng, xs, a.bs, a.len)
        y, kl, _ = m(x)
        beta = a.beta * min(1.0, max(0.0, (step - warm) / 1000.0)) if warm or not a.init else a.beta
        rec = mss_loss(y, x)
        loss = rec + beta * kl
        opt.zero_grad(); loss.backward(); torch.nn.utils.clip_grad_norm_(m.parameters(), 5.0); opt.step(); sched.step()
        v = np.array([rec.item(), kl.item()]); avg = v if avg is None else avg * 0.98 + v * 0.02
        if step % 100 == 0 or step == a.steps:
            print('%s step %d rec %.4f kl %.2f  %.2f s/step' % (a.out, step, avg[0], avg[1], (time.time() - t0) / step), flush=True)
        if step % 1000 == 0 or step == a.steps:
            torch.save(dict(model=m.state_dict(), size=a.size, step=step, rec=float(avg[0]), kl=float(avg[1]),
                            doms=list(DOMS) if a.mode == 'base' else [a.dom]), os.path.join(WORK, a.out))


if __name__ == '__main__':
    main()
