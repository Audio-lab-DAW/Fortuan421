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
    no user text; safety stage ported). Left: frame display/safety read-out (web analyser). 17. Script devices (XT-EX6): still dry.
Works already (no change): take lanes and loop recording (FT-F7a/b), mastering export (FT-F28b), export to loudness (FT-F26:
postProc on the rendered buffer), mix snapshots (FT-F29: song data), rack macros (F33b lanes), OSC (F39b), Step FX and Multi Shaper
(NB), Push pitch bend to VST3 (NB P1F), the Assistant's tools (act through the page's functions).
## Done
- Runs 1-7 (4-5 Dec): items 1-3, 5-8 (npXfScene, npZnInst, NxLane, npStemCut, npBxScene, npTmApi = nbApi wrapped once, npAlScene);
  scripts npN.py + npN_block.js, checks np_*_check.py in ci_local, tests taskNP_N.py.
- Run 8 (5 Dec): item 9 (np9.py + np9_block.js; np_racks_check 16/16, taskNP_9 16/16; no native code).
- Run 9 (5 Dec): item 13 Sing Synth (native: instrument.h, vx_synth.cpp tracker, bus_graph.h inst input, engine 'caps'; np13.py +
  np13_block.js wrap nbMonMode, vxnSend, vxsListen, vxsStop; np_vxin_check 10/10, inst_check, taskNP_13 16/16). Needs a build.
  Next: Mouth Kit in 421Brain (port vxk detector/classifier to vx_kit.cpp, same hook) or 11 (MIDI clock, ask lane J); 12 after NB.
- Run 9b: dup dropped. Run 10: 15 (np15.py). Run 11: 16 (np16.py). Run 12: 13b (np13b.py; np_vxk_check, AL_NULL_INPUT_HITS).
- Run 13 (5 Dec): item 15b (np15b.py + np15b_block.js; np_listen_check 14/14, taskNP_15b 14/14).
- Run 14 (5 Dec): item 18 safety ceiling (np18.py; 'listen' "ceil", alengine 0.65; np_ceil_check 16/16, taskNP_18 10/10). 12 done by NB
  (0.63). App check Record fails 2/3 since 0.696/0.697 (NB 0a). Next: 11 (MIDI clock, ask lane J); 16's frame read-out.
## Anchors
- nbScene (wrappers stack; racks split nodes '<track>~rk<i>', the last carries the fader), nbKnobs/nbVals (live params from the lite
  scene), nbBounce/nbBounceOk (export), niSmpInst (instrument to engine), FTXF/ftXfG (fair compare).
- Native: native/engine/mix/scene_load.h, native/instruments/ (sampler), tools/native-lab/ci_local.sh --app.
- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
