# The value engine (task VE): one parameter system for Fortuan

Design and task split, 14 Dec 2026. Read-only study of the repo at 071cdf8 (index.html v1.41x, alengine in native/). Follows docs/perf/connections-audit.md (task PCA). Nothing was built or run. DAW and plug-in facts are from my own knowledge of CLAP, VST3, JUCE, Bitwig, Live and REAPER; I located the CLAP headers and Ableton's "Automation vs Modulation" help page by web search but could only read the Ableton page (sources at the end).

## In plain words (for Ilja)

1. Today a knob's value lives in about seven places and each feature copies it around in its own way. We make **one list of parameters**; the mouse, automation, MIDI, Push, Mackie, modulators, macros, the screen and the engine all go through it.
2. **The page is the editor, 421Thalamus is the truth for sound.** The page keeps the value you set (the "base"). The engine adds LFOs, envelopes, sidechain, pressure and macros on top, inside the sound, every 2.7 ms, and tells the screen 30 times a second where each moving value is.
3. **A modulated knob stays where you put it and shows a moving ring** (as in Bitwig). Automation still moves the knob itself (as in Live). The saved song only ever holds your own values.
4. **Turning a knob no longer "edits the song" 60 times a second.** While you hold it, only the value travels (a tiny message). When you let go, the song is marked changed once: one undo step, one save, one Map refresh.
5. **Holding a knob is a fact, not a guess.** Touch/Latch recording and "you took over the automation" use real press and release, also from Push encoders.
6. **One clock for all controller feedback** (Push, Mackie, Launchpad, MIDI LEDs) instead of many small timers.
7. Sound gets quicker and steadier: a knob reaches the sound in about 3 to 6 ms on the track you play (today 25 to 40 ms and more), in smooth ramps, never steps.
8. The browser preview (web engine) uses the same list and screen, but keeps its simpler 30-steps-a-second sound path. It is the preview, not the stage.
9. It is built in 14 small tasks. Each one has an off switch and a counter that compares old and new; the old path is deleted only after the counter stayed at zero. Four of them need a new native build.
10. What you will see change: rings on modulated knobs, the Map and glass refresh when you let go of a knob (not during the drag), fewer false "automation off", and songs saved while a modulator runs no longer store the wobbling value.

## 1. Decision: the architecture

### 1.1 What the code looks like now (verified)

- Page lists: `paEnum`/`PAREG` (7546; ids `m:master`, `t:<track>:vol|pan|sd-<return>`, `f:<track>:<fx>:<key>`, `i:<track>:<key>`, `c:<track>:<control>`, `x:<track>:<macro>`), rebuilt by `pmScan` (7626) which also reads every value 30/s; `CT` (7909, filled only by `ctl()` 7920; `fx:` entries wiped at each renderFx 8459); glue `ct2pa` (13544). Instrument knobs (`c:`) exist only after their panel was shown once (`PACT`, 7541): a gap to close.
- All hand input goes through six listeners at 7944-7952 (`pointerdown`, `pointermove`, `ctlEase`, `ctlUp`, `dblclick`, `wheel`) and `ctlMove` (40837), `mcuMsg` (41432): all call `C.set`, and most setters end in `changed(false)` (580 call sites in the file, about 45 wrappers on `changed`).
- Engine: `{"cmd":"params"}` (engine_main.cpp 1571-1608) parses JSON on the command thread into `Eng::parQ` under `parM`; the audio threads take it by `try_lock` (`applyParamsOwn`, 811), each thread only its own nodes (task H26: the device thread plays the live tracks, a second thread renders the others `tbAheadMs` = 40 ms ahead). Devices get `Processor::set(const JValue&)` (device.h 114): a string-keyed merge on the audio thread. Automation: `{"cmd":"auto"}` builds an `AutoSet` off-thread and swaps it by atomic pointer (`autoNext/autoCur/autoOld`, 1746), evaluated per quantum with `slfSum` (LFO, Random, Steps) added before the 65-point scale map (`autoValue`, `autoMapV`). Volume, pan, sends and the master already glide over the quantum. Export (`bounce`) runs the same `applyAutoSet` on its own graph.
- A lock-free path already exists and is the model to copy: live notes (`queueLive` 977, `liveQ`, one writer, time-stamped, fire and forget through `ipcRenderer.send('al:native-live')`, preload.js 103). Pressure already arrives there (`"t":"press"`).
- Engine to page: one meter line about 60/s on its own MessagePort (native-engine.js 169-183), with per-device display reports (`dr`).
- Page modulators: `modVal` (13519, wrapped at 64673 for `rnd` and at 67968 for pressure `prs`), `modTick` (replaced at 17956 for Vector Map `vmap`); LFO/Random/Steps go to the engine as lane `mods` (`slfLanes` 64818), Envelope/Sidechain/Pressure/Vector Map are computed on the page and written into the song (`e.set`), base guessed from `r.b`/`r.last`. Macros (`macApply` 13601) write their targets absolutely.

### 1.2 The model

**Parameter id (pid).** Keep today's PAREG strings: they are already in saved songs (`S.pauto`, modulator and macro routes). They are the one id on the page. `CT` ids become a view: an index `ct -> pid` built when `ctl()` registers a control.

**Handle (h).** A small integer the page assigns per pid for one engine structure generation (`gen`). Sent once in a structure message; all hot messages use only `h`. A structure change (track or device added, reorder) makes a new generation; stale events are dropped (as `E.gen` does today).

