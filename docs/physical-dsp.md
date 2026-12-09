# Physical family: exact DSP (task PHY1)

Contract and ids: docs/physical-devices.md. Python prototypes: tools/phy-lab/ (numpy, scipy; `python3 tools/phy-lab/prism.py` prints the numbers below). Presets: docs/physical-presets.json. Where this file and the contract differ, this file is the newer decision; PHY1 changes the contract in the same push.

---

## 1. Prism (type `prism`), verified 9 Dec 2026

### Structure (decision)
A chain of **K = round(Amount / 2) second-order all-pass sections** (Amount counts first-order equivalents, so Amount is effectively even; 0 = bypass). Why not the classic shared-coefficient first-order chain: one coefficient gives one fixed knee, no Spread, and "Up" (lows first) gets almost no delay at a 800 Hz pivot because the phase is spent over the whole band up to Nyquist. Sections placed by *density* give any group-delay curve, in both directions: a smooth chain has group delay tau(f) = n(f), the number of section centres per Hz (each section turns the phase by 2 pi in total). So the placement **is** the design.

- Band: w = max(0.25, 8 x Spread/100) octaves. f1 = Pitch x 2^(-w/2), f2 = Pitch x 2^(w/2). If f2 > 0.45 fs: f1 = f1 x 0.45 fs / f2, f2 = 0.45 fs. f1 = max(f1, 20). If f2 < 1.19 f1: f2 = 1.19 f1.
- u_k = (k + 0.5) / K, k = 0..K-1.
- **Down** (highs first, tau ~ 1/f): f_k = f1 (f2/f1)^u_k; local spacing df_k = f_k ln(f2/f1) / K.
- **Up** (lows first, tau ~ f): f_k = sqrt(f1^2 + u_k (f2^2 - f1^2)); df_k = (f2^2 - f1^2) / (2 K f_k).
- Pole radius r_k = 1 - clamp(2 pi df_k / fs, 2e-4, 0.9) (bandwidth = one spacing; CFAC = 1.0, tuned: smaller rings longer, larger ripples more). Pole angle th_k = 2 pi f_k / fs.
- Section: H(z) = (a2 + a1 z^-1 + z^-2) / (1 + a1 z^-1 + a2 z^-2), a1 = -2 r cos(th), a2 = r^2. Transposed direct form II: y = a2 x + s1; s1' = a1 (x - y) + s2; s2' = x - a2 y (3 multiplications). Float is fine above about 100 Hz centres; below that keep the two states of that section in double (poles at r = 0.998).
- Delay of the chain (display curve and checks): tau(f) = sum_k [ (1-r^2) / (1 + r^2 - 2 r cos(w - th)) + (1-r^2) / (1 + r^2 - 2 r cos(w + th)) ] / fs seconds, w = 2 pi f / fs. Verified against the numerical phase derivative: error < 6e-6 ms. Magnitude: |H| = 1 to 2e-13.
- Smooth-curve target (inside f1..f2, zero outside): Down n(f) = K / (f ln(f2/f1)); Up n(f) = 2 K f / (f2^2 - f1^2). The real curve is 0.9 x target at Amount 32 and 0.97 x at Amount 256 (ripple 1.7 dB), lower than target at the band edges.

