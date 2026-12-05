# NI (native instruments, lane J's second task) cheat sheet — at most 40 lines
Owns native/instruments/ for the new instruments (NB keeps native/dsp, the bridge, the build). Goal: every built-in instrument plays
natively by the end of the week (the user, 2 Dec 20:45). Not effects (NB). Prefix ni. Old lane D "NI-31" commits are another task.

## STATUS (run 12, 3 Dec): 33 of 33 native: native instruments COMPLETE (logged). A later run: if the newest 'task NI' entry says
  complete, re-list Object.keys(PRESETS) minus vst3 (+ NBVB 'nbv...' VST3 keys, not built-ins); port only a NEW built-in instrument,
  else end at once. Lane L may still change existing ones (SND-18b Growl): a check that finds a bug there may be fixed.

## The list: 33 instruments (33 native)
- NB2/NB: saw square sub bass reese pad strings pluck keys (Analog), drums, kick, acid, psyb.
- NI runs 1-10: plant, sfx (space.h), zsnare zclap zhat ztom (pzdrums.cpp), sbass, perc, sampler (Classic, One-shot, Grains; user
  sample: page niSmpInst sends bufs + inst.sfile -> scene_load), venom, wtab (user tables _wtu/_wtua/_wtub, page niWtuInst), growl,
  crk (fractal.cpp, songPos clock), orb + vfm (particle_fm.cpp), bball (bounce.cpp), emit, vgrain (builtin_samples.h).
- NI run 11: grid (grid.cpp): 30 module types, per-note patch copy; tail Delay/Chorus/Reverb shared per track (linear: fed by
  every voice x velocity); knobs 'g<i>_<key>' (page niGridInst flattens I.g; raw g.mods[i].p numbers work too); a missing g keeps
  the built-in 'basic' patch. Choice texts (wave, type, vowel, oct) are in the structure: a change reloads.
- NI run 12: fm6 (fm6.cpp): six operators, FM6ALG's 8 arrangements (alg crossfades 10 ms on shared phases), always 2x inside
  with one halfband per side for the sum (latency 16). l3..l6, r2..r6, t2..t6, fb, ei, vi, wd main=false (need another level up).
- A missing one: scene_load (lenient) skips it, names it "instrument <preset> (track id)" in 'skipped': the track is SILENT natively.

## Checks (all must pass before a push)
- cmake -S native/instruments -B $S/bi && cmake --build $S/bi && $S/bi/inst_check  (PASS n of n; preset, glide, bend lines)
- ASan+UBSan: -DCMAKE_CXX_FLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined" (+ linker flags), inst_check <names>
  (slow: run it in the background, ~6 min for one instrument)
- CI_JOBS=2 bash tools/native-lab/ci_local.sh --app (engine 9/9 + packaged app 3/3), ~25 min on 2 cores: start it in the background.
- Lint: npm install --prefix tools/release-gate/.deps acorn@8.14.0 once, then node tools/release-gate/lint.js.
- Smoke: python3 tools/release-gate/gate.py --only a,c --quick --here --scen none,keyboard
- Never request a build: write 'for the next build' in the log entry (NB requests, 60-minute rule).

## Notes
- ci_local --app on 2 cores: the app_check Record and knob-latency checks are timing-flaky under load: never run other heavy work
  beside it; on a FAIL run app_check.sh alone (AL_LIKE_RUNNER=1 ... 3) before judging.
- The engine sends numbers with set() (live and at load), texts and objects once with setJson (nbSkel): keep setJson for arrays.
- inst_check's generic checks need: same bits at 37/128/512 frames (per-sample state only), 'ends' under -100 dB 3 s after the
  last note, every main knob changes the sound (knobs that need another one: main=false). Grid presets: tail from the patch (gTail).
- Glide cases: setup "@<ipk>" loads that Grid preset from presets_ni.h.
- Presets/web levels: serve a copy of index.html with 'window.__X={...}' injected after the IPRE line (consts are not on window).
- index.html: apply a page-nb.js change with a small script of your own (NB's nb_page_insert.py would wipe lane O's ==MDH35N==).

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
