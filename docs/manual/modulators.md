# Modulators: a plain-language guide

**Modulators** are automatic hands built into every instrument, effect, and VST3 device in Fortuan. Instead of drawing long automation curves by hand, you drop an **LFO**, **Random**, **Steps**, **Envelope**, **Sidechain**, **Vector Map**, **Sigil**, **Tide**, **Weather**, **Web**, **Morph pad**, or **Pressure** modulator straight inside a device and point it at any knob, slider, or Macro on your track.

Modulators never overwrite your knob's position and never clutter your song with automation points: your knob stays wherever you set it (its **base value**), while a coloured modulation ring shows how far the modulator pushes the sound around it in real time.

*(Looking for custom cross-track Macro boards with XY pads and sliders, per-device 8-knob shortcut pages, parallel effect chains with Macro knobs, or third-party plug-ins with built-in Modulators and Remote Controls? See [Macros](macros.md), [Remote Controls](remote-controls.md), [Rack](rack.md), and [VST3 plug-ins](vst3.md).)*

(Source of every modulator type, range, default, slot rule, modulation ring, and 421Thalamus rule below: `MODT`, `MODSH`, `MODSY`, `modVal`, `modTick`, `modWire`, `vmInit`, and tasks `MLF`, `SLF`, `PRZ`, `LFS`, `VRC` stages 3–4, `MDB`, and `MRN` in `index.html`, plus `native/engine/core/mod_graph.h` and `native/engine/thalamus/parts/modgraph.inc`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Open a device's Modulators panel.** On any instrument, effect, or VST3 plug-in on a track, click the **Modulators** button (the dot-and-arrow icon) on the device's **left rail**. A column of modulator slots opens right inside the device, between the left rail and the device display.
2. **Add a modulator.** Click **`＋`** on an empty slot and choose **LFO**, **Random**, **Steps**, **Envelope**, **Sidechain**, **Vector Map**, **Sigil**, **Tide**, **Weather**, **Web**, or **Morph pad** (or **🎛 Macros** to add a track Macro device if you do not have one yet). The new modulator's controls open right beside the slots.
3. **Link it to any control.** Click **`MAP`** on the modulator slot (or inside its open editor). A coloured aiming line follows your pointer and snaps to any knob, slider, or Macro control on the track — click the control to link it (right-click or press **`Esc`** to cancel). You can also click **`＋`** in the open modulator header to pick any track control from a device-grouped list.
4. **Shape the range right on the knob.** A coloured arc appears around the modulated knob with a bright moving dot showing the live sounding value. Drag the knob normally to move its **centre/base value**, drag the bright **depth notch** at the end of the arc (or hold **`⌘`/`Ctrl`** and drag the knob) to adjust how far it moves, and **double-click** the notch to flip its direction (`+` ↔ `−`).

## Inside every device: slots, mapping, and modulation rings

### The left-rail button and slot grid
- **Left-rail Modulators button:** toggles the device's built-in modulator column open or closed. When a device has active modulators, the button lights up and displays a small badge with the count.
- **3-row slot columns:** slots fill vertically in columns of three. As soon as a column is full, Fortuan automatically opens another column of **`＋`** slots beside it.
- **Each slot shows:**
  - A live mini waveform scope (matching the modulator's colour).
  - The modulator's name (numbered automatically if a track has more than one of the same kind, e.g. `LFO 1`, `LFO 2`).
  - A **`MAP`** button (dot-and-arrow) for one-click mapping without even opening the editor.
  - A **bin** button at the bottom-left to delete the modulator (restores its targets to their base values; full **Undo** brings it back).
  - A target count number at the bottom-right when one or more controls are linked.
- **Opening the editor:** click anywhere on a slot's background to open its full controls column beside the slots; click the slot again or click **`‹`** at the top-left of the editor to close it. Click **`⏻`** inside the editor to switch a modulator off or back on without losing its settings or targets.

### Mapping and adjusting depth
- **Click-to-map (`MAP`):** click **`MAP`** once (no need to hold the mouse button). Move over any dial, slider, or Macro control on the track — the aiming line snaps to the control's centre and shows **`Click to link`**. Click to add the route (starts at `+35%` depth). Right-click, click outside the devices, or press **`Esc`** to cancel.
- **Target list (`＋`):** in the open editor header, click **`＋`** to open a searchable-order list of every modulatable control on the current track, grouped by device (`Track`, instrument name, each effect), with **`Click a knob instead`** at the top.
- **Target chips (at the bottom of the open editor):** each mapped control appears as a chip showing its name, a pie-ring depth indicator, and percentage (`−100%` to `+100%`):
  - **Drag sideways** on a chip to change that target's depth.
  - **Double-click** a chip to invert its direction (`+` ↔ `−`).
  - Click **`✕`** on a chip to remove that target and return the knob to its base value.
- **Direct depth editing on the control itself:**
  - **Knobs** show an outer coloured arc (the full range all modulators on that knob can reach), a **light moving dot** (where the sound is right now), and a **hollow/bright depth notch** (at the end of the active modulator's swing).
  - **Sliders** show a matching slim strip tucked just outside the bar with the same range bar, moving dot, and depth notch.
  - Drag the **knob or slider body** as usual to move your **base value** — modulation rides cleanly around your new setting.
  - Drag the **depth notch** — or hold **`⌘`/`Ctrl`** and drag anywhere on the control (handy when depth is near `0%`) — to change how far the modulator pushes that control. Hold **`Shift`** while dragging for `4×` finer control. **Double-click** the depth notch to flip the direction.
  - If more than one modulator targets the same knob, their outputs **add together**, and dragging the depth notch adjusts whichever modulator is currently open in the editor (or the first one if none is open).

### Modulators that move modulators
The dials of a modulator are knobs like any other. Click **`MAP`** on one modulator, then a dial of another one, or right-click the dial for **Show automation** and **Modulate with**. An LFO can open the size of a Sigil, an Envelope can turn up the rate of an LFO. A circle (a modulator that would move itself in the end) is refused. For a Vector Map this goes for the depth of its outputs.

## The eight modulator types

### 1. LFO *(cyan)*
A classic repeating wave — ideal for filter sweeps, tremolo, auto-pan, vibrato, and rhythmic pumping.

- **Shape** (`sine`, `triangle`, `saw up`, `saw down`, `square`, `random`, `smooth random`, default `sine`): picks the wave shape. `random` jumps to a new value each cycle; `smooth random` glides smoothly between random points with a cosine curve.
- **`Uni` / `Bi`** (default **`Bi`**):
  - **`Bi`** (bipolar) swings both above and below the knob's base value (`−1` to `+1`).
  - **`Uni`** (unipolar) pushes only in one direction from the knob (`0` to `+1`, or `0` to `−1` with negative depth).
- **`♩` Sync** (default **on**) and **Rate**:
  - When **`♩`** is lit, choose a musical cycle length across **13 synced values**: `1/32`, `1/16T`, `1/16`, `1/8T`, `1/8`, `1/4T`, `1/4`, `1/2`, `1 bar` (default), `2 bars`, `4 bars`, `8 bars`, `16 bars`.
  - Turn **`♩`** off to run free in **`Hz`** (`0.05` to `20.00 Hz`, default `1.00 Hz`).
- **`Phase`** (`0°` to `360°`, default `0°`): shifts where in the cycle the wave starts (useful for putting the peak of a sweep on the upbeat or offsetting two LFOs by `90°`/`180°`).
- **`Amt`** (`0%` to `100%`, default `100%`): master scale for every target of this LFO at once.
- **`Restart`** (`Song`, `Note`, `Free`, default `Song`):
  - **`Song`:** locked to the song timeline so the wave always lands on the exact same beat when you loop or jump around.
  - **`Note`:** resets to `Phase` every time a new MIDI note starts on this track (in a clip or played live).
  - **`Free`:** runs continuously on its own clock (starting from `0` when you press Play so playback stays consistent).

### 2. Random *(pink)*
Dedicated organic movement and sample-and-hold chaos — great for subtle human variation on cutoff, pitch, pan, or grain position.

- **Mode** (default **`Smooth`**):
  - **`Steps (sample and hold)`:** picks a fresh random level at each cycle and holds it flat until the next cycle.
  - **`Smooth`:** glides smoothly from one random level to the next with a cosine curve.
  - **`Drift`:** blends a primary smooth wander with a faster harmonic layer (`2.71×` speed) for natural, non-repetitive drifting.
- **`Uni` / `Bi`** (default **`Bi`**): swings around the knob (`Bi`) or only away from it (`Uni`).
- **`♩` Sync & Rate** (default **on**, `1/4`; free range `0.05–20.00 Hz`, default `2.00 Hz`): sets how often new random values arrive (same 13 synced rates as LFO).
- **`Amt`** (`0%–100%`, default `100%`) and **`Restart`** (`Song`, `Note`, `Free`, default `Song`): same as LFO.

### 3. Steps *(purple)*
A drawable step sequencer for rhythmic filter patterns, stepped trance gates, rhythmic distortion, or custom accent curves.

- **Step grid:** click or drag across the vertical bars to draw each step's height (in `5%` increments).
- **Step count** (`4`, `6`, `8`, `12`, or `16` steps, default `16`): sets how many steps make up one loop (`6` and `12` are great for triplets and polymeters).
- **Step length** (default `1/16`): sets the musical length of **each individual step** (all 13 synced values from `1/32` to `16 bars`).
- **`Uni` / `Bi`** (default **`Uni`**): in `Uni`, the bottom of the grid is `0` (base value) and the top is `+100%` of the route depth; in `Bi`, the middle of the grid is `0` so low bars pull below the knob and high bars push above it.
- **`Glide`** (`0%` to `100%`, default `20%`): slides smoothly from each step into the next across the tail of the step. `0%` gives crisp stair-steps; `100%` turns the bars into continuous straight-line ramps.
- **`Amt`** (`0%–100%`, default `100%`) and **`Restart`** (`Song`, `Note`, `Free`, default `Song`): same as LFO.

### 4. Envelope *(amber)*
An ADSR envelope triggered by MIDI notes on the track (both clip notes under the playhead and live keys/pads) — great for adding a filter pluck, drive burst, or effect swell to every note of an instrument or effect chain.

- **`A` (Attack)** (`1–2000 ms`, default `10 ms`): how fast the envelope rises from `0` to peak when a note starts.
- **`D` (Decay)** (`1–3000 ms`, default `200 ms`): how long it takes to fall from peak down to the Sustain level while the note is held.
- **`S` (Sustain)** (`0–100%`, default `60%`): the held level for as long as the note stays down.
- **`R` (Release)** (`1–3000 ms`, default `300 ms`): how smoothly it fades back to `0` after the note ends.
- **`Amt`** (`0%–100%`, default `100%`): scales every target of this envelope at once.

### 5. Sidechain *(coral)*
An audio envelope follower that listens to the loudness of another track (or the Master bus) and moves any knob in response — for ducking reverb send, opening a filter on drum hits, or pumping a delay.

- **`Follow <source>`** (default **`Master`**): picks **Master** or any other track in your song as the sidechain input.
- **`Duck`** (default **on**): when on, louder audio pushes targets **down** (classic ducking); turn it off so louder audio pushes targets **up** (auto-wah, dynamic drive, or loudness-driven brightness).
- **`Rel` (Release)** (`20–800 ms`, default `120 ms`): how quickly the target returns to rest after the source gets quiet. (Attack is a fast `5 ms` and the detector tracks above `−40 dB`.)
- **`Amt`** (`0%–100%`, default `100%`): scales every target of this follower at once.

> **Engine note:** The **Sidechain** modulator reads track levels from the web audio engine. When **View › Play Through 421Thalamus** is active (where the web engine stays muted), use the dedicated **[Ducker](ducker.md)**, **[Volume Shaper](volume-shaper.md)**, **[Sidechain](sidechain.md)**, **[Compressor](compressor.md)**, or **[Pro EQ](pro-eq.md)** sidechain for audio-rate ducking inside **421Thalamus**.

### 6. Vector Map *(teal)*
A physics-driven particle field (the same particle engine behind [Vector FM](vector-fm.md), [Vector Grain](vector-grain.md), and [Vector Delay](vector-delay.md)) with no sound of its own — up to **8 controls** each follow one orbiting or drifting particle for living, interconnected modulation.

- **Header controls:**
  - **Preset selector** (keeps your mapped outputs intact while swapping the physics): **`Orbits`** (default), **`Swarm`**, **`Magnets`**, **`River`**, **`Slow drift`**, and **`Wide circles`**.
  - **`Outputs` / `Particles`** switch: flips the right pane between your mapped outputs and the physics knobs.
- **Interactive particle field (left):** shows numbered coloured dots with trails and a dashed active range box.
  - Drag the **ends** (or slide the **middle**) of the **bottom horizontal bar** and **left vertical bar** to restrict how far the particles are allowed to roam left-to-right and bottom-to-top.
  - While the song plays, the field is a **pure deterministic function of song time and `Seed`** (`Follows the song`), so looping and exporting reproduce the exact same motion. While stopped, it runs freely (`Runs freely`) so you can dial it in live.
- **`Outputs` tab (up to 8 outputs):**
  - Click **`＋ Add an output`** (behaves like `MAP`) and click any knob or slider to bind it.
  - Each output row lets you pick:
    - **Particle number (`1–16`):** which numbered dot to follow (if fewer particles exist, it follows the last active one; targeted particles glow brighter with a white halo in the field).
    - **Attribute:** **`X`** (left/right, bipolar `−1..+1`), **`Y`** (down/up, bipolar `−1..+1`), **`Distance`** (from the centre, unipolar `0..+1`), **`Speed`** (how fast it moves, unipolar `0..+1`), or **`Direction`** (heading angle, bipolar `−1..+1`).
    - **Depth chip** (`−100%` to `+100%`, drag sideways, double-click to flip, `✕` to remove) and a **live activity meter**.
- **`Particles` tab:**
  - **`Motion` (`Forces` / `Flow`):** **`Forces`** pulls particles toward the centre and toward/away from each other; **`Flow`** carries them along a slowly evolving vector stream.
  - **Shared knobs:** **`Particles`** (`1–16`, default `4`), **`Speed`** (`0–400%`, default `100%`), **`Scale`** (`0–200%`, default `100%`), **`Mass`** (`0.2–5`, default `1.0`), **`Rnd > Mass`** (`0–100%`, default `30%`), **`Start speed`** (`0–100%`, default `50%`), **`Seed`** (`1–99`, default `1`).
  - **`Forces` knobs:** **`Gravity`** (`−100%` to `+100%`, negative repels), **`Magnet`** (`0–100%`, alternating poles), **`Center`** (`0–100%`), **`Drag`** (`0–100%` — keep at `0%` for motion that never dies down).
  - **`Flow` knobs:** **`Flow`** (`0–100%`), **`Detail`** (`0–100%`), **`Drift`** (`0–100%`), **`Drag`** (`0–100%`).

### 7. Sigil *(gold)*
A dot travels along a shape, and up to **8 controls** follow it. Round shapes give soft waves, corners give clear turns, and two controls on one dot always belong together.

- **Presets:** ten ready-made movements such as **Slow round**, **Four corners**, **Pyramid steps** and **Kicked by the drums**. Your outputs and your drawings stay as they are.
- **`Outputs`:** click **`＋ Add an output`**, then any knob. Each output has:
  - **What it follows:** **`X`** (left and right), **`Y`** (height), **`Distance`** from the middle (pushes one way), or **`Diagonal`** (both together).
  - **How fast it travels:** from `1/16×` to `16×` the dot's own speed.
  - **Depth**, **`Centre`** (shifts the whole movement up or down) and **`Ahead`** (how far in front of the dot it travels, in laps). Every output has its own dot in the picture.
- **`Movement`:**
  - **`In time`:** **`Speed`** is the length of one lap, from `16 bars` to `1/32`. Every bar of the song always sounds the same, also in the export. **`Free`:** a speed of `0.02–20 Hz`.
  - **`Forward`**, **`Backward`** or **`Back and forth`**. The dot goes with the song, starts again on every note, or runs on its own.
  - **`Turn`** (−8 to 8 turns of the whole shape in 4 bars), **`Wait`** (rests at the corners), **`Shake`** (a little unrest), **`Start`** (where the lap begins).
  - **`Push`:** a loud sound kicks the dot forward. **`Pushed by`** picks this track or another one, for example the drums.
- **`Shape`:** sixteen shapes, from **Circle** to **Ankh**, **Serpent** and **Pyramid**, with **`Size`**, **`Stretch`**, **`Angle`** and **`Round`** (soft corners). Pick a **second shape** and **`Morph`** goes from one to the other.
- **`Draw`:** draw a line in the picture and it becomes the shape. Drag a point to move it, double-click a point to take it away, double-click the line to add one.
- Sigil is made for movement, not for tones: its value changes every `2.7 ms`.

### 8. Tide *(water blue)*
Water runs between two banks and lifts up to **8 controls**, each a float at its own place. One wave reaches them one after the other, so a filter, a pan and a send move like things on the same sea.

- **Presets:** ten ready-made waters such as **Slow swell**, **Standing wave**, **Choppy eighths**, **A stone for every note** and **Rain from the drums**. Your outputs stay as they are.
- **The picture:** drag a float left or right to its **`Place`**. Drag the water itself sideways for **`Start`**, up or down for **`Water level`**.
- **`Outputs`:** click **`＋ Add an output`**, then any knob. A new float lies where the most room is. Each output has:
  - **What it follows:** **`Height`** (both ways from the middle), **`Rise`** (how fast the float goes up or down, a quarter of a wave ahead) or **`Over the line`** (pushes one way and rests in the troughs).
  - **Depth**, **`Centre`** and **`Place`**.
  - **`In key`:** knobs that set a pitch or a frequency move in steps of the song's scale, counted from where the knob stands. The song needs a key.
- **`Water`:**
  - **`In time`:** **`Speed`** is how long the water takes until it is back where it was, from `16 bars` to `1/32`. Every bar sounds the same each time, also in the export. **`Free`:** a speed of `0.02–20 Hz`.
  - **`Waves`** (how many fit between the banks), **`Ripples`** (small waves on the big one), **`Deep water`** (in deep water long waves run ahead of short ones), **`Bounce back`** (the far bank throws the waves back; at `100 %` the wave stands), **`Steps`** (the float only stands on so many heights), **`Amount`**.
  - The water runs **to the right** or **to the left**. It goes with the song, starts again on every note, or runs on its own.
- **`Stones`:** a note or a hit throws a stone in, and its ring lifts every float it passes. (Outputs on **`Rise`** follow the waves only.)
  - **`Stones`** (how high the ring is), **`Fall at`** (where it lands), **`Ring speed`**, **`Calm after`** (until the water is still).
  - **`Thrown by`** the notes on this track or by a sound: this track or another one, for example the drums.
- Right-click **`Speed`** or **`Calm after`** for a **note length**. Every dial here is a knob too: another modulator can move it.

### 9. Weather *(light blue)*
A small sky with a forecast moves up to **8 controls** together. A low passes: it gets warm, the pressure falls, the wind rises, then it rains. The controls belong together the way real weather does, and the song always gets the same weather.

- **Picture:** the map with the lows, and the forecast below it. Drag the cross to listen at another place, drag the forecast to shift the sky.
- **Presets:** twelve kinds of weather, such as **Calm sea**, **April**, **Rain on the roof** and **Eye of the storm**. Your outputs stay as they are.
- **`Outputs`:** each control follows **`Wind`**, **`Warmth`**, **`Pressure`**, **`Rain`**, **`Drops`** (single drops) or **`Direction`**, with a **Depth**, a **`Centre`** and **`Ahead`** (it gets the weather up to one low earlier).
- **`Weather`:** how stormy it is and how fast it passes. **`In time`** gives every bar the same weather each time it plays, also in the export; **`Free`** is a speed in Hz. **`Sky No.`** picks one of 99 skies.
- **`Drops as notes`** writes the single drops into a new clip, in the song's key.

### 10. Web *(white)*
Up to **16 knots** hang on elastic threads, and up to **16 controls** hang on the knots. Pull one knot and the others follow, a little later and a little less, until the web is still again.

- **Picture:** pull any knot with the mouse and let go. With automation recording on, the pull is recorded as one gesture and one step to undo.
- **Presets:** twelve webs, such as **Rubber**, **Trampoline**, **Whip** and **Tall grass**. Your outputs stay as they are.
- **`Outputs`:** choose the knot a control hangs on, and whether it follows the **`Pull`** (how far it is from its rest), **`Left and right`** or **`Up and down`**.
- **The net:** **Spider web**, **Rope**, **Net**, **Star** or **Ring**, with 3 to 16 knots, how fast it swings, for how long, how strongly the knots hold each other, and wind.
- **Who plucks it:** the beat, every note on this track, every hit of another track (a kick, for example), or only your hand. Plucked by the beat and **`In time`**, every bar of the song always moves the same.

### 11. Morph pad *(pink)*
Up to **five settings of one device** stand as dots on a pad, and one finger glides between them. It works in every device.

- **Keep a sound:** press **`Keep this sound`**, turn the device's dials, then press it again. The finger now goes from one sound to the other. Right-click a dot to store the present sound there, rename it or remove it.
- **`Fill the pad`** places five dots at once: from the device's presets, or as small, clear or bold variations of the sound you have.
- **Between the dots** every dial moves in its own way: frequencies by ratio, levels in dB. On a dot you hear exactly that sound.
- **Choices of effects**, such as a filter type, switch at the closest dot, with a short fade so that nothing clicks. A few choices stay where they are, such as Freeze and Solo, and so do the choices of instruments and plug-ins.
- **Both directions of the finger are dials:** automate them, modulate them (a Sigil can draw circles on the pad) or put them on a controller.

### 12. Pressure *(mint green)*
Turns **pad and key aftertouch** from your Push 1 or MIDI keyboard into a full modulator on any track — press harder into a held pad or key to open a filter, lean into a bow, or swell a synth.

- **Automatic first-press setup:** the first time you press harder on a held pad or key on a MIDI/instrument track that does not have a **Pressure** modulator yet, Fortuan automatically adds one mapped to a natural target for that instrument (for example, filter cutoff on most synths, `Morph` on Plant, `Mouth` on Growl, `Charge` on Proxima Centauri, `Bow pressure` on bowed/blown Resonant Matter and Filament, `Snap`/`Tone`/`Skin` on the Drum Designers, or `Vibrato` on Sing Synth).
- **Controls:**
  - **Feel** (`Feel from Settings`, `Soft (light touch)`, `Normal`, `Firm (press hard)`): sets the dead zone and response curve so normal playing hits do not trigger pressure accidentally (`Soft`: `3%` threshold, responsive curve; `Normal`: `8%`, linear; `Firm`: `16%`, heavy push).
  - **`Smooth`** (`0–300 ms`, default `60 ms`): smooths jagged aftertouch steps — rises quicker (`0.35×` of the setting) when you press in and relaxes more gently when you ease off.
  - **`Amt`** (`0%–100%`, default `100%`): scales every target of this Pressure modulator at once.
- **Per-pad vs channel pressure:** when multiple pads or keys are held, **Pressure** follows the **hardest-pressed** note on that track (Push 1 defaults to **Per pad** and can be switched between `Off`, `Per pad`, and `Whole grid` on its controller page; MPE member channels `2–16` keep their own independent per-note MPE path).
- **Global switch & removal:** toggle pressure globally in **Settings › Record and MIDI › Controllers** (**`Pressure: On / Off`** and default **`Feel`**) or via Command Palette **`Pad and key pressure on or off`**. Deleting a track's **Pressure** modulator with the bin icon remembers that you do not want it auto-added again on that track.

## 421Thalamus, playback, export, and Macros

- **Smooth audio-engine modulation in 421Thalamus:** while a song plays (and during **421Thalamus** offline exports), **LFO**, **Random**, and **Steps** modulators run directly inside **421Thalamus** at every audio quantum (`2.7 ms`), smoothly gliding volume, pan, and sends without stepping — even if the screen frame rate dips. Turning a modulated knob or changing a modulator setting updates **421Thalamus** within ~40 ms.
- **Screen-frame modulators & steady scope timing:** **Envelope**, **Sidechain**, **Pressure**, and **Vector Map** run on Fortuan's shared modulator tick (and keep running at 30/s in the background if the window is hidden while audio plays). **LFO**, **Random**, and **Steps** evaluate on a fixed `60/s` grid so their visual scopes never slip phase after a slow frame.
- **Offline export:**
  - **LFO**, **Random**, and **Steps** render directly inside **421Thalamus** offline exports.
  - **Vector Map** renders deterministically in web offline exports (as smooth value curves on track volume/pan, 1024-sample updates on effects, and per-note settings on instruments).
- **Working with [Automation](automation.md) and [Macros](macros.md):**
  - Modulators ride **on top of** parameter automation lanes and clip envelopes — automate a filter cutoff slowly over 16 bars while an LFO wobbles it on 1/8 notes, and both combine cleanly.
  - You can also map any modulator to a **[Macro](macros.md)** dial, slider, or XY pad (`🎛 Macros`) so one modulator sweeps an entire custom group of parameters across different devices or tracks at once.

## Quick starting recipes

### 1. Breathing synth filter (LFO)
1. On any synth (for example, [Analog synths](analog-synths.md), [Plant](plant.md), or [Wavetable](wavetable.md)), click the left-rail **Modulators** button and add an **LFO**.
2. Leave **Shape** on `sine`, **`♩` Sync** on, and set rate to **`2 bars`** with **`Restart`** on **`Song`**.
3. Click **`MAP`**, click the synth's **Cutoff** knob, then drag the outer **depth notch** to about `+25%` (`Bi`).
4. Turn the **Cutoff** knob itself during playback to sweep the whole breathing motion darker or brighter without losing the LFO depth.

### 2. Rhythmic psy/trance filter gate (Steps)
1. Add a **[Low-pass filter](low-pass-filter.md)** or **[Filter](filter.md)** on a pad or chord track, open its **Modulators** panel, and add **Steps**.
2. Set **`8`** steps, step length **`1/16`**, **`Uni`**, **`Glide`** around **`15%`**, and **`Restart`** to **`Note`** (or **`Song`** for bar-locked grooves).
3. Draw an alternating tall/short pattern across the 8 bars, click **`MAP`**, click **Cutoff**, and lower the filter's base **Cutoff** knob to a warm dark floor so the tall steps punch brightly open.

### 3. Living, evolving pad (Vector Map)
1. On a sustained pad or reverb/delay chain, open **Modulators** and add **Vector Map**.
2. Pick the **`Slow drift`** or **`Orbits`** preset.
3. On the **`Outputs`** tab, click **`＋ Add an output`** three times to map Particle 1 **`X`** to filter **Cutoff** (`+20%`), Particle 1 **`Y`** to **Pan** or stereo **Width** (`+35%`), and Particle 2 **`Distance`** to reverb **Mix** or **Decay** (`+25%`).
4. Drag the horizontal and vertical range bars on the particle field inward to keep the movement gentle and musical.

### 4. Expressive solo lead (Pressure + Envelope)
1. Load a lead synth or bowed **[Filament](filament.md)** / **[Resonant Matter](resonant-matter.md)** patch and hold a note on your Push 1 or aftertouch keyboard, pressing in slightly — **Pressure** appears automatically on its best default control.
2. Open the **Pressure** slot, set **`Smooth`** to **`80 ms`**, and click **`＋`** (or **`MAP`**) to add a second subtle route such as **Drive** (`+20%`) or **Vibrato/Detune** (`+15%`).
3. Add an **Envelope** in the next slot (`A: 5 ms`, `D: 180 ms`, `S: 0%`, `R: 120 ms`) mapped to **Filter Cutoff** (`+30%`) so every fresh note gets a crisp attack while sustained pressure swells the sustain.

## Troubleshooting

- **"That control cannot be modulated yet" when clicking a control:** only automatable parameters registered in Fortuan's parameter list can be modulated (display-only toggles, preset pickers, or a few internal switches are excluded). Use the **`＋`** button in the open modulator header to see the exact list of every modulatable control on the track.
- **I want to drag a knob's depth, but the depth is near `0%` and the knob body grabs my drag instead:** hold **`⌘`** (macOS) or **`Ctrl`** (Windows) and drag directly on the modulated knob or slider — that always edits modulation depth regardless of where the notch sits.
- **My Sidechain modulator does not move while playing in the desktop app:** **Sidechain** tracks web-engine audio levels, which stay silent when **421Thalamus** is active. Use **[Ducker](ducker.md)**, **[Volume Shaper](volume-shaper.md)**, **[Sidechain](sidechain.md)**, **[Compressor](compressor.md)**, or **[Pro EQ](pro-eq.md)** for audio-rate sidechaining in **421Thalamus**.
- **I deleted a track's Pressure modulator and now pressing pads does not bring it back:** deleting **Pressure** intentionally disables auto-add on that track so it stays out of your way. *(Note: in the current build, inside-device **`＋`** slots list `LFO` through `Sigil` without `Pressure`; until a future update adds `Pressure` there too, **Pressure** auto-adds fresh on any new track, or can be kept off cleanly with **`⏻`** instead of deleting.)*
- **Turning a modulator off with `⏻` leaves a knob slightly offset:** click or double-click the knob (or briefly touch it) to snap it back, or remove the route with **`✕`** on its chip to restore its exact base value immediately.
