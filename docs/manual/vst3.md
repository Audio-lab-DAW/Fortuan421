# VST3 plug-ins: a plain-language guide

Fortuan hosts your third-party **VST3 instruments and effects** right alongside its built-in devices. Plug-ins run inside **421Thalamus** (Fortuan's native audio engine in the **Fortuan 4:2:1 Alpha** desktop app on macOS and Windows), with every plug-in showing both its **own full window** and a **Bitwig-style Fortuan control panel** complete with presets, parameter groups, search, **Remote Controls**, and built-in **Modulators**.

Because VST3 plug-ins are native code, they run **only in 421Thalamus** (the desktop app). If you open a project in the web browser preview — or when **421Thalamus** is turned off — VST3 instruments stay silent and VST3 effects pass your track's audio through unchanged while keeping all of your saved settings intact.

*(Looking for built-in racks, modulators, Remote Controls, MIDI tools, or voice control to pair with your VST3 synths? See [Rack](rack.md), [Modulators](modulators.md), [Remote Controls](remote-controls.md), [Arpeggiator](arpeggiator.md), [Chord](chord.md), [MIDI Toolkit](midi-toolkit.md), and [Sing](sing.md).)*

(Source of every scan folder, preset path, command, control rule, window feature, and current limit below: tasks `NB`, `VRC`, `VRC2`, `VPW`, `VSP`, `VSB`, and `ARA` in `index.html`, `desktop/main.js`, `native/host/vst3_format.cpp`, `native/engine/plug/vst3_nodes.cpp`, `native/engine/plug/plug_ui_mac.mm`, and `native/engine/plug/plug_ui_win.cpp`.)

## The idea in one minute
1. **Let Fortuan find your plug-ins.** About **15 seconds** after **421Thalamus** starts, Fortuan quietly refreshes your VST3 list in the background (notifying you only if newly installed plug-ins appear). To scan right away — or inspect what was found — open **View › VST3 Plug-ins…** (Command Palette: **`VST3 plug-ins…`**) and click **`Scan again`**. Each `.vst3` bundle is probed in its own separate helper process (30-second timeout), so a buggy plug-in cannot crash Fortuan.
2. **Add a VST3 instrument or effect.**
   - Open the **Instruments** browser (or **Effects** browser) and pick the **`VST3 plug-ins`** group — or search by plug-in name, maker, or `"VST3"`.
   - Or open **View › VST3 Plug-ins…**, search by name or maker, and click **`New track`** (for an instrument) or **`On <track>`** (for an effect on the selected track).
   - You can also swap an existing track's instrument or effect via **`Change…`** in the device header: VST3 plug-ins load live while you audition them and keep that exact instance when you click **Keep**.
3. **Tweak sound right in the device strip — or open the plug-in's own window.**
   - Every VST3 device exposes its parameters directly inside Fortuan as dials, sliders, switches, and choosers, grouped and searchable, plus **Remote Controls** (8 custom macro knobs per page) and built-in **Modulators** (`LFO`, `Random`, `Steps`, `Envelope`, `Sidechain`, `Vector Map`).
   - Click the **window button** on the device's left rail (or press **View › Open the Plug-in's Window** / Command Palette **`Open the plug-in's window`**) to open the plug-in's own interface inside Fortuan.
4. **Save and export normally.** While **421Thalamus** runs, Fortuan copies every plug-in's internal state back into your project automatically every **5 seconds**, so saving preserves your patches. **File › Export** renders mixes with VST3 plug-ins offline through **421Thalamus**, faster than real time.

## Where Fortuan looks for plug-ins and presets

Fortuan currently hosts **VST3** plug-ins (Audio Units, CLAP, and legacy VST2 are not hosted yet). During a scan it walks the standard system VST3 folders up to **6 folders deep**:

- **macOS plug-in folders:**
  - `~/Library/Audio/Plug-Ins/VST3`
  - `/Library/Audio/Plug-Ins/VST3`
  - `/Network/Library/Audio/Plug-Ins/VST3`
- **Windows plug-in folders:**
  - `%LOCALAPPDATA%\Programs\Common\VST3`
  - `%CommonProgramFiles%\VST3`

For the **`Presets`** drop-down inside a VST3 device panel, **421Thalamus** reads both the plug-in's own **program list** (up to 512 programs) and standard **`.vstpreset`** files (up to 500 files) from:

