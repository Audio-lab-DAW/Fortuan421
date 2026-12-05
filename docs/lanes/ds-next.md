# Lane A (DS, design round 2): cheat sheet

Plan: docs/design-round-2.md section 6, picks at its end (`A5 P4 B3 T3 | AC3 AW3 AG2 AP2 PN3 PV3 PS3 PK3 PG1 BR2 BP1 BM2 TT3 TB3 TM1 TC1 TS1 TL1`). Edit scripts in tools/design-lab/ds/ (each asserts its anchors; re-run on the fresh file).

## Done
- DS-A3 v0.252 clips, DS-A4 v0.254 waveforms, DS-P1 v0.262, DS-P2 v0.272, DS-T2 v0.308, DS-B1a v0.335 (catalogue browser, B3 BR2 BP1).

## Next
- Nothing: all done and released (DS-A1, A2, B1b, B2, T1, H9, H5/H18/H24, live checks, H17 step 2 v0.481). Design round 2 complete; the daily run only logs and stops.

## H37 project file research
- 3 Dec: research and spec written (docs/research-project-file.md, docs/project-file-v2-spec.md), logged 'project file research complete'. Nothing left for this lane on H37; the Opus task builds it. Runs now: only job 1 (new 'task RG' entry after gate fix 2).

## Notes
- Gate tools need `npm install --prefix tools/release-gate/.deps acorn@8.14.0` and `npm ci` in desktop/ on a fresh clone; smoke: `xvfb-run -a python3 tools/release-gate/gate.py --quick --here --only c --scen none`.
- Pull again right before push; other lanes bump VERSION meanwhile (re-apply the script, bump, rerun lint).
- Tools: tools/design-lab/ds/release.sh (bump, sync, lint, smoke); screenshots via a Playwright script using tools/test-songs/alsong.py and AudioLab.run('...').

- 4 Dec: gate fix 4 logged (v0.613: shut Pro EQ strip CSS; tests meter, sideheaders, taskW, updwin, taskFT_C1b updated). Next: only a NEW task RG entry after it.

