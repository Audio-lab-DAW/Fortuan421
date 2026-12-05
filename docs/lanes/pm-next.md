# Lane PM (performance of meters, scopes, devices panel, mixer, pans, glass, per-frame ticks) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): my areas draw only when their value changed, one loop, nothing while idle.
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (ranked list: PM1, PM2, PM3), this file.

## Done
- PM 1 v0.710: paTick keeps its parameter list (pmScan/pmSig; tools/perf/pm/pm1.py). Test taskPM_1.py.
- PM 1b v0.720: lfMvTick at rest stops after 60 unchanged redraws (pmMvSig/pmMvRest, PM1B), lfMvVis sizes from a
  ResizeObserver (pmMvSize, PM1BV), lfMvDots one pass. tools/perf/pm/pm1b.py, test taskPM_1b.py. At rest -65 %.

## Next (in order)
1. PM2 devices panel displays + meters draw on change (hash of level/params; plan.md item 6).
   Profile first (cpuprof below) with the root = the devices panel's draw function.
2. PM3 drawMixer only for strips whose level changed; w9PanTick (~19500, called every 4th drawMixer) keeps its
   element list and draws visible strips into one canvas (plan.md item 7).
3. lfMvTick playing (on the Mac 0.84 ms/frame): FFT (getFloatFrequencyData, 8192) is 30 %, NI_hrDraw redraws a static
   keyboard each draw (cache it in an offscreen at the same device offset), lfMvWave 10 %. Only pixel-identical changes.
4. If PX1's scheduler (pxFrame) has landed, move lfMvTick onto it.

## How to measure (cloud is noisy: whole-page A/B swings +-60 %)
- Best: the CPU profiler under one function: Profiler.start via CDP, 8 s, sum samples whose stack holds the root
  (script in this run's scratchpad was cpuprof.py: copy the idea into tools/perf/pm/ if reused). ms a SECOND, 2 rounds.
- tools/perf/pm/pm_ab.py OLD NEW --names fn --idle-wait 30 (harness measure(), interleaved): only for big changes.
- In-page microbench: AudioLab.run(code), loop a function 150 to 400 times old vs new, interleaved.
- Setup once a session: npm install --prefix tools/release-gate/.deps acorn@8.14.0; (cd desktop && npm ci);
  printf electron > desktop/node_modules/electron/path.txt if missing; node desktop/scripts/sync-app.js BEFORE the smoke
  (desktop/app/ is what the shell loads; without it the smoke times out).
- Smoke: xvfb-run -a -s "-screen 0 4000x2200x24" node tools/release-gate/smoke_electron.js --secs 20 --scen none,keyboard

## Rules I keep forgetting
- Never touch desktop/app-version.json or the release branch; names of task RN are final.
- VERSION = highest on main + 0.001; node desktop/scripts/sync-app.js; one line in desktop/update-notes.txt.
- bpmAt and hsh are known duplicate names; pmSetOn etc. are performance mode's (not mine): my names pm1b*, PM1B*, pmMv*.
- Append to docs/backlog-log.md only. No attribution lines in commits.
- If the newest 'task PM' commit is under 20 minutes old: end at once.
