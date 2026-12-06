# AS3 (Proxima Centauri engine, type 'acen', 421Thalamus) cheat sheet, at most 40 lines
Owns native/instruments/acen.cpp (the instrument), native/instruments/tests/acen_check.cpp, tools/native-lab/as3_acen_check.py,
the 'acen' lines in native/instruments/CMakeLists.txt. Never index.html (AS4), never the rest of native/ (NB). Shown name
Proxima Centauri; id 'acen' and docs/alpha-centauri-* names stay. Contract: docs/alpha-centauri-instrument.md section 2;
exact DSP: docs/alpha-centauri-dsp.md (AS1; wins over [guess]; read its newest sections each run).

## Done
- R1 (alengine 0.88, 6 Dec): every id read (numbers in params(), texts in setText: mode, iso, lsync, lnote; the rest kept for
  their step), voices 1..8 (12 slots, oldest fades 3 ms raised cosine), Mono with legato, key stack and Glide (one pole on
  the pitch, Glide/3), amp env aa ah ad as ar (s, %), One-shot, the Reactor at 2x (dsp 1.3 to 1.7: emission, Fission slots,
  Fusion with the 257-point stored emission, Stability hash 1.5, Element 115 and critical, DC 12 Hz, Sub sine/isotope,
  Phase lock), Drift walk (Hover), modes Pulse (exactly Length, ms or lsync+lnote) and Hover; Tick/Beam/Warp/Talk play as
  Hover. Bend level (a1) acts (Bend at Mass 0 = the reactor). Output mono (L = R) x 0.5 x Level.
- Checks: acen_check 34 (pattern numbers, bit-identical Pulse hits, Length exact, knobs, mono, clicks, blocks, rates,
  extremes, CPU), inst_check acen. CPU R1: 4 held voices 2.1 % of a core at 48 kHz (this cloud box), Pulse line 0.4 %.
- R2 (alengine 0.95, 6 Dec): three readers (struct Rd; src[] aliases: Lattice/Beam use Bend's reader while ratio 1 and no
  warp; split by copying state; a reader not needed goes stale and restarts at a new cycle), Bend warp (atan, limit, extra
  fades) + Folds (Fusion stores pre-fold), Lattice 12 biquads (coefs on gen_ change or base move, checked every 32 samples),
  Beam comb (Lagrange, pitch glided 2 ms in log2 so legato jumps do not click), Omicron/Delta (config text or 0/1), Focus
  Detune/Interval/Time (Time and the Emitters are per instrument on the summed amplifiers), tilt + equal-power pan, side
  HPF 150 Hz always, Belly centres. Pulse: Lattice/Beam cut at Length (gate = the 4 ms fall). Other modes: ring-out tail
  until -80 dB (12 s cap). Cycle pitch read at the fractional start. Space default 0.
- Checks: acen_check 48 (R2: readers count, Bend, Lattice modes, ring-out, Beam ring, Pulse gate, Omicron, Focus x3,
  tilt, Belly, clicks, extremes). CPU R2: plain 4 voices 2.4 %, all three amps + Mass + Focus 50 % (3 readers) 9 %.

## Next
- R3: Tick (2.7; n_exc = min(tau, Emissions/f0) in latCoefs), mode Beam (2.8: note pitch makes the sweep, comb follows,
  no second sweep, exactly Time), Warp (3.6), Abduction (3.5), Field + Echo (3.7: send 0.3 + 0.7 r^2, Sub never), Waves
  (3.8), env 2. R4: Transmission (3.2 to 3.4, vx formants), sample isotope (setSample: slice, FFT mips off the audio
  thread), Render, display report (drRead; AS4 wants syl, benv, env, mod, hologram 256 points, emission flags, amp levels,
  focus error, abduction, vowel, voices), Morph and State B, presets.
- CPU idea if needed: Bend's warp as a 257-point table per cycle instead of an atan per inner sample.

## Anchors and notes
- Build alone: cmake -S native/instruments -B <dir> && cmake --build <dir> --target acen_check inst_check && <dir>/acen_check
- Instrument API: native/instruments/instrument.h (setJson -> set/setText, control() bend/mod/pressure, drRead, latency).
- Tables: wt_tables.h (12 built-in, 8 frames x 9 levels; level l = harmonics up to 256 >> l). Halfband latency 19.5
  frames, latency() still 0 (0.4 ms).
- AS4: envelope defaults chosen here (aa 0.002 s, ah 0, ad 0.4 s, as 30 %, ar 0.15 s; env 2: 0.002, 0, 0.3, 0, 0.1).
