# Lane I, task DV (display-first devices): cheat sheet

Spec: docs/devices-display-first.md sections 7 (picks, starting states, rule) and 10 (step list, "How DV-n is built"). One step per run.

## Done
- DV-1 v0.274 frame (eye, menu, rail, hover reveal, kMode, devices engine DVG); DV-2 v0.285 starting states (DVSTART, effects via mkFx), DVFILL.
- DV-3 v0.304 On the picture (DVPIC, chips = .dvface, More drawer), Pro EQ. DV-4 v0.306 dock (DVDOCK), values line, chips for Compressor, Sidechain, Echo delay, Reverb.
- DV-5 v0.323 synths: DVIRULE (rule per instrument; instruments queued via mkTrack/chooseIB in one trusted event), DVBASIC dock in two rows, dvBasicH places, dvpBasic.

## Next
- **DV-12 done (1 Dec, no index.html change): tools/ui-tests/taskDV_12.py 9/9, rule for new devices in docs/devices-display-first.md section 11. Lane I complete: 'display-first devices complete'. Nothing left; stop.**
- DV-6 (v0.366, done): sub, bass, reese joined DVBASIC (taskDV6.py); sbass, growl, acid, crk, drums, perc in DVIRULE as open. Not built: chips on Acid/Fractal/Drum kit pictures (DV-12 open).
- (old text) DV-6 Bass, acid and drums: Sub, Growl, Sub bass, Square bass, Reese bass, Acid, Fractal (instrument), Drum kit, Percussion.
  Sub bass, Square bass, Reese bass use duBasicDraw like the basic synths: add them to DVBASIC and DVIRULE (closed). Check the others' control counts.
- DV-7 (v0.384, done, taskDV7.py): Limiter, Soft Clipper, OTT closed+dock+DVANC; Gate open; Sampler, Emit, Vector Grain open; FX closed; Grid untouched. No screenshots.
- DV-8 (v0.401, done, taskDV8.py): Transient Shaper, De-Esser, Resonance Suppressor, Blur, Convolution Reverb closed+dock+DVPIC(dvpAnchored); Multiband, Ducker, Timeless delay, Tape Stop open. Probe types with AudioLab.run('FXDEF[t]') + HND[t](p,560,150).
- DV-9 (v0.417, done, taskDV9.py): bdelay (dock only), filter, drive, pshift, pcorr closed+dock (+DVPIC/DVANC except bdelay; pcorr anchor = handle 12 'Retune speed'); vdelay, afilt, crush open.
- DV-10 (v0.431, done, taskDV10.py): phaser, chorus, fshift closed+dock+DVPIC; shaper closed+dock only; vocoder, crk, imager open. DV-11 done (below). Old note: DV-10 probe method (same rule; probe counts with AudioLab.run("[...].map(t=>Object.keys(FXDEF[t].p).length)") over file:// in Playwright). Note: DV-7's limit/clip/ott/gate still have no DVPIC.
- DV-11 (v0.445, done, taskDV11.py): arp, spec, loud, tuner closed+dock+DVPIC+DVANC; measure (Meter) closed+dock; chord, bnotes, mutil open. **DV-12 is NEXT** (check of every device, UI test, rule for new devices, pinned windows, then log 'display-first devices complete').
- DV-7 to DV-11 groups as in section 10; DV-12 the check of every device and the rule for new ones, then "display-first devices complete".

## How a step is added (no changes inside older blocks)
- Edit script tools/edits/taskDV<n>.py (+ _block.js, _css.txt): JS before `function askChoice(title,text,btns,icon){`, CSS before `.dacv{display:flex;`.
- Effects: DVSTART[type], DVDOCK, DVTXT[type] {skip, clear}, DVANC[type] {param: handle index}, handles from HND or a geometry function wrapped into dvHandles.
- Instruments: dvType = inst.preset; DV-4's dv4 skips inst, DV-5's dv5 handles DVBASIC; DVIRULE for starting states.
- Placing: dvDock/dvDockPlace, dvValPlace, dvChipPlace, dvNear (DV-4). Follow listener is generic (DVANC by D.dataset.dvt).

## Release (streamline S1 to S5, P1)
- Lint + quick start-up smoke (smoke_electron.js --secs 20 --scen none,keyboard,push1-loop). No per-step test file unless audio, saving or a shared hook changes.
- Freeze file on main: build, push tools/docs, release in a later run (no waiting check-ins).
- Clone Audio-lab-DAW/Audio-Lab-Pro-Alpha (works). Lint needs `npm i --prefix tools/release-gate/.deps acorn@8.14.0`; Electron smoke cannot start in the cloud: use a Chromium load over http.server (no page errors in 20 s).

## Open notes
- Big synths: Wavetable's dot and Venom's dots could carry chips (DV-12). Basic instruments' cutoff label sits under the eye's pill.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
