# Lane V, task NP: the native port (what still only works in the web engine) - cheat sheet, at most 40 lines
Beside task NB (NB owns the build, the bridge protocol and Windows). Prefix np/NP_; scripts tools/feature-lab/np/; tests taskNP_*.py.
Voice instruments (VX) complete: keep vxsyn/vxkit working. Never request builds: write 'NB: please request a build' in the log.

## The list (in the order the user hits it first; checked in the code 4 Dec)
1-8 DONE (v0.632-v0.662): fair compare (1), Sampler zones (2), slides/pressure in clips (3; live MPE needs a live message from NB),
   launcher by NB (4), stems (5), Bounce tap/Freeze (6), tempo maps (7, npTmApi), Mastering album (8, npAlScene).
9. DONE v0.664: racks read right (meters after the rack, CPU badges, the Rack's Output lane on the chain nodes). Left: meters
   per chain, lanes of devices inside a chain (the web engine has none either).
10. DONE by NB (v0.644, alengine 0.54 costs); racks' chains fold into their track and Rack since NP 9.
11. MIDI clock and time code (FT-F39a): timed by the page's transport, not 421Brain's render clock (needs the shell's MIDI, lane J).
12. Header and mixer scopes (UF3): a stereo sample snapshot per track in the meter line (also on NB's list: ask NB before taking it).
13. DONE (Sing Synth) v0.671, alengine 0.57: input hook (wantsInput/input/inputEnd via 'monitor'), native tracker; 'caps'.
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
    core/xs_prog.h, safety in core/xu_safety.h; page npXsiGen/npXsiInst). Left: the frame's cost/voices read-out (web numbers).
Works already (no change): take lanes and loop recording (FT-F7a/b), mastering export (FT-F28b), export to loudness (FT-F26:
postProc on the rendered buffer), mix snapshots (FT-F29: song data), rack macros (F33b lanes), OSC (F39b), Step FX and Multi Shaper
(NB), Push pitch bend to VST3 (NB P1F), the Assistant's tools (act through the page's functions).
## Done
- Runs 1-14 (4-5 Dec): items 1-3, 5-9, 13, 13b, 15, 15b, 16, 18 (scripts tools/feature-lab/np/npN.py + npN_block.js, checks
  tools/native-lab/np_*_check.py in ci_local.sh, page tests tools/ui-tests/taskNP_N.py). 12 done by NB (0.63).
- Run 15 (5 Dec): item 17 (np19.py + np19_block.js; np_script_check 34/34 incl. bit-exact vs the page kernel, taskNP_19 16/16).
  Untracked build/ (NB's 15116b0 committed it). NB needs: export lead uses maxAddedLatency (grid devices 128 frames early).
  Next: 11 (MIDI clock, ask lane J); 16's/17's frame read-outs (meters of xu/xs/xsi on the meter line); 14 native STFT (last).
- Run 16 (5 Dec): item 17b (np20.py + np20_block.js; np_scriptinst_check 32/32: bell = the page's own worklet within 6e-8, taskNP_20 17/17).
## Anchors
- nbScene (wrappers stack; racks split nodes '<track>~rk<i>', the last carries the fader), nbKnobs/nbVals (live params from the lite
  scene), nbBounce/nbBounceOk (export), niSmpInst (instrument to engine), FTXF/ftXfG (fair compare).
- Native: native/engine/mix/scene_load.h, native/instruments/ (sampler), tools/native-lab/ci_local.sh --app.
- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
