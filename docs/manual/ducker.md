# Ducker: a plain-language guide

Ducker is Fortuan's dedicated audio-rate **sidechain ducker**. It automatically turns the current track down every time another **trigger track** plays — like a bassline or pad stepping cleanly out of the way of a kick, a music bed lowering under a voice, or reverb and delay tails tucking behind each beat. Unlike the tempo-locked **Sidechain** (pump) effect, Ducker listens to the trigger track's real audio, tapped **after its effects and before its fader** (so even a muted or silent-fader "ghost" kick track still triggers it), and renders identically in offline exports. It runs in both 421Thalamus and the web engine, and sits in the **Dynamics** group of the Effects browser.

(Source of every name, range, and default below: the Ducker device, Sidechain window, presets, tooltips, and `al-abxduck` core in `index.html`, and the native engine in `native/engine/core/dev_nb.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.851)
- The upper part shows one duck over the time: this track falls when its trigger hits, stays down and comes back. Drag the end of the floor up and down for **Amount** and sideways for **Hold**, the ring at the fall for **Attack**, the point where it is back for **Release**, the ring half way up for **Curve**, and the ring left of the hit for **Look-ahead**. Short times get more room than long ones.
- The middle part is the trigger. Drag the dashed line for **Trigger level**: only what stands above it ducks. While the song plays you see the last four seconds, the trigger filled and how far it ducks as a line, with the numbers beside it.
- The lowest part is what the Ducker hears of the trigger: everything, the lows, one band, the highs, or 32 bands that go down by themselves. Click the words to choose, drag the point for the **Focus** frequency. With **Only this band** a second line shows which part of this track goes down, and **Band Q** makes it narrower.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Wire a trigger in one drag (or pick it on the device):**
   - **Mixer cable (fastest):** in the Mixer, drag from the cable dot of the trigger track (for example, **Kick**) onto the track that should duck (for example, **Bass** or **Pad**), and choose **`<Track> ducks when <Trigger> plays`**. Fortuan adds a Ducker and opens its floating **Sidechain window** right on the cable.
   - **Device button:** add **Ducker** to the track you want to duck, click **Trigger** to pick which track drives it, and click **Window** whenever you want to open the floating Sidechain window in the mixer.
   - **Built-in shortcuts:** return tracks have a one-click **Duck under Kick** switch (on the return's header device and in its mixer Output menu, or via **`Duck under <Trigger>, tuned for tails`** on a mixer cable) that sets up a fast 16th-note tail ducker automatically. Clicking a frequency clash cable in the Mix Map also offers **`Duck <track> under <louder track> in this band`** to duck only the clashing range.
2. **Read the live picture (and the stopped preview):**
   - **While playing (device & Sidechain window):** the **filled shape** (in the trigger track's colour) shows how loud the trigger track is (`0` to `−60 dB`), the **dashed line** marks **Trigger level**, and the **red reduction trace** shows how far this track is ducking (with a live dB readout at the top right and `max <dB> in 4 s`).
   - **While stopped (Sidechain window):** shows a clean **preview curve** of one trigger hit with **attack**, **hold**, and **release** segments marked along the bottom and the target dB dip (or `silent` at `100 %`) at the top right.
3. **Use the floating Sidechain window for quick tuning:** drag its title bar to place it anywhere over the mixer (saved per cable with your project; double-click the title bar to snap it back). Its header and footer let you **Swap** direction (flip which track ducks which), **Pause / Turn on** the ducking, open **Presets**, click **Hear it** to audition the trigger, jump to **Show device**, or **Remove** the sidechain (with an 8-second **Undo** bar).

Tip: Fortuan automatically guards against feedback loops — you cannot trigger a Ducker from a group or track that already receives audio from the current track.

## What each control does, in sound terms

### Depth, trigger, and recovery shape
- **Duck amount** *(shown as `Duck <track>` in the Sidechain window, `0 to 100 %`, default `70 %`)*: how far this track drops when the trigger plays. `0 %` does nothing, `50 %` lowers the track by about `6 dB`, `70 %` by about `10.5 dB`, `90 %` by `20 dB`, and `100 %` drops it to complete silence.
- **Trigger level** (`−60 to 0 dB`, default `−30 dB`): how loud the trigger track must be before ducking starts (shown as the dashed line across the display, with a smooth `6 dB` transition zone). Lower it to catch quieter hits or tails; raise it so only the loudest hits trigger a dip.
- **Trigger gain** *(shown as `<Trigger> level` in the Sidechain window, `−24 to +24 dB`, default `0 dB`)*: boosts or trims the trigger signal before the detector measures it — useful when your trigger track is very quiet or very hot, without changing how loud the trigger sounds in your mix.
- **Curve** (`−100 to +100 %`, default `0 %`): shapes how the track climbs back to full volume during **Release**.
  - **`0 %` (centre):** straight, even recovery.
  - **Negative (`−100 to −1 %`, left):** recovers quickly at first and then eases gently into full level (smooth, natural breathing).
  - **Positive (`+1 to +100 %`, right):** stays held down longer and snaps back up late (tight, punchy club pump).

### Timing controls
- **Attack** (`0 to 50 ms`, default `1 ms`): how fast this track drops once the trigger crosses **Trigger level**. `0 ms` is instant; `1–3 ms` is tight on kicks and basses; `8–20 ms` gives a softer dip for pads and music under vocals.
- **Hold** (`0 to 500 ms`, default `30 ms`): how long this track stays fully ducked after the trigger falls back down, before **Release** starts. Keep it short (`10–40 ms`) for tight drum-and-bass space, or longer (`100–200 ms`) so music doesn't jump up between words of a voice.
- **Release** (`10 to 1500 ms`, default `200 ms`): how long the track takes to return to full volume. Fast settings (`50–120 ms`) keep 16th-note rolling bass lines clear; medium settings (`180–320 ms`) create an audible rhythmic pump; slow settings (`400–600 ms`) feel smooth and unobtrusive on pads or vocal beds.
- **Look-ahead** (`0 to 10 ms`, default `0 ms`): starts the duck slightly *before* the trigger hit arrives so sharp transients (like a kick's click) stay completely clean with zero overlap. Delays this track by the same few milliseconds, and Fortuan automatically delays the other tracks to keep everything locked in time.

### Detector, spectral focus, and auditioning
- **Listen to** (`Everything` *(default, called `All` in the Sidechain window)*, `Lows (kick, bass)`, `One band`, `Highs (hats, snare)`, `Spectral (32 bands)`): chooses which part of the trigger track drives the ducking:
  - **Everything (`All`):** reacts to the whole trigger track.
  - **Lows (`Lows (kick, bass)`):** listens only below **Focus** — ideal when triggering from a kick or a full drum bus so cymbals and snares don't cause unwanted dips.
  - **One band (`Band`):** listens only around **Focus** — ideal for isolating a snare/clap (`~1.8 kHz`) or the presence of a voice (`~1.5 kHz`).
  - **Highs (`Highs (hats, snare)`):** listens only above **Focus** — useful for ducking under hi-hats or bright percussive clicks.
  - **Spectral (32 bands):** divides the audio into **32 frequency bands** (`20 Hz` to `20 kHz`) and ducks **only the bands where the trigger is playing** — so a kick carves out only the low-end space beneath itself while the upper harmonics of a bass or synth stay completely untouched. Adds one analysis frame of latency (`1024` samples, about `21 ms` at `48 kHz`, or `2048` samples above `64 kHz`), automatically compensated across the mix.
- **Focus** (`30 to 8000 Hz`, default `120 Hz`): sets the filter frequency used by **Lows**, **One band**, and **Highs**.
- **Only this band** *(button in the Sidechain window, shown when **Listen to** is `Band` or when enabled)*: ducks **only the frequency band around Focus** on this track while leaving the rest of the track untouched (also turned on automatically by the Mix Map's band-clash fix).
- **Hear the trigger** *(shown as `Hear it` in the Sidechain window, default `Off`)*: temporarily routes the filtered trigger signal through this track's output so you can hear exactly what the detector hears while tuning **Listen to**, **Focus**, and **Trigger gain**. Turn it back off when done.

*(Engine note: **Duck amount**, **Trigger level**, **Trigger gain**, **Attack**, **Hold**, **Release**, **Curve**, **Look-ahead**, **Listen to** (`Everything`, `Lows`, `One band`, `Highs`), **Focus**, **Hear the trigger**, and the live display all run in both 421Thalamus and the web engine. The two specialist frequency-selective modes — **Spectral (32 bands)** and **Only this band** — currently run in the web engine's `al-abxduck` processor; in 421Thalamus, `Spectral (32 bands)` listens to the lows with full-band ducking, and `Only this band` ducks the full track.)*

### Presets (14 built-in)
- **Ducking:** Kick ducks (tight), Big pump, Soft breathe, Duck under a voice, Bass under kick (fast), Bass under kick (spectral).
- **More:** House pump, Hard, gate-like, Reverb under the kick, Delay under a vocal, Room for the clap.
- **Psytrance:** Rolling bass under the kick, Rolling bass, light 3 dB, Pads and atmospheres.

## Four quick recipes (starting points)

1. **Tight rolling bass under the kick (clean low end, zero clash).** Drag a mixer cable from **Kick** to **Bass**, pick **`Bass ducks when Kick plays`**, and load **Psytrance > Rolling bass under the kick** (**Duck amount `100 %`**, **Attack `0 ms`**, **Hold `30 ms`**, **Release `70 ms`**, **Look-ahead `2 ms`**, **Listen to `Lows`** at **`100 Hz`**). Want to keep the bass's bright mid/top grit playing right through the kick? Try **Ducking > Bass under kick (spectral)** (**Listen to `Spectral (32 bands)`**) instead.
2. **Classic pumping pad or synth chords.** Load **Ducking > Big pump** (or **More > House pump**): **Duck amount `85–95 %`**, **Attack `1 ms`**, **Hold `20–40 ms`**, **Release `260–320 ms`**, and **Curve `+25 to +30 %`** so the pad stays tucked under the kick and then surges back on the off-beat.
3. **Clear vocals over a music bed or vocal delay.** Trigger from your **Vocal** track and load **Ducking > Duck under a voice** (or **More > Delay under a vocal**): **Listen to `Band`** around **`1500 Hz`**, **Attack `10–15 ms`**, **Hold `120–150 ms`**, **Release `500–600 ms`**, **Curve `−20 %`**, **Look-ahead `5 ms`**. Tap **Hear it** briefly to check that the voice sits clearly above **Trigger level**, then turn **Hear it** off.
4. **Dry, punchy kicks with huge reverb returns.** Select your **Reverb** return track and click **Duck under Kick** (or drag a cable from **Kick** to the return and pick **`Duck under Kick, tuned for tails`**). Fortuan sets **Duck amount `70 %`**, **Attack `0.5 ms`**, **Hold `0 ms`**, and locks **Release** to one `1/16` note at your song tempo so the kick stays dry and the reverb blooms immediately between beats.

## If it does not sound right
- **Nothing ducks at all:** make sure a **Trigger** track is selected, then check the live display while playing — if the filled trigger shape stays below the dashed line, lower **Trigger level** or raise **Trigger gain**.
- **I hear the trigger track instead of the track being ducked:** **Hear the trigger** (`Hear it`) is switched on. Turn it off to return to normal playback.
- **A tiny click or low-end thump leaks through at the start of every kick:** raise **Look-ahead** to **`1–3 ms`** with **Attack** at **`0–1 ms`** so the duck finishes just before the kick hits.
- **The ducking triggers on snare or hi-hats instead of just the kick:** switch **Listen to** to **Lows** and set **Focus** around **`100–120 Hz`** (use **Hear it** to confirm you only hear the kick's thump).
- **The track I want isn't available as a Trigger (or the cable option is disabled):** the current track already feeds audio into that track (via a group, a send, or another sidechain), so Fortuan blocks the link to prevent a feedback loop.
