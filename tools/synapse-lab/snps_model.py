# for: task RV-L1 (19 Dec 2026)
# Synapse's network: a causal, RAVE-family audio autoencoder written from the papers only (RAVE, Caillon & Esling 2021;
# BRAVE, Caspe et al. 2025: causal convolutions, small blocks). No code was copied from RAVE or BRAVE (CC BY-NC 4.0).
# Every layer is causal so the engine can run it as a stream (docs/synapse-dsp.md has the exact form; the numpy streaming
# copy is refsynth.py, the C++ copy native/instruments/synapse.cpp).
#
#   48 kHz mono -> PQMF analysis (16 bands, 128 taps) -> 16 band signals at 3 kHz
#   encoder: causal conv k7 -> [residual block, strided causal conv (kernel 2r, stride r)] x 3 (r = 2, 2, 4) -> conv k3
#            -> mean (and log variance while training) of Z latent numbers, 187.5 a second (one per 256 samples)
#   decoder: causal conv k3 -> [transposed conv (kernel 2r, stride r, the causal half), residual block] x 3 (r = 4, 2, 2)
#            -> wave (tanh) x amplitude (sigmoid) + noise gain (softplus) x white noise, per band -> PQMF synthesis
# Delay from input to output: one latent block (256) + the two PQMF filters (127) = 383 samples, 8.0 ms at 48 kHz.
import math
import numpy as np
import torch
import torch.nn as nn
import torch.nn.functional as F

SR = 48000
M = 16            # bands
TAPS = 128        # PQMF prototype length
RATIOS = (2, 2, 4)
R = M * int(np.prod(RATIOS))   # 256 samples per latent frame
SLOPE = 0.2       # LeakyReLU slope
ARCH = 'snps-v1'
SIZES = {'std': dict(ch=(48, 64, 96, 128), z=8), 'light': dict(ch=(24, 32, 48, 64), z=8)}


# ---- PQMF (cosine-modulated filter bank; prototype = Kaiser-windowed sinc, cut-off searched so that neighbouring bands
#      add up flat, the classic near-perfect-reconstruction design) ----
def pqmf_proto(m=M, taps=TAPS, beta=9.0):
    n = np.arange(taps) - (taps - 1) / 2.0
    w = np.kaiser(taps, beta)
    best = None
    for wc in np.linspace(0.5 / m, 1.5 / m, 2001) * np.pi:
        h = np.sinc(wc * n / np.pi) * wc / np.pi * w
        H = np.abs(np.fft.rfft(h, 8192)) ** 2
        k = len(H) // (2 * m)                   # pi / (2m) .. check flatness of |H(w)|^2 + |H(pi/m - w)|^2 on [0, pi/m]
        s = H[:2 * k] + H[2 * k::-1][:2 * k]
        err = np.max(np.abs(s - 1.0))
        if best is None or err < best[0]:
            best = (err, h)
    return best[1]


def pqmf_banks(m=M, taps=TAPS):
    h = pqmf_proto(m, taps)
    n = np.arange(taps) - (taps - 1) / 2.0
    ana = np.zeros((m, taps)); syn = np.zeros((m, taps))
    for k in range(m):
        ph = (2 * k + 1) * np.pi / (2 * m) * n
        ana[k] = 2 * h * np.cos(ph + (-1) ** k * np.pi / 4)
        syn[k] = 2 * h * np.cos(ph - (-1) ** k * np.pi / 4)
    return ana, syn


class PQMF(nn.Module):
    def __init__(self):
        super().__init__()
        a, s = pqmf_banks()
        self.register_buffer('ana', torch.tensor(a[:, ::-1].copy(), dtype=torch.float32).unsqueeze(1))   # conv1d = correlation
        self.register_buffer('syn', torch.tensor(s[:, ::-1].copy(), dtype=torch.float32).unsqueeze(0))

    def analysis(self, x):          # x: B x 1 x T (T a multiple of M) -> B x M x T/M, causal
        return F.conv1d(F.pad(x, (TAPS - 1, 0)), self.ana, stride=M)

    def synthesis(self, b):         # b: B x M x T/M -> B x 1 x T, causal
        B, m, t = b.shape
        up = torch.zeros(B, m, t * M, device=b.device, dtype=b.dtype)
        up[:, :, ::M] = b * M
        return F.conv1d(F.pad(up, (TAPS - 1, 0)), self.syn)