**Per parameter, on the page (`VE.reg`, the same objects as PAREG, no new list):** `pid, h, spec, get, set, base (0..1), ver (counter), shown (last value reported by the engine), flags {lane, mod, driven, held}, els (screen elements)`.

**Per handle, in the engine (`ParamTable`, sized at structure load, never grows on an audio thread):**

| Field | Written by | Read by |
|---|---|---|
| target: node, kind (vol, pan, send, master, fx, inst, vst3, control), resolved slot and a direct pointer to the device's number | command thread at load | audio threads |
| `base` (atomic float, 0..1) and `raw` (atomic double, for handles without a scale map) + `ver` (atomic) | command thread | the audio thread that owns the node |
| `hold` (atomic flag: the hand has it, lanes do not apply) | command thread | audio thread |
| scale map (65 points, as `autoMapV`) | command thread at load | audio thread |
| `out` (atomic float: the value that sounded, 0..1) | owner audio thread | meter thread |

This is a **mailbox table, not a queue**: the last value wins. Reasons: two audio threads consume (a single-reader ring would not be correct), a knob needs only its newest value, it cannot overflow, and it needs no lock or allocation. Each node keeps a counter `parGen`; a thread scans a node's handles only when the counter moved. Notes keep their queue (order matters there).

**Value law, per quantum, on the thread that owns the node** (the same law in export):

```
base  = hold or no lane ? table.base : lane(beat)          (automation is the base)
base  = driven by a macro ? a + (b-a) * value(macro)       (a macro drives, as today)
value = clamp(base + sum(depth_i * source_i), 0, 1)        (modulation adds)
raw   = scale(value)  -> the device, ramped; out = value
```

