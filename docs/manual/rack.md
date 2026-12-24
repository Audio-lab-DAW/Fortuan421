# Rack: a plain-language guide

Rack splits a track's audio into **parallel chains** inside a single device slot. Each chain runs its own effects in order, has its own **Level**, **Pan**, **Mute**, and **Solo**, and all active chains are summed back together into one **Output** knob. Four built-in **Macro** knobs let you sweep any number of parameters across different chains with one turn — and you can save any finished Rack as a reusable preset.

Rack lives under **Stereo & utility** in the left **Effects** browser, and you can also build or recall one straight from the Command Palette (**`Put the track’s effects in a rack`** or **`Add a saved rack`**). It works in both **421Thalamus** and the **web engine**.

*(Want to split audio across separate mixer tracks or send multiple tracks into one shared reverb? Use Send/Return tracks or a Group track in the Mixer. Want a built-in parallel dry/wet knob on a single effect? Many effects already have their own `Mix` or `Depth` control. Want a customisable cross-track control board with XY pads, sliders, and buttons? See [Macros](macros.md). Want to move Rack Macros or any device knob automatically with LFOs, steps, envelopes, or particle fields? See [Modulators](modulators.md).)*

(Source of every name, range, and default below: `FTR33`, `ND('ftrack')`, `ftF33Html`, `ftF33Node`, `ftF33NbSplit`, `FTR33B`, `ftF33MacHtml`, `ftF33PreMenu`, `ftF33NbMacLanes`, and `NPRK` in `index.html`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.851)
- The picture has one row for each chain (the first seven): **M** and **S**, its name and its devices in order, its level and its place between left and right. Drag the level or the place, click **M** to silence a chain or **S** to hear it alone. You hear it while you drag.
- A small number at a device is the macro that moves it. The line at the foot says which dials each of the four macros moves.
- Click a chain's name or its devices to open the **Rack window**: there you add and remove chains and devices, choose what the macros move and how far, and save the rack.
- With two Racks on a track the window belongs to the one you clicked.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Add a Rack or wrap what you already have:**
   - Drag **Rack** from **Effects > Stereo & utility** onto a track, **or**
   - Open the Command Palette and run **`Put the track’s effects in a rack`** — every compatible effect already on the selected track becomes **Chain 1** of a new Rack in one undoable step.
2. **Build parallel chains on the left:**
   - Click **`＋ Chain`** to add a new chain (an empty chain plays the **dry** sound until you add effects to it).
   - Click a chain row to select it, then click **`＋ Device`** to insert effects into that chain or **`Move in`** to pull an existing effect from the track into the chain.
   - Use **`M`** (Mute), **`S`** (Solo), **`⧉`** (Duplicate), **`✕`** (Remove), and **double-click** a chain's name to rename it.
3. **Shape each chain on the right, then bind Macros:**
   - The right side shows the selected chain's **Level** (`−48 dB` to `+12 dB`) and **Pan** (`L100` to `R100`) bars above its row of device cards (running left to right in series).
   - Click **`Map`** on any device card to link any of its knobs to **Macro 1–4**, then click **`Macros`** to rename your macros and set each knob's **`From`** and **`To`** range.
   - Click **`Presets`** to save the whole Rack (all chains, devices, macro names, values, and mappings) so you can drop it onto any track later.

Tips:
- **Empty Rack vs empty chain:** a Rack with **no chains** passes the sound through unchanged (`1×` dry, trimmed by **Output**). Once you add chains, an **empty chain** plays the dry sound — so **two dry chains at `0 dB` add up to `+6 dB` louder**. Pull individual chain **Level** bars down or trim **Output** when layering parallel signals.
- **Automatic parallel latency alignment:** if one chain holds a look-ahead or linear-phase effect (such as [Limiter](limiter.md), [OTT](ott.md), [Multiband Dynamics](multiband-dynamics.md), or Linear-phase [Pro EQ](pro-eq.md)) and another chain is dry or shorter, Rack automatically delays the shorter chains to match the longest chain — keeping parallel compression, parallel distortion, and dry/wet splits phase-aligned and in time.
- **Seamless 421Thalamus playback, meters, CPU, and automation:** in 421Thalamus, Rack splits the track internally into parallel group nodes per active chain while keeping your track meter, mixer strip, stereo field, fader, pan, sends, and post-rack devices after the Rack. **Output** and **Macro 1–4** automation lanes play and export automatically.
- **Editing full device panels:** inside a Rack, each device card shows up to **6 main numeric knobs** for quick tweaking. Need a device's full visual graph or mode menu (such as [Pro EQ](pro-eq.md) bands or [Filter](filter.md) models)? Set those up before clicking **`Move in`**, or click **`⇥`** to pop the device out onto the track, adjust it, and **`Move in`** again. Note that **`Map`** still lists *all* numeric knobs of a device, even beyond the 6 shown on the card.
- **What cannot go inside a Rack:** **MIDI effects** ([Chord](chord.md), [Arpeggiator](arpeggiator.md), [MIDI Toolkit](midi-toolkit.md), [Bouncy Notes](bouncy-notes.md)), **[Ducker](ducker.md)** (its sidechain key belongs to the track), **[VST3 plug-ins](vst3.md)**, and **another Rack** (racks cannot be nested).

