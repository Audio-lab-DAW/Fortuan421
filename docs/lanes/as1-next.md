# Task AS1 (Proxima Centauri sound lab, type 'acen') cheat sheet. At most 5 runs.
- Runs logged: 1 (6 Dec). Next: RUN 2 (the three amplifiers, Focus, Emitters, modes Tick and Beam).
- Files: tools/as-lab/reactor.py (reference code), make_examples.py (8 examples + docs/alpha-centauri-listen.html; pass a path to
  get the copy for the artifact), run1_measure.py -> run1_numbers.json. Doc: docs/alpha-centauri-dsp.md (section 1 done).
- Artifact 'Alpha Centauri: listening page': https://claude.ai/artifact/LC9J1ws35kw3jNGMuVLmUe (publish again with url= this link).
- Decided in run 1: emission = table read restarted per cycle x decaying window ending at zero; mips + 2 x oversampling
  (worst -49 dB, median -72 dB); formant ceiling 0.18 x sr; Fusion = last emission pushes the read phase (fus^1.5, octave-down
  growl from 35 %, noise from 60 %); seeded hash pattern for Stability; critical tied to the note's level; DC blocker 12 Hz.
- Contract changed in run 1: charge default 1, half default 100, cenv 3, ctime 50, suboct may be 0, new id drift.
- reactor.py notes: settings may be numpy curves (stab, fus, half, e115, fiss, charge, cenv) for automation; voice() gives
  reactor -> drive -> down -> DC block -> Sub; pulse_note() and hover_line() are the two modes; sample= a slice as isotope.
- Run 2 plan: Bend (phase pull curve Mass, Lens, Folds) on the reactor's read phase or as a waveshaper of the 257-point cycle;
  Lattice (12 two-pole resonators, ratio sets Cubic sqrt(1,2,3..), Hex, Quasi (golden steps), Harmonic, morph by interpolating
  log ratios; Size, Fixed, Ring, Strike = exciter from the first emissions); Beam (comb with swept delay, feedback, polarity,
  fractional delay, band-limit the sweep); Omicron and Delta; Focus spreads (Detune, Interval, Time); Emitters tilt filter;
  Belly first (mono under 150 Hz, where the Sub joins). Examples: ticks at 145 and 174 bpm, glass hits, lasers, zaps; keep one
  psy and one hover example. Measure: tick length in ms, zap sweep aliasing, mono compatibility under 150 Hz, focus error.
- Open questions for later runs: level-compensate Element 115 or not (now louder with drive, on purpose); isotopes Core, Hollow,
  Prime, Shard are lab proposals (engine may use wt_tables.h frames rotated to a rising zero crossing); Drift rate 0.8 Hz fixed.
- Rules: docs and tools only; append to docs/backlog-log.md; no em dashes; identity Audio-lab-DAW; if a push is refused put the
  patch in project doc claude/fortuan-as1-unpushed.md. Stop rule: after run 4 with nothing asked (or 5 runs) log
  'task AS1 complete' and switch the scheduled task 'Task AS1...' off.
