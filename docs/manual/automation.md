# Automation: a plain-language guide

**Automation** records and replays movement over time across your song — slowly opening a synth filter into a drop, riding a vocal fader up in the chorus, throwing a delay send on one snare hit, or looping a rhythmic volume pump across a clip.

Fortuan gives you two complementary ways to automate:
- **Track parameter lanes (`p:`):** song-long curves attached to **any** track volume, pan, send, Master volume, built-in instrument or effect knob, **[VST3 plug-in](vst3.md)** control, or **[Macro](macros.md)**.
- **Clip envelopes (`Volume`, `Pan`, `Filter cutoff`, `Resonance`, plus any track knob):** movable, non-destructive **envelope blocks** that live inside clips, travel or copy with your arrangement, layer cleanly on top of each other, and can even loop independently.

*(Want continuous hands-free movement like an LFO or envelope follower without drawing timeline points? Use **[Modulators](modulators.md)**. Want one performance dial or XY pad to sweep many parameters across tracks together? Use **[Macros](macros.md)**.)*

(Source of every control, shortcut, recording mode, segment shape, layer rule, editor tool, and 421Thalamus / DAWproject detail below: `paEnum`, `paApply`, `paRec`, `aqo*`, `pnpStart`, `dsAutoOver`, `aapOpen`/`aapCands`, `UV_AKEYS`, `autoAllToggle`, `lfAu*`, `nbAutoList`, `task FT-F32f`, `task ASM`/`ASM3`/`ASM20`, `task TLA`, `task EVM`, `task EVS`, `mlEnvUI`, `odkLoopMenu`, and `docs/envelope-layers.md` in `index.html`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Open an automation lane.** Click the **Automation lanes** button on any track header (or click **`Lanes`** above the track list to open lanes across the whole song), then click the yellow **`＋`** button at the top right of the track's lanes and pick any control — or search by name.
2. **Draw or record movement.**
   - **Draw:** click empty space on a parameter lane to drop a dot, or **click-and-drag** to paint a smooth freehand curve.
   - **Record live:** turn on the red **`Write`** button (or the pencil button on one track), press **Play**, and move any knob, fader, or **[Remote Controls](remote-controls.md)** dial.
3. **Sculpt the shape.** Drag the centre **diamond** between two dots to bend a line, **right-click** a line for instant shapes (**Hold**, **S-curve**, **Stairs**, **Sine wave**, **Pulse**), or click the lane's **pencil icon** to open the **Automation editor** for waves, arches, reversing, flipping, and simplifying.
4. **Stay tidy.** Click a lane's **power button** to bypass it without losing your points, or close the track's lanes — active curves remain visible as thin coloured hairlines over your clips and automatically step aside when you hover over a clip.

## Track parameter lanes vs Clip envelopes
| Feature | Track parameter lanes | Clip envelopes |
|---|---|---|
| **Where it lives** | Runs continuously across the song timeline (from beat 0) | Lives inside clips as movable, stackable **envelope blocks** |
| **What it controls** | Almost any parameter: Volume, Pan, Sends, Master, synth & effect knobs, VST3 controls, Macros | Built-in **Volume**, **Pan**, **Filter cutoff**, **Resonance**, plus any track knob you add (`e:`) |
| **Best for** | Long filter sweeps, mix rides, transitions, Master fades, cross-section builds | Reusable rhythmic shapes, per-clip ducking, stuttering chops, looping patterns that move with clips |
| **Layering & copying** | Select dots (`Shift`-drag or `⌘C`/`⌘V`) | Drag the block's coloured top bar anywhere (`Alt`-drag copies, overlaps hide lower blocks non-destructively) |

## Opening, adding, and viewing automation lanes
- **Per-track Automation lanes button:** click the curve-with-dots button in a track's header to open or fold its lanes (a small number badge shows how many lanes are open or already have drawn points). **Right-click** it for a quick menu of all clip envelopes, existing parameter lanes, and **Clear automation on this track…**.
- **Global `Lanes` button (`Show automation lanes`):**
  - **Left-click** opens automation lanes across every track (opening any clip envelopes with points, or an empty **`＋`** row on tracks without lanes yet). Click again to restore your previous layout.
  - **Right-click** hides every open lane in the song; right-click again to bring them all back.
- **Smart `＋` Add automation picker:** click **`＋`** at the top right of a track's lanes to search every automatable control on that track.
  - At the top, **Suggested** highlights up to **8** smart picks — prioritizing lanes with hidden points, knobs you moved recently, controls you automate often, **[Macros](macros.md)**, and common targets like Volume, Pan, Cutoff, Resonance, Mix, and Sends.
  - Below that, every control is grouped by device (**Track**, instrument, each effect, **Clip envelopes**).
  - Hold **`Shift`** while clicking items (or pressing **`Enter`**) to open several lanes at once without closing the picker.
- **Custom lane colours & lane height:**
  - Every automation lane gets its own distinct colour saved with the song. Click a lane's colour dot in its header to pick any custom colour.
  - Drag the bottom resize handle on any lane header to make all automation lanes taller or shorter together.
- **Folded automation over clips (hover step-aside):** when a track's lanes are closed, active automation curves appear as thin coloured hairlines across the clips so you can still see where sweeps happen. Move your pointer over a clip and the hairlines step aside automatically so your MIDI notes and audio waveforms stay completely clear.
- **Overview strip under the Map:** whenever your song has active automation, a compact scrolling automation overview strip appears automatically below the top Map view so you can watch all active lanes scroll past the playhead together.

## Recording automation live (Write, Touch, Latch)
Turn on automation recording whenever you want to perform knob or fader moves straight onto the timeline (it works both while playing and while stopped at the playhead).

### Arming tracks
- **Global `Write` button** (above the track headers): when lit red, moving **any** control in the DAW creates (or updates) its automation lane on its track automatically.
- **Per-track Write pencil button** (in each track header, or beside **`＋`** on its lanes): lets you arm specific tracks.
  - **Important rule:** if **one or more tracks** have their per-track Write pencil armed, **only those armed tracks** record automation. If **no** track has its individual pencil armed, the global **`Write`** button records on any track.

### Choosing a recording mode (right-click `Write`)
Right-click the global **`Write`** button to switch how Fortuan behaves while playback is running:
- **Write** *(default, no badge)* — writes points while you actively move a control; as soon as you stop moving it, the existing curve takes over again.
- **Touch** *(red **`T`** badge)* — punches in cleanly the moment you touch or move a control (mouse button held, **Push 1** touch-sensitive knob touched, or **[MIDI-learned](midi-learn.md)** knob turning within the last `0.4 s`), writes as long as you hold it, and **glides smoothly back** to the previous curve when you let go.
  - Choose the **Glide back after Touch** time in the same right-click menu: **`Off (jump back)`**, **`100 ms`**, **`250 ms`** *(default)*, **`500 ms`**, or **`1 second`**.
- **Latch** *(red **`L`** badge)* — punches in on your first move and keeps writing your last value continuously until you stop playback.

### Automatic clean-up & Automation Override
- **Auto-simplify recordings:** about `0.7 s` after you finish a recorded knob pass, Fortuan automatically simplifies redundant dots into clean curves so lanes stay easy to edit (controlled by **Simplify recordings** and the **Simplify** amount inside the **Automation editor**).
- **Automation Override (live hands always win):** if you move an automated knob or fader by hand while **not** recording automation, Fortuan immediately switches that parameter's automation lane **off** (greyed out, points kept safely) so your live adjustment stays where you put it instead of fighting you on the next bar. Click the lane's **power button** whenever you want to turn the lane back on.

## Drawing and editing points on the lane
Every action below works directly on the arrangement lanes and records clean **Undo** steps:

| Action | How to do it |
|---|---|
| **Add a point** | **Left-click** empty space on a lane |
| **Freehand paint a curve** | **Left-click and drag** across empty space on a parameter lane (auto-simplified on release) |
| **Move a point** | **Drag** a dot (nudging less than `3 px` sideways keeps its exact timestamp so vertical tweaks never shift recorded timing onto the grid) |
| **Move freely (no grid snap)** | Hold **`⌘`** (Mac) or **`Ctrl`** (Windows) while dragging dots |
| **Delete a point immediately** | Plain **right-click** or **double-click** any dot |
| **Bend a segment into a curve** | Drag the **diamond handle** at the middle of a segment up or down |
| **Raise / lower a whole segment** | **`Alt`/`Option` + drag** vertically on the line between two dots |
| **Box-select multiple points** | **Right-drag** a box across dots (hold **`Ctrl`/`Alt`/`Shift`** while right-dragging across clips + lanes to select automation together with clips) |
| **Add / remove individual points** | **`Shift`-click** a dot on a parameter lane, or **`Shift`/`⌘`/`Ctrl`-right-click** a dot |
| **Copy selected points** | **`Shift` + drag** selected dots to drop a copy, or **`⌘C`/`Ctrl+C`** and **`⌘V`/`Ctrl+V`** to paste at the playhead |
| **Nudge or step-copy selection** | **`Left` / `Right` arrow** moves selected points one grid step (**`Shift` + arrows** copies them one grid step over) |
| **Delete selected points** | Press **`Delete`** or **`Backspace`** |

### Non-destructive Trim handle
Hover near the start (or middle) of any parameter lane or clip envelope to reveal a small vertical **trim pill** in the lane's colour:
- **Drag up or down** to shift the entire curve — or **only the currently selected dots** — higher or lower together.
- **`Shift` + drag** to **stretch or compress** the curve's depth around its middle (great for making a wild filter sweep gentler or twice as deep).
- **Non-destructive memory:** if you push a curve all the way flat against `100%` or `0%` and later drag the trim pill back, Fortuan remembers the original dot heights and restores your curve's exact shape (until you edit the dots directly).

### Segment shapes (right-click a line)
**Right-click the line between two dots** (or select several dots and right-click one of them) to shape those segments without drawing dozens of points. Hovering any option gives a **live preview** on the lane before you commit:
- **Curve** — straight or bent line (drag the middle diamond to bend).
- **Hold** — stays flat at the first dot and jumps cleanly at the next dot (stepped switches and instant drops).
- **S-curve** — smooth ease-in and ease-out transition (**Steeper** / **Softer**).
- **Stairs** — even staircase steps (**More steps** / **Fewer steps**).
- **Sine wave** — oscillating wave between the two dots (**More waves** / **Fewer waves**).
- **Pulse** — rhythmic square pulses (**More waves** / **Fewer waves**).
- **Open editor** — opens the **Automation editor** scoped directly to the exact selected dots, jumping the playhead to their start.

## Working with clip envelopes (movable blocks & layers)
Clip envelopes (**Volume**, **Pan**, **Filter cutoff**, **Resonance**, plus any track knob added as `e:`) are drawn inside **blocks** with a coloured title strip along their top edge.

### Moving, copying, and layering blocks
- **Select a block:** click its top name strip (**`Shift`/`⌘`-click** extra strips to select several blocks at once, even multiple blocks inside the same clip).
- **Move a block:** drag its top name strip left, right, or onto another track (its lane opens automatically on drop). Hold **`Shift`** to disable grid snap.
- **Copy a block:** **`Alt`/`Option`-drag** its top name strip to drop a copy anywhere.
- **Slide dots inside a block:** **`⌘`/`Ctrl`-drag** the top name strip to shift only the automation curve inside its existing block boundaries.
- **Non-destructive overlap:** dropping or growing one clip envelope over another puts it on top without erasing the curve underneath — slide the top block away and the hidden curve comes right back.

### Resizing a block's window
When a single clip envelope block is selected, small **handle tabs** appear at its left and right ends:
- **Drag an end tab** to shorten or extend the window. Dots outside a narrowed window stay safely hidden inside the layer and reappear if you drag the edge back out.
- **`Alt`/`Option`-drag** an end tab to **time-stretch** all the dots smoothly along with the edge.
- Hold **`Shift`** to resize freely without grid snap.

### Right-click menus & merging envelopes
- **Single clip envelope (right-click inside the block body, away from dots and lines):**
  - **Bypass** (grey out and skip playback without deleting), **Duplicate** (places a copy right after the block if there is room in the clip), **Delete**, **Open in Automation editor**, **Simplify**, **Reverse**, **Flip upside down**, and **Reset to flat**.
- **Selecting & merging multiple clip envelopes:**
  - Start a **right-drag box outside every envelope** (in empty space or a gap between blocks) — the box displays **`Envelopes`** and selects every whole envelope block it touches (starting inside an envelope displays **`Dots`** and selects dots instead).
  - Right-click any of the selected envelopes for **Merge into one envelope** (combines all selected blocks on each lane into one continuous curve sounding identical to before), **Bypass**, or **Delete**.

### Knob envelopes & independent loop lengths
- **Any track knob inside a clip (`e:`):** open a clip's **Envelopes** window (clip right-click › **Automation editor…** or the envelope editor) to attach a clip envelope to any knob or send on that track (click **`+`** or pick directly from the devices/mixer), and optionally set its own **loop length (`↻`)** shorter than the clip so a 1-bar curve cycles endlessly across an 8-bar clip.
- **Loop Dock envelopes:** right-click any loop in the **Loop Dock** › **Looping envelopes** to add **Volume**, **Pan**, **Filter cutoff**, or **Resonance** envelopes with their own independent repeat length (`1/2 bar`, `1 bar`, `2 bars`, etc.), completely decoupled from the loop's audio/MIDI length.

## The Automation editor (shapes, transforms & library)
Open the **Automation editor** from:
- the **pencil button** on any parameter lane header,
- the small **curve icon** in the top-right corner of a clip envelope block,
- right-clicking a clip › **Automation editor…**, or
- right-clicking a segment › **Open editor**.

While open, a soft blue **`Automation editor | N bars`** frame highlights the exact lane and range you are editing on the arrangement, and every slider previews live (closing without clicking **Apply to range** reverts cleanly).

### Range & interactive preview graph
- **Range pills:** choose **`Selected dots`** (when opened from selected segments), **`Clip`**, **`Selection`**, **`Whole lane`**, or **`N bars from playhead`** (`1` to `32` bars — blinks the playhead and follows it live if you move it).
- **Mini-graph:** works just like the main lane — click empty space to add a dot, drag dots, drag middle **diamonds** to bend segments, or **double-click** a dot to delete it. Hand-moved dots are remembered even while you tweak the sliders below.
- **Editor Undo / Redo:** dedicated Undo (`↩`) and Redo (`↪`) buttons in the editor's title bar let you step through edits before committing.

### Shape generator
Click any shape tile to fill the active range (click the **`Undo`** badge on an active tile to go back to your original curve, or **`↻`** on **Random steps** / **Smooth random** to roll a fresh pattern):
- **Standard shapes:** `Ramp up`, `Ramp down`, `Swell`, `Sine`, `Triangle`, `Square`, `Saw down`, `Random steps`, `Flat`, `Smooth random`.
- **Extra shapes (also in `Load`):** `Pump (sidechain duck)`, `Bounce`, `Pluck`, `Heartbeat`, `Ease in`, `Ease out`, `Stairs up`, `Stairs down`, `Gate 3:1`, `Rise and cut`.
- **Generator controls:**
  - **Length:** `1`, `2`, `3`, `4`, `8`, `16` bars or **Custom**.
  - **Cycles:** `1/4`, `1/2`, `1`, `2`, `4`, `8`, `16` per bar, or **Custom** (`0.5–32 /bar` or switched to **`Hz`** from `0.05–30 Hz`).
  - **Speed ramp (`-100` to `+100`):** `0` is even; positive values start fast and slow down, negative values start slow and speed up exponentially (classic speeding-up filter/gate risers).
  - **Curve (`-50` to `+50`):** appears on shapes where bend changes the feel (`Ramp up`, `Ramp down`, `Swell`, `Square`, `Steps`).

### Non-destructive shaping tools & shape library
Every tool below can be combined freely on top of existing automation or a generated shape:
- **Level:** **`Scale`** (`-100%` to `+100%`, expands or narrows depth around the middle) and **`Offset`** (`-100%` to `+100%`, shifts the whole range up or down).
- **Time:** **`Phase`** (`-180°` to `+180°`, slides and wraps the curve in time) and **`Warp`** (`-100%` to `+100%`, skews timing earlier or later).
- **Slope and arch:** **`Ramp`** (`-100%` to `+100%`, tilts the start vs end upwards or downwards) and the 2D **`Bend`** pad (drag up/down for arch height, left/right for where the peak sits; double-click to reset) with **`Width`** (`5%–100%`, focuses the arch around the peak).
- **Clean up:** **`Simplify`** (`0–100`, removes unneeded dots while preserving the curve) and **`Simplify recordings`** (toggles automatic clean-up after live automation recording).
- **Action buttons:** **`Reverse`** (flips left-to-right), **`Flip`** (turns upside down around the middle), **`Save`** (saves the current range into your personal library — up to **12** named shapes), **`Load`** (opens the searchable library of your Saved, Standard, and Extra shapes), **`Reset`** (restores everything to when you opened the editor), and **`Apply to range`** (commits the edit; when editing a repeated clip, toggle **`N repeats`** to update all linked copies together).

## 421Thalamus playback, offline export, and `.dawproject`
- **421Thalamus native playback & export:** track **Volume**, **Pan**, **Sends**, **Master volume**, built-in effect parameters, **Rack Output**, and built-in synth parameters are baked into smooth native curves and played directly inside **421Thalamus** during both live playback and offline **File › Export**.
- **VST3 & Track Macro lanes:** during live playback, **[VST3 plug-in](vst3.md)** and **[Track Macro](macros.md)** lanes run from the page (~33 ms steps). For sample-tight native curves that also render in offline export, automate built-in device parameters directly, use **[Rack](rack.md)** Macros, or see [VST3 plug-ins](vst3.md) for MIDI CC / audio-bounce tips.
- **`.dawproject` exchange:** standard DAWproject files only support straight and hold points, so when you export a `.dawproject`, Fortuan automatically samples every curved and shaped segment into fine linear steps (within `0.2%` of the knob's travel) so Bitwig, Studio One, and Cubase play the exact same sweep — while also saving your original dots and segment shapes in `fortuan/curves.json` so reopening the file in Fortuan brings every curve and shape back untouched.

## Quick starting recipes

### 1. Smooth arched filter build-up with an instant drop
1. On your synth or bus track, click its **Automation lanes** button, click **`＋`**, and pick your filter's **`Cutoff`** (it will likely already sit in **Suggested** if you just touched it).
2. Click the lane's **pencil icon** to open the **Automation editor**, place the playhead 4 bars before your drop, and set **Range** to **`4 bars from playhead`**.
3. Click **`Ramp up`**, then drag the 2D **`Bend`** pad slightly down and right so the filter stays dark for the first two bars and opens dramatically in the final bar.
4. Click **`Apply to range`**. Right-click the line segment right after the drop beat and pick **`Hold`** (or drag the drop dot straight back down) so the cutoff snaps cleanly back to its groove position on beat 1.

### 2. Live Touch-mode vocal or lead ride
1. **Right-click** the global **`Write`** button and choose **`Touch`**, with **Glide back after Touch** set to **`250 ms`**.
2. Click the **Write pencil** button on your vocal or lead track header so only that track records.
3. Press **Play** and ride the track's **Volume** fader up on quiet phrases and down on loud peaks. Whenever you release the mouse (or let go of a Push 1 knob), Fortuan glides smoothly back to your previous level over `250 ms` and automatically simplifies the dots `0.7 s` later.
4. To lift the entire recorded vocal ride by a couple of dB afterwards without redrawing a single point, hover near the start of the lane and drag the vertical **trim pill** slightly upward.

### 3. Reusable rhythmic clip-envelope pump & merge
1. On a pad or bass clip, right-click the clip › **Envelope: Volume** to open its clip envelope lane, then click the small **curve icon** in the top-right corner of the clip's envelope block (or the lane's **Automation editor…**).
2. Click **`Pump (sidechain duck)`**, set **Cycles** to **`4`** (`/bar` — once per quarter-note kick), and click **`Apply to range`**.
3. Hold **`Alt`/`Option`** and drag the envelope block's coloured top bar onto the next clip to copy the pump rhythm across your arrangement.
4. Want to turn four adjacent pumped bars into one continuous editable curve (for example, to add a slow fade-out across all four bars)? Start a **right-drag box** in the empty space beside the first block (it shows **`Envelopes`**), drag across all four blocks, right-click one of them, and choose **`Merge into one envelope`**.

## Troubleshooting
- **Moving a knob turned my automation lane grey and stopped it from playing:** that is **Automation Override** protecting your live tweak so the lane does not snap your knob back. Click the **power button** on that lane's header to turn playback back on (all of your points are still there).
- **Global `Write` is red, but moving a knob didn't record a lane:** check whether another track has its individual **Write pencil** armed in its header. Whenever any single track is individually armed, Fortuan records only on armed tracks — either arm this track too or turn off the other track's pencil.
- **Right-dragging a box selected whole clip envelopes instead of dots (or vice versa):** on clip-envelope lanes, **where the drag starts** decides the mode — start **inside** an envelope block to select **`Dots`**, or start **outside** (in empty lane space or a gap) to select whole **`Envelopes`**.
- **I can't see the dots or the trim handle on a lane:** dots, bend diamonds, and trim pills automatically fade away when you are zoomed far out or tracks are very short so the arrangement stays uncluttered. Zoom in horizontally or drag a lane header's bottom edge downward to make the lanes taller.
- **After a `Touch` glide-back, the curve updated slightly late visually:** the audio plays the glide immediately; in the current build, `tlGlide` skips one cache invalidation call after releasing a Touch pass, so nudging the scroll wheel or moving the pointer across the lane refreshes the drawn curve right away.
- **My `Knob` clip envelope (`e:`) overlapped a neighbour clip, and 421Thalamus only played the main clip's part:** clip-level knob envelopes (`e:`) currently export each clip's own visible dots to 421Thalamus without neighbour-clip spillovers; if a single curve needs to span smoothly across multiple clips, use a **Track parameter lane (`p:`)** or **Merge** the clip envelopes onto one clip.
