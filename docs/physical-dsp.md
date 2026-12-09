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

---

## 2. Resonant Matter (type `rmat`), verified 9 Dec 2026

Prototype: tools/phy-lab/modal.py (`python3 tools/phy-lab/modal.py` re-checks the ratios). One voice; the engine runs up to 8 voices of it.

### Mode ratios (checked; sources below)
All ratios are relative to the note (mode 1 = the note, except Bell, where the prime = the note and the hum is 0.5). Modes at or above 0.45 fs are dropped (silent). **Two corrections to the contract:** the 5th free-free bar ratio is **13.344** (not 14.77), and the glass bowl law needs the factor n.
| Shape | Ratios | How verified |
|---|---|---|
| Bar (free-free) | (b_n/b_1)^2, b_n = roots of cos(b) cosh(b) = 1: 1, 2.757, 5.404, 8.933, 13.344, 18.638; beyond n = 14 b_n = (n + 0.5) pi | roots solved numerically (brentq), matches Fletcher and Rossing (bar table), Euler-Bernoulli beam |
| Plate (simply supported square) | (m^2 + n^2) / 2, m, n >= 1: 1, 2.5, 2.5, 4, 5, 5, 6.5, 6.5, ... (each degenerate pair = two modes with different shapes) | Kirchhoff plate, f ~ m^2 + n^2 |
| Membrane (circular) | j(m,n) / j(0,1), Bessel zeros: 1, 1.593, 2.136, 2.295, 2.653, 2.917, 3.155, 3.500 | scipy.special.jn_zeros |
| Bell | 0.5, 1, 1.2, 1.5, 2, 2.5, 2.667, 3, 4, then +0.5 each | hum, prime, minor tierce, quint, nominal, the usual tuned-bell series (Fletcher and Rossing, bells); the tail after 4 is a design choice, not physics |
| Glass bowl | f_n ~ n (n^2 - 1) / sqrt(n^2 + 1), n = 2, 3, ..., divided by the n = 2 value; every n gives two modes, the second 0.15 % higher (the beating pair of a real glass): 1, 1.0015, 2.828, 2.833, 5.423, 5.431, 8.771, 8.784 | Rayleigh's thin-ring law (Fletcher and Rossing, wine glass); wine-glass measurements agree to a few % |
| Tube (open-open) | 1, 2, 3, ... | air column |
| Free | free1..free8; mode k > 8 repeats the series one octave up per 8 modes | by design |
Sources: Fletcher and Rossing, The Physics of Musical Instruments (2nd ed., chapters 2, 3, 4 (bar, membrane, plate), 21 (bells), 3 (wine glass)); Rayleigh, Theory of Sound (rings); recomputed here with numpy and scipy from the characteristic equations (no network, no tables copied).
**Inharmonic:** ratio' = ratio^(1 + 0.5 s), s = Inharmonic / 100 (mode 1 stays; at 100 % the second bar mode moves from 2.76 to 4.58). **Size** multiplies every frequency: f_k = note x Size x ratio'_k.

