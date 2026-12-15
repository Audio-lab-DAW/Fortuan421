# for: task CX-L2 (15 Dec 2026)
# The performer: a small GRU (64) that turns MIDI notes into the pitch and loudness curves a player (or the device) would make:
# scoops, sweeps, vibrato, swells, attack and release shapes. Its output feeds the Cortex decoder in place of the tracker
# (MIDI play, has_timbre = 0). Trained on the same renders as the decoders: note list in, labelled f0 and loudness out.
#   python3 performer.py base --steps 4000 --out perf_base.pt
#   python3 performer.py tune --init perf_base.pt --inst beam --steps 1500 --out perf_beam.pt
#   python3 performer.py tune --init perf_base.pt --set flute --like talk --out perf_flute.pt
# Contract (docs/cortex-dsp.md 7.6): inputs per frame (9), outputs 2: cents from the note, loudness (model input x1 scale).
import argparse, json, math, os, time
import numpy as np
import torch
import torch.nn as nn
from common import WORK, FRAME_RATE, hz_to_midi
from make_data import STARTER

NAMES = [s[0] for s in STARTER]
P_IN = 9
EMB = 4
CENTS_SCALE = 2400.0


def note_inputs(notes, frames, legato_s=0.03):
    """notes [[start s, len s, midi, velocity], ...] (monophonic) -> (frames, 9) performer inputs and the note pitch per frame.
    x0 pitch/127 of the current (or last) note, x1 gate, x2 velocity, x3 exp(-t_on/0.05), x4 exp(-t_on/0.5),
    x5 exp(-t_off/0.05), x6 exp(-t_off/0.5) (0 while held; t_off since the release), x7 legato (the note began within 30 ms of
    the previous one's end), x8 clip((pitch - previous pitch)/24, -1, 1). Frame k = time k/250 s; a note starting at s counts
    from frame ceil(s * 250)."""
    X = np.zeros((frames, P_IN), np.float32)
    pitch = np.zeros(frames)
    ns = sorted(notes)
    t = np.arange(frames) / FRAME_RATE
    prev_p, prev_end = None, -9.0
    for i, (st, ln, p, v) in enumerate(ns):
        end = st + ln
        nxt = ns[i + 1][0] if i + 1 < len(ns) else 1e9
        sel = (t >= st) & (t < nxt)
        ton = t[sel] - st
        held = ton < ln
        toff = np.where(held, 0.0, ton - ln)
        X[sel, 0] = p / 127.0
        X[sel, 1] = held
        X[sel, 2] = v
        X[sel, 3] = np.exp(-ton / 0.05); X[sel, 4] = np.exp(-ton / 0.5)
        X[sel, 5] = np.where(held, 0.0, np.exp(-toff / 0.05)); X[sel, 6] = np.where(held, 0.0, np.exp(-toff / 0.5))
        X[sel, 7] = 1.0 if (prev_p is not None and st - prev_end < legato_s) else 0.0
        X[sel, 8] = np.clip((p - prev_p) / 24.0, -1, 1) if prev_p is not None else 0.0
        pitch[sel] = p
        prev_p, prev_end = p, end
    return X, pitch


class Performer(nn.Module):
    def __init__(self, hidden=64, n_inst=0):
        super().__init__()
        self.hidden, self.n_inst = hidden, n_inst
        self.emb = nn.Embedding(n_inst, EMB) if n_inst else None
        self.gru = nn.GRU(P_IN + (EMB if n_inst else 0), hidden, batch_first=True)
        self.d1 = nn.Linear(hidden + P_IN, hidden)
        self.d2 = nn.Linear(hidden, 2)

    def forward(self, x, inst=None):
        xin = x
        if self.emb is not None:
            xin = torch.cat([x, self.emb(inst)[:, None, :].expand(-1, x.shape[1], -1)], -1)
        g, _ = self.gru(xin)
        a = torch.relu(self.d1(torch.cat([g, x], -1)))
        o = self.d2(a)
        # cents: tanh * 2400 (four octaves of sweep at most); loudness: sigmoid, the decoder's x1 = (dB + 100) / 100
        return torch.tanh(o[..., 0]) * 2.0, torch.sigmoid(o[..., 1])


