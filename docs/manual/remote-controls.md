# Remote Controls: a plain-language guide

**Remote Controls** give every instrument, effect, and VST3 plug-in in Fortuan its own **8-knob shortcut panel** — inspired by Bitwig's Device Remote Controls. Instead of hunting through tabs or dozens of plug-in pages during a session, you pin the 8 controls you actually care about onto **Page 1**, build extra pages (`Page 2`, `Page 3`, …) for deeper sound shaping, and tweak them all in one place.

Each Remote Controls knob is a **direct window into the real device parameter**: it shows the exact same value and units, updates the original control live, shares the same **Undo** history, and sends any automation or modulation straight to the underlying parameter.

*(Looking to animate knobs automatically, build a custom cross-track control board with XY pads and sliders, host third-party plug-ins, or build parallel effect chains with multi-target Macros? See [Modulators](modulators.md), [Macros](macros.md), [VST3 plug-ins](vst3.md), and [Rack](rack.md).)*

(Source of every control, layout rule, page action, mapping rule, and integration below: `task VRC stage 2` — `RC`, `rcOn`, `rcEnsure`, `rcTarget`, `rcLabel`, `rcPanel`, `rcBtn`, `rcDev`, and the `ct2pa` wrapper — plus `task DFC` and `task VSP` in `index.html`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Open Remote Controls.** On any instrument, effect, or VST3 device on an instrument or audio track, click the **Remote Controls** button (the **4-knob icon**) on the device's **left rail**.
2. **See your 8 knobs.** The device's picture side turns into a clean 2 × 4 grid of **8 knobs** (with your full parameters still visible to the right so you can pick from them). On built-in devices, **Page 1** automatically starts with the device's first 8 controls; on VST3 plug-ins, slots start ready to map.
3. **Map any control of that device.** Click an empty **`＋`** slot (or **right-click** any existing knob and choose **`Map to another control…`**). Every mappable control on screen highlights with a dashed blue border — click any control on **that same device** to link it (press **`Esc`** to cancel).
4. **Add and name pages.** Click **`＋`** next to the page numbers to add another 8-knob page (`Page 2`, `Page 3`, …), and **right-click** any page number to **Rename page…** (for example `Live`, `Filter`, or `FX`) or **Remove page**.

## Remote Controls vs Macros vs Modulators
Fortuan gives you three ways to control parameters — pick whichever fits the job:

| Tool | Scope | What one knob moves | Best for |
|---|---|---|---|
| **Remote Controls** | Inside **one device** | **One** parameter of that device (1-to-1, full range, same units) | Putting the 8 controls you actually touch on a deep synth, effect, or VST3 plug-in right up front across named pages |
| **[Track Macros (`🎛 Macros`)](macros.md)** & **[Rack](rack.md) Macros** | Across **any tracks, mixer, or Rack chains** | **Multiple** parameters at once, each with its own `from`/`to` range and invert | One-knob builds/drops, cross-fading wet/dry effects, or custom XY pads and sliders |
| **[Modulators](modulators.md)** | Built into **every device** | Animates one or more parameters on the track automatically (`LFO`, `Random`, `Steps`, `Envelope`, `Sidechain`, `Vector Map`, `Pressure`) | Self-moving filters, rhythmic gates, human drift, and expressive aftertouch |

You can combine all three freely: for example, map a synth's **Cutoff** onto Remote Controls Page 1, modulate **Cutoff** with an **LFO**, and also tie it into a Track Macro.

## Opening, layout, and every control

### Left-rail button
- **Remote Controls button (4-knob icon):** sits in the device's **left rail** (`.vrchb`) alongside the plug-in window button (on VST3 devices) and the **Modulators** button.
- Click once to **Show Remote Controls** (the button lights up in your theme's accent colour); click again to **Hide Remote Controls** and bring back the device's normal visual display.
- Your pages and mappings are remembered while Remote Controls are closed and saved inside your `.421` project.
- **Where it appears:** on every instrument, effect, and VST3 plug-in placed on an **instrument or audio track** (effects on the **Master** chain do not currently show a Remote Controls button).

### Where the 8 knobs sit
- On standard devices, opening Remote Controls replaces the device's **picture / visual display** on the left with the 8-knob panel while leaving the device's normal parameter column open on the right — making it effortless to see and click controls while mapping, and letting you collapse the right parameter column afterwards if you only want the 8 knobs on screen.
- On special wide-canvas devices (**Pro EQ** and **Grid**), the 8-knob panel sits right beside the display so the EQ graph or modular canvas stays visible.

### Header and page tabs
- **Page title (top-left):** shows the name of the current page (starts as `Page 1`).
- **Page tabs (`1`, `2`, `3` …):** click any number to switch to that page of 8 knobs. Switching pages automatically cancels map mode if it was active.
- **`＋` (Add a page of 8 knobs):** appends a new blank page (`Page 2`, `Page 3`, …) of 8 free slots and switches to it immediately. Supported by **Undo**.
- **Right-click any page tab:**
  - **`Rename page…`** — switches to that page and turns the page title in the header into an editable box (up to **24 characters**). Press **`Enter`** (or click outside) to save, or press **`Esc`** to cancel without changing the name.
  - **`Remove page`** *(shown whenever the device has 2 or more pages)* — deletes that page (with **Undo**). Deleting a page never changes or resets any parameter's sound.

### The 8 knob slots
- **Mapped knob:** a regular Fortuan dial displaying the mapped parameter's short name (parenthetical hints stripped) and live formatted value/units.
  - Drag up/down (hold **`Shift`** for fine control), scroll the wheel, or double-click to reset — it behaves identically to the real control and immediately updates the original knob or slider on the device.
- **Free slot (`＋`):** click to enter **Map mode** for that slot. While active, the slot highlights with a dashed accent border and reads **`Click a control…`**.
- **Right-click any slot (mapped or free):**
  - Header shows **`Knob N`** (plus the mapped parameter's name if assigned).
  - **`Map to another control…`** — puts that slot into **Map mode** (the knob gets a dashed accent border until you pick a replacement or cancel).
  - **`Clear`** *(shown on mapped slots)* — removes the mapping and turns the slot back into **`＋`** (with **Undo**). The underlying parameter keeps its current value.

## Mapping controls (including deep VST3 plug-ins)
1. Click a **`＋`** slot, or right-click a knob and choose **`Map to another control…`**.
2. Every mappable control in the Devices panel gets a dashed accent outline and a crosshair pointer, and a hint appears: *"Now click any control of this device. Esc cancels."*
3. **Click any control on the same device** — map mode captures the click **without moving the knob's value**, assigns it to your slot, adds an **Undo** step, and exits map mode.
   - If you accidentally click a control on a **different** device, Fortuan reminds you *"Pick a control of the same device."* and stays in map mode so you can try again.
4. **Hunting through big VST3 plug-ins without leaving map mode:** while mapping a Remote Controls slot on a VST3 plug-in, you can freely click the VST3 parameter panel's **Parameter group** menu, type in the **Find** search bar, or step **`‹` / `›`** across pages — map mode stays active until you click a parameter! Once mapped, the Remote Controls knob keeps driving that VST3 parameter even after you switch the parameter panel to another group or page, or close the plug-in's own window.
5. **Cancelling map mode:** press **`Esc`**, click the active **`Click a control…`** slot again, or click empty space outside the panel.

## Automation, Modulators, MIDI Learn, and saving
- **[Automation](automation.md), [Modulators](modulators.md), and [Track Macros](macros.md):** when you record automation, attach a Modulator (`MAP`), or link a Track Macro to a Remote Controls knob, Fortuan automatically routes it to the **real underlying parameter**. That means your automation lane and modulation stay locked to that exact sound parameter even if you switch Remote Controls pages, clear the slot, or close the Remote Controls panel.
- **[MIDI Learn](midi-learn.md) (`⌘L` / `Ctrl+L`):** clicking a Remote Controls knob during MIDI Learn binds your hardware MIDI knob or fader to that Remote Controls **slot** (while Remote Controls are open). If you want a hardware knob to stay permanently tied to one specific sound parameter even when Remote Controls are closed or switched to another page, MIDI-learn the parameter directly on the device instead.
- **Project saving:** Remote Controls pages, custom page names, slot mappings, and open/closed state are stored inside each device in your `.421` project file. *(They are Fortuan-specific UI pages and are not exported into `.dawproject` files.)*

## Quick starting recipes

### 1. One-page live performance strip on a deep synth
1. Load a multi-tab synth such as **[Venom](venom.md)**, **[Monolith](monolith.md)**, **[Topograph](topograph.md)**, or a favourite **[VST3 synth](vst3.md)**.
2. Click the **Remote Controls** button (4-knob icon) on the device's left rail and right-click tab **`1`** › **`Rename page…`** › type **`Live`** and press **`Enter`**.
3. Map your 8 go-to performance controls in a consistent layout you can remember by feel:
   - **Top row (Tone):** `Cutoff`, `Resonance`, `Filter Env`, `Decay`
   - **Bottom row (Character & Space):** `Detune` (or `Morph`), `Drive`, `Delay / Reverb Mix`, `Output Level`
4. Click **`＋`** to add **`Page 2`**, rename it **`Tone`**, and map 8 secondary sound-design parameters. Collapse the right parameter panel (the parameter-drawer button) when performing so only your compact 8-knob strip stays on screen.

### 2. Taming a 200-parameter VST3 plug-in
1. Open **Remote Controls** on a VST3 effect or synth while its Fortuan parameter panel is visible beside it.
2. Click **`＋`** on slot 1, then type **`cut`** or **`mix`** in the VST3 panel's **`Find`** box (map mode stays active while you search and flip **`‹`/`›`** pages) and click the matching dial.
3. Repeat for the 6–8 parameters you actually adjust in a mix (for example `Drive`, `Tone`, `Attack`, `Release`, `High-pass`, `Mix`, `Output`).
4. Close the plug-in's floating window and hide its full parameter panel — your custom 8-knob strip now drives the VST3 live with zero screen clutter, and all 8 knobs remain available to automation and Modulators.

### 3. Two-page mixing channel strip on an effect
1. On **[Pro EQ](pro-eq.md)**, **[Saturate](saturate.md)**, or **[Multiband Dynamics](multiband-dynamics.md)**, open **Remote Controls**.
2. Keep **`Page 1`** (rename **`Main`**) for the core mix controls you tweak while listening (`Mix`, `Drive`, `Output`, low/mid/high gains).
3. Add **`Page 2`** (rename **`Detail`**) for fine controls (`Crossovers`, `Tone`, `Bias`, `Attack`, `Release`). Switch between `1` and `2` in one click without ever opening nested menus.

## Troubleshooting
- **Clicking a control says "Pick a control of the same device":** Remote Controls only map controls inside the **same** device. To drive controls across multiple devices, tracks, or the Mixer from one dial or XY pad, add a **[Track Macro](macros.md)** device (`＋` in any device's Modulators panel › **`🎛 Macros`**).
- **My VST3 plug-in opened Remote Controls with 8 empty `＋` slots instead of auto-filling Page 1:** in the current build, VST3 plug-ins start with 8 blank slots the first time you open Remote Controls. Click each **`＋`** slot and pick the parameters you want from the VST3 parameter panel beside it (using **Parameter group**, **Find**, and **`‹`/`›`** freely without cancelling map mode).
- **A mapped VST3 knob disappears after reloading or before 421Thalamus finishes loading:** VST3 parameter metadata arrives once **421Thalamus** opens the plug-in. Wait a moment for *"Reading the plug-in's parameters…"* to finish — your saved Remote Controls slots reconnect automatically as soon as the plug-in reports its parameters.
- **I don't see a Remote Controls button on a Master-bus effect:** Remote Controls are currently shown on instruments and effects on **instrument and audio tracks**, not on the **Master** chain.
- **I renamed a page and pressed Undo, but the old name stayed:** **Add page**, **Remove page**, **Map**, and **Clear** all create Undo steps; to change a page name back, right-click its page number and choose **`Rename page…`**.
