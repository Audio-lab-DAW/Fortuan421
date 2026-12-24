# Space reverb: a plain-language guide

Space reverb is an all-purpose stereo reverb covering everything from tight rooms and bright vocal plates to concert halls, techno kick rumbles, and 8-second dark washes. It combines a fast convolution tail with **Pre-delay** (free milliseconds or tempo-synced notes), **Damping**, input **Low cut**, built-in **Duck**ing, and an optional **High quality** room mode that adds fourteen early reflections and a natural swell-in. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and sits under **Space & time** in the track **＋ Add effect** menu (and **Delay & space** in the Effects browser).

*(Want algorithmic Hall/Plate modulation, octave-up Shimmer, or an infinite Freeze button? Use [Hall](hall.md). Want a huge reverb tail filtered to your song key, chord lane, or MIDI track so decays never clash? Use [Keystone](keystone.md). Want real room impulse files or True stereo? Use [Convolution Reverb](convolution-reverb.md).)*

(Source of every name, range, and default below: `FXDEF.reverb`, `FXPRE.reverb`/`FXSPEC.reverb`, `vizRev`, `HND.reverb`, `DVSTART.reverb`/`DVDOCK`/`DVPIC.reverb`, and `SND-15` (`sndRvIr`/`sndRvPre`/`sndRvSel`/`sndRvDefs`) in `index.html`, plus `rvb::SpaceReverb` in `native/engine/core/dev_reverb.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app)
- **Pre-delay in** sets the wait before the room answers as a note value of the song's tempo, a second at most. The Pre-delay dial rests then, and the point on the picture goes from one note value to the next.

## The idea in one minute
1. **Drop Space reverb onto a track (or a return track) and pick a space.** A newly added Space reverb opens on **Init > Default settings** (`Decay: 2.2 s`, `Pre-delay: 15 ms`, `Damping: 6000 Hz`, `Low cut: 120 Hz`, `Mix: 25%`, `Duck: 0%`). Open the **Preset** menu in the header (or click **`‹` / `›`**) to browse **36 built-in presets** across eight styles.
2. **Read the live display:**
   - **Time grid:** faint vertical lines spaced every `0.5 s` so you can see the length of the tail at a glance.
   - **Live spectrum:** a soft purple spectrum of the wet reverb tail behind the curves whenever audio rings out.
   - **White start bar (left):** marks where **Pre-delay** ends and the reverb tail starts.
   - **Purple curve (`lows`):** the full-band decay envelope (`0` to `−60 dB` over **Decay** seconds). It brightens in real time with the loudness of the wet tail.
   - **Cyan curve (`highs`):** shows how much faster the high frequencies die away as you lower **Damping** — pulling **Damping** down slides the cyan curve inward to the left.
   - **Top-left readout:** shows `Decay … s · pre … ms`.
3. **Folded by default:** Space reverb opens with its side rail tucked away so the decay curves fill the panel, with a hover-reveal bottom dock and **On-the-picture** control chips (`Pre-delay`, `Decay`, `Damping`, `Mix`, and `Low cut`). Click the **eye** button in the top-right header whenever you want the full side rail (including **Duck**, **High quality**, and **Gain**).

Tips:
- **Use High quality for realistic rooms:** when the project or device **Quality** is set to **High quality**, Space reverb replaces the instant tail with a smooth `18 ms` build-up preceded by **14 staggered stereo early reflections**, giving a richer, more three-dimensional room at the exact same loudness.
- **Keep vocals and leads upfront with Pre-delay + Duck:** adding `20–50 ms` of **Pre-delay** (or a `1/16` synced gap) lets the dry attack arrive first, and raising **Duck** (`35–65%`) steps the tail back while notes play so it blooms cleanly in the spaces between them.
- **Keep the mix clean with Low cut:** **Low cut** sits **before** the reverb tail. Raising it to `200–500 Hz` stops bass and low mids from ever entering the space and turning muddy.
- **Mix keeps some dry signal even at 100%:** as you raise **Mix** from `0%` to `100%`, the wet tail rises smoothly while the dry signal tapers from full level down to half level (`−6 dB`), never dropping completely to zero. That makes Space reverb effortless as an insert on a track; if you want a 100%-wet-only return reverb with zero dry bleed, use [Hall](hall.md) or [Convolution Reverb](convolution-reverb.md) at `100%` Mix.

## Direct picture handles
- **White dot at the top of the start bar (drag left / right):** sets **Pre-delay** (`0 ms` to `200 ms`).
- **Purple dot at the bottom of the outer curve (drag left / right):** sets **Decay** (`0.3 s` to `8.0 s`).
- **Cyan dot near the bottom of the inner curve (drag left / right):** sets **Damping** (`1000 Hz` to `20000 Hz`).
- **Green dot on the right edge (drag up / down):** sets **Mix** (`0%` to `100%`).
- **Small orange dot at the bottom-left (drag left / right):** sets **Low cut** (`20 Hz` to `1000 Hz`).
- **Drag the background (away from dots):** dragging near the white start line adjusts **Pre-delay**; dragging anywhere else adjusts **Decay**.

*(Note: when **Pre-delay sync** is set to a musical note instead of **Free (ms)**, the audio follows the synced note length, while the picture and white start dot still display the free millisecond value. Switch **Pre-delay sync** back to **Free (ms)** to hear changes from dragging the Pre-delay dot or slider.)*

## What each control does, in sound terms

### Header
- **Preset** (`‹` / `›` arrows and menu): 36 ready-made spaces across eight categories (**Init**, **Rooms**, **Plates**, **Halls**, **Chambers**, **Creative**, **Dance**, **Psytrance**). Presets set `Decay`, `Pre-delay`, `Damping`, `Low cut`, `Mix`, and `Duck` (reset to `0%`), while keeping your current **Pre-delay sync** setting.
- **Pre-delay sync** (`Free (ms)`, `1/16`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`): locks the gap before the reverb tail to a note value at the project tempo (up to `1 s` maximum). Choose **Free (ms)** to use the `0–200 ms` **Pre-delay** slider instead.
- **Quality (High quality / Classic)** *(rail quality chip)*: **Classic** uses a smooth, instant stereo exponential tail; **High quality** adds an `18 ms` build-up and 14 early reflections so the space feels like real walls around the instrument without changing volume.