def targets(f0, loud, pitch):
    # cents = 100 x semitones (CX-L2b fix: CX-L2 used 1200 * semitones / 100, 8.33x too small, and the engine made up for it
    # with a 100/12 factor; performers from CX-L2b on are trained in real cents, so the engine plays tanh(o0) * 4800 as is)
    cents = np.where(pitch > 0, 100.0 * (hz_to_midi(np.maximum(f0, 1.0)) - pitch), 0.0)
    return np.clip(cents / CENTS_SCALE, -1.99, 1.99).astype(np.float32), np.clip((loud + 100) / 100, 0, 1).astype(np.float32)


def load_starter(names):
    D = []
    for nm in names:
        z = np.load(os.path.join(WORK, 'data', nm + '.npz'))
        s = STARTER[NAMES.index(nm)]
        for i, pk in enumerate(s[2]):
            job = json.load(open(os.path.join(WORK, 'render', '%s_%s.json' % (nm, pk))))
            f0 = z['f0%d' % i]; loud = z['loud%d' % i]
            X, pitch = note_inputs(job['notes'], len(f0))
            c, l = targets(f0, loud, pitch)
            D.append((NAMES.index(nm), X, c, l))
    return D


def run(a):
    torch.manual_seed(a.seed); rng = np.random.default_rng(a.seed); torch.set_num_threads(a.threads)
    if a.mode == 'base':
        model = Performer(64, len(NAMES)); D = load_starter(NAMES); lr = 2e-3
    else:
        ck = torch.load(os.path.join(WORK, 'ckpt', a.init))
        model = Performer(64, ck['n_inst']); model.load_state_dict(ck['state']); lr = 6e-4
        if a.set:
            import sets
            iid = NAMES.index(a.like) if a.like else 0
            D = [(iid,) + d for d in sets.load_performer(a.set)]
        else:
            D = load_starter([a.inst])
    T, B = 500, 32
    idx = [(di, k) for di, d in enumerate(D) for k in range(0, len(d[1]) - T, 25)]
    opt = torch.optim.Adam(model.parameters(), lr=lr)
    sched = torch.optim.lr_scheduler.CosineAnnealingLR(opt, a.steps, eta_min=lr * 0.05)
    t0 = time.time(); log = []
    for s in range(1, a.steps + 1):
        X, C, L, I = [], [], [], []
        for j in rng.integers(0, len(idx), B):
            di, k = idx[j]; iid, x, c, l = D[di]
            X.append(x[k:k + T]); C.append(c[k:k + T]); L.append(l[k:k + T]); I.append(iid)
        X = torch.tensor(np.stack(X)); C = torch.tensor(np.stack(C)); L = torch.tensor(np.stack(L)); I = torch.tensor(I)
        pc, pl = model(X, I)
        w = (L > 0.4).float()                     # pitch matters where the sound is louder than -60 dB
        loss = (w * (pc - C).abs()).sum() / (w.sum() + 1) + (pl - L).abs().mean()
        opt.zero_grad(); loss.backward(); opt.step(); sched.step()
        if s % 100 == 0 or s == 1:
            log.append([s, loss.item(), time.time() - t0])
            print('step %5d  loss %.4f  %.1f min' % (s, loss.item(), (time.time() - t0) / 60), flush=True)
    torch.save(dict(state=model.state_dict(), n_inst=model.n_inst, names=NAMES, inst=a.inst or a.set, steps=a.steps, log=log,
                    seconds=time.time() - t0), os.path.join(WORK, 'ckpt', a.out))


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('mode', choices=['base', 'tune'])
    p.add_argument('--steps', type=int, default=4000)
    p.add_argument('--init', default='')
    p.add_argument('--inst', default='')
    p.add_argument('--set', default='')
    p.add_argument('--like', default='')
    p.add_argument('--out', required=True)
    p.add_argument('--seed', type=int, default=1)
    p.add_argument('--threads', type=int, default=1)
    run(p.parse_args())
