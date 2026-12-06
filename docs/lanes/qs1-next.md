# QS1 (Quasar physics and sound lab) cheat sheet (at most 40 lines)

Limited lane: at most 5 runs. Never index.html, desktop/, native/. Count 'task QS1 run' entries in docs/backlog-log.md first.

## Done
- Run 1 (6 Dec): Binary, Ring, Fate Merge. Lab tools/qs-lab/: qscore.py (reference code: voice(), _merge_loop(), the mode
  table, kappa, harmonic_weights, ring_modes), run1_measure.py -> run1_numbers.json, make_examples.py (renders out/ and
  docs/quasar-listen.html; pass a path to also write the copy for the artifact). Needs numba (pip install numba) and ffmpeg.
- docs/quasar-dsp.md sections 0 to 4 (verdicts with links, Binary, Ring, the hand-over, what QS2 changes).
- Contract changed: new id bcurve (Curve, 0..100 %, default 0); rlen range 25..1600 % (was 400); wording of 2.1 and 2.2.
- Artifact 'Quasar: listening page': https://claude.ai/artifact/8Jcet7GD7xcB9fvxujKXNX (publish again with this url).

- Run 2 (6 Dec): Drone and Disk. Lab: qsgas.py (drone(), disk(): per sample, in the order of quasar.cpp), run2_measure.py ->
  run2_numbers.json; make_examples.py now holds run 2's examples and keeps earlier runs' rows on the page (blocks <!--run:N-->;
  set RUN_N, RUN, INTRO and examples() for the next run). docs/quasar-dsp.md sections 5 to 7. Contract: wording only.
- Publishing: the Artifact tool refuses the first publish to the url until the saved live copy is Read (a few lines are enough).

## Next
- Run 3: Events (tidal disruption t^(-5/3), Flare, Jet, Evaporation), Fates Collapse, Orbit, Flyby, Drone through the effect's
  sections (tools/bh-lab/bhcore.py and bhfall.py), Matter falling in, Real scale (octave folding, the read-out; decide whether
  Real scale ties Hole spin to Ratio by final_spin(nu), and whether times fold with the pitch).
- Run 4: tune every [guess] and [tuned]; docs/quasar-dsp.md complete with CPU forms; docs/quasar-presets.json (16);
  tools/qs-lab/reference.json; the two-hole display geometry (sep = 1 / s8^2 is in dsp 1.1).
- Every run: 8 examples (replace the old ones, under 8 MB), the listening page, the artifact, the log entry.

## Open notes
- Nobody has listened yet: the user's notes on the listening page decide run 5. Wave (bwave) is QS2's saw, untuned.
- Run 3 decides: does Real scale apply the hot spots' steady red shift (a tritone down at the inner edge) and the real pair
  (1862 and 2793 Hz / M)? Tune by ear later: Drone band Q (60 + 8 k), the Moan bend (1 semitone), spot level 0.22.
- Sources still from memory: run 1's list in docs/quasar-dsp.md, the 2003 'B flat' press release, the disk theory papers.
- Eccentric above 80 % at a high note makes very high close-pass pitches (43 times the mean at 90 %): the engine clamps at 0.45 sr.
