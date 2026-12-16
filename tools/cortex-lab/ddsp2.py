# for: task CX-L2 (15 Dec 2026)
# Cortex decoder v2 and its differentiable synth (PyTorch, BSD-3), written for this repository from the open papers:
# DDSP (Engel et al. 2020: harmonic + filtered noise + learned reverb), Differentiable Wavetable Synthesis (Shan et al. 2022:
# learned single-cycle waves mixed per frame) and NEWT (Hayes et al. 2021: a sine at f0 through learned shaping curves).
# No code copied. docs/cortex-dsp.md section 7 is the contract; refsynth.py (v2 part) is the same in numpy for the engine.
#
# Output layout (154 per frame):
#   0 amp | 1..64 harmonic distribution | 65..128 noise bands | 129 wavetable amp | 130..145 wavetable weights (softmax)
#   146..147 shaper drive (sigmoid) | 148..149 shaper gain
# Per-model tensors: waves (16, 128, 2) [sin, cos] coefficients, shape (2, 12) Chebyshev coefficients, room (L) impulse.
import math
import numpy as np
import torch
import torch.nn as nn
import torch.nn.functional as F
from common import (N_IN, N_HARM, N_NOISE, FRAME_RATE, V2_SR, V2_HOP, V2_BAND_HZ, N_WT, WT_HARM, WT_LEN, N_SHAPE,
                    SHAPE_ORDER, DC_POINTS, ROOM_LEN)
from ddsp import exp_sigmoid, upsample, EMB, NOISE_BIAS

O_AMP, O_HARM, O_NOISE = 0, 1, 1 + N_HARM
O_WTA = 1 + N_HARM + N_NOISE            # 129
O_WTW = O_WTA + 1                       # 130
O_SDR = O_WTW + N_WT                    # 146
O_SGN = O_SDR + N_SHAPE                 # 148
N_OUT2 = O_SGN + N_SHAPE                # 150
WT_BIAS = -2.0
SG_BIAS = -3.0
LAYERS = ('harmonic', 'noise', 'wavetable', 'shaper', 'room')


class Decoder2(nn.Module):
    """inputs (B,T,5) [+ instrument id] -> GRU(H) -> concat inputs -> dense H (ReLU) -> dense 150; plus the learned waves,
    shaping curves and room(s). n_rooms = n_inst for the base model (each device has its own space), else 1."""

    def __init__(self, hidden=128, n_inst=0, seed=0):
        super().__init__()
        self.hidden, self.n_inst = hidden, n_inst
        self.emb = nn.Embedding(n_inst, EMB) if n_inst else None
        self.gru = nn.GRU(N_IN + (EMB if n_inst else 0), hidden, batch_first=True)
        self.d1 = nn.Linear(hidden + N_IN, hidden)
        self.d2 = nn.Linear(hidden, N_OUT2)
        g = torch.Generator().manual_seed(seed + 77)
        k = torch.arange(1, WT_HARM + 1, dtype=torch.float32)
        self.waves = nn.Parameter(torch.randn(N_WT, WT_HARM, 2, generator=g) * (0.3 / k)[None, :, None])
        j = torch.arange(1, SHAPE_ORDER + 1, dtype=torch.float32)
        sh = torch.randn(N_SHAPE, SHAPE_ORDER, generator=g) * (0.2 / j)[None]
        sh[:, 0] += 1.0
        self.shape = nn.Parameter(sh)
        R = max(n_inst, 1)
        r = torch.randn(R, ROOM_LEN, generator=g) * 0.01
        r[:, 0] = 0.0
        # the room: shape (free), decay time and wet level bounded, so it can never drown the dry sound (CX-L2: a free impulse
        # grew to about 3x the dry level on the beam and filled the silences between zaps)
        self.room_raw = nn.Parameter(r)
        self.room_wet = nn.Parameter(torch.full((R,), -2.0))     # wet = sigmoid: at most as loud as the dry sound
        self.room_tau = nn.Parameter(torch.zeros(R))              # decay time 0.01 + 0.34 * sigmoid s

    @property
    def room(self):
        return room_ir(self.room_raw, self.room_wet, self.room_tau)

    def load_any(self, sd):
        """loads a state dict; an older free 'room' (base models trained before the bound) becomes raw + capped level"""
        sd = dict(sd)
        if 'room' in sd and 'room_raw' not in sd:
            r = sd.pop('room')
            e = r.pow(2).sum(-1).sqrt()
            sd['room_raw'] = r
            sd['room_wet'] = torch.logit(torch.clamp(e, 0.02, 0.3))
            sd['room_tau'] = torch.zeros(r.shape[0])
        R = sd['room_raw'].shape[0]
        if R != self.room_raw.shape[0]:
            self.room_raw = nn.Parameter(torch.zeros(R, ROOM_LEN)); self.room_wet = nn.Parameter(torch.zeros(R))
            self.room_tau = nn.Parameter(torch.zeros(R))
        self.load_state_dict(sd)

    def keep_room(self, i):
        """a fine-tuned model has one room: keep row i"""
        with torch.no_grad():
            self.room_raw = nn.Parameter(self.room_raw[i:i + 1].clone()); self.room_wet = nn.Parameter(self.room_wet[i:i + 1].clone())
            self.room_tau = nn.Parameter(self.room_tau[i:i + 1].clone())

    def forward(self, x, inst=None, h0=None):
        xin = x
        if self.emb is not None:
            e = self.emb(inst)[:, None, :].expand(-1, x.shape[1], -1)
            xin = torch.cat([x, e], -1)
        g, h = self.gru(xin, h0)
        a = F.relu(self.d1(torch.cat([g, x], -1)))
        return self.d2(a), a, h

    def room_for(self, inst):
        if self.room.shape[0] == 1 or inst is None:
            return self.room[:1].expand(1 if inst is None else len(inst), -1)
        return self.room[inst]


