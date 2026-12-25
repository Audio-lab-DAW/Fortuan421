# MIDI Learn & Controllers: a plain-language guide

**MIDI Learn** lets you link any physical knob, fader, pitch wheel, pad, or button on a MIDI controller to almost any knob or fader inside Fortuan in two clicks — so you can ride mixer faders, sweep synth filters, toggle effects, and record expressive **[Automation](automation.md)** with real hardware hands.

Alongside one-by-one MIDI Learn, **Settings › MIDI controllers** gives you:
- ready-made **controller templates** (with a 30-second **`Set up by moving`** wizard and custom saved templates) whose knobs automatically follow whichever track or device you select,
- **Takeover modes** (**`Pick up`**, **`Scale`**, **`Jump`**), custom **`Range`** limits (including inverted knobs), and **endless-encoder** support,
- optional two-way **`Send back`** feedback for motorised faders, LED rings, and lit buttons, and
- built-in **MIDI loop and flood protection** so a miswired port or virtual bus can never run away with your song.

(Source of every control, shortcut, takeover mode, encoder decoder, template, feedback rule, and loop-safety detail below: `ML`, `midiLearn`, `mlMark`, `CTL`, `ctlIn`, `ctlLearn`, `ctlAuto`, `ctlMove`, `ctlFb*`, `ctlPage`, `ctlPagePaint`, `CTT`, `CTPL`, `ctlGuide`, `ctlMmc`, `HF1`, `ctlGuard`, `ctlStopAll`, `MACM`, `P1G`, and `ltFastPorts` in `index.html`. The recipes are starting points to tune to your controller.)

## The idea in one minute
1. **Plug in your MIDI controller.** In the Fortuan desktop app, MIDI starts automatically and detects devices as soon as you plug them in. (In a web browser, MIDI starts the first time you open **MIDI learn**, arm a track, or click **`Find MIDI devices`**.)
2. **Turn on MIDI Learn:** press **`⌘L`** (Mac) or **`Ctrl+L`** (Windows), or open the Fortuan menu › **MIDI learn**. A purple banner appears at the top of the screen and every mappable control gets a dashed purple outline (already-mapped controls get a solid purple outline).
3. **Click a control in Fortuan** — it highlights in bright white with a purple glow — and **move a knob, fader, wheel, or button** on your controller. Fortuan links them immediately and announces the link.
4. **Press `Esc` or `⌘L` / `Ctrl+L` to finish.**
   - Hold **`Shift`** while clicking a control to save that link in **This project** only.
   - Hold **`Alt`/`Option`** while clicking a mapped control to remove its mapping right away.

## Ways to open MIDI Learn & the Controllers page
- **Toggle MIDI Learn:** press **`⌘L`** (Mac) / **`Ctrl+L`** (Windows), click **Fortuan menu › MIDI learn**, run **`MIDI learn`** in the Command Palette (`⌘P` / `Ctrl+P`), or click **`MIDI learn`** inside **Settings › MIDI controllers**. Press **`Esc`** (or **`⌘L`** / **`Ctrl+L`**) to exit.
- **Open the Controllers page:** go to **Settings › MIDI controllers** (`⌘,` / `Ctrl+,`), click **Fortuan menu › Controllers…**, run **`Controllers and MIDI mappings`** in the Command Palette, or click any controller notification banner.

## What you can learn & how MIDI messages behave

### Supported hardware messages
- **MIDI CC (knobs, faders, sliders, CC buttons, endless encoders):** smoothly sweeps the mapped control across its range.
  - *Quick tip:* while MIDI Learn is active, if you turn a CC knob *before* clicking a control on screen, Fortuan binds it to the **last knob or fader you touched** — whereas pressing a **Note** or moving **Pitch bend** only learns after you explicitly click a control, so playing keys never accidentally binds a note.
- **MIDI Note (pads or keyboard keys):** turns the control into a **`Switch`** — each press toggles cleanly between the mapping's **`min`** and **`max`** ends, and that note is swallowed by the mapping so it does not also trigger notes on an armed instrument.
- **Pitch bend (wheels or 14-bit faders):** sweeps smoothly with full 14-bit resolution (`0–16383`) and stops sending pitch bend to the synth while mapped.

### Supported Fortuan controls
- **Mixer & tracks:** every track's **Volume** fader, **Pan**, **Sends**, and the **Master** fader work no matter which track is currently selected.
- **Instruments, effects & pinned windows:** every standard knob and slider in the device rack — including **[Rack](rack.md)** Macros, **[VST3 plug-in](vst3.md)** built-in panel controls, and **[Remote Controls](remote-controls.md)** slots. Controls inside **pinned device windows** share the exact same mapping ID as the main device strip, so learning a knob in either place moves both together.
- **Track Macros note:** custom **[Macros](macros.md)** board tiles do not use standard MIDI-Learn targets directly, but because Track Macros use **two-way follow**, MIDI-learning any linked target knob moves the Track Macro and all of its other targets together.
- **Learned mappings win:** if you MIDI-learn a knob, fader, or button on a control surface (**Ableton Push 1**, **Mackie Control**, **HUI**, **Launchpad**, or **APC**), your learned mapping takes priority over that control's built-in surface role.

