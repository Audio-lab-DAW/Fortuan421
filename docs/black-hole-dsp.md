# Black Hole: the exact DSP (task BH1, sound lab)

The contract is docs/black-hole-device.md. This file gives the formulas and constants lane BH2 builds from. Every number comes from the prototypes in tools/bh-lab/ (Python; `bhcore.py` is the reference code, `run1_measure.py` writes `run1_numbers.json`). Listening page: docs/black-hole-listen.html.

Sections: 1 the collapse core (run 1). 2 redshift, tidal, freeze, white hole (run 2, done; it changes two things in section 1, marked there). 3 spin, photon ring, disk, Hawking, orbit (run 3). 4 Space (run 4). 5 final tuning, presets, reference numbers (run 5).

---

## 1. The collapse core (contract 2.1)

### 1.1 What was decided, in short

| Choice | Decision | Why (measured) |
|---|---|---|
| Live: the bank that makes the SOUND | the **two-pass exact bank** (1.3), min(Grain, 24) bands | all gains equal gives exactly gain x input: attack kept to 0.00 dB, an impulse stays one sample, no latency |
| Live: a Linkwitz-Riley ladder for the sound | **rejected** | its all-pass sum smears every hit even at Mass 0: 99 % of an impulse spread over 18 ms (24 bands), lows up to 25 ms late, snare peak -2.2 dB, drum peaks -5.2 dB on average |
| The detector (both engines) | one detector in the time domain: a Linkwitz-Riley 4 ladder, used ONLY for measuring (1.2) | steep bands, onsets exact to the sample; a detector running at the STFT hop rate found only 3 to 70 % of the 1/16 bass notes in the first tests |
| Deep | STFT **N = 1024, hop 256** (4x overlap), Hann in and out, **look 1/4** window (1.6); Grain 8..256 bin groups | latency 1024 samples (23 ms at 44.1 kHz) instead of 46 ms; snare attack -0.3 dB against -0.2..-0.5 dB for 2048/512; 256 groups still fit (513 bins) |
| Band layout | equal steps on the ERB-rate scale | wide bands in the bass (fast), narrow at the top |
| Linked onsets | a broad hit pulls in the bands around it (1.4, step 2) | without it half of the bands of a new bass note or syllable stayed swallowed (holes in the spectrum, peak -4 to -8 dB) |
| Mass | scales the floor in dB; above 100 % it shortens Stable orbit and the fall (1.5) | Mass 0 = exactly the input |

What each engine is for: **Live** = no latency, exact attacks, soft band edges (a step between a kept and a swallowed region is 15 dB down one octave away, 33 dB two octaves away). **Deep** = sharp bands and fine Grain, 23 ms latency reported to the delay compensation, a faint pre-echo (1.7). Default stays Live.

### 1.2 The detector bank (both engines, measuring only)

- Input: the mono sum (L + R) / 2. K = clamp(Grain, 8, 24) bands.
- K - 1 crossover frequencies, equal steps on the ERB-rate scale from **70 Hz to 14 kHz**: E(f) = 21.4 log10(1 + 0.00437 f), f(E) = (10^(E / 21.4) - 1) / 0.00437, edge_i = f(E(70) + i (E(14000) - E(70)) / (K - 2)), i = 0..K-2.
- Ladder: rest_0 = x. For i = 0..K-2: band_i = LP(LP(rest_i)), rest_(i+1) = HP(HP(rest_i)), LP and HP = 2nd-order Butterworth at edge_i (two in series = Linkwitz-Riley 4). band_(K-1) = rest_(K-1). The bands are never summed, so no all-pass compensation is needed.
- Band centre fc_k = sqrt(lower edge x upper edge); below the first edge use 0.6 x edge_0 as the lower edge, above the last min(1.3 x edge, 0.45 x sample rate) as the upper.

### 1.3 Live: the two-pass exact bank (the sound path), per channel

Same K - 1 edges. G_k = the smoothed band gains of 1.4, the same for both channels. q_k = sqrt(G_k).