## What each control does, in sound terms

### Header & right-hand dial strip
- **Power (`⏻`)** and **Eye button:** bypass the whole Rack or fold/open the right-hand dial strip.
- **Macro 1** to **Macro 4** (`0%` to `100%`, default `0%`): four performance knobs in the device strip next to **Output**. Each macro can sweep any number of numeric knobs across any chains at once, and automates like any normal device knob. Renaming a macro inside the **Macros** view updates its label here; hovering shows how many knobs it moves.
- **Output** (`−24 dB` to `+12 dB`, default `0 dB`): final master trim applied after all active chains are summed together. Automates in both the web engine and 421Thalamus.

### Left column — Chain list & action bar
- **Chain rows:** each row shows a colour dot, the **chain name** (**double-click** to rename, up to 40 characters; long names show the full title on hover), a device count (**`dry`** when empty, or **`N dev`**), and four buttons:
  - **Click row:** selects the chain (showing its Level, Pan, and devices on the right, and closing the **Macros** view if open).
  - **`M` (Mute):** silences this chain.
  - **`S` (Solo):** solos this chain — while any chain is soloed, *only* soloed chains play and un-soloed chains dim in the list.
  - **`⧉` (Duplicate):** inserts a copy (`<name> copy`) right below with fresh copies of its devices and selects it. Existing macro mappings stay attached to the original chain.
  - **`✕` (Remove):** deletes the chain (undoable).