### Scope: `Everywhere` vs `This project`
- **`Everywhere`** *(default)* — stored in your Fortuan app settings and active in every song you open.
- **`This project`** — stored inside the `.421` song file (with **Undo** support).
- **Project overrides global:** if the same hardware knob has both an **`Everywhere`** mapping and a **`This project`** mapping, the **`This project`** mapping wins for that song without deleting your global mapping.

## Inside `Settings › MIDI controllers`

### Top toolbar & defaults
- **`MIDI learn` / `Stop learning`:** turns MIDI Learn mode on or off (`⌘L` / `Ctrl+L`).
- **`Find MIDI devices`:** shown when MIDI has not started yet; asks the system/browser for connected MIDI ports and resets retry timers.
- **`Stop all controllers` / `Start controllers`:** emergency switch (also available in the Command Palette as **`Stop all controllers (MIDI control off)`**) that immediately ignores all MIDI controller input and stops all outgoing MIDI feedback. Stays active even after restarting Fortuan until you press **`Start controllers`**.
- **`New mappings` (`Pick up` / `Scale` / `Jump`):** sets the default takeover behaviour for newly learned knobs and faders.
- **`kept` (`for every project` / `in this project`):** sets the default scope for newly learned mappings (`Shift`-clicking while learning still forces **`This project`** either way).
- **`Last message` monitor:** live readout showing the exact device, message type (`CC`, `Pitch bend`, `Note`, `Aftertouch`), channel (`1–16`), and value (`0–127` or `0–16383`) last received — handy for checking whether a knob sends absolute values or relative steps.

### Devices list
Each connected MIDI port shows:
- **`Use this device`** checkbox — untick to ignore a port completely (re-ticking also clears a session MIDI-loop halt).
- **`Control surface`** checkbox — tick this **only** for devices you want Fortuan to drive two-way (displays, button/pad LEDs, motorised faders, and **`Send back`** mapping feedback). Leave it unticked for plain keyboards and virtual MIDI buses so Fortuan never sends MIDI back into them.
  - Recognized physical surfaces (**Ableton Push 1** Live Port, **Mackie Control**, **HUI**, **Launchpad**, **APC**) automatically turn on as control surfaces when plugged in unless you explicitly unticked them before. Virtual ports (`IAC Driver`, `Network Session`, `loopMIDI`, `Cubase` buses, `Bus 1…`) are **never** auto-enabled as surfaces so they cannot cause loops.

### Mappings list & per-mapping settings (`▾`)
Filter the list by device with **`Show`**, or edit any row directly:
- **Columns:** **`Device`**, **`Message`**, **`Moves`** (displays custom `%` limits when narrowed or inverted), **`Takeover`**, **`Where`** (`Everywhere` / `This project`), **`▾`** (open details), and **`✕`** (delete).
- Click **`▾`** on any mapping to reveal its fine controls:
  - **`Range` (`0%` to `100%`):** limits the portion of the control your knob sweeps, showing the real formatted parameter values beside each box (for example, `180 Hz` to `4.2 kHz`). **Put the start higher than the end** (for example `100%` to `0%`) to **invert** the knob.
  - **`Knob`** *(CC mappings only)*:
    - **`Knob or fader`** — standard absolute `0–127` potentiometer or fader.
    - **`Endless (1 up, 127 down)`** — Two's complement relative encoder (auto-detected on the first moves in both directions after learning).
    - **`Endless (1 up, 65 down)`** — Sign-bit relative encoder (also auto-detected after moving both ways).
    - **`Endless (65 up, 63 down)`** — Binary offset relative encoder (select this manually here if your controller uses `65`/`63` steps).
  - **`Speed`** *(endless knobs only)*: **`Very fine`** (`0.25×`), **`Fine`** (`0.5×`), **`Normal`** (`1×`), **`Fast`** (`2×`), or **`Very fast`** (`4×`).
  - **`Send back`** *(absolute knobs, faders, and switches)*: sends Fortuan's current value back to motorised faders, LED rings, and lit buttons (throttled to ~30 updates/second, and follows playing **[Automation](automation.md)** every `66 ms`). Only sends when the device's **`Control surface`** box is ticked.
  - **`Learn again`:** click, then move any knob, fader, or button on any enabled controller to replace this mapping's hardware message while keeping its target, range, and scope (`Esc` cancels).