- **macOS preset folders:** `~/Library/Audio/Presets/<Vendor>/<Plug-in>` and `/Library/Audio/Presets/<Vendor>/<Plug-in>`
- **Windows preset folders:** `%USERPROFILE%\Documents\VST3 Presets\<Vendor>\<Plug-in>`, `%APPDATA%\VST3 Presets\<Vendor>\<Plug-in>`, and `%ProgramData%\VST3 Presets\<Vendor>\<Plug-in>`

### Scan failure report
If any `.vst3` bundle could not be opened during a scan, **View › VST3 Plug-ins…** shows a collapsible **`N plug-in(s) could not be opened`** summary sorted by cause:
- **Intel only:** built only for older Intel Macs, so Fortuan on Apple Silicon cannot load it — installing an Apple Silicon or Universal update from the plug-in maker fixes it.
- **Other:** plug-ins that timed out (**took too long to open**), **crashed while opening**, or returned an error.

## Every part of the VST3 device panel

### Left rail buttons (top-left of the device header)
- **Window button** (window icon): shows or hides the plug-in's own native interface inside Fortuan. Lit while the plug-in's window is open.
- **Remote Controls** (4-knob icon): shows or hides an **8-knob Remote Controls panel** beside the device:
  - Starts pre-filled with the plug-in's first 8 editable parameters on **`Page 1`**.
  - Click **`＋`** next to the page tabs to add more pages of 8 knobs; right-click a page tab to **Rename page…** or **Remove page**.
  - Click **`＋`** on any free slot (or right-click a mapped knob › **`Map to another control…`**), then click any control on the same plug-in to link it. Press **`Esc`** to cancel, or right-click › **`Clear`** to unmap.
- **Modulators** (wave icon, showing the count when active): opens the device's built-in **Modulators** column inside the device frame:
  - Click **`＋`** on an empty slot to add an **LFO**, **Random**, **Steps**, **Envelope**, **Sidechain**, or **Vector Map** modulator.
  - Click a slot to open or close its settings column (`‹` closes; the bin icon removes the modulator, with full Undo).
  - Click **`MAP`** (dot-and-arrow button) and click any dial or slider in the plug-in's panel to modulate it (right-click or **`Esc`** cancels). Modulated dials keep your base value draggable while drawing the modulation range as an outer ring and a live moving dot (drag the bright depth notch or **`⌘`/`Ctrl`-drag** the dial to adjust modulation depth).

### Info & status card (left side of the device body)
- **Name & maker:** displays the plug-in's name, vendor, and role (`VST3 instrument` or `VST3 effect`).
- **Live engine status:** updates every 2 seconds directly from **421Thalamus** (`Plays in 421Thalamus.`, `Bypassed: the sound goes past it.`, `Paused while the export runs.`, or `Not processing yet: …` with a diagnostic tooltip).
- **`Try again`** (appears automatically if **421Thalamus** reports the plug-in is not processing): restarts that instance inside **421Thalamus** and resends the song without removing your track or notes.
- **`Bypass`**: for an effect, routes audio straight around the plug-in; for an instrument, keeps the plug-in loaded in memory but silent.
- **`Level`** (VST3 instruments only): adjusts the track's output volume right on the device strip.
- **`Change…`** (instrument header): opens the browser to audition and swap to another instrument.

### Built-in parameter panel (right side of the device body)
- **`Presets (<n>)`**: appears when the plug-in exposes programs or `.vstpreset` files. Choosing a preset loads it immediately and refreshes every displayed value.
- **Parameter group menu** (`All parameters · <n>`, plus auto-detected sections such as `O1`, `Filter`, `Delay`): plug-ins with more than 36 parameters open on their first group automatically so you are not buried in hundreds of knobs at once. Inside a group, repeated prefixes are stripped to keep labels clean.
- **`Find`**: type to filter parameters by name immediately (typing here never triggers DAW keyboard shortcuts).
- **Pages (`‹ 1 / N ›`)**: automatically calculates how many controls fit the panel cleanly with no vertical scrollbar, so your scroll wheel always adjusts controls rather than scrolling away. Roll the mouse wheel over the top toolbar or empty panel background to turn pages.
- **Automatic control styles:** Fortuan picks the clearest control for each VST3 parameter based on what the plug-in reports:
  - **Switches** for 2-state on/off parameters (click to toggle).
  - **Choosers** (`‹ ›`) for short lists of `2–12` steps (click `‹`/`›`, click the label to step forward, or roll the mouse wheel).
  - **Vertical sliders** for volume, level, gain, send, mix, dry/wet, output, master, and `dB` parameters.
  - **Dials** for everything else, with bipolar centring on pan, balance, tuning, detune, offset, bend, and spread parameters.
