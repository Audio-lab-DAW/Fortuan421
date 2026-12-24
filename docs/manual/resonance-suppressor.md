# Resonance Suppressor: a plain-language guide

Resonance Suppressor is an **automatic dynamic spectral smoother** that listens across a chosen frequency range and pulls down harsh, ringing, or muddy spikes only at the moments they poke out — leaving the rest of your sound untouched. Unlike a static [Pro EQ](pro-eq.md) notch that cuts one fixed frequency all song long, it follows moving resonances across notes, vocal phrases, sweeping synth filters, and ringing cymbals in real time. It runs in both 421Thalamus and the web engine using a 2048-sample (`4×` overlapping) spectral frame, adding a fixed **2048 samples of latency** (about **46 ms** at 44.1 kHz / **43 ms** at 48 kHz, automatically delay-compensated by the mixer), and sits in the **Dynamics** group of both the Effects browser and the track Add Effect menu.

*(Want to focus narrowly on vocal "S" and "T" sibilance with zero latency and a `Listen to detector` button? Use [De-Esser](de-esser.md). Want manual control over specific dynamic frequency bands or external sidechain EQ ducking? Use [Pro EQ](pro-eq.md) in Dynamic mode. Want broad three-band or Mid/Side dynamics glue? Use [Multiband Dynamics](multiband-dynamics.md) or [Compressor](compressor.md).)*

