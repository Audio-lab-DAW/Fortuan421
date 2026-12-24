# Clipper: a plain-language guide

Clipper shaves the sharpest peaks of a sound cleanly at a chosen ceiling — from a surgical hard clip to a smooth, rounded bend — with up to **8× oversampling**, **Minimum phase** or **Linear phase** filters, and built-in **True peak safe** protection. Use it right before **Limiter** on a master so the limiter works less hard, on kicks and snares to add punch and loudness without raising the peak meter, or on a drum bus, bass, or lead to glue transients together. It runs in both 421Thalamus and the web engine, and appears under **Dynamics** in the Effects browser and **Colour & distortion** in a track's Add Effect menu.

*(Want to sustain loudness across a full mix without rounding transients into harmonics? Put **[Limiter](limiter.md)** after Clipper. Want three-band creative distortion with ten curves like Tube, Fuzz, and Fold? Use **[Saturate](saturate.md)**.)*

(Source of every name, range, and default below: the Clipper panel, presets, display, and `al-mdclip` worklet in `index.html`, and the native engine in `native/engine/core/dev_md.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While sound passes, a white dot shows how loud its peaks are on the curve, and the amber line above it what the Clipper cuts off right now, with the number in the corner.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Pick a preset or drag on the curve.** A newly added Clipper loads **Mastering > Gentle peak trim** (`Drive +1 dB`, `Ceiling −0.3 dB`, `Shape 40 %`, `Mix 100 %`, `Oversample 4x`, `Filters Linear phase`, **True peak safe** on) so it gently rounds the very top of a mix right away. Open **Preset** for starting points across **Mastering**, **Drums and bass**, **Leads**, and **Psytrance** — or drag the yellow and red dots directly on the curve.
2. **Read the two-pane live display:**
   - **Left pane (transfer curve, `IN ACROSS · OUT UP`):** shows driven input horizontally against output vertically. The **orange curve** bends smoothly toward the dashed amber **`CEILING`** line (and flattens toward the dashed unity diagonal as you lower **Mix**). Short **red ticks** along the bottom mark where the soft knee starts, the **white dot** dances along the curve at the live input level, and **`CUT`** at top left shows the largest peak reduction over the last `0.3 s` in dB. Along the bottom sits a compact summary of your active settings (`4X LIN · SHAPE 40% · TP SAFE`, etc.).
   - **Right pane (Cut strip + 300 ms live scope):** the top **`CUT`** strip (`0 to 12 dB`) hangs red bars downward for every block of peaks shaved off. Underneath sits the 300 ms waveform scope showing the driven input (**`IN`**, faint grey) behind the clipped output (**`OUT`**, amber), a time-scale bar, live **`PEAK`** readout in dBFS (turns red at full scale), and red full-scale marks along the edges if the output hits `0 dBFS`.
3. **Check your work with Gain match and Hear what is cut:** tick **Gain match** to audition clipping tone without getting fooled by extra volume, or tick **Hear what is cut** to listen *only* to the peak slivers being removed — if you hear only crisp transient ticks, the body of your sound is untouched.

Tips:
- **Clipper before Limiter is the secret to clean loudness:** shaving **1–2 dB** off the sharpest drum spikes with Clipper before **[Limiter](limiter.md)** lets Limiter take **2–3 dB** instead of **5–6 dB**, keeping loud masters punchier and less pumped.
- **Latency and live playing:** **Minimum phase** adds zero filter delay; **Linear phase** adds a tiny delay (`35` samples at `2x`, `41` at `4x`, `43` at `8x` — under `1 ms` at 48 kHz), and **True peak safe** adds `0.5 ms + 18` samples (about `0.9 ms` at 48 kHz). Delay compensation lines all tracks up automatically. While live-playing an armed track with **Dual Path Latency** on, Clipper temporarily drops to `1x` with **True peak safe** off for the live pass without changing your saved settings.
- **One-click spike fix from the Clip card:** when a mix clips and one track has sharp transient spikes, the **Clip** explanation card can offer **Clip the peaks of [track]**, adding a Clipper at the end of that track (`Drive 0 dB`, `Shape 20 %`) with **Ceiling** set to trim just the spike.

## Direct picture handles
You can adjust the curve's ceiling and knee directly on the left pane (Clipper opens with its side rail visible; click the **eye** button at top right to collapse or reopen the rail):
- **Yellow dot (right side of the curve):** drag **up or down** to set **Ceiling** (`−24.0 to 0.0 dB`).
- **Red dot (knee point on the curve):** drag **left or right** to set **Shape** (`0 to 100 %` — further right makes a sharper hard-clip corner; further left widens the soft bend).

## What each control does, in sound terms

### Knobs
- **Drive** (`0 to +24 dB`, default `0 dB`; initial preset `+1 dB`): pushes the signal harder into the ceiling so more of each peak is clipped. Raising **Drive** increases loudness and adds harmonic grit; every movement glides smoothly (~7 ms) without clicks.
- **Ceiling** (`−24 to 0 dB`, default `−0.3 dB`): the hard maximum level of the clipping curve before **Output** and **Gain match**. No sample leaving the shaper can exceed this ceiling. Set **`−0.3 to −1.0 dB`** on a master, or lower (`−1 to −6 dB`) on drums, bass, or synths to hold a track under a strict ceiling.
- **Shape** (`0 to 100 %`, default `25 %`; initial preset `40 %`): controls how sharp or soft the corner is. The soft knee starts **`Shape × 0.12 dB`** below **Ceiling** (up to `12 dB` below at `100 %`) and curves smoothly (`tanh`) into the ceiling:
  - **`0 %` (Hard clip):** completely linear below **Ceiling**, then flat at the top — maximum punch, loudest peak-to-RMS gain, and crisp "tok" on kicks and snares.
  - **`15–40 %` (Firm to soft):** gently rounds only the top `2–5 dB` — ideal for mastering, drum buses, and pre-limiter shaving.
  - **`50–100 %` (Wide soft bend):** starts rounding `6–12 dB` under **Ceiling** for warm, dense, saturated weight on rolling bass, leads, and buses.
- **Mix** (`0 to 100 %`, default `100 %`): blends the clipped audio against the untouched dry audio. Because the dry path passes through the exact same oversampling filters (without clipping), parallel clipping stays phase-aligned at every **Oversample** and **Filters** setting. Pulling **Mix** to **70–85 %** on a drum group keeps hi-hats airy while fattening the kick and snare.
- **Output** (`−12 to +12 dB`, default `0 dB`): final volume trim *after* clipping and **True peak safe**. Leave at **`0 dB`** on a master so **Ceiling** stays exact; turn it down on tracks or buses when you want clipped grit at the same mix level.

### Oversampling, filters, and switches
- **Oversample** (`1x`, `2x`, `4x` *(default)*, `8x`): runs the clipping curve at up to 8× the project sample rate to suppress digital aliasing (harsh metallic tones folded back into the audible range). Use **`4x`** for everyday track and bus work, **`8x`** on bright masters, hi-hats, and hard kick clipping, or **`1x`** to save CPU when clipping very lightly.
- **Filters** (`Minimum phase`, `Linear phase`; initial preset `Linear phase`): sets the oversampling filter type (active at `2x`, `4x`, and `8x`):
  - **Minimum phase:** zero reported filter delay and no pre-ringing before sharp drum hits — best on kicks, snares, drum groups, bass, and leads.
  - **Linear phase:** keeps phase completely flat across frequencies with under `1 ms` of compensated delay — best on stereo mix buses and masters, especially when blending with **Mix** or pairing with clean mastering chains.
- **True peak safe** *(checkbox, default On)*: follows the clipper with a **4× ITU-R BS.1770 true-peak stage** (`0.5 ms` look-ahead) set to **Ceiling**, catching tiny inter-sample overs that can appear after downsampling hard-clipped waves. Keep it **On** on masters and final buses; switch it **Off** on individual drums or synths if you want zero extra latency or slightly sharper raw bite.
- **Gain match** *(checkbox, default Off)*: automatically turns the output down by the exact amount of **Drive** you added. Turn it **On** while tweaking **Drive** and **Shape** so you judge punch and distortion fairly without louder always sounding "better", then turn it **Off** when you want the loudness boost.
- **Hear what is cut** *(checkbox, default Off)*: solos the exact **delta** (`dry − clipped`, time-aligned with **True peak safe**), showing **`HEARING WHAT IS CUT`** on the display. Listen to the cut signal while raising **Drive**: clean, short clicks mean you are only trimming stray spikes; sustained tone, cymbals, or vocal grit mean you are pushing past transparent shaving into audible distortion.

### Built-in presets
- **Mastering (4):** Gentle peak trim *(initial preset)*, Loud EDM master, Psytrance master clip, Before the limiter.
- **Drums and bass (4):** Kick punch, Psy kick tok, Drum group glue, Rolling bass clamp.
- **Leads (1):** Lead edge.
- **Psytrance (3):** Master, 2 dB before the limiter, Kick clip, same peak, Drum group, hats clear.

## Four quick recipes (starting points)

1. **Clean pre-limiter peak shaver (Mastering).** Place Clipper right before **[Limiter](limiter.md)** on the Master track and load **Mastering > Before the limiter** (`Drive +2 dB`, `Ceiling −1.0 dB`, `Shape 30 %`, `4x`, **True peak safe** on) — or switch to **8× Linear phase** for maximum polish. Tick **Hear what is cut** while the loudest drop plays and adjust **Drive** so **`CUT`** sits around **`−1.5 to −2.5 dB`** and you hear only brief kick/snare clicks in the delta. Untick **Hear what is cut**, then let Limiter finish the last `2–3 dB` cleanly.
2. **Punchy psytrance or club kick ("tok" without higher peaks).** Put Clipper on your Kick track and load **Drums and bass > Kick punch** (`Drive +6 dB`, `Ceiling −1.0 dB`, `Shape 0 %`, `4x Minimum phase`) or **Psy kick tok** (`Drive +8 dB`, `Shape 5 %`). Tick **Gain match** to compare tone fairly, raise **Oversample** to **`8x`** if the top click sounds slightly grainy, and watch the scope's amber **OUT** peaks flatten cleanly while the kick sounds louder and tighter in the mix.
3. **Glued drum bus with crisp hi-hats.** Put Clipper on your Drums group and load **Drums and bass > Drum group glue** (`Drive +4 dB`, `Ceiling −1.0 dB`, `Shape 35 %`, `Mix 80 %`, `4x Minimum phase`). Keeping **Mix** around **70–85 %** lets the bright unclipped hi-hat shimmer pass cleanly through the phase-aligned dry path while the kick and snare peaks glue together underneath.
4. **Thick, controlled rolling bass or sharp synth lead.** On a psy bass, load **Drums and bass > Rolling bass clamp** (`Drive +5 dB`, `Ceiling −3.0 dB`, `Shape 60 %`) so every 16th note sits evenly with warm soft-clip density. On a lead that pokes out unpredictably, load **Leads > Lead edge** (`Drive +7 dB`, `Ceiling −2.0 dB`, `Shape 50 %`, `Mix 70 %`) to tame harsh spikes and add controlled midrange bite without fizzy top end.

## If it does not sound right
- **Hi-hats or bright synths sound fizzy or metallic when clipped:** raise **Oversample** from `1x`/`2x` to **`4x`** or **`8x`**, soften **Shape** (`25–50 %`), or pull **Mix** back to **70–85 %** so dry transients keep their natural sheen.
- **I only hear quiet crackles and no main music:** **Hear what is cut** is ticked (the display shows **`HEARING WHAT IS CUT`** in orange). Untick **Hear what is cut** to return to the normal output.
- **Turning Drive up does not make the track louder:** **Gain match** is ticked (the bottom summary shows **`MATCHED`**), compensating for **Drive** automatically. Untick **Gain match** when you want the loudness increase, or check **Output**.
- **The output meter still goes above `Ceiling` or clips past `0 dBFS`:** check that **Output** is at **`0 dB`** (positive **Output** boosts the signal *after* the ceiling and **True peak safe** stage) and that **True peak safe** is ticked on loud masters.
- **The mix sounds crushed, distorted, or loses groove:** you are cutting too deep. Tick **Hear what is cut** to check — if full snare bodies, bass notes, or vocals are pouring through, back **Drive** down until **`CUT`** stays around **1–3 dB** on masters (or **3–6 dB** on individual kicks and snares) and raise **Shape** for a gentler knee.