- Pass 1: L_i = 2nd-order Butterworth low pass of x at edge_i (all from x, in parallel). b_0 = L_0, b_i = L_i - L_(i-1), b_(K-1) = x - L_(K-2). y = sum q_k b_k.
- Pass 2: H_i = 2nd-order Butterworth high pass of y at edge_i (all from y, in parallel). c_(K-1) = H_(K-2), c_i = H_(i-1) - H_i (i = 1..K-2), c_0 = y - H_0. out = sum q_k c_k.

Each pass sums to exactly its input when all gains are equal, so equal gains g give g x input with no phase change. Pass 1 is steep toward the highs and pass 2 toward the lows; together the step response is symmetric with at most +1.3 dB of bump. Cost: 2 (K - 1) biquads a channel. The filters never change; only the q_k move. **Mix needs no special dry path** (the wet path at gains 1 is the input itself). Latency 0.

### 1.4 The control law (per band, per step; step = one sample in Live, one hop in Deep)

fs = steps per second. Coefficient of a time t: c(t) = 1 - exp(-1 / (t fs)). clamp(a, lo, hi).

Constants:

| Name | Value |
|---|---|
| envelope attack time | clamp(0.35 / fc, 0.2 ms, 4 ms) |
| envelope release time | clamp(3 / fc, 3 ms, 40 ms) |
| slow follower | 15 ms up, 100 ms down |
| absolute threshold | -66 dBFS |
| lock (no second onset) | 40 ms |
| link window, link count | 8 ms; max(3, ceil(K / 8)) bands |
| link sense | Sense / 4 (in dB) |
| span window, span reach | 20 ms; round(K / 8) bands further on each side |
| peak tracking | through Stable orbit and at least 5 ms |
| gain opens | 0.5 ms (after a Grid or Sidechain trigger: the close time) |
| gain closes | clamp(0.5 / fc, 4 ms, 8 ms) |
| exponential shape rate | 5 |
| Edge | p = 1.5 x 3^((50 - Edge) / 50): Edge 0 = 4.5 (soft landing), 50 = 1.5, 100 = 0.5 (hard) |

State per band: e (envelope), s (slow follower), pk (peak), since (steps since the last trigger, starts "very large" = swallowed), own (steps since its own onset), ext (1 when the last trigger came from outside), gs (smoothed gain, starts at the floor d).

Per step, for all bands, in this order:

