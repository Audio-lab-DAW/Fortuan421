# QS1 (Quasar physics and sound lab) cheat sheet (at most 40 lines)

Limited lane: at most 5 runs. Never index.html, desktop/, native/. Count 'task QS1 run' entries in docs/backlog-log.md first.

## Done
- Run 1 (6 Dec): Binary, Ring, Fate Merge. qscore.py (voice(), _merge_loop(), mode table, kappa), run1_measure.py. dsp 0 to 4.
  Contract: new id bcurve; rlen 25..1600 %.
- Run 2 (6 Dec): Drone and Disk. qsgas.py (drone(), disk()), run2_measure.py. dsp 5 to 7. Contract: wording only.
- Run 3 (6 Dec): Events, Fates Orbit and Flyby, Collapse through BH1's hole, Real scale. qsevents.py (event(), _event() per
  sample; flyby_laws(), orbit_laws(), matter(), real_scale()), run3_measure.py -> run3_numbers.json. dsp 8 to 13.
  Contract: wording only (2.6, the Fate table, Real scale: Solar masses = the hole's own mass). No id, range or default changed.
- Lab needs: pip install --break-system-packages numba; ffmpeg. make_examples.py renders out/ and docs/quasar-listen.html and
  keeps earlier runs' rows (blocks <!--run:N-->; set RUN_N, RUN, INTRO, examples() per run; a path argument writes the
  artifact's copy). out/ is at 7.90 MB of 8: keep examples near 5.5 s.
- Artifact 'Quasar: listening page': https://claude.ai/artifact/8Jcet7GD7xcB9fvxujKXNX (publish with this url; the first
  publish is refused until a few lines of the saved live copy are Read, then the same publish goes through).

## Next
- Run 4: tune every [guess] and [tuned]; docs/quasar-dsp.md complete with CPU-cheap forms (the Events' pow and exp on the
  grid as recurrences; Flyby's cube root; the Jet's cosh and sinh from one exp); docs/quasar-presets.json (16, our own names:
  kicks, stabs, plucks, bells, drones, pads, risers, impacts, strange effects; three real: the 2015 merger = Solar masses 68,
  Ratio 0.81, spin 0.67, Start 2.84; the Perseus B flat = Drone, B flat 4, Ripples 2; a 3:2 disk = 6.3 Suns, Fifth up);
  tools/qs-lab/reference.json (take from run1 to run3_numbers.json); the two-hole display geometry as an addition to
  docs/black-hole-display.md (it exists now; QS3 already draws a first version: read docs/lanes/qs3-next.md; sep = 1 / s8^2 is
  in dsp 1.1, the jet's two lines can use g1 and g2 of dsp 8.4).
- Read QS2's log and docs/lanes/qs2-next.md for 'QS1 needs' first. Every run: 8 examples, the page, the artifact, the log.
- Run 5 only if QS2 asks or the user leaves listening notes. After run 4 with nothing asked: log 'task QS1 complete' and
  switch the scheduled task off (list_triggers, name starts with 'Task QS1', update_trigger enabled false).

## Open notes
- Nobody has listened yet: every level, sweep and time is measured, the ear check is the user's. Wave (bwave) is untuned.
- By ear later: Tidal's pitch law on high notes (30 semitones down by the end), Evaporation at Curve 0 (silent for 88 % of
  the time: presets want Curve 60 to 90), the Jet's twin level (amplitude, not the real 3rd power), Drone band Q, spot level.
- Sources opened so far: Abbott 2016, Berti 2006, the LIGO audio page, NASA 2022, Fabian 2003, Remillard and McClintock 2006,
  Rossi 2021, GRAVITY 2018, Linnemann 2015. From memory, checked by calculation only: Peters, Blanchet, Pan, Martel and
  Poisson, Kamaretsos, McWilliams, Giesler, Barausse and Rezzolla, Urry and Padovani, the 2003 B flat press release.
- Real scale in the examples uses qsevents.real_scale(); the 2015 preset is 67.6 Suns as heard on Earth (62 at the source).
