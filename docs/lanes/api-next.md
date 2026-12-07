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
- NATIVE DEVICE SWEEP (7 Dec): tools/native-lab/api_native_sweep.sh (10 gates, --reports adds click reports): presets cost, idle cost,
  knobs at both ends, 44.1-192 kHz under ASan, every menu preset: all PASS on alengine 1.22 (16/16). Rerun after NB's next alengine;
  run a /tmp copy (bash reads the script as it runs). Timeless delay's ringing default is KNOWN (FXXTRA.tdelay).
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
- 7 Dec w1 to ~21:30 UTC: taskAPI_81-89 (automation, buses, racks, duplicate, device menu, paste, delete, Undo) pass, for: v0.907. Then taskAPI_97 tempo 10/10, taskAPI_98 piano-roll tools 7/7, taskAPI_99 split 9/9, taskAPI_100 clip duplicate 9/9, taskAPI_101/102 every other piano-roll tool 9/9 each, taskAPI_103 clip mute + move 11/11, taskAPI_104 resize/trim/velocity 11/11, taskAPI_105 those survive reopen 7/7, taskAPI_106-108 MIDI Utility (transpose, velocity, range), Arpeggiator 11/11 each.
  Gate for: check needs full history (git fetch --unshallow --filter=blob:none): only taskUV_2 never runs (known).
- 7 Dec w1 21:38-22:40 UTC: taskAPI_90-96 pass (group, sends into a Black Hole return, real knob drags + Undo, clip copy/paste/cut,
  Black Hole key + Hawking 11/11, preset Undo/Redo, whole tracks into another song). FINDINGS in the log: a sidechain key whose track
  is gone, or that closes a loop (send into the key's return, or Hawking output then key), makes 421Thalamus refuse the WHOLE song
  (NB: unknown/loop key = no key; lane K: abxReach should follow Hawking outputs). Check: tools/native-lab/api_key_gone_check.py <albus>
  (6 of 7 known today; albus build: see the log, -mno-sse4.2). Black Hole on the master / in a rack: menus offer things that do nothing (Black Hole lane).
- 7 Dec w2 23:05 UTC: NB alengine 1.23 fixed the keys: api_key_gone_check 7/7; sweep 16/16 on 1.23. v0.908 UP27 (track box names fade + tooltip). R18 so far: new panels at 1280x800 clean;
  taskUP_26 (for: task API-UP26) pins the compact cockpit's overlapping words with a ready PROPOSED patch (AS2/AS4 complete: owner to be picked). Next: R18 areas 1-8.
- 7 Dec w2 (to ~23:00 UTC): mixer tests on v0.907: no PR3 regression; taskPM_3a, taskIN_O timing fixed; taskGS3 fixed (FGR caps' url(#fgrN)!important allowed), 40/40. Still open: taskPM_3c pan pixels (qa-queue), glass_gs2, taskGS4, taskMX_4, taskUF_2 alone; taskIN_M/S/L/X19 with '.' as argument.