### Signal path (block of 32 samples)
1. Band: All = whole signal. Lo = LR4 low pass at Split lo; Mid = LR4 high pass at xlo then LR4 low pass at xhi; Hi = LR4 high pass at xhi. (LR4 = a 2nd-order Butterworth applied twice.) `band_sig` = that part, `rest = x - band_sig`; the sum is exactly x when the chain is bypassed (error 4e-16), so no phase compensation is needed.
2. Transient only (t = Transient/100): g = envelope gate 0..1 from `band_sig`: fast = 1-pole follower, tau 0.3 ms; slow tau 30 ms (on |x|); u = (fast/(slow + 1e-6) - 1.3)/1.2, clamped 0..1, smoothstep; g = max(u, g x e^(-1/(0.008 fs))) (release 8 ms). gate = 1 - t + t g. Chain input = `band_sig` x gate; `rest` += `band_sig` x (1 - gate). (Dry and chain parts always add to the input when the chain is identity.)
3. Feedback: v[n] = in[n] + fb x lp[n - 32], fb = Feedback/100 (0..0.95), lp = 1-pole low pass at Tone on the chain output w (coefficient 1 - exp(-2 pi Tone / fs)). The loop delay is **exactly 32 samples** (one block): this keeps it vectorisable and deterministic; the chain's own delay adds on top. Loop gain < 1 always (all-pass, low pass, fb <= 0.95): never unstable; peak after an impulse at fb 95 stays 0.70 and the tail dies.
4. Chain: w = sections(v). wet = w + rest. Output = (1 - Mix) x dry + Mix x wet. Latency 0 (no look-ahead). A transient gate needs none.
5. **Sweep:** sync is a fraction of a 4/4 bar: '1/16' '1/8' '1/4' '1/2' '1' '2' '4' (= 0.0625 .. 4 bars; the song's tempo and bar). Phase ph = fraction of the length elapsed since the bar line (resets every length). Every 32 samples all frequencies are multiplied by 2^(-Sweep depth x ph) (centres f1, f2 and every f_k, radii recomputed from the new spacing) and the 2nd-order coefficients recomputed (at most K cos per 32 samples, about 4 per sample at K = 128). At a block boundary the new coefficients replace the old ones; the states carry over (no click seen with noise at depth 2 to 4 octaves). PHY2 may precompute a table of 64 steps per octave.
6. **Amount changes** while playing: add or remove sections at the high end one per block, fading the new section in with a 32-sample linear cross-fade between its output and its input (a section that is faded is not all-pass, for 32 samples only).

### Display report (32 floats): group delay in ms at 32 log-spaced points, 30 Hz to 16 kHz: f_i = 30 (16000/30)^(i/31). Plus level in and out (dB). Defaults (every 6th point, ms): 2.981 3.853 15.039 4.682 0.354 0.015. The curve is analytic from the coefficients, no extra DSP.

### Reference numbers for the engine check (defaults: Amount 32, Pitch 800, Spread 50 %, Down, Mix 100, all else off; 48 kHz)
- K = 16, f1 = 200, f2 = 3200. Centres (Hz): 218.10 259.37 308.44 366.80 436.20 518.74 616.88 733.60 872.41 1037.47 1233.77 1467.21 1744.81 2074.94 2467.54 2934.41. Radii: 0.99505 0.99412 0.99300 0.99168 0.99011 0.98823 0.98601 0.98336 0.98021 0.97647 0.97201 0.96672 0.96042 0.95293 0.94403 0.93344.
- Group delay at 100 200 400 800 1600 3200 6400 Hz (ms), Down: 3.826 13.313 13.142 6.776 3.291 0.941 0.067. Up (same defaults): 1.089 1.140 1.338 2.074 4.591 4.826 0.065.
- White noise (rms 1): output rms 0.9997 (all-pass: 1.000 within 0.1 % on 1 s). Impulse in -> energy out 1.000000 (sum of squares), peak 0.697 at sample 1.
- Tolerance for the engine check: group delay within 2 % or 0.02 ms of the table; noise rms within 0.5 %; Band 'Mid' with Amount 0 equals the input to 1e-6.
- Cost: K x 3 multiplications per sample per channel (Amount 256: 384, about 37 M multiplications per second per channel at 48 kHz); no denormal danger above 1e-30 (add a 1e-25 offset flush on the states).

### Tuning notes (no ears in the lab: set by the measured delay, then check by ear in the app)
Defaults kept (Amount 32, Pitch 800, Spread 50 %): a 7 ms delay at the pitch, 13 ms at 200 to 400 Hz, a plain "laser" on a click. Up needs more sections for the same effect (density ~ f spreads the sections upward): Laser Up uses Amount 192. Presets: docs/physical-presets.json, "prism": Laser Up max delay 34 ms, Kick Punch 63 ms (low pitch), Underwater 204 ms (Spread 85 %, Pitch 500), Psy Tick 2.3 ms, Glass Smear 14 ms. All ten finite and stable on noise (peak under 1.5).