## Takeover modes explained
When a physical knob or fader sits at a different position from the control on screen (for example after loading a preset, switching tracks, or dragging with the mouse), **Takeover** decides what happens on your next move:

| Mode | What happens when you move the hardware knob | Best for |
|---|---|---|
| **`Pick up`** *(default)* | Nothing moves until your hardware knob crosses the control's current position — then it locks on smoothly | Live sets and mix rides where sudden volume or filter jumps would ruin a drop |
| **`Scale`** | The control starts moving gently right away, scaling its remaining travel toward the knob's end until they meet smoothly | Expressive synth tweaking when you want immediate response without a hard jump |
| **`Jump`** | The control snaps immediately to the hardware knob's exact position | Quick studio sound design or motorised faders that already match the screen |

*(Whenever you later move a mapped control with the mouse, automation, or another mapping, **`Pick up`** and **`Scale`** automatically re-arm so your next hardware touch catches cleanly again. Endless knobs and Note switches do not need takeover.)*

## Controller templates, `Set up by moving` & MMC transport
In the **Templates** section of **Settings › MIDI controllers**, you can turn any generic MIDI keyboard or pad controller into a smart controller whose controls follow your selection:

### Built-in templates
- **Auto-applied on first plug-in (if unmapped):** **`Akai MPK mini`** (8 knobs CC `70–77` + 16 drum pads ch. 10), **`Arturia MiniLab 3`** (8 knobs + 4 track faders + 8 drum pads), and **`Novation Launchkey`** (8 knobs CC `21–28` + 16 drum pads; faders/buttons via **`Set up by moving`**).
- **Ready for `Set up by moving`:** **`Arturia MiniLab mkII`**, **`Arturia KeyLab`**, **`Komplete Kontrol (MIDI mode)`**, **`Any controller: 8 knobs and 8 faders`**, and **`Any pad controller: 16 pads and 8 knobs`**.

### Dynamic `@` template targets
Template mappings automatically follow where you are working in the song:
- **`Selected device, knob 1–8` (`@dev:0..7`)** — controls the first 8 knobs of the active device on the selected track (bankable with Previous/Next device and Previous/Next 8 knobs).
- **`Track 1–8 volume / pan` (`@vol:` / `@pan:`)** and **`Master level` (`@ms`)** — controls 8 tracks at a time (bankable 8 tracks back/forward).
- **`Drum kit pad 1–16` (`@pad:0..15`)** — triggers the selected **[Drum kit](drum-kit.md)**'s 16 pads (`C1–D#2`) when a Drum kit track is selected, and falls back to normal instrument notes otherwise.
- **Transport & navigation buttons (`@cmd:`)** — `Play or pause`, `Stop`, `Record`, `Loop`, `Metronome`, `Undo`, `Redo`, `Previous/Next device`, `Previous/Next 8 knobs`, `Faders back/on 8 tracks`, and `Select track above/below`.

### `Set up by moving` & saving your own templates
1. Pick a template (such as **`Any controller: 8 knobs and 8 faders`**) next to your controller and click **`Set up by moving`**.
2. Fortuan prompts you one control at a time — turn or press each control once (already-assigned controls are ignored automatically). Click **`Skip`** for anything your hardware does not have, **`Finish`** to apply what you mapped so far, or **`Cancel`** (`Esc`) to abort.
3. Click **`Save as my template`**, give it a name, and press **`Enter`** — your custom template appears under **`Yours`** so you can re-apply it anytime or share the layout with another controller.
4. Click **`Remove`** to clear a device's template mappings without touching your hand-learned mappings, or **`Delete template`** to remove a saved custom template.

### MMC transport buttons
If your MIDI keyboard's **Play**, **Stop**, **Pause**, or **Record** buttons send standard **MIDI Machine Control (MMC)** SysEx messages, Fortuan responds to them automatically — no template or MIDI Learn needed.

## Working with Automation, Fast MIDI notes & loop safety
- **Recording hardware moves into Automation:** turning any MIDI-learned knob or fader counts as live hands-on input. With **[Automation](automation.md)** **`Write`**, **`Touch`** (glides back cleanly `0.4 s` after you stop turning), or **`Latch`** armed, your controller moves record straight onto the timeline; when automation recording is off, moving a learned knob triggers **Automation Override** so your live move stays where you put it.
- **Fast MIDI notes (desktop app):** plain MIDI keyboards route notes through a low-latency direct path (**Settings › Audio › Fast MIDI notes**) so keys stay tight even under heavy screen drawing. Any note you map via MIDI Learn — and any key pressed while MIDI Learn is waiting — is automatically excluded from the fast note path so mappings work reliably.
- **Automatic MIDI loop & flood guard:** Fortuan remembers every outgoing MIDI message for `50 ms` and drops matching echoes. If a port loops back `24` or more of Fortuan's own messages (or floods over `1,500` messages/second), Fortuan halts that port for the session and warns you so nothing can glitch your mix.

