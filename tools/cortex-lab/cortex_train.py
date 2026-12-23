# for: task CX-L3 (15 Dec 2026)
# cortex-train: the Train page's helper (plan section 3). The shell (desktop/cortex-train.js) downloads it once (frozen by CI
# into one folder per platform, .github/workflows/cortex-train.yml) and starts it for a training job:
#   cortex-train --base PATH/base.cortex --perf PATH/base.perf.cortex --input A.wav B.wav DIR ... --out DIR --name "My cello"
#                [--minutes 10] [--size auto|full|light] [--device auto|mps|cpu] [--like talk] [--snapshot-every 60]
# What it does: labels the recordings (SwiftF0 + the Studio tracker, the same labels as the lab), fine-tunes the base decoder
# (all layers, its own room) and the base performer on them, and writes "listen now" snapshots and the final model as .cortex
# files (the lab's v2 format, docs/cortex-dsp.md section 7).
# Talks JSON lines on stdout: {"t":"start"|"label"|"progress"|"snapshot"|"paused"|"resumed"|"done"|"error", ...}
# Reads commands on stdin, one per line: pause | resume | stop. The shell sends pause when the song plays (Ilja's rule: sound
# never stutters), so nothing trains while playing; the process also runs at low priority with half the cores.
import argparse, copy, datetime, json, os, sys, threading, time
import numpy as np


def say(**k):
    sys.stdout.write(json.dumps(k) + '\n'); sys.stdout.flush()


class Control:
    """stdin commands from the shell, read on a side thread"""

    def __init__(self, listen=True):
        self.paused = False; self.stopped = False; self.cv = threading.Condition()
        self.waited = 0.0   # seconds spent paused: they do not count as training time
        if listen:
            threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in sys.stdin:
            c = line.strip().lower()
            with self.cv:
                if c == 'pause':
                    self.paused = True; say(t='paused')
                elif c == 'resume':
                    self.paused = False; say(t='resumed')
                elif c == 'stop':
                    self.stopped = True
                self.cv.notify_all()
        with self.cv:          # the shell went away: stop
            self.stopped = True; self.cv.notify_all()

    def wait(self):
        """blocks while paused; True when the job must stop"""
        with self.cv:
            t = time.time()
            while self.paused and not self.stopped:
                self.cv.wait(0.5)
            self.waited += time.time() - t
            return self.stopped


def low_priority():
    try:
        if os.name == 'nt':
            import ctypes
            ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), 0x00000040)  # IDLE: only what the song leaves over
        else:
            os.nice(10)
    except Exception:
        pass


def wav_files(inputs):
    out = []
    for p in inputs:
        if os.path.isdir(p):
            out += [os.path.join(p, n) for n in sorted(os.listdir(p)) if n.lower().endswith('.wav')]
        elif p.lower().endswith('.wav'):
            out.append(p)
    return out


def decoder_from_cortex(path, torch):
    import cortexfile
    from ddsp2 import Decoder2
    h, T = cortexfile.read(path)
    n_inst = T['embed'].shape[0] if 'embed' in T else 0
    m = Decoder2(h['hidden'], n_inst)
    room = np.asarray(T['room']); room = room if room.ndim == 2 else room[None]
    sd = {'gru.weight_ih_l0': T['gru.w_ih'], 'gru.weight_hh_l0': T['gru.w_hh'], 'gru.bias_ih_l0': T['gru.b_ih'],
          'gru.bias_hh_l0': T['gru.b_hh'], 'd1.weight': T['d1.w'], 'd1.bias': T['d1.b'], 'd2.weight': T['d2.w'],
          'd2.bias': T['d2.b'], 'waves': T['waves'], 'shape': T['shape'], 'room': room}
    if n_inst:
        sd['emb.weight'] = T['embed']
    m.load_any({k: torch.tensor(np.asarray(v)) for k, v in sd.items()})   # the stored impulse becomes the bounded room's start
    return h, m


def main():
    ap = argparse.ArgumentParser(prog='cortex-train')
    ap.add_argument('--base', required=True); ap.add_argument('--perf', default='')
    ap.add_argument('--input', nargs='+', required=True); ap.add_argument('--out', required=True)
    ap.add_argument('--name', default='My model'); ap.add_argument('--minutes', type=float, default=10.0)
    ap.add_argument('--size', default='auto', choices=['auto', 'full', 'light'])
    ap.add_argument('--device', default='auto', choices=['auto', 'mps', 'cpu'])
    ap.add_argument('--like', default='talk'); ap.add_argument('--snapshot-every', type=float, default=60.0)
    ap.add_argument('--max-steps', type=int, default=0, help='for tests: stop after this many steps')
    ap.add_argument('--no-stdin', action='store_true', help='for tests: no commands on stdin (its end does not stop the job)')
    a = ap.parse_args()
    low_priority()
    ctl = Control(not a.no_stdin)
    try:
        run(a, ctl)
    except Exception as e:   # one clear line for the Train page
        say(t='error', msg=str(e)[:400])
        sys.exit(1)