### Side-rail controls (hover the bottom dock or click the eye button)
- **Damping** (`1000 Hz` to `20000 Hz`, default `6000 Hz`, dial): controls how quickly high frequencies fade away inside the reverb tail. Lower values (`2500–4500 Hz`) sound warm, velvety, and dark like a wooded hall or vintage plate; higher values (`9000–16000 Hz`) keep airy sheen and bright sizzle on snares, claps, and pads.
- **Decay** (`0.3 s` to `8.0 s`, default `2.2 s`, slider): how long the tail takes to drop by 60 dB. Under `0.8 s` adds natural room glue without an obvious tail; `1.2–2.5 s` fits vocals, snares, and synth leads; `3.0–8.0 s` builds huge halls, pads, and washes. In **421Thalamus**, changing **Decay** or **Damping** crossfades smoothly into the new tail over `120 ms` with no click.
- **Pre-delay** (`0 ms` to `200 ms`, default `15 ms`, slider): silent gap before the reverb starts (when **Pre-delay sync** is **Free (ms)**). `0–10 ms` pushes the sound back into the room; `20–50 ms` separates the dry attack from the tail so vocals and drums stay punchy and clear; `60–120 ms` suggests a huge arena or deliberate slap.
- **Low cut** (`20 Hz` to `1000 Hz`, default `120 Hz`, slider): high-pass filter before the reverb tail. Raise to `200–500 Hz` for crisp vocals, leads, and sends; keep low (`20–80 Hz`) only when you want sub-bass weight in the tail (such as a techno kick rumble).
- **Mix** (`0%` to `100%`, default `25%`, slider): blends the wet reverb tail against the dry signal (`0%` = dry only; `100%` = full wet tail plus half-level dry).
- **Duck** (`0%` to `100%`, default `0%`, slider): lowers the wet reverb tail automatically while dry audio plays (`3 ms` attack, `250 ms` release) and swells it back up in the gaps. Bypassed completely at `0%`.
- **Gain** (`−24 dB` to `+24 dB`, default `0 dB`, vertical bar on the far right): final output trim for the whole device. Double-click to reset to `0 dB`.

