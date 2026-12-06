# Proxima Centauri: the exact DSP (task AS1, sound lab)

The contract is docs/alpha-centauri-instrument.md. This file gives the formulas and constants lane AS3 builds from. Every number comes from the prototypes in tools/as-lab/ (Python; `reactor.py` and `amps.py` are the reference code, `talk.py` and `space.py` since run 3, `preset.py` since run 4; `run1_measure.py` to `run4_measure.py` write `run1_numbers.json` to `run4_numbers.json`, `make_examples.py` renders the examples). Listening page: docs/alpha-centauri-listen.html.

Sections: 1 the Reactor, modes Pulse and Hover (run 1, done). 2 the three amplifiers, Focus, Emitters, modes Tick and Beam (run 2, done). 3 Transmission, Abduction, Warp, Field, Waves (run 3, done; levels tuned in run 4, see 4.1). 4 everything together: final tuning, cheap forms, the four isotopes, 20 presets, reference numbers, proposals (run 4, done).

Symbols: sr = the output sample rate. f0 = the note's pitch in Hz (after Tune, Fine, Glide, bend). phi = the place in the current cycle, 0..1. All percentages are used as 0..1 in the formulas.

---

## 1. The Reactor (contract 1.1), modes Pulse and Hover

### 1.1 What was decided, in short

| Choice | Decision | Why (measured, run1_numbers.json) |
|---|---|---|
| The emission | a wavetable read that restarts every cycle (or every Fission slot), times a decaying window that always ends at zero (1.3) | one formula covers tone, formant, thin ticks and the squelch; nothing can click at a cycle border |
| Band-limiting | isotope tables as mip levels (harmonics 1..2^m) + the reactor and Element 115 computed at **2 x sr** + one halfband down (`al_oversample.h`) (1.6) | error against a 16 x render: plain read worst +9 dB, median -21 dB; mips alone worst -21, median -35; **mips + 2 x: worst -49, median -72 dB**; mips + 4 x: worst -81, median -87 dB |
| Formant ceiling | Charge x f0 is held at or under 0.18 x sr (7.9 kHz at 44.1 kHz) | without it the high notes with a high Charge were only 33 to 45 dB clean at 2 x |
| Charge's default | **1** (was 2) | the fundamental's share of a held 49 Hz note: Charge 0.5: 47 %, **1: 91 %**, 1.5: 55 %, 2: 1.6 %, 3: 0.4 %. A bass needs Charge at 1 at the end of its sweep |
| The psy bass | Pulse, Charge 1, sweep +3 octaves in 50 ms, Half-life 100 % (example 1) | 84.9 ms long, the fundamental band holds 51 to 54 % of the energy on E1 to A1, 77 to 85 % under 150 Hz, two hits differ by exactly 0 |
| The click | it is the Charge sweep, not the amp attack | highs above 3 kHz in the first 4 ms against the peak: sweep 0: -59 dB, 1: -54, 2: -40, 3: -29, 4 octaves: -14 dB; the amp attack from 0.2 to 4 ms changes it by 1 dB |
| Fusion | the stored last emission pushes the read phase of this one (1.4) | clean up to 30 %, an octave-down voice from about 35 % (29 % of the energy at 40 %, 48 % at 50 %), noise from 60 % (9 %) to 71 % at 100 % |
| Stability | a seeded hash per emission decides: fire or skip, how late, how loud, which Charge (1.5) | fired cycles: 95 %: 90 %; 80 %: 64 %; 50 %: 26 %; 0 %: 2.5 % (2.8 ticks a second on a 110 Hz note). Same Seed and key: identical; another Seed: a different pattern |
| Element 115 | a tanh drive of 24 e^2 dB; above 100 % 'critical' lengthens Half-life and raises Fusion with the note's level (1.7) | critical at 125 %: a loud note growls (centroid 69 to 141 Hz), a soft one stays clean; at 150 % a loud note breaks up |
| DC | a 12 Hz one-pole high pass after Element 115 | an emission is not symmetric: -27 dB of DC before, -43 dB after |
| Sub | Octave gets a third choice: **0** (the note itself) | a sample slice has little fundamental; psy notes at 40 to 60 Hz need the sine on the note, not an octave under it |
| Hover's drift | a new control **Drift** (id `drift`): a seeded slow walk of Charge | the contract asked for it without a control |

### 1.2 What we take and what is new

- **Pulsar synthesis** (Curtis Roads): a short waveform followed by silence, repeated at the pitch; the short waveform's own speed sets a formant that is independent of the pitch; pulses can be masked (left out). We take exactly these three ideas: emission + rest, Charge as the formant, Stability's skipping.
- **Formant-wave (FOF) synthesis** (Xavier Rodet) and **VOSIM** (Kaegi, Tempelaars): one decaying grain per pitch period, the decay sets the formant's width; VOSIM repeats the grain a few times inside the period with falling level. We take the decaying window (Half-life) and the repeats (Fission).
- **Phase distortion** (the resonant waves of 1980s phase-distortion synths): a sine at a higher rate, restarted and windowed each period, swept for a filter-like sound. Our Charge sweep is that idea with any waveform. The bending of the time axis itself is the Bend amplifier (run 2).
- **New here (not in those)**: (a) Fusion: each emission's read phase is pushed by the stored emission before it, a feedback with exactly one cycle of delay, which gives a clean tone, then a locked octave-down growl, then noise from one control; (b) the seeded pattern that makes a broken, crackling or ticking note repeat exactly, per key and Seed; (c) 'critical': the reactor's own settings run away with the note's level; (d) any slice of a dropped sample becomes an isotope through the same band-limited path; (e) all of it phase-locked so a hit is identical sample for sample, which masked or random grain methods normally are not.

### 1.3 The emission, per cycle

State per voice: `tpos` (where the current cycle started, in samples at 2 x sr, a fraction), the emission counter `n`, the stored last emission `yprev[257]`, the Charge phase sum, the DC blocker. With **Phase lock on, at every note start that is not legato: tpos = now, n = 0, yprev = 0, DC blocker state = 0, the Sub's phase = 0.** With Phase lock off only `n` and `yprev` are reset and the phase keeps running.

At the start of each cycle (when phi passes 1): read f0, the cycle length T = 2 sr / f0 samples, the settings, and the four pattern numbers u0..u3 (1.5). Then for every sample of the cycle, phi = (i - tpos) / T:

```
phe   = phi - jit                      (jit = 0 at Stability 100 %); nothing sounds while phe < 0
k     = Fission (1..8)
j     = min(floor(phe * k), k - 1)     the slot;   phl = phe - j / k   the place in the slot (in cycles)
theta = the sum of c(i) / T since the slot began   (c = Charge now, 1.3a; at the slot's first sample theta = c * phl)
theta = theta + FUS * yprev(phi)       (1.4)
decay = 2 ^ (-phe / half)              half = Half-life as a part of the cycle (0.02..1; critical makes it longer)
endf  = 1 while phi <= 1 - te, else 0.5 + 0.5 cos(pi (phi - (1 - te)) / te)         te = max(0.10, 4 f0 / 44100)
slotf = the same fade on x = phl * k with ts = max(0.10, 4 f0 k / 44100)            only when k > 1
rise  = 0.5 - 0.5 cos(pi min(phl / a, 1))        a = max(min(0.25 / c, 0.10 / k), 2 f0 / 44100)
y     = amp * table_m(theta mod 1) * decay * endf * slotf * rise
```

- `table_m`: the isotope's mip level m = clamp(floor(log2(0.5 sr / (cmax f0))), 0, 9), cmax = the largest Charge in this cycle. Chosen once per cycle; a level change never clicks because the emission starts and ends at zero. Linear interpolation in a 2048-point table.
- The decay is one multiply per sample (decay *= 2^(-1 / (T half))); the two fades and the rise are short raised cosines (a small table or a polynomial).
- After the cycle: store y on 257 equal points of phi (linear), smooth with a 3-point average: that is `yprev`. It is also the display report's 'one cycle' before the amplifiers. A skipped cycle halves `yprev`.
- **1.3a Charge now**: c = Charge x 2^(cenv x e^(-3 t / ctime)) x (65.406 / f0)^(1 - Key follow) x 2^(Drift walk, Hover only) x 2^(0.5 (1 - Stability)(u3 - 0.5)), then clamped to 0.25 .. max(1, 0.18 sr / f0). t = seconds since the note start (not restarted by a legato note). The sweep runs per sample, not per cycle: at 49 Hz a cycle is 20 ms, far too coarse for a 50 ms sweep. Sweep time = the time to 5 % of the sweep left.
- Isotopes in the lab (all sine phase, so every table starts at zero): Core (sine to saw), Hollow (odd harmonics), Prime (harmonics on primes), Shard (a moving formant bump). They are proposals; the engine's twelve tables (`wt_tables.h`) work the same way as long as each frame is rotated to start at a rising zero crossing (the rise fade covers what is left).
- **A sample slice as the isotope**: take the slice (Start, Size), fade both ends over 1/16 of it (raised cosine), resample to 2048 points, FFT, zero the DC and everything above harmonic 512, build the ten mip levels by keeping harmonics 1..2^m, normalise the top level to peak 1. Redo only when Start, Size or the sample change (one FFT of 2048 points, off the audio thread).

