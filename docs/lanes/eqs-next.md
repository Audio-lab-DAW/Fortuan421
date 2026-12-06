# Lane EQS (task EQS): the Pro EQ's live spectrum - cheat sheet, at most 40 lines
Prefix eqs / EQSN / EQS_HOOKS. Own: the spectrum part of vizEQ2 (the `sp` drawer and its calls), native/engine/core/eqs_spec.h,
the spectrum hooks in dev_eq.h (ProEQ::eqsC/eqsR/eqsW/ready, two lines in process), page blocks 'task EQS Sn'.
Scripts tools/feature-lab/eqs/eqsN.py + eqsN_block.js (block after '/* ---- end task PW 5 ---- */'), eqs1_native.py (engine
hooks, re-runnable). Tests tools/ui-tests/taskEQS_N.py (stand-in engine, Fractals; window.EQSTUB: EQT is the page's EQ type names),
build/aleqspeccheck (native/tests/eqspec_check.cpp), tools/native-lab/eqs_spec_check.py (in ci_local). Bench:
tools/feature-lab/eqs/eqs_bench.py (web vs engine report, same picture) and tools/perf/pm/pm2b_bench.py.
Never: PM's pm2Q/pm2Put (keep using), PW's pwcWhy/pwNeed (wrap pwgFed only), NB's meter loop beyond the one hook line.
## Done
- S1 v0.762 (alengine 0.80): 'eqspec' command (ids, pre: comma lists), meter line "eqs":{id:[post(,pre)]} 200 pts 10 Hz..22 kHz,
  byte b -> dB 12 - b/2, ~30/s, only shown + playing, never exports. Page: nbFxP adds _nbid for 'eq'; nbMIn -> eqsIn (smoothing
  0.67 a report in magnitude = the analysers' 0.82 a frame); vizEQ2 sp(an,fill,line,ed) draws ed via eqsAt when fresh (<350 ms),
  else the web analysers; eqsGet marks wanted (expires 1.5 s, sent on change + every 2 s); pwgFed('eq') = eqsOn().
  Numbers: aleqspeccheck 35/35 (61 us a report = 0.18 % of a core at 30/s, device side ~0), eqs_spec_check 13/13 (~90 us a
  report through the engine on 2 slow cores), pm2b 0.745 -> 0.744 ms (web path), eqs_bench web 0.88 vs engine 0.86 ms same picture.
  Note: on the playback path (H26) the EQ renders ~40 ms ahead, so the spectrum is that much early (S2 may delay by tbAheadMs).
- S2 v0.766 (page only): block 'task EQS S2' (EQS2, eqsSpec, eqsHover, eqsStep, eqsPut, eqsWeb, eqsBusy); vizEQ2's spectrum part =
  one call `eqsSpec(g,w,h,f,X)` + `eqsHover(g,w,h,f)` at its end. State per EQ in EQS2.st (id -> post/pre {A,B,D,K,W}); glide over one
  report gap, attack/fall per Speed, power smoothing per Resolution, Tilt/Range, peak Hold/Freeze; web analysers mapped to the 200
  points when the engine is off. PX_HOOKS.busy joined in a setTimeout (PX_HOOKS is declared later in the script: TDZ!).
  pm2b 1.055 -> 0.997 ms; eqs_bench web 0.954 / eng 0.915 (old 1.117 / 1.113); a report 0.039 ms on the page.
- S3 v0.767: block 'task EQS S3' (EQS3, eqsMenuItems, eqsMenu, eqsSet, eqsFxById): '...' button in .eqan (data-eqsm,
  device.eq.analyserMenu, docs/ids.md), right-click empty graph appends the settings (openMenu wrapper keyed by a capture
  contextmenu on canvas.eqv). f.p.eqs = {sp,res,tilt,rng,pk}. Tests taskEQS_2 12/12, taskEQS_3 9/9.
## Status: task EQS complete (logged). End in the first minute unless docs/backlog-log.md holds a new note for EQS.
- Optional only on a new note: another track's / the sidechain's spectrum behind it; marking clashes between two tracks.
## Open notes
- PW: the EQ no longer needs the web engine (pwgFed wrapped); PW 1's selected-path exception (pwNeed) is PW's to drop.
- The engine side needs the native build with alengine 0.80 (S1) for the user to see it on the Mac; S2/S3 are page only.
- taskEQS_1 feeds now wait 35 ms between reports (the glide needs real time between reports).
