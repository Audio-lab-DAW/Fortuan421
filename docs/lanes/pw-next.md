# Lane PW (task PW): the web engine rests while 421Brain plays - cheat sheet, at most 40 lines
Prefix pw/PW_HOOKS (PW, PWL taken: state is PWR, PWLV). Scripts tools/perf/pw/pwN.py + pwN_block.js (block after 'window.nbToggle=nbToggle;'),
tests tools/ui-tests/taskPW_N.py (stand-in 421Brain, Fractals). docs/perf/plan.md (PX) has PW lines.
## PW 1 inventory (5 Dec): what of the web engine works while 421Brain plays, and why
1. AudioContext runs: the transport clock (play.t0, curDisp, clockTick) is ctx.currentTime; the click and count-in (clickOut ->
   destination) exist only there (not in 421Brain). Suspending needs 421Brain's position as the clock first.
2. syncGraph builds every track's instrument worklets and devices (NODES) whatever NBE says; keep-alive worklets process silence
   (the report's 20 live processors). The web output is only muted at MON.out (nbMute at Play).
3. schedule(): built every clip chain and note (PW 1: now only the selected track's path).
4. BGF background freezer: offline renders of clips for the web engine (PW 1: none while 421Brain is on).
5. Master chain, MON, meter worklets (lmEnsure 'al-meter', msuNode), ltpProf, analysers anL/anR (read from the engine via nbMUse).
6. paApply (33 ms) moves the web nodes' params for automation that 421Brain plays itself ('auto').
7. Timers while playing: tick 25 ms + worker 20 ms, ngcSweep 500, underrun 1000, DBUF 500, nbTick 30, nbKnobs 25, nbSend idle 1000, LTP 500.
8. Displays that still read web nodes: Compressor/Limiter gain reduction (.reduction), OTT/multiband bars (ingComp, ingOTT, 43608),
   an EQ's per-track spectrum. That is why PW 1 keeps the selected track (+ what flows into it, + sidechain keys) in the web engine.
## Done
- PW 1 v0.702: pwNeed/pwWeb hook in schedule(), bgfTick renders nothing while on, PW_HOOKS.levels (one shared Float32Array per
  meter line, for lane PM), PW_HOOKS.stat/pwStat. UI.pwRest=false = old behaviour. taskPW_1 12/12.
- PW 2 v0.709: tracks 421Brain plays sleep in the web engine (pwSleep hook in v0.201's slpTick + pwKeep: groups, outputs, returns
  of the needed path stay awake). Armed/rec/monitored/woken/changed tracks stay awake. taskPW_2 13/13. Live processors 8 -> 5,
  load 31 -> 12 % headless. Seen: ~8 s after the switch, al-mdclip (master clipper) and al-meter cost 3-7x (cut tails decaying
  in their Float64 states, likely denormals): lane L/E hint, logged.
- PW 4a v0.716: nbKnobs gated (changed, input, ctlMsg, 400 ms after; 200 ms fallback that self-heals to 25 ms for 2 s).
  State PWKN (PWK is a temp name in taskPW_1). 20 -> 4.5 ms/s. taskPW_4a 11/11.
- PW 2c v0.728: AudioContext suspended while 421Brain plays (state PWZ; PWC is a temp name in taskPW_1): instance overrides of
  currentTime/state/getOutputTimestamp/resume, AudioParam times mapped, source start outside tick/start/syncGraph wakes, pwWake
  shifts play.t0/CLK/DISP_T. Guards in pwcWhy (click, rec, armed, midiclock, mic, master, 'display'). taskPW_2c 17/17. 5 -> 0 live.
- PW 4b v0.735: paApply wrapper (state PWAU): engine lanes (per-id nbAutoList) -> pwauPaint (changed controls only), no changed();
  sgSoon only for pwNeed's path while not resting; flush changed(false) via paTick wrapper on stop/off. nbVals masked on PW 4a's
  unsignalled check (PWAU.mask). ~150 -> ~27 ms/s. Remaining 1 params/s = NB's idle resync. taskPW_4b 12/12.
- PW 3 v0.744 (alengine 0.70): meter line "dr" {fxid:[n,v..]} for comp/limit/gate/ott/mband (Processor::drRead), page pwgIn feeds each
  device's port.onmessage n times while PWZ.on; pwgFed(f) lifts pwcWhy's 'display' for them when caps devGr (state PWG). taskPW_3 14/14,
  native pw_devgr_check 18/18. Shown displays: live processors 10 -> 0. Needs the native build (requested).
- PW 3b v0.749 (alengine 0.71): Duck::drRead {k,g}/512 frames in "dr", caps devDuck; page pwdIn (state PWD), pwgFed wrapped
  (duck fed unless fo 'spec'). taskPW_3b 11/11, pw_devgr_check 21/21. Live 7 -> 0 with a Ducker shown. Needs native build (requested).
## Next
- PW 2b: worklets not BUILT for resting tracks (hook PW_HOOKS.graph in lane K's syncGraph); rebuild on off/select. Low value.
- PW 3c (next): the EQ's spectrum (needs per-track samples: 'ts' is 256 frames only) via a tapped block; then pwcWhy's
  'display' and PW 1's selected-path exception go. Ducker 'spec' focus (32 bands, X.mxSB) still web.
  Later: a click in 421Thalamus. Native edits: tools/perf/pw/pw3_native.py pattern (anchors, re-runnable).
- NOTE (scheduling chat, 6 Dec 02:20, the user's wish): the Pro EQ's spectrum from 421Thalamus (your PW 3c) is now lane EQS's job (task EQS). Skip PW 3c, take your next item; do not touch vizEQ2 or dev_eq.h's spectrum.