1. **Envelope and own onset.** a = |band_k| (Deep: the group level of 1.6). e += (a - e) x (a > e ? c(attack) : c(release)). s += (e - s) x (e > s ? c(15 ms) : c(100 ms)). If an outside trigger arrives (Grid tick, Sidechain onset; in Deep also the Live detector's onsets, see 1.6): trigger, ext = 1. Else if Trigger includes Onsets and since >= lock and e > -66 dBFS and e > s x 10^(Sense / 20): trigger, own = 0, ext = 0. **Trigger** means: since = 0, s = e, pk = e.
2. **Linked onsets** (only with Onsets): if at least "link count" bands had their own onset inside the last 8 ms: let kmin..kmax be the span of the bands that triggered (own or linked, not from outside) inside the last 20 ms. Every band with since >= lock and e > -66 dBFS triggers if it lies inside kmin - reach .. kmax + reach, or if e > s x 10^(Sense / 4 / 20).
3. **Follower and peak.** If since < lock and e > s: s = e. If since < hold + 5 ms and e > pk: pk = e.
4. **Radius.** u = (since - hold) / T_k. r = 1 for u <= 0, 0 for u >= 1, else shape(u) (1.5).
5. **Gain.** g = d + (1 - d) r^p. Press: gp = g if pk = 0 (never triggered); else gp = pk g / e if e > pk g, else 1. Target gt = g^tex x gp^(1 - tex). gs += (gt - gs) x (gt > gs ? c(open) : c(close)); after an outside trigger (ext = 1) opening also uses c(close), so a grid stab on a steady sound does not click. G_k = gs. **Changed in run 2 (2.1):** the smoother runs on the value that multiplies the sound, q = sqrt(gt) in Live (gs starts at sqrt(d), G_k = gs^2); clicks on 80 Hz grid stabs go from -50 to -66 dB.

Outputs per band: G_k (the gain), r_k (the radius, for the display report and for sections 2 and 3), the onset flags.

Notes. A band starts swallowed: the first sound out of silence is an onset by itself (s is 0). A sound that fades in slowly passes for one stab only; pads want Trigger = Grid. In Grid mode without Onsets a band opens at the first tick only.

### 1.5 Mass, Horizon, Plunge, Texture, Tidal times

m = Mass / 100. over = max(0, m - 1) / 0.5 (0 at 100 %, 1 at 150 %).

- Floor: d = 10^(Depth x min(m, 1) / 20). Depth is the floor at Mass 100 % and above; at the default Mass 60 % and Depth -90 dB the tail is pushed 54 dB down. Mass 0: d = 1 and the fall time is infinite: output = input.
- hold = Stable orbit x (1 - over). T_k = max(Horizon x tidal_k x (1 - 0.6 over), one step). At Mass 150 % there is no hold and the fall takes 0.4 Horizon: it starts inside the attack.
- tex = 1 - (1 - Texture / 100) x min(m, 1) (the press fades out with Mass, so Mass 0 is exact).
- tidal_k = 2^(-(Tilt / 100) x (2 pos_k - 1) x Stretch / 2), pos_k = k / (K - 1). **This corrects contract 2.3**: with the contract's formula Tilt > 0 made the highs slower (the text says faster) and the spread was 2 x Stretch octaves. Now Tilt +100 %: the top band falls in Horizon x 2^(-Stretch/2), the bottom band in Horizon x 2^(+Stretch/2): Stretch octaves between them, the middle band = Horizon.
- shape(u): a 257-point table with linear interpolation, built from three curves: exp(u) = (e^(-5u) - e^(-5)) / (1 - e^(-5)); lin(u) = 1 - u; fall(u) = the inverse of u = (2 / pi) (acos(sqrt(r)) + sqrt(r (1 - r))) (free fall from rest: r stays near 1, then drops with an infinite slope at the end; the close time of 1.4 rounds it). a = Plunge / 50. a <= 1: (1 - a) exp + a lin. a > 1: (2 - a) lin + (a - 1) fall.

### 1.6 Deep

**Changed in run 2:** the sound path of Deep is now section 2.5 (the Live path with fourth-root gains in front of the STFT, square-root gains in the STFT). The STFT, the bin groups, the group levels and the onsets below stay.

- STFT: N = 1024, hop H = 256, periodic Hann window before and after, overlap-add divided by sum(w^2) / H = 1.5. Latency N samples. native/engine/core/dev_stft.h is fixed at 2048 / 512 today: **BH2 makes N a parameter of that kit** (or copies it at 1024) and reports N as the latency. At 88.2 and 96 kHz use N = 2048, hop 512 (same length in ms).
- Bin groups: e_j = f(j x E(sample rate / 2) / Grain), j = 0..Grain-1 (ERB steps from 0 Hz); first bin of group j = max(round(e_j / bin width), first bin of group j-1 + 1); stop when the bins run out. At 44.1 kHz all of Grain = 8..256 fit. Group centre = middle of its bins, at least 20 Hz. pos_j = j / (groups - 1).
- Group level per frame: E_j = sqrt(4 x sum |X|^2 over the group / (N x sum(w^2))): a sine reads its amplitude, so the -66 dBFS threshold and the press mean the same as in Live.
- Onsets: the detector of 1.2 and steps 1 to 3 of 1.4 run in the time domain exactly as in Live (K = clamp(Grain, 8, 24)). A frame whose centre is at sample t takes every onset up to **t + N / 4** (look 1/4; the engine has them, its latency is N). Group j follows the Live band that holds its centre frequency. These arrive in the group's control law as outside triggers (so the group's own onset rule is off, and its gain opens with the close time).
- Then steps 3 to 5 of 1.4 per group at fs = sample rate / H. Every bin of a group is multiplied by G_j (magnitude and phase untouched otherwise).
- Grid and Sidechain triggers reach the groups the same way (through the look).

