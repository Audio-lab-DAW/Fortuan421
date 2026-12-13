# Task SBX (Sample browser listening engine): cheat sheet

Ilja, 13 Dec 2026: a sample browser with Logic-style "find loops that sound the same". Split: SBX engine (Opus), SBD Samples tab in the browser drawer (Fable), clip/pad "Find similar samples" (Sonnet, later).

## Where
- Block `task SBX` at the end of index.html's main block. Source tools/edits/sbx/sbx_block.js, put in place by `python3 tools/edits/sbx/apply.py` (re-run on a fresh main, then bump VERSION). Off switch `UI.sbxX=false` + reload.
- Builds on task FT-F31 (`ftsb*`, `FT_HOOKS.sampleBrowser`, IndexedDB 'fortuan-samples'). Wraps ftsbRun (seed/fit), ftsbAnRun (-> sbxRun), ftsbBuild (row right-click), ftsbPaint (bar, % alike), stop (resume).

## Data: entry.a v2
v1 {d,b,bs,k,t} + br pu nz lo tn ai (0..1), w words (bright dark punchy soft noisy tonal bassy airy, max 3), ch 12 note classes (sum 1),
pk 48 chars 0-z (peaks), fp 34 numbers: 12 cepstral means, 6 spreads, 8 loudness steps, centroid, roll-off, flatness, onsets/s, punch, crest, log2 length, tonalness.

## Hooks (FT_HOOKS.sampleBrowser)
similar(e|k,{n,kind}), similarTo(a,{n,kind,not}), analyseBuffer(buf,name), fits(e) {s,key,tempo,why}, song() {bpm,key,src notes|piano roll},
words(), seed(e|a|null,{kind}), fitOnly(bool), sbxRun(), sbx (state). Event 'sbxchange' (at most 1/s, and at the end of a run).

## Rules
- Runs only when idle (not playing/recording, window in front), yields between decode, key, tempo, listening, pitch steps (~10-30 ms each on the CI box).
- Similarity = weighted distance on fingerprints z-scored over the user's own library (sbxStats, reset on change).
- Fits: song key from the MIDI notes (Krumhansl, >=8 notes), else the piano roll scale (default A minor). Key fit = share of the file's
  note-class energy inside the song's scale (only when v1 heard a key and nz<=.45); tempo within 3 % (x2, /2) matches.

## Tests
tools/ui-tests/taskSBX.py (13 generated sounds; families, Fits, seed, clip buffer, paused while playing).

## Next
- SBD (Fable): Samples tab in the IBX drawer using these hooks. Sonnet: right-click clip / Sampler pad -> Find similar samples (analyseBuffer + seed).
- Later: typed search ("dusty warm drums") would need a text+audio model (CLAP); not in the browser yet.