### 1.4 Fusion

FUS = 1.0 x fus^1.5 (in cycles of read phase). `yprev(phi)` = the stored last emission, read linearly at this phi. Each point of the cycle is its own feedback loop one cycle long: below about 35 % it settles (a slightly brighter, steady tone), then it flips between two states every other cycle (a voice one octave down, locked to the note), then it never settles (noise shaped by the window). Because the state is reset at the note start, the same note is the same every time even when it is noise: the contract's 'never the same twice' now means from cycle to cycle, not from hit to hit. Aliasing is not measured above 60 % (it is noise by design).

### 1.5 Stability: the seeded pattern

```
mix(h): h ^= h >> 16; h *= 0x7FEB352D; h ^= h >> 15; h *= 0x846CA68B; h ^= h >> 16        (32 bit, wrapping)
h  = mix(seed * 0x9E3779B1 + key * 0x85EBCA6B + n * 0xC2B2AE35 + 0x27D4EB2F)
u0 = h / 2^32;  h = mix(h + 0x9E3779B9);  u1 = h / 2^32;  ... u2, u3 the same way
```
key = the MIDI note number, n = the emission counter since the note start. Check: seed 115, key 36: n = 0 gives 0.648043, 0.235151, 0.144005, 0.114535; n = 1 gives 0.130711, 0.864563, 0.317387, 0.309797.

With s = Stability: the cycle fires when u0 < s^2 + 0.02 (1 - s); it starts late by jit = 0.30 (1 - s) u1 of a cycle; amp = 1 - 0.60 (1 - s) u2; its Charge moves by 2^(0.5 (1 - s)(u3 - 0.5)). At s = 1 nothing is drawn and amp = 1. The flags 'fired' go to the display report.

### 1.6 Band-limiting and cost

The reactor is computed directly at 2 x sr (no up-sampler is needed: it is a generator), Element 115 runs at 2 x sr, then one halfband down. Per output sample that is 2 x (one table read, one stored-emission read, about 8 multiplies, one tanh) + the halfband: about the cost of two plain wavetable oscillators and a drive. The Sub and everything after run at sr. For the Quality switch (lane N): High = 4 x (worst error -81 dB). The two worst cases at 2 x are a bright isotope with Charge 24 on a low note (-49 and -54 dB); everything else measured is under -59 dB.

### 1.7 Element 115, critical, DC, Sub

- e = Element 115 (0..1.5), crit = clamp((e - 1) / 0.5, 0, 1), L = the note's level now = velocity x amp envelope (0..1), read once per cycle for the reactor and per sample for the drive.
- Drive: g = 10^((24 min(e, 1)^2 + 6 crit L) / 20); out = tanh(g x) / tanh(g). Cheap form: tanh(v) = v (27 + v^2) / (27 + 9 v^2) for |v| <= 3, else the sign. 50 % is 6 dB of drive, 100 % is 24 dB. Level rises with it (a held psy note: -4.8 dB RMS at 0 %, -3.2 at 50 %, -0.7 at 100 %): that is wanted, it is the fuel.
- Critical (crit > 0): half = Half-life x (1 + 3 crit L); fus = Fusion + (1 - Fusion) x 0.6 x sqrt(crit) x L. A loud note lasts longer inside each cycle and starts to growl by itself; as the note fades it calms down again.
- DC blocker after the down-sampler: y[n] = x[n] - x[n-1] + r y[n-1], r = e^(-2 pi 12 / sr).
- Sub: added after the DC blocker, before the amp envelope; it does not go through the amplifiers (run 2 decides where it joins: planned straight to the centre). Sine: sin(2 pi p), p = the running sum of f0 x 2^Octave / sr, p = 0 at a locked note start. Octave 0, -1 or -2. Same isotope: mip level 3 of the isotope read at p.

### 1.8 Mode Pulse (the psy bass)

- The note is exactly Length long whatever the key does: amp = raised cosine up over 0.5 ms, hold, raised cosine down over the last 4 ms, ending at Length (no tail; the measured length is 84.9 ms for 85 ms). Phase lock is forced on. The Charge sweep restarts with every note.
- Recipe 'psy A' (example 1): Core 35 %, Charge 1, Key follow 100 %, sweep +3 octaves, 50 ms, Half-life 100 %, Fission 1, Fusion 0, Element 115 60 %, Length 85 ms, notes E1 to A1.
- How to shape it: more click = more sweep (table above); rounder = Core toward 0 %; harder = Element 115 up; a ghost octave = Fission 2 (it removes the fundamental: fundamental 28 dB under the 2nd harmonic, so use the Sub with it).

### 1.9 Mode Hover (humming and deep bass)

- Sustained, Mono with Glide: the pitch moves as a one-pole on log2(f0) with time constant Glide / 3. A legato note does not restart the phase, the pattern counter, the sweep clock or the envelope.
- Drift walk: targets v_j = 2 u0(seed, key of the first note, 100000 + j) - 1 at 0.8 a second, joined by half-cosines; Charge x 2^(1.0 x Drift x walk).
- Recipe 'hum' (example 4): Core 20 %, Charge 3, no sweep, Half-life 90 %, Fusion 42 %, Element 115 45 %, Drift 80 %, Glide 70 ms, Sub -3 dB one octave down, played on F2 so the Sub is at 44 Hz. Measured alone: 42 % of the energy in the Sub's band, centroid moving between 181 and 315 Hz, DC -69 dB, one channel (mono-safe by construction until Focus and the Emitters arrive in run 2).

### 1.10 Contract changes made in run 1 (docs/alpha-centauri-instrument.md, section 2)

| id | was | now |
|---|---|---|
| charge | default 2 | default 1 |
| half | default 60 | default 100 |
| cenv, ctime | defaults 1.5, 60 | defaults 3, 50 |
| suboct | -1 or -2 | 0, -1 or -2 (default -1) |
| drift (new) | - | Drift (Hover), 0..100 %, default 20 |

### 1.11 For AS3: checks the engine can run against the lab

`tools/as-lab/run1_numbers.json` holds the numbers above. The simplest checks: two Pulse notes on one key are bit-identical; a Pulse note of 85 ms is silent from 85 ms on; the pattern numbers of 1.5; Fusion 50 % on a 55 Hz note with Charge 2 puts 40 to 55 % of the energy on odd multiples of 27.5 Hz; Stability 50 % fires 22 to 30 % of 2200 cycles.
---

## 2. The three amplifiers, Focus, the Emitters, modes Tick and Beam (contract 1.2 to 1.5)

Reference code: `tools/as-lab/amps.py` (and `bend_warp`, `fold` in `reactor.py`). Numbers: `run2_numbers.json`.

### 2.1 What was decided, in short

