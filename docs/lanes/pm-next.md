# Lane PM (performance of meters, scopes, devices panel, mixer, pans, glass, per-frame ticks) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): my areas draw only when their value changed, one loop, nothing while idle.
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (ranked list: PM1, PM2, PM3), this file.

## Done
- PM 1 v0.710 paTick keeps its param list; PM 1b v0.720 lfMvTick rests after 60 unchanged redraws (pm1.py, pm1b.py).
- PM 3a v0.733: the mixer at rest (pm3Rest, PM3A; gate in drawMixer after ltMxCtl, inmMixer skips): after 220 silent
  pictures + hold, strips and veils stop; wake on busy/LINT/FITV/MXV/classes, probe every 4th pass. pm3a.py, taskPM_3a. Idle drawMixer 8.4 -> 4.9 ms/s (4k).
  Still at rest: cs2Tick (cable dots, PX asks the user), mxsTick, abxTick, w9PanTick, the probe.
- PM 2a v0.740: ingComp's still part (grid, labels, curve) in a canvas of its own (pm2Q/pm2Put, PM2A, pm2a.py, taskPM_2a).
  A draw 0.56 -> 0.33 ms (4k, incl. raster; time with getImageData(0,0,1,1) after each draw, else the GPU raster is unseen).
  Dropped: viz in PX's read phase (forced restyle moves to the meters), display:none twin (forces).
- PM 3b v0.747: at rest (PM3A.rest) mxsTick keeps only slow master read-outs, w9PanTick and inmVis return; mxsMaster
  writes on change only. pm3b.py, pm3b_bench.py (per-call, in-page: small changes), taskPM_3b. ~0.08 ms a pass at rest.
- PM 2b v0.752: vizEQ2's still part (gradient, grids, Inter labels) via pm2Q; cache canvases hosted in #pm2Host (pm2Host: a
  DETACHED canvas draws Inter in another face; attached = same pixels). pm2b.py, pm2b_bench.py, taskPM_2b. 1.30 -> 0.92 ms.
  Limiter left (grid inside INS.grh). Fractals shows no Pro EQ: the bench adds one.
- PM 3c v0.758: w9PanTick keeps its list (pm3cList, PM3C.gen bumped by w9PanSync), w9PanDraw re-measures only on a
  ResizeObserver mark (pm3cResized). pm3c.py, pm3c_bench.py (forces CVIS: cloud mixer too short for pictures), taskPM_3c.
- PM 4a v0.765: lfMvInit returns first when built; pm4Q/pm4Mxs keep the mixer's row and master box (pm4a.py, taskPM_4a).
  4k: lfMvTick -12 %, drawMixer -18 %. Fader meters' Layerize: no gain seen without Settings (PX does header meters).
- PM 3d v0.773: INM.hpx from one ResizeObserver (pm3dH, no forced layout), mxsTick/INX.show kept boxes. pm3d_bench.py counts layouts/restyles a frame.
- PM 4b v0.779: nbMSpec/nbTpSpec (JS FFT of 421Thalamus samples, the Mac's 'FFT') kept arrays + window table + sqrt: -50 %, identical Float32. pm4b.py, pm4b_bench.js, pm4b_page.py.
- PM 5a v0.787: NI_hrDraw's piano part from a kept list (pm5aKb/pm5aKbDraw, PM5A), label widths kept (pm5aTw): -13..15 % a draw, same pixels. pm5a.py, pm5a_bench.py. PM 5b v0.795: Map strip's spectrum skips draws when NBM.tick, size, sources unchanged (pm5bSkip, pm5bN keeps t.dt). 4k 1.45 -> 0.96 ms/frame at 240 Hz (pm5b_bench.py --inpage). PM 6a v0.802: INS.fft/fftB keep a native analyser's bins while its context stands still (PW rest; real state/clock via prototype getters, PW fakes them): pm6aSame. 4k lfMvFrame 0.99 -> 0.84 ms (pm6a_bench.py).
## Next (in order)
1. PM3 playing: drawMixer per changed strip gains little (sounding strips change every pass; silent ones rest via ltMxQuiet); cs2Tick queries are PX's.
2. lfMvTick playing (nb profile 6 Dec: spectrum chain ~18 of 26 ms/s, NI_hrAfter 8, wave JS small but its RASTER 6 ms a frame in swiftshader): wave (2579 px wide, the bulk now) and stereo still draw 120/s (stereo: dots overdrawn = brighter, wave: dt-based
   columns; skipping changes the look, needs care); lfMvWave ~10 %; ruler's rest is raster; NI_hrRest pow->exp (3x, not bit-exact, 8/s: low value).
3. drawViz (devices) 'set font' = forced restyles from INS.grh/ingNum font changes (PX phases; or text glyph cache). Other displays with a big still part (VIZX in Fractals: check which are shown); pm2Q takes Inter now.
4. When PX's scheduler lands, move lfMvTick onto it.
## How to measure (cloud is noisy: whole-page A/B swings +-60 %)
- Best: tools/perf/pm/pm_prof.py [index] [--callers querySelector] --root drawMixer --phase idle|playing --wait S (self + inclusive under the root),
  --ab OLD NEW --rounds 2, --nb = stand-in 421Thalamus feed (Mac case). Things that rest after N passes need a long --wait in the cloud (4k: 150 s, gate: 90 s).
- pm_ab.py OLD NEW --names fn (big changes only). Long runs: nohup in background (tool calls stop at 10 min). In-page microbench via AudioLab.run, old vs new interleaved.
- Setup: npm install --prefix tools/release-gate/.deps acorn@8.14.0; (cd desktop && npm ci); path.txt; sync-app.js BEFORE smoke.
- Smoke (needs desktop/node_modules/electron/dist; if missing: style_trace --settings --mouse for page errors): xvfb-run -a -s "-screen 0 4000x2200x24" node tools/release-gate/smoke_electron.js --secs 20 --scen none,keyboard
## Rules I keep forgetting
- Never touch app-version.json/release branch; RN names final. VERSION = main + 0.001; sync-app.js; 1 update-notes line. bpmAt and hsh known duplicates; pmSetOn etc. are performance mode's (not mine): my names pm1b*, PM1B*, pmMv*.
- Append to backlog-log only; no attribution lines. If the newest 'task PM' commit is under 20 minutes old: end at once.