def run(a, ctl):
    import torch
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from common import V2_SR, V2_HOP, PRE_FRAMES, V2_BAND_HZ, resample, read_wav
    from ddsp2 import synth2, spectral_loss2
    from features import train_features
    from make_data import STARTER
    import cortexfile, sets
    names = [s[0] for s in STARTER]
    cores = os.cpu_count() or 2
    torch.set_num_threads(max(1, cores // 2))
    dev = 'cpu'
    if a.device in ('auto', 'mps') and getattr(torch.backends, 'mps', None) and torch.backends.mps.is_available():
        dev = 'mps'
    base_path = a.base
    if a.size == 'light' or (a.size == 'auto' and dev == 'cpu'):
        lp = a.base.replace('base.cortex', 'base-light.cortex')
        if os.path.exists(lp):
            base_path = lp
    files = wav_files(a.input)
    if not files:
        raise RuntimeError('no .wav files in the input')
    say(t='start', files=len(files), device=dev, base=os.path.basename(base_path), threads=torch.get_num_threads())
    # 1. labels
    from swift_f0 import SwiftF0
    sw = SwiftF0(threads=max(1, cores // 2))
    D, perf_data, secs = [], [], 0.0
    for i, fn in enumerate(files):
        if ctl.wait():
            say(t='done', stopped=True); return
        x, sr = read_wav(fn)
        if np.abs(x).max() > 0.99:
            x = x * (0.9 / np.abs(x).max())
        x48 = resample(x, sr, V2_SR)
        inp, f0, loud = train_features(x48, V2_SR, sw, None, sweeps=True)
        if len(inp) < PRE_FRAMES + 252:
            continue
        D.append((0, x48.astype(np.float32), inp, f0, loud))
        perf_data.append((f0, loud))
        secs += len(x) / sr
        say(t='label', i=i + 1, n=len(files), seconds=round(secs, 1))
    if not D:
        raise RuntimeError('the recordings are too short (each needs at least 1.5 s)')
    band = min(V2_BAND_HZ, 0.4167 * min(read_wav(f)[1] for f in files))   # 20 kHz from 48 kHz audio, 8 kHz from 16 kHz
    # 2. decoder fine-tune
    h0, model = decoder_from_cortex(base_path, torch)
    iid = names.index(a.like) if a.like in names else 0
    model.keep_room(iid if model.room_raw.shape[0] > 1 else 0)
    model.to(dev)
    import train2
    T, P, B = 250, PRE_FRAMES, 8
    idx = train2.chunks(D, T, P)
    rng = np.random.default_rng(1)
    opt = torch.optim.Adam(model.parameters(), lr=3e-4)
    t0 = time.time() - ctl.waited; last_snap = time.time(); step = 0; budget = a.minutes * 60.0; losses = []
    out_dir = a.out; os.makedirs(out_dir, exist_ok=True)
    while True:
        if ctl.wait():
            break
        x, f0, y, _ = train2.batch(D, idx, rng, B, T, P)
        x, f0, y = x.float(), f0.float(), y.float()   # task CXB: Apple's GPU (MPS) takes no float64
        y = y + 1e-5 * torch.randn_like(y)          # the -100 dBFS floor of train2.py (silence must not decide the loss)
        inst = torch.full((B,), iid, dtype=torch.long)
        raw, _, _ = model(x.to(dev), inst.to(dev))
        u = torch.rand(B, T + P + 1, 2 * V2_HOP, device=dev) * 2 - 1
        yh, _, _ = synth2(model, raw, f0.to(dev), u, None, None, band_hz=band)
        loss = train2.train_loss(yh[:, P * V2_HOP:], y.to(dev)[:, P * V2_HOP:])   # CX-L2b loss (low band + level)
        opt.zero_grad(); loss.backward(); torch.nn.utils.clip_grad_norm_(model.parameters(), 2.0); opt.step()
        step += 1; losses.append(loss.item())
        el = time.time() - t0 - ctl.waited
        if step % 10 == 0 or step == 1:
            sps = el / step
            say(t='progress', step=step, loss=round(float(np.mean(losses[-10:])), 3), sec_per_step=round(sps, 3),
                eta_s=round(max(0.0, budget - el)))
        if time.time() - last_snap > a.snapshot_every:
            last_snap = time.time()
            p = save(model, h0, iid, a, out_dir, 'snapshot', band, step, el, losses, secs, torch)
            say(t='snapshot', path=p, step=step)
        if el > budget or (a.max_steps and step >= a.max_steps):
            break
    path = save(model, h0, iid, a, out_dir, 'model', band, step, time.time() - t0 - ctl.waited, losses, secs, torch)
    # 3. performer (seconds, not minutes): notes found in the recordings, fine-tuned from the base performer
    perf_path = ''
    if a.perf and os.path.exists(a.perf):
        perf_path = train_performer(a, perf_data, iid, out_dir, torch, ctl)
    say(t='done', path=path, performer=perf_path, steps=step, seconds=round(time.time() - t0 - ctl.waited), stopped=ctl.stopped)


def save(model, h0, iid, a, out_dir, kind, band, step, el, losses, secs, torch):
    import cortexfile
    import export2
    m = copy.deepcopy(model).to('cpu')   # a copy: .to() moves the model itself, and the next step on the Mac's GPU then failed
    T = export2.weights2(m, iid)
    if T['room'].ndim == 2:
        T['room'] = T['room'][0]
    h = dict(h0)
    for k in ('instruments',):
        h.pop(k, None)
    h['inputs'] = h['inputs'][:5]
    h.update(name=a.name, author='Trained on this computer (Train page)', version='1.0', created=datetime.date.today().isoformat(),
             licence='Your own recordings: yours to keep and share.', source='%.1f s of recordings' % secs,
             band_hz=band, report_units=[])
    h['training'] = dict(steps=step, seconds=round(el), final_loss=round(float(np.mean(losses[-10:])), 4),
                         fine_tuned_from=os.path.basename(a.base), helper='cortex-train 1')
    p = os.path.join(out_dir, '%s.cortex' % kind)
    tmp = p + '.part'
    cortexfile.write(tmp, h, T)
    os.replace(tmp, p)          # the page never reads a half-written file
    return p


def train_performer(a, perf_data, iid, out_dir, torch, ctl):
    import cortexfile
    from performer import Performer, note_inputs, targets, P_IN
    from sets import notes_from_labels
    import export2
    h, T = cortexfile.read(a.perf)
    n_inst = T['embed'].shape[0] if 'embed' in T else 0
    p = Performer(64, n_inst)
    sd = {'gru.weight_ih_l0': T['gru.w_ih'], 'gru.weight_hh_l0': T['gru.w_hh'], 'gru.bias_ih_l0': T['gru.b_ih'],
          'gru.bias_hh_l0': T['gru.b_hh'], 'd1.weight': T['d1.w'], 'd1.bias': T['d1.b'], 'd2.weight': T['d2.w'], 'd2.bias': T['d2.b']}
    if n_inst:
        sd['emb.weight'] = T['embed']
    p.load_state_dict({k: torch.tensor(np.asarray(v)) for k, v in sd.items()})
    D = []
    for f0, loud in perf_data:
        X, pitch = note_inputs(notes_from_labels(f0, loud), len(f0))
        c, l = targets(f0, loud, pitch)
        D.append((X, c, l))
    opt = torch.optim.Adam(p.parameters(), lr=6e-4); rng = np.random.default_rng(2); Tn = 400
    for s in range(300):
        if ctl.wait():
            break
        X, C, L = [], [], []
        for _ in range(16):
            x, c, l = D[rng.integers(len(D))]
            k = int(rng.integers(0, max(1, len(x) - Tn)))
            seg = lambda v: np.pad(v[k:k + Tn], [(0, Tn - len(v[k:k + Tn]))] + [(0, 0)] * (v.ndim - 1))
            X.append(seg(x)); C.append(seg(c)); L.append(seg(l))
        X = torch.tensor(np.stack(X)); C = torch.tensor(np.stack(C)); L = torch.tensor(np.stack(L))
        pc, pl = p(X, torch.full((16,), iid, dtype=torch.long) if n_inst else None)
        w = (L > 0.4).float()
        loss = (w * (pc - C).abs()).sum() / (w.sum() + 1) + (pl - L).abs().mean()
        opt.zero_grad(); loss.backward(); opt.step()
    Tp = export2.perf_weights(p, iid)
    hh = dict(h); hh.pop('instruments', None)
    hh.update(cents_v=2,   # targets() trains real cents since CX-L2b (docs/cortex-dsp.md 7.6)
              name=a.name + ' performer', for_model='model.cortex', licence='Your own recordings.', created=datetime.date.today().isoformat())
    path = os.path.join(out_dir, 'model.perf.cortex')
    cortexfile.write(path + '.part', hh, Tp); os.replace(path + '.part', path)
    return path


if __name__ == '__main__':
    main()
