# Lane API next (rewritten short 7 Dec, worker 1)
## State
- Queue: only (standing) lines left: speed (worker 1), UP rounds, new-device checks, native port (when NP logs complete), QA.
- UP: round 16 COMPLETE on v0.906 (taskUP_4 = known contrast item for the user). Round 17 (v0.907) COMPLETE (all 8 areas clean). Next: R18 after the next index.html change.
- Speed (docs/perf/later.md): rows 1-6, 8, 10-12, 16-33 done, audited, closed or planned low rank (19 audited, 32 closed 7 Dec run 2). Only row 15 is left: it waits on the Mac report. Waiting: row 15's next target = the user's Mac report
  (cloud GPU is SwiftShader, not representative: playing, every glass engine rebuilds each frame because the playhead is in its backdrop;
  candidates: band rebuild (15b no gain here), one shared context (research.md step 4), capped backdrop rate only when frames are late (step 6)).
  Row 32 needs a Mac A/B (desynchronized, behind a switch). Rows 7 (cloud-only Commit) and 9 (PX4 flags, needs a native build): not cloud work.
- Device checks: three labs covered (acen_check, as_ref_more, as_field_level, as_lattice_check, quasar_ref, nb_quasar_check, bh_ref_check,
  19 panel tests BH4/QS3/AS4). NP may add as_lattice_check.py and bh_ref_check.py to ci_local.sh (NP's file).
- QA list: every line has a note; machine-bound lines listed in earlier runs (LT_3a/3b/4/5b, RG2_electron, OV1, OV2b, PF_P5, SC_B, UF_3,
  UV_1, UV_3, PW_4b, UP_17, PX_2e). Open finding for lane PW: pwcWhy keeps 'ctx' after the web context is replaced (taskPW_3b).
- 7 Dec worker 1 (run 13:00-14:15 UTC): NATIVE DEVICE SWEEP, tools/native-lab/api_native_sweep.sh (builds + runs 10 gates, --reports adds
  2 click reports): presets cost (Proxima/Quasar 41, Black Hole 16), idle cost (57 fx, 39 inst), knobs at both ends (1133 fx, 2126 inst),
  44.1-192 kHz + call sizes under ASan, every menu preset (1018 fx, 881 inst): all PASS. Findings for NB in the log: later.md row 34 (6 fx
  always runsOnSilence), Black Hole Inspiral Riser Space wakes ~13 s, knob-jump clicks list (API-43/44, Sing Synth levels lane V),
  WorkletShell comment vs odd call sizes. Timeless delay's ringing FXDEF default is KNOWN (FXXTRA.tdelay), not a bug.
  Next: run the sweep after NB's next alengine; NB may add it to ci_local.sh (NB's file).
## Tools (tools/perf/api)
- api18a.py 2D calls per canvas; api31a.py drawImage census; heap.py garbage census; api23a.py element census; api15a/b glass probes;
  frame_budget.py --size gate --secs 6; style_trace.py --why; layerize_bisect.py. Glass engine stats: GLE.g.stats, GLF.L[i].g.stats, DVG.g.stats
  (read with AudioLab.run, backticks inside); UV_HOOKS.paintStats() for the view engine's page copies.
- NP is COMPLETE, native port line open. Done: NP 11's follow in-step check (v0.903, api35*, taskAPI_35). NP 14 native STFT measured
  7 Dec: web STFT+ISTFT 0.74 s per minute of mono on the runner, edits only process the selection: not worth porting (low rank).
  Engine checks pass on alengine 1.18 (worker 2). Native port line: only rack chain meters left (a new feature: the user decides; NP 16's read-outs were done by NP 21).
## Tips
- Never `git add -A` after UI tests (.png files: `git clean -fdq -- '*.png'`). backlog-log rebase conflicts are appends: delete marker lines.
- Push loop: pull --rebase, drop markers, push; retry on 'cannot lock ref'. main moves every 1-2 minutes.
- App globals are block-scoped: use AudioLab.run(code) or a window hook; put overrides right after the owner's block.
- Slow runner: frames can take over 450 ms. Saved UI ('audiolab-ui') is ignored unless it has order:['arr','fx','tr','map'] (taskUP_7/9/15 fixed; ~230 tests lack it, harmless so far);
  device-panel tests need a wheel event before scrollIntoView; screenshots timeout=240000, animations='disabled'.
- 7 Dec worker 2 run 12 (16:45-18:00 UTC): api_fx_tailsleep_cut.cpp (API-70, --q/--b/--sr) in the sweep; sweep 16/16 + lab checks PASS on alengine 1.22.
  taskIN_E 17/17 (test fix), taskDV_12 9/9 off qa-queue (eye only where a rail; gate runs it now). taskUV_2: tiles fine, link badge draw order for lane O. Gate 'for:' rule: a test runs only when an index.html commit subject
  names its task: use '# for: v<VERSION>' for tests of released or test-only work. NEVER edit api_native_sweep.sh while it runs (bash reads it as it goes): run a /tmp copy.
- 7 Dec w1 18:10-19:35 UTC: sweep 16/16 on alengine 1.22 (Hall/bball fixed). v0.871 gate leftovers: test-only timing fixes PX_2c, PX_1a (partial,
  runner frames 200-900 ms at rest), FT_C3c, FB, IN_G, XT_DL14 (all pass); PW_3 passes; MX_5 open for lane K (empty impulse readings, not recorder timing).
- 7 Dec w1 21:00 UTC: taskAPI_81 7/7, 82 9/9; GEM SC_L1 17/17 + SC_L2 21/21 (test fixes, now for: v0.907), SC_K1/J/I1 pass; manual pages' ranges match FXDEF. Finding: Freeze AND Bounce of Quasar/Proxima with 421Thalamus off = silent clip (guard in trackRender, for QS3/AS4). Next: R18 after next index.html change; 22:00 UTC gate.
- Gate for: check needs full history (git fetch --unshallow --filter=blob:none): only taskUV_2 never runs (known).
- 7 Dec w1 run end (~22:50 UTC): taskAPI_84 (duplicate tracks of the three new devices) 16/16, taskAPI_85 (Black Hole via device menu) 8/8, taskAPI_86 (paste into another song) 5/5, taskAPI_87 (off/on, Delete, Undo) 7/7, taskAPI_88 (delete Quasar/Proxima track, Undo) 9/9, taskAPI_89 (Paste after this) 6/6. Device menu now fully covered for the Black Hole. Next: R18 after the next index.html change.
- Run end check: v0.907 lint + smoke clean, QA list fully noted, no new RG entry. Resumed at 74 min (7 Dec): no index.html change since v0.907, so R18 still waits; no task started.
- 7 Dec w2 21:15-22:40 UTC: mixer tests on v0.907 vs c9e53b2^ (before PR3): no regression; taskPM_3a, taskIN_O test timing fixed. Next: taskPM_3c pan pixels (qa-queue), glass_gs2, taskGS3, taskGS4, taskMX_4, taskUF_2 alone; taskIN_M/S/L/X19 with '.' as argument.
