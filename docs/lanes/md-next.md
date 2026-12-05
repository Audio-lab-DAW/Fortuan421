# Lane O, task MD (new mixing devices H32 to H35, prefix md / MD): cheat sheet

Rules: CLAUDE.md, docs/streamline-2026-11-28.md, docs/devices-display-first.md section 11, docs/lanes/snd-next.md (worklet pattern). Not ours: Fit to headroom (L5), native/ (NB), gate repairs (A), performance (J). The old task UV (view engine) is finished: do not touch it.
Note: `md` names are shared with lane G's MD1 (mdOrb, mdJob): new top-level names use `mdSh`, `mdTr`, `mdCl`, `mdHg` (one per device).

## Status
- H32 Shaper: DONE as the existing Volume Shaper (fx 'ftvs', lane C FT-F16a/b, v0.293/0.294) extended, not a second device (v0.496): lengths 1/16 to 4 bars, 6 ms glide on a changed setting, snap inside short cycles (`mdShStep`, wrapper of HND.ftvs), preset groups without product names, six psytrance/EDM presets (`mdkick` `mdroll` `mdlead` `mdmast` `md16` `mdrise`). Edit script tools/engine-lab/md/md_h32.py (block ==MDH32== before the first `FT_HOOKS.volumeShaper=`), test tools/ui-tests/taskMD_H32.py (+ .pin.json).
- H33 Transient shaper: DONE (v0.501 core, v0.506 display, v0.507 band strip + 8 presets). fx 'trans', processor Trn replaced via `MDTR_WL` (spliced into WLSRC), `mdTrSp`, `mdTrLat` + fxLat wrapper; display `mdTrDraw`/`mdTrHnd`/`mdTrHit`/`mdTrGeo`, strip `MDTR.strip`/`stripH`. Scripts md_h33.py, md_h33b.py, md_h33c.py (marks ==MDH33==, ==MDH33B==, ==MDH33C==), test taskMD_H33.py (+ .pin.json, preset check).
- H34 Clipper: DONE (v0.512 core, v0.516 panel). fx 'clip': worklet `al-mdclip` via `MDCL_WL`, `mdClF`/`mdClT`/`mdClP`/`mdClSp`/`mdClLat`/`mdClNode`, `mdClOld`; display `mdClDraw`/`mdClHnd`/`mdClGeo`/`mdClCut` (reuses lane E's IND.clip scope, keep the call: taskIN_CD reads it), `mdPreMeta` (fxLib wrapper: md preset groups and tips for clip and trans; add new md preset tips there). Scripts md_h34.py, md_h34b.py (==MDH34==, ==MDH34B==), test taskMD_H34.py + pin.
- H35 Master headroom guard: DONE (v0.521 engine, v0.522 controls). Worklet `al-mdhg` (`MDHG_WL`), `S.hg` {on,thr,tau,g}, `mdHgTap` (hook in routeMaster), `mdHgOff` (hook in renderMix), `mdHgSync`, `mdHgSet`, `mdHgReset`, `MDHGN.cur`, `MDHG.exp`; UI `mdHgPaint`/`mdHgMount`/`mdHgMenu`, commands mix.guardToggle/guardReset; nbBounceOk wrapper (web export while lowering, remove when native has the guard). Scripts md_h35.py, md_h35b.py (==MDH35==, ==MDH35B==), test taskMD_H35.py + pin.
- NATIVE (dev_md.h, namespace md; registration block '==== task MD native ====' in devices.cpp via md_native.py; check tools/engine-lab/md/md_check.cpp, build with g++ -fsanitize=address,undefined -I native -I native/third_party/llvm-libc -I native/third_party/llvm-libc/include -DLIBC_NAMESPACE=__llvm_libc_al):
  - run 1 DONE: md::Trn (trans) and md::Clip (clip) replace NB's old ports; 207/207, ci_local 9/9 + app 3/3.
  - run 2 DONE (v0.527): md::Hg 'mdhg', placed by the page last on masterFx (==MDH35N==, md_h35n.py: id MDHG.nid lets it go up, fixed:true for the export, old-engine fallback scales the bounce); read-out on the meters line ('mdhg':[t,g,id], engine_main block); nbBounceOk wrapper removed. 221/221.
  - run 3 DONE (v0.532): md::Vs 'ftvs' (beat from the engine frame; tb added by the page, ==MDVSN==, md_vsn.py; sound key in scene_load.h via md_native.py's 3rd argument). 278/278. Mixing devices complete: the task is finished.

## How to work
- Pattern: plain-arithmetic core run on the main thread from the worklet's own source (see CORE in taskMD_H32.py: `new Function(...,'with(G){'+SRC+'}')`), test that offline worklet bits equal it, a pinned render (rms + sha256 prefix).
- Release: fresh clone, `python3 tools/engine-lab/md/md_<step>.py index.html`, VERSION + 0.001, `node desktop/scripts/sync-app.js` (never app-version.json), lint `node tools/release-gate/lint.js index.html` (needs `npm install --prefix tools/release-gate/.deps acorn@8.14.0`), smoke `xvfb-run -a node tools/release-gate/smoke_electron.js --desktop desktop --secs 20 --scen none,keyboard,push1-loop` (`npm ci` in desktop/), docs, commit, `git pull --rebase`, push to the old name audio-lab-beta.
- Shots: `MD_TRACK=bass MD_FAKE=1 python3 tools/engine-lab/md/md_shots.py index.html OUT TYPE PRESET [--play]` (2194x1139 at 1.75x, dark and Light; MD_FAKE fills the trans history, cloud audio is silent).

## Open choices to ask (H32)
- Retire the older 'Sidechain' pump effect (fx 'side', browser nodes) now that the Volume Shaper does all it does?
- A Mix knob was not added: for a pure volume change Mix equals Depth. Want it anyway for habit?
- Show the lengths 1/16 and 1/8 as a repeated pattern on a full beat instead of one tiny cycle?

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
