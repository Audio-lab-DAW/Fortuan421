# Physical family: Prism, Resonant Matter, Filament, Lattice (task PHY), design 8 December 2026

The user (8 Dec 2026): "I first would like to build a model synthesis, waveguide, mass spring grid, and dispersion. We can try learned reverb networks as well after that, together with DDSP. And that's going to be separate. ... at the end, will build a neural audio model." Background and plain explanations: docs/research-new-devices-2026-12.md. The later phases: docs/sound-roadmap-2026-12.md.

**This document is the contract** for the lab lane (PHY1), the engine lane (PHY2) and the panel lane (PHY3): ids, ranges and defaults change only here, in the same push as the code. `[guess]` = tune by ear (PHY1 writes final numbers in docs/physical-dsp.md). `[check]` = physics from memory: PHY1 verifies against a source before it is shown in the app. Shown names are proposals; ids stay whatever the names become.

Built **only in 421Thalamus** (like Black Hole and Quasar): the web engine lets the sound through. Group in the browser: instruments under "Physical", effects under "Space & time" (Prism under "Tone").

## 0. Shared kit (native/instruments/phy_kit.h, PHY2)

All three instruments are **exciter -> body -> pick-up**. One kit, used by all:

| Part | What | Ids (same in every device that has it) |
|---|---|---|
| Exciter | Mallet (a raised-cosine pulse, width from Hardness), Pluck (a short filtered noise burst with a pluck-position comb), Bow (a friction curve: stick and slip, Pressure and Speed), Breath (filtered noise with a jet delay, Filament only), Audio in (the effect mode) | `exc` 'Mallet' 'Pluck' 'Bow' 'Breath' 'Audio', `hard` 0..100 %, `bpres` 0..100 %, `bspd` 0..100 %, `noise` -90..0 dB |
| Strike | where it is hit / plucked; zeroes the modes that have a node there | `strike` 0..100 % (default 23 %) |
| Pick-up | where it is heard, two pick-ups for stereo | `pick` 0..100 %, `pwid` stereo spread 0..100 % |
| Voices | 1..8, oldest released fades in 3 ms; Glide, Tune, Fine | `voices` 1..8 (4), `glide`, `tune`, `fine` (Quasar's ranges) |
| Effect mode | the device sits on an audio track; audio in is the exciter; the pitch comes from Key (song key root), MIDI from a chosen track, or a fixed note | `mode` 'Instrument' 'Effect', `ksrc` 'Fixed' 'Song key' 'MIDI track', `knote` C-1..G8 (C3), `mix` 0..100 % |
| Safety | every body is energy-limited: a soft limiter on the internal state, never a blow-up; output DC blocker | none |
| Render | one-shot to a sample, as Quasar and the Kick designer | button (page side) |

Hi-Fi (`sqHq(I)` / the Quality switch): 2x oversampling for the nonlinear parts (Bow, Bloom, Lattice collisions).

---

## 1. Prism (dispersion effect), type id `prism`

**How:** a chain of first-order all-pass stages. All-pass = same loudness for every frequency, different delay. Many stages in a row make the group delay large around a centre frequency: a click becomes a chirp. Direction: highs-first or lows-first by the sign of the all-pass coefficient around the centre (lows-first uses stages tuned below, highs-first above) [guess: PHY1 decides the exact structure; candidates: cascaded 1st-order sections with a shared coefficient (classic "disperser"), or 2nd-order sections spread over a band for a shaped group-delay curve].

```
 in --> band split (LR4: Lo | Mid | Hi, Band picks which go through) --> [Transient gate] --> ALL-PASS CHAIN
          ^                                                                       |
          +------------------------- Feedback (with Tone low pass) <--------------+--> Mix --> out
```

| id | Shown name | Range | Default |
|---|---|---|---|
| amt | Amount (stages) | 0..256 | 32 |
| pitch | Pitch | 30..12000 Hz (exp) | 800 |
| spread | Spread | 0..100 % (width of the smeared band, octaves) | 50 |
| dir | Direction | 'Down' (highs first) 'Up' (lows first) | Down |
| fb | Feedback | 0..95 % | 0 |
| tone | Tone | 500..20000 Hz (low pass in the feedback) | 8000 |
| sync | Sweep | 'Off' or note values 1/16..4 bars: Pitch sweeps down over the length | Off |
| sdepth | Sweep depth | 0..6 octaves | 2 |
| band | Band | 'All' 'Lo' 'Mid' 'Hi' | All |
| xlo, xhi | Split | 40..1000 Hz, 1000..12000 Hz | 150, 3000 |
| trans | Transient only | 0..100 % (only the attack goes through the chain; the rest stays dry) | 0 |
| mix | Mix | 0..100 % | 100 |

- Cost: one multiply-add pair per stage per channel; coefficients recomputed only when Pitch/Spread change (Sweep: every 32 samples, smoothed).
- Latency: 0 (all-pass). Display report: the group-delay curve (32 points, ms per frequency), level in, level out.
- **Display:** a beam enters a glass prism from the left and fans out into lines, one per frequency; each line's length is its delay (the real group-delay curve drawn under it, ms on the axis). Feedback draws fading echo copies of the fan.
- Presets [guess, PHY1 makes 10]: Laser Down, Laser Up, Kick Punch, Snare Crack, Spring Drip, Reese Motion, Psy Tick, Underwater, Zap Sweep 1/4, Glass Smear.

## 2. Resonant Matter (modal synthesis, instrument and effect), type id `rmat`

**How:** a bank of up to 64 two-pole resonators (one per mode). Each mode: frequency f_k = note x ratio_k, decay time T_k from Material and Damping, gain from Strike and Pick-up position (mode shape at that point). The exciter feeds all modes. **Bloom** (new, from the 2026 coupled-mode research): a small nonlinear energy exchange between modes: each mode's energy pushes neighbours above it, so a hard hit swells into high shimmer after the strike (gong, cymbal). PHY1 picks the coupling law [guess: amplitude-dependent detuning plus a cubic term between mode pairs k, k+1, k+2; energy kept bounded].

| id | Shown name | Range | Default |
|---|---|---|---|
| shape | Shape | 'Bar' 'Plate' 'Bell' 'Glass bowl' 'Membrane' 'Tube' 'Free' | Bar |
| modes | Modes | 4..64 | 32 |
| size | Size | 0.25..4 (x; the effect mode's pitch) | 1 |
| mat | Material | 0..100 % (wood ... steel ... glass: how much faster the highs die) | 50 |
| damp | Decay | 5 ms..20 s (exp) | 1.5 s |
| inh | Inharmonic | 0..100 % (stretch of the mode series) | 0 (= the shape's real ratios) |
| bloom | Bloom | 0..100 % | 0 |
| mute | Mute | 0..100 % (hand damping; good on aftertouch) | 0 |
| bright | Brightness | 0..100 % (tilt of mode gains) | 50 |
| free1..free8 | Ratios (Free shape) | 0.5..16 each | 1,2,3,4,5,6,7,8 |
| + kit | exc, hard, bpres, bspd, noise, strike, pick, pwid, voices, glide, tune, fine, mode, ksrc, knote, mix | | |

- **Physics [check]** (PHY1 verifies, sources in docs/physical-dsp.md): free-free bar 1 : 2.756 : 5.404 : 8.933 : 14.77; circular membrane (Bessel zeros) 1 : 1.593 : 2.136 : 2.296 : 2.653 : 2.918; simply supported square plate (m^2 + n^2)/2; church bell hum/prime/tierce/quint/nominal 0.5 : 1 : 1.2 : 1.5 : 2; tube (open-open) harmonic 1:2:3; glass bowl about (n^2 - 1)/sqrt(n^2 + 1) for n = 2..
- Display report: up to 64 mode levels, Bloom energy flow (8 numbers).
- **Display:** the object as a line drawing (bar, plate grid, bell outline, membrane circle) with its mode shapes as glowing nodal lines (Chladni figures); each lit with its mode's level; Bloom shows light flowing outward across the figure. Read-outs: shape, lowest mode Hz, Decay.
- Presets [guess, PHY1 makes 14]: Marimba, Vibraphone, Kalimba, Glass Harp, Church Bell, Gamelan, Gong Bloom, Ride Swell, Steel Drum, Wood Block, Tuned Tom, Psy Metal Tick, Crystal Pluck, Drum Loop to Bell (effect).

## 3. Filament (waveguide, instrument and effect), type id `fila`

**How:** a delay line whose length is one period of the note, with a loop filter (loss and brightness) and a fractional-delay all-pass for exact tuning: a string. Bow and Breath add a nonlinear junction (stick-slip friction, jet-reed curve) for sustained tones. **Tube** mode: two delay lines with a junction (a bore with a reed or jet). **Dispersion** in the loop (Prism's all-pass stages, a few) makes stiff strings: piano and bell-like inharmonic strings. **Sympathetic**: up to 6 extra undamped strings tuned to a chord or the song key, excited by the main string (sitar, harp resonance).

| id | Shown name | Range | Default |
|---|---|---|---|
| body | Model | 'String' 'Stiff string' 'Tube (reed)' 'Tube (jet)' | String |
| loss | Sustain | 0.05..60 s | 4 s |
| bright | Brightness | 0..100 % | 60 |
| stiff | Stiffness | 0..100 % (loop dispersion) | 0 |
| len | Length | 'Real' or 0.25..4 x (impossible strings: plays the note but the loop is longer, folded) | Real |
| nonlin | Tension mod | 0..100 % (pitch rises with amplitude: the "twang") | 0 |
| symp | Sympathetic | -90..0 dB | -90 |
| syset | Sympathetic tuning | 'Octaves' 'Fifths' 'Chord' 'Song key' | Fifths |
| bodyr | Resonator body | 'None' 'Guitar' 'Violin' 'Sitar bridge' 'Box' | None |
| + kit | all kit ids (Breath only here) | | |

- Physics [check]: stiff string partials f_n = n f0 sqrt(1 + B n^2) (Fletcher); tube reed: only odd harmonics strong (clarinet), jet: all (flute).
- **Display:** the string or tube drawn horizontally, its actual displacement drawn live from 32 points of the delay line (report), the strike and pick-up as small markers, sympathetic strings as thinner lines that start to shimmer.
- Presets [guess, PHY1 makes 12]: Nylon Pluck, Steel Harp, Hammered Dulcimer, Stiff Piano String, Sitar Drone, Bowed Cello, Glass Bow, Clarinet-ish, Breath Flute, 100 m Cable, Psy Pluck Bass, Kick Through String (effect).
- **Web engine (task FWE, 15 Dec 2026):** Filament also plays in the web engine. `fweCore` in index.html is fila.cpp and phy_kit.h line for line (same random generator, float buffers where fila.cpp has them, the stiff string's all-pass table copied as `FWE_ATAB` from `tools/native-lab/fwe_atab_dump.cpp`), run by the worklets `al-fila` (instrument, the pooled voice messages of al-fm6) and `al-fila-fx` (effect). `tools/native-lab/fwe_check.py` renders every preset, 4 models x 4 exciters, voice stealing, 44.1 kHz and the effect against 421Thalamus: bit-equal (worst -163 dB). Any change to fila.cpp must be made in `tools/edits/fwe/fwe_core.js` too (then `python3 tools/edits/fwe/fwe_insert.py`). Off switch `UI.fweOn=false`.

## 4. Lattice (mass-spring grid, instrument and effect), type id `latt`

**Built (task LTC, 19 Dec 2026, alengine 1.62): see docs/lattice.md** for what was built and how it differs from this plan (defaults 12x12 and 2 voices, Tension moves the pitch an octave either way, no ksrc yet).

**How:** a grid of masses joined by springs (finite-difference wave equation on a 2D grid, with stiffness and losses). Each sample, every point moves by its neighbours' pull. Strike puts energy into one point, pick-ups read two points. **Collisions** (the reason to have this beside modal): points hitting a limit (a "wire" under a snare, a loose plate on a frame, a buzzing contact) are computed in the grid, so rattles, buzz and snare sizzle come out by themselves.

| id | Shown name | Range | Default |
|---|---|---|---|
| grid | Grid | '8x8' '12x12' '16x16' '24x24' (CPU) | 12x12 (built, task LTC: 16x16 cost too much) |
| gshape | Shape | 'Square' 'Rectangle 2:1' 'Circle' 'String (1D)' | Square |
| edge | Edges | 'Fixed' 'Free' 'Clamped one side' | Fixed |
| tens | Tension | 0..100 % (pitch; with note tracking: the note) | follows the note |
| stiff | Stiffness | 0..100 % (membrane ... plate) | 20 |
| loss | Decay | 10 ms..10 s | 0.8 s |
| hiloss | High damping | 0..100 % | 40 |
| rattle | Rattle | 0..100 % (how many points hit the limit) | 0 |
| gap | Gap | 0..100 % (how close the limit is: buzz to sizzle) | 30 |
| rtype | Rattle type | 'Snare wires' 'Loose plate' 'Sitar buzz' 'Chain' | Snare wires |
| sx, sy | Strike point | 0..100 % each | 30, 40 |
| px, py | Pick-up point | 0..100 % each | 70, 60 |
| + kit | exc (Mallet, Pluck, Bow, Audio), hard, bpres, bspd, noise, pwid, voices (1..4 only), tune, fine, mode, ksrc, knote, mix | | |

- Stability: the explicit scheme's stability limit (Courant) is checked; Tension and Stiffness are clamped so the grid is stable at the running sample rate [check: PHY1 writes the exact limit for the chosen scheme]. Voices limited to 4; 24x24 only in Hi-Fi.
- CPU budget [guess]: 16x16, 4 voices, 48 kHz under 6 % of one core (Quasar's measure); PHY2 measures and lowers the default grid if not.
- **Display:** the grid seen at a slant, each point's height drawn live (report: 16x16 heights downsampled), strike and pick-up as markers, rattling points flash.
- Presets [guess, PHY1 makes 12]: Tight Snare, Brush Snare, Tom Skin, Frame Drum, Thunder Sheet, Spring Plate, Sitar Buzz, Rattle Bass, Chain Hit, Clang Plate, Bowed Sheet, Loop Through Snare Wires (effect).

---

## 5. Order and who builds what

**Order:** Prism, then Resonant Matter (with the kit), then Filament, then Lattice. Each device is finished, released and logged before the next starts (CLAUDE.md, "more per run": up to three steps a run).

| Lane | Model | Job |
|---|---|---|
| PHY1 sound lab | Fable, at most 6 runs | Python prototypes in tools/phy-lab/ of each device from the formulas above (prism.py, modal.py, waveguide.py, lattice.py), verifies every [check] with a source, decides the open choices ([guess]: Prism's structure, the Bloom law, Lattice's scheme and stability limit), tunes defaults, writes docs/physical-dsp.md (exact formulas, constants, reference numbers for the engine checks), the preset recipes (docs/physical-presets.json) and one listening page docs/physical-listen.html. Run order follows the device order; PHY2 starts each device after PHY1's section for it exists. |
| PHY2 engine | Opus | native/instruments/phy_kit.h, prism (an effect: native/engine/core/dev_prism.h, the same place as Black Hole's), rmat.cpp, fila.cpp, latt.cpp, each with a check in native/instruments/tests/ against PHY1's reference numbers; CPU measured per device; display reports. |
| PHY3 panel | Opus | the page side for each: FXDEF / instrument entry, panel in sections with every id above, browser entries, icons, ids (docs/ids-devices.txt), commands, presets, Render button, the displays (lane E's style, PX frame scheduler, nothing drawn while idle), tests with `# for: task PHY3`. |

Logged in docs/backlog-log.md as 'task PHY1 ...' to 'task PHY3 ...'. Cheat sheets docs/lanes/phy1-next.md to phy3-next.md (each lane writes its own on its first run, at most 40 lines). New top-level functions in index.html use the prefix `phy`. Limited lanes: PHY1 6 runs; PHY2 and PHY3 stop when all four devices are released and log 'task PHY2 complete' / 'task PHY3 complete' with a plain 'Test on your Mac' list.

## Sources to verify against (PHY1 adds links)
Fletcher and Rossing, The Physics of Musical Instruments (mode ratios, stiff strings, bells); Smith, Physical Audio Signal Processing (waveguides, all-pass dispersion, https://ccrma.stanford.edu/~jos/pasp/); Bilbao, Numerical Sound Synthesis (finite-difference schemes, stability, collisions); Välimäki et al., Discrete-time modelling of musical instruments (2006); Parker, Esqueda, Bergner on spring-reverb dispersion (chirps); Stable Differentiable Modal Synthesis (2026, https://arxiv.org/abs/2601.10453) for the Bloom coupling.
