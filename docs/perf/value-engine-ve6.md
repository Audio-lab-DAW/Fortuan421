# Value engine, task VE6: one controller tick, maps on parameter ids

14 Dec 2026. Row VE6 of docs/perf/value-engine-design.md, section 4. Code: `tools/edits/ve6/ve6_block.js` (block `task VE6`, appended before
the main script's closing brace), edit script `ve6_edit.py`, test `ve6_test.py` (headless, light and heavy songs). Wrappers only. The Push,
Mackie, Launchpad, OSC and generic-feedback painters are still their lanes' code: VE6 moves only the trigger (when they run).

## Switch
- The tick, maps on pids and touch gestures are **on by default** since v1.429 (Ilja, 14 Dec: "fully integrated, no half-baked stuff"), after
  `ve6_test.py` showed the tick doing the old timers' work on the light and heavy songs (feedback values equal, poll cross-check finding only
  the deliberate direct write). `UI.veCtl=false` is the emergency fallback only: every old timer and path as before; the wrappers only count.

## The tick (on by default)
One `setTimeout` chain at 33 ms (at most 30 runs a second). A trigger sets a flag; the tick runs each flagged painter once, then the generic
feedback queue. It re-arms while something is flagged, and all the time while playing with mapped feedback (controllers never sleep while
playing). Stopped and untouched it stops. Not the frame batch: frames stop behind or minimised, controllers must not.

| Old timer (still in the file, idle while `UI.veCtl` is on) | Where | Now |
|---|---|---|
| Push repaint `P1.chT = setTimeout(p1All, 60)` after every `changed()` | changed wrapper of task FT-C2a (Push 1) | flag `p1` (a VE6 changed wrapper inside VE1's outermost one clears the timer the inner wrapper just set) |
| `mcSoon` 33 ms | Mackie / HUI (`changed`, `selectTrack`, `paintCtl` wrappers, buttons) | flag `mc`, then `mcAll()` |
| `lpSoon` 33 ms | Launchpad | flag `lp`, then `lpAll()` |
| `ctlFbQ` 33 ms (`CTL.fbT`) | generic MIDI feedback | queue `CTL.fbq` as before, `ctlFbFlush()` in the tick |
| `ftF39bFb(false)` 60 ms | OSC feedback (FT 39b) | flag `osc`, then `ftF39bFb(true)` |
| `ctlPoll` 66 ms while playing | generic feedback poll | every 2nd tick while playing (66 ms), and it is now the cross-check |
| VE1 `onValue` entry `ctl` (the controller work of a held `changed(false)`) | task VE1 | replaced: the same flags |

Not moved: `lpFollow` (Launchpad clip follow, 250 ms interval while playing) and `p1gFollow` (Push song position read-out while touched),
both play-time followers of their own lanes; immediate repaints such as `selectTrack -> p1All()` stay immediate.
The timer count of `cpu_rules_check.py` (it counts `setInterval`, not `setTimeout`) is unchanged; at run time six timers become one. VE13
deletes the old timers once `veStat().ve6` showed the tick doing their work.

## Maps on parameter ids
- Every mapping keeps `m.pid` beside `m.target` (filled when the mapping index is rebuilt or the mapping moves; saved with the mapping the next
  time it is saved). Device knobs get their pid from the effect id (`fx:<fx>:<key>` -> `f:<track>:<fx>:<key>`, track-independent); the rest
  through VE1's `vePid` while the control exists. Instrument knobs (`fx:<key>`, not track-qualified) get theirs only while their panel is shown.
- When the control is not on screen (device panel of another track, panel closed), `ctlMove` and `ctlOutVal` run with a stand-in control
  that reads the PAREG entry and writes through `VE_HOOKS.set(pid, n, 'midi')`: the mapped knob still moves its parameter and still sends
  its value back. `VE_HOOKS.ctlPid(target)` gives the pid of a target.
- VE1's `set` event queues the feedback of every mapping on that pid, so automation, modulators, presets and other controllers send
  feedback without the control being drawn.

## Touch
Push 1 encoder touch (notes 0 to 7, resolved like `p1gKnob`: Scales page none, a mapping learned on the Push, the track row, the device bank)
and the volume knob (`tvol`), and Mackie / HUI fader touch (`mcTouch`, strip track volume or the master) call `VE_HOOKS.touch(pid, on, src)`:
real gesture begin and end (with `UI.veGest` on, turns during a touch are values and the edit lands at release). A touch whose release never
comes is ended after 30 s.

## Counters (`veStat().ve6`)
`trig` / `run` per painter (p1, mc, lp, osc, fb, poll), `old` (old timers that were armed, counted with the switch off too, to compare),
`ticks`, `stops` (idle stops), `lat` / `latMax` (first trigger to tick run, ms), `evFb` (feedback queued by set events), `pidFill`, `pidMove`,
`pidFb`, `touch` / `untouch` / `stale`, `err`, and the cross-check `pollMiss` / `missIds`: a mapped value that changed while playing without a
set event or a repaint queuing it (a writer that goes round the registry, e.g. a direct `t.vol` write). Also `VE_HOOKS.cross('ve6.poll', ..)`.

## Test (headless cloud CPU)
`python3 -I tools/edits/ve6/ve6_test.py index.html light|heavy`: all checks pass on both. The headless page's main thread is busy, so a single
feedback message takes 170 to 300 ms there on both paths (old path 184 / 546 ms); the tick itself adds at most 33 ms.
