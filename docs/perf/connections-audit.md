# Parameter connections audit (task PCA, 14 Dec 2026)

Ilja asked: are all connections (automation moving dials, modulators, MIDI and Push knobs, pressure, Mackie, the mouse) as direct, simple and low-latency as possible, and what system do DAWs use that we lack? Read-only audit at v1.405 (commit 4b42c8c), costs measured headless at the Heavy benchmark song (64 tracks, 1065 parameters, slow cloud CPU; a Mac is roughly 3-5x faster). The architecture part was reasoned through with Fable.

## How a value travels today

Every value lives right in the song (t.vol, an effect's p[k], an instrument's knob, a macro). There is no single list of parameters with one "current value" each. Instead, four lists describe the same parameters: `paEnum`/`PAREG` (automation ids, ~1065 entries with get/set closures), `CT` (controls on screen), the engine's own copy, and per-feature copies (`PALAST`, `NBP.vals` as JSON text, modulator route `b`/`last`, `MLF.base`).

| Source | Path to the sound | Path to the screen | Latency to sound |
|---|---|---|---|
| Automation lane, 421Thalamus | lanes sent once as the 'auto' list, read every 128 samples in the engine | page also evaluates the lane 30/s (`paApply`, PW 4b) and repaints changed controls | best: per quantum (2.7 ms) |
| Automation lane, web engine | `paApply` 30/s writes the song, `changed(false)` -> `syncGraph` re-applies every track | `mglPaintAuto` | 33 ms steps |
| Automation of macros/VST3 while 421Thalamus plays | PW 4b slow branch: song write + `changed(false)` + knob poll -> IPC | repainted every control (fixed now, see below) | 25-60 ms |
| LFO / Random / Steps | run inside 421Thalamus (SLF), smooth | page `modTick` every screen frame moves the knob | per quantum |
| Envelope / Sidechain / Pressure modulators | page `modTick` writes the knob every frame -> 25 ms knob poll -> 'params' IPC | `modTick` paint every 2nd frame | 25-200 ms (no signal: waits for the 200 ms check) |
| Clip envelopes on knobs ('e:') | unrolled into lanes (`mlMerged`), engine plays them | `mlTick` 15/s | per quantum |
| Mouse on a dial | control `set` -> `changed(false)` (the full song-edit chain) -> knob check -> IPC | direct `paintCtl` | 25-40 ms + IPC round trip |
| MIDI CC / MIDI learn | `ctlIn` -> `ctlMove` -> `set` -> `changed(false)` -> knob check -> IPC | direct `paintCtl`; feedback batched 33 ms | same as mouse |
| Push encoders / display | as MIDI; the display and LEDs repaint from ~17 separate timers (30 ms and 250 ms) and from `changed()` wrappers | | |
| Mackie / HUI | `mcuMsg` -> `set`; faders fed back via `mcuPaint` / `mcPoll` | | |

What makes it long:

1. **Change detection by polling.** `pmScan` reads all ~1065 values 30 times a second to find what moved (recording, macro follow, "you moved an automated knob"). `nbKnobs` rebuilds the whole engine scene as JSON text to find which values moved (about 1.3 ms a check; PW 4a already gates it to signals plus one check every 200 ms).
2. **"A value moved" and "the song was edited" are the same signal.** `changed(false)` has about 45 wrappers (Map, warp, crossfades, glass scene, revoicing, Push repaint, save timer...). CUL 4 and PW 4b took automation playback out of it; knob drags and every MIDI CC still run the whole chain.
3. **The web engine re-applies everything.** `syncGraph` walks all tracks and every effect (2.2 ms) for one moved value.
4. **Modulators overwrite the song.** A modulated knob's real value is written into the project; its base value is guessed from differences.
5. **"You touched it" is a guess** (any input in the last 1.5 s), not an explicit touch/release.
6. **The engine link is text.** Values go as JSON lists with one request in flight, applied at the next quantum under a lock.

## What DAWs use

- **One parameter registry**: every parameter has a fixed id and exactly one base value. Mouse, automation, MIDI, screen and engine all talk to that list.
- **Modulation adds, never overwrites**: LFOs and envelopes make an offset inside the audio engine; the knob keeps its value and shows a moving ring.
- **Timed events in the audio engine**: "parameter 17 = 0.42 at sample 300" (VST3 IParameterChanges, CLAP param events), smoothed there. Automation is sample-accurate.
- **A lock-free queue** between the screen and the audio thread: small fixed messages, no waiting, no text parsing.
- **The screen pulls**: each refresh it repaints only parameters whose version number changed (dirty flags), instead of being pushed every change.
- **Gestures**: begin/end touch is explicit, so Touch/Latch and "you override automation" are facts.
- **Edit vs value**: a moving value never marks the song edited, saves or rebuilds anything.

| System | Fortuan |
|---|---|
| Single registry | partly (PAREG by polling, CT separate, ~7 copies) |
| Base + offset modulation | lacking |
| Automation in the engine | yes on 421Thalamus; no on web engine, macros, VST3 |
| Timed lock-free events | lacking (JSON, lock, one request in flight) |
| Pull painting by version | partly (three DOM-scanning copies) |
| Gestures | lacking |
| Edit vs value | partly (automation playback only) |

## Proposals, ranked

| # | What | Gain | Risk | Effort | Native build | Behaviour |
|---|---|---|---|---|---|---|
| 1 | **Value signal beside changed()**: knob drags, wheel, MIDI CC, Mackie run only value work; one real changed() on release | large on drags/Push/MIDI | low-medium | S | no | Map/glass refresh on release |
| 2 | **Parameter registry "PR"** (the one consolidated value engine): existing pid ids, version counters, a dirty set; `nbKnobs` sends dirty ids only (no scene rebuild); writers call `prSet(pid,v,source)`; CT uses the same ids | removes polling, shortest path | medium | M-L | no | none |
| 3 | **One paint pass** fed by PR's dirty set (index of elements per id) | fewer DOM scans | low | S-M | no | none |
| 4 | **Explicit gestures** (pointer down/up, Push encoder touch, CC timeout) | right Touch/Latch, fewer false "automation off" | low | M | no | fewer false offs |
| 5 | **One controller tick** (30 Hz) for CC feedback, Push, Mackie, Launchpad from PR's dirty set | ~17 timers to 1 | medium | M | no | none |
| 6 | **Compact timed param events**: numeric handles, only changed keys, no awaited answer, lock-free ring, ramp in the quantum | lower, steadier latency | medium | M-L | yes | none |
| 7 | **All modulators in the engine, base/offset split**; engine reports modulated values back for drawing | smooth everything, no song overwrites | high | L | yes | knob shows a ring |

Staging rule (19 lanes edit index.html): each step is an appended block with a UI switch and counters (the PW/CUL pattern), wrappers never reordered, old paths removed only after a cross-check counts zero misses.

## Built now (no behaviour change)

- **v1.410, `pcaPaint`**: three value paths repainted every control in the page when one value moved (`paintAll(document)`, 8-9 ms each at Heavy): the PW 4b slow branch (macro/VST3 automation while 421Thalamus plays, 30/s), `mlTick` and `modTick` when the device panel is closed. They now repaint only controls whose value changed (0.1-0.5 ms). Switch `UI.pcaPaint=false`. Edit script tools/edits/pca/pca_edit.py.

Other small wins seen, not built (need a check first): gate `slfCheck` on PWKN.gen/MLF.ver; `nbDiff` sending only changed effect keys (needs the device `set` to merge).
