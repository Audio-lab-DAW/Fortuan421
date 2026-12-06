# Task AS1 (Proxima Centauri sound lab, type 'acen') cheat sheet. At most 5 runs.
- Runs logged: 2 (6 Dec). Next: RUN 3 (Transmission, Abduction, mode Warp, the Field, the Waves with Flight).
- Files: tools/as-lab/reactor.py (the Reactor + Bend's warp and fold), amps.py (Lattice, Beam, Focus, Emitters, Belly, render(),
  tick_note, beam_note, pulse_note, hover_line: all return left and right), make_examples.py (8 examples + the listening page;
  pass a path to get the copy for the artifact), run1_measure.py / run2_measure.py -> run1_numbers.json / run2_numbers.json.
  Doc: docs/alpha-centauri-dsp.md (sections 1 and 2 done; add section 3 before '## Sources').
- Artifact 'Alpha Centauri: listening page': https://claude.ai/artifact/LC9J1ws35kw3jNGMuVLmUe (publish with url= this link; the
  tool wants a read first: it prints the whole page, so read with care for context).
- Decided in run 1: emission = table read restarted per cycle x decaying window; mips + 2 x oversampling; formant ceiling
  0.18 x sr; Fusion = last emission pushes the read phase; seeded hash pattern; critical tied to level; DC blocker 12 Hz.
- Decided in run 2: readers (one reactor per amplifier, shared at Focus 100 %); Bend = phase warp a phi + b wd atan(...) inside the
  emission, Folds = sine fold held by pitch; Lattice = 12 resonators, ratios Cubic sqrt(1 2 3 4 5 6 8 9 10 11 12 13), Hex
  sqrt(1 3 4 7 9 12 13 16 19 21 25 27), Quasi (Fibonacci chain), Harmonic, log morph, level rule max(1 - rho, 1 / n_exc);
  Beam = comb, 4-point Lagrange, x sqrt(1 - F^2); Focus: Bend fixed, Lattice / Beam -+35 cents, steps, 45 / 90 ms, fan 0.7;
  tilt 1 kHz +-9 dB; side high-pass 150 Hz always on; Tick = N cycles; Beam mode = the note's pitch sweeps, length = Time;
  the cycle's pitch is read at its exact fractional start.
- Contract changed so far: charge 1, half 100, cenv 3, ctime 50, suboct 0 allowed, drift (run 1); a1amt 0, folds continuous,
  Strike = feed time, Belly wording, Focus leaves Bend (run 2).
- Run 3 plan: Transmission after the amplifiers' sum or on the reactor (try both): 3 to 5 formant band-passes moved between
  phoneme targets (read native/instruments/vx_* and their docs first), letters -> a small phoneme set, one syllable per note
  or step, random syllables from tseed with pattern(), Language pulls vowels to non-human places and turns consonants into
  ticks (Tick emissions) and chirps (Beam sweeps), Tongue = glide time, Throat = formant shift; Abduction: pull curve with
  growing wobble, Snap, Hold on pitch, Charge and emitters; Warp: everything sweeps over Length then cuts or holds; Field:
  small diffuse reverb + shimmer + synced echo, send = emitter distance^2 (dsp 2.6); Waves: shapes and Flight (reactor.flight).
  Examples: talking at 145 and 174 bpm, an abduction riser and dive, a Warp drop, Field on glass; keep one psy bass example.
- Ideas kept for run 4 (proposals 'proposed by AS1'): a plain pass-through for the Lattice (Ring at its lowest) so three detuned
  plain voices make a classic wide bass; level-compensate Element 115 or not; mode Beam's amp decay (lab: bdecay) is the amp
  envelope's Decay; isotopes Core, Hollow, Prime, Shard are lab tables; Drift rate 0.8 Hz fixed.
- Rules: docs and tools only; append to docs/backlog-log.md; no em dashes; identity Audio-lab-DAW; if a push is refused put the
  patch in project doc claude/fortuan-as1-unpushed.md. Stop rule: after run 4 with nothing asked (or 5 runs) log
  'task AS1 complete' and switch the scheduled task 'Task AS1...' off.