- **Two-way live sync:** moving a knob in the plug-in's own window updates the Fortuan panel live (at up to 30 times a second while you hold a control, plus a quiet check every 2 seconds).

## The plug-in's own window

- **In-app floating frame:** VST3 windows open directly inside Fortuan's window with a slim top grab tab (plug-in name and **`×`** close button). Drag the tab to move the window; **double-click the tab** to centre it; press **`⌘W`** (macOS) or **`×`** to close it. If a plug-in window ever ends up awkward after switching monitors, run **`Bring plug-in windows back`** from the Command Palette.
- **Keyboard stays live:** clicking inside a plug-in window does not steal Fortuan's transport or QWERTY piano — Spacebar, shortcuts, and playing notes on your computer keyboard keep working unless you click into a text field inside the plug-in (for example, to type a preset name).
- **Window zoom menu (macOS):** left of the plug-in's name in the window tab is a zoom menu (**`50 %`**, **`75 %`**, **`100 %`**, **`125 %`**, **`150 %`**, **`200 %`**, **`250 %`**, **`300 %`**). Pick any size to make tiny or huge plug-in UIs comfortable on Retina screens; your choice is saved per plug-in instance and restored next time you open its window. *(On Windows, plug-ins follow system DPI scaling.)*
- **Resize grip:** drag the small corner grip tucked into the bottom border bar to resize resizable plug-ins (and on macOS, dragging the grip on fixed-size plug-ins smoothly zooms the whole UI between `50 %` and `300 %`).
- **One window per slot during browsing:** if a plug-in's window is open and you swap it for another VST3 plug-in via **`Change…`**, the old window closes automatically and the new plug-in's window opens in the exact same position.

## MIDI, delay compensation, saving, export, DAWproject & ARA

- **MIDI & expression:** VST3 instruments receive notes, velocity, **pitch bend**, **channel pressure (aftertouch)**, **sustain pedal (CC 64)** (when mapped by the plug-in), and **MIDI CCs (`0–127`)** through VST3 `IMidiMapping` (with automatic fallback matching by parameter title for pitch bend and mod wheel on plug-ins that do not declare `IMidiMapping`). Built-in MIDI effects — **[Arpeggiator](arpeggiator.md)**, **[Chord](chord.md)**, **[Bouncy Notes](bouncy-notes.md)**, **[MIDI Toolkit](midi-toolkit.md)**, and **[Sing](sing.md)** — sit cleanly in front of any VST3 instrument.
- **Automatic delay compensation (PDC):** **421Thalamus** reads every VST3 instrument and effect's reported latency in samples and keeps all tracks phase-aligned during playback and export. If a plug-in changes its latency while you work (for example, turning linear-phase mode on inside a third-party EQ), **421Thalamus** detects the change and re-aligns delay compensation automatically.
- **Project saving & DAWproject import:** every VST3 instance's full binary state is synced into the project every **5 seconds**. When importing a **`.dawproject`** file, Fortuan automatically matches any `Vst3Plugin` instruments and effects against your last VST3 scan and loads their saved `.vstpreset` state (if you have not scanned yet on this computer, scan once and re-open the `.dawproject` file).
- **Offline mix export:** **File › Export** renders mixes containing VST3 plug-ins offline in **421Thalamus** (faster than real time) using the live loaded instances, trimming the delay-compensation lead so the file starts right on the beat. VST3 plug-ins render at your audio device's current sample rate and are automatically resampled if you choose a different export sample rate.
- **ARA (Melodyne, VocAlign, SpectraLayers and others):** plug-ins that offer ARA show an **`ARA`** tag in the plug-in list. Right-click an audio clip and pick **`Edit with <plug-in>`**: the plug-in goes first on the clip's track and opens with the clip in it (with the plug-in already on the track the entry reads **`Edit in <plug-in>`**). The plug-in reads the track's clips directly, plays them, follows the song's tempo and bars, shows the clips you select, and sees every track that carries it together. Moving, trimming and splitting clips, clip gain and clip fades keep working. Everything you edit in the plug-in is saved with the song. Its own Play, Stop and position buttons drive the song. Effects standing before the ARA plug-in on the track are not heard, because it reads the sound files themselves. Switch: **Settings › Audio › `ARA plug-ins edit audio clips`** (on by default; off makes them plain effects). *(Current limits: clip envelopes do not apply through ARA; VST3 plug-ins only; two clips cut from the same sound file share the plug-in's edits.)*