_rt = {}


def room_ir(raw, wet, tau):
    """impulse = sigmoid(wet) * u / |u|, u = raw * exp(-t / T), T = 0.01 + 0.34 sigmoid(tau) s; sample 0 is 0 (dry is separate)"""
    key = (str(raw.device),)
    if key not in _rt:
        _rt[key] = torch.arange(ROOM_LEN, dtype=torch.float32, device=raw.device) / V2_SR
    t = _rt[key]
    T = 0.01 + 0.34 * torch.sigmoid(tau)[:, None]
    u = raw * torch.exp(-t[None] / T)
    u = torch.cat([torch.zeros_like(u[:, :1]), u[:, 1:]], 1)
    return torch.sigmoid(wet)[:, None] * u / (u.pow(2).sum(-1, keepdim=True).sqrt() + 1e-9)


def controls2(raw, f0, waves, shape, band_hz):
    """raw (B,T,150), f0 (B,T) -> dict of per-frame controls (all already band-limited for that frame's f0)"""
    amp = exp_sigmoid(raw[..., O_AMP:O_AMP + 1])
    dist = exp_sigmoid(raw[..., O_HARM:O_HARM + N_HARM])
    k = torch.arange(1, N_HARM + 1, device=raw.device, dtype=raw.dtype)
    dist = dist * (f0[..., None] * k < band_hz).to(raw.dtype)
    dist = dist / (dist.sum(-1, keepdim=True) + 1e-7)
    harm = amp * dist
    noise = exp_sigmoid(raw[..., O_NOISE:O_NOISE + N_NOISE] + NOISE_BIAS)
    wta = exp_sigmoid(raw[..., O_WTA:O_WTA + 1] + WT_BIAS)
    wtw = torch.softmax(raw[..., O_WTW:O_WTW + N_WT], -1)
    kw = torch.arange(1, WT_HARM + 1, device=raw.device, dtype=raw.dtype)
    wmask = (f0[..., None] * kw < band_hz).to(raw.dtype)                     # (B,T,128)
    coef = torch.einsum('btw,wkc->btkc', wtw, waves) * (wta * wmask)[..., None]  # (B,T,128,2)
    drive = torch.sigmoid(raw[..., O_SDR:O_SDR + N_SHAPE])
    sgain = exp_sigmoid(raw[..., O_SGN:O_SGN + N_SHAPE] + SG_BIAS)
    js = torch.arange(1, SHAPE_ORDER + 1, device=raw.device, dtype=raw.dtype)
    smask = (f0[..., None] * js < band_hz).to(raw.dtype)                      # (B,T,12)
    scoef = shape[None, None] * smask[:, :, None, :]                           # (B,T,2,12)
    dc = shaper_dc(scoef, drive)                                               # (B,T,2)
    return dict(harm=harm, noise=noise, wt=coef, drive=drive, sgain=sgain, scoef=scoef, sdc=dc)


