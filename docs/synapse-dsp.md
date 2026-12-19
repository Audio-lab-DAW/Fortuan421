# Synapse: the exact form of the network (tasks RV-L1, RV-E1, 19 December 2026)

Synapse (`snps`) is the second neural device (plan: docs/cortex-plan.md sections 5 and 7). Sound in, sound out: a causal
autoencoder of the RAVE family, written by us from the papers (RAVE, Caillon and Esling 2021; BRAVE, Caspe et al. 2025). The
RAVE and BRAVE code is CC BY-NC 4.0: none of it was read for this, copied or bundled, and no third-party weights are used. The
models are trained only on renders of Fortuan's own devices (tools/synapse-lab/make_data.py). Lab: tools/synapse-lab
(`snps_model.py` is the reference); engine: native/instruments/synapse_nn.h (the stream), synapse_dev.h (the device);
check: native/instruments/tests/synapse_check.cpp.

## 1. Signal path

| Step | Rate | What |
|---|---|---|
| input | 48 kHz | mono (an effect hears the mean of L and R); other rates are resampled linearly to 48 kHz and back |
| PQMF analysis | 3 kHz x 16 | 16 bands, 128-tap cosine-modulated bank (section 2); band frame j = sum over m of a_k[m] x[16 j - m] |
| encoder | 3 kHz -> 187.5 Hz | causal conv k7 (16 -> C0); then per stage i = 0, 1, 2: residual block (C_i), LeakyReLU, strided causal conv (kernel 2 r_i, stride r_i, C_i -> C_(i+1)), r = 2, 2, 4; LeakyReLU, causal conv k3 (C3 -> 2 Z) |
| latent | 187.5 Hz | the first Z outputs (the mean); training also uses the last Z as log variance (a VAE); one latent frame per 256 input samples |
| controls | | PCA, section 4 |
| decoder | 187.5 Hz -> 3 kHz | causal conv k3 (Z -> C3); per stage i = 2, 1, 0: LeakyReLU, causal transposed conv (kernel 2 r_i, stride r_i, the first T r_i outputs; C_(i+1) -> C_i), residual block (C_i); LeakyReLU |
| heads | 3 kHz x 16 | three causal convs k3 (C0 -> 16): band = tanh(wave) x sigmoid(amp) + softplus(noise - 5) x n, n white noise in [-1, 1) |
| PQMF synthesis | 48 kHz | y[16 j + p] = 16 x sum over d = 0..7 and k of s_k[16 d + p] x band_k[j - d] |

Residual block: y = x + conv_b(lrelu(conv_a(lrelu(x)))), conv_a causal k3 dilation 1, conv_b causal k3 dilation 3. LeakyReLU
slope 0.2. "Causal conv": left padding (k - 1) x dilation; the strided conv pads r on the left, so output j reads input frames
j r - r .. j r + r - 1. Transposed conv: output block j (r frames) = W[:, :, p] z_j + W[:, :, p + r] z_(j-1) + b.

Sizes: standard C = 48, 64, 96, 128, Z = 8 (480 800 parameters, 1.9 MB); Light C = 24, 32, 48, 64, Z = 8 (about 125 000).

## 2. PQMF

Prototype h: Kaiser window (beta 9) times a sinc with cut-off wc; wc is searched in [0.5, 1.5] pi / 16 so that
|H(w)|^2 + |H(pi/16 - w)|^2 is flattest on [0, pi/16]. a_k[n] = 2 h[n] cos((2k + 1) pi / 32 (n - 63.5) + (-1)^k pi / 4),
s_k[n] = 2 h[n] cos((2k + 1) pi / 32 (n - 63.5) - (-1)^k pi / 4). Both banks are stored in the model file (`pq.ana`,
`pq.syn`, shape 16 x 128), so the engine never designs them. Analysis then synthesis reconstructs the input 127 samples late
with an error about 50 dB under the signal.

## 3. Timing

Band frame j is due when sample 16 j arrives (it reads x[16 j] as its newest sample). Latent frame t is complete with band
frame 16 t + 15, at sample 256 t + 240; the decoder then gives the output samples y[256 t] .. y[256 t + 255] at once. The
device plays y[n] at input time n + 240. The sound in y sits 127 samples behind the input (the two PQMF filters), so the device
is **367 samples late at 48 kHz (7.6 ms)**, dry and wet alike: `latency()` / the page's `fxLat`. At other rates:
ceil(367 x rate / 48000) + 2 (the resampler).

## 4. Controls (PCA of the latent)

At export the latent means of the model's own training audio are collected; mean m, covariance C, eigenvectors U (columns,
sorted by variance, sign: largest entry positive), std s = sqrt(eigenvalues). Stored as `pca.mean` (Z), `pca.U` (Z x Z, row i
column j), `pca.std` (Z). Each latent frame mu becomes:

    z'_j  = sum_i U[i][j] (mu_i - m_i) / s_j          (the eight numbers the display shows, in standard deviations)
    z''_j = z'_j x Width + Shape_j                    (Shape 1 to 4 for j = 0..3, 0 for the rest)
    z_i   = m_i + sum_j U[i][j] s_j z''_j             (what the decoder hears)

With Width 100 % and the Shapes at 0 the decoder hears mu exactly.

## 5. Noise

The engine's noise is a fixed sequence so the checks can compare sample by sample: one 32-bit LCG per device, seed 0x5EA5E421,
s = s x 1664525 + 1013904223, n = (s >> 8) / 2^23 - 1, drawn band by band (k = 0..15) for each band frame. The stream starts
again from the seed when the device wakes. Noise (dB) scales the noise gain.

## 6. Tolerance

The engine's stream against the lab's PyTorch output (refs/<id>.cxref: y0 at default controls, y1 with Shape 1.5, -1, 0.5, 2
and Width 60 %, both with the engine's noise sequence): max |error| <= 1e-3 x max(peak, 0.05). Measured on the cloud Xeon
(AVX2): about 1e-6 of a peak near 1, 120 dB under the signal. The dot kernel is Cortex's (crx_nn.h).

## 7. Training (the lab, CPU only)

Multi-scale spectral loss (log magnitude L1 x 0.5 + spectral convergence; FFT 2048, 1024, 512, 256, 128, hop size / 4) on the
full-band output, VAE KL with beta 0.01 (warm-up: 0 for the first 1500 steps, then a 1000-step ramp), Adam (lr 1e-3, betas
0.5 / 0.9, cosine to 5 %), batch 8 x 16384 samples, input level spread -12 .. +3 dB, near-silent crops mostly skipped. No
adversarial stage (it needs a GPU): the sound is a little smeared in time compared with a GAN-trained RAVE. Base model on all
three domains, then a fine-tune per domain. Numbers below.

## 8. This release's models (19 Dec 2026, 4 cloud cores, about 2.5 h in all)

| id | steps | spectral loss at the end (training data) | CPU, one cloud Xeon core |
|---|---|---|---|
| base (std) | 8000 | 0.90 | 3.2-4.5 % |
| base-light | 4000 | 1.30 | 1.6 % |
| proxima | base + 2000 | 0.94 | 4.2 % |
| quasar | base + 2000 | 0.82 | 3.2 % |
| drums | base + 2000 | 0.66 | 3.4 % |
| proxima-light / quasar-light / drums-light | base-light + 2000 / 1500 / 1500 | 1.11 / 1.03 / 0.88 | 1.0-1.5 % |

The losses are on the training sounds (no held-out set yet): a first, short run. A longer run (more steps, more sounds,
real recordings once their licences are checked) is the lever for quality, as with Cortex's CX-L2b.