(Source of every name, range, and default below: the Resonance Suppressor panel, presets, display, handles, and `al-reson` worklet in `index.html`, and the native engine in `native/engine/core/dev_stft.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While it works, the amber area hanging from the top shows how far the strongest resonance is turned down right now, against Max reduction, with the number in the corner.
- **Mix** (`0 to 100%`, default `100%`, from 1.853): less than `100%` lets some of the untouched sound through, in time with the treated one. The gentle way to use a strong setting.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Pick a preset or drag right on the display.** A newly added Resonance Suppressor loads **Vocals > Vocal smoother** (`Depth: 55%`, `Selectivity: 1.0`, `Sharpness: 8`, `Low limit: 150 Hz`, `High limit: 12.0 kHz`, `Att: 8.0 ms`, `Rel: 120 ms`, `Max reduction: 12 dB`, `Mode: Hard (surgical)`). Open **Preset** for 18 starting points across **Vocals**, **Instruments**, **Mix**, and **Psytrance**, or drag the four dots straight on the spectrum.
2. **Read the live display (`20 Hz` to `20 kHz`):**
   - **White / grey spectrum (`input`):** the signal entering Resonance Suppressor.
   - **Cyan spectrum (`output`):** the smoothed signal leaving it.
   - **Orange-to-coral hanging curve (`reduction`):** hangs down from the top of the display (scaled to `24 dB` over the upper half) to show the exact frequencies and depth being pulled down right now.
   - **Darkened outer edges and red dashed lines:** everything below **Low limit** and above **High limit** is left completely untouched.
   - **Bottom status line:** shows `depth XX% · hard/soft` on the left and `working range <Low limit> – <High limit>` on the right.
3. **Closed by default (`display-first`):** because Resonance Suppressor has 8 knobs, a newly added device starts with its side rail tucked away. Hover over the display to reveal the bottom dock (or use the four anchored chips in **On the picture** view), or click the **eye** button in the top-right corner of the header to open all 8 knobs along with **Mode** and **Preset**.

Tips:
- **Independent left and right channels:** Resonance Suppressor analyses and dips the left and right channels separately, so a piercing cymbal or synth ping panned to one side will not dull the opposite side at that frequency.
- **Match loudness with the device frame's Gain trim:** Resonance Suppressor has no built-in Output knob of its own. If taming strong resonances makes the track slightly quieter when you compare against bypass, use the vertical **Gain** trim on the right edge of the device frame (`−24 to +24 dB`, double-click for `0 dB`).
- **Playing live while Resonance Suppressor is in your song:** its `2048`-sample window (~43–46 ms) is automatically lined up on playback and export. When you arm or play another track on a keyboard, that played track automatically skips delay compensation from Resonance Suppressors on other tracks — only a Resonance Suppressor placed directly on the armed track itself will add its ~43–46 ms latency while you play.

## Direct picture handles
You can adjust the four main shaping controls directly on the canvas:
- **Orange dot (far left):** drag **up** for more **Depth** (up to `100%`) or **down** toward `0%` (no reduction).
- **Cyan dot (just to the right of the orange dot):** drag **up** to raise **Selectivity** (up to `3.0`, catching more and smaller peaks) or **down** to lower it (down to `0.3`, touching only the tallest spikes).
- **Left red dot (near the bottom):** drag **left or right** to set **Low limit** (`20 Hz` to `2 kHz`).
- **Right red dot (near the bottom):** drag **left or right** to set **High limit** (`1 kHz` to `20 kHz`). The two red limits always keep at least a `1.5×` frequency gap between them so the working range never collapses.

## What each control does, in sound terms

### Presets and Mode (top of rail / dock)
- **Preset**: 18 starting points across **Vocals**, **Instruments**, **Mix**, and **Psytrance**.
- **Mode** (`Hard (surgical)` *(default)* or `Soft (gentle)`):
  - **`Hard (surgical)`**: applies the full attenuation slope so sharp, whistling resonances are pulled down decisively (up to **Max reduction**). Best for harsh leads, vocals, nasal honk, and rescue work.
  - **`Soft (gentle)`**: reduces the attenuation slope to `60%`, giving a gentler, rounder touch that preserves sheen and air. Best for mix buses, masters, and gentle top-end sizzle control.

### Detection and shaping knobs
- **Depth** (`0 to 100%`, default `50%`; `55%` in the initial preset): overall strength of the suppression. At `0%` no frequencies are cut; **`15–35%`** gently polishes a mix or master; **`50–75%`** calms harsh vocals, synths, guitars, and cymbals; **`80–100%`** aggressively flattens prominent spikes.
- **Selectivity** (`0.3 to 3.0`, default `1.0`): controls how far a peak must stick out above its neighbouring frequencies before Resonance Suppressor pulls it down (`0.35 / Selectivity` octaves above the local average). **Lower values (`0.3–0.9`)** set a **higher** threshold (`~7 dB` at `0.3`) so only the tallest, most glaring spikes are touched; **higher values (`1.4–3.0`)** set a **lower** threshold (`~0.7 dB` at `3.0`) so the detector grabs **more and smaller peaks** across the range.
- **Sharpness** (`2 to 20`, default `8`): sets how wide the local spectral smoothing reference window is (`±3 × Sharpness` frequency bins) when deciding what counts as a resonance. **Lower values (`2–6`)** compare each frequency against a narrow neighbourhood, so only **razor-sharp, narrow whistle-like spikes** get cut while broader warmth and body stay intact; **higher values (`10–20`)** average a wider stretch of the spectrum, so **broader resonant humps** (like bass boom, piano ring, or nasal honk) also stand out and get flattened.
- **Low limit** (`20 to 2000 Hz`, default `80 Hz`; `150 Hz` in the initial preset): lowest frequency allowed to be suppressed. Keep it at **`150–300 Hz`** on vocals, guitars, and mix buses to leave sub and bass fundamentals solid; raise it to **`1–4 kHz`** when targeting upper-mid harshness or sizzle only; drop it to **`40–80 Hz`** when taming booming bass notes.
- **High limit** (`1000 to 20000 Hz`, default `12000 Hz`): highest frequency allowed to be suppressed. Lower it to **`5–9 kHz`** to remove upper-mid bite while keeping top-end shimmer untouched, or open it to **`12–16 kHz`** to smooth bright cymbals, leads, and vocal air.
- **Att** *(Attack, `1.0 to 100.0 ms`, default `10.0 ms`; `8.0 ms` in the initial preset)*: how quickly each frequency bin dips once a resonance pokes above the threshold (stepped on each ~11 ms spectral frame). Fast (**`4–6 ms`**) catches sharp vocal sibilance, cymbal spikes, and acid lead transients right away; slower (**`12–20 ms`**) lets initial pick, pluck, or bass punch pass through before calming sustained ringing.
- **Rel** *(Release, `20 to 1000 ms`, default `120 ms`)*: how quickly a dipped frequency recovers to `0 dB` after the spike subsides. Fast (**`60–100 ms`**) keeps rapid 16th-note leads, hi-hats, and vocals lively; slower (**`160–250 ms`**) holds smooth on sustained bass notes, pianos, and masters without fluttering.
- **Max reduction** (`3 to 30 dB`, default `18 dB`; `12 dB` in the initial preset): hard floor on how many dB any single frequency bin can be cut, preventing overly deep notches even at high **Depth**. Use **`4–8 dB`** for subtle bus/master polish, **`10–14 dB`** for vocals and instruments, and **`16–24 dB`** for aggressive problem solving.

### Built-in presets (18)
- **Vocals (5):** Vocal smoother *(initial preset)*, Harsh vocal fix, Nasal honk, Sizzle control, Box and mud.
- **Instruments (6):** Acoustic guitar, Piano ring, Harsh synth, Drum overhead, Bass boom, Strings screech.
- **Mix (5):** Mix bus gentle, Master polish, Aggressive clean-up, Smooth the highs, De-harsh 2 to 5 kHz.
- **Psytrance (2):** Psy lead, harsh peaks; Rolling bass ring.

## Four quick recipes (starting points)

1. **Calm a piercing psytrance lead or resonant acid line.** Load **Psytrance > Psy lead, harsh peaks** (`Depth: 60%`, `Selectivity: 1.3`, `Sharpness: 7`, `1.0–8.0 kHz`, `Att: 4.0 ms`, `Rel: 80 ms`, `Max reduction: 12 dB`, `Hard`) or **Instruments > Harsh synth**. Play the brightest filter sweep in your track and drag the orange **Depth** dot up until the ear-fatiguing whistle disappears while the synth's energy stays intact. Pull **High limit** down to `6–8 kHz` if you want the topmost sparkle left completely dry.
2. **Smooth harsh or nasal vocals without losing clarity.** Load **Vocals > Vocal smoother** (default) for general cleanup, **Vocals > Harsh vocal fix** (`1.5–9.0 kHz`) for strident upper mids, or **Vocals > Nasal honk** (`600 Hz–2.2 kHz`, `Sharpness: 10`) for honky mid-band buildup. Watch the orange hanging curve: aim for `3–6 dB` of dynamic dips on the loudest words and almost zero movement on gentle phrases. For pure top-end air control, try **Vocals > Sizzle control** (`4.0–14.0 kHz`, `Soft`).
3. **Tighten booming bass notes or boxy room mud.** On a rolling bass or acoustic instrument with uneven booming notes, load **Psytrance > Rolling bass ring** (`60–500 Hz`, `Depth: 50%`, `Selectivity: 1.4`, `Sharpness: 10`), **Instruments > Bass boom** (`40–400 Hz`, `Att: 20 ms`, `Rel: 250 ms`), or **Vocals > Box and mud** (`150–700 Hz`). Keeping **Att** at `10–20 ms` lets the attack punch through while pulling down only the sustained resonant note that jumps out in the low mids.
4. **Transparent mix-bus or master polish.** Place Resonance Suppressor near the end of your mix bus or master chain (before your [Clipper](clipper.md) or [Limiter](limiter.md)) and load **Mix > Mix bus gentle** (`Depth: 25%`, `Selectivity: 0.8`, `Max reduction: 6 dB`, `Soft`) or **Mix > Master polish** (`Depth: 18%`, `Selectivity: 0.7`, `Max reduction: 4 dB`, `Soft`). Dial the orange **Depth** dot so the hanging reduction curve barely kisses `1–3 dB` only during the densest choruses or drops — the mix opens up without losing punch or excitement.

## If it does not sound right
- **The track sounds dull, scooped, or slightly watery:** you are suppressing too broadly or too deeply. Pull **Depth** down, switch **Mode** to **Soft (gentle)**, lower **Selectivity** (so only tall spikes trigger reduction), or tighten **Low limit** and **High limit** around the specific problem band.
- **Turning Selectivity up removed more of the sound instead of less:** higher **Selectivity** lowers the detection threshold (`0.35 / Selectivity`), making the suppressor more sensitive to smaller peaks. Turn **Selectivity** *down* (`0.5–0.9`) when you want it to ignore normal tone and catch only the sharpest spikes.
- **Turning Sharpness down missed a broad boxy boom (or turning it up flattened too much of the tone):** **Sharpness** sets the width of the local averaging window (`±3 × Sharpness` bins). Use **lower** values (`4–7`) to target narrow, whistling spikes and **higher** values (`10–14`) to catch wider resonant humps like bass boom or nasal honk.
- **Playing notes live on this track feels delayed (~45 ms):** Resonance Suppressor needs a `2048`-sample spectral window (~43–46 ms) to separate frequencies cleanly. Bypass it while recording live parts on that track, or move it to a group/bus track (your armed track automatically skips delay compensation from Resonance Suppressors on other tracks).
- **A sound panned hard right is being smoothed, but the orange reduction curve stays flat:** both stereo channels are processed independently, while the live orange reduction curve on the canvas monitors the left channel.
- **The knobs say "Att" and "Rel", and the tooltip does not mention the cyan dot:** **Att** is Attack, **Rel** is Release, and the cyan dot next to the orange **Depth** dot drags **Selectivity** up and down.
