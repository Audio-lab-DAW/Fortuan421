# Blur: a plain-language guide

Blur turns any sound into a swirling stereo cloud, frozen pad, soft haze, or tight rhythmic loop stutter. Inside, it feeds your audio into four uneven stereo delay lines (`1×`, `1.31×`, `1.73×`, and `2.07×` your **Size**, gently wobbled by a slow modulation) that loop back through a warm low-pass filter (`Tone`). Short **Size** with low **Blur** repeats crisp rhythmic stutters; long **Size** with high **Blur** smears sharp hits into a smooth, dreamlike wash; and high **Hold** freezes chords or notes into an almost endless pad. It runs in both **421Thalamus** and the web engine with **zero reported latency**, and sits in **Space & time** (in the track **＋ Add effect** menu) and **Delay & space** (in the Effects browser).

*(Want pitched granular clouds with reverse and scatter? Use [Clouds](clouds.md). Want a traditional room, hall, or plate reverb? Use [Hall](hall.md) or [Convolution Reverb](convolution-reverb.md). Want tempo-synced tape echoes? Use [Echo Tape](echo-tape.md).)*

(Source of every name, range, and default below: the Blur panel, presets, display, handles, and web node in `index.html`, and the native engine in `native/engine/core/dev_fx2.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or shape the ring.** A newly added Blur loads **Smear > Soft smear** (`Size: 0.35 s`, `Blur: 70%`, `Hold: 40%`, `Tone: 5000 Hz`, `Mix: 40%`). Open **Preset** for 23 starting points across **Smear**, **Pad and freeze**, **Texture**, **Rhythm**, and **Psytrance**.
2. **Read the live orbiting ring display:**
   - **90 teal-to-violet dots** orbit around a central ring.
   - **Orbit speed** follows **Size** — fast orbits mean tiny loop slices, slow orbits mean long, drifting clouds.
   - **Dot scatter and dot size** follow **Blur** and pulse outward with the live wet audio level.
   - **Trail glow** follows **Hold** — at low Hold only the front of the ring glows; near `99%` the whole ring stays lit.
   - The bottom strip shows the live loop length in milliseconds (`loop 350 ms · hold 40% · drag ↔ size · ↕ blur`).
3. **Closed by default (`display-first`):** Blur opens with its side rail tucked away. Drag the three coloured dots (or drag anywhere on the ring), hover over the display for the bottom dock (or use the anchored chips in **On the picture** view), or click the **eye** button in the top-right corner of the header to open all five controls.

Tips:
- **Dry signal always stays in:** Blur mixes the wet cloud **on top of** your full dry sound (`dry + wet × Mix`). Even at `100%` **Mix**, the original sound stays at full level while the cloud swells up around it. Keep that in mind if you place Blur on a Return track (you will hear both dry and wet from the return).
- **Clean jumps in 421Thalamus:** in **421Thalamus**, large changes to **Size** or **Blur** (more than `40 ms`) crossfade smoothly over `30 ms` without pitch swoops, a built-in soft ceiling keeps `99%` **Hold** from clipping, and the device sleeps automatically once the tail goes quiet. In the web engine, sweeping **Size** glides the delay taps like tape, which creates pitch bends while you drag.

## Direct picture handles
You can adjust four of the five controls straight on the canvas:
- **Cyan dot (`Size · blur`, upper-right of the ring):** drag **left or right** for **Size** (`0.03 to 1.50 s`, shown as `30 to 1500 ms`), and **up or down** for **Blur** (`0 to 100%`).
- **Orange dot (`Hold`, below the centre):** drag **down** for a longer **Hold** (up to `99%`) or **up** toward the centre for a shorter tail (`0%`).
- **Green dot (`Mix`, right edge):** drag **up or down** (`0 to 100%`).
- **Drag empty canvas:** dragging anywhere else on the ring scales **Size** left/right and adjusts **Blur** up/down.
- *(**Tone** has no canvas dot — hover over the display for the bottom dock, switch to **On the picture** view, or click the **eye** button to reach the **Tone** dial.)*

## What each control does, in sound terms

### Preset and five shaping controls
- **Preset**: 23 starting points across **Smear**, **Pad and freeze**, **Texture**, **Rhythm**, and **Psytrance**.
- **Size** (`0.03 to 1.50 s`, default `0.35 s`, slider): sets the base length of the four internal delay loops (the longest tap stretches up to `2.07×` **Size** at `100%` **Blur**).
  - **`0.03–0.15 s` (`30–150 ms`)**: tight rhythmic stutters, metallic grain, glitch textures, and short drum halos.
  - **`0.20–0.50 s` (`200–500 ms`)**: vocal bloom, soft synth clouds, and lush halos behind melodies.
  - **`0.60–1.50 s` (`600–1500 ms`)**: slow, sweeping ambient pads, long breakdown washes, and deep freeze drones.
- **Blur** (`0 to 100%`, default `70%`, slider): controls how far apart the four delay lines are spread from one another.
  - **Low (`0–25%`)**: all four taps cluster closely together, so you hear distinct repeating beats or tight rhythmic stutters.
  - **Medium (`40–70%`)**: staggered echoes start melting into a textured tail while keeping subtle rhythmic movement.
  - **High (`80–100%`)**: the four lines spread across uneven ratios (`1×` to `2.07×`), dissolving transients into a wide, continuous stereo wash.
- **Hold** (`0 to 99%`, default `40%`, slider): controls how much of the blurred cloud feeds back into itself.
  - **`20–55%`**: short haze or halo that clears quickly between notes.
  - **`60–85%`**: long, glowing tail or extended rhythmic stutter.
  - **`95–99%`**: near-infinite **freeze pad** — a single chord, note, or vocal word hangs in the air and evolves slowly. Lower **Hold** (or bypass Blur) to let the frozen cloud fade away.
- **Tone** (`500 Hz to 16 kHz`, default `5000 Hz`, dial): a warm low-pass filter inside the feedback loop. Because each repeat passes through **Tone** again, lower settings make the tail grow darker and more distant with every loop.
  - **`800–2500 Hz`**: dark, underwater pads, lo-fi tape haze, and bass smears that stay out of the treble's way.
  - **`3500–6000 Hz`**: warm, natural studio smear behind vocals, keys, and pads.
  - **`9000–16000 Hz`**: bright crystal shimmer, airy whisper, and crisp stutters.
- **Mix** (`0 to 100%`, default `40%`, slider): sets how loud the blurred cloud sits on top of the dry sound (`0%` = dry only; `100%` = full cloud layered over the full dry signal). Use **`15–30%`** for subtle depth on a lead or vocal, **`40–65%`** for dreamy pads and washes, or **`70–100%`** for bold freeze textures.

### Built-in presets (23)
- **Smear (7):** Soft smear *(initial preset)*, Granular dust, Slow drift, Dark smear, Bass smear, Drum blur, Bright haze.
- **Pad and freeze (6):** Freeze pad, Shimmer cloud, Endless pad, Ambient wash, Crystal, Freeze hold.
- **Texture (4):** Tape haze, Lo-fi blur, Whisper, Vocal bloom.
- **Rhythm (4):** Loop stutter, Stutter 1/16, Glitch, Pulse.
- **Psytrance (2):** Atmosphere smear, Lead tail cloud.

## Four quick recipes (starting points)

1. **Instant dreamy pad from a single pluck or piano chord.** Load **Pad and freeze > Freeze pad** (`Size: 0.60 s`, `Blur: 90%`, `Hold: 97%`, `Tone: 3500 Hz`, `Mix: 55%`). Play one short note or chord and listen as it blooms into a warm stereo pad. For an even darker, slower-fading drone, switch to **Pad and freeze > Endless pad** (`Size: 1.00 s`, `Hold: 99%`, `Tone: 2500 Hz`) — automate **Hold** down to `30%` right before the next chord change so old harmonies clear cleanly.
2. **Airy psytrance lead halo or breakdown atmosphere.** On a synth lead that needs space without losing its sharp front edge, load **Psytrance > Lead tail cloud** (`Size: 0.21 s`, `Blur: 80%`, `Hold: 55%`, `Tone: 9000 Hz`, `Mix: 22%`) and pull the green **Mix** dot down to `15–20%` if the mix gets busy. For a vast breakdown atmosphere, load **Psytrance > Atmosphere smear** (`Size: 0.83 s`, `Blur: 85%`, `Hold: 70%`, `Tone: 3500 Hz`, `Mix: 45%`) and put [Hall](hall.md) or [Ducker](ducker.md) after it.
3. **Glitchy rhythmic stutter on drums or vocals.** Load **Rhythm > Loop stutter** (`Size: 0.12 s`, `Blur: 15%`, `Hold: 85%`, `Tone: 12000 Hz`, `Mix: 45%`) or **Rhythm > Stutter 1/16** (`Size: 0.10 s`, `Blur: 10%`, `Hold: 90%`). Automate **Mix** up from `0%` to `50%` on the last beat of a bar for a crisp stutter fill, or drag the cyan dot left toward `0.04–0.06 s` (**Rhythm > Glitch**) for rapid metallic chatter.
4. **Warm vocal bloom or subtle tape haze.** Load **Texture > Vocal bloom** (`Size: 0.30 s`, `Blur: 75%`, `Hold: 55%`, `Tone: 8000 Hz`, `Mix: 30%`) on a lead vocal or acoustic guitar to add a soft halo without sounding like a big hall. If sibilance shines too brightly in the tail, open the rail (or hover dock) and roll **Tone** down to `4000–5500 Hz`.

## If it does not sound right
- **The frozen sound keeps ringing after I stop playing or change chords:** presets marked for freezing (**Freeze pad**, **Endless pad**, **Freeze hold**) set **Hold** to `97–99%`, so the cloud decays very slowly on purpose. Drag the orange **Hold** dot **up** toward the centre (down to `30–60%`) to let it fade out, or automate **Hold** down at chord changes.
- **I dragged the orange Hold dot up and the tail got shorter instead of longer:** on the canvas, the orange **Hold** dot starts at the centre (`0%`) and moves **downward** as **Hold** increases (`99%` near the bottom of the ring). Drag **down** for longer hold, or use the horizontal **Hold** slider in the rail/dock.
- **At 100% Mix I still hear the dry signal (or it sounds loud on a Return track):** Blur layers the wet cloud on top of the full dry signal instead of fading the dry sound out. On an insert track, lower **Mix** to `15–45%`; if you want a pure wet-only texture on a Return track, try [Clouds](clouds.md) or [Hall](hall.md) at `100%` wet instead.
- **The cloud sounds muddy or clashes with the kick and bass:** open the rail (or hover dock) and lower **Tone** (for less high-end wash), or put [Pro EQ](pro-eq.md) after Blur with a `150–300 Hz` high-pass cut to keep the sub clean.
- **Where is the Tone control?** **Tone** does not have a dot on the ring display — hover over the display for the bottom dock, or click the **eye** button in the top-right header to open the rail where the **Tone** dial lives.
