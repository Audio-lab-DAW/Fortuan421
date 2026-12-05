# Lane V, task VX: voice instruments (cheat sheet, at most 40 lines)

Asked by the user 4 Dec 05:07 Brussels: a voice synth with built-in pitch correction (Sing Synth, `vxsyn`) and a beatbox kit (Mouth Kit, `vxkit`). Prefix `vx`/`VX_`; scripts in tools/feature-lab/vx/.
Research and design: docs/research-voice-instruments.md (section 3 is the design).

## Done
- Run 1 (4 Dec): research doc, this sheet, backlog 'task VX research'. No app change.
- VX-1 v0.615: Sing Synth (vxsyn): worklet al-vxs (tracker+correction+synth, mic mode and note mode), wlLoad wrapped, device vxsDev/vxsDraw, test taskVX_1.py.
- VX-2 v0.618: record into REC.notes (vxsRec*), arm = Listen, restartAudio moves Listen; vxR.py, test taskVX_2.py.
- VX-3 v0.620: Mouth Kit (vxkit): worklet al-vxk (onset, feats via vxkFeatF), k-NN vxkClass, UI.vxk teach, VXKPRE kits, I.vp 7 pads via padPlay; globals VXKT (VXK is taken); vxK.py, taskVX_3.py.
- VX-5 v0.626: native/instruments/vx_synth.cpp ('vxsyn': correction + synth, voice frames as live cc 102/103/104) and vx_kit.cpp ('vxkit': wraps the native Drum kit, 7 pads on 36..46); page vxN.py + vxN_block.js (niSmpInst adds kr/ks, frames forwarded, kit hits as live notes); inst_check voice test; taskVX_5.py.
- VX-4 v0.623: Mouth Kit records (vxkRecHit, beat from play.t0 clock, not curDisp) + Plays another track (I.tgt, vxkTgtT, select[data-vxkt]); arm = Listen; vxP.py, taskVX_4.py.

## Next steps (one per run, two if small; each its own version + test `# for: task VX`)
1. (done) VX-1 Sing Synth web: worklet `al-vxs` (reuse `vxCore` of `al-vc`, 2.5 ms hop in Fast), correction (key, strength, retune, humanize, vibrato, octave, range), synth voice in a worklet, presets Init, Psy lead, Acid line, Rolling bass, Pad, Pluck, Screech; display-first frame (DVIRULE open), browser and Change list.
2. (done) VX-2 Sing Synth record (worklet frame [t,raw,out,T,db] -> notes from T changes; VXS.live; back-date by vxsLatMs) (armed + recording writes corrected notes, one undo per take; reuse F41's ftvcWrite logic in own vx functions), save/reopen in .421 (PF_HOOKS), headphones notice once, fake-mic test (hummed notes).
3. (done) VX-3 Mouth Kit web: worklet `al-vxk` (onset + features), k-NN with teach (UI.vxk, per user), kits Psytrance, Techno, 808, Acoustic-ish, pad Tune/Decay/Level, display pads + confidence + meter.
4. (done) VX-4 Mouth Kit record (L.hits have t = onset time, cls corrected by vxkTail; arm = Listen) + Play another drum track, fake-mic beatbox test.
5. (done) VX-5 native: native/instruments/vx_synth.cpp, vx_kit.cpp; page streams pitch/level frames to 421Brain; run native/ci_local.sh --app; log 'NB: please request a build'.
6. DONE: 'voice instruments complete' logged with VX-5; every later run ends at once.

## Anchors
- F41 code: tools/feature-lab/ft/ftVC.py + ftVC_block.js; index.html `ftvcWLF` (worklet al-vc), `FTVC`, `vxCore`/`VXC` (YIN, snap, sstep), `SCALES`, `FT_HOOKS.projectKey`.
- Input: `inCons()` (UI.inDev, UI.inCh). Worklets join through `wlLoad` (add a `VXIWL` string there? lane L owns wlLoad: use own addModule like F41 does).
- Devices: `PRESETS`, `FXDEF`, `DVIRULE`, docs/devices-display-first.md section 11; test taskDV_12 walks PRESETS.
- Native: native/instruments/instrument.h (REGISTER_AL_INSTRUMENT), engine inputCmd/monitor in native/engine/engine_main.cpp.

## Open notes
- Recording: push {p,s,l,v} into REC.notes; recStop subtracts recOff+ltRecSec, so add ltRecSec back (vxsRecClose). Reuse for the kit.
- NB needs (later): an instrument input hook (`wantsInput`) so the trackers can move into 421Brain; the page frames use the live 'cc' path today.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
