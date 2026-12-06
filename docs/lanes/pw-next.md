# Lane PW (task PW): the web engine rests while 421Brain plays - cheat sheet, at most 40 lines
Prefix pw/PW_HOOKS (PW, PWL taken: state is PWR, PWLV). Scripts tools/perf/pw/pwN.py + pwN_block.js (block after 'window.nbToggle=nbToggle;'),
tests tools/ui-tests/taskPW_N.py (stand-in 421Brain, Fractals). docs/perf/plan.md (PX) has PW lines.
## PW 1 inventory (5 Dec), condensed: what of the web engine works while 421Brain plays
- Clock (ctx.currentTime, now PWZ's own clock), click/count-in, syncGraph's worklets for every track, schedule(), BGF, master chain,
  MON, meter worklets, analysers, paApply, timers (tick 25, worker 20, ngcSweep 500, DBUF 500, nbTick 30, nbKnobs 25, LTP 500),
  device displays reading web nodes. Most handled by PW 1 to PW 5 below; still web: count-in, rec/armed, mic, EQ spectrum (EQS).
## Done
- PW 1 v0.702: pwNeed/pwWeb hook in schedule(), bgfTick renders nothing while on, PW_HOOKS.levels (one shared Float32Array per
  meter line, for lane PM), PW_HOOKS.stat/pwStat. UI.pwRest=false = old behaviour. taskPW_1 12/12.
- PW 2 v0.709: tracks 421Brain plays sleep in the web engine (pwSleep hook in v0.201's slpTick + pwKeep: groups, outputs, returns
  of the needed path stay awake). Armed/rec/monitored/woken/changed tracks stay awake. taskPW_2 13/13. Live processors 8 -> 5,
  load 31 -> 12 % headless. Seen: ~8 s after the switch, al-mdclip (master clipper) and al-meter cost 3-7x (cut tails decaying
  in their Float64 states, likely denormals): lane L/E hint, logged.
- PW 4a v0.716: nbKnobs gated on change (PWKN). 20 -> 4.5 ms/s. NOTE: others bump VERSION often: fetch, redo with next number.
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
- PW 5 v0.756 (alengine 0.76): {"cmd":"click"} (mix/pw_click.h): page renders clickSound offline, sends beats; engine adds the click
  past meters/listen stage on the beat's frame; web song clicks skipped (clickSound wrapper), pwcWhy 'click' gone with caps click.
  State PWCK, pwk*, PW_HOOKS.click. taskPW_5 10/10, pw_click_check 12/12. Count-in still web ('count', first 0.6 s). Needs native build.
- PW 6 v0.761: pwcWhy 'armed' only for tracks needing web (audio, t.rec, !nbLiveOk, LTF.tgt): pwaEng, PW_HOOKS.armed. 13/13. Live 5 -> 0 with an instrument track armed. tools/perf/pw/pw_census.py = timers + CPU profile, engine on.
- PW 7 v0.769: slpTick counts as the graph's own work (PWZ.ins): a needed-path track waking resynced its LFOs (new oscillator) and PW 2c
  woke the context 30 s ('sound'), ~10 s into Fractals. Graph sources started while resting are mapped (pwcMapT). taskPW_7 9/9. Live 6 -> 0.
- PW 8 v0.777: pwcWhy 'count' only in the pass Play started (PWZ.p1 stamped by a start() wrapper): every loop pass woke the web
  engine 0.6 s + 3 s hold. 8-bar loop 20 s: wakes 4 -> 0, resting 29 -> 100 %. taskPW_8 9/9. Stand-ins need caps eqSpec (task EQS).
## Next
- Left awake reasons: count-in ('count'), rec, audio arm/mic, LTF fast MIDI (lane J hint logged); midiclock done by NP 24. Resting main-thread audio
  work is small (tick+schedule ~5, bgfTick ~2.5 ms/s cloud): PW 4c could gate tick to the loop/stop checks while PWZ.on.
- PW 3c (next): the EQ's spectrum (needs per-track samples: 'ts' is 256 frames only) via a tapped block; then pwcWhy's
  'display' and PW 1's selected-path exception go. Ducker 'spec' focus (32 bands, X.mxSB) still web.
- NOTE (scheduling chat, 6 Dec 02:20): PW 3c (EQ spectrum) is task EQS's; skip it, never touch vizEQ2 or dev_eq.h's spectrum.