## Three quick workflows

1. **Build an 8-knob macro strip for a deep VST3 synth.** Load your favourite VST3 synth, open **Remote Controls** (4-knob rail button), and map your 8 performance controls — e.g. `Cutoff`, `Resonance`, `Env Amt`, `Detune`, `Sub`, `Drive`, `Delay Mix`, `Reverb Mix` — by clicking **`＋`** (or right-clicking a slot) and clicking parameters in the built-in parameter panel. Rename **`Page 1`** to `Live` (right-click the tab), add a second page for `FX`, and close the plug-in's own window so you can perform straight from Fortuan's strip.
2. **Modulate a third-party synth or effect with Fortuan's built-in modulators.** Click the **Modulators** rail button on a VST3 device, click **`＋` › `LFO`** (or **`Sidechain`** for audio-driven pumping), click **`MAP`**, and click any dial or slider in the VST3 parameter panel (use **`Find`** first to jump straight to `Cutoff` or `Mix`). Adjust the depth arc directly on the dial and leave the plug-in's own window open if you want to watch its knobs follow along.
3. **Flip through VST3 presets and instruments without losing your window position.** Open a VST3 instrument's window, place it where you want on screen, then click **`Change…`** in the device header and step through **`VST3 plug-ins`** in the browser. Each plug-in starts playing immediately so you can play your MIDI keyboard or loop clips while comparing sounds, and its window opens right where the previous one sat; click **Keep** to keep the loaded instance without resetting your patch.

## If it does not work or sound right

- **A VST3 instrument is silent or a VST3 effect does nothing:** VST3 plug-ins play only in the **Fortuan 4:2:1 Alpha** desktop app with **421Thalamus** active. Check **View › Play Through 421Thalamus** (or **View › Start 421Thalamus Again** if the engine stopped), and make sure **`Bypass`** is not lit on the device card.
- **A plug-in you just installed is missing from the browser:** wait ~15 seconds after **421Thalamus** starts for the automatic background refresh, or open **View › VST3 Plug-ins…** and click **`Scan again`**. Confirm the `.vst3` file is in one of the standard VST3 folders listed above, and check the **`N plug-in(s) could not be opened`** section for **Intel only** warnings (on Apple Silicon Macs) or scan errors.
- **I only see VST3 synths in the Instruments browser — where are my VST3 effects?** VST3 instruments appear under **`VST3 plug-ins`** in the **Instruments** tab, while VST3 effects appear under **`VST3 plug-ins`** in the **Effects** tab (the hint bar at the bottom of the Instruments tab reminds you how many VST3 effects are in Effects). Plug-ins that report both capabilities appear in both tabs.
- **The status card says `Not processing yet`:** click **`Try again`** on the device panel to restart that instance inside **421Thalamus** and resend the song. If it still does not start, remove and re-add the plug-in, or restart **421Thalamus**.
- **I cannot drag a VST3 effect inside a parallel [Rack](rack.md):** Rack chains currently support built-in effects only. Place VST3 effects before or after a **Rack** in the track chain, or use a **Return** or **Group** track for parallel VST3 processing.
- **A plug-in window is too tiny or lost off-screen:** on macOS, use the **`50 %–300 %`** zoom menu in the window's top tab (or drag the small bottom-right resize grip). Double-click the window's grab tab to centre it, or run **`Bring plug-in windows back`** from the Command Palette.
- **Parameter [Automation](automation.md) & [Modulators](modulators.md) during offline export (and on Venom tracks):** live track automation lanes and built-in modulators drive VST3 parameters through the device panel during playback, while offline **File › Export** currently renders each VST3 plug-in at its current panel state plus MIDI notes and CCs (and VST3 effects placed on a **[Venom](venom.md)** track cannot currently be targeted by Fortuan modulators or automation lanes). For automated sweeps on VST3 instruments that must survive offline export, automate via MIDI CC or record the track's output to audio.
