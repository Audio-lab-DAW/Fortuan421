# Task AS1 (Proxima Centauri sound lab, type 'acen') cheat sheet. At most 5 runs.
- Runs logged: 4 (6 Dec) and 'task AS1 complete'. The scheduled task 'Task AS1...' is switched off. A RUN 5 happens only if the
  scheduling chat switches it on again because AS3's log asks ('AS1 needs') or the user left listening notes.
- Files: tools/as-lab/reactor.py (Reactor, Bend's warp and fold; switches CHEAP_TANH, WARP_TABLE, P['_cstep'] for the cheap forms),
  amps.py (Lattice, Beam, Focus, Emitters, Belly, render(), the mode functions), talk.py (Transmission), space.py (Abduction,
  Waves, Morph, Field, Echo), preset.py (run 4: a preset in the contract's ids and units played through everything; the proposals
  penv/ptime, accent, tloop, w1retrig/w2retrig, w1note/w2note), make_presets.py (the 20 presets, Level set so the test note
  peaks at -6 dB; writes docs/alpha-centauri-presets.json and presets_numbers.json), run4_measure.py (run4_numbers.json and
  reference.json; run make_presets.py first), make_examples.py (8 examples from the presets + the listening page; pass a path
  for the artifact copy), examples_run3.py (run 3's examples, kept as a library: lab drums, page code).
  Doc: docs/alpha-centauri-dsp.md (sections 1 to 4 done). Contract: docs/alpha-centauri-instrument.md (section 5 = proposals).
- Artifact 'Alpha Centauri: listening page': https://claude.ai/artifact/LC9J1ws35kw3jNGMuVLmUe (publish with url= this link; the
  tool wants a read of the url first: do that LAST, after the push, because it may print the whole 1.5 MB page).
- Decided in run 1: emission = table read restarted per cycle x decaying window; mips + 2 x oversampling; formant ceiling
  0.18 x sr; Fusion = last emission pushes the read phase; seeded hash pattern; critical tied to level; DC blocker 12 Hz.
- Decided in run 2: readers (one reactor per amplifier); Bend = phase warp inside the emission, Folds = sine fold; Lattice = 12
  resonators on crystal ratios; Beam = comb, 4-point Lagrange; Focus moves Lattice and Beam only; side high-pass 150 Hz always on.
- Decided in run 3: the reactor speaks (three emissions per cycle, one per formant); sparks for consonants; alien mouth; Abduction
  pull (t / Time)^2; Warp = Morph to State B + the pull over Length; Field = 8 golden lines, Householder; Waves from song start.
- Decided in run 4: Field wet = 0.38 x Space x 8^(-Space / 2); hisses 5 dB down, bursts 0.4 x a gain per place (p 1.25, t 0.5,
  k 1); Element 115 not level-compensated (presets trim Level); mode Beam's fade d = 0.4 / amp Decay (0.05..4); Warp's Attack
  squared and held to Length; four own isotopes Core, Hollow, Prime, Shard (dsp 4.4), Core the default; cheap forms measured
  (rational tanh, Charge every 16 samples, Bend table of 257 points).
- Proposed (contract section 5, waiting for a yes): penv, ptime (Pitch snap); accent; tloop; w1note, w2note; w1retrig, w2retrig.
- Not heard by a person: every level is by measurement. If the user sends listening notes, start from make_presets.py (change
  the preset, run make_presets.py, run4_measure.py, make_examples.py) and from the constants at the top of talk.py and space.py.
- Rules: docs and tools only; append to docs/backlog-log.md; no em dashes; identity Audio-lab-DAW; if a push is refused put the
  patch in project doc claude/fortuan-as1-unpushed.md.
