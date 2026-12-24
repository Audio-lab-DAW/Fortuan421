# Sidechain: a plain-language guide

Sidechain is Fortuan's **beat-synced pumping and volume-ducking effect** — similar to classic club pump tools like Kickstart. On every `1/2`, `1/4`, `1/8`, or `1/16` note of your song, it dips the track's volume cleanly out of the way and smoothly brings it back up, keeping rolling basses clear under a four-on-the-floor kick, making pads breathe with the groove, or chopping sustained chords into a trance gate. Because it follows the song's beat grid rather than listening to another track's audio, the pump stays rock-steady even in breakdowns or when no kick is playing. It also includes two built-in parallel shaping controls (**Punch** and **Sustain**) to add snap or body before the ducking stage. Sidechain has **zero latency**, runs in both **421Thalamus** and the **web engine**, and sits under **Dynamics** in the Effects Browser and Mixer `+ Add effect` menu.

*(Want ducking that reacts to a real kick, snare, or vocal track — and stops ducking whenever that trigger track is silent? Use [Ducker](ducker.md). Want a custom multi-point pump curve, dotted/triplet rates, or free-running Hz? Use [LFO Shaper](lfo-shaper.md). Want a step-drawn rhythmic chopper or audio-rate gate? Use [Fractal](fractal.md). Want dedicated independent attack and sustain cutting? Use [Transient Shaper](transient-shaper.md).)*

(Source of every name, range, and default below: `FXDEF.side`, `FXPRE.side`, `FXSPEC.side`, `FXXTRA.side`, `mkFx2`, `vizSide`, `HND.side`, `vizHelp.side`, `DVDOCK`/`DVPIC`, `DVSTART.side`, `sbsDuck`, and `abxOpts` in `index.html`, plus `al::side::Side` in `native/engine/core/dev_side.h`. The recipes are starting points to judge by ear.)

## In Fortuan (the native app, from 1.852)
- While the song plays, a white dot runs along the curve, and the amber line above it shows how much is turned down right now, with the number in the corner.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Add Sidechain and match the rhythm to your groove:**
   - **From the Devices panel or Mixer:** click **＋ Add effect** → **Dynamics** → **Sidechain**. A new Sidechain opens on **Pump > Classic pump** (`Rate 1/4`, `Depth 80 %`, `Shape 45 %`), so a four-on-the-floor kick groove starts pumping immediately.
   - **From Sub (`Duck to kick`):** if your bass uses [Sub](sub.md), clicking **Duck to kick** on Sub's **Tone** tab adds Sidechain automatically and draws a dashed cyan cable from your kick track in the Mixer.
   - **From a Mixer cable:** drag from a kick track's cable dot onto a bass or pad track and pick **`<Track> pumps in time with the song`**. This marks the kick track visually with a cyan cable (right-clicking the cable later even lets you swap to a real audio-triggered [Ducker](ducker.md) with **Make it a real duck**).
2. **Watch the live curve (and drag right on the display):**
   - The blue curve shows **one full bar (4 beats)** of volume movement, with vertical grid lines for each step and a **white moving dot** tracing where the playhead is on the curve right now.
   - Drag **up or down** on empty space in the display to adjust **Depth**, and **left or right** to adjust **Shape** (how fast the volume climbs back up).
   - Hover the orange **Punch** dot on the left edge and drag up/down to add or trim attack snap.
3. **Keep the card compact or open all controls:**
   - Sidechain opens **folded** so the pump curve fills the card. Hover over the display to reveal the **bottom dock** (or switch to **On the picture** mode for chips right beside the handles), or click **Params** in the header to keep all four controls (**Depth**, **Shape**, **Punch**, **Sustain**) open on the side.

Tips:
- **Stays locked through tempo changes and freezes:** if you **Freeze** a track that uses Sidechain, Fortuan automatically keeps Sidechain (and any effects after it) **live** so the pump always stays locked to your song's beat grid. In **421Thalamus**, songs with tempo maps follow every tempo change automatically, and offline exports align to the exact bar/beat start.
- **No external trigger needed — and no feedback loops:** because Sidechain follows the song's clock instead of routing audio from another track, you can drop it anywhere (including groups or return tracks) with zero routing setup.

## What each control does, in sound terms

