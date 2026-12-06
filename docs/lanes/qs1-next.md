# QS1 (Quasar physics and sound lab) cheat sheet (at most 40 lines)

Limited lane: at most 5 runs. Never index.html, desktop/, native/. Count 'task QS1 run' entries in docs/backlog-log.md first.

## Done
- Run 1 (6 Dec): Binary, Ring, Fate Merge. Lab tools/qs-lab/: qscore.py (reference code: voice(), _merge_loop(), the mode
  table, kappa, harmonic_weights, ring_modes), run1_measure.py -> run1_numbers.json, make_examples.py (renders out/ and
  docs/quasar-listen.html; pass a path to also write the copy for the artifact). Needs numba (pip install numba) and ffmpeg.
- docs/quasar-dsp.md sections 0 to 4 (verdicts with links, Binary, Ring, the hand-over, what QS2 changes).
- Contract changed: new id bcurve (Curve, 0..100 %, default 0); rlen range 25..1600 % (was 400); wording of 2.1 and 2.2.
- Artifact 'Quasar: listening page': https://claude.ai/artifact/8Jcet7GD7xcB9fvxujKXNX (publish again with this url).

## Next
- Run 2: Drone (Perseus: what the sonification did, the B flat, the radar scan; Ripples, Scan, Moan, Cavities, Octave) and Disk
  (Kepler bands, heat profile, flicker, the 3:2 pair, hot spots with Doppler, viscosity). Sources to open: NASA Chandra 2022
  Perseus sonification page; Fabian et al. 2003 (the B flat, 9.6 million year period); Remillard and McClintock 2006 (QPOs).
  QS2 already built drone() and disk() from the contract: read them in native/instruments/quasar.cpp first and say what changes.
- Run 3: Events (tidal disruption t^(-5/3), Flare, Jet, Evaporation), Fates Collapse, Orbit, Flyby, Drone through the effect's
  sections (tools/bh-lab/bhcore.py and bhfall.py), Matter falling in, Real scale (octave folding, the read-out; decide whether
  Real scale ties Hole spin to Ratio by final_spin(nu), and whether times fold with the pitch).
- Run 4: tune every [guess] and [tuned]; docs/quasar-dsp.md complete with CPU forms; docs/quasar-presets.json (16);
  tools/qs-lab/reference.json; the two-hole display geometry (sep = 1 / s8^2 is in dsp 1.1).
- Every run: 8 examples (replace the old ones, under 8 MB), the listening page, the artifact, the log entry.

## Open notes
- Nobody has listened yet: the user's notes on the listening page decide run 5. Wave (bwave) is QS2's saw, untuned.
- Unopened sources are marked in docs/quasar-dsp.md (given from memory); open two or three of them in run 2 if cheap.
- Eccentric above 80 % at a high note makes very high close-pass pitches (43 times the mean at 90 %): the engine clamps at 0.45 sr.
