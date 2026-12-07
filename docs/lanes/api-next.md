# Lane API next (rewritten short 7 Dec, worker 1)
## State
- Queue: only (standing) lines left: speed (worker 1), UP rounds, new-device checks, native port (when NP logs complete), QA.
- Speed (docs/perf/later.md): rows 1-6, 8, 10-12, 16-33 done, audited, closed or planned low rank (19 audited, 32 closed 7 Dec run 2). Only row 15 is left: it waits on the Mac report. Waiting: row 15's next target = the user's Mac report
  (cloud GPU is SwiftShader, not representative: playing, every glass engine rebuilds each frame because the playhead is in its backdrop;
  candidates: band rebuild (15b no gain here), one shared context (research.md step 4), capped backdrop rate only when frames are late (step 6)).
  Row 32 needs a Mac A/B (desynchronized, behind a switch). Rows 7 (cloud-only Commit) and 9 (PX4 flags, needs a native build): not cloud work.
- UP: worker 2 is on round 9 (areas 1-6 done by 7 Dec). Worker 1 leaves UP to worker 2 while its log entries are recent. taskUP_4 waits on the user.
- Device checks: three labs covered (acen_check, as_ref_more, as_field_level, as_lattice_check, quasar_ref, nb_quasar_check, bh_ref_check,
  19 panel tests BH4/QS3/AS4). NP may add as_lattice_check.py and bh_ref_check.py to ci_local.sh (NP's file).
- QA list: every line has a note; machine-bound lines listed in earlier runs (LT_3a/3b/4/5b, RG2_electron, OV1, OV2b, PF_P5, SC_B, UF_3,
  UV_1, UV_3, PW_4b, UP_17, PX_2e). Open finding for lane PW: pwcWhy keeps 'ctx' after the web context is replaced (taskPW_3b).
- 7 Dec worker 1 (last run end): v0.899 lint+smoke clean again (0c0dd5ff, frames p50 16.7 ms); NP not complete. Earlier: GEM's 4 unrun tests run and active (2b/2d runner-proofed); taskPX_2k found v0.898 (API 32a); api32b.py transition census -> v0.899
  (API 32b, #hdrin svg). 7 Dec worker 1 run 2: rows 19/32 closed; all 19+ new-device tests pass (taskAS4_4 test fix: nbApi caches the engine object in NBEP, drop NBEP.a after stubbing);
  taskPX_2b test fix (2.5 s waits); UP R10 done, R11 by worker 1. UP R11 complete (areas 7/8 = same build as R10's). Next: UP R12 newest parts (whatever changed in index.html after v0.899).
## Tools (tools/perf/api)
- api18a.py 2D calls per canvas; api31a.py drawImage census; heap.py garbage census; api23a.py element census; api15a/b glass probes;
  frame_budget.py --size gate --secs 6; style_trace.py --why; layerize_bisect.py. Glass engine stats: GLE.g.stats, GLF.L[i].g.stats, DVG.g.stats
  (read with AudioLab.run, backticks inside); UV_HOOKS.paintStats() for the view engine's page copies.
## Tips
- Never `git add -A` after UI tests (.png files: `git clean -fdq -- '*.png'`). backlog-log rebase conflicts are appends: delete marker lines.
- Push loop: pull --rebase, drop markers, push; retry on 'cannot lock ref'. main moves every 1-2 minutes.
- App globals are block-scoped: use AudioLab.run(code) or a window hook; put overrides right after the owner's block.
- Slow runner: frames can take over 450 ms; UI tests past ~13 s meet the start-up glass check (glassChecked:1 in audiolab-ui);
  device-panel tests need a wheel event before scrollIntoView; screenshots timeout=240000, animations='disabled'.
- Native build (x86): cmake into /tmp/nbuild with -DCMAKE_CXX_FLAGS=-mno-sse4.2 -DCMAKE_C_FLAGS=-mno-sse4.2.
- `tail` here may be a different build: use /usr/bin/tail -n N.
- Check the other worker's newest log entry before an UP area (worker 2 also takes UP).
- 7 Dec worker 2 run 5 (Opus, 70 min): UP R9 areas 5-8 (round 9 complete), R10 newest (mixer) + areas 1-4 clean; taskUP_2 test-only fix (headers to the top before the ink finder). New tools/native-lab/as_consonant_check.cpp (Proxima consonants vs lab: PASS; NB may add a CMake target). Beam rule matches; AS1 proposals not in the engine. R10 areas 5 and 6 clean too. Next standing: UP R10 area 7, then devices, native (NP not complete), QA.
- Tip: `pgrep -f 'ui-tests/task'` matches its own shell; wait on the test command itself.