class CConv(nn.Conv1d):
    """causal conv: left padding (k - 1) * dilation, or for a strided conv (kernel 2r, stride r) left padding r"""
    def __init__(self, cin, cout, k, dil=1, stride=1):
        super().__init__(cin, cout, k, dilation=dil, stride=stride)
        self.lp = (k - 1) * dil if stride == 1 else k - stride

    def forward(self, x):
        return super().forward(F.pad(x, (self.lp, 0)))


class CUp(nn.ConvTranspose1d):
    """causal upsampling: kernel 2r, stride r; output block j = W0 z_j + W1 z_(j-1)"""
    def __init__(self, cin, cout, r):
        super().__init__(cin, cout, 2 * r, stride=r)
        self.r = r

    def forward(self, x):
        y = super().forward(x)
        return y[:, :, :x.shape[-1] * self.r]


class Res(nn.Module):
    def __init__(self, c):
        super().__init__()
        self.a = CConv(c, c, 3, dil=1); self.b = CConv(c, c, 3, dil=3)

    def forward(self, x):
        y = self.a(F.leaky_relu(x, SLOPE))
        y = self.b(F.leaky_relu(y, SLOPE))
        return x + y


class Synapse(nn.Module):
    def __init__(self, size='std'):
        super().__init__()
        ch, z = SIZES[size]['ch'], SIZES[size]['z']
        self.size, self.z = size, z
        self.pq = PQMF()
        enc = [CConv(M, ch[0], 7)]
        for i, r in enumerate(RATIOS):
            enc += [Res(ch[i]), nn.LeakyReLU(SLOPE), CConv(ch[i], ch[i + 1], 2 * r, stride=r)]
        enc += [nn.LeakyReLU(SLOPE), CConv(ch[-1], 2 * z, 3)]
        self.enc = nn.Sequential(*enc)
        dec = [CConv(z, ch[-1], 3)]
        for i, r in reversed(list(enumerate(RATIOS))):
            dec += [nn.LeakyReLU(SLOPE), CUp(ch[i + 1], ch[i], r), Res(ch[i])]
        dec += [nn.LeakyReLU(SLOPE)]
        self.dec = nn.Sequential(*dec)
        self.wave = CConv(ch[0], M, 3); self.amp = CConv(ch[0], M, 3); self.noise = CConv(ch[0], M, 3)

    def encode(self, x):            # B x 1 x T -> mean, logvar (B x z x T/R)
        e = self.enc(self.pq.analysis(x))
        return e[:, :self.z], e[:, self.z:].clamp(-12, 6)

    def decode_bands(self, zl, noise=None):
        h = self.dec(zl)
        w = torch.tanh(self.wave(h)) * torch.sigmoid(self.amp(h))
        g = F.softplus(self.noise(h) - 5.0)
        if noise is None:
            noise = torch.rand_like(g) * 2 - 1
        return w + g * noise

    def forward(self, x, sample=True):
        mu, lv = self.encode(x)
        zl = mu + torch.randn_like(mu) * torch.exp(0.5 * lv) if sample else mu
        y = self.pq.synthesis(self.decode_bands(zl))
        kl = 0.5 * (mu ** 2 + torch.exp(lv) - lv - 1).sum(1).mean()
        return y, kl, mu


def mss_loss(y, x, sizes=(2048, 1024, 512, 256, 128), eps=1e-7):
    """multi-scale spectral loss: log magnitude L1 + spectral convergence, Hann windows, hop = size / 4"""
    y = y.squeeze(1); x = x.squeeze(1); tot = 0.0
    for n in sizes:
        w = torch.hann_window(n, device=x.device)
        Y = torch.stft(y, n, n // 4, window=w, return_complex=True).abs()
        X = torch.stft(x, n, n // 4, window=w, return_complex=True).abs()
        tot = tot + (torch.log(Y + eps) - torch.log(X + eps)).abs().mean() * 0.5 + \
            torch.linalg.norm(Y - X) / (torch.linalg.norm(X) + 1e-6)
    return tot / len(sizes)
