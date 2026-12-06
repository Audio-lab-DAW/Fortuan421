# Speed work left for later (task API, 6 Dec 2026, 21:30 Brussels)

Plain list from docs/perf/plan.md, the speed lanes' cheat sheets (docs/lanes/px-next.md, pm-next.md, pw-next.md, pa-next.md)
and their 'complete' log entries. "Saves" is the lane's own measured or expected number (cloud, 4k unless said).
State on 6 Dec 21:30: PM and PW have logged complete; PA was reopened at 16:45 for its four items; PX has wind-down runs left.
The API lane takes only items of a lane that has logged complete (and not reopened); the others stay with their lane.

| # | What | Saves (about) | Lane | Can API take it now? |
|---|---|---|---|---|
| 1 | Arrangement drawing culled to the redrawn rectangles (drawArr skips what is outside) | first step of 2; less script per follow frame | PA (reopened, item 1) | No: PA's |
| 2 | PA 1b: follow scrolling moved on the compositor, not a redraw | follow frames 2 ms -> near 0 script; ends Layerize per frame | PA (item 2) | No: PA's |
| 3 | Ruler and overview cached the same way | part of the ruler's and overview's draw per frame | PA (item 3) | No: PA's |
| 4 | No forced restyle at the start of an arrangement redraw (first canvas font set); no ~88 % canvas copies per frame scrolling with follow off | restyle ~3.7 ms a frame; two big copies a frame | PA (item 4), needs PX's write phase | No: PA's |
| 5 | PX 3b (Play button glow on the compositor) + 2h + 2j (meters in fixed boxes) applied together | Layerize 8.1 -> 6.3/7.1 ms each | PX, after PA 1b | No: PX's |
| 6 | Center follow's per-frame SUBPX transform as a Web Animation | the last per-frame Layerize trigger | PX or PA 1b | No |
| 7 | Cloud Commit: the software copy of the arrangement canvas (compare with #arr hidden: 20 -> 13 ms) | up to 7 ms a commit (cloud only) | PX | No |
| 8 | paTick, clockTick, refSync, drawAtom, hxTick box reads into pxSoon (read phase) | restyle 3.7 ms each | PX | No |
| 9 | PX4 flags (Chromium switches) | unknown, measure first | PX | No |
| 10 | Map strip's wave and stereo dots at 120 draws a second | Map strip ~0.84 ms a frame at 240 Hz | PM (complete) | No: needs a look decision by the user first |
| 11 | Device displays' font changes forcing restyles | part of restyles 6.1 ms a frame | PM (complete) | No: needs PX's write phase (PX running) |
| 12 | lfMvTick onto PX's frame scheduler | lfMvTick 2.8 ms a second at rest | PM (complete) | No: the scheduler does not exist yet (PX) |
| 13 | Meters in one canvas per panel (PX3) | fewer layers and draws per frame | PM / PX | No: PX's |
| 14 | PW 3c: the EQ spectrum read from 421Thalamus | web analyser off while the engine plays | PW (complete), belongs to task EQS | No: task EQS's |

## What waits on what
- 1 -> 2 -> 3 (PA), then 5 and 6 (PX). 4, 8, 11 need PX's read/write phases. 12 needs PX's frame scheduler.
- When PX logs 'task PX complete' and PA logs complete again, the API lane's standing 'speed work left for later' line takes the
  first open row here with that lane's rules (tools/perf/frame_budget.py before and after; no gain = revert; same picture).
- 10 needs the user: "may the Map strip's wave and stereo dots move at 60 draws a second instead of 120?" (looks a little less smooth).