- **`＋ Chain`:** appends a new empty chain (`Chain 1`, `Chain 2`, …) that passes the dry signal until you add effects.
- **`＋ Device`:** opens the grouped effect menu to append an effect to the selected chain (creating **Chain 1** automatically if the Rack is empty).
- **`Move in`:** moves a compatible effect from the track's main device strip into the selected chain (greyed out if no compatible effects sit on the track).
- **`Macros`:** switches the right-hand panel between the selected chain's devices and the **Macros** mapping grid.
- **`Presets`:** opens your saved Racks menu (stored locally in this computer's settings, up to **60** saved racks):
  - **`Save this rack as a preset…`:** saves all chains, devices, macro values, custom macro names, and mappings under a name (up to 60 characters; reusing a name updates that preset).
  - **`Load into this rack`:** lists every saved Rack with its chain and mapped-knob count; picking one replaces this Rack's contents with fresh IDs while keeping every macro mapping connected.
  - **`Delete a saved rack`:** removes a saved Rack preset from local settings.

### Right column — Selected chain view (when `Macros` is off)
- **Chain Level** (`−48 dB` to `+12 dB`, default `0 dB`): adjusts how loud this chain enters the Rack's sum. At `−48 dB` the chain is very quiet rather than fully silent — use **`M`** to mute cleanly.
- **Chain Pan** (`L100` through `C` to `R100`, default `C`): places this chain anywhere across the stereo field before summing.
- **Device cards** (processed left to right in series inside the chain):
  - **`⏻`:** bypasses just this device inside the chain.
  - **`‹` / `›`:** moves the device earlier or later in the chain's signal order.
  - **`Map`:** opens a menu to map any numeric knob of this device to **Macro 1–4**.
  - **`⇥` (Move out):** pops the device out of the chain and places it on the track right after the Rack (undoable).
  - **`✕`:** removes the device from the chain (undoable).
  - **Card knobs (up to 6):** adjusts the device's main parameters directly. Any knob linked to a macro is highlighted and prefixed with **`M1`–`M4`** (for example, `M1 Cutoff`) showing its macro-driven value; dragging a mapped knob on the card turns its Macro knob in sync.

### Right column — Macros view (when `Macros` is on)
- **Four macro cards (`Macro 1`–`Macro 4`):** **double-click** a macro's title to rename it (up to 24 characters).
- **Mapping rows (`Device · Knob`):** each mapped parameter gets two range bars and a remove button:
  - **`From`** (`0%` to `100%`): the knob position (as a percentage of its travel) when the Macro is at **`0%`**. Defaults to the knob's current position when mapped.
  - **`To`** (`0%` to `100%`): the knob position when the Macro is at **`100%`**. Defaults to `100%` (or `0%` if the knob was already at maximum). Set **`From`** higher than **`To`** to invert the sweep — or crossfade two chains' effects in opposite directions on a single macro.
  - **`✕`:** removes the mapping and restores the device knob to its original untouched value.

### Command Palette shortcuts
- **`Put the track’s effects in a rack`** (`fx.rack`): wraps the selected track's compatible effects into **Chain 1** of a new Rack (works on regular tracks, not Master).
- **`Add a saved rack`** (`fx.rackPreset`): adds one of your saved Rack presets directly onto the selected track (works on regular tracks, not Master).

## Four quick recipes (starting points)

1. **Parallel drum crush ("New York compression") with clean punch.** Add a **Rack** to a drum track or drum group. Click **`＋ Chain`** twice and rename them **`Dry`** and **`Crush`**. Leave **`Dry`** empty at `Level: 0 dB`. On **`Crush`**, add **[Compressor](compressor.md)** (or **[OTT](ott.md)** / **[Saturate](saturate.md)**), push it hard for thick sustain, then pull **`Crush`** **Level** down to **`−12 dB`** to **`−8 dB`** until the drums feel heavier without losing their crisp transients. Rack aligns the compressor's look-ahead automatically so the two chains never phase.
2. **Wide dual-panned chorus/delay texture with a solid mono core.** Create three chains: **`Center`** (empty, `Pan: C`, `Level: −3 dB`), **`Left FX`** (`Pan: L80`, `Level: −9 dB`, with **[Echo delay](echo-delay.md)** or **[Filter](filter.md)**), and **`Right FX`** (`Pan: R80`, `Level: −9 dB`, with a different delay time or **[Phaser](phaser.md)**). Trim **Output** to taste so the track level matches before and after the Rack.
3. **One-knob psytrance build-up macro (filter sweep + reverb wash).** Add a **Rack** with a **`Dry`** chain and a **`Wash`** chain holding **[Filter](filter.md)** followed by **[Space reverb](space-reverb.md)** (at `Mix: 100%`). Click **`Map`** on the reverb's **`Mix`** (or **`Decay`**) and the filter's **`Cutoff`** and assign both to **Macro 1**. Open **`Macros`**, rename **Macro 1** to **`Build`**, set **`Filter · Cutoff`** (`From: 100%`, `To: 35%` inverted or `From: 25%`, `To: 95%` rising) and **`Space reverb · Decay`** (`From: 15%`, `To: 85%`), then automate **`Build`** over the last 4 bars before the drop. Save it via **`Presets`** so you can drop the same riser rack onto any lead or synth later.
4. **Mid-focus / high-sparkle split for bass or vocals.** Make two chains: **`Body`** with a low-pass **[Filter](filter.md)** or **[Pro EQ](pro-eq.md)** keeping the clean low end, and **`Air`** with a high-pass filter into **[Saturate](saturate.md)** and **[Chorus / Flanger](chorus.md)** at `Level: −10 dB`. Use **`S`** (Solo) on each chain while dialling in the crossover feel, then un-solo to blend them together.

## If it does not sound right
- **Adding a second chain suddenly made the track much louder:** an empty chain passes the full dry sound at `0 dB`, and parallel chains add together (`+6 dB` for two identical signals). Lower the wet chain's **Level** bar, set wet-only effects inside parallel chains to `100%` wet, or trim the Rack's **Output** knob.
- **No sound comes out of a chain I just edited:** check the chain list for a lit **`S`** (Solo) button on another chain, or a lit **`M`** (Mute) button on this chain — dim rows in the chain list are currently silenced. Also check **`⏻`** on the Rack header and on each device card inside the chain.
- **I cannot find Rack under `＋ Add effect` on the track:** open the left **Effects** browser and look under **Stereo & utility**, or run **`Put the track’s effects in a rack`** from the Command Palette.
- **I cannot add Ducker, a MIDI effect, a VST3, or another Rack inside a chain:** those four types are intentionally excluded from Rack chains. Put MIDI effects before the track's instrument, and put [Ducker](ducker.md) or VST3 plug-ins before or after the Rack on the track itself.
- **A device inside a chain only shows 6 knobs and I need a deeper setting or visual graph:** click **`⇥`** on that device card to move it out onto the track right after the Rack, tweak its full display, and click **`Move in`** on the Rack to pull it back into the selected chain.
- **Turning a knob on a device card moves a Macro knob instead (or snaps to a range):** that knob is mapped to a Macro (marked **`M1`–`M4`**). Click **`Macros`** to widen its **`From` / `To`** range, or click **`✕`** on the mapping row to unmap it and restore its original value.
