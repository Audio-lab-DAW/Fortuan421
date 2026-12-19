# for: task RV-L1 (19 Dec 2026)
# Writes Synapse models (.cortex container, arch snps-v1) and the engine's reference bundles (.cxref).
#   python3 export.py CHECKPOINT.pt ID "Shown name" [--ref]
# The PCA of the latent means over the model's own training audio orders the latent directions by how much they move
# (Shape 1 = the strongest); docs/synapse-dsp.md section 4.
import argparse, json, os, sys
import numpy as np
import torch
torch.set_num_threads(1)
LAB = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(LAB, '..', 'cortex-lab'))
import cortexfile
from snps_model import Synapse, pqmf_banks, R, M, ARCH, SIZES

WORK = os.environ.get('SN_WORK', '/tmp/synapse-work')


def lcg_noise(nframes, seed=0x5EA5E421):
    """the engine's noise: s = s * 1664525 + 1013904223 (uint32), value = (s >> 8) / 2^23 - 1, band-major per band frame"""
    out = np.zeros((M, nframes), np.float32); s = seed
    for j in range(nframes):
        for b in range(M):
            s = (s * 1664525 + 1013904223) & 0xffffffff
            out[b, j] = np.float32((s >> 8) * (1.0 / 8388608.0) - 1.0)
    return out


def pca(m, doms, seconds=90):
    mus = []
    with torch.no_grad():
        for d in doms:
            x = np.fromfile(os.path.join(WORK, 'data', d + '.f32'), '<f4')
            n = min(len(x), seconds * 48000) // (64 * R) * (64 * R)
            xb = torch.from_numpy(x[:n].copy()).view(-1, 1, 64 * R)
            for i in range(0, len(xb), 16):
                mu, _ = m.encode(xb[i:i + 16]); mus.append(mu.permute(0, 2, 1).reshape(-1, m.z).numpy())
    Z = np.concatenate(mus).astype(np.float64)
    mean = Z.mean(0); C = np.cov((Z - mean).T)
    ev, U = np.linalg.eigh(C); o = np.argsort(ev)[::-1]; ev, U = ev[o], U[:, o]
    for j in range(U.shape[1]):     # sign: the largest entry positive (repeatable exports)
        if U[np.argmax(np.abs(U[:, j])), j] < 0: U[:, j] *= -1
    std = np.sqrt(np.maximum(ev, 1e-8))
    return mean, U, std, ev / ev.sum()


def controls(mu, mean, U, std, shape=(0, 0, 0, 0), width=1.0):
    """the engine's PCA controls (synapse_nn.h decode): z' = U^T (mu - mean) / std, z'' = z' width + shape, z = mean + U std z''"""
    mu = mu.double(); z = mu.shape[1]
    Ut = torch.tensor(U); s = torch.tensor(std); mn = torch.tensor(mean).view(1, z, 1)
    zp = torch.einsum('ij,bit->bjt', Ut, mu - mn) / s.view(1, z, 1)
    sh = torch.zeros(z, dtype=torch.float64); sh[:4] = torch.tensor(shape, dtype=torch.float64)
    zc = zp * width + sh.view(1, z, 1)
    return (mn + torch.einsum('ij,bjt->bit', Ut * s.view(1, z), zc)).float()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('ckpt'); ap.add_argument('id'); ap.add_argument('name'); ap.add_argument('--ref', action='store_true')
    a = ap.parse_args()
    ck = torch.load(os.path.join(WORK, a.ckpt) if not os.path.exists(a.ckpt) else a.ckpt)
    m = Synapse(ck['size']); m.load_state_dict(ck['model']); m.eval()
    mean, U, std, share = pca(m, ck['doms'])
    ana, syn = pqmf_banks()
    T = {'pq.ana': ana, 'pq.syn': syn}
    for k, v in m.state_dict().items():
        if k.startswith('pq.'): continue
        T[k] = v.numpy()
    T['pca.mean'] = mean; T['pca.U'] = U; T['pca.std'] = std
    head = dict(arch=ARCH, id=a.id, name=a.name, size=ck['size'], z=m.z, ch=list(SIZES[ck['size']]['ch']), sr=48000,
                block=R, bands=M, taps=128, latency=240 + 127, noise_bias=-5.0, domains=ck['doms'], steps=ck['step'],
                train_loss=round(ck['rec'], 4), pca_share=[round(float(v), 4) for v in share],
                licence='Fortuan (open source); trained only on renders of Fortuan devices; no third-party code or weights',
                trained='2026-12-19')
    os.makedirs(os.path.join(LAB, 'models'), exist_ok=True)
    nb = cortexfile.write(os.path.join(LAB, 'models', a.id + '.cortex'), head, T)
    print('%s: %d bytes, %d parameters, PCA share %s' % (a.id, nb, sum(v.numel() for v in m.parameters()), head['pca_share'][:4]))
    if a.ref:   # engine reference: 1.5 s of the model's own audio (and a sine sweep) through torch, noise = the engine's LCG
        x = np.fromfile(os.path.join(WORK, 'data', ck['doms'][0] + '.f32'), '<f4')[48000 * 30:48000 * 30 + 72 * R].copy()
        t = np.arange(len(x)) / 48000.0
        x[len(x) // 2:] += 0.2 * np.sin(2 * np.pi * (200 + 900 * t[len(x) // 2:]) * t[len(x) // 2:]).astype(np.float32)
        xt = torch.from_numpy(x).view(1, 1, -1)
        nz = torch.from_numpy(lcg_noise(len(x) // M)).unsqueeze(0)
        R_ = {'input': x}
        with torch.no_grad():
            mu, _ = m.encode(xt)
            for tag, sh, w in (('y0', (0, 0, 0, 0), 1.0), ('y1', (1.5, -1.0, 0.5, 2.0), 0.6)):
                zl = controls(mu, mean, U, std, sh, w)
                R_[tag] = m.pq.synthesis(m.decode_bands(zl, noise=nz))[0, 0].numpy()
            R_['mu'] = mu[0].numpy()
        os.makedirs(os.path.join(LAB, 'refs'), exist_ok=True)
        cortexfile.write(os.path.join(LAB, 'refs', a.id + '.cxref'), dict(kind='snps-ref', model=a.id, shape1=[1.5, -1.0, 0.5, 2.0], width1=0.6,
                         delay=240, note='engine output at sample n + 240 = y[n] (synapse_nn.h)'), R_)
        print('ref written')


if __name__ == '__main__':
    main()
