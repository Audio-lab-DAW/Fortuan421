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
- 4 Dec QA 2 (v0.645): full sweep done once (191/321 on v0.631). Next QA runs: take tests from docs/lanes/qa-queue.md (top first), fix app or test, remove the line; rerun the sweep on the newest main about once a day. Sweep runner: a small script running each test like gate.py run_test (python3 TEST index.html OUTDIR; .js with xvfb-run node TEST desktop), 2 at a time takes about 5 h here.
- 5 Dec QA 5 to 9 and gate fix 5 (v0.685; next RG entry to look for comes after 'gate fix 5'): pinned devices, About padding, zoom keys, glass tests with GV switches off; tests whose localStorage lacks `order` are not read (UI merges only with order of 4); bisect with scratchpad widths.py over `git log --format=%h -- index.html`.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- 5 Dec QA 10 (tests only): CF_1 (map live fix 280/600 ms), AO_electron (opens Fractals: WS-F ships no song), FT_C2b (controller timers only) pass; C1b, C2c, C3c pass alone. F7b: notes recorded 350 ms late (lanes J/C). Next: queue from taskFT_F39a.
- 5 Dec QA 11 (tests only): GS3 follows v0.358/v0.385 live fixes, OV H27, OV tooltip bar, FB (40/40); FT_F39a passes as is. Old-settings tests need order:[4] plus edgeStd/std2 to keep trans/edge. Next: taskGS4 with GV switches off, then queue from taskIC4_electron.
- 5 Dec QA 12 (tests only): GS4 42/42 (GV switches off; v0.359 live fix geometry 11 px row, 7 px gap, tabs 20 px in; DS-A1 v0.458 plain canvas under the header column, so the frost check uses the timeline band there; waits for the map analysis before the scroll check, lane O resends the scene as the map fills). Bisect: scratchpad bis.sh over `git log --format=%h --reverse -- index.html` (unshallow the clone first). Next: queue from taskIC4_electron (icon default now 'fortuan', task RN 2 / IC14).
- 5 Dec QA 13 (v0.707): desktop app no longer fetches the Fractals test song without window.AL_TEST_SONGS (404 at every start; block in lane Q's WS-F code, tools/edits/taskQA_13.py); IC4, IC6 follow IC14/RN 2 (default read from icons.json, RN's v: 3 rule, folded picker groups). Electron tests here: `node desktop/node_modules/electron/install.js` and `node desktop/scripts/sync-app.js` first. Next: queue from taskIN_E.
- 5 Dec QA 14 (tests only): IN_E, IN_G, IN_L, IN_S, LK pass. Tests that need the full level: set UI.glassChecked=1;UI.pm={...UI.pm,user:true};UI.lite=false (the first-start glass check goes light on 2 cores). Map level view (UI.lfMapV=false;lfMvVis()) hides the top-bar loudness and draws through INS.spec. Next: taskLT_1 (Auto default since LT H26).
- 5 Dec QA 15 (v0.724): wlLoad skips closed engines (lane L); LT_1 follows LT H26 (Auto default, no restart while playing), LT_H14 follows UF1 (#ufPerf Full report); LT_2 passes. LT_4/LT_5b machine-bound. Next: taskMD1 (bisect the 4 visuals), then LT_5b2, MX_2.
- 5 Dec QA 16 (tests only): MD1 follows live fixes v0.418 (scrolling tick lines) and v0.359 (grey caliper, measured caliper on minus off) and SC H31 f v0.490 (one orbit animation, amber arc); MX_5 Mix checks on the Vocoder (Drive has no delay since SND-16a, so it is not split), Settings checks follow the v0.455 live fix (switch row in the Audio driver card); LT_5b2, MX_2, MX_3 pass alone. Next: queue from taskNI_2a.
- 5 Dec QA 17 (v0.737): scBind takes a default key only when it is one word (qaDefKey: LT H29 and NB put sentences or ids in d); NI_hpCut q .7071 (SND-4 made the cut's Q linear); NI_2a/3/5a/5b/5c/9, SC_A follow FT-F11, the v0.385 cable-lane live fix, lfMv, ST5, SC W4, IC14. Runner: scratchpad run.sh (like run_test; tests needing alsong must sit in tools/ui-tests). Next: queue from taskOV1 (SC_B orbit fps).
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
- 5 Dec QA 18 (v0.743): 15 Settings controls got STT rows + XT ids (QA18_ROWS); ST_S1/S3/S4/S5/S6/S7 follow v0.358/v0.455 live fixes (no Layout page, std2 defaults, Song buffer), PF P3, P1G, OV5 (toast -> .ovn .ovnT). SC_B machine-bound. gh api runs are refused (repo renamed; numeric-id path), read backlog-log for RG entries. Next: queue from taskST_S10, S11, S9, then SG2_*.
- 6 Dec QA 19 (v0.746): 30 Settings controls get help lines (ST9C block after ST_HOOKS: glass switches, measure buttons, ST16 read-out switches, ST18 import ticks, ST15 Capture menus, Dual buffer); QA 18's playBufSw row removed (ST-S10: one row per key; lfDualChk in S4's EXCL). ST_S10 and S9 follow the buffer-rows live fix (Song buffer, Bigger browser buffer only with Browser default) and .421 files; S11 passes alone. Runner: the test's first argument is the repo dir when its docstring says [repo dir]. Next: SG2_2, SG2_3 one at a time (hang in the stand-in neural split), then SG2_1, SG2_4.
- 6 Dec QA 20 (tests only): SG2_2 and SG2_3 hung because their own MutationObserver ran forever (classList.remove rewrites the class attribute even when nothing is removed, waking the observer again; it starts once any body class changes, such as pmApply's lite); now removes only classes that are there. SG2_3 follows OV5c v0.424 (the card's ✕ is the notification card's Dismiss). SG2_1/2/3/4 pass (23, 42, 15, 17). Next: queue from taskSND_H21b, taskSQ1.
- 6 Dec QA 21 (tests only): SQ1 DC check via an input offset (MD H34 dropped the Clipper's bias); SND_H21b and SQ3b pass (run one test at a time); SP1 obsolete since SC H31 c (eight Fortuan drawings), needs a rewrite. Next: taskU, taskUF_3, then SP1 rewrite.
