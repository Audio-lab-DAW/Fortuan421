# Lane PM (performance of meters, scopes, devices panel, mixer, pans, glass, per-frame ticks) cheat sheet

Goal: 240 fps on the user's Mac (4K, zoom 1.5): my areas draw only when their value changed, one loop, nothing while idle.
Read: CLAUDE.md, docs/streamline-2026-11-28.md, docs/perf/plan.md (ranked list: PM1, PM2, PM3), this file.

## Done
- PM 1 v0.710: paTick keeps its parameter list (pmScan/pmSig, block after paTick; tools/perf/pm/pm1.py).
  paTick 9.2 -> 2.7 ms a second playing (4k). Test tools/ui-tests/taskPM_1.py.

## Next (in order)
1. lfMvTick (index.html ~9157): its own requestAnimationFrame that runs when nothing moves (0.84 ms on the Mac).
   Gate it: skip when not playing and no live input / no pointer for ~1 s; keep lf behaviour (only when it runs changes).
   If PX1's scheduler (pxFrame) has landed, move it onto it instead.
2. PM2 devices panel displays + meters draw on change (hash of level/params; plan.md item 6).
3. PM3 drawMixer only for strips whose level changed; w9PanTick (~19500, called every 4th drawMixer) keeps its
   element list and draws visible strips into one canvas (plan.md item 7).

## How to measure (cloud is noisy)
- Whole-page --ab swings +-25 %: compare the area or the function BY NAME, in ms a SECOND, 3 interleaved rounds.
  My script did: frame_budget.measure() per file and size, read p['other'][name] * fps (copy it into tools/perf/pm/ if reused).
- In-page timing: AudioLab.run(code) returns values; loop a function 400 times for a per-call cost.
- Setup once a session: npm install --prefix tools/release-gate/.deps acorn@8.14.0; (cd desktop && npm ci) for the smoke.
- Smoke: xvfb-run -a -s "-screen 0 4000x2200x24" node tools/release-gate/smoke_electron.js --secs 20 --scen none,keyboard
  (needs a Bash timeout of ~10 min).

## Rules I keep forgetting
- Never touch desktop/app-version.json or the release branch; names of task RN are final.
- VERSION = highest on main + 0.001; node desktop/scripts/sync-app.js; one line in desktop/update-notes.txt.
- bpmAt and hsh are known duplicate names. Append to docs/backlog-log.md only. No attribution lines in commits.
- If the newest 'task PM' commit is under 20 minutes old: end at once.
