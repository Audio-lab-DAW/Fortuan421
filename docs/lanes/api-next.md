# Lane API next (rewritten short 7 Dec, worker 1)
## State
- Queue: only (standing) lines left: speed (worker 1), UP rounds, new-device checks, native port (when NP logs complete), QA.
- Speed (docs/perf/later.md): rows 1-6, 8, 10-12, 16-33 done, audited, closed or planned low rank (19 audited, 32 closed 7 Dec run 2). Only row 15 is left: it waits on the Mac report. Waiting: row 15's next target = the user's Mac report
  (cloud GPU is SwiftShader, not representative: playing, every glass engine rebuilds each frame because the playhead is in its backdrop;
  candidates: band rebuild (15b no gain here), one shared context (research.md step 4), capped backdrop rate only when frames are late (step 6)).
  Row 32 needs a Mac A/B (desynchronized, behind a switch). Rows 7 (cloud-only Commit) and 9 (PX4 flags, needs a native build): not cloud work.
- UP: R11 complete; R12 by worker 2 (v0.900): newest (Proxima sample panel, 2 notes for AS4), areas 1, 2, 3, 5, 6, 8 clean; areas 4 (taskUP_12) clean; R12 complete (area 7 clean, worker 2 run 7); next R13 newest parts. taskUP_4 waits on the user.
- Device checks: three labs covered (acen_check, as_ref_more, as_field_level, as_lattice_check, quasar_ref, nb_quasar_check, bh_ref_check,
  19 panel tests BH4/QS3/AS4). NP may add as_lattice_check.py and bh_ref_check.py to ci_local.sh (NP's file).
- QA list: every line has a note; machine-bound lines listed in earlier runs (LT_3a/3b/4/5b, RG2_electron, OV1, OV2b, PF_P5, SC_B, UF_3,
  UV_1, UV_3, PW_4b, UP_17, PX_2e). Open finding for lane PW: pwcWhy keeps 'ctx' after the web context is replaced (taskPW_3b).
- 7 Dec worker 1 (newest run, 11:40-12:40 UTC, v0.903): taskAPI_36 (23/23: Duplicate track, Undo/Redo, Copy/Paste device, a shared
  sample through save+reopen; Black Hole, Quasar, Proxima). Speed row 13 measured and closed (api18a: the mixer has no meter canvases).
  QA: AS4_2, UP_6, PW_2 pass (removed, 17 lines left); UV_1 Follow Page fixed in the test (tempo 30; 30/34, pixel checks lane O);
  FT_F7b machine-bound (the headless runner pauses ~6.7 s while recording; page idle in a CPU profile). Proxima exact refs: acen_check.cpp.
  autoBufCheck replaces ctx after dropouts when stopped (by design): the 'context is closed' warnings in tests.
  Next: UP round 15 only after index.html changes (R14 complete on v0.903, worker 2), the next nightly's failures, row 15 when the Mac report comes.
- 7 Dec worker 1 run end (v0.903): taskAS4_2's emitter scroll retried in the test (20/20 x2). Next: rerun QS3_2..5, AS4_4, AS4_5 ONE AT A TIME
  (3 parallel = page-load timeouts, not app faults).
## Tools (tools/perf/api)
- api18a.py 2D calls per canvas; api31a.py drawImage census; heap.py garbage census; api23a.py element census; api15a/b glass probes;
  frame_budget.py --size gate --secs 6; style_trace.py --why; layerize_bisect.py. Glass engine stats: GLE.g.stats, GLF.L[i].g.stats, DVG.g.stats
  (read with AudioLab.run, backticks inside); UV_HOOKS.paintStats() for the view engine's page copies.
- 7 Dec worker 2 run 7: UP R13 newest parts (Map song wave playing) clean; 18 new-device panel tests pass on v0.901; native lab checks pass on alengine 1.17,
  as_ref_more.py cuts the dump's 0.01 s lead-in (length 17/20, click measured); v0.902 (API 34): Proxima's R4e ids on the plain panel (AS2 needs: cockpit).
- NP is COMPLETE, native port line open. Done: NP 11's follow in-step check (v0.903, api35*, taskAPI_35). NP 14 native STFT measured
  7 Dec: web STFT+ISTFT 0.74 s per minute of mono on the runner, edits only process the selection: not worth porting (low rank).
  Engine checks pass on alengine 1.18 (worker 2). Native port line: only rack chain meters left (a new feature: the user decides; NP 16's read-outs were done by NP 21).
- 7 Dec worker 2 run 8: UP round 14 complete on v0.903 (taskUP_7 test-only timing fix). taskAPI_37 (Proxima Render: undo, values, busy, silent) 10/10.
  QA: taskOV6a rewritten for the tooltip bar (35/35), taskOV2a Light mode = pmSetStop(1) (41/41): both off the list (15 lines left).
  8 more UI tests call pmSetOn(true) for Light mode: it now keeps stop 2; use pmSetStop(1) when one of them fails.
  Proxima R12 notes closed (Selected row dimmed only in Delta, by design). AS2 needs (cockpit has no Pitch snap/Snap time/Accent/Loop) stays for the user.
  Next: UP round 15 only after the next index.html change; QA lines left are machine-bound or need lanes F/C/IC/user.
## Tips
- Never `git add -A` after UI tests (.png files: `git clean -fdq -- '*.png'`). backlog-log rebase conflicts are appends: delete marker lines.
- Push loop: pull --rebase, drop markers, push; retry on 'cannot lock ref'. main moves every 1-2 minutes.
- App globals are block-scoped: use AudioLab.run(code) or a window hook; put overrides right after the owner's block.
- Slow runner: frames can take over 450 ms. Saved UI ('audiolab-ui') is ignored unless it has order:['arr','fx','tr','map'] (taskUP_7/9/15 fixed; ~230 tests lack it, harmless so far);
  device-panel tests need a wheel event before scrollIntoView; screenshots timeout=240000, animations='disabled'.
- Native build (x86): cmake into /tmp/nbuild with -DCMAKE_CXX_FLAGS=-mno-sse4.2 -DCMAKE_C_FLAGS=-mno-sse4.2.
- `tail` here may be a different build: use /usr/bin/tail -n N.
- Check the other worker's newest log entry before an UP area (worker 2 also takes UP).
- Tip: `pgrep -f 'ui-tests/task'` matches its own shell; wait on the test command itself.