### Mode shapes (Strike and Pick-up positions, 0..1)
g_k(p) per shape (a mode with a node at p is silent, which is the Strike control's effect): Bar: free-free eigenfunction [cos(bp) - s sin(bp) + cosh(bp) - s sinh(bp)] / 2, s = (cosh b - cos b)/(sinh b - sin b) (computed in the stable exponential form, see modal.py `shape_gain`); Tube: sin(k pi p); Plate: sin(m pi x) sin(n pi y) with x = p, y = (0.31 + 0.5 p) mod 1 (a fixed diagonal-ish path that misses the centre lines); Membrane: J_m(j p) cos(m 0.6) (radius p, angle 0.6 rad; the second pick-up angle is 0.6 + 2.2); Bell, Glass bowl and Free: cos(k pi p) (simplified). Pick-up L = Pick - 0.2 Width, R = Pick + 0.2 Width (Width = Pick-up spread 0..100 % -> 0..0.4), clamped 0..1. **Defaults changed: Strike 36 % (not 23: a free bar has its first nodes at 22.4 % and 77.6 %, so 23 % would silence the fundamental), Pick 50 %, Width 50 %.**

### Per mode
- Frequency f_k as above; theta_k = 2 pi f_k / fs. **Decay** is the T60 of mode 1. T60_k = Decay / (1 + c (f_k/f_1)^1.5), c = 10^(-2.4 Material/100) (wood c = 1: highs die fast; steel c = 0.063; glass c = 0.004: highs ring almost as long). Mute adds loss: 1/T60_k' = 1/T60_k + (Mute/100)/0.0115 (100 %: about 11 ms).
- Radius r_k = 10^(-3 / (T60_k fs)). Resonator (impulse-invariant, one unit-delay in the input): y[n] = 2 r cos(theta) y[n-1] - r^2 y[n-2] + sin(theta) g_k x[n-1]; a unit impulse gives a mode of peak amplitude g_k.
- Input gain g_k = g_k(Strike) x tilt_k, tilt_k = ratio_k^((Brightness - 50)/50) (Brightness 0: -6 dB per octave, 100: +6 dB per octave).
- Output: L = s sum(gL_k y_k), R = s sum(gR_k y_k), then a DC blocker (one-pole high pass, 0.0005 per sample = 3.8 Hz); s = 0.3 / (sqrt(sum_k g_Strike_k^2 (gL_k^2 + gR_k^2)/2) + 0.001): the loudness does not change when Strike or Pick-up move. Peaks at velocity 1 with defaults (Strike 36): Bar 0.93, Plate 1.15, Bell 1.06, Tube 0.62, Membrane 1.92, Glass bowl 0.57 (the engine ends with a soft limiter at 0.9 anyway).
- Cost: N x (2 multiplications + 3 additions) per sample per voice plus 2N for the two pick-ups; 8 voices x 64 modes x 4 = 2048 per sample.

### Exciters (shared kit, formulas fixed here)
- **Mallet:** raised cosine e[k] = 1 - cos(2 pi k / W), k < W, W = round(8 ms x 0.02^(Hardness/100) x fs) samples (8 ms soft ... 0.16 ms hard), scaled to **unit energy** (a soft mallet is not quieter, only darker), times velocity.
- **Pluck:** 4 ms Hann-windowed noise (seed fixed per note-on for the check), 1-pole low pass at 2000 x 6^(Hardness/100) Hz, then the pluck comb e[n] - e[n - D], D = round(Strike/100 x fs / f0) (the position notch), unit energy.
- **Bow:** continuous. Relative speed dv = v_bow - V, v_bow = 0.02 + 0.3 Speed/100, V = sum_k g_k (y_k_next - y_k) (the modes' velocity at the bow point). Force x = 0.3 x P x (0.3 + 0.5 exp(-|dv|/0.08)) x tanh(dv/0.01), P = 0.02 + 0.5 Pressure/100. Sustains stably (Bar 220 Hz, Decay 2 s, defaults: late rms 0.09, peak 0.37; Glass bowl 0.07 / 0.31); needs 2x oversampling only for the tanh (Hi-Fi).
- **Audio:** the input sample is x[n]. **Noise:** + 10^(Noise/20) x 0.05 x white noise on x (off below -89 dB).

### Bloom (decision): a bounded energy budget between neighbouring modes
Law (every 32 samples): P_k = A_k^2 = (y1^2 + y2^2 - 2 cos(theta) y1 y2) / sin^2(theta) (mode power from its two states). Flow from k up to m = k+1 (weight 1) and k+2 (weight 0.5): F = 30 x Bloom x w x P_k^2 / (P_k + 0.5) x dt, dt = 32/fs, 1/s. The total taken from a mode is limited to 40 % of its power per block; P_k -= F, P_m += F; each mode's two states are multiplied by sqrt(P_new / P_old), so phase and frequency stay continuous. **Energy is conserved by construction** (sum of flows = 0 to 1e-16 per block, checked), power only moves up the series and then dies by each mode's own decay; a hard hit (P_k >> 0.5) swells, a soft one does not. A last guard: if sum P > 16, all states are scaled to 16. Reference (Plate, 48 modes, 150 Hz, Decay 6, Material 90, Hardness 70, velocity 1): band 3 to 9 kHz at 0.02, 0.2, 0.4, 0.8, 1.5 s = -34.0, -32.5, -27.3, -27.7, -39.0 dB with Bloom 100 and -33.9, -36.7, -39.8, -46.1, -57.0 dB with Bloom 0 (tolerance 2 dB). Why not the cubic three-mode coupling of the 2026 paper: it needs mode triples with f_a + f_b = f_c, which the real ratios rarely satisfy, and it can run away; this budget needs no resonance and cannot. Display report: the 8 flows (sum of F per block summed over 8 mode groups).

### Reference numbers (defaults, note 220 Hz, 48 kHz; Bar, 32 modes asked, 14 below 0.45 fs)
- f (Hz) first 8: 220.00 606.44 1188.86 1965.25 2935.74 4100.34 5459.03 7011.82.
- T60 (s) first 8: 1.411 1.164 0.837 0.559 0.368 0.247 0.170 0.121.
- g_Strike first 6: -0.4385 -0.6039 0.0322 0.6520 0.5314 -0.1970; gL: -0.5202 -0.4830 0.3278 0.7000 0.1111 -0.6299; gR: -0.5202 0.4830 0.3278 -0.7000 0.1111 0.6299.
- Mallet, velocity 1, 2 s: peak 0.9307, rms of the first 0.5 s (L) 0.20049, L = R to 1e-3 at Width 0.
- Checks for PHY2: modes' ratios within 1e-4 of the table; T60 of mode 1 within 3 % of Decay; Bloom sum of flows below 1e-9 of the power; no sample above 8 at velocity 4 with Bloom 100 and Hardness 100 (measured 4.6), before the limiter; two renders bit-identical.

---

## 3. Filament (type `fila`), verified 9 Dec 2026

Prototype: tools/phy-lab/waveguide.py (`python3 tools/phy-lab/waveguide.py` prints the numbers below). One voice, two pick-ups.

### String topology (Models 'String' and 'Stiff string')
Two delay lines meet at the excitation point (Smith's bowed-string layout, also used for plucks and mallets): a **neck side** line of nn samples and a **bridge side** line of nb samples, nb + nn = Dint, nb = round(Dint (1 - s)), s = fold(Strike/100 x L) clamped 0.02..0.98. Per sample: yb = bridge line out (read nb - 1 - shift samples back, linear interpolation), yn = neck line out.
1. Bridge reflection: lp = (1 - c) yb + c lp (1-pole low pass); v = g lp; then (Stiff string only) M all-pass stages with the same coefficient a; then the tuning all-pass with coefficient eta; bridge_refl = -(result). Nut: nut_refl = -yn.
2. Excitation value `newv`: Pluck, Mallet, Audio, Noise as the kit (see section 2; Pluck here is a 3 ms Hann noise burst with a 1-pole low pass at 1500 x 8^(Hardness/100) Hz, unit energy; no comb, the junction position is the comb). **Bow:** dv = v_bow - (bridge_refl + nut_refl), v_bow = 0.05 + 0.4 Speed/100, newv = 0.25 dv x T(dv), T = min(1, (|dv x slope| + 0.75)^-4), slope = 5 - 4 P, P = 0.1 + 0.8 Pressure/100 (the STK bow table).
3. Write: neck line in = bridge_refl + newv; bridge line in = nut_refl + newv. Output sample z = yb.
4. **Pick-ups:** out_i = 0.7 (z[n] - z[n - D_i]), D_i = round(clamp(fold(pos_i x L), 0.02, 0.98) x Dint), pos_L = Pick - 0.2 Width, pos_R = Pick + 0.2 Width (Width = Pick-up spread 0..100 % -> 0..0.4); the comb nulls the partials that have a node at the pick-up. Then the Body resonators and the DC blocker (one-pole high pass 0.0005). Defaults: Strike 23 %, Pick 20 %, Width 50 %.
5. fold(x) = x mod 2, then 2 - x if above 1. **Length** L (Real = 1): scales Strike and Pick positions before folding. L = 4 puts four copies of the position comb on the string (an "impossible", very long string, colder tone: rms 0.017 against 0.025). It does not change pitch.

### Tuning, loss, brightness (exact)
- w0 = 2 pi f0 / fs. Loop low pass c = 0.85 (1 - Brightness/100), H_lp = (1 - c) / (1 - c e^-jw). Tuning all-pass H = (eta + e^-jw) / (1 + eta e^-jw), eta found by bisection (brentq on [-0.45, 0.6]) so its phase delay at w0 equals d.
- Required delay Dreq = fs/f0 - tau_lp(w0) - tau_disp(w0) (phase delays, tau = -angle(H)/w). Dint = floor(Dreq - 0.5); d = Dreq - Dint (0.5 .. 1.5). The loop is exactly in tune at f0: **measured error 0.2 to 0.7 cents** at 82, 220, 440 and 1318 Hz (pluck, autocorrelation).
- Loop gain g = min(1, 10^(-3/(Sustain x f0)) / |H_lp(w0)|). Measured T60 (fit of the envelope 0.05 .. 0.6 T) = 1.00 s for Sustain 1 and 4.00 s for Sustain 4. Highs die faster by the low pass (Brightness). At very low Brightness and long Sustain g is capped at 1 and the fundamental then rings a bit shorter than asked.
- Pick-up out of range: partials above 0.4 fs are not tuned (nmax = min(30, 0.4 fs / f0)).

### Stiff string (checked against Fletcher)
Target partials f_n = n f0 sqrt(1 + B n^2) (Fletcher, Rossing; Fletcher 1964). B = 0.003 (Stiffness/100)^2 (0 .. 0.003; a piano is 1e-4 to 1e-3, so 60 % is a piano treble string, 100 % is beyond). Dispersion = **M = 32 first-order all-pass stages with one coefficient a** in the bridge reflection (zero stages when Stiffness = 0). a is found at each note-on by a bounded 1-D minimisation (golden-section, a in (-0.98, -0.001), 1e-4) of the sum of squared cent errors of partials 2..nmax; each trial solves the loop resonances w x (Dint + tau_ap + tau_lp + tau_disp)(w) = 2 pi n for n = 1..nmax (root bracketed on a 400-point grid). PHY2 may instead precompute a table of a over (B, log f0) and interpolate. Fit quality (max |cents| of partials 2..12): Stiffness 30 %: 3.7 to 4.2; 60 %: 5.2 to 6.8; 100 %: 31 to 53 (the chain cannot follow the strongest stiffness; fine for a "glass" string). M = 8 or 16 fits clearly worse (B = 0.002: 147 and 77 cents at M = 8, 16; 8 cents at M = 32). The rendered partials agree with the solved resonances within 0.7 cents (so the engine can be checked against the table). Reference, Stiffness 60, f0 = 110 Hz: Dint 189, eta 0.27113, a -0.77022, g 0.9845, B 0.00108; partials (Hz) 110.00 220.37 331.50 443.74 557.48 673.06 790.86 911.21 1034.46 1160.90 1290.84 1424.56 (target 110.06 220.47 331.60 443.79 557.38 672.71 790.11 909.90 1032.39 1157.88 1286.63 1418.94).

### Tension mod (twang)
Smoothed output power en += (1 - e^(-1/(0.03 fs))) (yb^2 - en); the bridge line is read shorter by shift = nb x (1 - 1/(1 + dP)), dP = 0.05 (Tension mod/100) en / (en + 0.002): the pitch rises with the amplitude and relaxes as the note dies. Measured at Tension mod 100, hard pluck: +20.8 cents at 30 ms, +3.7 at 150 ms, +0.8 at 400 ms; a hit at velocity 0.3 gives +3 cents.

### Sympathetic strings
Up to 6 plain loops (delay, 1-pole low pass c = 0.2, tuning all-pass, T60 8 s, tuned like the main string), excited by 10^(Sympathetic/20) x yb and summed into z (not fed back). Tunings from the main note f0: Octaves 2, 1/2, 4, 1/4, 8, 1.0007; Fifths 1.5, 3, 0.75, 2, 4.5, 6; Chord (major triad and octaves) 1.25, 1.5, 2, 2.5, 3, 4; Song key: root, third and fifth of the song key folded into the octave above f0, then the same one octave up. Strings above 0.4 fs are skipped. Measured: Sympathetic -20 dB, Fifths, main Sustain 1 s: rms 0.017 in 2 to 3 s where the main string alone is silent (2.7e-9).

### Body (Resonator body)
A parallel bank of 2nd-order band passes added to the dry output: out = x + sum 2 g_i BP_i(x), BP = RBJ band pass (peak gain 1), (Hz, Q, g): Guitar (98, 8, 0.8) (205, 10, 0.7) (410, 12, 0.5) (1100, 14, 0.3); Violin (280, 14, 0.7) (450, 12, 0.6) (530, 14, 0.5) (700, 16, 0.4) (1500, 18, 0.25); Sitar bridge (160, 9, 0.5) (330, 12, 0.5) (760, 16, 0.4) (1800, 20, 0.3); Box (180, 8, 0.8) (330, 9, 0.6) (570, 10, 0.5). **Sitar bridge** also adds the jawari contact in the bridge reflection: v > 0.04 becomes 0.04 + 0.3 (v - 0.04) (a one-sided limit: the buzz grows with level). Guesses to be tuned by ear in the app, as the contract says.

### Tubes
Both use the Breath exciter: pressure = (0.25 + 0.55 Pressure/100) x velocity, a 40 ms attack, held until note off, 50 ms release; turbulence noise = max(10^(Noise/20), 0.01). Brightness: bore low pass c = 0.6 (1 - Brightness/100) + 0.05. End loss rend = min(0.995, 10^(-3 / (Sustain x f0 x 2))).
- **Tube (reed)** (closed-open, odd harmonics): one delay of fs/(2 f0) - 1.5 + 1.1 samples (the 1.1 is the measured correction), linear interpolation; pd = -rend x lp - breath; reed r = clamp(0.7 + slope x pd, -1, 1), slope = -(0.2 + 0.3 Hardness/100); line input = breath + pd x r (the STK single-reed table, Smith 1986). Measured pitch error 0.2, 0.2, 0.6, 0.9 cents at 110, 220, 440, 880 Hz; second harmonic -34 to -57 dB below the first (odd harmonics, as a clarinet), third -10 to -17 dB.
- **Tube (jet)** (open-open, all harmonics): a design decision: the classic STK jet delay loop did not stay stable in the lab (it locks onto high loop modes), so the jet is a **saturating full-period loop**: one delay of fs/f0 - 1.5 + 1.15 samples; u = gl x lp + 0.08 x breath x noise x randn, gl = rend (0.92 + 0.6 min(1, breath/0.5)) (below 1 without breath: the tone dies by Sustain; above 1 with breath: it starts from the noise); line input = tanh(u x drive) / drive, drive = 1 + 3 Hardness/100 (a harder jet = more harmonics). Measured pitch error 0.2, 0.2, 0.1, 0.6 cents; decays to silence after note off.

### Level and limits
Peaks at velocity 1 with defaults: pluck 0.43, mallet 0.43, bow 0.65 (Speed 40, Pressure 55), reed 0.5, jet 0.3 to 0.5: no normalisation per setting; the engine ends with the same soft limiter at 0.9 as Resonant Matter. Cost per sample per voice: Stiff string 32 x 3 + about 25; Sympathetic 6 x 8; tubes about 20.

### Reference numbers for the engine check (48 kHz)
- Default String at 220 Hz: Dint 217, eta 0.199861, c 0.34, g 0.992502; pitch within 1 cent; Sustain T60 within 3 %.
- Stiff 60 at 110 Hz: the table above, partials within 0.5 % of it (the engine may use its own fit; then within 10 cents of the target at n <= 12).
- Tension mod 100: first-30-ms pitch +15 to +30 cents.
- Tubes: pitch within 5 cents at 110..880 Hz; reed second harmonic at least 25 dB below the first.
- Two renders with the same seed are bit-identical.
