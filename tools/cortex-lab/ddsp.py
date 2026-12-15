# for: task CX-L1 (15 Dec 2026)
# The Cortex decoder and the differentiable synth used to train it (PyTorch, BSD-3). Written for this repository from the
# open DDSP papers (Engel et al. 2020) and read against the Apache-2 references magenta/ddsp and acids-ircam/ddsp_pytorch;
# no code copied. The numbers and formulas are the contract in docs/cortex-dsp.md; refsynth.py is the same thing in numpy,
# the form the engine (CX-E1) copies.
import math
import numpy as np
import torch
import torch.nn as nn
import torch.nn.functional as F
from common import N_IN, N_HARM, N_NOISE, BAND_HZ, TRAIN_SR, TRAIN_HOP

N_OUT = 1 + N_HARM + N_NOISE      # 129: overall amplitude, harmonic distribution, noise band gains
EMB = 8
NOISE_BIAS = -5.0
LN10 = math.log(10.0)


def exp_sigmoid(x):
    """2 * sigmoid(x) ^ ln(10) + 1e-7 (DDSP's scaled sigmoid: 0 .. 2, smooth in dB)"""
    return 2.0 * torch.sigmoid(x) ** LN10 + 1e-7


class Decoder(nn.Module):
    """inputs (B,T,5) [+ instrument id] -> GRU(H) -> concat inputs -> dense H (ReLU) -> dense 129"""

    def __init__(self, hidden=128, n_inst=0):
        super().__init__()
        self.hidden, self.n_inst = hidden, n_inst
        self.emb = nn.Embedding(n_inst, EMB) if n_inst else None
        self.gru = nn.GRU(N_IN + (EMB if n_inst else 0), hidden, batch_first=True)
        self.d1 = nn.Linear(hidden + N_IN, hidden)
        self.d2 = nn.Linear(hidden, N_OUT)

    def forward(self, x, inst=None, h0=None):
        xin = x
        if self.emb is not None:
            e = self.emb(inst)[:, None, :].expand(-1, x.shape[1], -1)
            xin = torch.cat([x, e], -1)
        g, h = self.gru(xin, h0)
        a = F.relu(self.d1(torch.cat([g, x], -1)))
        return self.d2(a), a, h


def controls(raw, f0):
    """raw (B,T,129), f0 (B,T) Hz -> harmonic amplitudes (B,T,64) (absolute, band-limited, normalised) and noise gains (B,T,64)"""
    amp = exp_sigmoid(raw[..., :1])
    dist = exp_sigmoid(raw[..., 1:1 + N_HARM])
    k = torch.arange(1, N_HARM + 1, device=raw.device, dtype=raw.dtype)
    mask = (f0[..., None] * k < BAND_HZ).to(raw.dtype)
    dist = dist * mask
    dist = dist / (dist.sum(-1, keepdim=True) + 1e-7)
    harm = amp * dist
    noise = exp_sigmoid(raw[..., 1 + N_HARM:] + NOISE_BIAS)
    return harm, noise


def upsample(c, hop):
    """frames (B,T+1,C) -> samples (B,T*hop,C), linear between frame k (at sample k*hop) and k+1"""
    B, T1, C = c.shape
    T = T1 - 1
    w = torch.arange(hop, device=c.device, dtype=c.dtype) / hop          # (hop,)
    a = c[:, :-1, None, :]; b = c[:, 1:, None, :]
    y = a + (b - a) * w[None, None, :, None]
    return y.reshape(B, T * hop, C)


def harmonic_synth(harm, f0, sr=TRAIN_SR, hop=TRAIN_HOP, phase0=None):
    """sum_k A_k(n) sin(k phi(n)), phi(n) = phi(n-1) + 2 pi f0(n) / sr, phi(-1) = phase0 (0)"""
    A = upsample(harm, hop)
    f = upsample(f0[..., None], hop)[..., 0]
    phi = torch.cumsum(2 * math.pi * f.double() / sr, 1)
    if phase0 is not None:
        phi = phi + phase0[:, None]
    phi = torch.remainder(phi, 2 * math.pi).float()
    k = torch.arange(1, N_HARM + 1, device=harm.device, dtype=torch.float32)
    return (A * torch.sin(phi[..., None] * k)).sum(-1)


_interp_cache = {}


def band_matrix(n_bins, bin_hz, device):
    """(n_bins, 64): bin gain = linear interpolation of the band gains between band centres (b + 0.5) * BAND_HZ / 64, held
    flat below the first and above the last centre, 0 from BAND_HZ up"""
    key = (n_bins, bin_hz, str(device))
    if key in _interp_cache:
        return _interp_cache[key]
    d = BAND_HZ / N_NOISE
    M = np.zeros((n_bins, N_NOISE))
    for j in range(n_bins):
        f = j * bin_hz
        if f >= BAND_HZ:
            continue
        p = f / d - 0.5
        if p <= 0:
            M[j, 0] = 1
        elif p >= N_NOISE - 1:
            M[j, -1] = 1
        else:
            i = int(math.floor(p)); t = p - i
            M[j, i] = 1 - t; M[j, i + 1] = t
    m = torch.tensor(M, dtype=torch.float32, device=device)
    _interp_cache[key] = m
    return m


def noise_synth(noise, u, sr=TRAIN_SR, hop=TRAIN_HOP):
    """noise (B,T+1,64) band gains, u (B,T+1,2*hop) white noise in [-1,1]. Frame k: rfft(u_k) * G_k(bin), irfft, times a periodic
    Hann of 2*hop, centred on sample k*hop; overlap-add. Returns (B, T*hop)."""
    B, T1, _ = noise.shape
    N = 2 * hop
    M = band_matrix(hop + 1, sr / N, noise.device)
    G = noise @ M.T                                                    # (B,T+1,hop+1)
    Y = torch.fft.rfft(u, N) * G
    y = torch.fft.irfft(Y, N)
    w = torch.hann_window(N, periodic=True, device=noise.device)
    y = y * w
    # frame k covers samples k*hop - hop .. k*hop + hop: sample block k (k*hop .. k*hop+hop) = 2nd half of frame k + 1st half of k+1
    out = y[:, :-1, hop:] + y[:, 1:, :hop]
    return out.reshape(B, (T1 - 1) * hop)


def synth(raw, f0, u, phase0=None):
    harm, noise = controls(raw, f0)
    return harmonic_synth(harm, f0, phase0=phase0) + noise_synth(noise, u), harm, noise


FFTS = (2048, 1024, 512, 256, 128, 64)


def spectral_loss(x, y):
    """multi-resolution: mean |S - S'| + mean |log S - log S'|, Hann, 75 % overlap, magnitude"""
    loss = 0.0
    for n in FFTS:
        w = torch.hann_window(n, device=x.device)
        X = torch.stft(x, n, n // 4, window=w, return_complex=True).abs()
        Y = torch.stft(y, n, n // 4, window=w, return_complex=True).abs()
        loss = loss + (X - Y).abs().mean() + (torch.log(X + 1e-7) - torch.log(Y + 1e-7)).abs().mean()
    return loss