def cheb_stack(x, order):
    """T_1..T_order of x (any shape) -> (..., order)"""
    out = [x]
    t0, t1 = torch.ones_like(x), x
    for _ in range(order - 1):
        t0, t1 = t1, 2 * x * t1 - t0
        out.append(t1)
    return torch.stack(out, -1)


_th = {}


def shaper_dc(scoef, drive):
    """mean over one cycle of sum_j c_j T_j(d cos th), th_m = 2 pi (m + 0.5) / 64, per frame and curve"""
    key = (str(drive.device), drive.dtype)
    if key not in _th:
        _th[key] = torch.cos(2 * math.pi * (torch.arange(DC_POINTS, dtype=drive.dtype, device=drive.device) + 0.5) / DC_POINTS)
    c = _th[key]
    T = cheb_stack(drive[..., None] * c, SHAPE_ORDER)                          # (B,T,S,M,J)
    return (T * scoef[..., None, :]).sum(-1).mean(-1)


def wave_tables(coef):
    """(B,T,128,2) [sin, cos] -> (B,T,2048): table[m] = sum_k a_k sin(2 pi k m / N) + b_k cos(2 pi k m / N)"""
    B, T = coef.shape[:2]
    X = torch.zeros(B, T, WT_LEN // 2 + 1, dtype=torch.complex64, device=coef.device)
    X[..., 1:WT_HARM + 1] = torch.complex(coef[..., 1], -coef[..., 0]) * (WT_LEN / 2)
    return torch.fft.irfft(X, WT_LEN)


def phase(f0, sr, hop, phase0=None):
    f = upsample(f0[..., None], hop)[..., 0]
    # task CXB: Apple's GPU (MPS) has no float64, so the phase sums on the CPU in float64 and comes back as float32
    mps = f.device.type == 'mps'
    phi = torch.cumsum(2 * math.pi * (f.cpu() if mps else f).double() / sr, 1)
    if phase0 is not None:
        phi = phi + phase0[:, None].to(phi.device, phi.dtype)
    phi = torch.remainder(phi, 2 * math.pi)
    return phi.float().to(f.device) if mps else phi


def wavetable_synth(tables, phi, hop):
    """tables (B,T+1,N); phi (B,T*hop) double in [0, 2 pi). Sample n of block k: lerp along the table (linear read at
    p = phi / 2 pi * N) in table k and table k+1, then lerp between them by (n - k hop) / hop"""
    B, T1, N = tables.shape
    T = T1 - 1
    p = (phi / (2 * math.pi) * N)
    i0 = torch.floor(p).long() % N
    fr = (p - torch.floor(p)).float()
    i1 = (i0 + 1) % N
    kblk = torch.arange(T, device=tables.device).repeat_interleave(hop)[None].expand(B, -1)
    flat = tables.reshape(B, T1 * N)
    def read(kk):
        a = torch.gather(flat, 1, kk * N + i0); b = torch.gather(flat, 1, kk * N + i1)
        return a + (b - a) * fr
    w = (torch.arange(hop, device=tables.device, dtype=torch.float32) / hop).repeat(T)[None]
    ya = read(kblk); yb = read(kblk + 1)
    return ya + (yb - ya) * w


def shaper_synth(c, phi, hop):
    """y = sum_s g_s(n) (sum_j c_sj(n) T_j(d_s(n) cos phi) - dc_s(n)), every control lerped per sample like the others"""
    cs = torch.cos(phi).float()
    d = upsample(c['drive'], hop)                     # (B,N,S)
    g = upsample(c['sgain'], hop)
    dc = upsample(c['sdc'], hop)
    B, T1, S, J = c['scoef'].shape
    sc = upsample(c['scoef'].reshape(B, T1, S * J), hop).reshape(B, -1, S, J)
    T = cheb_stack(d * cs[..., None], J)              # (B,N,S,J)
    return (g * ((T * sc).sum(-1) - dc)).sum(-1)


def harmonic_from_phi(harm, phi, hop):
    A = upsample(harm, hop)
    k = torch.arange(1, N_HARM + 1, device=harm.device, dtype=torch.float32)
    return (A * torch.sin(phi.float()[..., None] * k)).sum(-1)


def noise_synth2(noise, u, sr, hop, band_hz):
    from ddsp import band_matrix
    import ddsp
    B, T1, _ = noise.shape
    N = 2 * hop
    M = band_matrix_b(hop + 1, sr / N, band_hz, noise.device)
    G = noise @ M.T
    Y = torch.fft.rfft(u, N) * G
    y = torch.fft.irfft(Y, N) * torch.hann_window(N, periodic=True, device=noise.device)
    out = y[:, :-1, hop:] + y[:, 1:, :hop]
    return out.reshape(B, (T1 - 1) * hop)


_bm = {}


def band_matrix_b(n_bins, bin_hz, band_hz, device):
    key = (n_bins, bin_hz, band_hz, str(device))
    if key in _bm:
        return _bm[key]
    d = band_hz / N_NOISE
    M = np.zeros((n_bins, N_NOISE))
    for j in range(n_bins):
        f = j * bin_hz
        if f >= band_hz:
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
    _bm[key] = m
    return m


def fft_conv(y, ir):
    """y (B,N), ir (B,L) -> (B,N): causal linear convolution, first N samples"""
    n = y.shape[1] + ir.shape[1]
    nf = 1 << (n - 1).bit_length()
    Y = torch.fft.rfft(y, nf) * torch.fft.rfft(ir, nf)
    return torch.fft.irfft(Y, nf)[:, :y.shape[1]]


def synth2(model, raw, f0, u, inst=None, phase0=None, band_hz=V2_BAND_HZ, sr=V2_SR, layers=LAYERS):
    """-> (audio with room, dry layers dict, controls)"""
    hop = sr // FRAME_RATE
    c = controls2(raw, f0, model.waves, model.shape, band_hz)
    phi = phase(f0, sr, hop, phase0)
    parts = {}
    if 'harmonic' in layers:
        parts['harmonic'] = harmonic_from_phi(c['harm'], phi, hop)
    if 'noise' in layers:
        parts['noise'] = noise_synth2(c['noise'], u, sr, hop, band_hz)
    if 'wavetable' in layers:
        parts['wavetable'] = wavetable_synth(wave_tables(c['wt']), phi, hop)
    if 'shaper' in layers:
        parts['shaper'] = shaper_synth(c, phi, hop)
    dry = sum(parts.values())
    y = dry + fft_conv(dry, model.room_for(inst)) if 'room' in layers else dry
    return y, parts, c


FFTS2 = (4096, 2048, 1024, 512, 256, 128)


def spectral_loss2(x, y, ffts=FFTS2):
    """multi-resolution at 48 kHz: the same windows in milliseconds as v1 at 24 kHz (85 ms .. 2.7 ms)"""
    loss = 0.0
    for n in ffts:
        w = torch.hann_window(n, device=x.device)
        X = torch.stft(x, n, n // 4, window=w, return_complex=True).abs()
        Y = torch.stft(y, n, n // 4, window=w, return_complex=True).abs()
        loss = loss + (X - Y).abs().mean() + (torch.log(X + 1e-7) - torch.log(Y + 1e-7)).abs().mean()
    return loss
