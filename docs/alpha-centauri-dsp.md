# Proxima Centauri: the exact DSP (task AS1, sound lab)

The contract is docs/alpha-centauri-instrument.md. This file gives the formulas and constants lane AS3 builds from. Every number comes from the prototypes in tools/as-lab/ (Python; `reactor.py` and `amps.py` are the reference code, `run1_measure.py` and `run2_measure.py` write `run1_numbers.json` and `run2_numbers.json`, `make_examples.py` renders the examples). Listening page: docs/alpha-centauri-listen.html.

Sections: 1 the Reactor, modes Pulse and Hover (run 1, done). 2 the three amplifiers, Focus, Emitters, modes Tick and Beam (run 2, done). 3 Transmission, Abduction, Warp, Field, Waves (run 3). 4 final tuning, presets, reference numbers (run 4).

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
- **Distance from the centre** sets the send to the Field: run 3 (planned: send = min(1, sqrt(ex^2 + ey^2) / 100)^2).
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

## Sources
- Curtis Roads, Microsound (MIT Press, 2001), chapter on pulsar synthesis; Roads, "Sound Composition with Pulsars", Journal of the Audio Engineering Society 49 (3), 2001: https://secure.aes.org/forum/pubs/journal/?elib=10198
- Xavier Rodet, "Time-Domain Formant-Wave-Function Synthesis", Computer Music Journal 8 (3), 1984; an overview of formant models: https://ccrma.stanford.edu/~jos/pasp/Formant_Synthesis_Models.html
- W. Kaegi, S. Tempelaars, "VOSIM: a new sound synthesis system", Journal of the Audio Engineering Society 26 (6), 1978: https://aes2.org/publications/elibrary-page/?id=3271
- Phase distortion synthesis: https://en.wikipedia.org/wiki/Phase_distortion_synthesis ; https://electricdruid.net/?p=226
- Crystal ratios: allowed reflections of a simple cubic and a hexagonal lattice: https://en.wikipedia.org/wiki/Miller_index ; the Fibonacci chain as a one-dimensional quasicrystal: https://en.wikipedia.org/wiki/Fibonacci_quasicrystal
- Modal (resonator bank) synthesis and comb filters: https://ccrma.stanford.edu/~jos/pasp/Modal_Expansion.html ; https://ccrma.stanford.edu/~jos/pasp/Feedback_Comb_Filters.html ; Lagrange interpolation for a moving delay: https://ccrma.stanford.edu/~jos/pasp/Lagrange_Interpolation.html
- Wave folding: https://ccrma.stanford.edu/~jatin/ComplexNonlinearities/Wavefolder.html
