# Lane V, task NP: the native port (what still only works in the web engine) - cheat sheet, at most 40 lines
Beside task NB (NB owns the build, the bridge protocol and Windows). Prefix np/NP_; scripts tools/feature-lab/np/; tests taskNP_*.py.
Voice instruments (VX) complete: keep vxsyn/vxkit working. Never request builds: write 'NB: please request a build' in the log.
## The list (in the order the user hits it first; checked in the code 4 Dec)
1-8 DONE (v0.632-v0.662): fair compare (1), Sampler zones (2), slides/pressure in clips (3; live MPE: NP 23, v0.760),
   launcher by NB (4), stems (5), Bounce tap/Freeze (6), tempo maps (7, npTmApi), Mastering album (8, npAlScene).
9. DONE v0.664: racks read right. Left: meters per chain (the web engine has none either). 10. DONE by NB (0.54 costs).
11. DONE v0.750, alengine 0.73: MIDI clock and time code (FT-F39a) in step with 421Brain: 'where' (heard second), page npMc* moves
    ftF39Perf/ftF39Lead by the measured shift. Left: follow's in-step check still uses the web latency (small); sample-exact MIDI out
    from the engine only if the user asks.
12 done by NB. 13. DONE (Sing Synth) v0.671, alengine 0.57: input hook (wantsInput/input/inputEnd via 'monitor'), native tracker; 'caps'.
13b. DONE v0.694, alengine 0.61: Mouth Kit detector+features+kNN in vx_kit.cpp ('vxk' cmd/event, npvk in the scene, npVk*); the
    shell lacked 'caps' in COMMANDS (NP 13 never switched on in the app): added with 'vxk'.
14. Spectral editor render (FT-F22b): JS STFT offline, works (new recording); native STFT only for speed, last.
15. DONE v0.684 (page only): Reference A/B (FT-F25/F25c): reference heard = engine master 0 (npRfScene, live params); mix tap reads the
    engine master (NBMC), holds while muted. 15b DONE v0.697, alengine 0.62: 'listen' (np_listen.h): MON's Mono/Swap/Dim/bal/DC
    + the panel's modes on the engine output (npLs*).
16. DONE v0.691, alengine 0.60: user devices (XT-EX4) as device "xu" (dev_xu.h; page npXuFx works out the formulas, engine runs
    no user text; safety stage ported). Left: frame display/safety read-out (web analyser).
17. DONE v0.719, alengine 0.66: script EFFECTS (XT-EX6) as device "xs" (dev_xs.h stack machine, page npXsGen compiles; bit-exact to
    the page kernel). 17b DONE v0.730, alengine 0.68: script INSTRUMENTS (XT-EX10) as instrument "xsi" (xs_inst.cpp; VM in
    core/xs_prog.h, safety in core/xu_safety.h; page npXsiGen/npXsiInst). 17c DONE v0.742, alengine 0.69: the frames' read-outs
    (safety, Live cost, voices, scope/spectrum) from 421Brain: event 'xsg' (core/np_sg_out.h), sid/tp keys; page npSg*.
Works already (no change): take lanes and loop recording (FT-F7a/b), mastering export (FT-F28b), export to loudness (FT-F26:
postProc on the rendered buffer), mix snapshots (FT-F29: song data), rack macros (F33b lanes), OSC (F39b), Step FX and Multi Shaper
(NB), Push pitch bend to VST3 (NB P1F), the Assistant's tools (act through the page's functions).
## Done
- Runs 1-17 (4-5 Dec): items 1-3, 5-9, 13-17c, 18 (npN.py + npN_block.js, np_*_check.py in ci_local.sh, taskNP_N.py).
- Runs 18-22 (6 Dec): 11 (np22 'where'); live MPE (np23); NP 24 clock rests web; NP 25 Voice Live ('vxin', PW 'mic' stays);
  NP 26 Capture's master buffer from the engine ('retro', al:native-retro, v0.794); the input buffer stays web (reads the mic).
  Wind-down (CLAUDE.md, 4 runs from 6 Dec 16:00): run 1 = NP 27 v0.807 MIDI keyboard to 421Thalamus (ltFastKind/ltFastEval
  wrapped, np27, taskNP_27). Run 2 = NP 28 v0.845: shell fast path (lt-midi.js window sends 'al:native-live' itself; new
  shell channel 'al:np-port', page npFm*; np28_shell.py + np28.py; np_fastmidi_check in ci_local, taskNP_28 + _electron).
  Run 3 = NP 29 v0.897, alengine 1.14: count-in clicks in the engine ('cin', mix/np_cin.h, np_cin_check, taskNP_29; page
  npCi* sends 'cin' before NB's 'play' and the whole head start, the old 2 s cap gone). The web ctx still runs during a count-in
  (the page's clock); PW's 'count' reason stays. Run 4 (last): log
  'task NP complete' + for later (14 native STFT; rack chain meters: the web has none either; mic/recording stay web).
## Anchors
- nbScene, nbApi (wrapped by NP 7 npTmApi and NP 29 as Proxies: never assign onto its object), nbBounceOk, ftXfG; native
  mix/scene_load.h, ci_local.sh --app. Engine shown as 421Thalamus, code names stay (CLAUDE.md).