### 1.7 Measured (44.1 kHz, the test sounds of tools/bh-lab/sounds.py, defaults unless said)

| Measure | Live 24 | Live with an LR4 ladder (rejected) | Deep 1024/256 | Deep 2048/512 |
|---|---|---|---|---|
| snare with a 3 s hall: tail to -40 dB, before -> after | 2.04 -> 0.20 s | 0.21 s | 0.20 s | 0.19 s |
| plucked chord: tail before -> after | 2.45 -> 0.28 s | 0.28 s | 0.28 s | 0.28 s |
| snare attack peak, hit 1 / hit 2 inside the old tail | 0.00 / 0.00 dB | -2.2 / -2.2 dB | -0.3 / -0.1 dB | -0.2 / -0.4 dB |
| drum loop, Horizon 60 ms: attack peaks, mean / worst | -0.7 / -2.0 dB | -5.2 / -10.3 dB | -1.0 / -1.9 dB | -0.5 / -1.2 dB |
| psytrance bass, Horizon 60 ms: mean / worst | -0.2 / -1.5 dB | -0.6 / -2.4 dB | -0.4 / -1.6 dB | -0.8 / -1.5 dB |
| voice: first 60 ms of each syllable | -0.3 dB | -1.5 dB | -0.9 dB | -1.4 dB |
| texture kept: spectral flatness of the kept part, result - source (voice / pad) | +0.5 / 0.0 dB | +0.6 / -0.1 dB | +0.1 / 0.0 dB | +0.2 / 0.0 dB |
| level in the 30 ms before hit 2, under the hit's peak (source: -58 dB) | -137 dB | -139 dB | -46 dB | -47 dB |
| clicks: 80 Hz sine, grid stabs, Horizon 30 ms: peak above 800 Hz under the sine | -50 dB | -55 dB | -78 dB | -80 dB |
| an impulse at Mass 0: 99 % of its energy inside | 0 ms | 18 ms | 0 ms | 0 ms |
| latency | 0 | 0 | 23 ms | 46 ms |

- The attack target (within 0.5 dB) is met where the band was closed or fully open when the hit came (snare, pluck, bass on average). The worst drum values are hits that land while the fall of the hit before is still running in that band; that is the device working, not an artifact. Voice: the syllables rise for 30 ms, the default Stable orbit is 20 ms, so the fall starts a little inside the rise; a longer Stable orbit removes it.
- Deep's pre-echo: the 12 ms before a hit carry a faint copy of it, 46 dB under its peak. Not audible on the test sounds; it is why Live is the default.
- Triggers, Live, Sense 6 dB: every drum hit and every 1/16 bass note found inside 6 ms; false onsets per band per second: drums 0.05, bass 0.00, a 3 s noise tail 0.00, voice 0.02, a held pad 0.09. At Sense 3 dB: pad 6.2, voice 5.1, noise tail 1.0: low Sense makes a sustained sound flicker. **Suggested: keep the range 1..24 dB but the panel could mark values under 4 dB as 'restless'** (no contract change).
- Musical noise (Deep, noise tail, fine spectral flatness in the fall against the source): +0.2 dB: none.

### 1.8 What BH2 must build from this section (step E1)

