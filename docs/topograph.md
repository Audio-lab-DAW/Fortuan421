# Topograph ('topo'), task TPG (19 Dec 2026)

Wave terrain plus scanned synthesis (docs/research-new-devices-2026-12.md section 3.3; Ilja started it from the heavy devices list on
19 Dec). An orbit flies over a landscape at the note's frequency and the height of the ground under it is the sound; the ground
itself ripples like water, so the tone lives. Physical family, preset key 'topo', control prefix 'tp'.

- **Terrain**: two landscapes out of ten (Hills, Waves, Ridges, Crater, Saddle, Dunes, Plateaus, Organ, Noise, Fractal), 64 x 64
  heights that wrap round at the edges (whole-number spatial frequencies, so there is no seam), mean 0, peak 1; Morph blends A to B,
  Detail adds the finer hills. Read with a Catmull-Rom patch (16 points a sample).
- **Water** (the scanned-synthesis part): the 2-D wave equation on a 16 x 16 torus, one step per 32-sample block, read bilinearly and
  glided between steps. Ripple (how much it lifts the ground), Tension (wave speed, stable up to 0.45), Damping. Touch: Push (each
  note drops a stone at the orbit's centre, harder with velocity), Press (a held note keeps pressing where its orbit is; the key
  pressure modulator defaults to it), Rain (random drops). The water only moves while something sounds.
- **Orbit**: Ellipse (Squash flattens it to a scanned line), Lissajous, Rose, Epicycle (their figure from Ratio 1:1 ... 7:5), Attractor
  (a Rossler system, RK2, step rounded to 2^-40 so the web and native maths never drift apart; Chaos 0 = a tone at the note, then
  period doubling, then noise). Size, Centre X / Y (the main sweep), Tilt, Drift (the centre wanders, about twice a second).
  A 4096-step sine table keeps the orbit free of sin() calls.
- **Voice**: DC blocker (8 Hz), Drive (tanh), state-variable filter (Low/Band/High-pass, Off; Key track; Env amount up to +-7 oct),
  amp ADSR and a mod ADSR (cutoff, Env > Size, Env > Morph), Poly 1-8 / Mono / Legato with glide, Spread. Quality Hi-Fi runs the
  voices at twice the rate and comes down through a 47-tap half-band filter (Kaiser 8, -84 dB above 0.65 of the inner Nyquist).

Code: native/instruments/topo.cpp (421Thalamus, alengine 1.61) and tools/edits/tpg/tpg_core.js (the web engine's worklet 'al-topo')
are the same DSP line for line; tools/native-lab/tpg_check.py (in ci_local) compares them sample for sample over 79 scenes (every
preset, every terrain x orbit, ripples, Hi-Fi, voice modes, 44.1 kHz; worst -150 dB below the peak). Page block 'task TPG' after
'end task MLT' in index.html: re-insert with `python3 tools/edits/tpg/tpg_insert.py` (idempotent) after editing tpg_*.js /
tpg_presets.json. It uses the physical kit (phiReg: panel with tabs Orbit / Terrain / Tone / Motion / Voice, picture canvas, presets,
automation 'c:<track>:tp:<key>'). Off switch for the web sound: `UI.tpgOn=false`. UI test tools/ui-tests/taskTPG.py.

Picture: the landscape as a lifted contour map (7 heights, cool to warm), the orbit drawn on the ground, the voice as a comet, the
water as glints (report). Landscapes and contours are cached by their settings; a live frame paints in about 0.5 ms headless, a frame
with a new landscape (morph moving) about 1.5 ms. Handles (instrument touch engine): the orbit's centre (Centre X / Y) and its edge
(Size). Dial boxes (DBX.T line set in the block): Centre X / Y and Morph main, Size, Ripple, Cutoff and Volume boxed.

Display report (64 numbers): see the head of topo.cpp.

Cost (node, one voice at 48 kHz): about 16x real time in the web engine (Hi-Fi about 8x); 421Thalamus is several times faster.
Left for later: a terrain from a sample or a wavetable (needs sample data in the instrument), per-voice key pressure in the engine.