**Sources** live in a graph beside the lanes (`ModGraph`, the successor of `AutoSet`, swapped the same way): LFO, Random, Steps (today's `slfVal`, unchanged numbers), Envelope (gate from the track's notes, as `slfSum`'s trigger logic), Sidechain (level of a node's last quantum), Pressure (the node's live pressure after the PRZ feel curve), **external sources** (`xsrc`: a number the page sends, smoothed over 20 ms; used for Vector Map and for anything not yet ported), and macros (a `control` handle with its own base, lane and modulators, so a macro can itself be automated and modulated). Evaluation order: sources, then macros, then targets; the page refuses loops. A stateful source is computed once per quantum by the thread of its own track and published as an atomic; a target on the other thread reads the published value (at most one render-ahead late, stated in 1.9).

**Ownership.** Page: the document (`S`), structure, bases, lanes, the graph's description, gestures, undo, save, screen. Engine: the sound, every modulated value, and the report of those values. The page never computes a value that sounds when 421Thalamus is on.

### 1.3 Messages

Text lines stay (the command thread parses them; the rule is "no text, lock or allocation on an audio thread", and that is what changes). All hot ones are fire and forget on a new `ipcRenderer.send('al:native-pv')` channel like `live`.

Page to engine:

| Message | When | Content |
|---|---|---|
| `{"cmd":"pmap","gen":G,"list":[{h,n,k,i,key,from,map}]}` | with each structure send (`nbSend`) | the handle table; `map` only where a lane, macro or modulator needs it |
| `{"cmd":"pv","gen":G,"e":[h,base,raw, ...]}` | on every `veSet`, coalesced per frame | values; no answer |
| `{"cmd":"ph","gen":G,"h":h,"on":0|1}` | gesture begin/end and override on/off | hold flag; no answer |
| `{"cmd":"pgraph","gen":G,"lanes":[{h,pts}],"src":[{id,t,node,p}],"routes":[{s,h,d}],"macros":[{h,routes:[{h,a,b,inv}]}],"xn":N}` | when lanes, modulators or macros are edited (replaces `auto`) | built off-thread, swapped atomically; source state (phase, envelope stage) carried over by `id` so an edit does not click |
| `{"cmd":"px","e":[x,v, ...]}` | page-computed sources, at most 60/s while they move | external source values |
| `{"cmd":"pvsub","on":bool,"all":bool}` | screen needs values / a full refresh after a redraw | |

Engine to page, on the existing meter line and port (no new stream, no new timer): `"pv":[G, h,q, h,q, ...]` every second line (30/s), `q` = value x 4095, only handles that have a lane, a modulator or a macro driver **and** changed by more than 1/2048 since last sent. 200 moving knobs are about 2 KB per line. Values of render-ahead nodes are stored with their slot and reported when the slot plays, so the ring is in time with the sound. Shared memory was considered: Electron's renderer cannot map the engine's memory without a native add-on in the preload, and the meter port already costs about what a shared buffer would save at 30/s. Not now; the message format allows it later.

`params` and `auto` stay accepted until VE13 (old shells, the lab checks).

### 1.4 How each feature fits

| Feature | In the new system |
|---|---|
| Mouse, wheel, double-click | `veTouch(pid,1)` at pointerdown, `veSet` per move (paint own control directly, `pv` to engine), `veTouch(pid,0)` at release: then one `changed(false)` |
| Automation lanes | `pgraph` lanes, played by the engine (as now). The page stops writing lane values into `S` while playing; the knob is painted from the engine's report. At Stop the last value is written once, without marking the song edited |
| Clip envelopes (`e:`) | stay unrolled into lanes (`mlMerged`); `mlTick`'s writes and `MLF.base` go |
| Override ("you took over") | begin gesture on a parameter with a lane = `hold` on and `aqoOverride`; "re-enable" = `hold` off. No 1.5 s guess (`aqoUser`) |
| Touch / Latch recording | points written from `veSet(src=user)` events with their time, between real begin and end (`tlTick`'s `PALAST` polling goes). Touch: release starts the glide back; Latch: holds until Stop |
| Write recording (`paRec`), macro learn, macro follow, MIDI learn | subscribers of `veSet` events (source tells them who moved it); `pmScan`'s 1065-value scan becomes a counted cross-check, then goes |
| MIDI CC, Push encoders, Mackie faders | `ctlMove`/`mcuMsg` call `C.set` as now, which is wrapped: same `veSet`. Gesture: Push encoder touch and Mackie fader touch are real; a plain CC opens a gesture that ends 300 ms after the last message. Maps address pids (they survive renderFx) |
| Controller feedback | one tick (30/s, runs only while something is dirty or reported): drains `VE.dirty` and the engine report, feeds `ctlFbQ`, Push display and LEDs, `mcuPaint`, Launchpad. Feedback to motor faders uses the modulated value only if the user asks (default: base) |
| Pressure (task PRZ) | a `press` source in the engine from the node's live pressure (already delivered by `live`); curve and smoothing as `przRaw` + the `prs` formula. First step: page sends it as `px` |
| Macros | `control` handles + driver routes in `pgraph`; `macApply` goes. A driven target shows the macro's value as its base (knob moves, small "driven" dot); turning it by hand still works as today through `macFollow`'s rule |
| Vector Map | stays computed on the page (`vmCur`/`vmOut`), one `px` source per route. Port later only if 30 to 60 values a second prove too coarse |
| Envelope / Sidechain modulators | `px` first (base/offset works at once), then native sources (VE11) for per-quantum response |
| VST3 parameters | `vst3` handles: `pv` becomes a point in the host's existing `inChanges` (vst3_format.cpp 412); the plug-in's own `beginEdit/performEdit/endEdit` come back as `veTouch`/`veSet(src=plugin)` |
| Mute, solo, VCA, headroom | not parameters of their own yet: when they change, the page re-sends `pv` for the affected volumes (the value `tgBusV` computes), as `nbVals` does today |

### 1.5 Undo and save: edit versus value

- **Value** (`veSet` during a gesture, automation, modulation, reports): changes the sound and the screen, bumps `ver`, never calls `changed()`, never touches undo, the dirty flag, autosave, the Map, glass (`UVX.ver`), `MLF.ver`, revoicing or the doc diff.
- **Edit** (gesture end, a typed value, double-click, paste, undo): `pushUndo` once at gesture begin (already so: `cd.pushed`), one `changed(false)` at the end.
- Mechanism without touching 580 call sites: VE appends the outermost `changed` wrapper. While a gesture is open and `struct` is false it records "edit pending" and returns; `veTouch(...,0)` runs the real chain once. The web adapter gets the value work it needs (1.7).
- The song stores bases only. Routes lose `b` and `last`. Loading a song saved by the current version: where a route has `b`, the target is set to `b` once, then the fields are dropped (one line at load, the only compatibility code; see section 2).

### 1.6 Drawing

- One painter (`vePaint`) in the one frame batch, rate-capped with `pcuCap(f,31)` for reported values, immediate for the control under the hand. It walks `VE.dirty` and the engine report and touches only elements in the index (`els`), never `querySelectorAll`.
- Knob: the pointer and value arc show the **base**. The ring is one extra arc per knob kind drawn by `stroke-dashoffset` on a fixed path (paint only, no layout), from the base to the reported value, in the modulator's colour. Faders and bars: a thin second bar via a CSS variable inside the fixed box. Both obey cpu-rules: no new loop, timer, canvas or layer; nothing drawn when nothing moves; off in Lightest; thinner or off at Live levels (`lvm2/lvm3`), since it is information, it stays at 15/s rather than vanish.
- Automation playing: the control itself moves (painted from the report, so it shows what sounds).

### 1.7 The web engine

It stays secondary. In the native app it is mostly asleep (task PW); it is the sound of the browser preview. Decision:

- Same registry, gestures, edit/value split, painter and controller tick (they are page code, engine-independent).
- Sound adapter `veWeb`: a value marks the graph dirty through the existing `sgSoon()` and calls the three instrument pushes that today hang on `changed` (`liveKeysRevoice` 14247, `sndLvAll` 14257, `grwSendP` 16117). 30 steps a second with the 10 ms `setTargetAtTime` smoothing, as now.
- Modulation on the web engine keeps today's method inside the adapter (the page computes and writes the effective value while playing), but the base is VE's stored base, not a guess, and the six `JSON.stringify(S)` sites (undo snapshot, save) run inside `veBases()`, which puts bases back for the moment of the copy. No ring promise on the web engine beyond what the page itself computes.
- Not done: AudioParam automation curves or worklet port events for the web engine. If the preview ever needs to sound like the stage, that is a separate task for lanes K and L.

### 1.8 Export and offline render

- Native export (`bounce`, `nbBounce` 53229) receives `pmap` + `pgraph` with the scene and evaluates the same law per quantum on its own graph: lanes, all native sources and macros are identical to live by construction. Page-computed sources (`px`: Vector Map, and Envelope/Sidechain/Pressure until VE11) are baked by the page into lanes for the export range (sampled at 1/64 beat), the same trick as `mlMerged`. Pressure is live input: an export has none (0).
- Web export (`renderMix`) is unchanged.

### 1.9 Latency budget (48 kHz, quantum 128 = 2.7 ms)

| Step | Today | Target |
|---|---|---|
| Hand to message sent | 0 to 25 ms knob check (+200 ms worst for unsignalled sources) | same frame, under 1 ms |
| Page to engine (send, main process, pipe, parse) | a waited round trip, one in flight | 0.3 to 1.5 ms, fire and forget |
| Wait for the next quantum | 0 to 2.7 ms | 0 to 2.7 ms |
| Reaching the value | a step (devices) | ramp over one quantum |
| **Knob to sound, track you play** | 25 to 40 ms + round trip | **3 to 6 ms**, jitter under 3 ms |
| Knob to sound, other tracks with render-ahead on | + 40 ms | + 40 ms (unchanged; it is the price of render-ahead; the selected and played tracks are live) |
| Modulators env / sidechain / pressure to sound | 25 to 200 ms | 20 to 35 ms as `px`, one quantum when native (VE11) |
| Engine value to ring on screen | not available | at most 33 ms + one frame |
| Controller feedback | 33 ms + scattered timers | at most 33 ms, one tick |

Sample-exact offsets inside a quantum are not needed for hand moves (ramped) and automation (computed by the engine at each quantum). If a device later needs finer steps (a filter sweep), the graph can evaluate at 32-frame sub-blocks for that handle only; the message formats do not change.

### 1.10 What we take from the others

| Idea | Where it is from | Here |
|---|---|---|
| Value event vs modulation offset as two things; modulation is never saved | CLAP `PARAM_VALUE` / `PARAM_MOD` | `base` vs sources; `px` is the host-computed offset |
| Gesture begin/end as events | CLAP param gestures, VST3 `beginEdit/performEdit/endEdit`, JUCE `beginChangeGesture` | `veTouch`, `ph` |
| Controller side and processor side are separate and only exchange parameter messages | VST3 `IEditController` / `IComponent` | page / engine |
| Changes delivered to the audio thread with the block, ramped | VST3 `IParameterChanges` points, JUCE `SmoothedValue` | mailbox + one-quantum ramp |
| Parameters as atomics read by the audio thread; no locks | JUCE `getRawParameterValue`, real-time audio rules | `ParamTable` |
| Parameter changes also when not processing | CLAP `params.flush` | the table is read at the next quantum whether or not the project plays |
| Knob keeps its value, ring shows modulation | Bitwig | 1.6 |
| Automation sets, modulation influences; manual override and "re-enable automation" | Ableton Live | lanes = base; `hold` |
| A parameter driven by another parameter, with baseline and scale | REAPER parameter link, Live macros | macro drivers |
| Snapshot built off-thread, swapped by one pointer; UI reads published values | double buffering | `pgraph` swap, `out` atomics |

## 2. What goes, what stays

Removed or reduced, each only after its cross-check counted zero (section 3):

| Today | Replaced by | Task |
|---|---|---|
| `nbKnobs` 25 ms check, `nbVals`, `nbDiff`, `nbParams`, `NBP.vals/busy/again`, `pwKnobGate`, `PWKN` | `veSet` -> `pv` | VE4 |
| `slfCheck`, `slfSig`, the `nbAutoList` wrapper that fakes lanes for modulated knobs (64830), `slfRaw` | `pgraph` sources and routes | VE9 |
| `nbAutoList` / `nbAutoSync` signature by `JSON.stringify(S.pauto)` | `pgraph` built when lanes are edited (`MLF.ver`-style counter) | VE9 |
| `paApply` and its wrappers (PW 4b 52723, CULPA 57778), `pwauMap/pwauPaint/pwauFlush`, `PWAU` mask | engine plays lanes; painter shows the report | VE9 |
| `modTick` writing the song, `R0.b`/`r.last`, `MOD.touched`; `mlTick`, `MLF.base`; `macApply` | graph + `px` | VE9 |
| `pmScan`'s value loop, `PALAST` as a change detector | `veSet` events | VE5 |
| `aqoUser`, `AQO.g`, `PASESS` 350 ms, `AAPT`, the `TL.ptr`/`tlPush` guess | gestures | VE5 |
| `mglPaintAuto`, `pcaPaint`, `culKnobRow`, `pwauPaint`, `ctlPaintId`'s document scan, `paintSel` | `vePaint` + element index | VE2 |
| `paintCtl` wrappers for feedback (40861, 41475, 41623), `changed` wrappers `p1All` 60 ms (41046), `mcSoon` (41474), `lpSoon` (41622), `ctlFbQ`'s own 33 ms timer | controller tick | VE6 |
| Engine: `parQ`/`parM`/`try_lock`, `Processor::set(JValue)` on the audio thread for single numbers, `AutoSet` | `ParamTable`, `setNum`, `ModGraph` | VE3, VE7 |

Kept: `paEnum` (it becomes the registry's builder, run on structure change only), `ctl()`, `paintCtl` (the painter calls it), `changed()` and all its wrappers (now for edits), `syncGraph`, `tlBake`, `mlMerged`, `slfVal` (moved into the graph unchanged), the `live` queue.

Song format (R0: old songs need not open, a song saved by the current version must): unchanged except (a) modulator and macro routes drop `b`/`last`; (b) values saved are bases. On load, a route that still has `b` sets its target to `b` once. Re-save the release gate's test songs in VE9. MIDI maps move from CT ids to pids in VE6: maps are settings, not songs; convert once with `ct2pa` at load and keep the old id beside it for one version.

## 3. Risks and safe staging

| Risk | Guard |
|---|---|
| A `changed` wrapper needed during a drag (a display that followed the knob live) | VE1 lists the 45 wrappers with "edit / value / web only"; value ones move to `VE_HOOKS.onValue`. Switch `UI.veGest=false` restores the full chain. Visible change accepted by design: Map and glass refresh on release |
| New and old value paths disagree | every stage keeps the old path as a slow cross-check: VE4 keeps `nbKnobs` every 200 ms and counts values it would still have sent (`veStat().miss`); zero for a week of use before deletion |
| Two audio threads (H26) and the table | mailbox with per-node counters, each thread touches only its nodes (the `cbOwns` rule, unchanged); `native/tests/ring_stress.cpp`-style stress test with ThreadSanitizer in VE3 |
| Sound differs | VE3 and VE7 must keep `nb_params_check.py`, `nb_auto_check.py`, `nb_slf_check.py` passing unchanged, plus a new `ve_same_check.py` (VE0): the Fractals song rendered through old and new paths must null. (The brief names `tools/native-lab/fs_fractals_same_check.py`; it is not in this checkout, so VE0 finds or writes it.) |
| Clicks when the graph is swapped during play | source state carried over by id; targets ramp over one quantum |
| Engine and page out of step after a structure change | `gen` on every message; unknown `h` or stale `gen` is dropped and counted; the engine answers the `pmap` with what it could not resolve, the page then sends the project (today's rule) |
| Ring costs frames | paint-only property, 30/s cap, only indexed visible elements, `frame_budget.py --ab` in VE10; `cpu_rules_check.py` must not grow (VE removes more timers than it adds) |
| 19 lanes in one file | VE gets its own lane row and prefix `ve`/`VE_HOOKS` in CLAUDE.md (the owner or the scheduling chat adds it); every task is an appended block with `tools/edits/ve<N>/` script, wrappers only, a `UI.ve*` switch default off, then on in a later small release |
| Native build cadence | builds start on shell or engine merges: VE3 (engine + shell channel), VE7+VE8 (one build), VE11, VE12. Every page task must work against the older engine too: it asks `status.protocol`/version and falls back to the old path |
| Old shell with a new page | same fallback: no `al:native-pv` channel = old `params` path |
| Controller lanes (P1, PBR, MC) own the feedback code | VE6 only moves the trigger, their painters stay theirs; their timers are removed by an edit that names each one in the log |

Order of switching on: VE1 gestures (page only, biggest win, lowest risk), then the painter, then the engine path, then modulation. Each has its own switch so a problem is found in one try.

## 4. Task split

Each task: one cloud thread, one to two hours, merges alone, switch off by default until verified. Models: Fable only where a wrong design decision is expensive (three tasks), Opus for engineering, Sonnet for mechanical work.

| Id | Title | Goal | Files and functions | Acceptance | Native build | Size | Model |
|---|---|---|---|---|---|---|---|
| VE0 | Harness and counters | Tools that prove old = new before anything changes | `tools/native-lab/ve_same_check.py` (Fractals through `params`/`auto`, later through `pv`/`pgraph`, must null), `ve_latency_probe.py` (knob to sound, ms), page `veStat()` stub; locate or write `fs_fractals_same_check.py` | both scripts run in CI on the current engine and print a baseline | no | S | Sonnet |
| VE1 | Registry, gestures, value vs edit (page) | `VE.reg` on PAREG's objects, `ct -> pid` index via a `ctl()` wrapper, `veSet/veTouch/veOn(event)`, wrapped setters (CT and `paEnum` entries), outermost `changed` wrapper that holds edits during a gesture; CC gesture timeout; instrument knobs registered without opening the panel (close the `PACT` gap, or document why not) | index.html new block `task VE1`; hooks at 7920, 7944-7952, 40837, 41432 by wrapping only | dragging a knob at Heavy: `changed` runs once per drag (counter), undo is one step, sound and screen as before; `UI.veGest=false` = old behaviour; lint, smoke, `cpu_rules_check.py` | no | M | **Fable** |
| VE2 | One paint pass | Element index per pid; `vePaint` in the frame batch; the five scanning painters call it | new block; replaces bodies of `mglPaintAuto`, `pcaPaint`, `culKnobRow`, `pwauPaint`, `ctlPaintId` by wrapping | automation playing at Heavy: 0 `querySelectorAll('[data-c]')` per frame (counter), paint cost at or below today's `pcaPaint`; `frame_budget.py --ab` | no | M | Opus |
| VE3 | Engine parameter table and `pv` | `ParamTable`, `pmap`/`pv`/`ph`, `Processor::setNum(idx,v)` with the pointer resolved at load, per-node counters, one-quantum ramp for device numbers where the device has no smoothing of its own; shell channel `al:native-pv`; `params` still works | native/engine/engine_main.cpp (beside 790-845, 1571), core/device.h, core/params.h; desktop/preload.js, desktop/native-engine.js; `native/tests/pv_stress.cpp`; `tools/native-lab/nb_pv_check.py` | old checks pass unchanged; `pv` renders null against `params`; TSan stress clean; no lock or allocation on audio threads for values (review + counter) | **yes** | M-L | **Fable** |
| VE4 | Page sends values by handle | handle map from the scene skeleton (the logic of `nbAutoList`/`nbVals` once per structure), `veSet -> pv` coalesced per frame, mute/solo/VCA re-send; `nbKnobs` demoted to a 200 ms counted cross-check | index.html block `task VE4`; wraps `nbSend` (pmap) and `nbKnobs` | `ve_latency_probe` shows the target of 1.9; `veStat().miss===0` over the gate's songs; engine older than VE3 = old path | no (needs VE3's build out) | M | Opus |
| VE5 | Recording, override and learn from events | `paRec`, Touch/Latch, `aqoOverride`, `macLearn`, `macFollow`, MIDI learn subscribe to `veSet`/`veTouch`; `pmScan` value loop becomes a cross-check | block `task VE5`; wraps `pmScan`, `tlTick`, `aqoUser` | Touch releases exactly at pointer up and at Push encoder release; no false "automation off" when clicking elsewhere within 1.5 s; cross-check zero | no | M | Opus |
| VE6 | One controller tick, maps on pids | one 30/s tick (stops when idle) feeds `ctlFbQ`, Push (`p1All`, knob row), Mackie, Launchpad; maps stored by pid; encoder and fader touch call `veTouch` | block `task VE6`; wraps at 40861, 41046, 41474-41475, 41622-41623; coordinate with the Push and Mackie lanes | timers counted by `cpu_rules_check.py` go down; feedback latency at most 33 ms; a mapped knob survives closing and opening the device panel | no | M | Opus |
| VE7 | Engine modulation graph | `ModGraph` (lanes, sources LFO/Random/Steps/external, macros as drivers, `hold`), the value law of 1.2, state carry-over, export uses it; old `auto` converted on the command thread | engine_main.cpp 1611-1790 (`AutoSet`, `autoValue`, `slfVal`, `slfSum`, `applyAutoSet`, bounce 2055-2067); `nb_graph_check.py` | `nb_auto_check.py` and `nb_slf_check.py` unchanged and passing; base + offset proven: modulated knob moved by `pv` keeps its modulation; a macro lane drives two targets sample-equal to a direct lane | **yes** (with VE8) | L | **Fable** |
| VE8 | Engine reports the values | `"pv"` on the meter line at 30/s, changed-only, slot-time aligned for render-ahead nodes, `pvsub` | engine_main.cpp meter loop (1358-1440), `TbSlot`; page-nb.js `nbMIn` hands `pv` to `VE` | 200 modulated knobs: line growth under 3 KB, meter loop time unchanged within noise; reported value equals the applied value in the lab check | **yes** (same build as VE7) | M | Opus |
| VE9 | Page moves modulators, macros and lanes onto the graph | builds `pgraph` from `S.pauto`, `mlMerged`, `t.mods`, `t.macro`; Envelope/Sidechain/Pressure/Vector Map send `px`; `modTick`, `mlTick`, `macApply`, `paApply` stop writing the song while 421Thalamus is on; routes drop `b`/`last` (+ the one-line load rule); gate songs re-saved | block `task VE9`; wraps `modTick` 17956, `mlTick` 64757, `macApply` 13601, `paApply`, `nbAutoSync`, `slfCheck` | a song saved while modulators run reopens with the same bases; `ve_same_check` nulls for lanes and LFO/Random/Steps; knob base no longer drifts; switch `UI.veMod=false` = old | no (needs VE7/8 build out) | L | Opus |
| VE10 | The ring | ring/bar for reported values on every control kind, driven dot for macro targets, colours from the modulator; Lightest and Live rules | block `task VE10`; a `paintCtl` wrapper + CSS; hooks for lanes I (device frame) and E (displays) | `frame_budget.py --ab` at Heavy with 50 modulated knobs: no measurable frame loss; `layer_census.py` unchanged; nothing painted when stopped and idle | no | M | Opus |
| VE11 | Native Envelope, Sidechain and Pressure sources | port the three formulas into the graph (per quantum), page stops sending their `px` | engine_main.cpp graph sources, `native/engine/follow.h` if useful; `nb_modsrc_check.py` against the page formulas | envelope attack lands within one quantum of the note; sidechain duck measured against the page's curve within tolerance | **yes** | M | Opus |
| VE12 | VST3 parameters and plug-in gestures | `vst3` handles through the host's `inChanges`; `performEdit`/`beginEdit`/`endEdit` come back as events; lanes and modulators on VST3 parameters | native/host/vst3_format.cpp (64-65, 240, 412), plug/vst3_nodes.cpp, page-nb.js | automating and modulating a VST3 parameter works while playing; moving the plug-in's own knob records in Touch | **yes** | M | Opus |
| VE13 | Web adapter, deletion pass, docs | `veWeb` + `veBases()` at the six serialisation sites; delete everything in section 2 whose counter stayed zero; update docs/native-state-protocol.md, cpu-rules (a "values" row: join VE), CLAUDE.md lane row text for the owner | edit scripts per deleted block; docs | browser preview works with gestures and painter; file shrinks; all gate checks pass; counters removed | no | M | Sonnet (Opus review of the delete list) |

Dependencies and parallel work:

```
VE0 ─┐
VE1 ─┼─> VE2 ─────────────┐
     ├─> VE5              ├─> VE10
     ├─> VE6              │
VE3 ─┴─> VE4 ─┐           │
VE3 ───> VE7 ─┼─> VE9 ────┴─> VE11, VE12 (parallel) ─> VE13
         VE8 ─┘
```

- Wave 1 (parallel): VE0, VE1, VE3.
- Wave 2 (parallel): VE2, VE4, VE5, VE6 on the page; VE7 and VE8 in the engine.
- Wave 3: VE9 and VE10 (parallel). Wave 4: VE11, VE12 (parallel). Last: VE13.

First visible gain for Ilja: after VE1 (drags and Push knobs stop running the whole edit chain) and VE4 (knob to sound in a few ms). The ring arrives with VE10.

## Sources

- CLAP headers (located, not readable from here): https://sources.debian.org/src/lsp-plugins/1.2.5-1/modules/lsp-3rd-party/include/clap/events.h and .../clap/ext/params.h
- Ableton, "Automation vs Modulation" (read): https://help.ableton.com/hc/en-us/articles/209070629-Automation-Vs-Modulation ; Live manual, Clip Envelopes: https://www.ableton.com/en/live-manual/12/clip-envelopes/
- VST3, JUCE, Bitwig, REAPER and real-time audio practice: from my own knowledge, not re-read today.
- The repo: docs/perf/connections-audit.md, docs/perf/cpu-rules.md, docs/native-state-protocol.md, native/engine/engine_main.cpp, index.html (line numbers as of 071cdf8).

## Addendum (lead, 14 Dec 06:30): Ilja's plan to go fully native C++ later

Ilja (14 Dec 05:14): Fortuan will probably move to a fully native C++ app eventually, should work like other native DAWs, and must carry no risk for live music. This design already points that way, and every VE task keeps it so:
- The engine-side pieces (parameter table with handles, `ModGraph`, timed `pv` values, gestures, the value report) are the part that survives a native rewrite. Put logic there, not in the page, whenever both are possible.
- Keep the page-side registry thin: ids, handles, base values, gestures, the painter. No new page-only sound logic (no new page modulators); the web engine stays a preview.
- Message formats (`pmap`, `pv`, `ph`, `pgraph`, `px`, `pvsub`) are written as a stable, documented protocol (docs/native-state-protocol.md) so a native UI can speak the same protocol later instead of the page.
- Live safety: every engine task keeps the audio thread free of locks, allocation and JSON; switches default off until the cross-check counts zero and the sound check passes; never ship two engine changes in one native build.
- Song-format note (rule R0): the one load-time line that turns a route's saved `b` into the base is kept, because R0 requires songs saved by the current version to reopen with everything.

## VE0 status (14 Dec 2026, built)

- Page block `task VE0` (tools/edits/ve0/ve0_edit.py + ve0_block.js, end of the main block): counters for `changed` (and struct), `nbKnobs`, `nbParams`, `nbSend`, `pmScan`, `paApply`, `mglPaintAuto`, `pcaPaint` (+ the controls `pcaPaint` looked at and repainted). Switch `UI.ve===true` (default off; `VE_HOOKS.enable()` in a console or a test). Off = one property read per wrapped call.
- Contract with the other VE tasks: `window.VE_HOOKS.stat` is an array of provider functions returning objects of counters, `VE_HOOKS.resets` an array of reset functions, `window.veStat(reset)` merges all providers (VE0's is under `ve0`). `VE_HOOKS.cross(name, ok, info)` counts one comparison of the old path against the new one (`{n, bad, last}` under `ve0.x[name]`); `VE_HOOKS.count(name, n)` adds to a counter. Nobody else declares a top-level `veStat`.
- `tools/native-lab/ve_same_check.py` replaces the missing `fs_fractals_same_check.py`: the Fractals demo as the page exports it (`ve_page.py`; audio-clip tracks left out), a track's volume, pan and the master gain set through three paths (value written in the project = the reference, an `auto` lane given with the export, a live `params` command before the export). Baseline: `auto` nulls exactly; `params` does not reach an export (they act on the playing graph). VE3 adds the `pv` rows and VE7 the `pgraph` rows; both must show `worst <= 1e-6`.
- `tools/native-lab/ve_latency_probe.py`: command to value in the sound on a playing song, engine side, per target (about 2.6 ms, one quantum, on the cloud's null device). The page's own wait (the 25 ms `nbKnobs` check, up to 200 ms for sources it cannot see) comes on top today; VE4 removes it.
- Both run in `ci_local.sh`; they fail only for harness faults, never for the old paths' differences.

## VE5 status (14 Dec 2026, built)

- Block `task VE5` (tools/edits/ve5/), switch `UI.veEvt` (on by default since VE4, v1.439). Recording, Touch/Latch, automation override, macro learn/follow, the "last moved" stamps and MIDI learn's wheel target follow VE1's set/touch events; `pmScan`'s value loop is a counted cross-check (`veStat().ve5.miss`) that keeps the old work only for writers that go round the registry. Notes: docs/perf/value-engine-ve5.md.

## VE2 status (14 Dec 2026, built)

- Block `task VE2` (tools/edits/ve2/), **on by default**, `UI.vePaint=false` = emergency fallback. One element index (one MutationObserver) replaces the page searches of `mglPaintAuto`, `pcaPaint`, `culKnobRow`, `pwauPaint`, `ctlPaintId` and the group-volume repaint `tgVolPaint`: 48 searches a frame -> 0 at Heavy with automation playing. Cross-check `ve2.index` once a second. No dirty walk until every writer goes through the registry (VE5/VE9); see docs/perf/value-engine-ve2.md.

## VE7 status (14 Dec 2026, built, alengine 1.45)

- `native/engine/core/mod_graph.h` (`ModGraph`: targets, sources, routes, controls, the value law's numbers) and block 'task VE7' in `engine_main.cpp`. `Eng::AutoSet` is `ModGraph`; `auto` is converted into one on the command thread (each lane a target, each of its `mods` a source of its own) and plays bit for bit as before.
- Messages `pgraph` and `px`, `control` handles in `pmap`, `bounce` with `pmap`/`pgen`/`pv`/`pgraph`: docs/native-state-protocol.md section 14. One change to the table of 1.3: the graph travels as one JSON object in the string `"g"` (engine commands are flat), and a source's track is `"node"` (`"n"` is a Steps source's step count).
- Decisions taken without Ilja (he asked for no questions; each is the recommended option of this design): a held, driven target follows the hand (the driver takes over again on release); a base from the hand counts only when it arrived after the lane last ruled; `"idle":1` lets sources run while the song stands, off unless the editor asks (so the old `auto` path never doubles the page's own stopped modulation); an export never copies the playing table's values (they come with the export or from the scene); the device's thread now takes a new graph at the top of every callback, also while stopped (before, the playback path rendered its first slots after Play with the old set).
- Page: block `task VE7` (tools/edits/ve7/ve7_edit.py), `VE_HOOKS.pg`, switch `UI.vePg` on by default (false = emergency way back to `auto`), counters in `veStat().ve7`. Nothing calls it until VE9. Shell: `pgraph` in COMMANDS, `px` on `al:native-pv`, the three export texts.
- Checks: `tools/native-lab/nb_graph_check.py` (42 checks, in ci_local), `ve_same_check.py` rows `pv` and `pgraph` (given with the export) assert worst <= 1e-6 and measure 0.
- For VE8: `mgOut()` is the one place every graph value passes; `Ent::out` holds the value, `Ent::tgt` marks the handles to report. For VE9: send `b` with every target; pass `VE_HOOKS.pg.bounce(...)`'s three texts to `nativeEngine.bounce`; `VE_HOOKS.pg.set` after every `pmap`. For VE11: a new source type beside `EXT` in `ModGraph::Src`, evaluated in `applyAutoSet`'s source pass on the thread of its own track.

## VE8 status (14 Dec 2026, built, alengine 1.46)

- Engine: `"pv":[G,h,q,...]` + `"pvf"` on the meter line every second period (30/s), changed only (2/4095), targets of the graph only, after `{"cmd":"pvsub","on":true}` (off by default). Render-ahead values are reported when their slot plays: a ring of eight 64-bit atomic cells per handle in `ParamTable::Ent` (`outAt`, `outNow`, `sounding`), the slot tag set by the thread that renders ahead (`mgTag` in `mgOut`). The meter thread holds the table by a hazard pointer (`pvMtUse`). Protocol: docs/native-state-protocol.md section 15.
- Page: block `task VE8` (tools/edits/ve8/), the `nbMIn` wrapper hands the report to `VE_HOOKS.rep` (get, all, frame, sub, ask, stat); it asks `pvsub` with `all` after every answered `pmap`. **On by default**; `UI.vePvr=false` turns the engine's report off. Nothing on the page writes the song from it; VE10 (ring), VE6's tick and VE9 subscribe.
- Measured (nb_pvreport_check, 21 checks): 200 modulated knobs add 1.7 KB to a line (limit 3 KB), about 30 reports a second, meter loop time unchanged within noise (about 120 µs a line with and without), a lane 40 ms ahead reported within 0.0033 of the sounding value. pv_stress part 3 is clean under ThreadSanitizer.
- Decisions taken without Ilja (asleep, recommended options): the report is opt-in per editor (`pvsub`), so an older page and the lab get no bigger lines; only graph targets are reported (a plain knob's value is the editor's own); a bucket of `ceil(slots ahead / 6)` slots per cell (a value is never shown before it sounds, at most one bucket late); `pvf` added so a native interface can place the values in time.

## VE4 status (14 Dec 2026, built)

- Block `task VE4` (tools/edits/ve4/), **on by default**, `UI.veNb=false` = emergency fallback (also an engine older than 1.42, an old shell, the album player). After every project send one `pmap` gives a handle to every volume, pan, send, the master and every number knob of every effect and instrument (from the values that send just sent, so every lane's scene wrapper is in it); every knob send (changed(), VE1's held values, program sets with no changed(): modulators, macros) runs once per task and sends what changed as `pv`, no round trip. Text and on/off settings and keys an effect did not have at the send still go as `params`. The 25 ms knob check is the 200 ms counted cross-check (`veStat().ve4.miss`, also the once-a-second project check). VE1's gestures go as `ph`. Same task: VE1 (`UI.veGest`) and VE5 (`UI.veEvt`) on by default. Notes: docs/perf/value-engine-ve4.md.
