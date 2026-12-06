# Task AS1 (Proxima Centauri sound lab, type 'acen') cheat sheet. At most 5 runs.
- Runs logged: 3 (6 Dec). Next: RUN 4 (tune every guess, dsp doc complete with CPU-cheap forms, 20 presets as JSON, reference.json,
  proposals 'proposed by AS1' at the end of the contract, built into the lab). Then the stop rule (log 'task AS1 complete', switch
  the scheduled task 'Task AS1...' off) unless AS3's log asks something ('AS1 needs') or the user left listening notes.
- Files: tools/as-lab/reactor.py (Reactor, Bend's warp and fold), amps.py (Lattice, Beam, Focus, Emitters, Belly, render() with
  sends= for the Field and P['_talk'], tick_note, beam_note, pulse_note, hover_line (P['_pitch_oct']), warp_note), talk.py
  (syllables(), random_syllable(), curves(), speak()), space.py (abduct, emitters, wave, morph, field, echo, space_out),
  make_examples.py (8 examples + the listening page; pass a path for the artifact copy), run1..3_measure.py -> run1..3_numbers.json.
  Doc: docs/alpha-centauri-dsp.md (sections 1 to 3 done; add section 4 before '## Sources').
- Artifact 'Alpha Centauri: listening page': https://claude.ai/artifact/LC9J1ws35kw3jNGMuVLmUe (publish with url= this link; the
  tool wants a read of the url first: do that LAST, after the push, because it may print the whole 1.4 MB page).
- Decided in run 1: emission = table read restarted per cycle x decaying window; mips + 2 x oversampling; formant ceiling
  0.18 x sr; Fusion = last emission pushes the read phase; seeded hash pattern; critical tied to level; DC blocker 12 Hz.
- Decided in run 2: readers (one reactor per amplifier); Bend = phase warp inside the emission, Folds = sine fold; Lattice = 12
  resonators on crystal ratios; Beam = comb, 4-point Lagrange; Focus moves Lattice and Beam only; side high-pass 150 Hz always on;
  Tick = N cycles; Beam mode = the note's pitch sweeps.
- Decided in run 3: the reactor speaks (three emissions per cycle, Charge = formant / pitch, Half-life = 0.2206 pitch / width);
  sparks for consonants (noise at Language 0, ticks and chirps at 100); alien mouth = F1, F1 s, F1 s^2 with s = phi^(0.5 + 1.5 v);
  Abduction pull (t / Time)^2, wobble grows and doubles its rate; Warp = Morph to State B + the pull over Length; Field = 8 lines
  19 ms x phi^(k / 3.5), Householder, T60 0.3 x 8^Space, shimmer 0.6 x (1 - 0.5 Space); send 0.3 + 0.7 d^2; Waves from song start.
- Contract changed so far: charge 1, half 100, cenv 3, ctime 50, suboct 0, drift (run 1); a1amt 0, folds continuous, Strike,
  Belly, Focus (run 2); space 0, talk wording, text rests, Field send, Warp and Hold defined (run 3).
- Run 4 to tune (all guesses, nobody has listened): fricative and burst levels, vowel levels G, Field wet gain (Space 100 % is
  +7 dB wet energy: likely too much), Shimmer strength, wobble depths, SEND_MIN, Tongue's feel, FOCUS numbers, tick mix levels.
- Proposals for run 4 ('proposed by AS1'): a loop length for random syllables (tloop 1..32); a retrigger switch per Wave; a plain
  pass-through for the Lattice (Ring at its lowest) for three detuned plain voices; Warp level curve; level-compensate Element 115
  or not; Beam mode's decay = amp Decay; isotopes Core, Hollow, Prime, Shard are lab tables; a real 'ea' rule is not needed.
- Presets wanted (20): 4 psy basses, 3 deep or reese basses, 4 tick and metal sets, 3 zaps or lasers, 2 risers or drops, 2 talking,
  2 strange textures. Recipes so far: dsp 1.8, 1.9, 2.7, 2.8, 3.6 and the presets at the top of make_examples.py.
- Rules: docs and tools only; append to docs/backlog-log.md; no em dashes; identity Audio-lab-DAW; if a push is refused put the
  patch in project doc claude/fortuan-as1-unpushed.md.