## Task QA (full test sweep, from 4 Dec)
- Set-up on a fresh clone: pip numpy scipy soundfile soxr librosa pillow matplotlib pyloudnorm; npm acorn into tools/release-gate/.deps; `npm ci` in desktop/; NODE_PATH=tools/release-gate/.deps/node_modules:/opt/npm-tools/node_modules (Playwright lives there); push via remote audio-lab-beta (the new name is refused).
- Run: `gate.py --only a,cf,d,e,g` then `--only b --shard k/10` (two at a time, about 1 h per pair of shards).
- QA 1 (v0.640): fixed about_showcase, playhead (+ftSnCtx), sub (+drawIV LK guard). Shards 1-2 run.
- QA 1 part 2 (tests only): taskIN_X19, taskDS_T2, taskFT_C1a, taskFT_C3a pass. taskHF1 has the same #toast to OVN.log change ready but unverified (Electron, slow).
- QA 1 part 3: sideheaders, taskHF1 pass; taskAK hint fixed (audio null still fails).
- Queue next run (fail on v0.628 too unless marked): taskAK audio (bounce vs direct render, lane L/N), taskDV_1 (widths: find the tasks), taskFT_F7b, taskIC6_electron, taskLT_5b, taskLT_5b2 (new), glass_gs1, taskMD1, taskMX_5, taskNI_5b, taskNI_5c, taskOV1, taskSC_C2, taskSP1, taskST_S13, taskTM1, taskW, taskPF_P4, taskSQ1; then UI shards 3 to 10 (`--shard 3/10` ...). Pause the shards (kill -STOP) for timing tests and before the smoke: on 2 cores the smoke's page load times out otherwise.
- 4 Dec QA 2 (v0.645): full sweep done once (191/321 on v0.631). Next QA runs: take tests from docs/lanes/qa-queue.md (top first), fix app or test, remove the line; rerun the sweep on the newest main about once a day. Sweep runner: a small script running each test like gate.py run_test (python3 TEST index.html OUTDIR; .js with xvfb-run node TEST desktop), 2 at a time takes about 5 h here.
- 4 Dec QA 3 (v0.649): settings ids (XT_SET_NS) for 11 rows, ST-S13 rows at start-up, 7 tests read the gate's args (run_test passes index.html + out dir). Runner: scratchpad run.sh like gate run_test, xargs -P2. Next: retry taskUV_3, taskSND_H21b, taskST_S9 alone; then the queue from the top (appicon, change_live_gap ...).
- 4 Dec QA 4 (v0.656): exPre help line; appicon, fxlevels, hdrlayout, change_live_gap pass. Runner: scratchpad run.sh (one test like run_test, run in background: the shell stops at 2 min). Next: queue from glass_gs1 (glass_gs2, loopbar, mixright, mixstrip ...).
- 5 Dec QA 5 (v0.661): pinned devices at start-up fixed; mixright, mixstrip, pin, particles_look pass; glass tests run with GV switches off. Next: loopbar alone, then queue from preset_scroll.
- 5 Dec QA 6 (v0.669): About padding at 720 px; preset_scroll, taskAB1 pass; loopbar, taskAG pass alone. Tests whose localStorage lacks `order` are not read by the app (UI merges only with order of 4). Next: queue from taskAN.
- 5 Dec gate fix 5 + QA 8 (v0.685): XT_DL5 (rules CSS weight), hdrlayout (editor X vs resize corner), taskAN (zoom keys on Navigation) pass. Next: queue from taskAO; next RG entry after 'gate fix 5'.
- 5 Dec QA 7 (tests only): taskDS_A3, DS_B1a, DS_P2 pass (live fixes v0.359/v0.456, WS-F songs). Another QA run may overlap: pull and read the log before starting. Next: queue from taskAO.
- 5 Dec QA 9 (tests only): AO, DV_1, DV_2, DV_5, FT_F2, SM, TM1, OV1/OV6a LOOK times. Bisect tip: scratchpad widths.py over `git log --format=%h -- index.html` finds the release that changed a number. Next: queue from taskAO_electron, taskCF_1.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- 5 Dec QA 10 (tests only): CF_1 (map live fix 280/600 ms), AO_electron (opens Fractals: WS-F ships no song), FT_C2b (controller timers only) pass; C1b, C2c, C3c pass alone. F7b: notes recorded 350 ms late (lanes J/C). Next: queue from taskFT_F39a.
- 5 Dec QA 11 (tests only): GS3 follows v0.358/v0.385 live fixes, OV H27, OV tooltip bar, FB (40/40); FT_F39a passes as is. Old-settings tests need order:[4] plus edgeStd/std2 to keep trans/edge. Next: taskGS4 with GV switches off, then queue from taskIC4_electron.
- 5 Dec QA 12 (tests only): GS4 42/42 (GV switches off; v0.359 live fix geometry 11 px row, 7 px gap, tabs 20 px in; DS-A1 v0.458 plain canvas under the header column, so the frost check uses the timeline band there; waits for the map analysis before the scroll check, lane O resends the scene as the map fills). Bisect: scratchpad bis.sh over `git log --format=%h --reverse -- index.html` (unshallow the clone first). Next: queue from taskIC4_electron (icon default now 'fortuan', task RN 2 / IC14).
- 5 Dec QA 13 (v0.707): desktop app no longer fetches the Fractals test song without window.AL_TEST_SONGS (404 at every start; block in lane Q's WS-F code, tools/edits/taskQA_13.py); IC4, IC6 follow IC14/RN 2 (default read from icons.json, RN's v: 3 rule, folded picker groups). Electron tests here: `node desktop/node_modules/electron/install.js` and `node desktop/scripts/sync-app.js` first. Next: queue from taskIN_E.
- 5 Dec QA 14 (tests only): IN_E, IN_G, IN_L, IN_S, LK pass. Tests that need the full level: set UI.glassChecked=1;UI.pm={...UI.pm,user:true};UI.lite=false (the first-start glass check goes light on 2 cores). Map level view (UI.lfMapV=false;lfMvVis()) hides the top-bar loudness and draws through INS.spec. Next: taskLT_1 (Auto default since LT H26).
- 5 Dec QA 15 (v0.724): wlLoad skips closed engines (lane L); LT_1 follows LT H26 (Auto default, no restart while playing), LT_H14 follows UF1 (#ufPerf Full report); LT_2 passes. LT_4/LT_5b machine-bound. Next: taskMD1 (bisect the 4 visuals), then LT_5b2, MX_2.
- 5 Dec QA 16 (tests only): MD1 follows live fixes v0.418 (scrolling tick lines) and v0.359 (grey caliper, measured caliper on minus off) and SC H31 f v0.490 (one orbit animation, amber arc); MX_5 Mix checks on the Vocoder (Drive has no delay since SND-16a, so it is not split), Settings checks follow the v0.455 live fix (switch row in the Audio driver card); LT_5b2, MX_2, MX_3 pass alone. Next: queue from taskNI_2a.
