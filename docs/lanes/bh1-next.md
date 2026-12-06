# BH1 (Black Hole sound lab): cheat sheet

At most 6 runs. Logged so far: run 1 to run 5 (6 Dec). **Run 5 was the last planned one.**

## Next start
- Count the 'task BH1' entries. Read the BH2 and BH4 entries after 'task BH1 run 5' for 'BH1 needs', and look for
  listening notes of the user (the log, docs/lanes/bh2-next.md 'Open').
- Nothing asked: log 'task BH1 complete', then list_triggers, the task whose name starts with 'Task BH1',
  update_trigger enabled false, end. Do this in the first minutes, without renders.
- Something asked: that is run 6 (the last). Then complete as above.

## Where things are
- Contract: docs/black-hole-device.md. Exact DSP: docs/black-hole-dsp.md (sections 1 to 5).
- Lab: tools/bh-lab/. `sounds.py`, `bhcore.py` (C), `bhfall.py` (C2), `bhorbit.py` (C3), `bhspace.py` (C4),
  **`bhall.py`: device(x, P, bpm=, key_times=)** = the whole device from the contract's ids (DEFAULTS, RANGES,
  check, morphed, resolved). `presets.py` -> docs/black-hole-presets.json. `run5_measure.py` (3 min) ->
  run5_numbers.json. `make_reference.py` -> reference.json. `make_examples.py` -> out/*.wav (3.7 s, 6 mono sources,
  6 stereo results, 5.88 MB) and docs/black-hole-listen.html (a path as argument writes the artifact's copy).
- Needs: numpy, scipy, numba (pip install --break-system-packages numba), ffmpeg, matplotlib only for looking.
- Artifact 'Black Hole: listening page': https://claude.ai/artifact/4irS3RZJNaKfuEqdBqaJiy (publish with this url;
  it is refused twice: Read 28 lines of the saved live copy it names with the Read tool, then publish again).

## Decided
- Runs 1 to 4: see dsp 1.1, 2.1, 3.1, 4.1.
- Run 5: defaults shift 12, bend 1.0, pfade 13.6; physics checked (P1 to P7 in the contract); Morph law (dsp 5.2);
  12 presets; reference numbers with tolerances (dsp 5.5).

## If the user sends listening notes (run 6)
- Pitch fall too strong or weak: Redshift and Bend are the only knobs that move it (dsp 5.1); re-run sink() in
  run5_measure.py. A changed default goes into bhall.DEFAULTS, bhfall.D2 / bhorbit.D3, the contract's table,
  presets.py (regenerate the JSON), reference.json (regenerate) and the log, in one push.
- Preset notes: edit presets.py only, regenerate, re-run run5_measure.py and make_examples.py.

## Open points (not prototyped, the engine's own work)
- Section 3 in Deep and White; stereo input with Spin; Expanse glide, Light delay crossfade, Morph across Curve 0.
- Sense under 4 dB flickers; slow fade-ins give one stab with Onsets; Place Before wants Grid or Sidechain.
