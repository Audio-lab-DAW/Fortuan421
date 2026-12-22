# Macros: a plain-language guide

**Track Macros (`🎛 Macros`)** let you build your own custom performance control board on any instrument, audio, group, or return track. Instead of jumping between tracks, effects, and the Mixer while playing or automating a build-up, you drop **Dials**, **Sliders**, **XY pads**, **Buttons**, and **Section labels** onto a neat grid and link each one to **as many parameters as you like anywhere in your song** — each with its own **`from` / `to`** range and **`⇅` Invert** switch.

Moving a Macro moves all of its linked controls together, and moving any linked control directly moves the Macro back in sync (**two-way follow**). Macros can also be automated on the timeline and driven by any **[Modulator](modulators.md)**.

*(Looking for 8-knob 1-to-1 shortcut pages inside a single device, parallel effect chains with 4 preset-saved macros, or automatic LFO/envelope movement? See [Remote Controls](remote-controls.md), [Rack](rack.md), and [Modulators](modulators.md). Looking for keyboard/editing action shortcuts? Those live under **Command Macros** in Workshop, separate from sound Macros.)*

(Source of every control, link rule, grid size, inspector option, and DAWproject export detail below: `MKIND`, `MCOL`, `MAC`, `macNew`, `macLearn`, `macFollow`, `macApply`, `macCtl`, `macDevHtml`, `macInsp`, `macWire`, `paEnum` `x:` entries, `task FT-F32h` `ftF32hFold`/`ftF32hExt`/`ftF32hImport`, and `task VRC` `[data-mdadd]` in `index.html`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Add a Macro device.** On any instrument, audio, group, or return track, open any device's **Modulators** panel (left-rail Modulators button), click **`＋`**, and choose **`🎛 Macros`**. Four dials (**`Macro 1`**–**`Macro 4`**) appear at the left of the Devices chain in **`✎ Design`** mode.
2. **Link a control anywhere in Fortuan.** Click the **chain-link icon** in the top-right corner of **`Macro 1`** (it pulses red). Now move **any knob, slider, or switch anywhere in your project** — on this track, another track, an effect, or the Mixer. Hold **`Shift`** while moving extra controls to link multiple targets to the same Macro, then click the **chain-link icon** again to finish.
3. **Set custom ranges in `✎ Design`.** Click **`Macro 1`** while **`✎ Design`** is active to open its inspector on the right: rename it, dial each target's **`from`** and **`to`** limits, flip **`⇅` Invert** for cross-fades, or click the palette buttons at the top to add **Horizontal sliders**, **Vertical sliders**, **XY pads**, **Buttons**, and **Section labels**.
4. **Click `Done` and perform.** Drag your dials, sliders, and XY pads live, automate them on the arrangement timeline (**`<Track> · Macro · <Name>`**), or point a **[Modulator](modulators.md)** at them.

## Choosing the right macro or control tool
Fortuan has four complementary ways to group and steer parameters:

| Tool | Where it lives | What one control moves | Best for |
|---|---|---|---|
| **Track Macros (`🎛 Macros`)** | Track device chain (instrument, audio, group, return) | **Multiple** parameters anywhere in the project (any track, effect, instrument, Mixer, Master), each with `from`/`to` & `Invert` | Custom live boards, cross-track builds/drops, XY pads, sliders, and on/off buttons |
| **[Rack](rack.md) Macros (`Macro 1–4`)** | Inside a parallel effect **Rack** | Multiple parameters across that Rack's parallel chains (saved inside Rack presets; exports natively in 421Thalamus) | Reusable multi-FX strips and parallel dry/wet chains you drop onto any track |
| **[Venom](venom.md) Macros (`Macro 1–4`)** | Inside the **Venom** synth | Routed via Venom's 16-slot Mod Matrix (auto-labelled by first target; saved in Venom presets) | Per-patch synth shaping inside Venom |
| **[Remote Controls](remote-controls.md)** | Left rail of any instrument, effect, or VST3 plug-in | **One** parameter of that same device (1-to-1, full range, same units, multi-page) | Compact 8-knob front panels for deep synths and VST3 plug-ins |

## Adding, collapsing, and removing the Macro device
- **Add `🎛 Macros`:** click **`＋`** inside any device's **Modulators** slot panel and choose **`🎛 Macros`** at the bottom of the menu (if you are using the legacy track Modulators column, click **`🎛 Macros`** in its header). Each track can hold one Macro device (it is not available on the **Master** track).
- **Starting layout:** opens with four `2 × 2` dials (**`Macro 1`** to **`Macro 4`**) set to `50%`, with **`✎ Design`** mode turned on so you can start building right away.
- **Collapse / Expand (`‹` / `›`):** click the chevron button at the top-left of the **`🎛 Macros`** header to fold the board into a narrow vertical **`Macros · N`** strip (also exits Design mode). Click anywhere on the collapsed strip to reopen it.
- **Remove (`✕`):** asks *"Remove the macro device? Its controls and mappings go. The parameters keep their current values."* Confirming deletes the board (supported by **Undo**) without resetting any of your linked knobs or faders.

## Linking parameters (Link mode)
Every Macro control except **Section labels** has a **chain-link button** in its top-right corner.

1. **Start linking:** click the **chain-link button** on the Macro tile you want to assign. It lights up and pulses red.
2. **Move any target control anywhere in Fortuan:** drag a synth knob, an effect slider, a Mixer fader/pan/send, a control on a **different track**, or even the **Master** volume.
   - **Continuous knobs & sliders** must move at least **7%** of their range before they are captured — this prevents tiny accidental nudges or already-playing automation lanes from hijacking your link.
   - **On/off switches** (2-state parameters) are captured immediately, and a Dial or Slider automatically transforms into an **ON / OFF** toggle tile to match.
   - The target parameter keeps its current sound; the Macro jumps straight to the matching position (`0%–100%` full range to start).
3. **Replace vs add extra targets:**
   - Moving another control while the link button is still red **replaces** the link you just made (handy if you grabbed the wrong knob).
   - **Hold `Shift`** while moving another control to **add it as an extra target** on the same Macro. Repeat with **`Shift`** for as many targets as you want.
4. **Stop linking:** click the glowing red **chain-link button** again.
5. **Target badge:** once a control has one or more links, a coloured count badge (`1`, `2`, `3`…) appears beside its name. Hover over the badge to see a list of every linked parameter.

### Two-way follow
Track Macros stay synced in **both directions**:
- Moving a **Macro** sweeps every linked target across its configured **`from` → `to`** range.
- Moving any **linked target directly** (for example dragging a filter Cutoff knob on a synth or a fader in the Mixer) moves its Macro back to match — and moves any other targets sharing that Macro along with it.

## Playing your Macro board (Normal mode)
Click **`Done`** in the header to leave Design mode and play your controls cleanly:
- **Dial:** drag up or down (`Shift`-drag for ~3.75× finer precision). Displays a `0–100` readout when the tile is at least 2 rows tall.
- **Horizontal slider:** click or drag left/right anywhere along the bar.
- **Vertical slider:** click or drag up/down anywhere along the bar.
- **XY pad:** click or drag anywhere inside the 2D pad (`X` left-to-right, `Y` bottom-to-top). Displays `X · Y` (e.g., `50 · 50`) when at least 2 rows tall.
- **Button:** click to flip between **`OFF`** (`0%`) and **`ON`** (`100%`).
- **Auto-converted ON / OFF Dial or Slider:** tap/click (less than `5 px` movement) or drag past `6 px` to flip between **`OFF`** and **`ON`**.
- **Quick reposition without entering Design:** drag any control by its **title strip** at the top of the tile to slide it to another free spot on the grid (supported by **Undo**).

## Designing your layout (`✎ Design`)
Click **`✎ Design`** in the **`🎛 Macros`** header to add controls, rearrange the grid, and edit exact ranges. The grid is always **6 rows tall** (three standard dials high) and grows smoothly to the right in `44 px` columns (showing 2 extra blank columns while designing).

### Control palette
While **`✎ Design`** is active, six buttons appear in the header to add new items into the first open spot on the grid (each adds an **Undo** step):

| Button | Control | Default size (`W × H`) | What it does |
|---|---|---|---|
| **`◔ Dial`** | Dial | `1 × 2` *(initial Macro 1–4 are `2 × 2`)* | Rotary performance knob (vertical drag, `Shift` fine) |
| **`▭ Horizontal`** | Horizontal slider | `3 × 1` | Horizontal bar fader (resize to `H ≥ 2` to show numeric readout) |
| **`▯ Vertical`** | Vertical slider | `1 × 3` | Vertical mixer-style fader |
| **`⊞ XY`** | XY pad | `3 × 3` | 2D performance pad with independent **`X`** and **`Y`** target assignments |
| **`⏺ Button`** | Button | `1 × 1` | Instant **`OFF`** / **`ON`** toggle (`0%` / `100%`) |
| **`T Section`** | Section label | `8 × 1` | Coloured horizontal heading bar for grouping controls visually (not linkable or automatable) |

### Moving and resizing tiles
- **Move:** drag any tile anywhere on the grid. Tiles automatically avoid colliding with neighbours and stay within rows `1–6`.
- **Resize:** drag the coloured triangle handle in a tile's **bottom-right corner** (`1–16` columns wide, `1–6` rows tall).
- Every move and resize records an **Undo** step.

### Control inspector (right-hand panel in Design mode)
Click any tile while **`✎ Design`** is on to highlight it and open its inspector beside the grid:
- **Name field:** type a custom label up to **32 characters** (updates the tile and its automation lane name).
- **Colour swatches:** click a colour swatch to tint the control's arc/bar/glow and badge.
- **`Delete`:** removes the control and its routes (supported by **Undo**; linked parameters stay at their current values).
- **Mapped targets list:** one row per linked parameter showing its full name plus:
  - **`X` / `Y` menu** *(XY pads only)* — chooses whether that target follows the pad's horizontal (**`X`**) or vertical (**`Y`**) axis.
  - **`from` slider (`0`–`1`)** — parameter position when the Macro is at `0%`.
  - **`to` slider (`0`–`1`)** — parameter position when the Macro is at `100%`. Adjusting either slider previews the live sound immediately.
  - **`⇅` (Invert)** — reverses direction so moving the Macro up moves this target down from `to` toward `from` (ideal for cross-fading wet/dry levels or opening a high-pass filter while closing a low-pass filter).
  - **`✕`** — unlinks that target (with **Undo**).

## Automation, Modulators, 421Thalamus, and DAWproject
- **Timeline automation:** every Macro control (except **Section labels**) appears in the parameter list as **`<Track> · Macro · <Name>`** (`0–100%`). You can draw points on its **[Automation](automation.md)** lane or record live Macro moves while automation recording is armed. Moving an automated Macro by hand automatically turns off (overrides) that lane so your live tweak stays put until you switch the lane's power button back on. *(On an **XY pad**, the automation lane drives the **`X`** axis.)*
- **Driving Macros with [Modulators](modulators.md):** click **`MAP`** on any LFO, Random, Steps, Envelope, Sidechain, Vector Map, or Pressure modulator — Macro tiles highlight with a dashed gold outline. Click any Macro tile to modulate it (and through it, every parameter linked to that Macro across any tracks!).
- **421Thalamus playback & offline export:** during live playback in **421Thalamus**, Track Macro automation lanes are played by the page (~33 ms steps) and sent to the engine in real time rather than baked into the native `2.7 ms` automation table. That is great for builds, filter sweeps, and mixer rides; if you need sample-tight `2.7 ms` modulation or offline native export of a curve, automate the target parameter directly — or put parallel effects inside a **[Rack](rack.md)** and automate its **Rack Macros**, which run and export natively in 421Thalamus.
- **Saving & `.dawproject` exchange:**
  - `.421` project files save every Macro board, tile layout, colour, name, route range, and automation lane automatically.
  - When you export a **`.dawproject`** file, Fortuan preserves your full Macro boards, links, and macro lanes inside `fortuan/macros.json` so reopening the file in Fortuan brings everything back intact. At the same time, for every target control that does not already have its own automation lane, Fortuan automatically **bakes** the Macro's automation curve (including `from`/`to` range, invert, and curve bends) onto that target so Bitwig, Studio One, and Cubase play the exact same movement.

## Quick starting recipes

### 1. One-knob build-up & drop sweep
1. Add **`🎛 Macros`** to your lead or bus track (or a dedicated control track).
2. Click the **chain-link icon** on **`Macro 1`**, sweep a **[Filter](filter.md)**'s **`Cutoff`** (high-pass mode), then **hold `Shift`** and move a **[Space reverb](space-reverb.md)**'s **`Mix`**, a **[Delay](echo-delay.md)**'s **`Feedback`**, and the track's **Volume** fader. Click the chain-link icon again to stop linking.
3. Click **`Macro 1`** in **`✎ Design`**, rename it **`Build`**, and set tight musical ranges:
   - `Filter · Cutoff`: **`from`** `0.00`, **`to`** `0.62` (gradually thins out the bass without vanishing)
   - `Space reverb · Mix`: **`from`** `0.10`, **`to`** `0.68`
   - `Delay · Feedback`: **`from`** `0.18`, **`to`** `0.78`
   - `Track · Volume`: **`from`** `0.72`, **`to`** `0.80`, **`⇅` Invert ON** (gently dips the level by a couple of dB at the peak so the drop hits harder)
4. Click **`Done`** and automate **`Build`** rising from `0%` to `100%` over the 4 bars before the drop, snapping back to `0%` on beat 1.

### 2. Live XY dub / psytrance performance pad
1. In **`✎ Design`**, click **`⊞ XY`** to drop a `3 × 3` XY pad onto the grid and rename it **`Dub Space`**.
2. Click its **chain-link icon**, move your synth's **`Cutoff`**, then **`Shift`**-move **[Drive](drive.md)**'s **`Drive`**, **[Timeless delay](timeless-delay.md)**'s **`Feedback`**, and **[Hall](hall.md)**'s **`Mix`**. Click the link icon to finish.
3. Click **`Dub Space`** in the inspector:
   - Leave `Cutoff` (`from: 0.15`, `to: 0.90`) and `Drive` (`from: 0.10`, `to: 0.55`) on **`X`**.
   - Switch `Feedback` (`from: 0.20`, `to: 0.88`) and `Hall Mix` (`from: 0.05`, `to: 0.70`) to **`Y`**.
4. Click **`Done`**. Dragging left/right opens brightness and grit; dragging up sends the riff swimming into dub echoes and hall wash.

### 3. Cross-track DJ / stem control strip
1. On a Group or instrument track, click **`✎ Design`**, remove unused dials if you like, and add **`T Section`** (rename **`MIX`**), three **`▯ Vertical`** sliders (**`Drums`**, **`Bass`**, **`Synths`**), and two **`⏺ Button`** tiles (**`Sub Cut`**, **`Wash`**).
2. Link each vertical slider to the **Volume** fader of its corresponding track or Group in the Mixer (set **`from`** `0.00`, **`to`** `0.80` so pushing all the way up lands cleanly at `0 dB` instead of `+6 dB`).
3. Link **`Sub Cut`** to a high-pass filter's bypass or cutoff on your Bass/Master chain, and **`Wash`** to a Return track's send level.
4. Click **`Done`** — you now have a compact one-screen performance mixer inside the Devices panel without opening the full Mixer window.

## Troubleshooting
- **Moving a knob while the link button is pulsing red didn't link it:** drag continuous knobs or sliders at least **7%** of their travel so Link mode knows it was a deliberate move and not a tiny bump or playing automation. To add a **second** target instead of replacing the first, **hold `Shift`** while moving the control.
- **The hint says "Click 🎯" but I only see a chain-link icon:** use the **chain-link icon** in the top-right corner of each Macro control. Click it once (it glows red), move any control anywhere in Fortuan, and click it again to stop linking. *(Pressing **`Esc`** does not exit Link mode — click the glowing red link button again.)*
- **Macro 1–4 start without coloured arcs, or the Design colour swatches look blank:** in the current build, the initial four dials and the Design colour picker read an internal meter table instead of the 8-colour macro palette. Adding a new control via **`◔ Dial`**, **`▭ Horizontal`**, **`▯ Vertical`**, **`⊞ XY`**, or **`⏺ Button`** gives it one of the 8 bright accent colours automatically.
- **[MIDI Learn](midi-learn.md) (`⌘L` / `Ctrl+L`) does not highlight Track Macro tiles:** hardware MIDI Learn binds directly to device knobs, Mixer faders, **[Remote Controls](remote-controls.md)** slots, and **[Rack](rack.md)** Macros rather than Track Macro tiles. Because Track Macros use **two-way follow**, MIDI-learning any linked target knob will still move your Track Macro and all of its other targets together.
- **During timeline playback, an automated Macro moves its linked knobs and sound, but the Macro dial graphic itself stays still:** the sound and every linked target knob follow the automation lane live; currently only manual drags, **[Modulators](modulators.md)**, and two-way target moves repaint the Macro tile's own dial/slider graphic in real time.
- **I can't find `🎛 Macros` on the Master track (or an empty track):** Track Macros are not supported on the **Master** track. On an empty audio, group, or return track with no devices yet, add any effect first so you can open its Modulators **`＋`** menu and pick **`🎛 Macros`**.