### Header & toolbar
- **On / off (`⏻`):** bypasses Sidechain cleanly.
- **Preset:** chooses from **23 built-in presets** grouped into **Pump**, **Gentle**, **Bass**, **Gate**, **Shape the sound**, and **Psytrance**.
- **Rate** (`1/16`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`, default `1/4`), the choice under Depth: how often the volume dip repeats, locked to your song's BPM:
  - **`1/4`** — once every beat (standard four-on-the-floor kick pump).
  - **`1/2`** — once every half bar (slow, sweeping swells for ambient and half-time pads).
  - **`1/8`** — twice per beat (moving pads, off-beat pulse, or 8th-note trance gates).
  - **`1/16`** — four times per beat (classic rapid 16th-note trance gate or shimmer chop).
- **Params:** shows or hides the parameter panel next to the live curve.

### Ducking curve
- **Depth** (`0` to `100 %`, default `80 %`): how far the volume drops at the start of every step.
  - **`0 %`** — no ducking at all (useful when using Sidechain purely for **Punch** / **Sustain**).
  - **`30–50 %`** — subtle breathing (`~3–6 dB` dip) that opens room for a kick without an obvious pumping effect.
  - **`70–85 %`** — classic dance/house pump.
  - **`100 %`** — drops to complete silence right on the beat (ideal for zero-clash rolling bass or sharp trance gates).
- **Shape** (`5` to `100 %`, default `45 %`): what share of each step the volume takes to climb back to full level along a smooth curved recovery (fast initial rise that eases gently into `100 %`).
  - **Low values (`8–25 %`)** — snaps back quickly after the beat: great for tight psytrance rolling bass gaps (leaving 16th-note bass hits clean right after the kick) or punchy staccato gates.
  - **Medium values (`35–55 %`)** — classic rhythmic dance pump.
  - **High values (`65–100 %`)** — slow, flowing swells that climb across most or all of the beat.

### Parallel transient & body shaping (runs before the duck)
- **Punch** (`−100` to `+100 %`, default `0 %`): shapes the front-end hit of the sound before it enters the ducking stage.
  - **Positive (`+1` to `+100 %`):** blends in a hard, slow-attack parallel compressor (`30 ms` attack) that lets each initial transient poke through while clamping the tail — adding crisp snap and weight to drums, plucks, and synth stabs.
  - **Negative (`−1` to `−100 %`):** pulls back the dry body level to soften or rebalance the signal (best used alongside positive **Sustain** to bring the compressed tail forward).
- **Sustain** (`−100` to `+100 %`, default `0 %`): shapes the body and tail of the sound before ducking.
  - **Positive (`+1` to `+100 %`):** blends in a fast-attack parallel compressor (`1 ms` attack, `250 ms` release) that catches peaks and lifts the sustain and decay — making pads, basses, and drum rooms feel thicker and fuller.
  - **Negative (`−1` to `−100 %`):** trims the dry body level (pairs well with positive **Punch** in presets like **Drum snap** to tighten tails while keeping the attack loud).

### Built-in presets (23)
- **Pump (7):**
  - **Classic pump** (`1/4`, `Depth 80 %`, `Shape 45 %`) *(initial preset)* — classic beat pump recovering over half the beat.
  - **Subtle pump** (`1/4`, `Depth 50 %`, `Shape 55 %`) — gentle space for the kick without obvious pumping.
  - **Hard EDM** (`1/4`, `Depth 100 %`, `Shape 35 %`, `Punch +10 %`) — full dip on every beat with fast big-room snap back.
  - **Punchy** (`1/4`, `Depth 70 %`, `Shape 30 %`, `Punch +40 %`, `Sustain −10 %`) — quick dip with added transient snap.
  - **Smooth 1/8** (`1/8`, `Depth 55 %`, `Shape 60 %`) — soft eighth-note pulse for moving pads.
  - **Duck with more sustain** (`1/4`, `Depth 80 %`, `Shape 60 %`, `Punch −30 %`, `Sustain +40 %`) — ducks on the beat and lifts the body between beats.
  - **Half-bar swell** (`1/2`, `Depth 70 %`, `Shape 80 %`) — slow dip and swell every half bar.
- **Gentle (4):**
  - **Light breathe** (`1/4`, `Depth 35 %`, `Shape 60 %`) — light quarter-note lift for chords and pads.
  - **Vocal make-room** (`1/4`, `Depth 30 %`, `Shape 50 %`) — small soft dip so the kick cuts through a vocal.
  - **Pad breathe** (`1/4`, `Depth 40 %`, `Shape 70 %`, `Sustain +20 %`) — soft, long swell with fuller pad body.
  - **Long swell 1/2** (`1/2`, `Depth 65 %`, `Shape 80 %`, `Sustain +10 %`) — slow half-bar swell for ambient parts.
- **Bass (2):**
  - **Bass under the kick** (`1/4`, `Depth 90 %`, `Shape 25 %`, `Sustain −20 %`) — deep dip recovering in one 16th so bass clears the kick.
  - **Bass, short and tight** (`1/4`, `Depth 75 %`, `Shape 20 %`, `Sustain −30 %`) — shorter, tighter dip with leaner tail.
- **Gate (4):**
  - **Trance gate 1/8** (`1/8`, `Depth 95 %`, `Shape 30 %`) — chops pads or chords into crisp 8ths.
  - **Trance gate 1/16** (`1/16`, `Depth 100 %`, `Shape 20 %`) — classic rapid 16th-note trance gate.
  - **Chop 1/16, short** (`1/16`, `Depth 100 %`, `Shape 8 %`) — tighter 16th chops with quick snap-back.
  - **Ghost 1/8** (`1/8`, `Depth 50 %`, `Shape 55 %`) — subtle 8th-note motion on atmospheres.
- **Shape the sound (2):**
  - **Drum snap** (`Depth 0 %`, `Punch +70 %`, `Sustain −30 %`) — pure transient boost and tighter tail, no ducking.
  - **Fat sustain** (`Depth 0 %`, `Punch −10 %`, `Sustain +70 %`) — pure sustain lift for bigger tails, no ducking.
- **Psytrance (4):**
  - **Rolling bass gap (145)** (`1/4`, `Depth 100 %`, `Shape 25 %`) — silent on the kick and fully back within one 16th note.
  - **Rolling bass, light 3 dB** (`1/4`, `Depth 35 %`, `Shape 15 %`) — short, gentle low-end carve gone before the first bass 16th.
  - **Pad under the kick** (`1/4`, `Depth 60 %`, `Shape 40 %`) — steady medium pump keeping pads clear in a drop.
  - **Lead 1/16 shimmer gate** (`1/16`, `Depth 45 %`, `Shape 60 %`) — soft 16th-note rolling shimmer on leads and pads.

## Four quick recipes (starting points)

1. **Clean psytrance rolling bass under a 4-on-the-floor kick.** Put Sidechain at the end of your bass track and load **Psytrance > Rolling bass gap (145)** (`Rate 1/4`, `Depth 100 %`, `Shape 25 %`). The bass drops completely on the kick's downbeat and is back to full level by the first off-beat 16th. If the first bass note still sounds slightly dipped, trim **Shape** down toward `15–20 %` (or try **Rolling bass, light 3 dB** for a subtler carve).
2. **Classic house / EDM pumping pad or chord bus.** Put Sidechain on your pad track (or synth group) and start on **Pump > Classic pump** (`Rate 1/4`, `Depth 80 %`, `Shape 45 %`). For a harder big-room suck, raise **Depth** to `95–100 %` and shorten **Shape** to `30–35 %`; for lush, subtle motion during a breakdown, pull **Depth** down to `35–45 %` and lengthen **Shape** to `65–75 %`.
3. **Instant 16th-note trance gate on a sustained synth.** Hold a long chord on a pad or lead, add Sidechain, and load **Gate > Trance gate 1/16** (`Rate 1/16`, `Depth 100 %`, `Shape 20 %`). Lower **Shape** toward `8–12 %` for a tighter percussive slice, or lower **Depth** to `45–60 %` (**Psytrance > Lead 1/16 shimmer gate**) for a smoother pulsing shimmer. Follow it with [Echo delay](echo-delay.md) or [Space reverb](space-reverb.md) for wide rhythmic tails.
4. **Extra drum punch or fuller room tail (no pumping).** Drop Sidechain on a drum track and pick **Shape the sound > Drum snap** (`Depth 0 %`, `Punch +70 %`, `Sustain −30 %`) to make kicks and snares hit harder, or **Fat sustain** (`Depth 0 %`, `Punch −10 %`, `Sustain +70 %`) to pull up cymbals and room body.

## If it does not sound right
- **The track keeps pumping during a breakdown when the kick stops:** Sidechain follows the song's beat clock rather than the kick's audio — that is how it works on purpose. Automate **Depth** down (or bypass Sidechain) in breakdowns, or right-click its cyan Mixer cable and choose **Make it a real duck** to switch to [Ducker](ducker.md), which ducks only when the kick actually plays.
- **The first note after the kick sounds cut off or sluggish:** lower **Shape** toward `15–25 %` so the volume finishes recovering before the next 16th-note hit, or lower **Depth** slightly so the attack isn't muted completely.
- **Dragging the blue `Depth · release` dot makes Depth jump unexpectedly:** drag on empty space inside the display instead (up/down for **Depth**, left/right for **Shape**), or use the **Depth** slider in the bottom dock / **Params** rail.
- **Turning both `Punch` and `Sustain` far negative makes the track very quiet (or flips phase):** negative **Punch** and **Sustain** reduce the dry signal's gain so positive settings on the other control stand out; avoid setting both below `−60 %` at once. For true independent attack or sustain reduction, use [Transient Shaper](transient-shaper.md).
- **I need dotted, triplet, or custom drawn pump shapes:** Sidechain's **Rate** menu sticks to straight `1/2`, `1/4`, `1/8`, and `1/16` steps and one smooth curve. For custom curves, dotted/triplet sync, or free Hz rates, use [LFO Shaper](lfo-shaper.md).