| Choice | Decision | Why (measured) |
|---|---|---|
| The signal path | up to three **readers** of the reactor (one per amplifier, each a full emission train with its own cycle clock) -> Element 115 -> down to sr -> DC blocker -> x amp envelope -> the amplifier -> its emitter (tilt, pan) -> sum + Sub in the centre -> side high-pass 150 Hz -> Level (2.6) | Focus needs each amplifier on its own pitch; at Focus 100 % the readers are the same numbers and are computed once (one reader when Mass and Folds are 0, two otherwise) |
| Bend | the pull is **inside the emission**: the cycle's phase is warped by a closed-form curve before the emission formula of 1.3 is run (2.2). Folds: a sine fold of the emission | no extra oscillator, stays phase-locked, starts and ends at zero; error against a 16 x render at 2 x: Mass alone worst -66 dB, median -79 dB; with Folds worst -43, median -78 dB (4 x: -75 and -92 dB) |
| Mass's default | **0** (was 30) | Bend at Mass 0 and Folds 0 passes the reactor through bit for bit, so the default sound is run 1's measured psy bass; Mass 30 takes its fundamental from 54 % to 48 %, Mass 60 to 32 % |
| Lattice | 12 two-pole resonators in parallel on real crystal ratios, morphed on a log scale; a level rule that keeps a struck and a long-fed crystal equally loud (2.3) | mode frequencies within 0.1 cent; a tick through the crystal peaks -10 to +13 dB (median +1) against the bare tick over 72 settings; without the rule the spread was 45 dB |
| Strike | how long the reactor feeds the crystal: 2 ms at 0 %, 63 ms at 50 %, 2 s at 97 %, always from 98 % | one control goes from a struck object to a driven, singing crystal |
| Beam | a comb with a moving delay, 4-point Lagrange read, output x sqrt(1 - Feedback^2) (2.4) | tuning error 0.0 to 0.3 cents from 55 Hz to 5 kHz; ring 80 to 85 % of the ideal (the interpolator's small loss) |
| Mode Beam | the **note's own pitch** makes the sweep (reader and comb together), one-shot of exactly Time (2.8) | zaps against a 16 x render: -65 dB (5 octaves in 40 ms) to -97 dB (a slow rise); lengths 39.6, 79.1, 149.7, 399.6 ms for 40, 80, 150, 400 |
| Mode Tick | exactly N cycles of the reactor, then silence; the crystal and the comb ring out (2.7) | a bare tick is one cycle long: C6 0.93 ms, C7 0.45 ms (to -40 dB), peak 0.09 to 0.2 ms after the note start, centroid 4.6 and 8.6 kHz, two hits differ by exactly 0 |
| Focus | Bend never moves (it holds the note with the Sub); Lattice and Beam move apart: Detune -+35 cents, Interval in octaves and fifths, Time 45 and 90 ms, and a fan of 70 % left and right (2.5) | the bass stays phase-locked to the Sub whatever Focus does |
| Belly first | two parts. Always on: the side signal is high-passed at 150 Hz. The switch: the three emitters are centred | a detuned, panned bass with Belly off: mono sum under 150 Hz changes by -0.06 dB, left and right correlate 0.97 under 150 Hz and 0.85 above 300 Hz; the low band moves by 2.2 dB (the wanted motion); with Belly on: correlation 1.00 |
| Pulse stays exact | in mode Pulse the Lattice's and the Beam's outputs are gated by the same Length window | psy bass with a 2 s crystal on it: silent from 84.9 ms; with Beam at -4 dB: 85 ms, identical on every hit, fundamental 63 % |
| Pitch of a cycle | T is read at the exact (fractional) start of the cycle: f(tpos), linear between the two samples around it | with f taken at the next whole sample a fast sweep rendered at two rates drifted apart (-14 dB); now -65 dB |

### 2.2 Bend: Mass, Lens, Folds

With m = Mass (0..1) and Lens (0..1), per cycle:

```
a  = 1 - 0.90 m                         the wave's speed far from the Lens point (10 % at Mass 100 %)
x0 = 0.05 + 0.90 Lens                   the Lens point in the cycle
wd = 0.25 (1 - m)^2 + 0.01              the width of the pull
A(wd) = atan((1 - x0) / wd) + atan(x0 / wd)
b  = (1 - a) / (wd A(wd))
w(phi) = a phi + b wd (atan((phi - x0) / wd) + atan(x0 / wd))          w(0) = 0, w(1) = 1, always rising
```

The emission of 1.3 is then computed with w(phi) in place of phi everywhere (jitter, Fission slots, the read phase, the decay, the fades, the Fusion read and store). theta advances by c x (w(phi_i) - w(phi_i-1)) per sample. The wave crawls through most of the cycle and whips through its content at the Lens point: the peak speed is a + b = 1.4 at Mass 25 %, 2.7 at 50 %, 9.0 at 75 %, 29 at 100 %. Lens near 0 puts the whip at the start of the cycle (hardest, brightest: centroid of a 55 Hz note at Mass 70 %: 122 Hz at Lens 0, 78 Hz at 50 %, 95 Hz at 100 %).

- Band limit: the peak speed is held so that f0 x Charge x (a + b) <= 0.18 sr: if it is over, widen wd (three rounds of wd = max(wd, (1 - a) / ((0.18 sr / (c f0) - a) A(wd)))). The mip level counts the speed: m = floor(log2(0.5 sr / (cmax f0 (a + b) (1 + 1.5 Folds)))).
- Because the fades of 1.3 now pass quickly near the Lens point, two more fades run on the unwarped phi when Mass > 0: a rise over 2 f0 / 44100 of a cycle and a fall over the last 4 f0 / 44100.
- **Folds** (0..8, continuous): y = y + min(Folds, 1) x (sin(0.5 pi (1 + Folds) y) - y), on the finished emission, before Element 115. Folds are held at (0.25 sr / (cmax f0 (a + b)) - 1) / 1.5 so a high note cannot alias (at 3.1 kHz at most 1.7 folds). Fusion stores the emission before the fold.
- The constants a, b, wd, x0 change only when Mass, Lens or the limit change: once per cycle is enough. Cost per sample: two atan (or a 257-point table of w per cycle, rebuilt when the settings move).
- Bend's output = its reader x Bend level. At Mass 0 and Folds 0 it is the reactor itself.

### 2.3 Lattice

Ratios of the 12 modes (the lowest mode = 1):

| Shape | from | ratios |
|---|---|---|
| Cubic (0 %) | a simple cubic crystal: sqrt(h^2 + k^2 + l^2), the whole numbers 1 2 3 4 5 6 8 9 10 11 12 13 (7 cannot be made of three squares) | 1, 1.4142, 1.7321, 2, 2.2361, 2.4495, 2.8284, 3, 3.1623, 3.3166, 3.4641, 3.6056 |
| Hex (33.3 %) | a hexagonal sheet: sqrt(h^2 + h k + k^2): 1 3 4 7 9 12 13 16 19 21 25 27 | 1, 1.7321, 2, 2.6458, 3, 3.4641, 3.6056, 4, 4.3589, 4.5826, 5, 5.1962 |
| Quasi (66.7 %) | a Fibonacci chain (a one-dimensional quasicrystal): start at 1, add steps in the order L S L L S L S L L S L with L = 0.6180, S = 0.3820 | 1, 1.618, 2, 2.618, 3.2361, 3.618, 4.2361, 4.618, 5.2361, 5.8541, 6.2361, 6.8541 |
| Harmonic (100 %) | the harmonic series | 1 to 12 |

Between two neighbours mode k slides on a log scale: r_k = exp((1 - t) ln A_k + t ln B_k).

```
base = (Fixed ? 261.626 : f0 x the Focus ratio) x Size          the lowest mode in Hz
f_k  = base x r_k            (left out when f_k >= 0.45 sr or < 16 Hz)
T60_k = Ring x r_k^-0.8      (higher modes die sooner)       rho_k = e^(-6.908 / (T60_k sr))
g_k  = r_k^-0.5 x max(1 - rho_k, 1 / n_exc)
y_k[n] = g_k (x[n] - x[n-2]) + 2 rho_k cos(2 pi f_k / sr) y_k[n-1] - rho_k^2 y_k[n-2]
Lattice out = Lattice level x the sum of the y_k
```

- The feed x = Lattice's reader (after Element 115 and the amp envelope) x e^(-t / tau), tau = 0.002 x 1000^Strike seconds (t since the note start); from Strike 98 % there is no window.
- n_exc = how many samples the feed lasts: tau x sr; in mode Tick the smaller of that and Emissions x sr / f0; with no window: endless (so g_k = r_k^-0.5 (1 - rho_k)). This is the level rule: a resonator fed for n samples on its own frequency builds up n times, so dividing by the smaller of the feed's length and the resonator's own memory keeps struck, short and sung crystals within about 10 dB of each other.
- Twelve resonators are three SIMD lanes of four; coefficients are set at the note start and, when the pitch glides, once per block.
- Tuned percussion: Size 1 and the note play the crystal; Fixed makes it one object whatever the key. Size 20 with Fixed puts the lowest mode at 5.2 kHz (the hat of example 1).

### 2.4 Beam

```
fb(t) = f0 x the Focus ratio x 2^(Sweep x e^(-3 t / Time))       t since the note start; held between 16 Hz and sr / 8
D = sr / fb (Polarity All, s = +Feedback)     or     sr / (2 fb) (Polarity Odd, s = -Feedback)
y[n] = x[n] + s x y(n - D)                    Beam out = Beam level x sqrt(1 - Feedback^2) x y
```

- y(n - D) is read with a 4-point Lagrange interpolator on the samples at delays k-1, k, k+1, k+2 (k = floor(D), d = D - k): weights -d(d-1)(d-2)/6, (d+1)(d-1)(d-2)/2, -(d+1)d(d-2)/2, (d+1)d(d-1)/6. D is never under 4 samples. The delay moves per sample; a moving delay pitch-shifts what is ringing in it, which is the laser sound.
- Odd: the comb sounds on the note with odd harmonics only (hollow); All: every harmonic.
- On a note that sits on the comb's pitch the level rises by sqrt((1 + F) / (1 - F)): 6 dB at 60 %, 13 dB at 90 %, 23 dB at 99 %. That is the scream; presets trim Beam level.
- In every mode but Beam the sweep runs at each note start that is not legato and lands on the note. Feedback 0 makes Beam a plain second voice (used for the wide bass, example 8).

### 2.5 Omicron, Delta and Focus

- Delta: all three amplifiers sound by their levels. Omicron: only the selected one (asel) sounds; the others are not computed.
- Focus, u = 1 - Focus. Bend's reader never moves. Lattice and Beam:

| Spread | Lattice | Beam |
|---|---|---|
| Detune | -35 u^1.5 cents | +35 u^1.5 cents (4.4 cents at Focus 75 %, 12.4 at 50 %, 22.7 at 25 %, 35 at 0) |
| Interval | zones of u: under 0.2: 0; 0.2: +12; 0.4: +12; 0.6: +12; 0.8 and up: +24 semitones | 0; 0; +7; +19; +19 semitones |
| Time | later by 45 u^2 ms | later by 90 u^2 ms (a delay line on the amplifier's output: 11 and 22 ms at Focus 50 %) |

- A moved reader is a full reactor on f0 x ratio with the same settings, Seed and note start (its own cycle clock, counter and stored emission); the crystal's base and the comb's pitch follow their reader.
- Stereo: Lattice's place moves 0.7 u to the left and Beam's 0.7 u to the right, added to the emitters' own places (not while Belly first is on).
- The display report's focus error = u.

### 2.6 The Emitters, Belly first and the Sub

Per amplifier, in this order:
- **Up and down** (ey, -100..100, ty = ey / 100): a tilt. lp = one-pole low pass at 1 kHz (k = 1 - e^(-2 pi 1000 / sr)); out = 10^(-3 |ty| / 20) x (10^(-9 ty / 20) lp + 10^(9 ty / 20) (x - lp)). Measured at ty = 1: -10 dB at 100 Hz, +2.5 dB at 1 kHz, +5.4 dB at 10 kHz; at ty = -1: +6, +3, -8 dB.
- **Left and right** (ex): pan p = clamp(ex / 100 + the Focus fan, -1, 1), equal power: left = sqrt(2) cos((p + 1) pi / 4), right = sqrt(2) sin((p + 1) pi / 4) (the centre is 1 and 1, so a centred patch is exactly run 1's level).
- **Distance from the centre** sets the send to the Field: send = 0.3 + 0.7 x min(1, (ex^2 + ey^2) / 100^2) (run 3, section 3.7).
- **The Sub** goes straight to the centre, past the amplifiers and emitters, times the amp envelope.
- **Belly first**: (1) always, on the instrument's sum: mid = (L + R) / 2, side = (L - R) / 2 through a two-pole Butterworth high pass at 150 Hz, L = mid + side, R = mid - side. One biquad for the whole instrument, not per voice. (2) the switch on: every pan is 0 (the tilt and the Field send still act).

### 2.7 Mode Tick

- The reactor fires for exactly Emissions cycles of the note (cycles that Stability skips count), then it is silent; the voice lives until the crystal and the comb are under -80 dB. Phase lock is forced on. The amp envelope is flat for the tick; velocity scales it.
- The key sets the tick's length (one cycle): C5 1.9 ms, C6 0.96 ms, C7 0.48 ms. Charge sets its brightness, Half-life thins it, Emissions makes a short buzz (three at C7: 1.4 ms).
- Recipes (examples 1 to 4): bare tick: Core 60 %, Charge 4, Half-life 50 %, Element 115 40 %, Emissions 1, played C6 to C7. Hat: the same with Emissions 2 and Lattice -4 dB, Strike 0, Fixed, Size 20, Shape Hex, Ring 22 ms. Metal: Bend off, Lattice 0 dB, Strike 0, Cubic, Ring 70 ms, played around D6. Rim: Core 80 %, Bend -8 dB, Lattice Hex, Ring 110 ms, played around D5. Glass: Charge 3, Bend -14 dB, Lattice Quasi, Ring 900 ms, played as a melody C5 to G6.

### 2.8 Mode Beam

- One-shot of exactly Time: pitch(t) = f0 x 2^(Sweep x e^(-3 t / Time)), held under 0.2 sr; every reader and the comb follow this pitch (the comb gets no second sweep). The Charge sweep is off unless set. Level: 0.5 ms up, then e^(-3 d t / Time), the last 3 ms down to zero; d = 1 (it fades with the fall) for zaps and about 0.2 for a rise that stays loud. In the engine d is the amp envelope's Decay; the lab calls it bdecay.
- Recipes (example 5): zap: Core 40 %, Charge 1, Sweep 4, Time 150 ms on C3. Short laser: Sweep 5, Time 40 ms on C4. Hollow laser: Core 100 %, Sweep 3, Time 80 ms, Beam -6 dB, Odd, Feedback 90 %. Vocal zap: Mass 75 %, Lens 20 %, Sweep 3, Time 220 ms on G2. Rise: Sweep -3, Time 400 ms, d 0.2 on C5. Long fall: Sweep 4.5, Time 1.2 s, Mass 50 %, Folds 1.5 on C2.

### 2.9 Cost for the engine (per voice, per output sample)

- One to three readers, each 1.6's cost (two table reads, about 8 multiplies and one tanh at 2 x sr, one halfband). One reader for a plain patch; two when Bend is bent and another amplifier is on; three only with Focus under 100 % on Detune or Interval and all three on.
- Bend: nothing more than the warp (a table of w per cycle) and one sine for Folds.
- Lattice: 12 biquads (3 SIMD lanes). Beam: one delay line with a 4-tap read. Emitters: 3 one-poles and 6 multiplies. Time spread: two delay lines of at most 90 ms.
- The 150 Hz side filter and the Field are per instrument.

### 2.10 Contract changes made in run 2 (docs/alpha-centauri-instrument.md)

| id | was | now |
|---|---|---|
| a1amt (Mass) | default 30 | default 0 (Bend passes the reactor through until Mass or Folds are raised) |
| folds | 0..8 | 0..8, continuous (not whole steps) |
| a2amt (Strike) | 'how much of the note's start excites it' | the time the reactor feeds the crystal: 2 ms (0 %) to 2 s, always from 98 % |
| belly | mono below 150 Hz and everything centred | the switch centres the three emitters; mono below 150 Hz is always on |
| focus | all three drift apart | Bend stays on the note; Lattice and Beam move (table 2.5) |

### 2.11 For AS3: checks the engine can run against the lab

`tools/as-lab/run2_numbers.json`. The simplest: with the amplifiers at their defaults the output equals section 1's; the 48 ratios of 2.3 to four decimals; an impulse into the Lattice (Cubic, base 500 Hz) rings at 500, 707.1, 866.0, 1000 Hz within 1 cent; an impulse into Beam (Feedback 95 %, All) at 440 Hz rings at 440 Hz within 1 cent and reaches -60 dB after 230 to 310 ms; a Tick of one emission on C7 is silent after 0.5 ms with Lattice and Beam off; a Beam note of 150 ms is silent from 150 ms on; a Pulse note stays silent after Length with Lattice Ring at 2 s; left equals right exactly with Belly first on; Focus 50 % Detune moves Beam by 12.4 cents.

## 3. Transmission, Abduction, mode Warp, the Field, the Waves (contract 1.6 to 1.8)

Reference code: `tools/as-lab/talk.py` (Transmission), `tools/as-lab/space.py` (Abduction, Waves, Morph, Field, Echo), `warp_note` in `amps.py`. Numbers: `run3_numbers.json`. Run 4 tuned the levels marked 'run 4' below (the Field's wet level, the hisses, the bursts); the table in 4.1 lists every decision. Nobody has listened yet.

### 3.1 What was decided, in short

| Choice | Decision | Why (measured) |
|---|---|---|
| Who speaks | **the reactor itself**: while talking, every cycle fires three emissions on top of each other, one per formant: Charge_k = F_k / pitch, Half-life_k from the formant's width (3.2). No filter bank | the voice stays phase-locked (two hits differ by exactly 0), runs through Element 115, Bend, Lattice, Beam, Focus and the Emitters like any sound, and is as clean as the reactor: 2 x against 16 x: -77 to -79 dB. A band-pass bank after the amplifiers was the other candidate: it needs a bright source to work on (a Charge 1 bass has almost nothing at 2 kHz for it to shape) and costs 3 filters per channel; the speaking reactor makes its own energy at each formant |
| vx code | nothing to reuse: native/instruments/vx_synth.cpp and vx_kit.cpp have no formant filter (they are a pitch corrector with a plain synth, and a drum kit) | so the formant table and the rules below are written here |
| Talk amount | the reactor's output = (1 - Talk) x the patch's emission + Talk x (0.6 x the three formant emissions + the sparks), before Element 115. Mode Talk = Talk 100 %; the `talk` control is for the other modes | a psy bass (85 ms, G1, Sub on the note at -8 dB): fundamental 78 % of the energy at Talk 0, 79 % at 35, 76 % at 60, 34 % at 100; without the Sub 71 % at 60 and 2 % at 100. So a talking bass uses Talk up to about 60 % or the Sub |
| Consonants | 'sparks' added to the reactor's output: band-passed noise for bursts and hisses at Language 0; at Language 100 a burst is one Tick (one sine cycle at 2 to 6 kHz) and a hiss is a small Beam chirp (3.3) | they pass through the amplifiers too (a crystal rings on every t and k) |
| Language | formants move on a log scale from the human table to an 'alien mouth': F1 stays, F2 = F1 x s, F3 = F1 x s^2, s = golden ratio^(0.5 + 1.5 v), v = how bright the human vowel is (3.2); widths halve; sparks cross-fade with equal power | F1 keeps open and closed syllables readable; three resonances in equal steps is something no human mouth makes (i: 270, 676, 1693 Hz; u: 300, 461, 707 Hz) |
| Abduction | pull c = (time / Time)^2; pitch += Direction x Depth x c octaves; Charge += half of that; emitters drawn to the top (Up) or bottom (Down) of the plate; a wobble that grows and speeds up (3.5) | pitch at Time = Depth exactly (2.00 octaves); back at zero 30.0 ms after release with Snap 30 |
| Mode Warp | one note = Morph from the patch to State B over Length + the Abduction pull run by itself over Length; One-shot cuts at Length, otherwise it holds at the target while the key is down (3.6) | no new controls; a 600 ms Warp with a 2 s crystal and a comb on it is silent from 600.0 ms |
| Field | 8 delay lines on golden steps with a Householder mix, 3 all-passes in front, a 150 Hz high-pass at the input; Shimmer = the space fed back one octave up (3.7) | T60 0.32 s (Space 10 %), 0.71 s (50 %), 1.98 s (100 %); tail centroid 6.9 to 8.5 kHz (glassy); left and right uncorrelated (-0.01); nothing under 150 Hz; stable at every Space with Shimmer 100 % |
| Space default | **0** (was 10) | the default psy bass with Space 10 % leaves a tail at -32.5 dB after its 85 ms; at 0 it is silent. 'No tail' is the point of mode Pulse |
| Field send | per emitter: 30 % in the centre to 100 % at the rim: send = 0.3 + 0.7 x min(1, (ex^2 + ey^2) / 100^2); the Sub never goes to the Field | with the contract's 'distance only' a centred patch could not use Space at all |
| Waves | phase counted from the song's start, free or synced; Flight = a seeded smooth random path (3.8) | a bar repeats exactly in an export; the moving bass of example 7 loses 0.01 dB under 150 Hz in mono (correlation 0.99) |

### 3.2 The speaking reactor

- Per reader (2.1), per cycle, while Talk > 0: three more emissions with the formulas of 1.3, on the same cycle clock, the same isotope and mip rule, the same Bend warp and Folds, the same Stability pattern and Fission. For formant k: Charge = F_k / pitch (held to 0.25 .. 0.18 sr / pitch as always; the Charge sweep, Key follow and Drift do not act on it); Half-life = clamp(0.2206 x pitch / (W x B_k), 0.02, 1) with B = 80, 100, 140 Hz and W = 1 - 0.5 x Language (this is the emission's decay e^(-pi B t) written as a half-life in cycles); level G_k. Sum x 0.6. Fusion acts on each formant emission by itself (its own last emission).
- Vowels (F1, F2, F3 in Hz), levels G = 1, 0.5, 0.3: a 730 1090 2440; e 530 1840 2480; i 270 2290 3010; o 570 840 2410; u 300 870 2240; neutral 500 1500 2500.
- Language L (0..1) and Throat (st): v = clamp(ln(F2 / 600) / ln(2500 / 600), 0, 1); s = 1.618034^(0.5 + 1.5 v); alien = (F1, F1 s, F1 s^2); F_k = human_k^(1 - L) x alien_k^L x 2^(Throat / 12), clamped to 150 .. 7000 Hz. The same map is used for the consonants' formants.
- Tongue: formants glide to a new target with a one-pole in log frequency, time constant Tongue / 3. Levels G are smoothed with a 4 ms one-pole (time constant 4 / 3 ms). After a silence of more than 30 ms the formants start at the new syllable's first place (no glide from the old one).
- Measured: the spectrum's peaks sit within 34 cents (median) of the targets; they can only sit on harmonics of the note, and where two formants are close (alien o and u) they merge into one peak (worst 385 cents). Above a note of about 300 Hz the first formant is under the note and vowels blur, as in singing.

### 3.3 Letters, syllables, consonants

- Letters to phonemes (lower case, letters only): groups first: tch > t sh; sch, sh > sh; ch > t sh; th, ph > f; ng > n; qu > k w; ck > k; wh > w; rh > r; oo, uu > u; ee, ea, ii > i; ou, ow > a u; ai, ay > e i; oy > o i; aa > a. Then single letters: c > s before e, i, y, else k; q > k; x > k s; j > d zh; y > the glide y before a vowel, else i; a e i o u as written (a as in 'father', e as in 'bed', i as in 'see', o as in 'more', u as in 'moon'); b d f g h k l m n p r s t v w z as written. A final e after a consonant is silent when the word has another vowel. It is a simple reader, not English spelling: 'calling' is kal lin, 'down' is daun.
- Syllables: onset consonants, one vowel or two side by side (the second takes over halfway through the vowel's time), coda consonants. Between two vowels a single consonant starts the next syllable; of two or more the first closes this syllable. A word without a vowel gets the neutral vowel. '.', ',' or '-' typed between words = one silent step (ignored when Step is Note).
- Which syllable: Step = Note: every note-on takes the next syllable (the counter goes to 0 at the transport's start and when the text changes). Step = a note value: syllable number = floor(song position / Step), restarted on each step while a note sounds. The text loops. Random on: syllable n = `random_syllable(tseed, n)`: four numbers from the pattern hash of 1.5 with key 7 pick an onset from (none, none, k, k, t, z, z, r, n, v, sh, g, m, l, ks, kr, zr, f, d, h), a vowel from (a, a, e, i, i, o, u, u), a coda from (six times none, n, k, sh, r, ks, m), and with chance 0.2 a second vowel. Seed 51 starts: kra di muim foin shum zruks ke ksa mur ho zik ne. The lab loops six syllables in example 1; a loop length control is a proposal for run 4.
- Timing inside a syllable of length Ls (the note's or step's length): onset consonants start at the note start, one after the other; the coda ends at Ls; the onset is shortened to fit 40 % of Ls, the coda to 35 %.
- Plosives p b t d k g: a closure (28 ms, voiced 14 ms; silent, voiced: F1 only at 0.25), then a burst of 10 ms, then the formants start from the consonant's place and glide to the vowel: place (F1, F2, F3) p b 250 900 2200; t d 250 1800 2700; k g 250 2400 2600. Burst at Language 0: white noise through a band-pass (p b 1 kHz, t d 4.5 kHz, k g 2.2 kHz, Q 1.5) x e^(-3 t / 10 ms), level 0.4 x a gain per place (p b 1.25, t d 0.5, k g 1.0; run 4, was 0.7 for all); at Language 100: one tick at level 0.7: sin(2 pi f t) x sin^2(pi f t) for one cycle, f = 2 kHz (p b), 6 kHz (t d), 3.5 kHz (k g).
- Fricatives (band Hz, Q, ms, level; alien chirp from > to Hz in ms): s 6500, 3, 70, 0.11; 9000 > 3000 in 45. z 6500, 3, 60, 0.08, voiced; 2000 > 7000 in 45. sh 3200, 2.5, 70, 0.11; 5000 > 1500 in 45. zh 3200, 2.5, 60, 0.08, voiced; 1500 > 5000 in 45. f 5000, 0.7, 55, 0.056; 7000 > 5000 in 25. v 5000, 0.7, 50, 0.045, voiced; 5000 > 7000 in 25. h 1500, 1, 50, 0.068; 1200 > 2400 in 40. (Levels of run 4: 5 dB under run 3's.) Noise with 5 ms fades; voiced ones keep the formants at 0.35, 0.12, 0.05. The chirp: a sine sweeping on a log path x e^(-3 t / length), level 6.2 x the fricative's (run 4; the same loudness as run 3's 3.5 x the old levels). Human and alien versions are mixed cos(pi L / 2) and sin(pi L / 2).
- Nasals and glides (formants; levels; ms): m 250 1000 2200; 0.6 0.1 0.03; 55. n 250 1500 2600; the same; 55. l 350 1100 2700; 0.7 0.35 0.2; 45. r 350 1250 1600; 45. w 300 650 2300; 45. y 270 2250 3000; 45.
- The noise must repeat: restart its generator from (Seed, syllable number, consonant number). Throat moves the sparks' bands with the formants.
- Measured at 110 Hz against the vowel that follows (run 4's levels): the s of 'sa' is 8 dB quieter (RMS) at Language 0 and its chirp 2.6 dB quieter at Language 100; the burst of 'ta' peaks 2.5 dB under the vowel at Language 0 and 1.5 dB under it as a tick. During a voiced burst the formants sound at 0.3, 0.15, 0.1. The display report's 'current vowel' is F1 and F2 after Language and Throat.

### 3.4 Mode Talk

Mode Talk plays like Hover (held, glide, Mono) with Talk at 100 % and no Charge sweep. In every other mode Transmission runs the same way at the `talk` amount: a Pulse note speaks one syllable in its Length (example 1), a Tick with Talk makes consonant-only clicks.

### 3.5 Abduction

While Abduct is held, with p = clamp((t - press) / Time, 0, 1):
- pull c = p^2; wobble depth w = Wobble x p^1.5; wobble phase = 2 pi x Rate x the integral of (1 + p) dt (the rate doubles on the way).
- pitch += s x Depth x c + 0.25 x w x sin(phase) octaves (s = +1 Up, -1 Down). Charge += s x 0.5 x Depth x c + 1.0 x w x sin(phase - pi / 2) octaves (on top of following the pitch).
- emitters: ex' = ex x (1 - c); ey' = ey + (s x 100 - ey) x c. So Up makes the sound brighter, centred and (by the send rule) deeper in the Field; Down darker.
- release: c and w go to 0 in a straight line over Snap (0 ms = the next block). Hold on: c stays, w goes to 0 over Snap; pressing again lets go (then it snaps back).
- The pull is one per instrument (all voices move together). With the mod wheel (abmw) p is the wheel's value itself and Time is not used.
- Measured: c = 0.06, 0.25, 0.56 at a quarter, half and three quarters of Time; Wobble 40 % swings the pitch +-0.10 octave when it has arrived.

### 3.6 Mode Warp

One note of Length (free or synced): w = t / Length.
- Morph: every continuous control goes from its value to State B's value along w (Charge, Ring, the Beam's Time, the sweep time and Size on a log scale, the rest in their own units). Switches and lists keep the patch's value. Fission moves in whole steps. A control missing in State B does not move.
- The Abduction settings (Direction, Depth, Wobble, Rate) run by themselves with p = w: the Warp's pitch path. Depth is what the riser or the drop covers. The Abduct button still works on top.
- One-shot on: the note is cut at Length with a 3 ms fade, the crystal and the comb too (as in Pulse); the Field rings on. One-shot off: it stays at the target (w = 1) while the key is held, then the release.
- The level is the amp envelope's: for a riser that swells set Attack near Length (the lab uses (t / Attack)^2).
- Recipes (example 5): riser: Core 50 %, Charge 2, Beam -8 dB Feedback 80 % Sweep 0, State B: Stability 82 %, Fusion 50 %, Mass 70 %, Folds 2.5, Charge 6; Up 2.5 octaves, Wobble 50 % at 6 Hz, Length 2 bars, on G2, Space 40 %, Shimmer 50 %. Drop: the same patch at Charge 4, State B: Fusion 60 %, Mass 50 %, Charge 1; Down 3 octaves, Wobble 70 % at 5 Hz, Length 1 bar, Attack 5 ms, on F4, Echo 30 %.

### 3.7 The Field and the Echo (one per instrument, stereo)

- Input: the sum over the emitters of send x the emitter's panned signal (3.1), plus 30 % of the Echo's output; through a two-pole 150 Hz high-pass; then three all-pass stages (5.3, 7.9, 3.1 ms; gains 0.6, 0.6, 0.5; the right channel's are 7 % longer).
- Eight delay lines of 19 ms x 1.618034^(k / 3.5), k = 0..7, rounded to an odd number of samples with no common divisor (at 44.1 kHz: 839, 961, 1103, 1267, 1453, 1667, 1913, 2195). Left feeds the even lines, right the odd ones. Each line's output v_k: loss g_k = 10^(-3 d_k / (T60 sr)), T60 = 0.3 x 8^Space seconds; top loss: v = h x v + (1 - h) x lowpass(v) with a one-pole at 5 kHz and h = g_k^(1 / 0.6 - 1) (above 5 kHz it dies in 60 % of the time). Mix: fb_k = v_k - (2 / 8) x the sum of all v. Line input = its channel's input + shimmer + g_k x fb_k.
- Output: left = 0.75 x (v0 - v1 + v2 - v3 + v4 - v5 + v6 - v7), right = 0.75 x (v0 + v1 - v2 - v3 + v4 + v5 - v6 - v7); wet level = 0.38 x Space x 8^(-Space / 2) (run 4, see 4.1; was Space x 0.5).
- Shimmer: mono = 0.25 x (left + right) before the 0.75; an octave-up shifter (two read taps with sin^2 windows of 80 ms, half a window apart, each running twice as fast as the write point, at least 19 ms behind it); a one-pole 5 kHz low-pass; x 0.6 x Shimmer x (1 - 0.5 x Space) into every line's input. Measured stable for Space 5 to 100 % at Shimmer 100 %: T60 becomes 0.72, 0.82, 1.06, 1.54, 2.36 s.
- Echo: input = the same send sum, mono, 150 Hz high-pass. Repeat r (1, 2, 3 ...) comes r x time later at Feedback^(r - 1), to the left when r is odd, to the right when even, x 1.41; each pass goes through a 6 kHz one-pole low-pass and a 200 Hz one-pole high-pass. Level = Echo. Time from `enote` at the song's tempo. Measured at 250 ms, Feedback 50 %: left at 250, 750, 1250 ms, right at 500, 1000 ms.
- Cost: 8 delay reads, 8 one-poles, 16 adds, 2 shifter taps per sample for the whole instrument; skip the Field when Space is 0 and its tail is under -90 dB.

### 3.8 The Waves and Flight

- Phase = phase0 + song time x rate (free: Hz; synced: one cycle per note value); when the transport is stopped it runs from the note that woke the instrument. Shapes over the phase fraction x: Sine sin(2 pi x); Triangle 4x, 2 - 4x, 4x - 4 (starts at 0, rises first); Saw 1 - 2x (falls: a pump); Square +1 then -1; the jumps of Saw and Square pass a 1 ms one-pole.
- Flight: a new place in -1..1 at every whole phase, value j = 2 x pattern(seed, 200 + wave number, 100000 + j)[0] - 1, joined by half-cosine paths (`reactor.flight`; Hover's Drift is the same thing with key = the note). Seeded, so it repeats from the song's start.
- A target moves by amount x wave x half of the control's range, on the control's own scale (dB for levels, octaves for Charge, Size, times and rates, semitones for Tune), then clamped. Example 7: Flight at 1.1 Hz on Charge with 1.4 octaves (amount 40 %), Triangle one per beat on Mass +-35 %.
- The second envelope (ma..mr, mto, mamt) uses the same target rule, one-sided (0..1).

### 3.9 Contract changes made in run 3 (docs/alpha-centauri-instrument.md)

| id | was | now |
|---|---|---|
| space | default 10 | default 0 (3.1) |
| talk, mode Talk | Talk amount (any mode) | mode Talk speaks at 100 %; `talk` is the amount in the other modes |
| text | a string | '.', ',' and '-' between words give one silent step |
| e1x..e3y (Field send) | distance from the centre | 30 % in the centre to 100 % at the rim; the Sub never goes to the Field |
| mode Warp | everything sweeps | Morph to State B plus the Abduction pull over Length; One-shot cuts, otherwise it holds |
| abhold | stays | stays; pressing Abduct again lets go |

### 3.10 For AS3: checks the engine can run against the lab

`tools/as-lab/run3_numbers.json`. The simplest: Talk 0 % changes nothing (bit for bit the output of section 2); a held 'a' on A2 (110 Hz) at Language 0 has its three strongest envelope peaks within one harmonic of 730, 1090 and 2440 Hz; the same Pulse note with the same syllable twice differs by 0; 'proxima centauri calling' splits into prok si ma sen tau ri kal lin; random syllables of Seed 51 start kra di muim foin; Abduct Up, Depth 2, Time 1 s, Wobble 0: +2.00 octaves after 1 s, +0.50 after 0.5 s, back at 0 within Snap after release; a one-shot Warp of 600 ms is silent from 600 ms (Space 0); the Field's impulse response at Space 50 % falls 60 dB in 0.6 to 0.85 s and has nothing under 150 Hz; left and right of the Field correlate under 0.1; the Echo's repeats alternate left, right; Space 0 and Echo 0 leave the output untouched.

## 4. Everything together: final tuning, cheap forms, presets, reference numbers, proposals (run 4)

Reference code: `tools/as-lab/preset.py` (plays a preset given in the contract's ids and units through the whole lab), `make_presets.py` (the 20 presets, their Level, their test notes), `run4_measure.py` (writes `run4_numbers.json` and `reference.json`), `make_examples.py` (the eight examples, played from the presets). Nobody has listened yet: every decision here is by measurement and by what the genres need; the ear check is the user's.

### 4.1 Every guess, final

| What | Final | Why (measured, run4_numbers.json) |
|---|---|---|
| The Field's wet level (3.7) | **wet = 0.38 x Space x 8^(-Space / 2)** (was 0.5 x Space) | a longer room stores more energy: with the old law a steady sound sent in full came back +8.4 dB over the dry sound at Space 100 % and -1.7 dB at 50 %. Now -21.7, -14.1, -8.6, -5.4, -3.0 dB at Space 10, 25, 50, 75, 100 %: the room gets longer, not louder, and the dry sound always leads |
| Hisses (3.3) | levels s 0.11, z 0.08, sh 0.11, zh 0.08, f 0.056, v 0.045, h 0.068 (5 dB down); the alien chirp = 6.2 x the hiss level (as loud as before) | an s sat 3 dB under its vowel (RMS), far louder than in speech; now 8 dB under (sh 10 dB), still clear in a mix. The chirps at Language 100 % stay about 3 dB under the vowel: they are the point |
| Bursts (3.3) | level 0.4 x a gain per place: p b 1.25, t d 0.5, k g 1.0; the alien tick keeps 0.7 | the burst of 'ta' peaked 2 dB over its vowel and 't' was 5 to 8 dB louder than 'k' and 'p' after Element 115. Now t, k, p peak 2.5, 4.0, 4.9 dB under the vowel |
| Vowel levels G (3.2) | stay 1, 0.5, 0.3 | brighter than a speaking voice on purpose, so the words cut through a bass |
| Shimmer (3.7) | stays 0.6 x Shimmer x (1 - 0.5 Space) | stable at every Space (run 3); the new wet law does not touch the loop |
| Send from the centre, Wobble depths, Tongue (3.5, 3.7) | stay (30 %; pitch +-0.25 and Charge +-1 octave at 100 %; time constant Tongue / 3) | measured in run 3; nothing in the presets asked for more |
| Focus (2.5), the 150 Hz mono rule (2.6) | stay; 150 Hz is final (the contract's [guess] is removed) | the two stereo basses lose 0.06 and 0.01 dB under 150 Hz when left and right are added |
| Element 115 and level (1.7) | **not compensated** in the engine; each preset trims Level | Tight Orbit peaks at -6.3, -5.7, -2.4, -1.2 dB for Element 115 at 0, 50, 100, 125 %: 5 dB over the whole range. More fuel is louder, as a drive should be; the 20 presets are set so their test note peaks at -6 dB |
| Mode Beam's fade (2.8) | **d = 0.4 / the amp envelope's Decay in seconds, held to 0.05 .. 4**; level = e^(-3 d t / Time) | the default Decay (0.4 s) gives d = 1 (the zap fades as it falls); Decay 2 s gives 0.2 (a rise that stays loud). No new control |
| Mode Warp's level (3.6) | level = (t / Attack)^2; an Attack longer than Length is read as Length | a riser that swells over its whole Length whatever the tempo: set Attack to its top |
| Charge's default and the psy bass (1.8) | stay | the same hit on E1, F1, G1, A1: 76 to 84 % of the energy under 150 Hz, peak within 0.4 dB |
| Mode Tick's level | velocity only (flat) | a Needle on C7 is 0.5 ms long; an envelope has nothing to shape |

How strong the fundamental of an 85 ms hit can measure: the note is only 3.5 to 4.7 cycles long, so its energy is spread about 12 Hz wide whatever the synthesis; the share between 0.8 and 1.25 times the note is 26 to 46 % for Tight Orbit on E1 to A1 (run 1's wider band gave 51 to 54 %). The number to trust for 'is it a bass' is the share under 150 Hz.

### 4.2 The genre needs, checked on the presets

| Need | Preset | Measured |
|---|---|---|
| Psy bass: identical on every hit, 40 to 120 ms, strong low end, a controlled click | Tight Orbit | 84.9 ms, two hits differ by exactly 0, 78 % under 150 Hz, click -28.5 dB (above 3 kHz in the first 4 ms against the peak) |
| | Rubber Hull | 109.9 ms, 0, 83 %, click -30.4 dB |
| | Ghost Octave | 74.8 ms, 0, 76 %, click -20.6 dB |
| | Critical Line | 94.9 ms, 0; a soft hit (velocity 64): 88 % under 150 Hz, click -16.6 dB; a hard hit (127): 69 %, click -6.4 dB |
| | Pulse Talker | 84.9 ms, 0, 83 % (it speaks at Talk 55 % with the Sub on the note) |
| Drum and bass: deep, moving, mono-safe under 150 Hz | Hangar Hum | 41 % of the energy in the Sub's band (44 Hz), one channel |
| | Twin Engines | 39 % in the Sub's band; left and right match 0.93 overall; mono loss under 150 Hz 0.06 dB |
| | Deep Current | 42 %; match 0.93; mono loss 0.01 dB |
| Ticks: a few ms, bright, precise | Needle, Hex Hat, Cubic Strike | 0.5, 10 and 43 ms long (to -60 dB); centroid 8.3, 8.4 and 4.1 kHz |
| Zaps: clean sweeps of an exact length | Clean Zap, Hollow Laser, Vowel Zap | 149.7, 146.4 (80 ms + the comb's ring), 219.7 ms; aliasing as in 2.1 (-65 dB or better) |

### 4.3 CPU-cheap forms for the engine (each measured against the exact form)

| Part | Cheap form | Error |
|---|---|---|
| Element 115's tanh | v (27 + v^2) / (27 + 9 v^2) for abs(v) <= 3, else the sign; divide by the same form of g | worst 0.024 of full scale as a curve; on Tight Orbit, Critical Line, Vowel Zap, Hangar Hum the output differs by -37 to -46 dB and the level by 0.13 dB or less. It is a slightly different drive, not aliasing |
| Charge now (1.3a) | work out the exponentials once every 16 output samples (32 at 2 x), a straight line between | -53 to -72 dB on the psy basses (every 32: -41 to -59; every 64: -29 to -47: too coarse for a 40 ms sweep). **Use 16** |
| Bend's pull w(phi) (2.2) | a table of 257 points per reader, rebuilt when Mass, Lens or the speed limit change, read in a straight line | -67 dB worst (Vowel Zap, Mass 75 %), -91 dB at Mass 25 %; 65 points: -43 dB (too few); 1025 points for Quality High: -91 dB worst |
| The emission's decay | one multiply per sample: decay x 2^(-1 / (T half)); restart at 1 in each slot's first sample times 2^(-phe / half) there | exact |
| The three fades (1.3) | one shared raised-cosine table of 257 points | below the 2 x error |
| The speaking reactor (3.2) | the three formant emissions share the cycle clock, the Fission slot, the fades, the Bend table and the pattern numbers of their reader: only the read phase (one add), the decay (one multiply) and the table read are per formant | exact |
| The Lattice (2.3) | 12 resonators = 3 lanes of 4; modes over 0.45 sr or under 16 Hz are skipped; coefficients at note start and once per block on a glide; a voice whose crystal is under -90 dB is freed | exact |
| Readers (2.1) | one reader when Focus is 100 % and Mass and Folds are 0; two when Bend is bent; three only with Detune or Interval under 100 % and all three amplifiers on. Omicron computes one amplifier | exact |
| Sparks (3.3) | the noise bursts and chirps are a few ms each: make them when the syllable starts, into a small buffer per voice | exact |
| Field, Echo (3.7) | skipped at Space 0 and Echo 0 once their tails are under -90 dB; the Sub never enters | exact |
| Waves, Abduction, Morph | worked out once per block (16 to 64 samples), each target smoothed with the knob smoothing | not audible in the lab's renders at 64 |

Cost of the worst preset by count (Fusion Storm: three readers, Bend bent, Lattice and Beam on, Field and Echo): per output sample about 6 emission computations at 2 x, 3 tanh, 12 resonators, one comb read, and the shared Field. A psy bass is one reader and nothing else (AS3 measured 0.4 % of a core for a Pulse line in R1).

### 4.4 The four isotopes (the instrument's own tables)

The presets name them, so the engine needs them ahead of the twelve shared tables. Each is a set of harmonic levels a_k, k = 1..512, all in sine phase (every frame starts at a rising zero), level m of the mip set keeps harmonics 1..2^m, the top level is scaled to peak 1. p = Position (0..1). Eight frames (p = 0, 1/7 .. 1) with a linear blend between neighbours match the lab closely enough for the reference numbers.

- **Core** (sine to a full saw-like stack): a_1 = 1; for k > 1: a_k = k^-(1 + 5 (1 - p)^2) x min(1, 4 p).
- **Hollow** (odd harmonics, square-like): a_k = k^-(2.2 - 1.4 p) for odd k, 0 for even k.
- **Prime** (glassy): only the harmonics 1, 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61; the i-th of them (i from 0) has level (0.5 + 0.5 (i mod 2)) x k^-(1.6 - 1.1 p).
- **Shard** (a moving formant bump, nasal to metallic): c = 3 + 9 p; a_k = e^(-0.5 ((k - c) / (0.8 + 0.25 c))^2) + 0.6 / k^2.

The default isotope ('the first table' in the contract) is Core.

### 4.5 The 20 presets

`docs/alpha-centauri-presets.json`: the contract's defaults plus each preset's `set` (only what differs), in the contract's units; `b` inside `set` is State B. Level is set so the preset's test note peaks at -6 dB with everything on.

| Group | Presets |
|---|---|
| Psy bass (Pulse) | Tight Orbit, Rubber Hull, Ghost Octave, Critical Line |
| Deep bass (Hover) | Hangar Hum, Twin Engines, Deep Current |
| Ticks and metal (Tick) | Needle, Hex Hat, Cubic Strike, Quasi Glass |
| Zaps and lasers (Beam) | Clean Zap, Hollow Laser, Vowel Zap |
| Risers and drops (Warp) | Lift Off, Gravity Well |
| Talking | Pulse Talker (Pulse with Talk 55 %), First Contact (Talk) |
| Textures (Hover) | Geiger Field, Fusion Storm |

Held presets (Hover, Talk) carry Sustain 100 % because the engine's default amp envelope falls to 30 %. Lift Off and Gravity Well give Length both as a note value (two bars, one bar) and in ms at 145 bpm for a panel whose list has no '2/1'.

### 4.6 Reference numbers for the engine's checks

`tools/as-lab/reference.json`: for each preset the test note (key, tempo, velocity 127, how long a held key is held) and what the lab measured on it with the Field on: peak, RMS, length to -60 dB, centroid, the share under 150 Hz, the share on the note, how well left and right match, and for the psy basses 'two hits differ' (0) and the click. `how_to_compare` gives the tolerances (peak within 1.5 dB, length of Pulse, Beam and bare Tick within 0.5 ms, and so on). `exact` holds what must match to the digit: the pattern numbers, the first random syllables, the split of 'proxima centauri calling', the Field's line lengths, the 48 crystal ratios. The lab renders at 44.1 kHz with the isotopes of 4.4; an engine check should use the same.

### 4.7 The proposals (contract section 5, 'proposed by AS1'), built in `preset.py`

- **Pitch snap** (`penv` -4..4 octaves, `ptime` 2..500 ms; defaults 0, 30): pitch = f0 x 2^(penv x e^(-3 t / ptime)), t since the note start (not restarted by a legato note); every reader, the Sub, the crystal's base and the comb follow it. Every psy and drum and bass producer reaches for this first: it is the punch at the front of a bass hit and the 'tik' of a tick. Measured on Tight Orbit: the click goes from -28.5 dB to -19.5 (0.5 octave), -13.0 (1 octave) and -8.7 dB (2 octaves, all in 14 ms) while the length stays 84.6 to 84.9 ms, the share under 150 Hz stays 74 to 80 % and two hits still differ by exactly 0. It gives the click its own control, apart from the Charge sweep's squelch.
- **Accent** (`accent` 0..100 %, default 0): with v = velocity (0..1) and g = Accent x (2 v - 1): Charge sweep x (1 + g), Element 115 + 0.30 g (held in 0..1.5). At velocity 64 nothing changes. Psy lines live on accents, and a step sequencer's velocity lane then plays the squelch. Measured on Critical Line: at Accent 40 % a velocity of 32, 64, 95, 127 gives a centroid of 84, 96, 116, 191 Hz; at Accent 0 it is 96 to 98 Hz at every velocity (only the level moves).
- **Syllable loop** (`tloop` 1..32, default 8): random syllable n = `random_syllable(tseed, n mod tloop)`. A bass that says six invented syllables in a loop is a hook; an endless stream is not. Seed 51, loop 6: kra di muim foin shum zruks, and again.
- **Waves: Restart and the synced note value** (`w1retrig`, `w2retrig` 0/1, default 0; `w1note`, `w2note`, default 1/4): the contract has `w1sync` but no note value to sync to; the two note ids fill that. Restart on: the Wave's phase is 0 at every note start that is not legato (Flight starts its path again too). Without it a Wave on a Pulse bass breaks 'identical on every hit': two hits at different places in the bar differ by -28 dB; with Restart they differ by exactly 0, and the Wave becomes a per-hit shape (example 8, bar 4).
- Not proposed after all: a plain pass-through for the Lattice (two detuned voices already measure and read as a reese: Twin Engines); a Warp level curve (the squared Attack of 4.1 covers it); level compensation for Element 115 (4.1); a better 'ea' rule for the reader.

### 4.8 What AS3 changes for run 4

1. The Field's wet level: 0.38 x Space x 8^(-Space / 2) (4.1). 2. The hiss levels, the chirp gain 6.2, the burst level 0.4 with the gains per place, the tick at 0.7 (4.1; `talk.py` holds the table). 3. Mode Beam: d from the amp Decay. 4. Mode Warp: squared Attack, held to Length. 5. The four isotopes of 4.4, Core as the default. 6. The cheap forms of 4.3 where they help. 7. Checks against `reference.json` (4.6). 8. The proposals of 4.7 once the scheduling chat accepts them: until then the presets load without them (the ids are ignored: Rubber Hull loses its snap, Critical Line its accent, Pulse Talker loops 8 syllables instead of 6, Deep Current's Wave 2 needs a rate of 2.9 Hz at 174 bpm instead of the note value).

## Sources
- Curtis Roads, Microsound (MIT Press, 2001), chapter on pulsar synthesis; Roads, "Sound Composition with Pulsars", Journal of the Audio Engineering Society 49 (3), 2001: https://secure.aes.org/forum/pubs/journal/?elib=10198
- Xavier Rodet, "Time-Domain Formant-Wave-Function Synthesis", Computer Music Journal 8 (3), 1984; an overview of formant models: https://ccrma.stanford.edu/~jos/pasp/Formant_Synthesis_Models.html
- W. Kaegi, S. Tempelaars, "VOSIM: a new sound synthesis system", Journal of the Audio Engineering Society 26 (6), 1978: https://aes2.org/publications/elibrary-page/?id=3271
- Phase distortion synthesis: https://en.wikipedia.org/wiki/Phase_distortion_synthesis ; https://electricdruid.net/?p=226
- Crystal ratios: allowed reflections of a simple cubic and a hexagonal lattice: https://en.wikipedia.org/wiki/Miller_index ; the Fibonacci chain as a one-dimensional quasicrystal: https://en.wikipedia.org/wiki/Fibonacci_quasicrystal
- Modal (resonator bank) synthesis and comb filters: https://ccrma.stanford.edu/~jos/pasp/Modal_Expansion.html ; https://ccrma.stanford.edu/~jos/pasp/Feedback_Comb_Filters.html ; Lagrange interpolation for a moving delay: https://ccrma.stanford.edu/~jos/pasp/Lagrange_Interpolation.html
- Wave folding: https://ccrma.stanford.edu/~jatin/ComplexNonlinearities/Wavefolder.html
- Vowel formants (run 3): G. Peterson, H. Barney, "Control methods used in a study of the vowels", Journal of the Acoustical Society of America 24, 1952: https://en.wikipedia.org/wiki/Formant ; consonant places (locus): https://en.wikipedia.org/wiki/Locus_equation
- Feedback delay networks and the Householder mix: https://ccrma.stanford.edu/~jos/pasp/Feedback_Delay_Networks_FDN.html ; https://ccrma.stanford.edu/~jos/pasp/Householder_Feedback_Matrix.html ; all-pass diffusers: https://ccrma.stanford.edu/~jos/pasp/Schroeder_Allpass_Sections.html