## Quick starting recipes

### 1. Safe live filter sweep with a sweet-spot range
1. Press **`⌘L`** (`Ctrl+L`), click your synth or **[Auto Filter](auto-filter.md)** **`Cutoff`** knob, turn a hardware knob, and press **`Esc`**.
2. Open **Settings › MIDI controllers**, make sure the mapping's **Takeover** is set to **`Pick up`**, and click **`▾`**.
3. Set **`Range`** to **`15%`** to **`78%`** (watch the live Hz readouts beside the boxes) so full counter-clockwise never completely silences the synth and full clockwise stays smooth and warm.

### 2. One-button breakdown switch (or inverted crossfade)
1. Press **`⌘L`** (`Ctrl+L`), click a **[Hall](hall.md)** or **[Delay](echo-delay.md)** **`Mix`** knob, press a drum pad or unused key on your controller, and press **`Esc`**.
2. Open **Settings › MIDI controllers**, expand **`▾`** on that mapping, and set **`Range`** to **`0%`** to **`65%`**. Every tap of the pad now cleanly toggles between completely dry and a lush `65%` wash.
3. *Bonus crossfade:* map a **fader** to Track A's volume (`0%` to `80%`) and map a second knob (or invert one target in a **[Rack](rack.md)** Macro) with **`Range`** set to **`80%`** to **`0%`** so raising the fader brings one sound down while another rises.

### 3. Map any generic USB knob/fader keyboard in 30 seconds
1. Plug in your keyboard and open **Settings › MIDI controllers**.
2. Under **Templates**, choose **`Any controller: 8 knobs and 8 faders`** next to your keyboard and click **`Set up by moving`**.
3. Turn your 8 knobs one by one, move any faders you have (click **`Skip`** for controls your keyboard lacks), then click **`Finish`**.
4. Click **`Save as my template`** so your layout is stored permanently. Now selecting any synth or effect immediately puts its first 8 knobs under your hardware knobs.

## Troubleshooting
- **My MIDI controller does not show up (macOS desktop app):** occasionally macOS CoreMIDI fails to initialize at startup. In the first 2 minutes while nothing is playing, Fortuan automatically restarts once to recover MIDI; later in a session, click **`Restart to connect MIDI`** on the warning banner (or save, quit, and reopen Fortuan). Also check that **`Stop all controllers`** is not active at the top of **Settings › MIDI controllers**.
- **My endless rotary encoder jumps wildly or barely moves:** open **Settings › MIDI controllers**, click **`▾`** on the mapping, and check **`Knob`**. Fortuan auto-detects **`Endless (1 up, 127 down)`** and **`Endless (1 up, 65 down)`** once you turn both ways, but encoders that send **`65` up / `63` down** must be switched manually to **`Endless (65 up, 63 down)`** (watch the **`Last message`** bar while turning left and right to confirm). Adjust **`Speed`** (`Very fine` to `Very fast`) to taste.
- **I used `Shift`-click for a `This project` mapping, but an extra `Everywhere` mapping appeared too:** in the current build, continuing to turn a CC knob after its first learn tick while MIDI Learn is still open can bind a second copy using the global scope. Stop turning as soon as the toast appears and press **`Esc`** (or **`⌘L`** / **`Ctrl+L`**), or delete the unwanted row in **Settings › MIDI controllers** and set **`Where`** to **`This project`**.
- **Motorised faders or LED rings do not follow Fortuan:** make sure **both** the device's **`Control surface`** checkbox (under **Devices**) and the mapping's **`Send back`** checkbox (inside **`▾`**) are ticked. Plain devices intentionally receive no outgoing MIDI to prevent feedback loops.
- **Turning a MIDI-learned CC knob while recording MIDI also recorded a CC lane into the clip:** in the current build, generic MIDI ports pass incoming CCs to MIDI clip recording before checking learned CC mappings (and a mapped **CC 64** still acts as sustain). If you only want timeline automation without clip CC data, record the MIDI notes first, then record your hardware knob pass using **[Automation](automation.md)** **`Write`/`Touch`**.
- **A mapped device knob only responds when its track is selected:** direct device-panel mappings (`fx:...`) target the active device strip (or a pinned device window). To control a track regardless of selection, map its **Mixer / header Volume or Pan**, pin the device window, or use a **Template** with dynamic **`@dev:`** / **`@vol:`** targets.
- **"Fortuan stopped listening to \<device\>: a MIDI loop":** what Fortuan sent out came straight back into its input (common with virtual MIDI buses or keyboards with Local/MIDI Thru looping back). Untick **`Control surface`** on that port (or break the external MIDI Thru loop), then untick and re-tick **`Use this device`** to re-enable it.
