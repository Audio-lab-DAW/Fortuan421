# Lane PW (task PW): the web engine rests while 421Brain plays - cheat sheet, at most 40 lines
Prefix pw/PW_HOOKS (PW, PWL taken: state is PWR, PWLV). Scripts tools/perf/pw/pwN.py + pwN_block.js (block after 'window.nbToggle=nbToggle;'),
tests tools/ui-tests/taskPW_N.py (stand-in 421Brain, Fractals). docs/perf/plan.md (task PX) not on main yet (5 Dec 15:00).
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
9. Meters: one batched 'meters' line (nbMIn, NBM); NB scopes v0.701 adds 'ts' per-track samples. Report says 9 lines/s: check rate.
## Done
- PW 1 v0.702: pwNeed/pwWeb hook in schedule(), bgfTick renders nothing while on, PW_HOOKS.levels (one shared Float32Array per
  meter line, for lane PM), PW_HOOKS.stat/pwStat. UI.pwRest=false = old behaviour. taskPW_1 12/12.
## Next
- PW 2b: no worklets for tracks 421Brain plays and nothing reads (syncGraph skip or disconnect + suspend their worklets); rebuild
  on 421Brain off or when selected. Needs lane K (syncGraph owner): add a hook PW_HOOKS.graph, not a rewrite.
- PW 2c: clock from 421Brain's play position (status/meter line), then suspend the AudioContext while playing if the click is off
  (or ask NB for a click in 421Brain); keep it running when recording through the web input, Sing Synth page mic, Mouth Kit.
- PW 3: GR per device and the EQ spectrum from 421Brain (native: meter line per device), then PW 1's selected-path exception goes.
- PW 4: paApply writes no web params for lanes 421Brain plays; nbKnobs' 25 ms scene build -> on change only.
