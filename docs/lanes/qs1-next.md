# QS1 (Quasar physics and sound lab) cheat sheet (at most 40 lines)

Limited lane: at most 5 runs. Never index.html, desktop/, native/. Count 'task QS1 run' entries in docs/backlog-log.md first.
**Runs 1 to 4 are done and 'task QS1 complete' is logged (6 Dec); the scheduled task is switched off.** Run 5 is unused: it is
for what QS2's log asks ('QS1 needs') or the user's listening notes, if the scheduling chat switches the task on again.

## Done
- Run 1: Binary, Ring, Fate Merge. qscore.py, run1_measure.py. dsp 0 to 4. Contract: new id bcurve; rlen 25..1600 %.
- Run 2: Drone and Disk. qsgas.py, run2_measure.py. dsp 5 to 7.
- Run 3: Events, Fates Orbit and Flyby, Collapse, Real scale. qsevents.py, run3_measure.py. dsp 8 to 13.
- Run 4: the lab now plays the REAL engine: qsengine.py builds lane QS2's quasar.cpp (cmake into QS_BUILD, default
  /tmp/qs-build, about 40 s) and qsrender.cpp, render(P, notes, seconds) returns the audio; build_alt() makes a copy with
  the two changes of dsp 15. qspresets.py (the 16 presets, measures them, writes docs/quasar-presets.json; --alt adds the
  levels with dsp 15), run4_measure.py (reference.json: 36 checks, all pass), qscheap.py (dsp 14). dsp 14 to 18;
  docs/black-hole-display.md section 7 (the two-hole geometry). Contract: wording only.
- Lab needs: pip install --break-system-packages numba scipy; ffmpeg; cmake and g++. make_examples.py renders out/ and
  docs/quasar-listen.html and keeps earlier runs' rows (blocks <!--run:N-->; set RUN_N, RUN, INTRO, examples() per run; a
  path argument writes the artifact's copy). out/ is at 7.76 MB of 8.
- Artifact 'Quasar: listening page': https://claude.ai/artifact/8Jcet7GD7xcB9fvxujKXNX (publish with this url; if the
  publish is refused, Read a few lines of the saved live copy and publish again).

## If there is a run 5
- Read QS2's and QS3's newest log entries and docs/lanes/qs2-next.md for 'QS1 needs', and the user's listening notes.
- Likely asks: preset levels after QS2 makes dsp 15 (run qspresets.py --alt, then without --alt once the engine has it:
  Torn Star Kick and Kerr Pluck are the two that move); the Wave knob after the saw gain 1.0; anything "by ear" below.
- qsengine.build_alt() asserts on two lines of quasar.cpp; when QS2 has changed them, drop build_alt and row 2's second half.

## Open notes
- Nobody has listened yet: every level, sweep and time is measured, the ear check is the user's.
- The one engine fault found (dsp 15): a note's first thousandths of a second are lost in the hole's slow opening (outside
  trigger, 4 to 8 ms) and the voice's 2 ms fade-in: the Ring alone is 11 to 21 dB down at Mass 60 %. QS2 (and BH2) fix it.
- By ear later: Tidal's pitch on high keys, the Jet's twin level, Drone band Q, the hot spots' level, the 0.5 ms re-opening
  of the hole for voices that are already falling when a new note comes (dsp 15, the price of the fix).
- Engine facts for presets: after a merge or an Event a voice falls in Stable orbit + 1.25 x Horizon; the Ring alone with
  Fate Merge falls at once, so plucks and bells use Fate Drone, One-shot, short Spiral time, Linger as the tail.
- Sources opened: Abbott 2016, Berti 2006, the LIGO audio page, NASA 2022, Fabian 2003, Remillard and McClintock 2006,
  Rossi 2021, GRAVITY 2018, Linnemann 2015. From memory, checked by calculation only: Peters, Blanchet, Pan, Martel and
  Poisson, Kamaretsos, McWilliams, Giesler, Barausse and Rezzolla, Urry and Padovani, the 2003 B flat press release.