### Built-in presets (36)
- **Init (1):** Default settings.
- **Rooms (6):** Small room, Drum room, Tight ambience, Wooden room, Vocal booth air, Slap room.
- **Plates (5):** Vocal plate, Snare plate, Bright plate, Dark plate, Vintage plate.
- **Halls (6):** Concert hall, Big hall, Warm hall, Arena, Cathedral, Vocal ballad.
- **Chambers (3):** Chamber, Stone chamber, Tiled bathroom.
- **Creative (8):** Big and short (gated feel), Bright long pad, Ambient wash, Dark drone, Spring-like, Lo-fi room, Longest tail, 8 s, Snare tail huge.
- **Dance (2):** Techno rumble, Dub chamber.
- **Psytrance (5):** Psy space, Lead, 1/64 pre-delay, Clap tail 1/8, Vocal sample, two bars, Atmosphere wash.

## Four quick recipes (starting points)

1. **Clear, upfront vocal plate.** Load **Plates > Vocal plate** (`Decay 1.6 s`, `Pre-delay 20 ms`, `Damping 9000 Hz`, `Low cut 200 Hz`, `Mix 22%`), turn **Quality** to **High quality**, open the side rail, and raise **Duck** to **`45%`** and **Low cut** to **`300 Hz`**. The vocal stays right in front of the mix while the bright plate blooms between phrases.
2. **Tight psytrance lead space.** Load **Psytrance > Lead, 1/64 pre-delay** (`Decay 1.6 s`, `Pre-delay 26 ms`, `Damping 7000 Hz`, `Low cut 400 Hz`, `Mix 16%`), or set **Pre-delay sync** to **`1/16`** for a tempo-locked gap on faster melodies. Add **`30–40%` Duck** so fast 16th-note runs never wash out.
3. **Punchy snare or clap room.** Load **Plates > Snare plate** (`Decay 1.2 s`, `Pre-delay 8 ms`, `Damping 12000 Hz`, `Low cut 250 Hz`, `Mix 25%`) — or **Psytrance > Clap tail 1/8** for a shorter `0.6 s` burst — and enable **High quality** so the 14 early reflections add crisp drum-room body right behind the hit.
4. **Dark techno kick rumble (on a return track).** Send your kick to a return track with Space reverb, load **Dance > Techno rumble** (`Decay 3.0 s`, `Pre-delay 0 ms`, `Damping 2200 Hz`, `Low cut 20 Hz`, `Mix 40%`), raise **Mix** to **`85–100%`**, then place a [Filter](filter.md) (`100–160 Hz` low-pass) and [Ducker](ducker.md) (sidechained from the kick) after it to carve a pulsing sub rumble between every kick hit.

## If it does not sound right
- **The reverb washes out the vocal or lead:** open the rail and raise **Duck** (`35–65%`), increase **Pre-delay** (`25–45 ms`), raise **Low cut** (`250–500 Hz`), and lower **Damping** (`4000–6500 Hz`) so the tail sits behind the dry sound.
- **Moving the Pre-delay slider or white dot does not change the sound:** check **Pre-delay sync** in the header — if it is set to a note value (such as `1/16` or `1/8`), it overrides the millisecond slider and handle (and switching presets leaves **Pre-delay sync** as it was). Set **Pre-delay sync** back to **Free (ms)** to control pre-delay freely.
- **The low end sounds muddy:** raise **Low cut** to `200–450 Hz` so kick and bass energy stays out of the reverb tail.
- **I put Space reverb on a return track at 100% Mix, but I still hear the dry signal:** by design, Space reverb keeps half of the dry signal (`−6 dB`) even at `Mix: 100%`. For a completely wet-only return bus, switch to [Hall](hall.md) or [Convolution Reverb](convolution-reverb.md) at `100%` Mix.
- **I hear a small pause or rebuild when dragging Decay or Damping in the web engine:** in the web engine, the impulse buffer rebuilds `120 ms` after you stop moving **Decay** or **Damping**. In **421Thalamus** (desktop app), the old and new tails crossfade smoothly over `120 ms`.