1. The detector ladder of 1.2 on the mono sum (it never reaches the output).
2. The control law of 1.4 with the constants of the table; Mass, hold, T_k, tex, tidal_k, the shape table of 1.5.
3. Live: the two-pass exact bank of 1.3. No all-pass, no special dry path for Mix.
4. Deep: 1.6 (N 1024, hop 256, look N / 4, bin groups, group levels, onsets from the Live detector).
5. Checks that fit `fx_check` (the prototype's values in 64 bit): Mass 0 gives the input, error under -120 dB, in Live and in Deep after its latency; all gains forced to 0.5 give half the input, error under -120 dB; a 1 kHz burst at -6 dBFS after silence has its band's gain above 0.9 inside 2 ms (prototype: 1.5 ms).

---

## 2. Redshift, time dilation, Dim, Tidal smear and tear, Freeze, White hole (contract 2.2, 2.3, 2.8; run 2)

Reference code: `tools/bh-lab/bhfall.py` (constants in `C2`); numbers: `run2_measure.py` -> `run2_numbers.json`.

### 2.1 What was decided, in short

| Choice | Decision | Why (measured, 44.1 kHz) |
|---|---|---|
| Redshift: way A (phase-vocoder shift per bin group) or way B (a read head that falls behind) | **way B, in both engines** | pitch error on a falling 1 kHz sine: B 0.04 cents, A 11 cents (93 at worst); level ripple B 0.00 dB, A 1.4 dB; a click inside the fall stays 0.4 ms wide with B and is smeared over 49 ms by A; attacks against the same engine without Redshift: B within 0.4 dB, A down to -2.8 dB |
| Where the heads sit | the **fall bank**: one head per band on the raw bands of the Live bank's pass 1 (section 1.3), before the gains | the bands sum to exactly the input, so Redshift 0 = the core to -240 dB; a new hit never passes through a lagging head |
| Dilate | how far a head may fall behind: 10 ms (0 %) to 500 ms (100 %). Inside that, pitch and time fall together (the sound is slowed, as an outside watcher sees it); at the limit the head jumps forward by whole periods | one mechanism for pitch and time; at the defaults the lag at the horizon is 19 ms, so nothing ever jumps during the fall |
| Dim | no filter: a gain per band from a 12 dB/octave low pass whose cutoff sinks with the band's own radius | free, no phase, exactly 1 at r = 1 |
| Smear | each band's head lags a little more as it falls, by a fixed pattern | a click in the fall is strung out over 1 ms (20 %) to 42 ms (100 %); nothing happens to the kept part |
| Tear | neighbouring bands are detuned against each other, + and - in turn | no extra parts: it is the same head |
| Freeze | a frozen grain per band, looped by two readers, brought to Hang under the band's peak, sinking and dying over Linger | works on dry short sounds too; a held sine frozen: 0.4 dB ripple |
| White hole | the gain and the head's delay run backwards from the next onset, with look-ahead | attack 0.0 dB, stops 60 ms after the hit, pitch rises into the hit |
| **Deep changed** (replaces part of 1.6) | Deep = the whole Live path with fourth-root gains, then the STFT with square-root gains | the fall bank needs band gains on the raw bands; pre-echo -56.5 dB (was -45.8) |
| **The gain smoother runs on the value that multiplies the sound** (replaces the last line of 1.4 step 5) | Live: on q = sqrt(gain target). BH2's E1 already does this | clicks on 80 Hz grid stabs -66 dB (was -50); snare attack still 0.00 dB |

### 2.2 The fall bank (both engines, per channel; the control values are shared by the channels)

Per band k: a delay line holding the raw band b_k of pass 1 (0.6 s is enough), read by two heads A and B with 4-point Catmull-Rom interpolation (a whole-number delay returns the sample itself, so delay 0 is exact). per_k = sample rate / fc_k (one period of the band's centre, in samples).

Live: y = sum over k of q_k x (gA x read(D_A + o_k) + gB x read(D_B + o_B)), then pass 2 as before. Deep: see 2.8.

Each sample, per band (r = the band's radius from 1.4, "since" = samples since its trigger):

1. **Ratio.** sgn = -1 (Redshift) or +1 (Blueshift on). w = (1 - r)^Bend. cents = sgn x 100 x Shift x w + t_k x 50 x (Tear / 100) x w, t_k = +1 for even k, -1 for odd k. rho = 2^(cents / 1200).
2. **Smear offset.** o_k = (Smear / 100)^2 x 80 ms x h_k x (1 - r), h_k = fractional part of (k x 0.6180339887).
3. **Trigger** (the band's radius jumps back to 1): if D_A + o_k was more than half a sample, or a fade is running, head A becomes head B and a new head A starts at delay 0.
   - Own or linked onset: A fades in over 0.5 ms (linear); B fades out over clamp((its lag) / 2, 0.25 ms, 0.5 ms) and keeps moving at its last ratio, never past delay 0. (B must go as fast as the gain opens: the gain sits after the heads, so a slow fade would let the old tail through at the new hit's gain. Measured with 3 ms: bass attacks -2 dB.)
   - Outside trigger (Grid, Sidechain): a raised-cosine equal-gain crossfade over the band's close time (clamp(0.5 / fc, 4 ms, 8 ms)); if a splice crossfade (5) is running, the switch waits for it to end. The sound may be steady here, so nothing may be cut short.
4. **Fall behind.** D_A += 1 - rho.
5. **The limit (Dilate) and splices.** D_cap = 10 ms x 50^(Dilate / 100). W_k = max(1, round(12 ms x fc_k)) periods. Redshift: when D_A >= max(D_cap, W_k + per_k) and no fade is running: B = A, D_A -= W_k + d, raised-cosine equal-gain crossfade over min(8 ms, W_k / 2), both heads moving at rho. d is found by a short search so the two heads are in phase: over d = -per_k/2 .. +per_k/2, take the d with the largest sum(a b) / sqrt(sum(b b)), where a = the stretch the old head just played (the last max(per_k, 2 ms) of the line before its read point) and b = the same length before the new read point; step = floor(per_k / 48) samples when per_k >= 96, else 1 (about 2300 multiply-adds a splice). Without the search a 1 kHz sine rippled by 3 dB and 80 Hz clicked at -15 dB; with it 0.04 dB and -55 dB.
6. **Blueshift** (rho > 1, D_A shrinks): when D_A would pass 0: if no fade is running and since >= W_k + per_k + 5 ms, splice the other way (D_A += W_k - d, same search, the new read point never earlier than 5 ms after the trigger); otherwise hold D_A = 0 (the pitch waits). So a blueshifted fall starts to rise about 20 to 40 ms after the hit and never repeats the attack.

**Dim** is a gain, multiplied into the band's gain target before the smoother (Live bands and Deep groups alike): Redshift: cut = 18000 x (60 / 18000)^((Dim / 100) x (1 - r)) Hz, dim = sqrt((1 + (fc / 18000)^4) / (1 + (fc / cut)^4)). Blueshift: cut = 20 x (2000 / 20)^((Dim / 100) x (1 - r)) Hz, dim = sqrt((1 + (20 / fc)^4) / (1 + (cut / fc)^4)) (a high pass that rises: the sound thins out upward). It uses 1 - r, not Bend.

Display report "redshift now" = the mean of cents / 100 over the bands, weighted by level x gain.

### 2.3 Freeze (Hang, Linger)

h = 10^(Hang / 20); off at -90 and in White. Per band, shared timing, per channel its own grain:

- pk_k = the largest |b_k| since the band's trigger.
- **Take the grain** once per trigger, at the first sample where since >= L0_k + per_k + 10 ms and (the band's gain <= h or r = 0). L0_k = 2 x max(1, round(70 ms x fc_k / 2)) periods. If a ghost is sounding, fade it out over 5 ms first.
- Grain length L = 2 x tau, tau = the lag near L0_k / 2 (within half a period, same search as 2.2 step 5 over a window of L0_k / 2, step doubled) at which the line looks most like itself. The grain = the last L samples before head A's read point, copied as they are (raw, not resampled). If its RMS is under -80 dBFS: no ghost. Gain n = min(h x pk_k / (1.414 x RMS), +36 dB): the ghost sits Hang dB under the band's peak whatever the tail's level was.
- **Play** with two readers half a grain apart: phase ph += rho_f / L each sample (wraps at 1); ghost_k = n x env x dim_k(r = 0) x (w1 x grain(ph L) + (1 - w1) x grain(((ph + 0.5) mod 1) L)), w1 = 0.5 - 0.5 cos(2 pi ph), linear interpolation. rho_f = (the band's rho when the grain was taken) x 2^(sgn x (Shift / 12) x t / Linger): it sinks by Shift more semitones over Linger. env = min(1, t / 10 ms) x 10^(-3 t / Linger) (60 dB down after Linger); stop at t = 1.67 Linger.
- The sum of the ghosts is added after pass 2 (Deep: after the STFT, delayed by its latency) and belongs to the falling part for sections 3 and 4. A new trigger does not stop a ghost; the next grain replaces it.

### 2.4 White hole (Polarity = White)

- Look-ahead LA = min(the longest T_k, 500 ms); 0 when Trigger = Grid (the next tick is known). The detector listens to the input as it arrives; the sound is delayed by LA in front of the bank. **Latency reported = LA** (+ 1024 in Deep). T_w,k = min(T_k, LA).
- In the delayed time: r = 1 while (now - the band's last onset) <= Stable orbit. Otherwise, with t_next = its next onset: u = (t_next - now) / T_w,k; r = shape(u) for u < 1, else 0. Gain target = d + (1 - d) r^p; no Texture press in White; the smoother as always. So each hit swells in along the mirrored fall, plays through Stable orbit and is closed in the close time (4 to 8 ms): it stops dead.
- Head: during a swell D_A = o_k - T_w,k x I_k(u), I_k(u) = integral from 0 to u of (1 - rho_k(shape(u'))) du' (a 257-point table per band, rebuilt when Shift, Bend, Plunge, Tear or Blueshift change); at all other times 0. A negative delay reads ahead, inside the look-ahead (it is always shorter). D reaches 0 exactly at the onset, so the attack is untouched and no switch is needed there; a jump of more than 2 samples (the start of a swell) is an equal-gain crossfade over the close time. Dim opens with r. Hang is not used.

### 2.5 Deep, as changed in this run (replaces the audio part of 1.6; the group layout, levels and onsets of 1.6 stay)

x -> detector (1.2) and the control law of 1.4 per Live band -> pass 1 -> the heads of 2.2 -> each band x G_k^(1/4) -> sum -> pass 2 with G_k^(1/4) -> STFT 1024 / 256 -> every bin of group j x sqrt(G_j) -> inverse STFT -> + ghosts.

- The smoothers run on the multiplying value: on gt^(1/4) per sample in the front, on sqrt(gt) per hop in the STFT (starting at the floor to that power).
- The group levels E_j of 1.6 (for the Texture press) come from an STFT of the untouched input, not of the front's output: two forward FFTs and one inverse per hop.
- Why: with the heads in front and no band gains, a swallowed band's raw signal (its soft edges carry its neighbours) came through the neighbours' open bins late: bass attacks -2.9 dB. With all the gain in the front there would be no Deep. Half and half keeps both.
- Measured (the run 1 Deep in brackets): snare tail 2.04 -> 0.20 s (0.20); attack -0.26 / -0.13 dB (-0.3 / -0.1); pre-echo before hit 2: -56.5 dB (-45.8); clicks on 80 Hz grid stabs -60.8 dB (-77.7, Live -66.1); Mass 0 = the input to -240 dB; texture (voice) +0.2 dB.

### 2.6 Measured (Live unless said; tools/bh-lab/run2_numbers.json)

| Measure | Result |
|---|---|
| Redshift 0, Smear 0, Tear 0, Dim 0, Hang off against the core | -240 dB (identical) |
| 1 kHz sine, Horizon 400 ms, Redshift 12: pitch against 2^(-Shift w / 12) | B Live 0.04 cents, B Deep 0.04, A 11 (worst 93) |
| the same: level ripple | B 0.00 dB, A 1.43 dB |
| a click 300 ms into a fall, 90 % energy width (source 0.32 ms) | B 0.41 ms, A 48.8 ms |
| attacks with Redshift 7, Dim 50, Smear 20 against the same engine without them: snare / drums / bass, worst hit | Live 0.0 / -0.4 / 0.0 dB; Deep 0.0 / -0.2 / 0.0 dB; way A -0.2 / -1.3 / -2.8 dB |
| pad stab, Horizon 600 ms: spectral centroid at 0, 200, 400 ms | no Redshift 370, 439, 550 Hz; Redshift 7: 368, 266, 205 Hz; Redshift 24: 368, 230, 233 then 124 Hz at 560 ms |
| snare, Horizon 600 ms, centroid 500 ms into the fall: Dim 0 / 50 / 100 | 1212 / 574 / 177 Hz |
| lag at the horizon: Horizon 180 ms, Redshift 7 / 24 | 19 / 53 ms |
| lag: Horizon 1 s, Redshift 7 / 24; Horizon 4 s, Redshift 36 | 108 / 296 ms; 490 ms |
| splices, Dilate 0 (limit 10 ms), shallow Depth so they are heard: 80 Hz clicks / 1 kHz ripple / noise ripple | -54.7 dB / 0.04 dB / 0.47 dB |
| Blueshift 12, the same | -38.6 dB / 1.9 dB / 0.29 dB (a blueshift always splices: it is the rougher direction) |
| Smear 20 / 50 / 100: a click late in the fall becomes | 1.8 / 13 / 42 ms wide |
| Tear: a sine shared by two bands beats fully; rate at 1 kHz | 12 Hz at 20 %, 59 Hz at 100 % (roughness) |
| Freeze on a plucked chord, Hang -24 dB, Linger 2 s: ghost peak under the hit / decay | -27.6 dB / -30.9 dB a second (60 dB over Linger) |
| Freeze on a held 1 kHz sine: ghost ripple / pitch | 0.43 dB / 1000.2 Hz |
| Freeze with Redshift 12, Linger 2 s: ghost pitch at its start / after Linger | -10.4 / -21.0 semitones |
| Freeze on 80 Hz grid stabs: clicks | -66.1 dB |
| White hole, snare, Horizon 300 ms: latency / attack / tail after the hit (source 2.04 s) | 300 ms / 0.0 dB / 0.06 s |
| White hole, 1 kHz, Redshift 12: pitch 350, 200, 100, 20 ms before the hit | -9.8, -4.2, -1.5, -0.1 semitones |
| White hole, drum loop: attacks mean / worst; clicks on 80 Hz grid | 0.0 / -0.1 dB; -41.6 dB |

Notes. With Plunge near 100 % the radius stays near 1 for most of the fall, so pitch, Dim and Smear all happen late and fast: that is the free fall. Lower Bend (under 1) starts the pitch drop earlier. On dark sounds Dim does little below 50 %; Redshift does the sinking there.

### 2.7 What BH2 must build from this section (step E2, and the parts of E3 and E5 named here)

1. E2: the fall bank of 2.2 between pass 1 and pass 2 (per channel a line per band, two heads, the trigger rules, the limit with the phase search, Blueshift), Dim as a gain inside the gain target, Smear, Tear. Check: Redshift 0, Smear 0, Tear 0, Dim 0 gives the E1 output to -120 dB.
2. E3: Freeze of 2.3, White hole of 2.4 (reports its latency; it changes with Horizon, so report it when Horizon settles).
3. E5: Deep as in 2.5 (not as in the first form of 1.6).
4. Checks that fit fx_check (prototype values): a 1 kHz sine, Trigger Grid 1 s, Stable orbit 50 ms, Horizon 400 ms, Plunge 50, Mass 100, Depth -6, Texture 100, Redshift 12, Dim 0, Smear 0, Dilate 100: the pitch 250 ms after a tick (u = 0.5) is 1000 x 2^(-0.3536) = 783 Hz within 2 cents; lag at the horizon with Horizon 180 ms and Redshift 7 (defaults else): 19.5 ms within 1 ms; Hang -20 dB, Linger 4 s, Redshift 0 on that sine: a ghost at 1000 Hz within 2 Hz with under 1 dB of ripple; White: the attack of a snare within 0.2 dB and the level 60 ms after the hit more than 40 dB down.
