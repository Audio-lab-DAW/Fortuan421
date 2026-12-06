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
## Next
- S2 motion: page-side state per EQ (Float32Arrays made once): attack fast, fall per Speed (Slow/Medium/Fast/Very fast, dB/s),
  interpolate between reports at screen rate (keep prev+next report, t = (now - at) / report gap), frequency smoothing finer in the
  bass (Resolution), Tilt 0/3/4.5/6 dB/oct (today fixed 4.5 in sp), Range 60/90/120 (today (v+90)/84), pre soft fill + post line,
  peak-hold line with Freeze, hover read-out (Hz, INS.note name, dB) near EQH's existing hover text. Colours from LOOK / theme
  tokens (no hex). Register with PX_HOOKS (frame scheduler): draw only when new data or still moving; nothing when stopped/hidden.
- S3 settings in the 'eqan' area (small menu): Speed, Resolution, Tilt, Range, Freeze; saved in f.p (p.eqs = {sp,res,tilt,rng}),
  ids/settings ids registered (lane H's registry), defaults Post, Medium, 4.5, 90.
## Open notes
- PW: the EQ no longer needs the web engine (pwgFed wrapped); PW 1's selected-path exception (pwNeed) is PW's to drop.
- Needs the native build with alengine 0.80 for the user to see it on the Mac.
