# Bitcrusher: a plain-language guide

Bitcrusher lowers **Bit depth** and **sample rate** to turn clean audio into vintage 12-bit sampler crunch, 8-bit chiptune grit, metallic aliasing, robotic voices, or aggressive hi-tech wavefolded shred. It pairs the crusher with clock **Jitter**, triangular **Dither**, **Anti-alias** and **Output LP** tone filters, input **Drive**, four **Quantiser** modes, and a parallel **Mix** control. It runs with zero latency in both 421Thalamus and the web engine and sits in **Tone & colour** in the Effects browser (and **Colour & distortion** in the track Add Effect menu).

*(Want warm analogue/tape saturation, multi-band distortion, or clean harmonic drive without digital stair-stepping? Use [Saturate](saturate.md). Want precision peak shaving for loudness? Use [Clipper](clipper.md). Want rhythmic step-locked stutter and crush patterns? Use [Step FX](step-fx.md) or [Multi Shaper](multi-shaper.md).)*

(Source of every name, range, and default below: the Bitcrusher panel, presets, display, and `al-crush` worklet in `index.html`, and the native engine in `native/engine/core/dev_crush.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or drag the red dot.** A newly added Bitcrusher loads **Lo-fi > 8-bit classic** (`Bit depth: 8 bit`, `Downsample: 1.00×`, `Jitter: 0%`, `Dither: 0%`, `Anti-alias: 20.0 kHz`, `Output LP: 20.0 kHz`, `Drive: 0 dB`, `Mix: 100%`, `Output: 0 dB`, `Quantiser: Round`). Open **Preset** for 20 starting points across four groups, or drag directly on the live waveform scope.
2. **Read the live staircase display:**
   - **Top-left readout:** shows the active resolution, downsample factor, and theoretical dynamic range — for example `8-bit · 1.0× · 48 dB range` (each bit adds roughly `6 dB` of dynamic range).
   - **Faint white wave vs glowing red staircase:** the faint white trace shows roughly 11 ms (512 samples) of the live input scaled by **Drive**; the glowing red staircase overlays the bit-reduced, sample-held output in real time over horizontal quantisation-level grid lines.
   - **Red edge ticks & bottom bar:** tiny red ticks flash along the top and bottom edges whenever the driven input touches `0 dBFS`. Beneath the scope sits a millisecond time-scale bar on the left and a live **`IN PEAK`** readout in `dBFS` on the right (turning red at `−0.1 dBFS` and above).
3. **Rail open by default:** because Bitcrusher has 9 knobs plus the **Quantiser** menu, a newly added device opens with its full side rail expanded. Click the **eye** button at top right anytime to collapse the rail and work straight from the waveform canvas.

Tips:
- **Two completely different flavours of lo-fi:** lowering **Bit depth** adds noisy, grainy amplitude steps (most audible on quiet tails and fades); raising **Downsample** adds bright, metallic, pitched aliasing tones (most audible on hi-hats, cymbals, and bright synths).
- **Use parallel Mix on drums and bass:** full `100%` crushing easily hollows out low end and transient punch. Dial **Mix** to `25–50%` so the dry kick, snare, or bass keeps its weight while the crushed layer adds crisp digital texture on top.
- **Smooth the edges with Output LP:** real 1980s samplers sounded warm rather than brittle because an analogue low-pass filter followed the DAC. Pulling **Output LP** down to `6–14 kHz` immediately turns harsh digital fizz into classic hardware crunch.

## Direct picture handles
You can shape the core crush and parallel blend straight on the canvas with two draggable dots:
- **Red dot (inside the scope):** drag **left or right** for **Downsample** (`1.00×` on the left to `64.00×` on the right, logarithmic) and **up or down** for **Bit depth** (`16 bit` at the top down to `1 bit` at the bottom, snapping to whole bits on the canvas).
- **Green dot (far right edge):** drag **up or down** for **Mix** (`100%` at the top to `0%` at the bottom).

## What each control does, in sound terms

### Presets and quantiser mode (top of rail)
- **Preset**: 20 built-in presets grouped into **Lo-fi**, **Destruction**, **Subtle**, and **Psytrance**.
- **Quantiser** (`Round` *(default)*, `Floor (bias)`, `Truncate`, `Fold wrap`): chooses how each captured sample is snapped to the bit grid and handled above full scale:
  - **Round**: snaps each sample to the nearest quantisation step — balanced, classic digital grain.
  - **Floor (bias)**: always rounds downward, introducing an asymmetric DC bias — rougher, buzzier grit with extra even harmonics, most obvious at `1–6 bit`.
  - **Truncate**: chops every sample toward zero, creating a dead zone around silence — makes quiet reverb tails and note decays sputter and gate out abruptly.
  - **Fold wrap**: rounds each sample, then folds peaks that exceed `0 dBFS` back over themselves like a triangle wavefolder — aggressive, metallic, hi-tech shred when pushed with **Drive**. *(If peaks stay below `0 dBFS`, it sounds identical to **Round**.)*

### Crusher & character knobs
- **Bit depth** (`1 to 16 bit`, default `8 bit`): sets the number of amplitude steps. **`12–14 bit`** gives subtle vintage-sampler grain; **`6–9 bit`** produces classic crunchy lo-fi and crisp hats; **`1–5 bit`** flattens the audio into harsh square-like steps and noise. *(Dragging the rail knob allows smooth fractional bit depths between whole numbers; dragging the red dot on the display snaps to whole bits.)*
- **Downsample** (`1.00× to 64.00×`, default `1.00×`): holds each captured sample for `N` input samples, dividing the effective sample rate (`project sample rate ÷ Downsample`, so at 48 kHz `2×` is `24 kHz`, `3.2×` is `15 kHz`, and `16×` is `3 kHz`). Low values (**`2×–4×`**) add classic 80s sampler sparkle; medium values (**`6×–16×`**) create ringing metallic aliasing; high values (**`20×–64×`**) turn sounds into robotic buzz and dramatic sci-fi sweeps.
- **Jitter** (`0 to 100%`, default `0%`): randomly wobbles each sample-and-hold interval by up to `±Jitter%` around **Downsample**. Turns clean, pitched aliasing whine into rough, breathy, noisy clock instability — great for gritty drums, broken tape/radio textures, and sci-fi FX sweeps.
- **Dither** (`0 to 100%`, default `0%`): adds subtle triangular-PDF random noise (up to one quantisation step) right before quantising. Smooths out gritty harmonic distortion on quiet passages and fading tails, trading digital crunch for gentle tape-like hiss.

### Filters, drive, and output
- **Anti-alias** (`200 Hz to 20.0 kHz`, default `20.0 kHz`): gentle 6 dB/oct low-pass filter placed before the quantiser. Pull down (`3–10 kHz`) to roll off harsh highs before crushing for a warmer vintage-sampler tone. *(Because it steps on the downsampled clock, lowering **Anti-alias** darkens the sound even faster when **Downsample** is high.)*
- **Output LP** (`200 Hz to 20.0 kHz`, default `20.0 kHz`): gentle 6 dB/oct low-pass reconstruction filter after the staircase crusher. Tames piercing high-frequency buzz and aliasing sheen (`8–15 kHz` for polished lo-fi; `1.2–4 kHz` for telephone, cheap radio, or dark sub bass).
- **Drive** (`0.0 to 24.0 dB`, default `0.0 dB`): boosts input level before the pre-filter and quantiser. Keeps quiet parts filling more bit steps, slams peaks into hard `0 dBFS` digital clipping, or pushes signals into metallic wavefolding when **Quantiser** is set to **Fold wrap**.
- **Mix** (`0 to 100%`, default `100%`): linear parallel blend between the untouched dry signal (`0%`) and the crushed wet signal (`100%`).
- **Output** (`−12.0 to +12.0 dB`, default `0.0 dB`): level trim applied to the crushed wet signal (before **Mix**) so you can keep loudness matched after boosting **Drive** or heavy crushing.

### Built-in presets (20)
- **Lo-fi (7):** 8-bit classic *(initial preset)*, 12-bit sampler, 12-bit, 26 kHz, 5-bit game console, 4-bit handheld, Dusty telephone, Cheap radio.
- **Destruction (5):** Aliasing crunch, Gritty drums, Total crush, Noisy decimation, Robot voice.
- **Subtle (5):** Warm 14-bit, Air degrade (parallel), Crispy hats, Bass grit (parallel), Down-sampled sub.
- **Psytrance (3):** Hi-tech shred, Hat grain, FX downsample sweep start.

## Four quick recipes (starting points)

1. **Classic 80s 12-bit drum sampler crunch.** Load **Lo-fi > 12-bit, 26 kHz** (`Bit depth: 12`, `Downsample: 3.20×`, `Jitter: 3%`, `Anti-alias: 7.5 kHz`, `Output LP: 7.0 kHz`) on a drum loop or breakbeat. For brighter modern drums that still keep vintage knock, switch to **12-bit sampler** (`Downsample: 2.00×`, `Output LP: 12.0 kHz`) and pull **Mix** to `70–85%` if you want extra crisp dry transients.
2. **Parallel crispiness on hi-hats or rolling bass.** On 16th hats, load **Psytrance > Hat grain** (`Bit depth: 9`, `Downsample: 2.00×`, `Mix: 40%`) or **Subtle > Crispy hats** (`7 bit`, `Mix: 50%`) to add sparkling upper-mid presence without boosting EQ. On a bassline, load **Subtle > Bass grit (parallel)** (`Bit depth: 9`, `Downsample: 2.00×`, `Anti-alias: 2.0 kHz`, `Output LP: 6.0 kHz`, `Drive: +4.0 dB`, `Mix: 30%`) so the sub stays solid while the midrange picks up a tight digital edge.
3. **Psytrance downsample sweep or hi-tech metallic shred.** For transitions and risers, load **Psytrance > FX downsample sweep start** (`Bit depth: 8`, `Downsample: 16.00×`, `Jitter: 15%`, `Output LP: 14.0 kHz`, `Drive: +3.0 dB`, `Mix: 70%`) and automate **Downsample** smoothly down from `16×` (or higher) toward `1×` into the drop. For aggressive hi-tech leads or zaps, load **Psytrance > Hi-tech shred** (`4 bit`, `6.00×`, `Jitter: 20%`, `Drive: +8.0 dB`, `Quantiser: Fold wrap`, `Mix: 60%`) and tune **Drive** between `+6` and `+14 dB` to dial in the wavefold bite.
4. **Telephone, cheap radio, or robotic breakdown vocal.** Load **Lo-fi > Dusty telephone** (`9 bit`, `5.00×`, `Jitter: 8%`, `Dither: 10%`, `Anti-alias: 3.2 kHz`, `Output LP: 3.6 kHz`, `Drive: +3.0 dB`) for instant lo-fi vocal contrast in a verse or intro, or **Destruction > Robot voice** (`6 bit`, `26.00×`, `Output LP: 6.0 kHz`) for a stark metallic vocal effect; adjust **Downsample** between `18×` and `35×` to tune the robotic buzz pitch to your track.

## If it does not sound right
- **Aliasing sounds piercing or rings with an annoying high pitch:** pull **Output LP** down (`6–12 kHz`) to tame the staircase buzz, and add `10–25%` **Jitter** to scatter the pure metallic tone into smoother, noisier grit.
- **Switching Quantiser to `Fold wrap` makes no difference:** **Fold wrap** only folds peaks that cross `0 dBFS`. Push **Drive** up (`+6 to +15 dB`) until the input hits full scale (red ticks appear along the top/bottom of the scope) to hear the metallic wavefolding kick in. *(Note: the live red staircase preview clamps before quantising, so it shows a flat clip even while the audio is wavefolding.)*
- **Quiet reverb tails or note endings sputter and cut out:** make sure **Quantiser** is set to **Round** (not **Truncate**), raise **Dither** to `15–50%` to smooth low-level steps into gentle hiss, or nudge **Bit depth** up a bit or two.
- **Lowering `Anti-alias` makes the sound much darker than the Hz number suggests:** because the **Anti-alias** filter steps at the downsampled rate, its effective cutoff drops further as **Downsample** rises. Raise **Anti-alias** back toward `20 kHz` and use **Output LP** for predictable post-crush brightness control.
- **Bass or kick drums lose punch and sound thin:** dial **Mix** down to `25–50%` so the dry low end stays intact underneath the crushed layer, and use **Output** to balance the wet grit level against the dry track.
- **Dragging on the display jumps in whole bits, while the knob shows decimals:** this is intentional — the red canvas handle snaps to whole integer bits (`1` to `16`), while the **Bit depth** knob in the rail lets you fine-tune smoothly between bit values.
