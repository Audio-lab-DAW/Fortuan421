# Lane CT next (tests lane, task CT, prefix ct; started 8 Dec 2026)
## Rules in short
- Work order: 1) failing tests (suite, quick smoke), 2) missing checks of the new devices, 3) docs/lanes/qa-queue.md.
- Up to two finished steps a run, each pushed on its own. No manual pages (GEM wrote them). No speed rows (CW), no polish rounds (CU).
- Fresh container setup for the gate: npm i --prefix tools/release-gate/.deps playwright@1.63.0 acorn@8.14.0 acorn-walk@8.3.4;
  (cd desktop && npm ci); pip install --break-system-packages soundfile soxr pyloudnorm lxml; NODE_PATH=tools/release-gate/.deps/node_modules.
- Native checks: cmake -S native -B build -DCMAKE_BUILD_TYPE=Release; cmake --build build --target albus (about 5 min on 2 cores).
## Done
- 8 Dec run 1: lint and smoke pass on v0.923; v0.908 nightly failures already shown to pass alone by CW (runner load).
  tools/native-lab/ct_deess_check.py: De-Esser acts as named (band, Frequency, Threshold, Max reduction, Ratio, Split vs Wide,
  Listen, Out, release, silence) and all 19 page presets work, 34/34. NB may add it to ci_local.sh (NB's file).
- 8 Dec run 1 step 2: tools/ui-tests/taskCT_1.py (for: v0.923): Phaser, OTT, De-Esser panels: menu lists every preset, each
  preset sets its values and reaches the scene, Undo, every knob and switch survives .421 save and reopen, 21/21.
- Note: mkFx gives EVERY effect the EQ keys gs, an, auto, lin (the if(type==='eq') guards only p.bands); harmless today
  (Bouncy Notes' own auto also defaults to false). Helper to probe the page: exec taskFT_F14a.py's head with sys.argv and __file__ set.
## Coverage already there (do not repeat)
- Phaser: fx_check.py (20 presets, notch sweep). OTT: fx_check.py (presets, Up, Down, Depth 0, silence).
- Black Hole, Quasar, Proxima: fx_bhole.py, quasar/acen checks, API's taskAPI_81-116, panel tests BH4/QS3/AS4.
- Voice instruments: np_vxin_check, np_vxk_check, np_voicein_check, taskVX_1..5.
## Next
- Other new-device panels with no save/reopen test: check the voice instruments (taskVX_1..5) for a .421 round trip.
- Then qa-queue.md lines (all have API notes; look for a new idea or a new task RG entry first).
